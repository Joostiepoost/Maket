// RollStripTests.cpp — stage 13a.2: the proportion strip of a roll. Its frames (the whole snippet, the notes that were
// taken, a span), its marks, what a dragged time catches on, the strip as a step of the roll's undo, and the strip
// kept with the snippet in a project.

#include <JuceHeader.h>

#include "TestReport.h"
#include "../Source/Engine/Playing.h"
#include "../Source/Model/Project.h"
#include "../Source/Model/Proportion.h"
#include "../Source/Model/ProportionStrip.h"
#include "../Source/Model/RollEdit.h"

using namespace testreport;
using maket::ProportionStrip;
namespace prop = maket::proportion;

namespace
{
    bool near (double a, double b, double within = 1.0e-9)      { return std::abs (a - b) < within; }

    bool contains (const std::vector<double>& times, double ms)
    {
        for (double t : times) if (near (t, ms, 1.0e-6)) return true;
        return false;
    }

    /** The strip of a roll as the editor makes it: the whole snippet is its frame. */
    ProportionStrip rollStrip()
    {
        ProportionStrip strip;
        strip.frame = "snippet";
        return strip;
    }

    bool rollFrame (const juce::String& key)    { return key == "snippet" || key == "span" || key == "notes"; }

    /** One voice with a note every `every` ms, each `lasting` ms long. */
    maket::Roll phrase (int notes, double every, double lasting)
    {
        maket::Roll roll;
        roll.voices.emplace_back();
        for (int i = 0; i < notes; ++i)
        {
            maket::Chord chord;
            chord.onset = i * every;
            maket::Note note;
            note.cents = 6000.0 + 100.0 * ((i * 5) % 12);
            note.duration = lasting;
            note.velocity = 90;
            chord.notes.push_back (note);
            roll.voices[0].chords.push_back (chord);
        }
        return roll;
    }
}

void testRollStrip (const juce::File& work, const juce::File& temp)
{
    line ("## 62. The proportion strip of a roll (stage 13a.2)");
    line();
    line ("The strip of stage 13a lies under the time ruler of a roll as well. There it measures the whole snippet, the stretch of the notes "
          "that were selected when they were taken as its frame, or a span. These rows are about those frames, the marks in them, what a dragged "
          "note catches on, the strip as a step of the roll's undo, and the strip kept with the snippet. The strip's arithmetic is that of section 61: "
          "both surfaces use the same code.");
    line();
    line ("| Check | Passed |");
    line ("|---|---|");

    const double phi = 1.6180339887498949;

    // --- The frames ---
    {
        auto strip = rollStrip();
        auto f = strip.frameInRoll (8000.0);
        bool ok = f.key == "snippet" && near (f.start, 0.0) && near (f.length, 8000.0) && f.isValid();
        ok = ok && ! strip.frameInRoll (0.0).isValid();                             // an empty roll: nothing to measure
        strip.surfaceLength = 60000.0;
        f = strip.frameInRoll (8000.0);
        ok = ok && f.key == "snippet" && near (f.length, 60000.0);
        strip.surfaceLength = 0.0;
        strip.frameSpan (6000.0, 2000.0);                                           // drawn from right to left
        f = strip.frameInRoll (8000.0);
        ok = ok && strip.frame == "span" && f.key == "span" && near (f.start, 2000.0) && near (f.length, 4000.0);
        strip.frameNotes (1500.0, 5500.0, "3 notes");
        f = strip.frameInRoll (8000.0);
        ok = ok && strip.frame == "notes" && f.key == "notes" && near (f.start, 1500.0) && near (f.end(), 5500.0) && strip.hasSpan();    // the span is still there to go back to
        strip.frame = "span";
        ok = ok && strip.frameInRoll (8000.0).key == "span";
        checkRow (ok, "The frame of a roll's strip: the whole snippet from 0 to the end of its last note, or to a length set for the strip; a span, also drawn from right to left; "
                      "the stretch of the notes that were taken, with their number; the span stays to go back to");
    }
    {
        auto strip = rollStrip();
        strip.frameSpan (1000.0, 1004.0);
        bool ok = ! strip.hasSpan() && strip.frameInRoll (8000.0).key == "snippet";
        strip.frameNotes (2000.0, 2005.0, "1 note");
        ok = ok && ! strip.hasNotes() && strip.frameInRoll (8000.0).key == "snippet" && near (strip.frameInRoll (8000.0).length, 8000.0);
        strip.frameNotes (2000.0, 2010.0, "1 note");
        ok = ok && strip.hasNotes() && strip.frameInRoll (8000.0).key == "notes";
        checkRow (ok, "A span or a stretch of notes under 10 ms is no frame: the strip measures the whole snippet then");
    }
    {
        // The stretch of selected notes, as the editor takes it: from the first beginning to the last end.
        const auto roll = phrase (8, 500.0, 400.0);
        maket::RollSelection chosen;
        chosen.notes.insert ({ 0, 2, 0 });
        chosen.notes.insert ({ 0, 3, 0 });
        chosen.notes.insert ({ 0, 5, 0 });
        const auto sum = maket::edit::summary (roll, chosen);
        auto strip = rollStrip();
        strip.frameNotes (sum.firstOnset, sum.lastEnd, juce::String (sum.notes) + " notes");
        const auto f = strip.frameInRoll (roll.length());
        bool ok = sum.notes == 3 && near (f.start, 1000.0) && near (f.end(), 2900.0) && strip.notesName == "3 notes";
        // One note alone: its own length.
        maket::RollSelection one;
        one.notes.insert ({ 0, 7, 0 });
        const auto single = maket::edit::summary (roll, one);
        strip.frameNotes (single.firstOnset, single.lastEnd, "1 note");
        ok = ok && near (strip.frameInRoll (roll.length()).start, 3500.0) && near (strip.frameInRoll (roll.length()).length, 400.0);
        checkRow (ok, "Selected notes as the frame: three notes of a phrase give the stretch from where the first begins (1000 ms) to where the last one ends (2900 ms); "
                      "one note alone gives its own length");
    }

    // --- Marks ---
    {
        auto strip = rollStrip();
        bool ok = strip.addMark ("snippet", "a", 0.25) != nullptr && strip.addMark ("snippet", "", 0.5) != nullptr;      // the second gets the next free name
        ok = ok && strip.marksOf ("snippet").size() == 2 && strip.marksOf ("snippet")[1]->name == "m1";
        ok = ok && strip.addMark ("snippet", "a", 0.75) == nullptr && strip.addMark ("snippet", "2x", 0.75) == nullptr;     // taken, and no name
        strip.frameNotes (2000.0, 6000.0, "4 notes");
        const auto inNotes = strip.addMark ("notes", "peak", 0.0)->id;
        ok = ok && strip.setMark (inNotes, "1/phi").wasOk() && strip.marksOf ("notes").size() == 1 && strip.marksOf ("snippet").size() == 2 && strip.marksOf ("span").empty();
        auto f = strip.frameInRoll (8000.0);
        ok = ok && near (f.at (strip.findMark (inNotes)->position), 2000.0 + 4000.0 / phi, 1.0e-6);
        // Other notes taken: the mark keeps its proportion in the new stretch.
        strip.frameNotes (0.0, 1000.0, "2 notes");
        f = strip.frameInRoll (8000.0);
        ok = ok && near (f.at (strip.findMark (inNotes)->position), 1000.0 / phi, 1.0e-6);
        strip.frame = "snippet";
        ok = ok && strip.splitIntoMarks ("snippet", "3:5:8", "r") == 2 && strip.marksOf ("snippet").size() == 4
                && near (strip.marksOf ("snippet")[2]->position, 3.0 / 16.0) && near (strip.marksOf ("snippet")[3]->position, 0.5);
        strip.removeMarksOf ("snippet");
        ok = ok && strip.marksOf ("snippet").empty() && strip.marks.size() == 1;
        checkRow (ok, "Marks in a roll belong to one frame each (the snippet, the notes, the span): a mark at 1/phi of four taken notes lies at their golden section, and keeps that "
                      "proportion when other notes are taken; 3:5:8 splits the snippet by marks at 3/16 and 1/2; the marks of one frame are removed without the others");
    }

    // --- The lines ---
    {
        auto strip = rollStrip();
        strip.denominators = prop::parseList ("2,3,4");
        strip.finer = false;
        strip.frameNotes (2000.0, 6000.0, "4 notes");
        strip.addMark ("notes", "x", 0.1);
        const auto f = strip.frameInRoll (8000.0);
        const auto lines = strip.lines (f, 0.1), all = strip.times (f, 0.1);
        bool ok = contains (lines, 4000.0) && contains (lines, 2000.0 + 4000.0 / 3.0) && contains (lines, 3000.0) && ! contains (lines, 2400.0);
        ok = ok && contains (all, 2000.0) && contains (all, 6000.0) && contains (all, 2400.0) && contains (all, 4000.0);
        strip.series = "golden:1";
        ok = ok && contains (strip.lines (f, 0.1), 2000.0 + 4000.0 / phi);
        checkRow (ok, "The lines of a frame of notes from 2000 to 6000 ms with the divisions 2, 3 and 4: 3000, 3333.33, 4000 ... and the golden section at 4472.14 when it is shown; "
                      "with the frame's two ends and its marks they are what the strip draws");
    }

    // --- Catching ---
    {
        const std::vector<double> holds { 0.0, 8000.0, 3090.0 };       // the frame's ends and a mark
        const std::vector<double> lines { 2000.0, 3000.0, 4000.0 };
        const double reach = 80.0;                                      // 8 pixels at this zoom
        auto c = maket::catchTime (3050.0, holds, lines, reach);
        bool ok = c.caught() && near (c.at, 3090.0) && near (c.shift, 40.0);        // the mark holds before the nearer line
        c = maket::catchTime (2950.0, holds, lines, reach);
        ok = ok && c.caught() && near (c.at, 3000.0) && near (c.shift, 50.0);       // only the line is near
        c = maket::catchTime (2930.0, holds, lines, reach);
        ok = ok && ! c.caught() && near (c.shift, 0.0);                             // a line catches within three quarters of the reach
        c = maket::catchTime (7925.0, holds, lines, reach);
        ok = ok && c.caught() && near (c.at, 8000.0);
        ok = ok && ! maket::catchTime (5000.0, holds, lines, reach).caught() && ! maket::catchTime (5000.0, {}, {}, reach).caught();
        checkRow (ok, "A dragged time catches on the strip: a mark or an end of the frame within the reach (8 pixels) holds first, a drawn line within three quarters of it after that, "
                      "and further off nothing holds");
    }
    {
        const std::vector<double> holds { 0.0, 8000.0 };
        const std::vector<double> lines { 2000.0, 4000.0, 6000.0 };
        const double reach = 80.0;
        // Notes from 1970 to 3400: the start is near 2000.
        auto c = maket::catchStretch (1970.0, 3400.0, holds, lines, reach);
        bool ok = c.caught() && ! c.end && near (c.shift, 30.0) && near (c.at, 2000.0);
        // From 2600 to 4020: the end is near 4000.
        c = maket::catchStretch (2600.0, 4020.0, holds, lines, reach);
        ok = ok && c.caught() && c.end && near (c.shift, -20.0) && near (c.at, 4000.0);
        // Both near: the nearer one wins.
        c = maket::catchStretch (1960.0, 4010.0, holds, lines, reach);
        ok = ok && c.caught() && c.end && near (c.shift, -10.0);
        c = maket::catchStretch (1990.0, 4040.0, holds, lines, reach);
        ok = ok && c.caught() && ! c.end && near (c.shift, 10.0);
        // Neither near.
        ok = ok && ! maket::catchStretch (2500.0, 3500.0, holds, lines, reach).caught();
        checkRow (ok, "Notes that are dragged together catch as one stretch: where the first of them begins or where the last one ends, whichever is nearer to a line");
    }

    // --- Undo ---
    {
        const auto first = std::make_shared<const maket::Roll> (phrase (4, 500.0, 400.0));
        const auto second = std::make_shared<const maket::Roll> (phrase (5, 500.0, 400.0));
        auto before = rollStrip();
        auto after = before;
        after.frameSpan (500.0, 1500.0);
        maket::RollHistory history;
        history.record ({ first, second, {}, {}, "Add a chord" });
        history.record ({ second, second, {}, {}, "The span of the proportion strip", std::make_shared<const ProportionStrip> (before), std::make_shared<const ProportionStrip> (after) });
        bool ok = history.undoName() == "The span of the proportion strip";
        const auto* step = history.undo();
        ok = ok && step != nullptr && step->stripBefore != nullptr && *step->stripBefore == before && step->before == step->after && step->before == second;
        step = history.undo();
        ok = ok && step != nullptr && step->stripBefore == nullptr && step->stripAfter == nullptr && step->before == first;      // a step of the notes carries no strip
        step = history.redo();
        step = history.redo();
        ok = ok && step != nullptr && step->stripAfter != nullptr && *step->stripAfter == after && step->stripAfter->frameInRoll (2400.0).key == "span" && ! history.canRedo();
        ok = ok && before != after && rollStrip() == rollStrip();
        checkRow (ok, "A change to the strip is a step of the roll's undo beside the changes to the notes: undone it gives the strip as it was and leaves the notes; redone it gives the span back");
    }

    // --- Kept ---
    {
        auto strip = rollStrip();
        strip.surfaceLength = 20000.0;
        strip.frameSpan (1000.0, 9000.0);
        strip.frameNotes (1500.0, 5500.0, "3 notes");
        strip.addMark ("snippet", "a1", 0.25);
        const auto a2 = strip.addMark ("snippet", "a2", 0.5)->id;
        strip.setMark (a2, "a1 + 1/12");
        strip.addMark ("notes", "inside", 1.0 / 3.0);
        strip.addMark ("span", "s", 0.4);
        strip.denominators = prop::parseList ("2,3,5,7.5");
        strip.series = "golden:2;fibonacci:13";
        strip.finer = false;
        strip.snap = false;

        ProportionStrip back;
        back.readVar (juce::JSON::parse (juce::JSON::toString (strip.toVar())), "snippet", rollFrame);
        bool ok = back.frame == "notes" && near (back.surfaceLength, 20000.0) && near (back.spanStart, 1000.0) && near (back.spanEnd, 9000.0)
                  && near (back.notesStart, 1500.0) && near (back.notesEnd, 5500.0) && back.notesName == "3 notes" && back.shown && ! back.finer && ! back.snap
                  && prop::formatList (back.denominators) == "2,3,5,7.5" && back.series == strip.series && back.marks.size() == 4;
        for (size_t i = 0; ok && i < back.marks.size(); ++i)
            ok = back.marks[i].id == strip.marks[i].id && back.marks[i].name == strip.marks[i].name && back.marks[i].frame == strip.marks[i].frame
                 && back.marks[i].expression == strip.marks[i].expression && near (back.marks[i].position, strip.marks[i].position);
        ok = ok && back.findMark (a2) != nullptr && back.findMark (a2)->expression == "a1 + 1/12" && near (back.findMark (a2)->position, 1.0 / 3.0);
        // Nothing kept yet: a new strip of a roll. A frame or a mark that names something a roll has not: left out.
        ProportionStrip none;
        none.readVar (juce::var(), "snippet", rollFrame);
        ok = ok && none == rollStrip() && none.frameInRoll (8000.0).key == "snippet";
        auto odd = strip;
        odd.frame = "a block that is not there";
        odd.marks[0].frame = "a block that is not there";
        ProportionStrip mended;
        mended.readVar (odd.toVar(), "snippet", rollFrame);
        ok = ok && mended.frame == "snippet" && mended.marks.size() == 3;
        checkRow (ok, "The strip of a roll written and read again has its frame, the stretch of the notes that were taken with their number, the span, the set length, its divisions and series "
                      "and its marks; with nothing kept it is a new strip that measures the whole snippet; a frame it does not know becomes the whole snippet");
    }
    {
        // A project to try the stage on, with a strip kept in two of its snippets.
        const auto folder = temp.getChildFile ("written by Maket").getChildFile ("Proportions of 13a.2 by Maket");
        folder.deleteRecursively();
        juce::ignoreUnused (work);
        maket::Project project;
        bool ok = maket::Project::create (folder, 48000.0, 442.0, project).wasOk();
        juce::StringArray ids;
        const char* names[] = { "phrase", "golden", "plain" };
        for (int n = 0; ok && n < 3; ++n)
        {
            juce::String id;
            maket::Roll roll;
            juce::StringArray said;
            ok = project.newRoll (names[n], { { "line", "G" } }, maket::playing::VoiceEngine::synth, id).wasOk() && project.loadRoll (id, roll, said).wasOk();
            // "phrase": twelve notes in 16 seconds (the last one ends at 16000 ms). "golden" and "plain": eight notes in 8 seconds.
            const int count = n == 0 ? 12 : 8;
            for (int i = 0; ok && i < count; ++i)
            {
                maket::Chord chord;
                chord.onset = n == 0 ? i * 1300.0 : i * 1000.0 + (i % 2 == 1 ? 130.0 : 0.0);
                maket::Note note;
                note.cents = 6000.0 + 700.0 * n + 200.0 * ((i * (n + 2)) % 5);
                note.duration = n == 0 ? (i == count - 1 ? 16000.0 - chord.onset : 900.0) : (i == count - 1 ? 8000.0 - chord.onset : 600.0);     // they end at 16 and at 8 seconds
                note.velocity = 90;
                chord.notes.push_back (note);
                roll.voices[0].chords.push_back (chord);
            }
            ok = ok && project.saveRoll (id, roll).wasOk();
            ids.add (id);
        }
        auto golden = rollStrip();
        if (ok)
        {
            // "golden": the golden section shown, two marks on the whole snippet, and the notes from 2000 to 5600 ms taken once.
            golden.series = "golden:1";
            golden.frameNotes (2000.0, 5600.0, "4 notes");
            golden.addMark ("notes", "turn", 0.5);
            golden.frame = "snippet";
            ok = golden.addMark ("snippet", "small", 1.0 - 1.0 / phi) != nullptr && golden.addMark ("snippet", "large", 1.0 / phi) != nullptr
                 && golden.setMark (golden.marks[1].id, "1-1/phi").wasOk() && golden.setMark (golden.marks[2].id, "golden").wasOk();
            ok = ok && project.setProportions (ids[1], golden.toVar()).wasOk();
            // "plain": the strip hidden.
            auto hidden = rollStrip();
            hidden.shown = false;
            ok = ok && project.setProportions (ids[2], hidden.toVar()).wasOk();
            ok = ok && project.setProportions ("no such snippet", golden.toVar()).failed();
        }
        maket::Project again;
        juce::StringArray said;
        ok = ok && maket::Project::open (folder, again, said).wasOk();
        const auto* phraseInfo = ok ? again.find (ids[0]) : nullptr;
        const auto* goldenInfo = ok ? again.find (ids[1]) : nullptr;
        const auto* plainInfo = ok ? again.find (ids[2]) : nullptr;
        ok = ok && phraseInfo != nullptr && goldenInfo != nullptr && plainInfo != nullptr && phraseInfo->proportions.isVoid();
        if (ok)
        {
            ProportionStrip back, plain;
            back.readVar (goldenInfo->proportions, "snippet", rollFrame);
            plain.readVar (plainInfo->proportions, "snippet", rollFrame);
            const auto f = back.frameInRoll (8000.0);
            ok = back.shown && back.series == "golden:1" && back.marks.size() == 3 && back.marksOf ("snippet").size() == 2 && f.key == "snippet"
                 && near (f.at (back.marksOf ("snippet")[0]->position), 8000.0 * (1.0 - 1.0 / phi), 1.0e-6) && near (f.at (back.marksOf ("snippet")[1]->position), 8000.0 / phi, 1.0e-6)
                 && back.hasNotes() && back.notesName == "4 notes" && ! plain.shown;
        }
        checkRow (ok, "A project to try this stage on is written to `Temp/written by Maket/Proportions of 13a.2 by Maket`: \"phrase\" (twelve notes in 16 seconds, no strip kept yet), "
                      "\"golden\" (eight notes in 8 seconds, the golden section shown, the marks \"small\" at 0'03.056\" and \"large\" at 0'04.944\", and four notes taken once as a frame) "
                      "and \"plain\" (its strip hidden); opened again each snippet has what was kept with it");
    }
    line();
}
