// StretchTests.cpp — stage 13c: stretch for a block of notes, as in Projet. A block's scale and kind, what an edge
// and a typed length do by kind, a cut inside a stretched block, the surface's file, and what a stretched block
// plays: onsets, lengths, curves, glides and markers, against the Edition tab's own "Stretch in Time".

#include <JuceHeader.h>
#include <set>

#include "TestReport.h"
#include "../Source/Engine/Playing.h"
#include "../Source/Engine/SurfaceNotes.h"
#include "../Source/Model/CurveEdit.h"
#include "../Source/Model/Edition.h"
#include "../Source/Model/Project.h"
#include "../Source/Model/SlotPlan.h"
#include "../Source/Model/Surface.h"

using namespace testreport;
using maket::Surface;

namespace
{
    bool near (double a, double b, double within = 1.0e-9)      { return std::abs (a - b) < within; }

    /** One voice on the synth: `notes` notes of `lasting` ms, one every `every` ms. The table has slot 2 as a curve
        with times in ms and slot 7 as a curve along the note (0 to 1). The second note glides, the third has a curve
        in each of the two slots, and there are two markers. */
    maket::Roll phrase (int notes, double every, double lasting)
    {
        maket::Roll roll;
        maket::SlotInfo level;
        level.number = 2; level.name = "level"; level.type = "function"; level.temporalMode = "milliseconds";
        maket::SlotInfo along;
        along.number = 7; along.name = "along"; along.type = "function"; along.temporalMode = "relative";
        roll.slotInfo = { level, along };
        roll.voices.emplace_back();
        roll.voices[0].name = "line";
        for (int i = 0; i < notes; ++i)
        {
            maket::Chord chord;
            chord.onset = i * every;
            maket::Note note;
            note.cents = 6000.0 + 200.0 * i;
            note.duration = lasting;
            note.velocity = 90;
            if (i == 1)
            {
                maket::Breakpoint head, middle, tail;
                middle.position = 0.25; middle.cents = 150.0; middle.slope = 0.4;
                tail.position = 1.0; tail.cents = -50.0;
                note.breakpoints = { head, middle, tail };
            }
            if (i == 2)
            {
                maket::curves::setPoints (note, 2, { { 0.0, 0.2, 0.0 }, { lasting * 0.25, 1.0, 0.5 }, { lasting, 0.4, 0.0 } });
                maket::curves::setPoints (note, 7, { { 0.0, 0.0, 0.0 }, { 0.5, 1.0, 0.0 }, { 1.0, 0.0, 0.0 } });
            }
            chord.notes.push_back (note);
            roll.voices[0].chords.push_back (chord);
        }
        maket::Marker first, second;
        first.position = every * 0.5;
        second.position = every * 2.5;
        roll.markers = { first, second };
        return roll;
    }

    /** What the note blocks of the surface play: the roll that is written out for the transport. */
    maket::SurfaceRoll written (const Surface& surface, const std::shared_ptr<const maket::Roll>& roll)
    {
        std::vector<maket::NoteBlock> blocks;
        for (const auto& p : surface.placements)
        {
            maket::NoteBlock b;
            b.roll = roll;
            b.start = p.start; b.offset = p.offset; b.length = p.length; b.scale = p.scale;
            b.engines = { maket::playing::VoiceEngine::synth };
            blocks.push_back (b);
        }
        return maket::rollOfNoteBlocks (blocks, {});
    }

    /** Its notes as a line of text: onset, length and pitch of each, to a thousandth. */
    juce::String lineOf (const maket::SurfaceRoll& made)
    {
        juce::StringArray parts;
        for (const auto& voice : made.roll.voices)
            for (const auto& chord : voice.chords)
                for (const auto& note : chord.notes)
                    parts.add (juce::String (chord.onset, 3) + " " + juce::String (note.duration, 3) + " " + juce::String (note.cents, 1));
        return parts.joinIntoString (" | ");
    }

    bool samePoints (const std::vector<maket::curves::Point>& a, const std::vector<maket::curves::Point>& b, double within = 1.0e-6)
    {
        if (a.size() != b.size()) return false;
        for (size_t i = 0; i < a.size(); ++i)
            if (! near (a[i].x, b[i].x, within) || ! near (a[i].y, b[i].y, within) || ! near (a[i].slope, b[i].slope, within)) return false;
        return true;
    }

    bool sameGlide (const std::vector<maket::Breakpoint>& a, const std::vector<maket::Breakpoint>& b)
    {
        if (a.size() != b.size()) return false;
        for (size_t i = 0; i < a.size(); ++i)
            if (! near (a[i].position, b[i].position) || ! near (a[i].cents, b[i].cents) || ! near (a[i].slope, b[i].slope)) return false;
        return true;
    }
}

void testStretch (const juce::File& work, const juce::File& temp)
{
    juce::ignoreUnused (work);
    line ("## 64. Stretch for a block of notes (stage 13c)");
    line();
    line ("A block of notes has a scale (how slowly it plays its snippet) and one of the two kinds of Projet: a stretch block, whose edges stretch its notes, "
          "or a window block, whose edges show more or less of the snippet. These rows are about what the two kinds do to a block, and about what a stretched "
          "block plays; the mouse is tried by hand. A sound is never stretched.");
    line();
    line ("| Check | Passed |");
    line ("|---|---|");

    // --- The scale and the kind ---
    {
        Surface s;
        const auto track = s.addTrack().id;
        auto& made = s.addPlacement ("a", track, 1000.0, 4000.0);
        made.offset = 500.0; made.length = 2000.0;
        const auto a = made.id;
        bool ok = near (s.find (a)->scale, 1.0) && ! s.find (a)->stretch && near (s.find (a)->inner(), 2000.0);
        // A typed scale: the block keeps its start and its part of the roll.
        ok = ok && s.setScale (a, 1.5).isEmpty() && near (s.find (a)->start, 1000.0) && near (s.find (a)->offset, 500.0) && near (s.find (a)->length, 3000.0)
             && near (s.find (a)->inner(), 2000.0) && ! s.find (a)->stretch;
        // Out of reach, or too short: refused, and nothing changes.
        ok = ok && s.setScale (a, 0.001).contains ("can be stretched from") && s.setScale (a, 250.0).isNotEmpty() && s.setScale (a, 0.0).isNotEmpty()
             && s.setScale ("nobody", 2.0).isNotEmpty() && near (s.find (a)->scale, 1.5) && near (s.find (a)->length, 3000.0);
        {
            Surface tiny;
            const auto t = tiny.addTrack().id;
            const auto id = tiny.addPlacement ("a", t, 0.0, 100.0).id;
            ok = ok && tiny.setScale (id, 0.05).contains ("at least 10 ms") && near (tiny.find (id)->length, 100.0);
        }
        // A window block's typed length: more or less of the roll at its scale, within what the roll has.
        const double most = (4000.0 - 500.0) * 1.5;
        ok = ok && s.setLength (a, 1500.0, most).isEmpty() && near (s.find (a)->length, 1500.0) && near (s.find (a)->scale, 1.5) && near (s.find (a)->inner(), 1000.0)
             && s.setLength (a, most + 1.0, most) == "too long" && near (s.find (a)->length, 1500.0);
        // The kind alone changes nothing else.
        const auto before = *s.find (a);
        ok = ok && s.setStretch (a, true) && ! s.setStretch (a, true) && s.find (a)->stretch && near (s.find (a)->start, before.start) && near (s.find (a)->offset, before.offset)
             && near (s.find (a)->length, before.length) && near (s.find (a)->scale, before.scale);
        // A stretch block's typed length: the same part of the roll in another length (the roll's own length is no limit).
        ok = ok && s.setLength (a, 4000.0, most).isEmpty() && near (s.find (a)->length, 4000.0) && near (s.find (a)->scale, 4.0) && near (s.find (a)->inner(), 1000.0)
             && near (s.find (a)->offset, 500.0) && s.setLength (a, 20000.0, most).isEmpty() && near (s.find (a)->scale, 20.0)
             && s.setLength (a, 200000.0, most).contains ("can be stretched from") && near (s.find (a)->scale, 20.0) && s.setLength (a, 5.0, most).contains ("at least");
        checkRow (ok, "A block of notes has a scale and a kind. A new block plays at its snippet's own tempo and is a window. A typed scale of 1.5 makes a block of 2000 ms 3000 ms long: "
                      "its start and its part of the roll stay. A window block's typed length shows more or less of the roll at that scale, and no more than the roll has; "
                      "a stretch block's typed length keeps its part of the roll and changes the scale (4000 ms for a part of 1000 ms: x4). Switching the kind changes nothing else. "
                      "A scale below x0.01 or above x100, or one that would leave less than 10 ms, is refused");
    }

    // --- A scale as typed ---
    {
        const auto t = [] (const char* text) { return Surface::typedScale (juce::String::fromUTF8 (text)); };
        bool ok = near (t ("1.5"), 1.5) && near (t ("1,5"), 1.5) && near (t ("x1.5"), 1.5) && near (t ("X 1.5"), 1.5) && near (t ("\xc3\x97" "1.5"), 1.5) && near (t ("150 %"), 1.5)
                  && near (t ("150%"), 1.5) && near (t ("3/2"), 1.5) && near (t (" 2 / 3 "), 2.0 / 3.0) && near (t ("2"), 2.0) && near (t (".5"), 0.5) && near (t ("*0.25"), 0.25);
        ok = ok && t ("") < 0.0 && t ("fast") < 0.0 && t ("0") < 0.0 && t ("-2") < 0.0 && t ("1/0") < 0.0 && t ("1.2.3") < 0.0 && t ("%") < 0.0 && t ("3/") < 0.0;
        ok = ok && Surface::scaleText (1.5) == juce::String::fromUTF8 ("\xc3\x97" "1.50") && Surface::scaleText (1.0) == juce::String::fromUTF8 ("\xc3\x97" "1.00")
             && Surface::scaleText (0.025) == juce::String::fromUTF8 ("\xc3\x97" "0.025");
        checkRow (ok, "A scale can be typed as 1.5, as 1,5, with x or the multiplication sign before it (x1.5), as 150 % or as 3/2, and is shown as x1.50. "
                      "A word, 0, a negative number or 1/0 is not a scale");
    }

    // --- The edges ---
    {
        maket::Placement from;
        from.start = 1000.0; from.offset = 200.0; from.length = 2000.0; from.stretch = true;
        auto p = from;
        Surface::dragEnd (p, from, 1000.0, 4000.0);
        bool ok = near (p.start, 1000.0) && near (p.offset, 200.0) && near (p.length, 3000.0) && near (p.scale, 1.5) && near (p.inner(), 2000.0);
        Surface::dragEnd (p, from, -1500.0, 4000.0);
        ok = ok && near (p.length, 500.0) && near (p.scale, 0.25) && near (p.inner(), 2000.0);
        Surface::dragEnd (p, from, -5000.0, 4000.0);                    // no shorter than a hundredth of its part
        ok = ok && near (p.length, 20.0) && near (p.scale, 0.01);
        Surface::dragEnd (p, from, 50000.0, 4000.0);                    // (the roll's own length is no limit)
        ok = ok && near (p.length, 52000.0) && near (p.scale, 26.0);
        // The start of a stretch block: the end stays.
        Surface::dragStart (p, from, -500.0, 4000.0);
        ok = ok && near (p.start, 500.0) && near (p.end(), 3000.0) && near (p.offset, 200.0) && near (p.scale, 1.25) && near (p.inner(), 2000.0);
        Surface::dragStart (p, from, 1000.0, 4000.0);
        ok = ok && near (p.start, 2000.0) && near (p.end(), 3000.0) && near (p.scale, 0.5);
        Surface::dragStart (p, from, -9000.0, 4000.0);                  // not before the start of the surface
        ok = ok && near (p.start, 0.0) && near (p.end(), 3000.0) && near (p.scale, 1.5) && near (p.offset, 200.0);

        // A window block at a scale of 2: 1000 ms of the roll, from 1000 ms in it, shown over 2000 ms.
        maket::Placement w;
        w.start = 3000.0; w.offset = 1000.0; w.length = 2000.0; w.scale = 2.0;
        auto q = w;
        Surface::dragEnd (q, w, 1000.0, 4000.0);
        bool window = near (q.length, 3000.0) && near (q.scale, 2.0) && near (q.inner(), 1500.0) && near (q.offset, 1000.0) && near (q.start, 3000.0);
        Surface::dragEnd (q, w, 100000.0, 4000.0);                      // no further than the roll goes: 3000 ms of it, at 2
        window = window && near (q.length, 6000.0) && near (q.offset + q.inner(), 4000.0);
        Surface::dragStart (q, w, 500.0, 4000.0);                       // 500 ms later on the surface is 250 ms later in the roll
        window = window && near (q.start, 3500.0) && near (q.offset, 1250.0) && near (q.length, 1500.0) && near (q.end(), 5000.0) && near (q.scale, 2.0);
        Surface::dragStart (q, w, -9000.0, 4000.0);                     // no further back than the roll begins
        window = window && near (q.start, 1000.0) && near (q.offset, 0.0) && near (q.length, 4000.0) && near (q.end(), 5000.0);
        // A block of sound (scale 1, a window) does what it did.
        maket::Placement sound;
        sound.start = 1000.0; sound.offset = 300.0; sound.length = 1000.0;
        auto r = sound;
        Surface::dragStart (r, sound, -800.0, 2000.0);
        window = window && near (r.start, 700.0) && near (r.offset, 0.0) && near (r.length, 1300.0);
        Surface::dragEnd (r, sound, 5000.0, 2000.0);
        window = window && near (r.length, 1700.0) && near (r.scale, 1.0);
        checkRow (ok && window, "A dragged edge does what the block's kind says. Stretch: the end dragged 1000 ms further makes a block of 2000 ms x1.50, with the same part of its roll; "
                                "the start dragged leaves the end where it is; the roll's own length is no limit, the start of the surface and x0.01 are. Window, here at x2: "
                                "the end shows more of the roll at that scale and stops where the roll ends; the start dragged 500 ms later begins 250 ms later in the roll, "
                                "and the notes stay where they sound. A block of sound does what it did");
    }

    // --- What a stretched block plays ---
    const auto roll = std::make_shared<maket::Roll> (phrase (4, 500.0, 400.0));        // notes at 0, 500, 1000, 1500 ms; markers at 250 and 1250 ms
    {
        Surface s;
        const auto track = s.addTrack().id;
        const auto a = s.addPlacement ("a", track, 2000.0, 2000.0).id;
        const auto plain = written (s, roll);
        bool ok = lineOf (plain) == "2000.000 400.000 6000.0 | 2500.000 400.000 6200.0 | 3000.000 400.000 6400.0 | 3500.000 400.000 6600.0"
                  && plain.roll.markers.size() == 2 && near (plain.roll.markers[0].position, 2250.0) && near (plain.roll.markers[1].position, 3250.0);
        ok = ok && s.setScale (a, 1.5).isEmpty();
        const auto slow = written (s, roll);
        ok = ok && lineOf (slow) == "2000.000 600.000 6000.0 | 2750.000 600.000 6200.0 | 3500.000 600.000 6400.0 | 4250.000 600.000 6600.0"
             && slow.roll.markers.size() == 2 && near (slow.roll.markers[0].position, 2375.0) && near (slow.roll.markers[1].position, 3875.0) && slow.synthNotes == 4;
        bool held = false;
        if (ok)
        {
            const auto& chords = slow.roll.voices[0].chords;
            const auto& original = roll->voices[0].chords;
            // The glide keeps its shape along its note; the curve in ms reaches its new end; the curve along the note is as it was.
            held = sameGlide (chords[1].notes[0].breakpoints, original[1].notes[0].breakpoints)
                   && samePoints (maket::curves::pointsOf (chords[2].notes[0], 2), { { 0.0, 0.2, 0.0 }, { 150.0, 1.0, 0.5 }, { 600.0, 0.4, 0.0 } })
                   && samePoints (maket::curves::pointsOf (chords[2].notes[0], 7), maket::curves::pointsOf (original[2].notes[0], 7));
            // Against the Edition tab's own "Stretch in Time" to 150 %, which is another piece of code.
            auto edited = *roll;
            std::set<maket::NoteRef> all;
            for (int c = 0; c < 4; ++c) all.insert ({ 0, c, 0 });
            const auto* command = maket::edition::find ("notes.stretch");
            held = held && command != nullptr && maket::edition::applyToNotes (edited, all, *command, { { "percent", 150.0 } }).changed == 4;
            for (size_t c = 0; held && c < 4; ++c)
            {
                const auto& mine = chords[c];
                const auto& theirs = edited.voices[0].chords[c];
                held = near (mine.onset - 2000.0, theirs.onset, 1.0e-6) && near (mine.notes[0].duration, theirs.notes[0].duration, 1.0e-6)
                       && sameGlide (mine.notes[0].breakpoints, theirs.notes[0].breakpoints)
                       && samePoints (maket::curves::pointsOf (mine.notes[0], 2), maket::curves::pointsOf (theirs.notes[0], 2))
                       && samePoints (maket::curves::pointsOf (mine.notes[0], 7), maket::curves::pointsOf (theirs.notes[0], 7));
            }
        }
        checkRow (ok && held, "A block stretched to x1.50 plays its notes half as long again from where it begins: starts at 0, 500, 1000 and 1500 ms of the roll come at "
                              "0, 750, 1500 and 2250 ms of the block, each note lasts 600 ms instead of 400, and the markers at 250 and 1250 ms come at 375 and 1875 ms. "
                              "A glide keeps its shape along its note, a curve whose times are in ms reaches its new end (a point at 100 ms comes at 150 ms), and a curve that lies "
                              "along its note as a share of it is as it was. Note for note it is what \"Stretch in Time\" to 150 % in the Edition tab makes of the same roll");

        // Faster, and the kind makes no difference to what plays.
        ok = s.setScale (a, 0.5).isEmpty();
        const auto fast = written (s, roll);
        ok = ok && lineOf (fast) == "2000.000 200.000 6000.0 | 2250.000 200.000 6200.0 | 2500.000 200.000 6400.0 | 2750.000 200.000 6600.0" && near (s.find (a)->length, 1000.0);
        s.setStretch (a, true);
        ok = ok && lineOf (written (s, roll)) == lineOf (fast);
        s.setStretch (a, false);
        s.setScale (a, 1.0);
        ok = ok && lineOf (written (s, roll)) == lineOf (plain) && near (s.find (a)->length, 2000.0);
        checkRow (ok, "At x0.50 the block is half as long and its notes come twice as fast. Switching between stretch and window changes nothing that plays, "
                      "and back at x1 the block plays what it played before, to the thousandth of a ms");
    }

    // --- A part of the roll, stretched ---
    {
        Surface s;
        const auto track = s.addTrack().id;
        auto& made = s.addPlacement ("a", track, 1000.0, 2000.0);
        made.offset = 750.0; made.length = 1000.0;         // the roll from 750 to 1750 ms: it begins inside the second note and ends inside the fourth
        const auto a = made.id;
        bool ok = s.setScale (a, 2.0).isEmpty() && near (s.find (a)->length, 2000.0);
        const auto part = written (s, roll);
        // The second note (500 to 900 ms) plays its remainder of 150 ms, twice as long; the fourth is cut where the part ends.
        ok = ok && lineOf (part).endsWith ("| 1500.000 800.000 6400.0 | 2500.000 500.000 6600.0") && part.roll.voices[0].chords.size() == 3
             && near (part.roll.voices[0].chords[0].onset, 1000.0) && near (part.roll.voices[0].chords[0].notes[0].duration, 300.0)
             && part.roll.markers.size() == 1 && near (part.roll.markers[0].position, 2000.0);
        checkRow (ok, "A block that uses a part of its roll stretches that part: the roll from 750 to 1750 ms at x2 fills 2000 ms. The note sounding where the part begins plays its "
                      "remainder, twice as long; the note at 1000 ms comes 500 ms into the block and lasts 800 ms; the note sounding where the part ends is cut there; "
                      "the marker at 1250 ms comes 1000 ms into the block");

        // Cut inside the stretched block, where no note sounds: at 1450 ms of the roll.
        Surface c;
        const auto t = c.addTrack().id;
        auto& whole = c.addPlacement ("a", t, 1000.0, 2000.0);
        whole.offset = 200.0; whole.length = 1700.0;
        const auto first = whole.id;
        c.setScale (first, 1.5);
        c.setStretch (first, true);
        const auto uncut = lineOf (written (c, roll));
        const double at = 1000.0 + (1450.0 - 200.0) * 1.5;
        const auto second = c.cutAt (first, at);
        const auto* one = c.find (first);
        const auto* two = c.find (second);
        ok = one != nullptr && two != nullptr && near (one->length, at - 1000.0) && near (one->offset, 200.0) && near (two->start, at) && near (two->offset, 1450.0, 1.0e-6)
             && near (two->end(), 1000.0 + 1700.0 * 1.5) && near (one->scale, 1.5) && near (two->scale, 1.5) && one->stretch && two->stretch
             && near (one->inner() + two->inner(), 1700.0, 1.0e-6) && lineOf (written (c, roll)) == uncut;
        // "Use the whole snippet again" is the surface page's; a duplicate keeps scale and kind.
        const auto copies = c.duplicateAfter ({ second });
        ok = ok && copies.size() == 1 && near (c.find (copies[0])->scale, 1.5) && c.find (copies[0])->stretch && near (c.find (copies[0])->offset, 1450.0, 1.0e-6);
        checkRow (ok, "A stretched block cut in two: the second part carries on in the roll where the first one stops (a cut 1875 ms into a block at x1.50 is 1250 ms further in the roll), "
                      "both keep the scale and the kind, and together they play what the block played. A duplicate keeps scale and kind too");
    }

    // --- The file ---
    {
        Surface s;
        const auto track = s.addTrack().id;
        const auto plain = s.addPlacement ("a", track, 0.0, 2000.0).id;
        const auto slow = s.addPlacement ("a", track, 3000.0, 2000.0).id;
        s.setScale (slow, 1.5);
        s.setStretch (slow, true);
        const auto windowed = s.addPlacement ("a", track, 7000.0, 2000.0).id;
        s.setScale (windowed, 0.75);
        const auto text = s.toJson();
        Surface back;
        bool ok = Surface::fromJson (text, back).wasOk() && back.placements.size() == 3 && back.find (slow) != nullptr && near (back.find (slow)->scale, 1.5) && back.find (slow)->stretch
                  && near (back.find (slow)->length, 3000.0) && near (back.find (windowed)->scale, 0.75) && ! back.find (windowed)->stretch
                  && near (back.find (plain)->scale, 1.0) && ! back.find (plain)->stretch && back.toJson() == text;
        // A surface of before this stage: no scale, no kind. And a plain block is written as it was before.
        Surface before;
        const auto bt = before.addTrack().id;
        before.addPlacement ("a", bt, 0.0, 2000.0);
        const auto old = before.toJson();
        Surface read;
        ok = ok && ! old.contains ("\"scale\"") && ! old.contains ("\"stretch\"") && Surface::fromJson (old, read).wasOk() && read.placements.size() == 1
             && near (read.placements[0].scale, 1.0) && ! read.placements[0].stretch;
        // A scale out of reach in a file is brought within it.
        Surface wild;
        ok = ok && Surface::fromJson (text.replace ("1.5", "5000"), wild).wasOk() && near (wild.find (slow)->scale, Surface::largestScale);
        checkRow (ok, "The surface's file keeps a block's scale and kind, and a surface opened again has them. A block at its snippet's own tempo is written as before this stage, "
                      "and a surface of before this stage opens with every block at x1, a window");
    }

    // --- A project to try the stage on ---
    {
        const auto folder = temp.getChildFile ("written by Maket").getChildFile ("Stretch of 13c by Maket");
        folder.deleteRecursively();
        maket::Project project;
        juce::StringArray said;
        bool ok = maket::Project::create (folder, 48000.0, 442.0, project).wasOk();
        // Eight notes, one every 500 ms; the fourth glides up a tone, the last one is long and swells.
        maket::Roll figure;
        figure.voices.emplace_back();
        figure.voices[0].name = "line";
        const double pitches[] = { 6000.0, 6200.0, 6400.0, 6500.0, 6700.0, 6500.0, 6400.0, 6000.0 };
        for (int i = 0; i < 8; ++i)
        {
            maket::Chord chord;
            chord.onset = i * 500.0;
            maket::Note note;
            note.cents = pitches[i];
            note.duration = i == 7 ? 1500.0 : 400.0;
            note.velocity = 90;
            if (i == 3)
            {
                maket::Breakpoint head, tail;
                tail.position = 1.0; tail.cents = 200.0;
                note.breakpoints = { head, tail };
            }
            chord.notes.push_back (note);
            figure.voices[0].chords.push_back (chord);
        }
        maket::Marker middle;
        middle.position = 2000.0;
        middle.names = maket::Llll::makeList();
        middle.names.items.push_back (maket::Llll::makeSymbol ("middle"));
        figure.markers = { middle };
        // The project's own slot table, and in it the swell on the last note: the level (slot 2), a curve whose times are in ms.
        maket::slots::apply (figure, maket::slots::Plan());
        bool swell = false;
        {
            const auto frame = maket::curves::frameOf (figure, 2, 1500.0);
            if (frame.isCurve && frame.time == maket::curves::Frame::Time::milliseconds)
            {
                auto& last = figure.voices[0].chords[7].notes[0];
                maket::curves::setPoints (last, 2, { { 0.0, frame.yLow + 0.25 * (frame.yHigh - frame.yLow), 0.0 }, { 1000.0, frame.yHigh, 0.0 },
                                                     { 1500.0, frame.yLow + 0.1 * (frame.yHigh - frame.yLow), 0.0 } });
                swell = true;
            }
        }
        juce::String id;
        ok = ok && swell && project.addRoll ("figure", figure, id).wasOk();
        // What the stretch block will play of it: the swell reaches its top 1500 ms into the last note instead of 1000.
        if (ok)
        {
            maket::Roll kept;
            ok = project.loadRoll (id, kept, said).wasOk() && kept.voices.size() == 1 && kept.voices[0].chords.size() == 8;
            if (ok)
            {
                maket::NoteBlock block;
                block.roll = std::make_shared<maket::Roll> (kept);
                block.length = 7500.0; block.scale = 1.5;
                block.engines = { maket::playing::VoiceEngine::synth };
                const auto made = maket::rollOfNoteBlocks ({ block }, {});
                const auto points = made.roll.voices[0].chords.size() == 8 ? maket::curves::pointsOf (made.roll.voices[0].chords[7].notes[0], 2) : std::vector<maket::curves::Point>();
                ok = points.size() == 3 && near (points[1].x, 1500.0, 1.0e-6) && near (points[2].x, 2250.0, 1.0e-6) && near (made.roll.voices[0].chords[7].notes[0].duration, 2250.0, 1.0e-6);
            }
        }
        Surface surface;
        const auto upper = surface.addTrack().id, middleTrack = surface.addTrack().id, lower = surface.addTrack().id;
        surface.tracks[0].name = "As written"; surface.tracks[1].name = "Stretched"; surface.tracks[2].name = "A part";
        surface.strip.surfaceLength = 30000.0;
        const double whole = project.find (id) != nullptr ? project.find (id)->length : 0.0;
        ok = ok && whole > 0.0;
        surface.addPlacement (id, upper, 0.0, whole);
        const auto slow = surface.addPlacement (id, middleTrack, 6000.0, whole).id;
        surface.setStretch (slow, true);
        surface.setScale (slow, 1.5);
        const auto fast = surface.addPlacement (id, middleTrack, 14000.0, whole).id;
        surface.setScale (fast, 0.5);
        auto& part = surface.addPlacement (id, lower, 20000.0, whole);
        part.offset = 1000.0; part.length = 1500.0;
        const auto partId = part.id;
        surface.setScale (partId, 2.0);
        ok = ok && project.saveSurface (surface).wasOk();
        maket::Project again;
        Surface back;
        ok = ok && maket::Project::open (folder, again, said).wasOk() && again.loadSurface (back).wasOk() && back.placements.size() == 4
             && back.find (slow) != nullptr && back.find (slow)->stretch && near (back.find (slow)->scale, 1.5) && near (back.find (slow)->length, whole * 1.5)
             && near (back.find (fast)->scale, 0.5) && ! back.find (fast)->stretch && near (back.find (partId)->scale, 2.0) && near (back.find (partId)->length, 3000.0);
        checkRow (ok, "A project to try this stage on is written to `Temp/written by Maket/Stretch of 13c by Maket`: a snippet of eight notes (the fourth glides up a tone, the last one "
                      "swells and falls back, in the project's own slot table; a marker in the middle), and a surface with it four times: as written, as a stretch block at x1.50, "
                      "as a window block at x0.50, and a part of it (from 1000 to 2500 ms) at x2. Opened again every block has its scale and kind; "
                      "at x1.50 the swell of the last note reaches its top 1500 ms into the note instead of 1000");
    }
    line();
}
