// ClosingStep8Tests.cpp — stage 8e: the closing test of step 8.
//
// The plan's words: "a plugin plays quarter tones and a glide with two controller curves". Joost does that by ear
// with one of his plugins; this is the same walk through the code under the app: a project with an instrument on
// VSTi/MIDI that has a plugin (a made-up one that writes down what it is given), a roll with a quarter-tone
// scale, a glide with two curves, a name in slot 1 and a chord of three deviations, played through the transport
// into the rack, block by block. The project is left in Temp/written by Maket/Closing project of step 8 by Maket,
// to open and play; there its instruments go to the port "Maket 1" until they are given a plugin.

#include "TestReport.h"
#include "../Source/Engine/MidiMapping.h"
#include "../Source/Engine/PluginRack.h"
#include "../Source/Engine/Transport.h"
#include "../Source/Model/CurveEdit.h"
#include "../Source/Model/Project.h"
#include "../Source/Model/RollEdit.h"

#include <cmath>

using namespace testreport;
using maket::PlayPitch;
using maket::Roll;
using maket::playing::VoiceEngine;

namespace
{
    /** A plugin that writes down what it is given: the block, the sample and the message. */
    struct Listening : maket::HostedInstrument
    {
        struct Heard { int block = 0, sample = 0; juce::MidiMessage message; };
        void prepare (double, int) override {}
        void process (juce::AudioBuffer<float>&, juce::MidiBuffer& midi) override
        {
            for (const auto meta : midi) heard.push_back ({ block, meta.samplePosition, meta.getMessage() });
            ++block;
        }
        std::vector<Heard> heard;
        int block = 0;

        /** The moment of a message in ms after the first block, at 48 kHz in blocks of 480. */
        static double msOf (const Heard& h)     { return h.block * 10.0 + h.sample / 48.0; }
    };

    void say (maket::Note& note, const juce::String& word)
    {
        auto content = maket::Llll::makeList();
        content.items.push_back (maket::Llll::makeSymbol (word));
        note.slots.push_back ({ 1, content });
    }

    /** The roll of the closing test, on the voices "solo" and "chord". */
    void write (Roll& r)
    {
        const auto add = [&r] (int voice, double onset, double cents, double length) -> maket::Note&
        {
            const auto ref = maket::edit::insertChord (r, voice, onset, cents, length, 90);
            return r.voices[(size_t) ref.voice].chords[(size_t) ref.chord].notes[(size_t) ref.note];
        };
        // A scale in quarter tones from C to E flat a quarter tone low, a note every half second.
        for (int i = 0; i < 8; ++i)
        {
            auto& note = add (0, 500.0 * i, 6000.0 + 50.0 * i, 400.0);
            if (i == 0) say (note, "arco");
        }
        // A glide from D up three quarter tones over three seconds, with two curves: slot 2 rises, slot 3 swells and falls.
        auto& gliding = add (0, 4500.0, 6200.0, 3000.0);
        gliding.breakpoints = { { 0.0, 0.0, 0.0, false, 0 }, { 1.0, 150.0, 0.0, false, 0 } };
        maket::curves::setPoints (gliding, 2, { { 0.0, 0.0, 0.0 }, { 3000.0, 1.0, 0.0 } });
        maket::curves::setPoints (gliding, 3, { { 0.0, 0.2, 0.0 }, { 1500.0, 1.0, 0.0 }, { 3000.0, 0.3, 0.0 } });
        say (gliding, "sul tasto");
        // A chord of three deviations: C, E a quarter tone high, G an eighth tone high.
        add (1, 8000.0, 6000.0, 2000.0);
        add (1, 8000.0, 6450.0, 2000.0);
        add (1, 8000.0, 6725.0, 2000.0);
    }

    juce::Result instruments (maket::Project& project, bool withPlugins)
    {
        auto bend = PlayPitch();
        bend.way = PlayPitch::oneChannel;
        auto row = PlayPitch();
        row.way = PlayPitch::perDeviation;
        row.channels = 4;
        juce::Result r = juce::Result::ok();
        const auto then = [&r] (const juce::Result& next) { if (r.wasOk()) r = next; };
        if (withPlugins)
        {
            then (project.setInstrumentPlugin ("solo", "A Player", "VST3", "<PLUGIN/>"));
            then (project.setInstrumentPlugin ("chord", "A Player", "VST3", "<PLUGIN/>"));
        }
        else
        {
            then (project.setInstrumentPort ("solo", "Maket 1", 1));
            then (project.setInstrumentPort ("chord", "Maket 1", 5));
        }
        then (project.setInstrumentPitch ("solo", bend, false));
        then (project.setInstrumentPitch ("chord", row, false));
        then (project.setInstrumentSound ("solo", "arco", "key 24"));
        then (project.setInstrumentSound ("solo", "sul tasto", "key 26, cc 20 100"));
        return r;
    }
}

void testClosingStep8 (const juce::File& temp)
{
    line ("## 42. The closing of step 8: a plugin plays quarter tones and a glide with two controller curves (stage 8e)");
    line();
    line ("The plan's closing test of step 8. Joost does it by ear with one of his plugins; here the same walk goes through the code under the app, "
          "with a made-up plugin that writes down what it is given, block by block, and a project is left to open: "
          "`Temp/written by Maket/Closing project of step 8 by Maket`.");
    line();
    line ("| Check | Result |");
    line ("|---|---|");

    const auto written = temp.getChildFile ("written by Maket");
    written.createDirectory();
    const auto folder = written.getChildFile ("Closing project of step 8 by Maket");
    folder.deleteRecursively();
    const auto scratch = written.getChildFile ("Closing project of step 8, tried");      // the same, with plugins, for what is tried and not left behind
    scratch.deleteRecursively();

    // --- The project that is left, and the one that is tried ---
    maket::Project left, tried;
    juce::String id, triedId;
    Roll roll, triedRoll;
    juce::StringArray remarks;
    {
        bool ok = maket::Project::create (folder, 48000.0, 442.0, left).wasOk() && left.newRoll ("Closing test of step 8", { { "solo", "G" }, { "chord", "G" } }, VoiceEngine::midi, id).wasOk()
                  && left.loadRoll (id, roll, remarks).wasOk();
        if (ok) write (roll);
        ok = ok && left.saveRoll (id, roll).wasOk() && instruments (left, false).wasOk();
        ok = ok && maket::Project::create (scratch, 48000.0, 442.0, tried).wasOk() && tried.newRoll ("Closing test of step 8", { { "solo", "G" }, { "chord", "G" } }, VoiceEngine::midi, triedId).wasOk()
                && tried.loadRoll (triedId, triedRoll, remarks).wasOk();
        if (ok) write (triedRoll);
        ok = ok && tried.saveRoll (triedId, triedRoll).wasOk() && instruments (tried, true).wasOk();

        maket::Project again;
        Roll back;
        juce::StringArray said;
        ok = ok && maket::Project::open (folder, again, said).wasOk() && again.loadRoll (id, back, said).wasOk();
        const auto to = ok ? again.midiDestinations() : maket::midi::Destinations();
        const bool kept = to.count ("solo") == 1 && to.count ("chord") == 1 && to.at ("solo").port == "Maket 1" && to.at ("solo").pitch.way == PlayPitch::oneChannel
                          && to.at ("chord").channel == 5 && to.at ("chord").pitch.way == PlayPitch::perDeviation && to.at ("chord").pitch.numChannels() == 4
                          && to.at ("solo").sounds.list.size() == 2 && back.numNotes() == 12
                          && maket::midi::remarksOf (back, to).empty();
        // Stage 8e: an instrument that loses its port keeps the channel it was given.
        bool channelKept = ok && again.setInstrumentPort ("chord", {}, 5).wasOk();
        maket::Project third;
        channelKept = channelKept && maket::Project::open (folder, third, said).wasOk();
        for (const auto& one : third.getInstruments())
            if (one.name == "chord") channelKept = channelKept && one.channel == 5 && one.port.isEmpty();
        channelKept = channelKept && third.setInstrumentPort ("chord", "Maket 1", 5).wasOk();
        checkRow (ok && kept && channelKept,
                  "A project is left to open, `Temp/written by Maket/Closing project of step 8 by Maket`: the instrument \"solo\" on one channel with a bend before each note, with the names arco and sul tasto for slot 1, "
                  "and the instrument \"chord\" with a row of four channels, both on the port \"Maket 1\" until they are given a plugin. Its roll has a scale in quarter tones, a glide with a curve in slot 2 and one in slot 3, "
                  "and a chord of three deviations. Opened again, everything is there and no note carries a mark. An instrument that loses its port keeps the channel it was given");
    }

    // --- Played through the transport into the rack ---
    maket::PluginRack rack;
    auto solo = std::make_shared<Listening>(), chord = std::make_shared<Listening>();
    rack.prepare (48000.0, 480);
    rack.set ("solo", solo);
    rack.set ("chord", chord);
    maket::OscScheduler osc;
    maket::Transport transport (osc, 51);
    transport.setRoll (triedRoll);
    transport.setVoiceTable (tried.getVoices());
    transport.setMidiDestinations (tried.midiDestinations());
    transport.setPlugins (&rack);
    transport.setSynthOffset (91.0);
    juce::String problem;
    const bool began = transport.play (0.0, 442.0, problem);
    // The first block begins where the roll's start is heard; 1050 blocks of 10 ms are 10.5 seconds.
    const double heard = transport.clockStartOfPlay() + 91.0;
    for (int b = 0; b < 1050; ++b) rack.render (nullptr, nullptr, 480, heard + 10.0 * b);
    transport.stop();
    rack.render (nullptr, nullptr, 480, heard + 10500.0);          // (what Stop sends, in the next block)

    const auto near = [] (double a, double b) { return std::abs (a - b) < 0.05; };

    // --- The quarter-tone scale ---
    {
        // Every note at its moment, on the nearest key, with the bend for what is left just before it in the same block.
        const int keys[] = { 60, 61, 61, 62, 62, 63, 63, 64 };
        const int bends[] = { 0, -2048, 0, -2048, 0, -2048, 0, -2048 };
        bool scale = began;
        int found = 0;
        for (size_t i = 0; i < solo->heard.size() && found < 8; ++i)
        {
            const auto& h = solo->heard[i];
            if (! h.message.isNoteOn() || h.message.getNoteNumber() < 40) continue;
            scale = scale && h.message.getNoteNumber() == keys[found] && near (Listening::msOf (h), 500.0 * found) && h.message.getChannel() == 1;
            // The last bend before this note-on is this note's bend, in the same block and not after it.
            int bend = 99999;
            double bendAt = -1.0;
            for (size_t k = 0; k < i; ++k)
                if (solo->heard[k].message.isPitchWheel()) { bend = solo->heard[k].message.getPitchWheelValue() - 8192; bendAt = Listening::msOf (solo->heard[k]); }
            scale = scale && bend == bends[found] && bendAt <= Listening::msOf (h) + 1.0e-9 && bendAt >= Listening::msOf (h) - 10.0;
            ++found;
        }
        // The pass begins with the bend range, and slot 1's "arco" is pressed before the first note.
        bool range = false, arco = false;
        for (const auto& h : solo->heard)
        {
            if (Listening::msOf (h) > 0.05) break;
            range = range || (h.message.isController() && h.message.getControllerNumber() == 6 && h.message.getControllerValue() == 2);
            arco = arco || (h.message.isNoteOn() && h.message.getNoteNumber() == 24);
        }
        checkRow (scale && found == 8 && range && arco,
                  "The scale in quarter tones reaches the plugin as eight notes at their moments (sample for sample: a note every 500 ms, the first one the \"Synth timing\" delay after the roll's start is due), "
                  "each on its nearest key with the bend for the rest just before it in the same block: no bend, a quarter tone down from the key above, and so on. "
                  "Before the first note the plugin gets the bend range and the keyswitch of \"arco\"");
        if (! (scale && found == 8)) line ("| (" + juce::String (found) + " notes found; " + problem + ") | |");
    }

    // --- The glide with its two curves ---
    {
        std::vector<int> bend, one, eleven;
        bool inside = true, keyswitch = false, controller20 = false;
        double noteOn = -1.0, noteOff = -1.0;
        for (const auto& h : solo->heard)
        {
            const double ms = Listening::msOf (h);
            if (ms < 4400.0) continue;
            if (h.message.isNoteOn() && h.message.getNoteNumber() == 62)        noteOn = ms;
            else if (h.message.isNoteOff() && h.message.getNoteNumber() == 62)  noteOff = ms;
            else if (h.message.isNoteOn() && h.message.getNoteNumber() == 26)   keyswitch = near (ms, 4490.0);
            else if (h.message.isPitchWheel())                                  { bend.push_back (h.message.getPitchWheelValue() - 8192); inside = inside && ms >= 4489.9 && ms <= 7500.1; }
            else if (h.message.isController() && h.message.getControllerNumber() == 1)   { one.push_back (h.message.getControllerValue()); inside = inside && ms >= 4499.9 && ms <= 7500.1; }
            else if (h.message.isController() && h.message.getControllerNumber() == 11)  { eleven.push_back (h.message.getControllerValue()); inside = inside && ms >= 4499.9 && ms <= 7500.1; }
            else if (h.message.isController() && h.message.getControllerNumber() == 20)  controller20 = h.message.getControllerValue() == 100;
        }
        // The bend rises from none to three quarter tones (150 of 200 cents: 6144); controller 1 rises from 0 to 127;
        // controller 11 swells from 25 to 127 and falls to 38.
        bool bendRises = bend.size() > 300 && bend.front() == 0 && bend.back() == 6144, oneRises = one.size() > 100 && one.front() == 0 && one.back() == 127;
        for (size_t i = 1; i < bend.size(); ++i) bendRises = bendRises && bend[i] > bend[i - 1];
        for (size_t i = 1; i < one.size(); ++i) oneRises = oneRises && one[i] > one[i - 1];
        int top = 0;
        for (int v : eleven) top = std::max (top, v);
        const bool swells = eleven.size() > 100 && eleven.front() == 25 && top == 127 && eleven.back() == 38;
        checkRow (near (noteOn, 4500.0) && near (noteOff, 7500.0) && bendRises && oneRises && swells && inside && keyswitch && controller20,
                  "The glide reaches the plugin as one note of three seconds on the key D, with a bend that rises from none to three quarter tones, each value once, "
                  "while controller 1 rises from 0 to 127 (the curve of slot 2) and controller 11 swells from 25 to 127 and falls back to 38 (the curve of slot 3): three things move at once while the note sounds, and nothing of them before or after it. "
                  "Slot 1's \"sul tasto\" is pressed 10 ms before the note, with its controller");
        if (! (bendRises && oneRises && swells))
            line ("| (bend " + juce::String ((int) bend.size()) + " values " + juce::String (bend.empty() ? 0 : bend.front()) + " to " + juce::String (bend.empty() ? 0 : bend.back())
                  + "; cc 1 " + juce::String ((int) one.size()) + " values " + juce::String (one.empty() ? -1 : one.front()) + " to " + juce::String (one.empty() ? -1 : one.back())
                  + "; cc 11 " + juce::String ((int) eleven.size()) + " values " + juce::String (eleven.empty() ? -1 : eleven.front()) + ", top " + juce::String (top) + ", " + juce::String (eleven.empty() ? -1 : eleven.back()) + ") | |");
    }

    // --- The chord of three deviations in a row of channels ---
    {
        juce::StringArray notes, bends;
        for (const auto& h : chord->heard)
        {
            if (h.message.isNoteOn())           notes.add (juce::String (juce::roundToInt (Listening::msOf (h))) + ": key " + juce::String (h.message.getNoteNumber()) + " ch " + juce::String (h.message.getChannel()));
            else if (h.message.isPitchWheel())  bends.add ("bend " + juce::String (h.message.getPitchWheelValue() - 8192) + " ch " + juce::String (h.message.getChannel()));
        }
        checkRow (notes == juce::StringArray { "8000: key 60 ch 1", "8000: key 65 ch 2", "8000: key 67 ch 3" } && bends == juce::StringArray { "bend 0 ch 1", "bend -2048 ch 2", "bend 1024 ch 3" }
                      && solo->heard.size() > 600 && rack.numWaiting() == 0,
                  "The chord of three deviations reaches its plugin on three channels of the row, each bent for its own note: C without a bend, E a quarter tone high as the key F bent a quarter tone down, "
                  "G an eighth tone high bent an eighth tone up. Each instrument's plugin got its own notes only, and after the roll nothing waits");
        if (notes.size() != 3) line ("| (got: " + notes.joinIntoString ("; ") + " / " + bends.joinIntoString ("; ") + ") | |");
    }

    // --- A stop in the middle of the glide ---
    {
        maket::PluginRack second;
        auto listening = std::make_shared<Listening>();
        second.prepare (48000.0, 480);
        second.set ("solo", listening);
        maket::Transport again (osc, 52);
        again.setRoll (triedRoll);
        again.setVoiceTable (tried.getVoices());
        again.setMidiDestinations (tried.midiDestinations());
        again.setPlugins (&second);
        again.setSynthOffset (91.0);
        juce::String why;
        const bool fromMiddle = again.play (5000.0, 442.0, why);
        const double from = again.clockStartOfPlay() + 91.0;
        for (int b = 0; b < 20; ++b) second.render (nullptr, nullptr, 480, from + 10.0 * b);
        // A play from the middle of the glide: what holds there first (sul tasto), then the note with the bend and the curves it has there.
        bool sulTasto = false, struck = false;
        int firstBend = 99999, firstOne = -1;
        for (const auto& h : listening->heard)
        {
            if (Listening::msOf (h) > 0.05) break;
            sulTasto = sulTasto || (h.message.isNoteOn() && h.message.getNoteNumber() == 26);
            struck = struck || (h.message.isNoteOn() && h.message.getNoteNumber() == 62);
            if (h.message.isPitchWheel() && firstBend == 99999) firstBend = h.message.getPitchWheelValue() - 8192;
            if (h.message.isController() && h.message.getControllerNumber() == 1 && firstOne < 0) firstOne = h.message.getControllerValue();
        }
        const size_t before = listening->heard.size();
        again.stop();
        second.render (nullptr, nullptr, 480, from + 200.0);
        bool ended = false, allOff = false;
        for (size_t i = before; i < listening->heard.size(); ++i)
        {
            ended = ended || (listening->heard[i].message.isNoteOff() && listening->heard[i].message.getNoteNumber() == 62) || listening->heard[i].message.isAllNotesOff();
            allOff = allOff || listening->heard[i].message.isAllNotesOff();
        }
        checkRow (fromMiddle && sulTasto && struck && firstBend == 1024 && firstOne == 21 && ended && allOff && second.numWaiting() == 0,
                  "A play from the middle of the glide first presses the keyswitch that holds there, then strikes the note with the bend and the curve it has at that place (half a second in: 25 of the 150 cents, 21 of 127). "
                  "Stop takes back everything that waited and ends the sound with \"all notes off\" in the next block");
        if (! (fromMiddle && struck)) line ("| (bend " + juce::String (firstBend) + ", cc 1 " + juce::String (firstOne) + "; " + why + ") | |");
    }

    scratch.deleteRecursively();
    line();
}
