// MidiScheduler.h — sends MIDI messages at their time (stage 8d).
//
// As OscScheduler does for the ePlayer's commands: a message is given a time
// and a port; a thread of its own waits for that time and hands it to the
// sink, which owns the MIDI ports. Both threads read the same clock, so a
// MIDI message and an OSC command with the same time leave at the same
// moment.
//
// The sink is not part of this file: the app's is Source/Audio/MidiPorts,
// the checks use one that writes down what it gets.
//
// No interface code.

#pragma once

#include <JuceHeader.h>
#include <atomic>
#include <map>
#include <vector>

#include "MidiMapping.h"
#include "OscScheduler.h"

namespace maket
{

/** Where MIDI messages go once their time has come. Called on the send thread. */
class MidiSink
{
public:
    virtual ~MidiSink() = default;
    /** False when the port is not open. */
    virtual bool sendMidi (const juce::String& port, const juce::MidiMessage&) = 0;
};

class MidiScheduler : private juce::Thread
{
public:
    MidiScheduler();
    ~MidiScheduler() override;

    /** Where the messages go (null: nowhere, they are counted as refused). Set once, before anything plays. */
    void setSink (MidiSink* sinkToUse);

    /** The time now, in milliseconds: OscScheduler's clock. */
    static double now()                                     { return OscScheduler::now(); }

    /** Sends each message at its time (on the clock); a time that has passed means at once. Messages with the same
        time leave in the order they were given. `tag` marks whose they are, for `clear (tag)`. */
    void sendAt (const std::vector<midi::TimedMidi>& messages, int tag = 0);

    /** Sends a message now, from the thread that calls. For a stop, and for the last word when Maket quits. */
    void sendImmediately (const midi::TimedMidi& message);

    int numWaiting() const;
    void clear();
    void clear (int tag);

    /** How many messages left, and how many the sink did not take (its port is not open), since the last `resetCounts`. */
    int numSent() const                                     { return sent.load(); }
    int numRefused() const                                  { return refused.load(); }
    void resetCounts()                                      { sent = 0; refused = 0; }

private:
    struct Event
    {
        midi::TimedMidi midi;
        int tag = 0;
    };

    void run() override;
    void sendNow (const midi::TimedMidi&);

    mutable juce::CriticalSection lock;
    std::multimap<double, Event> waiting;
    juce::WaitableEvent wake;
    juce::CriticalSection sinkLock;
    MidiSink* sink = nullptr;
    std::atomic<int> sent { 0 }, refused { 0 };

    JUCE_DECLARE_NON_COPYABLE (MidiScheduler)
};

} // namespace maket
