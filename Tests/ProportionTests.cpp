// ProportionTests.cpp — stage 13a: typed proportions, the divisions and series of the proportion strip, its frame
// and its marks, and a small project with a form laid out by proportions.

#include <JuceHeader.h>

#include "TestReport.h"
#include "../Source/Engine/Playing.h"
#include "../Source/Model/Project.h"
#include "../Source/Model/Proportion.h"
#include "../Source/Model/Surface.h"

using namespace testreport;
using maket::Surface;
namespace prop = maket::proportion;

namespace
{
    bool near (double a, double b, double within = 1.0e-9)      { return std::abs (a - b) < within; }

    double valueOf (const juce::String& typed)
    {
        const auto r = prop::parse (typed);
        return r.ok ? r.value : -999.0;
    }

    bool refused (const juce::String& typed)    { return ! prop::parse (typed).ok && prop::parse (typed).error.isNotEmpty(); }

    juce::String positions (const std::vector<prop::SeriesPoint>& points)
    {
        auto sorted = points;
        std::sort (sorted.begin(), sorted.end(), [] (const prop::SeriesPoint& a, const prop::SeriesPoint& b) { return a.position < b.position; });
        juce::StringArray out;
        for (const auto& p : sorted) out.add (juce::String (p.position, 4));
        return out.joinIntoString (" ");
    }

    /** Two tracks, three blocks: 0 to 4000, 4000 to 7000 and 9000 to 11000 ms. */
    Surface threeBlocks()
    {
        Surface surface;
        const auto upper = surface.addTrack().id, lower = surface.addTrack().id;
        surface.addPlacement ("a", upper, 0.0, 4000.0);
        surface.addPlacement ("b", lower, 4000.0, 3000.0);
        surface.addPlacement ("c", upper, 9000.0, 2000.0);
        return surface;
    }

    const maket::ProportionMark* markCalled (const Surface& surface, const juce::String& name)
    {
        for (const auto* m : surface.marksShown()) if (m->name == name) return m;
        return nullptr;
    }
}

void testProportions (const juce::File& work, const juce::File& temp)
{
    line ("## 61. The proportion strip (stage 13a)");
    line();
    line ("Under the time ruler of the build surface lies a strip that cuts a frame into fractions: the whole surface, a span, or a block. "
          "These rows are about what can be typed as a proportion, which lines the strip shows at a zoom, the series, the frame, and the named marks. "
          "The arithmetic is taken over from Projet, where the strip was first built.");
    line();
    line ("| Check | Passed |");
    line ("|---|---|");

    const double phi = 1.6180339887498949;

    // --- What can be typed ---
    {
        bool ok = near (valueOf ("3/11"), 3.0 / 11.0) && near (valueOf ("2.5/11"), 2.5 / 11.0) && near (valueOf ("0,2727"), 0.2727) && near (valueOf ("27.3%"), 0.273);
        ok = ok && near (valueOf ("2/3 of 3/4"), 0.5) && near (valueOf ("phi"), phi) && near (valueOf (juce::String::fromUTF8 ("1/\xcf\x86")), 1.0 / phi)
                && near (valueOf ("golden"), 1.0 / phi) && near (valueOf ("1-1/phi"), 1.0 - 1.0 / phi) && near (valueOf ("golden of 1/2"), 0.5 / phi);
        ok = ok && near (valueOf ("3:8"), 3.0 / 11.0) && near (valueOf ("sqrt(2)/2"), std::sqrt (2.0) / 2.0) && near (valueOf ("pi/4"), juce::MathConstants<double>::pi / 4.0)
                && near (valueOf ("phi^5"), std::pow (phi, 5.0)) && near (valueOf ("(1/2 + 1/3) * 2/5"), (0.5 + 1.0 / 3.0) * 0.4);
        ok = ok && refused ("") && refused ("3/0") && refused ("3:8:5") && refused ("a1") && refused ("(1/2") && refused ("3/11 x");
        // A mark's name stands for where that mark is.
        const auto marks = [] (const juce::String& name) -> std::optional<double>
        {
            if (name == "a1") return 0.25;
            if (name == "a2") return 0.75;
            if (name == "phi1") return 0.125;       // a name may begin as a word of the proportions does
            return std::nullopt;
        };
        ok = ok && near (prop::parse ("a2 - a1", marks).value, 0.5) && near (prop::parse ("a1 + 1/12", marks).value, 0.25 + 1.0 / 12.0) && ! prop::parse ("a3", marks).ok
                && near (prop::parse ("phi1 + 1/8", marks).value, 0.25) && near (prop::parse ("phi - 1", marks).value, phi - 1.0);
        checkRow (ok, "What can be typed as a proportion: a fraction (3/11, 2.5/11), a decimal with a point or a comma, a percentage, \"2/3 of 3/4\", phi and "
                      "golden (0.618), a ratio 3:8 (the first part of eleven), roots, pi, powers and brackets, and the name of a mark (a2 - a1). "
                      "Six things that are no proportion are refused, each with its reason");
    }

    // --- A number named ---
    {
        const auto r = prop::closest (3.0 / 11.0);
        bool ok = near (r.n, 3.0) && near (r.d, 11.0) && r.error < 1.0e-9;
        ok = ok && prop::name (3.0 / 11.0) == "3/11" && prop::name (0.5) == "1/2" && prop::name (0.2731) == "0.2731";
        ok = ok && prop::describe (3.0 / 11.0) == "3/11" && prop::describe (0.2731) == juce::String::fromUTF8 ("0.2731 \xe2\x89\x88 3/11");
        ok = ok && prop::expressionFor (5.0 / 18.0) == "5/18" && prop::expressionFor (1.0 / phi) == "0.618034";
        // With a denominator of his own: 2/7.5.
        juce::Array<double> own; own.add (23.0);
        ok = ok && prop::name (5.0 / 23.0, own) == "5/23" && prop::name (5.0 / 23.0) != "5/23";
        checkRow (ok, "A place is named by its fraction when it is one (3/11, 5/18; denominators up to 20, and his own, as 5/23), and otherwise by a decimal "
                      "with the nearest fraction beside it (0.2731 " + juce::String::fromUTF8 ("\xe2\x89\x88") + " 3/11)");
    }

    // --- Divisions ---
    {
        juce::Array<double> dens; dens.add (2.0); dens.add (3.0); dens.add (4.0);
        const auto d = prop::divisions (dens);
        bool ok = d.size() == 5 && near (d[0].position, 0.25) && near (d[1].position, 1.0 / 3.0) && near (d[2].position, 0.5) && near (d[3].position, 2.0 / 3.0) && near (d[4].position, 0.75);
        ok = ok && d[2].label() == "1/2" && d[0].label() == "1/4" && d[3].label() == "2/3" && d[2].rank < d[1].rank && d[1].rank < d[0].rank;
        juce::Array<double> half; half.add (7.5);
        const auto h = prop::divisions (half);
        ok = ok && h.size() == 7 && near (h[0].position, 1.0 / 7.5) && near (h[6].position, 7.0 / 7.5);
        ok = ok && prop::parseList ("2, 3;7.5 12").size() == 4 && prop::formatList (prop::parseList ("4,2,3")) == "2,3,4";
        checkRow (ok, "Divisions: halves, thirds and quarters give five lines, each place once and under its simplest name (2/4 is 1/2), the simpler the taller; "
                      "a denominator of 7.5 gives seven whole parts and a half part at the end");
    }

    // --- The lines follow the zoom ---
    {
        const auto dens = prop::denominatorsUpTo (20);
        const auto all = prop::divisions (dens).size();
        const auto gapOf = [] (const std::vector<prop::Tick>& ticks, double width, bool labelledOnly)
        {
            double prev = 0.0, gap = 1.0;
            for (const auto& k : ticks) if (! labelledOnly || k.labelled) { gap = juce::jmin (gap, k.position - prev); prev = k.position; }
            return juce::jmin (gap, 1.0 - prev) * width;
        };
        bool ok = true;
        size_t before = 0;
        juce::StringArray counts;
        for (double width : { 60.0, 300.0, 1200.0, 6000.0, 40000.0 })
        {
            const auto ticks = prop::ticks (dens, {}, width, true);
            ok = ok && ticks.size() >= before && gapOf (ticks, width, false) >= 7.0 - 1.0e-6 && gapOf (ticks, width, true) >= 34.0 - 1.0e-6;
            before = ticks.size();
            counts.add (juce::String ((int) ticks.size()));
        }
        ok = ok && before == all && prop::ticks (dens, {}, 60.0, true).size() < 10 && prop::ticks (dens, {}, 60.0, false).size() == all;
        // The simplest fraction is full height, the finest a third.
        const auto wide = prop::ticks (dens, {}, 40000.0, true);
        float tallest = 0.0f, smallest = 1.0f;
        for (const auto& k : wide) { tallest = juce::jmax (tallest, k.height); smallest = juce::jmin (smallest, k.height); }
        ok = ok && near (tallest, 1.0, 1.0e-6) && near (smallest, 0.33, 1.0e-6);
        // A series is always shown, whatever the zoom.
        ok = ok && prop::ticks ({}, "golden:1", 20.0, true).size() == 2 && prop::ticks ({}, "golden:1", 20.0, true)[0].series;
        checkRow (ok, "The lines follow the zoom: with every denominator up to 20, a frame of 60, 300, 1200, 6000 and 40000 pixels shows " + counts.joinIntoString (", ")
                      + " lines (of " + juce::String ((int) all) + "), never closer than 7 pixels, labels never closer than 34; with \"finer divisions\" off all of them show at any zoom; "
                        "the points of a series always show");
    }

    // --- Series ---
    {
        bool ok = positions (prop::seriesPoints ("golden:1")) == "0.3820 0.6180" && prop::seriesPoints ("golden:2").size() == 8;
        ok = ok && positions (prop::seriesPoints ("fibonacci:13")) == "0.0769 0.1538 0.2308 0.3846 0.6154";
        ok = ok && positions (prop::seriesPoints ("fibonacci:5;fibonacci.dir:reversed")) == "0.4000 0.6000 0.8000";
        ok = ok && positions (prop::seriesPoints ("harmonic:8")) == "0.1250 0.1429 0.1667 0.2000 0.2500 0.3333 0.5000";
        ok = ok && positions (prop::seriesPoints ("harmonic:4;harmonic.dir:both")) == "0.2500 0.3333 0.5000 0.6667 0.7500";
        ok = ok && positions (prop::seriesPoints ("primes:13")) == "0.1538 0.2308 0.3846 0.5385 0.8462";
        ok = ok && positions (prop::seriesPoints ("geometric:2;geometric.to:64")) == "0.0156 0.0312 0.0625 0.1250 0.2500 0.5000";
        ok = ok && positions (prop::seriesPoints ("geometric:phi;geometric.to:phi^5")) == "0.0902 0.1459 0.2361 0.3820 0.6180";
        ok = ok && positions (prop::seriesPoints ("custom:1/7, 3/7, golden of 1/2")) == "0.1429 0.3090 0.4286";
        ok = ok && prop::seriesPoints ("golden:1;fibonacci:5").size() == 5 && prop::seriesPoints ({}).empty();
        ok = ok && prop::withSeriesPart ("golden:1;fibonacci:13", "golden", {}) == "fibonacci:13" && prop::seriesPart ("golden:2;primes:23", "primes") == "23";
        ok = ok && ! prop::geometricSeries ("geometric:1").ok && prop::geometricSeries ("geometric:1").problem.isNotEmpty() && prop::geometricSeries ("geometric:3;geometric.to:81").ok;
        checkRow (ok, "Series: the golden section in one level (0.382, 0.618) and in two (eight points); Fibonacci by the parts of 13 (1, 2, 3, 5, 8 thirteenths), also from the end; "
                      "harmonic to 1/8; primes below 13; geometric by 2 up to 64 and by phi up to phi^5; his own (1/7, 3/7, golden of 1/2); several at once; "
                      "a geometric series with a factor of 1 is refused with its reason");
    }

    // --- Ratios ---
    {
        const auto parts = prop::parseParts ("2:3:5:8");
        bool ok = parts.size() == 4 && prop::partBoundaries (parts).joinIntoString (" ") == "1/9 5/18 5/9";
        ok = ok && prop::partBoundaries (prop::parseParts ("1:1:1")).joinIntoString (" ") == "1/3 2/3" && prop::parseParts ("3").isEmpty() && prop::parseParts ("3:x").isEmpty();
        juce::Array<double> lengths; lengths.add (3000.0); lengths.add (8000.0); lengths.add (5000.0);
        ok = ok && prop::ratioText (lengths) == "3 : 8 : 5";
        checkRow (ok, "A ratio in parts: 2:3:5:8 cuts at 1/9, 5/18 and 5/9, 1:1:1 at 1/3 and 2/3; lengths of 3, 8 and 5 seconds are named 3 : 8 : 5");
    }

    // --- The frame ---
    {
        auto surface = threeBlocks();
        auto f = surface.frame();
        bool ok = f.key == "surface" && near (f.start, 0.0) && near (f.length, 11000.0) && near (f.at (3.0 / 11.0), 3000.0) && near (f.proportionOf (5500.0), 0.5);
        // A set length holds, whatever the blocks do.
        surface.strip.surfaceLength = 60000.0;
        ok = ok && near (surface.frame().length, 60000.0) && near (surface.wholeLength(), 60000.0);
        surface.strip.surfaceLength = 0.0;
        // A span, drawn either way round.
        surface.frameSpan (9000.0, 3000.0);
        f = surface.frame();
        ok = ok && f.key == "span" && near (f.start, 3000.0) && near (f.length, 6000.0) && near (f.at (1.0 / 3.0), 5000.0);
        // A block: the frame follows it.
        const auto blockId = surface.placements[1].id;
        surface.frameBlock (blockId);
        f = surface.frame();
        ok = ok && f.key == blockId && near (f.start, 4000.0) && near (f.length, 3000.0);
        surface.find (blockId)->start = 5000.0;
        surface.find (blockId)->length = 1500.0;
        f = surface.frame();
        ok = ok && near (f.start, 5000.0) && near (f.at (2.0 / 3.0), 6000.0);
        // The span is kept beside it and can be the frame again.
        surface.strip.frame = "span";
        ok = ok && surface.frame().key == "span";
        // A block that is taken away gives the frame back to the whole surface.
        surface.frameBlock (blockId);
        surface.removePlacement (blockId);
        f = surface.frame();
        ok = ok && f.key == "surface" && near (f.length, 11000.0);
        // An empty surface has nothing to measure.
        ok = ok && ! Surface().frame().isValid();
        surface.frameBlock ("nothing");
        ok = ok && surface.frame().key == "surface";
        checkRow (ok, "The frame: the whole surface as far as its blocks reach (11 s here) or at a set length (60 s); a span, whichever way it is drawn; "
                      "a block, which the frame follows when it moves or changes length; a block that is removed gives the frame back to the whole surface; "
                      "an empty surface has nothing to measure");
    }

    // --- Marks ---
    {
        auto surface = threeBlocks();
        auto* first = surface.addMark ({}, 3.0 / 11.0);
        bool ok = first != nullptr && first->name == "m1" && first->expression == "3/11" && first->frame == "surface";
        const auto firstId = first != nullptr ? first->id : juce::String();
        auto* named = surface.addMark ("a1", 0.5);
        const auto a1 = named != nullptr ? named->id : juce::String();
        ok = ok && named != nullptr && surface.addMark ("a1", 0.6) == nullptr && surface.addMark ("phi", 0.6) == nullptr && surface.addMark ("1a", 0.6) == nullptr
                && surface.addMark ("two words", 0.6) == nullptr && surface.marksShown().size() == 2;
        // Typed proportions, also with another mark in them.
        auto* second = surface.addMark ("a2", 0.9);
        const auto a2 = second != nullptr ? second->id : juce::String();
        ok = ok && surface.setMark (a2, "a1 + 1/12").wasOk() && near (surface.findMark (a2)->position, 0.5 + 1.0 / 12.0);
        ok = ok && surface.setMark (firstId, "golden").wasOk() && near (surface.findMark (firstId)->position, 1.0 / phi) && surface.findMark (firstId)->expression == "golden";
        ok = ok && surface.setMark (firstId, "3/2").failed() && surface.setMark (firstId, "nothing").failed() && surface.setMark (firstId, "m1").failed()
                && near (surface.findMark (firstId)->position, 1.0 / phi);
        // A mark cannot go round in a circle: a1 may not name a2, which names a1.
        ok = ok && surface.setMark (a1, "a2 - 1/12").failed();
        // a2 follows a1 when a1 is dragged, and when a1 gets another name.
        surface.moveMark (a1, 0.25);
        ok = ok && near (surface.findMark (a2)->position, 0.25 + 1.0 / 12.0) && surface.findMark (a1)->expression == "1/4";
        ok = ok && surface.renameMark (a1, "first").wasOk() && surface.findMark (a2)->expression == "first + 1/12" && surface.renameMark (a1, "a2").failed()
                && surface.renameMark (a1, "sqrt").failed();
        // Marks belong to their frame.
        const auto blockId = surface.placements[1].id;
        surface.frameBlock (blockId);
        ok = ok && surface.marksShown().empty();
        auto* inBlock = surface.addMark ("a1", 0.5);
        ok = ok && inBlock != nullptr && surface.marksShown().size() == 1 && near (surface.frame().at (0.5), 5500.0);
        surface.frameSurface();
        ok = ok && surface.marksShown().size() == 3 && surface.strip.marks.size() == 4;
        // Removing the mark that another one names leaves that one where it is, as a number.
        surface.removeMark (a1);
        ok = ok && surface.marksShown().size() == 2 && surface.findMark (a2)->expression == "1/3" && near (surface.findMark (a2)->position, 1.0 / 3.0);
        // The block's mark goes with its block.
        surface.removePlacement (blockId);
        ok = ok && surface.strip.marks.size() == 2;
        checkRow (ok, "Marks: a new one gets the next free name (m1) or the typed one; a name that is taken, that is a word of the proportions (phi) or that is no name is refused; "
                      "a mark's proportion can be typed (golden, a1 + 1/12) and then follows the mark it names, also when that one is dragged or renamed; "
                      "a place outside the frame, an unknown name and a circle are refused; marks belong to their frame and show only with it; "
                      "a mark that is removed leaves what named it in place");
    }

    // --- A ratio into marks ---
    {
        auto surface = threeBlocks();
        bool ok = surface.splitIntoMarks ("2:3:5:8", "r") == 3 && markCalled (surface, "r1") != nullptr && markCalled (surface, "r3") != nullptr;
        ok = ok && markCalled (surface, "r1")->expression == "1/9" && markCalled (surface, "r2")->expression == "5/18" && near (markCalled (surface, "r3")->position, 5.0 / 9.0);
        ok = ok && surface.splitIntoMarks ("1:1", "r") == 1 && markCalled (surface, "r4") != nullptr && near (markCalled (surface, "r4")->position, 0.5);
        ok = ok && surface.splitIntoMarks ("nothing", "r") == 0 && surface.splitIntoMarks ("1:2", "1x") == 1 && markCalled (surface, "r5") != nullptr;
        checkRow (ok, "A frame split by a ratio into marks: 2:3:5:8 makes r1, r2 and r3 at 1/9, 5/18 and 5/9, a second split goes on counting (r4), "
                      "what is no ratio makes nothing, and a beginning that is no name gives way to r");
    }

    // --- What a drag catches on ---
    {
        auto surface = threeBlocks();
        surface.addMark ("a", 0.4321);
        const auto contains = [] (const std::vector<double>& times, double ms) { for (double t : times) if (std::abs (t - ms) < 1.0e-6) return true; return false; };
        // 11 s at 0.1 pixel per ms: 1100 pixels wide.
        auto times = surface.stripTimes (0.1);
        bool ok = contains (times, 0.0) && contains (times, 11000.0) && contains (times, 3000.0) && contains (times, 5500.0) && contains (times, 0.4321 * 11000.0);
        double caught = -1.0;
        ok = ok && near (maket::snapTime (3020.0, times, 80.0, &caught), 3000.0) && near (caught, 3000.0);
        // Zoomed far out the elevenths are not shown, and so do not hold.
        times = surface.stripTimes (0.004);
        ok = ok && ! contains (times, 3000.0) && contains (times, 5500.0) && contains (times, 0.4321 * 11000.0);
        // A span as the frame: its own fractions.
        surface.frameSpan (2000.0, 8000.0);
        times = surface.stripTimes (0.1);
        ok = ok && contains (times, 2000.0) && contains (times, 8000.0) && contains (times, 4000.0) && contains (times, 5000.0) && ! contains (times, 0.4321 * 11000.0);
        // With a series.
        surface.strip.series = "golden:1";
        ok = ok && contains (surface.stripTimes (0.1), 2000.0 + 6000.0 / phi);
        checkRow (ok, "What a drag catches on: the frame's two ends, the lines the strip shows at the present zoom (3/11 of 11 s is 3 s; zoomed far out the elevenths are "
                      "gone and no longer hold), the marks of the frame, and the points of a series");
    }

    // --- The readout ---
    {
        bool ok = prop::readout ("start", 3.0 / 11.0, "the surface", "0'03.000\"") == "start 3/11 of the surface  0'03.000\"";
        ok = ok && prop::readout ("end", 0.2731, "the span", "0'03.004\"") == juce::String::fromUTF8 ("end 0.2731 \xe2\x89\x88 3/11 of the span  0'03.004\"");
        ok = ok && prop::readout ("a1", 0.5, {}, {}) == "a1 1/2";
        ok = ok && prop::readout ("end", 1.0, "the surface", {}) == "end at the end of the surface" && prop::readout ("m1", 0.0, "the span", {}) == "m1 at the start of the span";
        checkRow (ok, "The readout while an edge moves: \"start 3/11 of the surface  0'03.000\"\" when it is on the fraction, "
                      "\"end 0.2731 " + juce::String::fromUTF8 ("\xe2\x89\x88") + " 3/11 of the span\" when it is only close");
    }

    // --- A length typed ---
    {
        bool ok = near (maket::timeFromText ("12'00\""), 720000.0) && near (maket::timeFromText ("12:00"), 720000.0) && near (maket::timeFromText ("1'05.455\""), 65455.0)
                  && near (maket::timeFromText ("1:05,455"), 65455.0) && near (maket::timeFromText ("65.455"), 65455.0) && near (maket::timeFromText (" 90 s "), 90000.0)
                  && near (maket::timeFromText ("2'"), 120000.0);
        ok = ok && maket::timeFromText ("abc") < 0.0 && maket::timeFromText ("1:75") < 0.0 && maket::timeFromText ("") < 0.0 && maket::timeFromText ("1.2.3") < 0.0
                && maket::timeFromText ("-5") < 0.0;
        checkRow (ok, "A length typed for the surface: 12'00\", 12:00, 1'05.455\", 1:05,455, 65.455 and \"90 s\" are read; five things that are no time are refused");
    }

    // --- Kept with the surface ---
    {
        auto surface = threeBlocks();
        const auto blockId = surface.placements[1].id;
        surface.strip.surfaceLength = 60000.0;
        surface.addMark ("a1", 0.25);
        const auto a2 = surface.addMark ("a2", 0.5)->id;
        surface.setMark (a2, "a1 + 1/12");
        surface.frameSpan (1000.0, 9000.0);
        surface.frameBlock (blockId);
        surface.addMark ("inside", 1.0 / 3.0);
        surface.strip.denominators = prop::parseList ("2,3,5,7.5");
        surface.strip.series = "golden:2;fibonacci:13;fibonacci.dir:both";
        surface.strip.finer = false;
        surface.strip.snap = false;
        surface.strip.shown = false;

        Surface back;
        bool ok = Surface::fromJson (surface.toJson(), back).wasOk();
        const auto& a = surface.strip; const auto& b = back.strip;
        ok = ok && b.frame == blockId && near (b.surfaceLength, 60000.0) && near (b.spanStart, 1000.0) && near (b.spanEnd, 9000.0)
                && prop::formatList (b.denominators) == "2,3,5,7.5" && b.series == a.series && ! b.finer && ! b.snap && ! b.shown && b.marks.size() == 3;
        for (size_t i = 0; ok && i < b.marks.size(); ++i)
            ok = b.marks[i].id == a.marks[i].id && b.marks[i].name == a.marks[i].name && b.marks[i].frame == a.marks[i].frame
                 && b.marks[i].expression == a.marks[i].expression && near (b.marks[i].position, a.marks[i].position);
        ok = ok && back.frame().key == blockId && back.marksShown().size() == 1 && back.toJson() == surface.toJson();

        // A surface file of before this stage: the strip of a new surface.
        auto old = juce::JSON::parse (surface.toJson());
        old.getDynamicObject()->removeProperty ("proportions");
        Surface before;
        ok = ok && Surface::fromJson (juce::JSON::toString (old), before).wasOk() && before.placements.size() == 3 && before.strip.shown && before.strip.frame == "surface"
                && before.strip.denominators.size() == 19 && before.strip.marks.empty() && before.strip.finer && before.strip.snap;

        // A file in which the frame's block is missing: the whole surface, and that block's marks are left out.
        auto gone = juce::JSON::parse (surface.toJson());
        gone.getDynamicObject()->getProperty ("placements").getArray()->remove (1);
        Surface without;
        ok = ok && Surface::fromJson (juce::JSON::toString (gone), without).wasOk() && without.strip.frame == "surface" && without.strip.marks.size() == 2;
        checkRow (ok, "Kept with the surface: the frame, a set length, the span, the denominators (also 7.5), the series, the marks with their typed proportions, "
                      "and whether the strip shows and holds, all come back from the surface's file as they went in; a surface of before this stage gets the strip "
                      "of a new one (shown, every denominator up to 20); marks of a block that is no longer there are left out");
    }

    // --- A project to try the stage on ---
    {
        const auto folder = temp.getChildFile ("written by Maket").getChildFile ("Proportions of 13a by Maket");
        folder.deleteRecursively();
        juce::ignoreUnused (work);
        maket::Project project;
        bool ok = maket::Project::create (folder, 48000.0, 442.0, project).wasOk();
        juce::StringArray ids;
        const char* names[] = { "opening", "middle", "ending" };
        for (int n = 0; ok && n < 3; ++n)
        {
            juce::String id;
            maket::Roll roll;
            juce::StringArray said;
            ok = project.newRoll (names[n], { { "line", "G" } }, maket::playing::VoiceEngine::synth, id).wasOk() && project.loadRoll (id, roll, said).wasOk();
            // Eight notes in four seconds, each snippet in its own register.
            for (int i = 0; ok && i < 8; ++i)
            {
                maket::Chord chord;
                chord.onset = i * 500.0;
                maket::Note note;
                note.cents = 6000.0 + 700.0 * n + 200.0 * ((i * (n + 2)) % 5);
                note.duration = 400.0;
                note.velocity = 90;
                chord.notes.push_back (note);
                roll.voices[0].chords.push_back (chord);
            }
            ok = ok && project.saveRoll (id, roll).wasOk();
            ids.add (id);
        }
        Surface surface;
        if (ok)
        {
            const auto upper = surface.addTrack().id, lower = surface.addTrack().id;
            surface.strip.surfaceLength = 60000.0;                  // one minute
            surface.strip.series = "golden:1";
            // The form: the middle begins at the small golden section, the ending at the large one.
            surface.addPlacement (ids[0], upper, 0.0, 4000.0);
            surface.addPlacement (ids[1], lower, 60000.0 * (1.0 - 1.0 / phi), 4000.0);
            surface.addPlacement (ids[2], upper, 60000.0 / phi, 4000.0);
            ok = surface.addMark ("small", 1.0 - 1.0 / phi) != nullptr && surface.addMark ("large", 1.0 / phi) != nullptr;
            ok = ok && surface.setMark (surface.strip.marks[0].id, "1-1/phi").wasOk() && surface.setMark (surface.strip.marks[1].id, "golden").wasOk();
            ok = ok && project.saveSurface (surface).wasOk();
        }
        maket::Project again;
        juce::StringArray said;
        Surface back;
        ok = ok && maket::Project::open (folder, again, said).wasOk() && again.loadSurface (back).wasOk();
        const auto f = back.frame();
        ok = ok && back.placements.size() == 3 && near (f.length, 60000.0) && back.marksShown().size() == 2
                && near (f.proportionOf (back.placements[1].start), 1.0 - 1.0 / phi, 1.0e-9) && near (f.proportionOf (back.placements[2].start), 1.0 / phi, 1.0e-9)
                && near (back.placements[1].start, 22917.96, 0.01) && near (back.placements[2].start, 37082.04, 0.01);
        checkRow (ok, "A project to try this stage on is written to `Temp/written by Maket/Proportions of 13a by Maket`: a surface of one minute with three blocks of notes, "
                      "the second beginning at the small golden section (0'22.918\") and the third at the large one (0'37.082\"), the golden section shown on the strip, "
                      "and two marks, \"small\" and \"large\"; opened again it has all of it");
    }
    line();
}
