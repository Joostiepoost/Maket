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
    static const char* twoCurves = "Two curves";
    static const char* slotToSlot = "From slot to slot";
    static const std::vector<Command> all =
    {
        { "curve.reverseValues", onCurve, "Reverse the Values",
          "The values of the curve change places, the last first. Every point stays at its time.", {} },
        { "curve.reverseSpacing", onCurve, "Reverse the Spacing",
          "The distances between the points change places, the last first. The values stay in their order.", {} },
        { "curve.retrograde", onCurve, "Play the Curve Backwards",
          "The whole curve backwards in time within the note: values, spacing and the bend of every line.", {} },
        { "curve.invert", onCurve, "Turn Upside Down",
          "Every value is mirrored: what was low becomes high.",
          { { "within", "Mirrored", Setting::choice, 0.0, "within the slot's whole range|within the curve's own lowest and highest" } } },
        { "curve.rotateValues", onCurve, "Rotate the Values",
          "Every value moves to the point before it, the first going round to the end. A negative number of steps goes the other way.",
          { { "steps", "Steps", Setting::steps, 1.0, "" } } },
        { "curve.rotateSpacing", onCurve, "Rotate the Spacing",
          "The distances between the points move one place earlier, the first going round to the end. The values stay in their order.",
          { { "steps", "Steps", Setting::steps, 1.0, "" } } },
        { "curve.scale", onCurve, "Scale the Values",
          "What is lowest goes to \"Lowest\", what is highest to \"Highest\", everything between in proportion.",
          { { "from", "From", Setting::choice, 0.0, "from the curve's own lowest and highest|from the slot's whole range" },
            { "low", "Lowest", Setting::height, 0.0, "" }, { "high", "Highest", Setting::height, 1.0, "" } } },
        { "curve.shuffleValues", onCurve, "Shuffle the Values",
          "The values come in an order left to chance. Every point stays at its time. The same seed gives the same order again.",
          { { "seed", "Seed", Setting::seed, 1.0, "" } } },
        { "curve.shuffleSpacing", onCurve, "Shuffle the Spacing",
          "The distances between the points come in an order left to chance. The values stay in their order.",
          { { "seed", "Seed", Setting::seed, 1.0, "" } } },
        { "curve.repeat", onCurve, "Repeat the Curve",
          "The curve so many times in a row, squeezed into the length of the note.",
          { { "times", "Times", Setting::count, 2.0, "" } } },
        { "curve.repeatRising", onCurve, "Repeat in Rising Steps",
          "The curve so many times in a row, each time a step higher: the copies share the slot's range between them, the first at the bottom.",
          { { "times", "Times", Setting::count, 2.0, "" } } },
        { "curve.thin", onCurve, "Thin the Curve",
          "Points are left out as long as the curve stays within the tolerance of what it was. The first and the last point stay.",
          { { "tolerance", "Tolerance", Setting::span, 0.02, "" } } },

        { "pair.keep", twoCurves, "Keep as Curve B",
          "The curve of the selected note is kept as Curve B, for the two commands below. No note is changed.", {}, Command::readsOnly },
        { "pair.join", twoCurves, "Join with Curve B",
          "The note's own curve is squeezed into the first half of the note, and Curve B follows in the second half.", {}, Command::curveB },
        { "pair.morph", twoCurves, "Morph towards Curve B",
          "The curve moves so far towards Curve B: 0 % leaves it as it is, 100 % makes it Curve B.",
          { { "amount", "Amount", Setting::amount, 0.5, "" } }, Command::curveB },

        { "slot.copyTo", slotToSlot, "Copy to Another Slot",
          "The curve is copied into another slot of the same note, at the same heights of that slot's range. What that slot held is replaced.",
          { { "to", "To", Setting::slot, 0.0, "" } } },
        { "slot.moveTo", slotToSlot, "Move to Another Slot",
          "The curve goes to another slot of the same note, and the slot it came from is emptied.",
          { { "to", "To", Setting::slot, 0.0, "" } } }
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
        case Setting::count:    return juce::jlimit (1.0, 64.0, std::round (value));
        case Setting::height:
        case Setting::span:
        case Setting::amount:   return juce::jlimit (0.0, 1.0, value);
        case Setting::seed:     return juce::jlimit (0.0, 999999.0, std::round (value));
        case Setting::slot:     return juce::jlimit (0.0, 30.0, std::round (value));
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
    const juce::String dots = juce::String::fromUTF8 (" \xe2\x80\xa6 ");
    auto height = [unit] (double part)
    {
        if (unit == nullptr) return plainNumber (part * 100.0) + " %";
        return unit->text (unit->low + part * (unit->high - unit->low));
    };
    const bool isScale = juce::String (c.id) == "curve.scale";
    juce::StringArray words;
    for (const auto& s : c.settings)
    {
        const double value = v.at (s.id);
        const int n = juce::roundToInt (value);
        switch (s.kind)
        {
            case Setting::steps:    words.add (juce::String (n) + (std::abs (n) == 1 ? " step" : " steps")); break;
            case Setting::count:    words.add (juce::String (n) + (n == 1 ? " time" : " times")); break;
            case Setting::seed:     words.add ("seed " + juce::String (n)); break;
            case Setting::amount:   words.add (plainNumber (value * 100.0) + " %"); break;
            case Setting::slot:     words.add (n > 0 ? "to slot " + juce::String (n) : juce::String ("no slot chosen")); break;
            case Setting::span:
                words.add ("within " + (unit == nullptr ? plainNumber (value * 100.0) + " %"
                                                         : plainNumber (value * std::abs (unit->high - unit->low)) + (unit->suffix.isNotEmpty() ? " " + unit->suffix : juce::String())));
                break;
            case Setting::choice:
                if (! (isScale && n == 0))      // (the scale's usual way is not said every time)
                    words.add (juce::StringArray::fromTokens (s.choices, "|", "")[n]);
                break;
            case Setting::height:   break;      // (told below, both together)
        }
    }
    if (isScale)
        words.insert (0, "to " + height (v.at ("low")) + dots + height (v.at ("high")));
    return words.joinIntoString (", ");
}

// --- The rows ----------------------------------------------------------------------------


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

Row scale (Row points, double fromLow, double fromHigh, double toLow, double toHigh, bool& wasFlat)
{
    wasFlat = false;
    if (points.empty()) return points;
    if (std::abs (fromHigh - fromLow) < 1.0e-12) { wasFlat = true; return points; }
    for (auto& p : points) p.y = toLow + (p.y - fromLow) / (fromHigh - fromLow) * (toHigh - toLow);
    return points;
}

// --- Stage 9b ---

/** The next number of a row that depends on its start alone (SplitMix64): the same on every machine and with
    every compiler, which the standard library's shuffle does not promise. */
static juce::uint64 nextOf (juce::uint64& state)
{
    state += 0x9E3779B97F4A7C15ULL;
    juce::uint64 z = state;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

std::vector<int> shuffled (int count, juce::int64 seed)
{
    std::vector<int> order;
    for (int i = 0; i < count; ++i) order.push_back (i);
    auto state = (juce::uint64) seed;
    for (int i = count - 1; i > 0; --i)
        std::swap (order[(size_t) i], order[(size_t) (nextOf (state) % (juce::uint64) (i + 1))]);
    return order;
}

Row shuffleValues (Row points, juce::int64 seed)
{
    const Row was = points;
    const auto order = shuffled ((int) points.size(), seed);
    for (size_t k = 0; k < points.size(); ++k) points[k].y = was[(size_t) order[k]].y;
    return points;
}

Row shuffleSpacing (Row points, juce::int64 seed)
{
    const int n = (int) points.size();
    if (n < 3) return points;
    const Row was = points;
    const auto order = shuffled (n - 1, seed);
    return respaced (std::move (points), [&was, &order] (int k)
    {
        const auto from = (size_t) order[(size_t) k];
        return was[from + 1].x - was[from].x;
    });
}

/** Adds a point to a row that grows from left to right. A point that lies exactly on the last one is left out;
    one that begins a new stretch is reached by a straight line. */
static void addTo (Row& row, curves::Point p, bool beginsStretch)
{
    if (beginsStretch)
    {
        p.slope = 0.0;
        if (! row.empty() && std::abs (row.back().x - p.x) < 1.0e-9 && std::abs (row.back().y - p.y) < 1.0e-9) return;
    }
    row.push_back (p);
}

Row repeated (const Row& points, int times, double low, double high, bool rise, double bottom, double top)
{
    if (points.empty() || times < 2) return points;
    Row result;
    result.reserve (points.size() * (size_t) times);
    for (int k = 0; k < times; ++k)
        for (size_t i = 0; i < points.size(); ++i)
        {
            auto p = points[i];
            p.x = low + ((p.x - low) + k * (high - low)) / times;
            if (rise) p.y = bottom + ((p.y - bottom) + k * (top - bottom)) / times;
            addTo (result, p, k > 0 && i == 0);
        }
    return result;
}

Row thinned (const Row& points, double tolerance)
{
    const int n = (int) points.size();
    if (n < 3) return points;

    // Where the two curves are compared: at every point, and at eight places inside every line (a line can be bent).
    std::vector<double> places;
    for (int i = 0; i < n; ++i)
    {
        places.push_back (points[(size_t) i].x);
        if (i + 1 < n && points[(size_t) i + 1].x > points[(size_t) i].x)
            for (int k = 1; k <= 8; ++k)
                places.push_back (points[(size_t) i].x + (points[(size_t) i + 1].x - points[(size_t) i].x) * k / 9.0);
    }

    std::vector<char> stays ((size_t) n, 0);
    stays.front() = stays.back() = 1;
    // The curve made of the points that stay; a line that lost points on its way is straight.
    auto made = [&points, &stays, n]
    {
        Row now;
        int before = -1;
        for (int i = 0; i < n; ++i)
            if (stays[(size_t) i])
            {
                auto p = points[(size_t) i];
                if (before >= 0 && before != i - 1) p.slope = 0.0;
                now.push_back (p);
                before = i;
            }
        return now;
    };
    // How far it lies from the first curve at its worst, and where.
    auto worstOf = [&points, &places] (const Row& now, double& where)
    {
        double worst = 0.0;
        for (double x : places)
        {
            const double off = std::abs (curves::valueAt (points, x) - curves::valueAt (now, x));
            if (off > worst) { worst = off; where = x; }
        }
        return worst;
    };

    // Points come back one by one, each time the one nearest to where the curves differ most, until the curve is
    // within the tolerance.
    for (;;)
    {
        double worstAt = 0.0;
        if (worstOf (made(), worstAt) <= tolerance) break;
        int back = -1;
        double nearest = 0.0;
        for (int i = 0; i < n; ++i)
            if (! stays[(size_t) i])
            {
                const double away = std::abs (points[(size_t) i].x - worstAt);
                if (back < 0 || away < nearest) { back = i; nearest = away; }
            }
        if (back < 0) break;
        stays[(size_t) back] = 1;
    }
    // Then every point that came back is tried once more: it goes again when the curve stays within the tolerance
    // without it (a point brought back early can be made needless by its neighbours).
    for (int i = 1; i + 1 < n; ++i)
        if (stays[(size_t) i])
        {
            stays[(size_t) i] = 0;
            double where = 0.0;
            if (worstOf (made(), where) > tolerance) stays[(size_t) i] = 1;
        }
    return made();
}

Row toUnit (const Row& points, const curves::Frame& frame)
{
    Row unit = points;
    const double across = frame.xHigh - frame.xLow, up = frame.yHigh - frame.yLow;
    for (auto& p : unit)
    {
        p.x = std::abs (across) > 1.0e-12 ? (p.x - frame.xLow) / across : 0.0;
        p.y = std::abs (up) > 1.0e-12 ? (p.y - frame.yLow) / up : 0.0;
    }
    return unit;
}

Row fromUnit (const Row& unit, const curves::Frame& frame)
{
    Row points = unit;
    for (auto& p : points)
    {
        p.x = frame.xLow + p.x * (frame.xHigh - frame.xLow);
        p.y = frame.yLow + p.y * (frame.yHigh - frame.yLow);
    }
    return points;
}

Row joined (const Row& first, const Row& second, double low, double high)
{
    if (second.empty()) return first;
    Row result;
    for (auto p : first)
    {
        p.x = low + (p.x - low) / 2.0;
        result.push_back (p);
    }
    for (size_t i = 0; i < second.size(); ++i)
    {
        auto p = second[i];
        p.x = (low + high) / 2.0 + (p.x - low) / 2.0;
        addTo (result, p, i == 0);
    }
    return result;
}

Row morphed (const Row& from, const Row& to, double amount)
{
    if (from.empty() || to.empty()) return from;
    Row result;
    if (from.size() == to.size())
    {
        // Point by point: time, value and bend (as the "interp A/B" of the Max patch does).
        for (size_t i = 0; i < from.size(); ++i)
            result.push_back ({ from[i].x + (to[i].x - from[i].x) * amount, from[i].y + (to[i].y - from[i].y) * amount,
                                from[i].slope + (to[i].slope - from[i].slope) * amount });
        return result;
    }
    // Other numbers of points: a point wherever either curve has one, at the blended height.
    std::vector<double> places;
    for (const auto& p : from) places.push_back (p.x);
    for (const auto& p : to) places.push_back (p.x);
    std::sort (places.begin(), places.end());
    for (double x : places)
    {
        if (! result.empty() && std::abs (result.back().x - x) < 1.0e-9) continue;
        const double a = curves::valueAt (from, x), b = curves::valueAt (to, x);
        result.push_back ({ x, a + (b - a) * amount, 0.0 });
    }
    return result;
}

Row applyTo (const Command& c, const Values& given, const Row& points, const curves::Frame& frame, const Extra& extra)
{
    if (points.empty()) return points;
    const auto v = complete (c, given);
    const juce::String id (c.id);
    const double range = frame.yHigh - frame.yLow;
    // Within the note; a curve that reaches beyond the note's end (a note made shorter) counts within its own reach.
    const double across0 = std::min (frame.xLow, points.front().x), across1 = std::max (frame.xHigh, points.back().x);
    auto ownExtremes = [&points] (double& low, double& high)
    {
        low = high = points.front().y;
        for (const auto& p : points) { low = std::min (low, p.y); high = std::max (high, p.y); }
    };
    auto chance = [&v, &extra]     { return (juce::int64) juce::roundToInt (v.at ("seed")) + (juce::int64) extra.order * 1000003; };
    Row result = points;

    if (id == "curve.reverseValues")        result = reverseValues (points);
    else if (id == "curve.reverseSpacing")  result = reverseSpacing (points);
    else if (id == "curve.retrograde")      result = retrograde (points, across0, across1);
    else if (id == "curve.invert")
    {
        double low = frame.yLow, high = frame.yHigh;
        if (juce::roundToInt (v.at ("within")) == 1) ownExtremes (low, high);
        result = invert (points, low, high);
    }
    else if (id == "curve.rotateValues")    result = rotateValues (points, juce::roundToInt (v.at ("steps")));
    else if (id == "curve.rotateSpacing")   result = rotateSpacing (points, juce::roundToInt (v.at ("steps")));
    else if (id == "curve.scale")
    {
        double low = frame.yLow, high = frame.yHigh;
        if (juce::roundToInt (v.at ("from")) == 0) ownExtremes (low, high);
        bool flat = false;
        result = scale (points, low, high, frame.yLow + v.at ("low") * range, frame.yLow + v.at ("high") * range, flat);
    }
    else if (id == "curve.shuffleValues")   result = shuffleValues (points, chance());
    else if (id == "curve.shuffleSpacing")  result = shuffleSpacing (points, chance());
    else if (id == "curve.repeat")          result = repeated (points, juce::roundToInt (v.at ("times")), across0, across1);
    else if (id == "curve.repeatRising")    result = repeated (points, juce::roundToInt (v.at ("times")), across0, across1, true, frame.yLow, frame.yHigh);
    else if (id == "curve.thin")            result = thinned (points, v.at ("tolerance") * std::abs (range));
    else if (id == "pair.join" && ! extra.curveB.empty())
    {
        curves::Frame whole = frame;
        whole.xLow = across0;
        whole.xHigh = across1;
        result = joined (points, fromUnit (extra.curveB, whole), across0, across1);
    }
    else if (id == "pair.morph" && ! extra.curveB.empty())
        result = morphed (points, fromUnit (extra.curveB, frame), v.at ("amount"));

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

Outcome apply (Roll& roll, const std::set<NoteRef>& notes, int slot, const Command& command, const Values& values, const Extra& given)
{
    Outcome outcome;
    if (command.needs == Command::readsOnly) return outcome;
    const bool isCurve = curves::frameOf (roll, slot, 1000.0).isCurve;      // what the roll's table says of that slot

    // From slot to slot: the slot the curve goes to must be another curve slot.
    const juce::String id (command.id);
    const bool toSlot = id == "slot.copyTo" || id == "slot.moveTo";
    const int target = toSlot ? juce::roundToInt (complete (command, values).at ("to")) : 0;
    if (toSlot && (target < 1 || target == slot || ! curves::frameOf (roll, target, 1000.0).isCurve)) return outcome;

    Extra extra = given;
    extra.order = 0;
    for (const auto& ref : notes)
    {
        auto* note = edit::noteAt (roll, ref);
        if (note == nullptr) continue;
        const auto points = isCurve ? curves::pointsOf (*note, slot) : Row();
        if (points.empty()) { ++outcome.without; continue; }
        if (edit::isLocked (roll, ref)) { ++outcome.locked; continue; }
        const auto frame = curves::frameOf (roll, slot, note->duration);

        if (toSlot)
        {
            // At the same places of the note and the same heights of the other slot's range.
            const auto there = fromUnit (toUnit (points, frame), curves::frameOf (roll, target, note->duration));
            if (id == "slot.copyTo" && sameRow (curves::pointsOf (*note, target), there)) { ++outcome.same; continue; }
            curves::setPoints (*note, target, there);
            if (id == "slot.moveTo") curves::setPoints (*note, slot, {});
            ++outcome.changed;
            continue;
        }

        const auto result = applyTo (command, values, points, frame, extra);
        ++extra.order;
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

Row firstCurve (const Roll& roll, const std::set<NoteRef>& notes, int slot, NoteRef* from)
{
    if (! curves::frameOf (roll, slot, 1000.0).isCurve) return {};
    for (const auto& ref : notes)
        if (const auto* note = edit::noteAt (roll, ref))
        {
            const auto points = curves::pointsOf (*note, slot);
            if (points.empty()) continue;
            if (from != nullptr) *from = ref;
            return toUnit (points, curves::frameOf (roll, slot, note->duration));
        }
    return {};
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
    curveB.clear();
    curveBFrom = {};
    if (! file.existsAsFile()) return juce::Result::ok();

    juce::var parsed;
    const auto read = juce::JSON::parse (file.loadFileAsString(), parsed);
    if (read.failed() || ! parsed.isObject()) return juce::Result::fail (file.getFileName() + " could not be read; the Edition commands start from their standard settings.");

    last = parsed.getProperty ("last", "").toString();
    if (find (last) == nullptr) last = {};
    slot = juce::jlimit (0, 30, (int) parsed.getProperty ("slot", 0));
    asNewSnippet = (bool) parsed.getProperty ("asNewSnippet", false);
    panelShown = (bool) parsed.getProperty ("panelShown", false);
    if (const auto* points = parsed.getProperty ("curveB", juce::var()).getArray())
    {
        for (const auto& one : *points)
            if (const auto* numbers = one.getArray())
                if (numbers->size() >= 2)
                    curveB.push_back ({ juce::jlimit (0.0, 1.0, (double) (*numbers)[0]), juce::jlimit (0.0, 1.0, (double) (*numbers)[1]),
                                        numbers->size() > 2 ? juce::jlimit (-1.0, 1.0, (double) (*numbers)[2]) : 0.0 });
        std::stable_sort (curveB.begin(), curveB.end(), [] (const curves::Point& a, const curves::Point& b) { return a.x < b.x; });
        curveBFrom = parsed.getProperty ("curveBFrom", "").toString();
    }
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
    if (! curveB.empty())
    {
        juce::Array<juce::var> points;
        for (const auto& p : curveB)
        {
            juce::Array<juce::var> one;
            one.add (p.x);
            one.add (p.y);
            one.add (p.slope);
            points.add (juce::var (one));
        }
        root->setProperty ("curveB", juce::var (points));
        root->setProperty ("curveBFrom", curveBFrom);
    }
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
