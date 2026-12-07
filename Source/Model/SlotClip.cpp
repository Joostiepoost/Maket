// SlotClip.cpp — see SlotClip.h.

#include "SlotClip.h"
#include "SlotPlan.h"

#include <algorithm>
#include <cmath>

namespace maket::slots
{

namespace
{
    constexpr double tiny = 1.0e-9;

    /** A place across as the clip keeps it (milliseconds, or parts of a domain), from the frame's own measure. */
    double toClip (const curves::Frame& frame, bool clipAlong, double x, double noteLength)
    {
        const double span = frame.xHigh - frame.xLow;
        if (clipAlong)
            return frame.alongTheNote() ? frame.toMs (x, noteLength) : (span > 0.0 ? (x - frame.xLow) / span * noteLength : 0.0);
        return frame.alongTheNote() ? (noteLength > 0.0 ? frame.toMs (x, noteLength) / noteLength : 0.0) : (span > 0.0 ? (x - frame.xLow) / span : 0.0);
    }

    double fromClip (const curves::Frame& frame, bool clipAlong, double x, double noteLength)
    {
        const double span = frame.xHigh - frame.xLow;
        if (clipAlong)
            return frame.alongTheNote() ? frame.fromMs (x, noteLength) : frame.xLow + (noteLength > 0.0 ? x / noteLength : 0.0) * span;
        return frame.alongTheNote() ? frame.fromMs (x * noteLength, noteLength) : frame.xLow + x * span;
    }

    double heightPart (const curves::Frame& frame, double y)
    {
        const double span = frame.yHigh - frame.yLow;
        return span > 0.0 ? juce::jlimit (0.0, 1.0, (y - frame.yLow) / span) : 0.0;
    }

    SlotClip::Entry entryOf (const Roll& roll, const Note& note, int number)
    {
        SlotClip::Entry entry;
        entry.number = number;
        if (const auto* info = roll.slot (number))
        {
            entry.kind = info->type;
            entry.name = info->name;
        }
        const auto frame = curves::frameOf (roll, number, note.duration);
        if (frame.isCurve)
        {
            entry.curve = true;
            entry.alongTheNote = frame.alongTheNote();
            entry.points = curves::pointsOf (note, number);
            for (auto& p : entry.points)
            {
                p.x = toClip (frame, entry.alongTheNote, p.x, note.duration);
                p.y = heightPart (frame, p.y);
            }
            entry.empty = entry.points.empty();
        }
        else if (const auto* value = note.slot (number))
        {
            entry.content = value->content;
            entry.empty = value->content.items.empty();
        }
        return entry;
    }

    /** Whether an entry can go into that slot of that roll: the same kind there. */
    bool goesInto (const Roll& roll, const SlotClip::Entry& entry, int number)
    {
        const auto* info = roll.slot (number);
        if (info == nullptr) return entry.kind.isEmpty() && number == entry.number;
        return info->type == entry.kind;
    }

    void write (const Roll& roll, Note& note, const SlotClip::Entry& entry, int number)
    {
        if (entry.curve)
        {
            const auto frame = curves::frameOf (roll, number, note.duration);
            auto points = entry.points;
            for (auto& p : points)
            {
                p.x = fromClip (frame, entry.alongTheNote, p.x, note.duration);
                p.y = frame.yLow + p.y * (frame.yHigh - frame.yLow);
            }
            curves::setPoints (note, number, points);
            return;
        }
        auto found = note.slots.end();
        for (auto it = note.slots.begin(); it != note.slots.end(); ++it)
            if (it->number == number) found = it;
        if (entry.empty)
        {
            if (found != note.slots.end()) note.slots.erase (found);
            return;
        }
        if (found != note.slots.end()) { found->content = entry.content; return; }
        SlotValue value;
        value.number = number;
        value.content = entry.content;
        auto before = note.slots.begin();
        while (before != note.slots.end() && before->number < number) ++before;
        note.slots.insert (before, std::move (value));
    }

    juce::String named (const SlotClip::Entry& entry)
    {
        return "slot " + juce::String (entry.number) + (entry.name.isNotEmpty() ? " (" + entry.name + ")" : juce::String());
    }
}

juce::String SlotClip::describe() const
{
    if (isEmpty()) return "nothing";
    if (what == What::allSlots) return "all slots of a note";
    const auto& entry = entries.front();
    if (what == What::points)
        return juce::String ((int) entry.points.size()) + (entry.points.size() == 1 ? " point of " : " points of ") + named (entry);
    return named (entry);
}

SlotClip copySlot (const Roll& roll, const NoteRef& ref, int number)
{
    SlotClip clip;
    const auto* note = edit::noteAt (roll, ref);
    if (note == nullptr || number < 1) return clip;
    clip.what = SlotClip::What::slot;
    clip.entries.push_back (entryOf (roll, *note, number));
    return clip;
}

SlotClip copyPoints (const Roll& roll, const NoteRef& ref, int number, const std::vector<int>& chosen)
{
    SlotClip clip;
    const auto* note = edit::noteAt (roll, ref);
    if (note == nullptr) return clip;
    auto entry = entryOf (roll, *note, number);
    if (! entry.curve) return clip;
    auto wanted = chosen;
    std::sort (wanted.begin(), wanted.end());
    wanted.erase (std::unique (wanted.begin(), wanted.end()), wanted.end());
    std::vector<curves::Point> points;
    for (int i : wanted)
        if (i >= 0 && i < (int) entry.points.size()) points.push_back (entry.points[(size_t) i]);
    if (points.empty()) return clip;
    clip.firstX = points.front().x;
    for (auto& p : points) p.x -= clip.firstX;
    entry.points = points;
    entry.empty = false;
    clip.what = SlotClip::What::points;
    clip.entries.push_back (std::move (entry));
    return clip;
}

SlotClip copyAllSlots (const Roll& roll, const NoteRef& ref)
{
    SlotClip clip;
    const auto* note = edit::noteAt (roll, ref);
    if (note == nullptr) return clip;
    clip.what = SlotClip::What::allSlots;
    std::vector<int> numbers;
    for (const auto& info : roll.slotInfo) numbers.push_back (info.number);
    for (const auto& value : note->slots) numbers.push_back (value.number);        // also what the table does not name
    std::sort (numbers.begin(), numbers.end());
    numbers.erase (std::unique (numbers.begin(), numbers.end()), numbers.end());
    for (int number : numbers) clip.entries.push_back (entryOf (roll, *note, number));
    const auto& voice = roll.voices[(size_t) ref.voice];
    clip.engine = voice.engine.isNotEmpty() ? voice.engine : engineId (enginesOf (roll)[(size_t) ref.voice]);
    return clip;
}

bool fits (const Roll& roll, const SlotClip& clip, int number)
{
    if (clip.isEmpty() || clip.what == SlotClip::What::allSlots) return false;
    return goesInto (roll, clip.entries.front(), number);
}

bool pastePoints (std::vector<curves::Point>& points, const SlotClip& clip, const curves::Frame& frame, double noteLength, double atX, bool keepBetween)
{
    if (clip.what != SlotClip::What::points || clip.entries.empty() || ! frame.isCurve) return false;
    const auto& entry = clip.entries.front();
    const double at = toClip (frame, entry.alongTheNote, atX, noteLength);
    const double end = std::max (frame.xLow, frame.xHigh);
    std::vector<curves::Point> incoming;
    for (const auto& p : entry.points)
    {
        curves::Point q;
        q.x = fromClip (frame, entry.alongTheNote, at + p.x, noteLength);
        if (q.x > end + 1.0e-6 || q.x < frame.xLow - 1.0e-6) continue;         // it would land outside the note
        q.x = juce::jlimit (frame.xLow, end, q.x);
        q.y = frame.yLow + juce::jlimit (0.0, 1.0, p.y) * (frame.yHigh - frame.yLow);
        q.slope = p.slope;
        incoming.push_back (q);
    }
    if (incoming.empty()) return false;
    incoming.front().slope = 0.0;          // (the segment that led to the first copied point was not copied)
    if (! keepBetween)
    {
        const double from = incoming.front().x - tiny, to = incoming.back().x + tiny;
        points.erase (std::remove_if (points.begin(), points.end(), [from, to] (const curves::Point& p) { return p.x >= from && p.x <= to; }), points.end());
    }
    points.insert (points.end(), incoming.begin(), incoming.end());
    std::stable_sort (points.begin(), points.end(), [] (const curves::Point& a, const curves::Point& b) { return a.x < b.x; });
    return true;
}

juce::Result paste (Roll& roll, const std::vector<NoteRef>& notes, const SlotClip& clip, int into, bool keepBetween, Pasted& pasted)
{
    pasted = {};
    if (clip.isEmpty()) return juce::Result::fail ("Nothing was copied from a slot yet.");

    if (clip.what != SlotClip::What::allSlots)
    {
        const auto& entry = clip.entries.front();
        const int number = into > 0 ? into : entry.number;
        if (! goesInto (roll, entry, number))
            return juce::Result::fail ("Slot " + juce::String (number) + " of this roll is of another kind than the copy (" + named (entry) + ").");
        for (const auto& ref : notes)
        {
            auto* note = edit::noteAt (roll, ref);
            if (note == nullptr) continue;
            if (edit::isLocked (roll, ref)) { ++pasted.locked; continue; }
            if (clip.what == SlotClip::What::points)
            {
                const auto frame = curves::frameOf (roll, number, note->duration);
                auto points = curves::pointsOf (*note, number);
                if (! pastePoints (points, clip, frame, note->duration, fromClip (frame, entry.alongTheNote, clip.firstX, note->duration), keepBetween)) continue;
                curves::setPoints (*note, number, points);
            }
            else write (roll, *note, entry, number);
            ++pasted.notes;
        }
    }
    else
    {
        const auto engines = enginesOf (roll);
        for (const auto& ref : notes)
        {
            auto* note = edit::noteAt (roll, ref);
            if (note == nullptr) continue;
            if (edit::isLocked (roll, ref)) { ++pasted.locked; continue; }
            const auto& voice = roll.voices[(size_t) ref.voice];
            const auto engine = voice.engine.isNotEmpty() ? voice.engine : engineId (engines[(size_t) ref.voice]);
            // Rule 4: a note of another engine keeps its own engine slots; it gets slot 2 and the general slots.
            const bool other = losesSlots (clip.engine, engine);
            const auto shared = [] (int number) { return number == 2 || (number >= 20 && number <= 24); };
            note->slots.erase (std::remove_if (note->slots.begin(), note->slots.end(),
                                               [&] (const SlotValue& value) { return ! other || shared (value.number); }), note->slots.end());
            for (const auto& entry : clip.entries)
            {
                if (entry.empty || (other && ! shared (entry.number))) continue;
                if (! goesInto (roll, entry, entry.number)) { ++pasted.leftOut; continue; }
                write (roll, *note, entry, entry.number);
            }
            ++pasted.notes;
            if (other) ++pasted.otherEngine;
        }
    }
    if (pasted.notes == 0)
        return juce::Result::fail (pasted.locked > 0 ? "Nothing was pasted: what is selected is locked."
                                   : clip.what == SlotClip::What::points ? "Nothing was pasted: the points would land after the end of the notes."
                                                                         : "Nothing was pasted: no note is selected.");
    return juce::Result::ok();
}

bool emptySlot (Roll& roll, const NoteRef& ref, int number)
{
    auto* note = edit::noteAt (roll, ref);
    if (note == nullptr || edit::isLocked (roll, ref)) return false;
    for (auto it = note->slots.begin(); it != note->slots.end(); ++it)
        if (it->number == number)
        {
            note->slots.erase (it);
            return true;
        }
    return false;
}

} // namespace maket::slots
