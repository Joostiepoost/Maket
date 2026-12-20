// QuantizeTests.cpp — stage 11b: the quantizer, first part.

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
            told.add ("`" + name.substring (0, 1) + "` (" + name.substring (5) + "): " + counts.joinIntoString (", "));
        }
        checkRow (firstSame < 0 || (firstSame >= firstAll - 1 && firstBars),
                  firstSame < 0 ? juce::String ("Joost's examples are not in `Temp/quantise examples`; nothing was laid side by side")
                                : "Joost's examples, each roll quantized with bach's own smallest units and laid beside the score bach.quantize made of it: how many of the note beginnings "
                                  "of bach's score stand in the same measure at the same place in Maket's. " + told.joinIntoString (". ")
                                  + ". Example 1 is the one this stage is held to (all but one at most); its first measure begins 2532 ms before the roll, as in bach's score. "
                                    "The settings Joost used for the others are not known here, and the later examples need stage 11c (chords, voices in step, small notes)");
    }
    line();
}
