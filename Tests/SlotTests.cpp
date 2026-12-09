// SlotTests.cpp — stage 4e.1: the project's slot table, the engine of every
// voice, new snippets, and what a note keeps when it changes engine.

#include <JuceHeader.h>
#include <cmath>

#include "TestReport.h"
#include "../Source/Model/SlotPlan.h"
#include "../Source/Model/Project.h"
#include "../Source/Model/RollEdit.h"
#include "../Source/Formats/BachRoll.h"
#include "../Source/Engine/SurfaceNotes.h"

using namespace testreport;
using maket::Roll;
using maket::playing::VoiceEngine;
namespace slots = maket::slots;

namespace
{
    maket::SlotValue slotOf (int number, const juce::String& word)
    {
        maket::SlotValue s;
        s.number = number;
        s.content.items.push_back (maket::Llll::makeSymbol (word));
        return s;
    }

    /** A curve of two points: (0, a) and (500, b). */
    maket::SlotValue curveOf (int number, double a, double b)
    {
        maket::SlotValue s;
        s.number = number;
        for (auto point : { std::pair<double, double> { 0.0, a }, std::pair<double, double> { 500.0, b } })
        {
            maket::Llll p;
            p.items.push_back (maket::Llll::makeReal (point.first));
            p.items.push_back (maket::Llll::makeReal (point.second));
            p.items.push_back (maket::Llll::makeReal (0.0));
            s.content.items.push_back (std::move (p));
        }
        return s;
    }

    /** A note that holds something in the slots 1, 2, 3, 4, 7, 20 and 22. */
    maket::Note fullNote()
    {
        maket::Note n;
        n.cents = 6000.0;
        n.duration = 1000.0;
        n.slots = { slotOf (1, "ord"), curveOf (2, 0.2, 0.9), curveOf (3, 0.5, 0.75), slotOf (4, "detune"), curveOf (7, 0.0, 1.0), slotOf (20, "mf"), slotOf (22, "staccato") };
        return n;
    }

    juce::String slotNumbers (const maket::Note& n)
    {
        juce::StringArray all;
        for (const auto& s : n.slots) all.add (juce::String (s.number));
        return all.joinIntoString (" ");
    }

    /** Two voices, "Flute" on conTimbre and "Pad" on the synth, each with one full note; the project's table. */
    Roll twoEngines()
    {
        Roll roll;
        roll.slotInfo = slots::Plan().slotInfo();
        for (int v = 0; v < 2; ++v)
        {
            maket::Voice voice;
            voice.name = v == 0 ? "Flute" : "Pad";
            voice.clef = "G";
            voice.engine = slots::engineId (v == 0 ? VoiceEngine::conTimbre : VoiceEngine::synth);
            maket::Chord chord;
            chord.onset = v * 1000.0;
            chord.notes.push_back (fullNote());
            voice.chords.push_back (std::move (chord));
            roll.voices.push_back (std::move (voice));
        }
        return roll;
    }

    juce::String enginesAsText (const Roll& roll)
    {
        juce::StringArray all;
        for (auto e : slots::enginesOf (roll)) all.add (slots::engineId (e));
        return all.joinIntoString (" ");
    }

    /** Every y of the curves of one slot, in the order of the notes. */
    std::vector<double> curveValues (const Roll& roll, int number)
    {
        std::vector<double> all;
        for (const auto& voice : roll.voices)
            for (const auto& chord : voice.chords)
                for (const auto& note : chord.notes)
                    if (const auto* s = note.slot (number))
                        for (const auto& point : s->content.items)
                            if (point.isList() && point.size() >= 2 && point[1].isNumber()) all.push_back (point[1].value);
        return all;
    }

    int notesWith (const Roll& roll, int number)
    {
        int count = 0;
        for (const auto& voice : roll.voices)
            for (const auto& chord : voice.chords)
                for (const auto& note : chord.notes)
                    if (note.slot (number) != nullptr) ++count;
        return count;
    }
}

void testSlots (const juce::File& work, const juce::File& temp)
{
    line ("## 22. Slots and engines (stage 4e.1)");
    line();
    line ("A roll file has one slot table for all its voices (bach's rule). Maket gives every voice an engine, kept with the snippet beside the roll, "
          "and one slot table per project in which every engine reads its own slots.");
    line();
    line ("| Check | Passed |");
    line ("| --- | --- |");

    // --- The standard table ---
    {
        const slots::Plan plan;
        juce::String keys, kinds;
        for (const auto& p : plan.all()) { keys << (p.key.isEmpty() ? juce::String ("-") : p.key); kinds << p.kind.substring (0, 1); }
        int lanes = 0;
        for (int n : plan.slotsOf (VoiceEngine::midi)) if (plan.labelFor (n, VoiceEngine::midi).startsWith ("lane")) ++lanes;
        const bool ok = plan.all().size() == 30
                        && keys == "tmvopiwxcbnyujk----dlrha------"
                        && kinds == "tfflfffffffffffffffdtantffffff"
                        && plan.labelFor (1, VoiceEngine::conTimbre) == "program" && plan.labelFor (3, VoiceEngine::conTimbre) == "gain"
                        && plan.labelFor (3, VoiceEngine::synth) == "waveshape" && plan.labelFor (5, VoiceEngine::synth) == "cutoff"
                        && plan.labelFor (2, VoiceEngine::midi) == "CC1" && plan.labelFor (3, VoiceEngine::midi) == "CC11"
                        && plan.labelFor (5, VoiceEngine::conTimbre).isEmpty() && plan.labelFor (21, VoiceEngine::conTimbre) == "lyrics"
                        && lanes == 21 && plan.slotsOf (VoiceEngine::silent).size() == 5;
        checkRow (ok, "The standard table: 30 slots; 1 a text, 2 and 3 curves, 4 a message, 20 to 24 dynamics, lyrics, articulations, notehead and annotation; "
                      "the keys T M V O P I, W X C B N Y U J K for the lanes 7 to 15, D L R H A; every engine names its own slots; a VSTi/MIDI voice has 21 lanes");
    }

    // --- Written as bach's slotinfo ---
    {
        Roll roll;
        roll.slotInfo = slots::Plan().slotInfo();
        maket::Voice voice;
        voice.clef = "G";
        roll.voices.push_back (voice);
        const auto file = work.getChildFile ("slot table 4e1.txt");
        Roll back;
        juce::StringArray remarks;
        bool ok = maket::writeBachRollFile (file, roll).wasOk() && maket::readBachRollFile (file, back, remarks).wasOk();
        ok = ok && back.slotInfo.size() == 30 && slots::follows (back, slots::Plan());
        double low = -1.0, high = -1.0;
        ok = ok && slots::rangeOf (back, 2, low, high) && slots::isRange (low, high, 0.0, 1.0);
        if (ok)
        {
            const auto* two = back.slot (2);
            const auto* one = back.slot (1);
            const auto* seven = back.slot (7);
            ok = two != nullptr && two->type == "function" && two->key == "m" && two->temporalMode == "milliseconds"
                 && one != nullptr && one->type == "text" && one->name == "sound"
                 && seven != nullptr && seven->name == "lane 7" && seven->key == "w";
        }
        ok = ok && maket::writeBachRollText (back) == maket::writeBachRollText (roll);
        const auto text = file.loadFileAsString().removeCharacters ("\r\n\t ");
        ok = ok && text.contains ("[2[namelevel][typefunction][keym][range0.01.0]") && text.contains ("[temporalmodemilliseconds]");
        checkRow (ok, "The table is written as bach's `slotinfo` and read back the same: 30 slots, the curves from 0 to 1 with their points in milliseconds, neutral names (sound, level, lane 7)");
    }

    // --- Slots of the open type ---
    {
        slots::Plan plan;
        const size_t freeBefore = plan.freeNumbers().size();
        bool ok = freeBefore == 19 && plan.freeNumbers().front() == 30;
        ok = ok && plan.add (3, "bow", "function").failed()                 // not a lane
                && plan.add (30, "", "text").failed()                       // no name
                && plan.add (30, "bow", "sound file").failed()              // not a kind of the open type
                && plan.add (30, "bow pressure", "function").wasOk()
                && plan.add (29, "string", "text").wasOk()
                && plan.add (30, "again", "text").failed();                 // taken
        ok = ok && plan.freeNumbers().size() == freeBefore - 2
                && plan.labelFor (30, VoiceEngine::open) == "bow pressure" && plan.labelFor (29, VoiceEngine::open) == "string"
                && plan.labelFor (30, VoiceEngine::midi) == "lane 30"       // a curve still serves a VSTi/MIDI voice as a lane
                && plan.labelFor (29, VoiceEngine::midi).isEmpty() && plan.labelFor (29, VoiceEngine::conTimbre).isEmpty();
        slots::Plan again;
        again.fromVar (plan.toVar());
        ok = ok && again.labelFor (30, VoiceEngine::open) == "bow pressure" && again.slot (29) != nullptr && again.slot (29)->kind == "text";
        ok = ok && again.remove (29) && ! again.remove (29) && ! again.remove (5) && again.slot (29)->kind == "function" && again.slot (29)->name == "lane 29";
        checkRow (ok, "A slot for the open type takes a free lane (7 to 19, 25 to 30): refused on another number, without a name, of another kind, or twice; it is kept and read back; taken out, the number is a lane again");
    }

    // --- A new snippet in a project ---
    const auto folder = work.getChildFile ("project slots 4e1");
    juce::String newId;
    {
        maket::Project project;
        bool ok = maket::Project::create (folder, 48000.0, 442.0, project).wasOk();
        ok = ok && project.addSlot (30, "bow pressure", "function").wasOk();
        const auto voices = maket::Project::voicesFromLines ("Flute, G\nCello, f\n\nPiano, FG\nHorn\nSmith, John");
        ok = ok && voices.size() == 5 && voices[1].name == "Cello" && voices[1].clef == "F" && voices[2].clef == "FG"
                && voices[3].name == "Horn" && voices[3].clef == "G" && voices[4].name == "Smith, John" && voices[4].clef == "G";
        ok = ok && project.newRoll ("", voices, VoiceEngine::conTimbre, newId).failed()
                && project.newRoll ("empty", {}, VoiceEngine::conTimbre, newId).failed()
                && project.newRoll ("First idea", { voices[0], voices[1] }, VoiceEngine::conTimbre, newId).wasOk();
        Roll roll;
        juce::StringArray remarks;
        ok = ok && project.loadRoll (newId, roll, remarks).wasOk() && roll.voices.size() == 2
                && roll.voices[0].name == "Flute" && roll.voices[1].name == "Cello" && roll.voices[1].clef == "F"
                && roll.voices[0].midiChannel == 1 && enginesAsText (roll) == "conTimbre conTimbre"
                && slots::follows (roll, project.getPlan()) && roll.slot (30) != nullptr && roll.slot (30)->name == "bow pressure"
                && project.getVoices().contains ("Flute") && project.getVoices().contains ("Cello");
        juce::String synthId;
        ok = ok && project.newRoll ("Pad", { { "", "FG" } }, VoiceEngine::synth, synthId).wasOk();
        Roll pad;
        ok = ok && project.loadRoll (synthId, pad, remarks).wasOk() && enginesAsText (pad) == "synth" && pad.voices[0].midiChannel == 5 && pad.voices[0].clef == "FG";
        // The soundfont player has its channel too (6), and a voice already on a channel of its new engine keeps it.
        {
            Roll codes = pad;
            slots::setEngine (codes, 0, VoiceEngine::soundfont, false);
            ok = ok && codes.voices[0].midiChannel == 6;
            codes.voices[0].midiChannel = 3;
            slots::setEngine (codes, 0, VoiceEngine::synth, false);
            ok = ok && codes.voices[0].midiChannel == 3;
            codes.voices[0].midiChannel = 11;
            slots::setEngine (codes, 0, VoiceEngine::open, false);
            ok = ok && codes.voices[0].midiChannel == 7;
        }
        checkRow (ok, "A new snippet: a name and one voice at least are asked; it has the project's table (with the slot added for the open type), its voices with their names and clefs, "
                      "every voice on the engine of its type, with the MIDI channel ScAst knows that engine by; the names of conTimbre voices join the project's list for the ePlayer");
    }

    // --- The engine of a voice is kept with the snippet ---
    {
        maket::Project project;
        juce::StringArray remarks;
        bool ok = maket::Project::open (folder, project, remarks).wasOk() && project.getPlan().labelFor (30, VoiceEngine::open) == "bow pressure";
        Roll roll;
        ok = ok && project.loadRoll (newId, roll, remarks).wasOk() && enginesAsText (roll) == "conTimbre conTimbre";
        if (ok)
        {
            slots::setEngine (roll, 1, VoiceEngine::midi, true);
            ok = project.saveRoll (newId, roll).wasOk();
        }
        maket::Project second;
        Roll back;
        ok = ok && maket::Project::open (folder, second, remarks).wasOk() && second.loadRoll (newId, back, remarks).wasOk()
                && enginesAsText (back) == "conTimbre midi" && back.voices[1].midiChannel == 2;
        const auto text = second.rollFile (newId).loadFileAsString();
        ok = ok && text.removeCharacters ("\r\n\t ").contains ("[midichannels12]") && ! text.contains ("conTimbre") && ! text.containsIgnoreCase ("engine");
        // A roll that names no engine: Maket's guess, as before this stage.
        Roll loose = twoEngines();
        for (auto& voice : loose.voices) voice.engine.clear();
        loose.voices[1].chords[0].notes[0].slots.erase (loose.voices[1].chords[0].notes[0].slots.begin());      // the pad's note names no technique in slot 1
        ok = ok && enginesAsText (loose) == "conTimbre synth";
        checkRow (ok, "The engine of every voice is kept with the snippet, beside its roll: after closing and opening the project the voices are on the engines chosen; "
                      "the roll file itself stays a plain bach roll, with the engine told by the MIDI channel only");
    }

    // --- A note that changes engine ---
    {
        Roll roll = twoEngines();
        bool ok = slots::slotsLostBy (roll, 0, VoiceEngine::synth) == 4 && slots::slotsLostBy (roll, 0, VoiceEngine::silent) == 0
                  && slots::slotsLostBy (roll, 0, VoiceEngine::conTimbre) == 0;
        Roll kept = roll;
        ok = ok && slots::setEngine (kept, 0, VoiceEngine::synth, false) == 0 && slotNumbers (kept.voices[0].chords[0].notes[0]) == "1 2 3 4 7 20 22"
                && enginesAsText (kept) == "synth synth";
        Roll emptied = roll;
        ok = ok && slots::setEngine (emptied, 0, VoiceEngine::synth, true) == 4 && slotNumbers (emptied.voices[0].chords[0].notes[0]) == "2 20 22"
                && slotNumbers (emptied.voices[1].chords[0].notes[0]) == "1 2 3 4 7 20 22" && emptied.voices[0].midiChannel == 5;
        Roll silent = roll;
        ok = ok && slots::setEngine (silent, 0, VoiceEngine::silent, true) == 0 && slotNumbers (silent.voices[0].chords[0].notes[0]) == "1 2 3 4 7 20 22"
                && silent.voices[0].midiChannel == 4;

        // Copied from the flute (conTimbre) and pasted into the pad (synth): the engine slots go; pasted into the flute itself: they stay.
        maket::RollSelection chosen;
        chosen.notes.insert ({ 0, 0, 0 });
        const auto clip = maket::edit::copy (roll, chosen);
        Roll other = roll, own = roll;
        maket::RollSelection pasted;
        ok = ok && maket::edit::paste (other, pasted, clip, false, 3000.0, 1) && other.voices[1].chords.size() == 2
                && slotNumbers (other.voices[1].chords[1].notes[0]) == "2 20 22";
        ok = ok && maket::edit::paste (own, pasted, clip, false, 3000.0, 0) && own.voices[0].chords.size() == 2
                && slotNumbers (own.voices[0].chords[1].notes[0]) == "1 2 3 4 7 20 22";
        checkRow (ok, "A voice or a note that goes to another engine keeps slot 2 (the level) and the slots 20 to 24, and loses its other slots, when that is asked: "
                      "a voice put on another engine (or left as it is: \"Keep them\"), a note pasted into a voice of another engine; a silent voice takes nothing away");
    }

    // --- ScAst's MIDI channels; the project's table over an older roll ---
    {
        const auto file = temp.getChildFile ("Roll view 2").getChildFile ("roll txt").getChildFile ("Mixed_roll_example_01h.txt");
        Roll roll;
        juce::StringArray remarks;
        bool ok = maket::readBachRollFile (file, roll, remarks).wasOk() && roll.voices.size() == 18;
        Roll byChannel = roll;
        ok = ok && slots::enginesFromChannels (byChannel) > 0
                && enginesAsText (byChannel) == "silent silent synth synth midi midi silent midi midi synth synth conTimbre conTimbre soundfont soundfont conTimbre open open"
                && slots::enginesFromChannels (byChannel) == 0
                && maket::writeBachRollText (byChannel) == maket::writeBachRollText (roll);         // nothing in the file changes
        checkRow (ok, "\"Engines from the MIDI channels\" on the mixed roll of ScAst: 1 conTimbre; 2 VSTi/MIDI; 3 and 5 the synth; 4 silent; 6 the soundfont player; 7 and 8 open. The roll's file stays as it was");

        const slots::Plan plan;
        const auto fit = slots::examine (roll, plan);
        bool lost29 = false, lost30 = false, scaled2 = false, scaled3 = false, kept1 = false;
        for (const auto& l : fit.lines)
        {
            if (l.number == 29) lost29 = ! l.kept;
            if (l.number == 30) lost30 = ! l.kept;
            if (l.number == 2) scaled2 = l.kept && l.rescaled;
            if (l.number == 3) scaled3 = l.kept && l.rescaled;
            if (l.number == 1) kept1 = l.kept && ! l.rescaled;
        }
        const int with1 = notesWith (roll, 1), with29 = notesWith (roll, 29), with30 = notesWith (roll, 30);
        ok = ! slots::follows (roll, plan) && kept1 && scaled2 && scaled3 && with29 + with30 > 0 && (with29 == 0 || lost29) && (with30 == 0 || lost30)
             && fit.notesLosing >= with29 && fit.summary().contains ("LOST");
        Roll applied = roll;
        slots::apply (applied, plan);
        const auto before2 = curveValues (roll, 2), after2 = curveValues (applied, 2), before3 = curveValues (roll, 3), after3 = curveValues (applied, 3);
        ok = ok && slots::follows (applied, plan) && notesWith (applied, 1) == with1 && notesWith (applied, 29) == 0 && notesWith (applied, 30) == 0
                && applied.numNotes() == roll.numNotes() && ! before2.empty() && before2.size() == after2.size() && ! before3.empty() && before3.size() == after3.size();
        for (size_t i = 0; ok && i < before2.size(); ++i) ok = std::abs (after2[i] - before2[i] / 127.0) < 1.0e-9;
        for (size_t i = 0; ok && i < before3.size(); ++i) ok = std::abs (after3[i] - (before3[i] + 20.0) / 40.0) < 1.0e-9;
        // Written and read, it is still the project's table.
        const auto out = work.getChildFile ("mixed with the table 4e1.txt");
        Roll back;
        ok = ok && maket::writeBachRollFile (out, applied).wasOk() && maket::readBachRollFile (out, back, remarks).wasOk() && slots::follows (back, plan)
                && back.numNotes() == roll.numNotes();
        checkRow (ok, "\"Apply the project's slot table\" on that roll: first the list of what is kept, brought to 0 to 1, or LOST (its slots 29 and 30, messages where the table has lanes); "
                      "then every curve of slot 2 is its old value divided by 127, of slot 3 its dB from -20 to +20 brought to 0 to 1; no note is lost");

        // What the engines are told is the same before and after.
        Roll playedBefore = roll, playedAfter = applied;
        maket::playing::toEngineUnits (playedBefore);
        maket::playing::toEngineUnits (playedAfter);
        const auto p2 = curveValues (playedBefore, 2), q2 = curveValues (playedAfter, 2), p3 = curveValues (playedBefore, 3), q3 = curveValues (playedAfter, 3);
        ok = p2.size() == q2.size() && p3.size() == q3.size() && p2 == before2 && p3 == before3;
        for (size_t i = 0; ok && i < p2.size(); ++i) ok = std::abs (p2[i] - q2[i]) < 1.0e-6;
        for (size_t i = 0; ok && i < p3.size(); ++i) ok = std::abs (p3[i] - q3[i]) < 1.0e-6;
        Roll twice = playedAfter;
        maket::playing::toEngineUnits (twice);
        ok = ok && curveValues (twice, 2) == q2 && curveValues (twice, 3) == q3;
        checkRow (ok, "Played, a roll sounds the same with its own table and with the project's: the engines get slot 2 from 0 to 127 and slot 3 in dB from whichever range the roll's table gives");
    }

    // --- Engines that do not exist yet stay silent ---
    {
        Roll roll = twoEngines();
        roll.voices[0].engine = slots::engineId (VoiceEngine::soundfont);
        roll.voices[1].engine = slots::engineId (VoiceEngine::midi);
        const auto engines = slots::enginesOf (roll);
        const auto prepared = maket::playing::prepare (roll, engines);
        // (Stage 4g.2: the soundfont engine exists; its voice's note is ready for its player.)
        bool ok = prepared.conTimbre.numNotes() == 0 && prepared.synth.numNotes() == 0 && prepared.soundfont.numNotes() == 1;
        maket::NoteBlock block;
        block.roll = std::make_shared<const Roll> (roll);
        block.length = 5000.0;
        const auto made = maket::rollOfNoteBlocks ({ block }, { "Flute", "Pad" });
        ok = ok && made.roll.numNotes() == 1 && made.roll.voices.back().numNotes() == 1 && made.unknownVoices.isEmpty();
        roll.voices[1].engine = slots::engineId (VoiceEngine::synth);
        block.roll = std::make_shared<const Roll> (roll);
        const auto one = maket::rollOfNoteBlocks ({ block }, { "Flute", "Pad" });
        ok = ok && one.roll.numNotes() == 2 && ! slots::sounds (VoiceEngine::open) && ! slots::sounds (VoiceEngine::midi) && slots::sounds (VoiceEngine::synth)
                && slots::sounds (VoiceEngine::soundfont);
        checkRow (ok, "A voice on VSTi/MIDI or on the open type is kept and shown, and silent when played, in a snippet and on the build surface, until its engine exists; "
                      "a voice on the soundfont player sounds from stage 4g.2 on");
    }

    line();
}
