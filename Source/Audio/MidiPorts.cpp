// MidiPorts.cpp — see MidiPorts.h.

#include "MidiPorts.h"

juce::StringArray MidiPorts::existingPorts() const
{
    juce::StringArray names;
    for (const auto& device : juce::MidiOutput::getAvailableDevices())
        if (device.name.isNotEmpty() && ! maket::midi::isOwnPort (device.name)) names.addIfNotAlreadyThere (device.name);
    return names;
}

void MidiPorts::ensure (const juce::StringArray& portNames)
{
    for (const auto& given : portNames)
    {
        const auto name = given.trim();
        if (name.isEmpty() || isOpen (name)) continue;

        std::unique_ptr<juce::MidiOutput> made;
        juce::String problem;
        if (maket::midi::isOwnPort (name))
        {
            made = juce::MidiOutput::createNewDevice (name);
            if (made == nullptr) problem = "the port could not be made";
        }
        else
        {
            for (const auto& device : juce::MidiOutput::getAvailableDevices())
                if (device.name == name) { made = juce::MidiOutput::openDevice (device.identifier); break; }
            if (made == nullptr) problem = "no such port here now";
        }

        const juce::ScopedLock sl (lock);
        if (made != nullptr) { open[name] = std::move (made); problems.erase (name); }
        else problems[name] = problem;
    }
}

bool MidiPorts::isOpen (const juce::String& port) const
{
    const juce::ScopedLock sl (lock);
    return open.find (port) != open.end();
}

juce::String MidiPorts::problemOf (const juce::String& port) const
{
    const juce::ScopedLock sl (lock);
    const auto found = problems.find (port);
    return found != problems.end() ? found->second : juce::String();
}

bool MidiPorts::sendMidi (const juce::String& port, const juce::MidiMessage& message)
{
    const juce::ScopedLock sl (lock);
    const auto found = open.find (port);
    if (found == open.end() || found->second == nullptr) return false;
    found->second->sendMessageNow (message);
    return true;
}
