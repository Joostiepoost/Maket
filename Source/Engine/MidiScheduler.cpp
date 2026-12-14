// MidiScheduler.cpp — see MidiScheduler.h.

#include "MidiScheduler.h"

#include <chrono>
#include <thread>

namespace maket
{

MidiScheduler::MidiScheduler() : juce::Thread ("Maket MIDI")
{
    // As the OSC thread: realtime where the system grants it, so that it is woken at the time it asked for.
    const bool realtime = startRealtimeThread (RealtimeOptions().withPriority (9)
                                                                .withPeriodMs (1.0)
                                                                .withProcessingTimeMs (0.1)
                                                                .withMaximumProcessingTimeMs (0.5));
    if (! realtime)
        startThread (Priority::highest);
}

MidiScheduler::~MidiScheduler()
{
    signalThreadShouldExit();
    wake.signal();
    stopThread (2000);
}

void MidiScheduler::setSink (MidiSink* sinkToUse)
{
    const juce::ScopedLock sl (sinkLock);
    sink = sinkToUse;
}

void MidiScheduler::sendAt (const std::vector<midi::TimedMidi>& messages, int tag)
{
    if (messages.empty()) return;
    {
        const juce::ScopedLock sl (lock);
        for (const auto& m : messages)
            waiting.insert (waiting.end(), { m.time, Event { m, tag } });      // the hint: most come in order of time
    }
    wake.signal();
}

void MidiScheduler::sendImmediately (const midi::TimedMidi& message)
{
    sendNow (message);
}

int MidiScheduler::numWaiting() const
{
    const juce::ScopedLock sl (lock);
    return (int) waiting.size();
}

void MidiScheduler::clear()
{
    const juce::ScopedLock sl (lock);
    waiting.clear();
}

void MidiScheduler::clear (int tag)
{
    const juce::ScopedLock sl (lock);
    for (auto it = waiting.begin(); it != waiting.end();)
        it = it->second.tag == tag ? waiting.erase (it) : std::next (it);
}

void MidiScheduler::sendNow (const midi::TimedMidi& m)
{
    if (m.isDial()) return;         // stage 8c.3: a MIDI port has no dials
    bool ok = false;
    {
        const juce::ScopedLock sl (sinkLock);
        ok = sink != nullptr && sink->sendMidi (m.port, m.message);
    }
    ++(ok ? sent : refused);
}

void MidiScheduler::run()
{
    while (! threadShouldExit())
    {
        double due = 0.0;
        bool any = false;
        {
            const juce::ScopedLock sl (lock);
            any = ! waiting.empty();
            if (any) due = waiting.begin()->first;
        }

        if (! any)
        {
            wake.wait (500.0);
            continue;
        }

        const double ahead = due - now();

        if (ahead > 1.0)
        {
            wake.wait (ahead - 0.8);        // a message given in the meantime wakes the thread, which then looks again
            continue;
        }

        if (ahead > 0.03)
        {
            std::this_thread::sleep_for (std::chrono::microseconds (ahead > 0.25 ? 100 : 20));
            continue;
        }

        midi::TimedMidi next;
        bool taken = false;
        {
            const juce::ScopedLock sl (lock);
            if (! waiting.empty() && waiting.begin()->first <= due)
            {
                next = waiting.begin()->second.midi;
                waiting.erase (waiting.begin());
                taken = true;
            }
        }
        if (taken) sendNow (next);
    }
}

} // namespace maket
