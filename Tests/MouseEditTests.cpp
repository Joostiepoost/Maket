// MouseEditTests.cpp — stage 4b: what the mouse does to notes, apart from
// the window: the way from a height on the paper to a pitch and a voice,
// adding and deleting, moving in time and pitch (with a change of voice),
// durations and trimming, the tail's pitch, velocity, copying, bach's
// dilation rectangle and slicing.

#include <JuceHeader.h>
#include <cmath>

#include "TestReport.h"
#include "../Source/Model/RollEdit.h"
#include "../Source/Notation/Spelling.h"
#include "../Source/Notation/Staves.h"
#include "../Source/Formats/BachRoll.h"

using namespace testreport;
using maket::NoteRef;
using maket::Roll;
using maket::RollSelection;
namespace edit = maket::edit;
namespace notation = maket::notation;

namespace
{
    maket::Note note (double cents, double duration, int velocity = 100)
    {
        maket::Note n;
        n.cents = cents;
        n.duration = duration;
        n.velocity = velocity;
        return n;
    }

    maket::Chord chord (double onset, std::initializer_list<maket::Note> notes)
    {
        maket::Chord c;
        c.onset = onset;
        c.notes = notes;
        return c;
    }

    /** Flute (G clef): C E G at 0, D at 1000, F with a glide at 2000, A and C at 3000. Cello (F clef): C at 500, F and C at 2500. */
    Roll testRoll()
    {
        Roll roll;
        maket::Voice flute, cello;
        flute.name = "Flute";
        flute.clef = "G";
        cello.name = "Cello";
        cello.clef = "F";
        flute.chords.push_back (chord (0.0,    { note (6000.0, 800.0), note (6400.0, 800.0, 60), note (6700.0, 800.0, 30) }));
        flute.chords.push_back (chord (1000.0, { note (6200.0, 500.0) }));
        auto gliding = note (6500.0, 900.0);
        gliding.breakpoints = { { 0.0, 0.0, 0.0, false, 0 }, { 0.5, 200.0, 0.0, false, 0 }, { 1.0, -100.0, 0.0, false, 0 } };
        flute.chords.push_back (chord (2000.0, { gliding }));
        flute.chords.push_back (chord (3000.0, { note (6900.0, 400.0), note (7200.0, 400.0) }));
        cello.chords.push_back (chord (500.0,  { note (3600.0, 1500.0) }));
        cello.chords.push_back (chord (2500.0, { note (4100.0, 700.0), note (4800.0, 700.0) }));
        roll.voices = { flute, cello };
        return roll;
    }

    RollSelection selectionOf (std::initializer_list<NoteRef> refs)
    {
        RollSelection s;
        for (const auto& r : refs) s.notes.insert (r);
        return s;
    }

    bool near (double a, double b)      { return std::abs (a - b) < 1.0e-6; }

    /** No mark of the editing functions is left on any note, and every voice's chords are in the order of their onsets. */
    bool clean (const Roll& roll)
    {
        for (const auto& voice : roll.voices)
        {
            double last = 0.0;
            for (const auto& c : voice.chords)
            {
                if (c.onset < last || c.notes.empty()) return false;
                last = c.onset;
                for (const auto& n : c.notes)
                    if ((n.flags & ~7) != 0) return false;
            }
        }
        return true;
    }
}

void testMouseEditing (const juce::File& work)
{
    line ("## 17. The mouse on notes (stage 4b)");
    line();
    line ("What adding, deleting, dragging, trimming, copying, dilating and slicing do to a roll, as bach.roll does them; and the way from a height on the paper to a pitch and to a voice.");
    line();
    line ("| Check | Passed |");
    line ("| --- | --- |");

    const Roll roll = testRoll();
    const auto layout = notation::layoutVoices (roll);
    const auto& flutePlace = layout.voices[0];
    const auto& celloPlace = layout.voices[1];

    // --- Heights, pitches, voices ---
    {
        bool ok = near (notation::centsAtStep (0.0), 6000.0) && near (notation::centsAtStep (1.0), 6200.0) && near (notation::centsAtStep (2.0), 6400.0)
                  && near (notation::centsAtStep (3.0), 6500.0) && near (notation::centsAtStep (0.5), 6100.0) && near (notation::centsAtStep (2.5), 6450.0)
                  && near (notation::centsAtStep (-1.0), 5900.0) && near (notation::centsAtStep (7.0), 7200.0) && near (notation::centsAtStep (-7.25), 4775.0);
        for (double cents = 2400.0; cents <= 9600.0 && ok; cents += 12.5)
            ok = near (notation::centsAtStep (notation::stepAtCents (cents)), cents)
                 && near (notation::centsAtUnits (celloPlace, notation::unitsOfCents (celloPlace, cents)), cents);
        // A note that lies on a step is drawn exactly there.
        ok = ok && near (notation::unitsOfCents (flutePlace, 6400.0), flutePlace.offset + flutePlace.clef.unitsOf (2.0))
                && near (notation::unitsOfCents (celloPlace, 4800.0), celloPlace.offset + celloPlace.clef.unitsOf (-7.0));

        // Rooms: the flute's reaches to 14 units under where the cello begins.
        const double border = celloPlace.offset + 14.0;
        ok = ok && notation::voiceAtUnits (layout, flutePlace.offset + 40.0) == 0 && notation::voiceAtUnits (layout, -500.0) == 0
                && notation::voiceAtUnits (layout, border - 0.01) == 0 && notation::voiceAtUnits (layout, border + 0.01) == 1
                && notation::voiceAtUnits (layout, celloPlace.offset + 40.0) == 1 && notation::voiceAtUnits (layout, 5000.0) == 1;

        using notation::shortName;
        ok = ok && shortName ({ 3, -1 }) == "F5 -1/8" && shortName ({ -13, 2 }) == "D3 +1/4" && shortName ({ -15, -3 }) == "B2 -3/8"
                && shortName ({ 0, 0 }) == "C5" && shortName ({ 0, 4 }) == "C#5" && shortName ({ -5, -4 }) == "Eb4" && shortName ({ 4, 3 }) == "G5 +3/8";
        checkRow (ok, "A height on the staves gives a pitch as in bach (evenly between neighbouring white keys) and back, for every clef; each voice has its room, "
                      "down to 14 units under the start of the next; a pitch is named shortly, as \"F5 -1/8\" and \"D3 +1/4\"");
    }

    // --- Adding and deleting ---
    {
        Roll r = roll;
        const auto a = edit::insertChord (r, 0, 1500.0, 6050.0, 250.0, 100);
        const auto b = edit::insertChord (r, 0, 1000.0, 7000.0, 250.0, 100);       // after the chord that is at 1000 already
        const auto c = edit::insertChord (r, 1, -20.0, 20000.0, 0.0, 300);         // brought within the limits
        bool ok = a == NoteRef { 0, 2, 0 } && b == NoteRef { 0, 2, 0 } && near (r.voices[0].chords[1].notes[0].cents, 6200.0)
                  && near (r.voices[0].chords[3].onset, 1500.0) && c == NoteRef { 1, 0, 0 } && near (r.voices[1].chords[0].onset, 0.0)
                  && near (r.voices[1].chords[0].notes[0].cents, 14400.0) && near (r.voices[1].chords[0].notes[0].duration, 1.0)
                  && r.voices[1].chords[0].notes[0].velocity == 127 && r.numNotes() == roll.numNotes() + 3 && clean (r)
                  && edit::insertChord (r, 7, 0.0, 6000.0, 100.0, 100) == NoteRef();

        // Deleting: a locked note stays, and stays selected; a chord without notes is gone.
        r = roll;
        r.voices[0].chords[0].notes[1].flags = maket::flagLocked;
        auto s = selectionOf ({ { 0, 0, 0 }, { 0, 0, 1 }, { 0, 1, 0 }, { 1, 1, 1 } });
        ok = ok && edit::removeNotes (r, s) && r.numNotes() == roll.numNotes() - 3 && r.voices[0].chords.size() == 3
                && r.voices[0].chords[0].notes.size() == 2 && near (r.voices[0].chords[1].onset, 2000.0) && r.voices[1].chords[1].notes.size() == 1
                && s == selectionOf ({ { 0, 0, 0 } }) && r.voices[0].chords[0].notes[0].flags == maket::flagLocked && clean (r)
                && ! edit::removeNotes (r, s);

        // One note by itself: the rest of the selection follows to its new places.
        r = roll;
        s = selectionOf ({ { 0, 0, 2 }, { 0, 2, 0 } });
        ok = ok && edit::removeNote (r, s, { 0, 1, 0 }) && r.voices[0].chords.size() == 3 && s == selectionOf ({ { 0, 0, 2 }, { 0, 1, 0 } })
                && edit::removeNote (r, s, { 0, 0, 0 }) && s == selectionOf ({ { 0, 0, 1 }, { 0, 1, 0 } }) && near (r.voices[0].chords[0].notes[1].cents, 6700.0)
                && ! edit::removeNote (r, s, { 0, 9, 0 }) && clean (r);
        checkRow (ok, "A new chord of one note comes to stand by its onset, after a chord that is at that time already; deleting takes the selected notes away "
                      "and with them a chord that is left empty; a locked note stays; the rest of a selection follows to its new places");
    }

    // --- Moving in time ---
    {
        Roll r = roll;
        auto s = selectionOf ({ { 0, 0, 1 } });         // one note of the chord of three: the chord moves
        edit::Move by;
        by.ms = 1500.0;
        bool ok = edit::move (r, s, by) && near (r.voices[0].chords[0].onset, 1000.0) && near (r.voices[0].chords[1].onset, 1500.0)
                  && r.voices[0].chords[1].notes.size() == 3 && s == selectionOf ({ { 0, 1, 1 } }) && clean (r);

        // Nothing before 0: the earliest of the selection stops there and the others with it.
        r = roll;
        s = selectionOf ({ { 0, 1, 0 }, { 0, 2, 0 }, { 1, 0, 0 } });
        by.ms = -800.0;
        ok = ok && edit::move (r, s, by) && near (r.voices[1].chords[0].onset, 0.0) && near (r.voices[0].chords[1].onset, 500.0) && near (r.voices[0].chords[2].onset, 1500.0);
        s = selectionOf ({ { 0, 0, 0 } });
        ok = ok && ! edit::move (r, s, by) && near (r.voices[0].chords[0].onset, 0.0);

        // A locked chord, or a chord in a locked voice, does not move.
        r = roll;
        r.voices[0].chords[1].flags = maket::flagLocked;
        r.voices[1].flags = maket::flagLocked;
        s = selectionOf ({ { 0, 1, 0 }, { 0, 2, 0 }, { 1, 0, 0 } });
        by.ms = 100.0;
        ok = ok && edit::move (r, s, by) && near (r.voices[0].chords[1].onset, 1000.0) && near (r.voices[0].chords[2].onset, 2100.0) && near (r.voices[1].chords[0].onset, 500.0);
        checkRow (ok, "Dragged in time, a chord moves as a whole, also when one of its notes is selected; the voice's chords stay in the order of their onsets and the selection follows; "
                      "nothing goes before time 0; what is locked stays");
    }

    // --- Moving in pitch, and from voice to voice ---
    {
        Roll r = roll;
        r.voices[0].chords[1].notes[0].pitchName = "D5";
        auto s = selectionOf ({ { 0, 1, 0 }, { 0, 0, 2 } });
        edit::Move by;
        by.cents = 130.0;
        by.pitchGrid = 25.0;
        bool ok = edit::move (r, s, by, &layout) && near (r.voices[0].chords[1].notes[0].cents, 6325.0) && r.voices[0].chords[1].notes[0].pitchName.isEmpty()
                  && near (r.voices[0].chords[0].notes[2].cents, 6825.0) && near (r.voices[0].chords[0].notes[0].cents, 6000.0);
        by.pitchGrid = 0.0;
        by.cents = -30.5;
        ok = ok && edit::move (r, s, by, &layout) && near (r.voices[0].chords[1].notes[0].cents, 6294.5);

        // Down out of the flute's room: the note goes over to the cello at the same height, into a chord of its own.
        r = roll;
        s = selectionOf ({ { 0, 1, 0 } });
        by.cents = -2400.0;
        const double height = notation::unitsOfCents (flutePlace, 3800.0);
        ok = ok && notation::voiceAtUnits (layout, height) == 1
                && edit::move (r, s, by, &layout) && r.voices[0].chords.size() == 3 && r.voices[1].chords.size() == 3
                && near (r.voices[1].chords[1].onset, 1000.0) && near (r.voices[1].chords[1].notes[0].cents, notation::centsAtUnits (celloPlace, height))
                && s == selectionOf ({ { 1, 1, 0 } }) && clean (r);
        // And up again by the same amount: back in the flute, at its first pitch.
        by.cents = 2400.0;
        ok = ok && edit::move (r, s, by, &layout) && r.voices[1].chords.size() == 2 && s == selectionOf ({ { 0, 1, 0 } }) && near (r.voices[0].chords[1].notes[0].cents, 6200.0);

        // With "notes stay in their voice" it stays, however low.
        r = roll;
        s = selectionOf ({ { 0, 1, 0 } });
        by.cents = -2400.0;
        by.mayChangeVoice = false;
        ok = ok && edit::move (r, s, by, &layout) && r.voices[1].chords.size() == 2 && near (r.voices[0].chords[1].notes[0].cents, 3800.0);
        // A note that already lies in the other voice's room and moves away from it stays too.
        by.mayChangeVoice = true;
        by.cents = 100.0;
        ok = ok && edit::move (r, s, by, &layout) && near (r.voices[0].chords[1].notes[0].cents, 3900.0) && r.voices[1].chords.size() == 2;

        // Into a chord that is at exactly the same onset: the note joins it.
        r = roll;
        r.voices[0].chords[1].onset = 500.0;
        s = selectionOf ({ { 0, 1, 0 } });
        by.cents = -2400.0;
        ok = ok && edit::move (r, s, by, &layout) && r.voices[1].chords.size() == 2 && r.voices[1].chords[0].notes.size() == 2 && s == selectionOf ({ { 1, 0, 1 } });
        // Not into a locked voice.
        r = roll;
        r.voices[1].flags = maket::flagLocked;
        s = selectionOf ({ { 0, 1, 0 } });
        ok = ok && edit::move (r, s, by, &layout) && r.voices[1].chords.size() == 2 && near (r.voices[0].chords[1].notes[0].cents, 3800.0);
        checkRow (ok, "Dragged in pitch, the selected notes move by the same interval and are rounded to the pitch grid when it is on; a moved note loses the name the file gave it; "
                      "a note that comes to lie in another voice's room goes over to that voice at the same height (into a chord at exactly its onset when there is one) "
                      "and comes back the same way; it stays when notes may not change voice, when it moves away from that room, or when that voice is locked");
    }

    // --- Durations, trimming, the tail, velocity ---
    {
        Roll r = roll;
        const auto glide = selectionOf ({ { 0, 2, 0 } });
        auto& g = r.voices[0].chords[2].notes[0];
        bool ok = edit::changeDuration (r, glide, 300.0) && near (g.duration, 1200.0) && near (g.breakpoints[1].position, 0.5)
                  && edit::changeDuration (r, glide, -5000.0) && near (g.duration, 1.0) && ! edit::changeDuration (r, glide, -10.0);

        // Trimming the end: the middle point of the glide stays at 450 ms; when the note no longer reaches it, it goes.
        r = roll;
        auto* t = &r.voices[0].chords[2].notes[0];
        ok = ok && edit::trimEnd (r, glide, -300.0) && near (t->duration, 600.0) && t->breakpoints.size() == 3 && near (t->breakpoints[1].position, 0.75)
                && edit::trimEnd (r, glide, 900.0) && near (t->duration, 1500.0) && near (t->breakpoints[1].position, 0.3)
                && edit::trimEnd (r, glide, -1100.0) && near (t->duration, 400.0) && t->breakpoints.size() == 2 && near (t->breakpoints[1].cents, -100.0);

        // Trimming the start: the onset moves, the end stays, the middle point stays at its time.
        r = roll;
        auto s = glide;
        ok = ok && edit::trimStart (r, s, 300.0) && near (r.voices[0].chords[2].onset, 2300.0) && near (r.voices[0].chords[2].notes[0].duration, 600.0)
                && near (r.voices[0].chords[2].notes[0].breakpoints[1].position, 0.25)
                && edit::trimStart (r, s, 5000.0) && near (r.voices[0].chords[2].notes[0].duration, 1.0) && near (r.voices[0].chords[2].onset, 2899.0);
        r = roll;
        s = selectionOf ({ { 0, 1, 0 } });
        ok = ok && edit::trimStart (r, s, -4000.0) && near (r.voices[0].chords[1].onset, 0.0) && near (r.voices[0].chords[1].notes[0].duration, 1500.0)
                && r.voices[0].chords[1].notes.size() == 1 && s == selectionOf ({ { 0, 1, 0 } }) && clean (r);

        // The tail's pitch: a plain note becomes a glide, and stops being one when the tail is back.
        r = roll;
        const auto plain = selectionOf ({ { 0, 1, 0 } });
        auto& p = r.voices[0].chords[1].notes[0];
        ok = ok && edit::moveTail (r, plain, 130.0, 50.0) && p.breakpoints.size() == 2 && near (p.breakpoints[1].cents, 150.0) && near (p.cents, 6200.0)
                && edit::moveTail (r, plain, -150.0, 0.0) && p.breakpoints.empty()
                && edit::moveTail (r, glide, 60.0, 0.0) && near (r.voices[0].chords[2].notes[0].breakpoints[2].cents, -40.0) && ! edit::moveTail (r, glide, 0.0, 0.0);

        // Velocity: each note within 1 to 127.
        const auto three = selectionOf ({ { 0, 0, 0 }, { 0, 0, 1 }, { 0, 0, 2 } });
        ok = ok && edit::changeVelocity (r, three, 40.4) && r.voices[0].chords[0].notes[0].velocity == 127 && r.voices[0].chords[0].notes[1].velocity == 100
                && r.voices[0].chords[0].notes[2].velocity == 70 && ! edit::changeVelocity (r, three, 0.4)
                && edit::changeVelocity (r, three, -99.0) && r.voices[0].chords[0].notes[1].velocity == 1 && r.voices[0].chords[0].notes[0].velocity == 28;

        // What is locked is left alone by all of them.
        r = roll;
        r.voices[0].chords[1].notes[0].flags = maket::flagLocked;
        s = plain;
        ok = ok && ! edit::changeDuration (r, plain, 50.0) && ! edit::trimEnd (r, plain, 50.0) && ! edit::trimStart (r, s, 50.0)
                && ! edit::moveTail (r, plain, 50.0, 0.0) && ! edit::changeVelocity (r, plain, -5.0) && edit::isLocked (r, { 0, 1, 0 }) && ! edit::isLocked (r, { 0, 0, 0 });
        checkRow (ok, "A dragged tail makes the note longer or shorter (at least 1 ms) and a glide keeps its shape; trimming keeps the glide's points at their times instead, "
                      "at the end and at the start; a tail dragged up or down makes a glide, and none when it is back; velocity stays within 1 to 127; what is locked is left alone");
    }

    // --- Copying ---
    {
        Roll r = roll;
        auto s = selectionOf ({ { 0, 0, 1 }, { 1, 1, 0 }, { 1, 1, 1 } });
        bool ok = edit::copyNotes (r, s, false) && r.numNotes() == roll.numNotes() + 3 && r.voices[0].chords.size() == 5 && r.voices[1].chords.size() == 3
                  && r.voices[0].chords[1].notes.size() == 1 && near (r.voices[0].chords[1].notes[0].cents, 6400.0) && near (r.voices[0].chords[1].onset, 0.0)
                  && r.voices[0].chords[0].notes.size() == 3 && r.voices[1].chords[2].notes.size() == 2
                  && s == selectionOf ({ { 0, 1, 0 }, { 1, 2, 0 }, { 1, 2, 1 } }) && clean (r);
        // The copies are what a drag then moves.
        edit::Move by;
        by.ms = 700.0;
        by.cents = 100.0;
        ok = ok && edit::move (r, s, by) && near (r.voices[0].chords[0].notes[1].cents, 6400.0) && near (r.voices[0].chords[1].onset, 700.0)
                && near (r.voices[0].chords[1].notes[0].cents, 6500.0);

        r = roll;
        s = selectionOf ({ { 0, 0, 1 } });
        ok = ok && edit::copyNotes (r, s, true) && r.voices[0].chords.size() == 4 && r.voices[0].chords[0].notes.size() == 4 && s == selectionOf ({ { 0, 0, 3 } })
                && r.voices[0].chords[0].notes[3].flags == 0;
        RollSelection none;
        ok = ok && ! edit::copyNotes (r, none, false) && none.isEmpty();
        checkRow (ok, "Copying leaves the notes where they are and makes copies, each chord's in a new chord at the same onset or in the chord itself; the copies are selected, "
                      "so that the drag that follows moves them");
    }

    // --- The dilation rectangle ---
    {
        Roll r = roll;
        auto s = selectionOf ({ { 0, 1, 0 }, { 0, 2, 0 } });           // at 1000 (500 long) and at 2000 (900 long)
        bool ok = edit::dilateTime (r, s, 2.0, 1000.0, 3000.0)
                  && near (r.voices[0].chords[1].onset, 1000.0) && near (r.voices[0].chords[1].notes[0].duration, 1000.0)
                  && near (r.voices[0].chords[2].onset, 3000.0) && near (r.voices[0].chords[2].notes[0].duration, 1800.0)
                  && ! edit::dilateTime (r, s, 1.0, 1000.0, 3000.0);
        // From the right edge leftwards: the right edge is what stays.
        r = roll;
        ok = ok && edit::dilateTime (r, s, 0.5, 3000.0, 3000.0) && near (r.voices[0].chords[1].onset, 2000.0) && near (r.voices[0].chords[1].notes[0].duration, 250.0)
                && near (r.voices[0].chords[2].onset, 2500.0) && near (r.voices[0].chords[2].notes[0].duration, 450.0) && s == selectionOf ({ { 0, 1, 0 }, { 0, 2, 0 } });
        // A note that reaches beyond the rectangle: only the part inside is stretched.
        r = roll;
        ok = ok && edit::dilateTime (r, s, 2.0, 1000.0, 2500.0) && near (r.voices[0].chords[2].notes[0].duration, 400.0 + 1000.0);

        // In pitch, about the height of middle C on the flute's staff: the chord C E G becomes C, G sharp, D.
        r = roll;
        const auto three = selectionOf ({ { 0, 0, 0 }, { 0, 0, 1 }, { 0, 0, 2 } });
        ok = ok && edit::dilatePitch (r, three, 2.0, notation::unitsOfCents (flutePlace, 6000.0), layout)
                && near (r.voices[0].chords[0].notes[0].cents, 6000.0) && near (r.voices[0].chords[0].notes[1].cents, 6800.0) && near (r.voices[0].chords[0].notes[2].cents, 7400.0)
                && ! edit::dilatePitch (r, three, 1.0, 0.0, layout) && clean (r);
        checkRow (ok, "bach's dilation rectangle: in time the onsets spread out from the edge that stays, and durations with them (of a note that reaches beyond the rectangle only the part inside); "
                      "in pitch the intervals grow or shrink about the height that stays");
    }

    // --- Slicing ---
    {
        Roll r = roll;
        auto s = selectionOf ({ { 0, 2, 0 }, { 0, 3, 1 } });
        bool ok = edit::slice (r, s, { 0, 2, 0 }, 2300.0) && r.voices[0].chords.size() == 5 && r.numNotes() == roll.numNotes() + 1;
        const auto& first = r.voices[0].chords[2].notes[0];
        const auto& second = r.voices[0].chords[3].notes[0];
        ok = ok && near (first.duration, 300.0) && first.breakpoints.size() == 2 && near (first.breakpoints[1].cents, 400.0 / 3.0)
                && near (r.voices[0].chords[3].onset, 2300.0) && near (second.duration, 600.0) && near (second.cents, 6500.0 + 400.0 / 3.0)
                && second.breakpoints.size() == 3 && near (second.breakpoints[1].position, 0.25) && near (second.breakpoints[1].cents, 200.0 - 400.0 / 3.0)
                && near (second.breakpoints[2].cents, -100.0 - 400.0 / 3.0)
                && s == selectionOf ({ { 0, 2, 0 }, { 0, 4, 1 } }) && clean (r);
        // A plain note: two plain notes. Outside the note, or on a locked note: nothing.
        ok = ok && edit::slice (r, s, { 0, 1, 0 }, 1200.0) && near (r.voices[0].chords[1].notes[0].duration, 200.0) && near (r.voices[0].chords[2].onset, 1200.0)
                && near (r.voices[0].chords[2].notes[0].duration, 300.0) && r.voices[0].chords[2].notes[0].breakpoints.empty()
                && ! edit::slice (r, s, { 0, 0, 0 }, 0.0) && ! edit::slice (r, s, { 0, 0, 0 }, 800.0) && ! edit::slice (r, s, { 0, 0, 0 }, 5000.0);
        r.voices[0].chords[0].flags = maket::flagLocked;
        ok = ok && ! edit::slice (r, s, { 0, 0, 0 }, 400.0);

        // Everything above, through the file: written as bach text and read again it is the same roll.
        Roll back;
        juce::StringArray remarks;
        const auto file = work.getChildFile ("mouse edits.txt");
        ok = ok && maket::writeBachRollFile (file, r).wasOk() && maket::readBachRollFile (file, back, remarks).wasOk()
                && maket::writeBachRollText (back) == maket::writeBachRollText (r) && back.numNotes() == r.numNotes();
        checkRow (ok, "\"Slice Note\" cuts a note in two at a time; a glide is cut where it stands at that moment, so that the two halves sound as the whole did; "
                      "the roll after all these changes is written as bach text and read back the same");
    }

    line();
}
