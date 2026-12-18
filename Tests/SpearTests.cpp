// SpearTests.cpp — stage 10c: SPEAR analyses, read as notes and written as partials.
//
// The analyses these checks read are made here, in SPEAR's two text formats and as SDIF. Joost's own analysis is
// not in the repository; when it lies in Temp/from Joost the last rows read it too. What SPEAR makes of a file
// Maket writes is tried by hand: one file is left in Temp/written by Maket for that.

#include "TestReport.h"
#include "../Source/Formats/RollFiles.h"
#include "../Source/Formats/Spear.h"
#include "../Source/Model/CurveEdit.h"
#include "../Source/Model/Project.h"
#include "../Source/Model/RollEdit.h"
#include "../Source/Model/RollImport.h"
#include "../Source/Model/SlotPlan.h"
#include "../Source/Model/VoiceEdit.h"

#include <array>
#include <cmath>
#include <functional>
#include <map>

using namespace testreport;
using maket::Roll;
namespace sp = maket::spear;

namespace
{
    bool near (double a, double b, double by = 1.0e-6)      { return std::abs (a - b) <= by; }

    /** A partial for the checks: a point every 10 ms from `start` (s) for `count` points, by two functions of the point's number. */
    sp::Partial partialOf (double startSeconds, int count, const std::function<double (int)>& hz, const std::function<double (int)>& amp)
    {
        sp::Partial p;
        for (int i = 0; i < count; ++i)
        {
            p.times.push_back (startSeconds * 1000.0 + 10.0 * i);
            p.freqs.push_back (hz (i));
            p.amps.push_back (amp (i));
        }
        return p;
    }

    /** Four partials: a steady loud one at 440 Hz, a soft short one, one that rises a whole tone, and one that jumps. */
    std::vector<sp::Partial> fourPartials()
    {
        std::vector<sp::Partial> all;
        all.push_back (partialOf (0.5, 101, [] (int) { return 440.0; }, [] (int i) { return 0.1 * (i <= 50 ? i / 50.0 : (100 - i) / 50.0) + 0.0001; }));
        all.push_back (partialOf (0.6, 3, [] (int) { return 880.0; }, [] (int) { return 0.00005; }));
        all.push_back (partialOf (1.0, 51, [] (int i) { return 660.0 * std::pow (2.0, (200.0 * i / 50.0) / 1200.0); }, [] (int) { return 0.01; }));
        all.push_back (partialOf (2.0, 40, [] (int i) { return i < 20 ? 1000.0 : 1100.0; }, [] (int) { return 0.02; }));
        return all;
    }

    juce::String asPartialsText (const std::vector<sp::Partial>& partials)
    {
        juce::String text = "par-text-partials-format\npoint-type time frequency amplitude\npartials-count " + juce::String ((int) partials.size()) + "\npartials-data\n";
        for (size_t p = 0; p < partials.size(); ++p)
        {
            const auto& part = partials[p];
            text << (int) p << " " << (int) part.times.size() << " " << juce::String (part.times.front() / 1000.0, 6) << " " << juce::String (part.times.back() / 1000.0, 6) << "\n";
            for (size_t i = 0; i < part.times.size(); ++i)
                text << juce::String (part.times[i] / 1000.0, 6) << " " << juce::String (part.freqs[i], 6) << " " << juce::String (part.amps[i], 6) << (i + 1 < part.times.size() ? " " : "\n");
        }
        return text;
    }

    /** The same analysis frame by frame: every 10 ms the partials that sound. */
    juce::String asFramesText (const std::vector<sp::Partial>& partials)
    {
        std::map<int, juce::StringArray> frames;        // by time in ms
        for (size_t p = 0; p < partials.size(); ++p)
            for (size_t i = 0; i < partials[p].times.size(); ++i)
                frames[juce::roundToInt (partials[p].times[i])].add (juce::String ((int) p) + " " + juce::String (partials[p].freqs[i], 6) + " " + juce::String (partials[p].amps[i], 6));
        juce::String text = "par-text-frame-format\npoint-type index frequency amplitude\npartials-count " + juce::String ((int) partials.size()) + "\nframe-count " + juce::String ((int) frames.size()) + "\nframe-data\n";
        for (const auto& frame : frames)
            text << juce::String (frame.first / 1000.0, 6) << " " << frame.second.size() << " " << frame.second.joinIntoString (" ") << "\n";
        return text;
    }

    /** The same as an SDIF file with frames of the kind 1TRC (index, frequency, amplitude, phase as 32-bit numbers), as SPEAR writes them. */
    juce::MemoryBlock asSdif (const std::vector<sp::Partial>& partials, const char* kind = "1TRC")
    {
        std::map<int, std::vector<std::array<float, 4>>> frames;
        for (size_t p = 0; p < partials.size(); ++p)
            for (size_t i = 0; i < partials[p].times.size(); ++i)
                frames[juce::roundToInt (partials[p].times[i])].push_back ({ (float) p, (float) partials[p].freqs[i], (float) partials[p].amps[i], 0.0f });
        juce::MemoryBlock block;
        juce::MemoryOutputStream out (block, false);
        out.write ("SDIF", 4);
        out.writeIntBigEndian (8);
        out.writeIntBigEndian (3);
        out.writeIntBigEndian (1);
        for (const auto& frame : frames)
        {
            const int rows = (int) frame.second.size();
            out.write (kind, 4);
            out.writeIntBigEndian (16 + 16 + rows * 16);
            out.writeDoubleBigEndian (frame.first / 1000.0);
            out.writeIntBigEndian (0);
            out.writeIntBigEndian (1);
            out.write (kind, 4);
            out.writeIntBigEndian (0x4);
            out.writeIntBigEndian (rows);
            out.writeIntBigEndian (4);
            for (const auto& row : frame.second)
                for (float value : row) out.writeFloatBigEndian (value);
        }
        out.flush();
        return block;
    }

    juce::String notesOf (const Roll& roll)
    {
        juce::StringArray chords;
        if (roll.voices.empty()) return {};
        for (const auto& chord : roll.voices[0].chords)
        {
            juce::StringArray notes;
            for (const auto& note : chord.notes)
                notes.add (juce::String (juce::roundToInt (note.cents)) + "/" + juce::String (juce::roundToInt (note.duration)) + "/" + juce::String (note.velocity)
                           + (note.breakpoints.empty() ? "" : "~" + juce::String (juce::roundToInt (note.breakpoints.back().cents))));
            chords.add (juce::String (juce::roundToInt (chord.onset)) + ": " + notes.joinIntoString (" "));
        }
        return chords.joinIntoString (" | ");
    }

    /** The level curve of a note, as heights from 0 to 1 at a place in ms. */
    double levelAt (const Roll& roll, const maket::Note& note, double ms)
    {
        const auto frame = maket::curves::frameOf (roll, 2, note.duration);
        const auto points = maket::curves::pointsOf (note, 2);
        if (points.empty()) return -1.0;
        return (maket::curves::valueAt (points, frame.fromMs (ms, note.duration)) - frame.yLow) / (frame.yHigh - frame.yLow);
    }
}

void testSpear (const juce::File& work, const juce::File& temp)
{
    line ("## 53. SPEAR analyses (stage 10c)");
    line();
    line ("SPEAR keeps a sound as partials: lines of frequency and amplitude over time. Maket reads its two text formats and its SDIF files, and turns the partials into notes "
          "in one of three ways that come from Mikrolab: a note for each partial, a partial cut where its pitch moves on, or a chord every so many milliseconds. "
          "A note gets its pitch by the project's standard pitch, a glide when its partial moves, its velocity from the partial's loudest point and the course of its amplitude "
          "as the curve of slot 2. A roll is written as SPEAR's partials text. What SPEAR makes of that file is tried by hand.");
    line();
    line ("| Check | Result |");
    line ("|---|---|");

    const auto partials = fourPartials();
    const auto partialsText = asPartialsText (partials);
    const auto framesText = asFramesText (partials);
    const auto sdif = asSdif (partials);

    // --- The three formats ---
    sp::Analysis fromPartials, fromFrames, fromSdif;
    {
        const bool a = sp::readAnalysisText (partialsText.toRawUTF8(), partialsText.getNumBytesAsUTF8(), fromPartials).wasOk();
        const bool b = sp::readAnalysisText (framesText.toRawUTF8(), framesText.getNumBytesAsUTF8(), fromFrames).wasOk();
        const bool c = sp::readAnalysisSdif (sdif.getData(), sdif.getSize(), fromSdif).wasOk();
        checkRow (a && fromPartials.partials.size() == 4 && fromPartials.points == 195 && fromPartials.format == "text, partials" && near (fromPartials.frameMs, 10.0, 1.0e-6)
                  && near (fromPartials.loudest, 0.1001, 1.0e-6) && near (fromPartials.lengthMs, 2390.0, 1.0e-6) && near (fromPartials.partials[2].freqs[50], 660.0 * std::pow (2.0, 1.0 / 6.0), 1.0e-3),
                  "SPEAR's text format by partials is read: four partials, 195 points, a point every 10 ms, 2.39 s long");
        const auto same = [&] (const sp::Analysis& other)
        {
            if (other.partials.size() != 4 || other.points != 195) return false;
            for (size_t p = 0; p < 4; ++p)
                for (size_t i = 0; i < other.partials[p].times.size(); ++i)
                    if (! near (other.partials[p].times[i], fromPartials.partials[p].times[i], 1.0e-3) || ! near (other.partials[p].freqs[i], fromPartials.partials[p].freqs[i], 1.0e-2)
                        || ! near (other.partials[p].amps[i], fromPartials.partials[p].amps[i], 1.0e-6)) return false;
            return true;
        };
        checkRow (b && fromFrames.format == "text, frames" && same (fromFrames), "The text format by frames gives the same four partials, put together from the frames by their index");
        checkRow (c && fromSdif.format == "SDIF 1TRC" && same (fromSdif), "An SDIF file with 1TRC frames, as SPEAR writes them, gives the same four partials");
        sp::Analysis loris, gap, none;
        const auto rbep = asSdif (partials, "RBEP");
        // A partial that is silent for 100 ms and comes back with the same index is two partials.
        juce::String holed = "par-text-frame-format\npoint-type index frequency amplitude\npartials-count 1\nframe-count 6\nframe-data\n"
                             "0.000000 1 0 440.0 0.1\n0.010000 1 0 440.0 0.1\n0.020000 1 0 440.0 0.1\n0.120000 1 0 441.0 0.1\n0.130000 1 0 441.0 0.1\n0.140000 1 0 441.0 0.1\n";
        const auto bad = sp::readAnalysisText ("a bach roll\n[ 1 2 ]", 19, none);
        const juce::String cut = "par-text-partials-format\npoint-type time frequency amplitude\npartials-count 1\npartials-data\n0 3 0.0 0.02\n0.0 440.0 0.1 0.01 440.0\n";
        const auto short1 = sp::readAnalysisText (cut.toRawUTF8(), cut.getNumBytesAsUTF8(), none);
        checkRow (sp::readAnalysisSdif (rbep.getData(), rbep.getSize(), loris).wasOk() && loris.format == "SDIF RBEP" && loris.partials.size() == 4
                  && sp::readAnalysisText (holed.toRawUTF8(), holed.getNumBytesAsUTF8(), gap).wasOk() && gap.partials.size() == 2 && gap.partials[1].times.size() == 3
                  && bad.failed() && bad.getErrorMessage().contains ("does not begin with") && short1.failed() && short1.getErrorMessage().contains ("end too early"),
                  "SDIF frames of the kind RBEP are read too; a partial that is absent for more than two frames and comes back is two partials; a text that is no analysis, and one that is cut short, are refused with a sentence");
    }

    // --- A note for each partial ---
    {
        sp::Options options;                // 440 Hz, glides, 50 ms, -60 dB
        Roll roll;
        sp::Facts facts;
        const bool ok = sp::toRoll (fromPartials, options, roll, &facts).wasOk();
        checkRow (ok && roll.voices.size() == 1 && roll.voices[0].name == "Partials" && notesOf (roll) == "500: 6900/1010/127 | 1000: 7602/510/85~200 | 2000: 8321/400/98~165",
                  "A note for each partial: the steady one on its pitch, the rising one with a glide of a whole tone, the one that jumps with a glide to its second pitch ("
                  + notesOf (roll) + ")");
        checkRow (ok && facts.partials == 4 && facts.notes == 3 && facts.tooShort == 0 && facts.tooSoft == 1 && facts.glides == 2 && facts.curves == 1
                  && facts.remark() == "a SPEAR analysis (text, partials) of 4 partials, read as 3 notes. 2 with a glide, 1 with a level curve in slot 2. Left out: 1 too soft.",
                  "The short soft partial (30 ms long, 66 dB under the loudest) is left out as too soft, and all of it is told: \"" + facts.remark() + "\"");
        const auto& steady = roll.voices[0].chords[0].notes[0];
        checkRow (ok && near (steady.cents, 6900.0, 0.01) && steady.breakpoints.empty() && steady.velocity == 127 && near (steady.duration, 1010.0, 1.0e-6),
                  "The partial of 440 Hz stands on 6900 cents at a standard pitch of 440 Hz, without a glide; the loudest point of the whole analysis is velocity 127; a partial lasts one frame longer than its points span");
        const double atStart = levelAt (roll, steady, 0.0), atTop = levelAt (roll, steady, 500.0), atQuarter = levelAt (roll, steady, 250.0), atEnd = levelAt (roll, steady, 1000.0);
        const int points = (int) maket::curves::pointsOf (steady, 2).size();
        checkRow (ok && near (atTop, 1.0, 0.01) && atStart < 0.02 && atEnd < 0.02 && near (atQuarter, 0.9, 0.03) && points >= 5 && points <= 40,
                  "Its amplitude, which rises and falls, is the curve of slot 2: at the top where the partial is loudest, 6 dB under it (a tenth of the height lower) at half the amplitude, at the bottom at both ends; 101 points are thinned to "
                  + juce::String (points));
        const auto& rising = roll.voices[0].chords[1].notes[0];
        checkRow (ok && near (rising.cents, 7601.96, 0.02) && rising.breakpoints.size() == 2 && near (rising.breakpoints[1].cents, 200.0, 0.05) && near (rising.breakpoints[1].position, 1.0, 1.0e-9)
                  && rising.velocity == 85 && maket::curves::pointsOf (rising, 2).empty(),
                  "The partial that rises evenly by a whole tone is a note on its first pitch with a straight glide of 200 cents: 51 points are thinned to the two that matter. "
                  "It is 20 dB softer than the loudest: velocity 85. Its amplitude does not move, so it gets no curve");

        options.standardPitch = 442.0;
        Roll tuned;
        checkRow (sp::toRoll (fromPartials, options, tuned).wasOk() && near (tuned.voices[0].chords[0].notes[0].cents, 6892.15, 0.01),
                  "At a standard pitch of 442 Hz the same 440 Hz stand at 6892.15 cents, so that the note sounds at 440 Hz as the partial did");
        options.standardPitch = 440.0;
        options.glides = false;
        Roll plain;
        sp::Facts plainFacts;
        checkRow (sp::toRoll (fromPartials, options, plain, &plainFacts).wasOk() && plainFacts.glides == 0 && notesOf (plain) == "500: 6900/1010/127 | 1000: 7702/510/85 | 2000: 8404/400/98",
                  "Without glides every note stands on the mean pitch of its partial, weighted by loudness, as in Mikrolab (" + notesOf (plain) + ")");
    }

    // --- The limits ---
    {
        sp::Options options;
        options.shortestMs = 10.0;
        options.softestDb = -70.0;
        Roll roll;
        sp::Facts facts;
        const bool all = sp::toRoll (fromPartials, options, roll, &facts).wasOk();
        checkRow (all && facts.notes == 4 && facts.tooShort == 0 && roll.voices[0].chords[1].notes[0].velocity == 8,
                  "With the limits widened (10 ms, -70 dB) the short soft partial is a note too, 66 dB under the loudest: velocity 8");
        options.softestDb = -15.0;
        Roll loud;
        sp::Facts loudFacts;
        checkRow (sp::toRoll (fromPartials, options, loud, &loudFacts).wasOk() && loudFacts.notes == 2 && loudFacts.tooSoft == 2 && loudFacts.remark().contains ("2 too soft"),
                  "With the softest at -15 dB the two partials that lie lower are left out and counted");
        options = sp::Options();
        options.mostNotes = 1;
        Roll one;
        sp::Facts oneFacts;
        checkRow (sp::toRoll (fromPartials, options, one, &oneFacts).wasOk() && oneFacts.notes == 1 && oneFacts.overTheMost == 2 && oneFacts.glides == 0 && near (one.voices[0].chords[0].notes[0].cents, 6900.0, 0.01),
                  "\"At most one note\" keeps the strongest partial (the loud one at 440 Hz) and counts the two that go");
        options.mostNotes = 1000;
        options.softestDb = -3.0;
        options.shortestMs = 5000.0;
        Roll none;
        const auto refused = sp::toRoll (fromPartials, options, none);
        checkRow (refused.failed() && refused.getErrorMessage().contains ("No note is left") && none.voices.empty(), "When the limits leave no note it is refused with a sentence that says how many were too short and too soft");
    }

    // --- Cut where the pitch moves on ---
    {
        sp::Options options;
        options.way = sp::Way::segments;
        Roll roll;
        sp::Facts facts;
        const bool ok = sp::toRoll (fromPartials, options, roll, &facts).wasOk();
        // The rising partial leaves its mean so far by more than 50 cents again and again; the jumping one is cut at its jump.
        const auto text = notesOf (roll);
        checkRow (ok && text.startsWith ("500: 6900/1010/127") && text.contains ("2000: 8321/200/98 | 2200: 8486/200/98") && facts.notes >= 5 && facts.remark().contains ("cut where their pitch moves on"),
                  "\"Cut where the pitch moves on\": the partial that jumps by 165 cents is two notes of 200 ms, each on its pitch; the steady one stays whole (" + text + ")");
        int pieces = 0;
        double end = 0.0;
        bool contiguous = true;
        for (const auto& chord : roll.voices[0].chords)
            if (chord.onset >= 999.0 && chord.onset < 1600.0) { if (pieces > 0 && ! near (chord.onset, end, 1.0e-6)) contiguous = false; ++pieces; end = chord.onset + chord.notes[0].duration; }
        checkRow (ok && pieces == 2 && contiguous && near (end, 1490.0, 1.0e-6) && facts.tooShort == 1,
                  "The partial that rises a whole tone becomes two notes that follow each other without a gap, a new one when the pitch has left the mean so far by more than half a semitone; "
                  "its last piece of 20 ms is shorter than the limit and is left out");
    }

    // --- A chord every so many ms ---
    {
        sp::Options options;
        options.way = sp::Way::chords;
        options.chordStepMs = 500.0;
        Roll roll;
        sp::Facts facts;
        const bool ok = sp::toRoll (fromPartials, options, roll, &facts).wasOk();
        checkRow (ok && notesOf (roll) == "1000: 6900/500/127 7602/500/85 | 1500: 7802/500/85 | 2000: 8321/500/98"
                  && facts.chords == 3 && facts.notes == 4 && facts.glides == 0 && facts.curves == 0 && facts.remark().contains ("read as 3 chords with 4 notes in all"),
                  "\"A chord every 500 ms\": what sounds at each moment is a chord of that length, each note on the pitch and at the loudness its partial has just then; "
                  "where the loud partial begins and ends it lies under the limit and is not in the chord (" + notesOf (roll) + ")");
        options.mostPerChord = 1;
        Roll top;
        checkRow (sp::toRoll (fromPartials, options, top).wasOk() && notesOf (top) == "1000: 6900/500/127 | 1500: 7802/500/85 | 2000: 8321/500/98",
                  "With one note to the chord the loudest partial of each moment is taken");
    }

    // --- Writing, and there and back ---
    {
        Roll roll;
        sp::Options options;
        sp::toRoll (fromPartials, options, roll);
        juce::String text;
        sp::Written facts;
        const bool ok = sp::write (roll, {}, text, &facts).wasOk();
        checkRow (ok && text.startsWith ("par-text-partials-format\npoint-type time frequency amplitude\npartials-count 3\npartials-data\n0 102 0.500000 1.510000\n0.500000 440.000000 0.000")
                  && facts.partials == 3 && facts.points == 102 + 52 + 41 && near (facts.lengthMs, 2400.0, 1.0e-6),
                  "A roll is written as SPEAR's partials text: its four header lines, then for every note a line with its number, points, start and end, and a line of points every 10 ms");
        sp::Analysis again;
        const bool readOk = ok && sp::readAnalysisText (text.toRawUTF8(), text.getNumBytesAsUTF8(), again).wasOk();
        checkRow (readOk && again.partials.size() == 3 && near (again.partials[0].freqs[50], 440.0, 1.0e-3) && near (again.loudest, 0.1, 1.0e-3)
                  && near (again.partials[1].freqs.front(), 660.0, 0.01) && near (again.partials[1].freqs.back(), 660.0 * std::pow (2.0, 1.0 / 6.0), 0.01)
                  && near (again.partials[1].freqs[50], 660.0 * std::pow (2.0, 1.0 / 6.0), 2.2) && near (again.partials[1].amps[10], 0.01, 2.0e-4),
                  "Read again as an analysis: the steady note is a partial of 440 Hz whose loudest point is 0.1, the gliding one runs from 660 Hz a whole tone up at a tenth of that amplitude "
                  "(on its way within the 5 cents a thinned glide may lie off)");
        Roll back;
        checkRow (readOk && sp::toRoll (again, options, back).wasOk() && notesOf (back) == "500: 6900/1020/127 | 1000: 7602/520/85~200 | 2000: 8321/410/98~165",
                  "And turned into notes again the three notes are back with their pitches, glides and velocities, a frame longer each (" + notesOf (back) + ")");
        // A roll of its own: a muted note is left out; other slots are counted.
        Roll own;
        maket::HeaderEntry table;
        table.name = "slotinfo";
        own.header.push_back (std::move (table));
        own.slotInfo = maket::slots::Plan().slotInfo();
        maket::Voice voice;
        voice.name = "v";
        own.voices.push_back (voice);
        maket::voices::syncHeader (own);
        maket::edit::insertChord (own, 0, 0.0, 6900.0, 100.0, 127);
        maket::edit::insertChord (own, 0, 200.0, 8100.0, 100.0, 64);
        own.voices[0].chords[1].notes[0].flags |= maket::flagMuted;
        {
            auto content = maket::Llll::makeList();
            content.items.push_back (maket::Llll::makeSymbol ("bell"));
            own.voices[0].chords[0].notes[0].slots.push_back ({ 1, content });
        }
        juce::String ownText, allText;
        sp::Written ownFacts, allFacts;
        sp::WritePlan plan;
        plan.standardPitch = 442.0;
        sp::WritePlan everything = plan;
        everything.whatPlays = false;
        const bool wrote = sp::write (own, plan, ownText, &ownFacts).wasOk() && sp::write (own, everything, allText, &allFacts).wasOk();
        checkRow (wrote && ownFacts.partials == 1 && allFacts.partials == 2 && ownFacts.slotsLeftOut == 1 && ownText.contains ("0.000000 442.000000 0.100000") && allText.contains (" 884.000000 0.003")
                  && ownFacts.summary().contains ("1 partial, 11 points, 0.1 s."),
                  "A note of velocity 127 on 6900 cents is written at the project's standard pitch (442 Hz) with amplitude 0.1; one of velocity 64, 30 dB lower; a muted note only with \"Everything\"; a name in slot 1 is counted as left out");
        for (auto& v : own.voices) v.flags = maket::flagMuted;
        juce::String unused;
        checkRow (sp::write (own, plan, unused).failed(), "When no note would be in the file it is refused with a sentence");
    }

    // --- Files, the choices of an import, and a project ---
    {
        const auto folder = work.getChildFile ("SPEAR");
        folder.createDirectory();
        const auto textFile = folder.getChildFile ("four partials.txt"), framesFile = folder.getChildFile ("four partials (frames).txt"), sdifFile = folder.getChildFile ("four partials.sdif");
        const bool wrote = textFile.replaceWithText (partialsText, false, false, "\n") && framesFile.replaceWithText (framesText, false, false, "\n") && sdifFile.replaceWithData (sdif.getData(), sdif.getSize());
        const auto bachText = folder.getChildFile ("a roll.txt");
        bachText.replaceWithText ("roll [ slotinfo ] [ [ 0. [ 6000. 500. 100 ] ] ]");
        checkRow (wrote && sp::looksLikeAnalysis (textFile) && sp::looksLikeAnalysis (framesFile) && sp::looksLikeAnalysis (sdifFile) && ! sp::looksLikeAnalysis (bachText)
                  && maket::kindOfRollFile (textFile) == maket::RollFileKind::spear && maket::kindOfRollFile (sdifFile) == maket::RollFileKind::spear
                  && maket::kindOfRollFile (bachText) == maket::RollFileKind::bachText && maket::inWords (maket::RollFileKind::spear) == "a SPEAR analysis",
                  "A SPEAR text is known by its first line, though it is a `.txt` file like a bach.roll text, and an SDIF file by its ending or its first letters; a bach.roll text is not taken for one");
        Roll a, b, c;
        juce::StringArray remarks;
        const auto options = maket::rollFileOptionsOf (nullptr, nullptr, 440.0);
        checkRow (wrote && maket::readRollFile (textFile, a, remarks, options).wasOk() && maket::readRollFile (framesFile, b, remarks, options).wasOk() && maket::readRollFile (sdifFile, c, remarks, options).wasOk()
                  && notesOf (a) == notesOf (b) && notesOf (a) == notesOf (c) && a.numNotes() == 3 && remarks.size() == 3 && remarks[2].startsWith ("four partials: a SPEAR analysis (SDIF 1TRC) of 4 partials"),
                  "The one reader for every kind of file takes all three and gives the same three notes from each");

        maket::transfer::ImportPlan choices, kept, standard, keptStandard;
        choices.spearWay = "chords";
        choices.spearGlides = false;
        choices.spearShortest = 20.0;
        choices.spearSoftest = -40.0;
        choices.spearMost = 250;
        choices.spearStep = 250.0;
        kept.fromVar (choices.toVar());
        keptStandard.fromVar (standard.toVar());
        const auto asOptions = maket::rollFileOptionsOf (&kept, nullptr, 442.0);
        checkRow (kept.spearWay == "chords" && ! kept.spearGlides && near (kept.spearShortest, 20.0) && near (kept.spearSoftest, -40.0) && kept.spearMost == 250 && near (kept.spearStep, 250.0)
                  && keptStandard.spearWay == "notes" && keptStandard.spearGlides && near (keptStandard.spearShortest, 50.0) && near (keptStandard.spearSoftest, -60.0) && keptStandard.spearMost == 1000
                  && asOptions.spear.way == sp::Way::chords && near (asOptions.spear.chordStepMs, 250.0) && near (asOptions.spear.standardPitch, 442.0) && asOptions.spear.mostNotes == 250,
                  "The choices for SPEAR (the way, glides, the two limits, the most notes, the chord's step) are kept with the choices of an import and read again; the standard is a note for each partial, with glides, 50 ms, -60 dB, 1000 notes");

        const auto projectFolder = work.getChildFile ("Project with SPEAR");
        projectFolder.deleteRecursively();
        maket::Project project;
        juce::String byNotes, byChords;
        Roll first, second;
        const bool imported = wrote && maket::Project::create (projectFolder, 48000.0, 442.0, project).wasOk() && project.importRoll (sdifFile, byNotes, remarks).wasOk()
                              && project.importRoll (textFile, byChords, remarks, &choices).wasOk() && project.loadRoll (byNotes, first, remarks).wasOk() && project.loadRoll (byChords, second, remarks).wasOk();
        checkRow (imported && project.find (byNotes)->notes == 3 && near (first.voices[0].chords[0].notes[0].cents, 6892.15, 0.01) && ! maket::curves::pointsOf (first.voices[0].chords[0].notes[0], 2).empty()
                  && first.voices[0].chords[1].notes[0].breakpoints.size() == 2,
                  "An analysis is imported into a project as a snippet of one voice, \"Partials\": pitches by the project's standard pitch (442 Hz), the level curve and the glide kept with the notes");
        checkRow (imported && second.voices[0].chords.size() == 6 && near (second.voices[0].chords[0].onset, 750.0) && near (second.voices[0].chords[0].notes[0].duration, 250.0) && second.voices[0].chords[0].notes[0].breakpoints.empty(),
                  "Imported with the choices \"a chord every 250 ms\" and -40 dB the same analysis is a row of six chords of that length, the first where the loud partial has risen over the limit");
        // Update from file: the analysis is written anew with one partial more; the snippet follows by its own choices.
        auto more = partials;
        more.push_back (partialOf (0.0, 100, [] (int) { return 220.0; }, [] (int) { return 0.05; }));
        Roll updated;
        const auto moreText = asPartialsText (more);
        const bool again = imported && textFile.replaceWithText (moreText, false, false, "\n") && project.updateFromFile (byChords, remarks).wasOk() && project.loadRoll (byChords, updated, remarks).wasOk();
        checkRow (again && near (updated.voices[0].chords[0].onset, 0.0) && near (updated.voices[0].chords[0].notes[0].duration, 250.0) && updated.numNotes() > second.numNotes(),
                  "\"Update from file\" reads the analysis again with the choices of its import: the new low partial is there, as chords of 250 ms");
    }

    // --- Joost's own analysis, when it is there ---
    {
        const auto folder = temp.getChildFile ("from Joost");
        const auto text = folder.getChildFile ("Ab_low_001 (partials).txt"), exact = folder.getChildFile ("Ab_low_001 - EI.sdif"), resampled = folder.getChildFile ("Ab_low_001 - RF.sdif");
        bool ok = true;
        juce::String told = "not there on this machine (it is not in the repository): nothing to read";
        if (text.existsAsFile() && exact.existsAsFile() && resampled.existsAsFile())
        {
            sp::Analysis a, b, c;
            ok = sp::readAnalysis (text, a).wasOk() && sp::readAnalysis (exact, b).wasOk() && sp::readAnalysis (resampled, c).wasOk()
                 && a.partials.size() == 21 && b.partials.size() == 21 && c.partials.size() == 21 && a.points == b.points && a.points == c.points;
            sp::Options options;
            options.standardPitch = 442.0;
            Roll ra, rb, rc, chords, pieces;
            sp::Facts fa, fb, fc, fChords, fPieces;
            ok = ok && sp::toRoll (a, options, ra, &fa).wasOk() && sp::toRoll (b, options, rb, &fb).wasOk() && sp::toRoll (c, options, rc, &fc).wasOk() && notesOf (ra) == notesOf (rb) && notesOf (ra) == notesOf (rc);
            options.way = sp::Way::chords;
            ok = ok && sp::toRoll (a, options, chords, &fChords).wasOk();
            options.way = sp::Way::segments;
            ok = ok && sp::toRoll (a, options, pieces, &fPieces).wasOk();
            told = "found: " + juce::String ((int) a.partials.size()) + " partials and " + juce::String (a.points) + " points in each of the three files (" + a.format + ", " + b.format + "), "
                   + juce::String (a.lengthMs / 1000.0, 2) + " s; the same notes from all three. A note for each partial: " + juce::String (fa.notes) + " notes, " + juce::String (fa.glides) + " with a glide, "
                   + juce::String (fa.curves) + " with a level curve. Cut where the pitch moves on: " + juce::String (fPieces.notes) + " notes. A chord every 100 ms: " + juce::String (fChords.chords) + " chords, "
                   + juce::String (fChords.notes) + " notes";
        }
        checkRow (ok, "Joost's own analysis, when it lies in `Temp/from Joost` (`Ab_low_001 (partials).txt`, `Ab_low_001 - EI.sdif`, `Ab_low_001 - RF.sdif`): " + told);
    }

    // --- Stage 10e: the notes spread over voices by register (Joost, 18 Dec) ---
    {
        sp::Analysis analysis;
        const auto text = asPartialsText (fourPartials());
        const bool read = sp::readAnalysisText (text.toRawUTF8(), text.getNumBytesAsUTF8(), analysis).wasOk();
        sp::Options options;
        options.glides = false;
        Roll one, three, two, sixteen;
        sp::Facts oneFacts, threeFacts, twoFacts, sixteenFacts;
        const bool single = read && sp::toRoll (analysis, options, one, &oneFacts).wasOk() && one.voices.size() == 1 && one.voices[0].name == "Partials" && oneFacts.perVoice.empty();
        options.voices = 3;
        const bool spread = single && sp::toRoll (analysis, options, three, &threeFacts).wasOk() && three.voices.size() == 3;
        auto firstOf = [] (const Roll& roll, int voice) { return roll.voices[(size_t) voice].chords.empty() ? -1 : juce::roundToInt (roll.voices[(size_t) voice].chords[0].notes[0].cents); };
        checkRow (spread && three.voices[0].name == "Partials 1" && three.voices[2].name == "Partials 3" && firstOf (three, 0) == 8404 && firstOf (three, 1) == 7702 && firstOf (three, 2) == 6900
                      && threeFacts.notes == oneFacts.notes && threeFacts.perVoice == std::vector<int> ({ 1, 1, 1 }) && std::abs (threeFacts.bandCents - (8403.91 - 6900.0) / 3.0) < 0.1
                      && threeFacts.remark().contains ("In 3 voices by register, bands of 501 cents, from the highest: 1, 1, 1 notes."),
                  "The three notes of the analysis (6900, 7702 and 8404 cents) over three voices: the span from the lowest to the highest note is cut in three bands of equal width in pitch, "
                  "\"Partials 1\" holds the highest band, \"Partials 3\" the lowest; with one voice it is \"Partials\" as before");
        options.voices = 2;
        const bool halves = spread && sp::toRoll (analysis, options, two, &twoFacts).wasOk() && two.voices.size() == 2;
        options.voices = 16;
        const bool many = halves && sp::toRoll (analysis, options, sixteen, &sixteenFacts).wasOk();
        int empty = 0;
        if (many) for (const auto& voice : sixteen.voices) if (voice.chords.empty()) ++empty;
        checkRow (many && twoFacts.perVoice == std::vector<int> ({ 2, 1 }) && firstOf (two, 1) == 6900 && sixteen.voices.size() == 16 && empty == 13
                      && firstOf (sixteen, 0) == 8404 && firstOf (sixteen, 15) == 6900 && sixteenFacts.notes == 3,
                  "Over two voices the upper band holds two notes and the lower one; over sixteen there are sixteen voices, thirteen of them without a note (a band that holds nothing keeps its voice)");

        options = {};
        options.way = sp::Way::chords;
        options.softestDb = -40.0;
        Roll chordsOne, chordsFour;
        sp::Facts chordsOneFacts, chordsFourFacts;
        const bool a = read && sp::toRoll (analysis, options, chordsOne, &chordsOneFacts).wasOk();
        options.voices = 4;
        const bool b = a && sp::toRoll (analysis, options, chordsFour, &chordsFourFacts).wasOk() && chordsFour.voices.size() == 4;
        int total = 0;
        if (b) for (const int n : chordsFourFacts.perVoice) total += n;
        checkRow (b && chordsFourFacts.chords == chordsOneFacts.chords && chordsFourFacts.notes == chordsOneFacts.notes && total == chordsOneFacts.notes && chordsFour.numNotes() == chordsOne.numNotes(),
                  "The way with chords over four voices: the same " + juce::String (chordsOneFacts.notes) + " notes at the same " + juce::String (chordsOneFacts.chords)
                      + " moments, each note in the voice of its band");

        maket::transfer::ImportPlan choices, kept, standard;
        choices.spearVoices = 6;
        kept.fromVar (choices.toVar());
        const auto asOptions = maket::rollFileOptionsOf (&kept, nullptr, 442.0).spear;
        checkRow (kept.spearVoices == 6 && asOptions.voices == 6 && ! standard.toVar().getDynamicObject()->hasProperty ("spearVoices") && maket::rollFileOptionsOf (nullptr, nullptr, 442.0).spear.voices == 1,
                  "The number of voices is kept with the choices of the import (and so with a preset and for \"Update from file\"); left alone it is 1");
    }

    // --- A file to open in SPEAR ---
    {
        const auto out = temp.getChildFile ("written by Maket");
        out.createDirectory();
        Roll roll;
        maket::HeaderEntry table;
        table.name = "slotinfo";
        roll.header.push_back (std::move (table));
        roll.slotInfo = maket::slots::Plan().slotInfo();
        maket::Voice voice;
        voice.name = "Partials";
        roll.voices.push_back (voice);
        maket::voices::syncHeader (roll);
        // A harmonic series on A (110 Hz at 440), entering one after the other, the highest gliding down an octave.
        for (int h = 1; h <= 8; ++h)
            maket::edit::insertChord (roll, 0, 250.0 * (h - 1), 4500.0 + 1200.0 * std::log2 ((double) h), 4000.0 - 250.0 * (h - 1), 127 - 10 * (h - 1));
        auto& last = roll.voices[0].chords.back().notes[0];
        last.breakpoints = { { 0.0, 0.0, 0.0, false, 0 }, { 1.0, -1200.0, 0.0, false, 0 } };
        {
            auto& first = roll.voices[0].chords[0].notes[0];
            const auto frame = maket::curves::frameOf (roll, 2, first.duration);
            maket::curves::setPoints (first, 2, { { frame.fromMs (0.0, first.duration), frame.yLow, 0.0 }, { frame.fromMs (500.0, first.duration), frame.yHigh, 0.0 },
                                                  { frame.fromMs (first.duration, first.duration), frame.yLow, 0.0 } });
        }
        sp::Written facts;
        const auto file = out.getChildFile ("SPEAR partials of 10c by Maket - harmonic series.txt");
        checkRow (sp::writeFile (roll, {}, file, &facts).wasOk() && facts.partials == 8,
                  "A file is left in `Temp/written by Maket` to import in SPEAR as text partials: `" + file.getFileName()
                  + "`, eight partials of a harmonic series on 110 Hz that enter one after the other, the lowest swelling and fading, the highest gliding down an octave (" + facts.summary().upToFirstOccurrenceOf (".", false, false) + ")");
    }
    line();
}
