// MidiMapping.h — what a voice on the engine VSTi/MIDI sends to a MIDI port (stage 8d).
//
// An instrument on VSTi/MIDI has a destination: a port and a channel. The
// roll that is made ready for playing carries it on its voices
// (`Voice::playPort`, `Voice::playChannel`); from there this file makes the
// MIDI messages of a pass, each with its time in the roll:
//
//   - a note is a note-on at its start and a note-off at its end, on the key
//     nearest to its pitch (a quarter tone goes to the key above);
//   - exact pitch (stage 8b.1) is chosen per instrument (`PlayPitch`, Joost
//     14 Dec 2026): no bend at all; one channel, with a bend before each note
//     and a glide as a moving bend; a row of fixed channels, each with its own
//     deviation, a note going to the one that fits; or the bend written by
//     hand in a lane. Stage 8b.2: or a row of channels in which every note
//     finds a channel that is bent to its deviation, or a silent one that is
//     bent first, a gliding note having a channel to itself; with the MPE
//     switch every note is alone on its channel and the row's first channel
//     carries none. A note that cannot be played as written carries the
//     reason (`PlayNote::remark`); the roll shows a mark there;
//   - the curve of slot 2 goes to controller 1 and that of slot 3 to
//     controller 11 (Joost, 6 Dec 2026), read every `controllerStep` ms along
//     the note and sent only when the value changes. A note without a curve
//     sends nothing for that controller: it stays where the last curve left
//     it (Joost, 13 Dec 2026);
//   - a key cannot sound twice on one channel: a note that begins on a key
//     that still sounds ends the earlier one at that moment;
//   - play can begin and end anywhere (a start in the middle, the end of a
//     loop): a note that sounds at the start is struck there, a note that
//     sounds at the end is ended there.
//
// No interface code, and no MIDI device: the messages are handed to the
// MidiScheduler, which sends them at their time.

#pragma once

#include <JuceHeader.h>
#include <map>
#include <vector>

#include "../Model/Roll.h"

namespace maket::midi
{

/** Where an instrument on VSTi/MIDI goes. */
struct Destination
{
    juce::String port;      // the port's name; empty: none yet
    int channel = 1;        // 1 to 16: the first channel of the instrument's row
    PlayPitch pitch;        // stage 8b.1: how its notes get their exact pitch
    std::vector<PlayRoute> routes;      // stage 8c.1: the curve slots that do not follow the rule
    PlaySounds sounds;                  // stage 8c.2: what the names in slot 1 send

    Destination() = default;
    Destination (const juce::String& itsPort, int itsChannel, const PlayPitch& itsPitch = {}) : port (itsPort), channel (itsChannel), pitch (itsPitch) {}

    bool isSet() const                                  { return port.isNotEmpty() && channel >= 1 && channel <= 16; }
    bool operator== (const Destination& other) const    { return port == other.port && channel == other.channel && pitch == other.pitch && routes == other.routes && sounds == other.sounds; }
    bool operator!= (const Destination& other) const    { return ! (*this == other); }
};

/** The destinations of a project's instruments, by the instrument's name. */
using Destinations = std::map<juce::String, Destination>;

/** Maket's own ports: "Maket 1" to "Maket 4", as the Max patch's scast_out_1 to 4. Other programs see them as inputs. */
constexpr int numOwnPorts = 4;
juce::String ownPortName (int number);
bool isOwnPort (const juce::String& name);

/** Stage 8a: an instrument that has a plugin inside Maket is a destination too. Its "port" is a name that stands for
    the instrument, on channel 1; the transport hands such messages to the PluginRack in place of a MIDI port. */
juce::String pluginPort (const juce::String& instrument);
bool isPluginPort (const juce::String& port);
juce::String instrumentOfPluginPort (const juce::String& port);

/** The key nearest to a pitch in cents (6000 is middle C, key 60); a pitch halfway goes to the key above. */
int keyOf (double cents);

struct CurvePoint { double ms = 0.0, value = 0.0, slope = 0.0; };       // ms after the note's start; 0 to 1

/** One note as MIDI plays it. */
struct PlayNote
{
    double start = 0.0, end = 0.0;      // ms of the roll
    juce::String port;
    int channel = 1;
    int key = 60, velocity = 100;
    struct Curve { int controller = 1; std::vector<CurvePoint> points; juce::String dial; };     // (stage 8c.3: `dial` not empty: a dial of the plugin in place of a controller)
    std::vector<Curve> curves;

    // Stage 8b.1: the bend that makes the pitch exact.
    bool hasBend = false;                   // a bend is sent for this note (before it, `lead` ms ahead)
    double bend = 0.0;                      // cents from the key, at the note's start
    std::vector<CurvePoint> bendCurve;      // a bend that moves: ms after the start, the value in cents; empty: it stays
    double bendRange = 2.0;                 // semitones each way
    double lead = 0.0;

    // Stage 8c.2: what slot 1 says. `sound` is what holds at this note, as commands ("key 24, cc 32 5"): its own
    // slot 1, or that of the last note before it on the same instrument; empty: nothing yet.
    juce::String sound;
    double soundLead = 10.0;
    int rowChannel = 1, rowCount = 1;       // the instrument's channels: what slot 1 sends goes to all of them,
    bool rowFirstOnly = false;              // or by MPE to the first one only

    int way = PlayPitch::nearestKey;        // its instrument's way
    int row = -1;                           // stage 8b.2, while the notes are made: which row of channels it belongs to
    int voice = -1, chord = -1, note = -1;  // where the note stands in the roll
    juce::String remark;                    // why it cannot be played as written; empty: it can
};

/** Stage 8c.1. The rule for a curve slot: slot 2 goes to controller 1, slot 3 to controller 11 (Joost, 6 Dec 2026),
    every other slot to nothing; the whole range, 0 to 127. */
PlayRoute ruleFor (int slot);
/** The rule for slots 2 and 3 with what an instrument has set laid over it, in order of the slots: every slot that
    has a say, those that go to nothing included. */
std::vector<PlayRoute> routesWith (const std::vector<PlayRoute>& set);
/** A controller a curve cannot go to: those that carry the bend range and the channel's own commands. */
bool isReservedController (int number);
/** In `PlayNote::Curve::controller`: the channel's pressure in place of a controller. */
constexpr int pressureCurve = -2;

/** Stage 8c.2. One thing slot 1 can send (Joost, 14 Dec 2026): a keyswitch (a key pressed and let go just before the
    note, by its MIDI note number), a program change, a bank, or a controller set once. */
struct SoundCommand
{
    enum Kind { key = 0, program, bank, controller };
    int kind = key;
    int a = 0;      // key: its number; program: its number; bank: controller 0; controller: its number
    int b = 0;      // key: the velocity (100 when none is written); bank: controller 32, or -1 for none; controller: its value
};
/** "key 24", "key 24 64" (with a velocity), "program 12", "bank 0 3", "bank 0 3 program 12", "cc 32 5"; several with
    commas between. All numbers as they go out, 0 to 127. Empty when it is not understood; `why` then says what. */
std::vector<SoundCommand> commandsFrom (const juce::String& text, juce::String* why = nullptr);
/** The words of a slot as one line of text. */
juce::String wordsOf (const Llll&);
/** What the words of slot 1 send: the entry of that name in the instrument's list (capitals do not matter), else
    the words themselves when they are commands. Empty: nothing is known by them. */
juce::String soundFor (const juce::String& words, const PlaySounds&);

/** The 14-bit value of a bend of so many cents on a range of so many semitones each way: 8192 is none. */
int bendValue (double cents, double rangeInSemitones);

/** How often a moving bend is read along its note, in ms. */
constexpr double bendStep = 5.0;

/** One message with its time (ms of the roll, or of the clock once it is scheduled) and the port it leaves by. */
struct TimedMidi
{
    double time = 0.0;
    juce::String port;
    juce::MidiMessage message;
    // Stage 8c.3: with `dial` not empty this is no MIDI at all: a dial of the plugin behind `port` is set to `value`
    // (0 to 1 of its travel). Only a plugin has dials: a MIDI port lets such a one pass.
    juce::String dial;
    double value = 0.0;

    TimedMidi() = default;
    TimedMidi (double itsTime, const juce::String& itsPort, const juce::MidiMessage& itsMessage) : time (itsTime), port (itsPort), message (itsMessage) {}
    bool isDial() const     { return dial.isNotEmpty(); }
};

/** The notes of every voice of the roll that has a destination, in order of their start. The roll is one made
    ready for playing (`playing::Prepared::midi`): slot 2 from 0 to 127, slot 3 by the range its table names (0 to 1
    without one). */
std::vector<PlayNote> notesOf (const Roll&);

/** Stage 8b.1: what every pass begins with, for each voice of the roll that has a destination and notes: the bend
    range (when the instrument has it sent) and each fixed channel's bend (when those are sent). Nothing for an
    instrument that plays the nearest key. All at time 0, in the order they are to leave. */
std::vector<TimedMidi> setupOf (const Roll&);

/** "No bend" for every channel of an instrument's row: sent when its way of getting the pitch is changed, so that a
    channel is not left bent by the way it had before. */
std::vector<TimedMidi> noBendOn (const Destination&);

/** Stage 8b.1, for the roll as it is edited: the notes of its VSTi/MIDI voices that cannot be played as written, with
    the reason, by the destinations of the project's instruments. */
struct Remark
{
    int voice = 0, chord = 0, note = 0;
    juce::String why;
};
std::vector<Remark> remarksOf (const Roll&, const Destinations& byInstrument);

/** The fixed channels' deviations as they are written down: "0 50", "0 25 50 75". And read back: numbers divided by
    spaces or commas; empty when one is no number or lies outside -1200 to 1200, or when there are none or more than 16. */
juce::String deviationsText (const std::vector<double>&);
std::vector<double> deviationsFromText (const juce::String&);
/** The semitone divided evenly over so many channels: 2 gives 0 50, 4 gives 0 25 50 75. */
std::vector<double> evenDeviations (int channels);

/** The messages of one pass over the part from `from` to `to`, in the order they are to leave. */
std::vector<TimedMidi> messagesForPass (const std::vector<PlayNote>&, double from, double to, double controllerStep = 10.0);

/** For a stop at `time` during a pass from `from` to `to`: a note-off for every note that sounds then. */
std::vector<TimedMidi> noteOffsAt (const std::vector<PlayNote>&, double from, double to, double time);

/** "All notes off" (controller 123) for every port and channel the notes use. */
std::vector<TimedMidi> allNotesOff (const std::vector<PlayNote>&);

/** A message in words, for the checks and for notices: "note on 60 100 ch 1", "cc 11 64 ch 2". */
juce::String inWords (const juce::MidiMessage&);

} // namespace maket::midi
