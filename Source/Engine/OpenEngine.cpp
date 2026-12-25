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
    if (tooLarge != nullptr) *tooLarge = 0;
    std::vector<TimedNote> notes;
    bool any = false;
    for (const auto& voice : roll.voices) any = any || (! voice.chords.empty() && voice.playOpen.isSet());
    if (! any) return notes;

    const bool whole = from <= 0.0 && to >= std::numeric_limits<double>::max();
    const auto cut = whole ? Roll() : playing::excerpt (roll, from, to);
    const auto& part = whole ? roll : cut;
    for (const auto& voice : part.voices)
    {
        if (voice.chords.empty() || ! voice.playOpen.isSet()) continue;
        const auto& place = voice.playOpen;
        for (const auto& chord : voice.chords)
            for (const auto& note : chord.notes)
            {
                if (note.duration <= 0.0) continue;
                TimedNote one;
                one.time = chord.onset;
                one.delay = place.delay;
                one.host = place.host;
                one.port = place.port;
                one.message = messageOf (place.address, playoutList (chord, note, place.voice, place.channel, chord.onset));
                if ((int) one.message.encode().getSize() > mostBytes) { if (tooLarge != nullptr) ++*tooLarge; continue; }
                notes.push_back (std::move (one));
            }
    }
    std::stable_sort (notes.begin(), notes.end(), [] (const TimedNote& a, const TimedNote& b) { return a.time + a.delay < b.time + b.delay; });
    return notes;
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
