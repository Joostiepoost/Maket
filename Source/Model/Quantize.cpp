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
    juce::String text;
    text << "Quantized: " << voices << (voices == 1 ? " voice" : " voices") << " in " << measures << (measures == 1 ? " measure" : " measures") << ", " << notes << (notes == 1 ? " note" : " notes") << ". ";
    if (notes > 0)
        text << moved << (moved == 1 ? " beginning was" : " beginnings were") << " moved, by " << juce::String (meanShiftMs, 1) << " ms on average and at most "
             << juce::String (maxShiftMs, 1) << " ms (bar " << maxShiftBar << "). ";
    if (! unitsUsed.isEmpty()) text << "Smallest units: " << unitsUsed.joinIntoString (", ") << ". ";
    if (graceNotes > 0) text << graceNotes << (graceNotes == 1 ? " note was" : " notes were") << " too short for the grid and became " << (graceNotes == 1 ? "a grace note. " : "grace notes. ");
    if (boxesWithoutUnit > 0) text << "In " << boxesWithoutUnit << (boxesWithoutUnit == 1 ? " beat" : " beats") << " no unit of the list fits; " << (boxesWithoutUnit == 1 ? "it was" : "they were") << " cut in equal parts. ";
    if (leadMs > 0.5) text << "The first measure begins " << juce::String (juce::roundToInt (leadMs)) << " ms before the start of the roll. ";
    return text.trim();
}

// --- The quantizer ----------------------------------------------------------------------

namespace
{
    struct Box
    {
        int measure = 0;
        double startMs = 0.0, endMs = 0.0;
        Rational width;
    };

    struct Sound { int chord = 0, note = 0; double on = 0.0, off = 0.0; };

    /** One box of one voice: the lengths of its pieces (parts of a whole note, together the box's width) laid on a
        grid. Returns the cells of each piece and the unit; false when no unit of the list divides the box. */
    bool fitBox (const std::vector<double>& lengths, const Rational& width, const std::vector<Rational>& units, Settings::Algorithm algorithm,
                 std::vector<int>& cells, Rational& unitUsed)
    {
        const int n = (int) lengths.size();
        double bestKey = std::numeric_limits<double>::max();
        bool found = false;

        for (const auto& unit : units)
        {
            const auto lines = width.timesOf (unit);
            if (lines < 1 || lines > 4096) continue;
            const int N = (int) lines;
            const double u = unit.value();
            std::vector<int> these ((size_t) n, 0);
            double key = 0.0;

            if (algorithm == Settings::Algorithm::greedy)
            {
                // Each cut on the nearest line. The unit is judged by the first piece that gets a length (bach's
                // greedy search takes the best approximation of the first duration and stays with its unit).
                double place = 0.0, carried = 0.0;
                int before = 0;
                bool judged = false;
                for (int k = 0; k < n - 1; ++k)
                {
                    place += lengths[(size_t) k];
                    const int line = juce::jlimit (before, N, (int) std::floor (place / u + 0.5));
                    these[(size_t) k] = line - before;
                    if (! judged)
                    {
                        if (line > before) { key = std::abs (lengths[(size_t) k] + carried - (line - before) * u); judged = true; }
                        else carried += lengths[(size_t) k];
                    }
                    before = line;
                }
                these[(size_t) n - 1] = N - before;
            }
            else
            {
                // The grid on which the lengths differ least from the played ones: the least sum of squares over
                // all ways to lay the cuts on the lines, in order.
                const double none = std::numeric_limits<double>::max();
                std::vector<std::vector<double>> cost ((size_t) n + 1, std::vector<double> ((size_t) N + 1, none));
                std::vector<std::vector<int>> from ((size_t) n + 1, std::vector<int> ((size_t) N + 1, 0));
                cost[0][0] = 0.0;
                for (int k = 1; k <= n; ++k)
                    for (int line = 0; line <= N; ++line)
                    {
                        if (k == n && line != N) continue;
                        for (int prev = 0; prev <= line; ++prev)
                        {
                            if (cost[(size_t) k - 1][(size_t) prev] >= none) continue;
                            const double d = (line - prev) * u - lengths[(size_t) k - 1];
                            const double c = cost[(size_t) k - 1][(size_t) prev] + d * d;
                            if (c < cost[(size_t) k][(size_t) line]) { cost[(size_t) k][(size_t) line] = c; from[(size_t) k][(size_t) line] = prev; }
                        }
                    }
                key = cost[(size_t) n][(size_t) N];
                int line = N;
                for (int k = n; k >= 1; --k)
                {
                    const int prev = from[(size_t) k][(size_t) line];
                    these[(size_t) k - 1] = line - prev;
                    line = prev;
                }
            }

            // (the first unit of the list wins a draw)
            if (! found || key < bestKey - 1.0e-9) { bestKey = key; cells = these; unitUsed = unit; found = true; }
        }
        return found;
    }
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

    std::vector<Box> boxes;
    std::vector<Measure> frame;
    for (size_t m = 0; m < used.size(); ++m)
    {
        const auto& bar = *used[m];
        Measure measure;
        measure.metre = bar.metre;
        measure.figure = bar.figure;
        const double scale = std::pow (10.0, juce::jlimit (0, 6, settings.tempoDigits));
        measure.tempo = std::round (bar.tempo * scale) / scale;
        measure.startMs = bar.start;
        measure.endMs = bar.end;
        frame.push_back (measure);
        for (size_t b = 0; b < bar.beats.size(); ++b)
        {
            Box box;
            box.measure = (int) m;
            box.startMs = bar.beats[b].ms;
            box.endMs = b + 1 < bar.beats.size() ? bar.beats[b + 1].ms : bar.end;
            box.width = Rational (bar.beats[b].length.num, bar.beats[b].length.den);
            if (box.endMs - box.startMs > 1.0e-6 && box.width.num > 0) boxes.push_back (box);
        }
    }
    if (boxes.empty()) return juce::Result::fail ("The bars of the roll have no length.");

    auto& facts = result.facts;
    facts.voices = (int) roll.voices.size();
    facts.measures = (int) frame.size();
    facts.leadMs = juce::jmax (0.0, -frame.front().startMs);
    const Rational smallest = settings.smallestUnit();
    std::map<juce::String, int> unitCount;
    double shiftSum = 0.0;
    int shiftCount = 0;

    for (const auto& voice : roll.voices)
    {
        // The notes, with every moment near a box edge laid on that edge.
        std::vector<Sound> sounds;
        const auto onEdge = [&] (double ms)
        {
            for (const auto& box : boxes)
            {
                const double near = settings.edgePercent / 100.0 * smallest.value() / box.width.value() * (box.endMs - box.startMs);
                if (std::abs (ms - box.startMs) < near) return box.startMs;
                if (std::abs (ms - box.endMs) < near) return box.endMs;
            }
            return ms;
        };
        for (size_t c = 0; c < voice.chords.size(); ++c)
            for (size_t n = 0; n < voice.chords[c].notes.size(); ++n)
            {
                Sound sound;
                sound.chord = (int) c;
                sound.note = (int) n;
                sound.on = onEdge (voice.chords[c].onset);
                sound.off = juce::jmax (sound.on, onEdge (voice.chords[c].onset + voice.chords[c].notes[n].duration));
                sounds.push_back (sound);
                ++facts.notes;
            }

        auto measures = frame;
        // For each note: where its first piece with a length begins (ms in the roll), or that it has none.
        std::vector<double> begins (sounds.size(), -1.0e18);
        std::vector<bool> placed (sounds.size(), false);
        std::vector<int> beginsBar (sounds.size(), 0);
        // Notes that got no length, waiting to become a grace chord before the next piece.
        std::vector<size_t> waiting;

        for (const auto& box : boxes)
        {
            ++facts.boxes;
            // The cuts inside the box.
            std::vector<double> cuts { box.startMs };
            for (const auto& sound : sounds)
                for (const double ms : { sound.on, sound.off })
                    if (ms > box.startMs + 1.0e-6 && ms < box.endMs - 1.0e-6) cuts.push_back (ms);
            std::sort (cuts.begin(), cuts.end());
            cuts.erase (std::unique (cuts.begin(), cuts.end(), [] (double a, double b) { return std::abs (a - b) < 1.0e-6; }), cuts.end());
            cuts.push_back (box.endMs);

            struct Part { double length = 0.0; std::vector<size_t> sounding; double fromMs = 0.0; };
            std::vector<Part> parts;
            for (size_t i = 0; i + 1 < cuts.size(); ++i)
            {
                Part part;
                part.fromMs = cuts[i];
                part.length = (cuts[i + 1] - cuts[i]) / (box.endMs - box.startMs) * box.width.value();
                const double middle = 0.5 * (cuts[i] + cuts[i + 1]);
                for (size_t s = 0; s < sounds.size(); ++s)
                    if (sounds[s].on <= middle && middle < sounds[s].off) part.sounding.push_back (s);
                // (two rests in a row are one)
                if (! parts.empty() && parts.back().sounding.empty() && part.sounding.empty()) parts.back().length += part.length;
                else parts.push_back (std::move (part));
            }
            // Notes that begin and end at the same moment in this box (after the edges): none sounds in any part.
            for (size_t s = 0; s < sounds.size(); ++s)
                if (sounds[s].off - sounds[s].on < 1.0e-6 && sounds[s].on >= box.startMs - 1.0e-6 && sounds[s].on < box.endMs - 1.0e-6 && ! placed[s])
                    if (std::find (waiting.begin(), waiting.end(), s) == waiting.end()) waiting.push_back (s);

            // On the grid.
            std::vector<int> cells (parts.size(), 1);
            Rational unit = box.width;
            if (parts.size() > 1)
            {
                std::vector<double> lengths;
                for (const auto& part : parts) lengths.push_back (part.length);
                const auto& units = settings.unitsFor ((double) parts.size() / box.width.value());
                if (! fitBox (lengths, box.width, units, settings.algorithm, cells, unit))
                {
                    // No unit of the list divides this box: equal parts as near to the smallest unit as it goes.
                    Rational least = units.front();
                    for (const auto& u : units) if (u < least) least = u;
                    const auto lines = juce::jmax ((juce::int64) 1, (juce::int64) std::llround (box.width.value() / least.value()));
                    const std::vector<Rational> own { Rational (box.width.num, box.width.den * lines) };
                    fitBox (lengths, box.width, own, settings.algorithm, cells, unit);
                    ++facts.boxesWithoutUnit;
                }
                ++unitCount[unit.text()];
            }

            auto& pieces = measures[(size_t) box.measure].pieces;
            Rational place;     // inside the box
            for (size_t i = 0; i < parts.size(); ++i)
            {
                const Rational length = parts.size() > 1 ? unit * cells[i] : box.width;
                const double atMs = box.startMs + place.value() / box.width.value() * (box.endMs - box.startMs);
                if (length.isZero())
                {
                    // No length: a note that sounds only here waits to be a grace note; the rest simply goes.
                    for (const auto s : parts[i].sounding)
                        if (! placed[s] && std::find (waiting.begin(), waiting.end(), s) == waiting.end()) waiting.push_back (s);
                    continue;
                }
                // Notes that wait and do not sound in this piece: a grace chord before it.
                std::vector<size_t> graces;
                for (const auto s : waiting)
                    if (std::find (parts[i].sounding.begin(), parts[i].sounding.end(), s) == parts[i].sounding.end()) graces.push_back (s);
                waiting.clear();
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
                }

                Piece piece;
                piece.length = length;
                for (const auto s : parts[i].sounding)
                {
                    piece.notes.push_back ({ sounds[s].chord, sounds[s].note, false });
                    if (! placed[s]) { placed[s] = true; begins[s] = atMs; beginsBar[s] = box.measure; }
                }
                // (rests side by side in a box are one)
                if (piece.isRest() && ! pieces.empty() && pieces.back().isRest() && ! pieces.back().grace && place.num != 0) pieces.back().length = pieces.back().length + length;
                else pieces.push_back (std::move (piece));
                place = place + length;
            }
        }

        // Notes still waiting at the end: a grace chord at the very end would lead to nothing; they are counted.
        for (const auto s : waiting)
            if (! placed[s]) { ++facts.graceNotes; placed[s] = true; begins[s] = sounds[s].on; }

        // A measure of rests only is one rest. Ties: a note goes on when the next piece (not a grace chord) holds it too.
        std::vector<Piece*> row;
        for (auto& measure : measures)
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

        // How far the beginnings moved.
        for (size_t s = 0; s < sounds.size(); ++s)
        {
            if (begins[s] < -1.0e17) continue;
            const double original = voice.chords[(size_t) sounds[s].chord].onset;
            const double shift = std::abs (begins[s] - original);
            shiftSum += shift;
            ++shiftCount;
            if (shift > 1.0) ++facts.moved;
            if (shift > facts.maxShiftMs) { facts.maxShiftMs = shift; facts.maxShiftBar = beginsBar[s] + 1; }
        }
        result.voices.push_back (std::move (measures));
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
        double tempoBefore = -1.0;
        bars::Figure figureBefore;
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
            if (std::abs (measure.tempo - tempoBefore) > 1.0e-9 || ! (measure.figure == figureBefore))
            {
                const bool whole = std::abs (measure.tempo - std::round (measure.tempo)) < 1.0e-9;
                tempi.items.push_back (list ({ rationalAtom (Rational (measure.figure.num, measure.figure.den)),
                                               whole ? Llll::makeInteger ((juce::int64) std::llround (measure.tempo)) : Llll::makeReal (measure.tempo) }));
                tempoBefore = measure.tempo;
                figureBefore = measure.figure;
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
