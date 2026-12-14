// PluginHost.h — the plugins of the open project's instruments, inside Maket (stage 8a).
//
// For every instrument of the project that has a plugin, the host loads the
// plugin, gives it its kept settings, and puts it in the rack
// (Engine/PluginRack), where it gets its notes and gives its sound. It shows
// a plugin's own window, and writes a plugin's settings to the project.
//
// The failsafes that running a plugin inside Maket allows (Joost, 13 Dec
// 2026) are here and in Model/PluginGuard:
//
//   - plugins are loaded one at a time, and before each one a note of which
//     is written to disk. If Maket goes down while loading, the next start
//     names the plugin and leaves it switched off for that instrument until
//     the user asks for it again;
//   - a project can be held: opened without its plugins, until the user
//     says "load them";
//   - a plugin's settings are written when its window closes, before every
//     play and when the project closes, so a crash costs no settings.
//
// What it cannot do: when a plugin crashes while it plays or while its
// window is used, Maket goes down with it. (Running plugins apart from
// Maket is kept possible by the rack's doorway, and is not built.)

#pragma once

#include <JuceHeader.h>
#include <map>
#include <deque>
#include <memory>
#include <vector>

#include "../Engine/PluginRack.h"
#include "../Model/PluginGuard.h"
#include "../Model/Project.h"
#include "PluginCatalogue.h"

class PluginHost
{
public:
    PluginHost (PluginCatalogue&, maket::PluginRack&, maket::PluginGuard&);
    ~PluginHost();

    /** Brings the rack to what the project's instruments ask for (null: no project). Cheap when nothing changed. */
    void sync (maket::Project* project);

    /** The coming project is opened without its plugins (asked once, before `sync` sees the project). */
    void holdNextProject (bool hold = true)         { holdNext = hold; }
    /** The folder of the project the host looks after ("" when none). */
    const juce::String& folder() const              { return projectFolder; }
    bool isHeld() const                             { return held; }
    /** "Load them": the held project's plugins are loaded after all. */
    void release (maket::Project* project);

    enum class State { none, waiting, loading, loaded, notThere, failed, switchedOff, held };
    struct Status
    {
        State state = State::none;
        juce::String words;         // for the page: "loading", "not on this computer", ...
        bool hasWindow = false;
    };
    Status statusOf (const juce::String& instrument) const;
    bool anyLoading() const;

    /** The plugin's own window, opened or brought to the front. */
    void showWindow (const juce::String& instrument);

    /** Stage 8c.3. The dials of an instrument's plugin that a curve can turn: the plugin's own name for each, and the
        name it shows. Empty while the plugin is not loaded. */
    std::vector<std::pair<juce::String, juce::String>> dialsOf (const juce::String& instrument) const;
    /** Starts (or ends) listening for a dial that is turned in the plugin's window; `takeTurnedDial` gives the one
        that was turned, once, with an empty first name while there was none. */
    void listenForDial (const juce::String& instrument, bool on);
    std::pair<juce::String, juce::String> takeTurnedDial (const juce::String& instrument);
    /** A plugin that was switched off after a crash, or that failed, is tried again. */
    void tryAgain (maket::Project* project, const juce::String& instrument);
    /** An instrument got another name: its plugin stays as it is. To be called before the next `sync`. */
    void instrumentRenamed (const juce::String& was, const juce::String& now);

    /** Writes the settings of the loaded plugins to the project: those that changed, or all. */
    void saveSettings (bool all = false);

    /** Called when a plugin was loaded or let go, or a status changed. */
    std::function<void()> onChanged;

private:
    class Hosted;
    class Window;
    struct Item
    {
        juce::String instrument, description, pluginName;
        juce::File stateFile;
        State state = State::waiting;
        juce::String problem;
        std::shared_ptr<Hosted> hosted;
        std::unique_ptr<Window> window;
        bool windowSinceSave = false;
        double level = 0.0;         // dB
    };

    Item* find (const juce::String& instrument);
    const Item* find (const juce::String& instrument) const;
    void unload (Item&, bool save);
    void unloadAll (bool save);
    void loadNext();
    void loaded (const juce::String& instrument, const juce::String& description, int generationThen,
                 std::unique_ptr<juce::AudioPluginInstance>, const juce::String& error);
    void save (Item&);
    void closeWindow (Item*);
    void noteWindows();
    void changed()                                  { if (onChanged) onChanged(); }

    PluginCatalogue& catalogue;
    maket::PluginRack& rack;
    maket::PluginGuard& guard;
    juce::String projectFolder;
    std::vector<std::unique_ptr<Item>> items;
    std::deque<juce::String> pending;       // instruments whose plugin waits to be loaded
    bool busy = false, held = false, holdNext = false;
    int generation = 0;                     // counted up when the project changes: a plugin that arrives late is let go
    std::shared_ptr<bool> alive = std::make_shared<bool> (true);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginHost)
};
