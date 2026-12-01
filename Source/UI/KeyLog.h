// KeyLog.h — what the keyboard sent lately, and which command ran for it (stage 4c.2).
//
// On the Mac a key can reach a command along two ways: Maket's own handling
// of the key press, or the menu bar, which has its own ideas about which
// item a key belongs to and about keys that are held down. When a key does
// something else than its row on the page "Keys and mouse" says, this list
// shows which way it went: the last 200 lines, kept only while Maket runs,
// copied from that page with one button.

#pragma once

#include <JuceHeader.h>

namespace keylog
{

inline juce::StringArray& lines()
{
    static juce::StringArray kept;
    return kept;
}

inline void add (const juce::String& what)
{
    const auto now = juce::Time::getCurrentTime();
    auto& kept = lines();
    kept.add (now.formatted ("%H:%M:%S.") + juce::String (now.getMilliseconds()).paddedLeft ('0', 3) + "  " + what);
    while (kept.size() > 200) kept.remove (0);
}

inline juce::String text()
{
    return lines().isEmpty() ? juce::String ("No key has come in yet.") : lines().joinIntoString ("\n");
}

} // namespace keylog
