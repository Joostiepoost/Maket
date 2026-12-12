// InstrumentTests.cpp — stage 7a: the project's list of instruments; stage 7b: a voice plays on an instrument;
// stage 7e: the ePlayer's address in the project, and conTimbre instruments addressed by pitch.

#include "TestReport.h"
#include "../Source/Engine/ConTimbreMapping.h"
#include "../Source/Engine/Playing.h"
#include "../Source/Formats/LlllText.h"
#include "../Source/Engine/SurfaceNotes.h"
#include "../Source/Engine/Synth.h"
#include "../Source/Model/Project.h"
#include "../Source/Model/RollEdit.h"
#include "../Source/Model/SlotEdit.h"
#include "../Source/Model/SlotPlan.h"
#include "../Source/Model/VoiceEdit.h"

#include <cmath>
#include <limits>

using namespace testreport;
using maket::Roll;
using maket::playing::VoiceEngine;

namespace
{
    const double forever = std::numeric_limits<double>::max();

    const maket::Project::Instrument* named (const std::vector<maket::Project::Instrument>& list, const juce::String& name, VoiceEngine engine)
    {
        for (const auto& one : list)
            if (one.name == name && one.engine == engine) return &one;
        return nullptr;
    }
}

void testInstruments (const juce::File& temp)
{
    line ("## 35. The project's instruments (stages 7a, 7b and 7e)");
    line();
    line ("A project has one list of instruments: what its voices play on. An instrument on conTimbre has the number of its voice in the ePlayer; "
          "one on the synth or on a soundfont can have a level of its own. A voice finds its instrument by its name, and the list makes itself from the rolls. "
          "From stage 7b on a voice can be pointed at another instrument, a renamed voice keeps its instrument, and an instrument that Maket made and that "
          "nothing uses any more goes by itself. From stage 7e on the project keeps the address of its ePlayer, and a conTimbre instrument can have "
          "its notes addressed by pitch in place of by number.");
    line();
    line ("| Check | Result |");
    line ("|---|---|");

    const auto folder = temp.getChildFile ("Project with instruments");
    folder.deleteRecursively();
    maket::Project project;
    juce::String id;
    Roll roll;
    juce::StringArray remarks;
    bool made = maket::Project::create (folder, 48000.0, 442.0, project).wasOk() && project.getInstruments().empty()
                && project.newRoll ("First", { { "cello", "F" }, { "flute", "G" }, { "lead", "G" }, { "organ", "G" } }, VoiceEngine::conTimbre, id).wasOk()
                && project.loadRoll (id, roll, remarks).wasOk();

    // --- The list makes itself ---
    {
        maket::slots::setEngine (roll, 2, VoiceEngine::synth, true);
        maket::slots::setEngine (roll, 3, VoiceEngine::soundfont, true);
        maket::edit::insertChord (roll, 0, 0.0, 4800.0, 500.0, 90);
        maket::edit::insertChord (roll, 2, 0.0, 6000.0, 500.0, 90);
        maket::edit::insertChord (roll, 3, 0.0, 6000.0, 500.0, 90);
        bool ok = made && project.saveRoll (id, roll).wasOk();
        const auto list = project.getInstruments();
        const auto* cello = named (list, "cello", VoiceEngine::conTimbre);
        const auto* flute = named (list, "flute", VoiceEngine::conTimbre);
        const auto* lead = named (list, "lead", VoiceEngine::synth);
        const auto* organ = named (list, "organ", VoiceEngine::soundfont);
        ok = ok && cello != nullptr && cello->number == 1 && cello->usedBy == 1 && flute != nullptr && flute->number == 2
                && lead != nullptr && lead->number == 0 && lead->level < maket::Project::noLevel + 1.0 && lead->usedBy == 1
                && organ != nullptr && organ->usedBy == 1 && project.voiceNumber ("flute") == 2;
        // Stage 7b: the voices that began on conTimbre leave nothing behind there: Maket made those lines, and nothing uses them.
        ok = ok && named (list, "lead", VoiceEngine::conTimbre) == nullptr && named (list, "organ", VoiceEngine::conTimbre) == nullptr
                && project.getVoices().size() == 2 && list.size() == 4 && ! cello->byHand && cello->voices == 1;
        // A second snippet with a new name: its instrument comes when it is kept; a name that is there is not listed twice.
        juce::String second;
        Roll other;
        ok = ok && project.newRoll ("Second", { { "cello", "F" }, { "pad", "G" } }, VoiceEngine::synth, second).wasOk() && project.loadRoll (second, other, remarks).wasOk();
        maket::slots::setEngine (other, 0, VoiceEngine::conTimbre, true);
        ok = ok && project.saveRoll (second, other).wasOk();
        const auto after = project.getInstruments();
        ok = ok && named (after, "pad", VoiceEngine::synth) != nullptr && named (after, "cello", VoiceEngine::conTimbre) != nullptr
                && named (after, "cello", VoiceEngine::conTimbre)->usedBy == 2 && named (after, "cello", VoiceEngine::conTimbre)->number == 1;
        checkRow (ok, "The list makes itself: a voice on conTimbre gets the ePlayer's voice of its place, a voice on the synth or on a soundfont an instrument of its engine; "
                      "a second snippet shares the instruments it names, and each instrument tells how many snippets use it. "
                      "A voice that goes from conTimbre to the synth leaves no line behind on conTimbre (stage 7b)");
    }

    // --- Changed by hand ---
    {
        bool ok = project.setInstrumentNumber ("flute", 7).wasOk() && project.voiceNumber ("flute") == 7 && project.voiceNumber ("cello") == 1
                  && project.setInstrumentNumber ("flute", 1).failed()                                          // taken by the cello
                  && project.setInstrumentNumber ("flute", 0).failed() && project.setInstrumentNumber ("nobody", 4).failed()
                  && project.addInstrument ("harp", VoiceEngine::conTimbre).wasOk() && project.voiceNumber ("harp") == 2                // the first free number
                  && project.removeInstrument ("harp", VoiceEngine::conTimbre).wasOk() && project.voiceNumber ("harp") == 0 && project.voiceNumber ("flute") == 7
                  && project.removeInstrument ("harp", VoiceEngine::conTimbre).failed()
                  && project.renameInstrument ("flute", VoiceEngine::conTimbre, "piccolo").wasOk() && project.voiceNumber ("piccolo") == 7 && project.voiceNumber ("flute") == 0
                  && project.renameInstrument ("piccolo", VoiceEngine::conTimbre, "cello").failed()
                  && project.addInstrument ("horn", VoiceEngine::conTimbre).wasOk() && project.voiceNumber ("horn") == 2      // the first free number
                  && project.addInstrument ("tuba", VoiceEngine::conTimbre, 12).wasOk() && project.voiceNumber ("tuba") == 12
                  && project.addInstrument ("tuba", VoiceEngine::conTimbre).failed() && project.addInstrument ("", VoiceEngine::synth).failed()
                  && project.addInstrument ("bell", VoiceEngine::synth).wasOk() && project.addInstrument ("bell", VoiceEngine::synth).failed();
        // Levels: for the synth's and the soundfonts' only, within reason; given back to the preference by `noLevel`.
        ok = ok && project.setInstrumentLevel ("lead", VoiceEngine::synth, -24.0).wasOk() && project.setInstrumentLevel ("organ", VoiceEngine::soundfont, -6.0).wasOk()
                && project.setInstrumentLevel ("lead", VoiceEngine::synth, 40.0).failed() && project.setInstrumentLevel ("cello", VoiceEngine::conTimbre, -6.0).failed()
                && project.setInstrumentLevel ("pad", VoiceEngine::synth, -3.0).wasOk() && project.setInstrumentLevel ("pad", VoiceEngine::synth, maket::Project::noLevel).wasOk();
        const auto levels = project.instrumentLevels();
        ok = ok && levels.size() == 2 && std::abs (levels.at (maket::levelKey (VoiceEngine::synth, "lead")) + 24.0) < 1.0e-9
                && std::abs (levels.at (maket::levelKey (VoiceEngine::soundfont, "organ")) + 6.0) < 1.0e-9;

        // Kept with the project.
        maket::Project again;
        juce::StringArray said;
        ok = ok && maket::Project::open (folder, again, said).wasOk();
        const auto list = again.getInstruments();
        ok = ok && again.voiceNumber ("piccolo") == 7 && again.voiceNumber ("tuba") == 12 && again.voiceNumber ("horn") == 2 && again.instrumentLevels() == levels
                && named (list, "bell", VoiceEngine::synth) != nullptr && named (list, "bell", VoiceEngine::synth)->usedBy == 0
                && named (list, "lead", VoiceEngine::synth) != nullptr && named (list, "lead", VoiceEngine::synth)->usedBy == 1
                && named (list, "lead", VoiceEngine::conTimbre) == nullptr && list.size() == project.getInstruments().size();
        // Stage 7b: what was set by hand is marked so, and the mark is kept; the voice "flute" plays on the renamed instrument.
        ok = ok && named (list, "piccolo", VoiceEngine::conTimbre)->byHand && named (list, "bell", VoiceEngine::synth)->byHand && named (list, "lead", VoiceEngine::synth)->byHand
                && ! named (list, "cello", VoiceEngine::conTimbre)->byHand && named (list, "piccolo", VoiceEngine::conTimbre)->usedBy == 1;
        ok = ok && project.loadRoll (id, roll, remarks).wasOk() && roll.voices[1].name == "flute" && roll.voices[1].playsOn() == "piccolo";
        checkRow (ok, "An instrument is added, renamed, taken away and given another voice of the ePlayer by hand; a number that is taken is refused and the others keep theirs. "
                      "A level is set for an instrument on the synth or on a soundfont, between -60 and +12 dB. All of it is kept with the project");
    }

    // --- Played ---
    {
        // The roll of the first snippet through the project's list: the cello on voice1, the lead and the organ with their levels.
        const auto engines = maket::slots::enginesOf (roll);
        maket::NoteBlock whole;
        whole.roll = std::make_shared<const Roll> (roll);
        whole.engines = engines;
        whole.length = 1.0e9;
        const auto made2 = maket::rollOfNoteBlocks ({ whole }, project.getVoices(), project.instrumentLevels());
        const auto own = maket::playing::synthNotesForPass (maket::playing::prepare (made2.roll, made2.engines), 0.0, forever);
        bool ok = made2.unknownVoices.isEmpty() && own.size() == 2 && made2.roll.voices[0].numNotes() == 1;
        double leadGain = -2.0, organGain = -2.0;
        for (const auto& n : own) (n.soundfont ? organGain : leadGain) = n.gain;
        ok = ok && std::abs (leadGain - std::pow (10.0, -24.0 / 20.0)) < 1.0e-9 && std::abs (organGain - std::pow (10.0, -6.0 / 20.0)) < 1.0e-9;
        // Without levels the notes have none of their own: the players' level, the preference, counts.
        const auto plain = maket::playing::synthNotesForPass (maket::playing::prepare (maket::rollOfNoteBlocks ({ whole }, project.getVoices()).roll, made2.engines), 0.0, forever);
        ok = ok && plain.size() == 2 && plain[0].gain < 0.0 && plain[1].gain < 0.0;
        // And the synth sounds a note at its instrument's level, whatever its own level is set to.
        auto loudnessOf = [] (double gain, double playerLevel)
        {
            maket::Synth synth;
            synth.prepare (48000.0);
            synth.setLevel (playerLevel);
            maket::SynthNote n;
            n.start = 0.0; n.end = 400.0; n.cents = 6900.0; n.velocity = 127; n.gain = gain;
            synth.addNotes ({ n });
            std::vector<float> out (9600, 0.0f);
            for (int done = 0; done < 9600; done += 480) synth.render (out.data() + done, nullptr, 480, done * 1000.0 / 48000.0);
            float peak = 0.0f;
            for (int i = 4800; i < 9600; ++i) peak = std::max (peak, std::abs (out[(size_t) i]));
            return (double) peak;
        };
        const double byPreference = loudnessOf (-1.0, -18.0), byInstrument = loudnessOf (std::pow (10.0, -24.0 / 20.0), -18.0), elsewhere = loudnessOf (std::pow (10.0, -24.0 / 20.0), 0.0);
        ok = ok && byPreference > 0.0 && std::abs (byInstrument / byPreference - 0.501) < 0.01 && std::abs (elsewhere - byInstrument) < 1.0e-6;
        // A conTimbre voice whose instrument was taken away is told and silent; a voice without a name never takes an empty line's number.
        Roll loose = roll;
        loose.voices[0].name = "";
        whole.roll = std::make_shared<const Roll> (loose);
        const auto nameless = maket::rollOfNoteBlocks ({ whole }, { "cello", "", "x" }, {});
        ok = ok && nameless.roll.voices[1].chords.empty() && nameless.conTimbreNotes == 0;
        checkRow (ok, "Played: a conTimbre voice goes to the ePlayer's voice of its instrument; the notes of a synth voice and of a soundfont voice carry their "
                      "instrument's level (-24 dB is half of -18 dB), and without one the level of the preferences counts");
    }

    folder.deleteRecursively();

    // ================= Stage 7b =================
    const auto folderB = temp.getChildFile ("Project with voices on instruments");
    folderB.deleteRecursively();
    maket::Project p;
    juce::String a, b;
    Roll rollA, rollB;
    const auto conTimbre = VoiceEngine::conTimbre;
    bool madeB = maket::Project::create (folderB, 48000.0, 442.0, p).wasOk()
                 && p.newRoll ("A", { { "violin", "G" }, { "viola", "C" } }, conTimbre, a).wasOk() && p.loadRoll (a, rollA, remarks).wasOk()
                 && p.newRoll ("B", { { "violin", "G" } }, conTimbre, b).wasOk() && p.loadRoll (b, rollB, remarks).wasOk();
    maket::edit::insertChord (rollA, 0, 0.0, 6700.0, 500.0, 90);
    maket::edit::insertChord (rollA, 1, 0.0, 6000.0, 500.0, 90);
    maket::edit::insertChord (rollB, 0, 0.0, 7200.0, 500.0, 90);
    madeB = madeB && p.saveRoll (a, rollA).wasOk() && p.saveRoll (b, rollB).wasOk();

    // What the edit page does when a voice's name is typed.
    auto rename = [&p] (Roll& its, int voice, const juce::String& newName)
    {
        const auto keeps = p.instrumentAfterRename (its.voices[(size_t) voice].playsOn(), maket::slots::enginesOf (its)[(size_t) voice], newName);
        const bool done = maket::voices::setName (its, voice, newName).wasOk();
        its.voices[(size_t) voice].instrument = keeps == its.voices[(size_t) voice].name.trim() ? juce::String() : keeps;
        return done;
    };
    auto played = [&p] (const Roll& its)
    {
        maket::NoteBlock whole;
        whole.roll = std::make_shared<const Roll> (its);
        whole.engines = maket::slots::enginesOf (its);
        whole.length = 1.0e9;
        return maket::rollOfNoteBlocks ({ whole }, p.getVoices(), p.instrumentLevels());
    };

    // --- A renamed voice keeps its instrument ---
    {
        auto list = p.getInstruments();
        bool ok = madeB && list.size() == 2 && named (list, "violin", conTimbre)->number == 1 && named (list, "violin", conTimbre)->usedBy == 2
                  && named (list, "viola", conTimbre)->number == 2;
        // "violin" is shared with snippet B: the voice renamed to "solo" in A plays on it still.
        Roll changed = rollA;
        ok = ok && rename (changed, 0, "solo") && changed.voices[0].name == "solo" && changed.voices[0].instrument == "violin" && p.saveRoll (a, changed).wasOk();
        list = p.getInstruments();
        ok = ok && list.size() == 2 && named (list, "solo", conTimbre) == nullptr && named (list, "violin", conTimbre)->usedBy == 2 && named (list, "violin", conTimbre)->voices == 2;
        // Kept with the snippet, not in bach's file; and it plays on the ePlayer's voice of the violin.
        Roll again;
        ok = ok && p.loadRoll (a, again, remarks).wasOk() && again.voices[0].name == "solo" && again.voices[0].playsOn() == "violin" && again.voices[1].instrument.isEmpty()
                && ! folderB.getChildFile ("Snippets").getChildFile (a + ".roll.txt").loadFileAsString().contains ("violin");
        const auto sounding = played (again);
        ok = ok && sounding.unknownVoices.isEmpty() && sounding.roll.voices[0].numNotes() == 1 && sounding.roll.voices[1].numNotes() == 1;
        // Undo: the old roll is kept again, and all is as it was.
        ok = ok && p.saveRoll (a, rollA).wasOk() && p.loadRoll (a, again, remarks).wasOk() && again.voices[0].instrument.isEmpty() && p.getInstruments().size() == 2;
        checkRow (ok, "A voice renamed in a snippet still plays on its instrument when another voice of the project shares it: no instrument is made for the new name, "
                      "the choice is kept with the snippet (bach's file holds only the voice's name), and the notes go to the same voice of the ePlayer. Undo puts it back");
    }

    // --- An instrument of the voice's own takes the new name, and keeps its number ---
    {
        // The viola is on voice 2; a third instrument stands after it, so that "the end of the list" would be seen.
        bool ok = p.addInstrument ("horn", conTimbre).wasOk() && p.voiceNumber ("horn") == 3;
        Roll changed = rollA;
        ok = ok && p.instrumentAfterRename ("viola", conTimbre, "alto").isEmpty() && rename (changed, 1, "alto") && changed.voices[1].instrument.isEmpty() && p.saveRoll (a, changed).wasOk();
        ok = ok && p.voiceNumber ("alto") == 2 && p.voiceNumber ("viola") == 0 && p.voiceNumber ("horn") == 3 && p.getInstruments().size() == 3;
        // Undo gives the old name the same number.
        ok = ok && p.saveRoll (a, rollA).wasOk() && p.voiceNumber ("viola") == 2 && p.voiceNumber ("alto") == 0 && p.getInstruments().size() == 3;
        // The name of an instrument that is there: the voice plays on that one, and its own old one goes.
        changed = rollA;
        ok = ok && rename (changed, 1, "horn") && changed.voices[1].instrument.isEmpty() && p.saveRoll (a, changed).wasOk()
                && p.voiceNumber ("viola") == 0 && p.voiceNumber ("horn") == 3 && named (p.getInstruments(), "horn", conTimbre)->usedBy == 1;
        ok = ok && p.saveRoll (a, rollA).wasOk() && p.voiceNumber ("viola") == 2;          // (back: it has the number it had)
        // An instrument set by hand is nobody's own: the renamed voice keeps it.
        ok = ok && p.setInstrumentNumber ("viola", 5).wasOk() && p.isByHand ("viola", conTimbre) && p.instrumentAfterRename ("viola", conTimbre, "alto") == "viola";
        changed = rollA;
        ok = ok && rename (changed, 1, "alto") && changed.voices[1].playsOn() == "viola" && p.saveRoll (a, changed).wasOk() && p.voiceNumber ("viola") == 5 && p.voiceNumber ("alto") == 0;
        ok = ok && p.saveRoll (a, rollA).wasOk();
        checkRow (ok, "A voice with an instrument of its own that Maket made: renamed, the instrument takes the new name and keeps its number on the ePlayer (not the end of the list); "
                      "undo gives the old name the same number. Renamed to the name of an instrument that is there, the voice plays on that one. "
                      "An instrument set by hand stays as it is, and the renamed voice keeps playing on it");
    }

    // --- The voice's menu: Instrument ---
    {
        // On the same engine: the viola's voice is pointed at the violin; three voices share it, in two snippets.
        Roll changed = rollA;
        changed.voices[1].instrument = "violin";
        bool ok = p.saveRoll (a, changed).wasOk();
        auto list = p.getInstruments();
        ok = ok && named (list, "violin", conTimbre)->voices == 3 && named (list, "violin", conTimbre)->usedBy == 2
                && named (list, "viola", conTimbre) != nullptr && named (list, "viola", conTimbre)->usedBy == 0;        // (set by hand above: it stays, unused)
        const auto both = played (changed);
        ok = ok && both.unknownVoices.isEmpty() && both.roll.voices[0].numNotes() == 2;                // both voices on the ePlayer's voice 1
        // On another engine: an instrument "pad" on the synth, with a level; the voice goes to the synth with it.
        ok = ok && p.addInstrument ("pad", VoiceEngine::synth).wasOk() && p.setInstrumentLevel ("pad", VoiceEngine::synth, -12.0).wasOk();
        changed = rollA;
        maket::slots::setEngine (changed, 1, VoiceEngine::synth, true);
        changed.voices[1].instrument = "pad";
        Roll other = rollB;
        maket::slots::setEngine (other, 0, VoiceEngine::synth, true);
        other.voices[0].instrument = "pad";
        ok = ok && p.saveRoll (a, changed).wasOk() && p.saveRoll (b, other).wasOk();
        list = p.getInstruments();
        ok = ok && named (list, "pad", VoiceEngine::synth)->usedBy == 2 && named (list, "viola", VoiceEngine::synth) == nullptr && named (list, "violin", VoiceEngine::synth) == nullptr;
        const auto own = maket::playing::synthNotesForPass (maket::playing::prepare (played (changed).roll, played (changed).engines), 0.0, forever);
        ok = ok && own.size() == 1 && std::abs (own[0].gain - std::pow (10.0, -12.0 / 20.0)) < 1.0e-9;
        // Back to the instrument of its own name: nothing is chosen any more.
        ok = ok && p.saveRoll (a, rollA).wasOk() && p.saveRoll (b, rollB).wasOk() && p.find (a)->instruments.isEmpty() && p.find (b)->instruments.isEmpty();
        checkRow (ok, "A voice is pointed at another instrument of the project: on the same engine two voices of one snippet and a voice of another share the violin and its voice "
                      "of the ePlayer; on another engine the voice goes to the synth with the instrument \"pad\", whose level its notes carry, and two snippets share it. "
                      "No instrument is made for the voices' own names meanwhile");
    }

    // --- An instrument renamed on the page: its voices follow ---
    {
        Roll changed = rollA;
        bool ok = rename (changed, 0, "solo") && p.saveRoll (a, changed).wasOk();                      // "solo" plays on the violin, as above
        const auto fileA = folderB.getChildFile ("Snippets").getChildFile (a + ".roll.txt"), fileB = folderB.getChildFile ("Snippets").getChildFile (b + ".roll.txt");
        const auto textA = fileA.loadFileAsString(), textB = fileB.loadFileAsString();
        ok = ok && p.renameInstrument ("violin", conTimbre, "violin I").wasOk() && p.voiceNumber ("violin I") == 1 && p.voiceNumber ("violin") == 0;
        Roll nowA, nowB;
        ok = ok && p.loadRoll (a, nowA, remarks).wasOk() && p.loadRoll (b, nowB, remarks).wasOk()
                && nowA.voices[0].name == "solo" && nowA.voices[0].playsOn() == "violin I" && nowB.voices[0].name == "violin" && nowB.voices[0].playsOn() == "violin I"
                && named (p.getInstruments(), "violin I", conTimbre)->usedBy == 2 && fileA.loadFileAsString() == textA && fileB.loadFileAsString() == textB;
        // Kept with the project; and keeping a roll again makes no "violin".
        maket::Project again;
        juce::StringArray said;
        Roll read;
        ok = ok && maket::Project::open (folderB, again, said).wasOk() && again.loadRoll (b, read, said).wasOk() && read.voices[0].playsOn() == "violin I"
                && again.saveRoll (b, read).wasOk() && again.voiceNumber ("violin") == 0 && again.voiceNumber ("violin I") == 1;
        // The rolls an edit page holds for undo are told as well: each roll once, so that a step's end is the next step's start still.
        maket::RollHistory history;
        const auto first = std::make_shared<const Roll> (rollB);
        Roll louder = rollB;
        louder.voices[0].chords[0].notes[0].velocity = 100;
        const auto second = std::make_shared<const Roll> (louder);
        louder.voices[0].chords[0].notes[0].velocity = 110;
        const auto third = std::make_shared<const Roll> (louder);
        history.record ({ first, second, {}, {}, "one" });
        history.record ({ second, third, {}, {}, "two" });
        int told = 0;
        history.mapRolls ([&told] (const std::shared_ptr<const Roll>& kept) -> std::shared_ptr<const Roll>
        {
            ++told;
            auto next = std::make_shared<Roll> (*kept);
            next->voices[0].instrument = "violin I";
            return next;
        });
        const auto* two = history.undo();
        const auto middle = two != nullptr ? two->before : nullptr;
        const auto* one = history.undo();
        ok = ok && told == 3 && one != nullptr && middle != nullptr && one->after == middle && middle->voices[0].playsOn() == "violin I"
                && one->before->voices[0].playsOn() == "violin I" && middle->voices[0].chords[0].notes[0].velocity == 100;
        ok = ok && p.renameInstrument ("violin I", conTimbre, "violin").wasOk() && p.saveRoll (a, rollA).wasOk() && p.saveRoll (b, rollB).wasOk()
                && p.find (a)->instruments.isEmpty() && p.voiceNumber ("violin") == 1;
        checkRow (ok, "An instrument renamed in the list: the voices that play on it play on it still, in every snippet, under their own names; its number stays, "
                      "no roll file is written again, and it is kept with the project. The rolls an edit page keeps for undo are told too, each once");
    }

    // --- What Maket made and nothing uses goes; what was set by hand stays ---
    {
        // Snippet B's violin goes to the soundfont and comes back; snippet A still uses the violin, so it stays.
        Roll changed = rollB;
        maket::slots::setEngine (changed, 0, VoiceEngine::soundfont, true);
        bool ok = p.saveRoll (b, changed).wasOk() && named (p.getInstruments(), "violin", VoiceEngine::soundfont) != nullptr && p.voiceNumber ("violin") == 1;
        ok = ok && p.saveRoll (b, rollB).wasOk() && named (p.getInstruments(), "violin", VoiceEngine::soundfont) == nullptr;
        // A third snippet with a voice of its own: on conTimbre it gets a number at the end of the list; on the synth its conTimbre line goes; back, it has the same number,
        // also when another instrument came at the end meanwhile.
        juce::String c;
        Roll rollC;
        ok = ok && p.newRoll ("C", { { "oboe", "G" } }, conTimbre, c).wasOk() && p.loadRoll (c, rollC, remarks).wasOk();
        maket::edit::insertChord (rollC, 0, 0.0, 6500.0, 500.0, 90);
        ok = ok && p.saveRoll (c, rollC).wasOk();
        const int oboe = p.voiceNumber ("oboe");
        ok = ok && oboe == 6 && ! p.isByHand ("oboe", conTimbre);                                   // (1 violin, 3 horn, 5 viola: after all of them)
        changed = rollC;
        maket::slots::setEngine (changed, 0, VoiceEngine::synth, true);
        ok = ok && p.saveRoll (c, changed).wasOk() && p.voiceNumber ("oboe") == 0 && named (p.getInstruments(), "oboe", VoiceEngine::synth) != nullptr
                && p.getVoices().size() == 5;
        ok = ok && p.addInstrument ("bassoon", conTimbre, 7).wasOk();
        ok = ok && p.saveRoll (c, rollC).wasOk() && p.voiceNumber ("oboe") == oboe && named (p.getInstruments(), "oboe", VoiceEngine::synth) == nullptr;
        // Its number given to another meanwhile: it goes to the end instead.
        ok = ok && p.saveRoll (c, changed).wasOk() && p.setInstrumentNumber ("bassoon", oboe).wasOk() && p.saveRoll (c, rollC).wasOk() && p.voiceNumber ("oboe") == oboe + 1
                && p.removeInstrument ("bassoon", conTimbre).wasOk();
        // Taken away by hand while its voice is there: at the snippet's next change the voice has its instrument again, on the same number.
        ok = ok && p.removeInstrument ("oboe", conTimbre).wasOk() && p.voiceNumber ("oboe") == 0 && p.saveRoll (c, rollC).wasOk() && p.voiceNumber ("oboe") == oboe + 1;
        ok = ok && p.setInstrumentNumber ("oboe", oboe).wasOk() && p.isByHand ("oboe", conTimbre);
        // Set by hand (a level), the synth's instrument stays when its voice leaves, marked as used by no snippet.
        // (So does the conTimbre one now, whose number was set by hand just above.)
        ok = ok && p.saveRoll (c, changed).wasOk() && p.voiceNumber ("oboe") == oboe
                && p.setInstrumentLevel ("oboe", VoiceEngine::synth, -9.0).wasOk() && p.saveRoll (c, rollC).wasOk();
        const auto listNow = p.getInstruments();        // (kept in a variable: `named` gives a pointer into the list)
        const auto* kept = named (listNow, "oboe", VoiceEngine::synth);
        ok = ok && kept != nullptr && kept->usedBy == 0 && kept->byHand && std::abs (kept->level + 9.0) < 1.0e-9;
        // The horn was added by hand and never used: it is there still, on its number.
        ok = ok && p.voiceNumber ("horn") == 3 && named (p.getInstruments(), "horn", conTimbre)->usedBy == 0;
        // A snippet is taken out of the library: the instrument Maket made for it alone goes with it, and has its number again when its name comes back.
        juce::String d, e;
        Roll rollD;
        ok = ok && p.newRoll ("D", { { "harp", "G" } }, conTimbre, d).wasOk() && p.loadRoll (d, rollD, remarks).wasOk() && p.saveRoll (d, rollD).wasOk();
        const int harp = p.voiceNumber ("harp");
        ok = ok && harp > 0 && p.addInstrument ("celesta", conTimbre, harp + 1).wasOk() && p.remove (d).wasOk() && p.voiceNumber ("harp") == 0
                && p.newRoll ("E", { { "harp", "G" } }, conTimbre, e).wasOk() && p.voiceNumber ("harp") == harp && p.remove (e).wasOk() && p.removeInstrument ("celesta", conTimbre).wasOk();
        checkRow (ok, "An instrument that Maket made goes when its last voice leaves it (another engine, another name, its snippet deleted), and nothing is left marked \"no snippet\"; "
                      "the voice that comes back finds the same number on the ePlayer, unless that was given to another instrument meanwhile. "
                      "An instrument that was added by hand, or given a number or a level by hand, stays until it is taken away");
    }

    // --- A project from before stage 7b, and a snippet that cannot be read ---
    {
        // As stage 7a kept it: no word about what was set by hand; "tuba" stands in the list and no snippet uses it.
        const auto file = folderB.getChildFile ("project.json");
        auto parsed = juce::JSON::parse (file.loadFileAsString());
        bool ok = parsed.getDynamicObject() != nullptr;
        if (ok)
        {
            parsed.getDynamicObject()->removeProperty ("instrumentsByHand");
            if (auto* listed = parsed.getProperty ("voices", {}).getArray()) { while (listed->size() < 8) listed->add (juce::String()); listed->set (7, "tuba"); }
            ok = file.replaceWithText (juce::JSON::toString (parsed));
        }
        maket::Project old;
        juce::StringArray said;
        ok = ok && maket::Project::open (folderB, old, said).wasOk();
        // What no snippet uses stays until it is taken away by hand; what is in use is Maket's to look after.
        ok = ok && old.isByHand ("tuba", conTimbre) && old.isByHand ("horn", conTimbre) && old.isByHand ("oboe", VoiceEngine::synth)
                && ! old.isByHand ("violin", conTimbre) && ! old.isByHand ("oboe", conTimbre) && old.voiceNumber ("tuba") == 8;      // (the oboe is in use: the mark of its number is forgotten with the rest)
        ok = ok && juce::JSON::parse (file.loadFileAsString()).hasProperty ("instrumentsByHand");         // (and that is kept at once)
        // The oboe's voice is renamed: its instrument takes the name on its number, and the tuba is there still.
        Roll readC;
        ok = ok && old.loadRoll (old.getSnippets().back().id, readC, said).wasOk() && readC.voices[0].name == "oboe";
        const auto idC = old.getSnippets().back().id;
        const int oboe = old.voiceNumber ("oboe");
        Roll renamed = readC;
        renamed.voices[0].instrument = old.instrumentAfterRename ("oboe", conTimbre, "hautbois");
        renamed.voices[0].name = "hautbois";
        ok = ok && renamed.voices[0].instrument.isEmpty() && old.saveRoll (idC, renamed).wasOk() && old.voiceNumber ("hautbois") == oboe && old.voiceNumber ("oboe") == 0
                && old.voiceNumber ("tuba") == 8;
        ok = ok && old.saveRoll (idC, readC).wasOk() && old.voiceNumber ("oboe") == oboe;

        // A snippet whose notes cannot be read: what it plays on is not known, so nothing is taken away while it is so.
        const auto fileA = folderB.getChildFile ("Snippets").getChildFile (a + ".roll.txt");
        const auto textA = fileA.loadFileAsString();
        ok = ok && fileA.replaceWithText ("this is no roll (");
        maket::Project hurt;
        juce::StringArray complaints;
        ok = ok && maket::Project::open (folderB, hurt, complaints).wasOk() && complaints.joinIntoString (" ").contains ("could not be read");
        Roll moved = readC;
        maket::slots::setEngine (moved, 0, VoiceEngine::synth, true);
        ok = ok && hurt.saveRoll (idC, moved).wasOk() && hurt.voiceNumber ("oboe") == oboe && hurt.voiceNumber ("violin") == 1 && hurt.voiceNumber ("viola") == 5;
        ok = ok && fileA.replaceWithText (textA);
        checkRow (ok, "A project from before stage 7b: the instruments its snippets use are looked after from now on (they follow their voices and keep their numbers); "
                      "what stood in its list unused stays until it is taken away by hand. While the notes of a snippet cannot be read, no instrument is taken away at all");
    }

    // --- The programs seen for an instrument ---
    {
        Roll changed = rollA;
        bool didChange = false;
        bool ok = maket::slots::setContent (changed, { { 0, 0, 0 } }, 1, "text", "Vn arco", didChange).wasOk() && didChange && rename (changed, 0, "solo");
        juce::StringArray forViolin, forSolo;
        maket::slots::gatherPrograms (changed, "violin", forViolin);
        maket::slots::gatherPrograms (changed, "solo", forSolo);
        ok = ok && changed.voices[0].playsOn() == "violin" && forViolin.contains ("Vn arco") && forSolo.isEmpty();
        checkRow (ok, "The programs offered in slot 1 of a conTimbre voice are those seen on its instrument, whatever the voices that play on it are called");
    }

    folderB.deleteRecursively();

    // ================= Stage 7e =================
    const auto folderE = temp.getChildFile ("Project with its own ePlayer");
    folderE.deleteRecursively();
    maket::Project e;
    const bool madeE = maket::Project::create (folderE, 48000.0, 442.0, e).wasOk();

    // --- The ePlayer's address is the project's ---
    {
        bool ok = madeE && ! e.hasPlayerAddress() && e.getPlayerPort() == 0
                  && ! juce::JSON::parse (folderE.getChildFile ("project.json").loadFileAsString()).hasProperty ("ePlayer");
        ok = ok && e.setPlayerAddress ("", 46001).failed() && e.setPlayerAddress ("my mac", 46001).failed() && e.setPlayerAddress ("127.0.0.1", 0).failed()
                && e.setPlayerAddress ("127.0.0.1", 70000).failed() && ! e.hasPlayerAddress();
        ok = ok && e.setPlayerAddress (" 127.0.0.1 ", 46001).wasOk() && e.hasPlayerAddress() && e.getPlayerHost() == "127.0.0.1" && e.getPlayerPort() == 46001;
        ok = ok && e.setPlayerAddress ("192.168.1.20", 3000).wasOk();
        maket::Project again;
        juce::StringArray said;
        ok = ok && maket::Project::open (folderE, again, said).wasOk() && again.hasPlayerAddress() && again.getPlayerHost() == "192.168.1.20" && again.getPlayerPort() == 3000;
        // A file with an address that cannot be: the project has none, and the library gives it the preference again.
        const auto file = folderE.getChildFile ("project.json");
        const auto text = file.loadFileAsString();
        auto parsed = juce::JSON::parse (text);
        if (auto* player = parsed.getProperty ("ePlayer", {}).getDynamicObject()) player->setProperty ("port", 0);
        maket::Project odd;
        ok = ok && file.replaceWithText (juce::JSON::toString (parsed)) && maket::Project::open (folderE, odd, said).wasOk() && ! odd.hasPlayerAddress()
                && file.replaceWithText (text);
        checkRow (ok, "The address of the conTimbre ePlayer is the project's own: a host and a port, kept in the project's file and read again, "
                      "so that a project carries it to another Mac. A new project has none until it is given one (the library gives it the Mac's preference when it opens it); "
                      "an empty host, a host with a space and a port outside 1 to 65535 are refused");
    }

    // --- A conTimbre instrument addressed by pitch ---
    juce::String f;
    Roll rollF;
    {
        bool ok = madeE && e.newRoll ("F", { { "flute", "G" }, { "cello", "F" }, { "pad", "G" } }, conTimbre, f).wasOk() && e.loadRoll (f, rollF, remarks).wasOk();
        maket::slots::setEngine (rollF, 2, VoiceEngine::synth, true);
        maket::edit::insertChord (rollF, 0, 0.0, 7200.0, 1000.0, 90);
        maket::edit::insertChord (rollF, 0, 500.0, 7400.0, 1000.0, 90);
        maket::edit::insertChord (rollF, 1, 0.0, 4800.0, 2000.0, 80);
        maket::edit::insertChord (rollF, 2, 0.0, 6000.0, 500.0, 80);
        ok = ok && e.saveRoll (f, rollF).wasOk();
        auto list = e.getInstruments();
        ok = ok && e.voicesByPitch().isEmpty() && ! named (list, "cello", conTimbre)->byPitch && ! named (list, "cello", conTimbre)->byHand;
        ok = ok && e.setInstrumentByPitch ("nobody", true).failed() && e.setInstrumentByPitch ("pad", true).failed()       // (the pad is on the synth)
                && e.setInstrumentByPitch ("cello", true).wasOk();
        list = e.getInstruments();
        ok = ok && e.voicesByPitch().size() == 1 && e.voicesByPitch()[0] == "cello" && named (list, "cello", conTimbre)->byPitch && named (list, "cello", conTimbre)->byHand
                && ! named (list, "flute", conTimbre)->byPitch && named (list, "cello", conTimbre)->number == 2;
        // Kept; it goes with the instrument's name; it ends with the instrument.
        maket::Project again;
        juce::StringArray said;
        ok = ok && maket::Project::open (folderE, again, said).wasOk() && again.voicesByPitch().size() == 1 && again.voicesByPitch()[0] == "cello";
        ok = ok && e.renameInstrument ("cello", conTimbre, "violoncello").wasOk() && e.voicesByPitch().size() == 1 && e.voicesByPitch()[0] == "violoncello"
                && e.renameInstrument ("violoncello", conTimbre, "cello").wasOk();
        ok = ok && e.addInstrument ("tuba", conTimbre).wasOk() && e.setInstrumentByPitch ("tuba", true).wasOk() && e.voicesByPitch().size() == 2
                && e.removeInstrument ("tuba", conTimbre).wasOk() && e.voicesByPitch().size() == 1;
        ok = ok && e.setInstrumentByPitch ("cello", false).wasOk() && e.voicesByPitch().isEmpty() && e.setInstrumentByPitch ("cello", true).wasOk();
        checkRow (ok, "A conTimbre instrument can be set to \"by pitch\": kept with the project, told with the list, carried along when the instrument is renamed "
                      "and gone when it is taken away. An instrument on another engine, or one that is not there, is refused. By number stays the standard");
    }

    // --- What is sent ---
    {
        auto playedE = [&e] (const Roll& its)
        {
            maket::NoteBlock whole;
            whole.roll = std::make_shared<const Roll> (its);
            whole.engines = maket::slots::enginesOf (its);
            whole.length = 1.0e9;
            const auto surfaceRoll = maket::rollOfNoteBlocks ({ whole }, e.getVoices(), e.instrumentLevels(), e.voicesByPitch());
            return maket::playing::prepare (surfaceRoll.roll, surfaceRoll.engines);
        };
        auto count = [] (const std::vector<maket::contimbre::TimedMessage>& all, const juce::String& address, const juce::String& voiceText = {}, int voiceNumber = 0)
        {
            int n = 0;
            for (const auto& m : all)
                if (m.message.address == address
                    && (voiceText.isEmpty() || (! m.message.arguments.empty() && m.message.arguments[0].text == voiceText))
                    && (voiceNumber == 0 || (! m.message.arguments.empty() && m.message.arguments[0].integer == voiceNumber)))
                    ++n;
            return n;
        };
        int used = 0;
        const auto prepared = playedE (rollF);
        const auto sent = maket::playing::messagesForPass (prepared, 0.0, forever, 1, used);
        // The flute by number, on voice 1 with the numbers 1 and 2; the cello by pitch, on the same voice of the ePlayer as before: voice2.
        bool ok = count (sent, "ctnote") == 2 && count (sent, "ctnote", {}, 1) == 2 && count (sent, "ctnoteoff") == 2 && used == 2
                  && count (sent, "noteon") == 1 && count (sent, "noteon", "voice2") == 1 && count (sent, "noteoff", "voice2") == 1;
        for (const auto& m : sent)
            if (m.message.address == "noteon")
                ok = ok && m.message.arguments.size() >= 3 && std::abs (m.message.arguments[1].real - 48.0) < 1.0e-6 && m.message.arguments[2].integer == 80 && std::abs (m.time) < 1.0e-9;
        // What sounds when playing stops in the middle: the flute's notes by their numbers, the cello's by its voice and pitch.
        const auto numbers = maket::playing::soundingAt (sent, 700.0);
        const auto offs = maket::playing::noteOffsAt (sent, 700.0);
        ok = ok && numbers.size() == 2 && offs.size() == 1 && offs[0].address == "noteoff" && offs[0].arguments[0].text == "voice2"
                && std::abs (offs[0].arguments[1].real - 48.0) < 1.0e-6 && maket::playing::noteOffsAt (sent, 2500.0).empty() && maket::playing::soundingAt (sent, 2500.0).empty();
        // A voice of another name that plays on the cello goes the same way; and by number again, everything is numbered.
        Roll renamed = rollF;
        renamed.voices[1].name = "bass line";
        renamed.voices[1].instrument = "cello";
        const auto sentRenamed = maket::playing::messagesForPass (playedE (renamed), 0.0, forever, 1, used);
        ok = ok && count (sentRenamed, "noteon", "voice2") == 1 && count (sentRenamed, "ctnote") == 2;
        ok = ok && e.setInstrumentByPitch ("cello", false).wasOk();
        const auto sentByNumber = maket::playing::messagesForPass (playedE (rollF), 0.0, forever, 1, used);
        ok = ok && count (sentByNumber, "noteon") == 0 && count (sentByNumber, "ctnote") == 3 && count (sentByNumber, "ctnote", {}, 2) == 1 && used == 3;
        checkRow (ok, "A roll with a flute by number and a cello by pitch: the flute's notes go out as `ctnote` on voice 1 with numbers of their own, the cello's as "
                      "`noteon voice2 <pitch> <velocity>` and `noteoff voice2 <pitch>`, on the voice of the ePlayer it had; the cello's notes take no numbers. "
                      "When playing stops, the sounding notes are ended each in its own way. A voice of another name that plays on the cello goes by pitch too");
    }

    // --- The commands by pitch, one by one ---
    {
        // In the units of the engine, as the mapping gets them: a level curve from 0 to 127 in ms, a glide of two semitones, a program, a gain.
        auto slot = [] (maket::Note& note, int number, const juce::String& content)
        {
            maket::SlotValue value;
            value.number = number;
            maket::readLlllText (content, value.content);
            note.slots.push_back (std::move (value));
        };
        Roll plain;
        for (const char* name : { "one", "two" })
        {
            maket::Voice v;
            v.name = name;
            maket::Chord chord;
            chord.onset = 0.0;
            maket::Note note;
            note.cents = 6000.0; note.duration = 1000.0; note.velocity = 100;
            slot (note, 1, "pizz");
            slot (note, 2, "[ 0. 20. 0. ] [ 1000. 127. 0. ]");
            slot (note, 3, "[ 0. -6. 0. ]");
            note.breakpoints = { { 0.0, 0.0, 0.0, false, 0 }, { 1.0, 200.0, 0.0, false, 0 } };
            chord.notes.push_back (note);
            v.chords.push_back (chord);
            plain.voices.push_back (v);
        }
        plain.voices[1].playByPitch = true;
        maket::contimbre::MappingOptions options;
        options.byNumber = true;
        const auto sent = maket::contimbre::messagesForRoll (plain, {}, options);
        auto find = [&sent] (const juce::String& address, int voice) -> const maket::OscMessage*
        {
            for (const auto& m : sent)
                if (m.message.address == address && m.voice == voice) return &m.message;
            return nullptr;
        };
        const auto* dynamicTwo = find ("dynamic", 1);
        const auto* glideTwo = find ("glissando", 1);
        const auto* dynamicOne = find ("ctdynamic", 0);
        bool ok = find ("ctnote", 0) != nullptr && dynamicOne != nullptr && find ("ctglissando", 0) != nullptr && find ("ctnoteoff", 0) != nullptr
                  && find ("noteon", 0) == nullptr && find ("dynamic", 0) == nullptr;
        ok = ok && find ("noteon", 1) != nullptr && dynamicTwo != nullptr && glideTwo != nullptr && find ("noteoff", 1) != nullptr
                && find ("ctnote", 1) == nullptr && find ("ctdynamic", 1) == nullptr && find ("ctglissando", 1) == nullptr && find ("ctnoteoff", 1) == nullptr;
        // The target by pitch is the roll's own (0 to 127); by number it is from 0 to 1. Program and gain go to the voice's name either way.
        ok = ok && dynamicTwo != nullptr && dynamicTwo->arguments.size() >= 4 && dynamicTwo->arguments[0].text == "voice2"
                && std::abs (dynamicTwo->arguments[1].real - 60.0) < 1.0e-6 && std::abs (dynamicTwo->arguments[2].real - 127.0) < 1.0e-6;
        ok = ok && dynamicOne != nullptr && dynamicOne->arguments.size() >= 2 && std::abs (dynamicOne->arguments[1].real - 1.0) < 1.0e-6;
        ok = ok && glideTwo != nullptr && glideTwo->arguments.size() >= 4 && glideTwo->arguments[0].text == "voice2" && std::abs (glideTwo->arguments[2].real - 2.0) < 1.0e-6;
        const auto* programOne = find ("program", 0);
        const auto* programTwo = find ("program", 1);
        const auto* gainTwo = find ("gain", 1);
        ok = ok && programOne != nullptr && programOne->arguments[0].text == "voice1" && programTwo != nullptr && programTwo->arguments[0].text == "voice2"
                && programTwo->arguments[1].text == "pizz" && gainTwo != nullptr && gainTwo->arguments[0].text == "voice2";
        // An excerpt keeps the mark (a pass from the middle of a roll is made of one).
        ok = ok && maket::playing::excerpt (plain, 0.0, 500.0).voices[1].playByPitch && ! maket::playing::excerpt (plain, 0.0, 500.0).voices[0].playByPitch;
        checkRow (ok, "The same note with a program, a level curve, a gain and a glide on two voices, the second by pitch: the first sends `ctnote`, `ctdynamic` (target from 0 to 1), "
                      "`ctglissando`, `ctnoteoff`; the second `noteon`, `dynamic` (target from 0 to 127, as ScAst sends it), `glissando`, `noteoff`, all with `voice2` and the pitch. "
                      "`program` and `gain` go to the voice's name either way");
    }

    folderE.deleteRecursively();
    line();
}
