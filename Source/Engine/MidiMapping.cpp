// MidiMapping.cpp — see MidiMapping.h.

#include "MidiMapping.h"
#include "../Model/SlotPlan.h"
#include "../Notation/Glides.h"

#include <algorithm>
#include <cmath>
#include <tuple>

namespace maket::midi
{

juce::String ownPortName (int number)       { return "Maket " + juce::String (number); }

bool isOwnPort (const juce::String& name)
{
    for (int i = 1; i <= numOwnPorts; ++i)
        if (name == ownPortName (i)) return true;
    return false;
}

namespace { const char* const pluginPrefix = "plugin|"; }

juce::String pluginPort (const juce::String& instrument)        { return pluginPrefix + instrument.trim(); }
bool isPluginPort (const juce::String& port)                    { return port.startsWith (pluginPrefix); }
juce::String instrumentOfPluginPort (const juce::String& port)  { return isPluginPort (port) ? port.fromFirstOccurrenceOf (pluginPrefix, false, false) : juce::String(); }

int keyOf (double cents)
{
    return juce::jlimit (0, 127, (int) std::floor (cents / 100.0 + 0.5));
}

namespace
{
    std::vector<CurvePoint> pointsOf (const Llll& content, double low, double high)
    {
        std::vector<CurvePoint> points;
        if (high <= low) { low = 0.0; high = 1.0; }
        for (const auto& item : content.items)
            if (item.isList() && item.size() >= 2 && item[0].isNumber() && item[1].isNumber())
                points.push_back ({ item[0].value, juce::jlimit (0.0, 1.0, (item[1].value - low) / (high - low)),
                                    item.size() > 2 && item[2].isNumber() ? item[2].value : 0.0 });
        return points;
    }

    double curveAt (const std::vector<CurvePoint>& points, double ms)
    {
        if (points.empty()) return 0.0;
        const auto* before = &points.front();
        if (ms <= before->ms) return before->value;
        for (size_t i = 1; i < points.size(); ++i)
        {
            const auto& p = points[i];
            if (ms <= p.ms)
            {
                const double length = p.ms - before->ms;
                const double t = length > 0.0 ? (ms - before->ms) / length : 1.0;
                return before->value + (p.value - before->value) * notation::slopeCurve (t, p.slope);
            }
            before = &p;
        }
        return points.back().value;
    }

    int sevenBits (double value)        { return juce::jlimit (0, 127, (int) std::lround (value * 127.0)); }

    /** The part of a note that a pass plays. */
    struct Cut
    {
        const PlayNote* note = nullptr;
        double on = 0.0, off = 0.0;
    };

    std::vector<Cut> cutsOf (const std::vector<PlayNote>& notes, double from, double to)
    {
        std::vector<Cut> cuts;
        for (const auto& n : notes)
        {
            if (n.end <= from || n.start >= to || n.end <= n.start) continue;
            cuts.push_back ({ &n, std::max (n.start, from), std::min (n.end, to) });
        }
        // A key sounds once on a channel: a note that begins on it ends the one before.
        std::map<std::tuple<juce::String, int, int>, std::vector<size_t>> byKey;
        for (size_t i = 0; i < cuts.size(); ++i)
            byKey[std::make_tuple (cuts[i].note->port, cuts[i].note->channel, cuts[i].note->key)].push_back (i);
        for (auto& entry : byKey)
        {
            auto& same = entry.second;
            std::stable_sort (same.begin(), same.end(), [&cuts] (size_t a, size_t b) { return cuts[a].on < cuts[b].on; });
            for (size_t i = 0; i + 1 < same.size(); ++i)
                cuts[same[i]].off = std::min (cuts[same[i]].off, cuts[same[i + 1]].on);
        }
        return cuts;
    }
}

std::vector<PlayNote> notesOf (const Roll& roll)
{
    std::vector<PlayNote> notes;
    double low3 = 0.0, high3 = 1.0;
    if (! slots::rangeOf (roll, 3, low3, high3) || high3 <= low3) { low3 = 0.0; high3 = 1.0; }
    for (const auto& voice : roll.voices)
    {
        if (voice.playPort.isEmpty() || voice.playChannel < 1 || voice.playChannel > 16) continue;
        for (const auto& chord : voice.chords)
            for (const auto& note : chord.notes)
            {
                if (note.duration <= 0.0) continue;
                PlayNote n;
                n.start = chord.onset;
                n.end = chord.onset + note.duration;
                n.port = voice.playPort;
                n.channel = voice.playChannel;
                n.key = keyOf (note.cents);
                n.velocity = juce::jlimit (1, 127, note.velocity);
                if (const auto* slot = note.slot (2))
                    if (auto points = pointsOf (slot->content, 0.0, 127.0); ! points.empty()) n.curves.push_back ({ 1, std::move (points) });
                if (const auto* slot = note.slot (3))
                    if (auto points = pointsOf (slot->content, low3, high3); ! points.empty()) n.curves.push_back ({ 11, std::move (points) });
                notes.push_back (std::move (n));
            }
    }
    std::stable_sort (notes.begin(), notes.end(), [] (const PlayNote& a, const PlayNote& b) { return a.start < b.start; });
    return notes;
}

std::vector<TimedMidi> messagesForPass (const std::vector<PlayNote>& notes, double from, double to, double controllerStep)
{
    // At one moment: what ends first, then a curve's last value, then the controllers, then what begins, so that a
    // new note is struck with its curve's first value already there.
    enum Rank { offs = 0, lastValue, controllers, ons };
    struct Ranked { double time; int rank; TimedMidi midi; };
    std::vector<Ranked> all;
    const double step = std::max (1.0, controllerStep);

    for (const auto& cut : cutsOf (notes, from, to))
    {
        if (cut.off <= cut.on) continue;        // ended at once by a note on the same key
        const auto& n = *cut.note;
        all.push_back ({ cut.on, ons, { cut.on, n.port, juce::MidiMessage::noteOn (n.channel, n.key, (juce::uint8) n.velocity) } });
        all.push_back ({ cut.off, offs, { cut.off, n.port, juce::MidiMessage::noteOff (n.channel, n.key) } });
        for (const auto& curve : n.curves)
        {
            const auto value = [&] (double time) { return juce::MidiMessage::controllerEvent (n.channel, curve.controller, sevenBits (curveAt (curve.points, time - n.start))); };
            all.push_back ({ cut.on, controllers, { cut.on, n.port, value (cut.on) } });
            // Along the note, on a grid that starts at the note's own start (so a loop reads the same moments each time round).
            for (double k = std::floor ((cut.on - n.start) / step) + 1.0; n.start + k * step < cut.off; k += 1.0)
            {
                const double time = n.start + k * step;
                all.push_back ({ time, controllers, { time, n.port, value (time) } });
            }
            all.push_back ({ cut.off, lastValue, { cut.off, n.port, value (cut.off) } });
        }
    }
    std::stable_sort (all.begin(), all.end(), [] (const Ranked& a, const Ranked& b)
    {
        if (a.time < b.time) return true;
        if (b.time < a.time) return false;
        return a.rank < b.rank;
    });

    // A controller is sent only when its value changes.
    std::vector<TimedMidi> messages;
    messages.reserve (all.size());
    std::map<std::tuple<juce::String, int, int>, int> last;
    for (auto& ranked : all)
    {
        const auto& m = ranked.midi.message;
        if (m.isController())
        {
            const auto key = std::make_tuple (ranked.midi.port, m.getChannel(), m.getControllerNumber());
            const auto found = last.find (key);
            if (found != last.end() && found->second == m.getControllerValue()) continue;
            last[key] = m.getControllerValue();
        }
        messages.push_back (std::move (ranked.midi));
    }
    return messages;
}

std::vector<TimedMidi> noteOffsAt (const std::vector<PlayNote>& notes, double from, double to, double time)
{
    std::vector<TimedMidi> messages;
    for (const auto& cut : cutsOf (notes, from, to))
        if (cut.on <= time && time < cut.off)
            messages.push_back ({ time, cut.note->port, juce::MidiMessage::noteOff (cut.note->channel, cut.note->key) });
    return messages;
}

std::vector<TimedMidi> allNotesOff (const std::vector<PlayNote>& notes)
{
    std::vector<TimedMidi> messages;
    std::vector<std::pair<juce::String, int>> seen;
    for (const auto& n : notes)
    {
        const auto where = std::make_pair (n.port, n.channel);
        if (std::find (seen.begin(), seen.end(), where) != seen.end()) continue;
        seen.push_back (where);
        messages.push_back ({ 0.0, n.port, juce::MidiMessage::allNotesOff (n.channel) });
    }
    return messages;
}

juce::String inWords (const juce::MidiMessage& m)
{
    const auto channel = " ch " + juce::String (m.getChannel());
    if (m.isNoteOn())           return "note on " + juce::String (m.getNoteNumber()) + " " + juce::String ((int) m.getVelocity()) + channel;
    if (m.isNoteOff())          return "note off " + juce::String (m.getNoteNumber()) + channel;
    if (m.isAllNotesOff())      return "all notes off" + channel;
    if (m.isController())       return "cc " + juce::String (m.getControllerNumber()) + " " + juce::String (m.getControllerValue()) + channel;
    return m.getDescription();
}

} // namespace maket::midi
