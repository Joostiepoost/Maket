// SlotClipTests.cpp — stage 4e.5: copying and pasting what notes hold in their
// slots: one slot, some points of a curve, all slots of a note.

#include <JuceHeader.h>

#include "TestReport.h"
#include "../Source/Model/SlotClip.h"
#include "../Source/Model/SlotEdit.h"
#include "../Source/Model/SlotPlan.h"
#include "../Source/Model/Bindings.h"

using namespace testreport;
using maket::Roll;
using maket::NoteRef;
using maket::playing::VoiceEngine;
namespace slots = maket::slots;
namespace curves = maket::curves;

namespace
{
    bool close (double a, double b, double tolerance = 1.0e-6)  { return std::abs (a - b) <= tolerance; }

    /** The project's table; voice 1 conTimbre with two notes (1000 and 500 ms), voice 2 conTimbre with one note,
        voice 3 on the synth with one note. */
    Roll clipRoll()
    {
        Roll roll;
        maket::HeaderEntry table;
        table.name = "slotinfo";
        roll.header.push_back (table);
        roll.slotInfo = slots::Plan().slotInfo();
        const VoiceEngine engines[] = { VoiceEngine::conTimbre, VoiceEngine::conTimbre, VoiceEngine::synth };
        for (int v = 0; v < 3; ++v)
        {
            maket::Voice voice;
            voice.name = "Voice " + juce::String (v + 1);
            voice.clef = "G";
            voice.engine = slots::engineId (engines[v]);
            for (int c = 0; c < (v == 0 ? 2 : 1); ++c)
            {
                maket::Chord chord;
                chord.onset = 500.0 + 2000.0 * c;
                maket::Note note;
                note.cents = 6000.0 + 100.0 * v;
                note.duration = c == 0 ? 1000.0 : 500.0;
                chord.notes.push_back (note);
                voice.chords.push_back (std::move (chord));
            }
            roll.voices.push_back (std::move (voice));
        }
        return roll;
    }

    maket::Note& noteOf (Roll& roll, const NoteRef& ref)    { return roll.voices[(size_t) ref.voice].chords[(size_t) ref.chord].notes[(size_t) ref.note]; }

    std::vector<curves::Point> rise()
    {
        return { { 0.0, 0.2, 0.0 }, { 200.0, 0.8, 0.3 }, { 600.0, 0.5, 0.0 }, { 1000.0, 0.0, 0.0 } };
    }

    juce::String xs (const std::vector<curves::Point>& points)
    {
        juce::StringArray all;
        for (const auto& p : points) all.add (juce::String (juce::roundToInt (p.x)));
        return all.joinIntoString (" ");
    }

    void setRange (Roll& roll, int number, double low, double high)
    {
        for (auto& info : roll.slotInfo)
            if (info.number == number)
                for (auto& item : info.all.items)
                    if (item.isList() && item.size() >= 3 && item[0].isSymbol() && item[0].text == "range")
                    {
                        item.items[1] = maket::Llll::makeReal (low);
                        item.items[2] = maket::Llll::makeReal (high);
                    }
    }
}

void testSlotClip (const juce::File& work)
{
    line ("## 26. Copying and pasting slots (stage 4e.5)");
    line();
    line ("| Check | Passed |");
    line ("| --- | --- |");

    const NoteRef first { 0, 0, 0 }, second { 0, 1, 0 }, below { 1, 0, 0 }, synth { 2, 0, 0 };

    // --- One slot: a text ---
    {
        Roll roll = clipRoll();
        bool changed = false;
        bool ok = slots::setContent (roll, { first }, 1, "text", "flute.ordinario", changed).wasOk()
                  && slots::setContent (roll, { second }, 1, "text", "oboe.ordinario", changed).wasOk();
        const auto clip = slots::copySlot (roll, first, 1);
        noteOf (roll, below).flags |= maket::flagLocked;
        slots::Pasted pasted;
        ok = ok && clip.what == slots::SlotClip::What::slot && clip.describe() == "slot 1 (sound)" && ! clip.isEmpty()
                && slots::paste (roll, { second, below }, clip, 0, false, pasted).wasOk() && pasted.notes == 1 && pasted.locked == 1
                && slots::contentText (noteOf (roll, second), 1, "text") == "flute.ordinario" && ! slots::holds (noteOf (roll, below), 1);
        // The copy of an empty slot empties.
        const auto nothing = slots::copySlot (roll, synth, 1);
        ok = ok && nothing.entries.size() == 1 && nothing.entries[0].empty
                && slots::paste (roll, { second }, nothing, 0, false, pasted).wasOk() && ! slots::holds (noteOf (roll, second), 1)
                && slots::SlotClip().isEmpty() && slots::paste (roll, { second }, slots::SlotClip(), 0, false, pasted).failed()
                && slots::paste (roll, { below }, clip, 0, false, pasted).failed() && slots::paste (roll, {}, clip, 0, false, pasted).failed();
        checkRow (ok, "The content of one slot is copied and given to every selected note that is not locked (S6, S8); the copy of an empty slot empties the slot");
    }

    // --- One slot: a curve, into other notes and other slots ---
    {
        Roll roll = clipRoll();
        curves::setPoints (noteOf (roll, first), 3, rise());
        const auto clip = slots::copySlot (roll, first, 3);
        slots::Pasted pasted;
        bool ok = clip.entries.size() == 1 && clip.entries[0].curve && clip.entries[0].points.size() == 4 && clip.describe() == "slot 3 (depth)"
                  && slots::paste (roll, { second }, clip, 0, false, pasted).wasOk();
        const auto same = curves::pointsOf (noteOf (roll, second), 3);          // a note of 500 ms: the times stay
        ok = ok && xs (same) == "0 200 600 1000" && close (same[1].y, 0.8) && close (same[1].slope, 0.3);
        // Into another slot of the same kind, with another range and counted from 0 to 1 over the note.
        setRange (roll, 5, -20.0, 20.0);
        for (auto& info : roll.slotInfo) if (info.number == 5) info.temporalMode = "relative";
        ok = ok && slots::fits (roll, clip, 5) && ! slots::fits (roll, clip, 1) && ! slots::fits (roll, clip, 4) && ! slots::fits (roll, clip, 99)
                && slots::paste (roll, { first }, clip, 5, false, pasted).wasOk();
        const auto other = curves::pointsOf (noteOf (roll, first), 5);
        ok = ok && other.size() == 4 && close (other[1].x, 0.2) && close (other[1].y, 12.0) && close (other[3].x, 1.0) && close (other[3].y, -20.0)
                && slots::paste (roll, { first }, clip, 1, false, pasted).failed()
                && curves::pointsOf (noteOf (roll, first), 3).size() == 4;
        checkRow (ok, "A copied curve goes into the slot it came from or into another curve slot (P9): its times stay in milliseconds, its heights keep their place in the "
                      "range, whatever the range of the slot it lands in; a slot of another kind refuses it");
    }

    // --- Points of a curve ---
    {
        Roll roll = clipRoll();
        curves::setPoints (noteOf (roll, first), 2, rise());
        const auto clip = slots::copyPoints (roll, first, 2, { 2, 1, 1 });
        bool ok = clip.what == slots::SlotClip::What::points && clip.describe() == "2 points of slot 2 (level)" && close (clip.firstX, 200.0)
                  && clip.entries[0].points.size() == 2 && close (clip.entries[0].points[1].x, 400.0)
                  && slots::copyPoints (roll, first, 2, {}).isEmpty() && slots::copyPoints (roll, first, 1, { 0 }).isEmpty();
        // Into a curve at the mouse's place: what stood between the first and the last pasted point goes…
        const auto frame = curves::frameOf (roll, 2, 1000.0);
        std::vector<curves::Point> target { { 0.0, 0.1, 0.0 }, { 550.0, 0.3, 0.0 }, { 700.0, 0.3, 0.0 }, { 950.0, 0.9, 0.0 } };
        auto points = target;
        ok = ok && slots::pastePoints (points, clip, frame, 1000.0, 500.0, false) && xs (points) == "0 500 900 950"
                && close (points[1].y, 0.8) && close (points[2].y, 0.5) && close (points[1].slope, 0.0);
        // … or stays, with the key for it.
        points = target;
        ok = ok && slots::pastePoints (points, clip, frame, 1000.0, 500.0, true) && xs (points) == "0 500 550 700 900 950";
        // A point that would land after the note's end is left out; when all would, nothing is pasted.
        points = target;
        ok = ok && slots::pastePoints (points, clip, frame, 1000.0, 800.0, false) && xs (points) == "0 550 700 800 950";
        points = target;
        ok = ok && ! slots::pastePoints (points, clip, curves::frameOf (roll, 2, 100.0), 100.0, 150.0, false) && xs (points) == "0 550 700 950";
        // Without an open curve: to the selected notes, at the times they were copied from.
        slots::Pasted pasted;
        curves::setPoints (noteOf (roll, below), 2, target);
        ok = ok && slots::paste (roll, { below, second }, clip, 0, false, pasted).wasOk() && pasted.notes == 2
                && xs (curves::pointsOf (noteOf (roll, below), 2)) == "0 200 600 700 950" && xs (curves::pointsOf (noteOf (roll, second), 2)) == "200";
        checkRow (ok, "Selected points of a curve are copied alone (S6) and pasted at a place in a curve (S8): what stood between the first and the last of them is deleted, "
                      "or kept with the key for it; points that would land after the note's end are left out");
    }

    // --- All slots of a note ---
    {
        Roll roll = clipRoll();
        bool changed = false;
        bool ok = slots::setContent (roll, { first }, 1, "text", "flute.ordinario", changed).wasOk()
                  && slots::setContent (roll, { first }, 21, "text", "la", changed).wasOk();
        curves::setPoints (noteOf (roll, first), 2, rise());
        curves::setPoints (noteOf (roll, first), 3, { { 0.0, 0.5, 0.0 } });
        // What the others hold before.
        ok = ok && slots::setContent (roll, { below }, 4, "llll", "vibrato 3", changed).wasOk()
                && slots::setContent (roll, { synth }, 1, "text", "saw", changed).wasOk();
        curves::setPoints (noteOf (roll, synth), 5, { { 0.0, 0.4, 0.0 } });
        curves::setPoints (noteOf (roll, synth), 2, { { 0.0, 1.0, 0.0 } });

        const auto clip = slots::copyAllSlots (roll, first);
        slots::Pasted pasted;
        ok = ok && clip.what == slots::SlotClip::What::allSlots && clip.entries.size() == 30 && clip.describe() == "all slots of a note"
                && clip.engine == slots::engineId (VoiceEngine::conTimbre)
                && slots::paste (roll, { below, synth }, clip, 0, false, pasted).wasOk() && pasted.notes == 2 && pasted.otherEngine == 1 && pasted.leftOut == 0;
        // The same engine: the note gets every slot the copy holds; what it held and the copy does not, stays.
        const auto& same = noteOf (roll, below);
        ok = ok && slots::contentText (same, 1, "text") == "flute.ordinario" && curves::pointsOf (same, 2).size() == 4 && curves::pointsOf (same, 3).size() == 1
                && slots::contentText (same, 21, "text") == "la" && slots::contentText (same, 4, "llll") == "vibrato 3" && same.slots.size() == 5;
        // Another engine (rule 4): it keeps its own sound and lanes and gets slot 2 and the general slots.
        const auto& other = noteOf (roll, synth);
        ok = ok && slots::contentText (other, 1, "text") == "saw" && curves::pointsOf (other, 5).size() == 1 && curves::pointsOf (other, 2).size() == 4
                && slots::contentText (other, 21, "text") == "la" && ! slots::holds (other, 3);
        // A roll whose table has another kind in a slot: that slot is left out, and counted.
        Roll foreign = clipRoll();
        for (auto& info : foreign.slotInfo) if (info.number == 21) info.type = "llll";
        ok = ok && slots::paste (foreign, { first }, clip, 0, false, pasted).wasOk() && pasted.leftOut == 1
                && ! slots::holds (noteOf (foreign, first), 21) && slots::contentText (noteOf (foreign, first), 1, "text") == "flute.ordinario";
        checkRow (ok, "All slots of a note are copied together (S7, K36, P6); pasted, every slot that held something replaces the note's, an empty one leaves the note's "
                      "alone; a note of another engine gets the dynamic and the general slots only (rule 4); a slot that is of another kind in the roll it lands in is left out");
    }

    // --- Cutting, and the keys ---
    {
        Roll roll = clipRoll();
        curves::setPoints (noteOf (roll, first), 2, rise());
        bool ok = slots::emptySlot (roll, first, 2) && ! slots::holds (noteOf (roll, first), 2) && ! slots::emptySlot (roll, first, 2);
        curves::setPoints (noteOf (roll, below), 2, rise());
        noteOf (roll, below).flags |= maket::flagLocked;
        ok = ok && ! slots::emptySlot (roll, below, 2) && slots::holds (noteOf (roll, below), 2);

        maket::Bindings bindings (work.getChildFile ("keys of 4e5.json"));
        ok = ok && bindings.get ("slot.copyAll").toText() == "shift+cmd+C" && bindings.get ("slot.pasteKeeping").toText() == "ctrl+cmd+V"
                && bindings.get ("mouse.curve.dilation").toText() == "cmd" && bindings.allClashes().isEmpty();
        checkRow (ok, "Cutting a slot empties it, unless the note is locked; \"copy all slots\" and \"paste and keep the points between\" have keys of their own "
                      "under Keys and mouse, as has the dilation rectangle of a curve's points");
    }

    line();
}
