// ScoreTests.cpp — stage 11a.1: a bach.score turned into a roll.

#include <JuceHeader.h>

#include "TestReport.h"
#include "../Source/Formats/BachRoll.h"
#include "../Source/Formats/BachScore.h"
#include "../Source/Formats/BachShelf.h"
#include "../Source/Formats/LlllText.h"
#include "../Source/Formats/RollFiles.h"
#include "../Source/Model/Bars.h"
#include "../Source/Model/Project.h"

using namespace testreport;
using maket::Llll;
using maket::Roll;

namespace
{
    bool near (double a, double b, double within = 0.01)        { return std::abs (a - b) < within; }

    bool readScore (const juce::String& text, Roll& roll, juce::StringArray& remarks, maket::score::Facts* facts = nullptr)
    {
        Llll list;
        return maket::readLlllText (text, list).wasOk() && maket::score::read (list, roll, remarks, facts).wasOk();
    }

    /** "0:6000/1000 1000:6200/1000 …": onset, cents and duration of every note of a voice, rounded. */
    juce::String notesOf (const Roll& roll, int voice = 0)
    {
        juce::StringArray words;
        if (voice < (int) roll.voices.size())
            for (const auto& chord : roll.voices[(size_t) voice].chords)
                for (const auto& note : chord.notes)
                    words.add (juce::String (juce::roundToInt (chord.onset)) + ":" + juce::String (juce::roundToInt (note.cents)) + "/" + juce::String (juce::roundToInt (note.duration)));
        return words.joinIntoString (" ");
    }

    /** "0 timesig, 0 tempo, 4000 timesig, 5500 barline" */
    juce::String markersOf (const Roll& roll)
    {
        juce::StringArray words;
        for (const auto& marker : roll.markers)
            words.add (juce::String (juce::roundToInt (marker.position)) + " " + (marker.role.isEmpty() || marker.role == "none" ? marker.nameAsText() : marker.role));
        return words.joinIntoString (", ");
    }

    // The voices and markers of the score in bach's own help file for bach.score2roll (bach is free software under
    // the GPL, version 3; its authors are Andrea Agostini and Daniele Ghisi), as bach saved them: the levels of the
    // rhythmic tree, tuplets of five and of three, chains of ties, a marker tied to a place in a measure.
    const char* helpScore =
        "score [ markers [ [ 1 1 3/10 ] [ marker 1 ] none ] [ 3080.0 foo none ] ] [ midichannels 1 2 ] [ articulationinfo ] [ noteheadinfo ] "
        "[ [ [ [ 4 4 ] [ ] ] [ leveltype 1 ] [ [ leveltype 8 ] [ 1/4 [ 6950.0 127 0 0 ] [ 7900.0 127 0 0 ] 0 ] ] [ -1/2 0 ] "
        "[ [ leveltype 24 ] [ 1/20 [ 5550.0 127 0 0 ] 0 ] [ -1/5 0 ] ] 0 ] "
        "[ [ [ 4 4 ] [ ] ] [ leveltype 1 ] [ [ leveltype 8 ] [ 1/4 [ 7350.0 127 1 0 ] 0 ] ] "
        "[ [ leveltype 24 ] [ 1/12 [ 6500.0 127 1 0 ] [ 7350.0 127 0 0 ] 0 ] [ 1/6 [ 6500.0 127 1 0 ] 0 ] ] "
        "[ [ leveltype 24 ] [ 1/6 [ 6500.0 127 0 0 ] 0 ] [ 1/12 [ 7350.0 127 1 0 ] 0 ] ] [ [ leveltype 8 ] [ 1/4 [ 7350.0 127 0 0 ] 0 ] ] 0 ] 0 ] "
        "[ [ [ [ 4 4 ] [ ] ] [ leveltype 1 ] [ [ leveltype 18 ] [ 1/5 [ 7200.0 127 0 0 ] 0 ] [ 1/5 [ 5750.0 127 0 0 ] 0 ] [ 1/5 [ 6600.0 127 1 0 ] 0 ] "
        "[ 1/5 [ 5100.0 127 0 0 ] [ 5900.0 127 1 0 ] [ 6600.0 127 0 0 ] 0 ] [ 1/5 [ 5900.0 127 0 0 ] 0 ] ] 0 ] 0 ]";
}

void testScores (const juce::File& work, const juce::File& temp)
{
    line ("## 56. A bach.score turned into a roll (stage 11a.1)");
    line();
    line ("Maket works in proportional time, so a bach.score comes in as a roll: every chord at the time bach gives it when it plays the score, "
          "tied notes as one note, grace chords before their beat, the bars and tempi kept as markers (which the roll draws since stage 11a). "
          "The rules are read from bach's own code. The scores of these checks are written by hand in the form bach saves, but one: the score of bach's own help file for `bach.score2roll`.");
    line();
    line ("| Check | Passed |");
    line ("|---|---|");

    // --- Durations, a rest, two tempi, a tie over notes of one bar ---
    {
        Roll roll;
        juce::StringArray remarks;
        maket::score::Facts facts;
        const bool read = readScore ("score [ clefs G ] [ voicenames flute ] "
                                     "[ [ [ [ 4 4 ] [ [ 1/4 60 ] ] ] [ 1/4 [ 6000. 100 0 0 ] 0 ] [ 1/4 [ 6200. 90 0 0 ] 0 ] [ -1/4 0 ] [ 1/4 [ 6400. 80 0 0 ] 0 ] 0 ] "
                                     "[ [ [ 3 4 ] [ [ 1/4 120 ] ] ] [ 1/2 [ 6500. 100 1 0 ] 0 ] [ 1/4 [ 6500. 100 0 0 ] 0 ] 0 ] 0 ]", roll, remarks, &facts);
        const auto layout = maket::bars::layout (roll);
        checkRow (read && roll.voices.size() == 1 && roll.voices[0].name == "flute" && notesOf (roll) == "0:6000/1000 1000:6200/1000 3000:6400/1000 4000:6500/1500"
                      && roll.voices[0].chords[1].notes[0].velocity == 90 && facts.measures == 2 && facts.tiesJoined == 1 && facts.tempi == 2 && near (facts.lengthMs, 5500.0)
                      && markersOf (roll) == "0 timesig, 0 tempo, 4000 timesig, 4000 tempo, 5500 barline"
                      && layout.bars.size() == 3 && layout.bars[2].kind == maket::bars::Bar::Kind::open && layout.bars[0].metre.text() == "4/4" && near (layout.bars[0].tempo, 60.0) && layout.bars[1].metre.text() == "3/4" && near (layout.bars[1].tempo, 120.0),
                  "A voice of two measures, 4/4 at a quarter = 60 and 3/4 at 120: a duration is a part of a whole note, and a whole note lasts 240 / tempo seconds. "
                  "A rest takes its time and leaves no note; two tied notes are one note (" + notesOf (roll) + "). The clef, the name of the voice and the velocities are kept. "
                  "The bars come as markers (" + markersOf (roll) + "), and the roll draws the same two bars from them, 4/4 at 60 and 3/4 at 120 (the bar line that closes the last measure opens a bar of its own after the music, as every last bar marker of a roll does)");
        checkRow (read && remarks.size() >= 1 && remarks[0] == "A bach.score of 1 voice and 2 measures, turned into a roll: 4 notes, 1 tie joined; 2 tempi. The bars are kept as markers.",
                  "What was done is told in one line (\"" + (remarks.isEmpty() ? juce::String() : remarks[0]) + "\")");
    }

    // --- The rhythmic tree, a tuplet, grace chords ---
    {
        Roll roll;
        juce::StringArray remarks;
        maket::score::Facts facts;
        const bool read = readScore ("score [ [ [ [ 2 4 ] [ 60 ] ] [ leveltype 1 ] [ [ leveltype 24 ] [ tupletinfo 2/3 1/8 1 2 ] [ 1/12 [ 6000. 100 0 0 ] 0 ] [ 1/12 [ 6200. 100 0 0 ] 0 ] [ 1/12 [ 6400. 100 0 0 ] 0 ] ] "
                                     "[ g [ 1/8 [ 7000. 90 0 0 ] 0 ] [ 1/8 [ 7100. 90 0 0 ] 0 ] ] [ 1/4 [ 7200. 100 0 [ articulation stacc ] 0 ] 0 ] 0 ] 0 ]", roll, remarks, &facts);
        checkRow (read && notesOf (roll) == "0:6000/333 333:6200/333 667:6400/333 875:7000/62 938:7100/62 1000:7200/1000"
                      && near (roll.voices[0].chords[3].onset, 875.0) && near (roll.voices[0].chords[4].onset, 937.5) && facts.graceChords == 2 && facts.articulations == 1,
                  "The levels of the rhythmic tree (beams, a triplet) and what bach notes about them (`leveltype`, `tupletinfo`) are passed through: the chords keep their written durations, a triplet eighth is 1/12. "
                  "Grace chords take their time before the chord they lead to: each an eighth of its written value times bach's grace note equivalent (1/64), "
                  "so two grace eighths at a quarter = 60 are 62.5 ms each (" + notesOf (roll) + "). An articulation is left behind and counted");

        // Too many grace notes for the note before them: together no more than nine tenths of it.
        Roll crowded;
        juce::StringArray crowdedRemarks;
        const bool squeezed = readScore ("score [ [ [ [ 1 4 ] [ 240 ] ] [ 1/16 [ 6000. 100 0 0 ] 0 ] [ g [ 1/2 [ 7000. 90 0 0 ] 0 ] [ 1/2 [ 7100. 90 0 0 ] 0 ] ] [ 3/16 [ 7200. 100 0 0 ] 0 ] 0 ] 0 ]", crowded, crowdedRemarks);
        checkRow (squeezed && crowded.voices[0].chords.size() == 4 && near (crowded.voices[0].chords[1].onset, 62.5 - 56.25) && near (crowded.voices[0].chords[2].onset, 62.5 - 28.125)
                      && near (crowded.voices[0].chords[3].onset, 62.5),
                  "Grace chords that would need more time than the chord before them has are pressed together into nine tenths of it, so that they never begin before it");
    }

    // --- A tempo that moves, a tempo counted in another note value, a tempo inside a measure ---
    {
        Roll roll;
        juce::StringArray remarks;
        maket::score::Facts facts;
        const bool read = readScore ("score [ [ [ [ 4 4 ] [ [ 1/4 60 0 1 ] ] ] [ 1/2 [ 6000. 100 0 0 ] 0 ] [ 1/2 [ 6100. 100 0 0 ] 0 ] 0 ] "
                                     "[ [ [ 4 4 ] [ [ 1/4 120 ] ] ] [ 1/2 [ 6200. 100 0 0 ] 0 ] [ 1/2 [ 6300. 100 0 0 ] 0 ] 0 ] 0 ]", roll, remarks, &facts);
        Roll other;
        juce::StringArray otherRemarks;
        const bool figures = readScore ("score [ [ [ [ 6 8 ] [ [ 3/8 40 ] [ 1/4 120 3/8 ] ] ] [ 3/8 [ 6000. 100 0 0 ] 0 ] [ 3/8 [ 6100. 100 0 0 ] 0 ] 0 ] 0 ]", other, otherRemarks);
        Roll none;
        juce::StringArray noneRemarks;
        const bool without = readScore ("score [ [ [ [ 2 4 ] [ ] ] [ 1/4 [ 6000. 100 0 0 ] 0 ] [ 1/4 [ 6100. 100 0 0 ] 0 ] 0 ] 0 ]", none, noneRemarks);
        checkRow (read && notesOf (roll) == "0:6000/1750 1750:6100/1250 3000:6200/1000 4000:6300/1000" && facts.moving == 1
                      && figures && notesOf (other) == "0:6000/1500 1500:6100/750"
                      && without && notesOf (none) == "0:6000/1000 1000:6100/1000" && noneRemarks[0].contains ("no tempo, so a quarter = 60"),
                  "A tempo marked to move towards the next one (60 to 120 over a 4/4 bar): the time a whole note takes changes evenly, as in bach, so the bar lasts 3000 ms "
                  "and its second half begins at 1750 (" + notesOf (roll) + "). A tempo in another note value (a dotted quarter = 40 is a quarter = 60) and a tempo that begins "
                  "inside a measure (" + notesOf (other) + "). A score without a tempo plays at a quarter = 60, as in bach");
    }

    // --- Ties: a chain, over a bar line, in a chord, stopped by a rest, with no note to go to ---
    {
        Roll roll;
        juce::StringArray remarks;
        maket::score::Facts facts;
        const bool read = readScore ("score [ [ [ [ 2 4 ] [ 60 ] ] [ 1/4 [ 6000. 100 1 0 ] [ 6400. 100 0 0 ] 0 ] [ 1/4 [ 6000. 100 1 0 ] [ 6700. 100 1 0 ] 0 ] 0 ] "
                                     "[ [ [ 2 4 ] [ ] ] [ 1/8 [ 6000. 100 0 0 ] [ 6700. 100 1 0 ] 0 ] [ -1/8 0 ] [ 1/4 [ 6700. 100 1 0 ] 0 ] 0 ] 0 ]", roll, remarks, &facts);
        checkRow (read && notesOf (roll) == "0:6000/2500 0:6400/1000 1000:6700/1500 3000:6700/1000" && facts.tiesJoined == 3 && facts.tiesOpen == 2
                      && remarks[0].contains ("2 ties have no note of that pitch after them and were left."),
                  "Ties: a chain of three notes over a bar line is one note of their whole length; in a chord only the tied note goes on; a tie does not reach over a rest, "
                  "and a tie with no note of its pitch after it is left and counted (" + notesOf (roll) + ")");
    }

    // --- bach's own score, the score's markers, a second voice with other bars ---
    {
        Roll roll;
        juce::StringArray remarks;
        maket::score::Facts facts;
        const bool read = readScore (helpScore, roll, remarks, &facts);
        checkRow (read && roll.voices.size() == 2
                      && notesOf (roll, 0) == "0:6950/1000 0:7900/1000 3000:5550/200 4000:7350/1333 5000:6500/1667 6667:7350/1333"
                      && notesOf (roll, 1) == "0:7200/800 800:5750/800 1600:6600/1600 2400:5100/800 2400:5900/1600"
                      && facts.notes == 11 && facts.tiesJoined == 6 && facts.voicesDiffer
                      && markersOf (roll) == "0 timesig, 1200 marker 1, 3080 foo, 4000 barline, 8000 barline",
                  "The score of bach's own help file for bach.score2roll, as bach saved it (two voices, tuplets of three and of five, chains of ties): "
                  "voice 1 " + notesOf (roll, 0) + "; voice 2 " + notesOf (roll, 1) + ". The score's own markers are kept, the one tied to a place in a measure "
                  "(voice 1, measure 1, after 3/10) at the time of that place (" + markersOf (roll) + "). The second voice has one measure where the first has two: the bar markers follow the first voice, and the remark says so");

        // Written as a bach.roll and read back: the same notes and markers.
        const auto text = maket::writeBachRollText (roll);
        Llll list;
        Roll back;
        juce::StringArray backRemarks;
        const bool again = read && text.startsWith ("roll") && maket::readLlllText (text, list).wasOk() && maket::readBachRoll (list, back, backRemarks).wasOk();
        checkRow (again && notesOf (back, 0) == notesOf (roll, 0) && notesOf (back, 1) == notesOf (roll, 1) && markersOf (back) == markersOf (roll),
                  "The roll made from a score is a roll like any other: written as a bach.roll text and read back it holds the same notes and markers");
    }

    // --- Through the doors of the program: a text file, a shelf, a project ---
    {
        const auto file = work.getChildFile ("a score of bach.txt");
        file.replaceWithText (juce::String (helpScore) + "\n", false, false, "\n");
        Roll roll;
        juce::StringArray remarks;
        const bool asFile = maket::readRollFile (file, roll, remarks, maket::RollFileOptions()).wasOk() && roll.numNotes() == 11 && remarks.joinIntoString (" ").contains ("A bach.score of 2 voices");

        // On a shelf beside a roll.
        Llll scoreList, rollList;
        maket::readLlllText (helpScore, scoreList);
        maket::readLlllText ("roll [ [ 0. [ 6000. 500. 100 0 ] 0 ] 0 ]", rollList);
        const auto shelfFile = work.getChildFile ("shelf with a score.json");
        std::vector<maket::shelf::Item> items { { "a roll", rollList }, { "a score", scoreList } };
        std::vector<maket::shelf::RollItem> rolls;
        maket::shelf::ReadFacts facts;
        juce::ignoreUnused (temp);
    const bool onShelf = maket::shelf::writeFile (shelfFile, items).wasOk() && maket::shelf::readRolls (shelfFile, rolls, &facts).wasOk() && rolls.size() == 2
                             && rolls[1].name == "a score" && rolls[1].roll.numNotes() == 11 && facts.scores.joinIntoString ("|") == "a score"
                             && facts.remark() == "a bach shelf of 2 items: 2 rolls. Of them 1 is a bach.score, turned into a roll (a score).";

        // Into a project, and "Update from file".
        const auto folder = work.getChildFile ("Score project");
        folder.deleteRecursively();
        maket::Project project;
        juce::String id;
        juce::StringArray importRemarks, shelfIds, shelfRemarks;
        Roll kept;
        juce::StringArray odd;
        const bool inProject = maket::Project::create (folder, 48000.0, 442.0, project).wasOk() && project.importRoll (file, id, importRemarks).wasOk()
                               && project.loadRoll (id, kept, odd).wasOk() && kept.numNotes() == 11 && kept.markers.size() == 5
                               && project.importShelf (shelfFile, shelfIds, shelfRemarks, nullptr).wasOk() && shelfIds.size() == 2;
        checkRow (asFile && onShelf && inProject,
                  "A bach.score comes in through every door a bach.roll has: a text file read as a roll file (File > Open, File > Import), an item of a bach shelf "
                  "(\"" + facts.remark() + "\"), and into a project as a note snippet, where the stored roll holds the notes and the bar markers");
    }

    // --- Joost's own scores, when they are there ---
    // Each is turned into a roll. Where the roll it was quantized from lies beside it ("1s - x.txt" beside
    // "1r - x.txt", "x.txt" beside "x_roll.txt"), the two are laid side by side: the score is that roll fitted
    // into bars, so the notes should be as many and stand close to where they stood.
    {
        juce::StringArray told;
        int read = 0, failed = 0;
        for (const auto& folder : { temp.getChildFile ("from Joost"), temp.getChildFile ("scores"), temp.getChildFile ("quantise examples"), temp.getChildFile ("quantize examples") })
        {
            if (! folder.isDirectory()) continue;
            auto files = folder.findChildFiles (juce::File::findFiles, true, "*.txt;*.llll");
            files.sort();
            for (const auto& file : files)
            {
                if (! file.loadFileAsString().trimStart().startsWith ("score")) continue;
                Llll list;
                Roll roll;
                juce::StringArray remarks;
                maket::score::Facts facts;
                auto result = maket::readLlllText (file.loadFileAsString(), list);
                if (result.wasOk()) result = maket::score::read (list, roll, remarks, &facts);
                if (result.failed()) { ++failed; told.add ("`" + file.getFileName() + "`: not read (" + result.getErrorMessage() + ")"); continue; }
                ++read;
                auto line = "`" + file.getFileName() + "`: " + juce::String (facts.voices) + " voices, " + juce::String (facts.measures) + " measures, " + juce::String (roll.numNotes()) + " notes"
                            + (facts.tiesJoined > 0 ? " (" + juce::String (facts.tiesJoined) + " ties joined)" : juce::String())
                            + (facts.tiesOpen > 0 ? ", " + juce::String (facts.tiesOpen) + " ties without a note to go to" : juce::String())
                            + (facts.graceChords > 0 ? ", " + juce::String (facts.graceChords) + " grace chords" : juce::String())
                            + ", " + juce::String (facts.tempi) + " tempi" + (facts.moving > 0 ? " (" + juce::String (facts.moving) + " moving)" : juce::String())
                            + ", " + juce::String (facts.lengthMs / 1000.0, 1) + " s";

                // The roll it came from.
                const auto name = file.getFileNameWithoutExtension();
                juce::File source = folder.getChildFile (name + "_roll.txt");
                if (! source.existsAsFile() && name.length() > 2 && name[1] == 's') source = folder.getChildFile (name.substring (0, 1) + "r" + name.substring (2) + ".txt");
                Llll sourceList;
                Roll from;
                juce::StringArray sourceRemarks;
                if (source.existsAsFile() && maket::readLlllText (source.loadFileAsString(), sourceList).wasOk() && maket::readBachRoll (sourceList, from, sourceRemarks).wasOk())
                {
                    std::vector<double> a, b;
                    for (const auto& voice : roll.voices) for (const auto& chord : voice.chords) for (size_t n = 0; n < chord.notes.size(); ++n) a.push_back (chord.onset);
                    for (const auto& voice : from.voices) for (const auto& chord : voice.chords) for (size_t n = 0; n < chord.notes.size(); ++n) b.push_back (chord.onset);
                    std::sort (a.begin(), a.end());
                    std::sort (b.begin(), b.end());
                    line += ". Beside `" + source.getFileName() + "` (" + juce::String ((int) b.size()) + " notes)";
                    if (! a.empty() && ! b.empty())
                    {
                        // Every note of the score against the nearest note of the roll.
                        // (A score may begin with measures the roll has no time for, or the roll with time before its first
                        // bar: the first notes are laid on each other.)
                        const double shift = b.front() - a.front();
                        std::vector<double> off;
                        for (const auto written : a)
                        {
                            const double onset = written + shift;
                            const auto it = std::lower_bound (b.begin(), b.end(), onset);
                            double best = 1.0e12;
                            if (it != b.end()) best = std::min (best, std::abs (*it - onset));
                            if (it != b.begin()) best = std::min (best, std::abs (*(it - 1) - onset));
                            off.push_back (best);
                        }
                        std::sort (off.begin(), off.end());
                        line += ": half of the notes stand within " + juce::String (juce::roundToInt (off[off.size() / 2])) + " ms of a note of the roll, nine in ten within "
                                + juce::String (juce::roundToInt (off[off.size() * 9 / 10])) + " ms, the farthest " + juce::String (juce::roundToInt (off.back())) + " ms (with the first notes laid on each other: the score begins "
                                + juce::String (juce::roundToInt (-shift)) + " ms later than the roll)";
                    }
                }
                told.add (line);
            }
        }
        checkRow (failed == 0, read + failed == 0 ? juce::String ("No bach.score of Joost's lies in `Temp/from Joost`, `Temp/scores` or `Temp/quantise examples` (a text file that begins with `score`); nothing was read")
                                                   : "Joost's own scores in `Temp/from Joost`, `Temp/scores` and `Temp/quantise examples` are turned into rolls, each laid beside the roll it was quantized from where that is there. " + told.joinIntoString (". "));
    }
    line();
}
