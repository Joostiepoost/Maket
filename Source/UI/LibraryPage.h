// LibraryPage.h — the page of the Library and edition tab (stage 3b).
//
// On the left the library of the open project: a list of its snippets, each
// with a miniature. In the rest: a row of tabs, one for every open snippet,
// and under it the editor of the one in front (an EditionPage each, with its
// own view, playhead and loop). When nothing is open: the start panel, with
// the projects opened last.
//
// Only one roll sounds at a time: a play in one tab stops the others first.
// A roll that plays goes on when another tab is brought to the front.

#pragma once

#include <JuceHeader.h>
#include <functional>
#include <map>
#include <memory>
#include <vector>

#include "EditionPage.h"
#include "SoundPage.h"
#include "../Model/Project.h"
#include "../Model/Settings.h"
#include "../Model/WindowState.h"
#include "../Notation/Miniature.h"

class LibraryPage : public juce::Component,
                    public juce::FileDragAndDropTarget
{
public:
    LibraryPage (maket::Settings&, maket::Bindings&, maket::WindowState&, maket::OscScheduler&, maket::Synth&, AudioOutput&, maket::SoundPlayer&);
    ~LibraryPage() override;

    // --- The project ---
    bool hasProject() const                 { return project.isOpen(); }
    /** Stage 7b: an instrument of the project got another name on the page Instruments: the open rolls are told. */
    void instrumentRenamed (const juce::String& was, maket::playing::VoiceEngine, const juce::String& now);
    const maket::Project& getProject() const { return project; }
    maket::Project& getProject()             { return project; }      // (stage 7a: the page "Instruments" changes its list)
    void newProject();                      // asks for a name, a sample rate and (stage 15b) the place
    /** Stage 15b: copies the whole project folder under a new name in a place of choice. `goOnInCopy`: "Save As"
        (the copy is opened, with the tabs that were open); else "Save a Copy" (the project in front stays). */
    void saveProjectAs (bool goOnInCopy);
    /** Called before a project is copied: whatever keeps something of the project in memory writes it now. */
    std::function<void()> onBeforeProjectCopy;
    /** Stage 15f: "Help" on the start panel was pressed. */
    std::function<void()> onHelp;
    /** Stage 15f: "About Maket" on the start panel was pressed. */
    std::function<void()> onAbout;
    /** Stage 15f: a line for the start panel (Maket says there that it is new on this Mac). */
    void sayOnStartPanel (const juce::String& text)     { setNotice (text, false); }
    /** A path as it is shown: the home folder as "~". */
    static juce::String shownPath (const juce::File&);
    void chooseProject();                   // the folder dialog
    bool openProject (const juce::File& folder);
    void closeProject();
    /** Stage 4g.2: reads the project's soundfonts (its folder Soundfonts) into the soundfont player; returns what could not be read. */
    juce::StringArray loadSoundfonts();
    /** "piano.sf2 Grand Piano" for every preset of the project's soundfonts. */
    juce::StringArray soundfontSounds() const;
    void chooseRollsToImport();
    void importFiles (const juce::Array<juce::File>&);
    /** Stage 4e.9: the import itself; the rolls come in by `choices` (nullptr: as they are). */
    void importFilesWith (const juce::Array<juce::File>&, const maket::transfer::ImportPlan* choices);
    void editStandardPitch();
    /** Stage 4e.1: asks for a name, a type and voices, makes the snippet and opens it. */
    void newSnippet();
    /** Stage 4e.1: the project's slot table; a slot added for the open type, or taken out again. */
    juce::Result addProjectSlot (int number, const juce::String& name, const juce::String& kind)   { return project.addSlot (number, name, kind); }
    juce::Result removeProjectSlot (int number)                                                    { return project.removeSlot (number); }
    juce::Result setProjectLevel (const juce::String& mark, int velocity)                          { return project.setLevel (mark, velocity); }
    juce::Result resetProjectLevels()                                                              { return project.resetLevels(); }

    // --- A single roll outside any project ---
    void chooseRoll();
    bool openLooseRoll (const juce::File&);
    /** Stage 10d: asks which note snippets go on a shelf for a bach.shelf in Max, then for the file, and writes it. */
    void exportShelf();

    // --- The editor in front: of a roll, or of a sound (stage 3c); null when it is of the other kind or nothing is open ---
    EditionPage* front() const;
    SoundPage* frontSound() const;
    bool hasRoll() const                    { return front() != nullptr && front()->hasRoll(); }
    bool isPlaying() const                  { return front() != nullptr && front()->isPlaying(); }
    bool anythingPlays() const;
    void closeFrontTab();

    // --- The list on the left ---
    bool hasList() const                    { return project.isOpen(); }
    /** Stage 15f: puts the keys in the search field of the list of snippets (which must show). */
    void searchList();
    void setListWidth (int);
    int getListWidth() const                { return listWidth; }
    void setListVisible (bool);

    /** Set by the main window; handed to every editor. */
    std::function<juce::String()> turnAudioOn;
    void audioChanged (bool isOn, const juce::String& trouble);
    void instrumentsChanged();      // stage 8b.1: tells the open rolls
    /** Stage 3d: a snippet was updated from its file, renamed or taken out; and: something in the library is about to play. */
    std::function<void (const juce::String& id)> onSnippetChanged;
    std::function<void()> onWillPlay;
    /** Stage 8d: the thread that sends MIDI; the pages of the project's rolls play their VSTi/MIDI voices through it. */
    void setMidiOut (maket::MidiScheduler* out)     { midiScheduler = out; }
    /** Stage 8a: the rack of plugins inside Maket. */
    void setPlugins (maket::PluginRack* rack)       { pluginRack = rack; }
    /** Why a MIDI port is not open (empty: it is). */
    std::function<juce::String (const juce::String& port)> midiPortProblem;
    void stopEverything()                   { stopAllBut (nullptr); }
    /** Stage 3f: opens a snippet of the library in a tab (as a click in the list does); for a double click on a block of the build surface. */
    void showSnippet (const juce::String& id)   { openSnippet (id); }
    /** Stage 3e: a notes snippet's small picture (null when there is none), for the build surface's list and blocks. */
    const std::vector<maket::notation::MiniLine>* miniature (const juce::String& id) const
    {
        const auto found = miniatures.find (id);
        return found != miniatures.end() ? &found->second : nullptr;
    }
    /** Stage 13e. A container of the build surface joins the library as a snippet: gives its id, or nothing when
        it could not be kept (the notice says why). */
    juce::String keepContainer (const juce::String& name, const maket::Surface& inside);
    /** Stage 13e. What a container snippet holds was changed on the build surface. Gives what is wrong, or nothing.
        (The build surface is not told in turn: it is where the change comes from.) */
    juce::String containerEdited (const juce::String& id, const maket::Surface& inside);
    /** Stage 14a. A render of the build surface joins the library as a snippet of notes, in the folder "Renders",
        and is opened. Gives its id, or nothing when it could not be kept (the notice says why). */
    juce::String keepRender (const juce::String& name, const maket::render::Rendered&, const maket::render::Order& madeOf);
    // Stage 14b.
    /** True when the roll in front is a render that knows what it was made of. */
    bool canRenderAgain() const;
    /** "Render Again": asks which stretch and which voices of the render in front, warns when notes changed by hand
        lie there, and replaces them by a fresh copy from the build surface as it is now. */
    void renderAgain();
    /** The block a rendered note came from is to be shown on the build surface: the containers on the way to it,
        from the surface down, and its id. */
    std::function<void (const juce::StringArray& containers, const juce::String& blockId)> onShowBlock;
    /** Stage 13e. A container snippet was clicked in the list: it is to be shown on the build surface. */
    std::function<void (const juce::String& id)> onShowContainer;
    /** Stage 3e: the project's voices for the ePlayer, one line each, in a small window. */
    void editVoices();
    /** Something changed that the menus or the window's title show. */
    std::function<void()> onChanged;

    // --- Stage 4a: editing ---
    /** Where the editors show what is selected; and the way to show that panel when it is hidden. */
    void setInspector (Inspector* i)
    {
        inspector = i;
        for (auto& o : open) if (o.page != nullptr) o.page->setInspector (i);
    }
    std::function<void()> showInspectorPanel;
    /** Fills the inspector from the editor in front (after this tab came in front). */
    void refreshInspector()                 { if (auto* page = front()) page->refreshInspector(); }
    /** Stage 9a: the Edition panel, shown or hidden in every roll that is open and in those opened later. */
    void setEditionPanelShown (bool);
    /** Stage 9f.1: the list of saved scripts changed: every open snippet's Edition panel shows it anew. */
    void scriptsChanged()                   { for (auto& o : open) if (o.page != nullptr) o.page->scriptsChanged(); }
    bool editionPanelShown() const          { return maket::edition::memory().panelShown; }
    /** Only what the menus show changed (a selection, undo): lighter than `onChanged`. */
    std::function<void()> onCommandsChanged;
    /** The keys were changed in the preferences. */
    void keysChanged();
    /** Every change that still waits is written to its snippet. */
    void flushChanges();
    /** The names of the rolls from outside any project that hold changes not yet exported. */
    juce::StringArray unexportedRolls() const;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool isInterestedInFileDrag (const juce::StringArray&) override     { return true; }
    void filesDropped (const juce::StringArray& files, int, int) override;

private:
    struct Open
    {
        juce::String id;                    // of the snippet; empty for a roll outside the project
        juce::File file;                    // of a roll outside the project
        std::unique_ptr<EditionPage> page;  // a roll's editor,
        std::unique_ptr<SoundPage> sound;   // or a sound's: one of the two

        juce::Component* component() const  { return page != nullptr ? static_cast<juce::Component*> (page.get()) : sound.get(); }
        bool isPlaying() const              { return page != nullptr ? page->isPlaying() : sound != nullptr && sound->isPlaying(); }
        void stopPlaying() const            { if (page != nullptr) page->stopPlaying(); else if (sound != nullptr) sound->stopPlaying(); }
    };

    class List;
    class Tabs;
    class Start;
    class CopyJob;                          // stage 15b: the copy of a project on a thread of its own, with its window

    /** Stage 15b: the places a project may go that need no dialog, with what the list calls them. `beside`: the
        folder beside the open project comes first. The entry after the last is "Another place". */
    std::vector<juce::File> projectPlaces (juce::StringArray& labels, bool beside) const;
    void makeProjectIn (const juce::File& place, const juce::String& name, double sampleRate);
    void copyProjectTo (const juce::File& place, const juce::String& name, bool goOnInCopy);
    void copyFinished();

    void openSnippet (const juce::String& id);
    Open& addEditor();
    void bringToFront (int index);
    void closeTab (int index);
    void stopAllBut (const juce::Component* keep);
    void refreshMiniature (const juce::String& id);
    void showMenuFor (const juce::String& id);
    // Stage 13d.1: folders in the list of snippets.
    void newFolder (const juce::String& parentId, const juce::String& snippetToPutIn);
    void renameFolder (const juce::String& folderId);
    void removeFolder (const juce::String& folderId);
    void toggleFolder (const juce::String& folderId);
    void putInFolder (const juce::String& snippetId, const juce::String& folderId);
    void putSeveralInFolder (const juce::StringArray& snippetIds, const juce::String& folderId);      // stage 13e
    void moveFolderInto (const juce::String& folderId, const juce::String& parentId);
    void showFolderMenu (const juce::String& folderId);
    void showListMenu();
    void renameSnippet (const juce::String& id);
    void duplicateSnippet (const juce::String& id);     // stage 13b
    void updateSnippet (const juce::String& id);
    void keepRoll (const juce::String& id, const maket::Roll&);
    void reallyCloseTab (int index);
    void removeSnippet (const juce::String& id);
    void setNotice (const juce::String& text, bool isProblem = false);
    void changed();
    juce::String tabTitle (int index) const;
    juce::String soundFacts (const maket::SnippetInfo&) const;
    int indexOfSnippet (const juce::String& id) const;

    maket::Settings& settings;
    maket::Bindings& bindings;
    Inspector* inspector = nullptr;
    maket::WindowState& windowState;
    maket::OscScheduler& scheduler;
    maket::MidiScheduler* midiScheduler = nullptr;
    maket::PluginRack* pluginRack = nullptr;
    maket::Synth& synth;
    AudioOutput& audio;
    maket::SoundPlayer& soundPlayer;

    maket::Project project;

    // Stage 4e.3: the program names seen in the project's rolls, per conTimbre voice (the key is the voice's name),
    // for the slot window. Read once per project, when first asked for; kept up as rolls are kept.
    juce::StringArray programsOf (const juce::String& voiceName);
    std::map<juce::String, juce::StringArray> programs;
    juce::File programsOfFolder;
    std::map<juce::String, std::vector<maket::notation::MiniLine>> miniatures;
    // Stage 14b: what the open renders were made of (read once each), and the build surface as the project keeps it
    // now (read again when its file changed), to say where a rendered note came from.
    mutable std::map<juce::String, maket::render::Order> renderOrders;
    const maket::render::Order& renderOrderOf (const juce::String& id) const;
    mutable maket::Surface surfaceKept;
    mutable juce::Time surfaceKeptAt;
    mutable juce::File surfaceKeptOf;
    maket::Surface& surfaceNow() const;
    juce::String describeSource (const juce::String& renderId, const juce::String& source) const;
    void showSourceBlock (const juce::String& renderId, const juce::String& source);
    void renderAgainWith (const juce::String& id, int where, int which);
    std::vector<Open> open;
    int frontIndex = -1;
    EditionPage* asking = nullptr;          // the editor that is asking for audio right now

    std::unique_ptr<List> list;
    std::unique_ptr<Tabs> tabs;
    std::unique_ptr<Start> start;
    int listWidth = 200;
    bool listVisible = true;
    juce::String notice;
    bool noticeIsProblem = false;
    std::unique_ptr<juce::FileChooser> chooser;
    std::unique_ptr<CopyJob> copyJob;
    /** Stage 10e: File > Open of a SPEAR analysis asks how its partials become notes, then opens it. */
    void askSpearThenOpen (const juce::File&);
    bool openLooseRollWith (const juce::File&, const maket::transfer::ImportPlan* choices);
    void writeShelf (const juce::StringArray& ids, const maket::transfer::ExportPlan&);

    static constexpr int tabsHeight = 30;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LibraryPage)
};
