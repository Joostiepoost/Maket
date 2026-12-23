// LinkTests.cpp — stage 13e: nesting and linking. A container that is kept in the library is a snippet; every block
// of it takes what the snippet holds, so a change inside one is a change in all; a block is broken off again as a
// variant; containers of the library inside one another, never one inside itself; how all of it is kept in the
// project's folder; several snippets of the list moved into a folder together; and the speed of a large surface with
// containers three levels deep.

#include <JuceHeader.h>
#include <map>

#include "TestReport.h"
#include "../Source/Model/Bindings.h"
#include "../Source/Model/Project.h"
#include "../Source/Model/SnippetFolders.h"
#include "../Source/Model/Surface.h"
#include "../Source/Sound/Sound.h"
#include "../Source/Sound/SurfaceEngine.h"

using namespace testreport;
using maket::Surface;

namespace
{
    const double rate = 48000.0;

    bool near (double a, double b, double within = 1.0e-9)      { return std::abs (a - b) < within; }

    /** In the rows without a project a snippet whose id begins with "notes" is a roll; every other one a sound. */
    bool isNotes (const juce::String& snippetId)                { return snippetId.startsWith ("notes"); }

    using SoundOf = std::function<std::shared_ptr<const maket::Sound> (const juce::String&)>;

    /** The left channel of what the surface's sounds play; the surface without its containers. */
    std::vector<float> played (const Surface& surface, const SoundOf& soundOf, double seconds)
    {
        maket::SurfaceEngine engine;
        engine.setArrangement (maket::buildArrangement (surface.flattened (isNotes), rate, soundOf));
        engine.play (0.0);
        const size_t total = (size_t) std::llround (seconds * rate);
        std::vector<float> left (total, 0.0f), right (total, 0.0f);
        for (size_t done = 0; done < total; done += 512)
            engine.render (left.data() + done, right.data() + done, (int) std::min ((size_t) 512, total - done), rate);
        return left;
    }

    bool same (const std::vector<float>& a, const std::vector<float>& b, float within = 1.0e-6f)
    {
        if (a.size() != b.size()) return false;
        for (size_t i = 0; i < a.size(); ++i) if (std::abs (a[i] - b[i]) > within) return false;
        return true;
    }

    /** One voice with notes of `lasting` ms, one every `every` ms. */
    maket::Roll phrase (int notes, double every, double lasting)
    {
        maket::Roll roll;
        roll.voices.emplace_back();
        roll.voices[0].name = "line";
        for (int i = 0; i < notes; ++i)
        {
            maket::Chord chord;
            chord.onset = i * every;
            maket::Note note;
            note.cents = 6000.0 + 200.0 * (double) ((i * 3) % 7);
            note.duration = lasting;
            note.velocity = 90;
            chord.notes.push_back (note);
            roll.voices[0].chords.push_back (chord);
        }
        return roll;
    }

    /** Container snippets without a project: what a library would keep. */
    struct Kept
    {
        std::map<juce::String, std::pair<Surface, juce::String>> held;

        Surface::KeptLookup lookup() const
        {
            return [this] (const juce::String& id) -> Surface::Kept
            {
                const auto found = held.find (id);
                return found != held.end() ? Surface::Kept { &found->second.first, found->second.second } : Surface::Kept();
            };
        }
        Surface::Kept of (const juce::String& id) const     { return lookup() (id); }
    };

    /** The block of the flattened surface that came from the block `inner` of the container `outer`. */
    const maket::Placement* leaf (const Surface& flat, const juce::String& outer, const juce::String& inner)
    {
        for (const auto& p : flat.placements) if (p.id.startsWith (outer + "/") && p.id.endsWith ("/" + inner)) return &p;
        return nullptr;
    }

    /** Whether a file holds that surface, as `Surface::toJson` writes it (the ends of lines apart). */
    bool fileHolds (const juce::File& file, const Surface& surface)
    {
        return juce::JSON::toString (juce::JSON::parse (file.loadFileAsString())) == juce::JSON::toString (surface.toVar());
    }

    bool writeTone (const juce::File& wav, double hertz)
    {
        wav.deleteFile();
        juce::AudioBuffer<float> buffer (1, 96000);
        for (int i = 0; i < 96000; ++i) buffer.setSample (0, i, (float) (0.4 * std::sin (2.0 * 3.14159265358979323846 * hertz * i / rate) * std::exp (-i / 60000.0)));
        std::unique_ptr<juce::OutputStream> stream = wav.createOutputStream();
        juce::WavAudioFormat format;
        auto writer = stream != nullptr ? format.createWriterFor (stream, juce::AudioFormatWriterOptions().withSampleRate (rate).withNumChannels (1).withBitsPerSample (24)) : nullptr;
        return writer != nullptr && writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
    }
}

void testLinks (const juce::File& work, const juce::File& temp)
{
    line ("## 67. Nesting and linking (stage 13e)");
    line();
    line ("A container that is kept in the library is a snippet of a kind of its own. Every block of it on the build surface, or inside another container, is linked to it: "
          "the block names the snippet, and what the block holds is the snippet's. So a change inside one block is a change in all of them, while each block keeps its own "
          "place, window, scale, gain, fades and mute. A block can be broken off again as a variant. Containers of the library can lie inside one another, but never one "
          "inside itself. These rows are about that, about how it is kept in the project's folder, about several snippets of the list moved into a folder together, and "
          "about the speed of a large surface with containers three levels deep. The menus, the mouse and the list are tried by hand.");
    line();
    line ("| Check | Passed |");
    line ("|---|---|");

    std::map<juce::String, std::shared_ptr<const maket::Sound>> sounds;
    {
        auto steady = std::make_shared<maket::Sound>();
        steady->sampleRate = rate;
        steady->samples.setSize (1, 96000);
        for (int i = 0; i < 96000; ++i) steady->samples.setSample (0, i, 0.5f);
        sounds["steady"] = steady;
    }
    const SoundOf soundOf = [&sounds] (const juce::String& id) { const auto f = sounds.find (id); return f != sounds.end() ? f->second : std::shared_ptr<const maket::Sound>(); };

    // --- A linked block in the surface's file ---
    {
        Surface s;
        const auto a = s.addTrack().id, b = s.addTrack().id;
        const auto n1 = s.addPlacement ("notes", a, 1000.0, 2000.0).id;
        const auto t1 = s.addPlacement ("steady", b, 1500.0, 1000.0, true).id;
        const auto c = s.group (juce::StringArray { n1, t1 }, "cell");
        Kept kept;
        bool ok = s.find (c) != nullptr && s.find (c)->isContainer() && ! s.find (c)->isLinked();
        if (ok)
        {
            kept.held["K1"] = { *s.find (c)->inside, "the cell" };
            auto* block = s.find (c);
            block->link = "K1";
            // A window that shows a part of it, so that nothing can be taken for the whole.
            block->stretch = false;
            block->offset = 500.0;
            block->length = 1000.0;
        }
        const auto text = s.toJson();
        const auto file = juce::JSON::parse (text);
        ok = ok && s.find (c)->isLinked() && file["placements"].size() == 1 && file["placements"][0]["link"].toString() == "K1" && ! file["placements"][0].hasProperty ("inside");
        Surface back;
        ok = ok && Surface::fromJson (text, back).wasOk();
        const auto* read = back.find (c);
        ok = ok && read != nullptr && read->isContainer() && read->link == "K1" && read->linkUnread && read->inside->placements.empty();
        back.resolveLinks (kept.lookup());
        read = back.find (c);
        ok = ok && read != nullptr && read->isLinked() && ! read->linkUnread && read->inside->placements.size() == 2 && read->inside->tracks.size() == 2 && read->name == "the cell"
                && near (read->offset, 500.0) && near (read->length, 1000.0) && ! read->stretch && back.toJson() == text.replace ("\"cell\"", "\"the cell\"");
        checkRow (ok, "A container that is kept in the library is written in the surface's file by its link alone: the id of its snippet, with the block's own place, window, "
                      "scale and kind, and nothing of what it holds. Read back, the block takes what the snippet holds and the snippet's name, and keeps its own window: a block "
                      "that shows a part of its container still shows that part");
    }

    // --- A change is a change in every block ---
    Kept kept;
    Surface t;
    const auto x = t.addTrack().id, y = t.addTrack().id;
    juce::String whole, slow, part, cellTrack;
    {
        Surface cell;
        cellTrack = cell.addTrack().id;
        const auto second = cell.addTrack().id;
        cell.addPlacement ("notes", cellTrack, 0.0, 2000.0);
        cell.addPlacement ("steady", second, 2000.0, 1000.0, true);
        kept.held["K1"] = { cell, "cell" };

        whole = t.addLinked ("K1", kept.of ("K1"), x, 0.0).id;
        slow = t.addLinked ("K1", kept.of ("K1"), y, 4000.0).id;
        part = t.addLinked ("K1", kept.of ("K1"), x, 12000.0).id;
        bool ok = t.find (whole)->isLinked() && near (t.find (whole)->length, 3000.0) && t.find (whole)->stretch && t.find (whole)->name == "cell"
                  && t.find (whole)->inside->placements.size() == 2 && t.setScale (slow, 2.0).isEmpty() && near (t.find (slow)->length, 6000.0);
        if (auto* p = t.find (part)) { p->stretch = false; p->offset = 1000.0; p->length = 1000.0; }       // a window on the second half of the notes
        ok = ok && t.flattened (isNotes).placements.size() == 5 && t.countLinks ("K1") == 3 && t.holdsLink ("K1") && ! t.holdsLink ("K2");

        // The snippet gets a third block, after the two it had: it is 4000 ms long now.
        const auto added = kept.held["K1"].first.addPlacement ("notes", cellTrack, 3000.0, 1000.0).id;
        t.resolveLinks (kept.lookup());
        const auto flat = t.flattened (isNotes);
        const auto* inWhole = leaf (flat, whole, added);
        const auto* inSlow = leaf (flat, slow, added);
        ok = ok && t.find (whole)->inside->placements.size() == 3 && t.find (slow)->inside->placements.size() == 3 && t.find (part)->inside->placements.size() == 3
                && near (t.find (whole)->length, 4000.0) && near (t.find (slow)->length, 8000.0) && near (t.find (slow)->scale, 2.0)
                && near (t.find (part)->length, 1000.0) && near (t.find (part)->offset, 1000.0) && flat.placements.size() == 7
                && inWhole != nullptr && near (inWhole->start, 3000.0) && near (inWhole->length, 1000.0)
                && inSlow != nullptr && near (inSlow->start, 10000.0) && near (inSlow->length, 2000.0) && near (inSlow->scale, 2.0) && leaf (flat, part, added) == nullptr;
        // What plays is what containers that each hold a copy of their own would play.
        auto copies = t;
        for (auto& p : copies.placements) p.link.clear();
        ok = ok && t.flattened (isNotes).toJson() == copies.flattened (isNotes).toJson() && same (played (t, soundOf, 14.0), played (copies, soundOf, 14.0));
        checkRow (ok, "A change in the snippet is a change in every block of it. One container lies in three places: as it is, at x2.00, and as a window on a part of it. The snippet "
                      "gets a third block and becomes a second longer: all three blocks hold it now, the block that showed all of the container is a second longer, the one at "
                      "x2.00 two seconds, and the window still shows the part it showed. What plays is what three containers that each held a copy of their own would play, to "
                      "the sample");
    }

    // --- Broken off again; a snippet that is gone ---
    {
        bool ok = t.find (part) != nullptr;
        if (ok) t.find (part)->link.clear();                // "Make Unique"
        kept.held["K1"].first.addPlacement ("steady", cellTrack, 4000.0, 500.0, true);
        t.resolveLinks (kept.lookup());
        ok = ok && t.find (whole)->inside->placements.size() == 4 && t.find (part)->inside->placements.size() == 3 && t.find (part)->isContainer() && ! t.find (part)->isLinked()
                && t.countLinks ("K1") == 2;
        const auto before = t.flattened (isNotes).toJson();
        kept.held.erase ("K1");                             // taken out of the library
        t.resolveLinks (kept.lookup());
        ok = ok && t.find (whole)->isContainer() && ! t.find (whole)->isLinked() && t.find (whole)->inside->placements.size() == 4 && t.find (slow)->inside->placements.size() == 4
                && t.find (whole)->name == "cell" && ! t.holdsLink ("K1") && t.flattened (isNotes).toJson() == before && juce::JSON::parse (t.toJson())["placements"][0].hasProperty ("inside");
        checkRow (ok, "A block that is made unique is a container of its own again: it holds what it held, and a later change in the snippet does not reach it, while the other "
                      "blocks follow. A container that is taken out of the library leaves its blocks as containers of their own, each holding what it held: nothing that sounds "
                      "is lost, and from then on each is written with its inside");
    }

    // --- Containers of the library inside one another; in the project's folder ---
    const auto folder = work.getChildFile ("links of 13e");
    folder.deleteRecursively();
    maket::Project project;
    juce::StringArray said;
    juce::String figure, answer, cellId, phraseId;
    double figureLength = 0.0, answerLength = 0.0;
    const auto notesOf = [] (const maket::Project& p) { return [&p] (const juce::String& id) { const auto* info = p.find (id); return info != nullptr && info->isNotes(); }; };
    Surface root;
    juce::String rootCell, rootPhrase1, rootPhrase2;
    {
        bool ok = maket::Project::create (folder, rate, 442.0, project).wasOk()
                  && project.addRoll ("figure", phrase (8, 500.0, 400.0), figure).wasOk() && project.addRoll ("answer", phrase (6, 700.0, 500.0), answer).wasOk();
        figureLength = ok ? project.find (figure)->length : 0.0;
        answerLength = ok ? project.find (answer)->length : 0.0;
        // "cell": the figure, and the answer under it.
        Surface cell;
        const auto c1 = cell.addTrack().id, c2 = cell.addTrack().id;
        cell.addPlacement (figure, c1, 0.0, figureLength);
        cell.addPlacement (answer, c2, 1000.0, answerLength);
        const double cellLength = cell.length();
        ok = ok && project.keepContainer ("cell", cell, cellId).wasOk();
        const auto* info = project.find (cellId);
        ok = ok && info != nullptr && info->kind == "container" && info->isContainer() && ! info->isNotes() && ! info->isAudio() && info->name == "cell"
                && near (info->length, cellLength) && info->blocks == 2 && info->tracks == 2 && project.containerFile (cellId).existsAsFile()
                && project.containerOf (cellId) != nullptr && project.containerOf (cellId)->placements.size() == 2 && project.containerOf (figure) == nullptr
                && project.getSnippets().size() == 3 && ! project.rollFile (cellId).exists();
        // "phrase": the cell twice, one after the other, and the figure once more at the end.
        Surface inside;
        const auto p1 = inside.addTrack().id;
        inside.addLinked (cellId, project.keptLookup() (cellId), p1, 0.0);
        inside.addLinked (cellId, project.keptLookup() (cellId), p1, cellLength);
        inside.addPlacement (figure, p1, 2.0 * cellLength, figureLength);
        ok = ok && project.keepContainer ("phrase", inside, phraseId).wasOk() && project.find (phraseId) != nullptr && near (project.find (phraseId)->length, 2.0 * cellLength + figureLength);
        const auto phraseFile = juce::JSON::parse (project.containerFile (phraseId).loadFileAsString());
        ok = ok && phraseFile["placements"].size() == 3 && phraseFile["placements"][0]["link"].toString() == cellId && ! phraseFile["placements"][0].hasProperty ("inside")
                && project.containerHolds (phraseId, cellId) && ! project.containerHolds (cellId, phraseId) && project.containerHolds (cellId, cellId)
                && project.containersUsing (figure) == 2 && project.containersUsing (cellId) == 1 && project.containersUsing (phraseId) == 0;

        // The surface: the phrase twice and the cell once.
        const auto r1 = root.addTrack().id, r2 = root.addTrack().id;
        rootPhrase1 = root.addLinked (phraseId, project.keptLookup() (phraseId), r1, 0.0).id;
        rootPhrase2 = root.addLinked (phraseId, project.keptLookup() (phraseId), r2, 30000.0).id;
        rootCell = root.addLinked (cellId, project.keptLookup() (cellId), r2, 60000.0).id;
        ok = ok && root.setScale (rootPhrase2, 1.5).isEmpty() && project.saveSurface (root).wasOk();
        const auto surfaceText = project.surfaceFile().loadFileAsString();
        ok = ok && ! surfaceText.contains ("\"inside\"") && surfaceText.contains (phraseId) && ! surfaceText.contains (figure)
                && root.flattened (notesOf (project)).placements.size() == 12 && root.countLinks (cellId) == 5 && root.countLinks (phraseId) == 2;

        maket::Project again;
        Surface back;
        juce::StringArray remarksOnOpening;
        ok = ok && maket::Project::open (folder, again, remarksOnOpening).wasOk() && remarksOnOpening.isEmpty() && again.getSnippets().size() == 4 && again.find (cellId) != nullptr && again.find (cellId)->isContainer()
                && again.find (cellId)->blocks == 2 && near (again.find (phraseId)->length, 2.0 * cellLength + figureLength) && again.containerOf (phraseId) != nullptr
                && again.containerOf (phraseId)->placements[0].inside->placements.size() == 2 && again.loadSurface (back).wasOk() && back.find (rootPhrase2) != nullptr
                && back.find (rootPhrase2)->isLinked() && near (back.find (rootPhrase2)->scale, 1.5) && near (back.find (rootPhrase2)->length, root.find (rootPhrase2)->length)
                && back.find (rootPhrase2)->inside->placements.size() == 3 && back.flattened (notesOf (again)).toJson() == root.flattened (notesOf (project)).toJson();
        checkRow (ok, "\"Keep in the library\" makes a container a snippet of the kind \"container\": it is in the library's list with its length and its count of blocks and tracks, "
                      "and what it holds is kept in a file of its own in the project's Snippets folder. A container of the library can hold blocks of another one: \"phrase\" "
                      "holds \"cell\" twice, by its link. The surface's file names its three containers and holds nothing of their insides. Opened again, the project has all of "
                      "it, without a remark: twelve blocks play, through two levels, exactly as before");
    }

    // --- Edited once ---
    {
        bool ok = project.containerOf (cellId) != nullptr;
        auto changed = ok ? *project.containerOf (cellId) : Surface();
        const double cellBefore = changed.length(), phraseBefore = ok ? project.find (phraseId)->length : 0.0;
        // The figure once more, a second after the end: the cell is that much longer, and the phrase, whose last block was the figure, a second.
        if (ok) changed.addPlacement (figure, changed.tracks[0].id, cellBefore + 1000.0, figureLength);
        const double grown = 1000.0 + figureLength, phraseGrown = 1000.0;
        ok = ok && project.setContainer (cellId, changed).wasOk() && project.find (cellId)->blocks == 3 && near (project.find (cellId)->length, cellBefore + grown);
        // "phrase" follows: both of its blocks of the cell hold three blocks and are longer. (The second one lies where it lay.)
        const auto* inPhrase = project.containerOf (phraseId);
        ok = ok && inPhrase != nullptr && inPhrase->placements[0].inside->placements.size() == 3 && inPhrase->placements[1].inside->placements.size() == 3
                && near (inPhrase->placements[0].length, cellBefore + grown) && near (inPhrase->placements[1].length, cellBefore + grown) && near (inPhrase->placements[1].start, cellBefore)
                && near (project.find (phraseId)->length, phraseBefore + phraseGrown)
                && fileHolds (project.containerFile (phraseId), *inPhrase) && fileHolds (project.containerFile (cellId), changed);
        // The surface takes it from the library: the blocks of the phrase are longer (at their own scale), the cell too.
        const double phrase1Before = root.find (rootPhrase1)->length, phrase2Before = root.find (rootPhrase2)->length;
        project.resolveLinks (root);
        ok = ok && near (root.find (rootPhrase1)->length, phrase1Before + phraseGrown) && near (root.find (rootPhrase2)->length, phrase2Before + phraseGrown * 1.5)
                && near (root.find (rootCell)->length, cellBefore + grown) && root.flattened (notesOf (project)).placements.size() == 17;
        // The same content again writes nothing; and it is all there after the project is opened again.
        const auto stamp = project.containerFile (cellId).getLastModificationTime();
        juce::Thread::sleep (30);
        ok = ok && project.setContainer (cellId, changed).wasOk() && project.containerFile (cellId).getLastModificationTime() == stamp && project.saveSurface (root).wasOk();
        maket::Project again;
        Surface back;
        ok = ok && maket::Project::open (folder, again, said).wasOk() && again.loadSurface (back).wasOk()
                && back.flattened (notesOf (again)).toJson() == root.flattened (notesOf (project)).toJson() && back.flattened (notesOf (again)).placements.size() == 17;
        checkRow (ok, "A change inside a container of the library is kept with its snippet, and everything that holds a block of it follows: \"cell\" gets a third block, and "
                      "\"phrase\", which holds it twice, holds the longer cell twice and is itself longer. On the surface the two blocks of the phrase and the block of the cell "
                      "are longer, each at its own scale, and seventeen blocks play where twelve did. The files of both snippets say what the library holds; the same content "
                      "given again writes nothing. After the project is opened again all of it is there");
    }

    // --- Never inside itself ---
    {
        bool ok = project.containerOf (cellId) != nullptr && project.containerOf (phraseId) != nullptr;
        const auto cellWas = ok ? *project.containerOf (cellId) : Surface();
        // The cell inside the cell; the phrase (which holds the cell) inside the cell.
        auto withItself = ok ? *project.containerOf (cellId) : Surface();
        if (ok) withItself.addLinked (cellId, project.keptLookup() (cellId), withItself.tracks[0].id, 20000.0);
        auto withPhrase = ok ? *project.containerOf (cellId) : Surface();
        if (ok) withPhrase.addLinked (phraseId, project.keptLookup() (phraseId), withPhrase.tracks[0].id, 20000.0);
        // Hidden one level down, in a container that lives only where it stands.
        auto hidden = ok ? *project.containerOf (cellId) : Surface();
        if (ok) { const auto inner = hidden.addLinked (phraseId, project.keptLookup() (phraseId), hidden.tracks[0].id, 20000.0).id; hidden.group (juce::StringArray { inner }, "wrap"); }
        const auto refused = project.setContainer (cellId, withPhrase);
        ok = ok && project.setContainer (cellId, withItself).failed() && refused.failed() && refused.getErrorMessage().contains ("phrase") && project.setContainer (cellId, hidden).failed()
                && project.containerOf (cellId)->toJson() == cellWas.toJson() && fileHolds (project.containerFile (cellId), cellWas)
                && project.setContainer ("not a snippet", withItself).failed() && project.setContainer (figure, withItself).failed();

        // A loop written into the files by hand: the project opens, and one of the two links is cut.
        const auto loopFolder = work.getChildFile ("a loop of 13e");
        loopFolder.deleteRecursively();
        maket::Project loop;
        juce::String one, two, roll;
        ok = ok && maket::Project::create (loopFolder, rate, 442.0, loop).wasOk() && loop.addRoll ("figure", phrase (4, 500.0, 400.0), roll).wasOk();
        Surface first;
        const juce::String firstTrack = first.addTrack().id;
        first.addPlacement (roll, firstTrack, 0.0, 1900.0);
        ok = ok && loop.keepContainer ("one", first, one).wasOk();
        Surface second;
        const juce::String secondTrack = second.addTrack().id;
        second.addLinked (one, loop.keptLookup() (one), secondTrack, 0.0);
        ok = ok && loop.keepContainer ("two", second, two).wasOk();
        Surface looped = first;
        looped.addLinked (two, loop.keptLookup() (two), firstTrack, 5000.0);
        ok = ok && loop.containerFile (one).replaceWithText (looped.toJson(), false, false, "\n");
        maket::Project opened;
        juce::StringArray remarks;
        ok = ok && maket::Project::open (loopFolder, opened, remarks).wasOk() && opened.containerOf (one) != nullptr && opened.containerOf (two) != nullptr
                && ! opened.containerOf (one)->holdsLink (one) && ! opened.containerOf (two)->holdsLink (two)
                && ! (opened.containerOf (one)->holdsLink (two) && opened.containerOf (two)->holdsLink (one));
        checkRow (ok, "A container can never hold itself. Putting \"cell\" into \"cell\" is refused, and so is putting \"phrase\" into \"cell\", because the phrase holds the cell; "
                      "the refusal names it, also when the block is hidden inside a container that lives only where it stands. Nothing is written and the snippet stays as it "
                      "was. A loop that was written into the files by hand does not hang the project: it opens, and one of the two links is cut");
    }

    // --- In the library: a copy, a new name, taken out; a snippet inside that becomes shorter ---
    {
        juce::String copyId;
        bool ok = project.duplicate (cellId, copyId).wasOk() && project.find (copyId) != nullptr && project.find (copyId)->isContainer() && project.find (copyId)->name == "cell copy"
                  && project.containerOf (copyId) != nullptr && project.containerOf (copyId)->toJson() == project.containerOf (cellId)->toJson() && project.containerFile (copyId).existsAsFile();
        // The copy is a snippet of its own: a change in it leaves the original and the phrase alone.
        auto smaller = ok ? *project.containerOf (copyId) : Surface();
        if (ok) smaller.removePlacement (smaller.placements.back().id);
        ok = ok && project.setContainer (copyId, smaller).wasOk() && project.find (copyId)->blocks == 2 && project.find (cellId)->blocks == 3
                && project.containerOf (phraseId)->placements[0].inside->placements.size() == 3;
        // A new name is the name of every block of it.
        ok = ok && project.rename (cellId, "motif").wasOk() && project.containerOf (phraseId)->placements[0].name == "motif";
        project.resolveLinks (root);
        ok = ok && root.find (rootCell)->name == "motif" && root.find (rootPhrase1)->inside->placements[1].name == "motif";

        // A notes snippet inside becomes shorter: its block in the container keeps within it, and the container, and the blocks of it that showed all, follow.
        const double cellBefore = project.find (cellId)->length, rootCellBefore = root.find (rootCell)->length;
        ok = ok && project.saveRoll (figure, phrase (4, 500.0, 400.0)).wasOk();
        const double shorter = ok ? project.find (figure)->length : 0.0;
        const auto* cellNow = project.containerOf (cellId);
        ok = ok && shorter < figureLength && cellNow != nullptr && near (cellNow->placements[0].length, shorter) && near (cellNow->placements[2].length, shorter)
                && project.find (cellId)->length < cellBefore - 1.0;
        project.resolveLinks (root);
        ok = ok && near (root.find (rootCell)->length, project.find (cellId)->length) && root.find (rootCell)->length < rootCellBefore - 1.0;

        // Taken out of the library: its blocks, in the phrase and on the surface, are containers of their own with what they held.
        const auto flatBefore = root.flattened (notesOf (project)).toJson();
        ok = ok && project.remove (cellId).wasOk() && project.find (cellId) == nullptr && project.containerOf (cellId) == nullptr && ! project.containerFile (cellId).exists()
                && folder.getChildFile ("Trash").findChildFiles (juce::File::findFiles, false, cellId + ".surface*").size() == 1;
        const auto& inPhrase = project.containerOf (phraseId)->placements[0];
        ok = ok && inPhrase.isContainer() && ! inPhrase.isLinked() && inPhrase.inside->placements.size() == 3 && ! project.containerOf (phraseId)->holdsLink (cellId)
                && juce::JSON::parse (project.containerFile (phraseId).loadFileAsString())["placements"][0].hasProperty ("inside");
        project.resolveLinks (root);
        ok = ok && ! root.find (rootCell)->isLinked() && root.find (rootCell)->isContainer() && root.find (rootCell)->inside->placements.size() == 3 && root.countLinks (cellId) == 0
                && root.countLinks (phraseId) == 2 && root.flattened (notesOf (project)).toJson() == flatBefore;
        checkRow (ok, "In the library a container is a snippet like the others. Its copy is a container of its own that holds what the original held, and a change in the copy "
                      "leaves the original alone. A new name is the name of every block of it. When a snippet of notes that lies inside becomes shorter, its blocks in the "
                      "container keep within it, the container becomes shorter, and so do the blocks of it that showed all of it. Taken out of the library, its file goes to the "
                      "project's Trash folder and its blocks, on the surface and inside the other container, are containers of their own that play what they played");
    }

    // --- Several snippets of the list at once ---
    {
        maket::SnippetFolders folders;
        const juce::StringArray ids { "a", "b", "c", "d", "e", "f" };
        juce::String themes, sketches;
        bool ok = folders.add ("themes", {}, themes).wasOk() && folders.add ("sketches", {}, sketches).wasOk() && folders.put ("b", themes).wasOk() && folders.put ("c", themes).wasOk();
        // As shown: [themes b c] [sketches] a d e f
        const auto shown = folders.rows (ids);
        using F = maket::SnippetFolders;
        ok = ok && F::snippetsBetween (shown, "c", "d") == juce::StringArray { "c", "a", "d" } && F::snippetsBetween (shown, "d", "c") == juce::StringArray { "c", "a", "d" }
                && F::snippetsBetween (shown, "e", "e") == juce::StringArray { "e" } && F::snippetsBetween (shown, "b", "f").size() == 6
                && F::snippetsBetween (shown, "a", "zzz").isEmpty() && F::snippetsBetween (shown, themes, "a").isEmpty();
        // A closed folder's snippets are not shown, so a range passes over them.
        folders.setOpen (themes, false);
        ok = ok && F::snippetsBetween (folders.rows (ids), "a", "e") == juce::StringArray { "a", "d", "e" } && F::snippetsBetween (folders.rows (ids), "b", "e").isEmpty();
        folders.setOpen (themes, true);
        int moved = -1;
        ok = ok && folders.putAll ({ "c", "a", "d" }, sketches, &moved).wasOk() && moved == 3 && folders.folderOf ("c") == sketches && folders.folderOf ("a") == sketches
                && folders.folderOf ("d") == sketches && folders.folderOf ("b") == themes && folders.count (sketches, ids) == 3;
        // Those that lie there already are not counted; a folder that is not there moves none; back to the top.
        ok = ok && folders.putAll ({ "a", "e" }, sketches, &moved).wasOk() && moved == 1 && folders.putAll ({ "b", "f" }, "not a folder", &moved).failed() && moved == 0
                && folders.folderOf ("b") == themes && folders.folderOf ("f").isEmpty() && folders.putAll ({ "a", "c", "d", "e" }, {}, &moved).wasOk() && moved == 4
                && folders.count (sketches, ids) == 0;
        checkRow (ok, "Several snippets of the list are moved together. A shift click picks every snippet from the one clicked before up to the clicked one, as the list shows "
                      "them: the folders between are passed over, in either direction, and what lies in a closed folder is not among them. The picked snippets go into a folder, "
                      "or back to the top of the list, in one go; those that lie there already are not counted, and a folder that is not there moves none");
    }

    // --- The keys ---
    {
        maket::Bindings bindings (work.getChildFile ("keys of 13e.json"));
        const bool ok = bindings.get ("surface.keep").isEmpty() && bindings.get ("surface.unique").isEmpty() && bindings.allClashes().isEmpty()
                        && bindings.set ("surface.keep", maket::KeyChord::fromText ("cmd+G")).failed()
                        && bindings.set ("surface.keep", maket::KeyChord::fromText ("alt+cmd+K")).wasOk() && bindings.get ("surface.keep").toText() == "alt+cmd+K";
        checkRow (ok, "\"Keep in the library\" and \"Make unique\" are in the table of keys, under \"Build surface\", without a key of their own: one can be given to each, "
                      "and a key that is taken (cmd+G, of grouping) is refused");
    }

    // --- A large surface, three levels deep ---
    {
        const auto speedFolder = work.getChildFile ("speed of 13e");
        speedFolder.deleteRecursively();
        maket::Project large;
        juce::String roll, cell, group, section;
        bool ok = maket::Project::create (speedFolder, rate, 442.0, large).wasOk() && large.addRoll ("figure", phrase (8, 500.0, 400.0), roll).wasOk();
        const double rollLength = ok ? large.find (roll)->length : 0.0;
        // A cell of eight blocks on two tracks; a group of six cells and two loose blocks; a section of six groups.
        Surface inCell;
        { const auto a = inCell.addTrack().id, b = inCell.addTrack().id; for (int i = 0; i < 8; ++i) inCell.addPlacement (roll, i % 2 == 0 ? a : b, (i / 2) * rollLength, rollLength); }
        ok = ok && large.keepContainer ("cell", inCell, cell).wasOk();
        Surface inGroup;
        {
            const auto a = inGroup.addTrack().id, b = inGroup.addTrack().id;
            const double each = inCell.length();
            for (int i = 0; i < 6; ++i) inGroup.addLinked (cell, large.keptLookup() (cell), i % 2 == 0 ? a : b, (i / 2) * each);
            inGroup.addPlacement (roll, a, 3.0 * each, rollLength);
            inGroup.addPlacement (roll, b, 3.0 * each, rollLength);
        }
        ok = ok && large.keepContainer ("group", inGroup, group).wasOk();
        Surface inSection;
        {
            const auto a = inSection.addTrack().id, b = inSection.addTrack().id, c = inSection.addTrack().id;
            const double each = inGroup.length();
            for (int i = 0; i < 6; ++i) inSection.addLinked (group, large.keptLookup() (group), i % 3 == 0 ? a : i % 3 == 1 ? b : c, (i / 3) * each);
        }
        ok = ok && large.keepContainer ("section", inSection, section).wasOk();
        // Eight sections on eight tracks, some of them stretched.
        Surface big;
        for (int i = 0; i < 8; ++i)
        {
            const auto track = big.addTrack().id;
            const auto id = big.addLinked (section, large.keptLookup() (section), track, i * 5000.0).id;
            if (i % 3 == 1) big.setScale (id, 1.25);
        }
        ok = ok && large.saveSurface (big).wasOk();
        const auto fileBytes = large.surfaceFile().getSize();

        const auto isRoll = notesOf (large);
        const double t0 = juce::Time::getMillisecondCounterHiRes();
        Surface read;
        ok = ok && large.loadSurface (read).wasOk();                    // reads the file and fetches every inside
        const double t1 = juce::Time::getMillisecondCounterHiRes();
        const auto flat = read.flattened (isRoll);
        const double t2 = juce::Time::getMillisecondCounterHiRes();
        const int playing = (int) flat.placements.size();

        // A change in the innermost container: one more block in the cell.
        auto changed = ok ? *large.containerOf (cell) : Surface();
        if (ok) changed.addPlacement (roll, changed.tracks[0].id, 4.0 * rollLength, rollLength);
        const double t3 = juce::Time::getMillisecondCounterHiRes();
        ok = ok && large.setContainer (cell, changed).wasOk();          // the three container snippets are brought up to date and written
        const double t4 = juce::Time::getMillisecondCounterHiRes();
        large.resolveLinks (read);
        const auto flatAfter = read.flattened (isRoll);
        const double t5 = juce::Time::getMillisecondCounterHiRes();
        const int playingAfter = (int) flatAfter.placements.size();

        const double loadMs = t1 - t0, flatMs = t2 - t1, keepMs = t4 - t3, followMs = t5 - t4;
        ok = ok && playing == 8 * 6 * (6 * 8 + 2) && playingAfter == 8 * 6 * (6 * 9 + 2) && fileBytes < 12000
                && loadMs < 500.0 && flatMs < 500.0 && keepMs < 500.0 && followMs < 1000.0;
        checkRow (ok, "A large surface with containers three levels deep: eight sections, each of six groups, each of six cells of eight blocks and two loose blocks, all kept "
                      "in the library, so that " + juce::String (playing) + " blocks play. Its file is " + juce::String ((double) fileBytes / 1000.0, 1) + " kB, because it names "
                      "its eight containers and holds nothing of their insides. Reading it and fetching every inside takes " + juce::String (loadMs, 1) + " ms, working out what "
                      "plays " + juce::String (flatMs, 1) + " ms. One more block in the cell, the innermost container: keeping it, with the two snippets that hold it, takes "
                      + juce::String (keepMs, 1) + " ms, and bringing the surface up to date and working out the " + juce::String (playingAfter) + " blocks that play then "
                      + juce::String (followMs, 1) + " ms (each has to stay under half a second, the last under a second)");
    }

    // --- A project to try the whole step on ---
    {
        const auto trial = temp.getChildFile ("written by Maket").getChildFile ("Step 13 by Maket");
        trial.deleteRecursively();
        maket::Project made;
        juce::String fig, ans, tone, cell, phr;
        bool ok = maket::Project::create (trial, rate, 442.0, made).wasOk()
                  && made.addRoll ("figure", phrase (8, 500.0, 400.0), fig).wasOk() && made.addRoll ("answer", phrase (6, 700.0, 500.0), ans).wasOk();
        const auto wav = work.getChildFile ("a tone for 13e.wav");
        ok = ok && writeTone (wav, 330.0) && made.importSound (wav, tone, said).wasOk();
        const double figLength = ok ? made.find (fig)->length : 0.0, ansLength = ok ? made.find (ans)->length : 0.0;

        // "cell": the figure with the tone under it. "phrase": the cell twice, the second time slower, and the answer.
        Surface inCell;
        { const auto a = inCell.addTrack().id, b = inCell.addTrack().id; inCell.tracks[0].name = "Notes"; inCell.tracks[1].name = "Sound";
          inCell.addPlacement (fig, a, 0.0, figLength); inCell.addPlacement (tone, b, 500.0, 2000.0, true); }
        ok = ok && made.keepContainer ("cell", inCell, cell).wasOk();
        Surface inPhrase;
        {
            const auto a = inPhrase.addTrack().id, b = inPhrase.addTrack().id;
            inPhrase.tracks[0].name = "Cells"; inPhrase.tracks[1].name = "Answer";
            inPhrase.addLinked (cell, made.keptLookup() (cell), a, 0.0);
            const auto second = inPhrase.addLinked (cell, made.keptLookup() (cell), a, 5000.0).id;
            inPhrase.setScale (second, 1.5);
            inPhrase.addPlacement (ans, b, 2000.0, ansLength);
        }
        ok = ok && made.keepContainer ("phrase", inPhrase, phr).wasOk();

        juce::String containers, material;
        ok = ok && made.changeFolders ([&] (maket::SnippetFolders& f)
        {
            if (const auto r = f.add ("containers", {}, containers); r.failed()) return r;
            if (const auto r = f.add ("material", {}, material); r.failed()) return r;
            if (const auto r = f.putAll ({ cell, phr }, containers); r.failed()) return r;
            return f.putAll ({ fig, ans, tone }, material);
        }).wasOk();

        // The surface: a minute and a half laid out on the proportion strip, with a mark at the golden section.
        Surface surface;
        const auto upper = surface.addTrack().id, middle = surface.addTrack().id, lower = surface.addTrack().id;
        surface.addTrack();
        surface.tracks[0].name = "Phrases"; surface.tracks[1].name = "Notes"; surface.tracks[2].name = "Sound"; surface.tracks[3].name = "Free";
        surface.strip.surfaceLength = 90000.0;
        surface.strip.shown = true;
        if (auto* mark = surface.addMark ("turn", 0.5)) ok = ok && surface.setMark (mark->id, "golden").wasOk();
        const double turn = 90000.0 * (1.0 - 1.0 / 1.6180339887498949);         // the smaller part first
        // The phrase at the start, and again from the golden section, slower; the cell alone as a window; a variant;
        // a container that lives where it stands; a stretched block of notes; loose blocks to group and keep.
        const auto first = surface.addLinked (phr, made.keptLookup() (phr), upper, 0.0).id;
        const auto again = surface.addLinked (phr, made.keptLookup() (phr), upper, std::round (90000.0 - turn)).id;
        ok = ok && surface.setScale (again, 1.25).isEmpty();
        const auto window = surface.addLinked (cell, made.keptLookup() (cell), middle, 16000.0).id;
        if (auto* p = surface.find (window)) { p->stretch = false; p->offset = 1000.0; p->length = 2000.0; }
        const auto variant = surface.addLinked (cell, made.keptLookup() (cell), middle, 24000.0).id;
        if (auto* p = surface.find (variant)) { p->link.clear(); p->name = "cell variant"; p->inside->name = p->name; p->inside->placements.pop_back(); }
        const juce::String ownNotes = surface.addPlacement (fig, middle, 40000.0, figLength).id, ownSound = surface.addPlacement (tone, lower, 41000.0, 2000.0, true).id;
        const auto own = surface.group (juce::StringArray { ownNotes, ownSound }, "lives here");
        const auto stretched = surface.addPlacement (ans, lower, 30000.0, ansLength).id;
        ok = ok && surface.setStretch (stretched, true) && surface.setScale (stretched, 2.0).isEmpty();
        surface.addPlacement (fig, middle, 80000.0, figLength);
        surface.addPlacement (ans, lower, 81000.0, ansLength);
        ok = ok && first.isNotEmpty() && own.isNotEmpty() && surface.placements.size() == 8 && made.saveSurface (surface).wasOk();

        maket::Project opened;
        Surface back;
        juce::StringArray remarksOnOpening;
        ok = ok && maket::Project::open (trial, opened, remarksOnOpening).wasOk() && remarksOnOpening.isEmpty() && opened.getSnippets().size() == 5 && opened.getFolders().count (containers, opened.snippetIds()) == 2
                && opened.loadSurface (back).wasOk() && back.placements.size() == 8 && back.strip.shown && back.marksShown().size() == 1
                && back.find (first) != nullptr && back.find (first)->isLinked() && back.find (first)->inside->placements.size() == 3
                && back.find (first)->inside->placements[1].isLinked() && near (back.find (first)->inside->placements[1].scale, 1.5)
                && back.find (again) != nullptr && near (back.find (again)->scale, 1.25) && back.find (window) != nullptr && near (back.find (window)->offset, 1000.0)
                && back.find (variant) != nullptr && ! back.find (variant)->isLinked() && back.find (variant)->inside->placements.size() == 1
                && back.find (own) != nullptr && ! back.find (own)->isLinked() && back.countLinks (cell) == 5 && back.countLinks (phr) == 2
                && back.flattened (notesOf (opened)).toJson() == surface.flattened (notesOf (made)).toJson();
        checkRow (ok, "A project to try the whole of step 13 on is written to `Temp/written by Maket/Step 13 by Maket`: two snippets of notes and a sound in the folder "
                      "\"material\", and two containers of the library in the folder \"containers\": \"cell\" (the figure with a sound under it) and \"phrase\" (the cell twice, "
                      "the second time at x1.50, and the answer). The surface of a minute and a half shows its proportion strip with a mark at the golden section. On it the "
                      "phrase lies at the start and again from that mark at x1.25; the cell lies alone as a window; a variant of the cell holds one block less; a container "
                      "lives only where it stands; a block of notes is stretched to x2.00; two loose blocks wait to be grouped and kept. Opened again it has all of it");
    }
    line();
}
