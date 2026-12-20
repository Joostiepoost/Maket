// RollImport.cpp — see RollImport.h.

#include "RollImport.h"

#include <algorithm>
#include <cmath>
#include <set>

namespace maket::transfer
{

namespace
{
    using slots::VoiceEngine;

    bool isCurve (const Roll& roll, int number)
    {
        const auto* info = roll.slot (number);
        return info != nullptr && info->type == "function";
    }

    /** Curve slots that notes hold something in and whose range the roll's table does not name: the span of their numbers. */
    std::vector<Preview::OpenRange> openRangesOf (const Roll& roll)
    {
        struct Span { double low = 1.0e300, high = -1.0e300; int notes = 0; };
        std::map<int, Span> spans;
        for (const auto& voice : roll.voices)
            for (const auto& chord : voice.chords)
                for (const auto& note : chord.notes)
                    for (const auto& slot : note.slots)
                    {
                        double low = 0.0, high = 0.0;
                        if (slot.content.size() == 0 || ! isCurve (roll, slot.number) || slots::rangeOf (roll, slot.number, low, high)) continue;
                        auto& span = spans[slot.number];
                        ++span.notes;
                        for (const auto& point : slot.content.items)
                            if (point.isList() && point.size() >= 2 && point.items[1].isNumber())
                            {
                                span.low = std::min (span.low, point.items[1].value);
                                span.high = std::max (span.high, point.items[1].value);
                            }
                    }
        std::vector<Preview::OpenRange> found;
        for (const auto& [number, span] : spans)
        {
            Preview::OpenRange open;
            open.slot = number;
            open.name = roll.slot (number)->name;
            open.notes = span.notes;
            // What the numbers look like: within 0 to 1; a gain in dB; MIDI's 0 to 127; else what they span.
            if (span.low >= 0.0 && span.high <= 1.0)            { open.low = 0.0;   open.high = 1.0; }
            else if (span.low < 0.0 && span.low >= -20.0 && span.high <= 20.0) { open.low = -20.0; open.high = 20.0; }
            else if (span.low >= 0.0 && span.high <= 127.0)     { open.low = 0.0;   open.high = 127.0; }
            else                                                { open.low = std::floor (std::min (0.0, span.low)); open.high = std::ceil (span.high); }
            found.push_back (open);
        }
        return found;
    }

    void nameRange (Roll& roll, int number, double low, double high)
    {
        for (auto& info : roll.slotInfo)
        {
            if (info.number != number) continue;
            Llll item;
            item.items.push_back (Llll::makeSymbol ("range"));
            item.items.push_back (Llll::makeReal (low));
            item.items.push_back (Llll::makeReal (high));
            bool named = false;
            for (auto& existing : info.all.items)
                if (existing.isList() && existing.size() >= 1 && existing.items[0].isSymbol ("range")) { existing = item; named = true; }
            if (! named) info.all.items.push_back (std::move (item));
        }
    }

    /** Moves slot contents and their table entries to other numbers, all at once (so that two slots can change
        places). What stood at a number something moves to, and did not move away itself, is gone. */
    int moveSlots (Roll& roll, const std::map<int, int>& moves, int* overwritten = nullptr)
    {
        if (moves.empty()) return 0;
        std::set<int> targets, sources;
        for (const auto& [from, to] : moves) { sources.insert (from); targets.insert (to); }
        int moved = 0;
        for (auto& voice : roll.voices)
            for (auto& chord : voice.chords)
                for (auto& note : chord.notes)
                {
                    std::vector<SlotValue> kept;
                    for (auto& slot : note.slots)
                    {
                        const auto move = moves.find (slot.number);
                        if (move != moves.end()) { slot.number = move->second; ++moved; kept.push_back (std::move (slot)); }
                        else if (targets.count (slot.number) == 0) kept.push_back (std::move (slot));
                        else if (overwritten != nullptr && slot.content.size() > 0) ++*overwritten;
                    }
                    std::stable_sort (kept.begin(), kept.end(), [] (const SlotValue& a, const SlotValue& b) { return a.number < b.number; });
                    note.slots = std::move (kept);
                }
        std::vector<SlotInfo> table;
        for (auto& info : roll.slotInfo)
        {
            const auto move = moves.find (info.number);
            if (move != moves.end()) { info.number = move->second; table.push_back (std::move (info)); }
            else if (targets.count (info.number) == 0) table.push_back (std::move (info));
        }
        std::stable_sort (table.begin(), table.end(), [] (const SlotInfo& a, const SlotInfo& b) { return a.number < b.number; });
        roll.slotInfo = std::move (table);
        return moved;
    }

    void setEngines (Roll& roll, const ImportPlan& plan)
    {
        if (plan.engines == "channels") slots::enginesFromChannels (roll);
        else if (slots::isEngineId (plan.engines))
            for (int v = 0; v < (int) roll.voices.size(); ++v) slots::setEngine (roll, v, slots::engineFromId (plan.engines, VoiceEngine::conTimbre), false);
        slots::nameEngines (roll);          // whatever is not named yet: Maket's guess, written down
        for (int v = 0; v < (int) roll.voices.size(); ++v)
        {
            const auto own = plan.voiceEngines.find (roll.voices[(size_t) v].name);
            if (own != plan.voiceEngines.end() && slots::isEngineId (own->second))
                slots::setEngine (roll, v, slots::engineFromId (own->second, VoiceEngine::conTimbre), false);
        }
    }

    /** Everything of the plan up to the project's table. */
    void prepare (Roll& roll, const ImportPlan& plan, Imported& done, int* overwritten = nullptr)
    {
        const auto open = openRangesOf (roll);
        for (const auto& slot : open)
        {
            const auto named = plan.ranges.find (slot.slot);
            if (named != plan.ranges.end() && named->second.second > named->second.first) nameRange (roll, slot.slot, named->second.first, named->second.second);
            else if (plan.applyTable) nameRange (roll, slot.slot, slot.low, slot.high);     // the guess, so that the heights are brought to 0 to 1 rightly
        }
        if (plan.applyTable) done.moved = moveSlots (roll, plan.moves, overwritten);
        setEngines (roll, plan);
        for (auto& voice : roll.voices)
        {
            const auto becomes = plan.voiceNames.find (voice.name);
            if (becomes != plan.voiceNames.end() && becomes->second.isNotEmpty() && becomes->second != voice.name
                && slots::engineFromId (voice.engine, VoiceEngine::synth) == VoiceEngine::conTimbre)
            {
                voice.name = becomes->second;
                ++done.renamed;
            }
        }
    }

    // What is chosen for single voices, by their names. Written as a list of pairs, not as an object with the names
    // as its keys: a voice may have no name, and a JSON object with an empty key cannot be read back (found on
    // Joost's Mac on 20 Dec 2026: a project whose import choices named a voice without a name did not open again).
    juce::var mapVar (const std::map<juce::String, juce::String>& map)
    {
        juce::Array<juce::var> pairs;
        for (const auto& [key, value] : map) pairs.add (juce::Array<juce::var> { key, value });
        return juce::var (pairs);
    }

    void readMap (const juce::var& kept, std::map<juce::String, juce::String>& map)
    {
        if (const auto* pairs = kept.getArray())
        {
            for (const auto& pair : *pairs)
                if (const auto* both = pair.getArray(); both != nullptr && both->size() == 2)
                    map[(*both)[0].toString()] = (*both)[1].toString();
            return;
        }
        // As written until stage 11a: an object, the names as keys (`unnamedVoiceKey` stands in a repaired file for the empty one).
        if (const auto* object = kept.getDynamicObject())
            for (const auto& property : object->getProperties())
                map[property.name.toString() == ImportPlan::unnamedVoiceKey ? juce::String() : property.name.toString()] = property.value.toString();
    }
}

bool ImportPlan::changesNothing() const
{
    return engines == "guess" && voiceEngines.empty() && voiceNames.empty() && ! applyTable && ranges.empty();
}

juce::var ImportPlan::toVar() const
{
    auto* object = new juce::DynamicObject();
    if (name.isNotEmpty()) object->setProperty ("name", name);
    object->setProperty ("engines", engines);
    if (! voiceEngines.empty()) object->setProperty ("voiceEngines", mapVar (voiceEngines));
    if (! voiceNames.empty()) object->setProperty ("voiceNames", mapVar (voiceNames));
    object->setProperty ("applyTable", applyTable);
    if (! moves.empty()) object->setProperty ("moves", movesText (moves));
    if (! ranges.empty())
    {
        auto* kept = new juce::DynamicObject();
        for (const auto& [number, range] : ranges) kept->setProperty (juce::String (number), juce::Array<juce::var> { range.first, range.second });
        object->setProperty ("ranges", juce::var (kept));
    }
    if (midiCurves) object->setProperty ("midiCurves", true);       // stage 10a
    if (midiPerTrack) object->setProperty ("midiPerTrack", true);
    if (midiCents.trim().isNotEmpty()) object->setProperty ("midiCents", midiCents.trim());
    {
        // Stage 10c: the choices for SPEAR analyses, where they differ from the standard.
        const ImportPlan standard;
        if (spearWay != standard.spearWay) object->setProperty ("spearWay", spearWay);
        if (spearGlides != standard.spearGlides) object->setProperty ("spearGlides", spearGlides);
        if (std::abs (spearShortest - standard.spearShortest) > 1.0e-9) object->setProperty ("spearShortest", spearShortest);
        if (std::abs (spearSoftest - standard.spearSoftest) > 1.0e-9) object->setProperty ("spearSoftest", spearSoftest);
        if (spearMost != standard.spearMost) object->setProperty ("spearMost", spearMost);
        if (std::abs (spearStep - standard.spearStep) > 1.0e-9) object->setProperty ("spearStep", spearStep);
        if (spearVoices != standard.spearVoices) object->setProperty ("spearVoices", spearVoices);
    }
    return juce::var (object);
}

void ImportPlan::fromVar (const juce::var& kept)
{
    *this = {};
    const auto* object = kept.getDynamicObject();
    if (object == nullptr) return;
    name = object->getProperty ("name").toString();
    const auto how = object->getProperty ("engines").toString();
    if (how == "guess" || how == "channels" || slots::isEngineId (how)) engines = how;
    readMap (object->getProperty ("voiceEngines"), voiceEngines);
    readMap (object->getProperty ("voiceNames"), voiceNames);
    applyTable = (bool) object->getProperty ("applyTable");
    midiCurves = (bool) object->getProperty ("midiCurves");
    midiPerTrack = (bool) object->getProperty ("midiPerTrack");
    midiCents = object->getProperty ("midiCents").toString();
    if (object->hasProperty ("spearWay")) spearWay = object->getProperty ("spearWay").toString();
    if (object->hasProperty ("spearGlides")) spearGlides = (bool) object->getProperty ("spearGlides");
    if (object->hasProperty ("spearShortest")) spearShortest = (double) object->getProperty ("spearShortest");
    if (object->hasProperty ("spearSoftest")) spearSoftest = (double) object->getProperty ("spearSoftest");
    if (object->hasProperty ("spearMost")) spearMost = (int) object->getProperty ("spearMost");
    if (object->hasProperty ("spearStep")) spearStep = (double) object->getProperty ("spearStep");
    if (object->hasProperty ("spearVoices")) spearVoices = juce::jlimit (1, 16, (int) object->getProperty ("spearVoices"));
    std::map<int, int> read;
    if (readMoves (object->getProperty ("moves").toString(), read).wasOk()) moves = read;
    if (const auto* list = object->getProperty ("ranges").getDynamicObject())
        for (const auto& property : list->getProperties())
        {
            const int number = property.name.toString().getIntValue();
            const auto* pair = property.value.getArray();
            if (number >= 1 && number <= 30 && pair != nullptr && pair->size() == 2 && (double) (*pair)[1] > (double) (*pair)[0])
                ranges[number] = { (double) (*pair)[0], (double) (*pair)[1] };
        }
}

juce::Result readMoves (const juce::String& typed, std::map<int, int>& moves)
{
    std::map<int, int> read;
    std::set<int> targets;
    juce::StringArray parts;
    parts.addTokens (typed, ",;\n", "");
    for (auto part : parts)
    {
        part = part.trim();
        if (part.isEmpty()) continue;
        juce::StringArray words;
        words.addTokens (part.replace ("to", " ").replace (">", " ").replace ("-", " "), " \t", "");
        words.removeEmptyStrings();
        if (words.size() != 2 || ! words[0].containsOnly ("0123456789") || ! words[1].containsOnly ("0123456789"))
            return juce::Result::fail ("\"" + part + "\": a move is two slot numbers, such as 6 to 3.");
        const int from = words[0].getIntValue(), to = words[1].getIntValue();
        if (from < 1 || from > 30 || to < 1 || to > 30) return juce::Result::fail ("\"" + part + "\": slots are numbered 1 to 30.");
        if (from == to) return juce::Result::fail ("\"" + part + "\": that slot is there already.");
        if (read.count (from) > 0) return juce::Result::fail ("Slot " + juce::String (from) + " is moved twice.");
        if (targets.count (to) > 0) return juce::Result::fail ("Two slots are moved to slot " + juce::String (to) + ".");
        read[from] = to;
        targets.insert (to);
    }
    moves = read;
    return juce::Result::ok();
}

juce::String movesText (const std::map<int, int>& moves)
{
    juce::StringArray parts;
    for (const auto& [from, to] : moves) parts.add (juce::String (from) + " to " + juce::String (to));
    return parts.joinIntoString (", ");
}

Preview preview (const Roll& roll, const ImportPlan& plan, const slots::Plan& table, const juce::StringArray& orchestra)
{
    Preview shown;
    for (const auto& open : openRangesOf (roll))
    {
        auto line = open;
        const auto named = plan.ranges.find (open.slot);
        if (named != plan.ranges.end()) { line.low = named->second.first; line.high = named->second.second; }
        shown.openRanges.push_back (line);
    }

    const auto guesses = playing::defaultEngines (roll);
    Roll after = roll;
    Imported done;
    int overwritten = 0;
    ImportPlan withoutNames = plan;
    withoutNames.voiceNames.clear();            // the lines show the file's names
    prepare (after, withoutNames, done, &overwritten);
    for (size_t v = 0; v < roll.voices.size(); ++v)
    {
        Preview::VoiceLine line;
        line.name = roll.voices[v].name;
        line.channel = roll.voices[v].midiChannel;
        line.guess = slots::engineId (v < guesses.size() ? guesses[v] : VoiceEngine::synth);
        line.byChannel = slots::engineId (slots::engineOfChannel (line.channel, v < guesses.size() ? guesses[v] : VoiceEngine::synth));
        line.engine = after.voices[v].engine;
        line.conTimbre = line.engine == slots::engineId (VoiceEngine::conTimbre);
        line.known = orchestra.contains (line.name);
        const auto becomes = plan.voiceNames.find (line.name);
        if (line.conTimbre && becomes != plan.voiceNames.end() && becomes->second != line.name) line.becomes = becomes->second;
        shown.voices.push_back (line);
    }

    if (overwritten > 0)
        shown.lost.add (juce::String (overwritten) + (overwritten == 1 ? " note loses" : " notes lose") + " what stood in a slot that another slot is moved to");
    shown.notesLosing = overwritten;
    if (plan.applyTable)
    {
        const auto fit = slots::examine (after, table);
        for (const auto& line : fit.lines)
            if (! line.kept)
                shown.lost.add ("slot " + juce::String (line.number) + " (" + line.oldName + ", " + line.oldKind + "): " + juce::String (line.notes)
                                + (line.notes == 1 ? " note loses it" : " notes lose it") + "; the project keeps " + line.meaning + " there");
        shown.notesLosing += fit.notesLosing;
    }
    return shown;
}

juce::String Imported::summary() const
{
    juce::StringArray parts;
    if (tableApplied) parts.add ("the project's slot table applied");
    if (moved > 0) parts.add (juce::String (moved) + (moved == 1 ? " slot content moved" : " slot contents moved"));
    if (notesLosing > 0) parts.add (juce::String (notesLosing) + (notesLosing == 1 ? " slot content lost" : " slot contents lost"));
    if (renamed > 0) parts.add (juce::String (renamed) + (renamed == 1 ? " voice renamed" : " voices renamed"));
    return parts.joinIntoString (", ");
}

Imported apply (Roll& roll, const ImportPlan& plan, const slots::Plan& table)
{
    Imported done;
    int overwritten = 0;
    prepare (roll, plan, done, &overwritten);
    done.notesLosing = overwritten;
    if (plan.applyTable)
    {
        done.notesLosing += slots::examine (roll, table).notesLosing;
        slots::apply (roll, table);
        done.tableApplied = true;
    }
    slots::writeMidiChannels (roll);
    return done;
}

} // namespace maket::transfer
