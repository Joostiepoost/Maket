// Bars.cpp — see Bars.h.

#include "Bars.h"

#include <algorithm>
#include <cmath>
#include <numeric>

#include "MarkerEdit.h"

namespace maket::bars
{

namespace
{
    const double sameMs = 10.0;         // bach: a tempo marker within 10 ms of a bar marker stands on it
    const double pickupPart = 0.2;      // bach: further in than a fifth of a beat, bars are laid before the first
    const int mostBars = 20000;

    Figure reduced (juce::int64 num, juce::int64 den)
    {
        const auto g = std::gcd (num, den);
        Figure f;
        f.num = (int) (g > 0 ? num / g : num);
        f.den = (int) (g > 0 ? den / g : den);
        return f;
    }

    bool isPowerOfTwo (int n)       { return n > 0 && (n & (n - 1)) == 0; }

    bool isBarRole (const juce::String& role)   { return role == "barline" || role == "timesig"; }

    juce::String trimmedNumber (double value, int decimals)
    {
        auto text = juce::String (value, decimals);
        if (text.containsChar ('.'))
        {
            while (text.endsWithChar ('0')) text = text.dropLastCharacters (1);
            if (text.endsWithChar ('.')) text = text.dropLastCharacters (1);
        }
        return text;
    }

    struct Placed
    {
        double ms = 0.0;
        int index = 0;              // in the roll's list
        const Marker* marker = nullptr;
    };

    /** The beats of a bar that no division marker cuts: the metre's own, spread evenly over it. */
    void spreadBeats (Bar& bar, double from, double length)
    {
        const double whole = bar.metre.whole();
        double before = 0.0;
        for (const auto& figure : bar.metre.beats())
        {
            Beat beat;
            beat.ms = from + (whole > 0.0 ? length * before / whole : 0.0);
            beat.length = figure;
            bar.beats.push_back (beat);
            before += figure.whole();
        }
    }

    void setTempoOf (Bar& bar, double length)
    {
        bar.figure = bar.metre.beat();
        bar.tempo = length > 0.0 ? 60000.0 * (bar.metre.whole() / bar.figure.whole()) / length : 0.0;
    }
}

// --- Metre -------------------------------------------------------------------------

int Metre::upper() const
{
    int sum = 0;
    for (int group : groups) sum += group;
    return sum;
}

juce::String Metre::text() const
{
    juce::StringArray parts;
    for (int group : groups) parts.add (juce::String (group));
    return parts.joinIntoString ("+") + "/" + juce::String (lower);
}

std::vector<Figure> Metre::beats() const
{
    // As bach's `ts_to_beaming_boxes`.
    std::vector<Figure> out;
    auto add = [this, &out] (int count, int units) { for (int i = 0; i < count; ++i) out.push_back (reduced (units, lower)); };
    const int n = upper();
    if (groups.size() > 1)
    {
        for (int group : groups) add (1, group);
    }
    else if (isPowerOfTwo (lower) && lower <= 4)        add (n, 1);                     // n/4, n/2, n/1: quarters, halves, wholes
    else if (isPowerOfTwo (lower))
    {
        if (n % 3 == 0)         add (n / 3, 3);                                         // 6/8: two dotted quarters
        else if (n % 4 == 0)    add (n / 2, 2);                                         // 4/8: two quarters
        else if (n == 2)        add (2, 1);
        else if (n % 3 == 2)    { add ((n - 2) / 3, 3); add (1, 2); }                   // 5/8: 3+2
        else if (n == 1)        add (1, 1);
        else                    { add ((n - 1) / 3 - 1, 3); add (1, 4); }               // 7/8: 3+4
    }
    else
    {
        // 17/10: 10 without its twos is 5, so 5+5+5+2.
        int odd = lower;
        while (odd > 1 && odd % 2 == 0) odd /= 2;
        const int count = (n + odd - 1) / odd;
        add (count - 1, odd);
        add (1, n % odd == 0 ? odd : n % odd);
    }
    if (out.empty()) out.push_back (reduced (juce::jmax (1, n), lower));
    return out;
}

Figure Metre::beat() const
{
    // As bach's `ts_to_division`.
    const int n = upper();
    if (groups.size() > 1 || ! isPowerOfTwo (lower) || lower <= 4) return reduced (1, lower);
    if (n % 3 == 0)     return reduced (3, lower);
    if (n % 4 == 0)     return reduced (2, lower);
    if (n == 2)         return reduced (1, lower);
    if (n % 3 == 2)     return reduced (3, lower);
    return reduced (1, lower);
}

bool metreOf (const Marker& marker, Metre& metre)
{
    if (! marker.hasContent || ! marker.content.isList() || marker.content.size() < 2) return false;
    const auto& upper = marker.content[0];
    const auto& lower = marker.content[1];
    if (! lower.isNumber() || lower.value < 1.0) return false;
    std::vector<int> groups;
    if (upper.isList())
    {
        for (const auto& item : upper.items)
            if (item.isNumber() && item.value >= 1.0) groups.push_back (juce::roundToInt (item.value));
    }
    else if (upper.isNumber() && upper.value >= 1.0)
        groups.push_back (juce::roundToInt (upper.value));
    if (groups.empty()) return false;
    metre.groups = groups;
    metre.lower = juce::roundToInt (lower.value);
    return true;
}

bool tempoOf (const Marker& marker, Figure& figure, double& perMinute, const Figure& beat)
{
    if (! marker.hasContent) return false;
    const auto& content = marker.content;
    if (! content.isList())
    {
        if (! content.isNumber() || content.value <= 0.0) return false;
        figure = beat;
        perMinute = content.value;
        return true;
    }
    if (content.size() < 1 || ! content[content.size() - 1].isNumber() || content[content.size() - 1].value <= 0.0) return false;
    perMinute = content[content.size() - 1].value;
    figure = beat;
    if (content.size() >= 2 && content[0].isNumber() && content[0].value > 0.0)
    {
        const auto& first = content[0];
        if (first.kind == Llll::Kind::rational && first.den > 0)   figure = reduced (first.num, first.den);
        else if (first.kind == Llll::Kind::integer)                figure = reduced (first.num, 1);
        else
        {
            // A real number: the nearest part of a whole note in 64ths.
            figure = reduced (juce::jmax (1, juce::roundToInt (first.value * 64.0)), 64);
        }
    }
    return true;
}

juce::String Bar::tempoText() const
{
    return figure.text() + " = " + trimmedNumber (tempo, 1);
}

// --- Layout ------------------------------------------------------------------------

const Bar* Layout::at (double ms) const
{
    for (const auto& bar : bars)
        if (ms >= bar.start && ms < bar.end) return &bar;
    return nullptr;
}

const Bar* Layout::ofMarker (int marker) const
{
    if (marker < 0) return nullptr;
    for (const auto& bar : bars)
        if (bar.marker == marker) return &bar;
    return nullptr;
}

int Layout::numDrawn() const
{
    int count = 0;
    for (const auto& bar : bars)
        if (bar.marker >= 0) ++count;
    return count;
}

Layout layout (const Roll& roll)
{
    double until = roll.length();
    for (const auto& marker : roll.markers) until = std::max (until, marker.position);
    return layout (roll, until);
}

Layout layout (const Roll& roll, double until)
{
    Layout out;

    std::vector<Placed> placed;
    for (int i = 0; i < (int) roll.markers.size(); ++i)
        placed.push_back ({ roll.markers[(size_t) i].position, i, &roll.markers[(size_t) i] });
    std::stable_sort (placed.begin(), placed.end(), [] (const Placed& a, const Placed& b) { return a.ms < b.ms; });

    // The markers that begin a bar. Of two that stand on one place (a bar line and a time signature) the last
    // begins the bar; the metre of the others counts all the same.
    std::vector<int> starts;
    for (int i = 0; i < (int) placed.size(); ++i)
        if (isBarRole (placed[(size_t) i].marker->role)) starts.push_back (i);
    if (starts.empty()) return out;

    Metre metre;
    double wholeMs = 4000.0;        // what a whole note lasts by the tempo so far: 60 for a quarter until something says otherwise
    for (int k = 0; k < (int) starts.size() && (int) out.bars.size() < mostBars; ++k)
    {
        const int at = starts[(size_t) k];
        const auto& here = placed[(size_t) at];
        if (here.marker->role == "timesig") metreOf (*here.marker, metre);

        const bool hasNext = k + 1 < (int) starts.size();
        const int nextAt = hasNext ? starts[(size_t) k + 1] : (int) placed.size();
        if (hasNext && placed[(size_t) nextAt].ms - here.ms < 1.0) continue;        // the next one stands on this place: it begins the bar
        // (So the bar before this one ended at the first of them; it is made to end here.)
        if (! out.bars.empty() && out.bars.back().end < here.ms)
        {
            auto& earlier = out.bars.back();
            earlier.end = here.ms;
            setTempoOf (earlier, earlier.length());
            wholeMs = earlier.metre.whole() > 0.0 ? earlier.length() / earlier.metre.whole() : wholeMs;
        }

        // What stands in the bar: divisions, and how many subdivisions each has.
        std::vector<double> divisions, subdivisions;
        std::vector<int> parts { 1 };
        for (int i = at + 1; i < nextAt; ++i)
        {
            const auto& role = placed[(size_t) i].marker->role;
            if (role == "division")          { divisions.push_back (placed[(size_t) i].ms); parts.push_back (1); }
            else if (role == "subdivision")  { subdivisions.push_back (placed[(size_t) i].ms); ++parts.back(); }
        }
        const int numDivisions = (int) parts.size();

        // Unequal counts of subdivisions give a metre in groups, when they fit its upper number (else they are dropped).
        bool unequal = false;
        for (int i = 0; i + 1 < numDivisions; ++i)
            if (parts[(size_t) i] != parts[(size_t) i + 1]) unequal = true;
        int total = 0;
        if (unequal)
        {
            int common = parts[0];
            for (int part : parts) common = std::gcd (common, part);
            for (int& part : parts) part /= juce::jmax (1, common);
            for (int part : parts) total += part;
            if (total > 0 && metre.upper() % total == 0)
            {
                const int times = metre.upper() / total;
                metre.groups.clear();
                for (int part : parts) metre.groups.push_back (part * times);
            }
            else unequal = false;
        }

        Bar bar;
        bar.marker = here.index;
        bar.metre = metre;
        bar.start = here.ms;
        bar.subdivisions = subdivisions;
        if (hasNext)
        {
            bar.kind = Bar::Kind::drawn;
            bar.end = placed[(size_t) nextAt].ms;
        }
        else
        {
            // The last bar marker. bach: a tempo marker inside the bar before it sets its tempo (one within 10 ms
            // after this marker counts as standing before it). With a single bar marker Maket also takes a tempo
            // marker that stands anywhere before it; bach has 60 there.
            const double from = k > 0 ? placed[(size_t) starts[(size_t) k - 1]].ms : -1.0e18;
            for (const auto& other : placed)
            {
                if (other.marker->role != "tempo" || other.ms < from || other.ms > here.ms + sameMs) continue;
                Figure figure;
                double perMinute = 0.0;
                if (tempoOf (*other.marker, figure, perMinute, metre.beat()) && figure.whole() > 0.0)
                    wholeMs = 60000.0 / (perMinute * figure.whole());
            }
            bar.kind = Bar::Kind::open;
            bar.end = bar.start + std::max (1.0, wholeMs * metre.whole());
        }
        const double length = bar.length();
        setTempoOf (bar, length);

        if (numDivisions > 1)
        {
            // Each division marker begins a beat; the beats are equal parts of the metre, or its groups.
            for (int i = 0; i < numDivisions; ++i)
            {
                Beat beat;
                beat.ms = i == 0 ? bar.start : divisions[(size_t) i - 1];
                beat.marked = true;
                beat.length = unequal ? reduced ((juce::int64) metre.upper() * parts[(size_t) i], (juce::int64) metre.lower * total)
                                      : reduced (metre.upper(), (juce::int64) metre.lower * numDivisions);
                bar.beats.push_back (beat);
            }
        }
        else
        {
            spreadBeats (bar, bar.start, length);
            if (! bar.beats.empty()) bar.beats.front().marked = true;
        }
        wholeMs = metre.whole() > 0.0 ? length / metre.whole() : wholeMs;
        out.bars.push_back (std::move (bar));
    }
    if (out.bars.empty()) return out;

    // After the last bar marker: bars of its bar's length, until the last note has ended.
    {
        const Bar last = out.bars.back();
        const double length = std::max (1.0, last.length());
        for (double from = last.end; from < until && (int) out.bars.size() < mostBars; from += length)
        {
            Bar bar;
            bar.kind = Bar::Kind::after;
            bar.metre = last.metre;
            bar.start = from;
            bar.end = from + length;
            setTempoOf (bar, length);
            spreadBeats (bar, from, length);
            out.bars.push_back (std::move (bar));
        }
    }

    // Before the first bar marker.
    {
        const Bar first = out.bars.front();
        const double length = std::max (1.0, first.length());
        if (first.start >= pickupPart * length / (double) juce::jmax (1, (int) first.beats.size()))
        {
            std::vector<Bar> before;
            for (double to = first.start; to > 0.0 && (int) (out.bars.size() + before.size()) < mostBars; to -= length)
            {
                Bar bar;
                bar.kind = Bar::Kind::before;
                bar.metre = first.metre;
                bar.start = to - length;
                bar.end = to;
                setTempoOf (bar, length);
                spreadBeats (bar, bar.start, length);
                before.push_back (std::move (bar));
            }
            out.bars.insert (out.bars.begin(), before.rbegin(), before.rend());
        }
        else if (first.start > 0.0)
        {
            // Too little for a bar of its own: the first bar begins at the start (its tempo stays what the markers give).
            out.bars.front().start = 0.0;
            if (! out.bars.front().beats.empty()) out.bars.front().beats.front().ms = 0.0;
        }
    }

    for (size_t i = 0; i < out.bars.size(); ++i)
    {
        out.bars[i].number = (int) i + 1;
        out.bars[i].metreShown = i == 0 || out.bars[i].metre != out.bars[i - 1].metre;
    }
    return out;
}

juce::String describe (const Layout& bars, int marker)
{
    const auto* bar = bars.ofMarker (marker);
    if (bar == nullptr) return {};
    return "Bar " + juce::String (bar->number) + " of " + juce::String ((int) bars.bars.size()) + ": " + bar->metre.text() + ", " + bar->tempoText()
           + ", " + trimmedNumber (bar->length(), 0) + " ms" + (bar->kind == Bar::Kind::open ? " (the last bar line: its length comes from the tempo before it)" : "");
}

juce::Result parseTempo (const juce::String& typed, const Figure& own, Figure& figure, double& perMinute)
{
    // "60" in the bar's own beat, or "1/8 72" (also "1/8 = 72").
    juce::StringArray words;
    words.addTokens (typed.replaceCharacter ('=', ' ').replaceCharacter (',', '.').trim(), " \t", "");
    words.removeEmptyStrings();
    figure = own;
    if (words.size() == 2)
    {
        const auto upper = words[0].upToFirstOccurrenceOf ("/", false, false), lower = words[0].fromFirstOccurrenceOf ("/", false, false);
        if (! words[0].containsChar ('/') || ! upper.containsOnly ("0123456789") || ! lower.containsOnly ("0123456789") || upper.getIntValue() < 1 || lower.getIntValue() < 1)
            return juce::Result::fail ("The note value of a tempo is a part of a whole note, such as 1/4 or 3/8.");
        figure = reduced (upper.getIntValue(), lower.getIntValue());
        words.remove (0);
    }
    if (words.size() != 1 || ! words[0].containsOnly ("0123456789.") || words[0].retainCharacters (".").length() > 1 || words[0].getDoubleValue() <= 0.0)
        return juce::Result::fail ("A tempo is the beats a minute, such as 60, with a note value before it when it is not the bar's own beat: 1/8 72.");
    perMinute = words[0].getDoubleValue();
    return juce::Result::ok();
}

juce::Result setTempo (Roll& roll, int marker, const juce::String& typed, int* moved)
{
    const auto bars = layout (roll);
    const auto* bar = bars.ofMarker (marker);
    if (bar == nullptr) return juce::Result::fail ("No bar begins at this marker.");
    const Bar* next = nullptr;
    for (const auto& other : bars.bars)
        if (other.number > bar->number && other.marker >= 0) { next = &other; break; }
    if (bar->kind != Bar::Kind::drawn || next == nullptr)
        return juce::Result::fail ("No bar line follows this one, so there is nothing to move: add the next bar line first.");

    Figure figure = bar->figure;
    double perMinute = 0.0;
    if (const auto r = parseTempo (typed, bar->figure, figure, perMinute); r.failed()) return r;

    const double begins = roll.markers[(size_t) marker].position;
    const double length = 60000.0 * (bar->metre.whole() / figure.whole()) / perMinute;
    if (length < 1.0) return juce::Result::fail ("At that tempo the bar would be shorter than a millisecond.");
    // The bar marker after the next one: this bar may not run past it.
    for (const auto& other : bars.bars)
        if (other.number > next->number && other.marker >= 0)
        {
            if (begins + length >= roll.markers[(size_t) other.marker].position - 1.0)
                return juce::Result::fail ("At that tempo the bar would run past the bar line after the next one (" + trimmedNumber (begins + length, 0) + " ms).");
            break;
        }
    const int now = markers::move (roll, next->marker, begins + length);
    if (moved != nullptr) *moved = now;
    return juce::Result::ok();
}

} // namespace maket::bars
