// OpenEngine.cpp — see OpenEngine.h.

#include "OpenEngine.h"
#include "Playing.h"
#include "../Formats/BachRoll.h"
#include "../Formats/LlllText.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace maket::openEngine
{

Llll playoutList (const Chord& chord, const Note& note, int voice, int channel, double onset)
{
    // The note as bach saves it (cents or its name, duration, velocity, the glide, the slots, what else it has,
    // its flags); for playing the pitch is in cents.
    auto values = bachNoteAsList (note);
    if (! values.items.empty()) values.items[0] = Llll::makeReal (note.cents);

    Llll inner;
    inner.items.push_back (Llll::makeReal (onset));
    inner.items.push_back (std::move (values));
    inner.items.push_back (Llll::makeInteger (chord.flags));

    Llll list;
    list.items.push_back (Llll::makeSymbol ("note"));
    list.items.push_back (Llll::makeInteger (voice));
    list.items.push_back (Llll::makeInteger (channel));
    list.items.push_back (std::move (inner));
    return list;
}

namespace
{
    void addWords (OscMessage& message, const Llll& item)
    {
        switch (item.kind)
        {
            case Llll::Kind::list:
                message.addText ("[");
                for (const auto& inner : item.items) addWords (message, inner);
                message.addText ("]");
                break;
            case Llll::Kind::integer:
                // (OSC has 32-bit whole numbers; one that does not fit goes as a real number.)
                if (item.num >= std::numeric_limits<juce::int32>::min() && item.num <= std::numeric_limits<juce::int32>::max()) message.addInteger ((int) item.num);
                else message.addReal ((double) item.num);
                break;
            case Llll::Kind::real:
            case Llll::Kind::pitch:
                message.addReal (item.value);
                break;
            case Llll::Kind::rational:
                message.addText (juce::String (item.num) + "/" + juce::String (item.den));      // (bach reads the text as the fraction)
                break;
            case Llll::Kind::symbol:
                // An empty name travels as two double quotes, which is how bach writes it.
                message.addText (item.text.isEmpty() ? juce::String ("\"\"") : (llllSymbolWantsBacktick (item.text) ? "`" + item.text : item.text));
                break;
        }
    }
}

OscMessage messageOf (const juce::String& address, const Llll& list)
{
    OscMessage message (address.trim().isNotEmpty() ? address.trim() : juce::String (standardAddress));
    for (const auto& item : list.items) addWords (message, item);
    return message;
}

bool listOf (const OscMessage& message, Llll& list)
{
    list = Llll::makeList();
    std::vector<Llll> levels;       // the lists that are open, the outermost first; one is put into its parent when it closes
    levels.push_back (Llll::makeList());
    for (const auto& a : message.arguments)
    {
        if (a.kind == OscArgument::Kind::integer)   { levels.back().items.push_back (Llll::makeInteger (a.integer)); continue; }
        if (a.kind == OscArgument::Kind::real)      { levels.back().items.push_back (Llll::makeReal ((double) (float) a.real)); continue; }
        if (a.text == "[")                          { levels.push_back (Llll::makeList()); continue; }
        if (a.text == "]")
        {
            if (levels.size() < 2) return false;
            auto done = std::move (levels.back());
            levels.pop_back();
            levels.back().items.push_back (std::move (done));
            continue;
        }
        if (a.text == "\"\"")                       { levels.back().items.push_back (Llll::makeSymbol ({})); continue; }
        if (a.text.startsWithChar ('`'))            { levels.back().items.push_back (Llll::makeSymbol (a.text.substring (1))); continue; }
        auto word = readLlllWord (a.text);          // a fraction, or a name
        if (word.kind != Llll::Kind::rational) word = Llll::makeSymbol (a.text);
        levels.back().items.push_back (std::move (word));
    }
    if (levels.size() != 1) return false;
    list = std::move (levels.front());
    return true;
}

std::vector<TimedNote> notesForPass (const Roll& roll, double from, double to, int* tooLarge)
{
    auto pass = passOfNotes (roll, from, to, 0);        // (no streams: the curves stay with their notes)
    if (tooLarge != nullptr) *tooLarge = pass.tooLarge;
    return std::move (pass.notes);
}

namespace
{
    /** The slots of `note` that go as streams: a curve in a slot the instrument names, in ms. */
    std::vector<int> streamedSlots (const Note& note, const PlayOpen& place)
    {
        std::vector<int> slots;
        if (place.streamSlots == 0) return slots;
        for (const auto& slot : note.slots)
        {
            double value = 0.0;
            if (place.streams (slot.number) && (note.playCurves & (1u << slot.number)) != 0 && playing::curveValueAt (slot.content, 0.0, value))
                slots.push_back (slot.number);
        }
        return slots;
    }

    OscMessage valueMessage (const PlayOpen& place, int slot, double value, double onset, double cents)
    {
        OscMessage message (place.streamAddress.trim().isNotEmpty() ? place.streamAddress.trim() : juce::String (standardStreamAddress));
        message.addInteger (place.voice);
        message.addInteger (place.channel);
        message.addInteger (slot);
        message.addReal (value);
        message.addReal (onset);
        message.addReal (cents);
        return message;
    }
}

PassOfNotes passOfNotes (const Roll& roll, double from, double to, int mostValues)
{
    PassOfNotes pass;
    bool any = false;
    for (const auto& voice : roll.voices) any = any || (! voice.chords.empty() && voice.playOpen.isSet());
    if (! any) return pass;

    const bool whole = from <= 0.0 && to >= std::numeric_limits<double>::max();
    const auto cut = whole ? Roll() : playing::excerpt (roll, from, to);
    const auto& part = whole ? roll : cut;

    // How many values the streams of this pass would hold as asked: beyond `mostValues` they lie further apart.
    if (mostValues > 0)
    {
        double asked = 0.0;
        for (const auto& voice : part.voices)
        {
            if (voice.chords.empty() || ! voice.playOpen.isSet() || voice.playOpen.streamSlots == 0) continue;
            const double every = juce::jlimit (leastStreamEvery, mostStreamEvery, voice.playOpen.streamEvery);
            for (const auto& chord : voice.chords)
                for (const auto& note : chord.notes)
                    if (note.duration > 0.0) asked += (double) streamedSlots (note, voice.playOpen).size() * (std::floor (note.duration / every) + 2.0);
        }
        if (asked > (double) mostValues) pass.widenedBy = std::ceil (asked / (double) mostValues);
    }

    for (const auto& voice : part.voices)
    {
        if (voice.chords.empty() || ! voice.playOpen.isSet()) continue;
        const auto& place = voice.playOpen;
        const double every = juce::jlimit (leastStreamEvery, mostStreamEvery, place.streamEvery) * pass.widenedBy;
        for (const auto& chord : voice.chords)
            for (const auto& note : chord.notes)
            {
                if (note.duration <= 0.0) continue;
                const auto streamed = mostValues > 0 ? streamedSlots (note, place) : std::vector<int>();

                TimedNote one;
                one.time = chord.onset;
                one.end = chord.onset + note.duration;
                one.delay = place.delay;
                one.host = place.host;
                one.port = place.port;
                if (streamed.empty())
                    one.message = messageOf (place.address, playoutList (chord, note, place.voice, place.channel, chord.onset));
                else
                {
                    // The note without the curves that go as streams.
                    auto without = note;
                    without.slots.erase (std::remove_if (without.slots.begin(), without.slots.end(), [&streamed] (const SlotValue& s)
                                                         { return std::find (streamed.begin(), streamed.end(), s.number) != streamed.end(); }),
                                         without.slots.end());
                    one.message = messageOf (place.address, playoutList (chord, without, place.voice, place.channel, chord.onset));
                }
                if ((int) one.message.encode().getSize() > mostBytes) { ++pass.tooLarge; continue; }
                pass.notes.push_back (std::move (one));

                // The values: at the note's moment, then every so many ms, and at its end.
                for (int number : streamed)
                {
                    const SlotValue* slot = nullptr;
                    for (const auto& s : note.slots) if (s.number == number) { slot = &s; break; }
                    if (slot == nullptr) continue;
                    bool first = true;
                    double before = 0.0;
                    const auto put = [&] (double ms, bool always)
                    {
                        double value = 0.0;
                        if (! playing::curveValueAt (slot->content, ms, value)) return;
                        if (! first && ! always && std::abs (value - before) < 1.0e-7) return;      // (a value that stays is not said again)
                        TimedNote v;
                        v.time = v.end = chord.onset + ms;
                        v.delay = place.delay;
                        v.host = place.host;
                        v.port = place.port;
                        v.message = valueMessage (place, number, value, chord.onset, note.cents);
                        pass.values.push_back (std::move (v));
                        first = false;
                        before = value;
                    };
                    put (0.0, true);
                    for (double ms = every; ms < note.duration - 1.0e-6; ms += every) put (ms, false);
                    put (note.duration, true);
                }
            }
    }
    const auto byMoment = [] (const TimedNote& a, const TimedNote& b) { return a.time + a.delay < b.time + b.delay; };
    std::stable_sort (pass.notes.begin(), pass.notes.end(), byMoment);
    std::stable_sort (pass.values.begin(), pass.values.end(), byMoment);
    return pass;
}

// --- Stage 15d: what a patch hears of the transport ---

namespace
{
    OscMessage withPlace (const char* address, double ms)
    {
        OscMessage message (address);
        message.addReal (ms);
        return message;
    }
}

OscMessage playMessage (double ms)          { return withPlace ("/maket/play", ms); }
OscMessage stopMessage (double ms)          { return withPlace ("/maket/stop", ms); }
OscMessage endMessage (double ms)           { return withPlace ("/maket/end", ms); }
OscMessage playheadMessage (double ms)      { return withPlace ("/maket/playhead", ms); }

OscMessage loopMessage (double from, double to)
{
    OscMessage message ("/maket/loop");
    message.addReal (from);
    message.addReal (to);
    return message;
}

OscMessage allOffMessage (int voice, int channel)
{
    OscMessage message ("/maket/alloff");
    message.addInteger (voice);
    message.addInteger (channel);
    return message;
}

OscMessage markerMessage (const Marker& marker, double position)
{
    // bach's own order (get_single_marker_as_llll): the word marker, the name, the place, the role, what belongs to it.
    Llll list;
    list.items.push_back (Llll::makeSymbol ("marker"));
    if (! marker.names.isList())                                        list.items.push_back (marker.names);        // (one name, kept as a word)
    else if (marker.names.size() == 0)                                  list.items.push_back (Llll::makeSymbol ("none"));
    else if (marker.names.size() == 1 && ! marker.names[0].isList())    list.items.push_back (marker.names[0]);
    else                                                                list.items.push_back (marker.names);
    list.items.push_back (Llll::makeReal (position));
    list.items.push_back (Llll::makeSymbol (marker.role.isNotEmpty() ? marker.role : juce::String ("none")));
    if (marker.role.isNotEmpty() && marker.role != "none" && marker.hasContent) list.items.push_back (marker.content);
    return messageOf ("/maket/marker", list);
}

std::vector<Follower> followersOf (const Destinations& destinations)
{
    std::vector<Follower> followers;
    for (const auto& [name, to] : destinations)
    {
        juce::ignoreUnused (name);
        if (! to.isSet() || ! to.transport) continue;
        Follower* there = nullptr;
        for (auto& f : followers) if (f.host == to.host.trim() && f.port == to.port) { there = &f; break; }
        if (there == nullptr) { followers.push_back ({ to.host.trim(), to.port, 0.0 }); there = &followers.back(); }
        if (to.playheadEvery > 0.0 && (there->playheadEvery <= 0.0 || to.playheadEvery < there->playheadEvery)) there->playheadEvery = to.playheadEvery;
    }
    return followers;
}

juce::StringArray voicesWithoutAddress (const Roll& roll)
{
    juce::StringArray names;
    for (const auto& voice : roll.voices)
        if (! voice.chords.empty() && ! voice.playOpen.isSet())
            names.addIfNotAlreadyThere (voice.playsOn().isNotEmpty() ? voice.playsOn() : juce::String ("(a voice without a name)"));
    return names;
}

juce::String placeInWords (const PlayOpen& to)
{
    return to.isSet() ? to.host + ", port " + juce::String (to.port) : juce::String ("no address yet");
}

} // namespace maket::openEngine
