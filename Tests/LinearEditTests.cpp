// LinearEditTests.cpp — stage 4c.2: the time grid's snapping and what the
// keys of entry note by note (bach's linear editing) do to a roll, apart
// from the window: the chord at the cursor, letters, digits, plus and
// minus, N, backspace. Also the new on/off and count settings.

#include <JuceHeader.h>
#include <cmath>

#include "TestReport.h"
#include "../Source/Model/RollEdit.h"
#include "../Source/Model/Settings.h"
#include "../Source/Notation/Spelling.h"
#include "../Source/Formats/BachRoll.h"

using namespace testreport;
using maket::NoteRef;
using maket::Roll;
using maket::RollSelection;
namespace edit = maket::edit;

namespace
{
    maket::Note note (double cents, double duration, const char* name = "")
    {
        maket::Note n;
        n.cents = cents;
        n.duration = duration;
        n.pitchName = name;
        return n;
    }

    maket::Chord chord (double onset, std::initializer_list<maket::Note> notes)
    {
        maket::Chord c;
        c.onset = onset;
        c.notes = notes;
        return c;
    }

    /** One voice: C and C sharp at 30 ms (530 long), a D flat the file named so at 1260 (250 long), an E at 2000 (500 long). */
    Roll testRoll()
    {
        Roll roll;
        maket::Voice flute;
        flute.name = "Flute";
        flute.clef = "G";
        flute.chords.push_back (chord (30.0,   { note (6000.0, 530.0), note (6100.0, 530.0) }));
        flute.chords.push_back (chord (1260.0, { note (6100.0, 250.0, "Db5") }));
        flute.chords.push_back (chord (2000.0, { note (6400.0, 500.0) }));
        roll.voices = { flute };
        return roll;
    }

    bool near (double a, double b)      { return std::abs (a - b) < 1.0e-6; }

    const maket::Note& noteOf (const Roll& roll, int chordIndex, int noteIndex)
    {
        return roll.voices[0].chords[(size_t) chordIndex].notes[(size_t) noteIndex];
    }
}

void testLinearEditing (const juce::File& work)
{
    line ("## 19. The time grid, and entry note by note (stage 4c.2)");
    line();
    line ("Snapping to the time grid as bach's snaponset and snaptail do it, and what the keys of bach's linear editing do to the chord at the cursor.");
    line();
    line ("| Check | Passed |");
    line ("| --- | --- |");

    const Roll roll = testRoll();

    // --- The grid ---
    {
        bool ok = near (edit::snapMs (30.0, 100.0), 0.0) && near (edit::snapMs (1260.0, 100.0), 1300.0) && near (edit::snapMs (1249.9, 100.0), 1200.0)
                  && near (edit::snapMs (-40.0, 100.0), 0.0) && near (edit::snapMs (333.0, 0.0), 333.0) && near (edit::snapMs (860.0, 857.0), 857.0);
        Roll r = roll;
        RollSelection all = edit::everything (r);
        ok = ok && edit::snapOnsets (r, all, 100.0)
                && near (r.voices[0].chords[0].onset, 0.0) && near (r.voices[0].chords[1].onset, 1300.0) && near (r.voices[0].chords[2].onset, 2000.0)
                && near (noteOf (r, 0, 0).duration, 530.0)                              // the lengths stay
                && all.notes.size() == 4 && ! edit::snapOnsets (r, all, 100.0);        // on the grid already
        // The ends: 0 + 530 ends at 500; 1300 + 250 at 1500 (the nearer line; at a tie the later one); a note that would end where it starts takes the next line.
        ok = ok && edit::snapTails (r, all, 100.0) && near (noteOf (r, 0, 0).duration, 500.0) && near (noteOf (r, 1, 0).duration, 300.0) && near (noteOf (r, 2, 0).duration, 500.0);
        r.voices[0].chords[2].notes[0].duration = 20.0;
        ok = ok && edit::snapTails (r, all, 100.0) && near (noteOf (r, 2, 0).duration, 100.0);
        // Only what is selected, and nothing that is locked.
        r = roll;
        r.voices[0].chords[1].flags = maket::flagLocked;
        RollSelection two;
        two.notes.insert ({ 0, 1, 0 });
        two.notes.insert ({ 0, 2, 0 });
        ok = ok && ! edit::snapOnsets (r, two, 100.0) && near (r.voices[0].chords[0].onset, 30.0) && near (r.voices[0].chords[1].onset, 1260.0);
        checkRow (ok, "A time goes to the nearest line of the grid and never before 0; the selected chords start on a line (their lengths stay), the selected notes end on one "
                      "(a note is never cut to nothing); what is locked or not selected stays");
    }

    // --- The chord at the cursor ---
    {
        bool ok = edit::chordAtOnset (roll, 0, 30.0, 0.0) == 0 && edit::chordAtOnset (roll, 0, 31.0, 0.0) == -1 && edit::chordAtOnset (roll, 0, 31.0, 1.0) == 0
                  && edit::chordAtOnset (roll, 0, 1260.0, 1.0) == 1 && edit::chordAtOnset (roll, 0, 500.0, 1.0) == -1 && edit::chordAtOnset (roll, 3, 30.0, 1.0) == -1
                  && near (edit::endOf (roll.voices[0].chords[0]), 560.0)
                  && near (edit::nearestOfLetter (6000.0, 6), 5900.0) && near (edit::nearestOfLetter (6000.0, 4), 5500.0)      // B and G: below middle C
                  && near (edit::nearestOfLetter (6000.0, 3), 6500.0) && near (edit::nearestOfLetter (6600.0, 0), 6000.0)      // F above; from F sharp the C below
                  // On the cursor's line: the C of the first chord on C, its C sharp too (drawn on C); the named D flat on D, not on C.
                  && edit::noteOnCursor (roll.voices[0].chords[0], 6000.0, 8) == 0 && edit::noteOnCursor (roll.voices[0].chords[0], 6200.0, 8) == -1
                  && edit::noteOnCursor (roll.voices[0].chords[1], 6200.0, 8) == 0 && edit::noteOnCursor (roll.voices[0].chords[1], 6000.0, 8) == -1;
        checkRow (ok, "The cursor finds the chord that starts where it stands, and in it the note drawn on its line or space (a C sharp is on C, a D flat on D); "
                      "a letter means the natural note of that name nearest to the cursor");
    }

    // --- Letters, plus and minus ---
    {
        Roll r = roll;
        // E with the cursor on D, at the named D flat: that note becomes the E next to the cursor, and loses its name.
        bool ok = edit::linearPitch (r, 0, 1, 6200.0, 2, 8) && near (noteOf (r, 1, 0).cents, 6400.0) && noteOf (r, 1, 0).pitchName.isEmpty();
        // G with the cursor on the A above, at the first chord: no note is drawn on A, so both become the G below the cursor.
        ok = ok && edit::linearPitch (r, 0, 0, 6900.0, 4, 8) && near (noteOf (r, 0, 0).cents, 6700.0) && near (noteOf (r, 0, 1).cents, 6700.0)
                && ! edit::linearPitch (r, 0, 0, 6900.0, 4, 8) && ! edit::linearPitch (r, 0, 7, 6900.0, 4, 8);

        // Plus on the E (the cursor on E), on eighth tones: E an eighth sharp, a quarter, three eighths, E sharp (which the pitch alone would draw as F).
        r = roll;
        ok = ok && edit::linearAlter (r, 0, 2, 6400.0, 1, 8) && near (noteOf (r, 2, 0).cents, 6425.0) && noteOf (r, 2, 0).pitchName.isEmpty();
        for (int i = 0; i < 3; ++i) ok = ok && edit::linearAlter (r, 0, 2, 6400.0, 1, 8);
        ok = ok && near (noteOf (r, 2, 0).cents, 6500.0) && noteOf (r, 2, 0).pitchName == "E#5"
                && maket::notation::spellAs (noteOf (r, 2, 0).pitchName, 6500.0, 8) == maket::notation::Spelling { 2, 4 };
        // Minus on the named D flat, on semitones: D double flat, which is a C.
        ok = ok && edit::linearAlter (r, 0, 1, 6200.0, -1, 2) && near (noteOf (r, 1, 0).cents, 6000.0) && noteOf (r, 1, 0).pitchName == "Dbb5";
        // With the cursor on C at the first chord: only the notes drawn on C... the first one found there, as bach.
        ok = ok && edit::linearAlter (r, 0, 0, 6000.0, 1, 2) && near (noteOf (r, 0, 0).cents, 6100.0) && near (noteOf (r, 0, 1).cents, 6100.0) && noteOf (r, 0, 0).pitchName.isEmpty();
        checkRow (ok, "A letter gives the note on the cursor that pitch, or every note of the chord when none is drawn there; "
                      "plus and minus go a step of the pitch grid and keep the letter: E, E an eighth sharp ... E sharp; D flat, D double flat");
    }

    // --- Digits, N, backspace ---
    {
        Roll r = roll;
        bool ok = edit::linearDuration (r, 0, 0, 400.0) && near (noteOf (r, 0, 0).duration, 400.0) && near (noteOf (r, 0, 1).duration, 400.0)
                  && ! edit::linearDuration (r, 0, 0, 400.0) && ! edit::linearDuration (r, 0, 0, 0.0);
        ok = ok && edit::linearStretch (r, 0, 0, 1.0, 1.0) && near (noteOf (r, 0, 0).duration, 401.0)
                && edit::linearStretch (r, 0, 0, -10.0, 1.0) && near (noteOf (r, 0, 0).duration, 391.0)
                && edit::linearStretch (r, 0, 0, 0.0, 2.0) && near (noteOf (r, 0, 0).duration, 782.0)
                && edit::linearStretch (r, 0, 0, 0.0, 0.5) && near (noteOf (r, 0, 1).duration, 391.0)
                && edit::linearStretch (r, 0, 0, -5000.0, 1.0) && near (noteOf (r, 0, 0).duration, 1.0);      // never to nothing
        // N: a note on the cursor, as long as the chord's first; not a second time at the same pitch.
        r = roll;
        ok = ok && edit::linearAddNote (r, 0, 2, 6700.0, 100) && r.voices[0].chords[2].notes.size() == 2 && near (noteOf (r, 2, 1).cents, 6700.0)
                && near (noteOf (r, 2, 1).duration, 500.0) && noteOf (r, 2, 1).velocity == 100 && ! edit::linearAddNote (r, 0, 2, 6700.0, 100);
        // Shift and backspace: the note on the cursor; the chord with it when it was the last. Backspace: the chord.
        ok = ok && ! edit::linearDeleteNote (r, 0, 2, 6200.0, 8)                                              // no note is drawn on D there
                && edit::linearDeleteNote (r, 0, 2, 6400.0, 8) && r.voices[0].chords[2].notes.size() == 1 && near (noteOf (r, 2, 0).cents, 6700.0)
                && edit::linearDeleteNote (r, 0, 2, 6700.0, 8) && r.voices[0].chords.size() == 2
                && edit::linearDeleteChord (r, 0, 0) && r.voices[0].chords.size() == 1 && near (r.voices[0].chords[0].onset, 1260.0)
                && ! edit::linearDeleteChord (r, 0, 5);
        // A locked chord answers to none of them.
        r = roll;
        r.voices[0].chords[0].flags = maket::flagLocked;
        ok = ok && ! edit::linearDuration (r, 0, 0, 400.0) && ! edit::linearPitch (r, 0, 0, 6000.0, 1, 8) && ! edit::linearAlter (r, 0, 0, 6000.0, 1, 8)
                && ! edit::linearAddNote (r, 0, 0, 6700.0, 100) && ! edit::linearDeleteChord (r, 0, 0) && ! edit::linearDeleteNote (r, 0, 0, 6000.0, 8)
                && maket::writeBachRollText (r) != maket::writeBachRollText (roll);     // (only the lock itself differs)
        checkRow (ok, "A digit gives every note of the chord its duration; the control key with plus and minus changes it by 1 or 10 ms, or doubles and halves it, never to nothing; "
                      "N adds a note on the cursor; backspace takes the chord away, with shift only the note on the cursor; a locked chord stays as it is");
    }

    // --- The new kinds of settings ---
    {
        maket::Settings settings (work.getChildFile ("settings 4c2.json"));
        bool ok = settings.isOn ("snapPitch") && ! settings.isOn ("snapOnsets") && ! settings.isOn ("snapTails") && ! settings.isOn ("gridFixed")
                  && settings.isOn ("linearSnap") && settings.isOn ("linearJump") && settings.isOn ("linearSound") && settings.isOn ("showStems") && settings.isOn ("showDurationLines")
                  && near (settings.getDouble ("gridPeriod"), 1000.0) && settings.getInt ("gridParts") == 10 && near (settings.getDouble ("linearStep"), 100.0);
        ok = ok && settings.set ("snapOnsets", "on").wasOk() && settings.isOn ("snapOnsets") && settings.set ("snapOnsets", "No").wasOk() && ! settings.isOn ("snapOnsets")
                && settings.set ("snapOnsets", "perhaps").failed() && settings.set ("snapOnsets", "").failed()
                && settings.set ("gridParts", "4").wasOk() && settings.set ("gridParts", "0").failed() && settings.set ("gridParts", "101").failed() && settings.set ("gridParts", "four").failed()
                && settings.set ("gridPeriod", "857").wasOk() && settings.set ("showStems", "off").wasOk();
        ok = ok && settings.save().wasOk();
        maket::Settings again (work.getChildFile ("settings 4c2.json"));
        ok = ok && again.load().wasOk() && again.getInt ("gridParts") == 4 && near (again.getDouble ("gridPeriod"), 857.0) && ! again.isOn ("showStems") && again.isOn ("snapPitch");
        checkRow (ok, "The View settings of a roll are kept with the preferences: the snap switches, the time grid (following the zoom, or 1000 ms in 10 parts), "
                      "the time step of entry note by note (100 ms), stems and duration lines; a switch is on or off and nothing else");
    }

    // --- Stage 4c.3: every place that shows a setting hears of a change made in another place ---
    {
        struct Counter : public maket::Settings::Listener
        {
            int heard = 0;
            void settingsChanged() override     { ++heard; }
        };
        maket::Settings settings (work.getChildFile ("settings 4c3.json"));
        Counter counter;
        settings.addListener (&counter);
        bool ok = settings.set ("snapOnsets", "on").wasOk() && counter.heard == 1;
        ok = ok && settings.set ("snapOnsets", "yes").wasOk() && counter.heard == 1;           // the same value again: no change
        ok = ok && settings.set ("snapOnsets", "perhaps").failed() && counter.heard == 1;      // refused: no change
        settings.reset ("snapOnsets");
        ok = ok && counter.heard == 2 && ! settings.isOn ("snapOnsets");
        settings.reset ("snapOnsets");
        ok = ok && counter.heard == 2;
        settings.removeListener (&counter);
        ok = ok && settings.set ("gridParts", "7").wasOk() && counter.heard == 2;
        checkRow (ok, "A change of a setting is told to whoever listens (the preferences page, every open roll), once, and only when the value really changes; "
                      "so a page never holds an older value that it could write back");
    }

    line();
}
