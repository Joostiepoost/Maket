// MidiFileTests.cpp — stage 10a: a roll as a MIDI file, and a MIDI file as a roll.
//
// What is checked here is what stands in a file Maket writes (which tracks, channels, ticks, bends and controllers),
// that it is what a play sends, and what Maket makes of a MIDI file it reads. How a sequencer and a notation program
// take such a file is tried by hand: three files are left in Temp/written by Maket for that.

#include "TestReport.h"
#include "../Source/Engine/MidiMapping.h"
#include "../Source/Engine/Playing.h"
#include "../Source/Engine/SurfaceNotes.h"
#include "../Source/Formats/BachRoll.h"
#include "../Source/Formats/MidiFile.h"
#include "../Source/Model/CurveEdit.h"
#include "../Source/Model/Project.h"
#include "../Source/Model/RollEdit.h"
#include "../Source/Model/RollImport.h"
#include "../Source/Model/SlotPlan.h"
#include "../Source/Model/VoiceEdit.h"

#include <cmath>
#include <limits>

using namespace testreport;
using maket::PlayPitch;
using maket::Roll;
using maket::playing::VoiceEngine;
namespace mf = maket::midifile;

namespace
{
    /** A roll with Maket's slot table and voices of these names, on the synth. */
    Roll rollWith (const juce::StringArray& names)
    {
        Roll roll;
        maket::HeaderEntry table;
        table.name = "slotinfo";
        roll.header.push_back (std::move (table));
        roll.slotInfo = maket::slots::Plan().slotInfo();
        for (const auto& name : names)
        {
            maket::Voice voice;
            voice.name = name;
            voice.clef = "G";
            voice.midiChannel = maket::slots::channelOf (VoiceEngine::synth);
            roll.voices.push_back (std::move (voice));
        }
        maket::voices::syncHeader (roll);
        return roll;
    }

    maket::Note& noteAt (Roll& roll, int voice, int chord, int note = 0)
    {
        return roll.voices[(size_t) voice].chords[(size_t) chord].notes[(size_t) note];
    }

    void put (Roll& roll, int voice, double onset, double cents, double duration, int velocity = 90)
    {
        maket::edit::insertChord (roll, voice, onset, cents, duration, velocity);
    }

    /** A straight line in a curve slot of a note, from `from` to `to` of the slot's height (0 to 1). */
    void ramp (Roll& roll, maket::Note& note, int slot, double from, double to)
    {
        const auto frame = maket::curves::frameOf (roll, slot, note.duration);
        const auto y = [&] (double part) { return frame.yLow + part * (frame.yHigh - frame.yLow); };
        maket::curves::setPoints (note, slot, { { frame.fromMs (0.0, note.duration), y (from), 0.0 }, { frame.fromMs (note.duration, note.duration), y (to), 0.0 } });
    }

    void say (maket::Note& note, const juce::String& word)
    {
        auto content = maket::Llll::makeList();
        content.items.push_back (maket::Llll::makeSymbol (word));
        note.slots.push_back ({ 1, content });
    }

    std::vector<VoiceEngine> all (const Roll& roll, VoiceEngine engine)     { return std::vector<VoiceEngine> (roll.voices.size(), engine); }

    /** The file in memory, and read back by JUCE with its ticks. */
    struct InFile
    {
        bool ok = false;
        juce::String error;
        mf::Written facts;
        juce::MemoryBlock bytes;
        juce::MidiFile file;

        const juce::MidiMessageSequence* track (int t) const    { return file.getTrack (t); }
        int tracks() const                                      { return file.getNumTracks(); }
    };

    InFile written (const Roll& roll, const std::vector<VoiceEngine>& engines, const mf::WritePlan& plan)
    {
        InFile result;
        juce::MemoryOutputStream out (result.bytes, false);
        const auto done = mf::write (roll, engines, plan, out, &result.facts);
        out.flush();
        result.error = done.getErrorMessage();
        if (done.failed()) return result;
        juce::MemoryInputStream in (result.bytes, false);
        result.ok = result.file.readFrom (in, true);
        return result;
    }

    /** "tick: what" for every message of a track that is no meta event, sorted (a reader may order one tick its own way). */
    juce::StringArray wordsOf (const juce::MidiMessageSequence* track)
    {
        juce::StringArray words;
        if (track == nullptr) return words;
        for (int i = 0; i < track->getNumEvents(); ++i)
        {
            const auto& m = track->getEventPointer (i)->message;
            if (m.isMetaEvent()) continue;
            words.add (juce::String (juce::roundToInt (m.getTimeStamp())).paddedLeft ('0', 7) + ": " + maket::midi::inWords (m));
        }
        words.sort (false);
        return words;
    }

    juce::String nameOf (const juce::MidiMessageSequence* track)
    {
        if (track != nullptr)
            for (int i = 0; i < track->getNumEvents(); ++i)
                if (track->getEventPointer (i)->message.isTrackNameEvent()) return track->getEventPointer (i)->message.getTextFromTextMetaEvent();
        return {};
    }

    /** The ticks of the note-ons of a track, with key and channel: "1920 k60 c1". */
    juce::StringArray notesOf (const juce::MidiMessageSequence* track)
    {
        juce::StringArray words;
        if (track == nullptr) return words;
        for (int i = 0; i < track->getNumEvents(); ++i)
        {
            const auto& m = track->getEventPointer (i)->message;
            if (m.isNoteOn()) words.add (juce::String (juce::roundToInt (m.getTimeStamp())) + " k" + juce::String (m.getNoteNumber()) + " c" + juce::String (m.getChannel()));
        }
        return words;
    }

    int count (const juce::MidiMessageSequence* track, const std::function<bool (const juce::MidiMessage&)>& which)
    {
        int n = 0;
        if (track != nullptr)
            for (int i = 0; i < track->getNumEvents(); ++i)
                if (which (track->getEventPointer (i)->message)) ++n;
        return n;
    }

    /** What a play of the roll sends to `port`, as the transport makes it, in the same words. */
    juce::StringArray playWords (const Roll& roll, const std::vector<VoiceEngine>& engines, const maket::midi::Destinations& destinations, const juce::String& port, double ticksPerMs)
    {
        maket::NoteBlock whole;
        whole.roll = std::make_shared<Roll> (roll);
        whole.length = 1.0e15;
        whole.engines = engines;
        const auto made = maket::rollOfNoteBlocks ({ whole }, {}, {}, {}, destinations);
        const auto prepared = maket::playing::prepare (made.roll, made.engines);
        const auto notes = maket::midi::notesOf (prepared.midi);
        auto messages = maket::midi::setupOf (prepared.midi);
        const auto pass = maket::midi::messagesForPass (notes, 0.0, std::numeric_limits<double>::max());
        messages.insert (messages.end(), pass.begin(), pass.end());
        juce::StringArray words;
        for (const auto& m : messages)
            if (m.port == port && ! m.isDial())
                words.add (juce::String (juce::roundToInt (std::round (std::max (0.0, m.time) * ticksPerMs))).paddedLeft ('0', 7) + ": " + maket::midi::inWords (m.message));
        words.sort (false);
        return words;
    }

    /** A MIDI file made by hand, as its bytes. */
    juce::MemoryBlock bytesOf (const juce::MidiFile& file, int type = 1)
    {
        juce::MemoryBlock block;
        juce::MemoryOutputStream out (block, false);
        file.writeTo (out, type);
        out.flush();
        return block;
    }

    juce::Result readBytes (const juce::MemoryBlock& bytes, Roll& roll, const mf::ReadOptions& options = {}, mf::ReadFacts* facts = nullptr)
    {
        juce::MemoryInputStream in (bytes, false);
        return mf::read (in, roll, options, facts);
    }

    bool near (double a, double b, double by = 0.3)     { return std::abs (a - b) <= by; }
}

void testMidiFiles (const juce::File& work, const juce::File& temp)
{
    line ("## 51. MIDI files (stage 10a)");
    line();
    line ("A snippet or roll is written as a MIDI file with the messages its instruments send to a port when it plays (Joost, 15 Dec 2026): "
          "a voice on VSTi/MIDI by its instrument's settings; a voice on conTimbre, the synth or a soundfont on a row of four channels with a bend range of two semitones, "
          "or on one channel when none of its notes leaves its key, with its curves as controllers 1 and 11. A MIDI file is read as notes, one voice for every track and channel, "
          "its tempo turned into milliseconds; controllers 1 and 11 become the curves of slots 2 and 3 when asked for, and bends are not turned back into microtones. "
          "The checks read what stands in a file that was written, and what a file gives when it is read. How a sequencer and a notation program take the files is tried by hand.");
    line();
    line ("| Check | Result |");
    line ("|---|---|");

    const double ticksPerMs = 960.0 * 120.0 / 60000.0;     // 1.92

    // --- The plan: which voice goes where ---
    {
        auto roll = rollWith ({ "plain", "quarter", "glide", "also plain", "empty", "mute" });
        put (roll, 0, 0.0, 6000.0, 500.0);
        put (roll, 1, 0.0, 6050.0, 500.0);
        put (roll, 2, 0.0, 6000.0, 500.0);
        noteAt (roll, 2, 0).breakpoints = { { 0.0, 0.0, 0.0, false, 0 }, { 1.0, 300.0, 0.0, false, 0 } };
        put (roll, 3, 0.0, 7200.0, 500.0);
        put (roll, 5, 0.0, 7200.0, 500.0);
        auto engines = all (roll, VoiceEngine::synth);
        engines[0] = VoiceEngine::conTimbre;
        engines[3] = VoiceEngine::soundfont;
        engines[5] = VoiceEngine::silent;
        const auto plan = mf::planFor (roll, engines, {});
        const auto& v = plan.voices;
        checkRow (v.size() == 6 && v[0].written && v[0].numChannels() == 1 && v[0].as.pitch.way == PlayPitch::nearestKey && ! mf::needsBend (roll.voices[0]),
                  "A voice in which no note leaves its key is written on one channel, without any bend");
        checkRow (v[1].written && v[1].numChannels() == 4 && v[1].as.pitch.way == PlayPitch::perDeviation && near (v[1].as.pitch.bendRange, 2.0, 1.0e-9) && v[1].as.pitch.sendBendRange && ! v[1].as.pitch.mpe
                  && mf::needsBend (roll.voices[1]),
                  "A voice with a quarter tone is written on a row of four channels with a bend range of two semitones, the range sent in the file");
        checkRow (v[2].written && v[2].numChannels() == 4 && mf::needsBend (roll.voices[2]), "A voice with a glide gets a row of four channels too");
        checkRow (v[0].firstChannel() == 1 && v[1].firstChannel() == 2 && v[2].firstChannel() == 6 && v[3].firstChannel() == 10,
                  "The rows follow each other and do not overlap: channel 1, channels 2 to 5, 6 to 9, and channel 10, which is a channel like the others (Joost, 18 Dec: no General MIDI anywhere)");
        {
            const auto spared = mf::planFor (roll, engines, {}, true);
            checkRow (spared.voices[3].firstChannel() == 11 && spared.voices[2].firstChannel() == 6,
                      "The plan can still be asked to leave channel 10 free, for a file that goes to a General MIDI player: the fourth voice then stands on channel 11");
        }
        checkRow (! v[4].written && v[4].reason.contains ("no notes") && ! v[5].written && v[5].reason.contains ("silent"),
                  "A voice without notes and a silent voice are not written, and the plan says why");
        checkRow (v[1].inWords() == "channels 2 to 5, a bend for each deviation (range 2)" && v[0].inWords() == "channel 1, every note on its key" && v[4].inWords() == "not written (it has no notes)",
                  "The plan in words, for the export window: \"" + v[1].inWords() + "\", \"" + v[0].inWords() + "\", \"" + v[4].inWords() + "\"");
        checkRow (plan.remarks.isEmpty() && near (plan.tempo, 120.0, 1.0e-9) && plan.ticksPerQuarter == 960, "Tempo 120 and 960 ticks to the quarter note unless said otherwise; nothing to remark");
    }
    {
        // An instrument of the project, and the rule around it.
        auto roll = rollWith ({ "solo", "second", "third" });
        put (roll, 0, 0.0, 6050.0, 500.0);
        put (roll, 1, 0.0, 6050.0, 500.0);
        put (roll, 2, 0.0, 6000.0, 500.0);
        auto engines = all (roll, VoiceEngine::synth);
        engines[0] = VoiceEngine::midi;
        maket::midi::Destinations instruments;
        PlayPitch one;
        one.way = PlayPitch::oneChannel;
        one.bendRange = 12.0;
        instruments["solo"] = maket::midi::Destination ("IAC 1", 3, one);
        const auto plan = mf::planFor (roll, engines, instruments);
        const auto& v = plan.voices;
        checkRow (v[0].ofInstrument && v[0].firstChannel() == 3 && v[0].as.pitch.way == PlayPitch::oneChannel && near (v[0].as.pitch.bendRange, 12.0, 1.0e-9)
                  && v[0].inWords() == "as its instrument does: channel 3, a bend before each note (range 12)",
                  "A voice on VSTi/MIDI is written by its instrument's settings: \"" + v[0].inWords() + "\"");
        checkRow (! v[1].ofInstrument && v[1].firstChannel() == 4 && v[1].numChannels() == 4 && v[2].firstChannel() == 1,
                  "The rows of the other voices keep off the instrument's channel: channels 4 to 7 for the quarter tones, channel 1 for the plain voice");
        engines[1] = VoiceEngine::midi;     // on VSTi/MIDI, but with an instrument the project does not know
        const auto unknown = mf::planFor (roll, engines, instruments);
        checkRow (! unknown.voices[1].ofInstrument && unknown.voices[1].written && unknown.voices[1].numChannels() == 4,
                  "A voice on VSTi/MIDI whose instrument the project does not know is written by the rule of the other voices");
    }
    {
        // More voices with microtones than there are rows.
        auto roll = rollWith ({ "a", "b", "c", "d", "e" });
        for (int v = 0; v < 5; ++v) put (roll, v, 0.0, 6050.0, 500.0);
        const auto plan = mf::planFor (roll, all (roll, VoiceEngine::synth), {});
        bool inside = true;
        for (const auto& way : plan.voices)
            inside = inside && way.written && way.firstChannel() >= 1 && way.firstChannel() + way.numChannels() - 1 <= 16;
        checkRow (inside && plan.voices[0].firstChannel() == 1 && plan.voices[1].firstChannel() == 5 && plan.voices[2].firstChannel() == 9 && plan.voices[3].firstChannel() == 13
                  && plan.voices[4].firstChannel() == 1 && plan.remarks.size() == 1 && plan.remarks[0].contains ("share channels"),
                  "Five voices with microtones: four rows fill the sixteen channels (1 to 4, 5 to 8, 9 to 12, 13 to 16), and the fifth begins again from channel 1, with a remark that voices share channels");
    }

    // --- What stands in the file ---
    {
        auto roll = rollWith ({ "flute", "violin" });
        put (roll, 0, 0.0, 7200.0, 500.0, 80);
        put (roll, 0, 1000.0, 7400.0, 500.0, 100);
        put (roll, 1, 333.0, 6050.0, 250.0, 64);
        put (roll, 1, 1000.0, 6700.0, 2000.0, 70);
        ramp (roll, noteAt (roll, 1, 1), 2, 0.0, 1.0);
        ramp (roll, noteAt (roll, 1, 1), 3, 1.0, 0.5);
        maket::Marker begin, middle;
        begin.position = 0.0;
        begin.names.items.push_back (maket::Llll::makeSymbol ("begin"));
        middle.position = 1500.0;
        middle.names.items.push_back (maket::Llll::makeSymbol ("letter"));
        middle.names.items.push_back (maket::Llll::makeSymbol ("B"));
        roll.markers = { begin, middle };
        const auto engines = all (roll, VoiceEngine::synth);
        auto plan = mf::planFor (roll, engines, {});
        plan.title = "Two voices";
        const auto made = written (roll, engines, plan);
        const auto* first = made.track (0);
        checkRow (made.ok && made.tracks() == 3 && made.file.getTimeFormat() == 960 && made.bytes.getSize() > 14 && ((const char*) made.bytes.getData())[9] == 1
                  && nameOf (first) == "Two voices" && nameOf (made.track (1)) == "flute" && nameOf (made.track (2)) == "violin",
                  "A roll of two voices is a file of three tracks (a MIDI file of type 1, 960 ticks to the quarter note): the first with the name, the tempo and the markers, then a track for each voice, named after it");
        bool tempoOk = false, barOk = false;
        juce::StringArray markers;
        if (first != nullptr)
            for (int i = 0; i < first->getNumEvents(); ++i)
            {
                const auto& m = first->getEventPointer (i)->message;
                if (m.isTempoMetaEvent()) tempoOk = near (m.getTempoSecondsPerQuarterNote(), 0.5, 1.0e-9) && near (m.getTimeStamp(), 0.0, 1.0e-9);
                if (m.isTimeSignatureMetaEvent()) { int n = 0, d = 0; m.getTimeSignatureInfo (n, d); barOk = n == 4 && d == 4; }
                if (m.isTextMetaEvent() && m.getMetaEventType() == 6) markers.add (juce::String (juce::roundToInt (m.getTimeStamp())) + " " + m.getTextFromTextMetaEvent());
            }
        checkRow (tempoOk && barOk, "The first track gives the tempo (120: half a second to the quarter note) and a bar of 4/4, so that a notation program has one");
        checkRow (markers.joinIntoString (", ") == "0 begin, 2880 letter B" && made.facts.markers == 2, "The roll's markers are markers of the file, at their ticks: " + markers.joinIntoString (", "));
        checkRow (notesOf (made.track (1)).joinIntoString (", ") == "0 k72 c1, 1920 k74 c1",
                  "A millisecond is 1.92 ticks at tempo 120: the note at one second lies at tick 1920 (flute, channel 1: " + notesOf (made.track (1)).joinIntoString (", ") + ")");
        int offTick = -1, velocity = 0;
        if (const auto* t = made.track (1))
            for (int i = 0; i < t->getNumEvents(); ++i)
            {
                const auto& m = t->getEventPointer (i)->message;
                if (m.isNoteOn() && m.getNoteNumber() == 74) { velocity = m.getVelocity(); if (auto* off = t->getEventPointer (i)->noteOffObject) offTick = juce::roundToInt (off->message.getTimeStamp()); }
            }
        checkRow (offTick == 2880 && velocity == 100, "Its end lies at tick 2880 (1500 ms), and it keeps its velocity of 100");

        // The violin: a quarter tone on a row of channels, with the bend range set and a bend before the note.
        const auto* violin = made.track (2);
        const int ranges = count (violin, [] (const juce::MidiMessage& m) { return m.isController() && m.getControllerNumber() == 6 && m.getControllerValue() == 2 && m.getTimeStamp() < 0.5; });
        int bendValue = 0, bendChannel = 0, noteChannel = 0, noteKey = 0;
        double bendTick = -1.0, noteTick = -1.0;
        if (violin != nullptr)
            for (int i = 0; i < violin->getNumEvents(); ++i)
            {
                const auto& m = violin->getEventPointer (i)->message;
                if (m.isPitchWheel() && m.getPitchWheelValue() != 8192 && bendTick < 0.0) { bendValue = m.getPitchWheelValue(); bendChannel = m.getChannel(); bendTick = m.getTimeStamp(); }
                if (m.isNoteOn() && noteTick < 0.0) { noteChannel = m.getChannel(); noteKey = m.getNoteNumber(); noteTick = m.getTimeStamp(); }
            }
        const double heard = 100.0 * noteKey + (bendValue - 8192) * 200.0 / 8192.0;
        checkRow (ranges == 4, "The violin's track begins by setting the bend range of its four channels (2 to 5) to two semitones");
        checkRow (near (heard, 6050.0, 0.05) && bendChannel == noteChannel && noteChannel >= 2 && noteChannel <= 5 && bendTick <= noteTick && juce::roundToInt (noteTick) == 639,
                  "Its quarter tone (6050 cents at 333 ms) is a key with a bend on the same channel, not later than the note: key " + juce::String (noteKey) + ", bend " + juce::String (bendValue - 8192)
                  + " of 8192, channel " + juce::String (noteChannel) + ", tick " + juce::String (juce::roundToInt (noteTick)));
        const int levels = count (violin, [] (const juce::MidiMessage& m) { return m.isController() && m.getControllerNumber() == 1; });
        const int colours = count (violin, [] (const juce::MidiMessage& m) { return m.isController() && m.getControllerNumber() == 11; });
        int firstLevel = -1, lastLevel = -1, lastColour = -1;
        if (violin != nullptr)
            for (int i = 0; i < violin->getNumEvents(); ++i)
            {
                const auto& m = violin->getEventPointer (i)->message;
                if (m.isController() && m.getControllerNumber() == 1) { if (firstLevel < 0) firstLevel = m.getControllerValue(); lastLevel = m.getControllerValue(); }
                if (m.isController() && m.getControllerNumber() == 11) lastColour = m.getControllerValue();
            }
        checkRow (levels > 20 && colours > 20 && firstLevel == 0 && lastLevel == 127 && near (lastColour, 64.0, 1.0),
                  "The curve of slot 2 is written as controller 1 (from 0 to 127, " + juce::String (levels) + " values) and that of slot 3 as controller 11 (down to " + juce::String (lastColour) + ")");
        checkRow (made.facts.tracks == 2 && made.facts.notes == 4 && near (made.facts.lengthMs, 3000.0, 1.0) && made.facts.summary().startsWith ("2 tracks, 4 notes, 3.0 s, 2 markers."),
                  "What the bar tells after writing: \"" + made.facts.summary() + "\"");

        // Another tempo, and no markers.
        plan.tempo = 60.0;
        plan.markers = false;
        const auto slow = written (roll, engines, plan);
        const int noMarkers = count (slow.track (0), [] (const juce::MidiMessage& m) { return m.isTextMetaEvent() && m.getMetaEventType() == 6; });
        checkRow (slow.ok && notesOf (slow.track (1)).joinIntoString (", ") == "0 k72 c1, 960 k74 c1" && noMarkers == 0,
                  "At tempo 60 the note at one second lies at tick 960; the markers can be left out");
        {
            // A tempo that is no whole number of microseconds: the file read by its own tempo gives the roll's times.
            plan.tempo = 90.0;
            const auto odd = written (roll, engines, plan);
            Roll back;
            mf::ReadOptions perTrack;
            perTrack.voicePerTrack = true;
            const bool ok = odd.ok && readBytes (odd.bytes, back, perTrack).wasOk() && back.voices.size() == 2 && back.voices[1].chords.size() == 2;
            checkRow (ok && near (back.voices[0].chords[1].onset, 1000.0, 0.4) && near (back.voices[1].chords[1].onset + back.voices[1].chords[1].notes[0].duration, 3000.0, 0.4),
                      "At tempo 90 (666667 microseconds to the quarter note in the file) the notes come back at their milliseconds to a tick: the ticks are counted by the tempo as the file keeps it");
        }
        plan.tempo = 5.0;
        juce::MemoryOutputStream nowhere;
        checkRow (mf::write (roll, engines, plan, nowhere).failed(), "A tempo below 10 is refused with a sentence");
    }

    // --- The same messages as a play ---
    {
        auto roll = rollWith ({ "solo", "row" });
        put (roll, 0, 0.0, 6050.0, 400.0);
        put (roll, 0, 500.0, 6233.0, 400.0);
        put (roll, 0, 1000.0, 6000.0, 800.0);
        noteAt (roll, 0, 2).breakpoints = { { 0.0, 0.0, 0.0, false, 0 }, { 1.0, 150.0, 0.0, false, 0 } };
        say (noteAt (roll, 0, 1), "pizz");
        ramp (roll, noteAt (roll, 0, 0), 2, 0.2, 0.9);
        put (roll, 1, 0.0, 7225.0, 600.0);
        put (roll, 1, 300.0, 7250.0, 600.0);
        put (roll, 1, 600.0, 7275.0, 600.0);
        const auto engines = all (roll, VoiceEngine::midi);
        maket::midi::Destinations instruments;
        PlayPitch one;
        one.way = PlayPitch::oneChannel;
        one.bendRange = 12.0;
        one.sendBendRange = true;
        instruments["solo"] = maket::midi::Destination ("port A", 5, one);
        instruments["solo"].sounds.list = { { "pizz", "program 46" }, { "arco", "program 41" } };
        PlayPitch fixed;
        fixed.way = PlayPitch::fixedChannels;
        fixed.deviations = { 0.0, 25.0, 50.0, 75.0 };
        instruments["row"] = maket::midi::Destination ("port B", 9, fixed);
        const auto plan = mf::planFor (roll, engines, instruments);
        const auto made = written (roll, engines, plan);
        const auto fileSolo = wordsOf (made.track (1)), fileRow = wordsOf (made.track (2));
        const auto playSolo = playWords (roll, engines, instruments, "port A", ticksPerMs), playRow = playWords (roll, engines, instruments, "port B", ticksPerMs);
        checkRow (made.ok && fileSolo.size() > 20 && fileSolo == playSolo,
                  "An instrument on one channel with a bend before each note, a glide, a name in slot 1 and a curve: its track holds the very messages a play sends to its port, at their ticks ("
                  + juce::String (fileSolo.size()) + " messages)");
        checkRow (fileRow.size() >= 6 && fileRow == playRow && notesOf (made.track (2)).joinIntoString (", ") == "0 k72 c10, 576 k72 c11, 1152 k72 c12",
                  "An instrument on a row of fixed channels (0 25 50 75 cents from channel 9): the same as a play, the three notes on channels 10, 11 and 12 (" + notesOf (made.track (2)).joinIntoString (", ") + ")");
        checkRow (count (made.track (1), [] (const juce::MidiMessage& m) { return m.isProgramChange() && m.getChannel() == 5; }) == 1,
                  "What slot 1 sends is in the file: the name \"pizz\" as its program change on channel 5");
        {
            // A name that sends a key: the key is in the file, and is not counted as a note of the roll.
            auto keyed = instruments;
            keyed["solo"].sounds.list = { { "pizz", "key 24" } };
            const auto withKey = written (roll, engines, mf::planFor (roll, engines, keyed));
            const int ons = count (withKey.track (1), [] (const juce::MidiMessage& m) { return m.isNoteOn(); });
            checkRow (withKey.ok && ons == 4 && withKey.facts.notes == 6 && count (withKey.track (1), [] (const juce::MidiMessage& m) { return m.isNoteOn() && m.getNoteNumber() == 24; }) == 1,
                      "A name that sends a key (a key switch): the key is in the track, and the count of notes the bar tells is the roll's (6 notes, though the file has 7 note-ons)");
        }
        {
            // A name that is in no list: told for the voice with an instrument's list, not for a voice of another engine.
            auto named = rollWith ({ "solo", "synth voice" });
            put (named, 0, 0.0, 6000.0, 400.0);
            put (named, 1, 0.0, 6000.0, 400.0);
            say (noteAt (named, 0, 0), "flautando");
            say (noteAt (named, 1, 0), "bell");
            std::vector<VoiceEngine> mixed { VoiceEngine::midi, VoiceEngine::synth };
            const auto told = written (named, mixed, mf::planFor (named, mixed, instruments));
            checkRow (told.ok && told.facts.namesUnknown == 1 && told.facts.notesWithRemark == 0 && told.facts.summary().contains ("not in the instrument's list"),
                      "A name in slot 1 that its instrument's list does not have is told after writing; the sound's name of a voice on the synth is no part of a MIDI file and is not counted");
        }

        // A curve that goes to a dial of a plugin has no place in a MIDI file.
        maket::PlayRoute dial;
        dial.slot = 2;
        dial.kind = maket::PlayRoute::dial;
        dial.dialId = "cutoff";
        dial.dialName = "Cutoff";
        dial.to = 100.0;
        instruments["solo"].routes = { dial };
        const auto withDial = written (roll, engines, mf::planFor (roll, engines, instruments));
        checkRow (withDial.ok && withDial.facts.dialsLeftOut == 1 && count (withDial.track (1), [] (const juce::MidiMessage& m) { return m.isController() && m.getControllerNumber() == 1; }) == 0
                  && withDial.facts.summary().contains ("dial of a plugin"),
                  "A curve that goes to a dial of a plugin is left out, counted and told: \"" + withDial.facts.summary().fromFirstOccurrenceOf (". ", false, false) + "\"");
    }

    // --- What plays, or everything ---
    {
        auto roll = rollWith ({ "one", "two", "three" });
        put (roll, 0, 0.0, 6000.0, 500.0);
        put (roll, 0, 500.0, 6200.0, 500.0);
        put (roll, 1, 0.0, 6400.0, 500.0);
        put (roll, 2, 0.0, 6700.0, 500.0);
        roll.voices[1].flags |= maket::flagMuted;
        noteAt (roll, 0, 1).flags |= maket::flagMuted;
        const auto engines = all (roll, VoiceEngine::synth);
        auto plan = mf::planFor (roll, engines, {});
        const auto playing = written (roll, engines, plan);
        checkRow (playing.ok && playing.facts.tracks == 2 && playing.facts.notes == 2 && nameOf (playing.track (2)) == "three",
                  "\"What plays\": a muted voice has no track and a muted note is not in the file (2 tracks, 2 notes)");
        plan.whatPlays = false;
        const auto everything = written (roll, engines, plan);
        checkRow (everything.ok && everything.facts.tracks == 3 && everything.facts.notes == 4, "\"Everything\": the muted voice and the muted note are written too (3 tracks, 4 notes)");
        plan.whatPlays = true;
        roll.voices[2].flags |= maket::flagSolo;
        const auto solo = written (roll, engines, plan);
        checkRow (solo.ok && solo.facts.tracks == 1 && nameOf (solo.track (1)) == "three", "With a solo voice only that voice is written when \"what plays\" is chosen");

        // Nothing to write: a sentence, and a file that was there stays as it was.
        for (auto& voice : roll.voices) voice.flags = maket::flagMuted;
        const auto target = work.getChildFile ("MIDI files").getChildFile ("kept.mid");
        target.getParentDirectory().createDirectory();
        target.replaceWithText ("as it was");
        const auto refused = mf::writeFile (roll, engines, plan, target);
        checkRow (refused.failed() && refused.getErrorMessage().contains ("Nothing would be in the file") && target.loadFileAsString() == "as it was",
                  "When no note would be in the file it is refused with a sentence (\"" + refused.getErrorMessage().upToFirstOccurrenceOf (":", false, false) + "…\"), and a file of that name stays as it was");
    }

    // --- There and back ---
    {
        auto roll = rollWith ({ "upper", "lower" });
        put (roll, 0, 0.0, 7200.0, 480.0, 80);
        put (roll, 0, 500.0, 7650.0, 250.0, 100);
        maket::edit::insertChord (roll, 0, 1000.0, 6000.0, 1000.0, 60);
        {
            maket::Note second;
            second.cents = 6400.0;
            second.duration = 1000.0;
            second.velocity = 61;
            roll.voices[0].chords[2].notes.push_back (second);
        }
        put (roll, 1, 125.0, 4800.0, 875.0, 90);
        put (roll, 1, 2000.0, 4300.0, 333.0, 127);
        maket::Marker here;
        here.position = 1000.0;
        here.names.items.push_back (maket::Llll::makeSymbol ("here"));
        roll.markers = { here };
        const auto engines = all (roll, VoiceEngine::synth);
        const auto plan = mf::planFor (roll, engines, {});
        const auto file = work.getChildFile ("MIDI files").getChildFile ("there and back.mid");
        mf::Written facts;
        const bool wrote = mf::writeFile (roll, engines, plan, file, &facts).wasOk();
        Roll back, split;
        juce::StringArray remarks, splitRemarks;
        mf::ReadFacts read;
        mf::ReadOptions perTrack;
        perTrack.voicePerTrack = true;
        const bool readOk = wrote && mf::readFile (file, back, remarks, perTrack, &read).wasOk();
        const bool splitOk = wrote && mf::readFile (file, split, splitRemarks).wasOk();
        bool same = readOk && back.voices.size() == 2 && back.voices[0].name == "upper" && back.voices[1].name == "lower" && back.voices[0].chords.size() == 3 && back.voices[1].chords.size() == 2
                    && back.voices[0].chords[2].notes.size() == 2;
        if (same)
            for (size_t v = 0; v < 2; ++v)
                for (size_t c = 0; c < roll.voices[v].chords.size(); ++c)
                    for (size_t n = 0; n < roll.voices[v].chords[c].notes.size(); ++n)
                    {
                        const auto& was = roll.voices[v].chords[c].notes[n];
                        const auto& is = back.voices[v].chords[c].notes[n];
                        const bool micro = std::abs (was.cents - 100.0 * std::round (was.cents / 100.0)) > 1.0;
                        same = same && near (back.voices[v].chords[c].onset, roll.voices[v].chords[c].onset) && near (is.duration, was.duration, 0.6) && is.velocity == was.velocity
                               && (micro ? (near (is.cents, 7600.0, 1.0e-6) || near (is.cents, 7700.0, 1.0e-6)) : near (is.cents, was.cents, 1.0e-6));
                    }
        checkRow (same, "A roll written and read again, each track as one voice: the same voices by name, the same onsets and lengths to a tick (a quarter of a millisecond), keys, velocities and the chord of two notes");
        checkRow (splitOk && split.voices.size() == 3 && split.voices[0].name.startsWith ("upper ch ") && split.voices[1].name.startsWith ("upper ch ") && split.voices[2].name == "lower" && split.numNotes() == 6,
                  "Read the plain way, a voice for each track and channel, the voice with a quarter tone comes back as two voices (\"" + (splitOk ? split.voices[0].name + "\", \"" + split.voices[1].name : juce::String())
                  + "\"): its notes lay on two channels of its row");
        checkRow (readOk && read.bends > 0 && remarks.size() == 1 && remarks[0].contains ("not turned into microtones") && remarks[0].startsWith ("there and back: "),
                  "Its quarter tone comes back on a key, and the bends are counted and told: \"" + remarks.joinIntoString (" ") + "\"");
        checkRow (readOk && back.markers.size() == 1 && near (back.markers[0].position, 1000.0) && back.markers[0].nameAsText() == "here" && read.markers == 1 && read.voices == 2 && read.notes == 6,
                  "The marker comes back at its time with its name");
        Roll again;
        juce::StringArray said;
        const auto asText = work.getChildFile ("MIDI files").getChildFile ("there and back.txt");
        checkRow (readOk && maket::writeBachRollFile (asText, back).wasOk() && maket::readBachRollFile (asText, again, said).wasOk() && again.numNotes() == 6 && ! back.slotInfo.empty()
                  && again.voices.size() == 2,
                  "The roll made of a MIDI file has Maket's slot table and is written and read as a bach.roll text like any other");
    }

    // --- Reading files made elsewhere ---
    {
        // Tempo changes: 480 ticks to the quarter; 120 for two quarters, then 60.
        juce::MidiFile file;
        file.setTicksPerQuarterNote (480);
        juce::MidiMessageSequence conductor, part;
        conductor.addEvent (juce::MidiMessage::tempoMetaEvent (500000), 0.0);
        conductor.addEvent (juce::MidiMessage::tempoMetaEvent (1000000), 960.0);
        conductor.addEvent (juce::MidiMessage::textMetaEvent (7, "cue"), 1440.0);
        conductor.addEvent (juce::MidiMessage::textMetaEvent (6, "start"), 0.0);
        part.addEvent (juce::MidiMessage::textMetaEvent (3, "Piano"), 0.0);
        part.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 80), 0.0);
        part.addEvent (juce::MidiMessage::noteOff (1, 60), 480.0);
        part.addEvent (juce::MidiMessage::noteOn (1, 64, (juce::uint8) 70), 960.0);
        part.addEvent (juce::MidiMessage::noteOn (1, 67, (juce::uint8) 71), 960.0);
        part.addEvent (juce::MidiMessage::noteOff (1, 64), 1440.0);
        part.addEvent (juce::MidiMessage::noteOff (1, 67), 1920.0);
        part.addEvent (juce::MidiMessage::noteOn (2, 36, (juce::uint8) 100), 1440.0);
        part.addEvent (juce::MidiMessage::noteOff (2, 36), 1920.0);
        part.addEvent (juce::MidiMessage::noteOn (1, 72, (juce::uint8) 50), 1920.0);       // no end
        part.updateMatchedPairs();
        file.addTrack (conductor);
        file.addTrack (part);
        Roll roll;
        mf::ReadFacts facts;
        const bool ok = readBytes (bytesOf (file), roll, {}, &facts).wasOk();
        checkRow (ok && roll.voices.size() == 2 && roll.voices[0].name == "Piano ch 1" && roll.voices[1].name == "Piano ch 2" && facts.tracks == 2 && facts.voices == 2,
                  "A track with notes on two channels becomes two voices, named after the track and the channel (\"Piano ch 1\", \"Piano ch 2\")");
        const bool times = ok && roll.voices[0].chords.size() == 3 && near (roll.voices[0].chords[0].onset, 0.0, 1.0e-6) && near (roll.voices[0].chords[0].notes[0].duration, 500.0, 1.0e-6)
                           && near (roll.voices[0].chords[1].onset, 1000.0, 1.0e-6) && near (roll.voices[0].chords[1].notes[0].duration, 1000.0, 1.0e-6)
                           && near (roll.voices[1].chords[0].onset, 2000.0, 1.0e-6) && near (roll.voices[1].chords[0].notes[0].duration, 1000.0, 1.0e-6);
        checkRow (times, "The file's tempo is turned into milliseconds, a change of tempo too: at 120 two quarters last a second, and after the change to 60 a quarter note lasts a second");
        checkRow (ok && roll.voices[0].chords[1].notes.size() == 2 && near (roll.voices[0].chords[1].notes[0].cents, 6400.0, 1.0e-6) && near (roll.voices[0].chords[1].notes[1].cents, 6700.0, 1.0e-6)
                  && roll.voices[0].chords[1].notes[0].velocity == 70 && near (roll.voices[0].chords[1].notes[1].duration, 2000.0, 1.0e-6),
                  "Notes that begin together are one chord, each with its own length and velocity, the lowest first");
        checkRow (ok && facts.notesWithoutEnd == 1 && near (roll.voices[0].chords[2].notes[0].duration, 500.0, 1.0e-6) && facts.remark (false).contains ("no end in the file"),
                  "A note without an end gets half a second, and it is told");
        checkRow (ok && roll.markers.size() == 2 && roll.markers[0].nameAsText() == "start" && roll.markers[1].nameAsText() == "cue" && near (roll.markers[1].position, 2000.0, 1.0e-6),
                  "Markers and cue points of the file are markers of the roll, in the order of time");
        checkRow (ok && roll.voices[1].clef == "F" && roll.voices[0].clef == "G", "Each voice gets the clef that fits its notes (the low one a bass clef)");

        // The same as a file of type 0, and two tracks of the same name.
        juce::MidiFile single;
        single.setTicksPerQuarterNote (480);
        juce::MidiMessageSequence everything = part;
        everything.addEvent (juce::MidiMessage::tempoMetaEvent (500000), 0.0);
        single.addTrack (everything);
        Roll flat;
        checkRow (readBytes (bytesOf (single, 0), flat).wasOk() && flat.voices.size() == 2 && flat.numNotes() == 5, "A MIDI file of type 0 (all in one track) is read the same way: a voice for each channel");
        juce::MidiFile twins;
        twins.setTicksPerQuarterNote (480);
        juce::MidiMessageSequence a, nameless;
        a.addEvent (juce::MidiMessage::textMetaEvent (3, "Violin"), 0.0);
        a.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 80), 0.0);
        a.addEvent (juce::MidiMessage::noteOff (1, 60), 480.0);
        a.updateMatchedPairs();
        nameless.addEvent (juce::MidiMessage::noteOn (1, 62, (juce::uint8) 80), 0.0);
        nameless.addEvent (juce::MidiMessage::noteOff (1, 62), 480.0);
        nameless.updateMatchedPairs();
        twins.addTrack (a);
        twins.addTrack (a);
        twins.addTrack (nameless);
        Roll three;
        checkRow (readBytes (bytesOf (twins), three).wasOk() && three.voices.size() == 3 && three.voices[0].name == "Violin" && three.voices[1].name == "Violin (2)" && three.voices[2].name == "track 3",
                  "Two tracks of the same name become \"Violin\" and \"Violin (2)\"; a track without a name is \"track 3\"");
        checkRow (ok && near (roll.voices[0].chords[0].notes[0].duration, 500.0, 1.0e-6) && three.voices[0].chords[0].notes[0].duration > 499.0,
                  "A file without a tempo is read at 120, as the MIDI file standard says");

        // Not a MIDI file, and one without notes.
        Roll none;
        juce::MemoryBlock rubbish ("this is not a MIDI file", 23);
        const auto bad = readBytes (rubbish, none);
        juce::MidiFile silent;
        silent.setTicksPerQuarterNote (480);
        silent.addTrack (conductor);
        const auto empty = readBytes (bytesOf (silent), none);
        checkRow (bad.failed() && bad.getErrorMessage().contains ("not a MIDI file") && empty.failed() && empty.getErrorMessage().contains ("no notes") && none.voices.empty(),
                  "A file that is no MIDI file, and one without notes, are refused with a sentence: \"" + bad.getErrorMessage() + "\", \"" + empty.getErrorMessage() + "\"");
    }

    // --- Controllers 1 and 11 as curves ---
    {
        juce::MidiFile file;
        file.setTicksPerQuarterNote (480);
        juce::MidiMessageSequence part;
        part.addEvent (juce::MidiMessage::textMetaEvent (3, "Line"), 0.0);
        part.addEvent (juce::MidiMessage::controllerEvent (1, 11, 64), 0.0);
        // First note (0 to 1000 ms): controller 1 climbs in a straight line from 0 to 127, a value every 10 ms.
        for (int i = 0; i <= 100; ++i)
            part.addEvent (juce::MidiMessage::controllerEvent (1, 1, juce::roundToInt (127.0 * i / 100.0)), std::round (i * 9.6));
        part.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 80), 0.0);
        part.addEvent (juce::MidiMessage::noteOff (1, 60), 960.0);
        // Second note (1500 to 2500 ms): nothing new is said: the controllers stay where they were.
        part.addEvent (juce::MidiMessage::noteOn (1, 62, (juce::uint8) 80), 1440.0);
        part.addEvent (juce::MidiMessage::noteOff (1, 62), 2400.0);
        // A note on another channel, which has no controller at all.
        part.addEvent (juce::MidiMessage::noteOn (2, 48, (juce::uint8) 80), 0.0);
        part.addEvent (juce::MidiMessage::noteOff (2, 48), 960.0);
        part.updateMatchedPairs();
        file.addTrack (part);
        const auto bytes = bytesOf (file);

        Roll plain;
        mf::ReadFacts plainFacts;
        const bool plainOk = readBytes (bytes, plain, {}, &plainFacts).wasOk();
        checkRow (plainOk && maket::curves::pointsOf (plain.voices[0].chords[0].notes[0], 2).empty() && plainFacts.controllerValues == 102 && plainFacts.curves == 0
                  && plainFacts.remark (false).contains ("left out"),
                  "Unless asked for, controllers 1 and 11 are left out, and it is told that the import window has a tick for them");

        mf::ReadOptions options;
        options.curves = true;
        Roll roll;
        mf::ReadFacts facts;
        const bool ok = readBytes (bytes, roll, options, &facts).wasOk();
        const auto& first = roll.voices[0].chords[0].notes[0];
        const auto level = ok ? maket::curves::pointsOf (first, 2) : std::vector<maket::curves::Point>();
        const auto frame2 = maket::curves::frameOf (roll, 2, first.duration);
        const auto part2 = [&] (const std::vector<maket::curves::Point>& points, double atMs, const maket::Note& note)
        {
            const auto frame = maket::curves::frameOf (roll, 2, note.duration);
            return (maket::curves::valueAt (points, frame.fromMs (atMs, note.duration)) - frame.yLow) / (frame.yHigh - frame.yLow);
        };
        checkRow (ok && frame2.isCurve && level.size() >= 2 && level.size() <= 6 && near (part2 (level, 0.0, first), 0.0, 0.01) && near (part2 (level, 500.0, first), 0.5, 0.01) && near (part2 (level, 990.0, first), 0.99, 0.02),
                  "With the tick, controller 1 under a note is the curve of its slot 2: 101 values on a straight line become a curve of " + juce::String ((int) level.size()) + " points that climbs from the bottom to the top");
        const auto colour = ok ? maket::curves::pointsOf (first, 3) : std::vector<maket::curves::Point>();
        const auto frame3 = maket::curves::frameOf (roll, 3, first.duration);
        const bool flat = colour.size() == 2 && near ((colour[0].y - frame3.yLow) / (frame3.yHigh - frame3.yLow), 64.0 / 127.0, 0.005) && near (colour[0].y, colour[1].y, 1.0e-9);
        checkRow (ok && flat, "Controller 11, set once before the note, is a flat curve in slot 3 at that height (64 of 127)");
        const auto& second = roll.voices[0].chords[1].notes[0];
        const auto held = ok ? maket::curves::pointsOf (second, 2) : std::vector<maket::curves::Point>();
        checkRow (ok && held.size() == 2 && near (part2 (held, 0.0, second), 1.0, 0.005) && near (part2 (held, 900.0, second), 1.0, 0.005),
                  "A later note under which nothing new is said gets the value that still holds (controller 1 stayed at the top)");
        checkRow (ok && roll.voices.size() == 2 && maket::curves::pointsOf (roll.voices[1].chords[0].notes[0], 2).empty() && facts.curves == 4 && facts.remark (true).contains ("4 curves"),
                  "A channel without controllers gets no curves; the bar tells how many were made: \"" + facts.remark (true) + "\"");
    }

    // --- A track as one voice, its channels as cents ---
    {
        juce::MidiFile file;
        file.setTicksPerQuarterNote (480);
        juce::MidiMessageSequence part;
        part.addEvent (juce::MidiMessage::textMetaEvent (3, "Quarter tones"), 0.0);
        part.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 80), 0.0);
        part.addEvent (juce::MidiMessage::noteOff (1, 60), 480.0);
        part.addEvent (juce::MidiMessage::noteOn (3, 60, (juce::uint8) 80), 480.0);
        part.addEvent (juce::MidiMessage::noteOff (3, 60), 960.0);
        part.addEvent (juce::MidiMessage::noteOn (2, 61, (juce::uint8) 80), 960.0);
        part.addEvent (juce::MidiMessage::noteOff (2, 61), 1440.0);
        part.addEvent (juce::MidiMessage::noteOn (4, 61, (juce::uint8) 80), 960.0);
        part.addEvent (juce::MidiMessage::noteOff (4, 61), 1440.0);
        part.updateMatchedPairs();
        file.addTrack (part);
        const auto bytes = bytesOf (file);
        mf::ReadOptions options;
        options.voicePerTrack = true;
        Roll together;
        const bool one = readBytes (bytes, together, options).wasOk();
        checkRow (one && together.voices.size() == 1 && together.voices[0].name == "Quarter tones" && together.voices[0].chords.size() == 3 && together.voices[0].chords[2].notes.size() == 2
                  && near (together.voices[0].chords[1].notes[0].cents, 6000.0, 1.0e-6),
                  "Asked to read a track as one voice, the notes of its four channels are one voice, on their keys");
        options.channelCents = maket::midi::deviationsFromText ("0 25 50 75");
        Roll exact;
        const bool cents = readBytes (bytes, exact, options).wasOk();
        checkRow (cents && exact.voices.size() == 1 && near (exact.voices[0].chords[0].notes[0].cents, 6000.0, 1.0e-6) && near (exact.voices[0].chords[1].notes[0].cents, 6050.0, 1.0e-6)
                  && near (exact.voices[0].chords[2].notes[0].cents, 6125.0, 1.0e-6) && near (exact.voices[0].chords[2].notes[1].cents, 6175.0, 1.0e-6),
                  "With \"0 25 50 75\" for the cents of the channels, a note on channel 3 stands a quarter tone above its key: 6000, 6050, and the chord 6125 and 6175 cents");
        {
            juce::MidiFile higher;
            higher.setTicksPerQuarterNote (480);
            juce::MidiMessageSequence row;
            row.addEvent (juce::MidiMessage::noteOn (6, 60, (juce::uint8) 80), 0.0);
            row.addEvent (juce::MidiMessage::noteOff (6, 60), 480.0);
            row.addEvent (juce::MidiMessage::noteOn (8, 60, (juce::uint8) 80), 480.0);
            row.addEvent (juce::MidiMessage::noteOff (8, 60), 960.0);
            row.updateMatchedPairs();
            higher.addTrack (row);
            Roll second;
            checkRow (readBytes (bytesOf (higher), second, options).wasOk() && near (second.voices[0].chords[0].notes[0].cents, 6025.0, 1.0e-6) && near (second.voices[0].chords[1].notes[0].cents, 6075.0, 1.0e-6),
                      "The list begins again after its end: channels 5 to 8 are a row like 1 to 4 (a note on channel 6 is 25 cents up, one on channel 8 is 75)");
        }

        // There and back with an instrument on fixed channels: the exact pitches return.
        auto roll = rollWith ({ "row" });
        put (roll, 0, 0.0, 7225.0, 400.0);
        put (roll, 0, 500.0, 7150.0, 400.0);
        put (roll, 0, 1000.0, 6975.0, 400.0);
        const auto engines = all (roll, VoiceEngine::midi);
        maket::midi::Destinations instruments;
        PlayPitch fixed;
        fixed.way = PlayPitch::fixedChannels;
        fixed.deviations = { 0.0, 25.0, 50.0, 75.0 };
        instruments["row"] = maket::midi::Destination ("port", 1, fixed);
        const auto made = written (roll, engines, mf::planFor (roll, engines, instruments));
        Roll back;
        const bool returned = made.ok && readBytes (made.bytes, back, options).wasOk() && back.voices.size() == 1 && back.voices[0].chords.size() == 3;
        checkRow (returned && near (back.voices[0].chords[0].notes[0].cents, 7225.0, 1.0e-6) && near (back.voices[0].chords[1].notes[0].cents, 7150.0, 1.0e-6)
                  && near (back.voices[0].chords[2].notes[0].cents, 6975.0, 1.0e-6),
                  "A voice written by an instrument on fixed channels (0 25 50 75) and read this way comes back with its eighth tones: 7225, 7150 and 6975 cents");
    }

    // --- Which file is which, and a project ---
    {
        const auto folder = work.getChildFile ("MIDI files");
        folder.createDirectory();
        auto roll = rollWith ({ "voice" });
        put (roll, 0, 0.0, 6000.0, 1000.0);
        put (roll, 0, 1000.0, 6200.0, 1000.0);
        ramp (roll, noteAt (roll, 0, 0), 2, 0.0, 1.0);
        const auto engines = all (roll, VoiceEngine::synth);
        const auto midiFile = folder.getChildFile ("for a project.mid");
        const auto oddName = folder.getChildFile ("a midi file without its ending");
        const auto textFile = folder.getChildFile ("a roll.txt");
        const bool wrote = mf::writeFile (roll, engines, mf::planFor (roll, engines, {}), midiFile).wasOk() && midiFile.copyFileTo (oddName)
                           && maket::writeBachRollFile (textFile, roll).wasOk();
        checkRow (wrote && mf::looksLikeMidiFile (midiFile) && mf::looksLikeMidiFile (oddName) && ! mf::looksLikeMidiFile (textFile) && mf::looksLikeMidiFile (folder.getChildFile ("not there.midi"))
                  && mf::pattern() == "*.mid;*.midi;*.smf",
                  "A MIDI file is known by its ending (.mid, .midi, .smf) or, without one, by how it begins; a bach.roll text is not taken for one");
        Roll fromMidi, fromText;
        juce::StringArray remarks;
        checkRow (wrote && maket::readRollFile (midiFile, fromMidi, remarks).wasOk() && fromMidi.numNotes() == 2 && maket::readRollFile (oddName, fromMidi, remarks).wasOk()
                  && maket::readRollFile (textFile, fromText, remarks).wasOk() && fromText.numNotes() == 2 && ! maket::curves::pointsOf (fromText.voices[0].chords[0].notes[0], 2).empty(),
                  "One reader takes both kinds of file: the MIDI file and the bach.roll text each give their two notes");

        // The choices of an import are kept with the snippet.
        maket::transfer::ImportPlan choices;
        choices.midiCurves = true;
        choices.midiPerTrack = true;
        choices.midiCents = "0 50";
        maket::transfer::ImportPlan kept;
        kept.fromVar (choices.toVar());
        maket::transfer::ImportPlan nothing, keptNothing;
        keptNothing.fromVar (nothing.toVar());
        const auto options = mf::optionsOf (&kept, nullptr);
        checkRow (kept.midiCurves && kept.midiPerTrack && kept.midiCents == "0 50" && ! keptNothing.midiCurves && ! keptNothing.midiPerTrack && keptNothing.midiCents.isEmpty()
                  && options.curves && options.voicePerTrack && options.channelCents.size() == 2 && near (options.channelCents[1], 50.0, 1.0e-9) && ! mf::optionsOf (nullptr, nullptr).curves,
                  "The three choices for MIDI files (curves, a track as one voice, the cents of the channels) are kept with the choices of an import and read again");

        const auto projectFolder = work.getChildFile ("Project with MIDI files");
        projectFolder.deleteRecursively();
        maket::Project project;
        juce::String plainId, curvesId;
        maket::transfer::ImportPlan withCurves;
        withCurves.midiCurves = true;
        Roll plain, curved;
        const bool imported = wrote && maket::Project::create (projectFolder, 48000.0, 442.0, project).wasOk()
                              && project.importRoll (midiFile, plainId, remarks).wasOk() && project.importRoll (midiFile, curvesId, remarks, &withCurves).wasOk()
                              && project.loadRoll (plainId, plain, remarks).wasOk() && project.loadRoll (curvesId, curved, remarks).wasOk();
        checkRow (imported && project.find (plainId) != nullptr && project.find (plainId)->notes == 2 && plain.voices.size() == 1 && plain.voices[0].name == "voice"
                  && maket::curves::pointsOf (plain.voices[0].chords[0].notes[0], 2).empty(),
                  "A MIDI file is imported into a project as a snippet like a bach.roll text: two notes, the voice named after its track, no curves unless asked for");
        checkRow (imported && maket::curves::pointsOf (curved.voices[0].chords[0].notes[0], 2).size() >= 2, "Imported with the tick, the snippet has the curve of controller 1 in slot 2");

        // Update from file: the file is written anew with a third note; the snippet follows, and the tick still holds.
        put (roll, 0, 2000.0, 6400.0, 1000.0);
        ramp (roll, noteAt (roll, 0, 2), 2, 1.0, 0.0);
        Roll updated;
        const bool again = imported && mf::writeFile (roll, engines, mf::planFor (roll, engines, {}), midiFile).wasOk()
                           && project.updateFromFile (curvesId, remarks).wasOk() && project.loadRoll (curvesId, updated, remarks).wasOk();
        checkRow (again && updated.numNotes() == 3 && project.find (curvesId)->notes == 3 && maket::curves::pointsOf (updated.voices[0].chords[2].notes[0], 2).size() >= 2,
                  "\"Update from file\" reads the MIDI file again with the choices of its import: the new third note is there with its curve");
    }

    // --- Files to open elsewhere ---
    {
        const auto out = temp.getChildFile ("written by Maket");
        out.createDirectory();
        bool ok = true;
        juce::StringArray made;
        const auto leave = [&] (const juce::String& name, const Roll& roll, const juce::String& title)
        {
            const auto engines = all (roll, VoiceEngine::synth);
            auto plan = mf::planFor (roll, engines, {});
            plan.title = title;
            const auto file = out.getChildFile (name);
            mf::Written facts;
            const bool wrote = mf::writeFile (roll, engines, plan, file, &facts).wasOk();
            ok = ok && wrote;
            made.add ("`" + name + "` (" + facts.summary().dropLastCharacters (1) + ")");
        };
        // 1. For a notation program: a scale in quarter notes at 120, and a second voice in half notes.
        {
            auto roll = rollWith ({ "Flute", "Cello" });
            const double scale[] = { 7200, 7400, 7600, 7700, 7900, 8100, 8300, 8400 };
            for (int i = 0; i < 8; ++i) put (roll, 0, 500.0 * i, scale[i], 500.0, 80);
            const double bass[] = { 4800, 4300, 4500, 4800 };
            for (int i = 0; i < 4; ++i) put (roll, 1, 1000.0 * i, bass[i], 1000.0, 70);
            roll.voices[1].clef = "F";
            leave ("MIDI file of 10a by Maket - 1 scale in two voices.mid", roll, "Scale in two voices");
        }
        // 2. For a sequencer: quarter tones and a glide, on a row of four channels.
        {
            auto roll = rollWith ({ "Quarter tones" });
            for (int i = 0; i < 9; ++i) put (roll, 0, 500.0 * i, 6000.0 + 50.0 * i, 450.0, 90);
            put (roll, 0, 4500.0, 6400.0, 500.0, 90);
            put (roll, 0, 4500.0, 6750.0, 500.0, 90);       // a chord of a key and a quarter tone: two channels at once
            put (roll, 0, 5000.0, 6000.0, 1500.0, 90);
            noteAt (roll, 0, (int) roll.voices[0].chords.size() - 1).breakpoints = { { 0.0, 0.0, 0.0, false, 0 }, { 1.0, 700.0, 0.0, false, 0 } };
            leave ("MIDI file of 10a by Maket - 2 quarter tones and a glide.mid", roll, "Quarter tones and a glide");
        }
        // 3. Curves and markers.
        {
            auto roll = rollWith ({ "Swell" });
            put (roll, 0, 0.0, 6700.0, 3000.0, 90);
            put (roll, 0, 3000.0, 6500.0, 3000.0, 90);
            ramp (roll, noteAt (roll, 0, 0), 2, 0.0, 1.0);
            ramp (roll, noteAt (roll, 0, 1), 2, 1.0, 0.0);
            ramp (roll, noteAt (roll, 0, 1), 3, 0.0, 1.0);
            maket::Marker a, b;
            a.position = 0.0;
            a.names.items.push_back (maket::Llll::makeSymbol ("swell"));
            b.position = 3000.0;
            b.names.items.push_back (maket::Llll::makeSymbol ("fade"));
            roll.markers = { a, b };
            leave ("MIDI file of 10a by Maket - 3 curves and markers.mid", roll, "Curves and markers");
        }
        checkRow (ok, "Three files are left in `Temp/written by Maket` to open in a sequencer and a notation program: " + made.joinIntoString ("; "));
    }
    line();
}
