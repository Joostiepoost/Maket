// Edition.cpp — see Edition.h.

#include "Edition.h"

#include <algorithm>
#include <cmath>

namespace maket::edition
{

// --- The table ---------------------------------------------------------------------------

const std::vector<Command>& commands()
{
    static const char* onCurve = "A curve in a slot";
    static const std::vector<Command> all =
    {
        { "curve.reverseValues", onCurve, "Reverse the Values", "REV_Y",
          "The values of the curve change places, the last first. Every point stays at its time.", {} },
        { "curve.reverseSpacing", onCurve, "Reverse the Spacing", "REV_X",
          "The distances between the points change places, the last first. The values stay in their order.", {} },
        { "curve.retrograde", onCurve, "Play the Curve Backwards", "",
          "The whole curve backwards in time within the note: values, spacing and the bend of every line.", {} },
        { "curve.invert", onCurve, "Turn Upside Down", "INVERT_Y",
          "Every value is mirrored: what was low becomes high.",
          { { "within", "Mirrored", Setting::choice, 0.0, "within the slot's whole range|within the curve's own lowest and highest" } } },
        { "curve.rotateValues", onCurve, "Rotate the Values", "ROT_Y",
          "Every value moves to the point before it, the first going round to the end. A negative number of steps goes the other way.",
          { { "steps", "Steps", Setting::steps, 1.0, "" } } },
        { "curve.rotateSpacing", onCurve, "Rotate the Spacing", "ROT_X",
          "The distances between the points move one place earlier, the first going round to the end. The values stay in their order.",
          { { "steps", "Steps", Setting::steps, 1.0, "" } } },
        { "curve.scale", onCurve, "Scale the Values", "SCALE_Y",
          "The curve's lowest value goes to \"Lowest\", its highest to \"Highest\", everything between in proportion.",
          { { "low", "Lowest", Setting::height, 0.0, "" }, { "high", "Highest", Setting::height, 1.0, "" } } }
    };
    return all;
}

const Command* find (const juce::String& id)
{
    for (const auto& c : commands())
        if (id == c.id) return &c;
    return nullptr;
}

static double made (const Setting& s, double value)
{
    if (! std::isfinite (value)) return s.standard;
    switch (s.kind)
    {
        case Setting::steps:    return juce::jlimit (-999.0, 999.0, std::round (value));
        case Setting::height:   return juce::jlimit (0.0, 1.0, value);
        case Setting::choice:
        {
            const int count = juce::StringArray::fromTokens (s.choices, "|", "").size();
            return (double) juce::jlimit (0, juce::jmax (0, count - 1), juce::roundToInt (value));
        }
    }
    return value;
}

Values standardValues (const Command& c)
{
    Values v;
    for (const auto& s : c.settings) v[s.id] = s.standard;
    return v;
}

Values complete (const Command& c, const Values& given)
{
    Values v;
    for (const auto& s : c.settings)
    {
        const auto found = given.find (s.id);
        v[s.id] = made (s, found != given.end() ? found->second : s.standard);
    }
    return v;
}

static juce::String plainNumber (double value)
{
    if (std::abs (value - std::round (value)) < 1.0e-6) return juce::String (juce::roundToInt (value));
    return juce::String (value, 2).trimCharactersAtEnd ("0").trimCharactersAtEnd (".");
}

juce::String inWords (const Command& c, const Values& given, const slots::Unit* unit)
{
    const auto v = complete (c, given);
    auto height = [unit] (double part)
    {
        if (unit == nullptr) return plainNumber (part * 100.0) + " %";
        return unit->text (unit->low + part * (unit->high - unit->low));
    };
    juce::StringArray words;
    for (const auto& s : c.settings)
    {
        const double value = v.at (s.id);
        if (s.kind == Setting::steps)
        {
            const int n = juce::roundToInt (value);
            words.add (juce::String (n) + (std::abs (n) == 1 ? " step" : " steps"));
        }
        else if (s.kind == Setting::choice)
            words.add (juce::StringArray::fromTokens (s.choices, "|", "")[juce::roundToInt (value)]);
    }
    if (juce::String (c.id) == "curve.scale")
        words.add ("to " + height (v.at ("low")) + juce::String::fromUTF8 (" \xe2\x80\xa6 ") + height (v.at ("high")));
    return words.joinIntoString (", ");
}

// --- The rows ----------------------------------------------------------------------------

using Row = std::vector<curves::Point>;

static int wrapped (int index, int count)
{
    const int r = index % count;
    return r < 0 ? r + count : r;
}

Row reverseValues (Row points)
{
    const size_t n = points.size();
    for (size_t i = 0; i < n / 2; ++i) std::swap (points[i].y, points[n - 1 - i].y);
    return points;
}

/** The row with the distances between its points taken from `distance (k)`, k from 0. */
template <typename Distance>
static Row respaced (Row points, Distance distance)
{
    for (size_t k = 1; k < points.size(); ++k)
        points[k].x = points[k - 1].x + distance ((int) k - 1);
    return points;
}

Row reverseSpacing (Row points)
{
    const int n = (int) points.size();
    if (n < 3) return points;
    const Row was = points;
    return respaced (std::move (points), [&was, n] (int k) { return was[(size_t) (n - 1 - k)].x - was[(size_t) (n - 2 - k)].x; });
}

Row retrograde (const Row& points, double low, double high)
{
    const int n = (int) points.size();
    Row result;
    result.reserve (points.size());
    for (int j = 0; j < n; ++j)
    {
        const auto& from = points[(size_t) (n - 1 - j)];
        // The line that leads to this point is the one that left it, heard the other way round.
        const double left = j == 0 ? 0.0 : points[(size_t) (n - j)].slope;
        const double slope = std::abs (left) < 1.0e-12 ? 0.0 : -left;
        result.push_back ({ low + high - from.x, from.y, slope });
    }
    return result;
}

Row invert (Row points, double low, double high)
{
    for (auto& p : points) p.y = low + high - p.y;
    return points;
}

Row rotateValues (Row points, int steps)
{
    const int n = (int) points.size();
    if (n < 2) return points;
    const Row was = points;
    for (int k = 0; k < n; ++k) points[(size_t) k].y = was[(size_t) wrapped (k + steps, n)].y;
    return points;
}

Row rotateSpacing (Row points, int steps)
{
    const int n = (int) points.size();
    if (n < 3) return points;
    const Row was = points;
    return respaced (std::move (points), [&was, n, steps] (int k)
    {
        const int from = wrapped (k + steps, n - 1);
        return was[(size_t) from + 1].x - was[(size_t) from].x;
    });
}

Row scale (Row points, double toLow, double toHigh, bool& wasFlat)
{
    wasFlat = false;
    if (points.empty()) return points;
    double lowest = points.front().y, highest = points.front().y;
    for (const auto& p : points) { lowest = std::min (lowest, p.y); highest = std::max (highest, p.y); }
    if (highest - lowest < 1.0e-12) { wasFlat = true; return points; }
    for (auto& p : points) p.y = toLow + (p.y - lowest) / (highest - lowest) * (toHigh - toLow);
    return points;
}

Row applyTo (const Command& c, const Values& given, const Row& points, const curves::Frame& frame)
{
    if (points.empty()) return points;
    const auto v = complete (c, given);
    const juce::String id (c.id);
    const double range = frame.yHigh - frame.yLow;
    Row result = points;

    if (id == "curve.reverseValues")        result = reverseValues (points);
    else if (id == "curve.reverseSpacing")  result = reverseSpacing (points);
    else if (id == "curve.retrograde")
    {
        // Within the note; a curve that reaches beyond the note's end (a note made shorter) turns within its own reach.
        const double high = std::max (frame.xHigh, points.back().x), low = std::min (frame.xLow, points.front().x);
        result = retrograde (points, low, high);
    }
    else if (id == "curve.invert")
    {
        double low = frame.yLow, high = frame.yHigh;
        if (juce::roundToInt (v.at ("within")) == 1)
        {
            low = high = points.front().y;
            for (const auto& p : points) { low = std::min (low, p.y); high = std::max (high, p.y); }
        }
        result = invert (points, low, high);
    }
    else if (id == "curve.rotateValues")    result = rotateValues (points, juce::roundToInt (v.at ("steps")));
    else if (id == "curve.rotateSpacing")   result = rotateSpacing (points, juce::roundToInt (v.at ("steps")));
    else if (id == "curve.scale")
    {
        bool flat = false;
        result = scale (points, frame.yLow + v.at ("low") * range, frame.yLow + v.at ("high") * range, flat);
    }

    for (auto& p : result) p.y = juce::jlimit (std::min (frame.yLow, frame.yHigh), std::max (frame.yLow, frame.yHigh), p.y);
    return result;
}

// --- On the notes of a roll ---------------------------------------------------------------

static bool sameRow (const Row& a, const Row& b)
{
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (std::abs (a[i].x - b[i].x) > 1.0e-9 || std::abs (a[i].y - b[i].y) > 1.0e-9 || std::abs (a[i].slope - b[i].slope) > 1.0e-9) return false;
    return true;
}

Outcome apply (Roll& roll, const std::set<NoteRef>& notes, int slot, const Command& command, const Values& values)
{
    Outcome outcome;
    const bool isCurve = curves::frameOf (roll, slot, 1000.0).isCurve;      // what the roll's table says of that slot
    for (const auto& ref : notes)
    {
        auto* note = edit::noteAt (roll, ref);
        if (note == nullptr) continue;
        const auto points = isCurve ? curves::pointsOf (*note, slot) : Row();
        if (points.empty()) { ++outcome.without; continue; }
        if (edit::isLocked (roll, ref)) { ++outcome.locked; continue; }
        const auto frame = curves::frameOf (roll, slot, note->duration);
        const auto result = applyTo (command, values, points, frame);
        if (sameRow (points, result)) { ++outcome.same; continue; }
        curves::setPoints (*note, slot, result);
        ++outcome.changed;
    }
    return outcome;
}

int holding (const Roll& roll, const std::set<NoteRef>& notes, int slot)
{
    if (! curves::frameOf (roll, slot, 1000.0).isCurve) return 0;
    int count = 0;
    for (const auto& ref : notes)
        if (const auto* note = edit::noteAt (roll, ref))
            if (! curves::pointsOf (*note, slot).empty()) ++count;
    return count;
}

juce::String Outcome::inWords (int slot) const
{
    auto notes = [] (int n) { return juce::String (n) + (n == 1 ? " note" : " notes"); };
    juce::StringArray parts;
    if (changed > 0) parts.add (notes (changed) + " changed");
    if (same > 0)    parts.add (notes (same) + (same == 1 ? " came out as it was" : " came out as they were"));
    if (without > 0) parts.add (notes (without) + (without == 1 ? " holds" : " hold") + " no curve in slot " + juce::String (slot));
    if (locked > 0)  parts.add (notes (locked) + (locked == 1 ? " is locked" : " are locked"));
    return parts.joinIntoString ("; ");
}

// --- The memory ---------------------------------------------------------------------------

juce::File Memory::defaultFile()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
#if JUCE_MAC
               .getChildFile ("Application Support")
#endif
               .getChildFile ("Maket").getChildFile ("edition.json");
}

Memory::Memory (const juce::File& fileToUse) : file (fileToUse) {}

juce::Result Memory::load()
{
    kept.clear();
    last = {};
    slot = 0;
    asNewSnippet = false;
    panelShown = false;
    if (! file.existsAsFile()) return juce::Result::ok();

    juce::var parsed;
    const auto read = juce::JSON::parse (file.loadFileAsString(), parsed);
    if (read.failed() || ! parsed.isObject()) return juce::Result::fail (file.getFileName() + " could not be read; the Edition commands start from their standard settings.");

    last = parsed.getProperty ("last", "").toString();
    if (find (last) == nullptr) last = {};
    slot = juce::jlimit (0, 30, (int) parsed.getProperty ("slot", 0));
    asNewSnippet = (bool) parsed.getProperty ("asNewSnippet", false);
    panelShown = (bool) parsed.getProperty ("panelShown", false);
    if (const auto* all = parsed.getProperty ("settings", juce::var()).getDynamicObject())
        for (const auto& entry : all->getProperties())
            if (const auto* command = find (entry.name.toString()))
                if (const auto* one = entry.value.getDynamicObject())
                {
                    Values v;
                    for (const auto& value : one->getProperties())
                        if (value.value.isDouble() || value.value.isInt() || value.value.isInt64()) v[value.name.toString()] = (double) value.value;
                    kept[command->id] = complete (*command, v);
                }
    return juce::Result::ok();
}

juce::Result Memory::save() const
{
    auto* root = new juce::DynamicObject();
    juce::var whole (root);
    root->setProperty ("last", last);
    root->setProperty ("slot", slot);
    root->setProperty ("asNewSnippet", asNewSnippet);
    root->setProperty ("panelShown", panelShown);
    auto* all = new juce::DynamicObject();
    for (const auto& entry : kept)
    {
        auto* one = new juce::DynamicObject();
        for (const auto& value : entry.second) one->setProperty (value.first, value.second);
        all->setProperty (entry.first, juce::var (one));
    }
    root->setProperty ("settings", juce::var (all));

    if (! file.getParentDirectory().createDirectory().wasOk()) return juce::Result::fail ("The folder of " + file.getFileName() + " could not be made.");
    if (! file.replaceWithText (juce::JSON::toString (whole) + "\n")) return juce::Result::fail (file.getFileName() + " could not be written.");
    return juce::Result::ok();
}

Values Memory::valuesOf (const Command& c) const
{
    const auto found = kept.find (c.id);
    return found != kept.end() ? complete (c, found->second) : standardValues (c);
}

void Memory::setValues (const Command& c, const Values& v)
{
    kept[c.id] = complete (c, v);
}

Memory& memory()
{
    static Memory one (Memory::defaultFile());
    static bool read = false;
    if (! read) { read = true; one.load(); }
    return one;
}

} // namespace maket::edition
