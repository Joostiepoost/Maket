// MidiTests.cpp — stage 8d: an instrument on VSTi/MIDI goes to a MIDI port.
//
// What is checked here is everything up to the port: which messages a roll makes, in which order, with which
// times, and that the send thread hands them over. The ports themselves (Maket's own, the Mac's) exist only in
// the app and are tried by hand.

#include "TestReport.h"
#include "../Source/Engine/MidiMapping.h"
#include "../Source/Engine/MidiScheduler.h"
#include "../Source/Engine/Playing.h"
#include "../Source/Engine/SurfaceNotes.h"
#include "../Source/Engine/Transport.h"
#include "../Source/Model/CurveEdit.h"
#include "../Source/Model/Project.h"
#include "../Source/Model/RollEdit.h"
#include "../Source/Model/SlotPlan.h"
#include "../Source/Model/VoiceEdit.h"

#include <cmath>
#include <limits>

using namespace testreport;
using maket::Roll;
using maket::midi::TimedMidi;
using maket::playing::VoiceEngine;

namespace
{
    const double forever = std::numeric_limits<double>::max();

    maket::Note& noteAt (Roll& roll, const maket::NoteRef& ref)
    {
        return roll.voices[(size_t) ref.voice].chords[(size_t) ref.chord].notes[(size_t) ref.note];
    }

    /** The messages of a whole play of `roll` as the transport makes them, in words: "0 Maket 1: note on 60 90 ch 1". */
    std::vector<TimedMidi> played (const Roll& roll, const maket::midi::Destinations& destinations, double from = 0.0, double to = forever)
    {
        maket::NoteBlock whole;
        whole.roll = std::make_shared<Roll> (roll);
        whole.length = 1.0e15;
        whole.engines = maket::playing::defaultEngines (roll);
        const auto made = maket::rollOfNoteBlocks ({ whole }, {}, {}, {}, destinations);
        const auto prepared = maket::playing::prepare (made.roll, made.engines);
        return maket::midi::messagesForPass (maket::midi::notesOf (prepared.midi), from, to);
    }

    juce::StringArray inWords (const std::vector<TimedMidi>& messages, bool withControllers = true)
    {
        juce::StringArray words;
        for (const auto& m : messages)
            if (withControllers || ! m.message.isController())
                words.add (juce::String (juce::roundToInt (m.time)) + " " + m.port + ": " + maket::midi::inWords (m.message));
        return words;
    }

    std::vector<int> valuesOf (const std::vector<TimedMidi>& messages, int controller)
    {
        std::vector<int> values;
        for (const auto& m : messages)
            if (m.message.isController() && m.message.getControllerNumber() == controller) values.push_back (m.message.getControllerValue());
        return values;
    }

    /** A sink that writes down what the send thread hands it. */
    struct Written : maket::MidiSink
    {
        bool sendMidi (const juce::String& port, const juce::MidiMessage& message) override
        {
            const juce::ScopedLock sl (lock);
            if (port == "closed") return false;
            got.add (port + ": " + maket::midi::inWords (message));
            return true;
        }
        juce::StringArray taken()
        {
            const juce::ScopedLock sl (lock);
            return got;
        }
        juce::CriticalSection lock;
        juce::StringArray got;
    };
}

void testMidi (const juce::File& work)
{
    line ("## 37. MIDI ports: an instrument on VSTi/MIDI plays (stage 8d)");
    line();
    line ("From this stage a voice on the engine VSTi/MIDI plays when its instrument has a MIDI port and a channel. "
          "Its notes go out as note-on and note-off on the nearest key (the exact pitch, from stage 8b.1 on, is section 39), "
          "the curve of slot 2 as controller 1 and that of slot 3 as controller 11. The checks read the messages a roll makes, "
          "their order and their times, and hand them to the send thread with a stand-in for the ports; "
          "the ports themselves exist only in the app and are tried by hand.");
    line();
    line ("| Check | Result |");
    line ("|---|---|");

    const auto folder = work.getChildFile ("Project with MIDI ports");
    folder.deleteRecursively();
    maket::Project project;
    juce::String id;
    Roll roll;
    juce::StringArray remarks;
    const bool made = maket::Project::create (folder, 48000.0, 442.0, project).wasOk()
                      && project.newRoll ("Ports", { { "strings", "G" }, { "keys", "G" }, { "lead", "G" }, { "cello", "F" } }, VoiceEngine::midi, id).wasOk()
                      && project.loadRoll (id, roll, remarks).wasOk();
    maket::slots::setEngine (roll, 2, VoiceEngine::synth, true);
    maket::slots::setEngine (roll, 3, VoiceEngine::conTimbre, true);

    // --- The project: a port and a channel per instrument ---
    {
        maket::edit::insertChord (roll, 0, 0.0, 6000.0, 500.0, 90);
        maket::edit::insertChord (roll, 1, 0.0, 6700.0, 500.0, 80);
        maket::edit::insertChord (roll, 2, 0.0, 7200.0, 500.0, 80);
        maket::edit::insertChord (roll, 3, 0.0, 4800.0, 500.0, 80);
        bool ok = made && project.saveRoll (id, roll).wasOk();
        ok = ok && project.midiDestinations().empty()
                && project.setInstrumentPort ("strings", "Maket 1", 1).wasOk() && project.setInstrumentPort ("keys", "IAC Driver Bus 1", 5).wasOk()
                && project.setInstrumentPort ("lead", "Maket 1", 1).failed()            // on the synth
                && project.setInstrumentPort ("cello", "Maket 1", 1).failed()           // on conTimbre
                && project.setInstrumentPort ("strings", "Maket 1", 0).failed() && project.setInstrumentPort ("strings", "Maket 1", 17).failed()
                && project.setInstrumentPort ("nobody", "Maket 1", 1).failed();
        const auto destinations = project.midiDestinations();
        ok = ok && destinations.size() == 2 && destinations.at ("strings") == maket::midi::Destination { "Maket 1", 1 }
                && destinations.at ("keys") == maket::midi::Destination { "IAC Driver Bus 1", 5 };
        // Kept with the project.
        maket::Project again;
        juce::StringArray said;
        ok = ok && maket::Project::open (folder, again, said).wasOk() && again.midiDestinations() == destinations;
        // The instrument's name changes: its port goes with it.
        ok = ok && again.renameInstrument ("keys", VoiceEngine::midi, "piano").wasOk() && again.midiDestinations().count ("piano") == 1
                && again.midiDestinations().at ("piano").channel == 5 && again.renameInstrument ("piano", VoiceEngine::midi, "keys").wasOk();
        // Taken away again: silent.
        ok = ok && again.setInstrumentPort ("keys", "", 5).wasOk() && again.midiDestinations().size() == 1 && again.setInstrumentPort ("keys", "IAC Driver Bus 1", 5).wasOk();
        bool listed = false;
        for (const auto& one : again.getInstruments())
            listed = listed || (one.name == "keys" && one.engine == VoiceEngine::midi && one.port == "IAC Driver Bus 1" && one.channel == 5 && one.byHand);
        checkRow (ok && listed && maket::midi::isOwnPort ("Maket 1") && maket::midi::isOwnPort ("Maket 4") && ! maket::midi::isOwnPort ("Maket 5") && ! maket::midi::isOwnPort ("IAC Driver Bus 1"),
                  "An instrument on VSTi/MIDI gets a port and a channel (1 to 16); one on the synth or on conTimbre does not. They are kept in the project's file, "
                  "go with the instrument when it is renamed, and can be taken away again. Maket's own ports are \"Maket 1\" to \"Maket 4\"");
    }

    const auto destinations = project.midiDestinations();

    // --- Notes ---
    {
        Roll r = roll;
        maket::edit::insertChord (r, 0, 500.0, 6050.0, 500.0, 127);       // a quarter tone above middle C
        maket::edit::insertChord (r, 0, 1000.0, 6149.0, 250.0, 1);
        const auto words = inWords (played (r, destinations));
        const juce::StringArray wanted { "0 Maket 1: note on 60 90 ch 1", "0 IAC Driver Bus 1: note on 67 80 ch 5",
                                         "500 Maket 1: note off 60 ch 1", "500 IAC Driver Bus 1: note off 67 ch 5", "500 Maket 1: note on 61 127 ch 1",
                                         "1000 Maket 1: note off 61 ch 1", "1000 Maket 1: note on 61 1 ch 1", "1250 Maket 1: note off 61 ch 1" };
        const bool keys = maket::midi::keyOf (6000.0) == 60 && maket::midi::keyOf (6049.0) == 60 && maket::midi::keyOf (6050.0) == 61 && maket::midi::keyOf (5950.0) == 60
                          && maket::midi::keyOf (5949.0) == 59 && maket::midi::keyOf (-300.0) == 0 && maket::midi::keyOf (20000.0) == 127;
        if (words != wanted) line ("| (the messages were: " + words.joinIntoString ("; ") + ") | |");
        checkRow (words == wanted && keys,
                  "A roll with two voices on VSTi/MIDI, one on the synth and one on conTimbre: only the two send MIDI, each to its port on its channel, a note-on at a note's start "
                  "with its velocity and a note-off at its end. The key is the nearest one; a pitch exactly between two keys goes to the upper. "
                  "Where a note ends as the next begins, the note-off leaves first");
    }

    // --- Curves: slot 2 to controller 1, slot 3 to controller 11 ---
    {
        Roll r = roll;
        r.voices[1].chords.clear();
        auto& first = noteAt (r, { 0, 0, 0 });
        first.duration = 1000.0;
        maket::curves::setPoints (first, 2, { { 0.0, 0.0, 0.0 }, { 1000.0, 1.0, 0.0 } });           // rises over the whole note
        maket::curves::setPoints (first, 3, { { 0.0, 1.0, 0.0 }, { 500.0, 0.5, 0.0 }, { 1000.0, 0.5, 0.0 } });   // falls to the half, then stays
        const auto second = maket::edit::insertChord (r, 0, 1000.0, 6200.0, 500.0, 70);             // no curve: sends no controller
        const auto third = maket::edit::insertChord (r, 0, 1500.0, 6400.0, 500.0, 70);
        maket::curves::setPoints (noteAt (r, third), 2, { { 0.0, 0.25, 0.0 }, { 500.0, 0.25, 0.0 } });    // level: one value
        juce::ignoreUnused (second);
        const auto messages = played (r, destinations);
        const auto one = valuesOf (messages, 1), eleven = valuesOf (messages, 11);

        // Controller 1: from 0 to 127 in rising steps, then the third note's 32; every value once.
        bool rising = one.size() > 90 && one.size() <= 129 && one.front() == 0;
        size_t top = 0;
        for (size_t i = 1; i < one.size(); ++i)
        {
            if (one[i] == 127 && top == 0) top = i;
            if (top == 0) rising = rising && one[i] > one[i - 1] && one[i] - one[i - 1] <= 2;
        }
        rising = rising && top > 0 && top + 2 == one.size() && one.back() == 32;
        // Controller 11: from 127 down to 64 in the first half second, then nothing more.
        bool falling = eleven.size() > 45 && eleven.size() <= 65 && eleven.front() == 127 && eleven.back() == 64;
        for (size_t i = 1; i < eleven.size(); ++i) falling = falling && eleven[i] < eleven[i - 1];
        double lastEleven = 0.0;
        for (const auto& m : messages)
            if (m.message.isController() && m.message.getControllerNumber() == 11) lastEleven = m.time;
        // Order at a note's start: its curve's first value is there before the key goes down.
        const auto words = inWords (messages);
        const bool order = words.indexOf ("0 Maket 1: cc 1 0 ch 1") >= 0 && words.indexOf ("0 Maket 1: cc 1 0 ch 1") < words.indexOf ("0 Maket 1: note on 60 90 ch 1")
                           && words.indexOf ("1500 Maket 1: cc 1 32 ch 1") < words.indexOf ("1500 Maket 1: note on 64 70 ch 1");
        // Between the first note's end and the third's start nothing is sent for the controllers.
        bool quiet = true;
        for (const auto& m : messages)
            if (m.message.isController() && m.time > 1000.5 && m.time < 1499.5) quiet = false;
        // A wider step sends fewer values.
        maket::NoteBlock whole;
        whole.roll = std::make_shared<Roll> (r);
        whole.length = 1.0e15;
        whole.engines = maket::playing::defaultEngines (r);
        const auto surface = maket::rollOfNoteBlocks ({ whole }, {}, {}, {}, destinations);
        const auto notes = maket::midi::notesOf (maket::playing::prepare (surface.roll, surface.engines).midi);
        const auto coarse = valuesOf (maket::midi::messagesForPass (notes, 0.0, forever, 100.0), 1);
        checkRow (rising && falling && lastEleven > 480.0 && lastEleven < 510.0 && order && quiet && coarse.size() == 12 && coarse[10] == 127,
                  "The curve of slot 2 goes out as controller 1 and that of slot 3 as controller 11, from 0 to 127, read every 10 ms and sent only when the value changes: "
                  "a rise over one second gives each value once, a level stretch gives nothing. The first value leaves before its note-on; a note without a curve sends no controller, "
                  "so it stays where the last curve left it. Read every 100 ms the same rise is 11 values and the last");
        if (! (rising && falling && order && quiet))
            line ("| (controller 1: " + juce::String ((int) one.size()) + " values, controller 11: " + juce::String ((int) eleven.size()) + ", last at " + juce::String (lastEleven, 1) + " ms) | |");
    }

    // --- Slot 3 stays a controller's curve beside a conTimbre voice, whose slot 3 is a gain ---
    {
        Roll r = roll;
        maket::curves::setPoints (noteAt (r, { 0, 0, 0 }), 3, { { 0.0, 0.5, 0.0 }, { 500.0, 1.0, 0.0 } });
        maket::curves::setPoints (noteAt (r, { 3, 0, 0 }), 3, { { 0.0, 0.5, 0.0 }, { 500.0, 1.0, 0.0 } });
        const auto engines = maket::playing::defaultEngines (r);
        const auto eleven = valuesOf (played (r, destinations), 11);
        int used = 0;
        juce::StringArray gains;
        for (const auto& m : maket::playing::messagesForPass (r, engines, 0.0, forever, 1, used))
            if (m.message.address == "gain") gains.add (m.message.toText());
        checkRow (! eleven.empty() && eleven.front() == 64 && eleven.back() == 127 && gains.size() >= 2 && gains[0].contains (" 0") && gains[gains.size() - 1].contains ("20"),
                  "In one roll the same curve in slot 3 is a gain from 0 to +20 dB on the conTimbre voice and controller 11 from 64 to 127 on the VSTi/MIDI voice: "
                  "each engine reads the slot its own way");
        if (eleven.empty() || gains.size() < 2) line ("| (gains: " + gains.joinIntoString ("; ") + ") | |");
    }

    // --- One key, two notes ---
    {
        Roll r = roll;
        r.voices[1].chords.clear();
        noteAt (r, { 0, 0, 0 }).duration = 1000.0;
        maket::edit::insertChord (r, 0, 400.0, 6000.0, 300.0, 50);        // the same key while the first still sounds
        maket::edit::insertChord (r, 1, 400.0, 6000.0, 300.0, 50);        // the same key on another channel: its own affair
        const auto words = inWords (played (r, destinations));
        const juce::StringArray wanted { "0 Maket 1: note on 60 90 ch 1", "400 Maket 1: note off 60 ch 1", "400 Maket 1: note on 60 50 ch 1", "400 IAC Driver Bus 1: note on 60 50 ch 5",
                                         "700 Maket 1: note off 60 ch 1", "700 IAC Driver Bus 1: note off 60 ch 5" };
        if (words != wanted) line ("| (the messages were: " + words.joinIntoString ("; ") + ") | |");
        checkRow (words == wanted,
                  "A key sounds once on a channel: a second note on a key that still sounds ends the first at that moment (note-off, then note-on) and is ended by its own note-off; "
                  "no note-off of the first comes later to cut it short. The same key on another channel is left alone");
    }

    // --- From the middle, to the end of a loop, and a stop ---
    {
        Roll r = roll;
        r.voices[1].chords.clear();
        auto& first = noteAt (r, { 0, 0, 0 });
        first.duration = 1000.0;
        maket::curves::setPoints (first, 2, { { 0.0, 0.0, 0.0 }, { 1000.0, 1.0, 0.0 } });
        maket::edit::insertChord (r, 0, 2000.0, 6500.0, 500.0, 60);
        const auto part = played (r, destinations, 250.0, 750.0);
        const auto one = valuesOf (part, 1);
        const auto words = inWords (part, false);
        const bool cut = words == juce::StringArray { "250 Maket 1: note on 60 90 ch 1", "750 Maket 1: note off 60 ch 1" }
                         && ! one.empty() && one.front() == 32 && one.back() == 95 && inWords (part).indexOf ("250 Maket 1: cc 1 32 ch 1") == 0;

        maket::NoteBlock whole;
        whole.roll = std::make_shared<Roll> (r);
        whole.length = 1.0e15;
        whole.engines = maket::playing::defaultEngines (r);
        const auto surface = maket::rollOfNoteBlocks ({ whole }, {}, {}, {}, destinations);
        const auto notes = maket::midi::notesOf (maket::playing::prepare (surface.roll, surface.engines).midi);
        const auto during = inWords (maket::midi::noteOffsAt (notes, 0.0, forever, 400.0), false);
        const auto between = maket::midi::noteOffsAt (notes, 0.0, forever, 1500.0);
        const auto all = maket::midi::allNotesOff (notes);
        checkRow (cut && during == juce::StringArray { "400 Maket 1: note off 60 ch 1" } && between.empty()
                      && all.size() == 1 && all[0].port == "Maket 1" && all[0].message.isAllNotesOff() && all[0].message.getChannel() == 1,
                  "A pass from 250 ms to 750 ms through a note of one second: the note is struck at 250 ms, with its curve at the value it has there (32 of 127) sent first, "
                  "and ended at 750 ms with the curve at 95. A stop at 400 ms ends the key that is down; a stop between two notes ends none. "
                  "\"All notes off\" goes once to every port and channel in use");
        if (! cut) line ("| (the pass: " + inWords (part).joinIntoString ("; ") + ") | |");
    }

    // --- Without a port: silent, and named ---
    {
        maket::midi::Destinations onlyStrings;
        onlyStrings["strings"] = destinations.at ("strings");
        maket::NoteBlock whole;
        whole.roll = std::make_shared<Roll> (roll);
        whole.length = 1.0e15;
        whole.engines = maket::playing::defaultEngines (roll);
        const auto some = maket::rollOfNoteBlocks ({ whole }, project.getVoices(), {}, {}, onlyStrings);
        const auto none = maket::rollOfNoteBlocks ({ whole }, project.getVoices(), {}, {}, {});

        maket::OscScheduler osc;
        maket::Transport transport (osc, 21);
        transport.setRoll (roll);
        transport.setVoiceTable (project.getVoices());
        transport.setMidiDestinations (onlyStrings);
        const auto pass = transport.nextPass (nullptr, 0.0, 0.0);
        checkRow (some.withoutPort == juce::StringArray { "keys" } && some.midiNotes == 1 && some.conTimbreNotes == 1 && some.synthNotes == 1
                      && none.withoutPort.size() == 2 && none.midiNotes == 0
                      && inWords (pass.midi) == juce::StringArray { "0 Maket 1: note on 60 90 ch 1", "500 Maket 1: note off 60 ch 1" }
                      && transport.voicesWithoutPort() == juce::StringArray { "keys" } && ! pass.messages.empty() && pass.synthNotes.size() == 1,
                  "An instrument without a port is silent and is named, so that the page can say which (\"keys\"); the other voices of the roll play as before: "
                  "the conTimbre voice sends its commands, the synth's note sounds, the voice with a port sends its MIDI");
    }

    // --- On the build surface: blocks of a snippet, each at its time ---
    {
        maket::NoteBlock a, b;
        a.roll = b.roll = std::make_shared<Roll> (roll);
        a.engines = b.engines = maket::playing::defaultEngines (roll);
        a.start = 1000.0; a.length = 500.0;
        b.start = 3000.0; b.length = 250.0;         // half of the snippet: its notes are ended where the block ends
        const auto surface = maket::rollOfNoteBlocks ({ a, b }, project.getVoices(), {}, {}, destinations);
        const auto words = inWords (maket::midi::messagesForPass (maket::midi::notesOf (maket::playing::prepare (surface.roll, surface.engines).midi), 0.0, forever));
        const juce::StringArray wanted { "1000 Maket 1: note on 60 90 ch 1", "1000 IAC Driver Bus 1: note on 67 80 ch 5", "1500 Maket 1: note off 60 ch 1", "1500 IAC Driver Bus 1: note off 67 ch 5",
                                         "3000 Maket 1: note on 60 90 ch 1", "3000 IAC Driver Bus 1: note on 67 80 ch 5", "3250 Maket 1: note off 60 ch 1", "3250 IAC Driver Bus 1: note off 67 ch 5" };
        int midiVoices = 0;
        for (size_t v = 0; v < surface.roll.voices.size(); ++v)
            midiVoices += surface.engines[v] == VoiceEngine::midi && surface.roll.voices[v].playPort.isNotEmpty() ? 1 : 0;
        if (words != wanted) line ("| (the messages were: " + words.joinIntoString ("; ") + ") | |");
        checkRow (words == wanted && surface.midiNotes == 4 && midiVoices == 2 && surface.withoutPort.isEmpty(),
                  "On the build surface two blocks of the snippet send their MIDI at the blocks' times; a block that uses half of the snippet ends its notes where it ends. "
                  "The surface's roll has one voice for every port and channel in use");
    }

    // --- The send thread and a play with a stop ---
    {
        Written written;
        maket::MidiScheduler midi;
        midi.setSink (&written);
        const double soon = maket::MidiScheduler::now() + 40.0;
        midi.sendAt ({ { soon + 20.0, "Maket 2", juce::MidiMessage::noteOff (3, 60) },
                       { soon, "Maket 2", juce::MidiMessage::controllerEvent (3, 1, 7) },
                       { soon, "Maket 2", juce::MidiMessage::noteOn (3, 60, (juce::uint8) 99) },
                       { soon + 10.0, "closed", juce::MidiMessage::noteOn (1, 60, (juce::uint8) 99) } }, 4);
        midi.sendAt ({ { soon + 60000.0, "Maket 2", juce::MidiMessage::noteOn (3, 61, (juce::uint8) 99) } }, 5);
        for (int i = 0; i < 300 && midi.numSent() + midi.numRefused() < 4; ++i) juce::Thread::sleep (10);
        const bool thread = written.taken() == juce::StringArray { "Maket 2: cc 1 7 ch 3", "Maket 2: note on 60 99 ch 3", "Maket 2: note off 60 ch 3" }
                            && midi.numSent() == 3 && midi.numRefused() == 1 && midi.numWaiting() == 1;
        midi.clear (4);
        const bool kept = midi.numWaiting() == 1;
        midi.clear (5);

        // A play of the roll through the transport, stopped while the first notes sound.
        Roll r = roll;
        noteAt (r, { 0, 0, 0 }).duration = 60000.0;
        noteAt (r, { 1, 0, 0 }).duration = 60000.0;
        Written heard;
        maket::MidiScheduler out;
        out.setSink (&heard);
        maket::OscScheduler osc;
        maket::Transport transport (osc, 22);
        transport.setRoll (r);
        transport.setVoiceTable (project.getVoices());
        transport.setMidiDestinations (destinations);
        transport.setMidiOut (&out);
        juce::String problem;
        const bool began = transport.play (0.0, 442.0, problem);
        for (int i = 0; i < 300 && out.numSent() < 2; ++i) juce::Thread::sleep (10);
        const int waitingWhilePlaying = out.numWaiting();
        transport.stop();
        const auto got = heard.taken();
        checkRow (thread && kept && began && transport.numMidiMessages() == 4 && waitingWhilePlaying == 2 && out.numWaiting() == 0
                      && got == juce::StringArray { "Maket 1: note on 60 90 ch 1", "IAC Driver Bus 1: note on 67 80 ch 5",
                                                    "Maket 1: note off 60 ch 1", "IAC Driver Bus 1: note off 67 ch 5",
                                                    "Maket 1: all notes off ch 1", "IAC Driver Bus 1: all notes off ch 5" },
                  "The send thread hands each message to its port at its time, those of one moment in the order they were given, and counts what a closed port refuses; "
                  "Stop takes back one play's waiting messages and leaves another's. A play through the transport, stopped while two long notes sound: "
                  "the two note-ons left, the two note-offs that waited a minute ahead are taken back, and each key is ended at once, with \"all notes off\" after");
        if (! (thread && began)) line ("| (the thread got: " + written.taken().joinIntoString ("; ") + " / the play: " + got.joinIntoString ("; ") + " / " + problem + ") | |");
    }

    folder.deleteRecursively();
    line();
}
