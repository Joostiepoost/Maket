// MarkerEditTests.cpp — stage 4f.2: the markers of a roll; and joining the
// selected voices to an ensemble.

#include <JuceHeader.h>

#include "TestReport.h"
#include "../Source/Model/MarkerEdit.h"
#include "../Source/Model/VoiceEdit.h"
#include "../Source/Formats/BachRoll.h"

using namespace testreport;
using maket::Roll;
namespace markers = maket::markers;

namespace
{
    bool near (double a, double b)      { return std::abs (a - b) < 1.0e-6; }

    /** One voice with chords at 0, 1000, 2000, 3000 and 4000 ms, each 500 ms long; the one at 3000 is locked. */
    Roll fiveChords()
    {
        Roll roll;
        maket::Voice voice;
        voice.name = "Vl";
        voice.clef = "G";
        for (int c = 0; c < 5; ++c)
        {
            maket::Chord chord;
            chord.onset = 1000.0 * c;
            if (c == 3) chord.flags |= maket::flagLocked;
            maket::Note note;
            note.cents = 6000.0 + 100.0 * c;
            note.duration = 500.0;
            chord.notes.push_back (note);
            voice.chords.push_back (chord);
        }
        roll.voices.push_back (voice);
        return roll;
    }

    juce::String places (const Roll& roll)
    {
        juce::StringArray words;
        for (const auto& marker : roll.markers) words.add (marker.nameAsText() + "@" + juce::String (juce::roundToInt (marker.position)));
        return words.joinIntoString (" ");
    }

    juce::String onsets (const Roll& roll)
    {
        juce::StringArray words;
        for (const auto& chord : roll.voices[0].chords) words.add (juce::String (juce::roundToInt (chord.onset)));
        return words.joinIntoString (" ");
    }
}

void testMarkerEdit (const juce::File& work)
{
    line ("## 32. Markers; and an ensemble of the selected voices (stage 4f.2)");
    line();
    line ("| Check | Passed |");
    line ("| --- | --- |");

    {
        Roll roll = fiveChords();
        bool ok = markers::add (roll, 2500.0) == 0 && markers::add (roll, 500.0) == 0 && markers::add (roll, 4000.0) == 2 && markers::add (roll, -30.0) == 0
                  && places (roll) == "marker 4@0 marker 2@500 marker 1@2500 marker 3@4000";
        ok = ok && markers::remove (roll, 0) && ! markers::remove (roll, 7) && places (roll) == "marker 2@500 marker 1@2500 marker 3@4000";
        ok = ok && markers::rename (roll, 1, " reprise ").wasOk() && markers::rename (roll, 1, "  ").failed() && markers::rename (roll, 9, "x").failed()
                && markers::duplicate (roll, 1, 3200.0) == 2 && markers::duplicate (roll, 2, 100.0) == 0
                && places (roll) == "reprise 3@100 marker 2@500 reprise@2500 reprise 2@3200 marker 3@4000"
                && markers::uniqueName (roll, "coda") == "coda" && markers::uniqueName (roll, "reprise") == "reprise 4" && markers::uniqueName (roll, "") == "marker 4";
        ok = ok && markers::move (roll, 0, 3600.0) == 3 && markers::move (roll, 4, -5.0) == 0 && places (roll) == "marker 3@0 marker 2@500 reprise@2500 reprise 2@3200 reprise 3@3600"
                && onsets (roll) == "0 1000 2000 3000 4000";
        checkRow (ok, "A marker is added at a time under a name of its own (\"marker N\"), deleted, renamed, moved, and duplicated under a new unique name; the markers "
                      "stay in the order of time and the notes are not touched");

        ok = markers::setRole (roll, 2, "barline").wasOk() && roll.markers[2].role == "barline" && ! roll.markers[2].hasContent && markers::setRole (roll, 2, "tempo").failed()
             && markers::setRole (roll, 2, "none").wasOk() && roll.markers[2].role == "none" && markers::plainRoles().size() == 4;
        ok = ok && near (markers::snapTarget (roll, 1040.0, 60.0), 1000.0) && near (markers::snapTarget (roll, 1460.0, 60.0), 1500.0) && near (markers::snapTarget (roll, 1250.0, 60.0), 1250.0);
        Roll back;
        juce::StringArray remarks;
        const auto file = work.getChildFile ("markers 4f2.txt");
        ok = ok && maket::writeBachRollFile (file, roll).wasOk() && maket::readBachRollFile (file, back, remarks).wasOk() && places (back) == places (roll);
        checkRow (ok, "A marker can be a bar line, a division or a subdivision, or plain again; with its key a dragged marker lands on the nearest onset or tail; "
                      "markers written to a bach roll file come back as they were");
    }

    {
        Roll roll = fiveChords();
        markers::add (roll, 1000.0);        // 0: "marker 1"
        markers::add (roll, 2000.0);        // 1: "marker 2"
        markers::add (roll, 3500.0);        // 2: "marker 3"
        // Everything from the marker on goes along: chords at 2000 and 4000 and the marker after it; the locked chord stays.
        bool ok = markers::moveWithAfter (roll, 1, 2600.0) == 1 && onsets (roll) == "0 1000 2600 3000 4600" && places (roll) == "marker 1@1000 marker 2@2600 marker 3@4100";
        ok = ok && markers::moveWithAfter (roll, 1, 2000.0) == 1 && onsets (roll) == "0 1000 2000 3000 4000" && places (roll) == "marker 1@1000 marker 2@2000 marker 3@3500";
        checkRow (ok, "Dragged with the key for it, a marker takes every chord and marker from its place on along, earlier or later; a locked chord stays where it is");

        // The region between "marker 1" (1000) and "marker 2" (2000) is stretched to end at 3000: its one chord at 1000
        // stays at the region's start and gets twice its length; what came after moves a second later.
        ok = markers::stretchBefore (roll, 1, 3000.0) == 1 && onsets (roll) == "0 1000 3000 3000 5000" && near (roll.voices[0].chords[1].notes[0].duration, 1000.0)
             && near (roll.voices[0].chords[0].notes[0].duration, 500.0) && places (roll) == "marker 1@1000 marker 2@3000 marker 3@4500";
        // The first marker stretches from the start of the roll.
        Roll first = fiveChords();
        markers::add (first, 2000.0);
        ok = ok && markers::stretchBefore (first, 0, 1000.0) == 0 && onsets (first) == "0 500 1000 3000 3000" && near (first.voices[0].chords[1].notes[0].duration, 250.0)
                && markers::move (first, 5, 0.0) == -1 && markers::moveWithAfter (first, -1, 0.0) == -1;
        checkRow (ok, "Dragged with the key for stretching, a marker stretches or squeezes what lies between it and the marker before it (or the start): onsets and "
                      "durations by one factor; what comes after goes along");
    }

    {
        // Stage 4f.2, Joost at the test of 4f.1: an ensemble of the voices that are selected.
        Roll roll;
        for (const char* name : { "Fl", "Ob", "Cl", "Bsn", "Hn" })
        {
            maket::Voice voice;
            voice.name = name;
            voice.clef = juce::String (name) == "Bsn" ? "F" : "G";
            roll.voices.push_back (voice);
        }
        maket::voices::syncHeader (roll);
        auto parts = [&roll] { juce::StringArray words; for (int count : maket::voices::parts (roll)) words.add (juce::String (count)); return words.joinIntoString (" "); };
        bool ok = maket::voices::joinVoices (roll, { 1 }).failed() && maket::voices::joinVoices (roll, { 0, 2 }).failed() && parts() == "1 1 1 1 1"
                  && maket::voices::joinVoices (roll, { 2, 1 }).wasOk() && parts() == "1 2 1 1" && maket::voices::joinVoices (roll, { 1, 2 }).failed()
                  && maket::voices::joinVoices (roll, { 2, 3, 4 }).wasOk() && parts() == "1 4" && roll.voices[3].clef == "G";
        maket::RollSelection selection;
        selection.voice = 3;
        selection.voices = { 1, 3, 9 };
        ok = ok && selection.hasVoice (1) && selection.hasVoice (3) && ! selection.hasVoice (2) && selection.allVoices() == std::vector<int> ({ 1, 3, 9 });
        maket::edit::fit (roll, selection);
        ok = ok && selection.allVoices() == std::vector<int> ({ 1, 3 }) && selection.voices.size() == 1;
        maket::RollSelection none;
        none.voices = { 1 };
        maket::edit::fit (roll, none);
        ok = ok && none.voices.empty() && none.isEmpty();
        checkRow (ok, "The selected voices are joined to one ensemble when they stand next to each other (an ensemble among them joins whole); voices with another "
                      "between them are refused with a reason; a selection can hold several voices");
    }

    {
        // Stage 4f.3: markers selected; time signatures and tempi with their value.
        Roll roll = fiveChords();
        markers::add (roll, 0.0);
        markers::add (roll, 2000.0);
        bool ok = markers::setRole (roll, 0, "timesig", "3 4").wasOk() && roll.markers[0].role == "timesig" && markers::valueText (roll.markers[0]) == "3 4"
                  && markers::setRole (roll, 0, "timesig", "7/8").wasOk() && markers::valueText (roll.markers[0]) == "7 8"
                  && markers::setRole (roll, 0, "timesig", "2+3 8").wasOk() && roll.markers[0].content.items[0].isList() && roll.markers[0].content.items[0].size() == 2
                  && markers::setRole (roll, 0, "timesig", "3").failed() && markers::setRole (roll, 0, "timesig", "3 5").failed() && markers::setRole (roll, 0, "timesig", "x 4").failed()
                  && markers::setRole (roll, 0, "timesig", "5 4").wasOk();
        ok = ok && markers::setRole (roll, 1, "tempo", "72").wasOk() && markers::valueText (roll.markers[1]) == "1/4 72" && markers::setRole (roll, 1, "tempo", "3/8 = 60").wasOk()
                && markers::valueText (roll.markers[1]) == "3/8 60" && markers::setRole (roll, 1, "tempo", "1/8 66.5").wasOk() && markers::valueText (roll.markers[1]).startsWith ("1/8 66.5")
                && markers::setRole (roll, 1, "tempo", "fast").failed() && markers::setRole (roll, 1, "tempo", "0").failed() && markers::setRole (roll, 1, "tempo", "4 60").failed()
                && markers::setRole (roll, 1, "chorus", "").failed() && markers::allRoles().size() == 6 && markers::roleTitle ("timesig") == "Time Signature";
        Roll back;
        juce::StringArray remarks;
        const auto file = work.getChildFile ("markers with roles 4f3.txt");
        ok = ok && maket::writeBachRollFile (file, roll).wasOk() && maket::readBachRollFile (file, back, remarks).wasOk() && back.markers.size() == 2
                && back.markers[0].role == "timesig" && markers::valueText (back.markers[0]) == "5 4" && back.markers[1].role == "tempo" && markers::valueText (back.markers[1]).startsWith ("1/8 66.5");
        ok = ok && markers::setRole (roll, 0, "barline", "").wasOk() && ! roll.markers[0].hasContent && markers::valueText (roll.markers[0]).isEmpty();
        checkRow (ok, "Stage 4f.3: a marker can be a time signature (3 4, 7/8, 2+3 8) or a tempo (60 for a quarter note, 1/8 72), with its value typed; what is typed "
                      "wrongly is refused with a reason; written to a bach roll file and read back the role and its value are as they were");

        maket::RollSelection selection;
        selection.markers = { 1, 4 };
        selection.notes.insert ({ 0, 0, 0 });
        maket::edit::fit (roll, selection);
        maket::RollSelection empty;
        ok = selection.markers == std::set<int> ({ 1 }) && selection.notes.empty() && ! selection.isEmpty() && selection != empty;
        selection.clear();
        ok = ok && selection.isEmpty() && selection == empty;
        checkRow (ok, "Markers can be selected, by themselves; a selected marker that is gone drops out of the selection");
    }

    line();
}
