// RollExport.cpp — see RollExport.h.

#include "RollExport.h"
#include "SlotPlan.h"

#include <cmath>

namespace maket::transfer
{

namespace
{
    bool isCurve (const Roll& roll, int number)
    {
        const auto* info = roll.slot (number);
        return info != nullptr && info->type == "function";
    }

    std::pair<double, double> keptRange (const Roll& roll, int number)
    {
        double low = 0.0, high = 1.0;
        if (! slots::rangeOf (roll, number, low, high)) { low = 0.0; high = 1.0; }
        return { low, high };
    }

    bool same (double a, double b)      { return std::abs (a - b) < 1.0e-9; }

    juce::String plain (double value)
    {
        auto text = juce::String (value, 4);
        if (text.containsChar ('.')) { while (text.endsWithChar ('0')) text = text.dropLastCharacters (1); if (text.endsWithChar ('.')) text = text.dropLastCharacters (1); }
        return text == "-0" ? juce::String ("0") : text;
    }
}

std::vector<CurveSlot> curveSlotsInUse (const Roll& roll)
{
    std::map<int, int> counts;
    for (const auto& voice : roll.voices)
        for (const auto& chord : voice.chords)
            for (const auto& note : chord.notes)
                for (const auto& slot : note.slots)
                    if (slot.content.size() > 0 && isCurve (roll, slot.number)) ++counts[slot.number];
    std::vector<CurveSlot> found;
    for (const auto& [number, count] : counts)
    {
        CurveSlot slot;
        slot.number = number;
        slot.name = roll.slot (number)->name;
        std::tie (slot.low, slot.high) = keptRange (roll, number);
        slot.notes = count;
        found.push_back (slot);
    }
    return found;
}

const juce::StringArray& ExportPlan::presets()
{
    static const juce::StringArray names { "maket", "scast", "own" };
    return names;
}

juce::String ExportPlan::titleOf (const juce::String& preset)
{
    return preset == "scast" ? "For ScAst: slot 2 from 0 to 127, slot 3 in dB (-20 to 20)"
         : preset == "own"   ? "Own ranges"
                             : "As Maket keeps them";
}

ExportPlan ExportPlan::of (const juce::String& preset, const Roll& roll)
{
    ExportPlan plan;
    plan.preset = presets().contains (preset) ? preset : juce::String ("maket");
    if (plan.preset == "scast")
    {
        if (isCurve (roll, 2)) plan.ranges[2] = { 0.0, 127.0 };
        if (isCurve (roll, 3)) plan.ranges[3] = { -20.0, 20.0 };
    }
    return plan;
}

std::pair<double, double> ExportPlan::rangeFor (const CurveSlot& slot) const
{
    const auto found = ranges.find (slot.number);
    return found != ranges.end() ? found->second : std::pair<double, double> { slot.low, slot.high };
}

bool ExportPlan::changesNothing (const Roll& roll) const
{
    if (channels.size() == roll.voices.size())
        for (size_t v = 0; v < channels.size(); ++v)
            if (channels[v] != roll.voices[v].midiChannel) return false;
    for (const auto& [number, range] : ranges)
    {
        if (! isCurve (roll, number)) continue;
        const auto kept = keptRange (roll, number);
        if (! same (kept.first, range.first) || ! same (kept.second, range.second)) return false;
    }
    return true;
}

juce::var ExportPlan::toVar() const
{
    auto* object = new juce::DynamicObject();
    object->setProperty ("preset", preset);
    auto* kept = new juce::DynamicObject();
    for (const auto& [number, range] : ranges)
        kept->setProperty (juce::String (number), juce::Array<juce::var> { range.first, range.second });
    object->setProperty ("ranges", juce::var (kept));
    return juce::var (object);
}

void ExportPlan::fromVar (const juce::var& kept)
{
    *this = {};
    const auto* object = kept.getDynamicObject();
    if (object == nullptr) return;
    const auto name = object->getProperty ("preset").toString();
    if (presets().contains (name)) preset = name;
    if (const auto* list = object->getProperty ("ranges").getDynamicObject())
        for (const auto& property : list->getProperties())
        {
            const int number = property.name.toString().getIntValue();
            const auto* pair = property.value.getArray();
            if (number < 1 || number > 30 || pair == nullptr || pair->size() != 2) continue;
            const double low = (double) (*pair)[0], high = (double) (*pair)[1];
            if (high > low) ranges[number] = { low, high };
        }
}

juce::Result readRange (const juce::String& typed, double& low, double& high)
{
    juce::StringArray words;
    words.addTokens (typed.replace (" to ", " ").replaceCharacter (',', '.').replaceCharacter (';', ' '), " \t", "");
    words.removeEmptyStrings();
    const auto isNumber = [] (const juce::String& word)
    {
        return word.containsOnly ("0123456789.-+") && word.containsAnyOf ("0123456789") && word.retainCharacters (".").length() <= 1
               && word.lastIndexOfAnyOf ("+-") <= 0;
    };
    if (words.size() != 2 || ! isNumber (words[0]) || ! isNumber (words[1]))
        return juce::Result::fail ("A range is two numbers, the bottom and the top, such as 0 127.");
    const double first = words[0].getDoubleValue(), second = words[1].getDoubleValue();
    if (! (second > first)) return juce::Result::fail ("The top of a range lies above its bottom.");
    low = first;
    high = second;
    return juce::Result::ok();
}

juce::String rangeText (double low, double high)    { return plain (low) + " " + plain (high); }

juce::Result readChannels (const juce::String& typed, int voices, std::vector<int>& channels)
{
    juce::StringArray words;
    words.addTokens (typed.replaceCharacter (',', ' '), " \t", "");
    words.removeEmptyStrings();
    if (words.size() != voices)
        return juce::Result::fail ("One channel for each of the " + juce::String (voices) + (voices == 1 ? " voice" : " voices") + " is needed; " + juce::String (words.size()) + " are typed.");
    std::vector<int> read;
    for (const auto& word : words)
    {
        if (! word.containsOnly ("0123456789") || word.getIntValue() < 1 || word.getIntValue() > 16)
            return juce::Result::fail ("\"" + word + "\" is no MIDI channel (1 to 16).");
        read.push_back (word.getIntValue());
    }
    channels = read;
    return juce::Result::ok();
}

juce::String channelsText (const Roll& roll)
{
    juce::StringArray words;
    for (const auto& voice : roll.voices) words.add (juce::String (voice.midiChannel));
    return words.joinIntoString (" ");
}

Roll forExport (const Roll& roll, const ExportPlan& plan)
{
    Roll out = roll;
    if (plan.channels.size() == out.voices.size())
    {
        for (size_t v = 0; v < out.voices.size(); ++v) out.voices[v].midiChannel = plan.channels[v];
        slots::writeMidiChannels (out);
    }
    for (const auto& [number, range] : plan.ranges)
    {
        if (! isCurve (out, number) || ! (range.second > range.first)) continue;
        const auto kept = keptRange (out, number);
        if (same (kept.first, range.first) && same (kept.second, range.second)) continue;
        const double from = kept.first, span = kept.second - kept.first, to = range.first, newSpan = range.second - range.first;

        for (auto& voice : out.voices)
            for (auto& chord : voice.chords)
                for (auto& note : chord.notes)
                    for (auto& slot : note.slots)
                    {
                        if (slot.number != number) continue;
                        for (auto& point : slot.content.items)
                            if (point.isList() && point.size() >= 2 && point.items[1].isNumber())
                                point.items[1] = Llll::makeReal (to + (point.items[1].value - from) / span * newSpan);
                    }

        // The slot table names the range the heights now have.
        for (auto& info : out.slotInfo)
        {
            if (info.number != number) continue;
            bool named = false;
            for (auto& item : info.all.items)
                if (item.isList() && item.size() >= 1 && item.items[0].isSymbol ("range"))
                {
                    item.items.resize (1);
                    item.items.push_back (Llll::makeReal (range.first));
                    item.items.push_back (Llll::makeReal (range.second));
                    named = true;
                }
            if (! named)
            {
                Llll item;
                item.items.push_back (Llll::makeSymbol ("range"));
                item.items.push_back (Llll::makeReal (range.first));
                item.items.push_back (Llll::makeReal (range.second));
                info.all.items.push_back (std::move (item));
            }
        }
    }
    return out;
}

} // namespace maket::transfer
