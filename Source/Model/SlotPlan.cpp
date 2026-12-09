// SlotPlan.cpp — see SlotPlan.h.

#include "SlotPlan.h"

#include <cmath>
#include <map>

namespace maket::slots
{

const std::vector<VoiceEngine>& allEngines()
{
    static const std::vector<VoiceEngine> all { VoiceEngine::conTimbre, VoiceEngine::synth, VoiceEngine::soundfont,
                                                VoiceEngine::midi, VoiceEngine::open, VoiceEngine::silent };
    return all;
}

juce::String engineId (VoiceEngine e)
{
    switch (e)
    {
        case VoiceEngine::conTimbre:    return "conTimbre";
        case VoiceEngine::synth:        return "synth";
        case VoiceEngine::soundfont:    return "soundfont";
        case VoiceEngine::midi:         return "midi";
        case VoiceEngine::open:         return "open";
        case VoiceEngine::silent:       break;
    }
    return "silent";
}

juce::String engineLabel (VoiceEngine e)
{
    return e == VoiceEngine::midi ? juce::String ("VSTi/MIDI") : engineId (e);
}

VoiceEngine engineFromId (const juce::String& id, VoiceEngine fallback)
{
    for (auto e : allEngines())
        if (engineId (e) == id) return e;
    return fallback;
}

bool isEngineId (const juce::String& id)
{
    for (auto e : allEngines())
        if (engineId (e) == id) return true;
    return false;
}

bool sounds (VoiceEngine e)
{
    return e == VoiceEngine::conTimbre || e == VoiceEngine::synth || e == VoiceEngine::soundfont;      // (the soundfont from stage 4g.2)
}

VoiceEngine engineOfChannel (int channel, VoiceEngine fallback)
{
    switch (channel)
    {
        case 1:             return VoiceEngine::conTimbre;
        case 2:             return VoiceEngine::midi;
        case 3: case 5:     return VoiceEngine::synth;
        case 4:             return VoiceEngine::silent;
        case 6:             return VoiceEngine::soundfont;
        case 7: case 8:     return VoiceEngine::open;
        default:            break;
    }
    return fallback;
}

int channelOf (VoiceEngine e)
{
    switch (e)
    {
        case VoiceEngine::conTimbre:    return 1;
        case VoiceEngine::midi:         return 2;
        case VoiceEngine::synth:        return 5;
        case VoiceEngine::open:         return 7;
        case VoiceEngine::silent:       return 4;
        case VoiceEngine::soundfont:    return 6;
    }
    return 0;
}

// --- The table ------------------------------------------------------------------------

namespace
{
    bool isLane (int number)        { return (number >= 5 && number <= 19) || (number >= 25 && number <= Plan::lastSlot); }

    Planned planned (int number, const char* kind, const juce::String& name, const char* key, bool general = false)
    {
        Planned p;
        p.number = number;
        p.kind = kind;
        p.name = name;
        p.key = key;
        p.general = general;
        return p;
    }

    Planned lane (int number)
    {
        // The keys Joost gave the first lanes (3 Dec 2026): P and I for 5 and 6, then W X C B N Y U J K for 7 to 15.
        static const char* const keys[] = { "p", "i", "w", "x", "c", "b", "n", "y", "u", "j", "k" };
        return planned (number, "function", "lane " + juce::String (number), number >= 5 && number <= 15 ? keys[number - 5] : "");
    }

    Llll symbol (const juce::String& s)     { return Llll::makeSymbol (s); }

    Llll pair (const char* name, std::initializer_list<Llll> values = {})
    {
        Llll p;
        p.items.push_back (symbol (name));
        for (const auto& v : values) p.items.push_back (v);
        return p;
    }

    /** The colours of the slots, as red, green, blue from 0 to 1: one per kind of use. */
    Llll colourOf (const Planned& p)
    {
        struct Rgb { double r, g, b; };
        const Rgb c = p.number == 1 ? Rgb { 0.18, 0.59, 0.17 }
                    : p.number == 2 ? Rgb { 0.76, 0.13, 0.13 }
                    : p.number == 3 ? Rgb { 0.05, 0.30, 0.87 }
                    : p.number == 4 ? Rgb { 0.46, 0.41, 0.09 }
                    : p.general     ? Rgb { 0.35, 0.35, 0.35 }
                    : p.kind == "function" ? Rgb { 0.51, 0.23, 0.69 }
                                           : Rgb { 0.84, 0.59, 0.03 };
        return pair ("color", { Llll::makeReal (c.r), Llll::makeReal (c.g), Llll::makeReal (c.b), Llll::makeReal (1.0) });
    }

    /** One slot as bach writes its definition; the entries and their order are those of Joost's own tables. */
    SlotInfo asInfo (const Planned& p)
    {
        Llll def;
        def.items.push_back (Llll::makeInteger (p.number));
        def.items.push_back (pair ("name", { symbol (p.name) }));
        def.items.push_back (pair ("type", { symbol (p.kind) }));
        def.items.push_back (pair ("key", { p.key.isEmpty() ? Llll::makeInteger (0) : symbol (p.key) }));
        const bool curve = p.kind == "function";
        if (curve)
        {
            def.items.push_back (pair ("range", { Llll::makeReal (0.0), Llll::makeReal (1.0) }));
            def.items.push_back (pair ("slope", { Llll::makeReal (0.0) }));
            def.items.push_back (pair ("representation"));
            def.items.push_back (pair ("grid"));
            def.items.push_back (pair ("ysnap"));
            def.items.push_back (pair ("domain", { Llll::makeReal (0.0), Llll::makeReal (1.0) }));
            def.items.push_back (pair ("domainslope", { Llll::makeReal (0.0) }));
        }
        if (p.kind != "dynamics" && p.kind != "articulations" && p.kind != "notehead") def.items.push_back (colourOf (p));
        // The points of a curve stand in milliseconds from the note's start, as in Joost's rolls.
        def.items.push_back (pair ("temporalmode", { symbol (curve ? "milliseconds" : "none") }));
        def.items.push_back (pair ("extend", { Llll::makeInteger (0) }));
        if (curve)                      def.items.push_back (pair ("width", { symbol ("auto") }));
        else if (p.kind == "dynamics")  def.items.push_back (pair ("width", { Llll::makeReal (70.0) }));
        else if (p.kind == "articulations" || p.kind == "notehead") def.items.push_back (pair ("width", { Llll::makeReal (110.0) }));
        else                            def.items.push_back (pair ("width", { Llll::makeReal (100.0) }));
        def.items.push_back (pair ("height", { symbol ("auto") }));
        def.items.push_back (pair ("copywhensplit", { Llll::makeInteger (p.kind == "text" || p.kind == "dynamics" ? 0 : 1) }));
        def.items.push_back (pair ("access", { symbol ("readandwrite") }));
        def.items.push_back (pair ("follownotehead", { Llll::makeInteger (0) }));

        SlotInfo info;
        info.number = p.number;
        info.name = p.name;
        info.type = p.kind;
        info.key = p.key;
        info.temporalMode = curve ? "milliseconds" : "none";
        info.all = std::move (def);
        return info;
    }

    /** The broad kind of a slot type of bach: text, llll, function, or the type itself. */
    juce::String broad (const juce::String& type)   { return type; }
}

Plan::Plan()
{
    table.push_back (planned (1, "text", "sound", "t"));
    table.push_back (planned (2, "function", "level", "m"));
    table.push_back (planned (3, "function", "depth", "v"));
    table.push_back (planned (4, "llll", "message", "o"));
    for (int n = 5; n <= 19; ++n) table.push_back (lane (n));
    table.push_back (planned (20, "dynamics", "dynamics", "d", true));
    table.push_back (planned (21, "text", "lyrics", "l", true));
    table.push_back (planned (22, "articulations", "articulations", "r", true));
    table.push_back (planned (23, "notehead", "notehead", "h", true));
    table.push_back (planned (24, "text", "annotation", "a", true));
    for (int n = 25; n <= lastSlot; ++n) table.push_back (lane (n));
}

const Planned* Plan::slot (int number) const
{
    for (const auto& p : table)
        if (p.number == number) return &p;
    return nullptr;
}

juce::String Plan::labelFor (int number, VoiceEngine engine) const
{
    const auto* p = slot (number);
    if (p == nullptr) return {};
    if (p->general) return p->name;
    if (p->added)   return engine == VoiceEngine::open ? p->name
                         : engine == VoiceEngine::midi && p->kind == "function" ? "lane " + juce::String (number) : juce::String();   // a curve still serves as a lane

    switch (engine)
    {
        case VoiceEngine::conTimbre:
            return number == 1 ? "program" : number == 2 ? "ctdynamic" : number == 3 ? "gain" : number == 4 ? "messages" : "";
        case VoiceEngine::synth:
            return number == 1 ? "sound" : number == 2 ? "amplitude" : number == 3 ? "waveshape" : number == 4 ? "filter type"
                 : number == 5 ? "cutoff" : number == 6 ? "resonance" : "";
        case VoiceEngine::soundfont:
            return number == 1 ? "program" : number == 2 ? "amplitude" : number == 3 ? "volume" : number == 4 ? "filter type"
                 : number == 5 ? "cutoff" : number == 6 ? "resonance" : "";      // (4 to 6: the filter, from stage 4g.2)
        case VoiceEngine::midi:
            return number == 1 ? juce::String ("CCs, preset") : number == 2 ? juce::String ("CC1") : number == 3 ? juce::String ("CC11")     // (Joost, 6 Dec: CC1 on M, CC11 on V)
                 : isLane (number) ? "lane " + juce::String (number) : juce::String();
        case VoiceEngine::open:
            return number <= 4 ? p->name : juce::String();
        case VoiceEngine::silent:
            break;
    }
    return {};
}

juce::String Plan::describe (int number) const
{
    const auto* p = slot (number);
    if (p == nullptr) return {};
    if (p->general) return p->name;
    juce::StringArray uses;
    for (auto engine : { VoiceEngine::conTimbre, VoiceEngine::synth, VoiceEngine::soundfont, VoiceEngine::midi, VoiceEngine::open })
        if (const auto label = labelFor (number, engine); label.isNotEmpty() && ! (engine == VoiceEngine::open && ! p->added))
            uses.add (engineLabel (engine) + " " + label);
    return uses.joinIntoString (", ");
}

std::vector<int> Plan::slotsOf (VoiceEngine engine) const
{
    std::vector<int> own, general;
    for (const auto& p : table)
        if (labelFor (p.number, engine).isNotEmpty()) (p.general ? general : own).push_back (p.number);
    own.insert (own.end(), general.begin(), general.end());
    return own;
}

std::vector<int> Plan::freeNumbers() const
{
    std::vector<int> free;
    for (int n = lastSlot; n >= 7; --n)             // 5 and 6 are the synth's
        if (const auto* p = slot (n))
            if (isLane (n) && ! p->added) free.push_back (n);
    return free;
}

juce::Result Plan::add (int number, const juce::String& name, const juce::String& kind)
{
    if (kind != "text" && kind != "llll" && kind != "function") return juce::Result::fail ("A slot of the open type is a text, an llll or a curve.");
    const auto clean = name.trim();
    if (clean.isEmpty()) return juce::Result::fail ("The slot needs a name.");
    const auto free = freeNumbers();
    if (std::find (free.begin(), free.end(), number) == free.end())
        return juce::Result::fail ("Slot " + juce::String (number) + " is not free: an added slot takes the place of one of the lanes 7 to 19 and 25 to 30.");
    for (auto& p : table)
        if (p.number == number)
        {
            p.kind = kind;
            p.name = clean;
            p.key = {};
            p.added = true;
        }
    return juce::Result::ok();
}

bool Plan::remove (int number)
{
    for (auto& p : table)
        if (p.number == number && p.added)
        {
            p = lane (number);
            return true;
        }
    return false;
}

std::vector<SlotInfo> Plan::slotInfo() const
{
    std::vector<SlotInfo> all;
    for (const auto& p : table) all.push_back (asInfo (p));
    return all;
}

juce::var Plan::toVar() const
{
    juce::Array<juce::var> added;
    for (const auto& p : table)
        if (p.added)
        {
            auto* object = new juce::DynamicObject();
            object->setProperty ("number", p.number);
            object->setProperty ("name", p.name);
            object->setProperty ("kind", p.kind);
            added.add (juce::var (object));
        }
    return added;
}

void Plan::fromVar (const juce::var& value)
{
    *this = Plan();
    if (const auto* list = value.getArray())
        for (const auto& item : *list)
            if (const auto* object = item.getDynamicObject())
                add ((int) object->getProperty ("number"), object->getProperty ("name").toString(), object->getProperty ("kind").toString());
}

// --- A roll and the plan ----------------------------------------------------------------

bool rangeOf (const Roll& roll, int number, double& low, double& high)
{
    const auto* info = roll.slot (number);
    if (info == nullptr) return false;
    const auto* range = info->all.find ("range");
    if (range == nullptr || range->size() < 3 || ! (*range)[1].isNumber() || ! (*range)[2].isNumber()) return false;
    low = (*range)[1].value;
    high = (*range)[2].value;
    return high > low;
}

bool follows (const Roll& roll, const Plan& plan)
{
    if (roll.slotInfo.size() != plan.all().size()) return false;
    for (const auto& p : plan.all())
    {
        const auto* info = roll.slot (p.number);
        if (info == nullptr || info->type != p.kind || info->name != p.name) return false;
        double low = 0.0, high = 0.0;
        if (p.kind == "function" && (! rangeOf (roll, p.number, low, high) || ! isRange (low, high, 0.0, 1.0))) return false;
    }
    return true;
}

namespace
{
    /** How many notes hold something in that slot. */
    int filled (const Roll& roll, int number)
    {
        int count = 0;
        for (const auto& voice : roll.voices)
            for (const auto& chord : voice.chords)
                for (const auto& note : chord.notes)
                    if (const auto* s = note.slot (number))
                        if (s->content.size() > 0) ++count;
        return count;
    }

    /** The range the points of an old curve are read by: the slot's own, or what its use says when the table has none. */
    void oldRange (const Roll& roll, int number, double& low, double& high)
    {
        if (rangeOf (roll, number, low, high)) return;
        low = 0.0;
        high = number == 3 ? 1.0 : 127.0;
        if (number == 3) { low = -20.0; high = 20.0; }
    }
}

Fit examine (const Roll& roll, const Plan& plan)
{
    Fit fit;
    for (int number = 1; number <= Plan::lastSlot; ++number)
    {
        const int notes = filled (roll, number);
        if (notes == 0) continue;
        Fit::Line line;
        line.number = number;
        line.notes = notes;
        if (const auto* info = roll.slot (number)) { line.oldName = info->name; line.oldKind = info->type; }
        if (const auto* p = plan.slot (number)) line.newKind = p->kind;
        line.meaning = plan.describe (number);
        line.kept = line.oldKind.isNotEmpty() && broad (line.oldKind) == broad (line.newKind);
        if (line.kept && line.newKind == "function")
        {
            double low = 0.0, high = 1.0;
            oldRange (roll, number, low, high);
            line.rescaled = ! isRange (low, high, 0.0, 1.0);
        }
        if (! line.kept) fit.notesLosing += notes;
        fit.lines.push_back (std::move (line));
    }
    return fit;
}

juce::String Fit::summary() const
{
    const auto kindShown = [] (const juce::String& kind)
    {
        return kind.isEmpty() ? juce::String ("of no known kind") : kind == "function" ? juce::String ("a curve")
             : kind == "llll" ? juce::String ("a message (llll)") : kind == "text" ? juce::String ("a text") : "of the kind " + kind;
    };
    juce::StringArray text;
    for (const auto& line : lines)
    {
        const auto what = "Slot " + juce::String (line.number) + (line.oldName.isNotEmpty() ? " \"" + line.oldName + "\"" : juce::String())
                          + ", " + juce::String (line.notes) + (line.notes == 1 ? " note: " : " notes: ");
        if (! line.kept)
            text.add (what + "LOST. It is " + kindShown (line.oldKind) + "; the project's table has " + kindShown (line.newKind) + " there.");
        else
            text.add (what + (line.rescaled ? "kept, brought to 0 to 1" : "kept") + juce::String::fromUTF8 ("  \xe2\x86\x92  ") + line.meaning);
    }
    return text.joinIntoString ("\n");
}

void apply (Roll& roll, const Plan& plan)
{
    const auto fit = examine (roll, plan);
    std::map<int, std::pair<double, double>> scale;     // the curves to bring to 0 to 1
    std::map<int, bool> lose;
    for (const auto& line : fit.lines)
    {
        if (! line.kept) lose[line.number] = true;
        else if (line.rescaled)
        {
            double low = 0.0, high = 1.0;
            oldRange (roll, line.number, low, high);
            scale[line.number] = { low, high };
        }
    }

    for (auto& voice : roll.voices)
        for (auto& chord : voice.chords)
            for (auto& note : chord.notes)
            {
                for (auto it = note.slots.begin(); it != note.slots.end();)
                    it = lose.count (it->number) > 0 ? note.slots.erase (it) : std::next (it);
                for (auto& s : note.slots)
                {
                    const auto found = scale.find (s.number);
                    if (found == scale.end()) continue;
                    const double low = found->second.first, high = found->second.second;
                    for (auto& point : s.content.items)
                        if (point.isList() && point.size() >= 2 && point.items[1].isNumber())
                            point.items[1] = Llll::makeReal (juce::jlimit (0.0, 1.0, (point.items[1].value - low) / (high - low)));
                }
            }

    roll.slotInfo = plan.slotInfo();
    bool hasEntry = false;
    for (const auto& entry : roll.header) hasEntry = hasEntry || entry.name == "slotinfo";
    if (! hasEntry)
    {
        HeaderEntry entry;
        entry.name = "slotinfo";
        roll.header.insert (roll.header.begin(), std::move (entry));
    }
}

std::vector<VoiceEngine> enginesOf (const Roll& roll)       { return playing::defaultEngines (roll); }

void nameEngines (Roll& roll)
{
    const auto engines = enginesOf (roll);
    for (size_t v = 0; v < roll.voices.size() && v < engines.size(); ++v)
        if (roll.voices[v].engine.isEmpty()) roll.voices[v].engine = engineId (engines[v]);
}

bool losesSlots (const juce::String& from, const juce::String& to)
{
    const auto silent = engineId (VoiceEngine::silent);
    return from.isNotEmpty() && to.isNotEmpty() && from != to && from != silent && to != silent;
}

void writeMidiChannels (Roll& roll)
{
    HeaderEntry* entry = nullptr;
    for (auto& e : roll.header)
        if (e.name == "midichannels") entry = &e;
    if (entry == nullptr)
    {
        HeaderEntry made;
        made.name = "midichannels";
        roll.header.push_back (std::move (made));
        entry = &roll.header.back();
    }
    entry->content = Llll();
    entry->content.items.push_back (Llll::makeSymbol ("midichannels"));
    for (const auto& voice : roll.voices) entry->content.items.push_back (Llll::makeInteger (voice.midiChannel));
}

int slotsLostBy (const Roll& roll, int voice, VoiceEngine engine)
{
    if (voice < 0 || voice >= (int) roll.voices.size()) return 0;
    const auto& v = roll.voices[(size_t) voice];
    const auto from = v.engine.isNotEmpty() ? v.engine : engineId (enginesOf (roll)[(size_t) voice]);
    if (! losesSlots (from, engineId (engine))) return 0;
    Roll copy;
    copy.voices.push_back (v);
    return emptyEngineSlots (copy, 0);
}

int setEngine (Roll& roll, int voice, VoiceEngine engine, bool emptySlots)
{
    if (voice < 0 || voice >= (int) roll.voices.size()) return 0;
    const int lost = emptySlots ? slotsLostBy (roll, voice, engine) : 0;
    if (lost > 0) emptyEngineSlots (roll, voice);
    auto& v = roll.voices[(size_t) voice];
    v.engine = engineId (engine);
    // (The fallback is any engine but this one: a channel that stands for nothing never counts as "already right".)
    const auto other = engine == VoiceEngine::silent ? VoiceEngine::conTimbre : VoiceEngine::silent;
    if (const int channel = channelOf (engine); channel > 0 && engineOfChannel (v.midiChannel, other) != engine)
    {
        v.midiChannel = channel;        // (a voice on 3 that goes to the synth stays on 3, one on 8 that goes to the open type on 8)
        writeMidiChannels (roll);
    }
    return lost;
}

int enginesFromChannels (Roll& roll)
{
    const auto now = enginesOf (roll);
    int changed = 0;
    for (size_t v = 0; v < roll.voices.size(); ++v)
    {
        const auto wanted = engineOfChannel (roll.voices[v].midiChannel, now[v]);
        if (wanted != now[v] || roll.voices[v].engine.isEmpty())
        {
            if (wanted != now[v]) ++changed;
            roll.voices[v].engine = engineId (wanted);
        }
    }
    return changed;
}

int emptyEngineSlots (Note& note)
{
    int emptied = 0;
    for (auto it = note.slots.begin(); it != note.slots.end();)
    {
        const bool stays = it->number == 2 || (it->number >= 20 && it->number <= 24);
        if (stays) { ++it; continue; }
        it = note.slots.erase (it);
        ++emptied;
    }
    return emptied;
}

int emptyEngineSlots (Roll& roll, int voice)
{
    if (voice < 0 || voice >= (int) roll.voices.size()) return 0;
    int emptied = 0;
    for (auto& chord : roll.voices[(size_t) voice].chords)
        for (auto& note : chord.notes) emptied += emptyEngineSlots (note);
    return emptied;
}

} // namespace maket::slots
