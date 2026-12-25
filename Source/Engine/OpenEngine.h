// OpenEngine.h — the open engine: every note goes out as one OSC message (stage 15c).
//
// A voice on the open engine is played by a patch of the user's own, in Max or anywhere else that reads OSC.
// Maket sends each of its notes at the note's moment, as one message that holds everything the note has, in the
// form bach.roll gives a note on its playout outlet:
//
//      note <voice> <channel> [ <onset> [ <cents> <duration> <velocity> [breakpoints ...] [slots ...] <flags> ] <chord flags> ]
//
// The arguments of the message are the words of that list, one by one: a number is a number, a name is a text,
// and every bracket is a text of its own ("[" and "]"). Max's udpreceive hands them on as one message of atoms,
// and bach's objects read such a message as the list it is. A name that bach would take for something else as an
// atom (a number, a pitch, a bracket) gets a backtick in front, as bach itself writes it.
//
// Where the notes of an instrument go (a computer, a port, the address of the message), which voice number and
// channel they carry and how much later than their moment they leave, is the instrument's own: `PlayOpen`
// (Roll.h), kept by the project.
//
// Stage 15d, the rest. A patch can follow the transport: the place of every instrument that asks for it is told
//
//      /maket/play <ms>                when play begins, with the place it begins at
//      /maket/loop <from> <to>         when a play with the loop begins (before /maket/play) and each time the loop goes round
//      /maket/playhead <ms>            the place of the playhead, every so many ms while it plays
//      /maket/marker marker <name> <ms> <role> [<content>]     a marker at its moment, as bach.roll gives it when it plays
//      /maket/end <ms>                 when play reaches the end by itself
//      /maket/stop <ms>                on Stop, with the place the playhead had
//      /maket/alloff <voice> <channel> on Stop, after /maket/stop, to every instrument: what it was sent is to be ended
//
// and a curve in a slot the instrument names goes as a stream of values while its note sounds, in place of whole
// with the note:
//
//      /maket/slot <voice> <channel> <slot> <value> <onset> <cents>
//
// (onset and cents are those of the note's own message, to tell the notes of a chord apart). The address of the
// stream is the instrument's own.
//
// No interface code.

#pragma once

#include <map>
#include <JuceHeader.h>
#include <vector>

#include "../Model/Llll.h"
#include "../Model/Roll.h"
#include "Osc.h"

namespace maket::openEngine
{

/** Where the project's instruments on the open engine go, by the instrument's name. */
using Destinations = std::map<juce::String, PlayOpen>;

/** The address a note's message has when the instrument names none. */
inline const char* const standardAddress = "/maket/note";
/** The port the patch in the repository listens on ("Max/Maket open engine.maxpat"). */
constexpr int standardPort = 46010;
/** The delay an instrument can have, in ms. Before its moment a note can leave by less than the transport's lead. */
constexpr double leastDelay = -100.0, mostDelay = 5000.0;
/** A message larger than this is not sent: one UDP packet of a Mac holds 9216 bytes at most. */
constexpr int mostBytes = 9000;
/** Stage 15d. The address a stream's values have when the instrument names none; the ms between two places of the
    playhead and between two values of a stream, as an instrument can have them; and how many values of streams one
    pass holds at most (beyond that the values of that pass lie further apart). */
inline const char* const standardStreamAddress = "/maket/slot";
constexpr double leastPlayheadEvery = 10.0, mostPlayheadEvery = 10000.0;
constexpr double leastStreamEvery = 5.0, mostStreamEvery = 1000.0;
constexpr int mostValuesInAPass = 400000;

/** One note as bach.roll's playout list. `onset` in ms. The pitch is in cents, whatever name the file gave it. */
Llll playoutList (const Chord& chord, const Note& note, int voice, int channel, double onset);

/** The list as one OSC message: its words as the arguments, each bracket a text of its own. */
OscMessage messageOf (const juce::String& address, const Llll& list);

/** The other way round, as bach reads the atoms: the list a message's arguments stand for. False when the brackets
    do not close. Real numbers come back as the 32-bit numbers they travelled as. */
bool listOf (const OscMessage& message, Llll& list);

/** One note on its way. */
struct TimedNote
{
    double time = 0.0;      // its moment, in ms of the roll (the delay is not in it)
    double end = 0.0;       // stage 15d: where the note ends, in ms of the roll (for a value of a stream: its own moment)
    double delay = 0.0;     // the delay of its instrument
    juce::String host;
    int port = 0;
    OscMessage message;
};

/** The notes of one pass over the part of `roll` from `from` to `to`. `roll` holds what is audible of the voices on
    the open engine (playing::Prepared::open); a voice plays when it carries its address (`Voice::playOpen`). A note
    sounding at `from` is sent there, with what is left of it; a note sounding at `to` ends there. In order of time.
    `tooLarge` gets how many notes were left out because their message would not fit in one packet. */
std::vector<TimedNote> notesForPass (const Roll& roll, double from, double to, int* tooLarge = nullptr);

/** Stage 15d: what a pass holds for the open engine. */
struct PassOfNotes
{
    std::vector<TimedNote> notes;       // as `notesForPass` gives them, without the curves that go as streams
    std::vector<TimedNote> values;      // the values of the streams, in order of time
    int tooLarge = 0;
    double widenedBy = 1.0;             // above 1: the values lie this many times further apart than asked, to stay within `mostValuesInAPass`
};

/** As `notesForPass`, with the streams: a curve in a slot its voice's instrument names (`PlayOpen::streamSlots`) is
    left out of the note's message and goes as values, the first at the note's moment, then one every
    `PlayOpen::streamEvery` ms, the last at the note's end; a value that equals the one before it is not sent again. */
PassOfNotes passOfNotes (const Roll& roll, double from, double to, int mostValues = mostValuesInAPass);

// --- Stage 15d: what a patch hears of the transport ---

OscMessage playMessage (double ms);
OscMessage stopMessage (double ms);
OscMessage endMessage (double ms);
OscMessage loopMessage (double from, double to);
OscMessage playheadMessage (double ms);
OscMessage allOffMessage (int voice, int channel);
/** A marker as bach.roll gives it when it plays: marker, its name (several names as a list, `none` without one), its
    place in ms, its role, and what belongs to the role. `position`: where it lies in what plays. */
OscMessage markerMessage (const Marker& marker, double position);

/** A place that follows the transport. */
struct Follower
{
    juce::String host;
    int port = 0;
    double playheadEvery = 0.0;     // ms; 0: the playhead's place is not sent
};

/** The places of the instruments that follow the transport (`PlayOpen::transport`), each once; of several
    instruments at one place the shortest time between two places of the playhead counts. */
std::vector<Follower> followersOf (const Destinations&);

/** The names of the voices with notes that carry no address: they do not play. */
juce::StringArray voicesWithoutAddress (const Roll& roll);

/** The address of an instrument in a few words: "127.0.0.1, port 46010". */
juce::String placeInWords (const PlayOpen&);

} // namespace maket::openEngine
