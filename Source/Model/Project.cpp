// Project.cpp — see Project.h.

#include "Project.h"
#include "../Engine/Playing.h"
#include "../Formats/BachRoll.h"
#include "../Sound/Sound.h"

namespace maket
{

namespace
{
    bool writeJson (const juce::File& file, const juce::var& root)
    {
        return file.getParentDirectory().createDirectory().wasOk()
               && file.replaceWithText (juce::JSON::toString (root) + "\n", false, false, "\n");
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
    const auto parsed = juce::JSON::parse (file.loadFileAsString());
    auto* object = parsed.getDynamicObject();
    return object != nullptr && object->hasProperty ("maket-project");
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
    const auto parsed = juce::JSON::parse (file.loadFileAsString());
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
            if (one.name.isNotEmpty() && one.engine != slots::VoiceEngine::conTimbre && result.ownInstrument (one.name, one.engine) == nullptr)
                result.ownInstruments.push_back (one);
        }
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
        if (! ids.contains (found.getFileNameWithoutExtension()))
        {
            ids.add (found.getFileNameWithoutExtension());
            remarks.add ("A snippet that was not in the project's list was put back at the end: " + found.getFileName());
        }

    for (const auto& id : ids)
    {
        const auto parsedInfo = juce::JSON::parse (result.infoFile (id).loadFileAsString());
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
        if (info->hasProperty ("import")) s.importPlan = info->getProperty ("import");      // stage 4e.9
        if (auto* listed = info->getProperty ("engines").getArray())
            for (const auto& e : *listed) s.engines.add (e.toString());
        if (auto* source = info->getProperty ("source").getDynamicObject())
        {
            s.sourcePath = source->getProperty ("path").toString();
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
            else remarks.add ("The notes of \"" + s.name + "\" could not be read (" + result.rollFile (id).getFileName() + ").");
        }
        result.snippets.push_back (std::move (s));
    }
    if (! hasVoices || ! hasInstruments) result.writeProjectFile();     // the lists just made are kept (should this fail, they are made again next time)
    return juce::Result::ok();
}

void Project::addVoicesOf (const Roll& roll, juce::StringArray& list)
{
    if (list.isEmpty())
    {
        // The first roll: its voices in their order, so that each keeps the number it has in that roll.
        for (const auto& v : roll.voices) list.add (v.name.trim());
        while (list.size() > 0 && list[list.size() - 1].isEmpty()) list.remove (list.size() - 1);
        return;
    }
    // A later roll: the names of its conTimbre voices that are not there yet, at the end. (A voice that plays on
    // the synth or not at all needs no number on the ePlayer.)
    const auto engines = playing::defaultEngines (roll);
    for (size_t i = 0; i < roll.voices.size() && i < engines.size(); ++i)
    {
        const auto name = roll.voices[i].name.trim();
        if (engines[i] == playing::VoiceEngine::conTimbre && name.isNotEmpty() && ! list.contains (name)) list.add (name);
    }
}

void Project::learnVoices (const Roll& roll, bool conTimbreToo)
{
    if (conTimbreToo) addVoicesOf (roll, voices);
    // Stage 7a: the voices that sound inside Maket, or not yet at all, get an instrument of their own kind.
    const auto engines = slots::enginesOf (roll);
    for (size_t i = 0; i < roll.voices.size() && i < engines.size(); ++i)
    {
        const auto name = roll.voices[i].name.trim();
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
        if (voices[i].isNotEmpty()) list.push_back ({ voices[i], slots::VoiceEngine::conTimbre, i + 1, noLevel, 0 });
    auto others = ownInstruments;
    std::stable_sort (others.begin(), others.end(), [] (const OwnInstrument& a, const OwnInstrument& b) { return a.name.compareNatural (b.name) < 0; });
    for (const auto& one : others) list.push_back ({ one.name, one.engine, 0, one.level, 0 });
    for (auto& instrument : list)
        for (const auto& snippet : snippets)
        {
            bool here = false;
            for (int i = 0; i < snippet.voiceNames.size() && ! here; ++i)
                here = snippet.voiceNames[i] == instrument.name && snippet.voiceEngines[i] == slots::engineId (instrument.engine);
            instrument.usedBy += here ? 1 : 0;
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
    return writeProjectFile();
}

juce::Result Project::removeInstrument (const juce::String& name, slots::VoiceEngine engine)
{
    if (! isOpen()) return juce::Result::fail ("No project is open.");
    if (engine == slots::VoiceEngine::conTimbre)
    {
        const int at = voices.indexOf (name.trim());
        if (at < 0 || name.trim().isEmpty()) return juce::Result::fail ("There is no such instrument.");
        voices.set (at, {});                    // its number is passed over; the others keep theirs
        while (voices.size() > 0 && voices[voices.size() - 1].isEmpty()) voices.remove (voices.size() - 1);
    }
    else
    {
        const auto* one = ownInstrument (name, engine);
        if (one == nullptr) return juce::Result::fail ("There is no such instrument.");
        ownInstruments.erase (ownInstruments.begin() + (one - ownInstruments.data()));
    }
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
        one->name = newName;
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
    return writeProjectFile();
}

juce::Result Project::setInstrumentLevel (const juce::String& name, slots::VoiceEngine engine, double dB)
{
    if (! isOpen()) return juce::Result::fail ("No project is open.");
    if (engine != slots::VoiceEngine::synth && engine != slots::VoiceEngine::soundfont)
        return juce::Result::fail ("A level can be set for an instrument on the synth or on a soundfont.");
    auto* one = ownInstrument (name, engine);
    if (one == nullptr) return juce::Result::fail ("There is no such instrument.");
    if (dB > noLevel + 1.0 && (dB < -60.0 || dB > 12.0)) return juce::Result::fail ("A level lies between -60 and +12 dB.");
    one->level = dB > noLevel + 1.0 ? dB : noLevel;
    return writeProjectFile();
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
        own.add (juce::var (kept));
    }
    object->setProperty ("instruments", own);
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
    if (! s.importPlan.isVoid()) object->setProperty ("import", s.importPlan);
    if (! s.engines.isEmpty())
    {
        juce::Array<juce::var> listed;
        for (const auto& e : s.engines) listed.add (e);
        object->setProperty ("engines", listed);
    }
    auto* source = new juce::DynamicObject();
    source->setProperty ("path", s.sourcePath);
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
        if (find (id) == nullptr && ! infoFile (id).exists() && ! rollFile (id).exists() && ! soundFile (id).exists()) return id;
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
        s.voiceNames.add (roll.voices[i].name.trim());
        s.voiceEngines.add (roll.voices[i].engine.isNotEmpty() ? roll.voices[i].engine
                            : (s.engines.size() == (int) roll.voices.size() && s.engines[(int) i].isNotEmpty()) ? s.engines[(int) i]
                            : slots::engineId (i < guessed.size() ? guessed[i] : playing::VoiceEngine::conTimbre));
    }
}

juce::Result Project::importRoll (const juce::File& bachFile, juce::String& idOut, juce::StringArray& remarks, const transfer::ImportPlan* choices)
{
    if (! isOpen()) return juce::Result::fail ("No project is open.");
    Roll roll;
    const auto read = readBachRollFile (bachFile, roll, remarks);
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
    return writeProjectFile();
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
    if (choices.name.isNotEmpty())
    {
        bool replaced = false;
        for (auto& preset : importPresets)
            if (preset.name == choices.name) { preset = choices; replaced = true; }
        if (! replaced) importPresets.push_back (choices);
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
            if (voice.name.isNotEmpty() && ! voices.contains (voice.name)) voices.add (voice.name);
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
        return writeInfo (*s);
    }

    Roll roll;
    const auto read = readBachRollFile (source, roll, remarks);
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
    measure (*s, roll);
    const auto voicesBefore = voices;
    const auto ownBefore = ownInstruments.size();
    learnVoices (roll);
    if (voices != voicesBefore || ownInstruments.size() != ownBefore) writeProjectFile();
    return writeInfo (*s);
}

juce::Result Project::rename (const juce::String& id, const juce::String& newName)
{
    auto* s = findMutable (id);
    if (s == nullptr) return juce::Result::fail ("That snippet is not in the library.");
    if (newName.trim().isEmpty()) return juce::Result::fail ("A snippet needs a name.");
    s->name = newName.trim();
    return writeInfo (*s);
}

juce::Result Project::remove (const juce::String& id)
{
    const auto* s = find (id);
    if (s == nullptr) return juce::Result::fail ("That snippet is not in the library.");

    const auto trash = folder.getChildFile ("Trash");
    if (! trash.createDirectory().wasOk()) return juce::Result::fail ("The project's Trash folder could not be made.");
    for (const auto& file : { infoFile (id), rollFile (id), soundFile (id) })
        if (file.existsAsFile() && ! file.moveFileTo (trash.getNonexistentChildFile (file.getFileNameWithoutExtension(), file.getFileExtension(), false)))
            return juce::Result::fail ("A file of the snippet could not be moved to the Trash folder: " + file.getFileName());

    snippets.erase (std::remove_if (snippets.begin(), snippets.end(), [&id] (const SnippetInfo& x) { return x.id == id; }), snippets.end());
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
    return Surface::fromJson (surfaceFile().loadFileAsString(), surface);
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
    if (read.wasOk() && s->engines.size() == (int) roll.voices.size())          // stage 4e.1
        for (size_t v = 0; v < roll.voices.size(); ++v)
            if (slots::isEngineId (s->engines[(int) v])) roll.voices[v].engine = s->engines[(int) v];    // (a word that names no engine is left out)
    return read;
}

juce::Result Project::saveRoll (const juce::String& id, const Roll& roll)
{
    auto* s = findMutable (id);
    if (s == nullptr) return juce::Result::fail ("That snippet is not in the library.");
    const auto wrote = writeBachRollFile (rollFile (id), roll);
    if (wrote.failed()) return wrote;
    measure (*s, roll);

    // Stage 4e.1: the engines of its voices, when any is named.
    juce::StringArray engines;
    bool named = false;
    for (const auto& voice : roll.voices) { engines.add (voice.engine); named = named || voice.engine.isNotEmpty(); }
    if (! named) engines.clear();
    const bool enginesChanged = engines != s->engines;
    s->engines = engines;
    if (named)
    {
        const int before = voices.size();
        for (const auto& voice : roll.voices)
            if (voice.engine == slots::engineId (playing::VoiceEngine::conTimbre) && voice.name.trim().isNotEmpty()) voices.addIfNotAlreadyThere (voice.name.trim());
        const auto ownBefore = ownInstruments.size();
        learnVoices (roll, false);              // stage 7a: a voice of Maket's own sound with a new name gets its instrument
        if (voices.size() != before || ownInstruments.size() != ownBefore)
            if (const auto listed = writeProjectFile(); listed.failed()) return listed;
    }

    if (s->edited && ! enginesChanged) return wrote;
    s->edited = true;               // stage 4a: "update from its file" asks before it puts the file's notes over these
    return writeInfo (*s);
}

} // namespace maket
