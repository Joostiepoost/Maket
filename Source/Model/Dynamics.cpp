// Dynamics.cpp — see Dynamics.h.

#include "Dynamics.h"

#include <algorithm>
#include <cmath>

namespace maket::dynamics
{

namespace
{
    constexpr int softest = 96, loudest = 105;      // pppp and ffff: the range that a step up or down works in
    constexpr int compound = 250;                   // "fp", "sfp", "rfz": a sign, but none of the row from soft to loud

    bool isHairpinChar (juce::juce_wchar c)     { return c == '<' || c == '>' || c == '_' || c == '='; }
    bool isPositionChar (juce::juce_wchar c)    { return c == '.' || (c >= '0' && c <= '9') || c == '@' || c == '-' || c == '/'; }

    bool allOf (const juce::String& text, juce::juce_wchar c)
    {
        return text.isNotEmpty() && text.containsOnly (juce::String::charToString (c));
    }

    juce::String wordOf (int energy)
    {
        if (energy == 0)   return "o";
        if (energy == 100) return "mp";
        if (energy == 101) return "mf";
        if (energy < 100)  return juce::String::repeatedString ("p", 100 - energy);
        return juce::String::repeatedString ("f", energy - 101);
    }

    juce::String plainNumber (double value)
    {
        auto text = juce::String (value, 4);
        if (text.containsChar ('.'))
        {
            while (text.endsWithChar ('0')) text = text.dropLastCharacters (1);
            if (text.endsWithChar ('.')) text = text.dropLastCharacters (1);
        }
        return text;
    }

    double numberOf (const juce::String& text)
    {
        // "0.3", or a fraction as "1/3".
        if (text.containsChar ('/'))
        {
            const double below = text.fromFirstOccurrenceOf ("/", false, false).getDoubleValue();
            return std::abs (below) > 0.0 ? text.upToFirstOccurrenceOf ("/", false, false).getDoubleValue() / below : 0.0;
        }
        return text.getDoubleValue();
    }

    Mark::At attachmentOf (const juce::String& word)
    {
        return word == "manual" ? Mark::At::manual : word == "breakpoint" || word == "snaptobreakpoint" ? Mark::At::breakpoint : Mark::At::automatic;
    }

    juce::String textOfContent (const Llll& content)
    {
        juce::StringArray words;
        for (const auto& item : content.items)
            if (item.isSymbol())        words.add (item.text);
            else if (item.isNumber())   words.add (item.spelling.isNotEmpty() ? item.spelling : plainNumber (item.value));
        return words.joinIntoString (" ");
    }

    SlotValue* slotOf (Note& note, int number)
    {
        for (auto& value : note.slots)
            if (value.number == number) return &value;
        return nullptr;
    }

    void setSlot (Note& note, int number, const Llll& content)
    {
        auto found = note.slots.end();
        for (auto it = note.slots.begin(); it != note.slots.end(); ++it)
            if (it->number == number) found = it;
        if (content.items.empty())
        {
            if (found != note.slots.end()) note.slots.erase (found);
            return;
        }
        if (found != note.slots.end()) { found->content = content; return; }
        SlotValue value;
        value.number = number;
        value.content = content;
        auto before = note.slots.begin();
        while (before != note.slots.end() && before->number < number) ++before;
        note.slots.insert (before, std::move (value));
    }

    bool holdsSlot (const Note& note, int number)
    {
        const auto* value = note.slot (number);
        return value != nullptr && value->content.size() > 0;
    }
}

// --- Hairpins ---

juce::String hairpinSign (Hairpin hairpin)
{
    switch (hairpin)
    {
        case Hairpin::crescendo:        return "<";
        case Hairpin::crescendoExp:     return "<<";
        case Hairpin::diminuendo:       return ">";
        case Hairpin::diminuendoExp:    return ">>";
        case Hairpin::crescendoDashed:  return "_<_";
        case Hairpin::diminuendoDashed: return "_>_";
        case Hairpin::dashed:           return "_";
        case Hairpin::none:             break;
    }
    return "=";
}

Hairpin hairpinOf (const juce::String& sign)
{
    if (sign == "<")    return Hairpin::crescendo;
    if (sign == "<<")   return Hairpin::crescendoExp;
    if (sign == ">")    return Hairpin::diminuendo;
    if (sign == ">>")   return Hairpin::diminuendoExp;
    if (sign == "_<_")  return Hairpin::crescendoDashed;
    if (sign == "_>_")  return Hairpin::diminuendoDashed;
    if (sign == "_" || sign == "___") return Hairpin::dashed;
    return Hairpin::none;
}

int direction (Hairpin hairpin)
{
    if (hairpin == Hairpin::crescendo || hairpin == Hairpin::crescendoExp || hairpin == Hairpin::crescendoDashed) return 1;
    if (hairpin == Hairpin::diminuendo || hairpin == Hairpin::diminuendoExp || hairpin == Hairpin::diminuendoDashed) return -1;
    return 0;
}

// --- Words ---

int energyOf (const juce::String& word)
{
    if (word == "o")  return 0;
    if (word == "mp") return 100;
    if (word == "mf") return 101;
    if (allOf (word, 'p')) return 100 - word.length();
    if (allOf (word, 'f')) return 101 + word.length();
    if (word == "fz") return 200;
    if (word == "rf" || word == "rfz") return compound;

    // The sforzato family: s, some f, perhaps z; and what a loud beginning falls back to: "fp", "sfpp", "ffmp".
    auto rest = word;
    const bool withS = rest.startsWithChar ('s');
    if (withS) rest = rest.substring (1);
    int loud = 0;
    while (loud < rest.length() && rest[loud] == 'f') ++loud;
    if (loud == 0) return -1;
    rest = rest.substring (loud);
    if (rest.startsWithChar ('z')) rest = rest.substring (1);
    else if (! withS && rest.isEmpty()) return -1;         // (plain f's were answered above)
    if (rest.isEmpty()) return withS ? 200 + loud : -1;
    if (rest == "mp" || rest == "mf" || allOf (rest, 'p')) return compound;
    return -1;
}

bool isSign (const juce::String& word)     { return energyOf (word) >= 0; }

bool step (Dynamics& dynamics, int delta)
{
    bool changed = false;
    for (auto& mark : dynamics.marks)
        for (auto& word : mark.words)
        {
            const int energy = energyOf (word);
            if (energy < softest || energy > loudest) continue;
            const auto wanted = wordOf (juce::jlimit (softest, loudest, energy + delta));
            if (wanted != word) { word = wanted; changed = true; }
        }
    return changed;
}

double placeOf (const Dynamics& dynamics, int index, const std::vector<double>& glidePoints)
{
    const int count = (int) dynamics.marks.size();
    if (index < 0 || index >= count) return 0.0;
    const auto& mark = dynamics.marks[(size_t) index];
    if (mark.at == Mark::At::manual) return juce::jlimit (0.0, 1.0, mark.position);
    if (mark.at == Mark::At::breakpoint && mark.breakpoint >= 1 && mark.breakpoint <= (int) glidePoints.size())
        return juce::jlimit (0.0, 1.0, glidePoints[(size_t) mark.breakpoint - 1]);
    return count > 1 ? (double) index / (count - 1) : 0.0;
}

// --- Text and slot ---

Dynamics parse (const juce::String& typed)
{
    Dynamics dynamics;
    const auto text = typed.trim();
    int at = 0, lastBreakpoint = 0;
    const int length = text.length();
    while (at < length)
    {
        const int begin = at;
        // A segment: a place (optional), a mark, a hairpin.
        int afterPlace = at;
        while (afterPlace < length && isPositionChar (text[afterPlace])) ++afterPlace;
        int markFrom = afterPlace;
        while (markFrom < length && text[markFrom] == ' ') ++markFrom;
        int markTo = markFrom;
        while (markTo < length && ! isHairpinChar (text[markTo])) ++markTo;
        int afterHairpin = markTo;
        while (afterHairpin < length && isHairpinChar (text[afterHairpin])) ++afterHairpin;

        Mark mark;
        const auto place = text.substring (at, afterPlace);
        mark.words.addTokens (text.substring (markFrom, markTo).trim(), " \t", "");
        mark.words.removeEmptyStrings();
        if (mark.words.size() == 1 && mark.words[0] == "|") mark.words.clear();        // bach's placeholder: a hairpin's end without a mark
        mark.toNext = hairpinOf (text.substring (markTo, afterHairpin));

        if (place.startsWithChar ('@'))
        {
            mark.at = Mark::At::breakpoint;
            mark.breakpoint = place.length() > 1 ? juce::jmax (1, place.substring (1).getIntValue()) : lastBreakpoint + 1;
            lastBreakpoint = mark.breakpoint;
        }
        else if (place.isNotEmpty())
        {
            mark.at = Mark::At::manual;
            mark.position = juce::jlimit (0.0, 1.0, numberOf (place));
        }
        dynamics.marks.push_back (std::move (mark));

        at = afterHairpin;
        while (at < length && text[at] == ' ') ++at;
        if (at == begin) break;
    }
    return dynamics;
}

juce::String toText (const Dynamics& dynamics)
{
    juce::StringArray parts;
    for (size_t i = 0; i < dynamics.marks.size(); ++i)
    {
        const auto& mark = dynamics.marks[i];
        if (mark.at == Mark::At::manual)            parts.add (plainNumber (mark.position));
        else if (mark.at == Mark::At::breakpoint)   parts.add ("@" + juce::String (mark.breakpoint));
        if (mark.words.isEmpty()) parts.add ("|");
        else parts.addArray (mark.words);
        if (i + 1 < dynamics.marks.size() || mark.toNext != Hairpin::none) parts.add (hairpinSign (mark.toNext));
    }
    return parts.joinIntoString (" ");
}

Dynamics fromContent (const Llll& content)
{
    bool lists = false;
    for (const auto& item : content.items) lists = lists || item.isList();
    if (! lists) return parse (textOfContent (content));

    Dynamics dynamics;
    int lastBreakpoint = 0;
    for (const auto& item : content.items)
    {
        if (! item.isList()) continue;
        Mark mark;
        if (item.size() >= 1)
        {
            const auto& place = item[0];
            if (place.isList())
            {
                // [breakpoint 2], or bach's full form [manual 0 0.4].
                mark.at = place.size() > 0 && place[0].isSymbol() ? attachmentOf (place[0].text) : Mark::At::breakpoint;
                const int numbersFrom = place.size() > 0 && place[0].isSymbol() ? 1 : 0;
                if (mark.at == Mark::At::breakpoint)
                {
                    mark.breakpoint = place.size() > numbersFrom && place[numbersFrom].isNumber() ? juce::jmax (1, (int) place[numbersFrom].value) : lastBreakpoint + 1;
                    lastBreakpoint = mark.breakpoint;
                }
                else if (mark.at == Mark::At::manual)
                {
                    if (place.size() > numbersFrom + 1 && place[numbersFrom + 1].isNumber()) mark.position = juce::jlimit (0.0, 1.0, place[numbersFrom + 1].value);
                    else mark.at = Mark::At::automatic;
                }
            }
            else if (place.isSymbol())
            {
                mark.at = attachmentOf (place.text);
                if (mark.at == Mark::At::breakpoint) mark.breakpoint = ++lastBreakpoint;
                else if (mark.at == Mark::At::manual) mark.at = Mark::At::automatic;       // (no number came with it)
            }
            else if (place.isNumber())
            {
                mark.at = Mark::At::manual;
                mark.position = juce::jlimit (0.0, 1.0, place.value);
            }
        }
        if (item.size() >= 2)
        {
            const auto& words = item[1];
            if (words.isList())
            {
                for (const auto& word : words.items)
                    if (word.isSymbol()) mark.words.add (word.text);
            }
            else if (words.isSymbol() && words.text != "|") mark.words.add (words.text);
        }
        if (item.size() >= 3 && item[2].isSymbol()) mark.toNext = hairpinOf (item[2].text);
        dynamics.marks.push_back (std::move (mark));
    }
    return dynamics;
}

Llll toContent (const Dynamics& dynamics)
{
    Llll content;
    for (const auto& mark : dynamics.marks)
    {
        Llll item;
        if (mark.at == Mark::At::manual) item.items.push_back (Llll::makeReal (mark.position));
        else if (mark.at == Mark::At::breakpoint)
        {
            Llll place;
            place.items.push_back (Llll::makeSymbol ("breakpoint"));
            place.items.push_back (Llll::makeInteger (mark.breakpoint));
            item.items.push_back (std::move (place));
        }
        else item.items.push_back (Llll::makeSymbol ("auto"));

        if (mark.words.size() == 1) item.items.push_back (Llll::makeSymbol (mark.words[0]));
        else
        {
            Llll words;
            for (const auto& word : mark.words) words.items.push_back (Llll::makeSymbol (word));
            item.items.push_back (std::move (words));
        }
        item.items.push_back (Llll::makeSymbol (hairpinSign (mark.toNext)));
        content.items.push_back (std::move (item));
    }
    return content;
}

// --- In a roll ---

Linked linkedSlots (const Roll& roll)
{
    const auto numberFor = [&roll] (const char* entry, int usual, const char* kind)
    {
        int number = usual;
        if (const auto* named = roll.headerEntry (entry); named != nullptr && named->content.size() >= 2 && named->content[1].isNumber())
            number = (int) named->content[1].value;
        const auto* info = roll.slot (number);
        return info != nullptr && info->type == kind ? number : 0;
    };
    Linked linked;
    linked.dynamics = numberFor ("linkdynamicstoslot", 20, "dynamics");
    linked.lyrics = numberFor ("linklyricstoslot", 21, "text");
    linked.annotation = numberFor ("linkannotationtoslot", 24, "text");
    return linked;
}

int bearerOf (const Chord& chord, int slot)
{
    if (slot <= 0) return -1;
    for (int n = 0; n < (int) chord.notes.size(); ++n)
        if (holdsSlot (chord.notes[(size_t) n], slot)) return n;
    return -1;
}

juce::String textOf (const Roll& roll, int voice, int chordIndex, Kind kind)
{
    const auto* chord = edit::chordAt (roll, voice, chordIndex);
    const int slot = linkedSlots (roll).of (kind);
    if (chord == nullptr) return {};
    const int bearer = bearerOf (*chord, slot);
    if (bearer < 0) return {};
    const auto& content = chord->notes[(size_t) bearer].slot (slot)->content;
    return kind == Kind::dynamics ? toText (fromContent (content)) : textOfContent (content);
}

juce::Result setText (Roll& roll, int voice, int chordIndex, Kind kind, const juce::String& typed, bool& changed)
{
    changed = false;
    const int slot = linkedSlots (roll).of (kind);
    if (slot <= 0)
        return juce::Result::fail (kind == Kind::dynamics ? "The slot table of this roll has no slot for dynamics."
                                   : kind == Kind::lyrics ? "The slot table of this roll has no slot for lyrics."
                                                          : "The slot table of this roll has no slot for an annotation.");
    if (voice < 0 || voice >= (int) roll.voices.size() || chordIndex < 0 || chordIndex >= (int) roll.voices[(size_t) voice].chords.size())
        return juce::Result::fail ("No such chord.");
    auto& chord = roll.voices[(size_t) voice].chords[(size_t) chordIndex];
    if (chord.notes.empty()) return juce::Result::fail ("No such chord.");
    const int bearer = juce::jmax (0, bearerOf (chord, slot));
    if (edit::isLocked (roll, { voice, chordIndex, bearer })) return juce::Result::fail ("That chord is locked.");

    const auto before = textOf (roll, voice, chordIndex, kind);
    Llll content;
    juce::String after;
    if (kind == Kind::dynamics)
    {
        const auto dynamics = parse (typed);
        content = toContent (dynamics);
        after = toText (dynamics);
    }
    else if (after = typed.trim(); after.isNotEmpty()) content.items.push_back (Llll::makeSymbol (after));

    if (after == before) return juce::Result::ok();
    setSlot (chord.notes[(size_t) bearer], slot, content);
    changed = true;
    return juce::Result::ok();
}

bool stepChord (Roll& roll, int voice, int chordIndex, int delta)
{
    const int slot = linkedSlots (roll).dynamics;
    if (slot <= 0 || voice < 0 || voice >= (int) roll.voices.size() || chordIndex < 0 || chordIndex >= (int) roll.voices[(size_t) voice].chords.size()) return false;
    auto& chord = roll.voices[(size_t) voice].chords[(size_t) chordIndex];
    const int bearer = bearerOf (chord, slot);
    if (bearer < 0 || edit::isLocked (roll, { voice, chordIndex, bearer })) return false;
    auto* value = slotOf (chord.notes[(size_t) bearer], slot);
    if (value == nullptr) return false;
    auto dynamics = fromContent (value->content);
    if (! step (dynamics, delta)) return false;
    value->content = toContent (dynamics);
    return true;
}

int neighbourChord (const Roll& roll, int voice, int chord, int step)
{
    if (voice < 0 || voice >= (int) roll.voices.size()) return -1;
    const int next = chord + (step >= 0 ? 1 : -1);
    return next >= 0 && next < (int) roll.voices[(size_t) voice].chords.size() ? next : -1;
}

void afterSlice (const Roll& roll, Note& second)
{
    const auto linked = linkedSlots (roll);
    second.slots.erase (std::remove_if (second.slots.begin(), second.slots.end(), [&linked] (const SlotValue& value)
    {
        return value.number > 0 && (value.number == linked.dynamics || value.number == linked.lyrics || value.number == linked.annotation);
    }), second.slots.end());
}

} // namespace maket::dynamics
