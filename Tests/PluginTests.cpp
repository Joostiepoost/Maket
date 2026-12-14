// PluginTests.cpp — stage 8a: an instrument on VSTi/MIDI plays through a plugin inside Maket.
//
// A real plugin exists only in the app. What is checked here is what lies around it and has no interface code:
// the project's side (which instrument has which plugin, where its settings are kept), the rack that feeds a
// plugin its MIDI at the right sample and mixes its sound, the transport's way to the rack, and the notes on
// disk that name a plugin after a crash. A made-up instrument stands behind the doorway in place of a plugin.

#include "TestReport.h"
#include "../Source/Engine/MidiMapping.h"
#include "../Source/Engine/MidiScheduler.h"
#include "../Source/Engine/PluginRack.h"
#include "../Source/Engine/Transport.h"
#include "../Source/Model/PluginGuard.h"
#include "../Source/Model/Project.h"
#include "../Source/Model/RollEdit.h"
#include "../Source/Model/SlotPlan.h"

#include <cmath>

using namespace testreport;
using maket::Roll;
using maket::playing::VoiceEngine;

namespace
{
    /** Stands behind the doorway: writes down what it is given, and sounds a steady 1 (left) and 0.5 (right). */
    struct MadeUp : maket::HostedInstrument
    {
        void prepare (double rate, int block) override      { preparedRate = rate; preparedBlock = block; ++prepares; }
        void process (juce::AudioBuffer<float>& stereo, juce::MidiBuffer& midi) override
        {
            for (const auto meta : midi)
                got.add (juce::String (blocks) + "/" + juce::String (meta.samplePosition) + " " + maket::midi::inWords (meta.getMessage()));
            largest = std::max (largest, stereo.getNumSamples());
            juce::FloatVectorOperations::fill (stereo.getWritePointer (0), 1.0f, stereo.getNumSamples());
            juce::FloatVectorOperations::fill (stereo.getWritePointer (1), 0.5f, stereo.getNumSamples());
            ++blocks;
        }
        juce::StringArray got;      // "block/sample message"
        double preparedRate = 0.0;
        int preparedBlock = 0, prepares = 0, blocks = 0, largest = 0;
    };

    maket::midi::TimedMidi to (const juce::String& instrument, double time, const juce::MidiMessage& m)
    {
        return { time, maket::midi::pluginPort (instrument), m };
    }

    struct Nowhere : maket::MidiSink
    {
        bool sendMidi (const juce::String&, const juce::MidiMessage&) override    { return true; }
    };
}

void testPlugins (const juce::File& work)
{
    line ("## 38. Plugins inside Maket: the project, the rack, the transport and the guard (stage 8a)");
    line();
    line ("An instrument on VSTi/MIDI can play through a plugin that runs inside Maket, in place of a MIDI port. A real plugin exists only in the app and is tried by hand. "
          "These checks cover what lies around it: which instrument has which plugin and where its settings are kept; the rack, which gives a plugin its MIDI at the right sample "
          "and mixes its sound at the instrument's level; the transport's way to the rack; and the notes Maket leaves on disk so that a plugin that brings it down is known at the next start. "
          "A made-up instrument stands in for the plugin.");
    line();
    line ("| Check | Result |");
    line ("|---|---|");

    const auto folder = work.getChildFile ("Project with plugins");
    folder.deleteRecursively();
    maket::Project project;
    juce::String id;
    Roll roll;
    juce::StringArray remarks;
    const bool made = maket::Project::create (folder, 48000.0, 442.0, project).wasOk()
                      && project.newRoll ("Plugins", { { "strings", "G" }, { "keys", "G" }, { "lead", "G" } }, VoiceEngine::midi, id).wasOk()
                      && project.loadRoll (id, roll, remarks).wasOk();
    maket::slots::setEngine (roll, 2, VoiceEngine::synth, true);
    maket::edit::insertChord (roll, 0, 0.0, 6000.0, 500.0, 90);
    maket::edit::insertChord (roll, 1, 0.0, 6700.0, 500.0, 80);
    maket::edit::insertChord (roll, 2, 0.0, 7200.0, 500.0, 80);
    const bool kept = made && project.saveRoll (id, roll).wasOk();

    // --- The project: a plugin per instrument, in place of a port ---
    {
        bool ok = kept && project.setInstrumentPort ("keys", "Maket 2", 3).wasOk()
                  && project.setInstrumentPlugin ("strings", "Test Tone", "VST3", "<PLUGIN name=\"Test Tone\"/>").wasOk()
                  && project.setInstrumentPlugin ("lead", "Test Tone", "VST3", "<PLUGIN/>").failed()             // on the synth
                  && project.setInstrumentPlugin ("strings", "", "VST3", "<PLUGIN/>").failed() && project.setInstrumentPlugin ("nobody", "x", "VST3", "<PLUGIN/>").failed();
        auto destinations = project.midiDestinations();
        ok = ok && destinations.size() == 2 && destinations.at ("strings") == maket::midi::Destination { maket::midi::pluginPort ("strings"), 1 }
                && maket::midi::isPluginPort (destinations.at ("strings").port) && maket::midi::instrumentOfPluginPort (destinations.at ("strings").port) == "strings"
                && ! maket::midi::isPluginPort (destinations.at ("keys").port);
        // The one or the other: a plugin takes a port's place, a port a plugin's.
        ok = ok && project.setInstrumentPlugin ("keys", "Other", "AudioUnit", "<PLUGIN name=\"Other\"/>").wasOk() && maket::midi::isPluginPort (project.midiDestinations().at ("keys").port);
        const auto keysState = project.pluginStateFile ("keys");
        keysState.getParentDirectory().createDirectory();
        ok = ok && keysState.replaceWithText ("settings of Other") && keysState.getParentDirectory() == folder.getChildFile ("Plugins");
        ok = ok && project.setInstrumentPort ("keys", "Maket 2", 3).wasOk() && ! keysState.existsAsFile() && project.midiDestinations().at ("keys").port == "Maket 2";
        // A level: for an instrument with a plugin, not for one on a port.
        ok = ok && project.setInstrumentLevel ("strings", VoiceEngine::midi, -6.0).wasOk() && project.setInstrumentLevel ("keys", VoiceEngine::midi, -6.0).failed()
                && project.pluginLevels().size() == 1 && std::abs (project.pluginLevels().at ("strings") + 6.0) < 1.0e-9;
        // Kept with the project; the settings file follows a new name and goes with the instrument or the plugin.
        const auto state = project.pluginStateFile ("strings");
        ok = ok && state.replaceWithText ("settings of Test Tone");
        maket::Project again;
        juce::StringArray said;
        ok = ok && maket::Project::open (folder, again, said).wasOk();
        bool listed = false;
        for (const auto& one : again.getInstruments())
            listed = listed || (one.name == "strings" && one.plugin == "Test Tone" && one.pluginFormat == "VST3" && one.pluginDescription == "<PLUGIN name=\"Test Tone\"/>"
                                && one.port.isEmpty() && std::abs (one.level + 6.0) < 1.0e-9);
        ok = ok && listed && again.renameInstrument ("strings", VoiceEngine::midi, "violins").wasOk() && ! state.existsAsFile()
                && again.pluginStateFile ("violins").loadFileAsString() == "settings of Test Tone" && maket::midi::instrumentOfPluginPort (again.midiDestinations().at ("violins").port) == "violins";
        // Another plugin for the instrument: the old settings are not the new one's.
        ok = ok && again.setInstrumentPlugin ("violins", "Other", "AudioUnit", "<PLUGIN name=\"Other\"/>").wasOk() && ! again.pluginStateFile ("violins").existsAsFile();
        ok = ok && again.pluginStateFile ("violins").replaceWithText ("x") && again.clearInstrumentPlugin ("violins").wasOk() && ! again.pluginStateFile ("violins").existsAsFile()
                && again.midiDestinations().count ("violins") == 0 && again.pluginLevels().empty();
        ok = ok && again.renameInstrument ("violins", VoiceEngine::midi, "strings").wasOk() && again.setInstrumentPlugin ("strings", "Test Tone", "VST3", "<PLUGIN name=\"Test Tone\"/>").wasOk();
        checkRow (ok, "An instrument on VSTi/MIDI has a plugin or a port, the one in place of the other. The plugin (its name, its kind and what is needed to find it again) is kept in the project's file; "
                      "its own settings are a file per instrument in the project's folder Plugins, which follows the instrument's name and goes when the plugin or the instrument goes. "
                      "An instrument with a plugin can have a level; one on a port cannot");
        project = std::move (again);
    }

    // --- Stage 8a.1: a channel for a plugin, and one plugin for several instruments ---
    {
        // "strings" has the plugin Test Tone; "keys" goes to the port Maket 2 on channel 3.
        bool ok = project.midiDestinations().at ("strings").channel == 1
                  && project.setInstrumentChannel ("strings", 4).wasOk() && project.midiDestinations().at ("strings") == maket::midi::Destination { maket::midi::pluginPort ("strings"), 4 }
                  && project.setInstrumentChannel ("strings", 0).failed() && project.setInstrumentChannel ("strings", 17).failed()
                  && project.setInstrumentChannel ("lead", 2).failed()                       // on the synth
                  && project.setInstrumentChannel ("keys", 5).wasOk() && project.midiDestinations().at ("keys") == maket::midi::Destination { "Maket 2", 5 };
        // "keys" plays through the plugin of "strings", on channel 2: one plugin, two instruments, two channels.
        ok = ok && project.setInstrumentPluginOf ("keys", "strings", 2).wasOk()
                && project.midiDestinations().at ("keys") == maket::midi::Destination { maket::midi::pluginPort ("strings"), 2 }
                && project.setInstrumentPluginOf ("keys", "keys", 2).failed() && project.setInstrumentPluginOf ("keys", "lead", 2).failed()
                && project.setInstrumentPluginOf ("strings", "keys", 2).failed()            // "keys" has no plugin of its own
                && project.setInstrumentLevel ("keys", VoiceEngine::midi, -6.0).failed();   // the level is the plugin's, set with its owner
        // Kept with the project; the owner's new name is followed.
        maket::Project again;
        juce::StringArray said;
        ok = ok && maket::Project::open (folder, again, said).wasOk() && again.midiDestinations() == project.midiDestinations();
        bool listed = false;
        for (const auto& one : again.getInstruments())
            listed = listed || (one.name == "keys" && one.pluginOf == "strings" && one.channel == 2 && one.plugin.isEmpty() && one.port.isEmpty());
        ok = ok && listed && again.renameInstrument ("strings", VoiceEngine::midi, "violins").wasOk()
                && again.midiDestinations().at ("keys") == maket::midi::Destination { maket::midi::pluginPort ("violins"), 2 }
                && again.renameInstrument ("violins", VoiceEngine::midi, "strings").wasOk();

        // Played: both instruments' notes reach the one plugin, each on its channel.
        maket::PluginRack rack;
        auto shared = std::make_shared<MadeUp>();
        rack.prepare (48000.0, 480);
        rack.set ("strings", shared);
        maket::OscScheduler osc;
        maket::Transport transport (osc, 32);
        transport.setRoll (roll);
        transport.setVoiceTable (again.getVoices());
        transport.setMidiDestinations (again.midiDestinations());
        transport.setPlugins (&rack);
        juce::String problem;
        const bool began = transport.play (0.0, 442.0, problem);
        rack.render (nullptr, nullptr, 480, transport.clockStartOfPlay());
        transport.stop();
        const bool together = began && shared->got == juce::StringArray { "0/0 note on 60 90 ch 4", "0/0 note on 67 80 ch 2" } && transport.voicesWithoutPort().isEmpty();

        // The owner's plugin goes: whoever played through it has none, and is silent.
        ok = ok && again.clearInstrumentPlugin ("strings").wasOk() && again.midiDestinations().empty();
        bool dropped = false;
        for (const auto& one : again.getInstruments()) dropped = dropped || (one.name == "keys" && one.pluginOf.isEmpty());
        // A port in place of another's plugin; and ending the sharing by "no plugin".
        ok = ok && dropped && project.setInstrumentPort ("keys", "Maket 2", 3).wasOk() && project.midiDestinations().at ("keys") == maket::midi::Destination { "Maket 2", 3 }
                && project.setInstrumentPluginOf ("keys", "strings", 2).wasOk() && project.clearInstrumentPlugin ("keys").wasOk() && project.midiDestinations().count ("keys") == 0
                && project.midiDestinations().count ("strings") == 1;
        ok = ok && project.setInstrumentChannel ("strings", 1).wasOk() && project.setInstrumentPort ("keys", "Maket 2", 3).wasOk();        // (as the rows below expect)
        checkRow (ok && together,
                  "An instrument with a plugin sends on the channel it is given (1 to 16), as one on a port does. A second instrument can play through the first one's plugin on a channel of its own: "
                  "the notes of both then reach the one plugin, each on its channel. The sharing is kept in the project's file and follows the owner's new name; "
                  "when the owner's plugin goes, the instrument that played through it has none. The level stays the plugin's, set with its owner");
        if (! together) line ("| (the plugin got: " + shared->got.joinIntoString ("; ") + " / " + problem + ") | |");
    }

    // --- The rack: MIDI at its sample, the sound at its level ---
    {
        maket::PluginRack rack;
        auto strings = std::make_shared<MadeUp>();
        auto keys = std::make_shared<MadeUp>();
        rack.prepare (48000.0, 480);            // blocks of 10 ms
        rack.set ("strings", strings);
        rack.set ("keys", keys);
        rack.setLevel ("keys", -6.0206);        // half

        const auto on = [] (int key) { return juce::MidiMessage::noteOn (1, key, (juce::uint8) 100); };
        const auto off = [] (int key) { return juce::MidiMessage::noteOff (1, key); };
        rack.addMidi ({ to ("strings", 1002.5, on (60)), to ("strings", 1002.5, on (64)),       // one moment: in the order given
                        to ("strings", 1010.0, off (60)),                                       // the first sample of the second block
                        to ("keys", 1019.99, on (72)),                                          // the last sample of the second block
                        to ("nobody", 1005.0, on (1)),                                          // no such instrument
                        to ("strings", 5000.0, on (99)) }, 7);                                  // far ahead: waits
        std::vector<float> left (480, 0.0f), right (480, 0.0f);
        rack.render (left.data(), right.data(), 480, 990.0);        // the block before: nothing yet
        const bool before = strings->got.isEmpty() && strings->blocks == 1;
        rack.render (left.data(), right.data(), 480, 1000.0);
        rack.render (left.data(), right.data(), 480, 1010.0);
        const bool placed = strings->got == juce::StringArray { "1/120 note on 60 100 ch 1", "1/120 note on 64 100 ch 1", "2/0 note off 60 ch 1" }
                            && keys->got == juce::StringArray { "2/479 note on 72 100 ch 1" };
        // Three blocks were added up: 3 times (1 + a half) left, 3 times (0.5 + a quarter) right.
        const bool mixed = std::abs (left[0] - 4.5f) < 1.0e-3f && std::abs (left[479] - 4.5f) < 1.0e-3f && std::abs (right[100] - 2.25f) < 1.0e-3f;
        const bool counted = rack.takeDropped() == 1 && rack.takeDropped() == 0 && rack.numWaiting() == 1;

        // A message for now goes to the next block's first sample, ahead of what waits; a stop forgets its own.
        rack.addMidi ({ to ("keys", 1020.0, on (50)) }, 8);
        rack.sendNow (to ("strings", 123456.0, juce::MidiMessage::allNotesOff (1)));
        rack.clearWaiting (7);
        const bool forgot = rack.numWaiting() == 2;
        strings->got.clear(); keys->got.clear();
        // A block larger than the instruments were prepared for goes to them in parts, the samples counted on.
        std::vector<float> wide (1200, 0.0f);
        rack.render (wide.data(), nullptr, 1200, 1020.0);
        rack.addMidi ({ to ("keys", 1040.0, off (50)) }, 8);
        rack.render (nullptr, nullptr, 480, 1045.0);                // (its time has passed: at the first sample)
        const bool parts = strings->got == juce::StringArray { "3/0 all notes off ch 1" } && keys->got == juce::StringArray { "3/0 note on 50 100 ch 1", "6/0 note off 50 ch 1" }
                           && strings->largest == 480 && strings->blocks == 7 && std::abs (wide[1199] - 1.5f) < 1.0e-3f;

        // Taken out and put back; the rack tells the audio output's rate to what it holds.
        const auto was = rack.set ("keys", nullptr);
        const bool taken = was == keys && ! rack.has ("keys") && rack.has ("strings") && rack.names() == juce::StringArray { "strings" };
        rack.prepare (96000.0, 256);
        auto late = std::make_shared<MadeUp>();
        rack.set ("late", late);
        const bool told = std::abs (strings->preparedRate - 96000.0) < 1.0e-9 && strings->preparedBlock == 256 && late->preparedBlock == 256 && late->prepares == 1
                          && keys->preparedBlock == 480 && rack.clear().size() == 2 && rack.names().isEmpty();
        checkRow (before && placed && mixed && counted && forgot && parts && taken && told,
                  "The rack gives each instrument the MIDI of a block at its sample: a note due 2.5 ms into a block of 10 ms at 48 kHz lands on sample 120, one due at the block's edge on the next block's first sample, "
                  "two of one moment in the order they were given. The sound of every instrument is added to the output at its level (-6 dB is half). A message for an instrument the rack does not hold is counted and dropped. "
                  "A stop's message goes ahead of what waits; a block larger than the instruments were prepared for reaches them in parts. A new rate of the audio output is told to every instrument");
        if (! (placed && parts)) line ("| (strings got: " + strings->got.joinIntoString ("; ") + " / keys got: " + keys->got.joinIntoString ("; ") + ") | |");
    }

    // --- A message "for now", whatever the clock reads ---
    {
        // The clock counts the ms since the computer started. A message for now, and one whose time has long passed,
        // land on the next block's first sample after 10 minutes, after 17 hours, after 30 hours and after 40 days alike.
        bool first = true;
        juce::StringArray seen;
        const auto on = [] (int key) { return juce::MidiMessage::noteOn (1, key, (juce::uint8) 100); };
        for (double clock : { 600000.0, 60000000.0, 108000000.0, 3456000000.0 })
        {
            maket::PluginRack rack;
            auto strings = std::make_shared<MadeUp>();
            rack.prepare (48000.0, 480);
            rack.set ("strings", strings);
            rack.sendNow (to ("strings", 123.0, juce::MidiMessage::allNotesOff (1)));
            rack.addMidi ({ to ("strings", clock - 5000.0, on (60)), to ("strings", clock + 2.5, on (62)) }, 7);
            rack.render (nullptr, nullptr, 480, clock);
            seen.add (strings->got.joinIntoString ("; "));
            first = first && strings->got == juce::StringArray { "0/0 all notes off ch 1", "0/0 note on 60 100 ch 1", "0/120 note on 62 100 ch 1" };
        }
        checkRow (first,
                  "A message for now (a Stop) and a message whose time has passed land on the next block's first sample whatever the clock reads: "
                  "10 minutes, 17 hours, 30 hours or 40 days after the computer started. (Until 14 Dec 2026 such a message landed on the block's last sample for half of every 25 hours.)");
        if (! first) line ("| (got: " + seen.joinIntoString (" / ") + ") | |");
    }

    // --- The transport: a plugin's messages go to the rack, with the delay of Maket's own sound ---
    {
        maket::PluginRack rack;
        auto strings = std::make_shared<MadeUp>();
        rack.prepare (48000.0, 480);
        rack.set ("strings", strings);
        Nowhere nowhere;
        maket::MidiScheduler ports;
        ports.setSink (&nowhere);
        maket::OscScheduler osc;
        maket::Transport transport (osc, 31);
        Roll r = roll;
        r.voices[0].chords[0].notes[0].duration = 60000.0;
        r.voices[1].chords[0].notes[0].duration = 60000.0;
        transport.setRoll (r);
        transport.setVoiceTable (project.getVoices());
        transport.setMidiDestinations (project.midiDestinations());       // strings: the plugin; keys: the port Maket 2
        transport.setMidiOut (&ports);
        transport.setPlugins (&rack);
        transport.setSynthOffset (91.0);
        juce::String problem;
        const double askedAt = juce::Time::getMillisecondCounterHiRes();
        const bool began = transport.play (0.0, 442.0, problem);
        // The send thread takes a message out of what waits a moment before it counts it as sent: the two numbers are
        // read until they add up (15 Dec 2026, after one failure of this row on Joost's Mac that could not be repeated).
        int waitingAndSent = 0;
        for (int tries = 0; tries < 200; ++tries)
        {
            waitingAndSent = ports.numWaiting() + ports.numSent();
            if (waitingAndSent == 2) break;
            juce::Thread::sleep (1);
        }
        const int handedOver = transport.numMidiMessages(), forRack = rack.numWaiting();
        const bool shared = handedOver == 4 && forRack == 2 && waitingAndSent == 2;
        // The note-on is heard 91 ms after the moment the ePlayer's commands of the roll's start are due.
        const double heard = transport.clockStartOfPlay() + 91.0;
        rack.render (nullptr, nullptr, 480, heard - 10.0);
        const bool notYet = strings->got.isEmpty();
        rack.render (nullptr, nullptr, 480, heard);
        const bool onTime = strings->got == juce::StringArray { "1/0 note on 60 90 ch 1" };
        const auto gotAtStart = strings->got;
        strings->got.clear();
        transport.stop();
        rack.render (nullptr, nullptr, 480, heard + 10.0);
        const int rackAfterStop = rack.numWaiting(), portsAfterStop = ports.numWaiting();
        const bool stopped = rackAfterStop == 0 && portsAfterStop == 0
                             && strings->got.size() >= 1 && strings->got[strings->got.size() - 1].endsWith ("all notes off ch 1") && strings->got[0].startsWith ("2/0 ");
        checkRow (began && shared && notYet && onTime && stopped,
                  "A roll with one instrument on a plugin and one on a port: the transport hands the plugin's notes to the rack and the port's to the send thread. "
                  "The plugin's note-on is heard exactly the \"Synth timing\" delay (here 91 ms) after the moment the roll's start is due at the ePlayer, as a note of the synth is; "
                  "Stop takes back what waited for both and gives the plugin \"all notes off\" in its next block");
        // Every part by itself, so that a failure says which.
        if (! (began && shared && notYet && onTime && stopped))
            line ("| (began " + juce::String ((int) began) + (problem.isNotEmpty() ? " \"" + problem + "\"" : juce::String()) + "; messages handed over " + juce::String (handedOver) + " (4), for the rack " + juce::String (forRack)
                  + " (2), for the port waiting and sent " + juce::String (waitingAndSent) + " (2), refused " + juce::String (ports.numRefused()) + "; nothing before its time " + juce::String ((int) notYet)
                  + "; at its time: " + gotAtStart.joinIntoString ("; ") + "; after Stop the rack holds " + juce::String (rackAfterStop) + " and the port " + juce::String (portsAfterStop)
                  + ", the plugin got: " + strings->got.joinIntoString ("; ") + "; " + juce::String (juce::Time::getMillisecondCounterHiRes() - askedAt, 1) + " ms from Play to here) | |");
    }

    // --- The guard: what a start finds after a crash ---
    {
        const auto notes = work.getChildFile ("Plugin guard");
        notes.deleteRecursively();
        const maket::PluginGuard::Entry strings { "/projects/Piece", "strings", "Test Tone" }, keys { "/projects/Piece", "keys", "Other" };

        // An ordinary run leaves nothing behind.
        bool ok = true;
        {
            maket::PluginGuard guard (notes);
            const auto last = guard.beginRun();
            guard.noteProject ("/projects/Piece");
            guard.beginLoading (strings);
            guard.endLoading();
            guard.noteWindows ({ strings });
            guard.endRun();
            ok = ok && ! last.unexpected && ! last.wasLoading;
        }
        {
            maket::PluginGuard guard (notes);
            const auto last = guard.beginRun();
            ok = ok && ! last.unexpected && last.windows.empty() && guard.switchedOff().empty();
            // This run goes down while a plugin is being loaded (no endLoading, no endRun).
            guard.noteProject ("/projects/Piece");
            guard.beginLoading (strings);
        }
        bool named = false;
        {
            maket::PluginGuard guard (notes);
            const auto last = guard.beginRun();
            named = last.unexpected && last.wasLoading && last.loading == strings && last.project == "/projects/Piece"
                    && guard.isSwitchedOff ("/projects/Piece", "strings") && ! guard.isSwitchedOff ("/projects/Piece", "keys") && ! guard.isSwitchedOff ("/projects/Other piece", "strings");
            // This run goes down later, with a plugin's window open: the plugin is named, and nothing more is switched off.
            guard.noteProject ("/projects/Piece");
            guard.beginLoading (keys);
            guard.endLoading();
            guard.noteWindows ({ keys });
        }
        bool windows = false;
        {
            maket::PluginGuard guard (notes);
            const auto last = guard.beginRun();
            windows = last.unexpected && ! last.wasLoading && last.windows.size() == 1 && last.windows[0] == keys && ! guard.isSwitchedOff ("/projects/Piece", "keys")
                      && guard.isSwitchedOff ("/projects/Piece", "strings");        // still off: only the user switches it on again
            guard.switchOn ("/projects/Piece", "strings");
            windows = windows && ! guard.isSwitchedOff ("/projects/Piece", "strings") && guard.switchedOff().empty();
            guard.endRun();
        }
        {
            maket::PluginGuard guard (notes);
            ok = ok && ! guard.beginRun().unexpected;
            guard.endRun();
        }
        notes.deleteRecursively();
        checkRow (ok && named && windows,
                  "The notes on disk: an ordinary run leaves none. A run that ends while a plugin is being loaded is found at the next start, which names the project, the instrument and the plugin "
                  "and switches that one instrument's plugin off until the user asks for it again. A run that ends with a plugin's window open names that plugin and switches nothing off");
    }

    folder.deleteRecursively();
    line();
}
