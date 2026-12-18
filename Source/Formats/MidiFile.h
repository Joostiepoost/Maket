// MidiFile.h — stage 10a: a roll as a standard MIDI file, and a MIDI file as a roll.
//
// Writing (points I2 and I4 of the step-10 layout, Joost 15 Dec 2026). A MIDI
// file is written with the messages the roll's instruments send to a port
// when it plays (MidiMapping.h): the note-ons and note-offs, the bends that
// make a pitch exact by the instrument's way, the curves as controllers by
// its routes, and what slot 1 sends. Every voice of the roll is a track of
// the file; a first track holds the tempo, the roll's name and its markers.
//
//   - A voice on VSTi/MIDI is written by its instrument's settings: its
//     channel or row of channels, its way of exact pitch, its routes, its
//     list for slot 1.
//   - A voice on conTimbre, the synth or a soundfont has no such settings.
//     It is written on a row of four channels with a bend range of two
//     semitones, a note finding a channel that is bent to its deviation
//     ("channel rotation"), its curves as controllers 1 (slot 2) and 11
//     (slot 3). A voice in which no note leaves its key and none glides
//     needs no bend: it is written on one channel.
//   - The rows of such voices do not overlap while channels last, and leave
//     channel 10 free (the drums of General MIDI), so that the file also
//     plays right in a program that reads all tracks into one instrument.
//   - A roll counts in milliseconds; the file needs a tempo. It is written
//     at a tempo of choice (120 unless said otherwise), 960 ticks to the
//     quarter note: at 120 a tick is about half a millisecond.
//
// Reading (point I5). The notes with their velocities, the file's tempo
// turned into milliseconds; one voice for every track and channel that has
// notes; markers and cue points as the roll's markers. Controllers 1 and 11
// become the curves of slots 2 and 3 when asked for. Bends are not turned
// back into microtones: every note stands on its key.
//
// Beside the layout, for files in which the channels of a track carry the
// microtones (OpenMusic's way, and an instrument of Maket on fixed
// channels): a track can be read as ONE voice, and its channels can each
// stand for a deviation in cents ("0 25 50 75": a note on channel 2 is 25
// cents above its key, one on channel 3 a quarter tone; the list begins again
// after its end, so that channels 5 to 8 are a row like 1 to 4).
//
// No interface code.

#pragma once

#include <JuceHeader.h>
#include <vector>

#include "../Engine/MidiMapping.h"
#include "../Engine/Playing.h"
#include "../Model/Roll.h"
#include "../Model/RollImport.h"
#include "../Model/SlotPlan.h"

namespace maket::midifile
{

/** A file with the ending .mid, .midi or .smf, or one that begins as a MIDI file does. */
bool looksLikeMidiFile (const juce::File&);
/** For a file chooser: "*.mid;*.midi;*.smf". */
juce::String pattern();

// --- Writing ----------------------------------------------------------------------------

/** How one voice of the roll is written. */
struct VoiceWay
{
    bool written = true;
    bool ofInstrument = false;      // by the settings of its instrument on VSTi/MIDI; else by the rule for the other engines
    midi::Destination as;           // the channel (the first of its row), the way of exact pitch, the routes, the list for slot 1
    juce::String reason;            // when it is not written: why

    int firstChannel() const        { return as.channel; }
    int numChannels() const         { return as.pitch.numChannels(); }
    /** In words, for the export window: "channels 1 to 4, a bend for each deviation (range 2)". */
    juce::String inWords() const;
};

struct WritePlan
{
    double tempo = 120.0;               // quarter notes a minute
    int ticksPerQuarter = 960;
    double controllerStep = 10.0;       // ms between two values of a curve
    bool whatPlays = true;              // muted notes, chords and voices are left out, and with a solo only that is written
    bool markers = true;
    juce::String title;                 // the name of the first track
    std::vector<VoiceWay> voices;       // one per voice of the roll
    juce::StringArray remarks;          // what the one who exports should know (rows that share channels)
};

/** True when a note of the voice leaves its key (by half a cent or more) or glides: it needs a bend to sound right. */
bool needsBend (const Voice&);

/** The plan for a roll: its VSTi/MIDI voices by their instruments (`byInstrument`), the others by the rule above.
    A voice without notes, and a silent one, is not written. `engines`: one per voice. */
WritePlan planFor (const Roll&, const std::vector<playing::VoiceEngine>& engines, const midi::Destinations& byInstrument, bool leaveChannel10 = false);

struct Written
{
    int tracks = 0;             // the tracks with notes (the first track, of tempo and markers, is not counted)
    int notes = 0;
    int messages = 0;           // everything in those tracks but the names
    int markers = 0;
    int dialsLeftOut = 0;       // curves of notes that go to a dial of a plugin: a MIDI file has no place for them
    int notesWithRemark = 0;    // notes whose exact pitch cannot be played as written (MidiMapping's remarks)
    int namesUnknown = 0;       // notes of a voice with an instrument's list for slot 1 whose name is not in it
    double lengthMs = 0.0;
    juce::String summary() const;
};

/** The file's content. Fails when nothing would be in it. */
juce::Result write (const Roll&, const std::vector<playing::VoiceEngine>& engines, const WritePlan&, juce::OutputStream&, Written* = nullptr);
juce::Result writeFile (const Roll&, const std::vector<playing::VoiceEngine>& engines, const WritePlan&, const juce::File&, Written* = nullptr);

// --- Reading ----------------------------------------------------------------------------

struct ReadOptions
{
    bool curves = false;                    // controller 1 becomes the curve of slot 2, controller 11 that of slot 3
    bool voicePerTrack = false;             // the channels of a track are one voice (false: a voice for each channel)
    std::vector<double> channelCents;       // with voicePerTrack: the cents a channel adds, for channels 1, 2, 3… and again from its beginning after its end; empty: none
    const slots::Plan* table = nullptr;     // the slot table the roll gets (a project's); null: Maket's own
};

struct ReadFacts
{
    int tracks = 0, voices = 0, notes = 0, markers = 0;
    int bends = 0;                  // bend messages in the file (not turned into microtones)
    int controllerValues = 0;       // values of controllers 1 and 11 in the file
    int curves = 0;                 // curves made of them
    int notesWithoutEnd = 0;
    bool centsGiven = false;        // the channels stood for cents
    double lengthMs = 0.0;
    /** One or two sentences for the bar; empty when there is nothing to tell beyond the count. */
    juce::String remark (bool curvesAsked) const;
};

/** What the choices of an import say about MIDI files (null: nothing), with the slot table of the project. */
ReadOptions optionsOf (const transfer::ImportPlan*, const slots::Plan* table);

juce::Result read (juce::InputStream&, Roll&, const ReadOptions& = {}, ReadFacts* = nullptr);
juce::Result readFile (const juce::File&, Roll&, juce::StringArray& remarks, const ReadOptions& = {}, ReadFacts* = nullptr);

} // namespace maket::midifile

namespace maket
{
/** A roll from a file of either kind Maket reads rolls from: a bach.roll text file, or (stage 10a) a MIDI file. */
juce::Result readRollFile (const juce::File&, Roll&, juce::StringArray& remarks, const midifile::ReadOptions& forMidi = {});
}
