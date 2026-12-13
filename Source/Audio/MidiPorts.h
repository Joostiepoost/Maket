// MidiPorts.h — the MIDI ports Maket's messages leave by (stage 8d).
//
// Two kinds, both named in a project by the port's name:
//
//   - Maket's own ports, "Maket 1" to "Maket 4": made by Maket when a
//     project asks for one, and kept until Maket quits. Other programs see
//     them among their MIDI inputs.
//   - ports of the Mac that exist already: an interface, the IAC driver's
//     buses, another program's virtual port.
//
// Ports are opened on the message thread (`ensure`); the MIDI send thread
// only looks one up and sends. A port that cannot be made or found is
// remembered with the reason, and tried again at the next `ensure`.
//
// Only the app has this; the console test program checks the messages
// themselves (Engine/MidiMapping).

#pragma once

#include <JuceHeader.h>
#include <map>
#include <memory>

#include "../Engine/MidiScheduler.h"

class MidiPorts : public maket::MidiSink
{
public:
    MidiPorts() = default;
    ~MidiPorts() override = default;

    /** The names of the MIDI outputs this computer has now, without Maket's own. */
    juce::StringArray existingPorts() const;

    /** Opens or makes every port of the list that is not open yet. Message thread. */
    void ensure (const juce::StringArray& portNames);

    /** Why a port is not open; empty when it is, or when nothing asked for it yet. */
    juce::String problemOf (const juce::String& port) const;
    bool isOpen (const juce::String& port) const;

    bool sendMidi (const juce::String& port, const juce::MidiMessage&) override;

private:
    mutable juce::CriticalSection lock;
    std::map<juce::String, std::unique_ptr<juce::MidiOutput>> open;
    std::map<juce::String, juce::String> problems;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MidiPorts)
};
