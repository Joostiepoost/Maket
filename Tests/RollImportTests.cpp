// RollImportTests.cpp — stage 4e.9: the choices for a roll that comes in.

#include <JuceHeader.h>

#include "TestReport.h"
#include "../Source/Model/RollImport.h"
#include "../Source/Model/RollExport.h"
#include "../Source/Model/CurveEdit.h"
#include "../Source/Model/Project.h"
#include "../Source/Formats/BachRoll.h"

using namespace testreport;
using maket::Roll;
namespace transfer = maket::transfer;
namespace slots = maket::slots;
namespace curves = maket::curves;

namespace
{
    bool near (double a, double b)      { return std::abs (a - b) < 1.0e-6; }

    maket::SlotValue textSlot (int number, const juce::String& word)
    {
        maket::SlotValue slot;
        slot.number = number;
        slot.content.items.push_back (maket::Llll::makeSymbol (word));
        return slot;
    }

    /** A roll as ScAst writes one: slot 2 from 0 to 127, slot 3 in dB, a curve in slot 6 whose range the table does not
        name (heights up to 100), a text in slot 7; three voices on channels 1, 5 and 4. No voice names an engine. */
    Roll scastRoll()
    {
        Roll roll;
        maket::HeaderEntry table;
        table.name = "slotinfo";
        roll.header.push_back (table);
        roll.slotInfo = slots::Plan().slotInfo();
        const char* const names[] = { "Vl", "Lead", "Tape" };
        const int channels[] = { 1, 5, 4 };
        for (int v = 0; v < 3; ++v)
        {
            maket::Voice voice;
            voice.name = names[v];
            voice.clef = "G";
            voice.midiChannel = channels[v];
            maket::Chord chord;
            chord.onset = 500.0 * v;
            maket::Note note;
            note.cents = 6000.0 + 100.0 * v;
            note.duration = 1000.0;
            note.velocity = 90;
            if (v == 0) note.slots.push_back (textSlot (1, "ord"));
            curves::setPoints (note, 2, { { 0.0, 0.5, 0.0 }, { 1000.0, 1.0, 0.0 } });
            if (v == 0) curves::setPoints (note, 3, { { 0.0, 0.5, 0.0 }, { 1000.0, 0.75, 0.0 } });
            if (v == 1) curves::setPoints (note, 6, { { 0.0, 25.0, 0.0 }, { 1000.0, 100.0, 0.0 } });
            if (v == 1) note.slots.push_back (textSlot (7, "remark"));
            chord.notes.push_back (note);
            voice.chords.push_back (std::move (chord));
            roll.voices.push_back (std::move (voice));
        }
        roll = transfer::forExport (roll, transfer::ExportPlan::of ("scast", roll));        // slots 2 and 3 in ScAst's numbers
        for (auto& info : roll.slotInfo)
        {
            if (info.number == 6)       // no range named
                info.all.items.erase (std::remove_if (info.all.items.begin(), info.all.items.end(),
                                                      [] (const maket::Llll& item) { return item.isList() && item.size() >= 1 && item.items[0].isSymbol ("range"); }),
                                      info.all.items.end());
            if (info.number == 7)
            {
                info.type = "text";
                info.name = "remarks";
                for (auto& item : info.all.items)       // (the file is written from `all`)
                {
                    if (item.isList() && item.size() >= 2 && item.items[0].isSymbol ("type")) item.items[1] = maket::Llll::makeSymbol ("text");
                    if (item.isList() && item.size() >= 2 && item.items[0].isSymbol ("name")) item.items[1] = maket::Llll::makeSymbol ("remarks");
                }
            }
        }
        slots::writeMidiChannels (roll);
        return roll;
    }

    std::vector<curves::Point> pointsIn (const Roll& roll, int voice, int slot)    { return curves::pointsOf (roll.voices[(size_t) voice].chords[0].notes[0], slot); }
}

void testRollImport (const juce::File& work)
{
    line ("## 30. A roll that comes in: the choices of the import window (stage 4e.9)");
    line();
    line ("| Check | Passed |");
    line ("| --- | --- |");

    const Roll roll = scastRoll();
    const slots::Plan table;
    const juce::StringArray orchestra { "Violin", "Cello" };

    {
        std::map<int, int> moves;
        bool ok = transfer::readMoves ("6 to 3, 7>5; 12 4", moves).wasOk() && moves.size() == 3 && moves[6] == 3 && moves[7] == 5 && moves[12] == 4
                  && transfer::movesText (moves) == "6 to 3, 7 to 5, 12 to 4" && transfer::readMoves ("", moves).wasOk() && moves.empty()
                  && transfer::readMoves ("6 to 3, 6 to 4", moves).failed() && transfer::readMoves ("6 to 3, 5 to 3", moves).failed()
                  && transfer::readMoves ("3 to 3", moves).failed() && transfer::readMoves ("0 to 3", moves).failed() && transfer::readMoves ("six to 3", moves).failed()
                  && transfer::readMoves ("3 to 6, 6 to 3", moves).wasOk();
        transfer::ImportPlan plan;
        plan.name = "ScAst conTimbre roll";
        plan.engines = "channels";
        plan.voiceEngines["Tape"] = "synth";
        plan.voiceNames["Vl"] = "Violin";
        plan.applyTable = true;
        plan.moves[6] = 5;
        plan.ranges[6] = { 0.0, 100.0 };
        transfer::ImportPlan read;
        read.fromVar (juce::JSON::parse (juce::JSON::toString (plan.toVar())));
        ok = ok && read.name == plan.name && read.engines == "channels" && read.voiceEngines == plan.voiceEngines && read.voiceNames == plan.voiceNames && read.applyTable
                && read.moves == plan.moves && near (read.ranges[6].second, 100.0) && ! read.changesNothing() && transfer::ImportPlan().changesNothing();
        checkRow (ok, "The choices are a plan that can be written down and read back; moves are typed as \"6 to 3, 7 to 5\" and refused with a reason when a slot is moved "
                      "twice, two slots go to one number, or a number is not a slot; two slots may change places");
    }

    {
        transfer::ImportPlan plan;
        auto shown = transfer::preview (roll, plan, table, orchestra);
        // Maket's guess: the voice with a technique on conTimbre, the others on the synth. By channel: 1 conTimbre, 5 synth, 4 silent.
        bool ok = shown.voices.size() == 3 && shown.voices[0].engine == "conTimbre" && shown.voices[1].engine == "synth" && shown.voices[2].engine == "synth"
                  && shown.voices[2].byChannel == "silent" && shown.voices[0].channel == 1 && shown.voices[0].conTimbre && ! shown.voices[0].known && shown.lost.isEmpty();
        plan.engines = "channels";
        shown = transfer::preview (roll, plan, table, orchestra);
        ok = ok && shown.voices[1].engine == "synth" && shown.voices[2].engine == "silent";
        plan.engines = "midi";
        plan.voiceEngines["Vl"] = "conTimbre";
        plan.voiceNames["Vl"] = "Violin";
        shown = transfer::preview (roll, plan, table, orchestra);
        ok = ok && shown.voices[0].engine == "conTimbre" && shown.voices[0].becomes == "Violin" && shown.voices[1].engine == "midi" && shown.voices[2].engine == "midi"
                && shown.voices[1].becomes.isEmpty();
        checkRow (ok, "Before anything is done the window can show, voice by voice, what each choice gives: Maket's guess, the MIDI channels (ScAst's code), all voices on "
                      "one engine, a single voice on another; and which conTimbre voice the orchestra does not have, with the voice it becomes");

        // The curve in slot 6 names no range: its numbers go up to 100, so 0 to 127 is offered; a typed range counts.
        ok = shown.openRanges.size() == 1 && shown.openRanges[0].slot == 6 && near (shown.openRanges[0].high, 127.0) && shown.openRanges[0].notes == 1;
        plan.ranges[6] = { 0.0, 100.0 };
        plan.applyTable = true;
        shown = transfer::preview (roll, plan, table, orchestra);
        // With the project's table the text in slot 7 has no place (the project keeps a curve there).
        ok = ok && near (shown.openRanges[0].high, 100.0) && shown.lost.size() == 1 && shown.lost[0].startsWith ("slot 7 (remarks, text): 1 note loses it") && shown.notesLosing == 1;
        plan.moves[7] = 24;         // the annotation
        shown = transfer::preview (roll, plan, table, orchestra);
        ok = ok && shown.lost.isEmpty() && shown.notesLosing == 0;
        plan.moves[6] = 2;          // onto the level, which notes hold
        shown = transfer::preview (roll, plan, table, orchestra);
        ok = ok && shown.lost.size() == 1 && shown.notesLosing == 3;
        checkRow (ok, "A curve whose range the file does not name is offered a range by what its numbers look like; what the project's table has no place for is listed "
                      "as lost before anything is done, and a move to a slot that fits takes it off the list");
    }

    {
        transfer::ImportPlan plan;
        plan.engines = "channels";
        plan.voiceNames["Vl"] = "Violin";
        plan.voiceNames["Lead"] = "Cello";          // not a conTimbre voice: it keeps its name
        plan.applyTable = true;
        plan.moves[6] = 5;
        plan.moves[7] = 24;
        plan.ranges[6] = { 0.0, 100.0 };
        Roll in = roll;
        const auto done = transfer::apply (in, plan, table);
        bool ok = in.voices[0].engine == "conTimbre" && in.voices[1].engine == "synth" && in.voices[2].engine == "silent"
                  && in.voices[0].name == "Violin" && in.voices[1].name == "Lead" && done.renamed == 1 && done.tableApplied && done.notesLosing == 0 && done.moved == 2
                  && slots::follows (in, table)
                  // slot 2 came in from 0 to 127 and slot 3 in dB: both are kept from 0 to 1 again
                  && near (pointsIn (in, 0, 2)[0].y, 0.5) && near (pointsIn (in, 0, 2)[1].y, 1.0) && near (pointsIn (in, 0, 3)[1].y, 0.75)
                  // slot 6 went to slot 5, by the range that was given for it
                  && pointsIn (in, 1, 6).empty() && near (pointsIn (in, 1, 5)[0].y, 0.25) && near (pointsIn (in, 1, 5)[1].y, 1.0)
                  && in.voices[1].chords[0].notes[0].slot (24) != nullptr && in.voices[1].chords[0].notes[0].slot (7) == nullptr
                  && done.summary() == "the project's slot table applied, 2 slot contents moved, 1 voice renamed";
        // Without the project's table nothing is moved or rescaled; the engines are named all the same.
        transfer::ImportPlan plain;
        Roll asItIs = roll;
        const auto little = transfer::apply (asItIs, plain, table);
        ok = ok && ! little.tableApplied && little.moved == 0 && near (pointsIn (asItIs, 0, 2)[1].y, 127.0) && asItIs.voices[0].engine == "conTimbre" && asItIs.voices[2].engine == "synth"
                && little.summary().isEmpty();
        checkRow (ok, "Applying the choices: the engines are named, a conTimbre voice gets the orchestra's name, slots are moved, and with the project's table every curve is "
                      "brought to 0 to 1 by the range the file names or the one given; with the roll's own table the notes stay as the file has them");
    }

    {
        const auto source = work.getChildFile ("scast roll for import 4e9.txt");
        const auto folder = work.getChildFile ("project import 4e9");
        maket::Project project;
        transfer::ImportPlan plan;
        plan.name = "ScAst roll";
        plan.engines = "channels";
        plan.applyTable = true;
        plan.moves[6] = 5;
        plan.moves[7] = 24;
        juce::String id, plainId;
        juce::StringArray remarks;
        bool ok = maket::writeBachRollFile (source, roll).wasOk() && maket::Project::create (folder, 48000.0, 442.0, project).wasOk()
                  && project.importRoll (source, id, remarks, &plan).wasOk() && project.importRoll (source, plainId, remarks).wasOk();
        const auto* info = project.find (id);
        const auto* plainInfo = project.find (plainId);
        Roll kept, plainKept;
        ok = ok && info != nullptr && plainInfo != nullptr && info->engines == juce::StringArray ({ "conTimbre", "synth", "silent" }) && ! info->importPlan.isVoid()
                && plainInfo->engines.isEmpty() && plainInfo->importPlan.isVoid()
                && project.loadRoll (id, kept, remarks).wasOk() && project.loadRoll (plainId, plainKept, remarks).wasOk()
                && slots::follows (kept, project.getPlan()) && near (pointsIn (kept, 0, 2)[1].y, 1.0) && kept.voices[2].engine == "silent"
                && near (pointsIn (plainKept, 0, 2)[1].y, 127.0)
                && remarks.joinIntoString (" ").contains ("the project's slot table applied");
        checkRow (ok, "A roll imported with choices is kept in the project as they make it, with the engines of its voices; one imported without is kept as before this stage");

        // The file changes; "update from file" brings it in by the same choices, without asking.
        Roll changed = roll;
        changed.voices[0].chords[0].notes[0].cents = 7200.0;
        ok = maket::writeBachRollFile (source, changed).wasOk() && project.updateFromFile (id, remarks).wasOk() && project.loadRoll (id, kept, remarks).wasOk()
             && near (kept.voices[0].chords[0].notes[0].cents, 7200.0) && near (pointsIn (kept, 0, 2)[1].y, 1.0) && kept.voices[2].engine == "silent"
             && near (pointsIn (kept, 1, 5)[1].y, 100.0 / 127.0);
        // Presets and the last choices are kept with the project.
        transfer::ImportPlan other;
        other.engines = "synth";
        ok = ok && project.keepImportPlan (plan).wasOk() && project.keepImportPlan (other).wasOk() && project.getImportPresets().size() == 1
                && project.removeImportPreset ("nothing").failed();
        maket::Project opened;
        ok = ok && maket::Project::open (folder, opened, remarks).wasOk() && opened.getImportPresets().size() == 1 && opened.getImportPresets()[0].name == "ScAst roll"
                && opened.getImportPresets()[0].moves.size() == 2 && opened.getLastImportPlan().engines == "synth" && opened.find (id) != nullptr
                && ! opened.find (id)->importPlan.isVoid() && opened.removeImportPreset ("ScAst roll").wasOk() && opened.getImportPresets().empty();
        checkRow (ok, "\"Update from its file\" brings a changed file in by the choices the snippet came in with; named choices are kept as presets with the project, "
                      "and the last choices are offered again");
    }

    line();
}
