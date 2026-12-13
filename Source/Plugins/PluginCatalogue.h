// PluginCatalogue.h — the instrument plugins this computer has (stage 8a).
//
// Maket looks for plugins when asked to, not at every start, and keeps what
// it found beside the preferences. Looking at a plugin means letting its
// code run for a moment, and that is where plugins crash most. So every
// plugin is looked at in a helper: Maket's own program started a second
// time with a few words on its command line, which looks at that one
// plugin, writes down what it is and ends. A plugin that brings the helper
// down, or keeps it busy too long, never touches Maket; it is left out,
// with the reason, and is not looked at again until asked.
//
// The plugin formats are JUCE's: Audio Units and VST3 on a Mac, VST3
// elsewhere.

#pragma once

#include <JuceHeader.h>
#include <atomic>
#include <map>

class PluginCatalogue : private juce::Thread,
                        private juce::AsyncUpdater
{
public:
    /** `folder`: where the list and the left-out plugins are kept (the folder of the preferences). */
    explicit PluginCatalogue (const juce::File& folder);
    ~PluginCatalogue() override;

    juce::AudioPluginFormatManager& formats()               { return formatManager; }

    /** The instruments found, by maker and name. */
    juce::Array<juce::PluginDescription> instruments() const;
    /** A description from the text a project keeps (`describe`); false when the text is not one. */
    static bool fromText (const juce::String& text, juce::PluginDescription&);
    static juce::String describe (const juce::PluginDescription&);
    /** Whether the plugin of a description is on this computer (it is not loaded for this). */
    bool isThere (const juce::PluginDescription&) const;

    // --- Looking ---

    /** Looks for plugins that are not in the list yet; with `alsoLeftOut` those that were left out are tried again. */
    void startLooking (bool alsoLeftOut);
    void stopLooking();
    bool isLooking() const                                  { return isThreadRunning(); }
    /** In words, while looking: "looking at 12 of 240: Kontakt 7". */
    juce::String progress() const;
    /** What the last look found new. */
    int numFoundLast() const                                { return foundLast.load(); }
    /** The plugins that were left out, each with its reason. */
    juce::StringArray leftOut() const;

    /** Called on the message thread when the list changed or the looking ended. */
    std::function<void()> onChanged;

    // --- The helper ---

    /** True when this command line asks Maket to be the helper. */
    static bool isHelperCommand (const juce::StringArray& commandLine);
    /** The helper's work: looks at one plugin and writes what it found. Calls `done` on the message thread when it has ended. */
    static void runHelper (const juce::StringArray& commandLine, std::function<void()> done);

private:
    void run() override;
    void handleAsyncUpdate() override;
    juce::File listFile() const                             { return folder.getChildFile ("plugins-found.xml"); }
    juce::File leftOutFile() const                          { return folder.getChildFile ("plugins-left-out.json"); }
    void saveList();
    void loadLeftOut();
    void saveLeftOut();
    /** Looks at one plugin in the helper. Empty: it went well; else the reason it is left out. */
    juce::String lookAt (juce::AudioPluginFormat&, const juce::String& identifier);

    juce::File folder;
    juce::AudioPluginFormatManager formatManager;
    juce::KnownPluginList known;
    mutable juce::CriticalSection lock;
    std::map<juce::String, juce::String> left;      // identifier -> the plugin's name and the reason
    juce::String current;
    std::atomic<int> done { 0 }, total { 0 }, foundLast { 0 };
    bool retryLeftOut = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginCatalogue)
};
