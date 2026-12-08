// RollExportTests.cpp — stage 4e.8: the numbers the curves of an exported
// roll are written in.

#include <JuceHeader.h>

#include "TestReport.h"
#include "../Source/Model/RollExport.h"
#include "../Source/Model/SlotPlan.h"
#include "../Source/Model/CurveEdit.h"
#include "../Source/Model/Project.h"
#include "../Source/Formats/BachRoll.h"
#include "../Source/Engine/Playing.h"

using namespace testreport;
using maket::Roll;
namespace transfer = maket::transfer;
namespace slots = maket::slots;
namespace curves = maket::curves;

namespace
{
    bool near (double a, double b)      { return std::abs (a - b) < 1.0e-6; }

    /** The project's table; one conTimbre voice with two notes that hold curves in slots 2, 3 and 5, and a text in slot 1. */
    Roll rollWithCurves()
    {
        Roll roll;
        maket::HeaderEntry table;
        table.name = "slotinfo";
        roll.header.push_back (table);
        roll.slotInfo = slots::Plan().slotInfo();
        maket::Voice voice;
        voice.name = "Vc";
        voice.clef = "F";
        voice.engine = slots::engineId (maket::playing::VoiceEngine::conTimbre);
        for (int c = 0; c < 2; ++c)
        {
            maket::Chord chord;
            chord.onset = 2000.0 * c;
            maket::Note note;
            note.cents = 4800.0;
            note.duration = 1000.0;
            note.velocity = 80;
            curves::setPoints (note, 2, { { 0.0, 0.25, 0.0 }, { 1000.0, 1.0, 0.3 } });
            if (c == 0) curves::setPoints (note, 3, { { 0.0, 0.5, 0.0 }, { 500.0, 0.65, 0.0 } });
            if (c == 1) curves::setPoints (note, 5, { { 0.0, 0.1, 0.0 }, { 1000.0, 0.9, 0.0 } });
            chord.notes.push_back (note);
            voice.chords.push_back (std::move (chord));
        }
        roll.voices.push_back (std::move (voice));
        return roll;
    }

    std::vector<curves::Point> pointsIn (const Roll& roll, int chord, int slot)    { return curves::pointsOf (roll.voices[0].chords[(size_t) chord].notes[0], slot); }

    juce::String rangeIn (const Roll& roll, int slot)
    {
        double low = 0.0, high = 0.0;
        return slots::rangeOf (roll, slot, low, high) ? transfer::rangeText (low, high) : juce::String ("none");
    }
}

void testRollExport (const juce::File& work)
{
    line ("## 29. A roll that leaves Maket: the numbers its curves are written in (stage 4e.8)");
    line();
    line ("| Check | Passed |");
    line ("| --- | --- |");

    const Roll roll = rollWithCurves();

    {
        const auto inUse = transfer::curveSlotsInUse (roll);
        bool ok = inUse.size() == 3 && inUse[0].number == 2 && inUse[0].notes == 2 && inUse[1].number == 3 && inUse[1].notes == 1 && inUse[2].number == 5
                  && near (inUse[0].low, 0.0) && near (inUse[0].high, 1.0) && inUse[0].name == "level";
        const auto asKept = transfer::ExportPlan::of ("maket", roll);
        const auto same = transfer::forExport (roll, asKept);
        ok = ok && asKept.ranges.empty() && asKept.changesNothing (roll) && maket::writeBachRollText (same) == maket::writeBachRollText (roll);
        checkRow (ok, "The curve slots that notes hold something in are found with their range and their number of notes; \"As Maket keeps them\" writes the roll as it is");
    }

    {
        const auto plan = transfer::ExportPlan::of ("scast", roll);
        const auto out = transfer::forExport (roll, plan);
        bool ok = plan.ranges.size() == 2 && ! plan.changesNothing (roll)
                  && near (pointsIn (out, 0, 2)[0].y, 31.75) && near (pointsIn (out, 0, 2)[1].y, 127.0) && near (pointsIn (out, 0, 2)[1].slope, 0.3) && near (pointsIn (out, 0, 2)[1].x, 1000.0)
                  && near (pointsIn (out, 0, 3)[0].y, 0.0) && near (pointsIn (out, 0, 3)[1].y, 6.0)
                  && near (pointsIn (out, 1, 5)[1].y, 0.9)
                  && rangeIn (out, 2) == "0 127" && rangeIn (out, 3) == "-20 20" && rangeIn (out, 5) == "0 1";
        // The roll itself is not touched, and the text in slot 1 and everything else is as it was.
        ok = ok && near (pointsIn (roll, 0, 2)[0].y, 0.25) && rangeIn (roll, 2) == "0 1" && out.voices[0].chords[0].notes[0].velocity == 80;
        checkRow (ok, "\"For ScAst\": slot 2 is written from 0 to 127 and slot 3 from -20 to +20 dB, times and bends as they were; the file's slot table names those ranges; "
                      "the other slots and the roll in Maket stay as they are");

        // Written and read again it plays the same: the range in the table tells what the numbers mean.
        Roll back;
        juce::StringArray remarks;
        const auto file = work.getChildFile ("export for scast 4e8.txt");
        ok = maket::writeBachRollFile (file, out).wasOk() && maket::readBachRollFile (file, back, remarks).wasOk() && rangeIn (back, 2) == "0 127";
        Roll played = roll, playedBack = back;
        maket::playing::toEngineUnits (played);
        maket::playing::toEngineUnits (playedBack);
        ok = ok && near (pointsIn (played, 0, 2)[0].y, pointsIn (playedBack, 0, 2)[0].y) && near (pointsIn (played, 0, 3)[1].y, pointsIn (playedBack, 0, 3)[1].y)
                && near (pointsIn (playedBack, 0, 3)[1].y, 6.0);
        checkRow (ok, "Such a file read back into Maket plays as the roll it was made from: the conTimbre dynamic and the gain come out the same");
    }

    {
        transfer::ExportPlan own;
        own.preset = "own";
        own.ranges[5] = { -1.0, 1.0 };
        own.ranges[2] = { 0.0, 100.0 };
        own.ranges[21] = { 0.0, 10.0 };         // no curve slot: left alone
        const auto out = transfer::forExport (roll, own);
        bool ok = near (pointsIn (out, 1, 5)[0].y, -0.8) && near (pointsIn (out, 1, 5)[1].y, 0.8) && near (pointsIn (out, 0, 2)[0].y, 25.0) && rangeIn (out, 5) == "-1 1"
                  && near (pointsIn (out, 0, 3)[1].y, 0.65) && out.slot (21) != nullptr && out.slot (21)->type == "text";
        // A file that was written from 0 to 127 can be written from 0 to 1 again.
        transfer::ExportPlan home;
        home.ranges[2] = { 0.0, 1.0 };
        const auto again = transfer::forExport (transfer::forExport (roll, transfer::ExportPlan::of ("scast", roll)), home);
        ok = ok && near (pointsIn (again, 0, 2)[0].y, 0.25) && rangeIn (again, 2) == "0 1";

        double low = 0.0, high = 0.0;
        ok = ok && transfer::readRange ("0 127", low, high).wasOk() && near (high, 127.0) && transfer::readRange (" -20 to 20 ", low, high).wasOk() && near (low, -20.0)
                && transfer::readRange ("0,5 1", low, high).wasOk() && near (low, 0.5)
                && transfer::readRange ("127", low, high).failed() && transfer::readRange ("1 0", low, high).failed() && transfer::readRange ("a b", low, high).failed()
                && transfer::readRange ("0 1 2", low, high).failed() && transfer::rangeText (-20.0, 20.0) == "-20 20" && transfer::rangeText (0.0, 0.5) == "0 0.5";
        // Stage 4e.9: the MIDI channels the file names can be typed at the export.
        std::vector<int> channels;
        transfer::ExportPlan withChannels;
        ok = ok && transfer::channelsText (roll) == "1" && transfer::readChannels ("3", 1, channels).wasOk() && transfer::readChannels ("1 2", 1, channels).failed()
                && transfer::readChannels ("17", 1, channels).failed() && transfer::readChannels ("x", 1, channels).failed() && withChannels.changesNothing (roll);
        withChannels.channels = { 3 };
        const auto other = transfer::forExport (roll, withChannels);
        ok = ok && ! withChannels.changesNothing (roll) && other.voices[0].midiChannel == 3 && maket::writeBachRollText (other).contains ("midichannels 3")
                && roll.voices[0].midiChannel == 1 && withChannels.toVar().getDynamicObject() != nullptr && ! withChannels.toVar().getDynamicObject()->hasProperty ("channels");
        checkRow (ok, "Own ranges: any bottom and top per curve slot, typed as two numbers; what is typed wrongly is refused with a reason; a slot that is no curve is left alone. The MIDI channel of every voice can be typed for one export (4e.9); it is not kept");

        transfer::ExportPlan read;
        read.fromVar (juce::JSON::parse (juce::JSON::toString (own.toVar())));
        ok = read.preset == "own" && read.ranges.size() == 3 && near (read.ranges[5].first, -1.0) && near (read.ranges[2].second, 100.0);
        const auto folder = work.getChildFile ("project export 4e8");
        maket::Project project;
        ok = ok && maket::Project::create (folder, 48000.0, 442.0, project).wasOk() && project.getExportPlan().preset == "maket"
                && project.setExportPlan (transfer::ExportPlan::of ("scast", roll)).wasOk();
        maket::Project opened;
        juce::StringArray remarks;
        ok = ok && maket::Project::open (folder, opened, remarks).wasOk() && opened.getExportPlan().preset == "scast" && opened.getExportPlan().ranges.size() == 2
                && near (opened.getExportPlan().ranges.at (2).second, 127.0);
        checkRow (ok, "The choice made at the last export is kept with the project (project.json) and offered again at the next");
    }

    line();
}
