// ScriptDesk.h — stage 9f.1: what the page that runs a script and the script
// window tell each other. There is one script window for the whole app and a
// page for every open snippet; neither knows the other, both know this desk.
//
// The page writes to the console through it (kept until a window shows it),
// asks it for the text the window holds of a script, and says when a script
// runs. The window is opened through it.

#pragma once

#include <JuceHeader.h>
#include <functional>
#include <vector>

namespace scriptdesk
{

enum class Line { plain, heading, posted, value, problem };

struct Desk
{
    /** The script window is wanted in front (set by the main component). */
    std::function<void()> show;
    /** The window's console (set by the window while it lives). */
    std::function<void (const juce::String&, Line)> console;
    /** The text the window holds of that script, saved or not (set by the window). False when it holds another. */
    std::function<bool (const juce::String& name, juce::String& source)> textOf;
    /** A script runs, or ended (set by the window: its Stop button). */
    std::function<void (bool running)> running;
    /** The line of the script an error names (set by the window). */
    std::function<void (int line)> errorAt;
    /** Stop the script that runs (set by the page that runs one, emptied when it ended). */
    std::function<void()> stop;

    /** The saved scripts by their names, as last read from the folder (the Edition panel lists them). */
    juce::StringArray saved;

    void say (const juce::String& text, Line kind = Line::plain)
    {
        if (console) { console (text, kind); return; }
        if (waiting.size() >= 400) waiting.erase (waiting.begin());
        waiting.push_back ({ text, kind });
    }

    /** What was said while no window was there to show it. */
    std::vector<std::pair<juce::String, Line>> waiting;
};

inline Desk& desk()
{
    static Desk one;
    return one;
}

} // namespace scriptdesk
