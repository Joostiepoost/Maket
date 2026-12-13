// MidiMapping.h — what a voice on the engine VSTi/MIDI sends to a MIDI port (stage 8d).
//
// An instrument on VSTi/MIDI has a destination: a port and a channel. The
// roll that is made ready for playing carries it on its voices
// (`Voice::playPort`, `Voice::playChannel`); from there this file makes the
// MIDI messages of a pass, each with its time in the roll:
//
//   - a note is a note-on at its start and a note-off at its end, on the key
//     nearest to its pitch (a quarter tone goes to the key above). Exact
//     pitch, by pitch bend, comes with stage 8b; until then a glide is not
//     played;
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
    int channel = 1;        // 1 to 16

    bool isSet() const                                  { return port.isNotEmpty() && channel >= 1 && channel <= 16; }
    bool operator== (const Destination& other) const    { return port == other.port && channel == other.channel; }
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
    struct Curve { int controller = 1; std::vector<CurvePoint> points; };
    std::vector<Curve> curves;
};

/** The notes of every voice of the roll that has a destination, in order of their start. The roll is one made
    ready for playing (`playing::Prepared::midi`): slot 2 from 0 to 127, slot 3 by the range its table names (0 to 1
    without one). */
std::vector<PlayNote> notesOf (const Roll&);

/** One message with its time (ms of the roll, or of the clock once it is scheduled) and the port it leaves by. */
struct TimedMidi
{
    double time = 0.0;
    juce::String port;
    juce::MidiMessage message;
};

/** The messages of one pass over the part from `from` to `to`, in the order they are to leave. */
std::vector<TimedMidi> messagesForPass (const std::vector<PlayNote>&, double from, double to, double controllerStep = 10.0);

/** For a stop at `time` during a pass from `from` to `to`: a note-off for every note that sounds then. */
std::vector<TimedMidi> noteOffsAt (const std::vector<PlayNote>&, double from, double to, double time);

/** "All notes off" (controller 123) for every port and channel the notes use. */
std::vector<TimedMidi> allNotesOff (const std::vector<PlayNote>&);

/** A message in words, for the checks and for notices: "note on 60 100 ch 1", "cc 11 64 ch 2". */
juce::String inWords (const juce::MidiMessage&);

} // namespace maket::midi
