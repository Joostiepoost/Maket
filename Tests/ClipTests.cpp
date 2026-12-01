// ClipTests.cpp — stage 4d.1: copy and paste, align, distribute, legato and
// ripple delete, as bach.roll does them, apart from the window.

#include <JuceHeader.h>
#include <cmath>

#include "TestReport.h"
#include "../Source/Model/RollEdit.h"
#include "../Source/Formats/BachRoll.h"
#include "../Source/Model/Bindings.h"
#include "../Source/Model/Settings.h"

#include <map>

using namespace testreport;
using maket::NoteRef;
using maket::Roll;
using maket::RollSelection;
namespace edit = maket::edit;

namespace
{
    maket::Note note (double cents, double duration)
    {
        maket::Note n;
        n.cents = cents;
        n.duration = duration;
        return n;
    }

    maket::Chord chord (double onset, std::initializer_list<maket::Note> notes)
    {
        maket::Chord c;
        c.onset = onset;
        c.notes = notes;
        return c;
    }

    /** Three voices. Flute: chords at 0 (two notes), 1000, 1500, 4000. Oboe: chords at 500 and 2500. Bass: empty. A marker at 3000. */
    Roll testRoll()
    {
        Roll roll;
        maket::Voice flute, oboe, bass;
        flute.name = "Flute";
        oboe.name = "Oboe";
        bass.name = "Bass";
        flute.chords.push_back (chord (0.0,    { note (6000.0, 400.0), note (6400.0, 400.0) }));
        flute.chords.push_back (chord (1000.0, { note (6200.0, 300.0) }));
        flute.chords.push_back (chord (1500.0, { note (6500.0, 300.0) }));
        flute.chords.push_back (chord (4000.0, { note (6700.0, 800.0) }));
        oboe.chords.push_back (chord (500.0,  { note (5500.0, 250.0) }));
        oboe.chords.push_back (chord (2500.0, { note (5700.0, 250.0) }));
        roll.voices = { flute, oboe, bass };
        maket::Marker marker;
        marker.position = 3000.0;
        roll.markers.push_back (marker);
        return roll;
    }

    bool near (double a, double b)      { return std::abs (a - b) < 1.0e-6; }

    std::vector<double> onsets (const Roll& roll, int voice)
    {
        std::vector<double> all;
        for (const auto& c : roll.voices[(size_t) voice].chords) all.push_back (c.onset);
        return all;
    }

    bool same (const std::vector<double>& a, std::initializer_list<double> b)
    {
        if (a.size() != b.size()) return false;
        size_t i = 0;
        for (double value : b)
            if (! near (a[i++], value)) return false;
        return true;
    }

    RollSelection chosen (std::initializer_list<NoteRef> notes)
    {
        RollSelection s;
        for (const auto& n : notes) s.notes.insert (n);
        return s;
    }
}

void testClip (const juce::File&)
{
    line ("## 20. Copy and paste, align, distribute, legato, ripple delete (stage 4d.1)");
    line();
    line ("As bach.roll does them: its copy holds the selected notes per voice; a paste puts them in as new chords and selects them.");
    line();
    line ("| Check | Passed |");
    line ("| --- | --- |");

    const Roll roll = testRoll();

    // --- Copy ---
    {
        // One note of the first chord, the chord at 1000, and the oboe's second chord.
        const auto s = chosen ({ { 0, 0, 1 }, { 0, 1, 0 }, { 1, 1, 0 } });
        const auto clip = edit::copy (roll, s);
        bool ok = ! clip.isEmpty() && clip.numNotes() == 3 && clip.firstVoice() == 0 && clip.voices.size() == 2
                  && near (clip.onset, 0.0) && clip.voices[0].size() == 2 && clip.voices[1].size() == 1
                  && clip.voices[0][0].notes.size() == 1 && near (clip.voices[0][0].notes[0].cents, 6400.0)
                  && near (clip.voices[1][0].onset, 2500.0);
        // Only the oboe: the first voice with content is the second, and the copy's onset is that chord's.
        const auto oboeOnly = edit::copy (roll, chosen ({ { 1, 0, 0 } }));
        ok = ok && oboeOnly.firstVoice() == 1 && near (oboeOnly.onset, 500.0) && oboeOnly.numNotes() == 1;
        // A voice selected as such: all of it. Nothing selected: an empty copy.
        RollSelection voice;
        voice.voice = 0;
        ok = ok && edit::copy (roll, voice).numNotes() == 5 && edit::copy (roll, RollSelection()).isEmpty()
                && edit::topmostVoice (s) == 0 && edit::topmostVoice (voice) == 0 && edit::topmostVoice (RollSelection()) == -1;
        double first = 0.0, last = 0.0;
        ok = ok && edit::onsetSpan (roll, s, first, last) && near (first, 0.0) && near (last, 2500.0) && ! edit::onsetSpan (roll, RollSelection(), first, last);
        checkRow (ok, "A copy holds the selected notes voice by voice: of a chord only its selected notes, the onset of the first chord, and which voice comes first");
    }

    // --- Paste where the mouse is ---
    {
        const auto clip = edit::copy (roll, chosen ({ { 0, 1, 0 }, { 0, 2, 0 }, { 1, 1, 0 } }));       // flute 1000 and 1500, oboe 2500
        Roll r = roll;
        RollSelection s = chosen ({ { 0, 0, 0 } });
        // At 6000 ms, with the mouse over the oboe: the flute's chords land in the oboe, the oboe's in the bass.
        bool ok = edit::paste (r, s, clip, false, 6000.0, 1)
                  && same (onsets (r, 0), { 0.0, 1000.0, 1500.0, 4000.0 })
                  && same (onsets (r, 1), { 500.0, 2500.0, 6000.0, 6500.0 })
                  && same (onsets (r, 2), { 7500.0 })
                  && s.notes.size() == 3 && s.has ({ 1, 2, 0 }) && s.has ({ 1, 3, 0 }) && s.has ({ 2, 0, 0 })
                  && near (r.voices[1].chords[2].notes[0].cents, 6200.0) && near (r.voices[2].chords[0].notes[0].cents, 5700.0);
        // With the mouse over the bass: what would land below the last voice is left out.
        r = roll;
        ok = ok && edit::paste (r, s, clip, false, 100.0, 2) && same (onsets (r, 2), { 100.0, 600.0 }) && r.numNotes() == roll.numNotes() + 2 && s.notes.size() == 2;
        // A copy of the oboe alone, pasted with the mouse over the flute: it lands in the flute (bach drops the empty voices before it).
        const auto oboeOnly = edit::copy (roll, chosen ({ { 1, 0, 0 } }));
        r = roll;
        ok = ok && edit::paste (r, s, oboeOnly, false, 1000.0, 0) && same (onsets (r, 0), { 0.0, 1000.0, 1000.0, 1500.0, 4000.0 })
                && near (r.voices[0].chords[2].notes[0].cents, 5500.0) && s.has ({ 0, 2, 0 }) && s.notes.size() == 1;       // a chord of its own, after the one that stood there
        // An empty copy pastes nothing.
        r = roll;
        ok = ok && ! edit::paste (r, s, edit::Clip(), false, 0.0, 0) && maket::writeBachRollText (r) == maket::writeBachRollText (roll);
        checkRow (ok, "Paste at the mouse: the first copied chord comes at that time and the others keep their distances; the copy's first voice lands in the voice "
                      "under the mouse and the others below it; what falls below the last voice is left out; the pasted notes are new chords and are what is selected");
    }

    // --- Paste at the original times; in the original voices ---
    {
        const auto clip = edit::copy (roll, chosen ({ { 0, 1, 0 }, { 1, 1, 0 } }));
        Roll r = roll;
        RollSelection s;
        // The popup menu's "Paste At Original Position": times and voices as they were.
        bool ok = edit::paste (r, s, clip, true, 9999.0, -1)
                  && same (onsets (r, 0), { 0.0, 1000.0, 1000.0, 1500.0, 4000.0 }) && same (onsets (r, 1), { 500.0, 2500.0, 2500.0 })
                  && s.has ({ 0, 2, 0 }) && s.has ({ 1, 2, 0 });
        // bach's key (shift, command, V): the original times, in the voice under the mouse.
        r = roll;
        ok = ok && edit::paste (r, s, clip, true, 0.0, 1) && same (onsets (r, 1), { 500.0, 1000.0, 2500.0 }) && same (onsets (r, 2), { 2500.0 });
        // At the playhead in the voices they came from (Maket's own, for a paste chosen from the menu bar).
        r = roll;
        ok = ok && edit::paste (r, s, clip, false, 5000.0, -1) && same (onsets (r, 0), { 0.0, 1000.0, 1500.0, 4000.0, 5000.0 }) && same (onsets (r, 1), { 500.0, 2500.0, 6500.0 });
        checkRow (ok, "Paste at the original times puts every chord back where it was copied from, in its own voice or from the voice under the mouse down");
    }

    // --- Cut, and paste in place of the selection ---
    {
        Roll r = roll;
        RollSelection s = chosen ({ { 0, 1, 0 }, { 0, 2, 0 } });
        const auto clip = edit::copy (r, s);
        bool ok = edit::removeNotes (r, s) && same (onsets (r, 0), { 0.0, 4000.0 }) && s.isEmpty() && clip.numNotes() == 2;
        // In place of the oboe's two chords: they go, and the copy comes at the first of them, in the oboe.
        s = chosen ({ { 1, 0, 0 }, { 1, 1, 0 } });
        double first = 0.0, last = 0.0;
        edit::onsetSpan (r, s, first, last);
        const int voice = edit::topmostVoice (s);
        ok = ok && edit::removeNotes (r, s) && edit::paste (r, s, clip, false, first, voice)
                && same (onsets (r, 1), { 500.0, 1000.0 }) && near (r.voices[1].chords[0].notes[0].cents, 6200.0) && s.notes.size() == 2;
        checkRow (ok, "Cut is a copy and a delete; paste in place of the selection deletes it and puts the copy at its first onset, from its first voice down");
    }

    // --- Align and distribute ---
    {
        Roll r = roll;
        RollSelection s = chosen ({ { 0, 1, 0 }, { 0, 3, 0 }, { 1, 1, 0 } });       // flute 1000 and 4000, oboe 2500
        bool ok = edit::alignOnsets (r, s) && same (onsets (r, 0), { 0.0, 1000.0, 1000.0, 1500.0 }) && same (onsets (r, 1), { 500.0, 1000.0 })
                  && s.has ({ 0, 1, 0 }) && s.has ({ 0, 2, 0 }) && s.has ({ 1, 1, 0 }) && ! edit::alignOnsets (r, s);
        // One note of a chord selected: the whole chord moves, as in bach.
        r = roll;
        s = chosen ({ { 0, 0, 1 }, { 0, 1, 0 } });
        ok = ok && edit::alignOnsets (r, s) && same (onsets (r, 0), { 0.0, 0.0, 1500.0, 4000.0 });
        // A locked chord stays, and the others still go to the first onset of all.
        r = roll;
        r.voices[0].chords[3].flags = maket::flagLocked;
        s = chosen ({ { 0, 1, 0 }, { 0, 3, 0 }, { 1, 1, 0 } });
        ok = ok && edit::alignOnsets (r, s) && same (onsets (r, 0), { 0.0, 1000.0, 1500.0, 4000.0 }) && same (onsets (r, 1), { 500.0, 1000.0 });

        // Distribute: 0, 1000, 1500, 4000 become 0, 1333.3, 2666.7, 4000; with the oboe's chord at 500 among them: steps of 1000.
        r = roll;
        s = chosen ({ { 0, 0, 0 }, { 0, 1, 0 }, { 0, 2, 0 }, { 0, 3, 0 } });
        ok = ok && edit::distributeOnsets (r, s) && same (onsets (r, 0), { 0.0, 4000.0 / 3.0, 8000.0 / 3.0, 4000.0 }) && s.notes.size() == 4 && ! edit::distributeOnsets (r, s);
        r = roll;
        s = chosen ({ { 0, 0, 0 }, { 0, 0, 1 }, { 1, 0, 0 }, { 0, 1, 0 }, { 0, 2, 0 }, { 0, 3, 0 } });
        ok = ok && edit::distributeOnsets (r, s) && same (onsets (r, 0), { 0.0, 2000.0, 3000.0, 4000.0 }) && same (onsets (r, 1), { 1000.0, 2500.0 });
        // Two chords: nothing to distribute.
        r = roll;
        s = chosen ({ { 0, 0, 0 }, { 0, 3, 0 } });
        ok = ok && ! edit::distributeOnsets (r, s) && maket::writeBachRollText (r) == maket::writeBachRollText (roll);
        checkRow (ok, "Align: every chord with something selected starts when the first of them starts. Distribute: they start at equal distances between "
                      "the first and the last, across voices; a chord counts once; what is locked stays");
    }

    // --- Legato ---
    {
        Roll r = roll;
        RollSelection s = chosen ({ { 0, 0, 0 }, { 0, 1, 0 }, { 0, 3, 0 }, { 1, 0, 0 } });
        bool ok = edit::legato (r, s)
                  && near (r.voices[0].chords[0].notes[0].duration, 1000.0) && near (r.voices[0].chords[0].notes[1].duration, 400.0)     // only the selected note of the chord
                  && near (r.voices[0].chords[1].notes[0].duration, 500.0)
                  && near (r.voices[0].chords[3].notes[0].duration, 800.0)        // the last chord of its voice stays
                  && near (r.voices[1].chords[0].notes[0].duration, 2000.0)       // to the next chord of its own voice, not of another
                  && ! edit::legato (r, s);
        // Two chords at the same moment: each lasts until the next one that begins later. A glide keeps its shape.
        r = roll;
        r.voices[0].chords[2].onset = 1000.0;
        r.voices[0].chords[1].notes[0].breakpoints = { { 0.0, 0.0, 0.0, false, 0 }, { 0.5, 100.0, 0.0, false, 0 }, { 1.0, 200.0, 0.0, false, 0 } };
        s = chosen ({ { 0, 1, 0 }, { 0, 2, 0 } });
        ok = ok && edit::legato (r, s) && near (r.voices[0].chords[1].notes[0].duration, 3000.0) && near (r.voices[0].chords[2].notes[0].duration, 3000.0)
                && near (r.voices[0].chords[1].notes[0].breakpoints[1].position, 0.5);
        // A locked note stays.
        r = roll;
        r.voices[0].chords[1].notes[0].flags = maket::flagLocked;
        s = chosen ({ { 0, 1, 0 } });
        ok = ok && ! edit::legato (r, s);
        checkRow (ok, "Legato: every selected note lasts until the next chord of its own voice begins; the last chord of a voice, a locked note and the "
                      "unselected notes of a chord stay as they are; a glide keeps its shape");
    }

    // --- Ripple delete ---
    {
        // The flute's chords at 1000 and 1500 go; what began at 1500 or later comes 500 ms earlier, in every voice, and the marker with it.
        Roll r = roll;
        RollSelection s = chosen ({ { 0, 1, 0 }, { 0, 2, 0 } });
        bool ok = edit::rippleDelete (r, s) && same (onsets (r, 0), { 0.0, 3500.0 }) && same (onsets (r, 1), { 500.0, 2000.0 })
                  && near (r.markers[0].position, 2500.0) && s.isEmpty();
        // One chord alone: it goes and nothing moves (the distance between the first and the last selected onset is nothing), as in bach.
        r = roll;
        s = chosen ({ { 0, 1, 0 } });
        ok = ok && edit::rippleDelete (r, s) && same (onsets (r, 0), { 0.0, 1500.0, 4000.0 }) && same (onsets (r, 1), { 500.0, 2500.0 }) && near (r.markers[0].position, 3000.0);
        // Across voices; a locked chord further on stays where it is.
        r = roll;
        r.voices[0].chords[3].flags = maket::flagLocked;
        s = chosen ({ { 1, 0, 0 }, { 0, 2, 0 } });       // onsets 500 and 1500
        ok = ok && edit::rippleDelete (r, s) && same (onsets (r, 0), { 0.0, 1000.0, 4000.0 }) && same (onsets (r, 1), { 1500.0 }) && near (r.markers[0].position, 2000.0);
        // Nothing selected, or only what is locked: nothing happens.
        r = roll;
        r.voices[0].chords[1].flags = maket::flagLocked;
        s = chosen ({ { 0, 1, 0 } });
        RollSelection none;
        ok = ok && ! edit::rippleDelete (r, s) && ! edit::rippleDelete (r, none) && same (onsets (r, 0), { 0.0, 1000.0, 1500.0, 4000.0 });
        checkRow (ok, "Ripple delete: the selection goes, and every chord and marker that began at or after its last onset moves earlier by the distance "
                      "between its first and its last onset; a single chord leaves everything else where it was");
    }

    line();
}

// --- Stage 4d.2: bach's groups; align and merge -------------------------------------------------

void testGroups (const juce::File& work, const juce::File& temp)
{
    line ("## 21. Groups; align and merge (stage 4d.2)");
    line();
    line ("bach keeps its groups in the file's header, each as the places of its chords. Maket keeps the group with each chord and writes the list anew.");
    line();
    line ("| Check | Passed |");
    line ("| --- | --- |");

    // The test roll with two groups: the flute's chords at 1000 and 1500, and the flute's chord at 4000 with the oboe's at 2500.
    auto grouped = [] ()
    {
        Roll roll = testRoll();
        roll.voices[0].chords[1].group = 1;  roll.voices[0].chords[1].groupPlace = 0;
        roll.voices[0].chords[2].group = 1;  roll.voices[0].chords[2].groupPlace = 1;
        roll.voices[1].chords[1].group = 2;  roll.voices[1].chords[1].groupPlace = 0;
        roll.voices[0].chords[3].group = 2;  roll.voices[0].chords[3].groupPlace = 1;
        return roll;
    };
    auto groupsOf = [] (const Roll& roll, int voice)
    {
        juce::String all;
        for (const auto& c : roll.voices[(size_t) voice].chords) all << c.group;
        return all;
    };

    // --- Written and read ---
    {
        const Roll roll = grouped();
        const auto file = work.getChildFile ("groups 4d2.txt");
        Roll back;
        juce::StringArray remarks;
        bool ok = maket::writeBachRollFile (file, roll).wasOk() && maket::readBachRollFile (file, back, remarks).wasOk();
        const auto text = file.loadFileAsString().removeCharacters ("\r\n\t ");
        // The groups in their order; in the second one the oboe's chord first, as it was put in.
        ok = ok && text.contains ("[groups[[12][13]][[22][14]]]")
                && groupsOf (back, 0) == "0112" && groupsOf (back, 1) == "02"
                && back.voices[1].chords[1].groupPlace == 0 && back.voices[0].chords[3].groupPlace == 1
                && maket::writeBachRollText (back) == maket::writeBachRollText (roll);
        // After a chord has moved, the list names its new place.
        Roll r = roll;
        RollSelection s = chosen ({ { 0, 1, 0 } });
        edit::Move later;
        later.ms = 2000.0;
        ok = ok && edit::move (r, s, later) && same (onsets (r, 0), { 0.0, 1500.0, 3000.0, 4000.0 })
                && maket::writeBachRollText (r).removeCharacters ("\r\n\t ").contains ("[groups[[13][12]][[22][14]]]");
        // A roll without groups and without the entry gets none; a group of one chord is not written.
        Roll plain = testRoll();
        ok = ok && ! maket::writeBachRollText (plain).contains ("groups");
        plain.voices[0].chords[0].group = 5;
        ok = ok && ! maket::writeBachRollText (plain).contains ("groups");
        checkRow (ok, "Groups are written as bach writes them, `[ groups [ [ voice chord ] ... ] ... ]` counted from 1, in the order of the groups and of their chords, "
                      "and read back the same; after a chord has moved the list names its new place");
    }

    // --- Joost's roll with groups ---
    {
        const auto file = temp.getChildFile ("Roll editing 4d").getChildFile ("roll with groups.txt");
        if (file.existsAsFile())
        {
            Roll roll;
            juce::StringArray remarks;
            bool ok = maket::readBachRollFile (file, roll, remarks).wasOk();
            std::map<int, int> sizes;
            for (const auto& voice : roll.voices)
                for (const auto& chord : voice.chords)
                    if (chord.group > 0) ++sizes[chord.group];
            ok = ok && sizes.size() == 21 && sizes[1] == 10 && sizes[10] == 2 && sizes[21] == 4
                    && roll.voices[1].chords[32].group == 11 && roll.voices[1].chords[33].group == 10;
            const auto written = maket::writeBachRollText (roll);
            ok = ok && written == file.loadFileAsString().replace ("\r\n", "\n");
            checkRow (ok, "`Temp/Roll editing 4d/roll with groups.txt`: its 21 groups are read, and the roll is written back byte for byte");
        }
        else
            line ("| `Temp/Roll editing 4d/roll with groups.txt` is not there: not checked | - |");
    }

    // --- Selecting, grouping, ungrouping ---
    {
        const Roll roll = grouped();
        // One note of a grouped chord: the whole group, across voices.
        auto all = edit::withGroups (roll, chosen ({ { 0, 3, 0 } }));
        bool ok = all.notes.size() == 2 && all.has ({ 0, 3, 0 }) && all.has ({ 1, 1, 0 })
                  && edit::withGroups (roll, chosen ({ { 0, 0, 0 } })).notes.size() == 1
                  && edit::groupAt (roll, { 0, 1, 0 }) == 1 && edit::groupAt (roll, { 0, 0, 0 }) == 0
                  && edit::groupOfAll (roll, chosen ({ { 0, 1, 0 } })) == 1 && edit::groupOfAll (roll, chosen ({ { 0, 1, 0 }, { 0, 2, 0 } })) == 1
                  && edit::groupOfAll (roll, chosen ({ { 0, 1, 0 }, { 0, 3, 0 } })) == 0 && edit::groupOfAll (roll, chosen ({ { 0, 0, 0 }, { 0, 1, 0 } })) == 0;
        // Every selected chord in one group: it is dissolved, also when only one of its chords is selected.
        Roll r = roll;
        bool made = true;
        ok = ok && edit::toggleGroup (r, chosen ({ { 0, 2, 0 } }), made) && ! made && groupsOf (r, 0) == "0002" && groupsOf (r, 1) == "02";
        // Chords of no group, or of different groups: a new group, which they leave their old ones for. The first group keeps one chord and is no group any more.
        r = roll;
        ok = ok && edit::toggleGroup (r, chosen ({ { 0, 0, 0 }, { 0, 1, 0 }, { 1, 0, 0 } }), made) && made
                && groupsOf (r, 0) == "3302" && groupsOf (r, 1) == "32";
        // One chord alone makes no group.
        r = roll;
        ok = ok && ! edit::toggleGroup (r, chosen ({ { 0, 0, 0 }, { 0, 0, 1 } }), made) && groupsOf (r, 0) == "0112";
        // Deleting a chord of a group of two leaves no group; a copy is in no group.
        r = roll;
        RollSelection s = chosen ({ { 1, 1, 0 } });
        ok = ok && edit::removeNotes (r, s);
        edit::dropLoneGroups (r);
        ok = ok && groupsOf (r, 0) == "0110";
        const auto clip = edit::copy (roll, chosen ({ { 0, 1, 0 }, { 0, 2, 0 } }));
        r = roll;
        ok = ok && edit::paste (r, s, clip, false, 6000.0, 0) && groupsOf (r, 0) == "011200";
        checkRow (ok, "A group is selected as a whole; the group key dissolves the group that all selected chords are in, and otherwise makes a new group of them "
                      "(two chords or more), which they leave their old groups for; a group left with one chord is none; a copy is in no group");
    }

    // --- Align and merge ---
    {
        Roll r = testRoll();
        RollSelection s = chosen ({ { 0, 1, 0 }, { 0, 2, 0 }, { 0, 3, 0 }, { 1, 1, 0 } });       // flute 1000, 1500, 4000; oboe 2500
        bool ok = edit::alignAndMerge (r, s) && same (onsets (r, 0), { 0.0, 1000.0 }) && same (onsets (r, 1), { 500.0, 1000.0 })
                  && r.voices[0].chords[1].notes.size() == 3
                  && near (r.voices[0].chords[1].notes[0].cents, 6200.0) && near (r.voices[0].chords[1].notes[1].cents, 6500.0) && near (r.voices[0].chords[1].notes[2].cents, 6700.0)
                  && near (r.voices[0].chords[1].notes[2].duration, 800.0)        // every note keeps its own length
                  && s.notes.size() == 4 && s.has ({ 0, 1, 2 }) && s.has ({ 1, 1, 0 }) && r.numNotes() == 7
                  && ! edit::alignAndMerge (r, s);
        // Two chords that already start together are merged too.
        r = testRoll();
        r.voices[0].chords[2].onset = 1000.0;
        s = chosen ({ { 0, 1, 0 }, { 0, 2, 0 } });
        ok = ok && edit::alignAndMerge (r, s) && same (onsets (r, 0), { 0.0, 1000.0, 4000.0 }) && r.voices[0].chords[1].notes.size() == 2;
        // A locked chord stays out.
        r = testRoll();
        r.voices[0].chords[2].flags = maket::flagLocked;
        s = chosen ({ { 0, 1, 0 }, { 0, 2, 0 }, { 0, 3, 0 } });
        ok = ok && edit::alignAndMerge (r, s) && same (onsets (r, 0), { 0.0, 1000.0, 1500.0 }) && r.voices[0].chords[1].notes.size() == 2;
        // One chord alone: nothing to do.
        r = testRoll();
        s = chosen ({ { 0, 1, 0 } });
        ok = ok && ! edit::alignAndMerge (r, s);
        checkRow (ok, "Align and merge: the selected chords start when the first of them starts, and those of one voice become one chord with all their notes, "
                      "from low to high, each with its own length; chords of other voices stay apart; what is locked stays out");
    }

    // --- The keys and the setting ---
    {
        maket::Bindings bindings (work.getChildFile ("keys 4d2.json"));
        maket::Settings settings (work.getChildFile ("settings 4d2.json"));
        const bool ok = bindings.get ("roll.group").toText() == "cmd+G" && bindings.get ("roll.alignMerge").toText() == "alt+cmd+Y"
                        && settings.isOn ("showGroups") && settings.set ("showGroups", "off").wasOk() && ! settings.isOn ("showGroups");
        checkRow (ok, "The keys: group or ungroup on command G (bach's), align and merge on option command Y; the setting that shows groups as beams is on to begin with");
    }

    line();
}
