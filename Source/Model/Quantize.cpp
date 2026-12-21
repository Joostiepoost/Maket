// Quantize.cpp — see Quantize.h.

#include "Quantize.h"

#include "../Formats/BachRoll.h"
#include "../Formats/BachScore.h"
#include "../Formats/LlllText.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <numeric>

namespace maket::quantize
{

// --- Rational -------------------------------------------------------------------------

Rational::Rational (juce::int64 n, juce::int64 d)
{
    if (d < 0) { n = -n; d = -d; }
    if (d == 0) d = 1;
    const auto g = std::gcd (n < 0 ? -n : n, d);
    num = g > 1 ? n / g : n;
    den = g > 1 ? d / g : d;
}

juce::int64 Rational::timesOf (const Rational& unit) const
{
    if (unit.num <= 0) return -1;
    const Rational times (num * unit.den, den * unit.num);
    return times.den == 1 ? times.num : -1;
}

juce::String Rational::text() const
{
    return den == 1 ? juce::String (num) : juce::String (num) + "/" + juce::String (den);
}

bool Rational::parse (const juce::String& text, Rational& result)
{
    const auto t = text.trim();
    if (t.isEmpty() || ! t.containsOnly ("0123456789/")) return false;
    const auto n = t.upToFirstOccurrenceOf ("/", false, false).getLargeIntValue();
    const auto d = t.contains ("/") ? t.fromFirstOccurrenceOf ("/", false, false).getLargeIntValue() : 1;
    if (n <= 0 || d <= 0 || d > 1024) return false;
    result = Rational (n, d);
    return true;
}

// --- Settings -------------------------------------------------------------------------

namespace
{
    juce::String listText (const std::vector<Rational>& units)
    {
        juce::StringArray words;
        for (const auto& unit : units) words.add (unit.text());
        return words.joinIntoString (" ");
    }
}

juce::String Settings::unitsText() const
{
    if (! dynamic) return listText (units);
    juce::String text ("dynamic");
    for (const auto& step : steps)
    {
        text << " [ " << listText (step.units) << " ]";
        if (step.below > 0.0) text << " " << juce::String (juce::roundToInt (step.below));
    }
    return text;
}

juce::Result Settings::setUnits (const juce::String& typed)
{
    auto text = typed.replaceCharacters ("()", "[]").replace ("[", " [ ").replace ("]", " ] ").trim();
    juce::StringArray words;
    words.addTokens (text, " \t\r\n", "");
    words.removeEmptyStrings();
    if (words.isEmpty()) return juce::Result::fail ("No smallest unit is given. Write for instance `1/16 1/12`.");

    const auto fail = [] (const juce::String& word)
    {
        return juce::Result::fail ("`" + word + "` is no smallest unit. Write parts of a whole note, such as `1/16 1/12`, or `dynamic [ 1/16 1/12 ] 10 [ 1/32 1/24 ]`.");
    };

    if (words[0] != "dynamic" && words[0] != "dyn")
    {
        std::vector<Rational> list;
        for (const auto& word : words)
        {
            Rational unit;
            if (! Rational::parse (word, unit)) return fail (word);
            list.push_back (unit);
        }
        dynamic = false;
        units = list;
        return juce::Result::ok();
    }

    // dynamic [ units ] threshold [ units ] threshold [ units ]
    std::vector<Step> list;
    int i = 1;
    while (i < words.size())
    {
        if (words[i] != "[") return fail (words[i]);
        Step step;
        for (++i; i < words.size() && words[i] != "]"; ++i)
        {
            Rational unit;
            if (! Rational::parse (words[i], unit)) return fail (words[i]);
            step.units.push_back (unit);
        }
        if (i >= words.size() || step.units.empty()) return juce::Result::fail ("A list of units after `dynamic` is empty or not closed.");
        ++i;
        if (i < words.size())
        {
            if (! words[i].containsOnly ("0123456789.") || words[i].getDoubleValue() <= 0.0)
                return juce::Result::fail ("Between two lists of units stands the number of events for each whole note below which the first list counts; `" + words[i] + "` is none.");
            step.below = words[i].getDoubleValue();
            ++i;
            if (i >= words.size()) return juce::Result::fail ("After the number " + words[i - 1] + " a list of units is missing.");
        }
        list.push_back (std::move (step));
    }
    if (list.empty()) return juce::Result::fail ("After `dynamic` no list of units follows.");
    dynamic = true;
    steps = list;
    return juce::Result::ok();
}

const std::vector<Rational>& Settings::unitsFor (double density) const
{
    if (! dynamic || steps.empty()) return units;
    for (const auto& step : steps)
        if (step.below <= 0.0 || density < step.below) return step.units;
    return steps.back().units;
}

Rational Settings::smallestUnit() const
{
    Rational smallest (1, 4);
    bool any = false;
    const auto look = [&] (const std::vector<Rational>& list)
    {
        for (const auto& unit : list)
            if (! any || unit < smallest) { smallest = unit; any = true; }
    };
    if (dynamic) for (const auto& step : steps) look (step.units);
    else look (units);
    return smallest;
}

// --- Facts ----------------------------------------------------------------------------

juce::String Facts::remark() const
{
    const auto count = [] (int n, const char* one, const char* more) { return juce::String (n) + " " + (n == 1 ? one : more); };
    juce::String text;
    text << "Quantized: " << count (voices, "voice", "voices") << " in " << count (measures, "measure", "measures") << ", " << count (notes, "note", "notes") << ". ";
    if (notes > 0)
        text << moved << (moved == 1 ? " beginning was" : " beginnings were") << " moved, by " << juce::String (meanShiftMs, 1) << " ms on average and at most "
             << juce::String (maxShiftMs, 1) << " ms (bar " << maxShiftBar << "). ";
    if (! unitsUsed.isEmpty()) text << "Smallest units: " << unitsUsed.joinIntoString (", ") << ". ";
    if (graceNotes > 0) text << graceNotes << (graceNotes == 1 ? " note was" : " notes were") << " too short for the grid and became " << (graceNotes == 1 ? "a grace note. " : "grace notes. ");
    if (mergedNotes > 0) text << mergedNotes << (mergedNotes == 1 ? " note was" : " notes were") << " too short for the grid and joined " << (mergedNotes == 1 ? "its" : "their") << " neighbour. ";
    if (deletedNotes > 0) text << deletedNotes << (deletedNotes == 1 ? " note was" : " notes were") << " too short for the grid and " << (deletedNotes == 1 ? "is" : "are") << " gone. ";
    if (boxesGivenUp > 0) text << "In " << count (boxesGivenUp, "beat", "beats") << " no way filled the grid until the shortest pieces were given up. ";
    if (boxesWithoutUnit > 0) text << "In " << count (boxesWithoutUnit, "beat", "beats") << " no unit of the list fits; " << (boxesWithoutUnit == 1 ? "it was" : "they were") << " cut in equal parts. ";
    if (tempi > 0)
    {
        text << count (tempi, "tempo", "tempi") << " written";
        if (std::abs (driftMs) >= 0.05) text << "; by their rounding the score ends " << juce::String (std::abs (driftMs), 1) << " ms " << (driftMs > 0.0 ? "later" : "earlier") << " than the bars";
        text << ". ";
    }
    else text << "No tempo written. ";
    if (leadMs > 0.5) text << "The first measure begins " << juce::String (juce::roundToInt (leadMs)) << " ms before the start of the roll. ";
    return text.trim();
}

// --- Settings under a name ---------------------------------------------------------------

namespace
{
    const juce::StringArray algorithmWords { "greedy", "exhaustive", "exhaustive greedy first" };
    const juce::StringArray priorityWords { "linear", "backwards", "notes first decreasing", "notes first increasing", "rests first decreasing", "rests first increasing" };
    const juce::StringArray smallWords { "delete", "merge", "grace notes" };
    const juce::StringArray mergingWords { "to next", "to previous", "to smallest", "to biggest", "to both" };
    const juce::StringArray discardWords { "never", "tied to next", "tied to previous", "tied to next and previous", "tied to next or previous", "each note has a tie" };
    const juce::StringArray tempiWords { "none", "from tempo markers", "from bar lines", "from divisions" };
    const juce::StringArray compensationWords { "at tempo change", "at each measure", "at each division" };

    template <typename E>
    void choose (const juce::var& object, const char* name, const juce::StringArray& words, E& value)
    {
        if (! object.hasProperty (name)) return;
        const int index = words.indexOf (object[name].toString());
        if (index >= 0) value = (E) index;
    }

    void number (const juce::var& object, const char* name, double least, double most, double& value)
    {
        if (! object.hasProperty (name)) return;
        const auto& v = object[name];
        if (v.isDouble() || v.isInt() || v.isInt64()) value = juce::jlimit (least, most, (double) v);
    }

    void number (const juce::var& object, const char* name, int least, int most, int& value)
    {
        double d = value;
        number (object, name, (double) least, (double) most, d);
        value = juce::roundToInt (d);
    }

    void flag (const juce::var& object, const char* name, bool& value)
    {
        if (object.hasProperty (name) && object[name].isBool()) value = (bool) object[name];
    }
}

juce::var Settings::toVar() const
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("units", unitsText());
    o->setProperty ("algorithm", algorithmWords[(int) algorithm]);
    o->setProperty ("priority", priorityWords[(int) priority]);
    o->setProperty ("approximation width", approxWidth);
    o->setProperty ("most tries", maxIterations);
    o->setProperty ("small notes threshold", smallPercent);
    o->setProperty ("box edge threshold", edgePercent);
    o->setProperty ("small notes", smallWords[(int) smallNotes]);
    o->setProperty ("merging", mergingWords[(int) merging]);
    o->setProperty ("avoid grace notes", avoidGrace);
    o->setProperty ("discard grace notes", discardWords[(int) discardGrace]);
    o->setProperty ("grace notes threshold", gracePercent);
    o->setProperty ("preserve synchronicities", sync);
    o->setProperty ("tempi", tempiWords[(int) tempi]);
    o->setProperty ("tempo compensation", compensationWords[(int) compensation]);
    o->setProperty ("tempo digits", tempoDigits);
    return juce::var (o);
}

void Settings::fromVar (const juce::var& object)
{
    if (! object.isObject()) return;
    if (object.hasProperty ("units")) setUnits (object["units"].toString());
    choose (object, "algorithm", algorithmWords, algorithm);
    choose (object, "priority", priorityWords, priority);
    number (object, "approximation width", 0, 8, approxWidth);
    number (object, "most tries", 0, 1000, maxIterations);
    number (object, "small notes threshold", 0.0, 100.0, smallPercent);
    number (object, "box edge threshold", 0.0, 100.0, edgePercent);
    choose (object, "small notes", smallWords, smallNotes);
    choose (object, "merging", mergingWords, merging);
    flag (object, "avoid grace notes", avoidGrace);
    choose (object, "discard grace notes", discardWords, discardGrace);
    number (object, "grace notes threshold", 0.0, 100.0, gracePercent);
    flag (object, "preserve synchronicities", sync);
    choose (object, "tempi", tempiWords, tempi);
    choose (object, "tempo compensation", compensationWords, compensation);
    number (object, "tempo digits", 0, 6, tempoDigits);
}

juce::String Settings::differencesText() const
{
    const Settings own;
    juce::StringArray words;
    if (unitsText() != own.unitsText()) words.add ("units " + unitsText());
    if (algorithm != own.algorithm) words.add (algorithmWords[(int) algorithm]);
    if (priority != own.priority) words.add (priorityWords[(int) priority]);
    if (approxWidth != own.approxWidth) words.add ("width " + juce::String (approxWidth));
    if (maxIterations != own.maxIterations) words.add ("at most " + juce::String (maxIterations) + " tries");
    if (std::abs (smallPercent - own.smallPercent) > 1.0e-9) words.add ("small notes below " + juce::String (smallPercent) + " %");
    if (std::abs (edgePercent - own.edgePercent) > 1.0e-9) words.add ("box edge " + juce::String (edgePercent) + " %");
    if (smallNotes != own.smallNotes) words.add ("small notes: " + smallWords[(int) smallNotes]);
    if (merging != own.merging) words.add ("merging " + mergingWords[(int) merging]);
    if (avoidGrace != own.avoidGrace) words.add ("grace notes avoided");
    if (discardGrace != own.discardGrace) words.add ("grace notes dropped: " + discardWords[(int) discardGrace]);
    if (std::abs (gracePercent - own.gracePercent) > 1.0e-9) words.add ("grace notes below " + juce::String (gracePercent) + " % dropped");
    if (sync != own.sync) words.add ("voices kept together");
    if (tempi != own.tempi) words.add ("tempi " + tempiWords[(int) tempi]);
    if (compensation != own.compensation) words.add ("compensation " + compensationWords[(int) compensation]);
    if (tempoDigits != own.tempoDigits) words.add (juce::String (tempoDigits) + " decimals");
    return words.joinIntoString (", ");
}

// --- Sets -------------------------------------------------------------------------------

const Sets::Set* Sets::find (const juce::String& name) const
{
    for (const auto& set : sets) if (set.name.equalsIgnoreCase (name.trim())) return &set;
    return nullptr;
}

void Sets::put (const juce::String& name, const Settings& settings)
{
    const auto trimmed = name.trim();
    if (trimmed.isEmpty()) return;
    remove (trimmed);
    sets.push_back ({ trimmed, settings });
    std::sort (sets.begin(), sets.end(), [] (const Set& a, const Set& b) { return a.name.compareIgnoreCase (b.name) < 0; });
}

bool Sets::remove (const juce::String& name)
{
    for (size_t i = 0; i < sets.size(); ++i)
        if (sets[i].name.equalsIgnoreCase (name.trim())) { sets.erase (sets.begin() + (long) i); return true; }
    return false;
}

juce::StringArray Sets::names() const
{
    juce::StringArray list;
    for (const auto& set : sets) list.add (set.name);
    return list;
}

juce::String Sets::toText() const
{
    juce::Array<juce::var> list;
    for (const auto& set : sets)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("name", set.name);
        o->setProperty ("settings", set.settings.toVar());
        list.add (juce::var (o));
    }
    auto* root = new juce::DynamicObject();
    root->setProperty ("quantize sets", list);
    return juce::JSON::toString (juce::var (root));
}

void Sets::fromText (const juce::String& text)
{
    sets.clear();
    const auto root = juce::JSON::parse (text);
    if (const auto* list = root["quantize sets"].getArray())
        for (const auto& item : *list)
        {
            const auto name = item["name"].toString().trim();
            if (name.isEmpty()) continue;
            Settings settings;
            settings.fromVar (item["settings"]);
            put (name, settings);
        }
}

void Sets::load (const juce::File& file)
{
    sets.clear();
    if (file.existsAsFile()) fromText (file.loadFileAsString());
}

bool Sets::save (const juce::File& file) const
{
    file.getParentDirectory().createDirectory();
    return file.replaceWithText (toText(), false, false, "\n");
}

// --- The quantizer ----------------------------------------------------------------------

namespace
{
    struct Box
    {
        int measure = 0;
        double startMs = 0.0, endMs = 0.0;
        Rational width;
        Rational place;         // in its measure
    };

    struct Sound { int voice = 0, chord = 0, note = 0; double on = 0.0, off = 0.0; };

    /** A stretch of a box in which the same notes sound. */
    struct Part
    {
        double length = 0.0;                // parts of a whole note, as played
        double fromMs = 0.0, toMs = 0.0;
        std::vector<size_t> sounding;       // which sounds; empty: a rest
        bool zero = false;                  // without length, and kept: grace notes in waiting
        int cells = 0;                      // its length on the grid
        bool isRest() const                 { return sounding.empty(); }
    };

    const double eps = 1.0e-6;

    // --- the search of one box (bach: quantize_box_single_step) ---

    struct Candidate { int unit = -1; int cells = 0; double error = 0.0; };     // unit -1: no length

    struct Search
    {
        const std::vector<double>& lengths;     // in the order they are taken
        const Rational& width;
        const std::vector<Rational>& units;
        const Settings& settings;
        bool zeroAllowed = false;

        std::vector<int> lines;                 // how many of each unit fill the box; 0: it does not divide the box
        std::vector<std::vector<Candidate>> candidates;
        std::vector<Candidate> current, best;
        double bestDistance = -1.0;
        int cycles = 0, bound = 1000;
        bool stop = false;

        Search (const std::vector<double>& l, const Rational& w, const std::vector<Rational>& u, const Settings& s)
            : lengths (l), width (w), units (u), settings (s)
        {
            zeroAllowed = settings.smallNotes == Settings::SmallNotes::grace && ! settings.avoidGrace;
            if (settings.maxIterations > 0) bound = juce::jmin (bound, settings.maxIterations);
            for (const auto& unit : units)
            {
                const auto n = width.timesOf (unit);
                lines.push_back (n >= 1 && n <= 4096 ? (int) n : 0);
            }
            const int w2 = juce::jlimit (0, 8, settings.approxWidth);
            for (const double length : lengths)
            {
                std::vector<Candidate> list;
                for (size_t index = 0; index < units.size(); ++index)
                {
                    if (lines[index] == 0) continue;
                    const double value = units[index].value();
                    const int nearest = (int) std::round (length / value);
                    for (int i = -w2; i <= w2; ++i)
                        if (nearest + i > 0) list.push_back ({ (int) index, nearest + i, length - (nearest + i) * value });
                }
                list.push_back ({ -1, 0, length });
                std::stable_sort (list.begin(), list.end(), [] (const Candidate& a, const Candidate& b) { return std::abs (a.error) < std::abs (b.error) - 1.0e-12; });
                candidates.push_back (std::move (list));
            }
            current.resize (lengths.size());
        }

        void walk (size_t depth, int unit, int used, double carried)
        {
            const size_t n = lengths.size();
            auto list = candidates[depth];
            if (settings.algorithm != Settings::Algorithm::exhaustive)
                std::stable_sort (list.begin(), list.end(), [carried] (const Candidate& a, const Candidate& b) { return std::abs (a.error + carried) < std::abs (b.error + carried) - 1.0e-12; });

            for (const auto& candidate : list)
            {
                if (stop) return;
                if (cycles >= bound) { stop = true; return; }
                bool fits = true;
                const bool last = depth + 1 == n;
                if (candidate.unit < 0)
                {
                    fits = zeroAllowed && (! last || (unit >= 0 && used == lines[(size_t) unit]));
                }
                else
                {
                    const int total = lines[(size_t) candidate.unit];
                    if (unit >= 0 && candidate.unit != unit) fits = false;
                    else if (used + candidate.cells > total) fits = false;
                    else if (last && used + candidate.cells != total) fits = false;
                    else if (settings.avoidGrace && (int) (n - depth) > total - used) fits = false;
                    else if (! zeroAllowed && total - used - candidate.cells < (int) (n - depth - 1)) fits = false;     // (nothing would be left for the ones after it)
                }
                if (! fits) { ++cycles; continue; }

                current[depth] = candidate;
                if (last)
                {
                    ++cycles;
                    double distance = 0.0;
                    for (size_t k = 0; k < n; ++k)
                    {
                        const double d = (current[k].unit < 0 ? 0.0 : current[k].cells * units[(size_t) current[k].unit].value()) - lengths[k];
                        distance += d * d;
                    }
                    if (bestDistance < 0.0 || distance < bestDistance - 1.0e-15) { bestDistance = distance; best = current; }
                    if (settings.algorithm == Settings::Algorithm::greedy) stop = true;
                    return;     // (only one length of the last piece fills the box)
                }
                walk (depth + 1, candidate.unit >= 0 ? candidate.unit : unit, used + candidate.cells, carried + candidate.error);
            }
        }

        bool run()
        {
            if (lengths.empty()) return false;
            walk (0, -1, 0, 0.0);
            return bestDistance >= 0.0;
        }
    };

    /** The order in which the pieces of a box are taken (bach: quantizationpriority). */
    std::vector<size_t> orderOf (const std::vector<double>& lengths, const std::vector<bool>& rests, Settings::Priority priority)
    {
        std::vector<size_t> order (lengths.size());
        std::iota (order.begin(), order.end(), (size_t) 0);
        using P = Settings::Priority;
        if (priority == P::backwards) { std::reverse (order.begin(), order.end()); return order; }
        if (priority == P::linear) return order;
        const bool notesFirst = priority == P::notesFirstDecreasing || priority == P::notesFirstIncreasing;
        const bool decreasing = priority == P::notesFirstDecreasing || priority == P::restsFirstDecreasing;
        std::stable_sort (order.begin(), order.end(), [&] (size_t a, size_t b) -> bool
        {
            // (the kind of the answer is named: on the Mac an entry of a list of yes and no is no plain yes or no)
            if (rests[a] != rests[b]) return notesFirst ? (bool) rests[b] : (bool) rests[a];
            if (std::abs (lengths[a] - lengths[b]) < 1.0e-12) return false;
            return decreasing ? lengths[a] > lengths[b] : lengths[a] < lengths[b];
        });
        return order;
    }

    /** Lays the lengths of a box on the grid of one unit. False when no way fills the box. */
    bool searchBox (const std::vector<double>& lengths, const std::vector<bool>& rests, const Rational& width, const std::vector<Rational>& units,
                    const Settings& settings, std::vector<int>& cells, Rational& unitUsed)
    {
        const auto order = orderOf (lengths, rests, settings.priority);
        std::vector<double> taken;
        for (const auto i : order) taken.push_back (lengths[i]);
        Search search (taken, width, units, settings);
        if (! search.run()) return false;
        cells.assign (lengths.size(), 0);
        for (size_t k = 0; k < order.size(); ++k)
        {
            cells[order[k]] = search.best[k].cells;
            if (search.best[k].unit >= 0) unitUsed = units[(size_t) search.best[k].unit];
        }
        return true;
    }

    /** When nothing else goes: every cut on the nearest line of one grid. */
    void snapBox (const std::vector<double>& lengths, const Rational& width, const Rational& unit, std::vector<int>& cells)
    {
        const int n = (int) lengths.size();
        const int total = (int) juce::jmax ((juce::int64) 1, width.timesOf (unit));
        const double u = unit.value();
        cells.assign ((size_t) n, 0);
        double place = 0.0;
        int before = 0;
        for (int k = 0; k < n - 1; ++k)
        {
            place += lengths[(size_t) k];
            const int line = juce::jlimit (before, total, (int) std::floor (place / u + 0.5));
            cells[(size_t) k] = line - before;
            before = line;
        }
        cells[(size_t) n - 1] = total - before;
    }

    /** bach's rounding of a tempo: down when the score runs ahead of the bars (error > 0: the bars are later), up
        when it runs behind, to the nearest when it is on time. */
    double approxTempo (double value, int digits, double errorMs)
    {
        const double scale = std::pow (10.0, juce::jlimit (0, 6, digits));
        const double scaled = value * scale;
        const double whole = std::floor (scaled + 1.0e-9);
        const double rest = scaled - whole;
        if (rest < 1.0e-9) return whole / scale;
        int direction = 0;
        if (errorMs > 1.0e-6) direction = -1;
        else if (errorMs < -1.0e-6) direction = 1;
        else direction = rest <= 0.5 ? -1 : 1;
        return (whole + (direction == 1 ? 1.0 : 0.0)) / scale;
    }

    /** Everything that is the same for all voices: the measures with their tempi, and the boxes. */
    struct Frame
    {
        std::vector<Measure> measures;
        std::vector<Box> boxes;
    };

    /** One run over the boxes with a set of sounds (one voice, or all voices together). */
    struct Run
    {
        const Roll& roll;
        const Settings& settings;
        const Frame& frame;
        Facts& facts;
        std::map<juce::String, int>& unitCount;

        Run (const Roll& r, const Settings& s, const Frame& f, Facts& fa, std::map<juce::String, int>& u)
            : roll (r), settings (s), frame (f), facts (fa), unitCount (u) {}

        std::vector<Sound> sounds;
        std::vector<int> voices;                            // the voices these sounds belong to, in order
        std::vector<std::vector<Measure>> measures;         // for each of them
        std::vector<bool> placed;
        std::vector<double> begins;
        std::vector<int> beginsBar;
        std::vector<std::vector<size_t>> waiting;           // for each voice: notes without length, to be grace notes
        std::vector<std::vector<size_t>> lastSet;           // for each voice: what its last piece in this box holds
        std::vector<bool> hasLast;

        bool tiedFromBefore (const Part& part, size_t s) const  { return sounds[s].on < part.fromMs - eps; }
        bool tiedOnAfter (const Part& part, size_t s) const     { return sounds[s].off > part.toMs + eps; }

        /** bach's "discard grace chords when". */
        bool discardedByTies (const Part& part) const
        {
            if (part.sounding.empty()) return true;
            bool allNext = true, allBefore = true, each = true;
            for (const auto s : part.sounding)
            {
                const bool before = tiedFromBefore (part, s), next = tiedOnAfter (part, s);
                allNext = allNext && next;
                allBefore = allBefore && before;
                each = each && (before || next);
            }
            switch (settings.discardGrace)
            {
                case Settings::DiscardGrace::never:          return false;
                case Settings::DiscardGrace::tiedToNext:     return allNext;
                case Settings::DiscardGrace::tiedToPrevious: return allBefore;
                case Settings::DiscardGrace::tiedToBoth:     return allNext && allBefore;
                case Settings::DiscardGrace::tiedToEither:   return allNext || allBefore;
                case Settings::DiscardGrace::eachNoteTied:   return each;
            }
            return false;
        }

        /** Gives up a piece (bach: destroy_rhythm_element_or_turn_it_into_grace): its time goes to a neighbour;
            the piece becomes grace notes in waiting, or its notes join the neighbour, or they go. */
        void giveUp (std::vector<Part>& parts, size_t index, bool notesMayMerge, double smallestUnit)
        {
            auto& part = parts[index];
            bool grace = settings.smallNotes == Settings::SmallNotes::grace, forced = false;
            if (grace)
            {
                if (settings.gracePercent > 0.0 && part.length <= settings.gracePercent / 100.0 * smallestUnit) { grace = false; forced = true; }
                else if (part.isRest() || discardedByTies (part)) { grace = false; forced = true; }
            }

            // Where the time goes.
            int left = (int) index - 1, right = (int) index + 1;
            while (left >= 0 && parts[(size_t) left].zero) --left;
            while (right < (int) parts.size() && parts[(size_t) right].zero) ++right;
            if (right >= (int) parts.size()) right = -1;
            using M = Settings::Merging;
            if (settings.merging == M::toPrevious) { if (left >= 0) right = -1; }
            else if (settings.merging == M::toNext) { if (right >= 0) left = -1; }
            else if (settings.merging == M::toSmallest || settings.merging == M::toBiggest)
            {
                if (left >= 0 && right >= 0)
                {
                    const bool leftSmaller = parts[(size_t) left].length < parts[(size_t) right].length;
                    if (leftSmaller == (settings.merging == M::toSmallest)) right = -1; else left = -1;
                }
            }
            // (notes are not merged into a rest when there is a chord on the other side)
            if (left >= 0 && right >= 0)
            {
                if (parts[(size_t) left].isRest() && ! parts[(size_t) right].isRest()) left = -1;
                else if (parts[(size_t) right].isRest() && ! parts[(size_t) left].isRest()) right = -1;
            }
            if (left >= 0 && right >= 0)
            {
                parts[(size_t) left].length += 0.5 * part.length;
                parts[(size_t) right].length += 0.5 * part.length;
                const double middle = 0.5 * (part.fromMs + part.toMs);
                parts[(size_t) left].toMs = middle;
                parts[(size_t) right].fromMs = middle;
            }
            else if (left >= 0)  { parts[(size_t) left].length += part.length;  parts[(size_t) left].toMs = part.toMs; }
            else if (right >= 0) { parts[(size_t) right].length += part.length; parts[(size_t) right].fromMs = part.fromMs; }

            if (grace)
            {
                part.zero = true;
                part.length = 0.0;
                return;
            }
            if (settings.smallNotes == Settings::SmallNotes::merge && ! forced && notesMayMerge && ! part.isRest())
                for (const int to : { left, right })
                    if (to >= 0)
                        for (const auto s : part.sounding)
                        {
                            auto& there = parts[(size_t) to].sounding;
                            if (std::find (there.begin(), there.end(), s) == there.end()) { there.push_back (s); merged.push_back (s); }
                        }
            parts.erase (parts.begin() + (long) index);
        }

        std::vector<size_t> merged;     // sounds that joined a neighbour

        /** Neighbours that hold the same are one (bach: merge_rests_and_alltied_chords). */
        static void joinEqual (std::vector<Part>& parts)
        {
            for (size_t i = 1; i < parts.size();)
            {
                auto& a = parts[i - 1];
                auto& b = parts[i];
                if (! a.zero && ! b.zero && a.sounding == b.sounding)
                {
                    a.length += b.length;
                    a.toMs = b.toMs;
                    parts.erase (parts.begin() + (long) i);
                }
                else ++i;
            }
        }

        static size_t withLength (const std::vector<Part>& parts)
        {
            size_t n = 0;
            for (const auto& part : parts) if (! part.zero) ++n;
            return n;
        }

        void settle (const Box& box, std::vector<Part>& parts, Rational& unit)
        {
            const double width = box.width.value();
            const auto smallestOf = [] (const std::vector<Rational>& list)
            {
                Rational least = list.front();
                for (const auto& u : list) if (u < least) least = u;
                return least;
            };
            const auto* units = &settings.unitsFor ((double) parts.size() / width);
            double smallest = smallestOf (*units).value();

            // The edges of the box: a short rest or tied piece there goes (bach: boxedgetiedurthresh).
            const auto atHead = [&] (const Part& part)
            {
                for (const auto s : part.sounding) if (! (sounds[s].on < box.startMs - eps)) return false;
                return true;
            };
            const auto atTail = [&] (const Part& part)
            {
                for (const auto s : part.sounding) if (! (sounds[s].off > box.endMs + eps)) return false;
                return true;
            };
            while (withLength (parts) > 1 && ! parts.front().zero && atHead (parts.front()) && parts.front().length <= settings.edgePercent / 100.0 * smallest)
                giveUp (parts, 0, false, smallest);
            while (withLength (parts) > 1 && ! parts.back().zero && atTail (parts.back()) && parts.back().length <= settings.edgePercent / 100.0 * smallest)
                giveUp (parts, parts.size() - 1, false, smallest);

            // Pieces too small for anything (bach: durthresh).
            for (size_t i = 0; i < parts.size();)
            {
                if (! parts[i].zero && withLength (parts) > 1 && parts[i].length <= settings.smallPercent / 100.0 * smallest)
                {
                    const auto before = parts.size();
                    giveUp (parts, i, true, smallest);
                    if (parts.size() == before) ++i;
                }
                else ++i;
            }
            joinEqual (parts);

            units = &settings.unitsFor ((double) parts.size() / width);
            smallest = smallestOf (*units).value();

            // The search; when no way fills the box, the shortest piece is given up and it is tried again.
            const auto attempt = [&]
            {
                std::vector<double> lengths;
                std::vector<bool> rests;
                std::vector<size_t> which;
                for (size_t i = 0; i < parts.size(); ++i)
                    if (! parts[i].zero) { lengths.push_back (parts[i].length); rests.push_back (parts[i].isRest()); which.push_back (i); }
                if (lengths.size() <= 1)
                {
                    // One piece fills the box, whatever its width.
                    if (! which.empty()) parts[which[0]].cells = -1;
                    unit = box.width;
                    return true;
                }
                std::vector<int> cells;
                if (! searchBox (lengths, rests, box.width, *units, settings, cells, unit)) return false;
                for (size_t k = 0; k < which.size(); ++k) parts[which[k]].cells = cells[k];
                return true;
            };
            bool found = attempt();
            const int most = (int) parts.size();
            bool gaveUp = false;
            for (int round = 0; ! found && withLength (parts) > 1 && round <= most; ++round)
            {
                size_t shortest = parts.size();
                for (size_t i = 0; i < parts.size(); ++i)
                    if (! parts[i].zero && (shortest == parts.size() || parts[i].length < parts[shortest].length)) shortest = i;
                if (shortest == parts.size()) break;
                giveUp (parts, shortest, true, smallest);
                joinEqual (parts);
                gaveUp = true;
                found = attempt();
            }
            if (gaveUp) ++facts.boxesGivenUp;
            if (! found)
            {
                // No unit of the list divides this box: equal parts as near to the smallest unit as it goes.
                const Rational least = smallestOf (*units);
                const auto lines = juce::jmax ((juce::int64) 1, (juce::int64) std::llround (width / least.value()));
                unit = Rational (box.width.num, box.width.den * lines);
                std::vector<double> lengths;
                std::vector<size_t> which;
                for (size_t i = 0; i < parts.size(); ++i)
                    if (! parts[i].zero) { lengths.push_back (parts[i].length); which.push_back (i); }
                std::vector<int> cells;
                snapBox (lengths, box.width, unit, cells);
                for (size_t k = 0; k < which.size(); ++k) parts[which[k]].cells = cells[k];
                ++facts.boxesWithoutUnit;
            }

            // Pieces the search left without length: grace notes in waiting, or gone (bach: recheck_grace_notes).
            for (size_t i = 0; i < parts.size();)
            {
                auto& part = parts[i];
                if (! part.zero && part.cells == 0)
                {
                    const bool keep = settings.smallNotes == Settings::SmallNotes::grace && ! part.isRest() && ! discardedByTies (part);
                    if (! keep) { parts.erase (parts.begin() + (long) i); continue; }
                    part.zero = true;
                }
                ++i;
            }
            if (withLength (parts) > 1) ++unitCount[unit.text()];
        }

        void box (const Box& box)
        {
            // The cuts inside the box.
            std::vector<double> cuts { box.startMs };
            for (const auto& sound : sounds)
                for (const double ms : { sound.on, sound.off })
                    if (ms > box.startMs + eps && ms < box.endMs - eps) cuts.push_back (ms);
            std::sort (cuts.begin(), cuts.end());
            cuts.erase (std::unique (cuts.begin(), cuts.end(), [] (double a, double b) { return std::abs (a - b) < eps; }), cuts.end());
            cuts.push_back (box.endMs);

            std::vector<Part> parts;
            for (size_t i = 0; i + 1 < cuts.size(); ++i)
            {
                Part part;
                part.fromMs = cuts[i];
                part.toMs = cuts[i + 1];
                part.length = (cuts[i + 1] - cuts[i]) / (box.endMs - box.startMs) * box.width.value();
                const double middle = 0.5 * (cuts[i] + cuts[i + 1]);
                for (size_t s = 0; s < sounds.size(); ++s)
                    if (sounds[s].on <= middle && middle < sounds[s].off) part.sounding.push_back (s);
                // (two rests in a row are one)
                if (! parts.empty() && parts.back().isRest() && part.isRest()) { parts.back().length += part.length; parts.back().toMs = part.toMs; }
                else parts.push_back (std::move (part));
            }
            // Notes that begin and end at the same moment: none sounds in any part.
            for (size_t s = 0; s < sounds.size(); ++s)
                if (sounds[s].off - sounds[s].on < eps && sounds[s].on >= box.startMs - eps && sounds[s].on < box.endMs - eps && ! placed[s]
                    && settings.smallNotes == Settings::SmallNotes::grace)
                {
                    auto& list = waiting[slotOf (sounds[s].voice)];
                    if (std::find (list.begin(), list.end(), s) == list.end()) list.push_back (s);
                }

            Rational unit = box.width;
            settle (box, parts, unit);

            std::fill (hasLast.begin(), hasLast.end(), false);
            Rational place;     // inside the box
            for (const auto& part : parts)
            {
                const Rational length = part.zero ? Rational() : (part.cells < 0 ? box.width : unit * part.cells);
                const double atMs = box.startMs + place.value() / box.width.value() * (box.endMs - box.startMs);
                for (size_t v = 0; v < voices.size(); ++v)
                {
                    std::vector<size_t> own;
                    for (const auto s : part.sounding) if (sounds[s].voice == voices[v]) own.push_back (s);
                    auto& pieces = measures[v][(size_t) box.measure].pieces;
                    if (part.zero)
                    {
                        for (const auto s : own)
                            if (! placed[s] && std::find (waiting[v].begin(), waiting[v].end(), s) == waiting[v].end()) waiting[v].push_back (s);
                        continue;
                    }
                    // Notes that wait and do not sound in this piece: a grace chord before it.
                    std::vector<size_t> graces;
                    for (const auto s : waiting[v])
                        if (std::find (own.begin(), own.end(), s) == own.end()) graces.push_back (s);
                    waiting[v].clear();
                    if (! graces.empty())
                    {
                        Piece grace;
                        grace.grace = true;
                        for (const auto s : graces)
                        {
                            grace.notes.push_back ({ sounds[s].chord, sounds[s].note, false });
                            placed[s] = true;
                            begins[s] = atMs;
                            beginsBar[s] = box.measure;
                            ++facts.graceNotes;
                        }
                        pieces.push_back (std::move (grace));
                        hasLast[v] = false;
                    }
                    // The same notes as the piece before it in this box (or a rest after a rest): one piece.
                    if (hasLast[v] && lastSet[v] == own && ! pieces.empty() && ! pieces.back().grace)
                    {
                        pieces.back().length = pieces.back().length + length;
                        continue;
                    }
                    Piece piece;
                    piece.length = length;
                    for (const auto s : own)
                    {
                        piece.notes.push_back ({ sounds[s].chord, sounds[s].note, false });
                        if (! placed[s]) { placed[s] = true; begins[s] = atMs; beginsBar[s] = box.measure; }
                    }
                    pieces.push_back (std::move (piece));
                    lastSet[v] = own;
                    hasLast[v] = true;
                }
                place = place + length;
            }
        }

        size_t slotOf (int voice) const
        {
            for (size_t v = 0; v < voices.size(); ++v) if (voices[v] == voice) return v;
            return 0;
        }

        void run (double& shiftSum, int& shiftCount)
        {
            measures.assign (voices.size(), frame.measures);
            placed.assign (sounds.size(), false);
            begins.assign (sounds.size(), -1.0e18);
            beginsBar.assign (sounds.size(), 0);
            waiting.assign (voices.size(), {});
            lastSet.assign (voices.size(), {});
            hasLast.assign (voices.size(), false);
            facts.notes += (int) sounds.size();

            for (const auto& b : frame.boxes) { ++facts.boxes; box (b); }

            // What never got a place.
            std::sort (merged.begin(), merged.end());
            merged.erase (std::unique (merged.begin(), merged.end()), merged.end());
            facts.mergedNotes += (int) merged.size();
            for (size_t s = 0; s < sounds.size(); ++s)
                if (! placed[s]) ++facts.deletedNotes;

            for (auto& voiceMeasures : measures)
            {
                // A measure of rests only is one rest. Ties: a note goes on when the next piece (not a grace chord) holds it too.
                std::vector<Piece*> row;
                for (auto& measure : voiceMeasures)
                {
                    bool silent = true;
                    for (const auto& piece : measure.pieces) silent = silent && piece.isRest();
                    if (silent)
                    {
                        Piece rest;
                        rest.length = Rational (measure.metre.upper(), measure.metre.lower);
                        measure.pieces = { rest };
                    }
                    for (auto& piece : measure.pieces)
                        if (! piece.grace) row.push_back (&piece);
                }
                for (size_t i = 0; i + 1 < row.size(); ++i)
                    for (auto& sounding : row[i]->notes)
                        for (const auto& next : row[i + 1]->notes)
                            if (next.chord == sounding.chord && next.note == sounding.note) sounding.tiedOn = true;
            }

            // How far the beginnings moved.
            for (size_t s = 0; s < sounds.size(); ++s)
            {
                if (begins[s] < -1.0e17) continue;
                const double original = roll.voices[(size_t) sounds[s].voice].chords[(size_t) sounds[s].chord].onset;
                const double shift = std::abs (begins[s] - original);
                shiftSum += shift;
                ++shiftCount;
                if (shift > 1.0) ++facts.moved;
                if (shift > facts.maxShiftMs) { facts.maxShiftMs = shift; facts.maxShiftBar = beginsBar[s] + 1; }
            }
        }
    };
}

juce::Result quantize (const Roll& roll, const Settings& settings, Result& result)
{
    result = {};
    if (roll.numNotes() == 0) return juce::Result::fail ("The roll has no note to quantize.");
    const auto layout = bars::layout (roll);
    if (layout.isEmpty())
        return juce::Result::fail ("The roll has no bars yet. Draw them first: a marker with the role \"time signature\" where the music begins, and a \"bar line\" marker at every bar.");
    if ((settings.dynamic ? settings.steps.empty() : settings.units.empty()))
        return juce::Result::fail ("No smallest unit is given.");

    // The bars as far as the last note ends (the layout goes on with whole bars; a last bar that begins at or
    // after the end of the music is left out).
    const double musicEnd = roll.length();
    std::vector<const bars::Bar*> used;
    for (const auto& bar : layout.bars)
    {
        if (! used.empty() && bar.start >= musicEnd - 0.5) break;
        used.push_back (&bar);
    }

    Frame frame;
    auto& facts = result.facts;
    {
        // The tempi, as bach writes them: rounded against the drift the rounding before left behind.
        using T = Settings::Tempi;
        using C = Settings::Compensation;
        const double origin = used.front()->start;
        double written = 0.0;               // ms of the score so far, by its rounded tempi
        bars::Figure figureNow { 0, 1 };
        double valueNow = -1.0e9, approxNow = 60.0;
        bool any = false;
        const double scale = std::pow (10.0, juce::jlimit (0, 6, settings.tempoDigits));

        for (size_t m = 0; m < used.size(); ++m)
        {
            const auto& bar = *used[m];
            Measure measure;
            measure.metre = bar.metre;
            measure.figure = bar.figure;
            measure.tempo = std::round (bar.tempo * scale) / scale;
            measure.startMs = bar.start;
            measure.endMs = bar.end;

            Rational place;
            std::vector<Box> own;
            for (size_t b = 0; b < bar.beats.size(); ++b)
            {
                Box box;
                box.measure = (int) m;
                box.startMs = bar.beats[b].ms;
                box.endMs = b + 1 < bar.beats.size() ? bar.beats[b + 1].ms : bar.end;
                box.width = Rational (bar.beats[b].length.num, bar.beats[b].length.den);
                box.place = place;
                place = place + box.width;
                if (box.endMs - box.startMs > 1.0e-6 && box.width.num > 0) own.push_back (box);
            }
            for (const auto& box : own) { measure.boxes.push_back (box.width); measure.boxMs.push_back (box.startMs); }

            const auto consider = [&] (double value, const Rational& at, double atMs, bool compensate)
            {
                const double approx = approxTempo (value, settings.tempoDigits, atMs - (origin + written));
                const bool figureChanged = ! any || ! (figureNow == bar.figure);
                if (figureChanged || std::abs (value - valueNow) > 1.0e-9 || (compensate && std::abs (approx - approxNow) > 1.0e-12))
                {
                    measure.tempi.push_back ({ at, bar.figure, approx });
                    figureNow = bar.figure;
                    valueNow = value;
                    approxNow = approx;
                    any = true;
                }
            };
            const auto lasts = [&] (const Rational& width) { return any && approxNow > 0.0 ? width.value() / figureNow.whole() / approxNow * 60000.0 : 0.0; };

            if (settings.tempi == T::fromBarLines && bar.figure.whole() > 0.0)
            {
                consider (bar.tempo, Rational(), bar.start, settings.compensation != C::atTempoChange);
                written += lasts (Rational (bar.metre.upper(), bar.metre.lower));
            }
            else if (settings.tempi == T::fromDivisions && bar.figure.whole() > 0.0)
            {
                for (size_t b = 0; b < own.size(); ++b)
                {
                    const auto& box = own[b];
                    const double value = box.width.value() / bar.figure.whole() / (box.endMs - box.startMs) * 60000.0;
                    consider (value, box.place, box.startMs, settings.compensation == C::eachDivision || (settings.compensation == C::eachMeasure && b == 0));
                    written += lasts (box.width);
                }
            }
            else if (settings.tempi == T::fromTempoMarkers)
            {
                // The tempo markers that stand in this bar, where they stand (bach: within 10 ms of the bar's start
                // is at its start; else at its place, in fortieths of a whole note).
                for (const auto& marker : roll.markers)
                {
                    if (marker.role != "tempo") continue;
                    if (marker.position < bar.start - 10.0 || marker.position >= bar.end - 10.0) continue;
                    bars::Figure figure;
                    double perMinute = 0.0;
                    if (! bars::tempoOf (marker, figure, perMinute, bar.metre.beat()) || figure.whole() <= 0.0 || perMinute <= 0.0) continue;
                    TempoMark mark;
                    mark.figure = figure;
                    mark.value = std::round (perMinute * scale) / scale;
                    if (marker.position > bar.start + 10.0 && bar.end > bar.start)
                    {
                        const double part = juce::jlimit (0.0, 1.0, (marker.position - bar.start) / (bar.end - bar.start)) * bar.metre.whole();
                        mark.place = Rational ((juce::int64) std::llround (part * 40.0), 40);
                        if (! (mark.place < Rational (bar.metre.upper(), bar.metre.lower))) continue;
                    }
                    measure.tempi.push_back (mark);
                }
            }
            facts.tempi += (int) measure.tempi.size();
            frame.measures.push_back (measure);
            for (const auto& box : own) frame.boxes.push_back (box);
        }
        if (settings.tempi == T::fromBarLines || settings.tempi == T::fromDivisions)
            facts.driftMs = (origin + written) - used.back()->end;
    }
    if (frame.boxes.empty()) return juce::Result::fail ("The bars of the roll have no length.");

    facts.voices = (int) roll.voices.size();
    facts.measures = (int) frame.measures.size();
    facts.leadMs = juce::jmax (0.0, -frame.measures.front().startMs);
    std::map<juce::String, int> unitCount;
    double shiftSum = 0.0;
    int shiftCount = 0;

    const auto soundsOf = [&] (int v, std::vector<Sound>& sounds)
    {
        const auto& voice = roll.voices[(size_t) v];
        for (size_t c = 0; c < voice.chords.size(); ++c)
            for (size_t n = 0; n < voice.chords[c].notes.size(); ++n)
            {
                Sound sound;
                sound.voice = v;
                sound.chord = (int) c;
                sound.note = (int) n;
                sound.on = voice.chords[c].onset;
                sound.off = sound.on + juce::jmax (0.0, voice.chords[c].notes[n].duration);
                sounds.push_back (sound);
            }
    };

    result.voices.resize (roll.voices.size());
    if (settings.sync && roll.voices.size() > 1)
    {
        // All voices as one, so that what sounds together is cut together.
        Run run (roll, settings, frame, facts, unitCount);
        for (int v = 0; v < (int) roll.voices.size(); ++v) { soundsOf (v, run.sounds); run.voices.push_back (v); }
        run.run (shiftSum, shiftCount);
        for (size_t v = 0; v < run.measures.size(); ++v) result.voices[v] = std::move (run.measures[v]);
    }
    else
        for (int v = 0; v < (int) roll.voices.size(); ++v)
        {
            Run run (roll, settings, frame, facts, unitCount);
            soundsOf (v, run.sounds);
            run.voices.push_back (v);
            run.run (shiftSum, shiftCount);
            result.voices[(size_t) v] = std::move (run.measures[0]);
        }

    facts.meanShiftMs = shiftCount > 0 ? shiftSum / shiftCount : 0.0;
    // The units in the order of the settings' lists, then any other.
    std::vector<Rational> order;
    if (settings.dynamic) { for (const auto& step : settings.steps) for (const auto& u : step.units) order.push_back (u); }
    else order = settings.units;
    for (const auto& u : order)
        if (const auto it = unitCount.find (u.text()); it != unitCount.end())
        {
            facts.unitsUsed.add (it->first + " in " + juce::String (it->second) + (it->second == 1 ? " beat" : " beats"));
            unitCount.erase (it);
        }
    for (const auto& [name, count] : unitCount) facts.unitsUsed.add (name + " in " + juce::String (count) + (count == 1 ? " beat" : " beats"));
    return juce::Result::ok();
}

// --- As a bach.score ------------------------------------------------------------------

namespace
{
    Llll rationalAtom (const Rational& r, bool negative = false)
    {
        Llll a;
        a.kind = r.den == 1 ? Llll::Kind::integer : Llll::Kind::rational;
        a.num = negative ? -r.num : r.num;
        a.den = r.den;
        a.value = (double) a.num / (double) a.den;
        return a;
    }

    Llll list (std::initializer_list<Llll> items)
    {
        auto l = Llll::makeList();
        l.items = items;
        return l;
    }
}

Llll asScore (const Roll& roll, const Result& result)
{
    // The roll as bach would save it gives the header entries and every note with its slots and breakpoints.
    Llll rollList;
    readLlllText (writeBachRollText (roll), rollList);

    auto score = Llll::makeList();
    score.items.push_back (Llll::makeSymbol ("score"));
    std::vector<const Llll*> voiceLists;
    for (int i = 1; i < rollList.size(); ++i)
    {
        const auto& item = rollList[i];
        if (! item.isList()) continue;
        const auto head = item.head();
        if (head.isEmpty()) { voiceLists.push_back (&item); continue; }
        if (head == "markers" || head == "loop" || head == "groups") continue;      // (written anew below, or a roll's own)
        score.items.push_back (item);
    }

    // The markers that are no bar markers, at their time in the score (which begins with its first measure).
    const double lead = result.facts.leadMs;
    auto markers = Llll::makeList();
    markers.items.push_back (Llll::makeSymbol ("markers"));
    for (const auto& marker : roll.markers)
    {
        if (marker.role == "barline" || marker.role == "timesig" || marker.role == "tempo" || marker.role == "division" || marker.role == "subdivision") continue;
        auto one = Llll::makeList();
        one.items.push_back (Llll::makeReal (marker.position + lead));
        one.items.push_back (marker.names.size() == 1 ? marker.names[0] : marker.names);
        one.items.push_back (Llll::makeSymbol (marker.role.isEmpty() ? "none" : marker.role));
        if (marker.hasContent) one.items.push_back (marker.content);
        markers.items.push_back (std::move (one));
    }
    score.items.push_back (std::move (markers));

    for (size_t v = 0; v < result.voices.size(); ++v)
    {
        const Llll* source = v < voiceLists.size() ? voiceLists[v] : nullptr;
        // The notes of the roll list of this voice: chord by chord, the lists after the onset.
        const auto noteOf = [&] (int chord, int note) -> const Llll*
        {
            if (source == nullptr || chord < 0 || chord >= source->size() || ! (*source)[chord].isList()) return nullptr;
            const auto& c = (*source)[chord];
            int at = 0;
            for (int i = 1; i < c.size(); ++i)
                if (c[i].isList() && c[i].size() >= 3 && c[i][0].isNumber())
                    if (at++ == note) return &c[i];
            return nullptr;
        };

        auto voiceList = Llll::makeList();
        for (const auto& measure : result.voices[v])
        {
            // [ [ 3 4 ] [ [ 1/4 68.76 ] ] ]: the tempo where it is another than in the measure before.
            Llll signature;
            if (measure.metre.groups.size() > 1)
            {
                auto groups = Llll::makeList();
                for (const int g : measure.metre.groups) groups.items.push_back (Llll::makeInteger (g));
                signature = list ({ groups, Llll::makeInteger (measure.metre.lower) });
            }
            else
                signature = list ({ Llll::makeInteger (measure.metre.upper()), Llll::makeInteger (measure.metre.lower) });
            auto tempi = Llll::makeList();
            for (const auto& mark : measure.tempi)
            {
                const bool whole = std::abs (mark.value - std::round (mark.value)) < 1.0e-9;
                auto one = list ({ rationalAtom (Rational (mark.figure.num, mark.figure.den)),
                                   whole ? Llll::makeInteger ((juce::int64) std::llround (mark.value)) : Llll::makeReal (mark.value) });
                if (! mark.place.isZero()) one.items.push_back (rationalAtom (mark.place));
                tempi.items.push_back (std::move (one));
            }
            auto measureList = Llll::makeList();
            measureList.items.push_back (list ({ signature, tempi }));

            const auto chordOf = [&] (const Piece& piece, const Rational& length)
            {
                auto chord = Llll::makeList();
                chord.items.push_back (rationalAtom (length, piece.isRest()));
                for (const auto& sounding : piece.notes)
                {
                    // roll: [ cents duration velocity extras ... flag ]; score: [ cents velocity tie extras ... flag ]
                    auto note = Llll::makeList();
                    if (const auto* from = noteOf (sounding.chord, sounding.note))
                    {
                        note.items.push_back ((*from)[0]);
                        note.items.push_back ((*from)[2]);
                        note.items.push_back (Llll::makeInteger (sounding.tiedOn ? 1 : 0));
                        for (int i = 3; i < from->size(); ++i) note.items.push_back ((*from)[i]);
                    }
                    else
                    {
                        note.items.push_back (Llll::makeReal (6000.0));
                        note.items.push_back (Llll::makeInteger (100));
                        note.items.push_back (Llll::makeInteger (sounding.tiedOn ? 1 : 0));
                        note.items.push_back (Llll::makeInteger (0));
                    }
                    chord.items.push_back (std::move (note));
                }
                chord.items.push_back (Llll::makeInteger (0));
                return chord;
            };

            for (const auto& piece : measure.pieces)
            {
                if (piece.grace)
                {
                    auto grace = Llll::makeList();
                    grace.items.push_back (Llll::makeSymbol ("g"));
                    grace.items.push_back (chordOf (piece, Rational (1, 8)));
                    measureList.items.push_back (std::move (grace));
                }
                else
                    measureList.items.push_back (chordOf (piece, piece.length));
            }
            measureList.items.push_back (Llll::makeInteger (0));
            voiceList.items.push_back (std::move (measureList));
        }
        voiceList.items.push_back (Llll::makeInteger (0));
        score.items.push_back (std::move (voiceList));
    }
    return score;
}

juce::Result asRoll (const Roll& source, const Result& result, Roll& quantized, juce::StringArray& remarks)
{
    const auto scoreList = asScore (source, result);
    juce::StringArray own;
    if (const auto r = score::read (scoreList, quantized, own); r.failed()) return r;
    // What plays each voice travels with the voice.
    for (size_t v = 0; v < quantized.voices.size() && v < source.voices.size(); ++v)
    {
        quantized.voices[v].engine = source.voices[v].engine;
        quantized.voices[v].instrument = source.voices[v].instrument;
        quantized.voices[v].omGrid = source.voices[v].omGrid;
        quantized.voices[v].flags = source.voices[v].flags;
    }
    remarks.add (result.facts.remark());
    return juce::Result::ok();
}

// --- Side by side ---------------------------------------------------------------------

std::vector<Attack> attacksOf (const std::vector<Measure>& voice)
{
    std::vector<Attack> attacks;
    std::vector<std::pair<int, int>> held;      // the notes the piece before tied on
    for (size_t m = 0; m < voice.size(); ++m)
    {
        Rational place;
        for (const auto& piece : voice[m].pieces)
        {
            bool begins = false;
            for (const auto& sounding : piece.notes)
                if (std::find (held.begin(), held.end(), std::make_pair (sounding.chord, sounding.note)) == held.end()) begins = true;
            if (begins) attacks.push_back ({ (int) m, place });
            if (piece.grace) continue;
            held.clear();
            for (const auto& sounding : piece.notes)
                if (sounding.tiedOn) held.push_back ({ sounding.chord, sounding.note });
            place = place + piece.length;
        }
    }
    return attacks;
}

namespace
{
    void walkScore (const Llll& item, int measure, Rational& place, std::vector<double>& held, std::vector<Attack>& attacks, bool grace)
    {
        if (! item.isList() || item.size() == 0) return;
        const auto& first = item[0];
        if (first.isSymbol())
        {
            if (first.text != "g") return;
            for (int i = 1; i < item.size(); ++i) walkScore (item[i], measure, place, held, attacks, true);
            return;
        }
        if (first.isList())
        {
            for (const auto& inner : item.items) walkScore (inner, measure, place, held, attacks, grace);
            return;
        }
        if (! first.isNumber()) return;
        const Rational length = first.kind == Llll::Kind::rational || first.kind == Llll::Kind::integer ? Rational (first.num < 0 ? -first.num : first.num, first.den) : Rational ((juce::int64) std::llround (std::abs (first.value) * 960.0), 960);
        std::vector<double> tied;
        bool begins = false;
        if (first.value > 0.0)
            for (int i = 1; i < item.size(); ++i)
            {
                const auto& note = item[i];
                if (! note.isList() || note.size() < 2 || ! note[0].isNumber()) continue;
                const double cents = note[0].value;
                if (std::find_if (held.begin(), held.end(), [cents] (double c) { return std::abs (c - cents) < 0.5; }) == held.end()) begins = true;
                if (note.size() > 2 && note[2].isNumber() && std::abs (note[2].value) > 0.0) tied.push_back (cents);
            }
        if (begins) attacks.push_back ({ measure, place });
        if (grace) return;
        held = tied;
        place = place + length;
    }
}

std::vector<Attack> attacksOfScore (const Llll& score, int voice)
{
    std::vector<Attack> attacks;
    int at = 0;
    for (int i = 1; i < score.size(); ++i)
    {
        const auto& item = score[i];
        if (! item.isList() || item.head().isNotEmpty()) continue;
        if (at++ != voice) continue;
        std::vector<double> held;
        int measure = 0;
        for (const auto& m : item.items)
        {
            if (! m.isList()) continue;
            Rational place;
            for (int k = 1; k < m.size(); ++k) walkScore (m[k], measure, place, held, attacks, false);
            ++measure;
        }
        break;
    }
    return attacks;
}

} // namespace maket::quantize
