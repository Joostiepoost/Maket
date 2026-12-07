// CurveTests.cpp — stage 4e.4: the curves of function slots: their points and
// the edits of bach's slot window, the real values per engine, slicing.

#include <JuceHeader.h>

#include "TestReport.h"
#include "../Source/Model/CurveEdit.h"
#include "../Source/Model/SlotEdit.h"
#include "../Source/Model/Bindings.h"
#include "../Source/Model/Settings.h"
#include "../Source/Formats/BachRoll.h"

using namespace testreport;
using maket::Roll;
using maket::playing::VoiceEngine;
namespace slots = maket::slots;
namespace curves = maket::curves;
namespace edit = maket::edit;

namespace
{
    bool near (double a, double b, double tolerance = 1.0e-6)   { return std::abs (a - b) <= tolerance; }

    /** One voice per engine with the project's table: conTimbre, the synth, VSTi/MIDI; one note of 1000 ms each. */
    Roll engineRoll()
    {
        Roll roll;
        maket::HeaderEntry table;
        table.name = "slotinfo";
        roll.header.push_back (table);
        roll.slotInfo = slots::Plan().slotInfo();
        const VoiceEngine engines[] = { VoiceEngine::conTimbre, VoiceEngine::synth, VoiceEngine::midi };
        for (int v = 0; v < 3; ++v)
        {
            maket::Voice voice;
            voice.name = "Voice " + juce::String (v + 1);
            voice.clef = "G";
            voice.engine = slots::engineId (engines[v]);
            maket::Chord chord;
            chord.onset = 500.0;
            maket::Note note;
            note.cents = 6000.0 + 100.0 * v;
            note.duration = 1000.0;
            chord.notes.push_back (note);
            voice.chords.push_back (std::move (chord));
            roll.voices.push_back (std::move (voice));
        }
        return roll;
    }

    std::vector<curves::Point> fourPoints()
    {
        return { { 0.0, 0.2, 0.0 }, { 200.0, 0.8, 0.0 }, { 600.0, 0.5, 0.0 }, { 1000.0, 0.0, 0.0 } };
    }

    juce::String xs (const std::vector<curves::Point>& points)
    {
        juce::StringArray all;
        for (const auto& p : points) all.add (juce::String (juce::roundToInt (p.x)));
        return all.joinIntoString (" ");
    }
}

void testCurves (const juce::File& work, const juce::File& temp)
{
    line ("## 25. Curves: the points of a function slot (stage 4e.4)");
    line();
    line ("| Check | Passed |");
    line ("| --- | --- |");

    const slots::Plan plan;

    // --- Where a curve lies ---
    {
        const Roll roll = engineRoll();
        const auto level = curves::frameOf (roll, 2, 1000.0), sound = curves::frameOf (roll, 1, 1000.0), none = curves::frameOf (roll, 99, 1000.0);
        bool ok = level.isCurve && level.time == curves::Frame::Time::milliseconds && level.alongTheNote()
                  && near (level.xLow, 0.0) && near (level.xHigh, 1000.0) && near (level.yLow, 0.0) && near (level.yHigh, 1.0)
                  && near (level.red, 0.76, 0.001) && near (level.blue, 0.13, 0.001) && level.ySnap.empty()
                  && ! sound.isCurve && ! none.isCurve;
        // A roll with its own table: the range, the heights to snap to and the colour that table gives.
        Roll own;
        juce::StringArray remarks;
        const auto file = temp.getChildFile ("Roll view 2").getChildFile ("roll txt").getChildFile ("Mixed_roll_example_01h.txt");
        ok = ok && maket::readBachRollFile (file, own, remarks).wasOk();
        if (ok)
        {
            const auto gain = curves::frameOf (own, 3, 800.0), modulation = curves::frameOf (own, 2, 800.0);
            ok = gain.isCurve && near (gain.yLow, -20.0) && near (gain.yHigh, 20.0) && gain.ySnap.size() == 1 && near (gain.ySnap[0], 0.0)
                 && near (gain.xHigh, 800.0) && near (modulation.yHigh, 127.0) && near (gain.blue, 0.869231, 1.0e-5);
        }
        // "relative": across from 0 to 1 over the note.
        Roll relative = engineRoll();
        for (auto& info : relative.slotInfo) if (info.number == 5) info.temporalMode = "relative";
        const auto lane = curves::frameOf (relative, 5, 400.0);
        ok = ok && lane.time == curves::Frame::Time::relative && near (lane.xHigh, 1.0) && near (lane.toMs (0.25, 400.0), 100.0) && near (lane.fromMs (300.0, 400.0), 0.75)
                && slots::curveSlots (engineRoll()).size() == 23 && slots::curveSlots (engineRoll()).front() == 2 && slots::curveSlots (engineRoll()).back() == 30;
        checkRow (ok, "A curve's frame comes from the roll's slot table: across in milliseconds from the note's start to its end (or from 0 to 1 in a slot that is \"relative\"), "
                      "the slot's range, the heights it snaps to and its colour; the project's table has 23 curve slots, an imported roll keeps its own ranges (-20 to 20 for the gain)");
    }

    // --- The points in the slot ---
    {
        maket::Note note;
        note.duration = 1000.0;
        curves::setPoints (note, 3, { { 600.0, 0.5, 0.0 }, { 0.0, 0.2, 0.0 }, { 200.0, 0.8, 0.5 } });
        curves::setPoints (note, 2, { { 0.0, 1.0, 0.0 } });
        auto points = curves::pointsOf (note, 3);
        bool ok = note.slots.size() == 2 && note.slots[0].number == 2 && note.slots[1].number == 3
                  && points.size() == 3 && xs (points) == "0 200 600" && near (points[1].slope, 0.5)
                  && near (curves::valueAt (points, -50.0), 0.2) && near (curves::valueAt (points, 400.0), 0.65) && near (curves::valueAt (points, 900.0), 0.5)
                  && curves::valueAt (points, 100.0) < 0.5 - 0.05                    // a positive slope stays low and rises late
                  && near (curves::valueAt ({}, 10.0), 0.0) && curves::pointsOf (note, 7).empty();
        curves::setPoints (note, 3, {});
        ok = ok && note.slots.size() == 1 && note.slot (3) == nullptr;
        checkRow (ok, "A curve is read from the slot and written back as bach keeps it (x, y and slope per point, in the order of x); the height between two points follows "
                      "bach's slope, before the first point and after the last one it holds; no points empties the slot");
    }

    // --- Adding and deleting ---
    {
        const Roll roll = engineRoll();
        const auto frame = curves::frameOf (roll, 2, 1000.0);
        auto points = fourPoints();
        const int added = curves::addPoint (points, 400.0, 0.9, frame);
        const int outside = curves::addPoint (points, 5000.0, -3.0, frame);
        bool ok = added == 2 && outside == 5 && xs (points) == "0 200 400 600 1000 1000" && near (points[5].y, 0.0) && near (points[2].y, 0.9) && near (points[2].slope, 0.0);
        std::vector<int> chosen { 5, 2, 2, 40 };
        ok = ok && curves::removePoints (points, chosen) && chosen.empty() && xs (points) == "0 200 600 1000";
        std::vector<int> nothing;
        ok = ok && ! curves::removePoints (points, nothing);
        checkRow (ok, "A click adds a point where it falls, inside the note and the slot's range (S11); the chosen points are deleted together (S5, S14)");
    }

    // --- Dragging points ---
    {
        const Roll roll = engineRoll();
        const auto frame = curves::frameOf (roll, 2, 1000.0);
        const auto from = fourPoints();

        // One point: it stops at its neighbours and at the edges of the range.
        std::vector<int> chosen { 1 };
        curves::Move move;
        move.grabbed = 1;
        move.dx = 900.0;
        move.dy = 0.5;
        auto points = curves::movePoints (from, chosen, move, frame);
        bool ok = points.size() == 4 && near (points[1].x, 600.0) && near (points[1].y, 1.0) && chosen == std::vector<int> { 1 } && move.grabbed == 1;
        move = {};
        move.grabbed = 1;
        move.dx = -900.0;
        move.dy = -5.0;
        chosen = { 1 };
        points = curves::movePoints (from, chosen, move, frame);
        ok = ok && near (points[1].x, 0.0) && near (points[1].y, 0.0);

        // Two chosen points keep their distance and their shape.
        chosen = { 1, 2 };
        move = {};
        move.grabbed = 2;
        move.dx = 900.0;
        move.dy = 0.9;
        points = curves::movePoints (from, chosen, move, frame);
        ok = ok && near (points[2].x, 1000.0) && near (points[1].x, 600.0) && near (points[1].y, 1.0) && near (points[2].y, 0.7);
        checkRow (ok, "A dragged point moves across and in height and stops at its neighbours and at the edges of the range; several chosen points move as one and keep their shape (S15)");

        // With the passing key: the neighbours it passes are deleted, and the names of the points follow.
        chosen = { 1 };
        move = {};
        move.grabbed = 1;
        move.dx = 500.0;
        move.passing = true;
        points = curves::movePoints (from, chosen, move, frame);
        ok = points.size() == 3 && xs (points) == "0 700 1000" && chosen == std::vector<int> { 1 } && move.grabbed == 1 && near (points[1].y, 0.8);
        chosen = { 2 };
        move = {};
        move.grabbed = 2;
        move.dx = -600.0;
        move.passing = true;
        points = curves::movePoints (from, chosen, move, frame);
        ok = ok && points.size() == 2 && xs (points) == "0 1000" && near (points[0].y, 0.5) && chosen == std::vector<int> { 0 } && move.grabbed == 0;
        checkRow (ok, "With the key for it the dragged point goes on past its neighbours, and those it passes are deleted (S15)");

        // The points after it move along across; their heights stay; at the end of the note they gather.
        chosen = { 1 };
        move = {};
        move.grabbed = 1;
        move.dx = 100.0;
        move.dy = 0.1;
        move.following = true;
        points = curves::movePoints (from, chosen, move, frame);
        ok = xs (points) == "0 300 700 1000" && near (points[1].y, 0.9) && near (points[2].y, 0.5) && near (points[3].y, 0.0);
        move = {};
        move.grabbed = 1;
        move.dx = -150.0;
        move.following = true;
        chosen = { 1 };
        points = curves::movePoints (from, chosen, move, frame);
        ok = ok && xs (points) == "0 50 450 850";
        checkRow (ok, "With the key for it every point after the dragged one moves along across, so that a stretch of the curve gets longer or shorter (S15)");

        // Snapping: to the slot's own heights, else to round values of what the voice shows; nothing moves across.
        chosen = { 1 };
        move = {};
        move.grabbed = 1;
        move.dx = 300.0;
        move.dy = -0.27;                        // 0.8 - 0.27 = 0.53
        move.snap = true;
        move.snapTo = { 0.0, 0.5, 1.0 };
        points = curves::movePoints (from, chosen, move, frame);
        ok = near (points[1].x, 200.0) && near (points[1].y, 0.5);
        const auto gainUnit = slots::unitOf (roll, 0, plan, 3);
        const auto wholeDecibels = slots::snapHeights (curves::frameOf (roll, 3, 1000.0), gainUnit);
        move = {};
        move.grabbed = 1;
        move.dy = -0.21;                        // 0.59 is +3.6 dB: the nearest whole decibel is +4, kept as 0.6
        move.snap = true;
        move.snapTo = wholeDecibels;
        chosen = { 1 };
        points = curves::movePoints (from, chosen, move, frame);
        ok = ok && wholeDecibels.size() == 41 && near (points[1].y, 0.6) && near (curves::nearest (0.3, {}), 0.3)
                && curves::steps (0.0, 1.0, 0.25).size() == 5 && curves::steps (0.0, 1.0, 0.3).size() == 5;
        checkRow (ok, "With the key for it the height snaps to the slot's own values (bach's ysnap) or, when the table names none, to round values of what the voice shows "
                      "(whole decibels for conTimbre's gain); the point does not move across (S15)");
    }

    // --- The dilation rectangle (stage 4e.5) ---
    {
        const Roll roll = engineRoll();
        const auto frame = curves::frameOf (roll, 2, 1000.0);
        const auto from = fourPoints();
        // Stretched away from a line that stays: across by a half from 200 ms, in height by two from 0.5.
        std::vector<int> chosen { 1, 2 };
        curves::Stretch stretch;
        stretch.xFactor = 0.5;  stretch.xFixed = 200.0;
        stretch.yFactor = 2.0;  stretch.yFixed = 0.5;
        auto points = curves::stretchPoints (from, chosen, stretch, frame);
        bool ok = xs (points) == "0 200 400 1000" && near (points[1].y, 1.0) && near (points[2].y, 0.5) && chosen == std::vector<int> { 1, 2 } && near (points[0].y, 0.2);
        // Moved as they are: as far as the whole group can go.
        chosen = { 1, 2 };
        stretch = {};
        stretch.dx = 900.0;
        stretch.dy = -1.0;
        points = curves::stretchPoints (from, chosen, stretch, frame);
        ok = ok && xs (points) == "0 600 1000 1000" && near (points[1].y, 0.3) && near (points[2].y, 0.0) && near (stretch.dx, 400.0) && near (stretch.dy, -0.5)
                && chosen == std::vector<int> { 1, 2 };
        // A stretched point may pass another; its name follows it.
        chosen = { 1 };
        stretch = {};
        stretch.xFactor = 4.0;
        points = curves::stretchPoints (from, chosen, stretch, frame);
        ok = ok && xs (points) == "0 600 800 1000" && chosen == std::vector<int> { 2 } && near (points[2].y, 0.8);
        checkRow (ok, "The dilation rectangle of a curve's points (as the roll's): the selected points are stretched across and in height away from the edge that stays, "
                      "and stay inside the note and the range; a drag inside it moves them as a group");
    }

    // --- Segments ---
    {
        const Roll roll = engineRoll();
        const auto frame = curves::frameOf (roll, 2, 1000.0);
        auto points = fourPoints();
        bool ok = curves::segmentAt (points, 100.0) == 1 && curves::segmentAt (points, 600.0) == 2 && curves::segmentAt (points, 999.0) == 3
                  && curves::segmentAt (points, -1.0) == -1 && curves::segmentAt ({ { 0.0, 0.5, 0.0 } }, 0.0) == -1;
        ok = ok && curves::moveSegment (points, 2, 0.1, frame) && near (points[1].y, 0.9) && near (points[2].y, 0.6) && near (points[0].y, 0.2)
                && curves::moveSegment (points, 2, 5.0, frame) && near (points[1].y, 1.0) && near (points[2].y, 0.7)       // as far as the higher end can go
                && ! curves::moveSegment (points, 2, 5.0, frame) && ! curves::moveSegment (points, 0, 0.1, frame);
        // Bending: the hand's way up bends the line upward, whichever way the segment runs.
        points = fourPoints();
        ok = ok && curves::bendSegment (points, 1, 0.3) && near (points[1].slope, -0.3)         // rising: it rises early
                && curves::bendSegment (points, 2, 0.3) && near (points[2].slope, 0.3)          // falling: it falls late
                && curves::valueAt (points, 100.0) > 0.5 && curves::valueAt (points, 400.0) > 0.65
                && curves::bendSegment (points, 2, 5.0) && near (points[2].slope, 1.0) && ! curves::bendSegment (points, 2, 5.0)
                && ! curves::bendSegment (points, 0, 0.3);
        checkRow (ok, "A dragged segment goes up or down with both its ends, as far as the range lets it (S16); with the key for it the drag bends the segment: up bends it upward (S17)");
    }

    // --- The double click ---
    {
        auto points = fourPoints();
        bool ok = curves::placePoint (points, 1, curves::Place::midway) && near (points[1].x, 300.0) && near (points[1].y, 0.35)
                  && curves::placePoint (points, 2, curves::Place::heightBefore) && near (points[2].y, 0.35) && near (points[2].x, 600.0)
                  && curves::placePoint (points, 2, curves::Place::heightAfter) && near (points[2].y, 0.0)
                  && curves::placePoint (points, 0, curves::Place::midway) && near (points[0].y, 0.35) && near (points[0].x, 0.0)
                  && ! curves::placePoint (points, 0, curves::Place::heightBefore) && ! curves::placePoint (points, 3, curves::Place::heightAfter)
                  && ! curves::placePoint (points, 9, curves::Place::midway);
        checkRow (ok, "A double click puts a point midway between its neighbours, across and in height; with one key at the height of the point before it, with another at that of "
                      "the point after it (S18)");
    }

    // --- The real values ---
    {
        const Roll roll = engineRoll();
        const auto frame = curves::frameOf (roll, 3, 1000.0);
        const auto gain = slots::unitOf (roll, 0, plan, 3), dynamic = slots::unitOf (roll, 0, plan, 2), synth = slots::unitOf (roll, 1, plan, 2),
                   controller = slots::unitOf (roll, 2, plan, 2), lane = slots::unitOf (roll, 2, plan, 7);
        bool ok = near (gain.low, -20.0) && near (gain.high, 20.0) && gain.suffix == "dB" && near (gain.step, 1.0)
                  && near (dynamic.high, 127.0) && dynamic.suffix.isEmpty() && near (synth.high, 1.0) && near (synth.step, 0.05)
                  && near (controller.high, 127.0) && near (lane.high, 127.0)
                  && near (slots::shownValue (frame, gain, 0.5), 0.0) && near (slots::shownValue (frame, gain, 0.35), -6.0) && near (slots::keptValue (frame, gain, 6.0), 0.65)
                  && near (slots::keptValue (frame, gain, 99.0), 1.0) && near (slots::shownValue (frame, controller, 0.5), 63.5)
                  && gain.text (-6.0) == "-6 dB" && gain.text (3.52) == "3.5 dB" && controller.text (64.0) == "64" && synth.text (0.25) == "0.25" && synth.text (1.0) == "1"
                  && gain.text (-0.01) == "0 dB";
        // A roll with its own table shows what that table keeps.
        Roll own;
        juce::StringArray remarks;
        const auto file = temp.getChildFile ("Roll view 2").getChildFile ("roll txt").getChildFile ("Mixed_roll_example_01h.txt");
        ok = ok && maket::readBachRollFile (file, own, remarks).wasOk();
        if (ok)
        {
            const auto ownGain = slots::unitOf (own, 0, plan, 3);
            const auto ownFrame = curves::frameOf (own, 3, 500.0);
            ok = near (ownGain.low, -20.0) && near (ownGain.high, 20.0) && near (slots::shownValue (ownFrame, ownGain, -6.0), -6.0) && near (slots::keptValue (ownFrame, ownGain, 3.0), 3.0)
                 && slots::snapHeights (ownFrame, ownGain).size() == 1;
        }
        checkRow (ok, "Every curve is kept from 0 to 1 and shown in the real values of the voice's engine: -20 to +20 dB for conTimbre's gain (0.5 is 0 dB), 0 to 127 for conTimbre's "
                      "dynamic and for every curve of a VSTi/MIDI voice, 0 to 1 elsewhere; a roll with its own table shows that table's range");
    }

    // --- Slicing ---
    {
        Roll roll = engineRoll();
        auto& note = roll.voices[0].chords[0].notes[0];             // 500 to 1500 ms
        curves::setPoints (note, 2, fourPoints());
        curves::setPoints (note, 3, { { 100.0, 0.5, 0.0 }, { 300.0, 0.7, 0.0 } });         // wholly before the cut
        curves::setPoints (note, 5, { { 700.0, 0.1, 0.0 }, { 900.0, 0.9, 0.0 } });         // wholly after it
        bool changed = false;
        bool ok = slots::setContent (roll, { { 0, 0, 0 } }, 1, "text", "flute.ordinario", changed).wasOk();
        maket::RollSelection selection;
        ok = ok && edit::slice (roll, selection, { 0, 0, 0 }, 900.0) && roll.voices[0].chords.size() == 2;
        if (ok)
        {
            const auto& first = roll.voices[0].chords[0].notes[0];
            const auto& second = roll.voices[0].chords[1].notes[0];
            const auto a2 = curves::pointsOf (first, 2), b2 = curves::pointsOf (second, 2), a3 = curves::pointsOf (first, 3), b3 = curves::pointsOf (second, 3),
                       a5 = curves::pointsOf (first, 5), b5 = curves::pointsOf (second, 5);
            ok = near (first.duration, 400.0) && near (second.duration, 600.0)
                 && xs (a2) == "0 200 400" && near (a2[2].y, 0.65) && xs (b2) == "0 200 600" && near (b2[0].y, 0.65) && near (b2[1].y, 0.5) && near (b2[2].y, 0.0)
                 && xs (a3) == "100 300" && b3.size() == 1 && near (b3[0].x, 0.0) && near (b3[0].y, 0.7)
                 && a5.size() == 1 && near (a5[0].y, 0.1) && xs (b5) == "300 500" && near (b5[1].y, 0.9)
                 && slots::contentText (first, 1, "text") == "flute.ordinario" && slots::contentText (second, 1, "text") == "flute.ordinario";
            // Written and read again: the same curves.
            const auto file = work.getChildFile ("sliced curves.txt");
            Roll again;
            juce::StringArray remarks;
            ok = ok && maket::writeBachRollFile (file, roll).wasOk() && maket::readBachRollFile (file, again, remarks).wasOk()
                    && xs (curves::pointsOf (again.voices[0].chords[1].notes[0], 2)) == "0 200 600";
        }
        // A "relative" curve is cut the same way, and each half runs from 0 to 1 again.
        Roll relative = engineRoll();
        for (auto& info : relative.slotInfo) if (info.number == 5) info.temporalMode = "relative";
        curves::setPoints (relative.voices[0].chords[0].notes[0], 5, { { 0.0, 0.0, 0.0 }, { 1.0, 1.0, 0.0 } });
        ok = ok && edit::slice (relative, selection, { 0, 0, 0 }, 750.0);
        if (ok)
        {
            const auto a = curves::pointsOf (relative.voices[0].chords[0].notes[0], 5), b = curves::pointsOf (relative.voices[0].chords[1].notes[0], 5);
            ok = a.size() == 2 && near (a[1].x, 1.0) && near (a[1].y, 0.25) && b.size() == 2 && near (b[0].x, 0.0) && near (b[0].y, 0.25) && near (b[1].x, 1.0) && near (b[1].y, 1.0);
        }
        checkRow (ok, "\"Slice Note\" cuts the curves with the note: each half gets a point at the cut, at the height the curve has there; a half the curve does not reach holds "
                      "that height; a text is in both halves; the file written from it reads back the same");
    }

    // --- The gestures and the settings ---
    {
        using P = maket::BindingPlace;
        maket::Bindings bindings (work.getChildFile ("keys of 4e4.json"));
        bool ok = bindings.get ("mouse.curve.select").toText() == "shift" && bindings.get ("mouse.curve.delete").toText() == "cmd"
                  && bindings.get ("mouse.curve.axis").toText() == "shift" && bindings.get ("mouse.curve.snap").toText() == "alt+shift"
                  && bindings.get ("mouse.curve.following").toText() == "ctrl+shift" && bindings.get ("mouse.curve.passing").toText() == "alt"
                  && bindings.get ("mouse.curve.slope").toText() == "ctrl" && bindings.get ("mouse.curve.before").toText() == "shift"
                  && bindings.get ("mouse.curve.after").toText() == "alt" && bindings.get ("mouse.curve.dilation").toText() == "cmd" && bindings.allClashes().isEmpty();
        ok = ok && bindings.set ("mouse.curve.passing", maket::KeyChord::fromText ("shift")).failed()          // taken by "only across, or only up and down"
                && bindings.set ("mouse.curve.slope", maket::KeyChord::fromText ("shift")).failed()             // a segment is part of what is not a point
                && bindings.set ("mouse.curve.slope", maket::KeyChord::fromText ("alt")).wasOk()
                && bindings.set ("mouse.curve.after", maket::KeyChord::fromText ("cmd")).wasOk()
                && maket::Bindings::overlap (P::curveBack, P::curveSegment) && ! maket::Bindings::overlap (P::curvePoint, P::curveBack)
                && ! maket::Bindings::overlap (P::curvePoint, P::curveDouble) && ! maket::Bindings::overlap (P::curvePoint, P::rollNote)
                && ! maket::Bindings::overlap (P::curveRelease, P::curvePoint) && ! maket::Bindings::overlap (P::curveRelease, P::rollRelease);
        checkRow (ok, "The mouse gestures of a curve stand under Keys and mouse with bach's keys as defaults (nine of bach's, and the dilation rectangle); two gestures on the same thing cannot get the same keys");
    }
    {
        maket::Settings settings (work.getChildFile ("settings of 4e4.json"));
        bool ok = settings.isOn ("showCurves") && settings.get ("curveSlots") == "2 3" && settings.getInt ("curveStrength") == 55
                  && settings.set ("curveSlots", "7, 3 2 3").wasOk() && settings.get ("curveSlots") == "2 3 7"
                  && settings.set ("curveSlots", "").wasOk() && settings.get ("curveSlots").isEmpty()
                  && settings.set ("curveSlots", "31").failed() && settings.set ("curveSlots", "two").failed()
                  && settings.set ("curveStrength", "80").wasOk() && settings.set ("curveStrength", "0").failed();
        checkRow (ok, "Three settings for the curves behind the notes: shown or not (on), the slots whose curves are drawn (2 and 3) and how strongly (55 %)");
    }

    line();
}
