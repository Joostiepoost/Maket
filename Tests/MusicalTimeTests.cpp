// MusicalTimeTests.cpp — stage 11e: the clock of the bars, the beat grid, places in bars, the tempo of a bar with its
// notes, and re-barring.

#include <JuceHeader.h>

#include "TestReport.h"
#include "../Source/Formats/BachRoll.h"
#include "../Source/Formats/LlllText.h"
#include "../Source/Formats/MusicXml.h"
#include "../Source/Model/Bars.h"
#include "../Source/Model/MarkerEdit.h"
#include "../Source/Model/MusicalTime.h"
#include "../Source/Model/Project.h"
#include "../Source/Model/Quantize.h"
#include "../Source/Model/RollEdit.h"
#include "../Source/Model/Settings.h"

using namespace testreport;
using maket::Llll;
using maket::Roll;
using maket::RollSelection;
namespace bars = maket::bars;
namespace edit = maket::edit;
namespace markers = maket::markers;
namespace musical = maket::musical;
namespace quantize = maket::quantize;
namespace musicxml = maket::musicxml;

namespace
{
    bool near (double a, double b, double within = 1.0e-6)      { return std::abs (a - b) < within; }

    /** One voice; every chord one note: { onset, length } in ms. */
    Roll rollOf (const std::vector<std::pair<double, double>>& notes)
    {
        Roll roll;
        maket::Voice voice;
        voice.name = "Vl";
        voice.clef = "G";
        int step = 0;
        for (const auto& [onset, length] : notes)
        {
            maket::Chord chord;
            chord.onset = onset;
            maket::Note note;
            note.cents = 6000.0 + 100.0 * (step++ % 12);
            note.duration = length;
            note.velocity = 100;
            chord.notes.push_back (note);
            voice.chords.push_back (chord);
        }
        roll.voices.push_back (voice);
        return roll;
    }

    int put (Roll& roll, double ms, const juce::String& role, const juce::String& value = {})
    {
        const int at = markers::add (roll, ms);
        const auto done = markers::setRole (roll, at, role, value);
        jassertquiet (done.wasOk());
        return at;
    }

    /** Three bars of 4/4 at a quarter = 120, 80 and 60 (0 to 2000, to 5000, to 9000 ms), closed by a bar line. */
    void threeBars (Roll& roll)
    {
        put (roll, 0.0, "timesig", "4 4");
        put (roll, 2000.0, "barline");
        put (roll, 5000.0, "barline");
        put (roll, 9000.0, "barline");
    }

    /** "0 500 1500" */
    juce::String onsets (const Roll& roll, int decimals = 0)
    {
        juce::StringArray words;
        for (const auto& chord : roll.voices[0].chords) words.add (juce::String (chord.onset, decimals));
        return words.joinIntoString (" ");
    }

    juce::String ends (const Roll& roll, int decimals = 0)
    {
        juce::StringArray words;
        for (const auto& chord : roll.voices[0].chords) words.add (juce::String (chord.onset + chord.notes[0].duration, decimals));
        return words.joinIntoString (" ");
    }

    /** The markers that draw the bars: "0 timesig 3 4, 1500 barline, 2000 division". */
    juce::String barMarkers (const Roll& roll)
    {
        juce::StringArray words;
        for (const auto& marker : roll.markers)
        {
            if (marker.role != "barline" && marker.role != "timesig" && marker.role != "division" && marker.role != "subdivision" && marker.role != "tempo") continue;
            auto word = juce::String (juce::roundToInt (marker.position)) + " " + marker.role;
            const auto value = markers::valueText (marker);
            if (value.isNotEmpty()) word << " " << value;
            words.add (word);
        }
        return words.joinIntoString (", ");
    }

    /** The drawn bars: "3/4 0-1500, 3/4 1500-3500". */
    juce::String drawnBars (const Roll& roll)
    {
        juce::StringArray words;
        for (const auto& bar : bars::layout (roll).bars)
            if (bar.kind == bars::Bar::Kind::drawn)
                words.add (bar.metre.text() + " " + juce::String (bar.start, 0) + "-" + juce::String (bar.end, 0));
        return words.joinIntoString (", ");
    }

    /** Where every note begins, as a count of whole notes from the first bar: what a re-barring must keep. */
    std::vector<double> wholesOf (const Roll& roll)
    {
        const auto map = musical::mapOf (bars::layout (roll));
        std::vector<double> out;
        for (const auto& voice : roll.voices)
            for (const auto& chord : voice.chords) out.push_back (map.wholesAt (chord.onset));
        return out;
    }

    bool sameWholes (const std::vector<double>& a, const std::vector<double>& b, double within = 1.0e-6)
    {
        if (a.size() != b.size()) return false;
        for (size_t i = 0; i < a.size(); ++i)
            if (std::abs (a[i] - b[i]) > within) return false;
        return true;
    }

    bool readRoll (const juce::String& text, Roll& roll)
    {
        Llll list;
        if (maket::readLlllText (text, list).failed()) return false;
        juce::StringArray remarks;
        return maket::readBachRoll (list, roll, remarks).wasOk();
    }
}

void testMusicalTime (const juce::File& work, const juce::File& temp)
{
    line ("## 60. Musical time and re-barring (stage 11e)");
    line();
    line ("A roll is in linear time. Its bars give every moment a second address: a bar, a beat and a part of that beat. "
          "These rows are about that second address: the grid of note values in the beats, a bar's tempo changed with its notes, "
          "and the same music under other time signatures.");
    line();
    line ("| Check | Passed |");
    line ("|---|---|");

    // --- The clock of the bars ---
    {
        Roll roll = rollOf ({ { 0.0, 9000.0 } });
        threeBars (roll);
        const auto layout = bars::layout (roll);
        const auto map = musical::mapOf (layout);
        bool ok = ! map.isEmpty() && near (map.wholesAt (0.0), 0.0) && near (map.wholesAt (1000.0), 0.5) && near (map.wholesAt (2000.0), 1.0)
                  && near (map.wholesAt (3500.0), 1.5) && near (map.wholesAt (7000.0), 2.5) && near (map.wholesAt (9000.0), 3.0);
        ok = ok && near (map.msAt (1.75), 4250.0) && near (map.msAt (0.125), 250.0) && near (map.msAt (2.25), 6000.0);
        for (double ms : { 0.0, 333.0, 1999.0, 2000.0, 4321.5, 8999.0 }) ok = ok && near (map.msAt (map.wholesAt (ms)), ms, 1.0e-6);
        // Before the first bar and after the last, time goes on at the pace of the nearest beat.
        ok = ok && near (map.wholesAt (-500.0), -0.25);
        ok = ok && musical::mapOf (bars::Layout()).isEmpty();
        checkRow (ok, "The clock of the bars: in three bars of 4/4 at a quarter = 120, 80 and 60, 1000 ms is half a whole note in, 3500 ms one and a half, 7000 ms two and a half; "
                      "back from whole notes to ms the same places come out, and inside a beat time runs evenly");
    }

    // --- The beat grid ---
    {
        Roll roll = rollOf ({ { 0.0, 9000.0 } });
        threeBars (roll);
        const auto layout = bars::layout (roll);
        std::vector<quantize::Rational> units;
        bool ok = musical::parseUnits ("1/16", units).wasOk() && units.size() == 1;
        const auto sixteenths = musical::gridLines (layout, units);
        // Three bars of four beats in four parts, the bar after the closing bar line as well, and the end.
        const int beats = (int) layout.bars.size() * 4;
        ok = ok && (int) sixteenths.size() == beats * 4 + 1 && near (sixteenths[1], 125.0) && near (sixteenths[16], 2000.0) && near (sixteenths[17], 2187.5) && near (sixteenths[33], 5250.0);
        ok = ok && musical::parseUnits ("1/16, 1/12", units).wasOk() && units.size() == 2 && musical::unitsText (units) == "1/16 1/12";
        const auto both = musical::gridLines (layout, units);
        // A beat in four and in three: 0, 1/4, 1/3, 1/2, 2/3, 3/4 of it.
        ok = ok && (int) both.size() == beats * 6 + 1 && near (both[1], 125.0) && near (both[2], 500.0 / 3.0) && near (both[3], 250.0) && near (both[4], 1000.0 / 3.0) && near (both[5], 375.0) && near (both[6], 500.0);
        // A value that does not go into the beat: the nearest number of equal parts (3/32 in a quarter: three parts).
        ok = ok && musical::parseUnits ("3/32", units).wasOk();
        const auto odd = musical::gridLines (layout, units);
        ok = ok && (int) odd.size() == beats * 3 + 1 && near (odd[1], 500.0 / 3.0);
        ok = ok && musical::parseUnits ("1/x", units).failed() && musical::parseUnits ("", units).failed() && musical::parseUnits ("3/2", units).failed()
                && musical::gridLines (bars::Layout(), units).empty();
        checkRow (ok, "The beat grid: 1/16 draws four parts in every beat (125 ms apart in the bar at 120, 187.5 ms in the bar at 80); \"1/16 1/12\" draws the beat in four and in three at once; "
                      "a note value that does not go into the beat a whole number of times cuts it into the nearest number of equal parts, as the quantizer does. What is no note value is refused with a reason");
    }

    // --- Snapping to lines that are not evenly spread ---
    {
        Roll bare = rollOf ({ { 0.0, 9000.0 } });
        threeBars (bare);
        std::vector<quantize::Rational> units;
        musical::parseUnits ("1/16", units);
        edit::TimeGrid grid;
        grid.lines = musical::gridLines (bars::layout (bare), units);
        bool ok = grid.isOn() && near (grid.snap (130.0), 125.0) && near (grid.snap (4300.0), 4250.0) && near (grid.snap (4350.0), 4437.5) && near (grid.snap (1999.0), 2000.0);
        ok = ok && near (grid.next (125.0, 1), 250.0) && near (grid.next (125.0, -1), 0.0) && near (grid.next (130.0, -1), 125.0) && near (grid.next (130.0, 1), 250.0)
                && near (grid.next (2000.0, 1), 2187.5) && near (grid.next (2000.0, -1), 1875.0) && near (grid.next (0.0, -1), 0.0);
        ok = ok && near (grid.stepAt (100.0), 125.0) && near (grid.stepAt (3000.0), 187.5);
        // An even grid answers the same questions.
        edit::TimeGrid even;
        even.step = 100.0;
        ok = ok && near (even.snap (149.0), 100.0) && near (even.next (100.0, 1), 200.0) && near (even.next (150.0, 1), 200.0) && near (even.next (150.0, -1), 100.0) && near (even.next (0.0, -1), 0.0)
                && near (even.stepAt (777.0), 100.0) && ! edit::TimeGrid().isOn() && near (edit::TimeGrid().snap (33.3), 33.3);

        Roll roll = rollOf ({ { 30.0, 530.0 }, { 1260.0, 250.0 }, { 2200.0, 380.0 }, { 4400.0, 20.0 } });
        threeBars (roll);
        RollSelection all = edit::everything (roll);
        ok = ok && edit::snapOnsets (roll, all, grid) && onsets (roll, 1) == "0.0 1250.0 2187.5 4437.5" && ! edit::snapOnsets (roll, all, grid);
        // The ends: 0 + 530 ends at 500; 1250 + 250 at 1500; 2187.5 + 380 = 2567.5 at 2562.5; a note that would end where it begins takes the next line.
        ok = ok && edit::snapTails (roll, all, grid) && ends (roll, 1) == "500.0 1500.0 2562.5 4625.0";
        roll.voices[0].chords[1].flags = maket::flagLocked;
        roll.voices[0].chords[1].onset = 1260.0;
        ok = ok && ! edit::snapOnsets (roll, all, grid) && near (roll.voices[0].chords[1].onset, 1260.0);
        checkRow (ok, "Snapping to the beat grid: a note at 130 ms goes to 125, one at 4350 ms (in the bar at 80) to 4437.5; the next line after 2000 ms is 2187.5 and the one before it 1875. "
                      "Snap Onsets and Snap Ends take the selected notes to the lines of the beat grid as they took them to the even grid; a locked chord stays");
    }

    // --- A moment as a place in its bar ---
    {
        Roll roll = rollOf ({ { 0.0, 9000.0 } });
        threeBars (roll);
        const auto layout = bars::layout (roll);
        bool ok = musical::placeText (layout, 0.0) == "bar 1, beat 1" && musical::placeText (layout, 2750.0) == "bar 2, beat 2" && musical::placeText (layout, 2937.5) == "bar 2, beat 2 + 1/16"
                  && musical::placeText (layout, 3000.0) == "bar 2, beat 2 + 1/12" && musical::placeText (layout, 3125.0) == "bar 2, beat 2 + 1/8" && musical::placeText (layout, 2850.0) == "bar 2, beat 2 + 13 %"
                  && musical::placeText (layout, 8500.0) == "bar 3, beat 4 + 1/8" && musical::placeText (bars::Layout(), 100.0).isEmpty();
        double ms = -1.0;
        ok = ok && musical::parsePlace (layout, "2 2 1/16", ms).wasOk() && near (ms, 2937.5);
        ok = ok && musical::parsePlace (layout, "bar 2, beat 2 + 1/12", ms).wasOk() && near (ms, 3000.0);
        ok = ok && musical::parsePlace (layout, "3", ms).wasOk() && near (ms, 5000.0) && musical::parsePlace (layout, "3 4", ms).wasOk() && near (ms, 8000.0);
        const auto none = musical::parsePlace (layout, "9", ms), noBeat = musical::parsePlace (layout, "2 5", ms), tooLong = musical::parsePlace (layout, "2 2 1/4", ms);
        ok = ok && none.failed() && none.getErrorMessage().contains ("no bar 9") && noBeat.failed() && noBeat.getErrorMessage().contains ("4 beats") && tooLong.failed()
                && musical::parsePlace (layout, "two", ms).failed() && musical::parsePlace (layout, "", ms).failed() && near (ms, 8000.0);
        // Every place that is said can be typed back.
        for (double at : { 125.0, 1000.0, 2562.5, 4250.0, 6000.0, 8750.0 })
        {
            double back = -1.0;
            ok = ok && musical::parsePlace (layout, musical::placeText (layout, at), back).wasOk() && near (back, at, 1.0e-6);
        }
        checkRow (ok, "A moment as a place in its bar: 2937.5 ms is \"bar 2, beat 2 + 1/16\", 3000 ms \"bar 2, beat 2 + 1/12\", and a moment that lies on no plain note value is said in per cent of its beat. "
                      "Typed back (\"2 2 1/16\", or the words as they are shown) a place gives its time again; a bar or a beat that is not there is refused with a reason");
    }

    // --- The tempo of a bar, with its notes ---
    {
        Roll roll = rollOf ({ { 0.0, 250.0 }, { 500.0, 500.0 }, { 1500.0, 1000.0 }, { 2000.0, 500.0 }, { 2750.0, 750.0 }, { 4250.0, 750.0 }, { 5000.0, 4000.0 } });
        threeBars (roll);
        const int a = markers::add (roll, 1000.0), b = markers::add (roll, 3500.0);
        juce::ignoreUnused (a, b);
        const auto before = wholesOf (roll);
        musical::Moved moved;
        const auto done = musical::setTempo (roll, bars::layout (roll).bars[0].marker, "60", moved);
        bool ok = done.wasOk() && onsets (roll) == "0 1000 3000 4000 4750 6250 7000" && ends (roll) == "500 2000 4500 4500 5500 7000 11000" && near (moved.afterMs, 2000.0) && moved.lockedChords == 0;
        ok = ok && barMarkers (roll) == "0 timesig 4 4, 4000 barline, 7000 barline, 11000 barline" && sameWholes (before, wholesOf (roll));
        // The two plain markers went along: the one in the bar keeps its beat, the one after it moved with what follows.
        juce::StringArray plain;
        for (const auto& marker : roll.markers)
            if (marker.role != "barline" && marker.role != "timesig") plain.add (juce::String (marker.position, 0));
        ok = ok && plain.joinIntoString (" ") == "2000 5500";
        const auto layout = bars::layout (roll);
        ok = ok && near (layout.bars[0].tempo, 60.0) && near (layout.bars[1].tempo, 80.0) && near (layout.bars[2].tempo, 60.0);

        // A tempo in another note value, a bar with division markers, and a locked chord.
        Roll second = rollOf ({ { 900.0, 300.0 }, { 2000.0, 500.0 }, { 2500.0, 500.0 } });
        put (second, 0.0, "timesig", "4 4");
        put (second, 400.0, "division");
        put (second, 900.0, "division");
        put (second, 1500.0, "division");
        put (second, 2000.0, "barline");
        put (second, 4000.0, "barline");
        second.voices[0].chords[2].flags = maket::flagLocked;
        ok = ok && musical::setTempo (second, bars::layout (second).bars[0].marker, "1/8 120", moved).wasOk()
                && barMarkers (second) == "0 timesig 4 4, 800 division, 1800 division, 3000 division, 4000 barline, 6000 barline"
                && onsets (second) == "1800 2500 4000" && moved.lockedChords == 1 && musical::placeText (bars::layout (second), 1800.0) == "bar 1, beat 3";

        // The bar of the last bar line takes its tempo from the bar before it (bach's rule): it is kept as it was.
        Roll open = rollOf ({ { 0.0, 500.0 }, { 2500.0, 1000.0 } });
        put (open, 0.0, "timesig", "4 4");
        put (open, 2000.0, "barline");
        ok = ok && musical::setTempo (open, bars::layout (open).bars[0].marker, "60", moved).wasOk() && onsets (open) == "0 4500"
                && barMarkers (open) == "0 timesig 4 4, 4000 barline, 4000 tempo 1/4 120" && near (bars::layout (open).bars[1].length(), 2000.0)
                && musical::placeText (bars::layout (open), 4500.0) == "bar 2, beat 2";
        // A tempo marker at the bar's own bar line, as the quantizer writes one for every bar, says the new tempo afterwards.
        Roll marked = rollOf ({ { 0.0, 500.0 }, { 2500.0, 500.0 } });
        put (marked, 0.0, "timesig", "4 4");
        put (marked, 0.0, "tempo", "1/4 120");
        put (marked, 2000.0, "barline");
        put (marked, 2000.0, "tempo", "1/4 120");
        put (marked, 4000.0, "barline");
        ok = ok && musical::setTempo (marked, bars::layout (marked).bars[0].marker, "90", moved).wasOk()
                && barMarkers (marked) == "0 timesig 4 4, 0 tempo 1/4 90, 2667 barline, 2667 tempo 1/4 120, 4667 barline" && near (roll.voices[0].chords[0].onset, 0.0);
        const auto last = musical::setTempo (open, bars::layout (open).bars[1].marker, "60", moved), bad = musical::setTempo (open, bars::layout (open).bars[0].marker, "fast", moved);
        ok = ok && last.failed() && last.getErrorMessage().contains ("No bar line follows") && bad.failed() && musical::setTempo (open, 99, "60", moved).failed() && onsets (open) == "0 4500";
        checkRow (ok, "The tempo of a bar, with its notes: the first of three bars goes from a quarter = 120 to 60 and lasts 4000 ms instead of 2000. Its notes stand where they stood in the bar (the one at 500 ms now at 1000), "
                      "a note that ends in the next bar ends at the same place there, and everything after the bar, bar lines and markers too, is 2000 ms later; the other bars keep their tempo. "
                      "Division markers in the bar are spread with it, a locked chord stays and is counted, the bar of the last bar line keeps its own tempo (a tempo marker says it), and a tempo marker at the bar's own bar line says the new tempo");
    }

    // --- Re-barring as it sounds ---
    {
        Roll roll = rollOf ({ { 0.0, 500.0 }, { 750.0, 250.0 }, { 1500.0, 500.0 }, { 2000.0, 750.0 }, { 2750.0, 375.0 }, { 3500.0, 1500.0 }, { 5000.0, 1000.0 }, { 6500.0, 500.0 }, { 8000.0, 1000.0 } });
        threeBars (roll);
        const int rehearsal = markers::add (roll, 4250.0);
        juce::ignoreUnused (rehearsal);
        const auto before = wholesOf (roll);
        const auto onsetsBefore = onsets (roll), endsBefore = ends (roll);
        musical::Rebar how;
        bool ok = musical::parseMetres ("3/4", how.metres).wasOk();
        musical::RebarFacts facts;
        const auto done = musical::rebar (roll, how, facts);
        ok = ok && done.wasOk() && onsets (roll) == onsetsBefore && ends (roll) == endsBefore && sameWholes (before, wholesOf (roll)) && facts.moved.notes == 0 && facts.moved.largestMs < 1.0e-9;
        ok = ok && drawnBars (roll) == "3/4 0-1500, 3/4 1500-3500, 3/4 3500-6000, 3/4 6000-9000" && facts.barsBefore == 3 && facts.barsAfter == 4 && facts.barsWithDivisions == 2 && facts.toEnd && facts.lastMetre.isEmpty();
        ok = ok && barMarkers (roll) == "0 timesig 3 4, 1500 barline, 2000 division, 2750 division, 3500 barline, 4250 division, 5000 division, 6000 barline, 9000 barline";
        const auto layout = bars::layout (roll);
        ok = ok && musical::placeText (layout, 2750.0) == "bar 2, beat 3" && musical::placeText (layout, 5000.0) == "bar 3, beat 3" && musical::placeText (layout, 6500.0) == "bar 4, beat 1 + 1/8";
        // The marker that was no part of the bars stands where it stood.
        bool there = false;
        for (const auto& marker : roll.markers) there = there || (marker.role != "division" && marker.role != "barline" && marker.role != "timesig" && near (marker.position, 4250.0));
        ok = ok && there && facts.remark().startsWith ("Re-barred: the 3 bars are now 4 bars of 3/4. The notes keep their note values and their times. 2 bars have division markers");
        // The quantizer finds every note where it was, and the same lengths.
        quantize::Settings settings;
        quantize::Result result;
        ok = ok && quantize::quantize (roll, settings, result).wasOk() && result.facts.measures >= 4 && result.facts.maxShiftMs < 0.01;
        checkRow (ok, "Re-bar, as it sounds: three bars of 4/4 at a quarter = 120, 80 and 60 become four bars of 3/4. No note moves and every note keeps its note value: the new bar lines stand where the music reaches them (1500, 3500 and 6000 ms). "
                      "The two bars that an old tempo change falls into have division markers at their beats, so that each beat keeps its own time; the old bar lines are gone, and a marker that was no part of the bars stays. "
                      "The quantizer finds every note on its place (largest shift under 0.01 ms)");
    }

    // --- What is left at the end, a row of time signatures, bars in groups ---
    {
        Roll roll = rollOf ({ { 0.0, 500.0 }, { 2500.0, 500.0 }, { 3500.0, 500.0 } });
        put (roll, 0.0, "timesig", "4 4");
        put (roll, 2000.0, "barline");
        put (roll, 4000.0, "barline");
        const auto before = wholesOf (roll);
        musical::Rebar how;
        musical::parseMetres ("3/4", how.metres);
        musical::RebarFacts facts;
        bool ok = musical::rebar (roll, how, facts).wasOk() && drawnBars (roll) == "3/4 0-1500, 3/4 1500-3000, 2/4 3000-4000" && facts.lastMetre == "2/4"
                  && barMarkers (roll) == "0 timesig 3 4, 1500 barline, 3000 timesig 2 4, 4000 barline" && sameWholes (before, wholesOf (roll)) && facts.remark().contains ("the last one 2/4, what was left");

        // A row in turn: five bars of 2/4 into 3/4 and 2/4.
        Roll turns = rollOf ({ { 0.0, 5000.0 } });
        put (turns, 0.0, "timesig", "2 4");
        for (int k = 1; k <= 5; ++k) put (turns, 1000.0 * k, "barline");
        ok = ok && musical::parseMetres ("3/4 2/4", how.metres).wasOk() && musical::rebar (turns, how, facts).wasOk()
                && drawnBars (turns) == "3/4 0-1500, 2/4 1500-2500, 3/4 2500-4000, 2/4 4000-5000" && facts.metres == "3/4, 2/4 in turn"
                && barMarkers (turns) == "0 timesig 3 4, 1500 timesig 2 4, 2500 timesig 3 4, 4000 timesig 2 4, 5000 barline";
        // The same row once, its last signature going on.
        Roll once = rollOf ({ { 0.0, 5000.0 } });
        put (once, 0.0, "timesig", "2 4");
        for (int k = 1; k <= 5; ++k) put (once, 1000.0 * k, "barline");
        how.repeat = false;
        ok = ok && musical::rebar (once, how, facts).wasOk() && drawnBars (once) == "3/4 0-1500, 2/4 1500-2500, 2/4 2500-3500, 2/4 3500-4500, 1/4 4500-5000" && facts.metres == "3/4, then 2/4";
        how.repeat = true;

        // 6/8 out of 3/4 at one tempo: beats of a dotted quarter, no markers needed.
        Roll six = rollOf ({ { 0.0, 250.0 }, { 750.0, 250.0 }, { 2250.0, 750.0 } });
        put (six, 0.0, "timesig", "3 4");
        put (six, 1500.0, "barline");
        put (six, 3000.0, "barline");
        ok = ok && musical::parseMetres ("6/8", how.metres).wasOk() && musical::rebar (six, how, facts).wasOk() && facts.barsWithDivisions == 0
                && barMarkers (six) == "0 timesig 6 8, 1500 barline, 3000 barline" && musical::placeText (bars::layout (six), 750.0) == "bar 1, beat 2" && onsets (six) == "0 750 2250";

        // 5/8 over a change of tempo: the beats are 3 + 2 eighths, so every eighth gets its marker, as bach reads groups.
        Roll five = rollOf ({ { 0.0, 250.0 }, { 1250.0, 250.0 }, { 2000.0, 500.0 }, { 2500.0, 500.0 } });
        put (five, 0.0, "timesig", "4 4");
        put (five, 2000.0, "timesig", "1 4");
        put (five, 3000.0, "barline");
        const auto fiveBefore = wholesOf (five);
        ok = ok && musical::parseMetres ("5/8", how.metres).wasOk() && musical::rebar (five, how, facts).wasOk() && facts.barsWithDivisions == 1 && onsets (five) == "0 1250 2000 2500"
                && barMarkers (five) == "0 timesig 5 8, 1250 barline, 1500 subdivision, 1750 subdivision, 2000 division, 2500 subdivision, 3000 barline" && sameWholes (fiveBefore, wholesOf (five));
        const auto fiveLayout = bars::layout (five);
        ok = ok && fiveLayout.bars.size() >= 2 && fiveLayout.bars[1].beats.size() == 2 && near (fiveLayout.bars[1].beats[1].ms, 2000.0) && fiveLayout.bars[1].beats[0].length.text() == "3/8"
                && musical::placeText (fiveLayout, 2500.0) == "bar 2, beat 2 + 1/8";
        checkRow (ok, "Re-bar, what does not come out even: two bars of 4/4 into 3/4 give 3/4, 3/4 and a last bar of 2/4, and the report says so. A row of signatures (\"3/4 2/4\") is taken in turn, or once with its last one going on. "
                      "3/4 into 6/8 at one tempo needs no markers in the bars. 5/8 over a change of tempo gets a marker at every eighth, so that its beats of three and two eighths are read as bach reads them");
    }

    // --- A passage, and the bars after it ---
    {
        Roll roll = rollOf ({ { 0.0, 500.0 }, { 1500.0, 500.0 }, { 2750.0, 750.0 }, { 5000.0, 1000.0 }, { 8000.0, 1000.0 } });
        threeBars (roll);
        const auto before = wholesOf (roll);
        musical::Rebar how;
        musical::parseMetres ("3/4", how.metres);
        bool ok = musical::parseBarRange ("1-2", how.fromBar, how.toBar).wasOk() && how.fromBar == 1 && how.toBar == 2;
        musical::RebarFacts facts;
        ok = ok && musical::rebar (roll, how, facts).wasOk() && ! facts.toEnd && facts.firstBar == 1 && facts.lastBar == 2 && facts.barsAfter == 3 && facts.lastMetre == "2/4"
                && drawnBars (roll) == "3/4 0-1500, 3/4 1500-3500, 2/4 3500-5000, 4/4 5000-9000" && sameWholes (before, wholesOf (roll))
                && barMarkers (roll) == "0 timesig 3 4, 1500 barline, 2000 division, 2750 division, 3500 timesig 2 4, 5000 timesig 4 4, 9000 barline"
                && facts.remark().startsWith ("Re-barred: bars 1 to 2 are now 3 bars of 3/4 (the last one 2/4, what was left).");

        // A passage in the middle: the bars before it and after it stay as they are.
        Roll middle = rollOf ({ { 0.0, 9000.0 } });
        threeBars (middle);
        musical::parseMetres ("2/4", how.metres);
        ok = ok && musical::parseBarRange ("2", how.fromBar, how.toBar).wasOk() && musical::rebar (middle, how, facts).wasOk()
                && drawnBars (middle) == "4/4 0-2000, 2/4 2000-3500, 2/4 3500-5000, 4/4 5000-9000" && facts.firstBar == 2 && facts.lastBar == 2 && facts.barsBefore == 1;

        int from = 0, to = 0;
        ok = ok && musical::parseBarRange ("all", from, to).wasOk() && from == 1 && to == 0 && musical::parseBarRange ("", from, to).wasOk() && from == 1 && to == 0
                && musical::parseBarRange ("5-12", from, to).wasOk() && from == 5 && to == 12 && musical::parseBarRange ("bars 5 to 12", from, to).wasOk() && from == 5 && to == 12
                && musical::parseBarRange ("5-", from, to).wasOk() && from == 5 && to == 0 && musical::parseBarRange ("7", from, to).wasOk() && from == 7 && to == 7
                && musical::parseBarRange ("12-5", from, to).failed() && musical::parseBarRange ("soon", from, to).failed() && musical::parseBarRange ("0", from, to).failed();
        std::vector<bars::Metre> metres;
        ok = ok && musical::parseMetres ("3/4, 2+3/8", metres).wasOk() && metres.size() == 2 && metres[1].groups == std::vector<int> ({ 2, 3 }) && metres[1].lower == 8
                && musical::parseMetres ("3/5", metres).failed() && musical::parseMetres ("3", metres).failed() && musical::parseMetres ("", metres).failed() && metres.size() == 2;
        how.fromBar = 9;
        how.toBar = 0;
        const auto none = musical::rebar (middle, how, facts);
        ok = ok && none.failed() && none.getErrorMessage().contains ("no bar 9");
        checkRow (ok, "Re-bar, a passage: bars 1 to 2 of three become two bars of 3/4 and one of 2/4, and the bar after them keeps its 4/4 (its bar line now says so); a single bar in the middle is re-barred with the bars around it untouched. "
                      "The bars are typed as \"all\", \"5-12\", \"5-\" or one number, the signatures as \"3/4\" or \"2+3/8\"; what cannot be read is refused with a reason");
    }

    // --- Re-bar under a new tempo: the notes keep their values and move ---
    {
        Roll roll = rollOf ({ { 0.0, 500.0 }, { 1500.0, 1250.0 }, { 2750.0, 750.0 }, { 5000.0, 1000.0 }, { 8000.0, 1000.0 } });
        threeBars (roll);
        const int cue = markers::add (roll, 6000.0);
        juce::ignoreUnused (cue);
        const auto before = wholesOf (roll);
        musical::Rebar how;
        how.tempo = musical::Rebar::Tempo::notesMove;
        how.perMinute = 60.0;
        musical::parseBarRange ("1-2", how.fromBar, how.toBar);
        musical::RebarFacts facts;
        // Eight quarters at 60: 8000 ms where there were 5000.
        bool ok = musical::rebar (roll, how, facts).wasOk() && onsets (roll) == "0 3000 5000 8000 11000" && ends (roll) == "1000 5000 6000 9000 12000" && near (facts.moved.afterMs, 3000.0)
                  && barMarkers (roll) == "0 timesig 4 4, 0 tempo 1/4 60, 4000 barline, 8000 barline, 12000 barline" && sameWholes (before, wholesOf (roll)) && facts.tempoText == "1/4 = 60";
        bool cueThere = false;
        for (const auto& marker : roll.markers) cueThere = cueThere || (marker.role != "barline" && marker.role != "timesig" && marker.role != "tempo" && near (marker.position, 9000.0));
        ok = ok && cueThere && facts.remark().contains ("what follows went 3000 ms later");

        // All of it, in 3/4 at a dotted half = 30 (a quarter = 90).
        Roll all = rollOf ({ { 0.0, 500.0 }, { 1500.0, 1000.0 }, { 2750.0, 750.0 }, { 5000.0, 1000.0 }, { 8000.0, 1000.0 } });
        threeBars (all);
        const auto allBefore = wholesOf (all);
        musical::Rebar second;
        second.tempo = musical::Rebar::Tempo::notesMove;
        musical::parseMetres ("3/4", second.metres);
        ok = ok && bars::parseTempo ("3/4 30", bars::Figure(), second.figure, second.perMinute).wasOk() && musical::rebar (all, second, facts).wasOk()
                && drawnBars (all) == "3/4 0-2000, 3/4 2000-4000, 3/4 4000-6000, 3/4 6000-8000" && sameWholes (allBefore, wholesOf (all))
                && onsets (all, 1) == "0.0 2000.0 3333.3 5333.3 7333.3" && barMarkers (all).startsWith ("0 timesig 3 4, 0 tempo 3/4 30, 2000 barline");
        // A locked chord stays, and is counted.
        Roll locked = rollOf ({ { 0.0, 500.0 }, { 1000.0, 500.0 } });
        put (locked, 0.0, "timesig", "4 4");
        put (locked, 2000.0, "barline");
        locked.voices[0].chords[1].flags = maket::flagLocked;
        musical::Rebar third;
        third.tempo = musical::Rebar::Tempo::notesMove;
        ok = ok && musical::rebar (locked, third, facts).wasOk() && onsets (locked) == "0 1000" && facts.moved.lockedChords == 1 && facts.remark().contains ("1 locked chord stayed where it was");
        // No bars: nothing to keep.
        Roll bare = rollOf ({ { 0.0, 500.0 } });
        const auto none = musical::rebar (bare, third, facts);
        ok = ok && none.failed() && none.getErrorMessage().contains ("no bars yet");
        checkRow (ok, "Re-bar under a new tempo, the notes keeping their note values: bars 1 to 2 (5000 ms at 120 and 80) become two bars of 4/4 at a quarter = 60, 8000 ms long. Each note stands at its old place in the music "
                      "(the one on the fourth quarter at 3000 ms), the third bar with its notes and a marker in it are 3000 ms later, and a tempo marker says the new tempo. A tempo in another note value (3/4 = 30) reads the same way; "
                      "a locked chord stays and is counted; a roll without bars is refused with the way out named");
    }

    // --- Re-bar under a new tempo: the notes stay where they sound ---
    {
        Roll bare = rollOf ({ { 120.0, 400.0 }, { 2210.0, 300.0 }, { 5100.0, 2200.0 } });
        musical::Rebar how;
        how.tempo = musical::Rebar::Tempo::notesStay;
        how.perMinute = 120.0;
        musical::RebarFacts facts;
        bool ok = musical::rebar (bare, how, facts).wasOk() && onsets (bare) == "120 2210 5100" && ! facts.hadBars && facts.barsAfter == 4
                  && barMarkers (bare) == "0 timesig 4 4, 0 tempo 1/4 120, 2000 barline, 4000 barline, 6000 barline, 8000 barline" && facts.remark().startsWith ("Drawn: 4 bars of 4/4, at 1/4 = 120.")
                  && facts.remark().contains ("quantize");

        // Over bars that are there: the passage keeps its ends, and its last bar takes the signature that fits the time left.
        Roll roll = rollOf ({ { 0.0, 500.0 }, { 2750.0, 750.0 }, { 5000.0, 4000.0 } });
        threeBars (roll);
        musical::parseBarRange ("2", how.fromBar, how.toBar);
        ok = ok && musical::rebar (roll, how, facts).wasOk() && onsets (roll) == "0 2750 5000" && facts.lastMetre == "2/4"
                && drawnBars (roll) == "4/4 0-2000, 4/4 2000-4000, 2/4 4000-5000, 4/4 5000-9000"
                && barMarkers (roll) == "0 timesig 4 4, 2000 barline, 2000 tempo 1/4 120, 4000 timesig 2 4, 5000 timesig 4 4, 9000 barline";
        // From a bar to the end.
        Roll tail = rollOf ({ { 0.0, 500.0 }, { 2750.0, 750.0 }, { 5000.0, 4000.0 } });
        threeBars (tail);
        musical::Rebar rest;
        rest.tempo = musical::Rebar::Tempo::notesStay;
        musical::parseMetres ("3/4", rest.metres);
        rest.perMinute = 90.0;
        musical::parseBarRange ("2-", rest.fromBar, rest.toBar);
        ok = ok && musical::rebar (tail, rest, facts).wasOk() && onsets (tail) == "0 2750 5000" && facts.toEnd
                && drawnBars (tail) == "4/4 0-2000, 3/4 2000-4000, 3/4 4000-6000, 3/4 6000-8000, 3/4 8000-10000";
        checkRow (ok, "Re-bar under a new tempo, the notes staying where they sound: a roll without bars gets bars of 4/4 at a quarter = 120 from its start to past its last note, with a time signature, a tempo marker and a closing bar line, "
                      "and no note moves. Over a passage of bars that are there, the passage keeps its ends: its last bar takes the signature that fits the time left (2/4), and the bar after it keeps its own. "
                      "The report says that the notes have other note values now");
    }

    // --- A move along the beats: what the arrows and a drag do in musical time ---
    {
        Roll roll = rollOf ({ { 1500.0, 500.0 }, { 1750.0, 250.0 }, { 2750.0, 750.0 }, { 4250.0, 375.0 } });
        threeBars (roll);
        const auto map = musical::mapOf (bars::layout (roll));
        const auto by = [&map] (double wholes) { return [&map, wholes] (double ms) { return map.msAt (map.wholesAt (ms) + wholes); }; };
        const auto before = wholesOf (roll);
        RollSelection chosen;
        chosen.notes.insert ({ 0, 0, 0 });
        chosen.notes.insert ({ 0, 1, 0 });
        chosen.notes.insert ({ 0, 2, 0 });
        bool ok = near (edit::firstOnset (roll, chosen), 1500.0) && near (edit::firstOnset (roll, RollSelection()), -1.0);
        // A quarter later: the first two cross from the bar at 120 into the bar at 80, where a quarter lasts 750 ms.
        ok = ok && edit::retime (roll, chosen, by (0.25)) && onsets (roll, 1) == "2000.0 2375.0 3500.0 4250.0" && ends (roll, 1) == "2750.0 2750.0 4250.0 4625.0";
        const auto after = wholesOf (roll);
        for (size_t i = 0; i < 3; ++i) ok = ok && near (after[i] - before[i], 0.25, 1.0e-9);
        ok = ok && near (after[3], before[3], 1.0e-9);
        // And back: every note is where it was, to the last digit that matters.
        ok = ok && edit::retime (roll, chosen, by (-0.25)) && onsets (roll, 1) == "1500.0 1750.0 2750.0 4250.0" && ends (roll, 1) == "2000.0 2000.0 3500.0 4625.0";
        // The ends alone, a sixteenth longer and two sixteenths shorter; an end never comes before its onset.
        RollSelection one;
        one.notes.insert ({ 0, 1, 0 });
        ok = ok && edit::retimeEnds (roll, one, by (1.0 / 16.0), false) && ends (roll, 1) == "2000.0 2187.5 3500.0 4625.0"       // (over the bar line: a sixteenth at 80 is 187.5 ms)
                && edit::retimeEnds (roll, one, by (-2.0 / 16.0), false) && ends (roll, 1) == "2000.0 1875.0 3500.0 4625.0"
                && ! edit::retimeEnds (roll, one, by (-2.0 / 16.0), false) && ends (roll, 1) == "2000.0 1875.0 3500.0 4625.0";
        // What is locked stays; nothing goes before the start.
        roll.voices[0].chords[0].flags = maket::flagLocked;
        ok = ok && edit::retime (roll, chosen, by (-0.75)) && onsets (roll, 1) == "250.0 1000.0 1500.0 4250.0" && near (edit::firstOnset (roll, chosen), 250.0);
        ok = ok && edit::retime (roll, chosen, by (-1.0)) && near (roll.voices[0].chords[0].onset, 0.0);
        checkRow (ok, "A move along the beats, as the arrows and a drag make it in musical time: three notes go a quarter later, two of them over the bar line from the bar at 120 into the bar at 80. "
                      "Each stands a quarter further in the music and keeps its note value, so the eighth that lasted 250 ms now lasts 375; moved back, every note is where it was. "
                      "An end alone goes a sixteenth further (187.5 ms where the tempo is 80) and never before its onset. A locked chord stays, and nothing goes before the start of the roll");
    }

    // --- Kept: the note values of the beat grid as a setting, and a snippet's musical time in its project ---
    {
        maket::Settings settings (work.getChildFile ("settings 11e.json"));
        bool ok = settings.get ("beatUnits") == "1/16 1/12" && settings.set ("beatUnits", "1/8, 1/12  1/8").wasOk() && settings.get ("beatUnits") == "1/8 1/12"
                  && settings.set ("beatUnits", "sixteenths").failed() && settings.set ("beatUnits", "").failed() && settings.set ("beatUnits", "3/2").failed() && settings.get ("beatUnits") == "1/8 1/12";
        settings.save();
        maket::Settings again (work.getChildFile ("settings 11e.json"));
        again.load();
        ok = ok && again.get ("beatUnits") == "1/8 1/12";

        const auto folder = work.getChildFile ("project 11e");
        folder.deleteRecursively();
        maket::Project project;
        juce::String linear, quantized;
        Roll roll = rollOf ({ { 0.0, 500.0 }, { 520.0, 480.0 }, { 2760.0, 700.0 }, { 5000.0, 2000.0 } });
        threeBars (roll);
        ok = ok && maket::Project::create (folder, 48000.0, 442.0, project).wasOk() && project.addRoll ("phrase", roll, linear).wasOk() && project.addRoll ("phrase (quantized)", roll, quantized).wasOk();
        ok = ok && ! project.find (quantized)->musical && project.find (quantized)->quantizedFrom.isEmpty()
                && project.setMusicalTime (quantized, true).wasOk() && project.setQuantizedFrom (quantized, linear).wasOk() && project.setMusicalTime ("nothing", true).failed();
        maket::Project opened;
        juce::StringArray said;
        ok = ok && maket::Project::open (folder, opened, said).wasOk() && opened.find (quantized) != nullptr && opened.find (quantized)->musical && opened.find (quantized)->quantizedFrom == linear
                && opened.find (linear) != nullptr && ! opened.find (linear)->musical && opened.find (linear)->quantizedFrom.isEmpty();
        // Saving its notes or giving it another name leaves both as they are; switched off, it is off the next time too.
        ok = ok && opened.saveRoll (quantized, roll).wasOk() && opened.rename (quantized, "phrase in bars").wasOk() && opened.find (quantized)->musical && opened.find (quantized)->quantizedFrom == linear
                && opened.setMusicalTime (quantized, false).wasOk();
        maket::Project third;
        ok = ok && maket::Project::open (folder, third, said).wasOk() && ! third.find (quantized)->musical && third.find (quantized)->quantizedFrom == linear && third.find (quantized)->name == "phrase in bars";
        checkRow (ok, "Kept: the note values of the beat grid are a setting (\"1/16 1/12\" until it is changed; what is no list of note values is refused), "
                      "and a project keeps with each snippet whether it is in musical time and which snippet it was quantized from. Opened again both are there; "
                      "saving the notes or renaming the snippet leaves them, and musical time switched off stays off");
    }

    // --- A roll to try this stage on ---
    {
        const double t = 1000.0 / 3.0;
        const std::vector<std::pair<double, double>> onTheGrid { { 0.0, 250.0 }, { 250.0, 125.0 }, { 375.0, 125.0 }, { 500.0, 500.0 }, { 1000.0, t }, { 1000.0 + t, t }, { 1000.0 + 2.0 * t, t },
                                                                 { 2000.0, 750.0 }, { 2750.0, 375.0 }, { 3125.0, 375.0 }, { 3500.0, 1500.0 }, { 5000.0, 1000.0 }, { 6000.0, 500.0 }, { 6500.0, 500.0 }, { 7000.0, 2000.0 } };
        const std::vector<std::pair<double, double>> besideIt { { 40.0, 400.0 }, { 2260.0, 300.0 }, { 5410.0, 700.0 } };
        // As bach writes a roll, with its clefs and the names of its voices.
        juce::String text = "roll [ clefs G F ] [ voicenames grid beside ] [ markers [ 0. [ ] timesig [ 4 4 ] ] [ 2000. [ ] barline ] [ 5000. [ ] barline ] [ 9000. [ ] barline ] ]";
        int step = 0;
        text << " [";
        for (const auto& [onset, length] : onTheGrid) text << " [ " << juce::String (onset, 6) << " [ " << juce::String (6000 + 100 * (step++ % 12)) << ". " << juce::String (length, 6) << " 100 0 ] 0 ]";
        text << " 0 ] [";
        for (const auto& [onset, length] : besideIt) text << " [ " << juce::String (onset, 1) << " [ " << juce::String (4800 + 200 * (step++ % 3)) << ". " << juce::String (length, 1) << " 100 0 ] 0 ]";
        text << " 0 ]";
        Roll roll;
        const auto out = temp.getChildFile ("written by Maket").getChildFile ("Musical time of 11e by Maket.txt");
        out.getParentDirectory().createDirectory();
        Roll back;
        int drawn = 0;
        bool ok = readRoll (text, roll) && maket::writeBachRollFile (out, roll).wasOk() && readRoll (out.loadFileAsString(), back) && back.numNotes() == 18 && back.voices.size() == 2
                  && back.voices[0].name == "grid" && back.voices[1].name == "beside";
        for (const auto& bar : bars::layout (back).bars) drawn += bar.kind == bars::Bar::Kind::drawn ? 1 : 0;
        ok = ok && drawn == 3;
        // On a grid of sixteenths and triplet eighths the first voice is on its lines, the second is not.
        std::vector<quantize::Rational> units;
        musical::parseUnits ("1/16 1/12", units);
        edit::TimeGrid grid;
        grid.lines = musical::gridLines (bars::layout (back), units);
        int onGrid = 0, off = 0;
        if (ok)
        {
            for (const auto& chord : back.voices[0].chords) onGrid += std::abs (grid.snap (chord.onset) - chord.onset) < 0.01 ? 1 : 0;
            for (const auto& chord : back.voices[1].chords) off += std::abs (grid.snap (chord.onset) - chord.onset) > 0.5 ? 1 : 0;
        }
        checkRow (ok && onGrid == 15 && off == 3, "A roll to try this stage on is written to `Temp/written by Maket/Musical time of 11e by Maket.txt`: three bars of 4/4 at a quarter = 120, 80 and 60, "
                                                  "a voice of sixteenths, eighths and triplets on the beat grid and a voice of three notes beside it. Read back, its bars and its 18 notes are there, "
                                                  "15 of them on a grid of 1/16 and 1/12 and 3 beside it");
    }

    // --- One of Joost's examples: quantized, re-barred, written as MusicXML ---
    {
        const auto folder = temp.getChildFile ("quantise examples");
        auto files = folder.isDirectory() ? folder.findChildFiles (juce::File::findFiles, false, "*.txt") : juce::Array<juce::File>();
        files.sort();
        int done = 0;
        bool ok = true;
        juce::StringArray told;
        for (const auto& file : files)
        {
            const auto name = file.getFileNameWithoutExtension();
            if (name.length() < 3 || name[1] != 'r') continue;
            Roll theirs, quantized;
            if (! readRoll (file.loadFileAsString(), theirs)) continue;
            quantize::Settings settings;
            quantize::Result first, second;
            juce::StringArray remarks;
            if (quantize::quantize (theirs, settings, first).failed() || quantize::asRoll (theirs, first, quantized, remarks).failed()) { ok = false; told.add ("`" + name.substring (0, 2) + "` not quantized"); continue; }
            const auto before = wholesOf (quantized);
            const int barsBefore = bars::layout (quantized).numDrawn();
            musical::Rebar how;
            musical::parseMetres ("3/4", how.metres);
            musical::RebarFacts facts;
            const auto rebarred = musical::rebar (quantized, how, facts);
            if (rebarred.failed()) { ok = false; told.add ("`" + name.substring (0, 2) + "` " + rebarred.getErrorMessage()); continue; }
            const auto after = wholesOf (quantized);
            double worst = 0.0;
            for (size_t i = 0; i < before.size() && i < after.size(); ++i) worst = std::max (worst, std::abs (after[i] - before[i]));
            const bool again = quantize::quantize (quantized, settings, second).wasOk();
            Roll back;
            const auto target = work.getChildFile ("rebarred " + name.substring (0, 2) + ".musicxml");
            const bool written = again && musicxml::writeFile (quantized, second, target).wasOk() && musicxml::readFile (target, back, remarks).wasOk();
            ++done;
            ok = ok && again && written && before.size() == after.size() && worst < 1.0e-6 && second.facts.deletedNotes == 0 && second.facts.mergedNotes == 0;
            told.add ("`" + name.substring (0, 2) + "` " + juce::String (barsBefore) + " bars into " + juce::String (facts.barsAfter) + " of 3/4"
                      + (facts.lastMetre.isNotEmpty() ? " (the last " + facts.lastMetre + ")" : juce::String())
                      + ", " + juce::String (facts.barsWithDivisions) + " with division markers, largest shift " + juce::String (facts.moved.largestMs, 2) + " ms, "
                      + juce::String (quantized.numNotes()) + " notes, " + juce::String (back.numNotes()) + " read back from the MusicXML");
        }
        checkRow (ok && (done == 5 || done == 0),
                  done == 0 ? juce::String ("Joost's examples are not in `Temp/quantise examples`; nothing was re-barred")
                            : "Joost's five examples, each quantized, turned into a roll on its grid, re-barred into 3/4 as it sounds, quantized again and written as MusicXML (read back as a check). "
                              "In every one each note keeps its place in the music to a millionth of a whole note, and the second quantizing loses none: " + told.joinIntoString ("; "));
    }

    line();
}
