// Roll.h — a roll: voices of chords of notes in proportional time, with
// pitch breakpoints, slots and markers. It holds what a bach.roll file
// holds, level for level (proposal, section 5).
//
// Time is in milliseconds and pitch in cents, both as real numbers that are
// never rounded. What Maket does not interpret yet (the content of a slot,
// a header entry it does not use) is kept as the list it came as.
//
// No interface code.

#pragma once

#include <JuceHeader.h>
#include <cmath>
#include <vector>

#include "Llll.h"

namespace maket
{

/** The flag at the end of a note, a chord or a voice: a sum of these. */
enum RollFlag { flagLocked = 1, flagMuted = 2, flagSolo = 4 };

/** A point along a note's duration line. */
struct Breakpoint
{
    double position = 0.0;      // 0 at the note head, 1 at its tail
    double cents = 0.0;         // pitch offset from the note's pitch
    double slope = 0.0;         // -1 to 1: the curve of the segment that leads to this point
    bool hasVelocity = false;
    int velocity = 0;
};

/** The content of one slot of one note. */
struct SlotValue
{
    int number = 0;             // bach's slot number, 1 to 30
    Llll content;               // the items after the number, as a list
};

struct Note
{
    double cents = 6000.0;
    juce::String pitchName;     // set when the file gave the pitch as a note name (C#5) and not in cents;
                                // written back as long as it still stands for `cents`
    double duration = 0.0;      // ms
    int velocity = 100;
    int flags = 0;
    std::vector<Breakpoint> breakpoints;    // empty when the note does not glide
    std::vector<SlotValue> slots;
    std::vector<Llll> others;               // name, graphic and whatever else the file gave; kept
    double playLevel = noPlayLevel;         // for playing only, never written (stage 7a): the level in dB of the note's
                                            // instrument, given on the way to Maket's own sound; noPlayLevel: none
    static constexpr double noPlayLevel = -1000.0;
    double playElapsed = 0.0;               // for playing only, never written (stage 7f): how many ms of the note went
                                            // before the part that is played (a pass from the middle of a roll), so
                                            // that a sound that rings out goes on from there and is not struck again
    juce::uint32 playCurves = 0;            // for playing only, never written (stage 15c): not 0 on a note of a voice on
                                            // the open engine; bit n says slot n holds a curve whose times are ms from
                                            // the note's start (bit 0 only marks the note). A note that is entered in
                                            // its middle then has every such curve go on from where it was.
    juce::String source;                    // stage 14a: where a rendered note came from, the block of the build surface
                                            // and the note of its snippet (render::NoteSource as text). Empty for every
                                            // other note. It goes with the note through every edit and copy; bach's file
                                            // has no place for it, so the project keeps it in a file beside the roll's.

    bool isMuted() const        { return (flags & flagMuted) != 0; }
    const SlotValue* slot (int number) const;
};

struct Chord
{
    double onset = 0.0;         // ms
    int flags = 0;
    std::vector<Note> notes;
    std::vector<Llll> others;   // name; kept

    // Stage 4d.2: bach's groups. The file's header lists every group as the places of its chords; here each
    // chord knows its group, so that the list can be written anew after the chords have moved.
    int group = 0;              // 0: in no group; else the number of its group (the order of the groups in the file)
    int groupPlace = 0;         // its place among the chords of the group, as the file listed them

    bool isMuted() const        { return (flags & flagMuted) != 0; }

    /** This chord without its notes. A field added to Chord must be added here too; the group is left out
        on purpose: a chord made from another one (a copy, a slice, a part moved away) is in no group, as in bach. */
    Chord withoutNotes() const  { Chord c; c.onset = onset; c.flags = flags; c.others = others; return c; }
};

/** Stage 8b.1, for playing only: how the notes of a VSTi/MIDI voice get their exact pitch. It comes from the project's
    instrument (see MidiMapping.h); a roll file never holds it. */
struct PlayPitch
{
    enum Way { nearestKey = 0,      // no bend: the key nearest to the pitch
               oneChannel,          // a bend before each note, a glide as a moving bend
               fixedChannels,       // a row of channels, each with its own deviation; a note goes to the one that fits
               fromLane,            // the key as nearestKey; the bend is what is written in a lane
               perDeviation };      // stage 8b.2: a row of channels; a note finds one that is bent to its deviation, or a silent one
    int way = nearestKey;
    double bendRange = 2.0;                 // semitones each way
    bool sendBendRange = true;              // the standard message that sets it, at the start of a play
    double lead = 0.0;                      // ms a bend goes ahead of its note
    std::vector<double> deviations;         // fixedChannels: the cents of each channel of the row, the first channel first
    bool sendFixedBends = true;             // fixedChannels: each channel's bend once at the start (false: tuned inside the instrument)
    int lane = 30;                          // fromLane: the slot's number
    int channels = 4;                       // perDeviation: how many channels the row has
    bool mpe = false;                       // perDeviation, by the rules of MPE: the row's first channel carries no notes, every note is alone on its channel

    /** How many channels the instrument uses, from its first one on. */
    int numChannels() const
    {
        return way == fixedChannels ? juce::jmax (1, (int) deviations.size()) : way == perDeviation ? juce::jlimit (1, 16, channels) : 1;
    }
    bool operator== (const PlayPitch& o) const
    {
        const auto same = [] (double a, double b) { return a - b < 1.0e-9 && b - a < 1.0e-9; };
        return way == o.way && same (bendRange, o.bendRange) && sendBendRange == o.sendBendRange && same (lead, o.lead)
            && deviations == o.deviations && sendFixedBends == o.sendFixedBends && lane == o.lane && channels == o.channels && mpe == o.mpe;
    }
    bool operator!= (const PlayPitch& o) const  { return ! (*this == o); }
};

/** Stage 8c.1, for playing only: where a curve slot of a VSTi/MIDI voice goes. From the project's instrument. */
struct PlayRoute
{
    enum Kind { nothing = 0, controller, pressure, dial };
    int slot = 0;
    int kind = nothing;
    int number = 1;                     // controller: its number
    double from = 0.0, to = 127.0;      // what the bottom and the top of the curve become: 0 to 127; for a dial 0 to 100 (per cent of its travel)
    juce::String dialId, dialName;      // stage 8c.3, dial: the plugin's own name for one of its dials, and the name it shows

    bool operator== (const PlayRoute& o) const
    {
        const auto same = [] (double a, double b) { return a - b < 1.0e-9 && b - a < 1.0e-9; };
        return slot == o.slot && kind == o.kind && (kind != controller || number == o.number) && (kind != dial || (dialId == o.dialId && dialName == o.dialName))
            && same (from, o.from) && same (to, o.to);
    }
    bool operator!= (const PlayRoute& o) const  { return ! (*this == o); }
};

/** Stage 8c.2, for playing only: what the names in slot 1 of a VSTi/MIDI voice send. From the project's instrument. */
struct PlaySounds
{
    std::vector<std::pair<juce::String, juce::String>> list;    // a name, and what it sends ("key 24", "program 12", "cc 32 5", with commas between)
    double lead = 10.0;                                         // ms that what slot 1 sends goes ahead of its note

    bool operator== (const PlaySounds& o) const     { return list == o.list && lead - o.lead < 1.0e-9 && o.lead - lead < 1.0e-9; }
    bool operator!= (const PlaySounds& o) const     { return ! (*this == o); }
};

/** Stage 15c, for playing only: where the notes of a voice on the open engine go. From the project's instrument. */
struct PlayOpen
{
    juce::String host;                          // the computer; empty: none yet, the voice is silent
    int port = 0;                               // its UDP port; 0: none yet
    juce::String address { "/maket/note" };     // the OSC address of the message a note is sent as
    double delay = 0.0;                         // ms that its notes leave after their moment (negative: before)
    int voice = 1;                              // the voice number the message carries
    int channel = 7;                            // the MIDI channel the message carries (7: the code a roll file has for this engine)

    // Stage 15d: what else its patch hears.
    bool transport = true;                      // its place is told of play, stop, the end, the loop, the playhead and the markers
    double playheadEvery = 100.0;               // ms between two places of the playhead; 0: none are sent
    juce::uint32 streamSlots = 0;               // bit n set: a curve in slot n goes as a stream of values while its note sounds, not whole with the note
    double streamEvery = 10.0;                  // ms between two values of a stream
    juce::String streamAddress { "/maket/slot" };   // the OSC address of a stream's values

    bool isSet() const                              { return host.isNotEmpty() && port >= 1 && port <= 65535; }
    bool streams (int slot) const                   { return slot >= 1 && slot <= 31 && (streamSlots & (1u << slot)) != 0; }
    bool operator== (const PlayOpen& o) const       { return host == o.host && port == o.port && address == o.address && delay - o.delay < 1.0e-9 && o.delay - delay < 1.0e-9
                                                             && voice == o.voice && channel == o.channel
                                                             && transport == o.transport && std::abs (playheadEvery - o.playheadEvery) < 1.0e-9
                                                             && streamSlots == o.streamSlots && std::abs (streamEvery - o.streamEvery) < 1.0e-9 && streamAddress == o.streamAddress; }
    bool operator!= (const PlayOpen& o) const       { return ! (*this == o); }
};

struct Voice
{
    int flags = 0;
    std::vector<Chord> chords;

    // From the header, when the file gives them:
    juce::String name;
    juce::String clef;
    int midiChannel = 1;

    // Stage 4e.1: what sounds this voice, by its id (conTimbre, synth, soundfont, midi, open, silent; see SlotPlan.h).
    // Empty: not chosen, Maket guesses from the notes. It is not part of the bach file: a project keeps it with
    // the snippet.
    juce::String engine;

    // Stage 7b: the instrument of the project this voice plays on, by its name. Empty: the instrument that has the
    // voice's own name. Like the engine it is not part of the bach file: the project keeps it with the snippet.
    juce::String instrument;
    juce::String playsOn() const        { return instrument.trim().isNotEmpty() ? instrument.trim() : name.trim(); }

    // Stage 10b: the scale OpenMusic showed this voice on, as its instance file named it (`:approx`: "2", "8",
    // "480.0"). Empty: the voice did not come from OpenMusic. Written back as found when the roll is exported as
    // an instance. Like the engine it is not part of the bach file: the project keeps it with the snippet.
    juce::String omGrid;

    // Stage 7e, for playing only (never written, as `Note::playLevel`): the notes of this voice go to the ePlayer by
    // the voice and their pitch (`noteon`, `dynamic`, `glissando`, `noteoff`) where the roll is played by number.
    // Set on the voices of the roll that is played, from the project's instruments.
    bool playByPitch = false;

    // Stage 8d, for playing only (never written): the MIDI port and channel (1 to 16) the notes of this voice go to,
    // from the project's instrument on VSTi/MIDI. An empty port: the voice has none and does not play.
    juce::String playPort;
    int playChannel = 0;
    PlayPitch playPitch;        // stage 8b.1
    std::vector<PlayRoute> playRoutes;      // stage 8c.1: only the slots that differ from the rule (see midi::routesWith)
    PlaySounds playSounds;                  // stage 8c.2

    // Stage 15c, for playing only (never written): where the notes of this voice go over OSC, from the project's
    // instrument on the open engine. Not set: the voice has no address and does not play.
    PlayOpen playOpen;


    bool isMuted() const        { return (flags & flagMuted) != 0; }
    int numNotes() const;

    /** This voice without its chords. A field added to Voice must be added here too. */
    Voice withoutChords() const { Voice v; v.flags = flags; v.name = name; v.clef = clef; v.midiChannel = midiChannel; v.engine = engine; v.instrument = instrument; v.playByPitch = playByPitch; v.playPort = playPort; v.playChannel = playChannel; v.playPitch = playPitch; v.playRoutes = playRoutes; v.playSounds = playSounds; v.playOpen = playOpen; return v; }
};

struct Marker
{
    double position = 0.0;      // ms
    Llll names;                 // one name or several; an empty list when the marker has none
    juce::String role;          // none, barline, timesig, tempo, division, subdivision ...
    bool hasContent = false;
    Llll content;               // what belongs to the role, such as [ 3 4 ] for a time signature

    juce::String nameAsText() const;
};

/** The definition of one slot, from the file's slotinfo. */
struct SlotInfo
{
    int number = 0;
    juce::String name;
    juce::String type;          // function, text, int, float, llll, filelist, dynamics ...
    juce::String key;
    juce::String temporalMode;  // none, relative, milliseconds
    Llll all;                   // the whole definition as the file gave it; this is what is written back
};

/** One entry of the file's header, in the order of the file. */
struct HeaderEntry
{
    juce::String name;          // slotinfo, clefs, markers ...
    Llll content;               // the whole entry, its name included
};

struct Roll
{
    std::vector<HeaderEntry> header;
    std::vector<SlotInfo> slotInfo;
    std::vector<Marker> markers;
    std::vector<Voice> voices;

    const HeaderEntry* headerEntry (const char* name) const;
    const SlotInfo* slot (int number) const;

    // Counts over the whole roll.
    int numChords() const;
    int numNotes() const;
    int numMutedNotes() const;                  // muted itself, or in a muted chord or voice
    int numNotesWithBreakpoints() const;
    int numBreakpoints() const;                 // stored points, the first and last of a gliding note included
    int numFilledSlots() const;
    int numFilledSlots (int slotNumber) const;
    double length() const;                      // the end of the last note, in ms
};

} // namespace maket
