// ClosingStep7Tests.cpp — stage 7g: the closing test of step 7.
//
// The plan's words: "`mixed roll example 01h` plays with conTimbre and synth, audio alongside; solo and mute act
// in the ePlayer." Joost does that by ear, with the ePlayer; this is the same walk through the code under the
// app: ScAst's mixed roll comes into a project with the engines its MIDI channels stand for, its voices get
// their instruments, the roll is played (what goes to the ePlayer, what goes to Maket's own sound), the things
// step 7 added are used on it (a number, a level, an instrument for two voices, by pitch, a sound of the synth),
// voices are muted and soloed, and a sound stands beside it on the build surface. The project is left in
// Temp/written by Maket/Closing project of step 7 by Maket, to open and play.

#include "TestReport.h"
#include "../Source/Engine/ConTimbreMapping.h"
#include "../Source/Engine/Playing.h"
#include "../Source/Engine/SurfaceNotes.h"
#include "../Source/Engine/Synth.h"
#include "../Source/Formats/BachRoll.h"
#include "../Source/Model/Project.h"
#include "../Source/Model/RollImport.h"
#include "../Source/Model/SlotEdit.h"
#include "../Source/Model/SlotPlan.h"
#include "../Source/Model/Surface.h"
#include "../Source/Model/VoiceEdit.h"

#include <cmath>
#include <limits>
#include <set>

using namespace testreport;
using maket::Roll;
using maket::SynthNote;
using maket::playing::VoiceEngine;

namespace
{
    const double forever = std::numeric_limits<double>::max();

    int voiceNamed (const Roll& roll, const juce::String& name)
    {
        for (size_t v = 0; v < roll.voices.size(); ++v)
            if (roll.voices[v].name == name) return (int) v;
        return -1;
    }

    /** The notes of a voice that play (not muted themselves, nor in a muted chord). */
    int soundingNotes (const Roll& roll, int voice)
    {
        int n = 0;
        if (voice < 0) return 0;
        for (const auto& chord : roll.voices[(size_t) voice].chords)
            for (const auto& note : chord.notes)
                n += chord.isMuted() || note.isMuted() ? 0 : 1;
        return n;
    }

    const maket::Project::Instrument* instrument (const std::vector<maket::Project::Instrument>& list, const juce::String& name, VoiceEngine engine)
    {
        for (const auto& one : list)
            if (one.name == name && one.engine == engine) return &one;
        return nullptr;
    }

    /** What Play sends and sounds for a roll in a project: the ePlayer's messages, and the notes of Maket's own sound. */
    struct Played
    {
        std::vector<maket::contimbre::TimedMessage> sent;
        std::vector<SynthNote> own;
        juce::StringArray unknown;
        int numbersUsed = 0;

        int count (const juce::String& address) const
        {
            int n = 0;
            for (const auto& m : sent) n += m.message.address == address ? 1 : 0;
            return n;
        }
        /** The `ctnote`s on a voice of the ePlayer (its number). */
        int notesOn (int voiceNumber) const
        {
            int n = 0;
            for (const auto& m : sent)
                n += m.message.address == "ctnote" && ! m.message.arguments.empty() && m.message.arguments[0].integer == voiceNumber ? 1 : 0;
            return n;
        }
        /** The `noteon`s (by pitch) on a voice of the ePlayer (its name). */
        int byPitchOn (const juce::String& voiceName) const
        {
            int n = 0;
            for (const auto& m : sent)
                n += m.message.address == "noteon" && ! m.message.arguments.empty() && m.message.arguments[0].text == voiceName ? 1 : 0;
            return n;
        }
        int ownNotes (bool soundfont) const
        {
            int n = 0;
            for (const auto& note : own) n += note.soundfont == soundfont ? 1 : 0;
            return n;
        }
    };

    Played play (const maket::Project& project, const Roll& roll, double startOnSurface = 0.0)
    {
        maket::NoteBlock block;
        block.roll = std::make_shared<const Roll> (roll);
        block.engines = maket::slots::enginesOf (roll);
        block.start = startOnSurface;
        block.length = 1.0e9;
        const auto made = maket::rollOfNoteBlocks ({ block }, project.getVoices(), project.instrumentLevels(), project.voicesByPitch());
        const auto prepared = maket::playing::prepare (made.roll, made.engines);
        Played result;
        result.unknown = made.unknownVoices;
        result.sent = maket::playing::messagesForPass (prepared, 0.0, forever, 1, result.numbersUsed);
        result.own = maket::playing::synthNotesForPass (prepared, 0.0, forever);
        return result;
    }
}

void testClosingStep7 (const juce::File& temp)
{
    line ("## 36. The closing of step 7: ScAst's mixed roll on its instruments (stage 7g)");
    line();
    line ("The plan's closing test of step 7: \"`mixed roll example 01h` plays with conTimbre and synth, audio alongside; solo and mute act in the ePlayer\". "
          "Joost does it by ear with the ePlayer; here the same walk goes through the code under the app, and a project is left to open: "
          "`Temp/written by Maket/Closing project of step 7 by Maket`.");
    line();
    line ("| Check | Result |");
    line ("|---|---|");

    const auto file = temp.getChildFile ("support materials").getChildFile ("mixed_roll_example_01h.txt");
    const auto written = temp.getChildFile ("written by Maket");
    written.createDirectory();
    const auto folder = written.getChildFile ("Closing project of step 7 by Maket");
    folder.deleteRecursively();
    const auto scratch = written.getChildFile ("Closing project of step 7, tried");       // the same roll, for what is tried out and not left behind
    scratch.deleteRecursively();

    maket::Project project, tried;
    juce::String id, triedId;
    juce::StringArray remarks;
    Roll roll;
    maket::transfer::ImportPlan plan;
    plan.engines = "channels";                  // as the import window's choice "by the MIDI channels"
    const auto conTimbre = VoiceEngine::conTimbre;

    // --- The roll comes in, and its voices get their instruments ---
    int l1a = -1, l1b = -1, l2a = -1;
    {
        bool ok = file.existsAsFile() && maket::Project::create (folder, 48000.0, 442.0, project).wasOk()
                  && project.importRoll (file, id, remarks, &plan).wasOk() && project.loadRoll (id, roll, remarks).wasOk() && roll.voices.size() == 18;
        juce::String engines;
        for (auto e : maket::slots::enginesOf (roll)) engines << maket::slots::engineId (e) << " ";
        ok = ok && engines.trim() == "silent silent synth synth midi midi silent midi midi synth synth conTimbre conTimbre soundfont soundfont conTimbre open open";
        l1a = voiceNamed (roll, "L1a"); l1b = voiceNamed (roll, "L1b"); l2a = voiceNamed (roll, "L2a");
        const auto list = project.getInstruments();
        // The three conTimbre voices have a number on the ePlayer each; the voices on Maket's own sound an instrument each; nothing is left over.
        const auto* a = instrument (list, "L1a", conTimbre);
        const auto* b = instrument (list, "L1b", conTimbre);
        const auto* c = instrument (list, "L2a", conTimbre);
        ok = ok && l1a >= 0 && l1b >= 0 && l2a >= 0 && a != nullptr && b != nullptr && c != nullptr
                && std::set<int> { a->number, b->number, c->number }.size() == 3 && a->number > 0 && b->number > 0 && c->number > 0;
        int onConTimbre = 0, unused = 0;
        for (const auto& one : list) { onConTimbre += one.engine == conTimbre ? 1 : 0; unused += one.usedBy == 0 ? 1 : 0; }
        ok = ok && onConTimbre == 3 && unused == 0
                && instrument (list, "synth1a", VoiceEngine::synth) != nullptr && instrument (list, "synth3", VoiceEngine::synth) != nullptr
                && instrument (list, "Custom1a", VoiceEngine::soundfont) != nullptr && instrument (list, "sample1", conTimbre) == nullptr;
        if (a != nullptr && b != nullptr && c != nullptr)
            line ("| (L1a, L1b and L2a came in on the ePlayer's voices " + juce::String (a->number) + ", " + juce::String (b->number) + " and " + juce::String (c->number) + ") | |");
        checkRow (ok, "ScAst's mixed roll (18 voices) comes into a new project with the engines its MIDI channels stand for: three voices on conTimbre, four on the synth, "
                      "two on a soundfont, the others silent for now (VSTi/MIDI, open, ScAst's sample voices). The three conTimbre voices each get a number on the ePlayer, "
                      "the voices on Maket's own sound an instrument each, and no instrument is left unused");
    }

    // --- It plays: conTimbre by number, the synth and the soundfont inside Maket, the rest silent ---
    const int notesA = soundingNotes (roll, l1a), notesB = soundingNotes (roll, l1b), notesC = soundingNotes (roll, l2a);
    int synthTotal = 0, fontTotal = 0;
    {
        const auto engines = maket::slots::enginesOf (roll);
        for (size_t v = 0; v < roll.voices.size(); ++v)
        {
            if (engines[v] == VoiceEngine::synth) synthTotal += soundingNotes (roll, (int) v);
            if (engines[v] == VoiceEngine::soundfont) fontTotal += soundingNotes (roll, (int) v);
        }
        const auto played = play (project, roll);
        bool ok = notesA + notesB + notesC > 0 && synthTotal > 0
                  && played.unknown.isEmpty() && played.count ("ctnote") == notesA + notesB + notesC && played.count ("ctnoteoff") == notesA + notesB + notesC
                  && played.numbersUsed == notesA + notesB + notesC && played.count ("noteon") == 0
                  && played.notesOn (project.voiceNumber ("L1a")) == notesA && played.notesOn (project.voiceNumber ("L1b")) == notesB && played.notesOn (project.voiceNumber ("L2a")) == notesC
                  && played.ownNotes (false) == synthTotal && played.ownNotes (true) == fontTotal
                  && (int) played.own.size() == synthTotal + fontTotal;
        // The sounds the roll names for conTimbre go out as programs to the voices' names on the ePlayer.
        bool programs = played.count ("program") > 0;
        for (const auto& m : played.sent)
            if (m.message.address == "program") programs = programs && ! m.message.arguments.empty() && m.message.arguments[0].text.startsWith ("voice");
        ok = ok && programs;
        line ("| (" + juce::String (notesA + notesB + notesC) + " notes to the ePlayer, " + juce::String (synthTotal) + " on the synth, " + juce::String (fontTotal) + " on a soundfont) | |");
        juce::String perVoice;
        for (size_t v = 0; v < roll.voices.size(); ++v) perVoice << roll.voices[v].name << " " << soundingNotes (roll, (int) v) << (v + 1 < roll.voices.size() ? ", " : "");
        line ("| (the notes of each voice: " + perVoice + ") | |");
        checkRow (ok, "It plays: every note of the three conTimbre voices goes to the ePlayer by number, on its voice's number, with its programs; "
                      "every note of the synth's and the soundfont's voices sounds inside Maket; the silent voices send and sound nothing");
    }

    // --- What step 7 added, used on a second copy of the roll ---
    {
        Roll its;
        bool ok = maket::Project::create (scratch, 48000.0, 442.0, tried).wasOk() && tried.importRoll (file, triedId, remarks, &plan).wasOk()
                  && tried.loadRoll (triedId, its, remarks).wasOk();
        // 7a: the numbers set by hand to 1, 2, 3 (an orchestra with voice1, voice2, voice3); a level for an instrument on the synth.
        ok = ok && tried.setInstrumentNumber ("L1a", 1).wasOk() && tried.setInstrumentNumber ("L1b", 2).wasOk() && tried.setInstrumentNumber ("L2a", 3).wasOk()
                && tried.setInstrumentLevel ("synth2", VoiceEngine::synth, -9.0).wasOk();
        auto played = play (tried, its);
        ok = ok && played.notesOn (1) == notesA && played.notesOn (2) == notesB && played.notesOn (3) == notesC;
        const int synth2 = voiceNamed (its, "synth2");
        int withLevel = 0;
        for (const auto& note : played.own) withLevel += std::abs (note.gain - std::pow (10.0, -9.0 / 20.0)) < 1.0e-9 ? 1 : 0;
        ok = ok && synth2 >= 0 && withLevel == soundingNotes (its, synth2) && withLevel > 0;
        // 7b: the voice L1b is pointed at the instrument L1a, and renamed: both voices on the ePlayer's voice 1.
        its.voices[(size_t) l1b].instrument = "L1a";
        ok = ok && maket::voices::setName (its, l1b, "second line").wasOk() && tried.saveRoll (triedId, its).wasOk();
        played = play (tried, its);
        ok = ok && played.notesOn (1) == notesA + notesB && played.notesOn (2) == 0 && played.unknown.isEmpty()
                && instrument (tried.getInstruments(), "second line", conTimbre) == nullptr && instrument (tried.getInstruments(), "L1a", conTimbre)->voices == 2;
        // 7e: L2a by pitch, on the same voice of the ePlayer.
        ok = ok && tried.setInstrumentByPitch ("L2a", true).wasOk();
        played = play (tried, its);
        ok = ok && played.byPitchOn ("voice3") == notesC && played.notesOn (3) == 0 && played.count ("ctnote") == notesA + notesB && played.numbersUsed == notesA + notesB;
        // 7f: the first note of a synth voice names a bell, and the voice's later notes are bells too.
        const int synth1a = voiceNamed (its, "synth1a");
        bool changed = false;
        ok = ok && synth1a >= 0 && ! its.voices[(size_t) synth1a].chords.empty()
                && maket::slots::setContent (its, { { synth1a, 0, 0 } }, 1, "text", "bell", changed).wasOk() && changed && tried.saveRoll (triedId, its).wasOk();
        played = play (tried, its);
        int bells = 0;
        for (const auto& note : played.own) bells += note.shape == SynthNote::bell ? 1 : 0;
        ok = ok && bells == soundingNotes (its, synth1a) && bells > 0;
        // Kept: read again, everything is as it was set.
        maket::Project again;
        Roll read;
        juce::StringArray said;
        ok = ok && maket::Project::open (scratch, again, said).wasOk() && again.loadRoll (triedId, read, said).wasOk()
                && again.voiceNumber ("L1a") == 1 && again.voiceNumber ("L2a") == 3 && again.voicesByPitch().contains ("L2a")
                && read.voices[(size_t) l1b].name == "second line" && read.voices[(size_t) l1b].playsOn() == "L1a";
        const auto after = play (again, read);
        ok = ok && after.notesOn (1) == notesA + notesB && after.byPitchOn ("voice3") == notesC && (int) after.own.size() == synthTotal + fontTotal;
        checkRow (ok, "What step 7 added, on this roll: the conTimbre instruments are numbered 1, 2 and 3 by hand and the notes follow; an instrument on the synth gets a level "
                      "and its notes carry it; a voice is pointed at another voice's instrument and renamed, and both play on the one voice of the ePlayer; an instrument is set "
                      "to by pitch and its notes go out as `noteon voice3`; a synth voice is given the bell. All of it is kept with the project and plays the same after it is read again");
    }

    // --- Solo and mute act in the ePlayer ---
    {
        // A muted voice sends nothing; the others are as they were.
        Roll muted = roll;
        muted.voices[(size_t) l1a].flags |= maket::flagMuted;
        auto played = play (project, muted);
        bool ok = played.notesOn (project.voiceNumber ("L1a")) == 0 && played.notesOn (project.voiceNumber ("L1b")) == notesB && played.count ("ctnote") == notesB + notesC
                  && (int) played.own.size() == synthTotal + fontTotal;
        // A solo conTimbre voice: it alone goes to the ePlayer, and Maket's own sound is silent.
        Roll solo = roll;
        solo.voices[(size_t) l2a].flags |= maket::flagSolo;
        played = play (project, solo);
        ok = ok && played.count ("ctnote") == notesC && played.notesOn (project.voiceNumber ("L2a")) == notesC && played.own.empty();
        // A solo synth voice: nothing goes to the ePlayer at all.
        const int synth3 = voiceNamed (roll, "synth3");
        Roll soloSynth = roll;
        soloSynth.voices[(size_t) synth3].flags |= maket::flagSolo;
        played = play (project, soloSynth);
        ok = ok && synth3 >= 0 && played.count ("ctnote") == 0 && played.count ("program") == 0 && (int) played.own.size() == soundingNotes (roll, synth3) && ! played.own.empty();
        // Two voices solo, one on each side.
        soloSynth.voices[(size_t) l1b].flags |= maket::flagSolo;
        played = play (project, soloSynth);
        ok = ok && played.count ("ctnote") == notesB && (int) played.own.size() == soundingNotes (roll, synth3);
        checkRow (ok, "Solo and mute act in the ePlayer: a muted conTimbre voice sends nothing while the others play on; a solo conTimbre voice is the only one that is sent, "
                      "and Maket's own sound is silent; a solo synth voice leaves the ePlayer silent; two solos, one on each side, play together");
    }

    // --- Audio alongside: a sound beside the roll on the build surface ---
    {
        // Eight seconds of a soft low tone that swells and fades, written here (no sound of anyone else's).
        const double rate = 48000.0;
        juce::AudioBuffer<float> tone (1, (int) (8.0 * rate));
        for (int i = 0; i < tone.getNumSamples(); ++i)
        {
            const double t = i / rate, swell = std::min (1.0, t / 2.0) * std::min (1.0, (8.0 - t) / 2.0);
            tone.setSample (0, i, (float) (0.25 * swell * (std::sin (2.0 * juce::MathConstants<double>::pi * 110.5 * t) + 0.4 * std::sin (2.0 * juce::MathConstants<double>::pi * 221.0 * t))));
        }
        const auto wav = written.getChildFile ("A drone for the closing of step 7 by Maket.wav");
        wav.deleteFile();
        bool wrote = false;
        {
            std::unique_ptr<juce::OutputStream> stream = wav.createOutputStream();
            if (stream != nullptr)
            {
                juce::WavAudioFormat format;
                auto writer = format.createWriterFor (stream, juce::AudioFormatWriterOptions().withSampleRate (rate).withNumChannels (1).withBitsPerSample (24));
                wrote = writer != nullptr && writer->writeFromAudioSampleBuffer (tone, 0, tone.getNumSamples());
            }
        }
        juce::String soundId;
        bool ok = wrote && project.importSound (wav, soundId, remarks).wasOk() && project.find (soundId) != nullptr && std::abs (project.find (soundId)->length - 8000.0) < 1.0;
        maket::Surface surface;
        if (ok)
        {
            const auto audio = surface.addTrack().id;
            const auto notes = surface.addTrack().id;
            surface.tracks[0].name = "Audio";
            surface.tracks[1].name = "The mixed roll";
            surface.addPlacement (soundId, audio, 0.0, project.find (soundId)->length);
            surface.addPlacement (id, notes, 1000.0, project.find (id)->length);
            ok = project.saveSurface (surface).wasOk();
        }
        maket::Surface read;
        ok = ok && project.loadSurface (read).wasOk() && read.tracks.size() == 2 && read.placements.size() == 2
                && read.placements[0].snippetId == soundId && std::abs (read.placements[1].start - 1000.0) < 1.0e-9 && read.length() >= 8000.0;
        // The roll's block begins one second into the surface: every message to the ePlayer and every note of Maket's own sound is one second later.
        const auto alone = play (project, roll), beside = play (project, roll, 1000.0);
        ok = ok && alone.sent.size() == beside.sent.size() && alone.own.size() == beside.own.size() && ! alone.own.empty();
        double firstAlone = forever, firstBeside = forever;
        for (const auto& m : alone.sent) if (m.message.address == "ctnote") firstAlone = std::min (firstAlone, m.time);
        for (const auto& m : beside.sent) if (m.message.address == "ctnote") firstBeside = std::min (firstBeside, m.time);
        ok = ok && std::abs (firstBeside - firstAlone - 1000.0) < 1.0e-6 && std::abs (beside.own[0].start - alone.own[0].start - 1000.0) < 1.0e-6;
        checkRow (ok, "Audio alongside: a sound is brought into the project and stands on a track of the build surface beside the roll's block, which begins one second in; "
                      "the surface is kept and read again, and the roll's notes (to the ePlayer and inside Maket) are all one second later, in step with the sound's clock");
    }

    scratch.deleteRecursively();
    line();
}
