// BarTests.cpp — stage 11a: the bars a roll's markers draw, the tempo of each,
// and the selected markers copied and pasted.

#include <JuceHeader.h>

#include "TestReport.h"
#include "../Source/Model/Bars.h"
#include "../Source/Model/MarkerEdit.h"
#include "../Source/Formats/BachRoll.h"

using namespace testreport;
using maket::Roll;
namespace bars = maket::bars;
namespace markers = maket::markers;

namespace
{
    bool near (double a, double b, double within = 1.0e-6)      { return std::abs (a - b) < within; }

    /** One voice with a single note that ends at `endMs`. */
    Roll rollUntil (double endMs)
    {
        Roll roll;
        maket::Voice voice;
        voice.name = "Vl";
        voice.clef = "G";
        maket::Chord chord;
        chord.onset = 0.0;
        maket::Note note;
        note.cents = 6000.0;
        note.duration = endMs;
        chord.notes.push_back (note);
        voice.chords.push_back (chord);
        roll.voices.push_back (voice);
        return roll;
    }

    /** A marker with a role at a time, with the value a time signature or a tempo needs. */
    int put (Roll& roll, double ms, const juce::String& role, const juce::String& value = {})
    {
        const int at = markers::add (roll, ms);
        const auto done = markers::setRole (roll, at, role, value);
        jassertquiet (done.wasOk());
        return at;
    }

    juce::String beatsOf (const bars::Metre& metre)
    {
        juce::StringArray words;
        for (const auto& figure : metre.beats()) words.add (figure.text());
        return words.joinIntoString (" ");
    }

    /** "1:-2000-1000 2:1000-4000 …" */
    juce::String spans (const bars::Layout& layout)
    {
        juce::StringArray words;
        for (const auto& bar : layout.bars)
            words.add (juce::String (bar.number) + ":" + juce::String (juce::roundToInt (bar.start)) + "-" + juce::String (juce::roundToInt (bar.end)));
        return words.joinIntoString (" ");
    }

    juce::String beatPlaces (const bars::Bar& bar)
    {
        juce::StringArray words;
        for (const auto& beat : bar.beats) words.add (juce::String (juce::roundToInt (beat.ms)) + "(" + beat.length.text() + ")");
        return words.joinIntoString (" ");
    }

    juce::String places (const Roll& roll)
    {
        juce::StringArray words;
        for (const auto& marker : roll.markers)
            words.add ((marker.role.isEmpty() || marker.role == "none" ? juce::String() : marker.role + " ") + (marker.nameAsText().isEmpty() ? juce::String ("-") : marker.nameAsText())
                       + "@" + juce::String (juce::roundToInt (marker.position)));
        return words.joinIntoString (", ");
    }

    bool contiguous (const bars::Layout& layout)
    {
        for (size_t i = 0; i + 1 < layout.bars.size(); ++i)
            if (! near (layout.bars[i].end, layout.bars[i + 1].start, 1.0e-3) || layout.bars[i].number != (int) i + 1) return false;
        return true;
    }
}

void testBars (const juce::File& work, const juce::File& temp)
{
    line ("## 55. The bars from the markers; markers copied and pasted (stage 11a)");
    line();
    line ("The bars are worked out from the markers with a role, by the rules of bach.quantize's own code for `auto` (the tempi set from the bar lines, one measure "
          "between two bar lines). Whether bach.quantize gives the same bars is seen in stage 11b, on Joost's examples.");
    line();
    line ("| Check | Passed |");
    line ("|---|---|");

    // --- Metres ---
    {
        auto metre = [] (std::vector<int> groups, int lower) { bars::Metre m; m.groups = std::move (groups); m.lower = lower; return m; };
        const bool ok = beatsOf (metre ({ 3 }, 4)) == "1/4 1/4 1/4" && metre ({ 3 }, 4).beat().text() == "1/4" && metre ({ 3 }, 4).text() == "3/4"
                     && beatsOf (metre ({ 2 }, 2)) == "1/2 1/2" && metre ({ 2 }, 2).beat().text() == "1/2"
                     && beatsOf (metre ({ 6 }, 8)) == "3/8 3/8" && metre ({ 6 }, 8).beat().text() == "3/8"
                     && beatsOf (metre ({ 4 }, 8)) == "1/4 1/4" && metre ({ 4 }, 8).beat().text() == "1/4"
                     && beatsOf (metre ({ 2 }, 8)) == "1/8 1/8" && metre ({ 2 }, 8).beat().text() == "1/8"
                     && beatsOf (metre ({ 5 }, 8)) == "3/8 1/4" && metre ({ 5 }, 8).beat().text() == "3/8"
                     && beatsOf (metre ({ 7 }, 8)) == "3/8 1/2" && metre ({ 7 }, 8).beat().text() == "1/8"
                     && beatsOf (metre ({ 9 }, 16)) == "3/16 3/16 3/16" && metre ({ 9 }, 16).beat().text() == "3/16"
                     && beatsOf (metre ({ 2, 3 }, 8)) == "1/4 3/8" && metre ({ 2, 3 }, 8).beat().text() == "1/8" && metre ({ 2, 3 }, 8).text() == "2+3/8"
                     && near (metre ({ 2, 3 }, 8).whole(), 0.625);
        checkRow (ok, "The beats of a metre are bach's: quarters in 3/4, halves in 2/2, two dotted quarters in 6/8, two quarters in 4/8, 3+2 in 5/8, 3+4 in 7/8, "
                      "the groups of 2+3/8; and the note value its tempo is counted in (a quarter in 3/4, a dotted quarter in 6/8 and 5/8, an eighth in 7/8 and 2+3/8)");
    }

    // --- A plain case: a time signature, two bar lines ---
    Roll plain = rollUntil (9000.0);
    put (plain, 1000.0, "timesig", "3 4");
    put (plain, 4000.0, "barline");
    put (plain, 6400.0, "barline");
    {
        const auto layout = bars::layout (plain);
        const bool five = layout.bars.size() == 5 && spans (layout) == "1:-2000-1000 2:1000-4000 3:4000-6400 4:6400-8800 5:8800-11200" && contiguous (layout) && layout.numDrawn() == 3;
        using Kind = bars::Bar::Kind;
        const bool kinds = five && layout.bars[0].kind == Kind::before && layout.bars[1].kind == Kind::drawn && layout.bars[2].kind == Kind::drawn
                        && layout.bars[3].kind == Kind::open && layout.bars[4].kind == Kind::after
                        && layout.bars[0].marker == -1 && layout.bars[1].marker == 0 && layout.bars[2].marker == 1 && layout.bars[3].marker == 2 && layout.bars[4].marker == -1;
        checkRow (kinds, "A time signature 3/4 at 1000 ms and bar lines at 4000 and 6400, the last note ending at 9000: five bars. Each marker begins one; a bar of the first "
                         "bar's length is laid before the first marker (it begins before 0); the last bar line's bar is as long as the tempo before it says, and one more "
                         "bar of that length reaches past the last note (" + spans (layout) + ")");

        const bool tempi = five && near (layout.bars[1].tempo, 60.0) && near (layout.bars[2].tempo, 75.0) && near (layout.bars[3].tempo, 75.0) && near (layout.bars[0].tempo, 60.0)
                        && layout.bars[1].figure.text() == "1/4" && layout.bars[2].tempoText() == "1/4 = 75" && near (layout.bars[2].quarterTempo(), 75.0)
                        && beatPlaces (layout.bars[1]) == "1000(1/4) 2000(1/4) 3000(1/4)" && beatPlaces (layout.bars[2]) == "4000(1/4) 4800(1/4) 5600(1/4)"
                        && layout.bars[0].metreShown && ! layout.bars[1].metreShown && ! layout.bars[4].metreShown && layout.bars[4].metre.text() == "3/4";
        checkRow (tempi, "The tempo of a bar is what makes its metre fill it: three quarters in 3000 ms are a quarter at 60, in 2400 ms at 75. The beats stand evenly in "
                         "the bar (" + (five ? beatPlaces (layout.bars[2]) : juce::String()) + "), and the metre is named at the first bar only while it stays the same");

        const bool asked = five && layout.at (4100.0) == &layout.bars[2] && layout.at (-500.0) == &layout.bars[0] && layout.at (20000.0) == nullptr
                        && layout.ofMarker (1) == &layout.bars[2] && layout.ofMarker (7) == nullptr
                        && bars::describe (layout, 1) == "Bar 3 of 5: 3/4, 1/4 = 75, 2400 ms" && bars::describe (layout, 2).startsWith ("Bar 4 of 5: 3/4, 1/4 = 75, 2400 ms (the last bar line")
                        && bars::layout (rollUntil (5000.0)).isEmpty();
        Roll plainOnly = rollUntil (5000.0);
        markers::add (plainOnly, 1000.0);
        checkRow (asked && bars::layout (plainOnly).isEmpty(), "The bar at a time and the bar a marker begins are found, and a marker's bar is told in a line (\""
                         + bars::describe (layout, 1) + "\"). A roll without a bar line or a time signature has no bars");
    }

    // --- The first marker close to the start; a time signature that changes; two markers on one place ---
    {
        Roll roll = rollUntil (8000.0);
        put (roll, 100.0, "barline");
        put (roll, 4100.0, "barline");
        const auto close = bars::layout (roll);
        const bool begins = close.bars.size() == 2 && near (close.bars[0].start, 0.0) && near (close.bars[0].end, 4100.0) && near (close.bars[0].tempo, 60.0)
                         && close.bars[0].metre.text() == "4/4" && near (close.bars[0].beats[0].ms, 0.0) && near (close.bars[0].beats[1].ms, 1100.0)
                         && close.bars[1].kind == bars::Bar::Kind::open && near (close.bars[1].end, 8100.0);

        Roll changing = rollUntil (11000.0);
        put (changing, 0.0, "timesig", "3 4");
        put (changing, 3000.0, "barline");
        put (changing, 5999.6, "barline");
        put (changing, 6000.0, "timesig", "2 4");
        put (changing, 8000.0, "barline");
        const auto changed = bars::layout (changing);
        const bool metres = changed.bars.size() == 5 && spans (changed) == "1:0-3000 2:3000-6000 3:6000-8000 4:8000-10000 5:10000-12000"
                         && changed.bars[1].metre.text() == "3/4" && changed.bars[2].metre.text() == "2/4" && changed.bars[2].metreShown && ! changed.bars[3].metreShown
                         && changed.bars[2].marker == 3 && near (changed.bars[2].tempo, 60.0) && near (changed.bars[1].tempo, 60.0, 0.05);
        checkRow (begins && metres, "A first bar line that stands closer to the start than a fifth of a beat gets no bar before it: its bar begins at 0. Before any time "
                                    "signature the metre is 4/4; a time signature counts from its marker on and is named where it changes. A bar line and a time signature "
                                    "on one place begin one bar, not two (" + spans (changed) + ")");
    }

    // --- Divisions and subdivisions ---
    {
        Roll halves = rollUntil (4000.0);
        put (halves, 0.0, "barline");
        put (halves, 1500.0, "division");
        put (halves, 4000.0, "barline");
        const auto two = bars::layout (halves);
        const bool divided = two.bars.size() >= 1 && beatPlaces (two.bars[0]) == "0(1/2) 1500(1/2)" && near (two.bars[0].tempo, 60.0) && two.bars[0].beats[1].marked;

        Roll grouped = rollUntil (2500.0);
        put (grouped, 0.0, "timesig", "5 8");
        put (grouped, 500.0, "subdivision");
        put (grouped, 1000.0, "division");
        put (grouped, 1400.0, "subdivision");
        put (grouped, 1800.0, "subdivision");
        put (grouped, 2500.0, "barline");
        const auto groups = bars::layout (grouped);
        const bool inGroups = groups.bars.size() >= 1 && groups.bars[0].metre.text() == "2+3/8" && beatPlaces (groups.bars[0]) == "0(1/4) 1000(3/8)"
                           && groups.bars[0].subdivisions.size() == 3 && groups.bars[0].figure.text() == "1/8" && near (groups.bars[0].tempo, 120.0);

        Roll unfit = rollUntil (2500.0);
        put (unfit, 0.0, "barline");            // 4/4
        put (unfit, 500.0, "subdivision");
        put (unfit, 1000.0, "division");
        put (unfit, 1400.0, "subdivision");
        put (unfit, 1800.0, "subdivision");
        put (unfit, 2500.0, "barline");
        const auto dropped = bars::layout (unfit);
        const bool equalAgain = dropped.bars.size() >= 1 && dropped.bars[0].metre.text() == "4/4" && beatPlaces (dropped.bars[0]) == "0(1/2) 1000(1/2)";
        checkRow (divided && inGroups && equalAgain,
                  "A measure-division marker begins a beat: one in a 4/4 bar cuts it into two halves, wherever it stands. Subdivision markers that give the divisions "
                  "unequal counts (2 and 3 in a 5/8 bar) make the metre one in groups, 2+3/8, with beats of a quarter and a dotted quarter; counts that do not fit the "
                  "metre (2 and 3 in 4/4) are dropped, as bach.quantize drops them by default");
    }

    // --- The last bar and a tempo marker ---
    {
        Roll single = rollUntil (7000.0);
        put (single, 0.0, "timesig", "4 4");
        const auto atSixty = bars::layout (single);
        put (single, 0.0, "tempo", "1/4 120");
        const auto atTwice = bars::layout (single);
        const bool one = spans (atSixty) == "1:0-4000 2:4000-8000" && spans (atTwice) == "1:0-2000 2:2000-4000 3:4000-6000 4:6000-8000" && near (atTwice.bars[0].tempo, 120.0);

        Roll inside = rollUntil (3000.0);
        put (inside, 0.0, "barline");
        put (inside, 1000.0, "tempo", "1/8 60");
        put (inside, 3000.0, "barline");
        const auto after = bars::layout (inside);
        const bool fromMarker = after.bars.size() == 2 && near (after.bars[0].tempo, 80.0) && near (after.bars[1].length(), 8000.0) && near (after.bars[1].tempo, 30.0);
        checkRow (one && fromMarker, "The bar of the last bar marker has no bar line to end it: it takes the tempo of the bar before it, or of a tempo marker that stands in that "
                                     "bar (an eighth at 60 makes a 4/4 bar of 8000 ms). A single time signature gives bars at a quarter = 60, or at the tempo of a tempo "
                                     "marker before it (" + spans (atTwice) + ")");
    }

    // --- A bar's tempo typed ---
    {
        Roll roll = plain;
        int moved = -1;
        const bool typed = bars::setTempo (roll, 0, "90", &moved).wasOk() && moved == 1 && near (roll.markers[1].position, 3000.0) && near (bars::layout (roll).bars[1].tempo, 90.0)
                        && bars::setTempo (roll, 0, "1/8 = 120").wasOk() && near (roll.markers[1].position, 4000.0)
                        && bars::setTempo (roll, 0, "72,5").wasOk() && near (bars::layout (roll).bars[1].tempo, 72.5, 1.0e-3);
        const auto last = bars::setTempo (roll, 2, "60"), past = bars::setTempo (roll, 0, "20"), words = bars::setTempo (roll, 0, "fast"), none = bars::setTempo (roll, 9, "60");
        checkRow (typed && last.failed() && last.getErrorMessage().contains ("No bar line follows") && past.failed() && past.getErrorMessage().contains ("run past")
                      && words.failed() && none.failed() && near (roll.markers[2].position, 6400.0),
                  "A tempo typed for a bar moves the bar line that ends it, alone: 90 for the 3/4 bar at 1000 ms puts the next bar line at 3000; \"1/8 = 120\" counts in "
                  "eighths. Refused with a sentence: the last bar line's bar, a tempo that would carry the bar past the bar line after the next, and what is no tempo");
    }

    // --- Markers copied and pasted ---
    {
        Roll roll = plain;                          // timesig@1000, barline@4000, barline@6400: "marker 1", "marker 2", "marker 3"
        markers::rename (roll, 1, "reprise");
        roll.markers[2].names = maket::Llll();      // a bar line without a name, as many of Joost's
        const auto clip = markers::copy (roll, { 0, 1, 2 });
        const auto pasted = markers::paste (roll, clip, false, 10000.0);
        const bool atMouse = clip.markers.size() == 3 && clip.describe() == "3 markers (2 bar lines, a time signature)" && pasted == std::set<int> ({ 3, 4, 5 })
                          && places (roll) == "timesig marker 1@1000, barline reprise@4000, barline -@6400, timesig marker 2@10000, barline reprise 2@13000, barline -@15400"
                          && markers::valueText (roll.markers[3]) == "3 4" && bars::layout (roll).numDrawn() == 6;

        Roll other = rollUntil (2000.0);
        markers::add (other, 500.0);                // "marker 1"
        const auto kept = markers::paste (other, markers::copy (roll, { 1, 2 }), true, 99999.0);
        const bool atTimes = kept == std::set<int> ({ 1, 2 }) && places (other) == "marker 1@500, barline reprise@4000, barline -@6400";

        Roll cut = roll;
        const bool removed = markers::removeAll (cut, { 0, 2, 5 }) == 3 && places (cut) == "barline reprise@4000, timesig marker 2@10000, barline reprise 2@13000"
                          && markers::withRole (roll, "barline") == std::set<int> ({ 1, 2, 4, 5 }) && markers::withRole (roll, "").size() == 6
                          && markers::withRole (other, "none") == std::set<int> ({ 0 }) && markers::copy (roll, {}).isEmpty() && markers::paste (cut, markers::Clip(), false, 0.0).empty();
        const int line = markers::addWithRole (cut, 7000.0, "barline");
        const bool added = line == 1 && cut.markers[1].role == "barline" && cut.markers[1].nameAsText().startsWith ("marker ") && markers::addWithRole (cut, 1.0, "tempo") == -1;

        Roll back;
        juce::StringArray remarks;
        const auto file = work.getChildFile ("markers 11a.txt");
        const bool written = maket::writeBachRollFile (file, roll).wasOk() && maket::readBachRollFile (file, back, remarks).wasOk() && places (back) == places (roll)
                          && markers::valueText (back.markers[3]) == "3 4" && spans (bars::layout (back)) == spans (bars::layout (roll));
        checkRow (atMouse && atTimes && removed && added && written,
                  "The selected markers are copied with their roles and values and pasted with the first at a time and the others at their distances, or at the times "
                  "they were copied from (into another roll too). A name the roll already has is made unique, a marker without a name stays without. Markers are deleted "
                  "together, found by their role, and a bar line is added in one step. Written to a bach roll file and read back, the pasted markers draw the same bars");
    }

    // --- Joost's rolls ---
    {
        juce::StringArray told;
        bool allRight = true;
        int read = 0;
        for (const auto* name : { "Doodsbed.txt", "Bult.txt", "Draaikolk.txt", "Capriccio nazin.txt" })
        {
            const auto file = temp.getChildFile ("Roll view 2").getChildFile ("roll txt").getChildFile (name);
            if (! file.existsAsFile()) continue;
            Roll roll;
            juce::StringArray remarks;
            if (maket::readBachRollFile (file, roll, remarks).failed()) { allRight = false; continue; }
            ++read;
            const auto layout = bars::layout (roll);
            double slowest = 1.0e9, fastest = 0.0;
            juce::StringArray metres;
            for (const auto& bar : layout.bars)
            {
                if (bar.marker >= 0 && bar.kind == bars::Bar::Kind::drawn) { slowest = std::min (slowest, bar.quarterTempo()); fastest = std::max (fastest, bar.quarterTempo()); }
                metres.addIfNotAlreadyThere (bar.metre.text());
            }
            const int barMarkers = (int) markers::withRole (roll, "barline").size() + (int) markers::withRole (roll, "timesig").size();
            allRight = allRight && ! layout.isEmpty() && contiguous (layout) && layout.numDrawn() <= barMarkers && layout.numDrawn() >= barMarkers - 2
                       && layout.bars.back().end >= roll.length() && fastest >= slowest;
            told.add (juce::String (name).upToLastOccurrenceOf (".", false, false) + ": " + juce::String ((int) layout.bars.size()) + " bars (" + juce::String (layout.numDrawn())
                      + " begun by a marker), " + metres.joinIntoString (" and ") + ", a quarter from " + juce::String (slowest, 1) + " to " + juce::String (fastest, 1));
        }
        checkRow (allRight, read == 0 ? juce::String ("Joost's rolls in `Temp/Roll view 2/roll txt` were not found; nothing was checked on them")
                                      : "The bars of Joost's rolls follow one another without a gap from before the first note to past the last, and every bar marker begins one. "
                                        + told.joinIntoString (". ") + ".");
    }
    line();
}
