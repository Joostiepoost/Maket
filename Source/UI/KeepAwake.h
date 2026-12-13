// KeepAwake.h — keeps macOS from slowing Maket down while it has messages
// to send.
//
// macOS "naps" an app that is not in front: its timers then fire late, by
// up to a tenth of a second. For Maket that means notes that leave late as
// soon as another app is used while a piece plays (measured on 22 Nov 2026:
// up to 99 ms, while typing in a browser). This tells the system that Maket
// is busy for as long as the send thread has messages waiting, and a few
// seconds beyond. See Source/Platform/BusyActivity.h for how.
//
// On other systems it does nothing.

#pragma once

#include <JuceHeader.h>

#include "../Engine/MidiScheduler.h"
#include "../Engine/OscScheduler.h"
#include "../Platform/BusyActivity.h"

class KeepAwake : private juce::Timer
{
public:
    /** `midiToWatch` (stage 8d): messages that wait for a MIDI port keep the Mac awake as well. */
    explicit KeepAwake (maket::OscScheduler& schedulerToWatch, maket::MidiScheduler* midiToWatch = nullptr) : scheduler (schedulerToWatch), midi (midiToWatch)
    {
        startTimer (200);
    }

    ~KeepAwake() override
    {
        stopTimer();
        release();
    }

private:
    void timerCallback() override
    {
        const auto now = juce::Time::getMillisecondCounter();

        if (scheduler.numWaiting() > 0 || (midi != nullptr && midi->numWaiting() > 0))
        {
            lastBusy = now;
            if (activity == nullptr) activity = maket::platform::beginBusyActivity();
        }
        else if (activity != nullptr && now - lastBusy > 5000)
        {
            release();
        }
    }

    void release()
    {
        maket::platform::endBusyActivity (activity);
        activity = nullptr;
    }

    maket::OscScheduler& scheduler;
    maket::MidiScheduler* midi = nullptr;
    void* activity = nullptr;       // from beginBusyActivity; null while not busy
    juce::uint32 lastBusy = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KeepAwake)
};
