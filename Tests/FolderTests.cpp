// FolderTests.cpp — stage 13d.1 (15a of the plan, pulled forward): folders in the list of snippets. Folders made,
// named and nested, snippets and folders moved, the list as it is shown, a folder taken away, and the folders kept
// with the project.

#include <JuceHeader.h>

#include "TestReport.h"
#include "../Source/Model/Project.h"
#include "../Source/Model/SnippetFolders.h"
#include "../Source/Model/Surface.h"

using namespace testreport;
using maket::SnippetFolders;

namespace
{
    /** The list as one line: "[strings [high a] b] c" with folders in brackets; a closed folder as "[strings ...]". */
    juce::String shown (const SnippetFolders& folders, const juce::StringArray& ids, bool closedToo = false)
    {
        juce::String text;
        int depth = 0;
        const auto close = [&] (int to) { while (depth > to) { text = text.trimEnd() + "] "; --depth; } };
        for (const auto& row : folders.rows (ids, closedToo))
        {
            close (row.depth);
            if (row.isFolder)
            {
                const auto* f = folders.find (row.id);
                text << "[" << (f != nullptr ? f->name : juce::String ("?")) << " ";
                if (f != nullptr && ! f->open && ! closedToo) text << "... ";
                ++depth;
            }
            else text << row.id << " ";
        }
        close (0);
        return text.trim();
    }

    maket::Roll phrase (int notes)
    {
        maket::Roll roll;
        roll.voices.emplace_back();
        roll.voices[0].name = "line";
        for (int i = 0; i < notes; ++i)
        {
            maket::Chord chord;
            chord.onset = i * 500.0;
            maket::Note note;
            note.cents = 6000.0 + 200.0 * (double) ((i * 3) % 7);
            note.duration = 400.0;
            note.velocity = 90;
            chord.notes.push_back (note);
            roll.voices[0].chords.push_back (chord);
        }
        return roll;
    }
}

void testFolders (const juce::File& work, const juce::File& temp)
{
    line ("## 66. Folders in the list of snippets (stage 13d.1)");
    line();
    line ("The list of snippets can be ordered in folders: made, named, one inside another, snippets and folders moved from one to another. A folder is a place in the list; "
          "the snippets' files stay where they are in the project's folder. These rows are about the folders themselves and about how they are kept; the list, the menus and "
          "dragging are tried by hand.");
    line();
    line ("| Check | Passed |");
    line ("|---|---|");

    const juce::StringArray ids { "a", "b", "c", "d", "e" };
    SnippetFolders folders;
    juce::String strings, high, winds, none;

    // --- Made, named, nested ---
    {
        bool ok = folders.isEmpty() && shown (folders, ids) == "a b c d e";
        ok = ok && folders.add ("strings", {}, strings).wasOk() && folders.add ("  high ", strings, high).wasOk() && folders.add ("winds", {}, winds).wasOk();
        ok = ok && strings != high && high != winds && strings.startsWith ("f") && folders.all().size() == 3 && folders.find (high) != nullptr
                && folders.find (high)->name == "high" && folders.find (high)->parent == strings && folders.find (high)->open;
        ok = ok && folders.add ("   ", {}, none).failed() && folders.add ("lost", "not a folder", none).failed() && none.isEmpty() && folders.all().size() == 3;
        ok = ok && folders.path (high) == "strings / high" && folders.path (winds) == "winds" && folders.depthOf (high) == 1 && folders.depthOf (strings) == 0
                && folders.isInside (high, strings) && folders.isInside (strings, strings) && ! folders.isInside (strings, high) && ! folders.isInside (winds, strings);
        ok = ok && folders.rename (winds, " brass ").wasOk() && folders.find (winds)->name == "brass" && folders.rename (winds, "").failed() && folders.rename ("not a folder", "x").failed()
                && folders.rename (winds, "winds").wasOk();
        ok = ok && shown (folders, ids) == "[strings [high]] [winds] a b c d e";
        checkRow (ok, "Folders are made with a name, at the top of the list or inside another folder, and renamed. A folder without a name, or inside a folder that is not there, "
                      "is refused. Each knows where it lies: \"strings / high\" is one deep. In the list the folders of a level come first, in the order they were made, then its snippets");
    }

    // --- Snippets in folders; the list as it is shown ---
    {
        bool ok = folders.put ("a", strings).wasOk() && folders.put ("c", high).wasOk() && folders.put ("d", high).wasOk() && folders.put ("e", winds).wasOk();
        ok = ok && folders.folderOf ("a") == strings && folders.folderOf ("c") == high && folders.folderOf ("b").isEmpty()
                && shown (folders, ids) == "[strings [high c d] a] [winds e] b";
        // The rows carry their depth.
        const auto rows = folders.rows (ids);
        ok = ok && rows.size() == 8 && rows[0].isFolder && rows[0].depth == 0 && rows[1].isFolder && rows[1].depth == 1 && ! rows[2].isFolder && rows[2].id == "c" && rows[2].depth == 2
                && rows[4].id == "a" && rows[4].depth == 1 && rows[7].id == "b" && rows[7].depth == 0;
        ok = ok && folders.count (strings, ids) == 3 && folders.count (high, ids) == 2 && folders.count (winds, ids) == 1 && folders.count (strings, { "a", "c" }) == 2;
        // Closed.
        ok = ok && folders.setOpen (strings, false) && ! folders.setOpen (strings, false) && ! folders.setOpen ("not a folder", false)
                && shown (folders, ids) == "[strings ...] [winds e] b" && shown (folders, ids, true) == "[strings [high c d] a] [winds e] b";
        ok = ok && folders.setOpen (strings, true) && folders.setOpen (high, false) && shown (folders, ids) == "[strings [high ...] a] [winds e] b" && folders.setOpen (high, true);
        // Moved on, and back to the top; a folder that is not there is refused, and the snippet stays.
        ok = ok && folders.put ("a", winds).wasOk() && folders.put ("e", {}).wasOk() && shown (folders, ids) == "[strings [high c d]] [winds a] b e"
                && folders.put ("b", "not a folder").failed() && folders.folderOf ("b").isEmpty() && folders.put ("a", strings).wasOk() && folders.put ("e", winds).wasOk();
        checkRow (ok, "A snippet is put in a folder, moved to another and back to the top of the list; the snippets of a folder stand in the library's order. A folder counts what "
                      "lies in it, the folders inside it too (three in \"strings\", two of them in \"high\"). A closed folder shows as one row; what lies in it is left out of the list "
                      "and is still there");
    }

    // --- Folders moved ---
    {
        bool ok = folders.moveFolder (winds, high).wasOk() && folders.path (winds) == "strings / high / winds" && shown (folders, ids) == "[strings [high [winds e] c d] a] b";
        ok = ok && folders.moveFolder (strings, strings).failed() && folders.moveFolder (strings, winds).failed() && folders.moveFolder (strings, high).failed()
                && folders.moveFolder (winds, "not a folder").failed() && folders.moveFolder ("not a folder", {}).failed()
                && shown (folders, ids) == "[strings [high [winds e] c d] a] b";
        ok = ok && folders.moveFolder (high, {}).wasOk() && shown (folders, ids) == "[strings a] [high [winds e] c d] b" && folders.count (strings, ids) == 1 && folders.count (high, ids) == 3;
        ok = ok && folders.moveFolder (winds, {}).wasOk() && folders.moveFolder (high, strings).wasOk() && shown (folders, ids) == "[strings [high c d] a] [winds e] b";
        checkRow (ok, "A folder is moved into another one with all that lies in it, and back to the top. It cannot go into itself or into a folder that lies in it: that is refused "
                      "and the list stays as it was");
    }

    // --- A folder taken away ---
    {
        auto kept = folders;
        bool ok = kept.remove (high).wasOk() && kept.find (high) == nullptr && shown (kept, ids) == "[strings a c d] [winds e] b" && kept.folderOf ("c") == strings;
        kept = folders;
        ok = ok && kept.remove (strings).wasOk() && shown (kept, ids) == "[winds e] [high c d] a b" && kept.folderOf ("a").isEmpty() && kept.find (high)->parent.isEmpty();
        ok = ok && kept.remove (strings).failed() && kept.remove (high).wasOk() && kept.remove (winds).wasOk() && kept.isEmpty() && shown (kept, ids) == "a b c d e";
        // A snippet that leaves the library.
        kept = folders;
        kept.forget ("c");
        ok = ok && kept.folderOf ("c").isEmpty() && kept.count (high, ids) == 1;
        checkRow (ok, "Taking a folder away removes no snippet: what lay in it, snippets and folders, goes to the folder it lay in, or to the top of the list. With every folder "
                      "taken away the list is the plain list again");
    }

    // --- Written and read ---
    {
        folders.setOpen (winds, false);
        const auto stored = juce::JSON::parse (juce::JSON::toString (folders.toVar()));
        SnippetFolders back;
        back.fromVar (stored, ids);
        bool ok = shown (back, ids) == shown (folders, ids) && shown (back, ids, true) == "[strings [high c d] a] [winds e] b" && back.find (winds) != nullptr && ! back.find (winds)->open
                  && back.find (high)->parent == strings && juce::JSON::toString (back.toVar()) == juce::JSON::toString (folders.toVar());
        // A snippet that is no longer in the library is left out.
        back.fromVar (stored, { "a", "b", "c" });
        ok = ok && back.folderOf ("d").isEmpty() && back.folderOf ("c") == high && back.count (strings, { "a", "b", "c", "d", "e" }) == 2;
        // A damaged list is put right: a folder whose parent is not there, two folders each in the other, a folder twice, a snippet in two folders.
        const auto damaged = juce::JSON::parse (R"([ { "id": "f1", "name": "one", "in": "gone", "snippets": ["a"] },
                                                      { "id": "f2", "name": "two", "in": "f3" }, { "id": "f3", "name": "three", "in": "f2", "snippets": ["a", "b", "zzz"] },
                                                      { "id": "f1", "name": "again" }, { "id": "f4", "name": "" } ])");
        back.fromVar (damaged, ids);
        ok = ok && back.all().size() == 4 && back.find ("f1")->parent.isEmpty() && back.find ("f1")->name == "one" && back.folderOf ("a") == "f1" && back.folderOf ("b") == "f3"
                && back.folderOf ("zzz").isEmpty() && back.find ("f4")->name == "folder" && back.rows (ids).size() == 9;
        back.fromVar (juce::var(), ids);
        ok = ok && back.isEmpty() && shown (back, ids) == "a b c d e";
        checkRow (ok, "The folders are written as a list and read back the same: names, what lies in what, which are closed. A snippet that is no longer in the library is left "
                      "out. A damaged list is put right instead of refused: a folder whose own folder is missing comes to the top, two folders that each lie in the other are parted, "
                      "and every snippet is in the list once");
    }

    // --- With the project ---
    {
        const auto folder = temp.getChildFile ("written by Maket").getChildFile ("Folders of 13d by Maket");
        folder.deleteRecursively();
        maket::Project project;
        juce::StringArray said;
        bool ok = maket::Project::create (folder, 48000.0, 442.0, project).wasOk();
        juce::StringArray made;
        const char* names[] = { "opening", "opening, fast", "answer", "answer, low", "bridge", "ending", "sketch 1", "sketch 2" };
        for (int i = 0; ok && i < 8; ++i)
        {
            juce::String id;
            ok = project.addRoll (names[i], phrase (5 + i), id).wasOk();
            made.add (id);
        }
        const auto wav = work.getChildFile ("a tone for 13d1.wav");
        wav.deleteFile();
        {
            juce::AudioBuffer<float> buffer (1, 96000);
            for (int i = 0; i < 96000; ++i) buffer.setSample (0, i, (float) (0.4 * std::sin (2.0 * 3.14159265358979323846 * 220.0 * i / 48000.0) * std::exp (-i / 50000.0)));
            std::unique_ptr<juce::OutputStream> stream = wav.createOutputStream();
            juce::WavAudioFormat format;
            auto writer = stream != nullptr ? format.createWriterFor (stream, juce::AudioFormatWriterOptions().withSampleRate (48000.0).withNumChannels (1).withBitsPerSample (24)) : nullptr;
            ok = ok && writer != nullptr && writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
        }
        juce::String tone;
        ok = ok && project.importSound (wav, tone, said).wasOk();
        // A project without folders is written as before.
        const auto file = folder.getChildFile ("project.json");
        ok = ok && project.getFolders().isEmpty() && ! file.loadFileAsString().contains ("\"folders\"") && project.snippetIds().size() == 9;

        juce::String themes, fast, sketches, sounds;
        ok = ok && project.changeFolders ([&] (SnippetFolders& f)
        {
            if (const auto r = f.add ("themes", {}, themes); r.failed()) return r;
            if (const auto r = f.add ("fast and low", themes, fast); r.failed()) return r;
            if (const auto r = f.add ("sketches", {}, sketches); r.failed()) return r;
            if (const auto r = f.add ("sounds", {}, sounds); r.failed()) return r;
            for (int i : { 0, 2 }) f.put (made[i], themes);
            for (int i : { 1, 3 }) f.put (made[i], fast);
            for (int i : { 6, 7 }) f.put (made[i], sketches);
            f.setOpen (sketches, false);
            return f.put (tone, sounds);
        }).wasOk();
        ok = ok && file.loadFileAsString().contains ("\"folders\"") && project.getFolders().all().size() == 4;
        // A change that is refused writes nothing and changes nothing.
        const auto before = file.loadFileAsString();
        ok = ok && project.changeFolders ([&] (SnippetFolders& f) { f.put (made[4], themes); return f.moveFolder (themes, fast); }).failed()
                && file.loadFileAsString() == before && project.getFolders().folderOf (made[4]).isEmpty();
        // A copy lies in the folder of its original; a snippet that is removed leaves its folder.
        juce::String copy;
        ok = ok && project.duplicate (made[1], copy).wasOk() && project.getFolders().folderOf (copy) == fast && project.remove (made[3]).wasOk()
                && project.getFolders().count (fast, project.snippetIds()) == 2 && project.getFolders().count (themes, project.snippetIds()) == 4;
        // A surface, so that the list beside it has something to be dragged from.
        maket::Surface surface;
        const auto upper = surface.addTrack().id;
        surface.addTrack();
        surface.strip.surfaceLength = 30000.0;
        if (const auto* info = project.find (made[0])) surface.addPlacement (made[0], upper, 0.0, info->length);
        ok = ok && project.saveSurface (surface).wasOk();

        maket::Project again;
        ok = ok && maket::Project::open (folder, again, said).wasOk() && again.getFolders().all().size() == 4 && again.snippetIds().size() == 9;
        if (ok)
        {
            const auto& f = again.getFolders();
            const auto all = again.snippetIds();
            ok = f.path (fast) == "themes / fast and low" && f.folderOf (copy) == fast && f.folderOf (tone) == sounds && f.find (sketches) != nullptr && ! f.find (sketches)->open
                 && f.find (themes)->open && f.folderOf (made[4]).isEmpty() && f.folderOf (made[5]).isEmpty() && f.count (themes, all) == 4 && f.count (sketches, all) == 2
                 && f.rows (all).size() == 4 + 9 - 2 && f.rows (all, true).size() == 4 + 9;
        }
        checkRow (ok, "A project keeps its folders in its own file: a project without folders is written as before. A change that is refused writes nothing. A duplicated snippet "
                      "lies in the folder of its original, and a removed snippet leaves its folder. A project to try this stage on is written to "
                      "`Temp/written by Maket/Folders of 13d by Maket`: nine snippets, four of them in \"themes\" (two of those in \"themes / fast and low\"), two in \"sketches\", "
                      "which is closed, a sound in \"sounds\", and two at the top. Opened again it has all of it");
    }
    line();
}
