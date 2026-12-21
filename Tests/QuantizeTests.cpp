// QuantizeTests.cpp — stage 11b: the quantizer, first part; stage 11c: its second part.

#include <iostream>
#include <JuceHeader.h>

#include "TestReport.h"
#include "../Source/Formats/BachRoll.h"
#include "../Source/Formats/BachScore.h"
#include "../Source/Formats/LlllText.h"
#include "../Source/Model/Bars.h"
#include "../Source/Model/Quantize.h"

using namespace testreport;
using maket::Llll;
using maket::Roll;
namespace quantize = maket::quantize;

namespace
{
    bool readRoll (const juce::String& text, Roll& roll)
    {
        Llll list;
        juce::StringArray remarks;
        return maket::readLlllText (text, list).wasOk() && maket::readBachRoll (list, roll, remarks).wasOk();
    }

    /** "1/4 6000 | 1/8 6200~ | r1/8": the pieces of a measure, a tie as ~, a grace chord as g. */
    juce::String measureText (const Roll& roll, int voice, const quantize::Measure& measure)
    {
        juce::StringArray words;
        for (const auto& piece : measure.pieces)
        {
            juce::String word = piece.grace ? juce::String ("g") : piece.isRest() ? "r" + piece.length.text() : piece.length.text();
            for (const auto& s : piece.notes)
                word << " " << juce::roundToInt (roll.voices[(size_t) voice].chords[(size_t) s.chord].notes[(size_t) s.note].cents) << (s.tiedOn ? "~" : "");
            words.add (word);
        }
        return words.joinIntoString (" | ");
    }

    juce::String onsetsOf (const Roll& roll, int voice = 0)
    {
        juce::StringArray words;
        for (const auto& chord : roll.voices[(size_t) voice].chords)
            for (const auto& note : chord.notes)
                words.add (juce::String (juce::roundToInt (chord.onset)) + "/" + juce::String (juce::roundToInt (note.duration)));
        return words.joinIntoString (" ");
    }

    // One bar of 4/4 in 2000 ms (a quarter = 120), played a little beside the grid: a quarter, an eighth, three
    // triplet eighths, a quarter; then a second bar with one note held over its first two beats.
    const char* played =
        "roll [ markers [ 0. [ ] timesig [ 4 4 ] ] [ 2000. [ ] barline ] [ 4000. [ ] barline ] [ 700. [ a name ] none ] ] [ clefs G ] [ voicenames flute ] "
        "[ [ 10. [ 6000. 480. 100 0 ] 0 ] [ 510. [ 6200. 240. 90 0 ] 0 ] "
        "[ 1000. [ 6400. 160. 80 0 ] 0 ] [ 1170. [ 6500. 160. 80 0 ] 0 ] [ 1335. [ 6700. 165. 80 0 ] 0 ] [ 1500. [ 7200. 500. 100 0 ] 0 ] "
        "[ 1990. [ 7100. 1010. 100 [ slots [ 1 flz ] ] 0 ] 0 ] 0 ]";
}

void testQuantize (const juce::File& work, const juce::File& temp)
{
    juce::ignoreUnused (work);
    line ("## 57. The quantizer, first part (stage 11b)");
    line();
    line ("The notes of a roll are fitted into the bars its markers draw, by the method of bach.quantize as read from its code: every beat of a bar is a box, "
          "the voice is cut where something changes, and in each box all pieces become multiples of one smallest unit from the list. "
          "In the rows a measure is written as its pieces: `1/4 6000` a quarter with the pitch in cents, `r1/8` a rest, `~` a tie to the next piece, `g` a grace chord.");
    line();
    line ("| Check | Passed |");
    line ("|---|---|");

    Roll roll;
    const bool read = readRoll (played, roll);
    quantize::Settings settings;
    quantize::Result result;

    // --- The plain case ---
    {
        const bool done = read && quantize::quantize (roll, settings, result).wasOk() && result.voices.size() == 1 && result.voices[0].size() == 2;
        const auto first = done ? measureText (roll, 0, result.voices[0][0]) : juce::String();
        const auto second = done ? measureText (roll, 0, result.voices[0][1]) : juce::String();
        checkRow (done && first == "1/4 6000 | 1/8 6200 | r1/8 | 1/12 6400 | 1/12 6500 | 1/12 6700 | 1/4 7200" && second == "1/4 7100~ | 1/4 7100 | r1/4 | r1/4"
                      && std::abs (result.voices[0][0].tempo - 120.0) < 1.0e-9 && result.voices[0][0].metre.text() == "4/4",
                  "A bar of 4/4 that lasts 2000 ms, played a little beside the grid, with bach's own smallest units (`" + settings.unitsText() + "`): "
                  "measure 1 is `" + first + "`, measure 2 `" + second + "`. The tempo of the bar is worked out from its length (a quarter = 120). "
                  "The beat with three notes takes triplet eighths, the others stay plain: each beat has one unit, and more events in a beat call for the finer list");
        checkRow (done && result.facts.notes == 7 && result.facts.moved == 5 && result.facts.graceNotes == 0 && std::abs (result.facts.maxShiftMs - 10.0) < 0.01
                      && result.facts.remark().startsWith ("Quantized: 1 voice in 2 measures, 7 notes. 5 beginnings were moved, by "),
                  "What was done is told: \"" + result.facts.remark() + "\"");
    }

    // --- The edges of a beat, a tie over the bar line ---
    {
        const bool done = result.voices.size() == 1 && result.voices[0].size() == 2;
        // The note at 1990 begins 10 ms before the bar line: it is laid on the line and belongs to measure 2.
        const auto attacks = done ? quantize::attacksOf (result.voices[0]) : std::vector<quantize::Attack>();
        juce::StringArray places;
        for (const auto& a : attacks) places.add (juce::String (a.measure + 1) + ":" + a.place.text());
        checkRow (done && places.joinIntoString (" ") == "1:0 1:1/4 1:1/2 1:7/12 1:2/3 1:3/4 2:0",
                  "A note that begins or ends closer to the edge of a beat than a fifth of the smallest unit is laid on the edge (bach's box edge threshold): "
                  "the note played 10 ms before the bar line begins measure 2, and no sliver of it is left in measure 1. "
                  "A note that lasts over two beats is two pieces with a tie. The beginnings of the notes, as measure:place: " + places.joinIntoString (" "));
    }

    // --- As a bach.score, and back as a roll ---
    {
        const auto scoreList = result.voices.empty() ? Llll() : quantize::asScore (roll, result);
        const auto text = scoreList.toLine();
        Roll back;
        juce::StringArray remarks;
        const bool done = ! result.voices.empty() && quantize::asRoll (roll, result, back, remarks).wasOk() && back.voices.size() == 1;
        const auto onsets = done ? onsetsOf (back) : juce::String();
        bool slotKept = false, markerKept = false;
        if (done)
        {
            for (const auto& chord : back.voices[0].chords)
                for (const auto& note : chord.notes)
                    if (juce::roundToInt (note.cents) == 7100 && note.slot (1) != nullptr) slotKept = true;
            for (const auto& marker : back.markers)
                if (marker.nameAsText() == "a name" && std::abs (marker.position - 700.0) < 0.01) markerKept = true;
        }
        checkRow (done && text.contains ("[ [ 4 4 ] [ [ 1/4 120 ] ] ]") && text.contains ("[ 1/12 [ 6400.0 80 0 0 ] 0 ]") && text.contains ("[ -1/8 0 ]")
                      && text.contains ("[ 1/4 [ 7100.0 100 1 [ slots [ 1 flz ] ] 0 ] 0 ]")
                      && onsets == "0/500 500/250 1000/167 1167/167 1333/167 1500/500 2000/1000" && slotKept && markerKept
                      && back.voices[0].name == "flute" && maket::bars::layout (back).bars.size() >= 2,
                  "The result is written as a bach.score: measures with their time signature and tempo (`[ [ 4 4 ] [ [ 1/4 120 ] ] ]`), chords with their lengths as parts of a whole note, "
                  "rests, ties, and every note with its velocity, slots and breakpoints. Read back as a roll (stage 11a.1) the notes stand on the grid: " + onsets
                  + ". The voice's name and clef, the slots and the markers that are no bar markers are kept; the bars are markers again");
    }

    // --- The settings: the list of units ---
    {
        quantize::Settings s;
        const bool plain = s.setUnits ("1/8 1/12").wasOk() && ! s.dynamic && s.unitsText() == "1/8 1/12" && s.smallestUnit().text() == "1/12";
        const bool dynamic = s.setUnits ("dynamic (1/8 1/12) 10 (1/32 1/24)").wasOk() && s.dynamic && s.unitsText() == "dynamic [ 1/8 1/12 ] 10 [ 1/32 1/24 ]"
                             && s.unitsFor (8.0)[0].text() == "1/8" && s.unitsFor (10.0)[0].text() == "1/32" && s.smallestUnit().text() == "1/32";
        const auto bad = s.setUnits ("1/8 triplets");
        const auto open = s.setUnits ("dynamic [ 1/8 1/12 ] 10");
        checkRow (plain && dynamic && bad.failed() && bad.getErrorMessage().contains ("`triplets` is no smallest unit") && open.failed() && s.unitsText() == "dynamic [ 1/8 1/12 ] 10 [ 1/32 1/24 ]"
                      && quantize::Settings().unitsText() == "dynamic [ 1/16 1/12 ] 10 [ 1/16 1/24 ] 15 [ 1/32 1/24 ]",
                  "The smallest units are typed as in bach: a plain list (`1/8 1/12`), or `dynamic` with lists and the numbers of events for each whole note between them "
                  "(`dynamic [ 1/8 1/12 ] 10 [ 1/32 1/24 ]`: below 10 events the first list, else the second). Round and square brackets both read. "
                  "A wrong word is refused with a reason (\"" + bad.getErrorMessage() + "\") and changes nothing. What stands at the start is bach's own: `" + quantize::Settings().unitsText() + "`");
    }

    // --- Other units, the two ways of searching ---
    {
        quantize::Settings eighths;
        eighths.setUnits ("1/8");
        quantize::Result coarse;
        const bool done = read && quantize::quantize (roll, eighths, coarse).wasOk();
        const auto first = done ? measureText (roll, 0, coarse.voices[0][0]) : juce::String();
        // With eighths only, the three notes of the third beat cannot all have a length: one becomes a grace note.
        checkRow (done && first == "1/4 6000 | 1/8 6200 | r1/8 | 1/8 6400 | g 6500 | 1/8 6700 | 1/4 7200" && coarse.facts.graceNotes == 1 && coarse.facts.remark().contains ("1 note was too short for the grid and became a grace note."),
                  "With eighths as the only unit the beat of three notes has two lines for three notes: `" + first + "`. The note that gets no length is kept as a grace note before the next one, "
                  "and counted in the line of facts (stage 11c brings the other ways to treat such notes)");

        // Greedy and exhaustive differ where the first piece of a beat pulls towards a grid that suits the rest badly.
        Roll pulled;
        const bool readPulled = readRoll ("roll [ markers [ 0. [ ] timesig [ 1 4 ] ] [ 1000. [ ] barline ] ] "
                                          "[ [ 0. [ 6000. 340. 100 0 ] 0 ] [ 340. [ 6200. 160. 100 0 ] 0 ] [ 500. [ 6400. 250. 100 0 ] 0 ] [ 750. [ 6500. 250. 100 0 ] 0 ] 0 ]", pulled);
        quantize::Settings units;
        units.setUnits ("1/16 1/12");
        quantize::Result greedy, exhaustive;
        units.algorithm = quantize::Settings::Algorithm::greedy;
        const bool g = readPulled && quantize::quantize (pulled, units, greedy).wasOk();
        units.algorithm = quantize::Settings::Algorithm::exhaustive;
        const bool e = readPulled && quantize::quantize (pulled, units, exhaustive).wasOk();
        const auto greedyText = g ? measureText (pulled, 0, greedy.voices[0][0]) : juce::String();
        const auto exhaustiveText = e ? measureText (pulled, 0, exhaustive.voices[0][0]) : juce::String();
        checkRow (g && e && greedyText.startsWith ("1/12 6000") && exhaustiveText == "1/16 6000 | 1/16 6200 | 1/16 6400 | 1/16 6500",
                  "The two ways of searching, on a beat of 1000 ms whose first note lasts 340 ms (nearly a third) and whose other notes are plain sixteenths: "
                  "greedy stays with the unit that suits the first note best, the triplet (`" + greedyText + "`); exhaustive weighs the whole beat and takes sixteenths (`" + exhaustiveText + "`)");
    }

    // --- Refused with a reason ---
    {
        Roll noBars, noNotes;
        readRoll ("roll [ [ 0. [ 6000. 500. 100 0 ] 0 ] 0 ]", noBars);
        readRoll ("roll [ markers [ 0. [ ] timesig [ 4 4 ] ] ] [ 0 ]", noNotes);
        quantize::Result none;
        const auto a = quantize::quantize (noBars, settings, none);
        const auto b = quantize::quantize (noNotes, settings, none);
        checkRow (a.failed() && a.getErrorMessage().startsWith ("The roll has no bars yet.") && b.failed() && b.getErrorMessage() == "The roll has no note to quantize.",
                  "A roll without bars is not quantized, and says what to do: \"" + a.getErrorMessage() + "\"");
    }

    // --- Joost's examples beside bach's own scores ---
    {
        const auto folder = temp.getChildFile ("quantise examples");
        juce::StringArray told;
        int firstSame = -1, firstAll = 0;
        bool firstBars = true;
        auto files = folder.isDirectory() ? folder.findChildFiles (juce::File::findFiles, false, "*.txt") : juce::Array<juce::File>();
        files.sort();
        for (const auto& file : files)
        {
            const auto name = file.getFileNameWithoutExtension();
            if (name.length() < 3 || name[1] != 'r') continue;
            const auto scoreFile = folder.getChildFile (name.substring (0, 1) + "s" + name.substring (2) + ".txt");
            Roll theirs;
            Llll scoreList;
            if (! scoreFile.existsAsFile() || ! readRoll (file.loadFileAsString(), theirs) || maket::readLlllText (scoreFile.loadFileAsString(), scoreList).failed()) continue;
            juce::StringArray counts;
            for (const auto algorithm : { quantize::Settings::Algorithm::greedy, quantize::Settings::Algorithm::exhaustive })
            {
                quantize::Settings s;
                s.algorithm = algorithm;
                quantize::Result r;
                if (quantize::quantize (theirs, s, r).failed()) { counts.add ("not quantized"); continue; }
                int same = 0, all = 0, mine = 0;
                for (size_t v = 0; v < r.voices.size(); ++v)
                {
                    const auto a = quantize::attacksOf (r.voices[v]);
                    const auto b = quantize::attacksOfScore (scoreList, (int) v);
                    all += (int) b.size();
                    mine += (int) a.size();
                    for (const auto& x : b)
                        for (const auto& y : a)
                            if (x.measure == y.measure && x.place == y.place) { ++same; break; }
                }
                counts.add (juce::String (algorithm == quantize::Settings::Algorithm::greedy ? "greedy " : "exhaustive ") + juce::String (same) + " of " + juce::String (all)
                            + (mine != all ? " (Maket has " + juce::String (mine) + " beginnings)" : juce::String()));
                if (name.startsWith ("1r") && algorithm == quantize::Settings::Algorithm::exhaustive)
                {
                    firstSame = same;
                    firstAll = all;
                    firstBars = r.voices[0].size() >= 3 && std::abs (r.facts.leadMs - 2532.0) < 2.0;
                }
            }
            // Examples 2 and 4 (21 Dec): bach's score stands earlier and earlier against the bars. The trial that shows it:
            // the same roll with every note a little earlier (all times of the notes shortened, the bars left alone).
            juce::String earlier;
            if (name.startsWith ("2r") || name.startsWith ("4r"))
            {
                juce::StringArray trials;
                for (const double factor : { 0.998, 0.997 })
                {
                    Roll shifted = theirs;
                    for (auto& voice : shifted.voices)
                        for (auto& chord : voice.chords)
                        {
                            chord.onset *= factor;
                            for (auto& note : chord.notes) note.duration *= factor;
                        }
                    quantize::Settings s;
                    quantize::Result r;
                    if (quantize::quantize (shifted, s, r).failed()) continue;
                    int same = 0, all = 0;
                    for (size_t v = 0; v < r.voices.size(); ++v)
                    {
                        const auto a = quantize::attacksOf (r.voices[v]);
                        const auto b = quantize::attacksOfScore (scoreList, (int) v);
                        all += (int) b.size();
                        for (const auto& x : b)
                            for (const auto& y : a)
                                if (x.measure == y.measure && x.place == y.place) { ++same; break; }
                    }
                    trials.add (juce::String (same) + " of " + juce::String (all) + " with the notes " + juce::String ((1.0 - factor) * 100.0, 1) + " % earlier");
                }
                if (! trials.isEmpty()) earlier = "; greedy " + trials.joinIntoString (", ");
            }
            told.add ("`" + name.substring (0, 1) + "` (" + name.substring (5) + "): " + counts.joinIntoString (", ") + earlier);
        }
        checkRow (firstSame < 0 || (firstSame >= firstAll - 1 && firstBars),
                  firstSame < 0 ? juce::String ("Joost's examples are not in `Temp/quantise examples`; nothing was laid side by side")
                                : "Joost's examples, each roll quantized with bach's own smallest units and laid beside the score bach.quantize made of it: how many of the note beginnings "
                                  "of bach's score stand in the same measure at the same place in Maket's. " + told.joinIntoString (". ")
                                  + ". Example 1 is the one this stage is held to (all but one at most); its first measure begins 2532 ms before the roll, as in bach's score. "
                                    "Examples 2 and 4: bach's score stands earlier and earlier against the bars as the piece goes on (in example 2 some 30 ms in its fourth measure, "
                                    "100 to 200 ms in its thirteenth; Joost made the score again in bach on 20 Dec with bach's own settings and it came out the same). Maket lays each "
                                    "note on the line nearest to where it was played, so the two cannot agree there; the trials with the notes of the roll a little earlier show that "
                                    "this drift is what parts them");
    }
    line();
}


// --- Stage 11c ---------------------------------------------------------------------------

namespace
{
    /** A roll of one or more voices in bars of 4/4 that last 2000 ms (a quarter = 500 ms, a sixteenth = 125 ms).
        A voice is written as "onset duration cents, onset duration cents". */
    Roll rollOf (const juce::StringArray& voices, const juce::String& moreMarkers = {}, int bars = 1, double barMs = 2000.0)
    {
        juce::String text ("roll [ markers [ 0. [ ] timesig [ 4 4 ] ]");
        for (int b = 1; b <= bars; ++b) text << " [ " << juce::String (b * barMs, 3) << " [ ] barline ]";
        text << " " << moreMarkers << " ]";
        for (const auto& voice : voices)
        {
            text << " [";
            juce::StringArray notes;
            notes.addTokens (voice, ",", "");
            for (const auto& note : notes)
            {
                juce::StringArray w;
                w.addTokens (note.trim(), " ", "");
                if (w.size() < 3) continue;
                text << " [ " << w[0] << ". [ " << w[2] << ". " << w[1] << ". 100 0 ] 0 ]";
            }
            text << " 0 ]";
        }
        Roll roll;
        readRoll (text, roll);
        return roll;
    }

    juce::String firstMeasure (const Roll& roll, const quantize::Settings& settings, quantize::Facts* facts = nullptr, int voice = 0, int measure = 0)
    {
        quantize::Result r;
        if (quantize::quantize (roll, settings, r).failed() || (int) r.voices.size() <= voice || (int) r.voices[(size_t) voice].size() <= measure) return "not quantized";
        if (facts != nullptr) *facts = r.facts;
        return measureText (roll, voice, r.voices[(size_t) voice][(size_t) measure]);
    }

    juce::String tempiText (const quantize::Result& r)
    {
        juce::StringArray words;
        for (size_t m = 0; m < r.voices[0].size(); ++m)
            for (const auto& mark : r.voices[0][m].tempi)
                words.add (juce::String ((int) m + 1) + (mark.place.isZero() ? juce::String() : "+" + mark.place.text()) + ": " + mark.figure.text() + " = " + juce::String (mark.value));
        return words.joinIntoString (", ");
    }
}

void testQuantizeSecond (const juce::File& work, const juce::File& temp)
{
    using S = quantize::Settings;
    line ("## 58. The quantizer, second part (stage 11c)");
    line();
    line ("The rest of bach.quantize's settings, each by bach's own rule as read from its code: the search and its order, what happens to pieces too small for the grid, "
          "grace notes, voices kept together, and the tempi. The rolls of these rows have bars of 4/4 that last 2000 ms, so a quarter is 500 ms and a sixteenth 125 ms; "
          "a played length is written in ms.");
    line();
    line ("| Check | Passed |");
    line ("|---|---|");

    // --- The search ---
    {
        // First beat: 135, 195 and 170 ms. The first length is nearest to a sixteenth, the three together to triplets.
        const auto roll = rollOf ({ "0 135 6000, 135 195 6200, 330 170 6400, 500 1500 6500" });
        S s;
        s.setUnits ("1/16 1/12");
        const auto greedy = firstMeasure (roll, s);
        s.algorithm = S::Algorithm::exhaustive;
        const auto exhaustive = firstMeasure (roll, s);
        s.algorithm = S::Algorithm::exhaustiveGreedyFirst;
        const auto greedyFirst = firstMeasure (roll, s);
        checkRow (greedy.startsWith ("1/16 6000 | 1/8 6200 | 1/16 6400 |") && exhaustive.startsWith ("1/12 6000 | 1/12 6200 | 1/12 6400 |") && greedyFirst == exhaustive,
                  "The three searches of bach. A beat played as 135, 195 and 170 ms with the units `1/16 1/12`: *greedy* takes for the first piece what suits it best (a sixteenth, 125 ms) "
                  "and goes on from there, each next piece judged with the error left behind: `" + greedy.upToFirstOccurrenceOf (" | 1/4 6500", false, false) + "`. "
                  "*Exhaustive* walks through all ways and keeps the one whose lengths differ least from the played ones: `" + exhaustive.upToFirstOccurrenceOf (" | 1/4 6500", false, false)
                  + "`. *Exhaustive, greedy first* walks the same ways in greedy's order and ends with the same");
    }
    {
        // A beat of a note, a rest, a note, a note: 95, 95, 95 and 215 ms, on thirty-seconds (62.5 ms).
        const auto roll = rollOf ({ "0 95 6000, 190 95 6200, 285 215 6400, 500 1500 6500" });
        S s;
        s.setUnits ("1/32");
        const auto linear = firstMeasure (roll, s).upToFirstOccurrenceOf (" | 1/4 6500", false, false);
        s.priority = S::Priority::notesFirstDecreasing;
        const auto notesFirst = firstMeasure (roll, s).upToFirstOccurrenceOf (" | 1/4 6500", false, false);
        s.priority = S::Priority::backwards;
        const auto backwards = firstMeasure (roll, s).upToFirstOccurrenceOf (" | 1/4 6500", false, false);
        s.priority = S::Priority::restsFirstIncreasing;
        const auto restsFirst = firstMeasure (roll, s).upToFirstOccurrenceOf (" | 1/4 6500", false, false);
        checkRow (linear == "1/16 6000 | r1/32 | 1/16 6200 | 3/32 6400" && notesFirst == "1/16 6000 | r1/16 | 1/32 6200 | 3/32 6400" && backwards == linear && restsFirst != "not quantized",
                  "The order in which the pieces of a beat are taken (bach's quantization priority) decides which piece carries the error. A note, a rest, a note and a note of 95, 95, 95 and 215 ms "
                  "on thirty-seconds: *linear* `" + linear + "`; *notes first, decreasing* takes the longest note first and the rest last: `" + notesFirst + "`; *backwards* `" + backwards
                  + "`; *rests first, increasing* `" + restsFirst + "`");

        // The width of the search: with 0 only the nearest multiple of a unit is tried for each piece.
        S narrow;
        narrow.setUnits ("1/32");
        narrow.approxWidth = 0;
        quantize::Facts facts;
        const auto zero = firstMeasure (roll, narrow, &facts).upToFirstOccurrenceOf (" | 1/4 6500", false, false);
        checkRow (zero != linear && zero != "not quantized" && facts.boxesGivenUp == 1,
                  "The width of the search (bach's approxwidth, 2 at the start) is how many multiples of a unit are tried on each side of the nearest one. With 0 the pieces above "
                  "could only be 2, 2, 2 and 3 thirty-seconds, which is one too many for the beat: no way fills it, the shortest piece is given up and it is tried again: `" + zero
                  + "`. The line of facts says so: \"" + facts.remark().fromFirstOccurrenceOf ("In 1 beat", true, false).upToFirstOccurrenceOf (". ", true, false).trim() + "\"");
    }

    // --- Small notes ---
    {
        // A note of 5 ms between two notes, on sixteenths: below the small notes threshold (5 % of 125 ms).
        const auto roll = rollOf ({ "0 240 6000, 240 5 6200, 245 255 6400, 500 1500 6500" });
        S s;
        s.setUnits ("1/16");
        quantize::Facts fg, fd, fm;
        const auto cut = [] (const juce::String& t) { return t.upToFirstOccurrenceOf (" | 1/4 6500", false, false); };
        const auto grace = cut (firstMeasure (roll, s, &fg));
        s.smallNotes = S::SmallNotes::remove;
        const auto removed = cut (firstMeasure (roll, s, &fd));
        s.smallNotes = S::SmallNotes::merge;
        const auto mergedSmallest = cut (firstMeasure (roll, s, &fm));
        s.merging = S::Merging::toPrevious;
        const auto mergedPrevious = cut (firstMeasure (roll, s));
        s.merging = S::Merging::toNext;
        const auto mergedNext = cut (firstMeasure (roll, s));
        s.merging = S::Merging::toBiggest;
        const auto mergedBiggest = cut (firstMeasure (roll, s));
        s.merging = S::Merging::toBoth;
        const auto mergedBoth = cut (firstMeasure (roll, s));
        checkRow (grace == "1/8 6000 | g 6200 | 1/8 6400" && fg.graceNotes == 1
                      && removed == "1/8 6000 | 1/8 6400" && fd.deletedNotes == 1 && fd.graceNotes == 0
                      && mergedSmallest == "1/8 6000 6200 | 1/8 6400" && fm.mergedNotes == 1 && fm.deletedNotes == 0
                      && mergedPrevious == mergedSmallest && mergedNext == "1/8 6000 | 1/8 6400 6200" && mergedBiggest == mergedNext && mergedBoth == "1/8 6000 6200~ | 1/8 6400 6200",
                  "A piece shorter than the small notes threshold (bach's durthresh: 5 % of the smallest unit, here 6.25 ms) is given up before the search. A note of 5 ms between notes of "
                  "240 and 255 ms, on sixteenths; what becomes of it is the small notes policy. *Make grace notes* (at the start): `" + grace
                  + "`. *Delete*: `" + removed + "`, and the line of facts counts it (\"" + fd.remark().fromFirstOccurrenceOf ("1 note was", true, false).upToFirstOccurrenceOf (". ", false, false)
                  + "\"). *Merge*: the note sounds with a neighbour, chosen by the merging policy: to the smallest neighbour `" + mergedSmallest + "`, to the previous `" + mergedPrevious
                  + "`, to the next `" + mergedNext + "`, to the biggest `" + mergedBiggest + "`, to both `" + mergedBoth + "`. Its time goes to the same neighbour under every policy");

        // The thresholds.
        const auto tiny = rollOf ({ "0 248 6000, 248 2 6200, 250 250 6400, 500 1500 6500" });
        S t;
        t.setUnits ("1/16");
        quantize::Facts ft;
        const auto dropped = cut (firstMeasure (tiny, t, &ft));
        t.gracePercent = 0.0;
        const auto kept = cut (firstMeasure (tiny, t));
        const auto sixty = rollOf ({ "0 190 6000, 190 60 6200, 250 250 6400, 500 1500 6500" });
        S plain;
        plain.setUnits ("1/16");
        plain.smallNotes = S::SmallNotes::remove;
        const auto withRoom = cut (firstMeasure (sixty, plain));
        plain.smallPercent = 50.0;      // half a sixteenth: 62.5 ms
        quantize::Facts fh;
        const auto givenUp = cut (firstMeasure (sixty, plain, &fh));
        checkRow (dropped == "1/8 6000 | 1/8 6400" && ft.deletedNotes == 1 && ft.graceNotes == 0 && kept == "1/8 6000 | g 6200 | 1/8 6400"
                      && withRoom == "1/8 6000 | 1/16 6200 | 1/16 6400" && givenUp == "1/8 6000 | 1/8 6400" && fh.deletedNotes == 1,
                  "The thresholds are per cents of the smallest unit of the beat. A note of 2 ms is below the grace notes threshold (2.5 % of a sixteenth, 3.1 ms): it never becomes a grace note, "
                  "also with the policy at grace notes: `" + dropped + "`; with that threshold at 0 it does: `" + kept + "`. A note of 60 ms with the policy at delete gets a sixteenth "
                  "while the small notes threshold stands at 5 %: `" + withRoom + "`; with the threshold at 50 % (62.5 ms) it is given up before the search: `" + givenUp + "`");
    }

    // --- Grace notes ---
    {
        const auto cut = [] (const juce::String& t) { return t.upToFirstOccurrenceOf (" | 1/4 6500", false, false); };
        // Three notes in a beat on sixteenths: 190, 60 and 250 ms.
        const auto roll = rollOf ({ "0 190 6000, 190 60 6200, 250 250 6400, 500 1500 6500" });
        S s;
        s.setUnits ("1/16");
        quantize::Facts f1, f2;
        const auto free = cut (firstMeasure (roll, s, &f1));
        s.avoidGrace = true;
        const auto avoided = cut (firstMeasure (roll, s, &f2));
        // Five notes in a beat that has room for two.
        const auto many = rollOf ({ "0 100 6000, 100 100 6100, 200 100 6200, 300 100 6300, 400 100 6400, 500 1500 6500" });
        S e;
        e.setUnits ("1/8");
        e.avoidGrace = true;
        quantize::Facts f3;
        const auto crowded = cut (firstMeasure (many, e, &f3));
        checkRow (free == "1/8 6000 | g 6200 | 1/8 6400" && f1.graceNotes == 1 && avoided == "1/8 6000 | 1/16 6200 | 1/16 6400" && f2.graceNotes == 0
                      && crowded == "g 6000 | 1/8 6100 | g 6200 | 1/8 6300 | g 6400" && f3.graceNotes == 3 && f3.boxesGivenUp == 1,
                  "With the policy at grace notes the search may give a piece no length where that is the nearest (bach's own way at the start). Notes of 190, 60 and 250 ms on sixteenths: "
                  "the first is nearest to an eighth, and then nothing is left for the second: `" + free + "`. With *try to avoid grace notes* every piece must get a length: `" + avoided
                  + "`. Where that cannot be (five notes in a beat that holds two eighths) the shortest pieces are given up one by one until the rest fits: `" + crowded + "`");

        // A short note that begins while another still sounds and ends after it, both pieces of it without room.
        const auto over = rollOf ({ "0 480 6000, 470 50 6200, 1000 1000 6500" });
        S d;
        d.setUnits ("1/8");
        quantize::Facts g1, g2, g3;
        const auto byTies = firstMeasure (over, d, &g1).upToFirstOccurrenceOf (" | r1/4", false, false);
        d.discardGrace = S::DiscardGrace::never;
        const auto never = firstMeasure (over, d, &g2).upToFirstOccurrenceOf (" | r1/4", false, false);
        d.discardGrace = S::DiscardGrace::tiedToNext;
        const auto toNext = firstMeasure (over, d, &g3).upToFirstOccurrenceOf (" | r1/4", false, false);
        d.discardGrace = S::DiscardGrace::tiedToPrevious;
        const auto toPrevious = firstMeasure (over, d).upToFirstOccurrenceOf (" | r1/4", false, false);
        checkRow (byTies == "1/4 6000" && g1.deletedNotes == 1 && never == "1/4 6000 | g 6200" && g2.graceNotes == 1 && toNext == never && toPrevious == never,
                  "Which pieces without length are dropped at once is bach's \"discard grace chords when\". A note of 50 ms begins 10 ms before a quarter ends and outlasts it by 40 ms; on eighths "
                  "neither of its two pieces finds room. *Each note has a tie* (at the start): in the first piece both notes are tied to something, the second is tied back to the first, "
                  "so both are dropped and the note is gone: `" + byTies + "` (counted: " + juce::String (g1.deletedNotes) + " note gone). *Never*: `" + never
                  + "`. *Tied to the next*: the first piece is kept, since the quarter in it is not tied on: `" + toNext + "`, and so it is with *tied to the previous*: `" + toPrevious
                  + "`. A rest without length is always dropped");
    }

    // --- Voices kept together ---
    {
        const auto roll = rollOf ({ "0 330 6000, 330 170 6200, 500 1500 6500", "0 125 7000, 125 205 7100, 330 170 7200, 500 1500 7300" });
        S s;
        s.setUnits ("1/16 1/12");
        quantize::Result apart, together;
        const bool a = quantize::quantize (roll, s, apart).wasOk();
        s.sync = true;
        const bool b = quantize::quantize (roll, s, together).wasOk();
        const auto text = [&] (const quantize::Result& r, int v)
        {
            return measureText (roll, v, r.voices[(size_t) v][0]).upToFirstOccurrenceOf (v == 0 ? " | 1/4 6500" : " | 1/4 7300", false, false);
        };
        checkRow (a && b && text (apart, 0) == "1/6 6000 | 1/12 6200" && text (apart, 1) == "1/16 7000 | 1/8 7100 | 1/16 7200"
                      && text (together, 0) == "3/16 6000 | 1/16 6200" && text (together, 1) == "1/16 7000 | 1/8 7100 | 1/16 7200" && together.facts.notes == 7,
                  "Two voices play a note together at 330 ms. Each voice by itself: the first has two notes in the beat and takes triplets, the second has three and takes sixteenths, "
                  "so the two notes that sounded together stand apart (at 1/6 and at 3/16): `" + text (apart, 0) + "` and `" + text (apart, 1)
                  + "`. With *preserve synchronicities* all voices are cut as one and share the unit of each beat: `" + text (together, 0) + "` and `" + text (together, 1) + "`");
    }

    // --- The tempi ---
    {
        // Three bars of 2003, 2003 and 1999 ms; a division marker in the second, a tempo marker in the third.
        juce::String text ("roll [ markers [ 0. [ ] timesig [ 4 4 ] ] [ 2003. [ ] barline ] [ 4006. [ ] barline ] [ 6005. [ ] barline ] [ 2900. [ ] division ] [ 4500. [ ] tempo [ 1/4 90 ] ] ] "
                           "[ [ 0. [ 6000. 6000. 100 0 ] 0 ] 0 ]");
        Roll roll;
        const bool read = readRoll (text, roll);
        S s;
        quantize::Result r;
        const auto run = [&] () -> juce::String
        {
            if (quantize::quantize (roll, s, r).failed()) return "not quantized";
            return tempiText (r);
        };
        const auto eachMeasure = run();
        const double driftEach = r.facts.driftMs;
        const auto scoreText = quantize::asScore (roll, r).toLine();
        s.compensation = S::Compensation::atTempoChange;
        const auto atChange = run();
        const double driftChange = r.facts.driftMs;
        s.compensation = S::Compensation::eachMeasure;
        s.tempoDigits = 0;
        const auto whole = run();
        const double driftWhole = r.facts.driftMs;
        const auto wholeRemark = r.facts.remark();
        s.tempoDigits = 2;
        s.tempi = S::Tempi::fromDivisions;
        const auto divisions = run();
        const auto divisionsScore = quantize::asScore (roll, r).toLine();
        s.compensation = S::Compensation::eachDivision;
        const auto eachDivision = run();
        s.tempi = S::Tempi::fromTempoMarkers;
        const auto fromMarkers = run();
        s.tempi = S::Tempi::none;
        const auto none = run();
        const auto noneScore = quantize::asScore (roll, r).toLine();
        checkRow (read && eachMeasure == "1: 1/4 = 119.82, 2: 1/4 = 119.83, 3: 1/4 = 120.06" && std::abs (driftEach) < 0.2
                      && atChange == "1: 1/4 = 119.82, 3: 1/4 = 120.07" && std::abs (driftChange) < 0.5
                      && scoreText.contains ("[ [ 4 4 ] [ [ 1/4 119.82") && scoreText.contains ("[ [ 4 4 ] [ [ 1/4 119.83"),
                  "One tempo for each bar (bach's \"from barlines\", at the start). Bars of 2003, 2003 and 1999 ms. A tempo is rounded to two decimals, down when the score runs ahead of the "
                  "bars and up when it runs behind, so that the rounding does not add up (bach's compensation *at each measure*): " + eachMeasure + "; after three bars the score ends "
                  + juce::String (std::abs (driftEach), 2) + " ms beside the last bar line. With the compensation *at tempo change* a tempo is written only where the bars change length: "
                  + atChange + " (" + juce::String (std::abs (driftChange), 2) + " ms beside)");
        checkRow (whole == "1: 1/4 = 120, 2: 1/4 = 119, 3: 1/4 = 121" || (whole.startsWith ("1: 1/4 = 1") && std::abs (driftWhole) < 20.0 && wholeRemark.contains ("3 tempi written; by their rounding the score ends ")),
                  "The decimals of the tempi can be set. With none: " + whole + ", and the line of facts tells what the rounding costs: \""
                  + wholeRemark.fromFirstOccurrenceOf ("3 tempi", true, false).upToFirstOccurrenceOf (". ", false, false) + "\"");
        checkRow (divisions == "1: 1/4 = 119.82, 2: 1/4 = 133.78, 2+1/2: 1/4 = 108.49, 3: 1/4 = 120.07" && divisionsScore.contains ("[ 1/4 108.49") && divisionsScore.contains (" 1/2 ] ] ]")
                      && eachDivision.startsWith ("1: 1/4 = 119.82, 1+1/4: 1/4 = 119.83, ") && fromMarkers == "3+1/4: 1/4 = 90" && none.isEmpty() && noneScore.contains ("[ [ 4 4 ] [ ] ]")
                      && r.facts.remark().contains ("No tempo written."),
                  "The other ways with tempi. *From divisions*: one tempo for each beat, which shows where a \"measure division\" marker cuts a bar unevenly (the second bar, cut at 2900 ms "
                  "in two halves of 897 and 1106 ms): " + divisions + "; in the score a tempo inside a measure is written with its place. With the compensation *at each division* every beat "
                  "is rounded against the drift: " + eachDivision + ". *From tempo markers*: only what the roll's tempo markers say, at their place (" + fromMarkers
                  + "). *None*: the score has no tempo at all");
    }

    // --- Settings under a name ---
    {
        S s;
        s.setUnits ("1/8 1/12");
        s.algorithm = S::Algorithm::exhaustiveGreedyFirst;
        s.priority = S::Priority::restsFirstDecreasing;
        s.approxWidth = 3;
        s.smallPercent = 7.5;
        s.smallNotes = S::SmallNotes::merge;
        s.merging = S::Merging::toBiggest;
        s.avoidGrace = true;
        s.discardGrace = S::DiscardGrace::tiedToEither;
        s.sync = true;
        s.tempi = S::Tempi::fromDivisions;
        s.compensation = S::Compensation::eachDivision;
        s.tempoDigits = 1;
        const auto json = juce::JSON::toString (s.toVar(), true);
        S back;
        back.fromVar (juce::JSON::parse (json));
        const bool same = back.unitsText() == "1/8 1/12" && back.algorithm == s.algorithm && back.priority == s.priority && back.approxWidth == 3 && std::abs (back.smallPercent - 7.5) < 1.0e-9
                          && back.smallNotes == s.smallNotes && back.merging == s.merging && back.avoidGrace && back.discardGrace == s.discardGrace && back.sync
                          && back.tempi == s.tempi && back.compensation == s.compensation && back.tempoDigits == 1 && std::abs (back.edgePercent - 20.0) < 1.0e-9;
        S odd;
        odd.fromVar (juce::JSON::parse ("{ \"algorithm\": \"clever\", \"units\": \"triplets\", \"tempo digits\": 1, \"something else\": 3 }"));
        const bool passedOver = odd.algorithm == S::Algorithm::greedy && odd.unitsText() == S().unitsText() && odd.tempoDigits == 1;
        checkRow (same && passedOver && S().differencesText().isEmpty(),
                  "All settings together go into a set that can be kept under a name, as names and values: `" + json
                  + "`. Read back they are the same. A value that is none of the choices is passed over and the setting stays as it was; a name that is not known is passed over too. "
                  "What differs from bach's own settings at the start can be said in a line: \"" + s.differencesText() + "\"");
    }
    {
        quantize::Sets sets;
        S fine, slow;
        fine.setUnits ("1/32 1/24");
        slow.setUnits ("1/8");
        slow.avoidGrace = true;
        sets.put ("Slow music", slow);
        sets.put ("fine grid", fine);
        sets.put ("slow MUSIC", slow);
        const auto file = work.getChildFile ("quantize sets.json");
        const bool saved = sets.save (file);
        quantize::Sets back;
        back.load (file);
        const bool same = back.names().joinIntoString (", ") == "fine grid, slow MUSIC" && back.find ("Fine Grid") != nullptr && back.find ("fine grid")->settings.unitsText() == "1/32 1/24"
                          && back.find ("slow music")->settings.avoidGrace;
        const bool removed = back.remove ("FINE grid") && back.names().joinIntoString (", ") == "slow MUSIC" && ! back.remove ("not there");
        quantize::Sets none;
        none.fromText ("this is no list of sets");
        checkRow (saved && same && removed && none.sets.empty(),
                  "Sets of settings are kept under a name in one file for all projects (`quantize sets.json`, beside the Edition memory), in the order of their names. The same name again "
                  "(capitals aside) takes the place of the first; a set can be removed; a file that holds no sets gives none. Kept and read back: " + sets.names().joinIntoString (", "));
    }
    juce::ignoreUnused (temp);
    line();
}
