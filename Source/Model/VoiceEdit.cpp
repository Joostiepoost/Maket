// VoiceEdit.cpp — see VoiceEdit.h.

#include "VoiceEdit.h"
#include "../Notation/Staves.h"

#include <algorithm>

namespace maket::voices
{

namespace
{
    std::vector<double> numbers (const Roll& roll, const char* name)
    {
        std::vector<double> out;
        if (const auto* entry = roll.headerEntry (name))
            for (size_t i = 1; i < entry->content.items.size(); ++i)
                out.push_back (entry->content.items[i].isNumber() ? entry->content.items[i].value : 0.0);
        return out;
    }

    HeaderEntry& entryOf (Roll& roll, const char* name)
    {
        for (auto& entry : roll.header)
            if (entry.name == name) return entry;
        HeaderEntry entry;
        entry.name = name;
        roll.header.push_back (std::move (entry));
        return roll.header.back();
    }

    template <typename Value>
    void write (Roll& roll, const char* name, const std::vector<Value>& values, bool whole)
    {
        auto& entry = entryOf (roll, name);
        entry.content = Llll();
        entry.content.items.push_back (Llll::makeSymbol (name));
        for (const auto& value : values)
            entry.content.items.push_back (whole ? Llll::makeInteger ((int) value) : Llll::makeReal ((double) value));
    }

    bool has (const Roll& roll, const char* name)       { return roll.headerEntry (name) != nullptr; }

    void setParts (Roll& roll, const std::vector<int>& list)
    {
        bool allAlone = true;
        for (int count : list) allAlone = allAlone && count == 1;
        if (allAlone && ! has (roll, "numparts")) return;      // a roll that never had ensembles needs no list
        write (roll, "numparts", list, true);
    }

    void setSpacing (Roll& roll, const std::vector<double>& list)     { write (roll, "voicespacing", list, false); }

    /** The ensembles as [first, last] pairs. */
    std::vector<std::pair<int, int>> ensembles (const Roll& roll)
    {
        std::vector<std::pair<int, int>> found;
        int voice = 0;
        for (int count : parts (roll))
        {
            found.push_back ({ voice, voice + count - 1 });
            voice += count;
        }
        return found;
    }

    juce::String freeName (const Roll& roll)
    {
        for (int n = (int) roll.voices.size() + 1;; ++n)
        {
            const auto name = "voice " + juce::String (n);
            bool taken = false;
            for (const auto& voice : roll.voices) taken = taken || voice.name == name;
            if (! taken) return name;
        }
    }

    bool valid (const Roll& roll, int voice)    { return voice >= 0 && voice < (int) roll.voices.size(); }
}

const juce::StringArray& clefNames()
{
    static const juce::StringArray names { "G", "F", "FG", "FF", "GG", "FFG", "FGG", "FFGG", "G8va", "G15ma", "G8vb", "G15mb", "F8va", "F15ma", "F8vb", "F15mb",
                                           "Soprano", "Mezzo", "Alto", "Tenor", "Barytone", "Percussion", "None" };
    return names;
}

juce::String autoClef (const Voice& voice)
{
    double low = 1.0e9, high = -1.0e9;
    for (const auto& chord : voice.chords)
        for (const auto& note : chord.notes) { low = std::min (low, note.cents); high = std::max (high, note.cents); }
    if (low > high) return "G";
    // Middle C is 6000. A voice that stays above the F under it reads in G, one that stays under the G above it in F.
    if (low >= 5300.0) return "G";
    if (high <= 6700.0) return "F";
    return "FG";
}

std::vector<int> parts (const Roll& roll)
{
    const int count = (int) roll.voices.size();
    std::vector<int> list;
    int covered = 0;
    for (double p : numbers (roll, "numparts"))
    {
        if (covered >= count) break;
        const int n = juce::jlimit (1, count - covered, juce::roundToInt (p));
        list.push_back (n);
        covered += n;
    }
    while (covered < count) { list.push_back (1); ++covered; }
    return list;
}

void ensembleOf (const Roll& roll, int voice, int& first, int& last)
{
    first = last = voice;
    for (const auto& [from, to] : ensembles (roll))
        if (voice >= from && voice <= to) { first = from; last = to; }
}

std::vector<double> spacing (const Roll& roll)
{
    auto list = numbers (roll, "voicespacing");
    list.resize (roll.voices.size() + 1, notation::defaultSpacingUnits);
    return list;
}

void syncHeader (Roll& roll)
{
    std::vector<Llll> clefs, names, channels;
    auto fill = [&roll] (const char* name, const std::function<Llll (const Voice&)>& value)
    {
        auto& entry = entryOf (roll, name);
        entry.content = Llll();
        entry.content.items.push_back (Llll::makeSymbol (name));
        for (const auto& voice : roll.voices) entry.content.items.push_back (value (voice));
    };
    fill ("clefs",        [] (const Voice& v) { return Llll::makeSymbol (v.clef.isEmpty() ? juce::String ("G") : v.clef); });
    fill ("voicenames",   [] (const Voice& v) { return Llll::makeSymbol (v.name); });
    fill ("midichannels", [] (const Voice& v) { return Llll::makeInteger (v.midiChannel); });
    if (has (roll, "numparts")) setParts (roll, parts (roll));
    if (has (roll, "voicespacing")) setSpacing (roll, spacing (roll));
    if (has (roll, "hidevoices"))
    {
        auto hidden = numbers (roll, "hidevoices");
        hidden.resize (roll.voices.size(), 0.0);
        write (roll, "hidevoices", hidden, true);
    }
}

int insertVoice (Roll& roll, int index, int like)
{
    index = juce::jlimit (0, (int) roll.voices.size(), index);
    // Not between the parts of an ensemble: before it.
    if (index < (int) roll.voices.size())
    {
        int first = index, last = index;
        ensembleOf (roll, index, first, last);
        index = first;
    }
    auto list = parts (roll);
    auto space = spacing (roll);
    auto hidden = numbers (roll, "hidevoices");
    hidden.resize (roll.voices.size(), 0.0);

    Voice voice;
    voice.name = freeName (roll);
    voice.clef = "G";
    if (valid (roll, like))
    {
        voice.clef = roll.voices[(size_t) like].clef;
        voice.engine = roll.voices[(size_t) like].engine;
        voice.midiChannel = roll.voices[(size_t) like].midiChannel;
    }

    // Which ensemble the new voice comes before.
    int ensemble = 0, covered = 0;
    while (ensemble < (int) list.size() && covered < index) covered += list[(size_t) ensemble++];
    list.insert (list.begin() + ensemble, 1);
    space.insert (space.begin() + index + 1, notation::defaultSpacingUnits);       // the space after the new voice; the one before it stays
    hidden.insert (hidden.begin() + index, 0.0);
    roll.voices.insert (roll.voices.begin() + index, std::move (voice));

    setParts (roll, list);
    if (has (roll, "voicespacing")) setSpacing (roll, space);
    if (has (roll, "hidevoices")) write (roll, "hidevoices", hidden, true);
    syncHeader (roll);
    return index;
}

int insertBeside (Roll& roll, int voice, bool after)
{
    if (! valid (roll, voice)) return insertVoice (roll, (int) roll.voices.size(), -1);
    int first = voice, last = voice;
    ensembleOf (roll, voice, first, last);
    return insertVoice (roll, after ? last + 1 : first, voice);
}

juce::Result deleteVoice (Roll& roll, int voice, int& removed)
{
    removed = 0;
    if (! valid (roll, voice)) return juce::Result::fail ("There is no such voice.");
    int first = voice, last = voice;
    ensembleOf (roll, voice, first, last);
    const int count = last - first + 1;
    if (count >= (int) roll.voices.size()) return juce::Result::fail ("A roll keeps at least one voice.");
    for (int v = first; v <= last; ++v)
        if ((roll.voices[(size_t) v].flags & flagLocked) != 0) return juce::Result::fail ("\"" + roll.voices[(size_t) v].name + "\" is locked.");

    auto list = parts (roll);
    auto space = spacing (roll);
    auto hidden = numbers (roll, "hidevoices");
    hidden.resize (roll.voices.size(), 0.0);
    int ensemble = 0, covered = 0;
    while (covered < first) covered += list[(size_t) ensemble++];
    list.erase (list.begin() + ensemble);
    space.erase (space.begin() + first + 1, space.begin() + last + 2);             // the space before the first of them stays
    hidden.erase (hidden.begin() + first, hidden.begin() + last + 1);
    roll.voices.erase (roll.voices.begin() + first, roll.voices.begin() + last + 1);

    setParts (roll, list);
    if (has (roll, "voicespacing")) setSpacing (roll, space);
    if (has (roll, "hidevoices")) write (roll, "hidevoices", hidden, true);
    syncHeader (roll);
    removed = count;
    return juce::Result::ok();
}

int moveVoice (Roll& roll, int voice, int direction)
{
    if (! valid (roll, voice) || direction == 0) return -1;
    const auto all = ensembles (roll);
    int at = -1;
    for (int i = 0; i < (int) all.size(); ++i)
        if (voice >= all[(size_t) i].first && voice <= all[(size_t) i].second) at = i;
    const int other = at + (direction < 0 ? -1 : 1);
    if (at < 0 || other < 0 || other >= (int) all.size()) return -1;
    const int upper = std::min (at, other), lower = std::max (at, other);
    const int upperFirst = all[(size_t) upper].first, upperCount = all[(size_t) upper].second - upperFirst + 1;
    const int lowerCount = all[(size_t) lower].second - all[(size_t) lower].first + 1;

    auto list = parts (roll);
    auto hidden = numbers (roll, "hidevoices");
    hidden.resize (roll.voices.size(), 0.0);
    // The two ensembles change places; the spaces between the staves stay where they are on the paper.
    std::rotate (roll.voices.begin() + upperFirst, roll.voices.begin() + upperFirst + upperCount, roll.voices.begin() + upperFirst + upperCount + lowerCount);
    std::rotate (hidden.begin() + upperFirst, hidden.begin() + upperFirst + upperCount, hidden.begin() + upperFirst + upperCount + lowerCount);
    std::swap (list[(size_t) upper], list[(size_t) lower]);
    setParts (roll, list);
    if (has (roll, "hidevoices")) write (roll, "hidevoices", hidden, true);
    syncHeader (roll);
    return direction < 0 ? voice - upperCount : voice + lowerCount;
}

juce::Result joinWithNext (Roll& roll, int voice)
{
    if (! valid (roll, voice)) return juce::Result::fail ("There is no such voice.");
    auto list = parts (roll);
    int ensemble = 0, covered = 0;
    while (covered + list[(size_t) ensemble] <= voice) covered += list[(size_t) ensemble++];
    if (ensemble + 1 >= (int) list.size()) return juce::Result::fail ("There is no voice below to join with.");
    const int first = covered, count = list[(size_t) ensemble] + list[(size_t) ensemble + 1];
    list[(size_t) ensemble] = count;
    list.erase (list.begin() + ensemble + 1);
    for (int v = first; v < first + count; ++v) roll.voices[(size_t) v].clef = roll.voices[(size_t) first].clef;
    write (roll, "numparts", list, true);
    syncHeader (roll);
    return juce::Result::ok();
}

juce::Result joinVoices (Roll& roll, const std::vector<int>& selected)
{
    if (selected.size() < 2) return juce::Result::fail ("Select two voices or more to join them.");
    int low = (int) roll.voices.size(), high = -1;
    for (int v : selected)
    {
        if (! valid (roll, v)) return juce::Result::fail ("There is no such voice.");
        int first = v, last = v;
        ensembleOf (roll, v, first, last);
        low = std::min (low, first);
        high = std::max (high, last);
    }
    // Every ensemble between the first and the last has to be among the selected ones.
    for (int v = low; v <= high; ++v)
    {
        int first = v, last = v;
        ensembleOf (roll, v, first, last);
        bool among = false;
        for (int chosen : selected) among = among || (chosen >= first && chosen <= last);
        if (! among) return juce::Result::fail ("The voices of an ensemble stand next to each other: \"" + roll.voices[(size_t) v].name + "\" lies between them and is not selected.");
    }
    int first = low, last = low;
    ensembleOf (roll, low, first, last);
    if (last >= high) return juce::Result::fail ("These voices are one ensemble already.");
    while (last < high)
    {
        const auto joined = joinWithNext (roll, low);
        if (joined.failed()) return joined;
        ensembleOf (roll, low, first, last);
    }
    return juce::Result::ok();
}

juce::Result breakEnsemble (Roll& roll, int voice)
{
    if (! valid (roll, voice)) return juce::Result::fail ("There is no such voice.");
    auto list = parts (roll);
    int ensemble = 0, covered = 0;
    while (covered + list[(size_t) ensemble] <= voice) covered += list[(size_t) ensemble++];
    const int count = list[(size_t) ensemble];
    if (count < 2) return juce::Result::fail ("This voice stands alone already.");
    list[(size_t) ensemble] = 1;
    list.insert (list.begin() + ensemble, (size_t) (count - 1), 1);
    write (roll, "numparts", list, true);
    syncHeader (roll);
    return juce::Result::ok();
}

juce::Result setClef (Roll& roll, int voice, const juce::String& clef)
{
    if (! valid (roll, voice)) return juce::Result::fail ("There is no such voice.");
    if (clef != "Auto" && ! clefNames().contains (clef)) return juce::Result::fail ("\"" + clef + "\" is no clef.");
    int first = voice, last = voice;
    ensembleOf (roll, voice, first, last);
    juce::String chosen = clef;
    if (clef == "Auto")
    {
        // For an ensemble: by the notes of all its parts.
        Voice all;
        for (int v = first; v <= last; ++v) all.chords.insert (all.chords.end(), roll.voices[(size_t) v].chords.begin(), roll.voices[(size_t) v].chords.end());
        chosen = autoClef (all);
    }
    for (int v = first; v <= last; ++v) roll.voices[(size_t) v].clef = chosen;
    syncHeader (roll);
    return juce::Result::ok();
}

juce::Result setName (Roll& roll, int voice, const juce::String& name)
{
    if (! valid (roll, voice)) return juce::Result::fail ("There is no such voice.");
    if (name.trim().isEmpty()) return juce::Result::fail ("A voice needs a name.");
    roll.voices[(size_t) voice].name = name.trim();
    syncHeader (roll);
    return juce::Result::ok();
}

void changeSpacing (Roll& roll, int voice, bool after, double units)
{
    if (! valid (roll, voice)) return;
    int first = voice, last = voice;
    ensembleOf (roll, voice, first, last);
    auto space = spacing (roll);
    // The layout reads the space before an ensemble at its first voice and the space after it at its last one.
    auto& value = space[(size_t) (after ? last + 1 : first)];
    value = std::max (0.0, value + units);
    setSpacing (roll, space);
}

} // namespace maket::voices
