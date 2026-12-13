// PluginGuard.h — what Maket writes down so that a plugin that brings it down is known at the next start (stage 8a).
//
// A plugin inside Maket is somebody else's program in Maket's own memory: when it crashes, Maket goes with it, and
// nothing can be done at that moment. What can be done is to have written down, just before each risky thing, what
// was about to happen. The notes are small files in one folder (in the app: beside the preferences), written at
// once, so that they are on disk whatever happens next:
//
//   - "running": written when Maket starts, taken away when it quits in the ordinary way. Found at a start, it
//     says that the last run ended unexpectedly.
//   - "loading": written before a plugin is loaded for an instrument of a project, taken away when the plugin is
//     in and has its settings. Found at a start, it names the plugin that Maket was loading when it went down.
//   - "windows": the plugin windows that are open, rewritten when one opens or closes.
//   - "switched off": the instruments whose plugin is not to be loaded until the user says so again, by project.
//     An instrument gets on this list when Maket went down while loading its plugin.
//
// No interface code: the checks run it in a folder of their own.

#pragma once

#include <JuceHeader.h>
#include <vector>

namespace maket
{

class PluginGuard
{
public:
    explicit PluginGuard (const juce::File& folderToUse) : folder (folderToUse) {}

    /** One plugin of one instrument of one project. */
    struct Entry
    {
        juce::String project;       // the project folder's full path
        juce::String instrument, plugin;
        bool operator== (const Entry& o) const  { return project == o.project && instrument == o.instrument && plugin == o.plugin; }
    };

    /** What a start finds of the run before. */
    struct LastRun
    {
        bool unexpected = false;            // Maket did not quit in the ordinary way
        bool wasLoading = false;            // it went down while loading `loading`
        Entry loading;
        std::vector<Entry> windows;         // the plugin windows that were open
        juce::String project;               // the project that was open ("" when none)
    };

    /** To be called once when Maket starts: tells how the last run ended, switches off the instrument whose plugin
        was being loaded when it went down, and marks this run as running. */
    LastRun beginRun();
    /** Maket quits in the ordinary way. */
    void endRun();

    /** The project that is open (empty: none), so that a later start can offer it again. */
    void noteProject (const juce::String& projectFolder);

    void beginLoading (const Entry&);
    void endLoading();
    void noteWindows (const std::vector<Entry>& open);

    bool isSwitchedOff (const juce::String& projectFolder, const juce::String& instrument) const;
    void switchOff (const Entry&);
    /** The user wants it tried again. */
    void switchOn (const juce::String& projectFolder, const juce::String& instrument);
    std::vector<Entry> switchedOff() const;

private:
    juce::File file (const char* name) const    { return folder.getChildFile (name); }
    static juce::var toVar (const Entry&);
    static Entry fromVar (const juce::var&);
    static std::vector<Entry> readList (const juce::File&);
    static void writeList (const juce::File&, const std::vector<Entry>&);

    juce::File folder;
};

} // namespace maket
