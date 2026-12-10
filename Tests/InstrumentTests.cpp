// InstrumentTests.cpp — stage 7a: the project's list of instruments.

#include "TestReport.h"
#include "../Source/Engine/Playing.h"
#include "../Source/Engine/SurfaceNotes.h"
#include "../Source/Engine/Synth.h"
#include "../Source/Model/Project.h"
#include "../Source/Model/RollEdit.h"
#include "../Source/Model/SlotEdit.h"
#include "../Source/Model/SlotPlan.h"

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
    line ("## 35. The project's instruments (stage 7a)");
    line();
    line ("A project has one list of instruments: what its voices play on. An instrument on conTimbre has the number of its voice in the ePlayer; "
          "one on the synth or on a soundfont can have a level of its own. A voice finds its instrument by its name, and the list makes itself from the rolls.");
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
        // The voices that began on conTimbre keep their line there until it is taken away: it shows as used by no snippet.
        const auto* leftover = named (list, "lead", VoiceEngine::conTimbre);
        ok = ok && leftover != nullptr && leftover->number == 3 && leftover->usedBy == 0;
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
                      "a second snippet shares the instruments it names, and each instrument tells how many snippets use it");
    }

    // --- Changed by hand ---
    {
        bool ok = project.setInstrumentNumber ("flute", 7).wasOk() && project.voiceNumber ("flute") == 7 && project.voiceNumber ("cello") == 1
                  && project.setInstrumentNumber ("flute", 1).failed()                                          // taken by the cello
                  && project.setInstrumentNumber ("flute", 0).failed() && project.setInstrumentNumber ("nobody", 4).failed()
                  && project.removeInstrument ("lead", VoiceEngine::conTimbre).wasOk() && project.voiceNumber ("lead") == 0 && project.voiceNumber ("flute") == 7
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
    line();
}
