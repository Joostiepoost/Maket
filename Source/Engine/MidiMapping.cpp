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

PlayRoute ruleFor (int slot)
{
    PlayRoute rule;
    rule.slot = slot;
    if (slot == 2)      { rule.kind = PlayRoute::controller; rule.number = 1; }
    else if (slot == 3) { rule.kind = PlayRoute::controller; rule.number = 11; }
    return rule;
}

std::vector<PlayRoute> routesWith (const std::vector<PlayRoute>& set)
{
    std::vector<PlayRoute> all { ruleFor (2), ruleFor (3) };
    for (const auto& one : set)
    {
        bool replaced = false;
        for (auto& had : all)
            if (had.slot == one.slot) { had = one; replaced = true; }
        if (! replaced) all.push_back (one);
    }
    std::stable_sort (all.begin(), all.end(), [] (const PlayRoute& a, const PlayRoute& b) { return a.slot < b.slot; });
    return all;
}

bool isReservedController (int number)
{
    return number == 6 || number == 38 || (number >= 96 && number <= 101) || number >= 120 || number < 0;
}

std::vector<SoundCommand> commandsFrom (const juce::String& text, juce::String* why)
{
    const auto fail = [why] (const juce::String& said) { if (why != nullptr) *why = said; return std::vector<SoundCommand>(); };
    std::vector<SoundCommand> commands;
    juce::StringArray parts;
    parts.addTokens (text, ",", "");
    for (auto part : parts)
    {
        juce::StringArray words;
        words.addTokens (part.trim(), " \t", "");
        words.removeEmptyStrings();
        if (words.isEmpty()) continue;
        for (int i = 0; i < words.size();)
        {
            const auto word = words[i].toLowerCase();
            // The numbers that follow the word.
            std::vector<int> numbers;
            int next = i + 1;
            while (next < words.size() && words[next].containsOnly ("0123456789") && words[next].length() <= 3) numbers.push_back (words[next++].getIntValue());
            for (int n : numbers)
                if (n > 127) return fail ("\"" + part.trim() + "\": a number here is from 0 to 127.");
            SoundCommand c;
            if (word == "key")
            {
                if (numbers.empty() || numbers.size() > 2) return fail ("A keyswitch is \"key\" and the key's MIDI note number, such as key 24; a velocity may follow.");
                c.kind = SoundCommand::key; c.a = numbers[0]; c.b = numbers.size() > 1 ? juce::jmax (1, numbers[1]) : 100;
            }
            else if (word == "program")
            {
                if (numbers.size() != 1) return fail ("A program change is \"program\" and its number, 0 to 127.");
                c.kind = SoundCommand::program; c.a = numbers[0];
            }
            else if (word == "bank")
            {
                if (numbers.empty() || numbers.size() > 2) return fail ("A bank is \"bank\" and one or two numbers (controllers 0 and 32).");
                c.kind = SoundCommand::bank; c.a = numbers[0]; c.b = numbers.size() > 1 ? numbers[1] : -1;
            }
            else if (word == "cc")
            {
                if (numbers.size() != 2) return fail ("A controller is \"cc\", its number and its value, such as cc 32 5.");
                if (numbers[0] >= 120) return fail ("Controllers 120 to 127 are the channel's own commands.");
                c.kind = SoundCommand::controller; c.a = numbers[0]; c.b = numbers[1];
            }
            else
                return fail ("\"" + words[i] + "\" is not key, program, bank or cc.");
            commands.push_back (c);
            i = next;
        }
    }
    if (commands.empty()) return fail ("Nothing to send: key 24, program 12, bank 0 3 program 12, cc 32 5, with commas between.");
    return commands;
}

juce::String wordsOf (const Llll& content)
{
    switch (content.kind)
    {
        case Llll::Kind::symbol:    return content.text.trim();
        case Llll::Kind::integer:   return juce::String (content.num);
        case Llll::Kind::list:
        {
            juce::StringArray words;
            for (const auto& item : content.items)
                if (const auto word = wordsOf (item); word.isNotEmpty()) words.add (word);
            return words.joinIntoString (" ");
        }
        case Llll::Kind::real:
        case Llll::Kind::rational:
        case Llll::Kind::pitch:
        default:                    return content.spelling.isNotEmpty() ? content.spelling.trim() : juce::String (content.value);
    }
}

juce::String soundFor (const juce::String& words, const PlaySounds& sounds)
{
    const auto wanted = words.trim();
    if (wanted.isEmpty()) return {};
    for (const auto& entry : sounds.list)
        if (entry.first.trim().equalsIgnoreCase (wanted)) return commandsFrom (entry.second).empty() ? juce::String() : entry.second.trim();
    return commandsFrom (wanted).empty() ? juce::String() : wanted;
}

int bendValue (double cents, double rangeInSemitones)
{
    const double range = std::max (0.01, rangeInSemitones) * 100.0;
    return juce::jlimit (0, 16383, 8192 + (int) std::lround (cents / range * 8192.0));
}

juce::String deviationsText (const std::vector<double>& deviations)
{
    juce::StringArray words;
    for (double d : deviations)
    {
        auto word = juce::String (d, 2);
        if (word.containsChar ('.'))
        {
            while (word.endsWithChar ('0')) word = word.dropLastCharacters (1);
            if (word.endsWithChar ('.')) word = word.dropLastCharacters (1);
        }
        words.add (word == "-0" ? juce::String ("0") : word);
    }
    return words.joinIntoString (" ");
}

std::vector<double> deviationsFromText (const juce::String& text)
{
    std::vector<double> deviations;
    juce::StringArray words;
    words.addTokens (text, " ,;\t\n", "");
    words.removeEmptyStrings();
    for (const auto& word : words)
    {
        if (! word.containsOnly ("+-0123456789.") || ! word.containsAnyOf ("0123456789")) return {};
        const double value = word.getDoubleValue();
        if (value < -1200.0 || value > 1200.0) return {};
        deviations.push_back (value);
    }
    if (deviations.size() > 16) return {};
    return deviations;
}

std::vector<double> evenDeviations (int channels)
{
    std::vector<double> deviations;
    const int n = juce::jlimit (1, 16, channels);
    for (int i = 0; i < n; ++i) deviations.push_back (100.0 * i / n);
    return deviations;
}

namespace
{
    const char* const sharesBend = "shares its channel's bend with another note";
    const char* const glideTooWide = "glide wider than the bend range";
    const char* const noSuchChannel = "no channel with this deviation";
    const char* const glideOnFixed = "a glide is not played on fixed channels";
    const char* const noFreeChannel = "no free channel for this deviation";
    const char* const noFreeForGlide = "no free channel for this glide";
    const char* const moreThanChannels = "more notes at once than channels";

    /** Stage 8b.2: a row of channels that the notes of one instrument share. */
    struct Row
    {
        juce::String port;
        int channel = 1;
        PlayPitch pitch;
    };

    /** The ranges the curves of a roll are read by. */
    struct Ranges
    {
        double low3 = 0.0, high3 = 1.0;
        explicit Ranges (const Roll& roll)
        {
            if (! slots::rangeOf (roll, 3, low3, high3) || high3 <= low3) { low3 = 0.0; high3 = 1.0; }
        }
    };

    /** The pitches a note passes through, in cents: its own, and each point of its glide. */
    bool glides (const Note& note)
    {
        for (const auto& point : note.breakpoints)
            if (std::abs (point.cents) > 0.001) return true;
        return false;
    }

    /** Way 2: the key and the bend of a note on one channel. A glide becomes a bend that moves; where it does not
        fit the bend range from the note's own key, a key between its start and its end is played (Joost, 14 Dec 2026),
        and where even that does not fit the bend stops at the range. */
    void bendOnOneChannel (PlayNote& n, const Note& note, const PlayPitch& pitch)
    {
        const double range = std::max (0.01, pitch.bendRange) * 100.0;
        n.hasBend = true;
        n.key = keyOf (note.cents);
        if (! glides (note))
        {
            n.bend = note.cents - n.key * 100.0;
            return;
        }
        double low = note.cents, high = note.cents;
        for (const auto& point : note.breakpoints)
        {
            low = std::min (low, note.cents + point.cents);
            high = std::max (high, note.cents + point.cents);
        }
        if (low < n.key * 100.0 - range || high > n.key * 100.0 + range)
        {
            const int lowest = (int) std::ceil ((high - range) / 100.0 - 1.0e-9), highest = (int) std::floor ((low + range) / 100.0 + 1.0e-9);
            if (lowest <= highest) n.key = juce::jlimit (0, 127, juce::jlimit (lowest, highest, n.key));
            else                   n.remark = glideTooWide;
        }
        const double centre = n.key * 100.0;
        const auto within = [range] (double cents) { return juce::jlimit (-range, range, cents); };
        n.bend = within (note.cents - centre);
        // The line starts at the head; a first point that is not at the head is led to as bach draws it.
        if (note.breakpoints.empty() || note.breakpoints.front().position > 0.0) n.bendCurve.push_back ({ 0.0, n.bend, 0.0 });
        for (const auto& point : note.breakpoints)
            n.bendCurve.push_back ({ juce::jlimit (0.0, 1.0, point.position) * note.duration, within (note.cents + point.cents - centre), point.slope });
        n.bend = n.bendCurve.front().value;
    }

    /** Way 4: the channel of the row whose deviation fits the note, and the key there. */
    void onFixedChannel (PlayNote& n, const Note& note, const PlayPitch& pitch, int firstChannel)
    {
        const auto deviations = pitch.deviations.empty() ? std::vector<double> { 0.0 } : pitch.deviations;
        int best = 0, bestKey = keyOf (note.cents);
        double bestError = 1.0e9;
        for (size_t i = 0; i < deviations.size(); ++i)
        {
            if (firstChannel + (int) i > 16) break;
            const int key = keyOf (note.cents - deviations[i]);
            const double error = std::abs (note.cents - (key * 100.0 + deviations[i]));
            if (error < bestError - 1.0e-6) { best = (int) i; bestKey = key; bestError = error; }
        }
        n.channel = firstChannel + best;
        n.key = bestKey;
        if (glides (note))          n.remark = glideOnFixed;
        else if (bestError > 0.5)   n.remark = noSuchChannel;
    }

    /** Way 5: the bend as it is written in a lane, whose middle is no bend and whose top and bottom are the bend range. */
    void bendFromLane (PlayNote& n, const Note& note, const PlayPitch& pitch, const Roll& roll)
    {
        n.hasBend = true;
        n.key = keyOf (note.cents);
        const auto* slot = note.slot (pitch.lane);
        if (slot == nullptr) return;
        double low = 0.0, high = 1.0;
        if (! slots::rangeOf (roll, pitch.lane, low, high) || high <= low) { low = 0.0; high = 1.0; }
        const double range = std::max (0.01, pitch.bendRange) * 100.0;
        auto points = pointsOf (slot->content, low, high);
        for (auto& point : points) point.value = (point.value - 0.5) * 2.0 * range;
        if (points.empty()) return;
        n.bend = points.front().value;
        if (points.size() > 1) n.bendCurve = std::move (points);
    }

    /** The notes of one voice, by its destination. */
    void addNotesOf (std::vector<PlayNote>& notes, std::vector<Row>& rows, const Roll& roll, int v, const juce::String& port, int channel, const PlayPitch& pitch,
                     const std::vector<PlayRoute>& routesSet, const PlaySounds& sounds, const Ranges& ranges)
    {
        const auto& voice = roll.voices[(size_t) v];
        // Stage 8c.1: where each curve slot goes, and the range its curve is read by. (The lane of the bend by hand is the bend.)
        struct Routed { PlayRoute route; double low = 0.0, high = 1.0; };
        std::vector<Routed> routed;
        for (const auto& route : routesWith (routesSet))
        {
            if (route.kind == PlayRoute::nothing || (pitch.way == PlayPitch::fromLane && pitch.lane == route.slot)) continue;
            Routed one { route, 0.0, 1.0 };
            if (route.slot == 2)        one.high = 127.0;
            else if (route.slot == 3)   { one.low = ranges.low3; one.high = ranges.high3; }
            else if (! slots::rangeOf (roll, route.slot, one.low, one.high) || one.high <= one.low) { one.low = 0.0; one.high = 1.0; }
            routed.push_back (one);
        }
        // Stage 8b.2: every voice of one instrument shares its row.
        int row = -1;
        if (pitch.way == PlayPitch::perDeviation)
        {
            for (size_t i = 0; i < rows.size() && row < 0; ++i)
                if (rows[i].port == port && rows[i].channel == channel && rows[i].pitch == pitch) row = (int) i;
            if (row < 0) { rows.push_back ({ port, channel, pitch }); row = (int) rows.size() - 1; }
        }
        for (size_t c = 0; c < voice.chords.size(); ++c)
        {
            const auto& chord = voice.chords[c];
            for (size_t i = 0; i < chord.notes.size(); ++i)
            {
                const auto& note = chord.notes[i];
                if (note.duration <= 0.0) continue;
                PlayNote n;
                n.voice = v; n.chord = (int) c; n.note = (int) i;
                n.start = chord.onset;
                n.end = chord.onset + note.duration;
                n.port = port;
                n.channel = channel;
                n.key = keyOf (note.cents);
                n.velocity = juce::jlimit (1, 127, note.velocity);
                n.bendRange = pitch.bendRange;
                n.lead = std::max (0.0, pitch.lead);
                n.way = pitch.way;
                n.row = row;
                // Stage 8c.2: what its own slot 1 sends (what holds for a note without one follows in `holdSounds`).
                n.rowChannel = channel;
                n.rowCount = pitch.numChannels();
                n.rowFirstOnly = pitch.way == PlayPitch::perDeviation && pitch.mpe && pitch.numChannels() > 1;
                n.soundLead = std::max (0.0, sounds.lead);
                juce::String unknown;
                if (const auto* slot = note.slot (1))
                    if (const auto words = wordsOf (slot->content); words.isNotEmpty())
                    {
                        n.sound = soundFor (words, sounds);
                        if (n.sound.isEmpty()) unknown = "slot 1: nothing is known as \"" + words + "\"";
                    }
                if (pitch.way == PlayPitch::oneChannel || pitch.way == PlayPitch::perDeviation) bendOnOneChannel (n, note, pitch);     // (perDeviation: its channel follows, in `intoRows`)
                else if (pitch.way == PlayPitch::fixedChannels) onFixedChannel (n, note, pitch, channel);
                else if (pitch.way == PlayPitch::fromLane)      bendFromLane (n, note, pitch, roll);
                for (const auto& one : routed)
                    if (const auto* slot = note.slot (one.route.slot))
                        if (auto points = pointsOf (slot->content, one.low, one.high); ! points.empty())
                        {
                            // The curve's bottom and top become the route's "from" and "to" (of 127; for a dial of 100).
                            const bool toDial = one.route.kind == PlayRoute::dial;
                            if (toDial && (! isPluginPort (port) || one.route.dialId.isEmpty())) continue;       // only a plugin has dials
                            for (auto& point : points) point.value = juce::jlimit (0.0, 1.0, (one.route.from + point.value * (one.route.to - one.route.from)) / (toDial ? 100.0 : 127.0));
                            n.curves.push_back ({ one.route.kind == PlayRoute::pressure ? pressureCurve : one.route.number, std::move (points), toDial ? one.route.dialId : juce::String() });
                        }
                if (n.remark.isEmpty()) n.remark = unknown;
                notes.push_back (std::move (n));
            }
        }
    }

    /** Stage 8c.2: what slot 1 said lasts until a later note says something else, on all the voices of an instrument. */
    void holdSounds (std::vector<PlayNote>& notes)
    {
        std::map<std::pair<juce::String, int>, juce::String> holding;
        for (auto& n : notes)
        {
            auto& now = holding[{ n.port, n.rowChannel }];
            if (n.sound.isNotEmpty()) now = n.sound;
            else                      n.sound = now;
        }
    }

    /** Stage 8b.2, way 3: every note of a row finds its channel, in the order the notes begin.
          - A note that does not glide goes to a channel that is bent so that a key there gives its pitch, sounding or
            not, as long as no gliding note has that channel to itself. Then no bend is needed.
          - Else, and always for a gliding note, to a silent channel: the one that has been silent longest, so that
            a tail still ringing is not bent. It is bent first; a gliding note keeps it to itself until it ends.
          - Else it plays on the channel whose bend is nearest to what it needs, without its glide, and says why.
        By the rules of MPE the row's first channel carries no notes and every note is alone on its channel. */
    void intoRows (std::vector<PlayNote>& notes, const std::vector<Row>& rows)
    {
        struct Channel
        {
            bool bent = false;
            double bend = 0.0;              // cents, as it stands after the last note there
            double busyUntil = -1.0e18;     // the end of the last note that sounds there
            double aloneUntil = -1.0e18;    // a gliding note (or, with MPE, any note) has it to itself until then
        };
        std::vector<std::vector<Channel>> all;
        for (const auto& row : rows) all.emplace_back ((size_t) row.pitch.numChannels());

        for (auto& n : notes)
        {
            if (n.row < 0 || n.row >= (int) rows.size()) continue;
            const auto& row = rows[(size_t) n.row];
            auto& channels = all[(size_t) n.row];
            const bool mpe = row.pitch.mpe && channels.size() > 1;
            const size_t first = mpe ? 1 : 0;
            const bool moves = ! n.bendCurve.empty();
            const double pitch = n.key * 100.0 + n.bend;        // where the note begins
            const auto place = [&] (size_t index) { n.channel = juce::jlimit (1, 16, row.channel + (int) index); };

            int chosen = -1;
            if (! moves && ! mpe)
                for (size_t i = first; i < channels.size() && chosen < 0; ++i)
                {
                    const auto& c = channels[i];
                    if (! c.bent || c.aloneUntil > n.start + 1.0e-6) continue;
                    const int key = keyOf (pitch - c.bend);
                    if (std::abs (pitch - (key * 100.0 + c.bend)) <= 0.5) { chosen = (int) i; n.key = key; n.bend = c.bend; }
                }
            if (chosen < 0)
            {
                for (size_t i = first; i < channels.size(); ++i)
                    if (channels[i].busyUntil <= n.start + 1.0e-6 && (chosen < 0 || channels[i].busyUntil < channels[(size_t) chosen].busyUntil - 1.0e-6))
                        chosen = (int) i;
                if (chosen >= 0)
                {
                    auto& c = channels[(size_t) chosen];
                    c.bent = true;
                    c.bend = moves ? n.bendCurve.back().value : n.bend;
                    if (moves || mpe) c.aloneUntil = n.end;
                }
            }
            if (chosen >= 0)
            {
                auto& c = channels[(size_t) chosen];
                c.busyUntil = std::max (c.busyUntil, n.end);
                place ((size_t) chosen);
                continue;
            }

            // No channel: the nearest one, as it is bent. (One that a gliding note has to itself only when there is no other.)
            double nearest = 1.0e18;
            for (int pass = 0; pass < 2 && chosen < 0; ++pass)
                for (size_t i = first; i < channels.size(); ++i)
                {
                    const auto& c = channels[i];
                    if (pass == 0 && ! mpe && c.aloneUntil > n.start + 1.0e-6) continue;
                    const int key = keyOf (pitch - c.bend);
                    const double error = std::abs (pitch - (key * 100.0 + c.bend));
                    if (error < nearest - 1.0e-6) { nearest = error; chosen = (int) i; }
                }
            if (chosen < 0) chosen = (int) first;
            auto& c = channels[(size_t) chosen];
            n.key = keyOf (pitch - c.bend);
            n.hasBend = false;
            n.bend = 0.0;
            n.bendCurve.clear();
            n.remark = moves ? noFreeForGlide : mpe ? moreThanChannels : noFreeChannel;
            c.busyUntil = std::max (c.busyUntil, n.end);
            place ((size_t) chosen);
        }
    }

    /** Way 2: notes that sound together on a channel share its bend. The note that was there first is bent to the
        newer one's; the newer one too when the first glides on, or when they begin together. */
    void markSharedBends (std::vector<PlayNote>& notes)
    {
        std::vector<size_t> sounding;
        for (size_t b = 0; b < notes.size(); ++b)
        {
            auto& newer = notes[b];
            if (! newer.hasBend || newer.way != PlayPitch::oneChannel) continue;       // (by hand, nothing is marked; in a row, a channel's notes agree)
            sounding.erase (std::remove_if (sounding.begin(), sounding.end(), [&] (size_t a) { return notes[a].end <= newer.start + 1.0e-6; }), sounding.end());
            for (size_t a : sounding)
            {
                auto& first = notes[a];
                if (first.port != newer.port || first.channel != newer.channel) continue;
                const bool firstMoves = ! first.bendCurve.empty(), newerMoves = ! newer.bendCurve.empty();
                const double firstNow = firstMoves ? curveAt (first.bendCurve, newer.start - first.start) : first.bend;
                if (! firstMoves && ! newerMoves && std::abs (firstNow - newer.bend) <= 0.5) continue;
                if (first.remark.isEmpty()) first.remark = sharesBend;
                if ((firstMoves || std::abs (first.start - newer.start) <= 1.0e-6) && newer.remark.isEmpty()) newer.remark = sharesBend;
            }
            sounding.push_back (b);
        }
    }

    void inOrder (std::vector<PlayNote>& notes)
    {
        std::stable_sort (notes.begin(), notes.end(), [] (const PlayNote& a, const PlayNote& b) { return a.start < b.start; });
    }
}

std::vector<PlayNote> notesOf (const Roll& roll)
{
    std::vector<PlayNote> notes;
    std::vector<Row> rows;
    const Ranges ranges (roll);
    for (size_t v = 0; v < roll.voices.size(); ++v)
    {
        const auto& voice = roll.voices[v];
        if (voice.playPort.isEmpty() || voice.playChannel < 1 || voice.playChannel > 16) continue;
        addNotesOf (notes, rows, roll, (int) v, voice.playPort, voice.playChannel, voice.playPitch, voice.playRoutes, voice.playSounds, ranges);
    }
    inOrder (notes);
    holdSounds (notes);
    intoRows (notes, rows);
    markSharedBends (notes);
    return notes;
}

std::vector<Remark> remarksOf (const Roll& roll, const Destinations& byInstrument)
{
    std::vector<PlayNote> notes;
    std::vector<Row> rows;
    const Ranges ranges (roll);
    const auto engines = slots::enginesOf (roll);
    for (size_t v = 0; v < roll.voices.size() && v < engines.size(); ++v)
    {
        if (engines[v] != playing::VoiceEngine::midi) continue;
        const auto found = byInstrument.find (roll.voices[v].playsOn());
        if (found == byInstrument.end() || ! found->second.isSet()) continue;
        addNotesOf (notes, rows, roll, (int) v, found->second.port, found->second.channel, found->second.pitch, found->second.routes, found->second.sounds, ranges);
    }
    inOrder (notes);
    intoRows (notes, rows);
    markSharedBends (notes);
    std::vector<Remark> remarks;
    for (const auto& n : notes)
        if (n.remark.isNotEmpty()) remarks.push_back ({ n.voice, n.chord, n.note, n.remark });
    return remarks;
}

std::vector<TimedMidi> noBendOn (const Destination& to)
{
    std::vector<TimedMidi> messages;
    if (! to.isSet()) return messages;
    for (int channel = to.channel; channel < to.channel + to.pitch.numChannels() && channel <= 16; ++channel)
        messages.push_back ({ 0.0, to.port, juce::MidiMessage::pitchWheel (channel, 8192) });
    return messages;
}

std::vector<TimedMidi> setupOf (const Roll& roll)
{
    std::vector<TimedMidi> messages;
    std::vector<std::pair<juce::String, int>> done;
    const auto fresh = [&done] (const juce::String& port, int channel)
    {
        const auto where = std::make_pair (port, channel);
        if (channel < 1 || channel > 16 || std::find (done.begin(), done.end(), where) != done.end()) return false;
        done.push_back (where);
        return true;
    };
    for (const auto& voice : roll.voices)
    {
        if (voice.playPort.isEmpty() || voice.playChannel < 1 || voice.playChannel > 16 || voice.numNotes() == 0) continue;
        const auto& pitch = voice.playPitch;
        const bool mpe = pitch.way == PlayPitch::perDeviation && pitch.mpe && pitch.numChannels() > 1;
        for (int i = 0; i < pitch.numChannels(); ++i)
        {
            const int channel = voice.playChannel + i;
            if (! fresh (voice.playPort, channel)) continue;
            const auto send = [&] (const juce::MidiMessage& m) { messages.push_back ({ 0.0, voice.playPort, m }); };
            if (mpe && i == 0)
            {
                // Stage 8b.2: the row's first channel says how many channels for notes follow it (MPE's registered
                // parameter 6); it carries no notes, so it gets no bend range of its own.
                if (pitch.sendBendRange)
                {
                    send (juce::MidiMessage::controllerEvent (channel, 101, 0));
                    send (juce::MidiMessage::controllerEvent (channel, 100, 6));
                    send (juce::MidiMessage::controllerEvent (channel, 6, juce::jlimit (1, 15, pitch.numChannels() - 1)));
                    send (juce::MidiMessage::controllerEvent (channel, 101, 127));
                    send (juce::MidiMessage::controllerEvent (channel, 100, 127));
                }
                continue;
            }
            if (pitch.way != PlayPitch::nearestKey && pitch.sendBendRange)
            {
                // The registered parameter 0: the bend range, in semitones and cents; then no parameter chosen.
                const double range = juce::jlimit (0.0, 96.0, pitch.bendRange);
                const int semitones = (int) std::floor (range + 1.0e-9), cents = juce::jlimit (0, 99, (int) std::lround ((range - semitones) * 100.0));
                send (juce::MidiMessage::controllerEvent (channel, 101, 0));
                send (juce::MidiMessage::controllerEvent (channel, 100, 0));
                send (juce::MidiMessage::controllerEvent (channel, 6, semitones));
                send (juce::MidiMessage::controllerEvent (channel, 38, cents));
                send (juce::MidiMessage::controllerEvent (channel, 101, 127));
                send (juce::MidiMessage::controllerEvent (channel, 100, 127));
            }
            if (pitch.way == PlayPitch::fixedChannels && pitch.sendFixedBends && (size_t) i < pitch.deviations.size())
                send (juce::MidiMessage::pitchWheel (channel, bendValue (pitch.deviations[(size_t) i], pitch.bendRange)));
        }
    }
    return messages;
}

std::vector<TimedMidi> messagesForPass (const std::vector<PlayNote>& notes, double from, double to, double controllerStep)
{
    // At one moment: what ends first, then a curve's last value, then the controllers, then what begins, so that a
    // new note is struck with its curve's first value already there.
    // A bend goes just before its note, or `lead` ms ahead of it (never before the pass begins).
    // Stage 8c.2: what slot 1 sends goes before the bend, `soundLead` ms ahead of the note; a keyswitch is let go half-way.
    enum Rank { offs = 0, lastValue, controllers, switches, switchOffs, bends, ons };
    std::map<std::pair<juce::String, int>, juce::String> soundSent;
    struct Ranked { double time; int rank; TimedMidi midi; };
    std::vector<Ranked> all;
    const double step = std::max (1.0, controllerStep);

    for (const auto& cut : cutsOf (notes, from, to))
    {
        if (cut.off <= cut.on) continue;        // ended at once by a note on the same key
        const auto& n = *cut.note;
        if (n.sound.isNotEmpty())
            if (auto& sent = soundSent[{ n.port, n.rowChannel }]; sent != n.sound)
            {
                // What holds at this note has not been sent in this pass yet: at the pass's start that is what was said last before it.
                sent = n.sound;
                const double ahead = std::max (from, cut.on - n.soundLead), letGo = std::max (ahead, cut.on - 0.5 * n.soundLead);
                const int last = n.rowFirstOnly ? n.rowChannel : juce::jmin (16, n.rowChannel + n.rowCount - 1);
                for (const auto& command : commandsFrom (n.sound))
                    for (int channel = n.rowChannel; channel <= last; ++channel)
                    {
                        const auto send = [&] (double time, int rank, const juce::MidiMessage& m) { all.push_back ({ time, rank, { time, n.port, m } }); };
                        if (command.kind == SoundCommand::key)
                        {
                            send (ahead, switches, juce::MidiMessage::noteOn (channel, command.a, (juce::uint8) juce::jlimit (1, 127, command.b)));
                            send (letGo, switchOffs, juce::MidiMessage::noteOff (channel, command.a));
                        }
                        else if (command.kind == SoundCommand::program)     send (ahead, switches, juce::MidiMessage::programChange (channel, command.a));
                        else if (command.kind == SoundCommand::controller)  send (ahead, switches, juce::MidiMessage::controllerEvent (channel, command.a, command.b));
                        else if (command.kind == SoundCommand::bank)
                        {
                            send (ahead, switches, juce::MidiMessage::controllerEvent (channel, 0, command.a));
                            if (command.b >= 0) send (ahead, switches, juce::MidiMessage::controllerEvent (channel, 32, command.b));
                        }
                    }
            }
        all.push_back ({ cut.on, ons, { cut.on, n.port, juce::MidiMessage::noteOn (n.channel, n.key, (juce::uint8) n.velocity) } });
        all.push_back ({ cut.off, offs, { cut.off, n.port, juce::MidiMessage::noteOff (n.channel, n.key) } });
        for (const auto& curve : n.curves)
        {
            if (curve.dial.isNotEmpty())
            {
                // Stage 8c.3: a dial of the plugin, on the same grid, as a part of its travel.
                const auto turned = [&] (double time)
                {
                    TimedMidi m;
                    m.time = time;
                    m.port = n.port;
                    m.dial = curve.dial;
                    m.value = juce::jlimit (0.0, 1.0, curveAt (curve.points, time - n.start));
                    return m;
                };
                all.push_back ({ cut.on, controllers, turned (cut.on) });
                if (curve.points.size() > 1)
                {
                    for (double k = std::floor ((cut.on - n.start) / step) + 1.0; n.start + k * step < cut.off; k += 1.0)
                        all.push_back ({ n.start + k * step, controllers, turned (n.start + k * step) });
                    all.push_back ({ cut.off, lastValue, turned (cut.off) });
                }
                continue;
            }
            const auto value = [&] (double time)
            {
                const int seven = sevenBits (curveAt (curve.points, time - n.start));
                return curve.controller == pressureCurve ? juce::MidiMessage::channelPressureChange (n.channel, seven) : juce::MidiMessage::controllerEvent (n.channel, curve.controller, seven);
            };
            all.push_back ({ cut.on, controllers, { cut.on, n.port, value (cut.on) } });
            // Along the note, on a grid that starts at the note's own start (so a loop reads the same moments each time round).
            for (double k = std::floor ((cut.on - n.start) / step) + 1.0; n.start + k * step < cut.off; k += 1.0)
            {
                const double time = n.start + k * step;
                all.push_back ({ time, controllers, { time, n.port, value (time) } });
            }
            all.push_back ({ cut.off, lastValue, { cut.off, n.port, value (cut.off) } });
        }
        if (n.hasBend)
        {
            const auto value = [&] (double time)
            {
                const double cents = n.bendCurve.empty() ? n.bend : curveAt (n.bendCurve, time - n.start);
                return juce::MidiMessage::pitchWheel (n.channel, bendValue (cents, n.bendRange));
            };
            const double ahead = std::max (from, cut.on - n.lead);
            all.push_back ({ ahead, bends, { ahead, n.port, value (cut.on) } });
            if (! n.bendCurve.empty())
            {
                for (double k = std::floor ((cut.on - n.start) / bendStep) + 1.0; n.start + k * bendStep < cut.off; k += 1.0)
                {
                    const double time = n.start + k * bendStep;
                    all.push_back ({ time, bends, { time, n.port, value (time) } });
                }
                all.push_back ({ cut.off, lastValue, { cut.off, n.port, value (cut.off) } });
            }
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
    std::map<std::pair<juce::String, juce::String>, int> dialsLast;
    for (auto& ranked : all)
    {
        if (ranked.midi.isDial())       // (stage 8c.3: a dial only when it moves, counted in thousandths of its travel)
        {
            const int thousandths = (int) std::lround (ranked.midi.value * 1000.0);
            const auto found = dialsLast.find ({ ranked.midi.port, ranked.midi.dial });
            if (found != dialsLast.end() && found->second == thousandths) continue;
            dialsLast[{ ranked.midi.port, ranked.midi.dial }] = thousandths;
            messages.push_back (std::move (ranked.midi));
            continue;
        }
        const auto& m = ranked.midi.message;
        if (m.isController())
        {
            const auto key = std::make_tuple (ranked.midi.port, m.getChannel(), m.getControllerNumber());
            const auto found = last.find (key);
            if (found != last.end() && found->second == m.getControllerValue()) continue;
            last[key] = m.getControllerValue();
        }
        else if (m.isChannelPressure())     // (stage 8c.1: the same for the channel's pressure)
        {
            const auto key = std::make_tuple (ranked.midi.port, m.getChannel(), pressureCurve);
            const auto found = last.find (key);
            if (found != last.end() && found->second == m.getChannelPressureValue()) continue;
            last[key] = m.getChannelPressureValue();
        }
        else if (m.isPitchWheel())      // (and a bend only when the channel is not there already)
        {
            const auto key = std::make_tuple (ranked.midi.port, m.getChannel(), -1);
            const auto found = last.find (key);
            if (found != last.end() && found->second == m.getPitchWheelValue()) continue;
            last[key] = m.getPitchWheelValue();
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
    if (m.isProgramChange())    return "program " + juce::String (m.getProgramChangeNumber()) + channel;
 if (m.isChannelPressure()) return "pressure " + juce::String (m.getChannelPressureValue()) + channel;
    if (m.isPitchWheel())       return "bend " + juce::String (m.getPitchWheelValue() - 8192) + channel;
    return m.getDescription();
}

} // namespace maket::midi
