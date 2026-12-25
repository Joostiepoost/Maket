// Transport.h — plays a roll on the conTimbre ePlayer: from any point, to
// the end or round a loop, and stops.
//
// Everything is handed to the send thread (OscScheduler) ahead of time, each
// command with its moment; nothing waits for the interface. Without a loop
// the whole remainder of the roll is handed over at once. With a loop one
// pass at a time: `service`, called a few times a second, keeps some seconds
// of passes waiting. Where the sound is at a moment follows from the clock
// alone, so a playhead can be drawn or left out without any effect on the
// sound.
//
// A pass is what `playing::messagesForPass` gives: muted and solo applied,
// notes sounding at its start played from there, notes sounding at the end
// of a loop ended there. Each pass of a loop numbers its notes anew.
//
// Since 2e a voice plays on conTimbre, on Maket's synth or not at all. The
// synth's notes of a pass are handed to it with the same clock times, so
// both engines are told the same moments.
//
// Since 8d a voice on VSTi/MIDI whose instrument has a port plays as well:
// its MIDI messages are handed to the MIDI send thread (MidiScheduler) with
// the same clock times as the ePlayer's commands.
//
// Since 15c a voice on the open engine whose instrument has an address plays
// too: every note is one OSC message (OpenEngine.h), handed to the same send
// thread as the ePlayer's commands, for the note's moment and the delay of
// its instrument after it. Stop forgets the ones that wait.
//
// Since 15d the places of the open instruments that ask for it are told of the transport (play, the loop, the
// place of the playhead, the markers, the end, Stop), a curve an instrument names goes as a stream of values, and
// Stop tells every open instrument to end what it was sent (OpenEngine.h has the messages).
//
// No interface code.

#pragma once

#include <JuceHeader.h>
#include <deque>
#include <vector>

#include "../Model/Roll.h"
#include "ConTimbreMapping.h"
#include "MidiMapping.h"
#include "MidiScheduler.h"
#include "OpenEngine.h"
#include "OscScheduler.h"
#include "Playing.h"
#include "PluginRack.h"
#include "Synth.h"

namespace maket
{

class Transport
{
public:
    /** `tag` marks this transport's commands in the send thread. */
    Transport (OscScheduler&, int tag);
    ~Transport();

    /** The roll to play (a copy is kept). Stops what plays. */
    void setRoll (const Roll&);
    /** Stage 4a: the roll after a change. As `setRoll`, but what sounds each voice is kept (when the voices are
        as many as before), and so is the place where the last play stopped. */
    void updateRoll (const Roll&);
    bool hasRoll() const                    { return rollSet; }
    double rollLength() const               { return length; }

    /** What sounds each voice (stage 2e). Without this every voice gets its default (`playing::defaultEngines`).
        Takes effect at the next play. */
    void setEngines (std::vector<playing::VoiceEngine> newEngines)     { engines = std::move (newEngines); preparedValid = false; }

    /** Stage 3f, "one project, one orchestra" (decided by Joost on 29 Nov 2026). With a list of voice names (the
        project's voices for the ePlayer) a conTimbre voice plays on the ePlayer voice at the place its NAME has in
        the list, not at the place the voice has in the roll. An empty list: by the place in the roll, as a roll
        outside any project plays. A conTimbre voice whose name the list lacks does not play; `unknownVoices` names
        them after a play. */
    void setVoiceTable (const juce::StringArray& names)
    {
        if (names == voiceTable) return;
        voiceTable = names;
        preparedValid = false;
    }
    const juce::StringArray& unknownVoices() const          { return unknown; }
    /** Stage 7a: the levels of the project's instruments that sound inside Maket (SurfaceNotes.h). */
    /** Stage 7e: the conTimbre instruments of the project whose notes are addressed by pitch (their names in the list). */
    void setVoicesByPitch (const juce::StringArray& names)
    {
        if (names == voicesByPitch) return;
        voicesByPitch = names;
        preparedValid = false;
    }
    void setInstrumentLevels (const InstrumentLevels& levels)
    {
        if (levels == instrumentLevels) return;
        instrumentLevels = levels;
        preparedValid = false;
    }
    const std::vector<playing::VoiceEngine>& getEngines() const        { return engines; }

    /** Stage 8d. Where MIDI messages go (null: nowhere), and the port and channel of the project's instruments on
        VSTi/MIDI by name. A roll whose voices carry their destination already (the build surface's) needs no list. */
    void setMidiOut (MidiScheduler* out)    { midiOut = out; }
    /** Stage 8a. The rack of plugins inside Maket (null: none). A destination that is a plugin port
        (`midi::pluginPort`) goes there, with the delay of Maket's own sound (`setSynthOffset`), in place of a MIDI port. */
    void setPlugins (PluginRack* rack)      { plugins = rack; }
    void setMidiDestinations (const midi::Destinations& destinations)
    {
        if (destinations == midiDestinations) return;
        midiDestinations = destinations;
        preparedValid = false;
    }
    /** Stage 15c. Where the project's instruments on the open engine go, by name. A roll whose voices carry their
        address already (the build surface's) needs no list. */
    void setOpenDestinations (const openEngine::Destinations& destinations)
    {
        if (destinations == openDestinations) return;
        openDestinations = destinations;
        preparedValid = false;
    }
    /** Stage 15d. The project's instruments on the open engine, whatever plays: the places of those that follow the
        transport are told of play, the loop, the playhead, the markers, the end and Stop, and on Stop every one of
        them is told to end its notes. (The build surface, whose roll carries its addresses, gives them here too.) */
    void setOpenFollowers (const openEngine::Destinations& all)     { openAll = all; followers = openEngine::followersOf (all); }
    /** Stage 15d. Something else plays along up to this place in ms (the sounds of the build surface): a play is not
        refused for want of notes when a patch follows, the playhead's place is told up to there, and the end comes
        there. 0: nothing. */
    void setRunsTo (double ms)              { runsTo = std::max (0.0, ms); }
    /** How many messages about the transport and how many values of streams the last play has handed over so far, and
        how many times further apart than asked the values of a stream lie (1: as asked). */
    int numFollowMessages() const           { return followMessages; }
    int numStreamValues() const             { return streamValues; }
    double streamsWidenedBy() const         { return widenedBy; }
    /** After a play: the voices on the open engine that did not play because their instrument has no address. */
    const juce::StringArray& voicesWithoutAddress() const   { return withoutAddress; }
    /** How many notes the last play has handed over for the open engine so far, and how many it left out because
        their message would not fit in one packet. */
    int numOpenNotes() const                { return openNotes; }
    int numNotesTooLarge() const            { return notesTooLarge; }
    /** After a play: the VSTi/MIDI voices that did not play because their instrument has no port. */
    const juce::StringArray& voicesWithoutPort() const      { return withoutPort; }
    /** Milliseconds between two values of a controller along a curve. */
    void setControllerStep (double ms)      { if (! juce::approximatelyEqual (ms, controllerStep)) { controllerStep = ms; preparedValid = false; } }
    /** How many MIDI messages the last play has handed over so far. */
    int numMidiMessages() const             { return midiMessages; }

    /** Where the synth's notes go (null: nowhere), and by how many ms they are moved against the ePlayer's
        commands (positive: later). */
    void setSynth (NoteSink* sink)          { synth = sink; }
    void setSynthOffset (double ms)         { synthOffset = ms; }
    /** Stage 4e.8: milliseconds between two gains along a piece of a conTimbre gain curve (slot 3); 0: the points alone. */
    void setGainStep (double ms)            { if (! juce::approximatelyEqual (ms, gainStep)) { gainStep = ms; preparedValid = false; } }

    /** The loop: from `start` to `end` (ms), and whether play goes round it. Takes effect at the next play. */
    void setLoop (double start, double end);
    void setLoopOn (bool shouldLoop)        { loopOn = shouldLoop; }
    bool isLoopOn() const                   { return loopOn; }
    double loopStart() const                { return loopFrom; }
    double loopEnd() const                  { return loopTo; }
    bool hasLoop() const                    { return loopTo - loopFrom >= shortestLoop; }

    /** Plays from `from` (ms). The standard pitch is sent first. False, with the reason, when nothing can play. */
    bool play (double from, double standardPitch, juce::String& problem);

    /** Stops: forgets what waits and ends every note that sounds. */
    void stop();

    /** To be called a few times a second while playing: hands the next passes of a loop to the send thread,
        and notices the end of the roll. */
    void service();

    bool isPlaying() const                  { return playing; }

    /** Where the sound is now, in ms of the roll; when not playing, where play last began. */
    double position() const;

    double startedFrom() const              { return started; }
    /** The moment on OscScheduler's clock at which the last play's first place is due (stage 3e: the build
        surface starts its sound for the same moment). */
    double clockStartOfPlay() const         { return playClockStart; }
    double stoppedAt() const                { return stopped; }     // where the sound was at the last stop (the end, after a run to the end)

    /** How many commands the last play has handed over so far. */
    int numCommands() const                 { return commands; }

    static constexpr double leadTime = 120.0;       // from the call to the first note, ms
    static constexpr double shortestLoop = 50.0;    // ms
    static constexpr double ahead = 4000.0;         // how far ahead of the sound a loop's passes are handed over, ms

    // --- The reckoning, apart from the clock: for the console checks ---

    /** One pass: the part of the roll from `rollFrom` to `rollTo`, its first moment due at `clockStart`. */
    struct Pass
    {
        double rollFrom = 0.0, rollTo = 0.0;
        double clockStart = 0.0;
        std::vector<contimbre::TimedMessage> messages;     // for the ePlayer; times of the roll
        std::vector<SynthNote> synthNotes;                  // for the synth; times of the roll
        std::vector<midi::TimedMidi> midi;                  // stage 8d, for the MIDI ports; times of the roll
        std::vector<openEngine::TimedNote> open;            // stage 15c, for the open engine; times of the roll
        int tooLarge = 0;                                   //            notes left out: their message would not fit in one packet
        std::vector<openEngine::TimedNote> openValues;      // stage 15d: the values of the streams; times of the roll
        double widenedBy = 1.0;                             //            how many times further apart than asked they lie
        std::vector<Marker> markers;                        //            the markers that lie in the pass
        bool first = true;                                  //            the pass a play begins with
        int firstNumber = 1, numbers = 0;
    };

    /** A pass's synth notes with their times on the clock, as they are handed to the synth. */
    static std::vector<SynthNote> onClock (const Pass&, double offsetMs);

    /** Where in the roll the sound is at `clock`, given the passes handed over (in order). */
    static double positionAt (const std::deque<Pass>& passes, double clock);

    /** The pass that follows `previous` (or the first, when `previous` is null) for a play from `from`. */
    Pass nextPass (const Pass* previous, double from, double clockStart) const;

private:
    void schedule (const Pass&);

    OscScheduler& scheduler;
    const int tag;
    Roll roll;
    std::vector<playing::VoiceEngine> engines;
    mutable playing::Prepared prepared;         // the roll split by engine, made at the first pass after a change
    double gainStep = 0.0;
    mutable bool preparedValid = false;
    juce::StringArray voiceTable;
    InstrumentLevels instrumentLevels;
    juce::StringArray voicesByPitch;
    mutable juce::StringArray unknown;
    MidiScheduler* midiOut = nullptr;                   // stage 8d
    PluginRack* plugins = nullptr;                      // stage 8a
    void sendMidiNow (const midi::TimedMidi&);          // to its port, or to the rack
    midi::Destinations midiDestinations;
    mutable std::vector<midi::PlayNote> midiNotes;      // the roll's MIDI notes, made with `prepared`
    mutable std::vector<midi::TimedMidi> midiSetup;     // stage 8b.1: what every pass begins with
    mutable juce::StringArray withoutPort;
    openEngine::Destinations openDestinations;          // stage 15c
    mutable juce::StringArray withoutAddress;
    int openNotes = 0, notesTooLarge = 0;
    openEngine::Destinations openAll;                   // stage 15d
    std::vector<openEngine::Follower> followers;
    double runsTo = 0.0;
    int followMessages = 0, streamValues = 0;
    double widenedBy = 1.0;
    double wholeLength() const                          { return std::max (length, runsTo); }
    double controllerStep = 10.0;
    int midiMessages = 0;
    NoteSink* synth = nullptr;
    double synthOffset = 0.0;
    bool rollSet = false;
    double length = 0.0;
    double loopFrom = 0.0, loopTo = 0.0;
    bool loopOn = false;

    bool playing = false, looping = false;
    std::deque<Pass> passes;
    double started = 0.0, stopped = 0.0, playClockStart = 0.0;
    double endClock = 0.0;      // without a loop: when the last command is due
    int commands = 0;

    JUCE_DECLARE_NON_COPYABLE (Transport)
};

} // namespace maket
