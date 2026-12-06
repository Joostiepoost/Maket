// GlideTests.cpp — stage 4e.2: glide points and tails (bach's pitch breakpoints):
// adding, deleting, moving, slopes, typed values, copy and paste of a duration line.

#include <JuceHeader.h>
#include <cmath>

#include "TestReport.h"
#include "../Source/Model/RollEdit.h"
#include "../Source/Model/Bindings.h"
#include "../Source/Notation/Glides.h"
#include "../Source/Formats/BachRoll.h"

using namespace testreport;
using maket::Roll;
using maket::NoteRef;
using maket::PointRef;
using maket::RollSelection;
namespace edit = maket::edit;

namespace
{
    bool near (double a, double b, double within = 1.0e-9)     { return std::abs (a - b) <= within; }

    /** One voice with three notes of 1000, 2000 and 500 ms, at 0, 2000 and 5000 ms, all on C5 (7200 cents). */
    Roll threeNotes()
    {
        Roll roll;
        maket::Voice voice;
        voice.clef = "G";
        const double onsets[] = { 0.0, 2000.0, 5000.0 }, durations[] = { 1000.0, 2000.0, 500.0 };
        for (int i = 0; i < 3; ++i)
        {
            maket::Chord chord;
            chord.onset = onsets[i];
            maket::Note note;
            note.cents = 7200.0;
            note.duration = durations[i];
            chord.notes.push_back (note);
            voice.chords.push_back (std::move (chord));
        }
        roll.voices.push_back (std::move (voice));
        return roll;
    }

    maket::Note& noteOf (Roll& roll, int chord)                 { return roll.voices[0].chords[(size_t) chord].notes[0]; }

    /** The line as text: place, cents and slope of every point. */
    juce::String lineOf (const maket::Note& note)
    {
        juce::StringArray all;
        for (const auto& p : note.breakpoints)
            all.add (juce::String (p.position, 3) + "/" + juce::String (juce::roundToInt (p.cents)) + "/" + juce::String (p.slope, 2));
        return all.joinIntoString (" ");
    }

    RollSelection points (std::initializer_list<PointRef> refs)
    {
        RollSelection s;
        for (const auto& r : refs) s.points.insert (r);
        return s;
    }
}

void testGlides (const juce::File& work)
{
    line ("## 23. Glide points and tails (stage 4e.2)");
    line();
    line ("bach's pitch breakpoints: the points of a note's duration line. The head is the first, the tail the last; "
          "a place runs from 0 to 1 along the note, a pitch is counted in cents from the pitch of the note.");
    line();
    line ("| Check | Passed |");
    line ("| --- | --- |");

    // --- Adding ---
    {
        Roll roll = threeNotes();
        bool ok = edit::addPoint (roll, { 0, 0, 0 }, 0.0) == -1 && edit::addPoint (roll, { 0, 0, 0 }, 1.0) == -1 && edit::addPoint (roll, { 0, 0, 0 }, 1.4) == -1
                  && noteOf (roll, 0).breakpoints.empty();
        ok = ok && edit::addPoint (roll, { 0, 0, 0 }, 0.5) == 1 && lineOf (noteOf (roll, 0)) == "0.000/0/0.00 0.500/0/0.00 1.000/0/0.00";
        // On a line that glides: the point lies on the line, so nothing moves.
        noteOf (roll, 1).breakpoints = { { 0.0, 0.0, 0.0, false, 0 }, { 1.0, 400.0, 0.0, false, 0 } };
        ok = ok && edit::addPoint (roll, { 0, 1, 0 }, 0.25) == 1 && edit::addPoint (roll, { 0, 1, 0 }, 0.75) == 2
                && lineOf (noteOf (roll, 1)) == "0.000/0/0.00 0.250/100/0.00 0.750/300/0.00 1.000/400/0.00";
        noteOf (roll, 2).flags = maket::flagLocked;
        ok = ok && edit::addPoint (roll, { 0, 2, 0 }, 0.5) == -1 && noteOf (roll, 2).breakpoints.empty() && edit::addPoint (roll, { 0, 7, 0 }, 0.5) == -1;
        checkRow (ok, "A point is added on the line as it is: in the middle of a level line, and at a quarter and three quarters of a glide of 400 cents at 100 and 300; "
                      "not at the head, at the tail or beyond, and not in a locked note");
    }
    {
        // A curved segment: the point lies on the curve, and each half gets half the slope (bach).
        Roll roll = threeNotes();
        noteOf (roll, 0).breakpoints = { { 0.0, 0.0, 0.0, false, 0 }, { 1.0, 1200.0, 0.6, false, 0 } };
        const double onCurve = 1200.0 * maket::notation::slopeCurve (0.5, 0.6);
        bool ok = edit::addPoint (roll, { 0, 0, 0 }, 0.5) == 1 && noteOf (roll, 0).breakpoints.size() == 3;
        if (ok)
        {
            const auto& b = noteOf (roll, 0).breakpoints;
            ok = near (b[1].cents, onCurve) && onCurve > 1.0 && onCurve < 600.0 && near (b[1].slope, 0.3) && near (b[2].slope, 0.3) && near (b[1].position, 0.5);
        }
        checkRow (ok, "A point added on a curved segment lies on the curve, and both halves get half the slope, as in bach");
    }

    // --- Deleting ---
    {
        Roll roll = threeNotes();
        noteOf (roll, 0).breakpoints = { { 0.0, 0.0, 0.0, false, 0 }, { 0.3, 200.0, 0.0, false, 0 }, { 0.6, -100.0, 0.4, false, 0 }, { 1.0, 300.0, 0.5, false, 0 } };
        bool ok = ! edit::removePoint (roll, { 0, 0, 0, 0 }) && ! edit::removePoint (roll, { 0, 0, 0, 3 }) && ! edit::removePoint (roll, { 0, 0, 0, 9 });
        ok = ok && edit::removePoint (roll, { 0, 0, 0, 1 }) && lineOf (noteOf (roll, 0)) == "0.000/0/0.00 0.600/-100/0.40 1.000/300/0.50";
        // The tail: back to the pitch of the note, with a straight line; the other points stay.
        ok = ok && edit::removePoint (roll, { 0, 0, 0, -1 }) && lineOf (noteOf (roll, 0)) == "0.000/0/0.00 0.600/-100/0.40 1.000/0/0.00"
                && ! edit::removePoint (roll, { 0, 0, 0, -1 });
        // The last point of a level line: the note has no glide any more.
        ok = ok && edit::removePoint (roll, { 0, 0, 0, 1 }) && noteOf (roll, 0).breakpoints.empty();

        // The delete key on a selection: two points of one note and a tail.
        noteOf (roll, 1).breakpoints = { { 0.0, 0.0, 0.0, false, 0 }, { 0.2, 50.0, 0.0, false, 0 }, { 0.4, 100.0, 0.0, false, 0 }, { 0.8, 150.0, 0.0, false, 0 }, { 1.0, 200.0, 0.0, false, 0 } };
        auto chosen = points ({ { 0, 1, 0, 1 }, { 0, 1, 0, 3 }, { 0, 1, 0, -1 } });
        ok = ok && edit::removePoints (roll, chosen) && lineOf (noteOf (roll, 1)) == "0.000/0/0.00 0.400/100/0.00 1.000/0/0.00"
                && chosen.points.size() == 1 && chosen.points.begin()->isTail() && ! edit::removePoints (roll, chosen);
        checkRow (ok, "Deleting: a point between head and tail goes; a tail goes back to the pitch of its note; a note whose line is level and without points has no glide left; "
                      "the delete key takes several points of one note at once and leaves a selected tail selected");
    }

    // --- Moving ---
    {
        Roll roll = threeNotes();
        noteOf (roll, 1).breakpoints = { { 0.0, 0.0, 0.0, false, 0 }, { 0.25, 100.0, 0.0, false, 0 }, { 0.5, 200.0, 0.0, false, 0 }, { 1.0, 0.0, 0.0, false, 0 } };
        Roll moved = roll;
        // 200 ms later in a note of 2000 ms: a tenth further; 130 cents up with a grid of 50: from 7300 to 7450 (7430 on the grid).
        bool ok = edit::movePoints (moved, points ({ { 0, 1, 0, 1 } }), 200.0, 130.0, 50.0, false)
                  && near (noteOf (moved, 1).breakpoints[1].position, 0.35) && near (noteOf (moved, 1).breakpoints[1].cents, 250.0);
        // Never past a neighbour.
        Roll far = roll;
        ok = ok && edit::movePoints (far, points ({ { 0, 1, 0, 1 } }), 5000.0, 0.0, 0.0, false)
                && noteOf (far, 1).breakpoints[1].position < 0.5 && noteOf (far, 1).breakpoints[1].position > 0.499;
        far = roll;
        ok = ok && edit::movePoints (far, points ({ { 0, 1, 0, 2 } }), -5000.0, 0.0, 0.0, false)
                && noteOf (far, 1).breakpoints[2].position > 0.25 && noteOf (far, 1).breakpoints[2].position < 0.251;
        // Two points of one note together keep their distance, to the right and to the left.
        Roll both = roll;
        ok = ok && edit::movePoints (both, points ({ { 0, 1, 0, 1 }, { 0, 1, 0, 2 } }), 400.0, 0.0, 0.0, false)
                && near (noteOf (both, 1).breakpoints[1].position, 0.45) && near (noteOf (both, 1).breakpoints[2].position, 0.7);
        both = roll;
        ok = ok && edit::movePoints (both, points ({ { 0, 1, 0, 1 }, { 0, 1, 0, 2 } }), -400.0, 0.0, 0.0, false)
                && near (noteOf (both, 1).breakpoints[1].position, 0.05) && near (noteOf (both, 1).breakpoints[2].position, 0.3);
        // Without a grid the pitch is free.
        Roll free = roll;
        ok = ok && edit::movePoints (free, points ({ { 0, 1, 0, 2 } }), 0.0, -33.0, 0.0, false) && near (noteOf (free, 1).breakpoints[2].cents, 167.0);
        ok = ok && ! edit::movePoints (free, points ({ { 0, 1, 0, 2 } }), 0.0, 0.0, 0.0, false);
        checkRow (ok, "A point is moved in time by the part of its note that the way stands for, and never past a neighbour; several points of one note go together; "
                      "its pitch goes onto the pitch grid when there is one");
    }
    {
        Roll roll = threeNotes();
        noteOf (roll, 1).breakpoints = { { 0.0, 0.0, 0.0, false, 0 }, { 0.5, 200.0, 0.0, false, 0 }, { 1.0, 0.0, 0.0, false, 0 } };
        const auto tails = points ({ { 0, 0, 0, -1 }, { 0, 1, 0, -1 } });
        Roll longer = roll;
        // The duration: both notes 500 ms longer; the point of the second keeps its place along the note (so it comes later).
        bool ok = edit::onlyTails (tails) && ! edit::onlyTails (points ({ { 0, 1, 0, 1 }, { 0, 1, 0, -1 } })) && ! edit::onlyTails ({})
                  && edit::notesOfTails (tails).notes.size() == 2;
        ok = ok && edit::movePoints (longer, tails, 500.0, 0.0, 0.0, false) && near (noteOf (longer, 0).duration, 1500.0) && near (noteOf (longer, 1).duration, 2500.0)
                && near (noteOf (longer, 1).breakpoints[1].position, 0.5);
        // The trim: the point keeps its time (1000 ms after the start), so its place along the longer note is 0.4.
        Roll trimmed = roll;
        ok = ok && edit::movePoints (trimmed, tails, 500.0, 0.0, 0.0, true) && near (noteOf (trimmed, 1).duration, 2500.0)
                && near (noteOf (trimmed, 1).breakpoints[1].position, 0.4, 1.0e-6);
        // The pitch: the first note gets a glide of its own, the second glides somewhere else.
        Roll glides = roll;
        ok = ok && edit::movePoints (glides, tails, 0.0, 150.0, 0.0, false) && lineOf (noteOf (glides, 0)) == "0.000/0/0.00 1.000/150/0.00"
                && near (noteOf (glides, 1).breakpoints[2].cents, 150.0) && near (noteOf (glides, 1).breakpoints[1].cents, 200.0);
        // A point and a tail together: the point in its note, the tail the duration.
        Roll mixed = roll;
        ok = ok && edit::movePoints (mixed, points ({ { 0, 1, 0, 1 }, { 0, 0, 0, -1 } }), 200.0, 0.0, 0.0, false)
                && near (noteOf (mixed, 1).breakpoints[1].position, 0.6) && near (noteOf (mixed, 0).duration, 1200.0) && near (noteOf (mixed, 1).duration, 2000.0);
        checkRow (ok, "A selected tail: moved in time it changes the duration of its note (the points keep their places along it), with the trim key they keep their times; "
                      "moved in pitch the note glides there. Points and tails can be moved together");
    }

    // --- Slopes ---
    {
        Roll roll = threeNotes();
        noteOf (roll, 1).breakpoints = { { 0.0, 0.0, 0.0, false, 0 }, { 0.5, 400.0, 0.0, false, 0 }, { 1.0, 0.0, 0.0, false, 0 } };
        bool ok = edit::segmentAt (roll, { 0, 1, 0 }, 0.2) == 1 && edit::segmentAt (roll, { 0, 1, 0 }, 0.7) == 2 && edit::segmentAt (roll, { 0, 1, 0 }, 1.0) == 2
                  && edit::segmentAt (roll, { 0, 0, 0 }, 0.5) == -1;
        // The hand goes up: a rising segment rises earlier (bach's negative slope), a falling one falls later (positive): both bend upward.
        ok = ok && edit::changeSlope (roll, { 0, 1, 0 }, 1, 0.5) && near (noteOf (roll, 1).breakpoints[1].slope, -0.5)
                && edit::changeSlope (roll, { 0, 1, 0 }, 2, 0.5) && near (noteOf (roll, 1).breakpoints[2].slope, 0.5);
        ok = ok && edit::changeSlope (roll, { 0, 1, 0 }, 1, 3.0) && near (noteOf (roll, 1).breakpoints[1].slope, -1.0)
                && ! edit::changeSlope (roll, { 0, 1, 0 }, 1, 0.2) && ! edit::changeSlope (roll, { 0, 1, 0 }, 0, 0.2) && ! edit::changeSlope (roll, { 0, 0, 0 }, 1, 0.2);
        // Esc: of the selected points only.
        ok = ok && edit::resetSlopes (roll, points ({ { 0, 1, 0, 1 } })) && near (noteOf (roll, 1).breakpoints[1].slope, 0.0) && near (noteOf (roll, 1).breakpoints[2].slope, 0.5)
                && edit::resetSlopes (roll, points ({ { 0, 1, 0, -1 } })) && near (noteOf (roll, 1).breakpoints[2].slope, 0.0)
                && ! edit::resetSlopes (roll, points ({ { 0, 1, 0, 1 }, { 0, 1, 0, -1 }, { 0, 0, 0, -1 } }));
        checkRow (ok, "The slope of a segment: a way up of the hand bends a rising and a falling segment upward, as in bach, within -1 to 1; "
                      "Esc makes the segments that lead to the selected points straight again, and only those");
    }

    // --- Typed values ---
    {
        Roll roll = threeNotes();
        noteOf (roll, 1).breakpoints = { { 0.0, 0.0, 0.0, false, 0 }, { 0.5, 400.0, 0.0, false, 0 }, { 1.0, 0.0, 0.0, false, 0 } };
        double ms = 500.0, cents = -250.0, slope = 0.25, tooFar = 99999.0, steep = 7.0;
        bool ok = edit::setPoint (roll, { 0, 1, 0, 1 }, &ms, &cents, &slope) && lineOf (noteOf (roll, 1)) == "0.000/0/0.00 0.250/-250/0.25 1.000/0/0.00";
        ok = ok && edit::setPoint (roll, { 0, 1, 0, 1 }, &tooFar, nullptr, &steep) && noteOf (roll, 1).breakpoints[1].position < 1.0
                && noteOf (roll, 1).breakpoints[1].position > 0.999 && near (noteOf (roll, 1).breakpoints[1].slope, 1.0);
        // The tail of a note without a glide gets one; a typed 0 takes it away again.
        double up = 700.0, level = 0.0;
        ok = ok && edit::setPoint (roll, { 0, 0, 0, -1 }, &ms, &up, nullptr) && lineOf (noteOf (roll, 0)) == "0.000/0/0.00 1.000/700/0.00" && near (noteOf (roll, 0).duration, 1000.0)
                && edit::setPoint (roll, { 0, 0, 0, -1 }, nullptr, &level, nullptr) && noteOf (roll, 0).breakpoints.empty()
                && ! edit::setPoint (roll, { 0, 0, 0, -1 }, nullptr, &level, nullptr) && noteOf (roll, 0).breakpoints.empty();
        checkRow (ok, "Typed in the inspector: a point's time after the start of its note (kept between its neighbours), its pitch from the note, its slope (kept within -1 to 1); "
                      "a pitch typed for a tail makes the note glide, 0 takes the glide away");
    }

    // --- Copy and paste of a duration line ---
    {
        Roll roll = threeNotes();
        noteOf (roll, 0).breakpoints = { { 0.0, 0.0, 0.0, false, 0 }, { 0.3, 200.0, 0.0, false, 0 }, { 0.6, -100.0, 0.4, false, 0 }, { 1.0, 300.0, 0.5, false, 0 } };
        noteOf (roll, 2).flags = maket::flagLocked;
        const auto clip = edit::copyLine (roll, { 0, 0, 0 });
        RollSelection all;
        all.notes = { { 0, 0, 0 }, { 0, 1, 0 }, { 0, 2, 0 } };
        bool ok = clip.filled && clip.points.size() == 4 && ! edit::copyLine (roll, { 0, 9, 0 }).filled && ! edit::pasteLine (roll, all, edit::LineClip());
        ok = ok && edit::pasteLine (roll, all, clip) && lineOf (noteOf (roll, 1)) == lineOf (noteOf (roll, 0)) && near (noteOf (roll, 1).duration, 2000.0)
                && noteOf (roll, 2).breakpoints.empty() && ! edit::pasteLine (roll, all, clip);
        // A straight line pasted takes the glide away.
        const auto straight = edit::copyLine (roll, { 0, 2, 0 });
        ok = ok && straight.filled && straight.points.empty() && edit::pasteLine (roll, all, straight)
                && noteOf (roll, 0).breakpoints.empty() && noteOf (roll, 1).breakpoints.empty();
        checkRow (ok, "Copy Duration Line and Paste Duration Line: the selected notes get the copied points at the same places along their own duration, which stays; "
                      "a straight line pasted takes a glide away; locked notes keep theirs");
    }

    // --- The selection; written and read ---
    {
        Roll roll = threeNotes();
        noteOf (roll, 1).breakpoints = { { 0.0, 0.0, 0.0, false, 0 }, { 0.5, 400.0, -0.35, false, 0 }, { 1.0, 125.0, 0.0, false, 0 } };
        auto chosen = points ({ { 0, 1, 0, 1 }, { 0, 1, 0, 2 }, { 0, 1, 0, 0 }, { 0, 0, 0, 1 }, { 0, 0, 0, -1 }, { 0, 8, 0, -1 } });
        edit::fit (roll, chosen);
        // What stays: the one point between head and tail of the second note, and the tail of the first.
        bool ok = chosen.points.size() == 2 && chosen.hasPoint ({ 0, 1, 0, 1 }) && chosen.hasPoint ({ 0, 0, 0, -1 }) && ! chosen.isEmpty();
        chosen.notes.insert ({ 0, 0, 0 });
        edit::fit (roll, chosen);
        ok = ok && chosen.points.empty() && chosen.notes.size() == 1;       // never notes and points at once
        RollSelection a = points ({ { 0, 1, 0, 1 } }), b = points ({ { 0, 1, 0, -1 } });
        ok = ok && a != b && a == points ({ { 0, 1, 0, 1 } });

        const auto file = work.getChildFile ("glide points 4e2.txt");
        Roll back;
        juce::StringArray remarks;
        ok = ok && maket::writeBachRollFile (file, roll).wasOk() && maket::readBachRollFile (file, back, remarks).wasOk()
                && lineOf (noteOf (back, 1)) == lineOf (noteOf (roll, 1)) && noteOf (back, 0).breakpoints.empty()
                && maket::writeBachRollText (back) == maket::writeBachRollText (roll);
        checkRow (ok, "A selection of points keeps only points that their notes have, and never holds notes and points at once; a line made here is written to a bach roll and read back the same");
    }

    // --- The gestures ---
    {
        const maket::Bindings bindings (work.getChildFile ("keys of 4e2.json"));
        using P = maket::BindingPlace;
        bool ok = bindings.get ("mouse.roll.addPoint").toText() == "alt" && bindings.get ("mouse.roll.deletePoint").toText() == "cmd"
                  && bindings.get ("mouse.roll.slope").toText() == "ctrl";
        ok = ok && ! maket::Bindings::overlap (P::rollLine, P::rollNote) && ! maket::Bindings::overlap (P::rollLine, P::rollEmpty)
                && maket::Bindings::overlap (P::rollLine, P::rollPaper);
        // The same added keys mean something else on a notehead (copy, delete, velocity): no clash, since a click is on a head or on a line.
        ok = ok && bindings.clashes ("mouse.roll.addPoint", bindings.get ("mouse.roll.addPoint")).isEmpty()
                && bindings.clashes ("mouse.roll.deletePoint", bindings.get ("mouse.roll.deletePoint")).isEmpty()
                && bindings.clashes ("mouse.roll.slope", bindings.get ("mouse.roll.slope")).isEmpty()
                && ! bindings.clashes ("mouse.roll.slope", bindings.get ("mouse.roll.addPoint")).isEmpty();
        checkRow (ok, "The three gestures on a duration line (add a point, delete a point, bend a segment) have bach's added keys, can be changed under Keys and mouse, "
                      "and do not clash with the same keys on a notehead (copy, delete, velocity)");
    }

    line();
}
