// SlotEdit.cpp — see SlotEdit.h.

#include "SlotEdit.h"
#include "Dynamics.h"
#include "../Formats/LlllText.h"

#include <algorithm>
#include <cmath>

namespace maket::slots
{

std::vector<Shown> shownSlots (const Roll& roll, int voice, const Plan& plan)
{
    std::vector<Shown> shown;
    if (voice < 0 || voice >= (int) roll.voices.size()) return shown;

    if (follows (roll, plan))
    {
        const auto engine = enginesOf (roll)[(size_t) voice];
        for (const auto& p : plan.all())
            if (const auto label = plan.labelFor (p.number, engine); label.isNotEmpty())
                shown.push_back ({ p.number, label, p.kind });
        return shown;
    }

    // The roll's own table: every slot it defines.
    for (int number = 1; number <= Plan::lastSlot; ++number)
        if (const auto* info = roll.slot (number))
            if (info->type.isNotEmpty() && info->type != "none")
                shown.push_back ({ number, info->name.isNotEmpty() ? info->name : "slot " + juce::String (number), info->type });
    return shown;
}

Shown shownSlot (const Roll& roll, int voice, const Plan& plan, int number)
{
    for (const auto& s : shownSlots (roll, voice, plan))
        if (s.number == number) return s;
    return {};
}

int neighbourSlot (const Roll& roll, int voice, const Plan& plan, int number, int step)
{
    const auto shown = shownSlots (roll, voice, plan);
    if (shown.empty()) return 0;
    const int count = (int) shown.size();
    int at = -1;
    for (int i = 0; i < count; ++i)
        if (shown[(size_t) i].number == number) at = i;
    if (at < 0)
    {
        // From a slot the voice does not show: the nearest one in that direction.
        for (int i = 0; i < count; ++i)
        {
            const int n = shown[(size_t) (step > 0 ? i : count - 1 - i)].number;
            if (step > 0 ? n > number : n < number) return n;
        }
        return shown[(size_t) (step > 0 ? 0 : count - 1)].number;
    }
    return shown[(size_t) (((at + (step > 0 ? 1 : -1)) % count + count) % count)].number;
}

bool isTyped (const juce::String& kind)     { return kind == "text" || kind == "llll" || kind == "dynamics"; }      // (dynamics: stage 4e.6)

bool holds (const Note& note, int number)
{
    const auto* s = note.slot (number);
    return s != nullptr && s->content.size() > 0;
}

juce::String contentText (const Note& note, int number, const juce::String& kind)
{
    const auto* s = note.slot (number);
    if (s == nullptr || s->content.size() == 0) return {};
    if (kind == "dynamics") return dynamics::toText (dynamics::fromContent (s->content));      // as it is typed: "p< f"
    if (kind == "text")
    {
        // A text is one word to bach; a file that holds several is read as their line.
        juce::StringArray words;
        for (const auto& item : s->content.items) words.add (item.isSymbol() ? item.text : writeLlllAtom (item));
        return words.joinIntoString (" ");
    }
    // bach's text on one line: the writer breaks long or nested lists over lines, a window wraps by itself.
    juce::StringArray words;
    words.addTokens (writeLlllText (s->content), " \t\r\n", "\"");
    words.removeEmptyStrings();
    return words.joinIntoString (" ");
}

juce::Result setContent (Roll& roll, const std::vector<NoteRef>& notes, int number, const juce::String& kind, const juce::String& typed, bool& changed)
{
    changed = false;
    if (number < 1 || number > Plan::lastSlot) return juce::Result::fail ("A note has the slots 1 to 30.");
    const auto text = typed.trim();

    Llll content;
    if (text.isNotEmpty())
    {
        if (kind == "text") content.items.push_back (Llll::makeSymbol (text));
        else if (kind == "dynamics") content = dynamics::toContent (dynamics::parse (text));       // as bach saves them
        else
        {
            const auto read = readLlllText (text, content);
            if (read.failed()) return juce::Result::fail ("That cannot be read as a message: " + read.getErrorMessage());
        }
    }
    const auto wanted = writeLlllText (content);

    for (const auto& r : notes)
    {
        auto* note = edit::noteAt (roll, r);
        if (note == nullptr || edit::isLocked (roll, r)) continue;
        auto found = note->slots.end();
        for (auto it = note->slots.begin(); it != note->slots.end(); ++it)
            if (it->number == number) found = it;
        if (content.items.empty())
        {
            if (found == note->slots.end()) continue;
            note->slots.erase (found);
            changed = true;
            continue;
        }
        if (found != note->slots.end())
        {
            if (writeLlllText (found->content) == wanted) continue;
            found->content = content;
        }
        else
        {
            SlotValue value;
            value.number = number;
            value.content = content;
            // In the order of the numbers, as bach writes them.
            auto before = note->slots.begin();
            while (before != note->slots.end() && before->number < number) ++before;
            note->slots.insert (before, std::move (value));
        }
        changed = true;
    }
    return juce::Result::ok();
}

void gatherPrograms (const Roll& roll, const juce::String& voiceName, juce::StringArray& names)
{
    const auto engines = enginesOf (roll);
    for (size_t v = 0; v < roll.voices.size(); ++v)
    {
        const auto& voice = roll.voices[v];
        if (engines[v] != VoiceEngine::conTimbre || (voiceName.isNotEmpty() && voice.playsOn() != voiceName.trim())) continue;     // (stage 7b: by its instrument)
        for (const auto& chord : voice.chords)
            for (const auto& note : chord.notes)
                if (const auto text = contentText (note, 1, "text"); text.isNotEmpty()) names.addIfNotAlreadyThere (text);
    }
}

// --- Stage 4e.4: the real values of a curve ---

juce::String Unit::text (double shown) const
{
    const int decimals = std::abs (high - low) >= 20.0 ? 1 : std::abs (high - low) >= 2.0 ? 2 : 3;
    auto number = juce::String (shown, decimals);
    if (number.containsChar ('.'))
    {
        while (number.endsWithChar ('0')) number = number.dropLastCharacters (1);
        if (number.endsWithChar ('.')) number = number.dropLastCharacters (1);
    }
    if (number == "-0") number = "0";
    return suffix.isEmpty() ? number : number + " " + suffix;
}

Unit unitOf (const Roll& roll, int voice, const Plan& plan, int number)
{
    Unit unit;
    const auto frame = curves::frameOf (roll, number, 0.0);
    if (! follows (roll, plan))
    {
        // The roll's own table: its range is what is kept and what is shown.
        unit.low = frame.yLow;
        unit.high = frame.yHigh;
        const double span = unit.high - unit.low;
        unit.step = span >= 50.0 ? 1.0 : span >= 5.0 ? 0.5 : span / 20.0;
        if (const auto* info = roll.slot (number))
            if (const auto* shown = info->all.find ("representation"))
            {
                // One word names the heights' unit; of two the second does (the first is for the way across).
                const int at = shown->size() >= 3 ? 2 : 1;
                if (shown->size() > at && (*shown)[at].isSymbol()) unit.suffix = (*shown)[at].text;
            }
        return unit;
    }

    const auto engines = enginesOf (roll);
    const auto engine = voice >= 0 && voice < (int) engines.size() ? engines[(size_t) voice] : VoiceEngine::open;
    if ((engine == VoiceEngine::conTimbre || engine == VoiceEngine::soundfont) && number == 3)     // (the soundfont's volume, stage 4g.2)
                                                                { unit.low = -20.0; unit.high = 20.0; unit.suffix = "dB"; unit.step = 1.0; }
    else if ((engine == VoiceEngine::conTimbre && number == 2) || engine == VoiceEngine::midi)
                                                                { unit.low = 0.0; unit.high = 127.0; unit.step = 1.0; }
    return unit;
}

double shownValue (const curves::Frame& frame, const Unit& unit, double kept)
{
    const double span = frame.yHigh - frame.yLow;
    const double part = span > 0.0 ? (kept - frame.yLow) / span : 0.0;
    return unit.low + part * (unit.high - unit.low);
}

double keptValue (const curves::Frame& frame, const Unit& unit, double shown)
{
    const double span = unit.high - unit.low;
    const double part = std::abs (span) > 0.0 ? (shown - unit.low) / span : 0.0;
    return juce::jlimit (frame.yLow, frame.yHigh, frame.yLow + part * (frame.yHigh - frame.yLow));
}

std::vector<double> snapHeights (const curves::Frame& frame, const Unit& unit)
{
    if (! frame.ySnap.empty()) return frame.ySnap;
    std::vector<double> kept;
    const double low = std::min (unit.low, unit.high), high = std::max (unit.low, unit.high);
    for (double shown : curves::steps (low, high, unit.step)) kept.push_back (keptValue (frame, unit, shown));
    std::sort (kept.begin(), kept.end());
    return kept;
}

std::vector<int> curveSlots (const Roll& roll)
{
    std::vector<int> numbers;
    for (const auto& info : roll.slotInfo)
        if (info.type == "function" && info.temporalMode != "none") numbers.push_back (info.number);
    std::sort (numbers.begin(), numbers.end());
    return numbers;
}

} // namespace maket::slots
