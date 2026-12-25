// Playing.cpp — see Playing.h.

#include "Playing.h"
#include "ConTimbre.h"
#include "../Model/SlotPlan.h"
#include "../Notation/Glides.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <map>

namespace maket::playing
{

namespace
{
    struct Point { double x = 0.0, y = 0.0, slope = 0.0; };

    std::vector<Point> pointsOf (const Llll& content)
    {
        std::vector<Point> points;
        for (const auto& item : content.items)
            if (item.isList() && item.size() >= 2 && item[0].isNumber() && item[1].isNumber())
                points.push_back ({ item[0].value, item[1].value, item.size() > 2 && item[2].isNumber() ? item[2].value : 0.0 });
        return points;
    }

    Llll asContent (const std::vector<Point>& points)
    {
        Llll content;
        for (const auto& p : points)
        {
            Llll item;
            item.items.push_back (Llll::makeReal (p.x));
            item.items.push_back (Llll::makeReal (p.y));
            item.items.push_back (Llll::makeReal (p.slope));
            content.items.push_back (std::move (item));
        }
        return content;
    }

    /** The value of a function slot at `x`, along bach's curve between its points. */
    double valueAt (const std::vector<Point>& points, double x)
    {
        if (points.empty()) return 0.0;
        if (x <= points.front().x) return points.front().y;
        for (size_t i = 1; i < points.size(); ++i)
            if (x <= points[i].x)
            {
                const auto& a = points[i - 1];
                const auto& b = points[i];
                const double t = b.x > a.x ? (x - a.x) / (b.x - a.x) : 1.0;
                return a.y + (b.y - a.y) * maket::notation::slopeCurve (t, b.slope);
            }
        return points.back().y;
    }

    SlotValue* slotOf (Note& note, int number)
    {
        for (auto& s : note.slots)
            if (s.number == number) return &s;
        return nullptr;
    }

    /** The note from `start` to `end`, both in ms after its onset. */
    void cutNote (Note& note, double start, double end)
    {
        const double length = note.duration;
        if (length <= 0.0) return;
        const bool cutStart = start > 0.0, cutEnd = end < length;
        if (! cutStart && ! cutEnd) return;
        const double newLength = end - start;
        if (cutStart) note.playElapsed += start;        // stage 7f: a bell or a pluck rings on from here

        // The glide: the pitch at the new head becomes the note's pitch; the points go on from there.
        if (note.breakpoints.size() >= 2)
        {
            const double p0 = start / length, p1 = end / length;
            const double head = glideCentsAt (note, p0);
            std::vector<Breakpoint> points;
            points.push_back (Breakpoint());
            for (const auto& b : note.breakpoints)
            {
                if (b.position <= p0 || b.position >= p1) continue;
                auto moved = b;
                moved.position = (b.position - p0) / (p1 - p0);
                moved.cents = b.cents - head;
                points.push_back (moved);
            }
            Breakpoint tail;
            tail.position = 1.0;
            tail.cents = glideCentsAt (note, p1) - head;
            for (const auto& b : note.breakpoints)                  // the curve of the piece that reaches the new tail
                if (b.position >= p1) { tail.slope = b.slope; break; }
            points.push_back (tail);

            if (cutStart)
            {
                note.cents += head;
                note.pitchName.clear();
            }
            note.breakpoints = std::move (points);
        }

        // Stage 15c: a note of a voice on the open engine. Every curve in ms goes on from the value it has at the
        // new head and ends at the value it has at the new tail; nothing else of the note is touched.
        if (note.playCurves != 0)
        {
            for (auto& slot : note.slots)
            {
                if (slot.number < 1 || slot.number > 31 || (note.playCurves & (1u << slot.number)) == 0) continue;
                const auto points = pointsOf (slot.content);
                if (points.empty() || points.size() != slot.content.items.size()) continue;     // (not a curve after all: left as it is)
                std::vector<Point> cut;
                if (cutStart && points.front().x < start) cut.push_back ({ 0.0, valueAt (points, start), 0.0 });
                for (const auto& p : points)
                {
                    if (cutStart && p.x <= start && points.front().x < start) continue;
                    if (cutEnd && p.x > end)
                    {
                        if (! cut.empty()) cut.push_back ({ newLength, valueAt (points, end), p.slope });
                        break;
                    }
                    cut.push_back ({ p.x - start, p.y, p.slope });
                }
                slot.content = asContent (cut);     // (nothing of the curve lies in the part: the slot goes, below)
            }
            note.slots.erase (std::remove_if (note.slots.begin(), note.slots.end(), [&note] (const SlotValue& slot)
                                              { return slot.number >= 1 && slot.number <= 31 && (note.playCurves & (1u << slot.number)) != 0 && slot.content.items.empty(); }),
                              note.slots.end());
            note.duration = newLength;
            return;
        }

        // Slot 2, the dynamics: from the new head on. The note is struck at its velocity as always, and reaches
        // the value the curve has at that moment in catchUpTime.
        if (auto* slot = slotOf (note, 2))
        {
            const auto points = pointsOf (slot->content);
            if (points.size() >= 2)
            {
                std::vector<Point> cut;
                if (cutStart && points.front().x < start)
                {
                    const double now = valueAt (points, start);
                    cut.push_back ({ 0.0, now, 0.0 });
                    double next = std::numeric_limits<double>::max();
                    for (const auto& p : points) if (p.x > start) { next = p.x - start; break; }
                    if (next > catchUpTime + 1.0) cut.push_back ({ catchUpTime, now, 0.0 });
                }
                for (const auto& p : points)
                {
                    if (cutStart && p.x <= start) continue;
                    cut.push_back ({ p.x - start, p.y, p.slope });
                    if (p.x >= end) break;                     // the ramp that is under way at the end keeps its target and length
                }
                slot->content = asContent (cut);
            }
        }

        // Slot 3, the gain: steps. The last step before the new head holds at it.
        if (auto* slot = slotOf (note, 3))
        {
            const auto points = pointsOf (slot->content);
            if (! points.empty())
            {
                std::vector<Point> cut;
                const Point* last = nullptr;
                for (const auto& p : points)
                {
                    if (p.x <= start) { last = &p; continue; }
                    if (p.x >= end) break;
                    cut.push_back ({ p.x - start, p.y, p.slope });
                }
                if (last != nullptr) cut.insert (cut.begin(), { 0.0, last->y, last->slope });
                slot->content = asContent (cut);
            }
        }

        // Stage 4g.1: the synth's cutoff and resonance (slots 5 and 6) go on from the value they have at the new head.
        if (cutStart)
            for (int number : { 5, 6 })
                if (auto* slot = slotOf (note, number))
                {
                    const auto points = pointsOf (slot->content);
                    if (points.size() < 2 || points.front().x >= start) continue;
                    std::vector<Point> cut { { 0.0, valueAt (points, start), 0.0 } };
                    for (const auto& p : points)
                        if (p.x > start) cut.push_back ({ p.x - start, p.y, p.slope });
                    slot->content = asContent (cut);
                }

        note.duration = newLength;
    }
}

namespace
{
    /** Slot 1 names a conTimbre technique when it holds a word: "pizz", "bass flute.ordinario". Numbers alone
        (as on the MIDI voices of Joost's mixed example) are not a technique. */
    bool namesTechnique (const Llll& content)
    {
        if (content.isSymbol()) return content.text.containsAnyOf ("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ");
        for (const auto& item : content.items)
            if (namesTechnique (item)) return true;
        return false;
    }
}

std::vector<VoiceEngine> defaultEngines (const Roll& roll)
{
    std::vector<VoiceEngine> engines;
    for (const auto& voice : roll.voices)
    {
        bool technique = false;
        for (const auto& chord : voice.chords)
        {
            for (const auto& note : chord.notes)
                if (const auto* slot = note.slot (1))
                    if (namesTechnique (slot->content)) { technique = true; break; }
            if (technique) break;
        }
        const bool pitched = voice.clef != "Percussion" && voice.clef != "None";
        // A voice without a name is never sent to the ePlayer (as in the Max patch), so it cannot be a conTimbre voice.
        const auto guess = technique && voice.name.isNotEmpty() ? VoiceEngine::conTimbre : pitched ? VoiceEngine::synth : VoiceEngine::silent;
        engines.push_back (slots::engineFromId (voice.engine, guess));     // stage 4e.1: the voice's own engine, when it has one
    }
    return engines;
}

namespace
{
    /** `gainFor`: whether a voice's slot 3 is a gain, to be brought to dB. The table forgets slot 3 only when
        every voice's was (`forgetGain`): what is left of it is read by the synth's range. */
    void unitsOf (Roll& roll, const std::function<bool (size_t)>& gainFor, bool forgetGain, const std::function<bool (size_t)>& levelFor = {})
    {
        double low2 = 0.0, high2 = 127.0, low3 = 0.0, high3 = 0.0;
        const auto isCurve = [&roll] (int number) { const auto* info = roll.slot (number); return info != nullptr && info->type == "function"; };
        const bool level = isCurve (2) && slots::rangeOf (roll, 2, low2, high2) && ! slots::isRange (low2, high2, 0.0, 127.0);
        const bool gain = isCurve (3) && slots::rangeOf (roll, 3, low3, high3) && slots::isRange (low3, high3, 0.0, 1.0);
        if (level || gain)
            for (size_t v = 0; v < roll.voices.size(); ++v)
            {
                const bool gainHere = gain && gainFor (v);
                const bool levelHere = level && (! levelFor || levelFor (v));       // (stage 15c: not for a voice on the open engine)
                if (! levelHere && ! gainHere) continue;
                for (auto& chord : roll.voices[v].chords)
                    for (auto& note : chord.notes)
                        for (auto& slot : note.slots)
                        {
                            if (! ((slot.number == 2 && levelHere) || (slot.number == 3 && gainHere))) continue;
                            for (auto& point : slot.content.items)
                            {
                                if (! point.isList() || point.size() < 2 || ! point.items[1].isNumber()) continue;
                                const double y = point.items[1].value;
                                point.items[1] = Llll::makeReal (slot.number == 2 ? (y - low2) / (high2 - low2) * 127.0 : -20.0 + 40.0 * y);
                            }
                        }
            }
        for (auto it = roll.slotInfo.begin(); it != roll.slotInfo.end();)
            it = (it->number == 2 || (it->number == 3 && forgetGain)) ? roll.slotInfo.erase (it) : std::next (it);
    }
}

void toEngineUnits (Roll& roll, bool gainInDecibels)
{
    unitsOf (roll, [gainInDecibels] (size_t) { return gainInDecibels; }, gainInDecibels);
}

void toEngineUnits (Roll& roll, const std::vector<VoiceEngine>& engines)
{
    // Slot 3 is a gain in dB for conTimbre and a soundfont; on the synth it is the waveshape and on a VSTi/MIDI voice
    // (stage 8d) the curve of a controller: those two keep it as the roll has it.
    // Stage 15c: a voice on the open engine keeps slot 2 and slot 3 as the roll has them.
    const auto ownCurve = [] (VoiceEngine e) { return e == VoiceEngine::synth || e == VoiceEngine::midi || e == VoiceEngine::open; };
    bool anyOwn = false;
    for (size_t v = 0; v < roll.voices.size() && v < engines.size(); ++v) anyOwn = anyOwn || (ownCurve (engines[v]) && ! roll.voices[v].chords.empty());
    unitsOf (roll, [&engines, ownCurve] (size_t v) { return v >= engines.size() || ! ownCurve (engines[v]); }, ! anyOwn,
             [&engines] (size_t v) { return v >= engines.size() || engines[v] != VoiceEngine::open; });
}

bool curveValueAt (const Llll& content, double ms, double& value)
{
    const auto points = pointsOf (content);
    if (points.empty() || points.size() != content.items.size()) return false;
    value = valueAt (points, ms);
    return true;
}

void markOpenCurves (Roll& roll, const std::vector<VoiceEngine>& engines)
{
    juce::uint32 mask = 1u;
    for (const auto& info : roll.slotInfo)
        if (info.number >= 1 && info.number <= 31 && info.type == "function" && info.temporalMode == "milliseconds") mask |= 1u << info.number;
    for (size_t v = 0; v < roll.voices.size() && v < engines.size(); ++v)
        if (engines[v] == VoiceEngine::open)
            for (auto& chord : roll.voices[v].chords)
                for (auto& note : chord.notes)
                    if (note.playCurves == 0) note.playCurves = mask;
}

void carrySounds (Roll& roll, const std::vector<VoiceEngine>& engines, bool fillFirst)
{
    auto put = [] (Note& note, int number, const Llll& content)
    {
        if (auto* own = slotOf (note, number)) { own->content = content; return; }
        SlotValue fresh;
        fresh.number = number;
        fresh.content = content;
        auto at = note.slots.begin();
        while (at != note.slots.end() && at->number < number) ++at;
        note.slots.insert (at, std::move (fresh));
    };
    double low3 = 0.0, high3 = 0.0;
    const auto* info3 = roll.slot (3);
    const double middle = info3 != nullptr && info3->type == "function" && slots::rangeOf (roll, 3, low3, high3) && slots::isRange (low3, high3, 0.0, 1.0) ? 0.5 : 0.0;

    for (size_t v = 0; v < roll.voices.size(); ++v)
    {
        const auto engine = v < engines.size() ? engines[v] : VoiceEngine::conTimbre;
        if (engine != VoiceEngine::synth && engine != VoiceEngine::soundfont) continue;
        auto& chords = roll.voices[v].chords;
        std::vector<size_t> order (chords.size());
        for (size_t i = 0; i < order.size(); ++i) order[i] = i;
        std::stable_sort (order.begin(), order.end(), [&chords] (size_t a, size_t b) { return chords[a].onset < chords[b].onset; });

        Llll sound;
        bool hasSound = fillFirst, hasVolume = fillFirst;
        if (fillFirst) sound.items.push_back (Llll::makeSymbol (engine == VoiceEngine::synth ? "sine" : "default"));
        double volume = middle;
        for (size_t i : order)
            for (auto& note : chords[i].notes)
            {
                const auto* own = slotOf (note, 1);
                if (own != nullptr && own->content.size() > 0) { sound = own->content; hasSound = true; }
                else if (hasSound) put (note, 1, sound);

                if (engine != VoiceEngine::soundfont) continue;
                const auto* gain = slotOf (note, 3);
                const auto points = gain != nullptr ? pointsOf (gain->content) : std::vector<Point>();
                if (! points.empty()) { volume = points.back().y; hasVolume = true; }
                else if (hasVolume) put (note, 3, asContent ({ { 0.0, volume, 0.0 } }));
            }
    }
}


void gainInSteps (Roll& roll, double step)
{
    if (step <= 0.0) return;
    for (auto& voice : roll.voices)
        for (auto& chord : voice.chords)
            for (auto& note : chord.notes)
            {
                auto* slot = slotOf (note, 3);
                if (slot == nullptr) continue;
                const auto points = pointsOf (slot->content);
                if (points.size() < 2) continue;
                std::vector<Point> stepped;
                for (size_t i = 0; i < points.size(); ++i)
                {
                    if (i > 0)
                    {
                        const auto& a = points[i - 1];
                        const auto& b = points[i];
                        const double length = b.x - a.x;
                        const int pieces = length > 0.0 && std::abs (b.y - a.y) > 1.0e-9 ? (int) std::ceil (length / step - 1.0e-9) : 1;
                        for (int k = 1; k < pieces; ++k)
                        {
                            const double t = (double) k / pieces;
                            stepped.push_back ({ a.x + length * t, a.y + (b.y - a.y) * maket::notation::slopeCurve (t, b.slope), 0.0 });
                        }
                    }
                    stepped.push_back ({ points[i].x, points[i].y, 0.0 });
                }
                if (stepped.size() != points.size()) slot->content = asContent (stepped);
            }
}

Roll forEngine (const Roll& roll, const std::vector<VoiceEngine>& engines, VoiceEngine which)
{
    Roll result;
    result.header = roll.header;
    result.slotInfo = roll.slotInfo;
    result.markers = roll.markers;
    result.voices.reserve (roll.voices.size());
    for (size_t v = 0; v < roll.voices.size(); ++v)
        result.voices.push_back ((v < engines.size() ? engines[v] : VoiceEngine::conTimbre) == which ? roll.voices[v] : roll.voices[v].withoutChords());
    toEngineUnits (result, which != VoiceEngine::synth && which != VoiceEngine::midi);       // (the synth reads slot 3 as its waveshape, a MIDI voice as a controller: from 0 to 1)
    if (which == VoiceEngine::synth || which == VoiceEngine::soundfont) carrySounds (result, engines);     // stage 4g.2: a sound lasts
    return result;
}

bool anySolo (const Roll& roll)
{
    for (const auto& voice : roll.voices)
    {
        if (voice.flags & flagSolo) return true;
        for (const auto& chord : voice.chords)
        {
            if (chord.flags & flagSolo) return true;
            for (const auto& note : chord.notes)
                if (note.flags & flagSolo) return true;
        }
    }
    return false;
}

Roll audible (const Roll& roll)
{
    const bool solos = anySolo (roll);
    Roll result = roll;
    for (auto& voice : result.voices)
    {
        std::vector<Chord> chords;
        for (auto& chord : voice.chords)
        {
            std::vector<Note> notes;
            for (auto& note : chord.notes)
            {
                const int all = note.flags | chord.flags | voice.flags;
                if ((all & flagMuted) != 0) continue;
                if (solos && (all & flagSolo) == 0) continue;
                notes.push_back (std::move (note));
            }
            if (notes.empty()) continue;
            chord.notes = std::move (notes);
            chords.push_back (std::move (chord));
        }
        voice.chords = std::move (chords);
    }
    return result;
}

double glideCentsAt (const Note& note, double position)
{
    if (note.breakpoints.size() < 2) return 0.0;
    const Breakpoint* before = &note.breakpoints.front();
    if (position <= before->position) return before->cents;
    for (size_t i = 1; i < note.breakpoints.size(); ++i)
    {
        const auto& b = note.breakpoints[i];
        if (position <= b.position)
        {
            const double length = b.position - before->position;
            const double t = length > 0.0 ? (position - before->position) / length : 1.0;
            return before->cents + (b.cents - before->cents) * maket::notation::slopeCurve (t, b.slope);
        }
        before = &b;
    }
    return note.breakpoints.back().cents;
}

void stretchTime (Roll& roll, double scale)
{
    if (scale <= 0.0 || std::abs (scale - 1.0) <= 1.0e-12) return;
    // Which slots hold points at times in ms.
    bool inMs[31] = {};
    for (int number = 1; number <= 30; ++number)
    {
        const auto* info = roll.slot (number);
        inMs[number] = info != nullptr ? info->type == "function" && info->temporalMode == "milliseconds"
                                       : number == 2 || number == 3;
    }
    for (auto& voice : roll.voices)
        for (auto& chord : voice.chords)
        {
            chord.onset *= scale;
            for (auto& note : chord.notes)
            {
                note.duration *= scale;
                for (auto& slot : note.slots)
                {
                    if (slot.number < 1 || slot.number > 30 || ! inMs[slot.number]) continue;
                    for (auto& point : slot.content.items)
                        if (point.isList() && point.size() >= 2 && point.items[0].isNumber() && point.items[1].isNumber())
                            point.items[0] = Llll::makeReal (point.items[0].value * scale);
                }
            }
        }
    for (auto& marker : roll.markers) marker.position *= scale;
}

Roll excerpt (const Roll& roll, double from, double to)
{
    // Only what lies in the part is copied: a loop of ten seconds in a roll of an hour costs ten seconds' worth.
    Roll result;
    result.header = roll.header;
    result.slotInfo = roll.slotInfo;
    result.voices.reserve (roll.voices.size());

    for (const auto& voice : roll.voices)
    {
        auto out = voice.withoutChords();
        for (const auto& chord : voice.chords)
        {
            if (chord.onset >= to) continue;
            Chord cut;
            bool any = false;
            for (const auto& note : chord.notes)
            {
                const double end = chord.onset + note.duration;
                if (end <= from) continue;
                if (! any) { cut = chord.withoutNotes(); any = true; }
                cut.notes.push_back (note);
                cutNote (cut.notes.back(), std::max (0.0, from - chord.onset), std::min (note.duration, to - chord.onset));
            }
            if (! any) continue;

            // Notes of one chord cut at `from` all begin there; a chord that begins later keeps its onset.
            cut.onset = std::max (chord.onset, from);
            out.chords.push_back (std::move (cut));
        }
        std::stable_sort (out.chords.begin(), out.chords.end(), [] (const Chord& a, const Chord& b) { return a.onset < b.onset; });
        result.voices.push_back (std::move (out));
    }

    for (const auto& m : roll.markers)
        if (m.position >= from && m.position < to) result.markers.push_back (m);
    return result;
}

namespace
{
    contimbre::MappingOptions passOptions (int firstNumber)
    {
        contimbre::MappingOptions options;
        options.byNumber = true;
        options.firstNoteNumber = firstNumber;
        return options;
    }

    bool wholeRoll (double from, double to)     { return from <= 0.0 && to >= std::numeric_limits<double>::max(); }

    std::vector<contimbre::TimedMessage> programsAndGainsOf (const Roll& audibleRoll)
    {
        std::vector<contimbre::TimedMessage> kept;
        for (auto& m : contimbre::messagesForRoll (audibleRoll, {}, passOptions (1)))
            if (m.message.address == "program" || m.message.address == "gain") kept.push_back (std::move (m));
        return kept;
    }

    std::vector<contimbre::TimedMessage> passOf (const Roll& audibleRoll, const std::vector<contimbre::TimedMessage>* programsAndGains,
                                                 double from, double to, int firstNumber, int& numbersUsed)
    {
        const auto options = passOptions (firstNumber);
        auto messages = wholeRoll (from, to) ? contimbre::messagesForRoll (audibleRoll, {}, options)
                                             : contimbre::messagesForRoll (excerpt (audibleRoll, from, to), {}, options);
        numbersUsed = 0;
        for (const auto& m : messages)
            if (m.message.address == "ctnote") ++numbersUsed;

        if (from > 0.0)
        {
            // What every voice was last told before `from`, in a run from the start.
            auto before = contimbre::stateBefore (programsAndGains != nullptr ? *programsAndGains : programsAndGainsOf (audibleRoll), from);
            before.insert (before.end(), std::make_move_iterator (messages.begin()), std::make_move_iterator (messages.end()));
            messages = std::move (before);
        }
        return messages;
    }

    std::vector<SynthNote> synthNotesOf (const Roll& part, bool soundfont = false)
    {
        // Stage 4g.1: the sound. Slot 1 names the waveshape, slot 4 the filter; slots 3, 5 and 6 are curves, read
        // from 0 to 1 by the range the roll's table names for them.
        auto firstWord = [] (const Note& note, int number)
        {
            const auto* slot = note.slot (number);
            if (slot == nullptr) return juce::String();
            auto word = [] (const juce::String& text) { return text.trim().upToFirstOccurrenceOf (" ", false, false); };
            for (const auto& item : slot->content.items)
            {
                if (item.isSymbol()) return word (item.text);
                if (item.isList() && item.size() > 0 && item.items[0].isSymbol()) return word (item.items[0].text);
            }
            return juce::String();
        };
        auto curve = [&part] (const Note& note, int number, std::vector<SynthNote::LevelPoint>& into)
        {
            const auto* slot = note.slot (number);
            if (slot == nullptr) return;
            double low = 0.0, high = 1.0;
            if (! slots::rangeOf (part, number, low, high) || high <= low) { low = 0.0; high = 1.0; }
            for (const auto& p : pointsOf (slot->content)) into.push_back ({ p.x, juce::jlimit (0.0, 1.0, (p.y - low) / (high - low)), p.slope });
        };
        std::vector<SynthNote> notes;
        for (const auto& voice : part.voices)
            for (const auto& chord : voice.chords)
                for (const auto& note : chord.notes)
                {
                    if (note.duration <= 0.0) continue;
                    SynthNote n;
                    n.start = chord.onset;
                    n.end = chord.onset + note.duration;
                    n.cents = note.cents;
                    n.velocity = note.velocity;
                    if (note.breakpoints.size() >= 2)
                        for (const auto& b : note.breakpoints) n.glide.push_back ({ b.position, b.cents, b.slope });
                    if (const auto* slot = note.slot (2))
                        for (const auto& p : pointsOf (slot->content)) n.levels.push_back ({ p.x, p.y, p.slope });
                    n.filter = SynthNote::filterNamed (firstWord (note, 4));
                    n.elapsed = note.playElapsed;
                    if (note.playLevel > Note::noPlayLevel + 1.0) n.gain = std::pow (10.0, note.playLevel / 20.0);     // stage 7a: its instrument's level
                    if (soundfont)
                    {
                        // Stage 4g.2: the whole text of slot 1 names the soundfont and its preset; slot 3 is the voice's volume in dB.
                        n.soundfont = true;
                        if (const auto* slot = note.slot (1))
                        {
                            juce::StringArray words;
                            for (const auto& item : slot->content.items)
                                if (item.isSymbol()) words.add (item.text);
                                else if (item.isNumber()) words.add (juce::String (item.value));
                            n.sound = words.joinIntoString (" ").trim();
                        }
                        if (const auto* slot = note.slot (3))
                            for (const auto& p : pointsOf (slot->content)) n.volume.push_back ({ p.x, juce::jlimit (-60.0, 20.0, p.y), p.slope });
                    }
                    else
                    {
                        n.shape = SynthNote::shapeNamed (firstWord (note, 1));
                        curve (note, 3, n.morph);
                    }
                    if (n.filter != SynthNote::noFilter) { curve (note, 5, n.cutoff); curve (note, 6, n.resonance); }
                    notes.push_back (std::move (n));
                }
        std::stable_sort (notes.begin(), notes.end(), [] (const SynthNote& a, const SynthNote& b) { return a.start < b.start; });
        return notes;
    }
}

std::vector<contimbre::TimedMessage> messagesForPass (const Roll& roll, double from, double to, int firstNumber, int& numbersUsed, double gainStep)
{
    auto playing = audible (roll);
    gainInSteps (playing, gainStep);
    return passOf (playing, nullptr, from, to, firstNumber, numbersUsed);
}

std::vector<contimbre::TimedMessage> messagesForPass (const Roll& roll, const std::vector<VoiceEngine>& engines,
                                                     double from, double to, int firstNumber, int& numbersUsed, double gainStep)
{
    // Muted and solo are judged over the whole roll, whatever plays a voice.
    auto playing = forEngine (audible (roll), engines, VoiceEngine::conTimbre);
    gainInSteps (playing, gainStep);        // after forEngine: the gain is then in dB
    return passOf (playing, nullptr, from, to, firstNumber, numbersUsed);
}

std::vector<SynthNote> synthNotesForPass (const Roll& roll, const std::vector<VoiceEngine>& engines, double from, double to)
{
    const auto heard = audible (roll);
    const auto mine = forEngine (heard, engines, VoiceEngine::synth);
    auto notes = wholeRoll (from, to) ? synthNotesOf (mine) : synthNotesOf (excerpt (mine, from, to));
    bool anyFont = false;
    for (size_t v = 0; v < heard.voices.size() && v < engines.size(); ++v) anyFont = anyFont || (engines[v] == VoiceEngine::soundfont && ! heard.voices[v].chords.empty());
    if (anyFont)
    {
        const auto fonts = forEngine (heard, engines, VoiceEngine::soundfont);
        auto more = wholeRoll (from, to) ? synthNotesOf (fonts, true) : synthNotesOf (excerpt (fonts, from, to), true);
        for (auto& n : more) notes.push_back (std::move (n));
        std::stable_sort (notes.begin(), notes.end(), [] (const SynthNote& a, const SynthNote& b) { return a.start < b.start; });
    }
    return notes;
}

Prepared prepare (const Roll& roll, const std::vector<VoiceEngine>& engines, double gainStep)
{
    Prepared prepared;
    auto playing = audible (roll);
    prepared.conTimbre = forEngine (playing, engines, VoiceEngine::conTimbre);
    gainInSteps (prepared.conTimbre, gainStep);
    bool anyFont = false;
    for (size_t v = 0; v < playing.voices.size() && v < engines.size(); ++v) anyFont = anyFont || (engines[v] == VoiceEngine::soundfont && ! playing.voices[v].chords.empty());
    if (anyFont) prepared.soundfont = forEngine (playing, engines, VoiceEngine::soundfont);          // stage 4g.2
    bool anyMidi = false;
    for (size_t v = 0; v < playing.voices.size() && v < engines.size(); ++v) anyMidi = anyMidi || (engines[v] == VoiceEngine::midi && ! playing.voices[v].chords.empty());
    if (anyMidi) prepared.midi = forEngine (playing, engines, VoiceEngine::midi);                    // stage 8d
    bool anyOpen = false;
    for (size_t v = 0; v < playing.voices.size() && v < engines.size(); ++v) anyOpen = anyOpen || (engines[v] == VoiceEngine::open && ! playing.voices[v].chords.empty());
    prepared.markers = playing.markers;                                     // stage 15d
    std::stable_sort (prepared.markers.begin(), prepared.markers.end(), [] (const Marker& a, const Marker& b) { return a.position < b.position; });
    if (anyOpen)                                                            // stage 15c: as the roll keeps them, no engine's units
    {
        prepared.open.header = playing.header;
        prepared.open.slotInfo = playing.slotInfo;
        prepared.open.voices.reserve (playing.voices.size());
        for (size_t v = 0; v < playing.voices.size(); ++v)
            prepared.open.voices.push_back (v < engines.size() && engines[v] == VoiceEngine::open ? playing.voices[v] : playing.voices[v].withoutChords());
        markOpenCurves (prepared.open, engines);
    }
    for (size_t v = 0; v < playing.voices.size(); ++v)                      // what is left becomes the synth's roll, without another copy
        if ((v < engines.size() ? engines[v] : VoiceEngine::conTimbre) != VoiceEngine::synth)
            playing.voices[v].chords.clear();
    toEngineUnits (playing, false);         // stage 4g.1: the synth's level from 0 to 127, as on the unprepared way (it was left out here)
    carrySounds (playing, engines);         // stage 4g.2: a sound lasts
    prepared.synth = std::move (playing);
    prepared.programsAndGains = programsAndGainsOf (prepared.conTimbre);
    return prepared;
}

std::vector<contimbre::TimedMessage> messagesForPass (const Prepared& prepared, double from, double to, int firstNumber, int& numbersUsed)
{
    return passOf (prepared.conTimbre, &prepared.programsAndGains, from, to, firstNumber, numbersUsed);
}

std::vector<SynthNote> synthNotesForPass (const Prepared& prepared, double from, double to)
{
    auto notes = wholeRoll (from, to) ? synthNotesOf (prepared.synth) : synthNotesOf (excerpt (prepared.synth, from, to));
    if (! prepared.soundfont.voices.empty())
    {
        auto more = wholeRoll (from, to) ? synthNotesOf (prepared.soundfont, true) : synthNotesOf (excerpt (prepared.soundfont, from, to), true);
        for (auto& n : more) notes.push_back (std::move (n));
        std::stable_sort (notes.begin(), notes.end(), [] (const SynthNote& a, const SynthNote& b) { return a.start < b.start; });
    }
    return notes;
}

std::vector<int> soundingAt (const std::vector<contimbre::TimedMessage>& pass, double time)
{
    std::map<int, bool> on;
    for (const auto& m : pass)
    {
        if (m.time > time) break;
        if (m.message.address == "ctnote" && m.message.arguments.size() > 1)        on[m.message.arguments[1].integer] = true;
        else if (m.message.address == "ctnoteoff" && ! m.message.arguments.empty()) on.erase (m.message.arguments[0].integer);
    }
    std::vector<int> numbers;
    for (const auto& [number, sounding] : on)
        if (sounding) numbers.push_back (number);
    return numbers;
}

std::vector<OscMessage> noteOffsAt (const std::vector<contimbre::TimedMessage>& pass, double time)
{
    // By voice and pitch, as the ePlayer tells them apart: a second note-on of one pitch on one voice is the same note to it.
    std::map<std::pair<juce::String, float>, bool> on;
    for (const auto& m : pass)
    {
        if (m.time > time) break;
        if ((m.message.address != "noteon" && m.message.address != "noteoff") || m.message.arguments.size() < 2) continue;
        const std::pair<juce::String, float> key (m.message.arguments[0].text, (float) m.message.arguments[1].real);
        if (m.message.address == "noteon") on[key] = true;
        else on.erase (key);
    }
    std::vector<OscMessage> offs;
    for (const auto& [key, sounding] : on)
        if (sounding) offs.push_back (contimbre::noteOff (key.first, (double) key.second));
    return offs;
}

} // namespace maket::playing
