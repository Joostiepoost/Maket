// PitchTests.cpp — stage 8b.1: exact pitch through a plugin or a port.
//
// What is checked here is which keys, channels and bends a roll makes for each way of getting the pitch, in which
// order and at which times, and what the project keeps. How an instrument answers a bend is tried by hand.

#include "TestReport.h"
#include "../Source/Engine/MidiMapping.h"
#include "../Source/Engine/Playing.h"
#include "../Source/Engine/PluginRack.h"
#include "../Source/Engine/SurfaceNotes.h"
#include "../Source/Engine/Transport.h"
#include "../Source/Model/CurveEdit.h"
#include "../Source/Model/Project.h"
#include "../Source/Model/RollEdit.h"
#include "../Source/Model/SlotPlan.h"

#include <cmath>
#include <limits>

using namespace testreport;
using maket::PlayPitch;
using maket::Roll;
using maket::midi::TimedMidi;
using maket::playing::VoiceEngine;

namespace
{
    const double forever = std::numeric_limits<double>::max();

    maket::Note& noteAt (Roll& roll, int voice, int chord, int note = 0)
    {
        return roll.voices[(size_t) voice].chords[(size_t) chord].notes[(size_t) note];
    }

    struct Made
    {
        std::vector<maket::midi::PlayNote> notes;
        std::vector<TimedMidi> setup, pass;
    };

    /** A whole play of `roll` as the transport makes it: the notes, what a pass begins with, and its messages. */
    Made played (const Roll& roll, const maket::midi::Destinations& destinations, double from = 0.0, double to = forever)
    {
        maket::NoteBlock whole;
        whole.roll = std::make_shared<Roll> (roll);
        whole.length = 1.0e15;
        whole.engines = maket::playing::defaultEngines (roll);
        const auto made = maket::rollOfNoteBlocks ({ whole }, {}, {}, {}, destinations);
        const auto prepared = maket::playing::prepare (made.roll, made.engines);
        Made result;
        result.notes = maket::midi::notesOf (prepared.midi);
        result.setup = maket::midi::setupOf (prepared.midi);
        result.pass = maket::midi::messagesForPass (result.notes, from, to);
        return result;
    }

    juce::StringArray inWords (const std::vector<TimedMidi>& messages)
    {
        juce::StringArray words;
        for (const auto& m : messages)
            words.add (juce::String (juce::roundToInt (m.time)) + " " + m.port + ": " + maket::midi::inWords (m.message));
        return words;
    }

    std::vector<int> bendsOf (const std::vector<TimedMidi>& messages, int channel = 0)
    {
        std::vector<int> values;
        for (const auto& m : messages)
            if (m.message.isPitchWheel() && (channel == 0 || m.message.getChannel() == channel)) values.push_back (m.message.getPitchWheelValue() - 8192);
        return values;
    }

    maket::midi::Destinations to (const juce::String& instrument, const juce::String& port, int channel, const PlayPitch& pitch)
    {
        maket::midi::Destinations destinations;
        destinations[instrument] = maket::midi::Destination (port, channel, pitch);
        return destinations;
    }

    PlayPitch way (int which, double range = 2.0, double lead = 0.0)
    {
        PlayPitch pitch;
        pitch.way = which;
        pitch.bendRange = range;
        pitch.lead = lead;
        return pitch;
    }

    void glide (maket::Note& note, double toCents)
    {
        note.breakpoints = { { 0.0, 0.0, 0.0, false, 0 }, { 1.0, toCents, 0.0, false, 0 } };
    }

    /** Writes words into slot 1 of a note, as the roll keeps them: words as symbols, whole numbers as numbers. */
    void say (maket::Note& note, const juce::String& words)
    {
        auto content = maket::Llll::makeList();
        juce::StringArray each;
        each.addTokens (words, " ", "");
        each.removeEmptyStrings();
        for (const auto& word : each)
            content.items.push_back (word.containsOnly ("0123456789") ? maket::Llll::makeInteger (word.getLargeIntValue()) : maket::Llll::makeSymbol (word));
        note.slots.push_back ({ 1, content });
    }

    juce::StringArray remarksIn (const std::vector<maket::midi::PlayNote>& notes)
    {
        juce::StringArray words;
        for (const auto& n : notes) words.add (n.remark.isEmpty() ? juce::String ("-") : n.remark);
        return words;
    }
}

void testPitch (const juce::File& work, const juce::File& temp)
{
    line ("## 39. Exact pitch through a plugin or a port (stages 8b.1 and 8b.2)");
    line();
    line ("An instrument on VSTi/MIDI has a way of getting its exact pitch (Joost, 14 Dec 2026): the nearest key without any bend; "
          "one channel, with a bend before each note and a glide as a moving bend; a row of fixed channels, each with its own deviation; "
          "the bend written by hand in a lane; or (stage 8b.2) a row of channels in which every note finds a channel with its deviation, also by the rules of MPE. The checks read the keys, channels and bends a roll makes, their order and their times, "
          "and the reason a note carries when it cannot be played as written. How an instrument answers a bend is tried by hand.");
    line();
    line ("| Check | Result |");
    line ("|---|---|");

    const auto folder = work.getChildFile ("Project with exact pitch");
    folder.deleteRecursively();
    maket::Project project;
    juce::String id;
    Roll roll;
    juce::StringArray remarks;
    const bool made = maket::Project::create (folder, 48000.0, 442.0, project).wasOk()
                      && project.newRoll ("Pitch", { { "violin", "G" }, { "viola", "G" }, { "cello", "F" } }, VoiceEngine::midi, id).wasOk()
                      && project.loadRoll (id, roll, remarks).wasOk();

    // --- The project keeps the way ---
    {
        maket::edit::insertChord (roll, 0, 0.0, 6000.0, 500.0, 90);
        maket::edit::insertChord (roll, 1, 0.0, 6000.0, 500.0, 90);
        maket::edit::insertChord (roll, 2, 0.0, 4800.0, 500.0, 90);
        bool ok = made && project.saveRoll (id, roll).wasOk()
                  && project.setInstrumentPort ("violin", "Maket 1", 1).wasOk() && project.setInstrumentPort ("viola", "Maket 1", 2).wasOk()
                  && project.setInstrumentPlugin ("cello", "Some Player", "VST3", "<PLUGIN/>").wasOk();
        // Nothing set: the nearest key, no lead, as a destination of stage 8d.
        ok = ok && project.midiDestinations().at ("violin") == maket::midi::Destination ("Maket 1", 1);

        auto bend = way (PlayPitch::oneChannel);
        ok = ok && project.setInstrumentPitch ("violin", bend, false).wasOk() && project.setInstrumentPitch ("cello", bend, false).wasOk();
        // The lead when none is set by hand: 10 ms on a port, none in a plugin; by hand it is kept.
        ok = ok && std::abs (project.midiDestinations().at ("violin").pitch.lead - 10.0) < 1.0e-9 && std::abs (project.midiDestinations().at ("cello").pitch.lead) < 1.0e-9;
        bend.lead = 25.0;
        ok = ok && project.setInstrumentPitch ("cello", bend, true).wasOk() && std::abs (project.midiDestinations().at ("cello").pitch.lead - 25.0) < 1.0e-9;

        // Fixed channels: a row from the instrument's channel on. It must end by channel 16, and a deviation that is
        // sent as a bend must lie within the bend range.
        auto fixed = way (PlayPitch::fixedChannels);
        fixed.deviations = { 0.0, 25.0, 50.0, 75.0 };
        ok = ok && project.setInstrumentPitch ("viola", fixed, false).wasOk() && project.midiDestinations().at ("viola").pitch.numChannels() == 4
                && project.setInstrumentChannel ("viola", 14).failed() && project.setInstrumentChannel ("viola", 13).wasOk() && project.setInstrumentChannel ("viola", 2).wasOk();
        auto tooFar = fixed;
        tooFar.deviations = { 0.0, 250.0 };
        ok = ok && project.setInstrumentPitch ("viola", tooFar, false).failed();
        tooFar.sendFixedBends = false;                              // tuned inside the instrument: any deviation
        ok = ok && project.setInstrumentPitch ("viola", tooFar, false).wasOk() && project.setInstrumentPitch ("viola", fixed, false).wasOk();
        auto none = fixed;
        none.deviations.clear();
        auto lane = way (PlayPitch::fromLane);
        lane.lane = 1;                                              // the sound's slot: no lane
        auto wrongRange = way (PlayPitch::oneChannel, 0.0);
        ok = ok && project.setInstrumentPitch ("viola", none, false).failed() && project.setInstrumentPitch ("viola", lane, false).failed()
                && project.setInstrumentPitch ("viola", wrongRange, false).failed() && project.setInstrumentPitch ("nobody", fixed, false).failed();

        // The violin on channel 1 and the viola's row 2 to 5 lie side by side. The violin moved onto channel 3 runs
        // into the viola's row: both rows say so, and nothing is moved. The first free row of four is then 6 to 9.
        const auto overlapOf = [&project] (const juce::String& name)
        {
            for (const auto& one : project.getInstruments()) if (one.name == name) return one.overlaps;
            return juce::String ("?");
        };
        const bool apart = overlapOf ("violin").isEmpty() && overlapOf ("viola").isEmpty();
        ok = ok && project.setInstrumentChannel ("violin", 3).wasOk();
        const bool into = overlapOf ("violin") == "viola" && overlapOf ("viola") == "violin" && project.midiDestinations().at ("viola").channel == 2;
        const bool rows = project.firstFreeChannel ("violin", 1) == 1 && project.firstFreeChannel ("violin", 4) == 6 && project.firstFreeChannel ("viola", 16) == 0;
        ok = ok && project.setInstrumentChannel ("violin", 1).wasOk();

        // Stage 8b.2: a row of channels, with or without the rules of MPE; 2 to 16 channels, and not past channel 16.
        auto row = way (PlayPitch::perDeviation, 48.0);
        row.channels = 6;
        row.mpe = true;
        auto one = row, many = row;
        one.channels = 1;
        many.channels = 16;
        const bool rowKept = project.setInstrumentPitch ("cello", row, false).wasOk() && project.midiDestinations().at ("cello").pitch.numChannels() == 6
                             && std::abs (project.midiDestinations().at ("cello").pitch.lead) < 1.0e-9
                             && project.setInstrumentPitch ("cello", one, false).failed() && project.setInstrumentChannel ("cello", 12).failed()
                             && project.setInstrumentChannel ("cello", 11).wasOk() && project.setInstrumentPitch ("cello", many, false).failed() && project.setInstrumentChannel ("cello", 1).wasOk();
        ok = ok && rowKept;

        // Kept with the project, and back after opening it again.
        maket::Project again;
        juce::StringArray said;
        const auto before = project.midiDestinations();
        const bool kept = maket::Project::open (folder, again, said).wasOk() && again.midiDestinations() == before
                          && again.midiDestinations().at ("viola").pitch.deviations == std::vector<double> { 0.0, 25.0, 50.0, 75.0 }
                          && again.midiDestinations().at ("cello").pitch.way == PlayPitch::perDeviation && again.midiDestinations().at ("cello").pitch.channels == 6 && again.midiDestinations().at ("cello").pitch.mpe;

        using maket::midi::deviationsFromText;
        const bool written = maket::midi::deviationsText ({ 0.0, 25.0, 50.0, 62.5 }) == "0 25 50 62.5" && deviationsFromText ("0, 50") == std::vector<double> { 0.0, 50.0 }
                             && deviationsFromText ("0 -50 +50") == std::vector<double> { 0.0, -50.0, 50.0 } && deviationsFromText ("0 fifty").empty() && deviationsFromText ("").empty()
                             && deviationsFromText ("0 5000").empty() && maket::midi::evenDeviations (2) == std::vector<double> { 0.0, 50.0 }
                             && maket::midi::evenDeviations (4) == std::vector<double> { 0.0, 25.0, 50.0, 75.0 };
        checkRow (ok && apart && into && rows && kept && written,
                  "An instrument on VSTi/MIDI keeps its way of getting the exact pitch in the project's file: the way, the bend range, the fixed channels' deviations, the lane. "
                  "Without one it plays the nearest key, as before this stage. A bend's lead is 10 ms on a port and none in a plugin until one is set by hand. "
                  "Fixed channels make a row from the instrument's channel on: a row that would run past channel 16 is refused, and so is a deviation beyond the bend range when Maket is to send it. "
                  "Two instruments on one port whose rows run into each other are both told which the other is, and nothing is moved; the first free row of four beside channels 2 to 5 begins at 6. "
                  "Deviations are written as \"0 25 50 75\"; two channels divide the semitone as 0 50. A row of channels for the deviations (stage 8b.2) has 2 to 16 channels, with or without the rules of MPE, and is kept the same way");
    }

    // One voice, played to "Maket 1" channel 1, for the rows below.
    const auto oneVoice = [] (const std::vector<std::tuple<double, double, double>>& chords)
    {
        Roll r;
        maket::Voice v;
        v.name = "violin";
        v.engine = "midi";
        r.voices.push_back (v);
        for (const auto& c : chords) maket::edit::insertChord (r, 0, std::get<0> (c), std::get<1> (c), std::get<2> (c), 90);
        return r;
    };

    // --- One channel: a bend before each note ---
    {
        // C, C a quarter tone higher (the key above, bent down), the same again, then C an eighth tone higher.
        const auto r = oneVoice ({ { 0.0, 6000.0, 400.0 }, { 500.0, 6050.0, 400.0 }, { 1000.0, 6050.0, 400.0 }, { 1500.0, 6025.0, 400.0 } });
        const auto plain = played (r, to ("violin", "Maket 1", 1, way (PlayPitch::oneChannel)));
        const juce::StringArray wanted { "0 Maket 1: bend 0 ch 1", "0 Maket 1: note on 60 90 ch 1", "400 Maket 1: note off 60 ch 1",
                                         "500 Maket 1: bend -2048 ch 1", "500 Maket 1: note on 61 90 ch 1", "900 Maket 1: note off 61 ch 1",
                                         "1000 Maket 1: note on 61 90 ch 1", "1400 Maket 1: note off 61 ch 1",
                                         "1500 Maket 1: bend 1024 ch 1", "1500 Maket 1: note on 60 90 ch 1", "1900 Maket 1: note off 60 ch 1" };
        const juce::StringArray setup { "0 Maket 1: cc 101 0 ch 1", "0 Maket 1: cc 100 0 ch 1", "0 Maket 1: cc 6 2 ch 1", "0 Maket 1: cc 38 0 ch 1",
                                        "0 Maket 1: cc 101 127 ch 1", "0 Maket 1: cc 100 127 ch 1" };
        // On a range of 12 semitones the same quarter tone is a sixth of that bend; the range is sent as 12.
        const auto wide = played (r, to ("violin", "Maket 1", 1, way (PlayPitch::oneChannel, 12.0)));
        // A lead of 10 ms: each bend leaves 10 ms before its note, the first one at the start of the pass.
        const auto ahead = played (r, to ("violin", "Maket 1", 1, way (PlayPitch::oneChannel, 2.0, 10.0)));
        juce::StringArray times;
        for (const auto& m : ahead.pass) if (m.message.isPitchWheel()) times.add (juce::String (juce::roundToInt (m.time)));
        // The range not sent: nothing before the notes.
        auto silent = way (PlayPitch::oneChannel);
        silent.sendBendRange = false;
        // The nearest key: no bend, and nothing before the notes.
        const auto nearest = played (r, to ("violin", "Maket 1", 1, way (PlayPitch::nearestKey)));
        checkRow (inWords (plain.pass) == wanted && inWords (plain.setup) == setup && remarksIn (plain.notes) == juce::StringArray { "-", "-", "-", "-" }
                      && bendsOf (wide.pass) == std::vector<int> { 0, -341, 171 } && inWords (wide.setup)[2] == "0 Maket 1: cc 6 12 ch 1"
                      && times == juce::StringArray { "0", "490", "1490" }
                      && played (r, to ("violin", "Maket 1", 1, silent)).setup.empty()
                      && bendsOf (nearest.pass).empty() && nearest.setup.empty() && nearest.pass.size() == 8,
                  "One channel: every note is on the key nearest to its pitch and a bend for what is left goes just before it; a bend that the channel has already is not sent again. "
                  "C, C a quarter tone higher twice, C an eighth tone higher, on a range of 2 semitones: no bend, a bend of 2048 down on the key C sharp once, 1024 up on C. "
                  "A pass begins with the standard message that sets the bend range (unless that is switched off). On a range of 12 semitones the same bends are a sixth as large. "
                  "With a lead of 10 ms each bend leaves 10 ms before its note, the very first at the start of the pass. An instrument on the nearest key sends no bend at all, as before");
        if (inWords (plain.pass) != wanted) line ("| (got: " + inWords (plain.pass).joinIntoString ("; ") + ") | |");
    }

    // --- A glide is a bend that moves; a key between for a wide one ---
    {
        auto r = oneVoice ({ { 0.0, 6000.0, 1000.0 } });
        glide (noteAt (r, 0, 0), 50.0);                         // C to C a quarter tone higher
        const auto small = played (r, to ("violin", "Maket 1", 1, way (PlayPitch::oneChannel)));
        const auto bends = bendsOf (small.pass);
        bool rising = bends.size() > 150 && bends.front() == 0 && bends.back() == 2048;
        for (size_t i = 1; i < bends.size(); ++i) rising = rising && bends[i] > bends[i - 1];
        double lastBend = 0.0, firstStep = 0.0;
        int count = 0;
        for (const auto& m : small.pass)
            if (m.message.isPitchWheel()) { if (++count == 2) firstStep = m.time; lastBend = m.time; }
        const bool timed = std::abs (firstStep - 5.0) < 1.0e-6 && std::abs (lastBend - 1000.0) < 1.0e-6 && small.notes[0].key == 60;
        // A pass from the middle: the note is struck there with the bend it has there.
        const auto middle = played (r, to ("violin", "Maket 1", 1, way (PlayPitch::oneChannel)), 500.0, forever);
        const bool fromMiddle = ! middle.pass.empty() && middle.pass[0].message.isPitchWheel() && middle.pass[0].message.getPitchWheelValue() - 8192 == 1024
                                && std::abs (middle.pass[0].time - 500.0) < 1.0e-6 && middle.pass[1].message.isNoteOn();

        // C to E, 400 cents, on a range of 2 semitones: the key D, bent from 2 semitones down to 2 up.
        glide (noteAt (r, 0, 0), 400.0);
        const auto between = played (r, to ("violin", "Maket 1", 1, way (PlayPitch::oneChannel)));
        const auto wideBends = bendsOf (between.pass);
        const bool onD = between.notes[0].key == 62 && between.notes[0].remark.isEmpty() && wideBends.front() == -8192 && wideBends.back() == 8191;
        // C to E flat, 300 cents: the key nearest to C that reaches both ends is C sharp.
        glide (noteAt (r, 0, 0), 300.0);
        const auto nearer = played (r, to ("violin", "Maket 1", 1, way (PlayPitch::oneChannel)));
        const bool onCSharp = nearer.notes[0].key == 61 && nearer.notes[0].remark.isEmpty() && bendsOf (nearer.pass).front() == -4096 && bendsOf (nearer.pass).back() == 8191;
        // C down to A, 300 cents down: the key B.
        glide (noteAt (r, 0, 0), -300.0);
        const bool down = played (r, to ("violin", "Maket 1", 1, way (PlayPitch::oneChannel))).notes[0].key == 59;
        // C to F, 500 cents: wider than twice the range. The note keeps its key, the bend stops at the range, and the note says why.
        glide (noteAt (r, 0, 0), 500.0);
        const auto tooWide = played (r, to ("violin", "Maket 1", 1, way (PlayPitch::oneChannel)));
        const bool stops = tooWide.notes[0].key == 60 && tooWide.notes[0].remark == "glide wider than the bend range" && bendsOf (tooWide.pass).back() == 8191;
        // On a range of 12 semitones it fits from C itself.
        const auto roomy = played (r, to ("violin", "Maket 1", 1, way (PlayPitch::oneChannel, 12.0)));
        const bool fits = roomy.notes[0].key == 60 && roomy.notes[0].remark.isEmpty() && bendsOf (roomy.pass).back() == 3413;
        checkRow (rising && timed && fromMiddle && onD && onCSharp && down && stops && fits,
                  "A glide on one channel is a bend that moves, read every 5 ms along the note: C gliding a quarter tone up over one second begins without bend and ends at 2048, each value once, the last at the note's end. "
                  "A pass from the middle strikes the note with the bend it has there. A glide that does not fit the bend range from its own key is played on a key between its start and its end (Joost, 14 Dec 2026): "
                  "C to E on a range of 2 semitones is the key D, bent from all the way down to all the way up; C to E flat is the key C sharp, the nearest to C that reaches both ends. "
                  "A glide wider than twice the range (C to F) keeps its key, stops at the range, and the note carries the reason. On a range of 12 semitones the same glide fits from C");
    }

    // --- Notes that sound together on one channel share its bend ---
    {
        // A tempered chord; then C held while a quarter tone enters; then two that touch; then two that begin together.
        Roll r = oneVoice ({ { 0.0, 6000.0, 400.0 }, { 0.0, 6400.0, 400.0 },
                             { 1000.0, 6000.0, 1000.0 }, { 1500.0, 6450.0, 400.0 },
                             { 3000.0, 6000.0, 500.0 }, { 3500.0, 6050.0, 500.0 },
                             { 5000.0, 6000.0, 500.0 }, { 5000.0, 6750.0, 500.0 } });
        const auto notes = played (r, to ("violin", "Maket 1", 1, way (PlayPitch::oneChannel))).notes;
        const juce::String shares = "shares its channel's bend with another note";
        juce::StringArray byStart;
        for (const auto& n : notes) byStart.add (juce::String (juce::roundToInt (n.start)) + "/" + juce::String (n.key) + ":" + (n.remark == shares ? "shares" : n.remark.isEmpty() ? "-" : "?"));
        const juce::StringArray wanted { "0/60:-", "0/64:-", "1000/60:shares", "1500/65:-", "3000/60:-", "3500/61:-", "5000/60:shares", "5000/68:shares" };
        // The same through the roll as it is edited, by the instrument's name: the page's marks.
        const auto marks = maket::midi::remarksOf (r, to ("violin", "Maket 1", 1, way (PlayPitch::oneChannel)));
        const bool marked = marks.size() == 3 && marks[0].why == shares && r.voices[0].chords[(size_t) marks[0].chord].onset < 1001.0
                            && maket::midi::remarksOf (r, to ("violin", "Maket 1", 1, way (PlayPitch::nearestKey))).empty()
                            && maket::midi::remarksOf (r, to ("someone else", "Maket 1", 1, way (PlayPitch::oneChannel))).empty();
        // A gliding note under a held one: both.
        Roll g = oneVoice ({ { 0.0, 6000.0, 1000.0 }, { 200.0, 6700.0, 400.0 } });
        glide (noteAt (g, 0, 0), 100.0);
        const bool both = remarksIn (played (g, to ("violin", "Maket 1", 1, way (PlayPitch::oneChannel))).notes) == juce::StringArray { shares, shares };
        checkRow (byStart == wanted && marked && both,
                  "On one channel the bend is the channel's: notes that sound together share it. A tempered chord needs none and is left alone. A quarter tone that enters while a tempered note is held bends that note with it: "
                  "the held note carries the reason, the new one is right. Two notes that only touch are both right. Two with different deviations that begin together both carry it, and so do a gliding note and whatever sounds with it. "
                  "The same reasons are found on the roll as it is edited, by the instrument's name, for the marks on the page; an instrument on the nearest key has none");
        if (byStart != wanted) line ("| (got: " + byStart.joinIntoString (" ") + ") | |");
    }

    // --- Fixed channels ---
    {
        Roll r = oneVoice ({ { 0.0, 6000.0, 400.0 }, { 500.0, 6050.0, 400.0 }, { 1000.0, 6025.0, 400.0 }, { 1500.0, 5950.0, 400.0 }, { 2000.0, 6000.0, 400.0 } });
        maket::curves::setPoints (noteAt (r, 0, 1), 2, { { 0.0, 64.0, 0.0 } });        // the quarter tone has a curve in slot 2
        glide (noteAt (r, 0, 4), 50.0);
        auto fixed = way (PlayPitch::fixedChannels);
        fixed.deviations = { 0.0, 50.0 };
        const auto two = played (r, to ("violin", "Maket 1", 3, fixed));
        juce::StringArray where;
        for (const auto& n : two.notes) where.add (juce::String (n.key) + " ch " + juce::String (n.channel) + (n.hasBend ? " bend" : ""));
        const juce::StringArray rowSetup { "0 Maket 1: cc 101 0 ch 3", "0 Maket 1: cc 100 0 ch 3", "0 Maket 1: cc 6 2 ch 3", "0 Maket 1: cc 38 0 ch 3", "0 Maket 1: cc 101 127 ch 3", "0 Maket 1: cc 100 127 ch 3",
                                           "0 Maket 1: bend 0 ch 3",
                                           "0 Maket 1: cc 101 0 ch 4", "0 Maket 1: cc 100 0 ch 4", "0 Maket 1: cc 6 2 ch 4", "0 Maket 1: cc 38 0 ch 4", "0 Maket 1: cc 101 127 ch 4", "0 Maket 1: cc 100 127 ch 4",
                                           "0 Maket 1: bend 2048 ch 4" };
        bool curveOnItsChannel = false, anyBend = false;
        for (const auto& m : two.pass)
        {
            curveOnItsChannel = curveOnItsChannel || (m.message.isController() && m.message.getControllerNumber() == 1 && m.message.getChannel() == 4);
            anyBend = anyBend || m.message.isPitchWheel();
        }
        // Tuned inside the instrument: no bends and no bend range, only the notes on their channels.
        auto inside = fixed;
        inside.sendFixedBends = false;
        inside.sendBendRange = false;
        // Four channels: the eighth tone has its own.
        auto four = fixed;
        four.deviations = { 0.0, 25.0, 50.0, 75.0 };
        const auto eighth = played (r, to ("violin", "Maket 1", 3, four)).notes;
        checkRow (where == juce::StringArray { "60 ch 3", "60 ch 4", "60 ch 3", "59 ch 4", "60 ch 3" }
                      && remarksIn (two.notes) == juce::StringArray { "-", "-", "no channel with this deviation", "-", "a glide is not played on fixed channels" }
                      && inWords (two.setup) == rowSetup && curveOnItsChannel && ! anyBend
                      && played (r, to ("violin", "Maket 1", 3, inside)).setup.empty()
                      && eighth[2].channel == 4 && eighth[2].key == 60 && eighth[2].remark.isEmpty() && eighth[1].channel == 5
                      && inWords (maket::midi::noBendOn (maket::midi::Destination ("Maket 1", 3, four))) == juce::StringArray { "0 Maket 1: bend 0 ch 3", "0 Maket 1: bend 0 ch 4", "0 Maket 1: bend 0 ch 5", "0 Maket 1: bend 0 ch 6" },
                  "Fixed channels, here channels 3 and 4 with the deviations 0 and 50 cents: a tempered note goes to channel 3, a quarter tone to channel 4 on the key below it, and its controller curve goes with it on channel 4. "
                  "No note brings a bend: a pass begins with each channel's bend range and bend (none on 3, 2048 on 4), or with nothing at all when the channels are tuned inside the instrument. "
                  "An eighth tone has no channel here: it plays on the nearest and carries the reason; with four channels (0 25 50 75) it has its own. A glide is not played and says so. "
                  "When an instrument's way is changed, \"no bend\" can be sent to every channel of its row");
        if (where.size() != 5 || inWords (two.setup) != rowSetup) line ("| (got: " + where.joinIntoString ("; ") + " / " + inWords (two.setup).joinIntoString ("; ") + ") | |");
    }

    // --- The bend by hand, from a lane ---
    {
        Roll r = oneVoice ({ { 0.0, 6000.0, 400.0 }, { 500.0, 6000.0, 400.0 }, { 1000.0, 6050.0, 1000.0 } });
        // The lane's middle is no bend, its top the bend range up: 0.625 is a quarter of the way up, 50 cents on a range of 2 semitones.
        maket::curves::setPoints (noteAt (r, 0, 0), 30, { { 0.0, 0.625, 0.0 } });
        maket::curves::setPoints (noteAt (r, 0, 2), 30, { { 0.0, 0.5, 0.0 }, { 1000.0, 0.0, 0.0 } });       // from none to all the way down
        auto lane = way (PlayPitch::fromLane);
        const auto byHand = played (r, to ("violin", "Maket 1", 1, lane));
        const auto bends = bendsOf (byHand.pass);
        juce::StringArray firstFour;
        for (int i = 0; i < 5 && i < (int) byHand.pass.size(); ++i) firstFour.add (inWords (byHand.pass)[i]);
        bool falling = bends.size() > 100 && bends[0] == 2048 && bends[1] == 0 && bends.back() == -8192;
        for (size_t i = 2; i < bends.size(); ++i) falling = falling && bends[i] < bends[i - 1];
        // By hand nothing is marked, also where notes with different bends sound together.
        Roll together = oneVoice ({ { 0.0, 6000.0, 1000.0 }, { 200.0, 6700.0, 400.0 } });
        maket::curves::setPoints (noteAt (together, 0, 0), 30, { { 0.0, 0.75, 0.0 } });
        const bool unmarked = maket::midi::remarksOf (together, to ("violin", "Maket 1", 1, lane)).empty();
        // Another lane; and a lane on a range of 12 semitones.
        auto other = lane;
        other.lane = 25;
        auto wide = way (PlayPitch::fromLane, 12.0);
        checkRow (firstFour == juce::StringArray { "0 Maket 1: bend 2048 ch 1", "0 Maket 1: note on 60 90 ch 1", "400 Maket 1: note off 60 ch 1", "500 Maket 1: bend 0 ch 1", "500 Maket 1: note on 60 90 ch 1" }
                      && falling && byHand.notes[2].key == 61 && remarksIn (byHand.notes) == juce::StringArray { "-", "-", "-" } && unmarked
                      && bendsOf (played (r, to ("violin", "Maket 1", 1, other)).pass) == std::vector<int> { 0 }
                      && bendsOf (played (r, to ("violin", "Maket 1", 1, wide)).pass).front() == 2048,
                  "The bend by hand: the instrument plays the nearest key and sends what is written in its lane (here slot 30) as the bend. The lane's middle is no bend, its top and bottom the bend range: "
                  "one point a quarter of the way up is 50 cents up on a range of 2 semitones and goes before the note; a note with nothing in the lane sets the bend back to none; "
                  "a curve from the middle to the bottom is a bend that moves from none to all the way down along the note. Another lane can be named; the lane is read the same on any bend range. By hand nothing is marked, also where notes with different bends sound together");
        if (firstFour.size() < 5 || ! falling) line ("| (got: " + inWords (byHand.pass).joinIntoString ("; ").substring (0, 400) + ") | |");
    }

    // --- Stage 8b.2: a row of channels, a channel for each deviation ---
    {
        auto row = way (PlayPitch::perDeviation);
        row.channels = 2;
        const auto channelsOf = [] (const std::vector<maket::midi::PlayNote>& notes)
        {
            juce::StringArray words;
            for (const auto& n : notes) words.add (juce::String (n.key) + " ch " + juce::String (n.channel));
            return words;
        };
        // C, a quarter tone, C, a quarter tone, an eighth tone: two channels settle on "none" and "a quarter tone",
        // and are bent once each; the eighth tone, when both are silent, takes the one that has been silent longest.
        const auto line1 = oneVoice ({ { 0.0, 6000.0, 400.0 }, { 500.0, 6050.0, 400.0 }, { 1000.0, 6000.0, 400.0 }, { 1500.0, 6050.0, 400.0 }, { 2000.0, 6025.0, 400.0 } });
        const auto settled = played (line1, to ("violin", "Maket 1", 3, row));
        juce::StringArray bends;
        for (const auto& m : settled.pass) if (m.message.isPitchWheel()) bends.add (inWords ({ m })[0]);
        const bool settles = channelsOf (settled.notes) == juce::StringArray { "60 ch 3", "61 ch 4", "60 ch 3", "61 ch 4", "60 ch 3" }
                             && bends == juce::StringArray { "0 Maket 1: bend 0 ch 3", "500 Maket 1: bend -2048 ch 4", "2000 Maket 1: bend 1024 ch 3" }
                             && remarksIn (settled.notes) == juce::StringArray { "-", "-", "-", "-", "-" };
        // The set-up: the bend range on both channels, no bend.
        const bool setup = settled.setup.size() == 12 && inWords (settled.setup)[2] == "0 Maket 1: cc 6 2 ch 3" && inWords (settled.setup)[8] == "0 Maket 1: cc 6 2 ch 4" && bendsOf (settled.setup).empty();

        // Three deviations at once on two channels: the third plays on the nearer channel as it is bent, and says so.
        const auto chord = played (oneVoice ({ { 0.0, 6000.0, 400.0 }, { 0.0, 6450.0, 400.0 }, { 0.0, 6725.0, 400.0 } }), to ("violin", "Maket 1", 3, row));
        const bool full = channelsOf (chord.notes) == juce::StringArray { "60 ch 3", "65 ch 4", "67 ch 3" } && remarksIn (chord.notes) == juce::StringArray { "-", "-", "no free channel for this deviation" }
                          && ! chord.notes[2].hasBend && bendsOf (chord.pass).size() == 2;
        // A channel that is bent a quarter tone up serves every quarter tone, on whatever key: C a quarter tone up, then E a quarter tone up while it still sounds.
        const auto same = played (oneVoice ({ { 0.0, 6050.0, 1000.0 }, { 0.0, 6000.0, 1000.0 }, { 300.0, 6450.0, 400.0 } }), to ("violin", "Maket 1", 3, row));
        const bool shared = channelsOf (same.notes) == juce::StringArray { "61 ch 3", "60 ch 4", "65 ch 3" } && remarksIn (same.notes) == juce::StringArray { "-", "-", "-" };

        // A glide has a channel to itself: a held C, a glide from C a quarter tone up beside it, a second C that joins
        // the held one, and a quarter tone that finds no channel while the glide lasts. After the glide its channel,
        // left a quarter tone up, serves a quarter tone without a new bend.
        auto g = oneVoice ({ { 0.0, 6000.0, 2000.0 }, { 500.0, 6000.0, 1000.0 }, { 600.0, 6000.0, 300.0 }, { 700.0, 6050.0, 300.0 }, { 1600.0, 6450.0, 300.0 } });
        glide (noteAt (g, 0, 1), 50.0);
        const auto gliding = played (g, to ("violin", "Maket 1", 3, row));
        int bendsAfterGlide = 0;
        for (const auto& m : gliding.pass) if (m.message.isPitchWheel() && m.time > 1500.5) ++bendsAfterGlide;
        const bool alone = channelsOf (gliding.notes) == juce::StringArray { "60 ch 3", "60 ch 4", "60 ch 3", "61 ch 3", "64 ch 4" }
                           && remarksIn (gliding.notes) == juce::StringArray { "-", "-", "-", "no free channel for this deviation", "-" }
                           && bendsOf (gliding.pass, 4).back() == 2048 && bendsAfterGlide == 0;
        // Two glides on two channels, and a third that finds none: it is played without its glide and says so.
        auto three = oneVoice ({ { 0.0, 6000.0, 1000.0 }, { 100.0, 6400.0, 1000.0 }, { 200.0, 6700.0, 500.0 } });
        for (int c = 0; c < 3; ++c) glide (noteAt (three, 0, c), 50.0);
        const auto glides3 = played (three, to ("violin", "Maket 1", 3, row));
        const bool third = remarksIn (glides3.notes) == juce::StringArray { "-", "-", "no free channel for this glide" } && glides3.notes[2].bendCurve.empty() && ! glides3.notes[2].hasBend;

        // Two voices of one instrument share its row: on the roll as it is edited, the third deviation is found across them.
        Roll two = oneVoice ({ { 0.0, 6000.0, 400.0 }, { 0.0, 6450.0, 400.0 } });
        maket::Voice second;
        second.name = "violin 2";
        second.engine = "midi";
        second.instrument = "violin";
        two.voices.push_back (second);
        maket::edit::insertChord (two, 1, 100.0, 6725.0, 200.0, 90);
        const auto across = maket::midi::remarksOf (two, to ("violin", "Maket 1", 3, row));
        const bool acrossVoices = across.size() == 1 && across[0].voice == 1 && across[0].why == "no free channel for this deviation";

        checkRow (settles && setup && full && shared && alone && third && acrossVoices,
                  "A row of channels (stage 8b.2), here channels 3 and 4: a note goes to a channel that is bent so that a key there gives its pitch; if there is none, to a silent channel, which is bent first, the one that has been silent longest. "
                  "A line of C and C a quarter tone higher settles on the two channels after one bend each; a channel bent for one quarter tone serves every quarter tone, on whatever key. "
                  "A third deviation while both channels sound plays on the nearer one as it is bent, without a bend of its own, and carries the reason. "
                  "A gliding note has a channel to itself until it ends: a note with no deviation joins the other channel, and after the glide its channel serves the deviation it was left with, without a new bend. "
                  "A glide that finds no silent channel is played without its glide and says so. Voices of one instrument share its row, also on the roll as it is edited");
        if (! (settles && setup && full && shared && alone && third && acrossVoices))
            line ("| (got: " + channelsOf (settled.notes).joinIntoString ("; ") + " / " + bends.joinIntoString ("; ") + " / setup " + juce::String ((int) settled.setup.size()) + " / " + channelsOf (chord.notes).joinIntoString ("; ") + " " + remarksIn (chord.notes).joinIntoString ("; ")
                  + " / " + channelsOf (same.notes).joinIntoString ("; ") + " / " + channelsOf (gliding.notes).joinIntoString ("; ") + " " + remarksIn (gliding.notes).joinIntoString ("; ") + " after " + juce::String (bendsAfterGlide)
                  + " / " + remarksIn (glides3.notes).joinIntoString ("; ") + " / across " + juce::String ((int) across.size()) + ") | |");
    }

    // --- Stage 8b.2: by the rules of MPE ---
    {
        auto mpe = way (PlayPitch::perDeviation, 48.0);
        mpe.channels = 4;
        mpe.mpe = true;
        const auto channelsOf = [] (const std::vector<maket::midi::PlayNote>& notes)
        {
            juce::StringArray words;
            for (const auto& n : notes) words.add (juce::String (n.channel));
            return words.joinIntoString (" ");
        };
        // Five notes one after another: channels 2, 3, 4, and round again; never channel 1.
        const auto line1 = played (oneVoice ({ { 0.0, 6000.0, 100.0 }, { 200.0, 6000.0, 100.0 }, { 400.0, 6000.0, 100.0 }, { 600.0, 6000.0, 100.0 }, { 800.0, 6050.0, 100.0 } }), to ("violin", "Maket 1", 1, mpe));
        // A chord of three with the same deviation: each alone; a fourth note at once shares, and says so.
        const auto chord = played (oneVoice ({ { 0.0, 6000.0, 400.0 }, { 0.0, 6400.0, 400.0 }, { 0.0, 6700.0, 400.0 }, { 0.0, 7200.0, 400.0 } }), to ("violin", "Maket 1", 1, mpe));
        // The set-up: channel 1 says that 3 channels for notes follow; each of those gets the bend range of 48.
        const juce::StringArray first { "0 Maket 1: cc 101 0 ch 1", "0 Maket 1: cc 100 6 ch 1", "0 Maket 1: cc 6 3 ch 1", "0 Maket 1: cc 101 127 ch 1", "0 Maket 1: cc 100 127 ch 1", "0 Maket 1: cc 101 0 ch 2", "0 Maket 1: cc 100 0 ch 2", "0 Maket 1: cc 6 48 ch 2" };
        juce::StringArray setupBegins;
        for (int i = 0; i < 8 && i < (int) line1.setup.size(); ++i) setupBegins.add (inWords (line1.setup)[i]);
        auto quiet = mpe;
        quiet.sendBendRange = false;
        // A quarter tone on a range of 48 semitones: a small bend; a glide of two octaves fits from its own key.
        auto wideGlide = oneVoice ({ { 0.0, 6000.0, 1000.0 } });
        glide (noteAt (wideGlide, 0, 0), 2400.0);
        const auto octaves = played (wideGlide, to ("violin", "Maket 1", 1, mpe));
        // A controller curve goes on its note's channel.
        auto curved = oneVoice ({ { 0.0, 6000.0, 400.0 }, { 0.0, 6400.0, 400.0 } });
        maket::curves::setPoints (noteAt (curved, 0, 1), 2, { { 0.0, 64.0, 0.0 } });
        bool curveOnItsChannel = false, anyOnFirst = false;
        for (const auto& m : played (curved, to ("violin", "Maket 1", 1, mpe)).pass)
        {
            curveOnItsChannel = curveOnItsChannel || (m.message.isController() && m.message.getControllerNumber() == 1 && m.message.getChannel() == 3);
            anyOnFirst = anyOnFirst || m.message.getChannel() == 1;
        }
        checkRow (channelsOf (line1.notes) == "2 3 4 2 3" && bendsOf (line1.pass).back() == -85
                      && channelsOf (chord.notes) == "2 3 4 2" && remarksIn (chord.notes) == juce::StringArray { "-", "-", "-", "more notes at once than channels" }
                      && setupBegins == first && line1.setup.size() == 5 + 3 * 6 && played (wideGlide, to ("violin", "Maket 1", 1, quiet)).setup.empty()
                      && octaves.notes[0].key == 60 && octaves.notes[0].remark.isEmpty() && bendsOf (octaves.pass).back() == 4096 && octaves.notes[0].channel == 2
                      && curveOnItsChannel && ! anyOnFirst,
                  "By the rules of MPE (stage 8b.2), here a row of four from channel 1: channel 1 carries no notes, and every note is alone on one of channels 2 to 4, the one that has been silent longest, so a line goes round them. "
                  "A chord of three has a channel for each note, also where they have the same deviation; a fourth note at once shares a channel and carries the reason. "
                  "A pass begins with channel 1 saying that three channels for notes follow, then the bend range of 48 semitones on each of them (both unless switched off). "
                  "On that range a glide of two octaves fits from its own key. A note's controller curve goes on its own channel");
        if (channelsOf (line1.notes) != "2 3 4 2 3" || setupBegins != first)
            line ("| (got: " + channelsOf (line1.notes) + " / " + channelsOf (chord.notes) + " / " + setupBegins.joinIntoString ("; ") + " / " + juce::String ((int) line1.setup.size()) + ") | |");
    }

    // --- Through the transport ---
    {
        Roll r = roll;
        noteAt (r, 0, 0).cents = 6050.0;
        maket::OscScheduler osc;
        maket::Transport transport (osc, 41);
        transport.setRoll (r);
        transport.setVoiceTable (project.getVoices());
        auto destinations = project.midiDestinations();
        destinations.erase ("cello");
        transport.setMidiDestinations (destinations);
        const auto first = transport.nextPass (nullptr, 0.0, 0.0);
        const auto words = inWords (first.midi);
        // The violin (one channel, channel 1): its bend range, then its bend and note. The viola (fixed, channels 2 to 5): the row's set-up, its note on channel 2.
        int ranges = 0, rowBends = 0;
        for (const auto& w : words) { ranges += w.contains ("cc 6 2") ? 1 : 0; rowBends += (w.contains ("bend") && ! w.contains ("ch 1")) ? 1 : 0; }
        const int bendAt = words.indexOf ("0 Maket 1: bend -2048 ch 1"), noteAt1 = words.indexOf ("0 Maket 1: note on 61 90 ch 1"), firstRange = words.indexOf ("0 Maket 1: cc 6 2 ch 1");
        // A loop: every round begins with the set-up again.
        transport.setLoop (0.0, 400.0);
        transport.setLoopOn (true);
        const auto round = transport.nextPass (nullptr, 0.0, 0.0);
        const auto second = transport.nextPass (&round, 0.0, 0.0);
        checkRow (ranges == 5 && rowBends == 4 && firstRange >= 0 && firstRange < bendAt && bendAt < noteAt1 && words.contains ("0 Maket 1: note on 60 90 ch 2")
                      && ! second.midi.empty() && second.midi.front().message.isController() && std::abs (second.midi.front().time - second.rollFrom) < 1.0e-6,
                  "Through the transport, with the project's instruments: the violin on one channel and the viola on four fixed channels, both on \"Maket 1\". "
                  "A pass begins with the bend range of all five channels and the four fixed bends, then the violin's bend, then the notes; every round of a loop begins with them again");
        if (! (ranges == 5 && rowBends == 4)) line ("| (got: " + words.joinIntoString ("; ") + ") | |");
    }

    // --- A project to open ---
    {
        const auto written = temp.getChildFile ("written by Maket");
        written.createDirectory();
        const auto left = written.getChildFile ("Exact pitch by Maket");
        left.deleteRecursively();
        maket::Project shown;
        juce::String rollId;
        Roll r;
        juce::StringArray said;
        bool ok = maket::Project::create (left, 48000.0, 442.0, shown).wasOk()
                  && shown.newRoll ("Exact pitch", { { "one channel", "G" }, { "fixed 0 50", "G" }, { "by hand", "G" }, { "nearest key", "G" }, { "a row of 2", "G" }, { "MPE", "G" }, { "keyswitches", "G" } }, VoiceEngine::midi, rollId).wasOk()
                  && shown.loadRoll (rollId, r, said).wasOk();
        const auto add = [&r] (int voice, double onset, double cents, double length) -> maket::Note&
        {
            const auto ref = maket::edit::insertChord (r, voice, onset, cents, length, 90);
            return r.voices[(size_t) ref.voice].chords[(size_t) ref.chord].notes[(size_t) ref.note];
        };
        if (ok)
        {
            // One channel: C, C a quarter tone up, a small glide, a glide played on a key between, one too wide (marked),
            // and a held C under which a quarter tone enters (the held one marked).
            add (0, 0.0, 6000.0, 800.0);
            add (0, 1000.0, 6050.0, 800.0);
            glide (add (0, 2000.0, 6000.0, 1800.0), 50.0);
            glide (add (0, 4000.0, 6000.0, 1800.0), 400.0);
            glide (add (0, 6000.0, 6000.0, 1800.0), 500.0);
            add (0, 8000.0, 6000.0, 1800.0);
            add (0, 9000.0, 6450.0, 800.0);
            // Fixed channels 0 and 50: C, C a quarter tone up, C an eighth tone up (marked), a glide (marked).
            add (1, 0.0, 6000.0, 800.0);
            add (1, 1000.0, 6050.0, 800.0);
            add (1, 2000.0, 6025.0, 800.0);
            glide (add (1, 4000.0, 6000.0, 1800.0), 50.0);
            // By hand, in slot 30: 50 cents up, nothing, and a bend that falls from none to a semitone down.
            maket::curves::setPoints (add (2, 0.0, 6000.0, 800.0), 30, { { 0.0, 0.625, 0.0 } });
            add (2, 1000.0, 6000.0, 800.0);
            maket::curves::setPoints (add (2, 2000.0, 6000.0, 1800.0), 30, { { 0.0, 0.5, 0.0 }, { 1800.0, 0.25, 0.0 } });
            // The nearest key: C, and C a quarter tone up, which sounds as C sharp.
            add (3, 0.0, 6000.0, 800.0);
            add (3, 1000.0, 6050.0, 800.0);
            // Stage 8b.2. A row of two channels: C and a quarter tone together, a third deviation with them (marked);
            // then a held C with a glide beside it, and a quarter tone that finds no channel meanwhile (marked).
            add (4, 0.0, 6000.0, 1800.0);
            add (4, 0.0, 6450.0, 1800.0);
            add (4, 500.0, 6725.0, 800.0);
            add (4, 4000.0, 6000.0, 3800.0);
            glide (add (4, 5000.0, 6400.0, 1800.0), 150.0);
            add (4, 5500.0, 6750.0, 800.0);
            // MPE, a row of five (four notes at once): a chord of four, each note with its own deviation, one of them
            // gliding; then five at once (the fifth marked).
            add (5, 0.0, 6000.0, 1800.0);
            add (5, 0.0, 6450.0, 1800.0);
            add (5, 0.0, 6725.0, 1800.0);
            glide (add (5, 0.0, 7200.0, 1800.0), -700.0);
            for (double cents : { 6000.0, 6400.0, 6700.0, 7100.0, 7450.0 }) add (5, 4000.0, cents, 1800.0);
            // Stage 8c.1: the lowest note of the first MPE chord swells in slot 3 (to the channel's pressure) and opens in lane 25 (to controller 74).
            auto& swelling = r.voices[5].chords[0].notes[0];
            maket::curves::setPoints (swelling, 3, { { 0.0, 0.1, 0.0 }, { 900.0, 1.0, 0.0 }, { 1800.0, 0.2, 0.0 } });
            maket::curves::setPoints (swelling, 25, { { 0.0, 0.0, 0.0 }, { 1800.0, 1.0, 0.0 } });
            // Stage 8c.2: slot 1 says "arco", nothing (arco lasts), "pizz", "trem", commands written out, and a name that is not in the list (marked).
            say (add (6, 0.0, 6000.0, 800.0), "arco");
            add (6, 1000.0, 6200.0, 800.0);
            say (add (6, 2000.0, 6400.0, 800.0), "pizz");
            say (add (6, 3000.0, 6500.0, 800.0), "trem");
            say (add (6, 4000.0, 6700.0, 800.0), "key 24");
            say (add (6, 5000.0, 7200.0, 800.0), "flautando");
        }
        auto fixed = way (PlayPitch::fixedChannels);
        fixed.deviations = { 0.0, 50.0 };
        ok = ok && shown.saveRoll (rollId, r).wasOk()
                && shown.setInstrumentPort ("one channel", "Maket 1", 1).wasOk() && shown.setInstrumentPitch ("one channel", way (PlayPitch::oneChannel), false).wasOk()
                && shown.setInstrumentPort ("fixed 0 50", "Maket 1", 2).wasOk() && shown.setInstrumentPitch ("fixed 0 50", fixed, false).wasOk()
                && shown.setInstrumentPort ("by hand", "Maket 1", 4).wasOk() && shown.setInstrumentPitch ("by hand", way (PlayPitch::fromLane), false).wasOk()
                && shown.setInstrumentPort ("nearest key", "Maket 1", 5).wasOk();
        auto rowOfTwo = way (PlayPitch::perDeviation);
        rowOfTwo.channels = 2;
        auto byMpe = way (PlayPitch::perDeviation, 48.0);
        byMpe.channels = 5;
        byMpe.mpe = true;
        ok = ok && shown.setInstrumentPort ("a row of 2", "Maket 1", 6).wasOk() && shown.setInstrumentPitch ("a row of 2", rowOfTwo, false).wasOk()
                && shown.setInstrumentPort ("MPE", "Maket 2", 1).wasOk() && shown.setInstrumentPitch ("MPE", byMpe, false).wasOk();
        maket::PlayRoute toPressure, toBrightness;
        toPressure.slot = 3;
        toPressure.kind = maket::PlayRoute::pressure;
        toBrightness.slot = 25;
        toBrightness.kind = maket::PlayRoute::controller;
        toBrightness.number = 74;
        ok = ok && shown.setInstrumentRoute ("MPE", toPressure).wasOk() && shown.setInstrumentRoute ("MPE", toBrightness).wasOk();
        ok = ok && shown.setInstrumentPort ("keyswitches", "Maket 1", 8).wasOk() && shown.setInstrumentSound ("keyswitches", "arco", "key 24").wasOk()
                && shown.setInstrumentSound ("keyswitches", "pizz", "key 25").wasOk() && shown.setInstrumentSound ("keyswitches", "trem", "key 26, cc 20 100").wasOk();
        maket::Project again;
        Roll back;
        ok = ok && maket::Project::open (left, again, said).wasOk() && again.loadRoll (rollId, back, said).wasOk();
        const auto marks = maket::midi::remarksOf (back, again.midiDestinations());
        juce::StringArray why;
        for (const auto& mark : marks) why.add (juce::String (mark.voice) + ":" + mark.why);
        why.sort (false);
        checkRow (ok && why == juce::StringArray { "0:glide wider than the bend range", "0:shares its channel's bend with another note", "1:a glide is not played on fixed channels", "1:no channel with this deviation",
                                                    "4:no free channel for this deviation", "4:no free channel for this deviation", "5:more notes at once than channels",
                                                    "6:slot 1: nothing is known as \"flautando\"" },
                  "A project is left to open, `Temp/written by Maket/Exact pitch by Maket`: one roll with a voice for each way. To the port \"Maket 1\": one channel on channel 1, fixed channels 0 and 50 on 2 and 3, by hand from slot 30 on 4, the nearest key on 5, a row of two on 6 and 7. To \"Maket 2\": MPE, a row of five from channel 1. "
                  "Opened again, seven of its notes carry a reason for their pitch: the eighth tone and the glide on the fixed channels, the glide of a fourth and the held note on one channel, two notes that find no channel in the row of two, and the fifth note at once by MPE. For stage 8c.1 the instrument \"MPE\" sends slot 3 to the channel's pressure and lane 25 to controller 74, and the lowest note of its first chord has a curve in each. For stage 8c.2 the instrument \"keyswitches\" (channel 8 of \"Maket 1\") has the names arco, pizz and trem, and its voice says them in slot 1; the last note says a name that is not in the list and carries an eighth reason");
        if (ok && why.size() != 8) line ("| (got: " + why.joinIntoString ("; ") + ") | |");
    }

    folder.deleteRecursively();
    line();
}


void testRoutes (const juce::File& work)
{
    line ("## 40. The routing table of the curves (stage 8c.1)");
    line();
    line ("Every curve slot of an instrument on VSTi/MIDI goes somewhere while a note sounds: to nothing, to a controller, or to the channel's pressure, "
          "its bottom and top becoming a \"from\" and a \"to\". As a rule slot 2 goes to controller 1 and slot 3 to controller 11 (Joost, 6 Dec 2026), and a lane to nothing. "
          "A note without a curve in a slot sends nothing for it.");
    line();
    line ("| Check | Result |");
    line ("|---|---|");

    const auto route = [] (int slot, int kind, int number = 1, double from = 0.0, double to = 127.0)
    {
        maket::PlayRoute r;
        r.slot = slot; r.kind = kind; r.number = number; r.from = from; r.to = to;
        return r;
    };
    const auto withRoutes = [] (const juce::String& port, int channel, const PlayPitch& pitch, std::vector<maket::PlayRoute> routes)
    {
        maket::midi::Destinations destinations;
        maket::midi::Destination to (port, channel, pitch);
        to.routes = std::move (routes);
        destinations["violin"] = to;
        return destinations;
    };
    const auto oneVoice = [] (const std::vector<std::tuple<double, double, double>>& chords)
    {
        Roll r;
        maket::Voice v;
        v.name = "violin";
        v.engine = "midi";
        r.voices.push_back (v);
        for (const auto& c : chords) maket::edit::insertChord (r, 0, std::get<0> (c), std::get<1> (c), std::get<2> (c), 90);
        return r;
    };
    const auto valuesOf = [] (const std::vector<TimedMidi>& messages, int controller, int channel = 0)
    {
        std::vector<int> values;
        for (const auto& m : messages)
        {
            if (channel != 0 && m.message.getChannel() != channel) continue;
            if (controller == maket::midi::pressureCurve && m.message.isChannelPressure()) values.push_back (m.message.getChannelPressureValue());
            else if (controller >= 0 && m.message.isController() && m.message.getControllerNumber() == controller) values.push_back (m.message.getControllerValue());
        }
        return values;
    };
    using maket::PlayRoute;

    // --- The rule, and routes laid over it ---
    {
        // One note with a point in slot 2 (kept as 0 to 127), a rising curve in slot 3 and one in lane 25 (kept as 0 to 1); a second note without any.
        Roll r = oneVoice ({ { 0.0, 6000.0, 1000.0 }, { 1500.0, 6000.0, 400.0 } });
        maket::curves::setPoints (noteAt (r, 0, 0), 2, { { 0.0, 127.0, 0.0 } });
        maket::curves::setPoints (noteAt (r, 0, 0), 3, { { 0.0, 0.0, 0.0 }, { 1000.0, 1.0, 0.0 } });
        maket::curves::setPoints (noteAt (r, 0, 0), 25, { { 0.0, 0.0, 0.0 }, { 1000.0, 1.0, 0.0 } });
        const auto plain = way (PlayPitch::nearestKey);

        const auto byRule = played (r, withRoutes ("Maket 1", 1, plain, {})).pass;
        const auto rule11 = valuesOf (byRule, 11);
        const bool rule = valuesOf (byRule, 1) == std::vector<int> { 127 } && rule11.size() > 50 && rule11.front() == 0 && rule11.back() == 127 && valuesOf (byRule, 74).empty()
                          && valuesOf (byRule, maket::midi::pressureCurve).empty();

        // Slot 2 to controller 2 between 40 and 100; slot 3 to the channel's pressure; lane 25 to controller 74, upside down.
        const auto routed = played (r, withRoutes ("Maket 1", 1, plain, { route (2, PlayRoute::controller, 2, 40.0, 100.0), route (3, PlayRoute::pressure), route (25, PlayRoute::controller, 74, 127.0, 0.0) })).pass;
        const auto pressure = valuesOf (routed, maket::midi::pressureCurve), brightness = valuesOf (routed, 74);
        bool pressureRises = pressure.size() > 50 && pressure.front() == 0 && pressure.back() == 127, brightnessFalls = brightness.size() > 50 && brightness.front() == 127 && brightness.back() == 0;
        for (size_t i = 1; i < pressure.size(); ++i) pressureRises = pressureRises && pressure[i] > pressure[i - 1];
        for (size_t i = 1; i < brightness.size(); ++i) brightnessFalls = brightnessFalls && brightness[i] < brightness[i - 1];
        const bool laid = valuesOf (routed, 2) == std::vector<int> { 100 } && valuesOf (routed, 1).empty() && valuesOf (routed, 11).empty() && pressureRises && brightnessFalls;
        // Nothing after the first note's end: the second note has no curve and sends none.
        bool quietAfter = true;
        for (const auto& m : routed) if (m.time > 1000.5 && ! m.message.isNoteOnOrOff()) quietAfter = false;

        // Slot 3 to nothing: only slot 2 is sent.
        const auto muted = played (r, withRoutes ("Maket 1", 1, plain, { route (3, PlayRoute::nothing) })).pass;
        const bool nothing = valuesOf (muted, 11).empty() && valuesOf (muted, 1) == std::vector<int> { 127 };

        // The lane of the bend by hand is the bend, whatever its route says.
        auto byHand = way (PlayPitch::fromLane);
        byHand.lane = 25;
        const auto bent = played (r, withRoutes ("Maket 1", 1, byHand, { route (25, PlayRoute::controller, 74) })).pass;
        const bool bendWins = valuesOf (bent, 74).empty() && bendsOf (bent).size() > 50;

        // On fixed channels and by MPE a curve goes on its note's channel, the pressure too.
        Roll two = oneVoice ({ { 0.0, 6000.0, 400.0 }, { 0.0, 6450.0, 400.0 } });
        maket::curves::setPoints (noteAt (two, 0, 1), 3, { { 0.0, 0.5, 0.0 } });
        auto mpe = way (PlayPitch::perDeviation, 48.0);
        mpe.mpe = true;
        const auto perNote = played (two, withRoutes ("Maket 1", 1, mpe, { route (3, PlayRoute::pressure) })).pass;
        const bool onItsChannel = valuesOf (perNote, maket::midi::pressureCurve, 3) == std::vector<int> { 64 } && valuesOf (perNote, maket::midi::pressureCurve, 2).empty();

        using maket::midi::routesWith;
        const auto all = routesWith ({ route (25, PlayRoute::controller, 74), route (3, PlayRoute::nothing) });
        const bool listed = all.size() == 3 && all[0] == maket::midi::ruleFor (2) && all[1].slot == 3 && all[1].kind == PlayRoute::nothing && all[2].slot == 25
                            && maket::midi::ruleFor (2).number == 1 && maket::midi::ruleFor (3).number == 11 && maket::midi::ruleFor (25).kind == PlayRoute::nothing
                            && maket::midi::isReservedController (6) && maket::midi::isReservedController (101) && maket::midi::isReservedController (123) && ! maket::midi::isReservedController (74);
        checkRow (rule && laid && quietAfter && nothing && bendWins && onItsChannel && listed,
                  "As a rule slot 2 goes to controller 1 and slot 3 to controller 11, and a lane to nothing. With routes laid over the rule: slot 2 to controller 2 between 40 and 100 (its top is sent as 100), "
                  "slot 3 to the channel's pressure (a rising curve is rising pressure, each value once), lane 25 to controller 74 from 127 to 0 (the same curve upside down). A slot that goes to nothing is not sent. "
                  "A note without a curve sends nothing for that slot. The lane of the bend by hand is the bend, whatever its route says. By MPE a note's pressure goes on its own channel. "
                  "Controllers 6, 38, 96 to 101 and 120 to 127 are not for curves");
        if (! (rule && laid && quietAfter && nothing && bendWins && onItsChannel && listed))
            line ("| (got: rule " + juce::String ((int) rule) + " laid " + juce::String ((int) laid) + " quiet " + juce::String ((int) quietAfter) + " nothing " + juce::String ((int) nothing)
                  + " bend " + juce::String ((int) bendWins) + " channel " + juce::String ((int) onItsChannel) + " listed " + juce::String ((int) listed) + " / " + inWords (perNote).joinIntoString ("; ").substring (0, 300) + ") | |");
    }

    // --- Stage 8c.3: a dial of the plugin ---
    {
        const auto toDial = [&route] (int slot, const juce::String& id, double from = 0.0, double to = 100.0)
        {
            auto r = route (slot, PlayRoute::dial, 1, from, to);
            r.dialId = id;
            r.dialName = "Cutoff";
            return r;
        };
        Roll r = oneVoice ({ { 0.0, 6000.0, 1000.0 }, { 1500.0, 6000.0, 400.0 } });
        maket::curves::setPoints (noteAt (r, 0, 0), 3, { { 0.0, 0.0, 0.0 }, { 1000.0, 1.0, 0.0 } });
        maket::curves::setPoints (noteAt (r, 0, 0), 25, { { 0.0, 0.5, 0.0 } });
        const auto plain = way (PlayPitch::nearestKey);
        const auto port = maket::midi::pluginPort ("violin");
        // Slot 3 turns the dial "cutoff" over 20 to 60 per cent of its travel; lane 25 sets the dial "res" once.
        const auto turned = played (r, withRoutes (port, 1, plain, { toDial (3, "cutoff", 20.0, 60.0), toDial (25, "res") })).pass;
        std::vector<double> cutoff, res;
        bool inOrder = true, onlyWhileItSounds = true, noControllers = true;
        double lastTime = -1.0;
        for (const auto& m : turned)
        {
            if (m.isDial())
            {
                (m.dial == "cutoff" ? cutoff : res).push_back (m.value);
                inOrder = inOrder && m.time >= lastTime && m.port == port;
                onlyWhileItSounds = onlyWhileItSounds && m.time <= 1000.5;
                lastTime = m.time;
            }
            else if (m.message.isController()) noControllers = false;
        }
        bool rises = cutoff.size() > 50 && std::abs (cutoff.front() - 0.2) < 1.0e-6 && std::abs (cutoff.back() - 0.6) < 1.0e-6;
        for (size_t i = 1; i < cutoff.size(); ++i) rises = rises && cutoff[i] > cutoff[i - 1];
        const bool once = res.size() == 1 && std::abs (res[0] - 0.5) < 1.0e-6;
        // The same routes on a MIDI port: a port has no dials, nothing is sent for them.
        bool anyOnPort = false;
        for (const auto& m : played (r, withRoutes ("Maket 1", 1, plain, { toDial (3, "cutoff"), toDial (25, "res") })).pass) anyOnPort = anyOnPort || m.isDial() || m.message.isController();

        // The rack sets the dial before the block in which its moment lies, and gives the instrument the block's MIDI as before.
        struct WithDials : maket::HostedInstrument
        {
            juce::StringArray got;
            int block = 0;
            void prepare (double, int) override {}
            void process (juce::AudioBuffer<float>&, juce::MidiBuffer& midi) override
            {
                for (const auto meta : midi) got.add (juce::String (block) + ": " + maket::midi::inWords (meta.getMessage()));
                ++block;
            }
            void setDial (const juce::String& id, float value) override     { got.add (juce::String (block) + ": dial " + id + " " + juce::String (value, 2)); }
        };
        maket::PluginRack rack;
        auto violin = std::make_shared<WithDials>();
        rack.prepare (48000.0, 480);
        rack.set ("violin", violin);
        TimedMidi first, second;
        first.time = 5000002.0; first.port = port; first.dial = "cutoff"; first.value = 0.25;
        second.time = 5000012.0; second.port = port; second.dial = "cutoff"; second.value = 0.75;
        rack.addMidi ({ first, TimedMidi (5000003.0, port, juce::MidiMessage::noteOn (1, 60, (juce::uint8) 90)), second }, 5);
        rack.render (nullptr, nullptr, 480, 5000000.0);
        rack.render (nullptr, nullptr, 480, 5000010.0);
        const bool inRack = violin->got == juce::StringArray { "0: dial cutoff 0.25", "0: note on 60 90 ch 1", "1: dial cutoff 0.75" } && rack.numWaiting() == 0;
        // A stop takes back the dial's settings that still wait, as it does the notes.
        rack.addMidi ({ second }, 5);
        rack.clearWaiting (5);
        const bool takenBack = rack.numWaiting() == 0;

        checkRow (rises && once && inOrder && onlyWhileItSounds && noControllers && ! anyOnPort && inRack && takenBack,
                  "Stage 8c.3: a curve can go to a dial of the plugin itself, by the plugin's own name for that dial. It is read on the same grid as a controller and is a part of the dial's travel: "
                  "a rising curve in slot 3, from 20 to 60 per cent, turns the dial from 0.2 to 0.6, each value once; one point sets a dial once; nothing is sent after the note. "
                  "On a MIDI port such a route sends nothing: only a plugin has dials. The rack sets a dial before the block in which its moment lies and passes the block's notes on as before; a stop takes back the settings that still wait");
        if (! (rises && once && inRack)) line ("| (got: " + juce::String ((int) cutoff.size()) + " values, first " + juce::String (cutoff.empty() ? -1.0 : cutoff.front(), 3) + " last " + juce::String (cutoff.empty() ? -1.0 : cutoff.back(), 3)
                                               + "; res " + juce::String ((int) res.size()) + "; rack: " + violin->got.joinIntoString ("; ") + ") | |");
    }

    // --- The project keeps the routes ---
    {
        const auto folder = work.getChildFile ("Project with routes");
        folder.deleteRecursively();
        maket::Project project;
        juce::String id;
        bool ok = maket::Project::create (folder, 48000.0, 442.0, project).wasOk()
                  && project.newRoll ("Curves", { { "violin", "G" } }, VoiceEngine::midi, id).wasOk();
        Roll r;
        juce::StringArray remarks;
        ok = ok && project.loadRoll (id, r, remarks).wasOk();
        if (ok) maket::edit::insertChord (r, 0, 0.0, 6000.0, 500.0, 90);
        ok = ok && project.saveRoll (id, r).wasOk() && project.setInstrumentPort ("violin", "Maket 1", 1).wasOk();
        const bool none = ok && project.midiDestinations().at ("violin").routes.empty();
        ok = ok && project.setInstrumentRoute ("violin", route (3, PlayRoute::pressure)).wasOk()
                && project.setInstrumentRoute ("violin", route (25, PlayRoute::controller, 74, 20.0, 110.0)).wasOk()
                && project.setInstrumentRoute ("violin", route (2, PlayRoute::controller, 2)).wasOk()
                && project.setInstrumentRoute ("violin", route (2, PlayRoute::controller, 1)).wasOk();          // the rule again: not kept
        const auto set = ok ? project.midiDestinations().at ("violin").routes : std::vector<maket::PlayRoute>();
        const bool kept = set.size() == 2 && set[0] == route (3, PlayRoute::pressure) && set[1] == route (25, PlayRoute::controller, 74, 20.0, 110.0);
        const bool refused = project.setInstrumentRoute ("violin", route (1, PlayRoute::controller, 5)).failed()            // slot 1 holds no curve
                             && project.setInstrumentRoute ("violin", route (20, PlayRoute::controller, 5)).failed()        // nor do the dynamics
                             && project.setInstrumentRoute ("violin", route (25, PlayRoute::controller, 101)).failed()      // the bend range's controller
                             && project.setInstrumentRoute ("violin", route (25, PlayRoute::controller, 128)).failed()
                             && project.setInstrumentRoute ("violin", route (25, PlayRoute::controller, 74, 0.0, 200.0)).failed()
                             && project.setInstrumentRoute ("nobody", route (25, PlayRoute::controller, 74)).failed();
        maket::Project again;
        juce::StringArray said;
        const bool back = ok && maket::Project::open (folder, again, said).wasOk() && again.midiDestinations() == project.midiDestinations() && again.midiDestinations().at ("violin").routes.size() == 2;
        // Stage 8c.3: a dial only for an instrument that plays through a plugin; its from and to are per cent.
        auto cutoff = route (26, PlayRoute::dial, 1, 0.0, 100.0);
        cutoff.dialId = "cutoff";
        cutoff.dialName = "Cutoff";
        auto tooFar = cutoff;
        tooFar.to = 127.0;
        auto nameless = cutoff;
        nameless.dialId.clear();
        const bool onPort = ok && project.setInstrumentRoute ("violin", cutoff).failed();
        const bool onPlugin = ok && project.setInstrumentPlugin ("violin", "Some Player", "VST3", "<PLUGIN/>").wasOk() && project.setInstrumentRoute ("violin", tooFar).failed()
                              && project.setInstrumentRoute ("violin", nameless).failed() && project.setInstrumentRoute ("violin", cutoff).wasOk();
        maket::Project withDial;
        const bool dialBack = onPlugin && maket::Project::open (folder, withDial, said).wasOk() && withDial.midiDestinations() == project.midiDestinations()
                              && withDial.midiDestinations().at ("violin").routes.back().dialName == "Cutoff" && withDial.midiDestinations().at ("violin").routes.back().kind == PlayRoute::dial
                              && project.setInstrumentRoute ("violin", maket::midi::ruleFor (26)).wasOk();
        ok = ok && onPort && onPlugin && dialBack;
        // A lane back to nothing is the rule: nothing is kept for it.
        const bool away = ok && project.setInstrumentRoute ("violin", maket::midi::ruleFor (25)).wasOk() && project.midiDestinations().at ("violin").routes.size() == 1;
        checkRow (ok && none && kept && refused && back && away,
                  "The project keeps, per instrument on VSTi/MIDI, the slots that do not follow the rule: here slot 3 to the channel's pressure and lane 25 to controller 74 between 20 and 110. "
                  "A slot set to what the rule says anyway is not kept. Refused: a slot that holds no curve (1, 20), a controller that is not for curves or does not exist, a \"to\" beyond 127. "
                  "The routes are back after the project is opened again, and a lane set back to nothing is forgotten. A dial of the plugin (stage 8c.3) is refused for an instrument on a port, taken for one with a plugin, with its from and to in per cent, and kept the same way");
        folder.deleteRecursively();
    }
    line();
}


void testSounds (const juce::File& work)
{
    line ("## 41. What slot 1 sends (stage 8c.2)");
    line();
    line ("On an instrument on VSTi/MIDI, slot 1 of a note holds a name, and the instrument's list says what that name sends just before the note (Joost, 14 Dec 2026): "
          "a keyswitch by its MIDI note number, a program change, a bank, a controller set once; or slot 1 holds those commands themselves. "
          "It lasts until a later note says something else.");
    line();
    line ("| Check | Result |");
    line ("|---|---|");

    using maket::midi::commandsFrom;
    using maket::midi::SoundCommand;
    const auto oneVoice = [] (const std::vector<std::tuple<double, double, double>>& chords)
    {
        Roll r;
        maket::Voice v;
        v.name = "violin";
        v.engine = "midi";
        r.voices.push_back (v);
        for (const auto& c : chords) maket::edit::insertChord (r, 0, std::get<0> (c), std::get<1> (c), std::get<2> (c), 90);
        return r;
    };
    const auto withSounds = [] (int channel, const PlayPitch& pitch, double lead = 10.0)
    {
        maket::midi::Destinations destinations;
        maket::midi::Destination to ("Maket 1", channel, pitch);
        to.sounds.list = { { "arco", "key 24" }, { "pizz", "key 25 64" }, { "flute", "bank 0 3 program 12" }, { "con sord", "key 26, cc 20 127" } };
        to.sounds.lead = lead;
        destinations["violin"] = to;
        return destinations;
    };

    // --- The words ---
    {
        juce::String why;
        const auto key = commandsFrom ("key 24"), keyWithVelocity = commandsFrom ("KEY 25 64"), program = commandsFrom ("program 12"), banked = commandsFrom ("bank 0 3 program 12"),
                   several = commandsFrom ("key 26, cc 20 127"), oneBank = commandsFrom ("bank 5");
        const bool read = key.size() == 1 && key[0].kind == SoundCommand::key && key[0].a == 24 && key[0].b == 100
                          && keyWithVelocity.size() == 1 && keyWithVelocity[0].a == 25 && keyWithVelocity[0].b == 64
                          && program.size() == 1 && program[0].kind == SoundCommand::program && program[0].a == 12
                          && banked.size() == 2 && banked[0].kind == SoundCommand::bank && banked[0].a == 0 && banked[0].b == 3 && banked[1].kind == SoundCommand::program
                          && several.size() == 2 && several[1].kind == SoundCommand::controller && several[1].a == 20 && several[1].b == 127
                          && oneBank.size() == 1 && oneBank[0].b == -1;
        const bool refused = commandsFrom ("pizz", &why).empty() && why.isNotEmpty() && commandsFrom ("key").empty() && commandsFrom ("key 200").empty() && commandsFrom ("key C0").empty()
                             && commandsFrom ("cc 32").empty() && commandsFrom ("cc 123 0").empty() && commandsFrom ("program 1 2").empty() && commandsFrom ("").empty();
        maket::PlaySounds sounds;
        sounds.list = { { "arco", "key 24" }, { "Con Sord", "key 26, cc 20 127" } };
        using maket::midi::soundFor;
        const bool found = soundFor ("arco", sounds) == "key 24" && soundFor ("ARCO", sounds) == "key 24" && soundFor ("con sord", sounds) == "key 26, cc 20 127"
                           && soundFor ("key 30", sounds) == "key 30" && soundFor ("flautando", sounds).isEmpty() && soundFor ("", sounds).isEmpty();
        maket::Note n;
        say (n, "con sord");
        maket::Note k;
        say (k, "key 24");
        const bool words = maket::midi::wordsOf (n.slots[0].content) == "con sord" && maket::midi::wordsOf (k.slots[0].content) == "key 24";
        checkRow (read && refused && found && words,
                  "What slot 1 can send is written as key 24 (a keyswitch, by its MIDI note number; a velocity may follow, 100 otherwise), program 12, bank 0 3 program 12, cc 32 5, several with commas between; every number goes out as it is written. "
                  "A key by a note name, a number above 127, a controller without its value and the channel's own commands (120 to 127) are refused, with the reason. "
                  "The words of slot 1 are looked up in the instrument's list, capitals not counting; words that are commands themselves are sent as they are; anything else is not known");
    }

    // --- Before the note, and lasting ---
    {
        Roll r = oneVoice ({ { 100.0, 6000.0, 300.0 }, { 500.0, 6200.0, 300.0 }, { 1000.0, 6400.0, 300.0 }, { 1500.0, 6500.0, 300.0 }, { 2000.0, 6700.0, 300.0 }, { 2500.0, 6900.0, 300.0 }, { 3000.0, 7100.0, 300.0 } });
        say (noteAt (r, 0, 0), "arco");
        say (noteAt (r, 0, 2), "pizz");
        say (noteAt (r, 0, 3), "pizz");             // the same again: nothing is sent
        say (noteAt (r, 0, 4), "flute");
        say (noteAt (r, 0, 5), "con sord");
        say (noteAt (r, 0, 6), "flautando");        // not in the list
        const auto all = played (r, withSounds (1, way (PlayPitch::nearestKey)));
        juce::StringArray switches;
        for (const auto& m : all.pass)
        {
            const bool isSwitch = (m.message.isNoteOnOrOff() && m.message.getNoteNumber() < 40) || m.message.isProgramChange() || m.message.isController();
            if (isSwitch) switches.add (inWords ({ m })[0]);
        }
        const juce::StringArray wanted { "90 Maket 1: note on 24 100 ch 1", "95 Maket 1: note off 24 ch 1",
                                         "990 Maket 1: note on 25 64 ch 1", "995 Maket 1: note off 25 ch 1",
                                         "1990 Maket 1: cc 0 0 ch 1", "1990 Maket 1: cc 32 3 ch 1", "1990 Maket 1: program 12 ch 1",
                                         "2490 Maket 1: note on 26 100 ch 1", "2490 Maket 1: cc 20 127 ch 1", "2495 Maket 1: note off 26 ch 1" };
        const bool marked = remarksIn (all.notes) == juce::StringArray { "-", "-", "-", "-", "-", "-", "slot 1: nothing is known as \"flautando\"" };
        // A pass from the middle of the pizzicato stretch: what holds there is sent first, at the pass's start.
        const auto middle = played (r, withSounds (1, way (PlayPitch::nearestKey)), 1400.0, forever).pass;
        const bool holds = middle.size() > 2 && inWords (middle)[0] == "1490 Maket 1: note on 25 64 ch 1" && inWords (middle)[1] == "1495 Maket 1: note off 25 ch 1" && inWords (middle)[2] == "1500 Maket 1: note on 65 90 ch 1";
        // ... and one that begins while a note sounds: at the very start, before that note is struck again.
        const auto inside = played (r, withSounds (1, way (PlayPitch::nearestKey)), 1100.0, forever).pass;
        const bool atStart = inside.size() > 2 && inWords (inside)[0] == "1100 Maket 1: note on 25 64 ch 1" && inWords (inside)[1] == "1100 Maket 1: note off 25 ch 1" && inWords (inside)[2] == "1100 Maket 1: note on 64 90 ch 1";
        // No lead: the keyswitch is pressed and let go at the note's own moment, before the note.
        const auto noLead = played (r, withSounds (1, way (PlayPitch::nearestKey), 0.0)).pass;
        const bool together = inWords (noLead)[0] == "100 Maket 1: note on 24 100 ch 1" && inWords (noLead)[1] == "100 Maket 1: note off 24 ch 1" && inWords (noLead)[2] == "100 Maket 1: note on 60 90 ch 1";
        checkRow (switches == wanted && marked && holds && atStart && together,
                  "What a note's slot 1 says is sent 10 ms before the note (the lead is the instrument's), a keyswitch pressed then and let go half-way. A note without slot 1 sends nothing: the last name lasts. The same name again sends nothing. "
                  "A bank goes before its program change; several commands of one name go together. A name that is not in the list sends nothing and the note carries the reason. "
                  "A pass from the middle first sends what holds at its place. With no lead the keyswitch is pressed and let go at the note's own moment, before the note is struck");
        if (switches != wanted) line ("| (got: " + switches.joinIntoString ("; ") + ") | |");
        if (! (holds && atStart && together)) line ("| (got: " + inWords (middle).joinIntoString ("; ").substring (0, 200) + " / " + inWords (inside).joinIntoString ("; ").substring (0, 200) + " / " + inWords (noLead).joinIntoString ("; ").substring (0, 200) + ") | |");
    }

    // --- On a row of channels, and by MPE ---
    {
        Roll r = oneVoice ({ { 100.0, 6000.0, 300.0 }, { 100.0, 6050.0, 300.0 } });
        say (noteAt (r, 0, 0), "con sord");
        auto fixed = way (PlayPitch::fixedChannels);
        fixed.deviations = { 0.0, 50.0 };
        const auto onRow = played (r, withSounds (3, fixed)).pass;
        juce::StringArray keys;
        for (const auto& m : onRow) if ((m.message.isNoteOn() && m.message.getNoteNumber() == 26) || (m.message.isController() && m.message.getControllerNumber() == 20)) keys.add (inWords ({ m })[0]);
        auto mpe = way (PlayPitch::perDeviation, 48.0);
        mpe.channels = 4;
        mpe.mpe = true;
        const auto byMpe = played (r, withSounds (1, mpe)).pass;
        juce::StringArray first;
        for (const auto& m : byMpe) if ((m.message.isNoteOn() && m.message.getNoteNumber() == 26) || (m.message.isController() && m.message.getControllerNumber() == 20)) first.add (inWords ({ m })[0]);
        // Two voices of one instrument: what one says holds for the other.
        Roll two = oneVoice ({ { 100.0, 6000.0, 300.0 } });
        say (noteAt (two, 0, 0), "pizz");
        maket::Voice second;
        second.name = "violin 2";
        second.engine = "midi";
        second.instrument = "violin";
        two.voices.push_back (second);
        maket::edit::insertChord (two, 1, 600.0, 6400.0, 300.0, 90);
        const auto shared = played (two, withSounds (1, way (PlayPitch::nearestKey)), 500.0, forever).pass;
        const bool across = ! shared.empty() && inWords (shared)[0] == "590 Maket 1: note on 25 64 ch 1";
        checkRow (keys == juce::StringArray { "90 Maket 1: note on 26 100 ch 3", "90 Maket 1: note on 26 100 ch 4", "90 Maket 1: cc 20 127 ch 3", "90 Maket 1: cc 20 127 ch 4" }
                      && first == juce::StringArray { "90 Maket 1: note on 26 100 ch 1", "90 Maket 1: cc 20 127 ch 1" } && across,
                  "Where an instrument has a row of channels, what slot 1 sends goes to every channel of the row (here channels 3 and 4); by the rules of MPE only to the row's first channel, which is there for what concerns all notes. "
                  "The voices of one instrument share what slot 1 said: a name on one voice holds for the notes of another");
        if (keys.size() != 4 || first.size() != 2 || ! across) line ("| (got: " + keys.joinIntoString ("; ") + " / " + first.joinIntoString ("; ") + " / " + inWords (shared).joinIntoString ("; ").substring (0, 200) + ") | |");
    }

    // --- The project keeps the list ---
    {
        const auto folder = work.getChildFile ("Project with slot 1");
        folder.deleteRecursively();
        maket::Project project;
        juce::String id;
        Roll r;
        juce::StringArray remarks;
        bool ok = maket::Project::create (folder, 48000.0, 442.0, project).wasOk()
                  && project.newRoll ("Sounds", { { "violin", "G" }, { "viola", "G" } }, VoiceEngine::midi, id).wasOk() && project.loadRoll (id, r, remarks).wasOk();
        if (ok) { maket::edit::insertChord (r, 0, 0.0, 6000.0, 500.0, 90); maket::edit::insertChord (r, 1, 0.0, 6000.0, 500.0, 90); }
        ok = ok && project.saveRoll (id, r).wasOk() && project.setInstrumentPort ("violin", "Maket 1", 1).wasOk() && project.setInstrumentPort ("viola", "Maket 1", 2).wasOk();
        ok = ok && project.setInstrumentSound ("violin", "arco", "key 24").wasOk() && project.setInstrumentSound ("violin", "pizz", "key 25").wasOk()
                && project.setInstrumentSound ("violin", "Pizz", "key 27").wasOk()               // the same name: its commands change
                && project.setInstrumentSoundLead ("violin", 20.0).wasOk();
        const auto list = ok ? project.midiDestinations().at ("violin").sounds : maket::PlaySounds();
        const bool kept = list.list.size() == 2 && list.list[0].first == "arco" && list.list[1].second == "key 27" && std::abs (list.lead - 20.0) < 1.0e-9;
        const bool refused = project.setInstrumentSound ("violin", "tremolo", "key C0").failed() && project.setInstrumentSound ("violin", "", "key 24").failed()
                             && project.setInstrumentSound ("violin", "key 24", "key 25").failed()       // a name that is itself a command
                             && project.setInstrumentSound ("violin", "nothing here", "").failed() && project.setInstrumentSound ("nobody", "arco", "key 24").failed()
                             && project.setInstrumentSoundLead ("violin", 500.0).failed();
        const bool copied = ok && project.copyInstrumentSounds ("viola", "violin").wasOk() && project.midiDestinations().at ("viola").sounds.list == list.list
                            && std::abs (project.midiDestinations().at ("viola").sounds.lead - 10.0) < 1.0e-9 && project.copyInstrumentSounds ("viola", "viola").failed();
        maket::Project again;
        juce::StringArray said;
        const bool back = ok && maket::Project::open (folder, again, said).wasOk() && again.midiDestinations() == project.midiDestinations() && again.midiDestinations().at ("violin").sounds.list.size() == 2;
        const bool away = ok && project.setInstrumentSound ("violin", "arco", "").wasOk() && project.midiDestinations().at ("violin").sounds.list.size() == 1
                          && project.midiDestinations().at ("viola").sounds.list.size() == 2;
        checkRow (ok && kept && refused && copied && back && away,
                  "The project keeps, per instrument on VSTi/MIDI, the list of names with what each sends, in the order they were added, and how far ahead of the note it goes (10 ms until it is changed). "
                  "A name given again, capitals not counting, gets the new commands. Refused: commands that are not understood, a name that is itself a command, an empty name. "
                  "A list can be taken over from another instrument; after that the two are changed apart. The list is back after the project is opened again; a name can be taken away");
        folder.deleteRecursively();
    }
    line();
}
