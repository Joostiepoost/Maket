// EditionPage.h — the page of the tab "Library and edition".
//
// Since stage 2a: a roll opened from a bach.roll text file is shown in the
// roll view, with a bar above it for the file's name and the zoom. Since 2d
// a second row holds the transport: the roll plays on the conTimbre ePlayer.
// The library on the left arrives at step 3, editing at step 4.
//
// Stage 4a, the first of editing. The page owns the roll as a document: the
// roll itself, what is selected in it, and the way back (undo). Every change
// goes through `change`, which keeps the state before it, shows the new
// roll, fills the inspector and reports the change (the library keeps it in
// the snippet's file). What a change does to the notes is in Model/RollEdit;
// here is only who asks for it: a key, a menu, a field of the inspector.

#pragma once

#include <JuceHeader.h>
#include <functional>
#include <memory>

#include "ScriptDesk.h"
#include "Inspector.h"
#include "RollView.h"
#include "../Audio/AudioOutput.h"
#include "../Engine/Transport.h"
#include "../Model/Project.h"
#include "../Model/Render.h"
#include "../Model/SlotPlan.h"
#include "../Model/SlotEdit.h"
#include "../Model/DynamicsApply.h"
#include "../Model/RollExport.h"
#include "../Model/VoiceEdit.h"
#include "../Model/MarkerEdit.h"
#include "SlotWindow.h"
#include "EditionPanel.h"
#include "EngravedPreview.h"
#include "../Model/Script.h"
#include "../Model/Helper.h"
#include "../Model/Edition.h"
#include "ChordField.h"
#include "../Model/Bindings.h"
#include "../Model/RollEdit.h"
#include "../Model/Settings.h"

class EditionPage : public juce::Component,
                    public juce::FileDragAndDropTarget,
                    private juce::Timer,
                    private maket::Settings::Listener
{
public:
    EditionPage (maket::Settings&, maket::Bindings&, maket::OscScheduler&, maket::Synth&, AudioOutput&);
    ~EditionPage() override;

    /** Shows the file dialog and opens what is chosen. */
    void chooseFile();

    /** Opens a bach.roll text file; false, with the reason shown on the page, when it cannot be read. */
    /** `choices`: how a SPEAR analysis is turned into notes (stage 10e: asked at File > Open); null: the standard ones. */
    bool openFile (const juce::File&, const maket::transfer::ImportPlan* choices = nullptr);

    /** Stage 3b: shows a roll that comes from the library and not from a file. */
    void showRoll (const maket::Roll&, const juce::String& name);
    /** The file this page shows, when it was opened from one. */
    const juce::File& getFile() const   { return current; }
    const juce::String& getTitle() const { return title; }

    /** Stage 3b. The standard pitch to play at: the project's, or the preferences' when this is not set. */
    std::function<double()> standardPitchNow;
    /** Stage 3f: the project's voices for the ePlayer, for a roll that belongs to a project (empty or not set: the
        roll plays by the place of its voices, as a roll outside any project). */
    std::function<juce::StringArray()> projectVoices;
    /** Stage 7a: the levels of the project's instruments that sound inside Maket. */
    std::function<maket::InstrumentLevels()> projectInstrumentLevels;
    /** Stage 7e: the conTimbre instruments of the project that are addressed by pitch, and the ePlayer's address
        of the project (host, port). Not set for a roll outside a project: by number, at the Mac's preference. */
    std::function<juce::StringArray()> projectVoicesByPitch;
    std::function<std::pair<juce::String, int>()> projectPlayerAddress;
    /** Stage 8d: the port and channel of the project's instruments on VSTi/MIDI, and the thread that sends MIDI.
        Not set for a roll outside a project: its VSTi/MIDI voices are silent. */
    std::function<maket::midi::Destinations()> projectMidiDestinations;
    /** Stage 15c: where the project's instruments on the open engine go. Not set for a roll outside a project: its
        voices on the open engine are silent. */
    std::function<maket::openEngine::Destinations()> projectOpenDestinations;
    std::function<maket::MidiScheduler*()> midiOut;
    /** Stage 8a: the rack of plugins inside Maket. */
    std::function<maket::PluginRack*()> plugins;
    /** Why a MIDI port is not open (empty: it is). */
    std::function<juce::String (const juce::String& port)> midiPortProblem;
    /** Stage 7b: the project's instruments, for the voice's menu "Instrument" (not set outside a project). */
    std::function<std::vector<maket::Project::Instrument>()> projectInstruments;
    /** Stage 7b: what a voice plays on once it is renamed (`Project::instrumentAfterRename`). */
    std::function<juce::String (const juce::String& playedOn, maket::playing::VoiceEngine, const juce::String& newName)> instrumentAfterRename;
    /** Stage 7b: an instrument of the project got another name: the voices here that play on it play on it still,
        in what is shown and in everything undo and redo go back to. */
    void instrumentRenamed (const juce::String& was, maket::playing::VoiceEngine, const juce::String& now);
    /** Called just before this page begins to play: only one roll sounds at a time, the others are stopped first. */
    std::function<void()> onWillPlay;
    /** Called whenever play begins or ends here. */
    std::function<void()> onPlayStateChanged;

    bool hasRoll() const                { return view.hasRoll(); }

    // --- Stage 4a: the roll as a document ---

    /** The roll as it stands now, with every change. */
    const maket::Roll& getRoll() const  { return *document; }
    /** Called a moment after a change (and at once by `flushChanges`): the roll is to be kept. */
    std::function<void (const maket::Roll&)> onRollChanged;
    /** Reports a change that still waits to be reported. Call before the page goes away. */
    void flushChanges();
    /** True from the first change until `markKept` (for a roll outside a project: until it is exported). */
    bool hasUnkeptChanges() const       { return unkept; }
    void markKept()                     { unkept = false; }
    /** Called when what the menus show may have changed: the selection, undo, the unkept mark. */
    std::function<void()> onEditStateChanged;

    bool canUndo() const                { return history.canUndo(); }
    bool canRedo() const                { return history.canRedo(); }
    juce::String undoName() const       { return history.undoName(); }
    juce::String redoName() const       { return history.redoName(); }
    void undo();
    void redo();

    // --- Stage 14b: a render, whose notes know the block they came from ---
    /** Where a rendered note came from, in words, for the inspector; given the note's source (`maket::Note::source`).
        Not set for a roll outside a project. */
    std::function<juce::String (const juce::String& source)> describeSource;
    /** "Show Its Block on the Build Surface", from a note's menu. */
    std::function<void (const juce::String& source)> onShowSourceBlock;
    /** True when the roll is a render that knows what it was made of; and "Render Again", from the paper's menu. */
    std::function<bool()> canRenderAgain;
    std::function<void()> onRenderAgain;
    /** Every note that came from that block (`render::NoteSource::block`) is selected. */
    void selectNotesOfBlock (const juce::String& block);
    bool hasLoopStretch() const         { return transport.hasLoop(); }
    double loopStretchStart() const     { return transport.loopStart(); }
    double loopStretchEnd() const       { return transport.loopEnd(); }
    /** The selected notes: from where the first begins to where the last ends, and the names of their voices.
        False when no note is selected. */
    bool selectedStretch (double& from, double& to, juce::StringArray& voices) const;
    /** "Render Again": a part of this render gives way to the same part of a fresh one, as one step for undo. */
    bool renderAgain (const maket::render::Rendered& fresh, double origin, const maket::render::Part&, maket::render::Again& done);

    bool hasSelection() const           { return ! selection.isEmpty(); }
    void selectAll();
    /** bach's ⌘-arrows: to the neighbouring element; with nothing selected left and right scroll. */
    void stepSelection (maket::edit::Step);
    /** bach's ⌘L, ⌘U, ⌘J: every selected item to its other state (one of maket::RollFlag). */
    void toggleFlag (int flag);
    /** bach's V: the selected notes sound at once, all together. */
    void soundSelection();
    /** Plays the selected notes only, in time, from the first of them. */
    void playSelection();
    /** ⌘I: the keys go to the inspector. */
    void inspectWithKeys();
    /** Asks for a file and writes the roll there as bach.roll text. */
    void exportRoll();
    /** Stage 10a: the roll in front as a MIDI file, with the messages its instruments send to a port. */
    void exportMidi();
    void exportOpenMusic();     // stage 10b: the roll in front as an OpenMusic instance (a chord-seq, or a multi-seq of its voices)
    void exportSpear();         // stage 10c: the roll in front as SPEAR partials (text), a partial for each note
    void quantize();            // stage 11b: the notes fitted into the bars; a new snippet or a bach.score file
    void quantizeSettings();    // stage 11c: all of bach.quantize's settings, and sets of them under a name
    // --- Stage 11e: musical time and re-barring ---
    /** A roll in musical time: the lines of its paper are the note values of the beat grid inside its bars (the
        setting `beatUnits`), its notes begin and end on those lines when they are added, dragged, pasted or moved
        with the arrows (control held leaves them between the lines), a move takes the notes along the beats, so
        that they keep their note values where the tempo differs, and a tempo typed for a bar takes the bar's notes
        and all that follows along. Linear time (the roll as it always was) is the other choice. */
    bool inMusicalTime() const          { return musicalTime; }
    /** `tell`: said in the roll's bar, and the library is told to keep it with the snippet. */
    void setMusicalTime (bool on, bool tell = true);
    bool hasBars() const                { return ! view.barLayout().isEmpty(); }
    /** The Re-bar window: the same music under other time signatures, and another tempo if wanted. */
    void rebar();
    /** The selected notes (all of them when none is selected) begin and end on the nearest lines of the beat grid,
        whether the roll is in musical time or not. */
    void snapToBeatGrid();
    /** The library keeps the choice with the snippet. Not set for a roll outside a project. */
    std::function<void (bool)> onMusicalTimeChanged;
    /** The name of the snippet this one was quantized from (its linear original); empty when it has none or that
        one is gone. `openLinearOriginal` opens it. */
    std::function<juce::String()> linearOriginalName;
    std::function<void()> openLinearOriginal;
    /** As `makeSnippetOf`, for what Quantize makes: the new snippet is in musical time and remembers this one as
        its linear original. */
    std::function<juce::String (const maket::Roll&, const juce::String& name, const juce::String& notice)> makeQuantizedSnippetOf;

    // --- Stage 13a.2: the proportion strip under the roll's time ruler ---
    /** The strip of this roll: its frame is the whole snippet (from 0 to the end of the last note, or to a length
        set for the strip), the stretch of notes that were selected when they were taken as the frame, or a span
        drawn on the strip. Notes that are dragged, their ends, markers and a new chord catch on its lines where
        the strip's catching is on (not in musical time: there the beat grid holds them). A change to the strip is
        a step of the roll's undo. */
    const maket::ProportionStrip& proportionStrip() const   { return strip; }
    bool stripIsShown() const                               { return strip.shown; }
    void toggleStrip();
    /** A new mark where the playhead stands (asks for its name). */
    void markAtPlayhead();
    /** The selected notes as the strip's frame: from where the first of them begins to where the last one ends.
        The stretch is taken once; it does not follow the notes when they are moved afterwards. */
    bool canFrameSelection() const;
    void frameSelection();
    /** The strip as the library kept it with the snippet (void: a new one), and the library is told when it
        changes. Not set for a roll outside a project: there the strip lasts as long as the roll is open. */
    void setProportions (const juce::var&);
    std::function<void (const juce::var&)> onProportionsChanged;

    /** Stage 11d: the engraved preview of the quantized roll, in a strip under the roll: shown or hidden. */
    void showPreview (bool shown);
    bool previewShown() const   { return preview.isVisible(); }
    const EngravedPreview& getPreview() const   { return preview; }
    /** Stage 4e.8: the ranges the curves of an exported roll were written in last time (a project keeps them). */
    std::function<maket::transfer::ExportPlan()> projectExportPlan;
    std::function<void (const maket::transfer::ExportPlan&)> keepExportPlan;

    // --- Stage 4b: the mouse on notes ---
    /** Deletes the selected notes (what is locked stays). */
    void deleteSelection();

    // --- Stage 4d.1: copy and paste, align, distribute, legato, ripple delete (as bach.roll) ---
    enum class Paste { atMouse, inPlace, replace };
    /** ⌘C and ⌘X. The copy is kept for every roll that is open, so that it can be pasted into another snippet. */
    void copySelection (bool cut);
    /** ⌘V: where the mouse is. ⇧⌘V: at the original times. ⌥⌘V: in place of the selection. */
    void pasteClip (Paste);
    static bool canPaste();
    void alignSelection();
    void distributeSelection();
    void legatoSelection();
    void rippleDeleteSelection();

    // --- Stage 4d.2 ---
    /** bach's ⌘G: the selected chords become a group, or, when they are all in one group, that group is dissolved. */
    void toggleGroup();
    /** Maket's own: Align in time, and the chords of one voice become one chord. */
    void alignMergeSelection();

    // --- Stage 4e.3: the slot window ---

    /** bach's slot window: slot `number` of the selected note (the leftmost, when several are selected), beside it.
        A text or a message can be typed at once. */
    void openSlot (int number);
    /** bach's Shift-Tab and Shift-Alt-Tab: the next (1) or the previous (-1) slot the voice shows. */
    void stepSlot (int step);
    bool slotWindowOpen() const                         { return slotWindow.isOpen(); }
    /** The program names seen in the project for a conTimbre voice of that name (set by the library). */
    std::function<juce::StringArray (const juce::String& voiceName)> programNames;

    // --- Stage 4e.2: glide points and tails ---

    /** True when glide points or tails are selected by themselves. */
    bool hasPointsSelected() const                      { return ! selection.points.empty(); }
    /** bach's Esc: the segments that lead to the selected points are straight again. */
    void resetSlopes();
    /** bach's Copy > Copy Duration Line: of the leftmost selected note (or of `from`, when given). */
    void copyDurationLine (const maket::NoteRef* from = nullptr);
    /** bach's Paste > Paste Duration Line: every selected note gets the copied line. */
    void pasteDurationLine();
    static bool canPasteLine();
    // Stage 4e.5: copying and pasting slots.
    /** bach's Cmd-Shift-C: with a slot window open, all slots of its note; otherwise as Copy. */
    void copyAllSlots();
    /** bach's Cmd-V with the Ctrl key: as Paste; copied points of a curve leave the points between them in place. */
    void pasteKeeping();
    static bool canPasteSlot();
    // Stage 4e.6: bach's Cmd-Shift-D and Cmd-Shift-L: the dynamics or the lyrics of the leftmost selected chord (or the
    // selected dynamics or lyrics) are typed under the staff. `kind`: 0 dynamics, 1 lyrics, 2 annotation.
    void editChordText (int kind);
    bool canEditChordText() const       { return ! selection.notes.empty() || ! selection.texts.empty(); }

    // --- Stage 4e.1: engines and the slot table ---

    /** The project's slot table, for a roll that belongs to a project (not set: the standard table). */
    std::function<maket::slots::Plan()> projectPlan;
    /** Every voice on the engine its MIDI channel stands for in ScAst. */
    void enginesFromChannels();

    // --- Stage 4e.7: what the dynamics do to the notes ---

    /** The project's velocity for each dynamic mark (not set: the standard table). */
    std::function<maket::dynamics::Levels()> projectLevels;
    /** The selected chords, or the whole roll when nothing is selected, get the velocity of their dynamics. */
    void dynamicsToVelocities()         { applyDynamics (false); }
    /** The same notes get a curve in slot 2 that follows the dynamics in time. */
    void dynamicsToLevelCurve()         { applyDynamics (true); }
    /** Shows what the project's slot table would keep and lose in this roll, and applies it when confirmed. */
    void applyProjectTable();
    /** bach's "snap pitch to grid when editing": dragged and added notes land on the roll's pitch grid. On when
        Maket starts; one switch for all rolls; kept only while Maket runs until the View settings of stage 4c.2. */
    bool snapsPitch() const                 { return settings.isOn ("snapPitch"); }

    // --- Stage 4c.2: the View settings, and entry note by note ---
    /** Hands what the settings say (the time grid, stems, duration lines) to the view; after any of them changed. */
    void applyViewSettings();
    /** The menu of the button "View settings" in the bar: the snap switches, the time grid, the time step, what is shown. */
    void showViewSettings();
    /** bach's linear editing, begun or ended. Begun: the cursor comes at the first selected note, or at the playhead. */
    void toggleLinearEdit();
    bool inLinearEdit() const               { return linear.on; }
    bool keyPressed (const juce::KeyPress&) override;
    /** A setting was changed, by this roll's View settings, another roll's or the preferences: the paper follows. */
    void settingsChanged() override;

    // --- Stage 4c.1: the keys on notes ---
    /** bach's arrows on the selection (K2 to K9), its control key with a letter (K14), and the spelling of a
        pitch (P10, P17, P18). A key held down, or pressed again within a moment, is one step for undo. */
    enum class NoteKey { later, earlier, laterFast, earlierFast, longer, shorter, longerFast, shorterFast,
                         trimLonger, trimShorter, trimLongerFast, trimShorterFast,
                         up, down, octaveUp, octaveDown, octaveUpVoices, octaveDownVoices,
                         pitchC, pitchD, pitchE, pitchF, pitchG, pitchA, pitchB,
                         respell, snapToGrid, retranscribe };
    void noteKey (NoteKey);

    /** Where the selection is shown; set by the library's page for every editor. */
    void setInspector (Inspector* i)    { inspector = i; }
    /** Fills the inspector with what is selected here (when this page shows). */
    void refreshInspector();
    /** Set by the main window: shows the inspector's panel when it is hidden. */
    std::function<void()> showInspectorPanel;
    /** The keys were changed in the preferences: the tooltips name them anew. */
    void keysChanged();
    RollView& rollView()                { return view; }

    /** Zoom by a step: +1 in, -1 out. */
    void zoomAcross (int direction);
    void zoomDown (int direction);
    void zoomToFit()                    { view.zoomToFit(); }
    /** Stage 3a. Set by the main window: turns Maket's audio on and returns what went wrong, or nothing. */
    std::function<juce::String()> turnAudioOn;
    /** The main window tells that audio went on or off (by the switch, or by a play). */
    void audioChanged (bool isOn, const juce::String& trouble);
    /** Stage 8b.1: an instrument of the project was changed: the marks on notes that cannot be played with their exact pitch are found again. */
    void instrumentsChanged();

    // --- Stage 9a: the Edition commands (Model/Edition) ---

    /** Shows or hides the Edition panel beside the roll. */
    void setEditionPanelShown (bool);
    bool editionPanelShown() const      { return editionPanel.isVisible(); }
    /** From the Edition menu, a key or the panel's Apply: the command is chosen in the panel and applied at once to
        the selected notes, with the settings it has there. One step for undo. */
    void runEdition (const juce::String& commandId);
    /** The Edition command used last, again. */
    void editionAgain()                 { runEdition (maket::edition::memory().last); }
    /** Stage 9d.1: gives that command a new seed and applies it at once; a command without chance is only applied. */
    void runEditionNewSeed (const juce::String& commandId);
    void editionAgainNewSeed()          { runEditionNewSeed (maket::edition::memory().last); }
    /** The Edition command chosen in the panel, with its settings in a few words (for the menu). */
    juce::String editionSettingsInWords (const juce::String& commandId) const;
    /** Makes a new snippet of the project that holds that roll, under that name, and opens it; returns what went
        wrong, or nothing. Not set for a roll outside a project. */
    std::function<juce::String (const maket::Roll&, const juce::String& name, const juce::String& notice)> makeSnippetOf;
    /** Asks for the Edition panel to be shown or hidden in every roll that is open (set by the library). */
    std::function<void (bool)> wantEditionPanel;
    /** A command was chosen or a setting changed in the panel: the Edition menu names them. */
    std::function<void()> onEditionChanged;
    /** Says something in the roll's bar and in the Edition panel. */
    void showNotice (const juce::String& text)      { setNotice (text); editionPanel.setResult (text, false); }

    // --- Stage 9f.1: presets and scripts ---

    /** From the Edition menu: the preset's settings become the command's own, and the command is applied at once. */
    void runPreset (const juce::String& commandId, const juce::String& presetName);
    /** From the script window: runs that text on what is selected. `name` is the script's name ("" for one that was
        never saved). What it posts and what came of it is told in the window's console and in the roll's bar. */
    void runScript (const juce::String& name, const juce::String& source, bool withNewSeed);
    /** Stage 15f: the same, as the script window asks for it: tried only, or with lines at which the run stands still. */
    void runScript (const juce::String& name, const juce::String& source, const scriptdesk::How&);
    /** One expression, answered in the console; nothing is changed. */
    void runExpression (const juce::String& expression);
    /** Stage 18a: a copy of what a script would get now, for the helper to try its scripts on. */
    void fillGround (maket::helper::Ground&) const;
    /** What a script would act on, in a few words (for the script window). */
    juce::String scriptActsOn() const;
    /** The list of saved scripts changed: the panel shows it anew. */
    void scriptsChanged()                           { refreshEditionPanel(); }

    void toggleDrawingTimes()           { view.setShowTimes (! view.showsTimes()); }
    bool showsDrawingTimes() const      { return view.showsTimes(); }

    // --- Transport (stage 2d): the roll on the conTimbre ePlayer ---

    /** Plays from the playhead with the playhead following the sound, or stops when it plays. */
    void playOrStop();
    /** Plays from the playhead "prescheduled": nothing on screen follows the sound. */
    void playPrescheduled();
    /** Plays on from where the last play was stopped. */
    void playOn();
    void stopPlaying();
    /** Switches going round the loop on or off; it takes effect at the next play. */
    void toggleLoop();
    /** The playhead to the start of the roll. */
    void toStart();
    bool isPlaying() const              { return transport.isPlaying(); }
    bool isLoopOn() const               { return transport.isLoopOn(); }

    /** Called after a file was opened, with what to show about it. */
    std::function<void (const juce::File&, const maket::Roll&)> onRollOpened;

    void paint (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray&) override     { return true; }
    void filesDropped (const juce::StringArray& files, int, int) override;

private:
    void updateBar();
    void take (const maket::Roll&);
    double standardPitch() const;
    bool wasPlaying = false;
    void startPlaying (double from, bool follow, const maket::Roll* onlyThis = nullptr);

    // Stage 4a.
    std::shared_ptr<const maket::Roll> document { std::make_shared<maket::Roll>() };
    maket::RollSelection selection;
    maket::RollHistory history;
    Inspector* inspector = nullptr;
    bool unkept = false;
    bool transportBehind = false;       // the transport still holds the roll of before the last change (or a selection)
    bool selectionPlay = false, loopOnBeforeSelectionPlay = false;
    bool change (const juce::String& what, const std::function<bool (maket::Roll&, maket::RollSelection&)>& how, bool partOfARun = false);
    void applyDynamics (bool asCurve);      // stage 4e.7

    // --- Stage 4f.1: the voices ---
    void showVoiceMenu (int voice);
    void editVoiceName (int voice);
    void takeVoiceName();
    juce::TextEditor nameField;
    int nameFieldVoice = -1;

    // --- Stage 4f.2: the markers (the same field serves for their names) ---
    void addMarker (double ms);
    void addBarLine (double ms);     // stage 11a
    void showMarkerMenu (int marker);
    void editMarkerName (int marker);
    int nameFieldMarker = -1;
    void chooseExportFile (const maket::transfer::ExportPlan&);     // stage 4e.8
    static maket::transfer::ExportPlan& lastExportPlan();           // for a roll outside any project
    // Stage 4c.1: a run of the same key is one step for undo.
    juce::String runWhat;
    std::shared_ptr<const maket::Roll> runEndedWith;
    juce::uint32 runAt = 0;
    void show (const std::shared_ptr<const maket::Roll>&, const maket::RollSelection&);
    void applied();
    void selectionChanged();
    void endSelectionPlay();
    void showMenu (int where, const maket::NoteRef&, double ms);

    // Stage 4b: a drag is made anew from the roll as it was when it began.
    // Stage 4c.2: entry note by note.
    RollView::LinearCursor linear;
    int linearLastDigit = 4;                    // bach: a letter makes a note as long as the last digit pressed
    void enterLinear (int voice, double ms, int step);
    void leaveLinear();
    void cursorMoved();
    bool linearKey (const juce::KeyPress&);
    double linearStepMs (bool faster) const;    // how far an arrow takes the cursor
    double linearDurationFor (int digit) const;
    void soundChordAt (int voice, double ms);
    void setSetting (const char* key, const juce::String& value);
    // Stage 11e
    bool musicalTime = false;
    bool onBeatGrid() const             { return musicalTime && view.beatGridIsOn(); }      // in musical time, and the roll has bars
    bool snapsOnsets() const            { return onBeatGrid() || settings.isOn ("snapOnsets"); }
    bool snapsTails() const             { return onBeatGrid() || settings.isOn ("snapTails"); }
    // Stage 13a.2
    maket::ProportionStrip strip;
    std::shared_ptr<const maket::ProportionStrip> stripBefore;     // the strip as it was when a drag on it began
    static maket::ProportionStrip freshStrip();
    maket::ProportionFrame stripFrame() const;
    juce::String stripFrameName (const maket::ProportionFrame&) const;
    void stripChanged (const maket::ProportionStrip& next, bool finished, const juce::String& what);
    void showStrip (const maket::ProportionStrip&, bool tell);
    /** What a dragged time catches on now; both empty when nothing catches (the strip hidden, its catching off,
        control held, or the roll in musical time). */
    void stripTargets (std::vector<double>& holds, std::vector<double>& lines) const;
    maket::Catch stripCatch (double ms) const;
    juce::TextButton viewSettingsButton;
    std::shared_ptr<const maket::Roll> dragBase;
    maket::RollSelection dragSelection;
    int velocityDragged = 0;        // stage 4c.1: steps of velocity in the drag under way, for the inspector
    SlotWindow slotWindow;              // stage 4e.3
    // Stage 9a.
    EditionPanel editionPanel;
    int editionSlot = 0;                // the slot chosen by hand in the panel for this roll (0: Maket's guess)
    std::set<maket::NoteRef> editionNotes() const;
    EditionPanel::State editionState() const;       // (worked out once after every change of the roll or the selection)
    mutable EditionPanel::State editionStateKept;
    mutable bool editionStateKnown = false;
    void refreshEditionPanel();
    maket::slots::Unit unitShown (int voice, int number) const;
    /** Stage 9c: the sounds a voice can be told in slot 1, as its slot window offers them. */
    juce::StringArray soundNames (int voice) const;
    void runEditionOnNotes (const maket::edition::Command&, const std::set<maket::NoteRef>& notes);
    // Stage 4e.6: the field for a chord's dynamics, lyrics or annotation.
    ChordField chordField;
    maket::TextRef chordFieldOf;
    bool chordFieldOpen = false, chordFieldMoving = false;
    void beginChordText (const maket::TextRef&);
    void endChordText (bool take);
    void takeChordText();
    void placeChordField();
    void stepTexts (int delta);
    maket::NoteRef slotOwner;           // the note the window is of
    bool keepSlotWindow = false;        // the change under way comes from the window itself
    bool dragOfNewPoint = false;    // stage 4e.2: the drag moves a glide point made by the same press (one step to undo)
    void beginDrag();
    void drag (const RollView::NoteDrag&);
    void endDrag (const juce::String& what);
    double pitchGrid() const;
    /** Stage 4d.1: puts the copy into the roll, as one step for undo; `replacing` deletes the selection first. */
    void pasteAt (bool keepOnsets, double ms, int firstVoice, bool replacing);
    void changed();                 // what follows every change: kept, heard at the next play, told
    bool inspectorKey (const juce::KeyPress&);
    juce::String typedNumber (const juce::String& typed, double& value) const;
    struct Later : public juce::Timer
    {
        std::function<void()> fire;
        void timerCallback() override   { stopTimer(); if (fire) fire(); }
    };
    Later keepLater;
    // Stage 11d: the engraved preview under the roll. It is drawn anew a moment after a change.
    EngravedPreview preview;
    int previewHeight = EngravedPreview::standardHeight;
    Later previewLater;
    void refreshPreview();
    // Stage 9f.1: a script runs on a thread of its own, so that Stop can be pressed; what it returned is given to the
    // roll when it has ended, if the roll is still the one it was started on.
    struct ScriptJob;
    std::unique_ptr<ScriptJob> scriptJob;
    Later scriptPoll;
    maket::script::Reading scriptReading() const;
    /** Stage 9f.2: a script by its name: the text the script window holds of it, or else its file or the example. */
    juce::String scriptSource (const juce::String& name) const;
    void startScript (const juce::String& name, const juce::String& source, bool expression, const scriptdesk::How& how = {});
    void pollScript();
    void finishScript();
    juce::TextButton selectionButton;
    std::unique_ptr<juce::FileChooser> exportChooser;
    void timerCallback() override;
    void setNotice (const juce::String& text, bool isProblem = false);
    juce::String transportText() const;

    void showEngines();
    maket::slots::Plan plan() const                     { return projectPlan ? projectPlan() : maket::slots::Plan(); }
    bool slotNote (maket::NoteRef&) const;
    void showSlot (int number, bool typing);
    void placeSlotWindow();
    bool enterSlot (int number, const juce::String& text, bool toAll);
    void editSlotApart (int number);
    // Stage 4e.4: the curve in the slot window.
    bool takeCurve (const std::vector<maket::curves::Point>&, const juce::String& what);
    void typeCurvePoint (int index);
    void giveSlotWindowItsSpan();
    // Stage 4e.5.
    void copySlotOf (const maket::NoteRef&, int number);        // number 0: all its slots
    bool copyOfSlotWindow (bool cut);
    void pasteSlotClip (int into, bool keepBetween);
    void showEngineMenu (int voice);
    void setVoiceEngine (int voice, maket::playing::VoiceEngine, bool emptySlots);
    // Stage 7b: the voice's instrument.
    std::vector<maket::Project::Instrument> instrumentsForMenu() const;       // by engine, then as the project lists them
    void addInstrumentItems (juce::PopupMenu&, int voice, int firstId) const;
    bool takeInstrumentItem (int voice, int item);
    void askEngineThen (int voice, maket::playing::VoiceEngine wanted, std::function<void (bool emptySlots)> then);
    void setVoiceInstrument (int voice, const juce::String& instrument, maket::playing::VoiceEngine, bool emptySlots);
    static constexpr int instrumentItems = 1000;
    bool anyVoiceOnSynth() const;
    void openAudioIfNeeded();

    maket::Settings& settings;
    maket::Bindings& bindings;
    maket::OscScheduler& scheduler;
    maket::Synth& synth;
    AudioOutput& audio;
    maket::Transport transport;
    bool following = true;              // whether the playhead follows the sound of the play under way
    double cursor = 0.0;                // where play begins, ms
    juce::TextButton playButton, prescheduledButton, stopButton, loopButton;
    juce::String notice;
    bool noticeIsProblem = false;
    juce::uint32 noticeUntil = 0;
    juce::Rectangle<int> transportArea, transportTextArea;
    RollView view;
    juce::TextButton openButton, acrossOut, acrossIn, downOut, downIn, fitButton;
    juce::ComboBox gridBox;             // stage 2b: the grid notes are drawn on (bach's tone division)
    juce::ComboBox velocityBox;         // stage 2b.1: how a note shows its velocity
    juce::String title, detail, problem;
    juce::Rectangle<int> barArea, titleArea, zoomTextArea;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::File current;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EditionPage)
};
