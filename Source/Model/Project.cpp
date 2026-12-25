// Project.cpp — see Project.h.

#include "Project.h"
#include "Render.h"
#include "../Engine/Playing.h"
#include "../Formats/BachRoll.h"
#include "../Formats/BachShelf.h"
#include "../Formats/RollFiles.h"
#include "../Sound/Sound.h"

namespace maket
{

namespace
{
    bool writeJson (const juce::File& file, const juce::var& root)
    {
        // What cannot be read back is never written over a file that can (after the fault of 20 Dec 2026, where an
        // empty key made project.json unreadable).
        const auto text = juce::JSON::toString (root) + "\n";
        juce::var back;
        if (juce::JSON::parse (text, back).failed()) return false;
        return file.getParentDirectory().createDirectory().wasOk()
               && file.replaceWithText (text, false, false, "\n");
    }

    /** Reads the text of a project.json. A file that an earlier Maket wrote with an empty key (a voice without a
        name in the import choices) is read with that key given a name; `repaired` then says so. */
    juce::Result parseProjectText (const juce::String& text, juce::var& parsed, bool* repaired = nullptr)
    {
        if (repaired != nullptr) *repaired = false;
        if (text.trim().isEmpty()) return juce::Result::fail ("the file is empty");
        const auto first = juce::JSON::parse (text, parsed);
        if (first.wasOk()) return first;
        const auto mended = text.replace ("\"\":", "\"" + juce::String (transfer::ImportPlan::unnamedVoiceKey) + "\":");
        if (mended != text && juce::JSON::parse (mended, parsed).wasOk())
        {
            if (repaired != nullptr) *repaired = true;
            return juce::Result::ok();
        }
        return first;
    }

    juce::String cleanName (juce::String name)
    {
        name = name.trim();
        return name.isEmpty() ? juce::String ("untitled") : name;
    }
}

bool Project::isProject (const juce::File& f)
{
    const auto file = f.getChildFile ("project.json");
    if (! file.existsAsFile()) return false;
    juce::var parsed;
    if (parseProjectText (file.loadFileAsString(), parsed).failed()) return false;
    auto* object = parsed.getDynamicObject();
    return object != nullptr && object->hasProperty ("maket-project");
}

// --- Stage 15b ---------------------------------------------------------------------------------

namespace
{
    bool leftAboutBySystem (const juce::File& file)
    {
        const auto name = file.getFileName();
        return name == ".DS_Store" || name == "Thumbs.db" || name == "desktop.ini" || name.startsWith ("._");
    }

    /** True when the folder holds nothing but what the system leaves about. */
    bool holdsNothing (const juce::File& folder)
    {
        for (const auto& entry : juce::RangedDirectoryIterator (folder, false, "*", juce::File::findFilesAndDirectories))
            if (! leftAboutBySystem (entry.getFile())) return false;
        return true;
    }

    /** The files of a project that a copy holds, with their paths from the project's folder; project.json last. */
    std::vector<juce::File> filesToCopy (const juce::File& from)
    {
        std::vector<juce::File> files;
        const auto trash = from.getChildFile ("Trash");
        juce::File projectFile;
        for (const auto& entry : juce::RangedDirectoryIterator (from, true, "*", juce::File::findFiles))
        {
            const auto file = entry.getFile();
            if (file.isAChildOf (trash) || leftAboutBySystem (file)) continue;
            if (file.getParentDirectory() == from && file.getFileName() == "project.json") { projectFile = file; continue; }
            files.push_back (file);
        }
        std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b) { return a.getFullPathName() < b.getFullPathName(); });
        if (projectFile != juce::File()) files.push_back (projectFile);
        return files;
    }
}

juce::File Project::projectAround (const juce::File& file)
{
    for (auto f = file; f != juce::File(); f = f.getParentDirectory())
    {
        if (isProject (f)) return f;
        if (f.isRoot() || f == f.getParentDirectory()) break;
    }
    return {};
}

juce::Result Project::placeFor (const juce::File& place, const juce::String& name, juce::File& result)
{
    const auto wanted = name.trim();
    if (wanted.isEmpty())                                   return juce::Result::fail ("A project needs a name.");
    // What no folder can be called on the Mac, on Linux or on a disk that is carried to another machine. (The
    // toolkit's own rule also takes out commas and a few more signs that a folder's name carries well.)
    bool legal = ! wanted.containsAnyOf ("/\\:*?\"<>|") && wanted.length() <= 200;
    for (auto c = wanted.getCharPointer(); ! c.isEmpty(); ++c) if (*c < 32) legal = false;
    if (! legal || wanted.startsWithChar ('.') || wanted.endsWithChar ('.'))
        return juce::Result::fail ("A folder cannot be called \"" + wanted + "\": leave out / \\ : * ? \" < > | and a dot at either end.");
    if (place == juce::File())                              return juce::Result::fail ("No place was given for the project.");
    if (place.existsAsFile())                               return juce::Result::fail ("That place is a file, not a folder: " + place.getFullPathName());
    if (const auto around = projectAround (place); around != juce::File())
        return juce::Result::fail ("That place lies inside the project \"" + around.getFileName() + "\". A project is not made inside another: choose a folder outside it.");
    const auto folder = place.getChildFile (wanted);
    if (folder.existsAsFile())                              return juce::Result::fail ("There is a file of that name: " + folder.getFullPathName());
    if (isProject (folder))                                 return juce::Result::fail ("There is a project of that name already: " + folder.getFullPathName());
    if (folder.isDirectory() && ! holdsNothing (folder))    return juce::Result::fail ("There is a folder of that name already, and it is not empty: " + folder.getFullPathName());
    result = folder;
    return juce::Result::ok();
}

juce::String Project::freeNameIn (const juce::File& place, const juce::String& wanted)
{
    const auto taken = [&place] (const juce::String& name) { return place.getChildFile (name).exists(); };
    const auto name = wanted.trim().isEmpty() ? juce::String ("untitled") : wanted.trim();
    if (! taken (name)) return name;
    // A number at the end counts on: "piece 3" gives "piece 4"; without one, "piece 2".
    auto stem = name;
    int number = 1;
    const int space = name.lastIndexOfChar (' ');
    if (space > 0 && name.substring (space + 1).containsOnly ("0123456789") && name.substring (space + 1).length() <= 6 && name.substring (space + 1).isNotEmpty())
    {
        stem = name.substring (0, space);
        number = name.substring (space + 1).getIntValue();
    }
    for (int n = number + 1; n < number + 100000; ++n)
        if (const auto candidate = stem + " " + juce::String (n); ! taken (candidate)) return candidate;
    return name + " " + juce::String::toHexString (juce::Random::getSystemRandom().nextInt());
}

Project::CopyCount Project::countForCopy (const juce::File& from)
{
    CopyCount count;
    for (const auto& file : filesToCopy (from)) { ++count.files; count.bytes += file.getSize(); }
    return count;
}

juce::Result Project::copyProject (const juce::File& from, const juce::File& to, CopyCount* copied, const std::function<bool (double)>& progress)
{
    if (! isProject (from)) return juce::Result::fail ("This folder holds no Maket project: " + from.getFullPathName());
    juce::File checked;
    if (const auto place = placeFor (to.getParentDirectory(), to.getFileName(), checked); place.failed()) return place;
    if (to == from || to.isAChildOf (from)) return juce::Result::fail ("A project is not copied into itself.");

    const auto files = filesToCopy (from);
    juce::int64 all = 0;
    for (const auto& file : files) all += file.getSize();
    // Room for it: asked of the nearest folder that is there. On the Mac a copy on the same disk is not asked: the
    // system copies a file there without using room for it (APFS), so the question would refuse what would have worked.
    {
        auto there = to.getParentDirectory();
        while (! there.isDirectory() && there != there.getParentDirectory()) there = there.getParentDirectory();
        const auto room = there.getBytesFreeOnVolume();
       #if JUCE_MAC
        const bool sameDisk = there.getVolumeTotalSize() == from.getVolumeTotalSize() && room == from.getBytesFreeOnVolume();
       #else
        const bool sameDisk = false;
       #endif
        if (! sameDisk && room > 0 && room < all + 1024 * 1024)
            return juce::Result::fail ("There is not enough room for the copy in " + there.getFullPathName() + ": it needs "
                                       + juce::File::descriptionOfSizeInBytes (all) + " and " + juce::File::descriptionOfSizeInBytes (room) + " are free.");
    }

    const bool madeHere = ! to.isDirectory();
    const auto giveUp = [&to, madeHere] (const juce::String& why)
    {
        // What was copied so far is no project (project.json comes last). The folder goes to the system's trash
        // when it was made here; a folder that was there before is left alone.
        juce::String rest;
        if (madeHere && to.isDirectory())
            rest = to.moveToTrash() ? juce::String (" What was copied so far was put in the trash.")
                                    : " What was copied so far is in " + to.getFullPathName() + "; it is no project and can be thrown away.";
        else if (to.isDirectory())
            rest = " What was copied so far is in " + to.getFullPathName() + "; it is no project.";
        return juce::Result::fail (why + rest);
    };

    if (! to.createDirectory().wasOk()) return juce::Result::fail ("The folder could not be made: " + to.getFullPathName());
    // The folders first, the empty ones too (a project is opened with the folders it had), but not the Trash.
    {
        const auto trash = from.getChildFile ("Trash");
        for (const auto& entry : juce::RangedDirectoryIterator (from, true, "*", juce::File::findDirectories))
        {
            const auto dir = entry.getFile();
            if (dir == trash || dir.isAChildOf (trash)) continue;
            if (! to.getChildFile (dir.getRelativePathFrom (from)).createDirectory().wasOk())
                return giveUp ("A folder of the copy could not be made: " + dir.getRelativePathFrom (from) + ".");
        }
    }
    CopyCount done;
    for (const auto& file : files)
    {
        if (progress && ! progress (all > 0 ? (double) done.bytes / (double) all : 0.0)) return giveUp ("The copy was broken off.");
        const auto target = to.getChildFile (file.getRelativePathFrom (from));
        if (! target.getParentDirectory().createDirectory().wasOk() || ! file.copyFileTo (target))
            return giveUp ("A file could not be copied: " + file.getRelativePathFrom (from) + ".");
        ++done.files;
        done.bytes += file.getSize();
    }
    if (progress) progress (1.0);
    if (! isProject (to)) return giveUp ("The copy holds no project.json that reads as a project.");
    if (copied != nullptr) *copied = done;
    return juce::Result::ok();
}

juce::Result Project::create (const juce::File& f, double rate, double pitch, Project& result)
{
    if (f == juce::File())                  return juce::Result::fail ("No folder was given for the project.");
    if (isProject (f))                      return juce::Result::fail ("That folder already holds a project: " + f.getFullPathName());
    if (f.existsAsFile())                   return juce::Result::fail ("There is a file of that name: " + f.getFullPathName());
    if (! sampleRateAllowed (rate))         return juce::Result::fail ("A project's sample rate is 48000 or 96000.");
    if (! f.createDirectory().wasOk())      return juce::Result::fail ("The folder could not be made: " + f.getFullPathName());

    result = Project();
    result.folder = f;
    result.sampleRate = rate;
    result.standardPitch = pitch;
    for (const char* sub : { "Snippets", "Sounds", "Orchestra", "Soundfonts" })
        if (! f.getChildFile (sub).createDirectory().wasOk())
            return juce::Result::fail ("A folder inside the project could not be made: " + juce::String (sub));
    return result.writeProjectFile();
}

juce::Result Project::open (const juce::File& f, Project& result, juce::StringArray& remarks)
{
    const auto file = f.getChildFile ("project.json");
    if (! file.existsAsFile()) return juce::Result::fail ("This folder holds no Maket project (no project.json): " + f.getFullPathName());
    juce::var parsed;
    bool repaired = false;
    if (const auto read = parseProjectText (file.loadFileAsString(), parsed, &repaired); read.failed())
        return juce::Result::fail ("project.json cannot be read: " + read.getErrorMessage().trim() + ". Nothing in the folder was changed.");
    auto* object = parsed.getDynamicObject();
    if (object == nullptr || ! object->hasProperty ("maket-project")) return juce::Result::fail ("project.json is not a Maket project file.");

    result = Project();
    result.folder = f;
    const double rate = (double) object->getProperty ("sampleRate");
    result.sampleRate = sampleRateAllowed (rate) ? rate : defaultSampleRate;
    if (! sampleRateAllowed (rate)) remarks.add ("The project's sample rate was not 48000 or 96000; 48000 is used.");
    const double pitch = (double) object->getProperty ("standardPitch");
    result.standardPitch = pitch >= 380.0 && pitch <= 480.0 ? pitch : 442.0;
    // The voices of the ePlayer (stage 3e). A project from before has no list: it is made from its rolls, in their order.
    const bool hasVoices = object->hasProperty ("voices");
    if (auto* listed = object->getProperty ("voices").getArray())
        for (const auto& v : *listed) result.voices.add (v.toString());
    // Stage 7a: the instruments that are not on conTimbre. A project from before has none listed: they are learnt from its rolls.
    const bool hasInstruments = object->hasProperty ("instruments");
    if (const auto* listed = object->getProperty ("instruments").getArray())
        for (const auto& kept : *listed)
        {
            OwnInstrument one;
            one.name = kept.getProperty ("name", "").toString().trim();
            one.engine = slots::engineFromId (kept.getProperty ("engine", "synth").toString(), slots::VoiceEngine::synth);
            one.level = kept.hasProperty ("level") ? (double) kept.getProperty ("level", noLevel) : noLevel;
            if (one.engine == slots::VoiceEngine::midi)        // stage 8d
            {
                one.port = kept.getProperty ("port", "").toString().trim();
                one.channel = juce::jlimit (1, 16, (int) kept.getProperty ("channel", 1));
                if (const auto plugin = kept.getProperty ("plugin", juce::var()); plugin.getDynamicObject() != nullptr)        // stage 8a
                {
                    one.plugin = plugin.getProperty ("name", "").toString().trim();
                    one.pluginFormat = plugin.getProperty ("format", "").toString().trim();
                    one.pluginDescription = plugin.getProperty ("description", "").toString();
                    if (one.plugin.isNotEmpty()) one.port.clear();
                }
                if (one.plugin.isEmpty() && one.port.isEmpty()) one.pluginOf = kept.getProperty ("pluginOf", "").toString().trim();     // stage 8a.1
                if (const auto asKept = kept.getProperty ("pitch", juce::var()); asKept.getDynamicObject() != nullptr)                    // stage 8b.1
                {
                    const auto way = asKept.getProperty ("way", "key").toString();
                    one.pitch.way = way == "bend" ? PlayPitch::oneChannel : way == "fixed" ? PlayPitch::fixedChannels : way == "lane" ? PlayPitch::fromLane : way == "row" ? PlayPitch::perDeviation : PlayPitch::nearestKey;
                    one.pitch.channels = juce::jlimit (2, 16, (int) asKept.getProperty ("channels", 4));        // stage 8b.2
                    one.pitch.mpe = (bool) asKept.getProperty ("mpe", false);
                    one.pitch.bendRange = juce::jlimit (0.5, 96.0, (double) asKept.getProperty ("bendRange", 2.0));
                    one.pitch.sendBendRange = (bool) asKept.getProperty ("sendBendRange", true);
                    one.pitch.sendFixedBends = (bool) asKept.getProperty ("sendFixedBends", true);
                    one.pitch.lane = juce::jlimit (1, slots::Plan::lastSlot, (int) asKept.getProperty ("lane", 30));
                    const auto deviations = asKept.getProperty ("deviations", juce::var());      // (kept in a variable: its array is read below)
                    if (const auto* list = deviations.getArray())
                        for (const auto& d : *list)
                            if (one.pitch.deviations.size() < 16) one.pitch.deviations.push_back (juce::jlimit (-1200.0, 1200.0, (double) d));
                    if (one.pitch.way == PlayPitch::fixedChannels && one.pitch.deviations.empty()) one.pitch.deviations = { 0.0 };
                    one.leadByHand = asKept.hasProperty ("lead");
                    if (one.leadByHand) one.pitch.lead = juce::jlimit (0.0, 200.0, (double) asKept.getProperty ("lead", 0.0));
                }
                const auto soundsKept = kept.getProperty ("sounds", juce::var());       // stage 8c.2 (kept in a variable: its array is read below)
                if (const auto* list = soundsKept.getArray())
                    for (const auto& entry : *list)
                    {
                        const auto soundName = entry.getProperty ("name", "").toString().trim(), sends = entry.getProperty ("sends", "").toString().trim();
                        if (soundName.isNotEmpty() && ! midi::commandsFrom (sends).empty()) one.sounds.list.push_back ({ soundName, sends });
                    }
                one.sounds.lead = juce::jlimit (0.0, 200.0, (double) kept.getProperty ("soundLead", 10.0));
                const auto routesKept = kept.getProperty ("routes", juce::var());       // stage 8c.1 (kept in a variable: its array is read below)
                if (const auto* list = routesKept.getArray())
                    for (const auto& r : *list)
                    {
                        PlayRoute route;
                        route.slot = (int) r.getProperty ("slot", 0);
                        const auto goesTo = r.getProperty ("goesTo", "nothing").toString();
                        route.kind = goesTo == "controller" ? PlayRoute::controller : goesTo == "pressure" ? PlayRoute::pressure : goesTo == "dial" ? PlayRoute::dial : PlayRoute::nothing;
                        route.dialId = r.getProperty ("dial", "").toString();                   // stage 8c.3
                        route.dialName = r.getProperty ("dialName", "").toString();
                        if (route.kind == PlayRoute::dial && route.dialId.isEmpty()) route.kind = PlayRoute::nothing;
                        route.number = juce::jlimit (0, 127, (int) r.getProperty ("number", 1));
                        route.from = juce::jlimit (0.0, 127.0, (double) r.getProperty ("from", 0.0));
                        route.to = juce::jlimit (0.0, 127.0, (double) r.getProperty ("to", 127.0));
                        if (route.kind == PlayRoute::dial) { route.from = juce::jmin (100.0, route.from); route.to = juce::jmin (100.0, route.to); }
                        if (route.slot >= 2 && route.slot <= slots::Plan::lastSlot && ! (route.kind == PlayRoute::controller && midi::isReservedController (route.number)))
                            one.routes.push_back (route);
                    }
            }
            if (one.engine == slots::VoiceEngine::open)         // stage 15c
                if (const auto osc = kept.getProperty ("osc", juce::var()); osc.getDynamicObject() != nullptr)
                {
                    one.open.host = osc.getProperty ("host", "").toString().trim();
                    one.open.port = (int) osc.getProperty ("port", 0);
                    if (one.open.host.isEmpty() || one.open.host.containsAnyOf (" \t/\\\"") || one.open.port < 1 || one.open.port > 65535) { one.open.host.clear(); one.open.port = 0; }
                    const auto address = osc.getProperty ("address", "").toString().trim();
                    if (address.isNotEmpty() && ! address.containsAnyOf (" \t\r\n")) one.open.address = address;
                    one.open.delay = juce::jlimit (-100.0, 5000.0, (double) osc.getProperty ("delay", 0.0));
                    one.open.voice = juce::jlimit (0, 999, (int) osc.getProperty ("voice", 0));
                    one.open.channel = juce::jlimit (1, 16, (int) osc.getProperty ("channel", 7));
                    // Stage 15d: what else its patch hears. (A project from before says nothing: the transport, the
                    // playhead every 100 ms, no streams.)
                    one.open.transport = (bool) osc.getProperty ("transport", true);
                    const double playhead = (double) osc.getProperty ("playhead", 100.0);
                    one.open.playheadEvery = playhead <= 0.0 ? 0.0 : juce::jlimit (10.0, 10000.0, playhead);
                    one.open.streamSlots = 0;
                    if (const auto* stream = osc.getProperty ("stream", juce::var()).getArray())
                        for (const auto& number : *stream)
                            if ((int) number >= 1 && (int) number <= slots::Plan::lastSlot) one.open.streamSlots |= 1u << (int) number;
                    one.open.streamEvery = juce::jlimit (5.0, 1000.0, (double) osc.getProperty ("streamEvery", 10.0));
                    const auto streamAddress = osc.getProperty ("streamAddress", "").toString().trim();
                    if (streamAddress.isNotEmpty() && ! streamAddress.containsAnyOf (" \t\r\n")) one.open.streamAddress = streamAddress;
                }
            if (one.name.isNotEmpty() && one.engine != slots::VoiceEngine::conTimbre && result.ownInstrument (one.name, one.engine) == nullptr)
                result.ownInstruments.push_back (one);
        }
    // Stage 7b: which instruments were set by hand. (A project from before does not say: see after its snippets are read.)
    const bool hasByHand = object->hasProperty ("instrumentsByHand");
    if (const auto* marked = object->getProperty ("instrumentsByHand").getArray())
        for (const auto& mark : *marked) result.byHand.add (mark.toString());
    // Stage 7e: the conTimbre instruments addressed by pitch, and the ePlayer's address.
    if (const auto* listed = object->getProperty ("voicesByPitch").getArray())
        for (const auto& name : *listed)
            if (name.toString().trim().isNotEmpty()) result.byPitchNames.addIfNotAlreadyThere (name.toString().trim());
    if (const auto player = object->getProperty ("ePlayer"); player.getDynamicObject() != nullptr)
    {
        result.playerHost = player.getProperty ("host", "").toString().trim();
        result.playerPort = (int) player.getProperty ("port", 0);
        if (result.playerHost.isEmpty() || result.playerPort < 1 || result.playerPort > 65535) { result.playerHost.clear(); result.playerPort = 0; }
    }
    if (const auto* former = object->getProperty ("formerVoices").getArray())
        for (const auto& one : *former)
            if (const auto name = one.getProperty ("name", "").toString().trim(); name.isNotEmpty() && (int) one.getProperty ("number", 0) > 0)
                result.formerNumbers[name] = (int) one.getProperty ("number", 0);
    juce::StringArray listedBefore = result.voices;
    std::vector<OwnInstrument> ownBefore = result.ownInstruments;
    result.plan.fromVar (object->getProperty ("slots"));        // stage 4e.1: the slots added for the open type
    result.lastImportPlan.fromVar (object->getProperty ("importLast"));     // stage 4e.9
    if (const auto* presets = object->getProperty ("importPresets").getArray())
        for (const auto& kept : *presets)
        {
            transfer::ImportPlan preset;
            preset.fromVar (kept);
            if (preset.name.isNotEmpty()) result.importPresets.push_back (preset);
        }
    result.exportPlan.fromVar (object->getProperty ("export"));    // stage 4e.8: the ranges curves were last exported in
    result.levels.fromVar (object->getProperty ("dynamicLevels")); // stage 4e.7: velocities of the dynamic marks that differ from the standard ones

    // The library in its order; then whatever lies in Snippets without being listed (nothing gets lost by a damaged list).
    juce::StringArray ids;
    if (auto* listed = object->getProperty ("snippets").getArray())
        for (const auto& v : *listed) ids.addIfNotAlreadyThere (v.toString());
    for (const auto& found : f.getChildFile ("Snippets").findChildFiles (juce::File::findFiles, false, "*.json"))
        if (! found.getFileName().endsWith (".surface.json")        // (what a container holds lies beside its snippet's own file)
            && ! found.getFileName().endsWith (".sources.json")     // (stage 14a: and so does where a render's notes came from)
            && ! ids.contains (found.getFileNameWithoutExtension()))
        {
            ids.add (found.getFileNameWithoutExtension());
            remarks.add ("A snippet that was not in the project's list was put back at the end: " + found.getFileName());
        }

    bool repairedInfos = false;
    for (const auto& id : ids)
    {
        juce::var parsedInfo;
        bool infoRepaired = false;
        parseProjectText (result.infoFile (id).loadFileAsString(), parsedInfo, &infoRepaired);       // (what cannot be read is told below)
        repairedInfos = repairedInfos || infoRepaired;
        auto* info = parsedInfo.getDynamicObject();
        if (info == nullptr || ! info->hasProperty ("maket-snippet"))
        {
            remarks.add ("A snippet of the project's list has no readable file and is left out: " + id);
            continue;
        }
        SnippetInfo s;
        s.id = id;
        s.kind = info->getProperty ("kind").toString();
        s.name = cleanName (info->getProperty ("name").toString());
        s.added = info->getProperty ("added").toString();
        s.edited = (bool) info->getProperty ("edited");
        s.musical = (bool) info->getProperty ("musicalTime");                   // stage 11e
        s.quantizedFrom = info->getProperty ("quantizedFrom").toString();
        if (info->hasProperty ("proportions")) s.proportions = info->getProperty ("proportions");      // stage 13a.2
        if (info->hasProperty ("import")) s.importPlan = info->getProperty ("import");      // stage 4e.9
        if (auto* listed = info->getProperty ("engines").getArray())
            for (const auto& e : *listed) s.engines.add (e.toString());
        if (auto* listed = info->getProperty ("instruments").getArray())         // stage 7b
            for (const auto& e : *listed) s.instruments.add (e.toString());
        if (auto* listed = info->getProperty ("openMusicScales").getArray())     // stage 10b
            for (const auto& e : *listed) s.omGrids.add (e.toString());
        if (auto* source = info->getProperty ("source").getDynamicObject())
        {
            s.sourcePath = source->getProperty ("path").toString();
            s.sourceItem = source->getProperty ("item").toString();          // stage 10d
            s.sourceModified = (juce::int64) source->getProperty ("modified");
            s.sourceRate = (double) source->getProperty ("sampleRate");
        }
        if (auto* pairs = info->getProperty ("overview").getArray())
            for (const auto& v : *pairs) s.overview.push_back ((float) (double) v);
        if (s.kind == "audio")
        {
            SoundFacts facts;
            if (readSoundFacts (result.soundFile (id), facts).wasOk()) { s.channels = facts.channels; s.length = facts.lengthMs; }
            else remarks.add ("The sound of \"" + s.name + "\" could not be read (" + result.soundFile (id).getFileName() + ").");
        }
        if (s.kind == "notes")
        {
            Roll roll;
            juce::StringArray rollRemarks;
            if (readBachRollFile (result.rollFile (id), roll, rollRemarks).wasOk())
            {
                result.measure (s, roll);
                if (! hasVoices) result.learnVoices (roll);
                else if (! hasInstruments) result.learnVoices (roll, false);
            }
            else
            {
                result.someUnread = true;       // (stage 7b: what it plays on is not known, so no instrument is taken away)
                remarks.add ("The notes of \"" + s.name + "\" could not be read (" + result.rollFile (id).getFileName() + ").");
            }
        }
        if (s.kind == "container")
        {
            // Stage 13e: what it holds; its links are fetched below, when all container snippets are read.
            Surface inside;
            // (What is kept as its text is how Maket writes it, so that a file that was only laid out otherwise is not written anew.)
            if (Surface::fromJson (result.containerFile (id).loadFileAsString(), inside).wasOk()) result.containerTexts[id] = inside.toJson();
            else remarks.add ("What the container \"" + s.name + "\" holds could not be read (" + result.containerFile (id).getFileName() + "); it is empty now.");
            result.containers[id] = std::move (inside);
        }
        result.snippets.push_back (std::move (s));
    }
    result.resolveContainers();                                                         // stage 13e
    result.folders.fromVar (object->getProperty ("folders"), result.snippetIds());      // stage 13d.1
    if (! hasByHand)
    {
        // Stage 7b, a project from before. What its lists held and no snippet uses was typed ahead or left over: Maket
        // cannot tell which, so it stays until it is taken away by hand. A level that was set is set by hand as well.
        // The instruments in use are Maket's to look after: they keep their numbers and follow their voices.
        for (const auto& name : listedBefore)
            if (name.isNotEmpty() && result.usesOf (name, slots::VoiceEngine::conTimbre) == 0) result.markByHand (name, slots::VoiceEngine::conTimbre);
        for (const auto& one : ownBefore)
            if (one.level > noLevel + 1.0 || result.usesOf (one.name, one.engine) == 0) result.markByHand (one.name, one.engine);
    }
    if (! hasVoices || ! hasInstruments || ! hasByHand) result.writeProjectFile();     // the lists just made are kept (should this fail, they are made again next time)
    if (repaired || repairedInfos)
    {
        // The fault of 20 Dec 2026: the import choices named a voice without a name, and the file could not be read
        // back. It is read with that entry mended and written anew, so that it opens as any project from now on.
        if (repaired)
        {
            file.copyFileTo (f.getChildFile ("project before repair.json"));
            result.writeProjectFile();
        }
        for (const auto& s : result.snippets) result.writeInfo (s);
        remarks.add ("This project was written by an earlier Maket in a way that could not be read back (a voice without a name in the import choices). "
                     "It is repaired; nothing of its snippets was lost.");
    }
    return juce::Result::ok();
}

void Project::addVoicesOf (const Roll& roll, juce::StringArray& list)
{
    // The instruments of the roll's conTimbre voices that are not there yet, at the end. (A voice that plays on the
    // synth or not at all needs no number on the ePlayer.) Since stage 7h this holds for a project's first roll too:
    // its conTimbre voices count 1, 2, 3 in their order. Before, a first roll's voices were listed by their place
    // among all its voices (Joost, 13 Dec 2026: counted for new projects; a project that has its list keeps it).
    const auto engines = playing::defaultEngines (roll);
    for (size_t i = 0; i < roll.voices.size() && i < engines.size(); ++i)
    {
        const auto name = roll.voices[i].playsOn();
        if (engines[i] == playing::VoiceEngine::conTimbre && name.isNotEmpty() && ! list.contains (name)) list.add (name);
    }
}

void Project::learnVoices (const Roll& roll, bool conTimbreToo)
{
    if (conTimbreToo)
    {
        // (Stage 7b: as `addVoicesOf`, but an instrument that was there before gets its number back.)
        const auto guessed = playing::defaultEngines (roll);
        for (size_t i = 0; i < roll.voices.size() && i < guessed.size(); ++i)
            if (guessed[i] == playing::VoiceEngine::conTimbre) placeVoice (roll.voices[i].playsOn());
    }
    // Stage 7a: the voices that sound inside Maket, or not yet at all, get an instrument of their own kind.
    const auto engines = slots::enginesOf (roll);
    for (size_t i = 0; i < roll.voices.size() && i < engines.size(); ++i)
    {
        const auto name = roll.voices[i].playsOn();
        if (engines[i] == slots::VoiceEngine::conTimbre || name.isEmpty() || ownInstrument (name, engines[i]) != nullptr) continue;
        OwnInstrument one;
        one.name = name;
        one.engine = engines[i];
        ownInstruments.push_back (one);
    }
}

Project::OwnInstrument* Project::ownInstrument (const juce::String& name, slots::VoiceEngine engine)
{
    for (auto& one : ownInstruments)
        if (one.engine == engine && one.name == name.trim()) return &one;
    return nullptr;
}

std::vector<Project::Instrument> Project::getInstruments() const
{
    std::vector<Instrument> list;
    for (int i = 0; i < voices.size(); ++i)
        if (voices[i].isNotEmpty())
        {
            Instrument listed;
            listed.name = voices[i];
            listed.engine = slots::VoiceEngine::conTimbre;
            listed.number = i + 1;
            listed.byPitch = byPitchNames.contains (voices[i]);
            list.push_back (std::move (listed));
        }
    auto others = ownInstruments;
    std::stable_sort (others.begin(), others.end(), [] (const OwnInstrument& a, const OwnInstrument& b) { return a.name.compareNatural (b.name) < 0; });
    for (const auto& one : others)
    {
        Instrument listed;
        listed.name = one.name;
        listed.engine = one.engine;
        listed.level = one.level;
        listed.port = one.port;
        listed.channel = one.channel;
        listed.plugin = one.plugin;
        listed.pluginFormat = one.pluginFormat;
        listed.pluginDescription = one.pluginDescription;
        listed.pluginOf = one.pluginOf;
        listed.routes = one.routes;                 // stage 8c.1
        listed.sounds = one.sounds;                 // stage 8c.2
        listed.pitch = one.pitch;                   // stage 8b.1
        listed.leadByHand = one.leadByHand;
        listed.open = one.open;                     // stage 15c
        listed.open.voice = openVoiceOf (one);
        if (one.engine == slots::VoiceEngine::midi)
        {
            const auto through = throughOf (one);
            if (! one.leadByHand) listed.pitch.lead = midi::isPluginPort (through) ? bendLeadInPlugin : bendLeadOnPort;
            if (through.isNotEmpty())
                for (const auto& other : ownInstruments)
                    if (other.engine == slots::VoiceEngine::midi && other.name != one.name && throughOf (other) == through
                        && other.channel <= one.channel + one.pitch.numChannels() - 1 && one.channel <= other.channel + other.pitch.numChannels() - 1
                        && (one.pitch.numChannels() > 1 || other.pitch.numChannels() > 1))
                        { listed.overlaps = other.name; break; }
        }
        list.push_back (std::move (listed));
    }
    for (auto& instrument : list)
    {
        for (const auto& snippet : snippets)
        {
            int here = 0;
            for (int i = 0; i < snippet.voiceNames.size(); ++i)
                here += snippet.voiceNames[i] == instrument.name && snippet.voiceEngines[i] == slots::engineId (instrument.engine) ? 1 : 0;
            instrument.usedBy += here > 0 ? 1 : 0;
            instrument.voices += here;
        }
        instrument.byHand = isByHand (instrument.name, instrument.engine);
    }
    return list;
}

juce::Result Project::addInstrument (const juce::String& given, slots::VoiceEngine engine, int number)
{
    if (! isOpen()) return juce::Result::fail ("No project is open.");
    const auto name = given.trim();
    if (name.isEmpty()) return juce::Result::fail ("An instrument needs a name.");
    if (engine == slots::VoiceEngine::conTimbre)
    {
        if (voices.contains (name)) return juce::Result::fail ("There is an instrument \"" + name + "\" on conTimbre already (voice" + juce::String (voices.indexOf (name) + 1) + ").");
        if (number < 0 || number > 999) return juce::Result::fail ("The ePlayer's voice is a number from 1 to 999.");
        if (number == 0)
        {
            number = 1;
            while (number <= voices.size() && voices[number - 1].isNotEmpty()) ++number;
        }
        else if (number <= voices.size() && voices[number - 1].isNotEmpty())
            return juce::Result::fail ("voice" + juce::String (number) + " is taken by \"" + voices[number - 1] + "\".");
        while (voices.size() < number) voices.add ({});
        voices.set (number - 1, name);
    }
    else
    {
        if (ownInstrument (name, engine) != nullptr) return juce::Result::fail ("There is an instrument \"" + name + "\" on that engine already.");
        OwnInstrument one;
        one.name = name;
        one.engine = engine;
        ownInstruments.push_back (one);
    }
    markByHand (name, engine);
    return writeProjectFile();
}

juce::Result Project::removeInstrument (const juce::String& name, slots::VoiceEngine engine)
{
    if (! isOpen()) return juce::Result::fail ("No project is open.");
    if (engine == slots::VoiceEngine::conTimbre)
    {
        const int at = voices.indexOf (name.trim());
        if (at < 0 || name.trim().isEmpty()) return juce::Result::fail ("There is no such instrument.");
        formerNumbers[name.trim()] = at + 1;    // (stage 7b: a voice that still names it gets this number again at its snippet's next change)
        byPitchNames.removeString (name.trim());
        voices.set (at, {});                    // its number is passed over; the others keep theirs
        while (voices.size() > 0 && voices[voices.size() - 1].isEmpty()) voices.remove (voices.size() - 1);
    }
    else
    {
        const auto* one = ownInstrument (name, engine);
        if (one == nullptr) return juce::Result::fail ("There is no such instrument.");
        if (one->plugin.isNotEmpty())           // stage 8a: its plugin's settings go with it, and those who played through it lose it
        {
            pluginStateFile (one->name).deleteFile();
            if (engine == slots::VoiceEngine::midi) dropSharersOf (one->name);
        }
        ownInstruments.erase (ownInstruments.begin() + (one - ownInstruments.data()));
    }
    byHand.removeString (handKey (name, engine));
    return writeProjectFile();
}

juce::Result Project::renameInstrument (const juce::String& name, slots::VoiceEngine engine, const juce::String& given)
{
    if (! isOpen()) return juce::Result::fail ("No project is open.");
    const auto newName = given.trim();
    if (newName.isEmpty()) return juce::Result::fail ("An instrument needs a name.");
    if (newName == name.trim()) return juce::Result::ok();
    if (engine == slots::VoiceEngine::conTimbre)
    {
        const int at = voices.indexOf (name.trim());
        if (at < 0 || name.trim().isEmpty()) return juce::Result::fail ("There is no such instrument.");
        if (voices.contains (newName)) return juce::Result::fail ("There is an instrument \"" + newName + "\" on conTimbre already.");
        voices.set (at, newName);
    }
    else
    {
        auto* one = ownInstrument (name, engine);
        if (one == nullptr) return juce::Result::fail ("There is no such instrument.");
        if (ownInstrument (newName, engine) != nullptr) return juce::Result::fail ("There is an instrument \"" + newName + "\" on that engine already.");
        if (one->plugin.isNotEmpty() && pluginStateFile (one->name).existsAsFile())    // stage 8a: its plugin's settings follow the name
        {
            pluginStateFile (newName).deleteFile();
            pluginStateFile (one->name).moveFileTo (pluginStateFile (newName));
        }
        if (engine == slots::VoiceEngine::midi)             // stage 8a.1: those who play through its plugin follow the name
            for (auto& other : ownInstruments)
                if (other.engine == slots::VoiceEngine::midi && other.pluginOf == one->name) other.pluginOf = newName;
        one->name = newName;
    }
    byHand.removeString (handKey (name, engine));
    markByHand (newName, engine);
    if (engine == slots::VoiceEngine::conTimbre && byPitchNames.contains (name.trim()))        // stage 7e: its way of addressing goes with it
    {
        byPitchNames.removeString (name.trim());
        byPitchNames.addIfNotAlreadyThere (newName);
    }
    // Stage 7b: the voices that played on it play on it still. What a voice plays on is kept with its snippet, not
    // in the snippet's notes, so no roll is written again.
    const auto id = slots::engineId (engine);
    for (auto& snippet : snippets)
    {
        bool any = false;
        for (int i = 0; i < snippet.voiceNames.size(); ++i)
            if (snippet.voiceNames[i] == name.trim() && snippet.voiceEngines[i] == id)
            {
                while (snippet.instruments.size() < snippet.voiceNames.size()) snippet.instruments.add ({});
                snippet.instruments.set (i, newName);
                snippet.voiceNames.set (i, newName);
                any = true;
            }
        if (any)
            if (const auto kept = writeInfo (snippet); kept.failed()) return kept;
    }
    return writeProjectFile();
}

juce::Result Project::setInstrumentNumber (const juce::String& name, int number)
{
    if (! isOpen()) return juce::Result::fail ("No project is open.");
    const int at = voices.indexOf (name.trim());
    if (at < 0 || name.trim().isEmpty()) return juce::Result::fail ("There is no such instrument on conTimbre.");
    if (number < 1 || number > 999) return juce::Result::fail ("The ePlayer's voice is a number from 1 to 999.");
    if (number == at + 1) return juce::Result::ok();
    if (number <= voices.size() && voices[number - 1].isNotEmpty())
        return juce::Result::fail ("voice" + juce::String (number) + " is taken by \"" + voices[number - 1] + "\". Give that one another number first.");
    while (voices.size() < number) voices.add ({});
    voices.set (number - 1, name.trim());
    voices.set (at, {});
    while (voices.size() > 0 && voices[voices.size() - 1].isEmpty()) voices.remove (voices.size() - 1);
    markByHand (name, slots::VoiceEngine::conTimbre);
    return writeProjectFile();
}

juce::Result Project::setInstrumentLevel (const juce::String& name, slots::VoiceEngine engine, double dB)
{
    if (! isOpen()) return juce::Result::fail ("No project is open.");
    auto* one = ownInstrument (name, engine);
    const bool withPlugin = engine == slots::VoiceEngine::midi && one != nullptr && one->plugin.isNotEmpty();       // stage 8a
    if (engine != slots::VoiceEngine::synth && engine != slots::VoiceEngine::soundfont && ! withPlugin)
        return juce::Result::fail ("A level can be set for an instrument on the synth, on a soundfont, or with a plugin.");
    if (one == nullptr) return juce::Result::fail ("There is no such instrument.");
    if (dB > noLevel + 1.0 && (dB < -60.0 || dB > 12.0)) return juce::Result::fail ("A level lies between -60 and +12 dB.");
    one->level = dB > noLevel + 1.0 ? dB : noLevel;
    markByHand (name, engine);
    return writeProjectFile();
}

juce::Result Project::setInstrumentByPitch (const juce::String& given, bool byPitch)
{
    const auto name = given.trim();
    if (name.isEmpty() || ! voices.contains (name)) return juce::Result::fail ("There is no such instrument on conTimbre.");
    if (byPitch) byPitchNames.addIfNotAlreadyThere (name);
    else byPitchNames.removeString (name);
    markByHand (name, slots::VoiceEngine::conTimbre);
    return writeProjectFile();
}

juce::Result Project::setPlayerAddress (const juce::String& givenHost, int port)
{
    const auto host = givenHost.trim();
    if (host.isEmpty() || host.containsAnyOf (" \t/\\\"")) return juce::Result::fail ("The host is a name or an address without spaces, such as 127.0.0.1.");
    if (port < 1 || port > 65535) return juce::Result::fail ("The port is a number from 1 to 65535.");
    playerHost = host;
    playerPort = port;
    return writeProjectFile();
}

bool Project::isByHand (const juce::String& name, slots::VoiceEngine engine) const     { return byHand.contains (handKey (name, engine)); }

int Project::usesOf (const juce::String& name, slots::VoiceEngine engine) const
{
    int uses = 0;
    const auto id = slots::engineId (engine);
    for (const auto& snippet : snippets)
        for (int i = 0; i < snippet.voiceNames.size(); ++i)
            uses += snippet.voiceNames[i] == name.trim() && snippet.voiceEngines[i] == id ? 1 : 0;
    return uses;
}

void Project::placeVoice (const juce::String& given)
{
    const auto name = given.trim();
    if (name.isEmpty() || voices.contains (name)) return;
    // An instrument that was in the list before, and went because nothing used it: its old number, when that is free
    // still. The ePlayer's orchestra is set up by number, so a voice that comes back should find its sound.
    if (const auto former = formerNumbers.find (name); former != formerNumbers.end())
    {
        const int at = former->second - 1;
        formerNumbers.erase (former);
        if (at >= 0 && at < 999 && (at >= voices.size() || voices[at].isEmpty()))
        {
            while (voices.size() <= at) voices.add ({});
            voices.set (at, name);
            return;
        }
    }
    voices.add (name);                  // a new one: at the end, after every number that is or was in use
}

bool Project::dropUnused()
{
    if (someUnread) return false;
    bool changed = false;
    for (int i = 0; i < voices.size(); ++i)
        if (voices[i].isNotEmpty() && ! isByHand (voices[i], slots::VoiceEngine::conTimbre) && usesOf (voices[i], slots::VoiceEngine::conTimbre) == 0)
        {
            formerNumbers[voices[i]] = i + 1;
            voices.set (i, {});
            changed = true;
        }
    while (voices.size() > 0 && voices[voices.size() - 1].isEmpty()) voices.remove (voices.size() - 1);
    for (size_t i = ownInstruments.size(); i-- > 0;)
        if (! isByHand (ownInstruments[i].name, ownInstruments[i].engine) && usesOf (ownInstruments[i].name, ownInstruments[i].engine) == 0)
        {
            ownInstruments.erase (ownInstruments.begin() + (std::ptrdiff_t) i);
            changed = true;
        }
    return changed;
}

bool Project::hasInstrument (const juce::String& name, slots::VoiceEngine engine) const
{
    if (name.trim().isEmpty()) return false;
    if (engine == slots::VoiceEngine::conTimbre) return voices.contains (name.trim());
    for (const auto& one : ownInstruments)
        if (one.name == name.trim() && one.engine == engine) return true;
    return false;
}

juce::String Project::instrumentAfterRename (const juce::String& playedOn, slots::VoiceEngine engine, const juce::String& given) const
{
    const auto was = playedOn.trim(), newName = given.trim();
    if (was.isEmpty() || newName.isEmpty() || was == newName) return {};
    if (hasInstrument (newName, engine)) return {};                 // the name of an instrument: the voice plays on that one
    if (! hasInstrument (was, engine)) return {};
    if (isByHand (was, engine) || usesOf (was, engine) > 1) return was;      // shared, or set by hand: the voice keeps it
    return {};                                                      // its own, made by Maket: it takes the new name when the snippet is kept
}

int Project::openVoiceOf (const OwnInstrument& wanted) const
{
    if (wanted.open.voice > 0) return wanted.open.voice;
    // Those without a number, in the order they came, get the numbers no instrument has.
    int next = 0;
    for (const auto& one : ownInstruments)
    {
        if (one.engine != slots::VoiceEngine::open || one.open.voice > 0) continue;
        for (;;)
        {
            ++next;
            bool taken = false;
            for (const auto& other : ownInstruments) taken = taken || (other.engine == slots::VoiceEngine::open && other.open.voice == next);
            if (! taken) break;
        }
        if (&one == &wanted || (one.name == wanted.name && one.engine == wanted.engine)) return next;
    }
    return juce::jmax (1, next);
}

juce::Result Project::setInstrumentOpen (const juce::String& name, const PlayOpen& given)
{
    if (! isOpen()) return juce::Result::fail ("No project is open.");
    auto* one = ownInstrument (name, slots::VoiceEngine::open);
    if (one == nullptr) return juce::Result::fail ("There is no such instrument on the open engine.");
    auto to = given;
    to.host = to.host.trim();
    to.address = to.address.trim();
    if (to.address.isEmpty()) to.address = PlayOpen().address;
    if (to.host.isEmpty() || to.host.containsAnyOf (" \t/\\\"")) return juce::Result::fail ("The host is a name or an address without spaces, such as 127.0.0.1.");
    if (to.port < 1 || to.port > 65535) return juce::Result::fail ("The port is a number from 1 to 65535.");
    if (to.address.containsAnyOf (" \t\r\n")) return juce::Result::fail ("The address of the message is one word without spaces, such as /maket/note.");
    if (to.voice < 1 || to.voice > 999) return juce::Result::fail ("The voice number is a number from 1 to 999.");
    if (to.channel < 1 || to.channel > 16) return juce::Result::fail ("The channel is a number from 1 to 16.");
    if (! (to.delay >= -100.0 && to.delay <= 5000.0)) return juce::Result::fail ("The delay is a number of milliseconds from -100 to 5000.");
    // Stage 15d.
    to.streamAddress = to.streamAddress.trim();
    if (to.streamAddress.isEmpty()) to.streamAddress = PlayOpen().streamAddress;
    if (to.streamAddress.containsAnyOf (" \t\r\n")) return juce::Result::fail ("The address of a stream's values is one word without spaces, such as /maket/slot.");
    if (to.streamAddress == to.address) return juce::Result::fail ("The values of a stream need an address other than the notes' (" + to.address + ").");
    if (! (juce::approximatelyEqual (to.playheadEvery, 0.0) || (to.playheadEvery >= 10.0 && to.playheadEvery <= 10000.0)))
        return juce::Result::fail ("The playhead's place is sent every 10 to 10000 ms, or not at all (0).");
    if (! (to.streamEvery >= 5.0 && to.streamEvery <= 1000.0)) return juce::Result::fail ("A stream has a value every 5 to 1000 ms.");
    for (int number = 0; number < 32; ++number)
    {
        if ((to.streamSlots & (1u << number)) == 0) continue;
        const auto* planned = plan.slot (number);
        if (planned == nullptr) return juce::Result::fail ("There is no slot " + juce::String (number) + ": the slots have the numbers 1 to " + juce::String (slots::Plan::lastSlot) + ".");
        if (planned->kind != "function") return juce::Result::fail ("Slot " + juce::String (number) + " (" + planned->name + ") holds no curve: only a curve can go as a stream of values.");
    }
    one->open = to;
    markByHand (name, slots::VoiceEngine::open);
    return writeProjectFile();
}

juce::Result Project::clearInstrumentOpen (const juce::String& name)
{
    if (! isOpen()) return juce::Result::fail ("No project is open.");
    auto* one = ownInstrument (name, slots::VoiceEngine::open);
    if (one == nullptr) return juce::Result::fail ("There is no such instrument on the open engine.");
    one->open.host.clear();
    one->open.port = 0;
    return writeProjectFile();
}

std::map<juce::String, PlayOpen> Project::openDestinations() const
{
    std::map<juce::String, PlayOpen> destinations;
    for (const auto& one : ownInstruments)
    {
        if (one.engine != slots::VoiceEngine::open || ! one.open.isSet()) continue;
        auto to = one.open;
        to.voice = openVoiceOf (one);
        destinations[one.name] = to;
    }
    return destinations;
}

juce::Result Project::setInstrumentPort (const juce::String& name, const juce::String& port, int channel)
{
    if (! isOpen()) return juce::Result::fail ("No project is open.");
    auto* one = ownInstrument (name, slots::VoiceEngine::midi);
    if (one == nullptr) return juce::Result::fail ("There is no such instrument on VSTi/MIDI.");
    if (channel < 1 || channel > 16) return juce::Result::fail ("A MIDI channel is a number from 1 to 16.");
    one->port = port.trim();
    one->channel = channel;
    if (one->port.isNotEmpty() && one->plugin.isNotEmpty())         // stage 8a: a port in place of the plugin
    {
        pluginStateFile (one->name).deleteFile();
        one->plugin.clear(); one->pluginFormat.clear(); one->pluginDescription.clear();
        one->level = noLevel;
        dropSharersOf (one->name);
    }
    if (one->port.isNotEmpty()) one->pluginOf.clear();              // stage 8a.1: a port in place of another's plugin
    markByHand (name, slots::VoiceEngine::midi);
    return writeProjectFile();
}

void Project::dropSharersOf (const juce::String& owner)
{
    for (auto& other : ownInstruments)
        if (other.engine == slots::VoiceEngine::midi && other.pluginOf == owner) other.pluginOf.clear();
}

juce::Result Project::setInstrumentChannel (const juce::String& name, int channel)
{
    if (! isOpen()) return juce::Result::fail ("No project is open.");
    auto* one = ownInstrument (name, slots::VoiceEngine::midi);
    if (one == nullptr) return juce::Result::fail ("There is no such instrument on VSTi/MIDI.");
    if (channel < 1 || channel > 16) return juce::Result::fail ("A MIDI channel is a number from 1 to 16.");
    if (channel + one->pitch.numChannels() - 1 > 16)        // stage 8b.1
        return juce::Result::fail ("\"" + one->name + "\" uses " + juce::String (one->pitch.numChannels()) + " channels in a row: its first channel can be " + juce::String (17 - one->pitch.numChannels()) + " at most.");
    one->channel = channel;
    markByHand (name, slots::VoiceEngine::midi);
    return writeProjectFile();
}

juce::String Project::throughOf (const OwnInstrument& one) const
{
    if (one.engine != slots::VoiceEngine::midi) return {};
    if (one.plugin.isNotEmpty()) return midi::pluginPort (one.name);
    if (one.port.isNotEmpty()) return one.port;
    if (one.pluginOf.isNotEmpty())
        for (const auto& owner : ownInstruments)
            if (owner.engine == slots::VoiceEngine::midi && owner.name == one.pluginOf && owner.plugin.isNotEmpty())
                return midi::pluginPort (owner.name);
    return {};
}

juce::Result Project::setInstrumentPitch (const juce::String& name, const PlayPitch& pitch, bool leadByHand)
{
    if (! isOpen()) return juce::Result::fail ("No project is open.");
    auto* one = ownInstrument (name, slots::VoiceEngine::midi);
    if (one == nullptr) return juce::Result::fail ("There is no such instrument on VSTi/MIDI.");
    if (pitch.way < PlayPitch::nearestKey || pitch.way > PlayPitch::perDeviation) return juce::Result::fail ("There is no such way of getting the exact pitch.");
    if (pitch.way == PlayPitch::perDeviation)       // stage 8b.2
    {
        if (pitch.channels < 2 || pitch.channels > 16) return juce::Result::fail ("A row has 2 to 16 channels.");
        if (one->channel + pitch.channels - 1 > 16)
            return juce::Result::fail (juce::String (pitch.channels) + " channels from channel " + juce::String (one->channel) + " on run past channel 16: give \"" + one->name + "\" a lower first channel first.");
    }
    if (pitch.bendRange < 0.5 || pitch.bendRange > 96.0) return juce::Result::fail ("A bend range is from half a semitone to 96 semitones each way.");
    if (pitch.lead < 0.0 || pitch.lead > 200.0) return juce::Result::fail ("A bend can go 0 to 200 ms ahead of its note.");
    if (pitch.way == PlayPitch::fixedChannels)
    {
        if (pitch.deviations.empty() || pitch.deviations.size() > 16) return juce::Result::fail ("Fixed channels need 1 to 16 deviations, one for each channel.");
        for (double d : pitch.deviations)
            if (std::abs (d) > pitch.bendRange * 100.0 + 1.0e-6 && pitch.sendFixedBends)
                return juce::Result::fail ("A deviation of " + juce::String (d, 1) + " cents is more than the bend range of " + juce::String (pitch.bendRange, 1) + " semitones reaches.");
        if (one->channel + (int) pitch.deviations.size() - 1 > 16)
            return juce::Result::fail (juce::String ((int) pitch.deviations.size()) + " channels from channel " + juce::String (one->channel) + " on run past channel 16: give \"" + one->name + "\" a lower first channel first.");
    }
    if (pitch.way == PlayPitch::fromLane)
    {
        const auto lanes = plan.freeNumbers();
        if (std::find (lanes.begin(), lanes.end(), pitch.lane) == lanes.end())
            return juce::Result::fail ("Slot " + juce::String (pitch.lane) + " is not one of the lanes.");
    }
    one->pitch = pitch;
    one->leadByHand = leadByHand;
    markByHand (name, slots::VoiceEngine::midi);
    return writeProjectFile();
}

juce::Result Project::setInstrumentSound (const juce::String& name, const juce::String& sound, const juce::String& sends)
{
    if (! isOpen()) return juce::Result::fail ("No project is open.");
    auto* one = ownInstrument (name, slots::VoiceEngine::midi);
    if (one == nullptr) return juce::Result::fail ("There is no such instrument on VSTi/MIDI.");
    const auto wanted = sound.trim();
    if (wanted.isEmpty()) return juce::Result::fail ("A name is needed: what you write in slot 1, such as pizz.");
    if (wanted.containsAnyOf (",[]\"")) return juce::Result::fail ("A name has no commas, brackets or quotes.");
    juce::String why;
    if (! midi::commandsFrom (wanted).empty()) return juce::Result::fail ("\"" + wanted + "\" is itself something to send: choose a name that is not.");
    auto& list = one->sounds.list;
    const auto found = std::find_if (list.begin(), list.end(), [&wanted] (const std::pair<juce::String, juce::String>& entry) { return entry.first.equalsIgnoreCase (wanted); });
    if (sends.trim().isEmpty())
    {
        if (found == list.end()) return juce::Result::fail ("There is no \"" + wanted + "\" in the list of \"" + one->name + "\".");
        list.erase (found);
    }
    else
    {
        if (midi::commandsFrom (sends, &why).empty()) return juce::Result::fail (why);
        if (found != list.end()) *found = { wanted, sends.trim() };
        else                     list.push_back ({ wanted, sends.trim() });
    }
    markByHand (name, slots::VoiceEngine::midi);
    return writeProjectFile();
}

juce::Result Project::copyInstrumentSounds (const juce::String& name, const juce::String& from)
{
    if (! isOpen()) return juce::Result::fail ("No project is open.");
    auto* one = ownInstrument (name, slots::VoiceEngine::midi);
    const auto* other = ownInstrument (from, slots::VoiceEngine::midi);
    if (one == nullptr || other == nullptr || one == other) return juce::Result::fail ("A list is copied from one instrument on VSTi/MIDI to another.");
    one->sounds.list = other->sounds.list;
    markByHand (name, slots::VoiceEngine::midi);
    return writeProjectFile();
}

juce::Result Project::setInstrumentSoundLead (const juce::String& name, double ms)
{
    if (! isOpen()) return juce::Result::fail ("No project is open.");
    auto* one = ownInstrument (name, slots::VoiceEngine::midi);
    if (one == nullptr) return juce::Result::fail ("There is no such instrument on VSTi/MIDI.");
    if (ms < 0.0 || ms > 200.0) return juce::Result::fail ("What slot 1 sends can go 0 to 200 ms ahead of its note.");
    one->sounds.lead = ms;
    markByHand (name, slots::VoiceEngine::midi);
    return writeProjectFile();
}

juce::Result Project::setInstrumentRoute (const juce::String& name, const PlayRoute& route)
{
    if (! isOpen()) return juce::Result::fail ("No project is open.");
    auto* one = ownInstrument (name, slots::VoiceEngine::midi);
    if (one == nullptr) return juce::Result::fail ("There is no such instrument on VSTi/MIDI.");
    const auto lanes = plan.freeNumbers();
    if (route.slot != 2 && route.slot != 3 && std::find (lanes.begin(), lanes.end(), route.slot) == lanes.end())
        return juce::Result::fail ("Slot " + juce::String (route.slot) + " holds no curve: the curves are in slots 2 and 3 and in the lanes.");
    if (route.kind < PlayRoute::nothing || route.kind > PlayRoute::dial) return juce::Result::fail ("A curve goes to nothing, to a controller, to the channel's pressure or to a dial of the plugin.");
    if (route.kind == PlayRoute::dial)          // stage 8c.3
    {
        if (! midi::isPluginPort (throughOf (*one))) return juce::Result::fail ("\"" + one->name + "\" plays through no plugin: only a plugin has dials.");
        if (route.dialId.isEmpty()) return juce::Result::fail ("Which dial of the plugin?");
        if (route.from > 100.0 || route.to > 100.0) return juce::Result::fail ("For a dial, \"from\" and \"to\" are per cent of its travel: 0 to 100.");
    }
    if (route.kind == PlayRoute::controller)
    {
        if (route.number < 0 || route.number > 127) return juce::Result::fail ("A controller's number is from 0 to 127.");
        if (midi::isReservedController (route.number))
            return juce::Result::fail ("Controller " + juce::String (route.number) + " is not for a curve: 6, 38 and 96 to 101 carry the bend range, 120 to 127 are the channel's own commands.");
    }
    if (route.from < 0.0 || route.from > 127.0 || route.to < 0.0 || route.to > 127.0) return juce::Result::fail ("\"From\" and \"to\" are numbers from 0 to 127.");
    one->routes.erase (std::remove_if (one->routes.begin(), one->routes.end(), [&route] (const PlayRoute& had) { return had.slot == route.slot; }), one->routes.end());
    if (route != midi::ruleFor (route.slot)) one->routes.push_back (route);
    std::stable_sort (one->routes.begin(), one->routes.end(), [] (const PlayRoute& a, const PlayRoute& b) { return a.slot < b.slot; });
    markByHand (name, slots::VoiceEngine::midi);
    return writeProjectFile();
}

int Project::firstFreeChannel (const juce::String& name, int channels, const juce::String& owner) const
{
    juce::String through = owner.isNotEmpty() ? midi::pluginPort (owner) : juce::String();
    if (through.isEmpty())
        for (const auto& one : ownInstruments)
            if (one.engine == slots::VoiceEngine::midi && one.name == name.trim()) through = throughOf (one);
    bool used[18] = {};
    if (through.isNotEmpty())
        for (const auto& other : ownInstruments)
            if (other.engine == slots::VoiceEngine::midi && other.name != name.trim() && throughOf (other) == through)
                for (int ch = other.channel; ch < other.channel + other.pitch.numChannels() && ch <= 16; ++ch)
                    if (ch >= 1) used[ch] = true;
    const int wanted = juce::jlimit (1, 16, channels);
    for (int first = 1; first + wanted - 1 <= 16; ++first)
    {
        bool isFree = true;
        for (int ch = first; ch < first + wanted; ++ch) isFree = isFree && ! used[ch];
        if (isFree) return first;
    }
    return 0;
}

juce::Result Project::setInstrumentPluginOf (const juce::String& name, const juce::String& owner, int channel)
{
    if (! isOpen()) return juce::Result::fail ("No project is open.");
    auto* one = ownInstrument (name, slots::VoiceEngine::midi);
    if (one == nullptr) return juce::Result::fail ("There is no such instrument on VSTi/MIDI.");
    const auto* other = ownInstrument (owner, slots::VoiceEngine::midi);
    if (other == nullptr || other->plugin.isEmpty()) return juce::Result::fail ("\"" + owner + "\" has no plugin of its own to play through.");
    if (other == one) return juce::Result::fail ("An instrument cannot play through its own plugin as another's.");
    if (channel < 1 || channel > 16) return juce::Result::fail ("A MIDI channel is a number from 1 to 16.");
    if (one->plugin.isNotEmpty())           // its own plugin goes, and with it whoever played through that
    {
        pluginStateFile (one->name).deleteFile();
        one->plugin.clear(); one->pluginFormat.clear(); one->pluginDescription.clear();
        dropSharersOf (one->name);
    }
    one->level = noLevel;
    one->port.clear();
    one->pluginOf = other->name;
    one->channel = channel;
    markByHand (name, slots::VoiceEngine::midi);
    return writeProjectFile();
}

juce::File Project::pluginStateFile (const juce::String& instrumentName) const
{
    return pluginsFolder().getChildFile (juce::File::createLegalFileName (instrumentName.trim()) + ".state");
}

juce::Result Project::setInstrumentPlugin (const juce::String& name, const juce::String& plugin, const juce::String& format, const juce::String& description)
{
    if (! isOpen()) return juce::Result::fail ("No project is open.");
    auto* one = ownInstrument (name, slots::VoiceEngine::midi);
    if (one == nullptr) return juce::Result::fail ("There is no such instrument on VSTi/MIDI.");
    if (plugin.trim().isEmpty() || description.trim().isEmpty()) return juce::Result::fail ("No plugin was named.");
    // Another plugin: the settings of the one before are not this one's.
    if (one->pluginDescription != description) pluginStateFile (one->name).deleteFile();
    one->plugin = plugin.trim();
    one->pluginFormat = format.trim();
    one->pluginDescription = description;
    one->port.clear();
    one->pluginOf.clear();
    markByHand (name, slots::VoiceEngine::midi);
    return writeProjectFile();
}

juce::Result Project::clearInstrumentPlugin (const juce::String& name)
{
    if (! isOpen()) return juce::Result::fail ("No project is open.");
    auto* one = ownInstrument (name, slots::VoiceEngine::midi);
    if (one == nullptr) return juce::Result::fail ("There is no such instrument on VSTi/MIDI.");
    if (one->plugin.isNotEmpty())
    {
        pluginStateFile (one->name).deleteFile();
        dropSharersOf (one->name);
    }
    one->plugin.clear(); one->pluginFormat.clear(); one->pluginDescription.clear();
    one->pluginOf.clear();
    one->level = noLevel;
    return writeProjectFile();
}

std::map<juce::String, double> Project::pluginLevels() const
{
    std::map<juce::String, double> levelsSet;
    for (const auto& one : ownInstruments)
        if (one.engine == slots::VoiceEngine::midi && one.plugin.isNotEmpty() && one.level > noLevel + 1.0) levelsSet[one.name] = one.level;
    return levelsSet;
}

midi::Destinations Project::midiDestinations() const
{
    midi::Destinations destinations;
    for (const auto& one : ownInstruments)
    {
        if (one.engine != slots::VoiceEngine::midi) continue;
        // Stage 8a: a plugin of its own; 8a.1: its channel, or another instrument's plugin; 8d: a port.
        const auto through = throughOf (one);
        if (through.isEmpty()) continue;
        midi::Destination to;
        to.port = through;
        to.channel = one.channel;
        to.routes = one.routes;         // stage 8c.1
        to.sounds = one.sounds;         // stage 8c.2
        to.pitch = one.pitch;           // stage 8b.1
        // (The lead only where a note brings a bend of its own.)
        const bool bendsPerNote = one.pitch.way == PlayPitch::oneChannel || one.pitch.way == PlayPitch::fromLane || one.pitch.way == PlayPitch::perDeviation;
        if (! bendsPerNote)             to.pitch.lead = 0.0;
        else if (! one.leadByHand)      to.pitch.lead = midi::isPluginPort (through) ? bendLeadInPlugin : bendLeadOnPort;
        destinations[one.name] = to;
    }
    return destinations;
}

InstrumentLevels Project::instrumentLevels() const
{
    InstrumentLevels levelsSet;
    for (const auto& one : ownInstruments)
        if (one.level > noLevel + 1.0 && (one.engine == slots::VoiceEngine::synth || one.engine == slots::VoiceEngine::soundfont))
            levelsSet[levelKey (one.engine, one.name)] = one.level;
    return levelsSet;
}

juce::Result Project::setVoices (const juce::StringArray& names)
{
    if (! isOpen()) return juce::Result::fail ("No project is open.");
    voices.clear();
    for (const auto& n : names) voices.add (n.trim());
    while (voices.size() > 0 && voices[voices.size() - 1].isEmpty()) voices.remove (voices.size() - 1);
    return writeProjectFile();
}

int Project::voiceNumber (const juce::String& name) const
{
    const auto wanted = name.trim();
    if (wanted.isEmpty()) return 0;
    return voices.indexOf (wanted) + 1;         // (the first of that name, should the list hold it twice)
}

juce::Result Project::writeProjectFile() const
{
    auto* object = new juce::DynamicObject();
    const juce::var root (object);
    object->setProperty ("maket-project", 1);
    object->setProperty ("sampleRate", sampleRate);
    object->setProperty ("standardPitch", standardPitch);
    juce::Array<juce::var> ids;
    for (const auto& s : snippets) ids.add (s.id);
    object->setProperty ("snippets", ids);
    if (! folders.isEmpty()) object->setProperty ("folders", folders.toVar());      // stage 13d.1
    juce::Array<juce::var> names;
    for (const auto& v : voices) names.add (v);
    object->setProperty ("voices", names);
    juce::Array<juce::var> own;                 // stage 7a
    for (const auto& one : ownInstruments)
    {
        auto* kept = new juce::DynamicObject();
        kept->setProperty ("name", one.name);
        kept->setProperty ("engine", slots::engineId (one.engine));
        if (one.level > noLevel + 1.0) kept->setProperty ("level", one.level);
        if (one.engine == slots::VoiceEngine::open && one.open != OwnInstrument::openNotSet())     // stage 15c
        {
            auto* osc = new juce::DynamicObject();
            if (one.open.isSet()) { osc->setProperty ("host", one.open.host); osc->setProperty ("port", one.open.port); }
            osc->setProperty ("address", one.open.address);
            osc->setProperty ("delay", one.open.delay);
            if (one.open.voice > 0) osc->setProperty ("voice", one.open.voice);
            osc->setProperty ("channel", one.open.channel);
            // Stage 15d.
            osc->setProperty ("transport", one.open.transport);
            osc->setProperty ("playhead", one.open.playheadEvery);
            juce::Array<juce::var> stream;
            for (int number = 1; number <= slots::Plan::lastSlot; ++number)
                if (one.open.streams (number)) stream.add (number);
            osc->setProperty ("stream", stream);
            osc->setProperty ("streamEvery", one.open.streamEvery);
            osc->setProperty ("streamAddress", one.open.streamAddress);
            kept->setProperty ("osc", juce::var (osc));
        }
        if (one.engine == slots::VoiceEngine::midi && one.port.isNotEmpty())       // stage 8d
            kept->setProperty ("port", one.port);
        if (one.engine == slots::VoiceEngine::midi && one.pluginOf.isNotEmpty())   // stage 8a.1
            kept->setProperty ("pluginOf", one.pluginOf);
        // (Stage 8e: also while it has neither a port nor a plugin, so that the channel it was given is still there when it gets one.)
        if (one.engine == slots::VoiceEngine::midi && (one.port.isNotEmpty() || one.plugin.isNotEmpty() || one.pluginOf.isNotEmpty() || one.channel != 1))
            kept->setProperty ("channel", one.channel);
        if (one.engine == slots::VoiceEngine::midi && (one.pitch != PlayPitch() || one.leadByHand))       // stage 8b.1
        {
            auto* pitch = new juce::DynamicObject();
            pitch->setProperty ("way", one.pitch.way == PlayPitch::oneChannel ? "bend" : one.pitch.way == PlayPitch::fixedChannels ? "fixed" : one.pitch.way == PlayPitch::fromLane ? "lane"
                                      : one.pitch.way == PlayPitch::perDeviation ? "row" : "key");
            if (one.pitch.way == PlayPitch::perDeviation || one.pitch.channels != 4) pitch->setProperty ("channels", one.pitch.channels);       // stage 8b.2
            if (one.pitch.mpe) pitch->setProperty ("mpe", true);
            pitch->setProperty ("bendRange", one.pitch.bendRange);
            if (! one.pitch.sendBendRange) pitch->setProperty ("sendBendRange", false);
            if (one.leadByHand) pitch->setProperty ("lead", one.pitch.lead);
            if (! one.pitch.deviations.empty())
            {
                juce::Array<juce::var> deviations;
                for (double d : one.pitch.deviations) deviations.add (d);
                pitch->setProperty ("deviations", deviations);
            }
            if (! one.pitch.sendFixedBends) pitch->setProperty ("sendFixedBends", false);
            if (one.pitch.way == PlayPitch::fromLane || one.pitch.lane != 30) pitch->setProperty ("lane", one.pitch.lane);
            kept->setProperty ("pitch", juce::var (pitch));
        }
        if (one.engine == slots::VoiceEngine::midi && ! one.sounds.list.empty())   // stage 8c.2
        {
            juce::Array<juce::var> sounds;
            for (const auto& entry : one.sounds.list)
            {
                auto* e = new juce::DynamicObject();
                e->setProperty ("name", entry.first);
                e->setProperty ("sends", entry.second);
                sounds.add (juce::var (e));
            }
            kept->setProperty ("sounds", sounds);
        }
        if (one.engine == slots::VoiceEngine::midi && std::abs (one.sounds.lead - 10.0) > 1.0e-9) kept->setProperty ("soundLead", one.sounds.lead);
        if (one.engine == slots::VoiceEngine::midi && ! one.routes.empty())        // stage 8c.1
        {
            juce::Array<juce::var> routes;
            for (const auto& route : one.routes)
            {
                auto* r = new juce::DynamicObject();
                r->setProperty ("slot", route.slot);
                r->setProperty ("goesTo", route.kind == PlayRoute::controller ? "controller" : route.kind == PlayRoute::pressure ? "pressure" : route.kind == PlayRoute::dial ? "dial" : "nothing");
                if (route.kind == PlayRoute::controller) r->setProperty ("number", route.number);
                if (route.kind == PlayRoute::dial) { r->setProperty ("dial", route.dialId); r->setProperty ("dialName", route.dialName); }
                r->setProperty ("from", route.from);
                r->setProperty ("to", route.to);
                routes.add (juce::var (r));
            }
            kept->setProperty ("routes", routes);
        }
        if (one.engine == slots::VoiceEngine::midi && one.plugin.isNotEmpty())     // stage 8a
        {
            auto* plugin = new juce::DynamicObject();
            plugin->setProperty ("name", one.plugin);
            plugin->setProperty ("format", one.pluginFormat);
            plugin->setProperty ("description", one.pluginDescription);
            kept->setProperty ("plugin", juce::var (plugin));
        }
        own.add (juce::var (kept));
    }
    object->setProperty ("instruments", own);
    juce::Array<juce::var> marked;              // stage 7b
    for (const auto& mark : byHand) marked.add (mark);
    object->setProperty ("instrumentsByHand", marked);
    juce::Array<juce::var> former;
    for (const auto& [name, number] : formerNumbers)
    {
        auto* one = new juce::DynamicObject();
        one->setProperty ("name", name);
        one->setProperty ("number", number);
        former.add (juce::var (one));
    }
    object->setProperty ("formerVoices", former);
    juce::Array<juce::var> pitched;             // stage 7e
    for (const auto& name : byPitchNames)
        if (voices.contains (name)) pitched.add (name);
    object->setProperty ("voicesByPitch", pitched);
    if (hasPlayerAddress())
    {
        auto* player = new juce::DynamicObject();
        player->setProperty ("host", playerHost);
        player->setProperty ("port", playerPort);
        object->setProperty ("ePlayer", juce::var (player));
    }
    if (const auto added = plan.toVar(); added.size() > 0) object->setProperty ("slots", added);
    if (! levels.isStandard()) object->setProperty ("dynamicLevels", levels.toVar());
    if (exportPlan.preset != "maket") object->setProperty ("export", exportPlan.toVar());
    if (! lastImportPlan.changesNothing() || lastImportPlan.name.isNotEmpty()) object->setProperty ("importLast", lastImportPlan.toVar());
    if (! importPresets.empty())
    {
        juce::Array<juce::var> presets;
        for (const auto& preset : importPresets) presets.add (preset.toVar());
        object->setProperty ("importPresets", presets);
    }
    return writeJson (folder.getChildFile ("project.json"), root) ? juce::Result::ok()
                                                                    : juce::Result::fail ("project.json could not be written in " + folder.getFullPathName());
}

juce::Result Project::writeInfo (const SnippetInfo& s) const
{
    auto* object = new juce::DynamicObject();
    const juce::var root (object);
    object->setProperty ("maket-snippet", 1);
    object->setProperty ("kind", s.kind);
    object->setProperty ("id", s.id);
    object->setProperty ("name", s.name);
    object->setProperty ("added", s.added);
    if (s.edited) object->setProperty ("edited", true);
    if (s.musical) object->setProperty ("musicalTime", true);                   // stage 11e
    if (s.quantizedFrom.isNotEmpty()) object->setProperty ("quantizedFrom", s.quantizedFrom);
    if (! s.proportions.isVoid()) object->setProperty ("proportions", s.proportions);       // stage 13a.2
    if (! s.importPlan.isVoid()) object->setProperty ("import", s.importPlan);
    if (! s.engines.isEmpty())
    {
        juce::Array<juce::var> listed;
        for (const auto& e : s.engines) listed.add (e);
        object->setProperty ("engines", listed);
    }
    if (! s.instruments.isEmpty())
    {
        juce::Array<juce::var> listed;
        for (const auto& e : s.instruments) listed.add (e);
        object->setProperty ("instruments", listed);
    }
    if (! s.omGrids.isEmpty())                  // stage 10b
    {
        juce::Array<juce::var> listed;
        for (const auto& e : s.omGrids) listed.add (e);
        object->setProperty ("openMusicScales", listed);
    }
    auto* source = new juce::DynamicObject();
    source->setProperty ("path", s.sourcePath);
    if (s.sourceItem.isNotEmpty()) source->setProperty ("item", s.sourceItem);
    source->setProperty ("modified", s.sourceModified);
    if (s.isAudio()) source->setProperty ("sampleRate", s.sourceRate);
    if (s.isAudio())
    {
        juce::Array<juce::var> pairs;
        for (float v : s.overview) pairs.add (std::round ((double) v * 1000.0) / 1000.0);
        object->setProperty ("overview", pairs);
    }
    object->setProperty ("source", juce::var (source));
    return writeJson (infoFile (s.id), root) ? juce::Result::ok() : juce::Result::fail ("The snippet's file could not be written: " + infoFile (s.id).getFileName());
}

juce::Result Project::setStandardPitch (double hz)
{
    if (hz < 380.0 || hz > 480.0) return juce::Result::fail ("The standard pitch lies between 380 and 480 Hz.");
    standardPitch = hz;
    return writeProjectFile();
}

const SnippetInfo* Project::find (const juce::String& id) const
{
    for (const auto& s : snippets) if (s.id == id) return &s;
    return nullptr;
}

SnippetInfo* Project::findMutable (const juce::String& id)
{
    for (auto& s : snippets) if (s.id == id) return &s;
    return nullptr;
}

juce::String Project::newId() const
{
    juce::Random random;
    for (;;)
    {
        const auto id = juce::String::toHexString (random.nextInt()).paddedLeft ('0', 8).substring (0, 8);
        if (find (id) == nullptr && ! infoFile (id).exists() && ! rollFile (id).exists() && ! soundFile (id).exists() && ! containerFile (id).exists()) return id;
    }
}

void Project::measure (SnippetInfo& s, const Roll& roll) const
{
    s.voices = (int) roll.voices.size();
    s.notes = roll.numNotes();
    s.length = roll.length();
    // Stage 7a: who plays here. The engine as the roll has it, else as the snippet keeps it, else Maket's guess.
    s.voiceNames.clear();
    s.voiceEngines.clear();
    const auto guessed = playing::defaultEngines (roll);
    for (size_t i = 0; i < roll.voices.size(); ++i)
    {
        s.voiceNames.add (roll.voices[i].instrument.trim().isNotEmpty() ? roll.voices[i].instrument.trim()
                          : (s.instruments.size() == (int) roll.voices.size() && s.instruments[(int) i].trim().isNotEmpty()) ? s.instruments[(int) i].trim()
                          : roll.voices[i].name.trim());                    // (stage 7b: the instrument's name, where the voice has one of another name)
        s.voiceEngines.add (roll.voices[i].engine.isNotEmpty() ? roll.voices[i].engine
                            : (s.engines.size() == (int) roll.voices.size() && s.engines[(int) i].isNotEmpty()) ? s.engines[(int) i]
                            : slots::engineId (i < guessed.size() ? guessed[i] : playing::VoiceEngine::conTimbre));
    }
}

namespace
{
    /** Stage 10b: OpenMusic's scale of each voice, in the order of the voices; empty when no voice has one. */
    juce::StringArray omGridsOf (const Roll& roll)
    {
        juce::StringArray grids;
        bool any = false;
        for (const auto& voice : roll.voices) { grids.add (voice.omGrid.trim()); any = any || voice.omGrid.trim().isNotEmpty(); }
        if (! any) grids.clear();
        return grids;
    }
}

juce::Result Project::importRoll (const juce::File& bachFile, juce::String& idOut, juce::StringArray& remarks, const transfer::ImportPlan* choices)
{
    if (! isOpen()) return juce::Result::fail ("No project is open.");
    Roll roll;
    // Stage 10a: a MIDI file comes in as a roll too, with the project's slot table.
    const auto read = readRollFile (bachFile, roll, remarks, rollFileOptionsOf (choices, &plan, standardPitch));
    if (read.failed()) return read;
    juce::StringArray enginesChosen;
    if (choices != nullptr)
    {
        // Stage 4e.9: the choices of the import window.
        const auto done = transfer::apply (roll, *choices, plan);
        if (done.summary().isNotEmpty()) remarks.add (bachFile.getFileNameWithoutExtension() + ": " + done.summary() + ".");
        for (const auto& voice : roll.voices) enginesChosen.add (voice.engine);
    }

    SnippetInfo s;
    s.id = newId();
    s.name = cleanName (bachFile.getFileNameWithoutExtension());
    s.sourcePath = bachFile.getFullPathName();
    s.sourceModified = bachFile.getLastModificationTime().toMilliseconds();
    s.added = juce::Time::getCurrentTime().toISO8601 (true);
    s.engines = enginesChosen;
    s.omGrids = omGridsOf (roll);           // stage 10b: what OpenMusic showed each voice on
    if (choices != nullptr) s.importPlan = choices->toVar();
    measure (s, roll);

    if (! rollFile (s.id).getParentDirectory().createDirectory().wasOk()) return juce::Result::fail ("The project's Snippets folder could not be made.");
    const auto wrote = writeBachRollFile (rollFile (s.id), roll);
    if (wrote.failed()) return wrote;
    const auto info = writeInfo (s);
    if (info.failed()) return info;

    idOut = s.id;
    snippets.push_back (std::move (s));
    learnVoices (roll);
    dropUnused();                   // stage 7g: no line is left behind that nothing plays on
    return writeProjectFile();
}

// --- Stage 10d: the bach shelf ----------------------------------------------------------

juce::Result Project::importShelf (const juce::File& shelfFile, juce::StringArray& newIds, juce::StringArray& remarks, const transfer::ImportPlan* choices)
{
    if (! isOpen()) return juce::Result::fail ("No project is open.");
    std::vector<shelf::RollItem> rolls;
    shelf::ReadFacts facts;
    if (const auto read = shelf::readRolls (shelfFile, rolls, &facts); read.failed()) return read;
    if (! rollFile ("x").getParentDirectory().createDirectory().wasOk()) return juce::Result::fail ("The project's Snippets folder could not be made.");

    const auto modified = shelfFile.getLastModificationTime().toMilliseconds();
    juce::StringArray changedBy, leftOut;
    for (auto& item : rolls)
    {
        // Stage 11a: a roll that was not ticked in the import window stays on the shelf.
        if (choices != nullptr && choices->leftOut.contains (transfer::ImportPlan::shelfKey (shelfFile, item.name))) { leftOut.add (item.name); continue; }
        juce::StringArray enginesChosen;
        if (choices != nullptr)
        {
            const auto done = transfer::apply (item.roll, *choices, plan);
            if (done.summary().isNotEmpty() && ! changedBy.contains (done.summary())) changedBy.add (done.summary());
            for (const auto& voice : item.roll.voices) enginesChosen.add (voice.engine);
        }
        SnippetInfo s;
        s.id = newId();
        s.name = cleanName (item.name);
        s.sourcePath = shelfFile.getFullPathName();
        s.sourceItem = item.name;
        s.sourceModified = modified;
        s.added = juce::Time::getCurrentTime().toISO8601 (true);
        s.engines = enginesChosen;
        if (choices != nullptr) s.importPlan = choices->toVar();
        measure (s, item.roll);
        if (const auto wrote = writeBachRollFile (rollFile (s.id), item.roll); wrote.failed()) return wrote;
        if (const auto info = writeInfo (s); info.failed()) return info;
        newIds.add (s.id);
        snippets.push_back (std::move (s));
        learnVoices (item.roll);
    }
    remarks.add (shelfFile.getFileNameWithoutExtension() + ": " + facts.remark());
    if (! leftOut.isEmpty()) remarks.add (juce::String (leftOut.size()) + (leftOut.size() == 1 ? " roll" : " rolls") + " not ticked and left on the shelf: " + leftOut.joinIntoString (", ") + ".");
    if (! changedBy.isEmpty()) remarks.add (changedBy.joinIntoString ("; ") + ".");
    dropUnused();
    return writeProjectFile();
}

juce::Result Project::exportShelf (const juce::File& shelfFile, const juce::StringArray& ids, const transfer::ExportPlan& curvePlan,
                                   juce::StringArray& written, juce::StringArray& remarks) const
{
    if (! isOpen()) return juce::Result::fail ("No project is open.");
    juce::StringArray wanted, noNotes;
    std::vector<Roll> rolls;
    for (const auto& id : ids)
    {
        const auto* s = find (id);
        if (s == nullptr) continue;
        if (s->kind != "notes") { noNotes.add (s->name); continue; }
        Roll roll;
        juce::StringArray odd;
        if (const auto loaded = loadRoll (id, roll, odd); loaded.failed()) return juce::Result::fail ("\"" + s->name + "\" could not be read: " + loaded.getErrorMessage());
        // The curves in the numbers the plan names, as "Export" writes one roll (a preset is worked out for each roll).
        auto planForThis = curvePlan;
        if (planForThis.preset != "own") planForThis = transfer::ExportPlan::of (planForThis.preset, roll);
        planForThis.channels.clear();
        rolls.push_back (planForThis.changesNothing (roll) ? std::move (roll) : transfer::forExport (roll, planForThis));
        wanted.add (s->name);
    }
    if (rolls.empty()) return juce::Result::fail ("No note snippet was chosen: a shelf holds rolls.");
    written = shelf::uniqueNames (wanted);
    std::vector<shelf::Item> items;
    for (size_t i = 0; i < rolls.size(); ++i) items.push_back (shelf::itemOf (written[(int) i], rolls[i]));
    if (! noNotes.isEmpty()) remarks.add ("Not on the shelf, no note snippets: " + noNotes.joinIntoString (", ") + ".");
    return shelf::writeFile (shelfFile, items);
}

// --- Stage 4e.1 -------------------------------------------------------------------------

juce::Result Project::addSlot (int number, const juce::String& name, const juce::String& kind)
{
    if (! isOpen()) return juce::Result::fail ("No project is open.");
    const auto added = plan.add (number, name, kind);
    return added.failed() ? added : writeProjectFile();
}

juce::Result Project::removeSlot (int number)
{
    if (! isOpen()) return juce::Result::fail ("No project is open.");
    if (! plan.remove (number)) return juce::Result::fail ("Slot " + juce::String (number) + " was not added in this project.");
    return writeProjectFile();
}

// --- Stage 4e.7 -------------------------------------------------------------------------

juce::Result Project::setLevel (const juce::String& mark, int velocity)
{
    if (! isOpen()) return juce::Result::fail ("No project is open.");
    if (dynamics::Levels::standard (mark) < 0) return juce::Result::fail ("\"" + mark + "\" is no mark of the table.");
    if (velocity < 1 || velocity > 127) return juce::Result::fail ("A velocity lies between 1 and 127.");
    levels.set (mark, velocity);
    return writeProjectFile();
}

juce::Result Project::keepImportPlan (const transfer::ImportPlan& choices)
{
    if (! isOpen()) return juce::Result::fail ("No project is open.");
    lastImportPlan = choices;
    lastImportPlan.leftOut.clear();         // (which rolls of a shelf were ticked counts for that import only)
    if (choices.name.isNotEmpty())
    {
        bool replaced = false;
        for (auto& preset : importPresets)
            if (preset.name == choices.name) { preset = lastImportPlan; replaced = true; }
        if (! replaced) importPresets.push_back (lastImportPlan);
    }
    return writeProjectFile();
}

juce::Result Project::removeImportPreset (const juce::String& name)
{
    if (! isOpen()) return juce::Result::fail ("No project is open.");
    const auto before = importPresets.size();
    importPresets.erase (std::remove_if (importPresets.begin(), importPresets.end(), [&name] (const transfer::ImportPlan& preset) { return preset.name == name; }),
                         importPresets.end());
    if (importPresets.size() == before) return juce::Result::fail ("There is no preset \"" + name + "\".");
    if (lastImportPlan.name == name) lastImportPlan.name.clear();
    return writeProjectFile();
}

juce::Result Project::setExportPlan (const transfer::ExportPlan& chosen)
{
    if (! isOpen()) return juce::Result::fail ("No project is open.");
    exportPlan = chosen;
    return writeProjectFile();
}

juce::Result Project::resetLevels()
{
    if (! isOpen()) return juce::Result::fail ("No project is open.");
    levels = dynamics::Levels();
    return writeProjectFile();
}

void writeVoiceEntries (Roll& roll)
{
    auto entryOf = [&roll] (const char* name) -> HeaderEntry&
    {
        for (auto& entry : roll.header)
            if (entry.name == name) return entry;
        HeaderEntry entry;
        entry.name = name;
        roll.header.push_back (std::move (entry));
        return roll.header.back();
    };
    auto fill = [&] (const char* name, const std::function<Llll (const Voice&)>& value)
    {
        auto& entry = entryOf (name);
        entry.content = Llll();
        entry.content.items.push_back (Llll::makeSymbol (name));
        for (const auto& voice : roll.voices) entry.content.items.push_back (value (voice));
    };
    fill ("clefs",        [] (const Voice& v) { return Llll::makeSymbol (v.clef.isEmpty() ? juce::String ("G") : v.clef); });
    fill ("voicenames",   [] (const Voice& v) { return Llll::makeSymbol (v.name); });
    fill ("midichannels", [] (const Voice& v) { return Llll::makeInteger (v.midiChannel); });
}

std::vector<Project::NewVoice> Project::voicesFromLines (const juce::String& text)
{
    std::vector<NewVoice> result;
    juce::StringArray lines;
    lines.addLines (text);
    for (const auto& line : lines)
    {
        if (line.trim().isEmpty()) continue;
        NewVoice voice;
        voice.name = line.trim();
        voice.clef = "G";
        // What follows the last comma is the clef, when it is one; else the comma belongs to the name.
        const auto last = line.fromLastOccurrenceOf (",", false, false).trim();
        if (line.containsChar (','))
            for (const auto& clef : clefs())
                if (clef.equalsIgnoreCase (last))
                {
                    voice.clef = clef;
                    voice.name = line.upToLastOccurrenceOf (",", false, false).trim();
                }
        result.push_back (std::move (voice));
    }
    return result;
}

juce::Result Project::newRoll (const juce::String& wantedName, const std::vector<NewVoice>& wanted, playing::VoiceEngine engine, juce::String& idOut)
{
    if (! isOpen()) return juce::Result::fail ("No project is open.");
    if (wantedName.trim().isEmpty()) return juce::Result::fail ("The snippet needs a name.");
    const auto name = cleanName (wantedName);
    if (wanted.empty()) return juce::Result::fail ("A snippet needs one voice at least.");

    Roll roll;
    HeaderEntry table;
    table.name = "slotinfo";
    roll.header.push_back (std::move (table));
    roll.slotInfo = plan.slotInfo();
    const int channel = slots::channelOf (engine);
    for (const auto& w : wanted)
    {
        Voice voice;
        voice.name = w.name.trim();
        voice.clef = clefs().contains (w.clef) ? w.clef : juce::String ("G");
        voice.midiChannel = channel > 0 ? channel : 1;
        voice.engine = slots::engineId (engine);
        roll.voices.push_back (std::move (voice));
    }
    writeVoiceEntries (roll);

    SnippetInfo s;
    s.id = newId();
    s.name = name;
    s.added = juce::Time::getCurrentTime().toISO8601 (true);
    for (size_t v = 0; v < roll.voices.size(); ++v) s.engines.add (slots::engineId (engine));
    measure (s, roll);

    if (! rollFile (s.id).getParentDirectory().createDirectory().wasOk()) return juce::Result::fail ("The project's Snippets folder could not be made.");
    const auto wrote = writeBachRollFile (rollFile (s.id), roll);
    if (wrote.failed()) return wrote;
    const auto info = writeInfo (s);
    if (info.failed()) return info;

    idOut = s.id;
    snippets.push_back (std::move (s));
    if (engine == playing::VoiceEngine::conTimbre)
        for (const auto& voice : roll.voices)
            placeVoice (voice.name);        // (stage 7b: at the end, or on the number its instrument had before)
    return writeProjectFile();
}

juce::Result Project::addRoll (const juce::String& wantedName, const Roll& roll, juce::String& idOut)
{
    if (! isOpen()) return juce::Result::fail ("No project is open.");
    if (wantedName.trim().isEmpty()) return juce::Result::fail ("The snippet needs a name.");

    SnippetInfo s;
    s.id = newId();
    s.name = cleanName (wantedName);
    s.added = juce::Time::getCurrentTime().toISO8601 (true);
    measure (s, roll);

    if (! rollFile (s.id).getParentDirectory().createDirectory().wasOk()) return juce::Result::fail ("The project's Snippets folder could not be made.");
    const auto wrote = writeBachRollFile (rollFile (s.id), roll);
    if (wrote.failed()) return wrote;
    const auto info = writeInfo (s);
    if (info.failed()) return info;

    idOut = s.id;
    snippets.push_back (std::move (s));
    // Keeping it once more does what keeping any roll does: its engines, its instruments, the voices for the ePlayer.
    const auto kept = saveRoll (idOut, roll);
    if (kept.failed()) return kept;
    return writeProjectFile();
}

juce::Result Project::importSoundfont (const juce::File& file)
{
    if (! isOpen()) return juce::Result::fail ("No project is open.");
    if (! file.existsAsFile()) return juce::Result::fail (file.getFileName() + " is not there.");
    const auto into = soundfontsFolder();
    if (! into.createDirectory().wasOk()) return juce::Result::fail ("The project's folder Soundfonts could not be made.");
    const auto target = into.getChildFile (file.getFileName());
    if (target == file) return juce::Result::ok();                  // it is there already
    if (! file.copyFileTo (target)) return juce::Result::fail (file.getFileName() + " could not be copied into the project's folder Soundfonts.");
    return juce::Result::ok();
}

juce::Result Project::importSound (const juce::File& file, juce::String& idOut, juce::StringArray& remarks)
{
    if (! isOpen()) return juce::Result::fail ("No project is open.");
    SnippetInfo s;
    s.id = newId();
    s.kind = "audio";
    s.name = cleanName (file.getFileNameWithoutExtension());
    s.sourcePath = file.getFullPathName();
    s.sourceModified = file.getLastModificationTime().toMilliseconds();
    s.added = juce::Time::getCurrentTime().toISO8601 (true);

    SoundFacts facts;
    Sound sound;
    const auto imported = importSoundFile (file, soundFile (s.id), sampleRate, facts, remarks, &sound);
    if (imported.failed()) return imported;
    s.overview = soundMiniature (sound);
    s.channels = facts.channels;
    s.length = facts.lengthMs;
    s.sourceRate = facts.sourceRate;
    const auto info = writeInfo (s);
    if (info.failed()) return info;

    idOut = s.id;
    snippets.push_back (std::move (s));
    return writeProjectFile();
}

juce::Result Project::updateFromFile (const juce::String& id, juce::StringArray& remarks)
{
    auto* s = findMutable (id);
    if (s == nullptr) return juce::Result::fail ("That snippet is not in the library.");
    if (s->sourcePath.isEmpty()) return juce::Result::fail ("\"" + s->name + "\" was not imported from a file.");
    const juce::File source (s->sourcePath);
    if (! source.existsAsFile()) return juce::Result::fail ("The file \"" + s->name + "\" came from is no longer there: " + s->sourcePath);

    if (s->isAudio())
    {
        // Into a file beside the snippet's own first: a file that cannot be read leaves the snippet as it was.
        const auto fresh = soundFile (id).getSiblingFile (id + ".new.flac");
        SoundFacts facts;
        Sound sound;
        const auto imported = importSoundFile (source, fresh, sampleRate, facts, remarks, &sound);
        if (imported.failed()) { fresh.deleteFile(); return imported; }
        if (! fresh.moveFileTo (soundFile (id))) return juce::Result::fail ("The new sound could not be put in the snippet's place.");
        s->overview = soundMiniature (sound);
        s->channels = facts.channels;
        s->length = facts.lengthMs;
        s->sourceRate = facts.sourceRate;
        s->sourceModified = source.getLastModificationTime().toMilliseconds();
        fitContainers (id, s->length);          // stage 13e
        return writeInfo (*s);
    }

    Roll roll;
    // (Stage 10a: a MIDI file is read again with the tick for its controllers it came in with.)
    transfer::ImportPlan kept;
    if (! s->importPlan.isVoid()) kept.fromVar (s->importPlan);
    const auto read = s->sourceItem.isNotEmpty() ? shelf::readRoll (source, s->sourceItem, roll, remarks)      // (stage 10d: its roll on the shelf it came from)
                                                 : readRollFile (source, roll, remarks, rollFileOptionsOf (s->importPlan.isVoid() ? nullptr : &kept, &plan, standardPitch));
    if (read.failed()) return read;             // the snippet stays as it was
    if (! s->importPlan.isVoid())
    {
        // Stage 4e.9: it comes in again by the choices it came in with, without asking.
        transfer::ImportPlan choices;
        choices.fromVar (s->importPlan);
        const auto done = transfer::apply (roll, choices, plan);
        if (done.summary().isNotEmpty()) remarks.add (done.summary() + ".");
        s->engines.clear();
        for (const auto& voice : roll.voices) s->engines.add (voice.engine);
    }
    const auto wrote = writeBachRollFile (rollFile (id), roll);
    if (wrote.failed()) return wrote;
    s->sourceModified = source.getLastModificationTime().toMilliseconds();
    s->edited = false;              // the notes are the file's again
    s->instruments.clear();         // (stage 7b: and its voices play on the instruments of their names again)
    s->omGrids = omGridsOf (roll);  // (stage 10b)
    measure (*s, roll);
    fitContainers (id, s->length);  // stage 13e: its blocks inside the container snippets keep within it
    const auto voicesBefore = voices;
    const auto ownBefore = ownInstruments.size();
    learnVoices (roll);
    const bool dropped = dropUnused();
    if (voices != voicesBefore || ownInstruments.size() != ownBefore || dropped) writeProjectFile();
    return writeInfo (*s);
}

juce::Result Project::duplicate (const juce::String& id, juce::String& idOut)
{
    if (! isOpen()) return juce::Result::fail ("No project is open.");
    const auto* original = find (id);
    if (original == nullptr) return juce::Result::fail ("That snippet is not in the library.");

    SnippetInfo s = *original;
    s.id = newId();
    // "name copy", then "name copy 2" and so on: a name no snippet has yet.
    const auto base = original->name.trim() + " copy";
    s.name = base;
    for (int n = 2;; ++n)
    {
        bool taken = false;
        for (const auto& other : snippets) taken = taken || other.name == s.name;
        if (! taken) break;
        s.name = base + " " + juce::String (n);
    }
    s.added = juce::Time::getCurrentTime().toISO8601 (true);
    // A snippet of its own, made in Maket: it has no file to be updated from. Everything else it keeps.
    s.sourcePath.clear();
    s.sourceItem.clear();
    s.sourceModified = 0;
    s.importPlan = juce::var();
    s.edited = false;
    s.proportions = original->proportions.clone();      // (its own strip from here on, not one shared with the original)

    const auto from = original->isAudio() ? soundFile (id) : original->isContainer() ? containerFile (id) : rollFile (id);
    const auto to = original->isAudio() ? soundFile (s.id) : original->isContainer() ? containerFile (s.id) : rollFile (s.id);
    if (! from.existsAsFile()) return juce::Result::fail ("The snippet's own file is not in the project's folder: " + from.getFileName());
    if (! to.getParentDirectory().createDirectory().wasOk() || ! from.copyFileTo (to)) return juce::Result::fail ("The copy could not be written into the project's folder.");
    if (const auto info = writeInfo (s); info.failed()) { to.deleteFile(); return info; }
    if (original->isNotes() && sourcesFile (id).existsAsFile()) sourcesFile (id).copyFileTo (sourcesFile (s.id));       // stage 14a

    if (original->isContainer())
    {
        // Stage 13e: a container snippet of its own from here on, holding what the original holds now.
        containers[s.id] = containers[id];
        containerTexts[s.id] = containerTexts[id];
    }
    idOut = s.id;
    const auto at = std::find_if (snippets.begin(), snippets.end(), [&] (const SnippetInfo& other) { return other.id == id; });
    snippets.insert (at == snippets.end() ? at : at + 1, std::move (s));
    folders.put (idOut, folders.folderOf (id));         // stage 13d.1: the copy lies in the folder of its original
    return writeProjectFile();
}

juce::StringArray Project::snippetIds() const
{
    juce::StringArray ids;
    for (const auto& s : snippets) ids.add (s.id);
    return ids;
}

juce::Result Project::changeFolders (const std::function<juce::Result (SnippetFolders&)>& change)
{
    if (! isOpen()) return juce::Result::fail ("No project is open.");
    auto changed = folders;
    if (const auto said = change (changed); said.failed()) return said;
    folders = std::move (changed);
    return writeProjectFile();
}

juce::Result Project::rename (const juce::String& id, const juce::String& newName)
{
    auto* s = findMutable (id);
    if (s == nullptr) return juce::Result::fail ("That snippet is not in the library.");
    if (newName.trim().isEmpty()) return juce::Result::fail ("A snippet needs a name.");
    s->name = newName.trim();
    const auto wrote = writeInfo (*s);
    if (s->isContainer()) resolveContainers();        // stage 13e: its blocks in other containers carry its name
    return wrote;
}

juce::Result Project::remove (const juce::String& id)
{
    const auto* s = find (id);
    if (s == nullptr) return juce::Result::fail ("That snippet is not in the library.");

    const auto trash = folder.getChildFile ("Trash");
    if (! trash.createDirectory().wasOk()) return juce::Result::fail ("The project's Trash folder could not be made.");
    for (const auto& file : { infoFile (id), rollFile (id), soundFile (id), containerFile (id), sourcesFile (id) })
        if (file.existsAsFile() && ! file.moveFileTo (trash.getNonexistentChildFile (file.getFileNameWithoutExtension(), file.getFileExtension(), false)))
            return juce::Result::fail ("A file of the snippet could not be moved to the Trash folder: " + file.getFileName());

    snippets.erase (std::remove_if (snippets.begin(), snippets.end(), [&id] (const SnippetInfo& x) { return x.id == id; }), snippets.end());
    folders.forget (id);
    // Stage 13e: a container snippet that goes leaves its blocks in the other containers as containers of their own.
    if (containers.erase (id) > 0) { containerTexts.erase (id); resolveContainers(); }
    dropUnused();                   // stage 7b: the instruments Maket made for it alone go with it (a number is remembered)
    return writeProjectFile();
}

void Project::move (const juce::String& id, int newIndex)
{
    for (size_t i = 0; i < snippets.size(); ++i)
        if (snippets[i].id == id)
        {
            auto s = std::move (snippets[i]);
            snippets.erase (snippets.begin() + (std::ptrdiff_t) i);
            snippets.insert (snippets.begin() + juce::jlimit (0, (int) snippets.size(), newIndex), std::move (s));
            writeProjectFile();
            return;
        }
}

juce::Result Project::loadSurface (Surface& surface) const
{
    surface = Surface();
    if (! isOpen()) return juce::Result::fail ("No project is open.");
    if (! surfaceFile().existsAsFile()) return juce::Result::ok();
    const auto read = Surface::fromJson (surfaceFile().loadFileAsString(), surface);
    resolveLinks (surface);         // stage 13e
    return read;
}

//==============================================================================
// Stage 13e: containers kept in the library.

const Surface* Project::containerOf (const juce::String& id) const
{
    const auto found = containers.find (id);
    return found != containers.end() ? &found->second : nullptr;
}

Surface::KeptLookup Project::keptLookup() const
{
    return [this] (const juce::String& id) -> Surface::Kept
    {
        const auto* info = find (id);
        const auto* inside = containerOf (id);
        return info != nullptr && inside != nullptr ? Surface::Kept { inside, info->name } : Surface::Kept();
    };
}

bool Project::containerHolds (const juce::String& outer, const juce::String& inner) const
{
    if (outer == inner) return true;
    const auto* inside = containerOf (outer);
    return inside != nullptr && inside->holdsLink (inner);
}

namespace
{
    bool usesSnippet (const Surface& surface, const juce::String& snippetId)
    {
        for (const auto& p : surface.placements)
        {
            if (p.snippetId == snippetId || p.link == snippetId) return true;
            if (p.isContainer() && ! p.isLinked() && usesSnippet (*p.inside, snippetId)) return true;
        }
        return false;
    }
}

int Project::containersUsing (const juce::String& snippetId) const
{
    int count = 0;
    for (const auto& c : containers) if (c.first != snippetId && usesSnippet (c.second, snippetId)) ++count;
    return count;
}

void Project::measureContainer (SnippetInfo& s) const
{
    const auto* inside = containerOf (s.id);
    s.length = inside != nullptr ? inside->length() : 0.0;
    s.blocks = inside != nullptr ? (int) inside->placements.size() : 0;
    s.tracks = inside != nullptr ? (int) inside->tracks.size() : 0;
}

void Project::resolveContainers()
{
    // Each container snippet takes what the ones it holds blocks of hold now, those first. (0: not yet, 1: under
    // way, 2: done.) A link back to a container that is under way would make it hold itself: it is cut, and the
    // block becomes a container of its own. Maket never writes such a link; a file changed by hand can have one.
    std::map<juce::String, int> state;
    std::function<void (const juce::String&)> bringUpToDate = [&] (const juce::String& id)
    {
        const auto found = containers.find (id);
        if (found == containers.end() || state[id] != 0) return;
        state[id] = 1;
        found->second.resolveLinks ([&] (const juce::String& wanted) -> Surface::Kept
        {
            if (state[wanted] == 1) return {};
            bringUpToDate (wanted);
            const auto* info = find (wanted);
            const auto at = containers.find (wanted);
            return info != nullptr && at != containers.end() ? Surface::Kept { &at->second, info->name } : Surface::Kept();
        });
        state[id] = 2;
    };
    for (auto& c : containers) bringUpToDate (c.first);

    for (auto& c : containers)
    {
        const auto text = c.second.toJson();
        auto& kept = containerTexts[c.first];
        if (text != kept && containerFile (c.first).getParentDirectory().createDirectory().wasOk()
            && containerFile (c.first).replaceWithText (text, false, false, "\n"))
            kept = text;
        if (auto* info = findMutable (c.first)) measureContainer (*info);
    }
}

juce::Result Project::keepContainer (const juce::String& name, const Surface& inside, juce::String& idOut)
{
    if (! isOpen()) return juce::Result::fail ("No project is open.");
    SnippetInfo s;
    s.id = newId();
    s.kind = "container";
    s.name = cleanName (name);
    if (s.name.isEmpty()) s.name = "container";
    s.added = juce::Time::getCurrentTime().toISO8601 (true);

    const auto text = inside.toJson();
    if (! containerFile (s.id).getParentDirectory().createDirectory().wasOk() || ! containerFile (s.id).replaceWithText (text, false, false, "\n"))
        return juce::Result::fail ("The container could not be written into the project's folder.");
    if (const auto info = writeInfo (s); info.failed()) { containerFile (s.id).deleteFile(); return info; }
    containers[s.id] = inside;
    containerTexts[s.id] = text;
    idOut = s.id;
    snippets.push_back (std::move (s));
    resolveContainers();
    return writeProjectFile();
}

juce::Result Project::setContainer (const juce::String& id, const Surface& inside)
{
    const auto found = containers.find (id);
    const auto* info = find (id);
    if (found == containers.end() || info == nullptr) return juce::Result::fail ("That container is not in the library.");
    juce::StringArray held;
    inside.addLinksTo (held);
    for (const auto& one : held)
        if (containerHolds (one, id))
        {
            const auto* other = find (one);
            return juce::Result::fail (one == id ? "A container cannot hold itself: \"" + info->name + "\" would lie inside \"" + info->name + "\"."
                                                 : "A container cannot hold itself: \"" + (other != nullptr ? other->name : one) + "\" holds \"" + info->name + "\", so it cannot lie inside it.");
        }
    if (inside.toJson() == containerTexts[id]) return juce::Result::ok();      // (what it was: nothing is written)
    found->second = inside;
    resolveContainers();
    return juce::Result::ok();
}

void Project::fitContainers (const juce::String& snippetId, double length)
{
    if (containers.empty() || length <= 0.0) return;
    bool any = false;
    for (auto& c : containers) any = c.second.fitToSnippet (snippetId, length) || any;
    if (any) resolveContainers();
}

juce::Result Project::saveSurface (const Surface& surface) const
{
    if (! isOpen()) return juce::Result::fail ("No project is open.");
    if (! surfaceFile().getParentDirectory().createDirectory().wasOk()) return juce::Result::fail ("The project's Surfaces folder could not be made.");
    return surfaceFile().replaceWithText (surface.toJson(), false, false, "\n") ? juce::Result::ok()
                                                                                 : juce::Result::fail ("The surface could not be written.");
}

juce::Result Project::loadRoll (const juce::String& id, Roll& roll, juce::StringArray& remarks) const
{
    const auto* s = find (id);
    if (s == nullptr) return juce::Result::fail ("That snippet is not in the library.");
    const auto read = readBachRollFile (rollFile (id), roll, remarks);
    if (read.wasOk()) readSources (id, roll);                                   // stage 14a
    if (read.wasOk() && s->engines.size() == (int) roll.voices.size())          // stage 4e.1
        for (size_t v = 0; v < roll.voices.size(); ++v)
            if (slots::isEngineId (s->engines[(int) v])) roll.voices[v].engine = s->engines[(int) v];    // (a word that names no engine is left out)
    if (read.wasOk() && s->instruments.size() == (int) roll.voices.size())      // stage 7b
        for (size_t v = 0; v < roll.voices.size(); ++v)
            roll.voices[v].instrument = s->instruments[(int) v].trim() == roll.voices[v].name.trim() ? juce::String() : s->instruments[(int) v].trim();
    if (read.wasOk() && s->omGrids.size() == (int) roll.voices.size())          // stage 10b
        for (size_t v = 0; v < roll.voices.size(); ++v)
            roll.voices[v].omGrid = s->omGrids[(int) v].trim();
    return read;
}

//==============================================================================
// Stage 14a: renders.

juce::Result Project::writeSources (const juce::String& id, const Roll& roll) const
{
    // The blocks once each, and for every note that has a source: where it stands, its block, and the note it was.
    juce::StringArray blockKeys;
    juce::Array<juce::var> blocks, notes;
    for (size_t v = 0; v < roll.voices.size(); ++v)
        for (size_t c = 0; c < roll.voices[v].chords.size(); ++c)
        {
            const auto& chord = roll.voices[v].chords[c];
            for (size_t n = 0; n < chord.notes.size(); ++n)
            {
                if (chord.notes[n].source.isEmpty()) continue;
                const auto source = render::NoteSource::fromText (chord.notes[n].source);
                if (! source.isSet()) continue;
                const auto key = source.block + "|" + source.snippet;
                int at = blockKeys.indexOf (key);
                if (at < 0)
                {
                    at = blockKeys.size();
                    blockKeys.add (key);
                    juce::Array<juce::var> pair;
                    pair.add (source.block);
                    pair.add (source.snippet);
                    blocks.add (juce::var (pair));
                }
                juce::Array<juce::var> line;
                for (const int value : { (int) v, (int) c, (int) n, at, source.voice, source.chord, source.note }) line.add (value);
                if (source.mark.isNotEmpty()) line.add (source.mark);       // stage 14b: the note as it was rendered
                notes.add (juce::var (line));
            }
        }
    const auto file = sourcesFile (id);
    if (notes.isEmpty() && ! file.existsAsFile()) return juce::Result::ok();       // (a snippet that is no render has no such file)
    auto* object = new juce::DynamicObject();
    const juce::var root (object);
    object->setProperty ("maket-sources", 1);
    object->setProperty ("notes", roll.numNotes());
    object->setProperty ("blocks", blocks);
    object->setProperty ("from", notes);
    // Stage 14b: what the render was made of stays in the file through every later save of the roll.
    if (file.existsAsFile())
        if (const auto order = juce::JSON::parse (file.loadFileAsString()).getProperty ("render", {}); order.getDynamicObject() != nullptr)
            object->setProperty ("render", order);
    if (! file.replaceWithText (juce::JSON::toString (root, true), false, false, "\n"))
        return juce::Result::fail ("Where the notes came from could not be written into the project's folder: " + file.getFileName());
    return juce::Result::ok();
}

void Project::readSources (const juce::String& id, Roll& roll) const
{
    const auto file = sourcesFile (id);
    if (! file.existsAsFile()) return;
    const auto root = juce::JSON::parse (file.loadFileAsString());
    const auto* blocks = root.getProperty ("blocks", {}).getArray();
    const auto* notes = root.getProperty ("from", {}).getArray();
    if (blocks == nullptr || notes == nullptr) return;
    // A roll file that was changed outside Maket: its notes are no longer the ones that were counted here.
    if ((int) root.getProperty ("notes", -1) != roll.numNotes()) return;
    for (const auto& line : *notes)
    {
        const auto* values = line.getArray();
        if (values == nullptr || values->size() < 7) continue;
        const int v = (int) (*values)[0], c = (int) (*values)[1], n = (int) (*values)[2], block = (int) (*values)[3];
        if (v < 0 || v >= (int) roll.voices.size() || block < 0 || block >= blocks->size()) continue;
        auto& chords = roll.voices[(size_t) v].chords;
        if (c < 0 || c >= (int) chords.size() || n < 0 || n >= (int) chords[(size_t) c].notes.size()) continue;
        const auto* pair = (*blocks)[block].getArray();
        if (pair == nullptr || pair->size() < 2) continue;
        render::NoteSource source;
        source.block = (*pair)[0].toString();
        source.snippet = (*pair)[1].toString();
        source.voice = (int) (*values)[4]; source.chord = (int) (*values)[5]; source.note = (int) (*values)[6];
        if (values->size() >= 8) source.mark = (*values)[7].toString();
        chords[(size_t) c].notes[(size_t) n].source = source.toText();
    }
}

render::Order Project::renderOrder (const juce::String& id) const
{
    const auto file = sourcesFile (id);
    if (find (id) == nullptr || ! file.existsAsFile()) return {};
    return render::Order::fromVar (juce::JSON::parse (file.loadFileAsString()).getProperty ("render", {}));
}

juce::Result Project::setRenderOrder (const juce::String& id, const render::Order& order) const
{
    if (find (id) == nullptr) return juce::Result::fail ("That snippet is not in the library.");
    const auto file = sourcesFile (id);
    auto root = file.existsAsFile() ? juce::JSON::parse (file.loadFileAsString()) : juce::var();
    if (root.getDynamicObject() == nullptr)
    {
        root = juce::var (new juce::DynamicObject());
        root.getDynamicObject()->setProperty ("maket-sources", 1);
    }
    root.getDynamicObject()->setProperty ("render", order.toVar());
    if (! file.replaceWithText (juce::JSON::toString (root, true), false, false, "\n"))
        return juce::Result::fail ("What the render was made of could not be written into the project's folder: " + file.getFileName());
    return juce::Result::ok();
}

juce::String Project::soundReference (const juce::String& id) const
{
    const auto* s = find (id);
    if (s == nullptr) return id;
    return s->name.trim() + " - " + soundFile (id).getRelativePathFrom (folder).replaceCharacter ('\\', '/');
}

render::Sources Project::renderSources() const
{
    render::Sources sources;
    sources.isNotes = [this] (const juce::String& id) { const auto* s = find (id); return s != nullptr && s->isNotes(); };
    const auto read = std::make_shared<std::map<juce::String, std::shared_ptr<const Roll>>>();
    sources.rollOf = [this, read] (const juce::String& id) -> std::shared_ptr<const Roll>
    {
        if (const auto found = read->find (id); found != read->end()) return found->second;
        auto roll = std::make_shared<Roll>();
        juce::StringArray remarks;
        std::shared_ptr<const Roll> result;
        if (loadRoll (id, *roll, remarks).wasOk()) result = roll;
        (*read)[id] = result;
        return result;
    };
    sources.nameOf = [this] (const juce::String& id) { const auto* s = find (id); return s != nullptr ? s->name : juce::String(); };
    sources.soundText = [this] (const juce::String& id) { return soundReference (id); };
    const auto list = std::make_shared<std::vector<Instrument>> (getInstruments());
    sources.rank = [list] (const juce::String& instrument, const juce::String& engineId)
    {
        for (size_t i = 0; i < list->size(); ++i)
            if ((*list)[i].name == instrument && slots::engineId ((*list)[i].engine) == engineId) return (int) i;
        return -1;
    };
    sources.plan = &plan;
    return sources;
}

juce::Result Project::addRender (const juce::String& wantedName, const Roll& roll, const juce::var& strip, juce::String& idOut, const render::Order* order)
{
    if (! isOpen()) return juce::Result::fail ("No project is open.");
    auto base = cleanName (wantedName);
    if (base.isEmpty()) base = "render";
    auto name = base;
    for (int number = 2;; ++number)
    {
        bool taken = false;
        for (const auto& other : snippets) taken = taken || other.name == name;
        if (! taken) break;
        name = base + " " + juce::String (number);
    }
    // The names, clefs and channels of its voices go into the file's header, as for a new snippet.
    Roll withHeader = roll;
    writeVoiceEntries (withHeader);
    if (const auto added = addRoll (name, withHeader, idOut); added.failed()) return added;
    if (! strip.isVoid())
        if (const auto stripKept = setProportions (idOut, strip); stripKept.failed()) return stripKept;
    if (order != nullptr)               // stage 14b
        if (const auto orderKept = setRenderOrder (idOut, *order); orderKept.failed()) return orderKept;
    // Into the folder of the renders, at the top of the list.
    juce::String folderId;
    for (const auto& f : folders.all())
        if (f.parent.isEmpty() && f.name == rendersFolderName()) { folderId = f.id; break; }
    const auto id = idOut;
    return changeFolders ([&] (SnippetFolders& all)
    {
        if (folderId.isEmpty())
            if (const auto made = all.add (rendersFolderName(), {}, folderId); made.failed()) return made;
        return all.put (id, folderId);
    });
}

juce::Result Project::setMusicalTime (const juce::String& id, bool on)
{
    auto* s = findMutable (id);
    if (s == nullptr) return juce::Result::fail ("That snippet is not in the library.");
    if (s->isAudio()) return juce::Result::fail ("Only a snippet of notes has a musical time.");
    if (s->musical == on) return juce::Result::ok();
    s->musical = on;
    return writeInfo (*s);
}

juce::Result Project::setProportions (const juce::String& id, const juce::var& strip)
{
    auto* s = findMutable (id);
    if (s == nullptr) return juce::Result::fail ("That snippet is not in the library.");
    if (s->isAudio()) return juce::Result::fail ("Only a snippet of notes has a proportion strip.");
    s->proportions = strip;
    return writeInfo (*s);
}

juce::Result Project::setQuantizedFrom (const juce::String& id, const juce::String& fromId)
{
    auto* s = findMutable (id);
    if (s == nullptr) return juce::Result::fail ("That snippet is not in the library.");
    if (s->quantizedFrom == fromId) return juce::Result::ok();
    s->quantizedFrom = fromId;
    return writeInfo (*s);
}

juce::Result Project::saveRoll (const juce::String& id, const Roll& roll)
{
    auto* s = findMutable (id);
    if (s == nullptr) return juce::Result::fail ("That snippet is not in the library.");
    const auto wrote = writeBachRollFile (rollFile (id), roll);
    if (wrote.failed()) return wrote;
    if (const auto kept = writeSources (id, roll); kept.failed()) return kept;      // stage 14a
    const auto namesBefore = s->voiceNames, enginesBefore = s->voiceEngines;
    measure (*s, roll);

    // Stage 4e.1: the engines of its voices, when any is named.
    juce::StringArray engines;
    bool named = false;
    for (const auto& voice : roll.voices) { engines.add (voice.engine); named = named || voice.engine.isNotEmpty(); }
    if (! named) engines.clear();
    // Stage 7b: the instrument of each voice that does not play on the one of its own name.
    juce::StringArray chosen;
    bool anyChosen = false;
    for (const auto& voice : roll.voices) { chosen.add (voice.instrument.trim()); anyChosen = anyChosen || voice.instrument.trim().isNotEmpty(); }
    if (! anyChosen) chosen.clear();
    const bool enginesChanged = engines != s->engines || chosen != s->instruments;
    s->engines = engines;
    s->instruments = chosen;
    s->omGrids = omGridsOf (roll);              // stage 10b
    measure (*s, roll);                         // (again, now that the snippet's engines and instruments are the roll's)
    fitContainers (id, s->length);              // stage 13e: its blocks inside the container snippets keep within it
    {
        // Stage 7b: the project's instruments follow what the roll's voices play on.
        const auto before = voices;
        const auto formerBefore = formerNumbers;
        const auto ownBefore = ownInstruments.size();
        const auto conTimbre = slots::engineId (playing::VoiceEngine::conTimbre);
        // A voice that went from an instrument of its own, made by Maket, to a name no instrument has (it was renamed):
        // the instrument takes that name where it stands, so the voice keeps its number on the ePlayer. Undo gives
        // the old name the same number back in the same way.
        if (namesBefore.size() == s->voiceNames.size())
            for (int i = 0; i < namesBefore.size(); ++i)
            {
                const auto was = namesBefore[i], now = s->voiceNames[i];
                if (enginesBefore[i] == conTimbre && s->voiceEngines[i] == conTimbre && was != now && was.isNotEmpty() && now.isNotEmpty()
                    && voices.contains (was) && ! voices.contains (now) && ! isByHand (was, slots::VoiceEngine::conTimbre)
                    && usesOf (was, slots::VoiceEngine::conTimbre) == 0)
                {
                    formerNumbers[was] = voices.indexOf (was) + 1;
                    formerNumbers.erase (now);
                    voices.set (voices.indexOf (was), now);
                }
            }
        for (int i = 0; i < s->voiceNames.size(); ++i)
            if (s->voiceEngines[i] == conTimbre) placeVoice (s->voiceNames[i]);       // a new name: the end of the list, or the number it had
        learnVoices (roll, false);              // stage 7a: a voice of Maket's own sound with a new name gets its instrument
        const bool dropped = dropUnused();      // what a renamed or moved voice left behind, if Maket made it
        if (voices != before || ownInstruments.size() != ownBefore || dropped || formerNumbers != formerBefore)
            if (const auto listed = writeProjectFile(); listed.failed()) return listed;
    }

    if (s->edited && ! enginesChanged) return wrote;
    s->edited = true;               // stage 4a: "update from its file" asks before it puts the file's notes over these
    return writeInfo (*s);
}

} // namespace maket
