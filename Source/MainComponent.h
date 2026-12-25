// MainComponent.h — everything inside Maket's main window.
//
// The row of tabs (Library and edition, Build surface, and, until stage 14a, Render;
// Utilities), a page for each, and the inspector on the right. A tab comes
// in front by a click or by Cmd-1 to Cmd-4 (also in the View menu). Three
// pages are still empty; the Utilities tab holds the preferences page.
// The list on the left of a tab and the inspector can be hidden and shown
// (buttons in the tab row, View menu, Cmd-Alt-L and Cmd-Alt-I).
// The settings are read here when Maket starts.

#pragma once

#include <JuceHeader.h>
#include <array>
#include <memory>

#include "UI/Theme.h"
#include "UI/Tabs.h"
#include "UI/TabBar.h"
#include "UI/EmptyPage.h"
#include "UI/Inspector.h"
#include "UI/UtilitiesPage.h"
#include "UI/EditionPage.h"
#include "UI/LibraryPage.h"
#include "UI/ScriptWindow.h"
#include "UI/HelpWindow.h"
#include "UI/SurfacePage.h"
#include "Engine/OscScheduler.h"
#include "Engine/Synth.h"
#include "Engine/Soundfont.h"
#include "Audio/AudioOutput.h"
#include "Audio/MidiPorts.h"
#include "Engine/MidiScheduler.h"
#include "Engine/PluginRack.h"
#include "Model/PluginGuard.h"
#include "Plugins/PluginCatalogue.h"
#include "Plugins/PluginHost.h"
#include "UI/KeepAwake.h"
#include "Model/Bindings.h"
#include "Model/Settings.h"
#include "Model/WindowState.h"
#include "UI/PanelEdge.h"

class MainComponent : public juce::Component,
                      public juce::ApplicationCommandTarget,
                      public juce::MenuBarModel
{
public:
    MainComponent();
    ~MainComponent() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    // One command per tab, in the order of Tabs::Index.
    enum CommandIDs
    {
        cmdShowTab = 0x3000,        // cmdShowTab + Tabs::Index
        cmdToggleList = 0x3010,
        cmdToggleInspector,
        cmdOpen = 0x3020,
        cmdZoomAcrossIn, cmdZoomAcrossOut, cmdZoomDownIn, cmdZoomDownOut, cmdZoomToFit, cmdDrawingTimes,
        cmdPlayStop = 0x3030,       // stage 2d: the transport of the roll
        cmdPlayPrescheduled, cmdPlayOn, cmdToggleLoop, cmdToStart,
        cmdToggleAudio = 0x3040,    // stage 3a
        cmdNewProject = 0x3050, cmdOpenProject, cmdCloseProject, cmdImportRolls, cmdProjectPitch, cmdCloseTab,    // stage 3b
        cmdUndo = 0x3060, cmdRedo, cmdDeleteBlock, cmdDuplicateBlock, cmdAddTrack, cmdProjectVoices, cmdBackToSurface,
        cmdProportionStrip = 0x3068, cmdMarkAtPlayhead, cmdStripNotes,   // stages 13a, 13a.2
        cmdCutAtPlayhead = 0x306b, cmdSwapBlocks,                         // stage 13b: on the build surface
        cmdGroupBlocks = 0x306d, cmdUngroupBlocks, cmdLevelUp,            // stage 13d: containers (0x306f is the last before 0x3070)
        cmdGoInside = 0x30D0,           // (0x30D0 to 0x30FF are free)
        cmdKeepInLibrary, cmdMakeUnique,                                    // stage 13e: a container kept in the library, and broken off again
        cmdRender,                                                          // stage 14a: the surface written out as a snippet of notes
        cmdRenderAgain,                                                     // stage 14b: a part of a render made anew from the surface
        cmdSaveProjectAs, cmdSaveProjectCopy,                               // stage 15b: the project copied under a new name
        cmdSearchList, cmdHelp, cmdAbout,                                   // stage 15f: the list searched, Help and About
                                       // stage 3d
        cmdExportRoll = 0x3070, cmdSelectAll, cmdSelectRight, cmdSelectLeft, cmdSelectUp, cmdSelectDown,                                               // stage 4a
        cmdLock, cmdMute, cmdSolo, cmdSoundSelection, cmdPlaySelection, cmdInspect,
        cmdDeleteSelection = 0x3080, cmdSnapPitch,                                                                                                     // stage 4b
        cmdLinearEdit = 0x3084,             // stage 4c.2: entry note by note
        cmdCut = 0x3085, cmdCopy, cmdPaste, cmdPasteInPlace, cmdPasteReplace, cmdAlign, cmdDistribute, cmdLegato, cmdRippleDelete,     // stage 4d.1
        cmdAlignMerge = 0x308E, cmdGroup = 0x308F,      // stage 4d.2
        cmdNewSnippet = 0x30C0, cmdEnginesFromChannels, cmdApplyTable,      // stage 4e.1
        cmdSlotOpen = 0x3100,           // stage 4e.3: + the slot's number, 1 to 30
        cmdSlotNext = 0x3120, cmdSlotPrevious,
        cmdSlotCopyAll = 0x3124, cmdSlotPasteKeeping,     // stage 4e.5
        cmdEditDynamics = 0x3128, cmdEditLyrics,          // stage 4e.6
        cmdDynamicsToVelocities = 0x312C, cmdDynamicsToLevelCurve,       // stage 4e.7
        cmdEditionPanel = 0x3140, cmdEditionAgain,                       // stage 9a
        cmdEditionAgainNewSeed = 0x3144,                                 // stage 9d.1
        cmdScriptWindow = 0x3146,                                        // stage 9f.1
        cmdExportMidi = 0x3148,                                          // stage 10a
        cmdExportOpenMusic = 0x3149, cmdExportSpear = 0x314a,            // stage 10b and 10c
        cmdExportShelf = 0x314b,                                         // stage 10d
        cmdQuantize = 0x314c,                                            // stage 11b
        cmdEngravedPreview = 0x314d,                                     // stage 11d
        cmdMusicalTime = 0x314e, cmdRebar = 0x314f,                      // stage 11e
        cmdSnapToBeats = 0x3142, cmdLinearOriginal = 0x3143,
        cmdEdition = 0x3150,            // stage 9a: + the command's place in maket::edition::commands()
        cmdNoteKey = 0x3090                 // stage 4c.1: one command for every EditionPage::NoteKey, in their order (28 of them)
    };

    /** Stage 4a: the names of the rolls from outside any project whose changes were not exported (asked before Maket quits). */
    juce::StringArray unexportedRolls() const       { return library != nullptr ? library->unexportedRolls() : juce::StringArray(); }

    /** Audio on: Maket's audio output is open. Off: it is closed and Maket makes no sound of its own and spends no
        time on it; conTimbre over OSC is not touched. Returns what went wrong when turning on, or nothing. */
    juce::String setAudioOn (bool shouldBeOn);
    bool isAudioOn() const              { return audioOutput.isOpen(); }

    /** The window's place and size as last left (for the window that holds this), and the way to keep it. */
    juce::String storedWindowBounds() const             { return windowState.windowBounds(); }
    void storeWindowBounds (const juce::String& b)      { windowState.setWindowBounds (b); windowState.save(); }

    /** Opens a bach.roll text file in the tab Library and edition. */
    bool openRollFile (const juce::File&);
    /** Several at once: a project's folder first if there is one, then rolls (into the open project's library, or shown by themselves). */
    void openFiles (const juce::Array<juce::File>&);

    /** Hides or shows the list on the left of the tabs that have one. */
    void setListShown (bool shouldShow);

    /** Hides or shows the inspector. */
    void setInspectorShown (bool shouldShow);

    /** Brings a tab in front (one of Tabs::Index). */
    void showTab (int index);
    int  currentTab() const            { return tabBar.getCurrent(); }

    juce::ApplicationCommandTarget* getNextCommandTarget() override   { return nullptr; }
    void getAllCommands (juce::Array<juce::CommandID>&) override;
    void getCommandInfo (juce::CommandID, juce::ApplicationCommandInfo&) override;
    bool perform (const InvocationInfo&) override;

    juce::StringArray getMenuBarNames() override;
    juce::PopupMenu getMenuForIndex (int menuIndex, const juce::String& menuName) override;
    void menuItemSelected (int menuItemID, int topLevelMenuIndex) override;

private:
    /** True when the tab in front has a list on its left. */
    bool currentTabHasList() const      { return tabBar.getCurrent() == Tabs::utilities
                                                 || (tabBar.getCurrent() == Tabs::library && library != nullptr && library->hasList())
                                                 || (tabBar.getCurrent() == Tabs::buildSurface && surface != nullptr && surface->hasList()); }
    /** The editor of the snippet in front in the Library and edition tab; null when none is open. */
    EditionPage* editor() const         { return library != nullptr ? library->front() : nullptr; }

    /** Brings the two panel buttons in line with what shows. */
    void updatePanelButtons();

    /** Shows a setting in the inspector. */
    void showSetting (const maket::SettingInfo&);

    Theme::LookAndFeel lookAndFeel;
    juce::TooltipWindow tooltips { this };
    juce::ApplicationCommandManager commandManager;

    /** The widths of the list and the inspector, as kept. */
    void applyPanelWidths();

    maket::Settings settings { maket::Settings::defaultFile() };
    /** Stage 4c.2: writes every key press that comes up to the window into the key log (UI/KeyLog.h); takes none. */
    struct KeyLogger : public juce::KeyListener
    {
        bool keyPressed (const juce::KeyPress&, juce::Component*) override;
    };
    KeyLogger keyLogger;
    maket::Bindings bindings { maket::Bindings::defaultFile() };       // stage 4a: the keys and mouse gestures, as changed in the preferences
    /** The keys were changed: the menus, the key presses and the tooltips follow. */
    void keysChanged();
    /** Gives a command the key it has in `bindings`. */
    void addKey (juce::ApplicationCommandInfo&, const char* bindingId) const;
    /** Stage 4c.2: a command in a menu of the menu bar. The keys on notes (arrows, the control key) are not handed
        to the Mac's menu bar as the item's key: Maket takes those key presses itself, and the item names its key. */
    void addToMenu (juce::PopupMenu&, juce::CommandID);
    maket::WindowState windowState { maket::WindowState::defaultFile() };
    maket::OscScheduler oscScheduler;           // sends OSC messages at their time, on a thread of its own
    MidiPorts midiPorts;                        // stage 8d: the MIDI ports, Maket's own and the Mac's; before the thread that sends to them
    maket::MidiScheduler midiScheduler;         // sends MIDI messages at their time, on a thread of its own
    /** Opens or makes the ports the open project's instruments on VSTi/MIDI go to. */
    void refreshMidiPorts();

    // Stage 8a: instrument plugins inside Maket.
    maket::PluginGuard pluginGuard { maket::Settings::defaultFile().getParentDirectory() };     // the notes that name a plugin after a crash
    maket::PluginRack pluginRack;               // gives the plugins their notes and mixes their sound; before the audio output
    PluginCatalogue pluginCatalogue { maket::Settings::defaultFile().getParentDirectory() };    // the plugins this computer has
    PluginHost pluginHost { pluginCatalogue, pluginRack, pluginGuard };                         // those of the open project
    /** Brings the loaded plugins to what the open project's instruments ask for. */
    void refreshPlugins();
    /** Maket did not quit in the ordinary way the last time: says what is known and asks before the project is opened again. */
    void askAfterUnexpectedClose (const maket::PluginGuard::LastRun&);
    maket::SoundPlayer soundPlayer;     // plays one sound file at a time (stage 3c); before the pages
    maket::SurfaceEngine surfaceEngine; // plays the build surface (stage 3d); before the pages
    maket::SoundfontPlayer soundfonts;  // plays the soundfont voices (stage 4g.2); before the synth, which passes their notes on
    maket::Synth synth;                 // Maket's own sound (stage 2e); before the pages, which use it
    AudioOutput audioOutput { synth };
    // Stage 9f.1: the one script window of the app (made when it is first asked for).
    std::unique_ptr<ScriptWindow> scriptWindow;
    void showScriptWindow();
    // Stage 15f: the Help window and the window About Maket (each made when it is first asked for). The menu's
    // topics are plain items with these numbers, counted from the first written topic.
    std::unique_ptr<HelpWindow> helpWindow;
    std::unique_ptr<AboutWindow> aboutWindow;
    juce::PopupMenu appleMenuExtra;
    enum { helpTopicItem = 0x7e00 };
    void showHelp (const juce::String& topicId = {});
    void showAbout();
    /** True when Maket found no settings on this Mac at its start: it then says what there is to set. */
    bool newOnThisMac = false;
    bool scriptWindowHasKeys() const;
    KeepAwake keepAwake { oscScheduler, &midiScheduler };       // tells macOS not to slow Maket down while messages wait
    UtilitiesPage* utilities = nullptr;         // owned by `pages`
    LibraryPage* library = nullptr;             // owned by `pages`
    SurfacePage* surface = nullptr;             // owned by `pages`
    bool cameFromSurface = false;               // a snippet was opened from a block of the build surface: Escape goes back there
    /** True when the build surface is in front and a project is open. */
    bool surfaceInFront() const         { return surface != nullptr && tabBar.getCurrent() == Tabs::buildSurface && surface->hasProject(); }
    bool listShown = true;
    bool inspectorShown = true;

    TabBar tabBar;
    std::array<std::unique_ptr<juce::Component>, Tabs::count> pages;
    Inspector inspector;
    PanelEdge listEdge, inspectorEdge;          // dragged to change a panel's width
    int widthAtDragStart = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
