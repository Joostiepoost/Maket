// EditionPage.cpp

#include "../Engine/Soundfont.h"
#include "../Engine/Synth.h"
#include "EditionPage.h"
#include "../Formats/MidiFile.h"
#include "../Formats/RollFiles.h"
#include "ScriptDesk.h"
#include "../Model/SlotClip.h"
#include "Keys.h"
#include "Theme.h"
#include "../Formats/BachRoll.h"
#include "../Formats/LlllText.h"
#include "../Model/Quantize.h"
#include "../Notation/Spelling.h"

namespace
{
    constexpr int rowHeight = 40;
    constexpr int barHeight = 2 * rowHeight;        // the file and the zoom; under it the transport and the two menus
    constexpr double zoomStep = 1.25;
    constexpr int transportTag = 4;                 // the mark on the transport's commands in the send thread

    juce::String timeText (double ms)
    {
        const double seconds = juce::jmax (0.0, ms) / 1000.0;
        const int minutes = (int) std::floor (seconds / 60.0);
        return juce::String (minutes) + "'" + juce::String (seconds - 60.0 * minutes, 1).paddedLeft ('0', 4) + "\"";
    }
}

EditionPage::EditionPage (maket::Settings& s, maket::Bindings& keysTable, maket::OscScheduler& sched, maket::Synth& syn, AudioOutput& out)
    : settings (s), bindings (keysTable), scheduler (sched), synth (syn), audio (out), transport (sched, transportTag)
{
    setOpaque (true);
    transport.setSynth (&synth);

    // Stage 4a: selecting, the menus of the right button, the loop's ends.
    view.setBindings (&bindings);
    view.onSelectionChanged = [this] (const maket::RollSelection& chosen) { selection = chosen; selectionChanged(); };
    view.onMenuWanted = [this] (int where, const maket::NoteRef& note, double ms) { showMenu (where, note, ms); };

    // Stage 4b: the mouse on notes.
    // Stage 4e.2: a glide point made or taken away by a click.
    view.onAddPoint = [this] (const maket::NoteRef& note, double position)
    {
        int made = -1;
        if (! change ("Add glide point", [&made, note, position] (maket::Roll& roll, maket::RollSelection& chosen)
                      {
                          made = maket::edit::addPoint (roll, note, position);
                          if (made < 1) return false;
                          chosen.clear();
                          chosen.points.insert ({ note.voice, note.chord, note.note, made });
                          return true;
                      }))
            setNotice (maket::edit::isLocked (*document, note) ? "What is locked stays." : "No room for a point there.");
        return made;
    };
    view.onDeletePoint = [this] (const maket::PointRef& point)
    {
        if (! change ("Delete glide point", [point] (maket::Roll& roll, maket::RollSelection& chosen)
                      {
                          if (! maket::edit::removePoint (roll, point)) return false;
                          chosen.points.clear();        // the indices of the note's other points have changed
                          return true;
                      }))
            setNotice ("What is locked stays.");
    };
    view.onDragBegin = [this] { beginDrag(); };
    view.onDrag = [this] (const RollView::NoteDrag& how) { drag (how); };
    view.onDragEnd = [this] (const juce::String& what) { endDrag (what); };
    view.onAddChord = [this] (int voice, double ms, double cents)
    {
        // Its length: what the preferences say, or else a twentieth of what the paper shows (bach: a tenth; Joost found
        // that long, 1 Dec 2026). As bach: velocity 100, on the pitch grid when that is on.
        const double set = settings.getDouble ("newNoteLength");
        const double duration = set >= 1.0 ? set : juce::jmax (1.0, std::round (view.visibleMs() / 20.0));
        const double grid = pitchGrid();
        // Stage 4c.2, as bach: onto the time grid where the snap switches say so.
        // Stage 11e: in musical time that grid is the beat grid of the bars.
        const auto timeGrid = view.timeGrid();
        // Stage 13a.2: where the proportion strip catches, the chord begins on its line and the even grid is left out.
        const auto onStrip = stripCatch (ms);
        const double onset = onStrip.caught() ? ms + onStrip.shift : snapsOnsets() ? timeGrid.snap (ms) : ms;
        const bool tails = snapsTails() && ! onStrip.caught();
        change ("Add a chord", [=] (maket::Roll& roll, maket::RollSelection& chosen)
        {
            const auto made = maket::edit::insertChord (roll, voice, onset, maket::edit::snapCents (cents, grid), duration, 100);
            if (made.voice < 0) return false;
            chosen.clear();
            chosen.notes.insert (made);
            if (tails) maket::edit::snapTails (roll, chosen, timeGrid);
            return true;
        });
    };
    view.onSoundWanted = [this] { soundSelection(); };
    view.pitchRemarksOf = [this] (const maket::Roll& r)        // stage 8b.1
    {
        std::vector<RollView::PitchRemark> remarks;
        if (projectMidiDestinations)
            for (const auto& remark : maket::midi::remarksOf (r, projectMidiDestinations()))
                remarks.push_back ({ remark.voice, remark.chord, remark.note, remark.why });
        return remarks;
    };
    view.onLinearWanted = [this] (int voice, double ms, int step) { enterLinear (voice, ms, step); };
    view.onLinearLeft = [this] { leaveLinear(); };

    viewSettingsButton.setButtonText ("View settings");
    viewSettingsButton.setTooltip ("Snapping to the pitch grid and the time grid, the time grid itself, the time step of entry note by note, stems and duration lines.");
    viewSettingsButton.setWantsKeyboardFocus (false);
    viewSettingsButton.onClick = [this] { showViewSettings(); };
    addAndMakeVisible (viewSettingsButton);
    settings.addListener (this);
    applyViewSettings();
    view.onDeleteNote = [this] (const maket::NoteRef& note)
    {
        if (! change ("Delete a note", [note] (maket::Roll& roll, maket::RollSelection& chosen) { return maket::edit::removeNote (roll, chosen, note); }))
            setNotice ("A locked note stays.");
    };
    view.onLoopMoved = [this] (double start, double end)
    {
        transport.setLoop (start, end);         // on or off as it was
        view.setLoop (transport.loopStart(), transport.loopEnd(), transport.isLoopOn());
        if (transport.isPlaying()) setNotice ("The loop takes effect at the next play.");
    };
    keepLater.fire = [this] { if (onRollChanged) onRollChanged (*document); };
    selectionButton.setButtonText ("Play sel");
    selectionButton.onClick = [this] { playSelection(); };

    // A click on a voice's tag: the engines to choose from (stage 4e.1; until then the click went round three of them).
    view.onVoiceTagClicked = [this] (int voice) { showEngineMenu (voice); };
    view.onVoiceMenuWanted = [this] (int voice) { showVoiceMenu (voice); };
    view.onVoiceNameEditWanted = [this] (int voice) { editVoiceName (voice); };
    view.onMarkerAdd = [this] (double ms) { addMarker (ms); };
    view.onMarkerDelete = [this] (int marker)
    {
        change ("Delete Marker", [marker] (maket::Roll& roll, maket::RollSelection&) { return maket::markers::remove (roll, marker); });
    };
    view.onMarkerMenuWanted = [this] (int marker) { showMarkerMenu (marker); };
    view.onMarkerNameEditWanted = [this] (int marker) { editMarkerName (marker); };
    nameField.setFont (Theme::font (14.0f));
    nameField.setJustification (juce::Justification::centred);
    nameField.setSelectAllWhenFocused (true);
    nameField.onReturnKey = [this] { takeVoiceName(); };
    nameField.onFocusLost = [this] { takeVoiceName(); };
    nameField.onEscapeKey = [this] { nameFieldVoice = nameFieldMarker = -1; nameField.setVisible (false); view.grabKeyboardFocus(); };
    addChildComponent (nameField);

    playButton.setButtonText ("Play");
    prescheduledButton.setButtonText ("Play ps");
    stopButton.setButtonText ("Stop");
    loopButton.setButtonText ("Loop");
    loopButton.setClickingTogglesState (false);
    playButton.onClick = [this] { if (! transport.isPlaying()) startPlaying (cursor, true); };
    prescheduledButton.onClick = [this] { playPrescheduled(); };
    stopButton.onClick = [this] { stopPlaying(); };
    loopButton.onClick = [this] { toggleLoop(); };
    for (auto* b : { &playButton, &prescheduledButton, &selectionButton, &stopButton, &loopButton })
    {
        b->setWantsKeyboardFocus (false);       // the space bar is the transport's, not the last button's
        addAndMakeVisible (*b);
    }

    view.onPlayheadSet = [this] (double ms, bool dragging)
    {
        cursor = ms;
        if (! transport.isPlaying())    view.setPlayhead (ms);
        else if (! dragging)            startPlaying (ms, following);       // a click while it plays: on from there
        repaint (transportArea);
    };
    view.onLoopSet = [this] (double start, double end)
    {
        transport.setLoop (start, end);
        transport.setLoopOn (transport.hasLoop());          // a region just marked is gone round; without one there is no loop
        view.setLoop (transport.loopStart(), transport.loopEnd(), transport.isLoopOn());
        if (transport.isPlaying()) setNotice ("The loop takes effect at the next play.");
        updateBar();
    };

    openButton.setButtonText (juce::String::fromUTF8 ("Open\xe2\x80\xa6"));
    openButton.setTooltip (juce::String::fromUTF8 ("Open a bach.roll text file  (\xe2\x8c\x98O)"));
    openButton.onClick = [this] { chooseFile(); };

    acrossOut.setButtonText (juce::String::fromUTF8 ("\xe2\x88\x92"));
    acrossIn.setButtonText ("+");
    downOut.setButtonText (juce::String::fromUTF8 ("\xe2\x88\x92"));
    downIn.setButtonText ("+");
    fitButton.setButtonText ("Fit");
    acrossOut.onClick = [this] { zoomAcross (-1); };
    acrossIn.onClick  = [this] { zoomAcross (1); };
    downOut.onClick   = [this] { zoomDown (-1); };
    downIn.onClick    = [this] { zoomDown (1); };
    fitButton.onClick = [this] { zoomToFit(); };

    for (auto* b : { &openButton, &acrossOut, &acrossIn, &downOut, &downIn, &fitButton })
        addAndMakeVisible (*b);

    gridBox.addItem ("Eighth tones", 8);
    gridBox.addItem ("Semitones", 2);
    gridBox.setSelectedId (8, juce::dontSendNotification);
    gridBox.setTooltip ("The grid notes are drawn on: each note gets the accidental of the nearest step");
    gridBox.onChange = [this] { view.setToneDivision (gridBox.getSelectedId()); };
    addAndMakeVisible (gridBox);

    velocityBox.addItem ("Velocity: grey", (int) RollView::VelocityDisplay::greyScale);
    velocityBox.addItem ("Velocity: colour", (int) RollView::VelocityDisplay::spectrum);
    velocityBox.addItem ("Velocity: alpha", (int) RollView::VelocityDisplay::alpha);
    velocityBox.setSelectedId ((int) RollView::VelocityDisplay::greyScale, juce::dontSendNotification);
    velocityBox.setTooltip ("How a note shows its velocity: grey (soft is light, as ScAst's roll), colour (blue is soft, red is loud) or alpha (soft is see-through)");
    velocityBox.onChange = [this] { view.setVelocityDisplay ((RollView::VelocityDisplay) velocityBox.getSelectedId()); };
    addAndMakeVisible (velocityBox);

    // Keys are the commands' (space, return, L): no button or menu of the bar keeps the keyboard after a click.
    for (auto* c : std::initializer_list<juce::Component*> { &openButton, &acrossOut, &acrossIn, &downOut, &downIn, &fitButton, &gridBox, &velocityBox })
        c->setWantsKeyboardFocus (false);

    view.onViewChanged = [this] { repaint (barArea); placeSlotWindow(); placeChordField(); };
    {
        // Stage 13a.2: the proportion strip. The view draws it and says what the mouse does on it; the strip itself
        // is the page's, as the roll is.
        auto& part = view.proportions();
        part.stripNow = [this] { return document != nullptr ? &strip : nullptr; };
        part.frame = [this] { return stripFrame(); };
        part.frameName = [this] (const maket::ProportionFrame& f) { return stripFrameName (f); };
        part.onChange = [this] (const maket::ProportionStrip& next, bool finished, const juce::String& what) { stripChanged (next, finished, what); };
        part.onPlayheadSet = [this] (double ms) { if (view.onPlayheadSet) view.onPlayheadSet (ms, false); };
        part.catches = [this] (const juce::ModifierKeys& mods) { return strip.snap != mods.isCommandDown(); };
        part.onNotice = [this] (const juce::String& text, bool isProblem) { setNotice (text, isProblem); };
        part.frameChoices = [this]
        {
            using Choice = ProportionStripView::FrameChoice;
            std::vector<Choice> choices;
            const auto f = stripFrame();
            choices.push_back ({ "The whole snippet", true, f.key == "snippet", [] (maket::ProportionStrip& to) { to.frame = "snippet"; } });
            if (strip.hasNotes())
                choices.push_back ({ "The notes taken before: " + strip.notesName + " (" + ProportionStripView::timeText (strip.notesStart) + " to " + ProportionStripView::timeText (strip.notesEnd) + ")",
                                     true, f.key == "notes", [] (maket::ProportionStrip& to) { to.frame = "notes"; } });
            const auto sum = document != nullptr ? maket::edit::summary (*document, selection) : maket::edit::Summary();
            const bool can = canFrameSelection();
            const auto name = juce::String (sum.notes) + (sum.notes == 1 ? " note" : " notes");
            const double from = sum.firstOnset, until = sum.lastEnd;
            choices.push_back ({ can ? "The selected notes: " + name + " (" + ProportionStripView::timeText (from) + " to " + ProportionStripView::timeText (until) + ")"
                                     : juce::String ("The selected notes (select one or more first)"),
                                 can, false, [from, until, name] (maket::ProportionStrip& taken) { taken.frameNotes (from, until, name); } });
            return choices;
        };
    }
    view.onTextEditWanted = [this] (const maket::TextRef& text) { beginChordText (text); };
    addChildComponent (view);

    // Stage 4e.3: the slot window lies over the roll, beside its note.
    slotWindow.setSizesFile (settings.getFile().getSiblingFile ("slot-windows.json"));
    slotWindow.onEnter = [this] (const juce::String& text, bool toAll)
    {
        if (enterSlot (slotWindow.slotNumber(), text, toAll)) { showSlot (slotWindow.slotNumber(), false); view.grabKeyboardFocus(); }
    };
    slotWindow.onStep = [this] (int step, const juce::String& text, bool wasTyping)
    {
        if (wasTyping && ! enterSlot (slotWindow.slotNumber(), text, false)) return;
        stepSlot (step);
    };
    slotWindow.onEditorWanted = [this] { editSlotApart (slotWindow.slotNumber()); };
    slotWindow.onEraseWanted = [this]
    {
        if (enterSlot (slotWindow.slotNumber(), {}, false)) showSlot (slotWindow.slotNumber(), false);
    };
    slotWindow.onClosed = [this] { if (view.isShowing()) view.grabKeyboardFocus(); refreshEditionPanel(); };

    // Stage 9a: the Edition panel.
    addChildComponent (editionPanel);
    addChildComponent (preview);                // stage 11d
    preview.onClose = [this] { showPreview (false); };
    preview.onHeightWanted = [this] (int height) { previewHeight = height; resized(); };
    previewLater.fire = [this] { refreshPreview(); };
    editionPanel.setVisible (maket::edition::memory().panelShown);
    editionPanel.onApply = [this] { runEdition (editionPanel.chosenCommand()); if (view.isShowing()) view.grabKeyboardFocus(); };
    editionPanel.onApplyNewSeed = [this] { runEditionNewSeed (editionPanel.chosenCommand()); if (view.isShowing()) view.grabKeyboardFocus(); };
    editionPanel.onSlotChosen = [this] (int slot) { editionSlot = slot; refreshEditionPanel(); };
    editionPanel.onChanged = [this] { if (onEditionChanged) onEditionChanged(); };
    // Stage 9f.2: the settings a script asks for, for the fields the panel shows of them.
    editionPanel.scriptSettings = [this] (const juce::String& name) { return maket::script::settingsIn (scriptSource (name)); };
    editionPanel.onDone = [this] { if (view.isShowing()) view.grabKeyboardFocus(); };
    editionPanel.onEditScript = [] { if (scriptdesk::desk().show) scriptdesk::desk().show(); };       // stage 9f.1
    editionPanel.onClose = [this] { if (wantEditionPanel) wantEditionPanel (false); else setEditionPanelShown (false); };
    slotWindow.setBindings (&bindings);
    slotWindow.onCurveChanged = [this] (const std::vector<maket::curves::Point>& points, const juce::String& what) { return takeCurve (points, what); };
    slotWindow.onPointValuesWanted = [this] (int index) { typeCurvePoint (index); };
    slotWindow.onCopyWanted = [this] { copyOfSlotWindow (false); };
    view.onPressed = [this] { slotWindow.close(); };
    view.onKey = [this] (const juce::KeyPress& key)
    {
        // Stage 4e.6: Enter on selected dynamics, lyrics or an annotation types them.
        if (key == juce::KeyPress (juce::KeyPress::returnKey) && ! selection.texts.empty() && ! slotWindow.isOpen())
        {
            beginChordText (*selection.texts.begin());
            return true;
        }
        // bach's Shift-Tab and Shift-Alt-Tab (or the keys set for them), while a slot window is open.
        if (! slotWindow.isOpen()) return false;
        // Stage 4e.4: with points selected in a curve's window the delete key is theirs (S5); Esc closes any slot window.
        if ((key.getKeyCode() == juce::KeyPress::backspaceKey || key.getKeyCode() == juce::KeyPress::deleteKey) && ! key.getModifiers().isAnyModifierKeyDown()
            && slotWindow.showsCurve())
        {
            // While a curve's window is open the delete key never reaches the notes: a second press too many would
            // take the note itself away.
            if (slotWindow.hasChosenPoints()) slotWindow.deleteChosenPoints();
            else setNotice ("No curve points selected");     // (the bar has room for a few words)
            return true;
        }
        if (key == juce::KeyPress (juce::KeyPress::escapeKey)) { slotWindow.close(); return true; }
        const auto chord = keys::chordOf (key);
        if (chord == bindings.get ("slot.next"))        { stepSlot (1);  return true; }
        if (chord == bindings.get ("slot.previous"))    { stepSlot (-1); return true; }
        return false;
    };
    addChildComponent (slotWindow);

    // Stage 4e.6: the field for dynamics, lyrics and the annotation.
    chordField.setFont (Theme::font (14.0f));
    chordField.onKey = [this] (const juce::KeyPress& key)
    {
        if (! chordFieldOpen) return false;
        if (key == juce::KeyPress (juce::KeyPress::returnKey))  { endChordText (true); return true; }
        if (key == juce::KeyPress (juce::KeyPress::escapeKey))  { endChordText (false); return true; }
        if (key.getKeyCode() == juce::KeyPress::tabKey)
        {
            // bach's Tab and Shift-Tab: what was typed is taken over, and the chord after (or before) is next.
            const auto here = chordFieldOf;
            const int step = key.getModifiers().isShiftDown() ? -1 : 1;
            takeChordText();
            const int next = document != nullptr ? maket::dynamics::neighbourChord (*document, here.voice, here.chord, step) : -1;
            if (next < 0) endChordText (false);
            else beginChordText ({ here.voice, next, here.kind });
            return true;
        }
        return false;
    };
    chordField.onFocusLost = [this] { if (chordFieldOpen && ! chordFieldMoving) endChordText (true); };
    addChildComponent (chordField);
    keysChanged();
    updateBar();
}
EditionPage::~EditionPage()
{
    // Stage 9f.1: a script that still runs is stopped; what it would have returned is not used.
    scriptPoll.stopTimer();
    if (scriptJob != nullptr)
    {
        scriptdesk::desk().stop = nullptr;
        scriptdesk::desk().goOn = nullptr;
        if (scriptdesk::desk().running) scriptdesk::desk().running (false);
        scriptJob.reset();
    }
    settings.removeListener (this);
    keepLater.stopTimer();
    if (inspector != nullptr) inspector->release (this);
    stopTimer();
    transport.stop();
}

void EditionPage::keysChanged()
{
    refreshEditionPanel();          // stage 9a: its Apply button names the key of "again"
    // The tooltips name the keys as they stand in the preferences (stage 4a).
    const auto key = [this] (const char* id) { return keys::hint (bindings, id); };
    const auto mouse = [this] (const char* id) { return bindings.get (id).toDisplay(); };
    playButton.setTooltip ("Play from the playhead, on the conTimbre ePlayer and on Maket's synth; the playhead follows the sound" + key ("transport.play"));
    prescheduledButton.setTooltip ("Play prescheduled: the same, but nothing on screen follows the sound" + key ("transport.playPs"));
    selectionButton.setTooltip ("Play the selected notes only, in time, from the first of them" + key ("transport.playSelection")
                                + ". The key " + bindings.get ("roll.sound").toDisplay() + " lets them sound all at once");
    stopButton.setTooltip ("Stop; the playhead goes back to where play began" + key ("transport.play")
                           + ". Play on from where it stopped:" + key ("transport.playOn"));
    loopButton.setTooltip ("Go round the loop region" + key ("transport.loop") + ". Mark the region by dragging in the ruler with "
                           + mouse ("mouse.ruler.loop") + " held; a click with it removes the region. Drag its ends, or the bar under it, to move it");
    acrossOut.setTooltip ("Less time detail" + key ("view.zoomOut"));
    acrossIn.setTooltip ("More time detail" + key ("view.zoomIn"));
    downOut.setTooltip ("Smaller staves" + key ("view.stavesSmaller"));
    downIn.setTooltip ("Larger staves" + key ("view.stavesLarger"));
    fitButton.setTooltip ("The whole roll in the window" + key ("view.fit"));
}

void EditionPage::chooseFile()
{
    const auto start = current.existsAsFile() ? current.getParentDirectory() : settings.getFolder ("importsFolder");
    chooser = std::make_unique<juce::FileChooser> ("Open a bach.roll or bach.score text file, a MIDI file, an OpenMusic instance, a SPEAR analysis or a MusicXML file", start, maket::rollFilePattern());
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
                          {
                              const auto file = fc.getResult();
                              if (file != juce::File()) openFile (file);
                          });
}

bool EditionPage::openFile (const juce::File& file, const maket::transfer::ImportPlan* choices)
{
    maket::Roll roll;
    juce::StringArray remarks;
    // (Stage 10a: a MIDI file too. Stage 10b and 10c: an OpenMusic instance and a SPEAR analysis too, the analysis at the standard
    //  pitch of the project. Stage 10e: how its partials become notes is asked by the library before it comes here.)
    const auto result = maket::readRollFile (file, roll, remarks, maket::rollFileOptionsOf (choices, nullptr, standardPitch()));
    if (result.failed())
    {
        problem = (result.getErrorMessage().startsWith (file.getFileName()) ? juce::String() : file.getFileName() + ": ") + result.getErrorMessage();
        repaint();
        return false;
    }

    current = file;
    title = file.getFileNameWithoutExtension();
    take (roll);
    if (onRollOpened) onRollOpened (file, roll);
    return true;
}

void EditionPage::showRoll (const maket::Roll& roll, const juce::String& name)
{
    current = juce::File();
    title = name;
    take (roll);
}

double EditionPage::standardPitch() const
{
    return standardPitchNow ? standardPitchNow() : settings.getDouble ("standardPitch");
}

namespace
{
    juce::String facts (const maket::Roll& roll)
    {
        return juce::String ((int) roll.voices.size()) + " voices, " + juce::String (roll.numNotes()) + " notes, "
               + juce::String (juce::roundToInt (std::floor (roll.length() / 60000.0))) + "'"
               + juce::String (juce::roundToInt (std::fmod (roll.length() / 1000.0, 60.0))).paddedLeft ('0', 2) + "\"";
    }
}
void EditionPage::take (const maket::Roll& roll)
{
    musicalTime = false;            // stage 11e: the library says so again for a snippet that is in musical time
    view.setBeatGrid (false, settings.get ("beatUnits"));
    strip = freshStrip();           // stage 13a.2: and it gives the strip it kept with the snippet
    stripBefore = nullptr;
    view.setProportionStripShown (strip.shown);
    problem.clear();
    detail = facts (roll);
    stopTimer();
    keepLater.stopTimer();          // what waited to be kept belonged to the roll that goes
    if (preview.isVisible()) previewLater.startTimer (200);     // stage 11d: the preview shows the roll that comes
    // Stage 4e.1: every voice names its engine from here on (the kept one, or Maket's guess of this moment), so
    // that it no longer changes by itself when notes are written.
    auto named = roll;
    maket::slots::nameEngines (named);
    document = std::make_shared<const maket::Roll> (std::move (named));
    selection.clear();
    history.clear();
    linear.on = false;                  // stage 4c.2: another roll, no cursor of entry note by note
    view.setLinearCursor (linear);
    unkept = transportBehind = selectionPlay = false;
    transport.stop();               // a roll that plays is stopped before another takes its place
    transport.setRoll (*document);
    transport.setLoop (0.0, 0.0);
    transport.setLoopOn (false);
    cursor = 0.0;
    notice.clear();
    view.setRoll (*document);
    view.setLoop (0.0, 0.0, false);
    view.setPlayhead (0.0);
    view.setVisible (true);
    showEngines();
    updateBar();
    resized();
    repaint();
    refreshInspector();
    editionSlot = 0;                // stage 9a: another roll, the Edition panel starts anew
    editionPanel.setResult ({}, false);
    refreshEditionPanel();
    if (onEditStateChanged) onEditStateChanged();
}

void EditionPage::filesDropped (const juce::StringArray& files, int, int)
{
    if (! files.isEmpty()) openFile (juce::File (files[0]));
}

void EditionPage::zoomAcross (int direction)
{
    view.setHorizontalZoom (view.horizontalZoom() * (direction > 0 ? zoomStep : 1.0 / zoomStep));
}

void EditionPage::zoomDown (int direction)
{
    view.setVerticalZoom (view.verticalZoom() * (direction > 0 ? zoomStep : 1.0 / zoomStep));
}

void EditionPage::updateBar()
{
    const bool has = view.hasRoll();
    for (auto* b : { &acrossOut, &acrossIn, &downOut, &downIn, &fitButton })
        b->setEnabled (has);
    gridBox.setEnabled (has);
    velocityBox.setEnabled (has);

    const bool playing = transport.isPlaying();
    playButton.setEnabled (has && ! playing);
    prescheduledButton.setEnabled (has && ! playing);
    selectionButton.setEnabled (has && ! playing && ! selection.isEmpty());
    stopButton.setEnabled (has && playing);
    loopButton.setEnabled (has);
    loopButton.setToggleState (transport.isLoopOn(), juce::dontSendNotification);
    repaint (transportArea);

    if (playing != wasPlaying)
    {
        wasPlaying = playing;
        if (onPlayStateChanged) onPlayStateChanged();
    }
}

// --- Transport ---------------------------------------------------------------------

void EditionPage::setNotice (const juce::String& text, bool isProblem)
{
    notice = text;
    noticeIsProblem = isProblem;
    noticeUntil = juce::Time::getMillisecondCounter() + 6000;
    repaint (transportArea);
    if (! isTimerRunning()) startTimer (500);       // to take the notice away again
}

void EditionPage::showEngines()
{
    juce::StringArray tags, instruments;
    if (document != nullptr)
    {
        for (auto e : maket::slots::enginesOf (*document)) tags.add (maket::slots::engineLabel (e));
        // Stage 7b: the instrument's name, where the voice does not play on the one of its own name.
        for (const auto& voice : document->voices)
            instruments.add (voice.instrument.trim().isNotEmpty() && voice.instrument.trim() != voice.name.trim() ? voice.instrument.trim() : juce::String());
    }
    view.setVoiceTags (tags, instruments);
}

// --- Stage 4e.3: the slot window ---------------------------------------------------------

bool EditionPage::slotNote (maket::NoteRef& found) const
{
    // The leftmost selected note (the lowest of a chord).
    if (document == nullptr || selection.notes.empty()) return false;
    double first = 0.0;
    bool any = false;
    for (const auto& r : selection.notes)
        if (const auto* chord = maket::edit::chordAt (*document, r.voice, r.chord))
            if (! any || chord->onset < first) { found = r; first = chord->onset; any = true; }
    return any;
}

void EditionPage::openSlot (int number)
{
    if (! view.hasRoll()) return;
    if (linear.on) return;                          // in entry note by note the letters are not the slots'
    maket::NoteRef owner;
    if (! slotNote (owner)) { setNotice ("Select a note first: a slot belongs to a note."); return; }
    const auto shown = maket::slots::shownSlot (*document, owner.voice, plan(), number);
    if (shown.number == 0)
    {
        const bool ownTable = ! maket::slots::follows (*document, plan());
        setNotice (ownTable ? "This roll's slot table has no slot " + juce::String (number) + "."
                            : "A voice on " + maket::slots::engineLabel (maket::slots::enginesOf (*document)[(size_t) owner.voice]) + " has no slot " + juce::String (number) + ".");
        return;
    }
    slotOwner = owner;
    editionSlot = 0;                // stage 9a: the Edition panel follows the slot whose window opens
    showSlot (number, true);
    refreshEditionPanel();
}

maket::slots::Unit EditionPage::unitShown (int voiceIndex, int number) const
{
    auto unit = maket::slots::unitOf (*document, voiceIndex, plan(), number);
    if (voiceIndex < 0 || voiceIndex >= (int) document->voices.size()) return unit;
    const auto& voice = document->voices[(size_t) voiceIndex];
    // Stage 8b.1: the lane an instrument takes its bend from is shown in cents, the middle being no bend.
    if (projectMidiDestinations && maket::slots::enginesOf (*document)[(size_t) voiceIndex] == maket::slots::VoiceEngine::midi)
    {
        const auto destinations = projectMidiDestinations();
        const auto found = destinations.find (voice.playsOn());
        if (found != destinations.end() && found->second.pitch.way == maket::PlayPitch::fromLane && found->second.pitch.lane == number)
        {
            const double reach = found->second.pitch.bendRange * 100.0;
            unit.low = -reach;
            unit.high = reach;
            unit.suffix = "ct";       // (cents; the window's margin has room for a short word)
            unit.step = reach > 300.0 ? 50.0 : 12.5;
        }
        else if (found != destinations.end())
        {
            // Stage 8c.1: a slot whose route was set by hand is shown as what it sends, from its "from" to its "to".
            for (const auto& route : found->second.routes)
                if (route.slot == number && route.kind != maket::PlayRoute::nothing && std::abs (route.to - route.from) > 0.5)
                {
                    unit.low = route.from;
                    unit.high = route.to;
                    unit.suffix = {};
                    unit.step = 1.0;
                }
        }
    }
    return unit;
}

void EditionPage::showSlot (int number, bool typing)
{
    const auto* note = document != nullptr ? maket::edit::noteAt (*document, slotOwner) : nullptr;
    if (note == nullptr) { slotWindow.close(); return; }
    const auto shown = maket::slots::shownSlot (*document, slotOwner.voice, plan(), number);
    if (shown.number == 0) { slotWindow.close(); return; }
    const auto& voice = document->voices[(size_t) slotOwner.voice];
    const auto engine = maket::slots::enginesOf (*document)[(size_t) slotOwner.voice];

    SlotWindow::Content content;
    content.number = number;
    content.label = shown.label;
    content.kind = shown.kind;
    content.key = bindings.get ("slot.open." + juce::String (number)).toDisplay();
    content.ofNote = maket::notation::shortName (maket::notation::spellAs (note->pitchName, note->cents, view.toneDivision()))
                     + (voice.name.trim().isNotEmpty() ? ", " + voice.name.trim() : juce::String());
    content.typed = maket::slots::isTyped (shown.kind);
    content.text = maket::slots::contentText (*note, number, shown.kind);
    // Stage 4e.4: a curve is drawn and edited in the window, in the real values of the voice's engine.
    const auto frame = maket::curves::frameOf (*document, number, note->duration);
    if (shown.kind == "function" && frame.isCurve)
    {
        content.curve = true;
        content.graph.frame = frame;
        content.graph.points = maket::curves::pointsOf (*note, number);
        // A note that was made shorter may hold points after its end: the window reaches as far as they go.
        if (! content.graph.points.empty()) content.graph.frame.xHigh = juce::jmax (frame.xHigh, content.graph.points.back().x);
        content.graph.unit = unitShown (slotOwner.voice, number);
        content.graph.snapTo = maket::slots::snapHeights (frame, content.graph.unit);
        content.graph.noteLength = note->duration;
    }
    else if (! content.typed)
        content.remark = "Edited in place from a later stage on. A double click on the header shows it as text.";
    // The sounds this voice can be told in slot 1 (stage 9c: gathered in soundNames, for "Sounds by Chance" too).
    if (number == 1) content.names = soundNames (slotOwner.voice);
    if ((engine == maket::playing::VoiceEngine::synth || engine == maket::playing::VoiceEngine::soundfont) && number == 4) content.names = { "lp", "hp", "bp" };

    juce::Point<float> head;
    if (! view.headPlace (slotOwner, head)) { slotWindow.close(); return; }
    giveSlotWindowItsSpan();
    slotWindow.open (content, view.getBounds().getPosition() + head.roundToInt(), view.getBounds(), typing);
}

// --- Stage 4e.6: dynamics, lyrics and the annotation of a chord ---

void EditionPage::editChordText (int kind)
{
    if (document == nullptr) return;
    // The selected dynamics (or lyrics) first; else the leftmost selected chord.
    for (const auto& text : selection.texts)
        if (text.kind == kind) { beginChordText (text); return; }
    if (! selection.texts.empty())
    {
        const auto first = *selection.texts.begin();
        beginChordText ({ first.voice, first.chord, kind });
        return;
    }
    maket::NoteRef leftmost;
    if (! slotNote (leftmost)) { setNotice ("Select a chord first"); return; }
    beginChordText ({ leftmost.voice, leftmost.chord, kind });
}

void EditionPage::beginChordText (const maket::TextRef& text)
{
    if (document == nullptr || text.kind < 0 || text.kind > 2) return;
    const auto kind = (maket::dynamics::Kind) text.kind;
    if (maket::dynamics::linkedSlots (*document).of (kind) <= 0)
    {
        setNotice (text.kind == 0 ? "This roll's slot table has no slot for dynamics" : text.kind == 1 ? "This roll's slot table has no slot for lyrics"
                                                                                                          : "This roll's slot table has no slot for an annotation");
        return;
    }
    const auto* chord = maket::edit::chordAt (*document, text.voice, text.chord);
    if (chord == nullptr || chord->notes.empty()) return;

    chordFieldMoving = true;            // (the keyboard focus goes to and fro in here; that is no leaving of the field)
    slotWindow.close();
    if (chordFieldOpen) takeChordText();
    // The chord the field belongs to is selected, so that it can be seen which one is typed for.
    maket::RollSelection chosen;
    maket::edit::addChord (*document, chosen, text.voice, text.chord);
    if (chosen != selection)
    {
        selection = chosen;
        view.setSelection (selection);
        selectionChanged();
    }
    if (! view.firstSelectedShows()) view.revealSelection();

    chordFieldOf = text;
    chordFieldOpen = true;
    chordField.setText (maket::dynamics::textOf (*document, text.voice, text.chord, kind), false);
    chordField.setTextToShowWhenEmpty (text.kind == 0 ? "p< f> o" : text.kind == 1 ? "lyrics" : "annotation", Theme::textMuted);
    placeChordField();
    chordField.setVisible (true);
    chordField.toFront (false);
    chordField.grabKeyboardFocus();
    chordField.selectAll();
    chordFieldMoving = false;
}

void EditionPage::placeChordField()
{
    if (! chordFieldOpen) return;
    juce::Point<float> place;
    if (! view.textPlace (chordFieldOf, place)) return;
    const int width = chordFieldOf.kind == 2 ? 220 : 150, height = 24;
    auto bounds = juce::Rectangle<int> (view.getX() + juce::roundToInt (place.x), view.getY() + juce::roundToInt (place.y) - height / 2, width, height);
    chordField.setBounds (bounds.constrainedWithin (view.getBounds()));
}

void EditionPage::takeChordText()
{
    if (document == nullptr || ! chordFieldOpen) return;
    const auto of = chordFieldOf;
    const auto kind = (maket::dynamics::Kind) of.kind;
    const auto typed = chordField.getText();
    juce::String wrong;
    const bool wasMoving = chordFieldMoving;
    chordFieldMoving = true;
    change (of.kind == 0 ? "Dynamics" : of.kind == 1 ? "Lyrics" : "Annotation", [&] (maket::Roll& roll, maket::RollSelection&)
    {
        bool changed = false;
        const auto result = maket::dynamics::setText (roll, of.voice, of.chord, kind, typed, changed);
        if (result.failed()) wrong = result.getErrorMessage();
        return changed;
    });
    chordFieldMoving = wasMoving;
    if (wrong.isNotEmpty()) setNotice (wrong);
}

void EditionPage::endChordText (bool take)
{
    if (! chordFieldOpen) return;
    if (take) takeChordText();
    chordFieldOpen = false;
    chordField.setVisible (false);
    if (view.isShowing()) view.grabKeyboardFocus();
}

void EditionPage::stepTexts (int delta)
{
    // bach's up and down with dynamics selected: a step louder or softer.
    bool any = false;
    for (const auto& text : selection.texts) any = any || text.kind == 0;
    if (! any) { setNotice ("Up and down are for dynamics"); return; }
    const auto chosen = selection.texts;
    if (! change (delta > 0 ? "Louder" : "Softer", [&chosen, delta] (maket::Roll& roll, maket::RollSelection&)
        {
            bool done = false;
            for (const auto& text : chosen)
                if (text.kind == 0) done = maket::dynamics::stepChord (roll, text.voice, text.chord, delta) || done;
            return done;
        }, true))
        setNotice (delta > 0 ? "No louder: ffff is the end of the row, and other marks stay" : "No softer: pppp is the end of the row, and other marks stay");
}

void EditionPage::giveSlotWindowItsSpan()
{
    float start = 0.0f, end = 0.0f;
    if (view.noteSpan (slotOwner, start, end)) slotWindow.setSpan (view.getX() + juce::roundToInt (start), view.getX() + juce::roundToInt (end));
    else slotWindow.setSpan (0, 0);
}

bool EditionPage::takeCurve (const std::vector<maket::curves::Point>& points, const juce::String& what)
{
    if (document == nullptr || ! slotWindow.isOpen()) return false;
    const int number = slotWindow.slotNumber();
    const auto owner = slotOwner;
    if (maket::edit::isLocked (*document, owner)) { setNotice ("That note is locked"); return false; }
    bool done = false;
    keepSlotWindow = true;
    change (what, [&] (maket::Roll& roll, maket::RollSelection&)
    {
        auto* note = maket::edit::noteAt (roll, owner);
        if (note == nullptr) return false;
        maket::curves::setPoints (*note, number, points);
        done = true;
        return true;
    });
    keepSlotWindow = false;
    return done;
}

void EditionPage::typeCurvePoint (int index)
{
    // The values of one point, typed: its time, its height in the real values of the voice, its slope.
    if (! slotWindow.showsCurve()) return;
    const auto curve = slotWindow.curve();
    if (index < 0 || index >= (int) curve.points.size()) return;
    const auto point = curve.points[(size_t) index];
    const bool timed = curve.frame.alongTheNote();
    const auto unit = curve.unit;
    const auto frame = curve.frame;
    const double length = curve.noteLength;
    const int number = slotWindow.slotNumber();

    auto* w = new juce::AlertWindow ("Point " + juce::String (index + 1) + " of the curve in slot " + juce::String (number),
                                     "From " + unit.text (unit.low) + " to " + unit.text (unit.high)
                                         + (timed ? ", within the note's " + juce::String (juce::roundToInt (length)) + " ms." : juce::String (".")),
                                     juce::MessageBoxIconType::NoIcon);
    auto plain = [] (double value, int decimals)
    {
        auto text = juce::String (value, decimals);
        if (text.containsChar ('.')) { while (text.endsWithChar ('0')) text = text.dropLastCharacters (1); if (text.endsWithChar ('.')) text = text.dropLastCharacters (1); }
        return text == "-0" ? juce::String ("0") : text;
    };
    w->addTextEditor ("x", plain (timed ? frame.toMs (point.x, length) : point.x, 3), timed ? "Time after the note's start (ms)" : "Place across");
    w->addTextEditor ("y", plain (maket::slots::shownValue (frame, unit, point.y), 3), unit.suffix.isNotEmpty() ? "Value (" + unit.suffix + ")" : juce::String ("Value"));
    w->addTextEditor ("slope", plain (point.slope, 3), "Slope of the segment that leads to it (-1 to 1)");
    w->addButton ("Take over", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<EditionPage> safe (this);
    juce::Component::SafePointer<juce::AlertWindow> window (w);
    const auto owner = slotOwner;
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, window, owner, number, index, frame, unit, length, timed] (int result)
    {
        if (result != 1 || safe == nullptr || window == nullptr) return;
        auto& page = *safe;
        if (! page.slotWindow.showsCurve() || page.slotWindow.slotNumber() != number || ! (page.slotOwner == owner)) return;
        auto points = page.slotWindow.curve().points;
        if (index >= (int) points.size()) return;
        const auto number_ = [] (const juce::String& text) { return text.trim().replaceCharacter (',', '.').getDoubleValue(); };
        auto& p = points[(size_t) index];
        const double across = number_ (window->getTextEditorContents ("x"));
        p.x = juce::jlimit (frame.xLow, juce::jmax (frame.xLow, frame.xHigh), timed ? frame.fromMs (across, length) : across);
        p.y = maket::slots::keptValue (frame, unit, number_ (window->getTextEditorContents ("y")));
        p.slope = juce::jlimit (-1.0, 1.0, number_ (window->getTextEditorContents ("slope")));
        std::stable_sort (points.begin(), points.end(), [] (const maket::curves::Point& a, const maket::curves::Point& b) { return a.x < b.x; });
        if (page.takeCurve (points, "Type a curve point")) page.slotWindow.setCurvePoints (points);
    }), true);
    // The value is what is typed most: the keys begin there, with the number selected.
    if (auto* value = w->getTextEditor ("y")) { value->grabKeyboardFocus(); value->selectAll(); }
}

void EditionPage::placeSlotWindow()
{
    if (! slotWindow.isOpen()) return;
    juce::Point<float> head;
    if (! view.headPlace (slotOwner, head)) { slotWindow.close(); return; }
    giveSlotWindowItsSpan();
    slotWindow.follow (view.getBounds().getPosition() + head.roundToInt(), view.getBounds());
}

bool EditionPage::enterSlot (int number, const juce::String& text, bool toAll)
{
    if (document == nullptr) return false;
    const auto shown = maket::slots::shownSlot (*document, slotOwner.voice, plan(), number);
    if (shown.number == 0) return false;

    // The note of the window; with the alt key every selected note whose voice shows this slot as the same kind.
    std::vector<maket::NoteRef> notes { slotOwner };
    if (toAll)
        for (const auto& r : selection.notes)
            if (! (r == slotOwner) && maket::slots::shownSlot (*document, r.voice, plan(), number).kind == shown.kind) notes.push_back (r);

    juce::String wrong;
    bool done = false;
    keepSlotWindow = true;
    change ("Slot " + juce::String (number) + " (" + shown.label + ")", [&] (maket::Roll& roll, maket::RollSelection&)
    {
        bool different = false;
        const auto set = maket::slots::setContent (roll, notes, number, shown.kind, text, different);
        if (set.failed()) { wrong = set.getErrorMessage(); return false; }
        done = true;
        return different;
    });
    keepSlotWindow = false;
    if (wrong.isNotEmpty()) { slotWindow.setProblem (wrong); return false; }
    if (done && notes.size() > 1) setNotice ("Slot " + juce::String (number) + " given to " + juce::String ((int) notes.size()) + " notes.");
    return true;
}

void EditionPage::stepSlot (int step)
{
    if (! slotWindow.isOpen() || document == nullptr) return;
    const int next = maket::slots::neighbourSlot (*document, slotOwner.voice, plan(), slotWindow.slotNumber(), step);
    if (next <= 0) return;
    editionSlot = 0;                // stage 9a
    // The window at once, its field a moment later: on the Mac the Tab of the key press that came here would
    // otherwise still be typed into the field that opens (Joost at the test of 4e.3).
    showSlot (next, false);
    refreshEditionPanel();
    juce::Component::SafePointer<EditionPage> safe (this);
    juce::MessageManager::callAsync ([safe, next]
    {
        if (safe != nullptr && safe->slotWindow.isOpen() && safe->slotWindow.slotNumber() == next && ! safe->slotWindow.isTyping())
            safe->slotWindow.beginTyping();
    });
}

void EditionPage::editSlotApart (int number)
{
    // bach's double click on the header: the slot's content as text, in an editor of its own.
    const auto* note = document != nullptr ? maket::edit::noteAt (*document, slotOwner) : nullptr;
    if (note == nullptr) return;
    const auto shown = maket::slots::shownSlot (*document, slotOwner.voice, plan(), number);
    if (shown.number == 0) return;
    const bool text = shown.kind == "text";

    auto* w = new juce::AlertWindow ("Slot " + juce::String (number) + juce::String::fromUTF8 ("  \xc2\xb7  ") + shown.label,
                                     text ? juce::String ("The text of this slot.")
                                          : juce::String ("The content of this slot as bach writes it. It is taken over as you leave it: Maket only checks that it can be read."),
                                     juce::MessageBoxIconType::NoIcon);
    auto field = std::make_shared<juce::TextEditor>();
    field->setMultiLine (true, true);
    field->setReturnKeyStartsNewLine (true);
    field->setScrollbarsShown (true);
    field->setFont (Theme::font (14.0f));
    field->setSize (520, 220);
    field->setText (maket::slots::contentText (*note, number, shown.kind), false);
    w->addCustomComponent (field.get());
    w->addButton ("Take over", 1, juce::KeyPress (juce::KeyPress::returnKey, juce::ModifierKeys::commandModifier, 0));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<EditionPage> safe (this);
    const auto owner = slotOwner;
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, field, number, owner] (int result)
    {
        if (result != 1 || safe == nullptr) return;
        safe->slotOwner = owner;
        // (Several lines of a message are one message: bach's text has no line ends of its own.)
        if (safe->enterSlot (number, field->getText().replaceCharacters ("\r\n", "  "), false)) safe->showSlot (number, false);
        else safe->setNotice ("Not taken over: that text cannot be read as a message.");
    }), true);
    field->grabKeyboardFocus();
}

// --- Stage 4e.2: glide points and tails -----------------------------------------------

namespace
{
    /** The duration line copied last, in whichever roll. */
    maket::edit::LineClip& lineClipboard()
    {
        static maket::edit::LineClip clip;
        return clip;
    }
}

bool EditionPage::canPasteLine()        { return lineClipboard().filled; }

void EditionPage::resetSlopes()
{
    if (! change ("Straight segments", [] (maket::Roll& roll, maket::RollSelection& chosen) { return maket::edit::resetSlopes (roll, chosen); }))
        setNotice ("Those segments are straight.");
}

void EditionPage::copyDurationLine (const maket::NoteRef* from)
{
    if (! view.hasRoll()) return;
    maket::NoteRef source;
    if (from != nullptr) source = *from;
    else
    {
        // As bach: of the leftmost selected note.
        double first = 0.0;
        for (const auto& r : selection.notes)
            if (const auto* chord = maket::edit::chordAt (*document, r.voice, r.chord))
                if (source.note < 0 || chord->onset < first) { source = r; first = chord->onset; }
        if (source.note < 0 && ! selection.points.empty()) source = selection.points.begin()->owner();
    }
    const auto clip = maket::edit::copyLine (*document, source);
    if (! clip.filled) { setNotice ("Select a note first."); return; }
    lineClipboard() = clip;
    const int inner = juce::jmax (0, (int) clip.points.size() - 2);
    setNotice (clip.points.empty() ? juce::String ("Copied: a straight line.")
                                   : "Copied: a line with " + juce::String (inner) + (inner == 1 ? " point." : " points."));
}

void EditionPage::pasteDurationLine()
{
    if (! view.hasRoll()) return;
    if (! canPasteLine()) { setNotice ("No duration line was copied."); return; }
    if (selection.notes.empty() && selection.voice < 0) { setNotice ("Select the notes that get the line."); return; }
    const auto clip = lineClipboard();
    if (! change ("Paste duration line", [clip] (maket::Roll& roll, maket::RollSelection& chosen) { return maket::edit::pasteLine (roll, chosen, clip); }))
        setNotice ("Nothing changed: they have that line, or are locked.");
}

// --- Stage 4e.1: engines and the slot table -------------------------------------------

void EditionPage::showEngineMenu (int voice)
{
    if (document == nullptr || voice < 0 || voice >= (int) document->voices.size()) return;
    using maket::playing::VoiceEngine;
    const auto now = maket::slots::enginesOf (*document)[(size_t) voice];
    const bool named = document->voices[(size_t) voice].playsOn().isNotEmpty();

    juce::PopupMenu menu;
    menu.addSectionHeader ("Voice " + juce::String (voice + 1) + (document->voices[(size_t) voice].name.trim().isNotEmpty() ? ", " + document->voices[(size_t) voice].name.trim() : juce::String()) + ", plays on");
    int id = 1;
    for (auto e : maket::slots::allEngines())
    {
        // A voice without a name is never sent to the ePlayer.
        const bool possible = e != VoiceEngine::conTimbre || named;
        const auto label = maket::slots::engineLabel (e)
                           + (! possible ? "  (the voice needs a name)"
                              : e == VoiceEngine::midi ? "  (to a MIDI port or a plugin)"
                              : e == VoiceEngine::open ? "  (every note as a message over OSC, to a patch of your own)" : "");
        menu.addItem (id++, label, possible, e == now);
    }
    // Stage 7b: the project's instruments, to point the voice at one of them.
    if (projectInstruments)
    {
        juce::PopupMenu instruments;
        addInstrumentItems (instruments, voice, instrumentItems);
        menu.addSeparator();
        menu.addSubMenu ("Instrument", instruments);
    }
    menu.addSeparator();
    menu.addItem (100, "Engines From The MIDI Channels");
    menu.addItem (101, juce::String::fromUTF8 ("Apply The Project's Slot Table\xe2\x80\xa6"));

    juce::Component::SafePointer<EditionPage> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options(), [safe, voice, now] (int chosen)
    {
        if (safe == nullptr || chosen == 0) return;
        if (chosen >= instrumentItems) { safe->takeInstrumentItem (voice, chosen - instrumentItems); return; }
        if (chosen == 100) { safe->enginesFromChannels(); return; }
        if (chosen == 101) { safe->applyProjectTable(); return; }
        const auto& all = maket::slots::allEngines();
        if (chosen < 1 || chosen > (int) all.size()) return;
        const auto wanted = all[(size_t) (chosen - 1)];
        if (wanted == now || safe->document == nullptr) return;

        safe->askEngineThen (voice, wanted, [safe, voice, wanted] (bool emptySlots) { if (safe != nullptr) safe->setVoiceEngine (voice, wanted, emptySlots); });
    });
}

void EditionPage::askEngineThen (int voice, maket::playing::VoiceEngine wanted, std::function<void (bool emptySlots)> then)
{
    if (document == nullptr || voice < 0 || voice >= (int) document->voices.size()) return;
    const auto now = maket::slots::enginesOf (*document)[(size_t) voice];
    const int lost = wanted == now ? 0 : maket::slots::slotsLostBy (*document, voice, wanted);
    if (lost == 0) { then (false); return; }

    // Its notes hold slots of the engine it leaves: empty them (the rule), or keep them (to listen on another engine for a while).
    const auto from = maket::slots::engineLabel (now), to = maket::slots::engineLabel (wanted);
    juce::Component::SafePointer<EditionPage> safe (this);
    juce::AlertWindow::showAsync (juce::MessageBoxOptions()
            .withIconType (juce::MessageBoxIconType::QuestionIcon)
            .withTitle ("Voice " + juce::String (voice + 1) + ": from " + from + " to " + to)
            .withMessage ("The notes of this voice hold " + juce::String (lost) + (lost == 1 ? " slot that belongs" : " slots that belong") + " to " + from
                          + " (its sound, its curves from slot 3 on, its messages). On " + to + " the same numbers mean something else.\n\n"
                          "Empty them: the voice starts clean on " + to + ". Slot 2 (the level), dynamics, lyrics, articulations, notehead and annotation stay.\n\n"
                          "Keep them: nothing is taken away, for instance to hear the voice on another engine for a while.\n\n"
                          "Either way one undo brings everything back as it was.")
            .withButton ("Empty them").withButton ("Keep them").withButton ("Cancel")
            .withAssociatedComponent (this),
        [safe, then] (int answer)
        {
            // (JUCE numbers the buttons 1, 2 and, for the last, 0.)
            if (safe != nullptr && (answer == 1 || answer == 2)) then (answer == 1);
        });
}

// --- Stage 7b: a voice plays on an instrument of the project ---

std::vector<maket::Project::Instrument> EditionPage::instrumentsForMenu() const
{
    auto list = projectInstruments ? projectInstruments() : std::vector<maket::Project::Instrument>();
    const auto& order = maket::slots::allEngines();
    auto place = [&order] (maket::playing::VoiceEngine e) { return std::find (order.begin(), order.end(), e) - order.begin(); };
    std::stable_sort (list.begin(), list.end(), [&place] (const maket::Project::Instrument& a, const maket::Project::Instrument& b) { return place (a.engine) < place (b.engine); });
    return list;
}

void EditionPage::addInstrumentItems (juce::PopupMenu& menu, int voice, int firstId) const
{
    if (document == nullptr || voice < 0 || voice >= (int) document->voices.size() || ! projectInstruments) return;
    using maket::playing::VoiceEngine;
    const auto& v = document->voices[(size_t) voice];
    const auto engineNow = maket::slots::enginesOf (*document)[(size_t) voice];
    const auto list = instrumentsForMenu();
    bool onOne = false;
    auto lastEngine = VoiceEngine::conTimbre;
    for (int i = 0; i < (int) list.size(); ++i)
    {
        const auto& one = list[(size_t) i];
        if (i == 0 || one.engine != lastEngine) menu.addSectionHeader (maket::slots::engineLabel (one.engine));
        lastEngine = one.engine;
        const bool ticked = one.name == v.playsOn() && one.engine == engineNow;
        onOne = onOne || ticked;
        menu.addItem (firstId + 1 + i, one.name + (one.engine == VoiceEngine::conTimbre ? "   (voice" + juce::String (one.number) + " of the ePlayer)" : juce::String()), true, ticked);
    }
    if (list.empty()) menu.addItem (firstId + 999, "(the project has no instruments yet)", false);
    menu.addSeparator();
    // Back to the instrument of its own name, for a voice that was pointed elsewhere.
    const bool elsewhere = v.instrument.trim().isNotEmpty() && v.instrument.trim() != v.name.trim();
    menu.addItem (firstId, v.name.trim().isNotEmpty() ? "The Instrument Of Its Own Name (\"" + v.name.trim() + "\")" : juce::String ("The Instrument Of Its Own Name"),
                  elsewhere && v.name.trim().isNotEmpty(), ! elsewhere && onOne);
}

bool EditionPage::takeInstrumentItem (int voice, int item)
{
    if (document == nullptr || voice < 0 || voice >= (int) document->voices.size() || ! projectInstruments) return false;
    const auto& v = document->voices[(size_t) voice];
    const auto engineNow = maket::slots::enginesOf (*document)[(size_t) voice];
    juce::String wantedName;
    auto wantedEngine = engineNow;
    if (item > 0)
    {
        const auto list = instrumentsForMenu();
        if (item - 1 >= (int) list.size()) return false;
        wantedName = list[(size_t) (item - 1)].name;
        wantedEngine = list[(size_t) (item - 1)].engine;
        if (wantedName == v.playsOn() && wantedEngine == engineNow) return false;       // it plays there already
    }
    // (item 0: the instrument of its own name, on the engine it is on.)
    juce::Component::SafePointer<EditionPage> safe (this);
    askEngineThen (voice, wantedEngine, [safe, voice, wantedName, wantedEngine] (bool emptySlots)
    {
        if (safe != nullptr) safe->setVoiceInstrument (voice, wantedName, wantedEngine, emptySlots);
    });
    return true;
}

void EditionPage::setVoiceInstrument (int voice, const juce::String& instrument, maket::playing::VoiceEngine engine, bool emptySlots)
{
    int lost = 0;
    juce::String playsOn;
    if (! change ("Instrument of voice " + juce::String (voice + 1), [&] (maket::Roll& roll, maket::RollSelection&)
                  {
                      if (voice >= (int) roll.voices.size()) return false;
                      auto& v = roll.voices[(size_t) voice];
                      if (maket::slots::enginesOf (roll)[(size_t) voice] != engine) lost = maket::slots::setEngine (roll, voice, engine, emptySlots);
                      v.instrument = instrument.trim() == v.name.trim() ? juce::String() : instrument.trim();
                      playsOn = v.playsOn();
                      return true;
                  }))
        return;
    setNotice ("Voice " + juce::String (voice + 1) + " plays on \"" + playsOn + "\" (" + maket::slots::engineLabel (engine) + ")"
               + (lost > 0 ? ", " + juce::String (lost) + (lost == 1 ? " slot" : " slots") + " emptied" : juce::String()) + ".");
    view.grabKeyboardFocus();
}

void EditionPage::instrumentRenamed (const juce::String& was, maket::playing::VoiceEngine engine, const juce::String& now)
{
    // No change of the roll's own: the instrument is the same one under another name. So nothing is recorded for
    // undo; every roll this page holds is told instead.
    auto told = [&] (const std::shared_ptr<const maket::Roll>& roll) -> std::shared_ptr<const maket::Roll>
    {
        if (roll == nullptr) return roll;
        const auto engines = maket::slots::enginesOf (*roll);
        bool any = false;
        for (size_t v = 0; v < roll->voices.size() && ! any; ++v) any = engines[v] == engine && roll->voices[v].playsOn() == was.trim();
        if (! any) return roll;
        auto next = std::make_shared<maket::Roll> (*roll);
        for (size_t v = 0; v < next->voices.size(); ++v)
            if (engines[v] == engine && next->voices[v].playsOn() == was.trim())
                next->voices[v].instrument = now.trim() == next->voices[v].name.trim() ? juce::String() : now.trim();
        return next;
    };
    if (document == nullptr) return;
    history.mapRolls (told);
    const auto next = told (document);
    runEndedWith = nullptr;
    if (next == document) return;
    document = next;
    view.updateRoll (*document);
    view.setSelection (selection);
    showEngines();
    transportBehind = true;
    refreshInspector();
}

void EditionPage::setVoiceEngine (int voice, maket::playing::VoiceEngine engine, bool emptySlots)
{
    int lost = 0;
    if (! change ("Engine of voice " + juce::String (voice + 1), [voice, engine, emptySlots, &lost] (maket::Roll& roll, maket::RollSelection&)
                  {
                      lost = maket::slots::setEngine (roll, voice, engine, emptySlots);
                      return true;
                  }))
        return;
    const auto label = maket::slots::engineLabel (engine);
    setNotice ("Voice " + juce::String (voice + 1) + ": " + label
               + (lost > 0 ? ", " + juce::String (lost) + (lost == 1 ? " slot" : " slots") + " emptied" : juce::String()) + ".");
    view.grabKeyboardFocus();
}

// --- Stage 4f.1: the voices (bach's voice menu, rows P24 to P32; its name typed in place, M7) ---

void EditionPage::showVoiceMenu (int voice)
{
    if (document == nullptr || voice < 0 || voice >= (int) document->voices.size()) return;
    enum { inspect = 1, join, part, deleteIt, insertBefore, insertAfter, moveUp, moveDown, renameIt, lock, unlock, mute, unmute, solo, unsolo, noSolos, noMutes, engine, joinSelected,
           clefAuto = 100, clefFirst = 101 };          // (stage 7b: from `instrumentItems` on, the instruments)
    const auto& v = document->voices[(size_t) voice];
    int first = voice, last = voice;
    maket::voices::ensembleOf (*document, voice, first, last);
    const bool ensemble = last > first;
    const int count = (int) document->voices.size();

    juce::PopupMenu menu, clefs;
    menu.addSectionHeader (v.name.isNotEmpty() ? v.name : "Voice " + juce::String (voice + 1));
    menu.addItem (inspect, "Open Inspector");
    menu.addItem (renameIt, "Rename" + juce::String::fromUTF8 ("\xe2\x80\xa6"));
    menu.addSeparator();
    // Stage 4f.2 (Joost, 9 Dec): with several voices selected, as bach: an ensemble of those.
    const auto chosenVoices = selection.hasVoice (voice) ? selection.allVoices() : std::vector<int> { voice };
    if (chosenVoices.size() > 1) menu.addItem (joinSelected, "Create Voice Ensemble (the " + juce::String ((int) chosenVoices.size()) + " selected voices)");
    else menu.addItem (join, ensemble ? "Add The Voice Below To This Ensemble" : "Create Voice Ensemble With The Voice Below", last + 1 < count);
    menu.addItem (part, "Break Voice Ensemble", ensemble);
    clefs.addItem (clefAuto, "Auto");
    clefs.addSeparator();
    for (int i = 0; i < maket::voices::clefNames().size(); ++i)
        clefs.addItem (clefFirst + i, maket::voices::clefNames()[i], true, (v.clef.isEmpty() ? juce::String ("G") : v.clef) == maket::voices::clefNames()[i]);
    menu.addSubMenu ("Clef", clefs);
    if (projectInstruments)
    {
        juce::PopupMenu instruments;
        addInstrumentItems (instruments, voice, instrumentItems);
        menu.addSubMenu ("Instrument", instruments);
    }
    menu.addItem (engine, "Engine" + juce::String::fromUTF8 ("\xe2\x80\xa6"));
    menu.addSeparator();
    menu.addItem (deleteIt, ensemble ? "Delete Voice Ensemble" : "Delete Voice", last - first + 1 < count);
    menu.addItem (insertBefore, "Insert Voice Before This");
    menu.addItem (insertAfter, "Insert Voice After This");
    menu.addItem (moveUp, "Move Voice Up", first > 0);
    menu.addItem (moveDown, "Move Voice Down", last + 1 < count);
    menu.addSeparator();
    const bool locked = (v.flags & maket::flagLocked) != 0, muted = (v.flags & maket::flagMuted) != 0, soloed = (v.flags & maket::flagSolo) != 0;
    menu.addItem (lock, "Lock", ! locked);
    menu.addItem (unlock, "Unlock", locked);
    menu.addItem (mute, "Mute", ! muted);
    menu.addItem (unmute, "Unmute", muted);
    menu.addItem (solo, "Solo", ! soloed);
    menu.addItem (unsolo, "Unsolo", soloed);
    menu.addItem (noSolos, "No Solos");
    menu.addItem (noMutes, "No Mutes");

    juce::Component::SafePointer<EditionPage> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options(), [safe, voice, chosenVoices] (int chosen)
    {
        if (safe == nullptr || chosen == 0) return;
        auto& page = *safe;
        if (page.document == nullptr || voice >= (int) page.document->voices.size()) return;
        namespace voices = maket::voices;
        juce::String whyNot;
        if (chosen >= instrumentItems) { page.takeInstrumentItem (voice, chosen - instrumentItems); return; }
        if (chosen == joinSelected)
        {
            page.change ("Create Voice Ensemble", [&] (maket::Roll& roll, maket::RollSelection&) { const auto done = voices::joinVoices (roll, chosenVoices); whyNot = done.getErrorMessage(); return done.wasOk(); });
            if (whyNot.isNotEmpty()) page.setNotice (whyNot, true);
            return;
        }
        auto flag = [&page, voice] (const char* what, int bit, bool on)
        {
            page.change (what, [voice, bit, on] (maket::Roll& roll, maket::RollSelection&)
            {
                auto& marks = roll.voices[(size_t) voice].flags;
                const int next = on ? (marks | bit) : (marks & ~bit);
                if (next == marks) return false;
                marks = next;
                return true;
            });
        };
        switch (chosen)
        {
            case inspect:       page.inspectWithKeys(); break;
            case renameIt:      page.editVoiceName (voice); break;
            case engine:        page.showEngineMenu (voice); break;
            case join:
                page.change ("Create Voice Ensemble", [&] (maket::Roll& roll, maket::RollSelection&) { const auto done = voices::joinWithNext (roll, voice); whyNot = done.getErrorMessage(); return done.wasOk(); });
                break;
            case part:
                page.change ("Break Voice Ensemble", [&] (maket::Roll& roll, maket::RollSelection&) { const auto done = voices::breakEnsemble (roll, voice); whyNot = done.getErrorMessage(); return done.wasOk(); });
                break;
            case deleteIt:
            {
                int removed = 0, notes = 0;
                int from = voice, to = voice;
                voices::ensembleOf (*page.document, voice, from, to);
                for (int i = from; i <= to; ++i) notes += page.document->voices[(size_t) i].numNotes();
                if (page.change ("Delete Voice", [&] (maket::Roll& roll, maket::RollSelection& now)
                    {
                        const auto done = voices::deleteVoice (roll, voice, removed);
                        whyNot = done.getErrorMessage();
                        if (done.wasOk()) now = {};
                        return done.wasOk();
                    }))
                    page.setNotice (juce::String (removed) + (removed == 1 ? " voice deleted" : " voices deleted") + " with " + juce::String (notes) + (notes == 1 ? " note" : " notes")
                                    + juce::String::fromUTF8 (" (\xe2\x8c\x98Z brings it back)"));
                break;
            }
            case insertBefore: case insertAfter:
            {
                int at = -1;
                page.change ("Insert Voice", [&] (maket::Roll& roll, maket::RollSelection& now)
                {
                    now = {};
                    now.voice = at = voices::insertBeside (roll, voice, chosen == insertAfter);
                    return true;
                });
                // Stage 4f.2 (Joost, 9 Dec): its name is asked at once.
                if (at >= 0) juce::MessageManager::callAsync ([safe, at] { if (safe != nullptr) safe->editVoiceName (at); });
                break;
            }
            case moveUp: case moveDown:
                page.change (chosen == moveUp ? "Move Voice Up" : "Move Voice Down", [&] (maket::Roll& roll, maket::RollSelection& now)
                {
                    const int at = voices::moveVoice (roll, voice, chosen == moveUp ? -1 : 1);
                    if (at < 0) return false;
                    now = {};
                    now.voice = at;
                    return true;
                });
                break;
            case lock:      flag ("Lock", maket::flagLocked, true); break;
            case unlock:    flag ("Unlock", maket::flagLocked, false); break;
            case mute:      flag ("Mute", maket::flagMuted, true); break;
            case unmute:    flag ("Unmute", maket::flagMuted, false); break;
            case solo:      flag ("Solo", maket::flagSolo, true); break;
            case unsolo:    flag ("Unsolo", maket::flagSolo, false); break;
            case noSolos:   page.change ("No Solos", [] (maket::Roll& roll, maket::RollSelection&) { return maket::edit::clearFlag (roll, maket::flagSolo); }); break;
            case noMutes:   page.change ("No Mutes", [] (maket::Roll& roll, maket::RollSelection&) { return maket::edit::clearFlag (roll, maket::flagMuted); }); break;
            default:
                if (chosen >= clefAuto)
                {
                    const auto clef = chosen == clefAuto ? juce::String ("Auto") : voices::clefNames()[chosen - clefFirst];
                    page.change ("Clef", [&] (maket::Roll& roll, maket::RollSelection&)
                    {
                        const auto before = roll.voices[(size_t) voice].clef;
                        const auto done = voices::setClef (roll, voice, clef);
                        whyNot = done.getErrorMessage();
                        return done.wasOk() && roll.voices[(size_t) voice].clef != before;
                    });
                    if (chosen == clefAuto && whyNot.isEmpty()) page.setNotice ("Auto gives the clef " + page.document->voices[(size_t) voice].clef);
                }
                break;
        }
        if (whyNot.isNotEmpty()) page.setNotice (whyNot, true);
    });
}

void EditionPage::addMarker (double ms)
{
    int at = -1;
    change ("Add Marker", [&] (maket::Roll& roll, maket::RollSelection& now)
    {
        at = maket::markers::add (roll, ms);
        now = {};
        if (at >= 0) now.markers.insert (at);
        return at >= 0;
    });
    if (at >= 0 && document != nullptr) setNotice ("\"" + document->markers[(size_t) at].nameAsText() + "\" added; a double click on its name renames it");
}

namespace
{
    /** Stage 11a: the markers that were copied last, and whether they were what was copied last of all. */
    maket::markers::Clip& markerClipboard()
    {
        static maket::markers::Clip clip;
        return clip;
    }
    bool& markersCopiedLast()
    {
        static bool last = false;
        return last;
    }
}

void EditionPage::addBarLine (double ms)
{
    // Stage 11a: a marker that is a bar line at once, without the trip through the Role menu.
    int at = -1;
    change ("Add Bar Line", [&] (maket::Roll& roll, maket::RollSelection& now)
    {
        at = maket::markers::addWithRole (roll, ms, "barline");
        now = {};
        if (at >= 0) now.markers.insert (at);
        return at >= 0;
    });
    if (at < 0 || document == nullptr) return;
    const auto words = maket::bars::describe (maket::bars::layout (*document), at);
    setNotice ("Bar line added at " + juce::String (juce::roundToInt (document->markers[(size_t) at].position)) + " ms" + (words.isNotEmpty() ? ". " + words : juce::String()));
}

void EditionPage::showMarkerMenu (int marker)
{
    if (document == nullptr || marker < 0 || marker >= (int) document->markers.size()) return;
    enum { renameIt = 1, deleteIt, copyIt, cutIt, pasteOverIt, allMarkers, sameRole, roleFirst = 20 };
    const auto& m = document->markers[(size_t) marker];
    const auto role = m.role.isEmpty() ? juce::String ("none") : m.role;
    juce::PopupMenu menu, roles;
    menu.addSectionHeader (m.nameAsText().isNotEmpty() ? m.nameAsText() : juce::String ("Marker"));
    menu.addItem (renameIt, "Rename" + juce::String::fromUTF8 ("\xe2\x80\xa6"));
    for (int i = 0; i < maket::markers::allRoles().size(); ++i)
    {
        const auto each = maket::markers::allRoles()[i];
        const bool valued = each == "timesig" || each == "tempo";
        roles.addItem (roleFirst + i, maket::markers::roleTitle (each) + (valued ? juce::String::fromUTF8 ("\xe2\x80\xa6") : juce::String())
                                          + (valued && role == each ? "  (" + maket::markers::valueText (m) + ")" : juce::String()), true, role == each);
    }
    menu.addSubMenu ("Role", roles);
    menu.addSeparator();
    // Stage 11a: copy and paste, and the two ways to select many markers at once.
    const bool amongChosen = selection.markers.count (marker) > 0 && selection.markers.size() > 1;
    const auto many = amongChosen ? " " + juce::String ((int) selection.markers.size()) + " Markers" : juce::String (" Marker");
    menu.addItem (copyIt, "Copy" + many);
    menu.addItem (cutIt, "Cut" + many);
    menu.addItem (pasteOverIt, amongChosen ? "Paste Markers in Place of These" : "Paste Markers in Place of This One", markersCopiedLast() && ! markerClipboard().isEmpty());
    menu.addSeparator();
    menu.addItem (allMarkers, "Select All Markers");
    menu.addItem (sameRole, role == "none" ? juce::String ("Select All Markers Without a Role") : "Select All Markers With This Role (" + maket::markers::roleTitle (role) + ")");
    menu.addSeparator();
    menu.addItem (deleteIt, "Delete Marker");
    juce::Component::SafePointer<EditionPage> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options(), [safe, marker] (int chosen)
    {
        if (safe == nullptr || chosen == 0) return;
        auto& page = *safe;
        if (chosen == renameIt) page.editMarkerName (marker);
        else if (chosen == copyIt || chosen == cutIt || chosen == pasteOverIt || chosen == allMarkers || chosen == sameRole)
        {
            if (page.document == nullptr || marker >= (int) page.document->markers.size()) return;
            maket::RollSelection now;
            if (chosen == allMarkers)       now.markers = maket::markers::withRole (*page.document, {});
            else if (chosen == sameRole)    now.markers = maket::markers::withRole (*page.document, page.document->markers[(size_t) marker].role.isEmpty() ? juce::String ("none") : page.document->markers[(size_t) marker].role);
            else if (page.selection.markers.count (marker) > 0) now.markers = page.selection.markers;
            else                            now.markers.insert (marker);
            page.selection = now;
            page.view.setSelection (now);
            page.selectionChanged();
            if (chosen == copyIt)           page.copySelection (false);
            else if (chosen == cutIt)       page.copySelection (true);
            else if (chosen == pasteOverIt) page.pasteClip (Paste::replace);
            else                            page.setNotice (juce::String ((int) now.markers.size()) + (now.markers.size() == 1 ? " marker selected." : " markers selected."));
        }
        else if (chosen == deleteIt) page.change ("Delete Marker", [marker] (maket::Roll& roll, maket::RollSelection&) { return maket::markers::remove (roll, marker); });
        else if (chosen >= roleFirst && chosen < roleFirst + maket::markers::allRoles().size())
        {
            const auto wanted = maket::markers::allRoles()[chosen - roleFirst];
            if (wanted != "timesig" && wanted != "tempo")
            {
                page.change ("Marker Role", [marker, wanted] (maket::Roll& roll, maket::RollSelection&) { return maket::markers::setRole (roll, marker, wanted).wasOk(); });
                return;
            }
            // Stage 4f.3: a time signature and a tempo hold a value, asked for here.
            if (page.document == nullptr || marker >= (int) page.document->markers.size()) return;
            const auto& now = page.document->markers[(size_t) marker];
            const bool metre = wanted == "timesig";
            auto* w = new juce::AlertWindow (metre ? "Time signature" : "Tempo",
                                             metre ? "Two whole numbers, such as 3 4 (or 2+3 8)." : "Beats a minute for a quarter note, such as 60; or a note value before it: 1/8 72.",
                                             juce::MessageBoxIconType::NoIcon);
            w->addTextEditor ("value", now.role == wanted && maket::markers::valueText (now).isNotEmpty() ? maket::markers::valueText (now) : juce::String (metre ? "4 4" : "1/4 60"));
            w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
            w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
            juce::Component::SafePointer<juce::AlertWindow> window (w);
            w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, window, marker, wanted] (int result)
            {
                if (result != 1 || safe == nullptr || window == nullptr) return;
                const auto typed = window->getTextEditorContents ("value");
                juce::String whyNot;
                safe->change (wanted == "timesig" ? "Time Signature" : "Tempo", [&] (maket::Roll& roll, maket::RollSelection&)
                {
                    const auto done = maket::markers::setRole (roll, marker, wanted, typed);
                    whyNot = done.getErrorMessage();
                    return done.wasOk();
                });
                if (whyNot.isNotEmpty()) safe->setNotice (whyNot, true);
            }), true);
            if (auto* field = w->getTextEditor ("value"))       // ready to type over
            {
                field->grabKeyboardFocus();
                field->selectAll();
            }
        }
    });
}

void EditionPage::editMarkerName (int marker)
{
    if (document == nullptr || marker < 0 || marker >= (int) document->markers.size()) return;
    const auto bounds = view.markerNameBounds (marker);
    if (bounds.isEmpty()) return;
    nameFieldVoice = -1;
    nameFieldMarker = marker;
    nameField.setText (document->markers[(size_t) marker].nameAsText(), false);
    nameField.setBounds (juce::Rectangle<int> (view.getX() + bounds.getX(), view.getY() + bounds.getY() - 2, juce::jmax (140, bounds.getWidth() + 30), 24));
    nameField.setVisible (true);
    nameField.toFront (false);
    nameField.grabKeyboardFocus();
}

void EditionPage::editVoiceName (int voice)
{
    if (document == nullptr || voice < 0 || voice >= (int) document->voices.size()) return;
    auto bounds = view.voiceNameBounds (voice);
    if (bounds.isEmpty()) return;
    nameFieldMarker = -1;
    nameFieldVoice = voice;
    nameField.setText (document->voices[(size_t) voice].name, false);
    nameField.setBounds (bounds.translated (view.getX(), view.getY()).withSizeKeepingCentre (juce::jmax (120, bounds.getWidth()), 24).withX (juce::jmax (2, view.getX() + bounds.getX())));
    nameField.setVisible (true);
    nameField.toFront (false);
    nameField.grabKeyboardFocus();
}

void EditionPage::takeVoiceName()
{
    if (const int marker = nameFieldMarker; marker >= 0)
    {
        // Stage 4f.2: the field held a marker's name.
        nameFieldMarker = -1;
        nameField.setVisible (false);
        const auto name = nameField.getText().trim();
        if (document != nullptr && marker < (int) document->markers.size() && name != document->markers[(size_t) marker].nameAsText())
        {
            juce::String whyNot;
            change ("Rename Marker", [&] (maket::Roll& roll, maket::RollSelection&)
            {
                const auto done = maket::markers::rename (roll, marker, name);
                whyNot = done.getErrorMessage();
                return done.wasOk();
            });
            if (whyNot.isNotEmpty()) setNotice (whyNot, true);
        }
        view.grabKeyboardFocus();
        return;
    }
    const int voice = nameFieldVoice;
    if (voice < 0) return;
    nameFieldVoice = -1;            // (hiding the field loses the focus, which would come here again)
    nameField.setVisible (false);
    const auto typed = nameField.getText().trim();
    if (document == nullptr || voice >= (int) document->voices.size() || typed == document->voices[(size_t) voice].name) { view.grabKeyboardFocus(); return; }
    juce::String whyNot;
    // Stage 7b: what it plays on afterwards. A name that is an instrument's: that instrument. Another name: it keeps
    // its instrument when that is shared or was set by hand; an instrument of its own takes the new name with it.
    const auto& before = document->voices[(size_t) voice];
    const auto playedOn = before.playsOn();
    const auto engineNow = maket::slots::enginesOf (*document)[(size_t) voice];
    const auto keeps = instrumentAfterRename ? instrumentAfterRename (playedOn, engineNow, typed) : before.instrument.trim();
    juce::String joins;             // the instrument of the new name, when the project has one already
    if (projectInstruments && typed.isNotEmpty() && typed != playedOn)
        for (const auto& one : projectInstruments())
            if (one.name == typed && one.engine == engineNow)
                joins = one.engine == maket::playing::VoiceEngine::conTimbre ? "voice" + juce::String (one.number) + " of the ePlayer" : maket::slots::engineLabel (one.engine);
    const bool renamed = change ("Rename Voice", [&] (maket::Roll& roll, maket::RollSelection&)
    {
        const auto done = maket::voices::setName (roll, voice, typed);
        whyNot = done.getErrorMessage();
        if (done.wasOk()) roll.voices[(size_t) voice].instrument = keeps == roll.voices[(size_t) voice].name.trim() ? juce::String() : keeps;
        return done.wasOk();
    });
    if (whyNot.isNotEmpty()) setNotice (whyNot, true);
    else if (renamed && instrumentAfterRename && typed.isNotEmpty() && playedOn.isNotEmpty())
    {
        const auto label = maket::slots::engineLabel (engineNow);
        // Told only where it is not plain: the voice keeps an instrument of another name, or joins one that was there.
        if (keeps.isNotEmpty() && keeps != typed) setNotice ("\"" + typed + "\" still plays on \"" + keeps + "\" (" + label + ").");
        else if (joins.isNotEmpty()) setNotice ("\"" + typed + "\" now plays on the instrument of that name (" + joins + ").");
    }
    view.grabKeyboardFocus();
}

// --- Stage 4e.7: dynamics to velocities, dynamics to the level curve ---

void EditionPage::applyDynamics (bool asCurve)
{
    if (! view.hasRoll() || document == nullptr) return;
    const auto levels = projectLevels ? projectLevels() : maket::dynamics::Levels();

    // The chords of what is selected: notes, dynamics or lyrics, a voice. Nothing selected: the whole roll.
    std::set<maket::NoteRef> only;
    auto wholeChord = [this, &only] (int voice, int chord)
    {
        if (const auto* c = maket::edit::chordAt (*document, voice, chord))
            for (int n = 0; n < (int) c->notes.size(); ++n) only.insert ({ voice, chord, n });
    };
    for (const auto& note : selection.notes) wholeChord (note.voice, note.chord);
    for (const auto& text : selection.texts) wholeChord (text.voice, text.chord);
    for (const auto& point : selection.points) wholeChord (point.voice, point.chord);
    if (selection.voice >= 0 && selection.voice < (int) document->voices.size())
        for (int c = 0; c < (int) document->voices[(size_t) selection.voice].chords.size(); ++c) wholeChord (selection.voice, c);
    const bool some = ! only.empty();

    maket::dynamics::Applied applied;
    juce::String whyNot;
    change (asCurve ? "Dynamics to the level curve" : "Dynamics to velocities", [&] (maket::Roll& roll, maket::RollSelection&)
    {
        if (asCurve)
        {
            const auto done = maket::dynamics::toLevelCurves (roll, some ? &only : nullptr, levels, applied);
            if (done.failed()) whyNot = done.getErrorMessage();
        }
        else applied = maket::dynamics::toVelocities (roll, some ? &only : nullptr, levels);
        return applied.notes > 0;
    });

    if (whyNot.isNotEmpty()) { setNotice (whyNot); return; }
    if (applied.voices == 0) { setNotice ("This roll has no dynamics yet: select a chord and type them (Notes menu)"); return; }
    juce::StringArray left;
    if (applied.before > 0) left.add (juce::String (applied.before) + " before the first dynamics of " + (applied.before == 1 ? "its" : "their") + " voice");
    if (applied.locked > 0) left.add (juce::String (applied.locked) + " locked");
    const auto leftAlone = left.isEmpty() ? juce::String() : "; left as " + juce::String (applied.before + applied.locked == 1 ? "it was: " : "they were: ") + left.joinIntoString (", ");
    if (applied.notes == 0) { setNotice ("Nothing changed" + leftAlone); return; }
    setNotice (juce::String (applied.notes) + (applied.notes == 1 ? " note" : " notes") + (some ? " of the selected chords" : " (the whole roll)")
               + (asCurve ? (applied.notes == 1 ? " got its level curve (slot 2) from the dynamics" : " got their level curve (slot 2) from the dynamics")
                          : (applied.notes == 1 ? " got its velocity from the dynamics" : " got their velocity from the dynamics"))
               + leftAlone);
}

void EditionPage::enginesFromChannels()
{
    if (! view.hasRoll()) return;
    int moved = 0;
    change ("Engines from the MIDI channels", [&moved] (maket::Roll& roll, maket::RollSelection&)
    {
        moved = maket::slots::enginesFromChannels (roll);
        return moved > 0;
    });
    setNotice (moved > 0 ? juce::String (moved) + (moved == 1 ? " voice moved to its channel's engine." : " voices moved to their channel's engine.")
                         : juce::String ("No voice needed another engine."));
}

void EditionPage::applyProjectTable()
{
    if (! view.hasRoll() || document == nullptr) return;
    const auto plan = projectPlan ? projectPlan() : maket::slots::Plan();
    if (maket::slots::follows (*document, plan)) { setNotice ("Already on the project's table."); return; }

    const auto fit = maket::slots::examine (*document, plan);
    const auto message = (fit.lines.empty() ? juce::String ("No note of this roll holds anything in a slot, so only the table itself changes.")
                                            : "What becomes of the slots that hold something:\n\n" + fit.summary())
                         + "\n\nThe roll then has the 30 slots of the project's table, with every curve from 0 to 1. One undo brings the roll back as it is now.";
    juce::Component::SafePointer<EditionPage> safe (this);
    juce::AlertWindow::showAsync (juce::MessageBoxOptions()
            .withIconType (fit.notesLosing > 0 ? juce::MessageBoxIconType::WarningIcon : juce::MessageBoxIconType::QuestionIcon)
            .withTitle ("Apply the project's slot table")
            .withMessage (message)
            .withButton (fit.notesLosing > 0 ? "Apply, and lose what is marked LOST" : "Apply").withButton ("Cancel")
            .withAssociatedComponent (this),
        [safe, plan] (int answer)
        {
            if (safe == nullptr || answer != 1) return;
            safe->change ("Apply the slot table", [&plan] (maket::Roll& roll, maket::RollSelection&) { maket::slots::apply (roll, plan); return true; });
            safe->setNotice ("Slot table applied.");
            safe->view.grabKeyboardFocus();
        });
}

bool EditionPage::anyVoiceOnSynth() const
{
    bool anyMidi = false;
    for (auto e : transport.getEngines())
    {
        if (e == maket::playing::VoiceEngine::synth || e == maket::playing::VoiceEngine::soundfont) return true;      // (both sound from Maket itself)
        anyMidi = anyMidi || e == maket::playing::VoiceEngine::midi;
    }
    // Stage 8a: a plugin inside Maket is Maket's own sound too.
    if (anyMidi && projectMidiDestinations)
        for (const auto& entry : projectMidiDestinations())
            if (maket::midi::isPluginPort (entry.second.port)) return true;
    return false;
}

void EditionPage::openAudioIfNeeded()
{
    // Stage 3a: audio goes on at a play that needs Maket's own sound, and not before; it is off until then, and
    // again after the switch in the tab row. With audio on already, this follows a change of the output in the preferences.
    if (! anyVoiceOnSynth()) return;
    const auto trouble = turnAudioOn ? turnAudioOn() : audio.open (settings.get ("audioOutput"));
    if (trouble.isNotEmpty()) setNotice ("Synth: " + trouble, true);
}

void EditionPage::instrumentsChanged()
{
    view.refreshPitchRemarks();
    selectionChanged();         // (the inspector may show a note's reason)
}

void EditionPage::audioChanged (bool isOn, const juce::String& trouble)
{
    if (trouble.isNotEmpty())                                   setNotice ("Synth: " + trouble, true);
    else if (! isOn && transport.isPlaying() && anyVoiceOnSynth()) setNotice ("Audio is off: the voices on the synth are silent until the next play.");
    else if (notice.startsWith ("Synth: ") || notice.startsWith ("Audio is off")) { notice.clear(); noticeIsProblem = false; }
    updateBar();
}

void EditionPage::startPlaying (double from, bool follow, const maket::Roll* onlyThis)
{
    if (! view.hasRoll()) return;
    if (onWillPlay) onWillPlay();               // whatever else plays is stopped first
    endSelectionPlay();

    // Stage 4a: the transport gets the roll as it stands now; a change made while it played is heard from here on.
    // A play of the selection gives it the selected notes alone; the next play gives it the whole roll back.
    if (onlyThis != nullptr)
    {
        transport.updateRoll (*onlyThis);
        transportBehind = true;
        selectionPlay = true;
        loopOnBeforeSelectionPlay = transport.isLoopOn();
        transport.setLoopOn (false);
    }
    else if (transportBehind)
    {
        transport.updateRoll (*document);
        transportBehind = false;
    }

    // Stage 7e: the ePlayer of the project; for a roll outside a project the Mac's preference.
    const auto player = projectPlayerAddress ? projectPlayerAddress() : std::pair<juce::String, int> (juce::String(), 0);
    if (player.first.isNotEmpty() && player.second > 0) scheduler.setPlayer (player.first, player.second);
    else scheduler.setPlayer (settings.get ("ePlayerHost"), settings.getInt ("ePlayerPort"));
    synth.setStandardPitch (standardPitch());
    synth.setLevel (settings.getDouble ("synthLevel"));
    synth.setEnvelope (settings.getDouble ("synthAttack"), settings.getDouble ("synthRelease"));
    if (auto* fonts = synth.soundfonts()) fonts->setLevel (settings.getDouble ("soundfontLevel"));
    transport.setSynthOffset (settings.getDouble ("synthOffset"));
    transport.setGainStep (settings.getDouble ("gainStep"));
    transport.setVoiceTable (projectVoices ? projectVoices() : juce::StringArray());       // one project, one orchestra
    transport.setInstrumentLevels (projectInstrumentLevels ? projectInstrumentLevels() : maket::InstrumentLevels());
    transport.setVoicesByPitch (projectVoicesByPitch ? projectVoicesByPitch() : juce::StringArray());
    transport.setMidiOut (midiOut ? midiOut() : nullptr);                                                              // stage 8d
    transport.setPlugins (plugins ? plugins() : nullptr);                                                              // stage 8a
    transport.setMidiDestinations (projectMidiDestinations ? projectMidiDestinations() : maket::midi::Destinations());
    transport.setOpenDestinations (projectOpenDestinations ? projectOpenDestinations() : maket::openEngine::Destinations());       // stage 15c
    transport.setOpenFollowers (projectOpenDestinations ? projectOpenDestinations() : maket::openEngine::Destinations());          // stage 15d
    openAudioIfNeeded();
    const auto audioProblem = notice;

    juce::String why;
    if (! transport.play (from, standardPitch(), why))
    {
        endSelectionPlay();
        setNotice (why, true);
        updateBar();
        return;
    }

    following = follow;
    if (! (noticeIsProblem && audioProblem.isNotEmpty())) notice.clear();     // a problem with the audio output stays in sight
    // What stays silent, and why: all of it in one notice (stage 8d; before, the last one said hid the others).
    juce::StringArray silent;
    if (! transport.unknownVoices().isEmpty())
        silent.add ("Not in the project's instruments on conTimbre: " + transport.unknownVoices().joinIntoString (", "));
    if (! transport.voicesWithoutPort().isEmpty())           // stage 8d
        silent.add ("No port or plugin yet: " + transport.voicesWithoutPort().joinIntoString (", "));
    if (! transport.voicesWithoutAddress().isEmpty())        // stage 15c
        silent.add ("No address yet for the open engine: " + transport.voicesWithoutAddress().joinIntoString (", "));
    if (transport.numNotesTooLarge() > 0)
        silent.add (juce::String (transport.numNotesTooLarge()) + (transport.numNotesTooLarge() == 1 ? " note of the open engine holds" : " notes of the open engine hold")
                    + " too much for one message (9000 bytes)");
    if (transport.streamsWidenedBy() > 1.0)                  // stage 15d
        silent.add ("The streams of the open engine have a value " + juce::String (juce::roundToInt (transport.streamsWidenedBy()))
                    + " times less often than asked (more than " + juce::String (maket::openEngine::mostValuesInAPass) + " values in one play)");
    if (transport.numMidiMessages() > 0 && projectMidiDestinations)
    {
        juce::StringArray closed, notLoaded;
        auto* rack = plugins ? plugins() : nullptr;
        for (const auto& entry : projectMidiDestinations())
        {
            if (maket::midi::isPluginPort (entry.second.port))      // stage 8a
            {
                if (rack == nullptr || ! rack->has (maket::midi::instrumentOfPluginPort (entry.second.port))) notLoaded.addIfNotAlreadyThere (entry.first);
            }
            else if (midiPortProblem && midiPortProblem (entry.second.port).isNotEmpty()) closed.addIfNotAlreadyThere (entry.second.port);
        }
        if (! closed.isEmpty()) silent.add ("MIDI port not open: " + closed.joinIntoString (", "));
        if (! notLoaded.isEmpty()) silent.add ("Plugin not loaded: " + notLoaded.joinIntoString (", "));
    }
    // Stage 4g.2: a voice on the soundfont engine without a soundfont in the project is silent; say so.
    if (auto* fonts = synth.soundfonts())
        if (fonts->fileNames().isEmpty() && std::find (transport.getEngines().begin(), transport.getEngines().end(), maket::playing::VoiceEngine::soundfont) != transport.getEngines().end())
            silent.add (juce::String::fromUTF8 ("No soundfont in this project (Import\xe2\x80\xa6 a .sf2 file)"));
    if (! silent.isEmpty())
        setNotice ("Silent. " + silent.joinIntoString (juce::String::fromUTF8 ("  \xc2\xb7  ")) + (silent.size() == 1 && silent[0].startsWith ("No soundfont") ? "" : "  (Utilities > Instruments)"), true);
    if (! follow) view.setPlayhead (cursor);        // prescheduled: the playhead stays where play began
    startTimer (follow ? 33 : 200);                 // prescheduled: only to keep a loop supplied and to notice the end
    updateBar();
}

void EditionPage::playOrStop()
{
    if (transport.isPlaying())  stopPlaying();
    else                        startPlaying (cursor, true);
}

void EditionPage::playPrescheduled()
{
    if (transport.isPlaying()) stopPlaying();
    startPlaying (cursor, false);
}

void EditionPage::playOn()
{
    if (transport.isPlaying() || ! view.hasRoll()) return;
    const double from = transport.stoppedAt();
    startPlaying (from > 0.0 && from < transport.rollLength() ? from : cursor, true);
}

void EditionPage::endSelectionPlay()
{
    if (! selectionPlay) return;
    selectionPlay = false;
    transport.setLoopOn (loopOnBeforeSelectionPlay);
}
void EditionPage::stopPlaying()
{
    transport.stop();
    endSelectionPlay();
    stopTimer();
    view.setPlayhead (cursor);
    updateBar();
}

void EditionPage::toggleLoop()
{
    if (! view.hasRoll()) return;
    if (! transport.hasLoop())
    {
        setNotice (juce::String::fromUTF8 ("No loop region yet: drag in the ruler with \xe2\x8c\xa5 held."), true);
        return;
    }
    transport.setLoopOn (! transport.isLoopOn());
    view.setLoop (transport.loopStart(), transport.loopEnd(), transport.isLoopOn());
    if (transport.isPlaying()) setNotice ("The loop takes effect at the next play.");
    updateBar();
}

void EditionPage::toStart()
{
    if (! view.hasRoll()) return;
    cursor = 0.0;
    if (transport.isPlaying())  startPlaying (0.0, following);
    else                        view.setPlayhead (0.0);
    view.turnPageTo (0.0);
    repaint (transportArea);
}

void EditionPage::timerCallback()
{
    if (notice.isNotEmpty() && juce::Time::getMillisecondCounter() > noticeUntil)
    {
        notice.clear();
        repaint (transportArea);
    }

    const bool playedBefore = transport.isPlaying();
    transport.service();

    if (! transport.isPlaying())
    {
        if (playedBefore)
        {
            // The roll has run to its end.
            endSelectionPlay();
            view.setPlayhead (cursor);
            updateBar();
        }
        if (notice.isEmpty()) stopTimer();
        else                  startTimer (500);
        return;
    }

    if (following)
    {
        const double position = transport.position();
        view.turnPageTo (position);
        view.setPlayhead (position, true);      // the time rides on the playhead; the bar is not drawn again on every tick
    }
}

juce::String EditionPage::transportText() const
{
    if (notice.isNotEmpty()) return notice;
    if (! transport.isPlaying()) return "from " + timeText (cursor);
    const juce::String round = transport.isLoopOn() && transport.hasLoop() && transport.startedFrom() < transport.loopEnd() ? ", round the loop" : "";
    if (selectionPlay) return "the selection plays";
    return following ? "playing" + round
                     : "playing prescheduled from " + timeText (transport.startedFrom()) + round;
}

void EditionPage::resized()
{
    auto area = getLocalBounds();
    barArea = area.removeFromTop (barHeight);
    if (editionPanel.isVisible())       // stage 9a: beside the roll, at its right
        editionPanel.setBounds (area.removeFromRight (juce::jmin ((int) EditionPanel::width, area.getWidth() / 2)));
    if (preview.isVisible())            // stage 11d: under the roll
    {
        const int most = juce::jmax (80, area.getHeight() - 140);
        preview.setBounds (area.removeFromBottom (juce::jlimit (80, most, previewHeight)));
    }
    view.setBounds (area);

    auto bar = barArea.withHeight (rowHeight).reduced (10, 7);
    openButton.setVisible (false);              // stage 3b: opening and importing are in the library's panel
    bar.removeFromLeft (4);

    // The second row: the transport at the left, the two menus at the right.
    transportArea = barArea.withTrimmedTop (rowHeight);
    auto row = transportArea.reduced (10, 7).withTrimmedTop (-3).withTrimmedBottom (3);
    playButton.setBounds (row.removeFromLeft (50));
    row.removeFromLeft (4);
    prescheduledButton.setBounds (row.removeFromLeft (66));
    row.removeFromLeft (4);
    selectionButton.setBounds (row.removeFromLeft (68));
    row.removeFromLeft (4);
    stopButton.setBounds (row.removeFromLeft (50));
    row.removeFromLeft (10);
    loopButton.setBounds (row.removeFromLeft (50));
    row.removeFromLeft (12);
    velocityBox.setBounds (row.removeFromRight (134));
    row.removeFromRight (6);
    gridBox.setBounds (row.removeFromRight (120));
    row.removeFromRight (10);
    transportTextArea = row;

    fitButton.setBounds (bar.removeFromRight (44));
    bar.removeFromRight (14);
    downIn.setBounds (bar.removeFromRight (28));
    bar.removeFromRight (4);
    downOut.setBounds (bar.removeFromRight (28));
    bar.removeFromRight (10);
    acrossIn.setBounds (bar.removeFromRight (28));
    bar.removeFromRight (4);
    acrossOut.setBounds (bar.removeFromRight (28));
    bar.removeFromRight (10);
    zoomTextArea = bar.removeFromRight (170);
    bar.removeFromRight (8);
    viewSettingsButton.setBounds (bar.removeFromRight (104));       // stage 4c.2
    bar.removeFromRight (12);
    titleArea = bar;
}

void EditionPage::paint (juce::Graphics& g)
{
    g.fillAll (Theme::background);

    g.setColour (Theme::header);
    g.fillRect (barArea);
    g.setColour (Theme::line);
    g.fillRect (barArea.getX(), barArea.getBottom() - 1, barArea.getWidth(), 1);

    if (view.hasRoll())
    {
        g.setColour (Theme::text);
        g.setFont (Theme::font (14.0f, true));
        const int titleWidth = juce::jmin (titleArea.getWidth(), juce::roundToInt (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), title)) + 14);
        g.drawText (title, titleArea.withWidth (titleWidth), juce::Justification::centredLeft, true);
        g.setColour (Theme::textMuted);
        g.setFont (Theme::font (12.5f));
        g.drawText (detail, titleArea.withTrimmedLeft (titleWidth), juce::Justification::centredLeft, true);
        g.drawText (view.describeView(), zoomTextArea, juce::Justification::centredRight, true);

        g.setColour (notice.isNotEmpty() && noticeIsProblem ? Theme::warning : transport.isPlaying() ? Theme::text : Theme::textMuted);
        g.setFont (Theme::font (13.0f));
        // Stage 4e.5: words that are too long for the one line go onto two smaller ones, so that a notice can be read whole.
        if (const auto words = transportText(); juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), words) <= (float) transportTextArea.getWidth())
            g.drawText (words, transportTextArea, juce::Justification::centredLeft, true);
        else
        {
            g.setFont (Theme::font (11.5f));
            g.drawFittedText (words, transportTextArea.expanded (0, 3), juce::Justification::centredLeft, 2, 0.85f);
        }
        return;
    }

    // Nothing open yet.
    const int width = juce::jmin (560, getWidth() - 80);
    if (width < 120) return;
    auto column = getLocalBounds().withTrimmedTop (barHeight).withSizeKeepingCentre (width, 160);

    g.setColour (Theme::text);
    g.setFont (Theme::font (22.0f, true));
    g.drawText ("Library and edition", column.removeFromTop (32), juce::Justification::centredLeft, true);
    g.setColour (problem.isNotEmpty() ? Theme::warning : Theme::textMuted);
    g.setFont (Theme::font (14.0f));
    g.drawFittedText (problem.isNotEmpty() ? problem
                                           : juce::String::fromUTF8 ("Open a bach.roll text file: the Open\xe2\x80\xa6 button above, File > Open (\xe2\x8c\x98O), "
                                                                     "or drop the file on this window."),
                      column.removeFromTop (60), juce::Justification::topLeft, 3);
    g.setColour (Theme::textMuted);
    g.setFont (Theme::font (12.5f));
    g.drawFittedText ("The roll is shown as bach.roll shows it and plays on the conTimbre ePlayer. "
                      "The library arrives at step 3, editing at step 4.",
                      column, juce::Justification::topLeft, 4);
}

// --- Stage 4a: the roll as a document -----------------------------------------------

bool EditionPage::change (const juce::String& what, const std::function<bool (maket::Roll&, maket::RollSelection&)>& how, bool partOfARun)
{
    if (! view.hasRoll()) return false;
    maket::Roll next = *document;
    auto nextSelection = selection;
    if (! how (next, nextSelection)) return false;

    maket::edit::dropLoneGroups (next);     // stage 4d.2: a group left with one chord is no group
    maket::edit::fit (next, nextSelection);
    auto after = std::make_shared<const maket::Roll> (std::move (next));
    // Stage 4c.1: the same key again within a moment, with nothing else done in between, goes on with the step
    // of the first press: one undo takes the whole run back.
    const auto now = juce::Time::getMillisecondCounter();
    const bool goesOn = partOfARun && what == runWhat && runEndedWith == document && now - runAt < 700;
    if (! (goesOn && history.extendLast (after, nextSelection)))
        history.record ({ document, after, selection, nextSelection, what });
    runWhat = partOfARun ? what : juce::String();
    runEndedWith = after;
    runAt = now;
    document = after;
    selection = nextSelection;
    applied();
    return true;
}

void EditionPage::applied()
{
    if (! keepSlotWindow) slotWindow.close();       // stage 4e.3: the roll changed under the window
    maket::edit::fit (*document, selection);
    view.hideDilation();                    // the rectangle belonged to the roll as it was
    view.updateRoll (*document);
    view.setSelection (selection);
    showEngines();                          // stage 4e.1: the engines are in the roll, so undo and redo move them too
    changed();
}

void EditionPage::changed()
{
    detail = facts (*document);
    transportBehind = true;                 // heard from the next play on
    unkept = true;
    keepLater.startTimer (400);             // kept a moment later, so that a run of changes is written once
    if (preview.isVisible()) previewLater.startTimer (500);     // stage 11d: the engraved preview follows
    if (transport.isPlaying()) setNotice ("The change is heard from the next play.");
    repaint (barArea);
    view.refreshProportions();              // stage 13a.2: the snippet may have another length now
    selectionChanged();
}

// --- Stage 13a.2: the proportion strip of the roll ----------------------------------

maket::ProportionStrip EditionPage::freshStrip()
{
    maket::ProportionStrip fresh;
    fresh.frame = "snippet";
    return fresh;
}

maket::ProportionFrame EditionPage::stripFrame() const
{
    // While notes are dragged the frame stays as it was when the drag began: the last note of the snippet would
    // else pull the lines along that it is to catch on.
    const auto& roll = dragBase != nullptr ? dragBase : document;
    return strip.frameInRoll (roll != nullptr ? roll->length() : 0.0);
}

juce::String EditionPage::stripFrameName (const maket::ProportionFrame& f) const
{
    if (f.key == "span") return "the span";
    if (f.key == "notes") return strip.notesName.isNotEmpty() ? "the " + strip.notesName : juce::String ("the notes");
    return "the snippet";
}

void EditionPage::showStrip (const maket::ProportionStrip& next, bool tell)
{
    strip = next;
    view.setProportionStripShown (strip.shown);
    view.refreshProportions();
    if (tell && onProportionsChanged) onProportionsChanged (strip.toVar());
    refreshInspector();
    if (onEditStateChanged) onEditStateChanged();
}

void EditionPage::stripChanged (const maket::ProportionStrip& given, bool finished, const juce::String& what)
{
    const auto next = given;        // (it may be the page's own strip that comes back)
    if (! finished)
    {
        // A drag on the strip goes on: shown at once, a step to undo when it ends.
        if (stripBefore == nullptr) stripBefore = std::make_shared<const maket::ProportionStrip> (strip);
        strip = next;
        view.refreshProportions();
        return;
    }
    const auto before = stripBefore != nullptr ? stripBefore : std::make_shared<const maket::ProportionStrip> (strip);
    stripBefore = nullptr;
    if (what.isEmpty() || *before == next)
    {
        // The drag came to nothing.
        strip = next;
        view.refreshProportions();
        return;
    }
    runWhat.clear();        // (a run of key presses does not go on through this step)
    history.record ({ document, document, selection, selection, what, before, std::make_shared<const maket::ProportionStrip> (next) });
    showStrip (next, true);
}

void EditionPage::setProportions (const juce::var& kept)
{
    auto read = freshStrip();
    if (! kept.isVoid())
        read.readVar (kept, "snippet", [] (const juce::String& key) { return key == "snippet" || key == "span" || key == "notes"; });
    stripBefore = nullptr;
    showStrip (read, false);
}

void EditionPage::toggleStrip()
{
    if (document == nullptr) return;
    auto next = strip;
    next.shown = ! next.shown;
    stripChanged (next, true, next.shown ? "Show the proportion strip" : "Hide the proportion strip");
}

void EditionPage::markAtPlayhead()
{
    if (document == nullptr) return;
    if (! strip.shown) toggleStrip();
    view.proportions().newMarkAtPlayhead();
}

bool EditionPage::canFrameSelection() const
{
    if (document == nullptr) return false;
    const auto sum = maket::edit::summary (*document, selection);
    return sum.notes > 0 && sum.lastEnd - sum.firstOnset >= maket::ProportionStrip::shortest;
}

void EditionPage::frameSelection()
{
    if (document == nullptr) return;
    const auto sum = maket::edit::summary (*document, selection);
    if (sum.notes == 0) { setNotice ("Select the notes the strip is to measure first.", true); return; }
    if (sum.lastEnd - sum.firstOnset < maket::ProportionStrip::shortest) { setNotice ("Those notes are too short together for the strip to measure: under 10 ms.", true); return; }
    auto next = strip;
    next.shown = true;
    next.frameNotes (sum.firstOnset, sum.lastEnd, juce::String (sum.notes) + (sum.notes == 1 ? " note" : " notes"));
    stripChanged (next, true, "The selected notes as the strip's frame");
    setNotice ("The strip measures the " + strip.notesName + ": from " + ProportionStripView::timeText (strip.notesStart) + " to " + ProportionStripView::timeText (strip.notesEnd)
               + ". It keeps that stretch when the notes are moved.");
}

void EditionPage::stripTargets (std::vector<double>& holds, std::vector<double>& lines) const
{
    holds.clear();
    lines.clear();
    // Control held leaves a note between all lines, as it always did; in musical time the beat grid holds the notes.
    if (! strip.shown || ! strip.snap || onBeatGrid() || juce::ModifierKeys::currentModifiers.isCtrlDown()) return;
    holds = view.proportions().catchHolds();
    lines = view.proportions().catchLines();
}

maket::Catch EditionPage::stripCatch (double ms) const
{
    std::vector<double> holds, lines;
    stripTargets (holds, lines);
    if (holds.empty()) return {};
    return maket::catchTime (ms, holds, lines, view.catchReachMs());
}

// --- Stage 4b: the mouse on notes ---------------------------------------------------


double EditionPage::pitchGrid() const
{
    return snapsPitch() ? 200.0 / juce::jmax (1, view.toneDivision()) : 0.0;
}

void EditionPage::beginDrag()
{
    dragBase = document;
    dragSelection = selection;
    velocityDragged = 0;
    dragOfNewPoint = false;
}

void EditionPage::drag (const RollView::NoteDrag& how)
{
    if (dragBase == nullptr) return;
    using Kind = RollView::NoteDrag::Kind;
    maket::Roll next = *dragBase;
    auto chosen = dragSelection;
    const double grid = pitchGrid();
    bool any = false;
    bool movedAlongBeats = false;       // stage 11e: the notes were moved in musical time, so they are on their lines already
    // Stage 13a.2: what the proportion strip does to this drag. The stretch of the dragged notes (from where the
    // first begins to where the last one ends) is tried at both ends; the frame's ends and the marks hold first,
    // the drawn lines after them. Where the strip catches, the even grid is left out for this move.
    maket::Catch onStrip;
    const auto stretchWas = maket::edit::summary (*dragBase, dragSelection);
    bool tailDragged = false;

    if (how.kind == Kind::marker)
    {
        // Stage 4f.2: a marker dragged, made anew from the roll as it was when the drag began.
        double to = how.ms;
        // Stage 13a.2: the proportion strip catches a marker first; where it does not, the notes do as before.
        onStrip = stripCatch (to);
        if (onStrip.caught())           to += onStrip.shift;
        else if (how.snapWithin > 0.0)  to = maket::markers::snapTarget (next, to, how.snapWithin);
        if (strip.shown) view.proportions().setReadout (view.proportions().readoutFor ("marker", juce::jmax (0.0, to)), juce::jmax (0.0, to));
        int at = -1;
        if (how.markerCopies)           at = maket::markers::duplicate (next, how.marker, to);
        else if (how.markerMode == 2)   at = maket::markers::stretchBefore (next, how.marker, to);
        else if (how.markerMode == 1)   at = maket::markers::moveWithAfter (next, how.marker, to);
        else                            at = maket::markers::move (next, how.marker, to);
        document = std::make_shared<const maket::Roll> (std::move (next));
        selection = {};
        if (at >= 0) selection.markers.insert (at);        // stage 4f.3: the dragged marker (or its copy) is what is selected
        view.updateRoll (*document);
        view.setSelection (selection);
        return;
    }
    if (how.kind == Kind::voiceSpace)
    {
        // Stage 4f.1: the space before a voice or after it.
        maket::voices::changeSpacing (next, how.spaceVoice, how.spaceAfter, how.units);
        document = std::make_shared<const maket::Roll> (std::move (next));
        view.updateRoll (*document);
        view.setSelection (selection);
        return;
    }

    switch (how.kind)
    {
        case Kind::voiceSpace: case Kind::marker: break;       // (done above)
        case Kind::notes:
            if (how.copy) any |= maket::edit::copyNotes (next, chosen, how.copyIntoSameChords);
            if (how.trim) any |= maket::edit::trimStart (next, chosen, how.ms);
            else
            {
                // Stage 11e: in musical time the notes go along the beats. The first of them lands on the line
                // nearest to where it is dragged, and the others keep their distance from it in the music, so that
                // every note keeps its note value where the tempo differs. Control held: as in linear time.
                const double first = maket::edit::firstOnset (next, chosen);
                const bool alongBeats = onBeatGrid() && first >= 0.0 && ! juce::ModifierKeys::currentModifiers.isCtrlDown() && ! juce::exactlyEqual (how.ms, 0.0);
                if (! alongBeats && stretchWas.notes > 0 && ! juce::exactlyEqual (how.ms, 0.0))
                {
                    std::vector<double> holds, lines;
                    stripTargets (holds, lines);
                    if (! holds.empty())
                        onStrip = maket::catchStretch (stretchWas.firstOnset + how.ms, stretchWas.lastEnd + how.ms, holds, lines, view.catchReachMs());
                }
                maket::edit::Move by;
                by.ms = alongBeats ? 0.0 : how.ms + onStrip.shift;
                by.cents = how.cents;
                by.pitchGrid = grid;
                by.mayChangeVoice = how.mayChangeVoice;
                if (alongBeats)
                {
                    const auto map = view.clock();
                    const double wholes = map.wholesAt (view.timeGrid().snap (juce::jmax (0.0, first + how.ms))) - map.wholesAt (first);
                    any |= maket::edit::retime (next, chosen, [&map, wholes] (double ms) { return map.msAt (map.wholesAt (ms) + wholes); });
                    movedAlongBeats = true;
                }
                any |= maket::edit::move (next, chosen, by, &view.layout());
            }
            break;
        case Kind::tail:
            // (Stage 13a.2: the end of the note that ends last is what the strip catches.)
            if (! how.trim && stretchWas.notes > 0 && ! juce::exactlyEqual (how.ms, 0.0)) onStrip = stripCatch (stretchWas.lastEnd + how.ms);
            any |= how.trim ? maket::edit::trimEnd (next, chosen, how.ms) : maket::edit::changeDuration (next, chosen, how.ms + onStrip.shift);
            any |= maket::edit::moveTail (next, chosen, how.cents, grid);
            break;
        case Kind::velocity:
            any |= maket::edit::changeVelocity (next, chosen, how.velocity);
            velocityDragged = juce::roundToInt (how.velocity);
            break;
        case Kind::points:          // stage 4e.2
        {
            // (Stage 13a.2: a selected tail that is dragged catches on the strip as the end of its note; where
            // several are dragged, the one that ends last.)
            const auto tailsWere = maket::edit::summary (*dragBase, maket::edit::notesOfTails (dragSelection));
            tailDragged = tailsWere.notes > 0 && ! how.trim;
            if (tailDragged && ! juce::exactlyEqual (how.ms, 0.0)) onStrip = stripCatch (tailsWere.lastEnd + how.ms);
            any |= maket::edit::movePoints (next, chosen, how.ms + onStrip.shift, how.cents, grid, how.trim);
            dragOfNewPoint = how.newPoint;
            break;
        }
        case Kind::slope:
            any |= maket::edit::changeSlope (next, how.slopeNote, how.slopePoint, how.slope);
            break;
        case Kind::dilation:
            any |= maket::edit::dilateTime (next, chosen, how.timeFactor, how.fixedMs, how.rightMs);
            any |= maket::edit::dilatePitch (next, chosen, how.pitchFactor, how.fixedUnits, view.layout());
            if (! juce::exactlyEqual (how.ms, 0.0) || ! juce::exactlyEqual (how.cents, 0.0))
            {
                maket::edit::Move by;
                by.ms = how.ms;
                by.cents = how.cents;
                by.pitchGrid = grid;
                by.mayChangeVoice = how.mayChangeVoice;
                any |= maket::edit::move (next, chosen, by, &view.layout());
            }
            break;
    }

    // Stage 4c.2: onto the time grid. bach snaps when the mouse is let go; here the notes show at once where they
    // will lie. As in bach, the control key held leaves them between the lines (so a trim never snaps).
    if (any && ! onStrip.caught() && ! juce::ModifierKeys::currentModifiers.isCtrlDown() && ! juce::exactlyEqual (how.ms, 0.0))
    {
        const auto step = view.timeGrid();      // (stage 11e: the beat grid in musical time)
        if (how.kind == Kind::notes && ! how.trim)
        {
            if (! movedAlongBeats && snapsOnsets()) maket::edit::snapOnsets (next, chosen, step);
            if (! movedAlongBeats && snapsTails())  maket::edit::snapTails (next, chosen, step);
        }
        else if (how.kind == Kind::tail && ! how.trim && snapsTails())
            maket::edit::snapTails (next, chosen, step);
        else if (how.kind == Kind::points && ! how.trim && snapsTails())
            maket::edit::snapTails (next, maket::edit::notesOfTails (chosen), step);        // a selected tail, as the tail of a selected note
    }

    // Back where the drag began: the roll as it was.
    document = any ? std::make_shared<const maket::Roll> (std::move (next)) : dragBase;
    selection = any ? chosen : dragSelection;
    view.updateRoll (*document);
    view.setSelection (selection);
    // Stage 13a.2: while notes or an end are dragged, the strip says where they lie in its frame.
    if (strip.shown && (how.kind == Kind::notes || how.kind == Kind::tail || tailDragged) && ! how.trim)
    {
        auto& part = view.proportions();
        const auto now = maket::edit::summary (*document, tailDragged ? maket::edit::notesOfTails (selection) : selection);
        const bool atEnd = how.kind == Kind::tail || tailDragged || (onStrip.caught() && onStrip.end);
        const double at = atEnd ? now.lastEnd : now.firstOnset;
        if (now.notes > 0 && any) part.setReadout (part.readoutFor (atEnd ? "end" : "start", at), at);
        else                      part.setReadout ({}, 0.0);
    }
    refreshInspector();
}

void EditionPage::endDrag (const juce::String& what)
{
    velocityDragged = 0;
    view.proportions().setReadout ({}, 0.0);        // stage 13a.2
    if (dragBase == nullptr) return;
    const auto base = dragBase;
    dragBase = nullptr;
    if (document == base) { view.refreshProportions(); refreshInspector(); return; }       // nothing moved in the end
    // Stage 4e.2, as bach: a glide point made and dragged on in one press is one step to undo.
    if (! (dragOfNewPoint && history.extendLast (document, selection)))
        history.record ({ base, document, dragSelection, selection, what });
    dragOfNewPoint = false;
    changed();
}

void EditionPage::deleteSelection()
{
    if (selection.isEmpty()) { setNotice ("Nothing is selected."); return; }
    if (! selection.markers.empty())
    {
        // Stage 4f.3, as bach: the selected markers go.
        const auto chosen = selection.markers;
        change (chosen.size() == 1 ? "Delete Marker" : "Delete Markers", [&chosen] (maket::Roll& roll, maket::RollSelection& now)
        {
            bool any = false;
            for (auto it = chosen.rbegin(); it != chosen.rend(); ++it) any = maket::markers::remove (roll, *it) || any;     // from the last one back
            now = {};
            return any;
        });
        return;
    }
    if (! selection.texts.empty())
    {
        // Stage 4e.6, as bach: the selected dynamics, lyrics and annotations go.
        const auto chosen = selection.texts;
        if (! change ("Delete", [&chosen] (maket::Roll& roll, maket::RollSelection&)
            {
                bool done = false;
                for (const auto& text : chosen)
                {
                    bool changed = false;
                    maket::dynamics::setText (roll, text.voice, text.chord, (maket::dynamics::Kind) text.kind, {}, changed);
                    done = done || changed;
                }
                return done;
            }))
            setNotice ("Nothing was deleted: the chord is locked");
        return;
    }
    if (! selection.points.empty())
    {
        // Stage 4e.2, as bach: the selected glide points go; a selected tail goes back to the pitch of its note.
        if (! change ("Delete glide points", [] (maket::Roll& roll, maket::RollSelection& chosen) { return maket::edit::removePoints (roll, chosen); }))
            setNotice ("Nothing to take away there.");
        return;
    }
    if (! change ("Delete", [] (maket::Roll& roll, maket::RollSelection& chosen) { return maket::edit::removeNotes (roll, chosen); }))
        setNotice ("What is locked stays.");
}

// --- Stage 4d.1: copy and paste, align, distribute, legato, ripple delete -------------

namespace
{
    /** What was copied last, in whichever roll: one copy for all of Maket, as bach has one for all of Max. */
    maket::edit::Clip& clipboard()
    {
        static maket::edit::Clip clip;
        return clip;
    }

    juce::String countOfNotes (int notes)
    {
        return notes == 1 ? juce::String ("1 note") : juce::String (notes) + " notes";
    }

    /** Stage 4e.5: what was copied last from a slot; and whether that, or notes, was copied last of all: as in bach
        there is one copy at a time, and Paste gives what was copied last. */
    maket::slots::SlotClip& slotClipboard()
    {
        static maket::slots::SlotClip clip;
        return clip;
    }
    bool& slotCopiedLast()
    {
        static bool last = false;
        return last;
    }
}

bool EditionPage::canPasteSlot()    { return ! slotClipboard().isEmpty(); }

void EditionPage::copySlotOf (const maket::NoteRef& from, int number)
{
    if (document == nullptr) return;
    auto clip = number > 0 ? maket::slots::copySlot (*document, from, number) : maket::slots::copyAllSlots (*document, from);
    if (clip.isEmpty()) { setNotice ("Nothing to copy."); return; }
    // (The words name the slot as the voice shows it: "gain", not the table's "depth".)
    if (number > 0)
        if (const auto label = maket::slots::shownSlot (*document, from.voice, plan(), number).label; label.isNotEmpty()) clip.entries.front().name = label;
    slotClipboard() = clip;
    slotCopiedLast() = true;
    markersCopiedLast() = false;
    setNotice ("Copied " + clip.describe());
}

bool EditionPage::copyOfSlotWindow (bool cut)
{
    // bach's Cmd-C and Cmd-X with a slot window open: the slot's content; of a curve with selected points, those.
    if (document == nullptr || ! slotWindow.isOpen()) return false;
    const int number = slotWindow.slotNumber();
    const auto owner = slotOwner;
    const bool somePoints = slotWindow.hasChosenPoints();
    auto clip = somePoints ? maket::slots::copyPoints (*document, owner, number, slotWindow.chosenCurvePoints())
                           : maket::slots::copySlot (*document, owner, number);
    if (clip.isEmpty()) { setNotice ("Nothing to copy."); return true; }
    if (const auto label = maket::slots::shownSlot (*document, owner.voice, plan(), number).label; label.isNotEmpty()) clip.entries.front().name = label;
    slotClipboard() = clip;
    slotCopiedLast() = true;
    markersCopiedLast() = false;
    if (! cut) { setNotice ("Copied " + clip.describe()); return true; }

    if (maket::edit::isLocked (*document, owner)) { setNotice ("Copied; the note is locked"); return true; }
    if (somePoints)
    {
        // (The window's own way of deleting its selected points: one step for Undo, the window stays.)
        slotWindow.deleteChosenPoints();
        setNotice ("Cut " + clip.describe());
        return true;
    }
    keepSlotWindow = true;
    const bool done = change ("Cut a slot", [owner, number] (maket::Roll& roll, maket::RollSelection&) { return maket::slots::emptySlot (roll, owner, number); });
    keepSlotWindow = false;
    if (done) showSlot (number, false);
    setNotice (done ? "Cut " + clip.describe() : "Copied " + clip.describe());
    return true;
}

void EditionPage::copyAllSlots()
{
    if (! view.hasRoll()) return;
    if (! slotWindow.isOpen()) { copySelection (false); return; }
    copySlotOf (slotOwner, 0);
}

void EditionPage::pasteKeeping()
{
    if (! view.hasRoll()) return;
    if (slotCopiedLast() && ! slotClipboard().isEmpty()) pasteSlotClip (0, true);
    else pasteClip (Paste::atMouse);
}

void EditionPage::pasteSlotClip (int into, bool keepBetween)
{
    if (document == nullptr) return;
    const auto clip = slotClipboard();
    if (clip.isEmpty()) { setNotice ("Nothing was copied from a slot yet."); return; }
    using What = maket::slots::SlotClip::What;

    // Copied points go into the open curve, at the mouse's place (bach); away from the curve: at the times they
    // were copied from.
    if (clip.what == What::points && into == 0 && slotWindow.showsCurve())
    {
        const int number = slotWindow.slotNumber();
        if (! maket::slots::fits (*document, clip, number)) { setNotice ("The copied points do not fit this slot"); return; }
        const auto curve = slotWindow.curve();
        auto points = curve.points;
        double at = 0.0;
        if (! slotWindow.curveMouseAcross (at))
        {
            // (The clip counts its first point in milliseconds, or in parts of a domain.)
            const auto& entry = clip.entries.front();
            at = entry.alongTheNote ? curve.frame.fromMs (clip.firstX, curve.noteLength)
                                    : curve.frame.xLow + clip.firstX * (curve.frame.xHigh - curve.frame.xLow);
        }
        if (! maket::slots::pastePoints (points, clip, curve.frame, curve.noteLength, at, keepBetween))
        {
            setNotice ("Not pasted: after the note's end");
            return;
        }
        if (takeCurve (points, "Paste curve points"))
        {
            slotWindow.setCurvePoints (points);
            setNotice ("Pasted " + clip.describe());
        }
        return;
    }

    std::vector<maket::NoteRef> notes (selection.notes.begin(), selection.notes.end());
    if (notes.empty()) { setNotice ("Select the notes to paste to"); return; }
    maket::slots::Pasted pasted;
    juce::String whyNot;
    const int openSlotNumber = slotWindow.isOpen() ? slotWindow.slotNumber() : 0;
    keepSlotWindow = openSlotNumber > 0;
    const bool done = change (clip.what == What::allSlots ? "Paste all slots" : clip.what == What::points ? "Paste curve points" : "Paste a slot",
                              [&] (maket::Roll& roll, maket::RollSelection&)
    {
        const auto result = maket::slots::paste (roll, notes, clip, into, keepBetween, pasted);
        if (result.failed()) whyNot = result.getErrorMessage();
        return result.wasOk();
    });
    keepSlotWindow = false;
    if (! done) { setNotice (whyNot.isNotEmpty() ? whyNot : juce::String ("Nothing was pasted")); return; }
    if (openSlotNumber > 0) showSlot (openSlotNumber, false);
    auto words = "Pasted to " + countOfNotes (pasted.notes);
    if (pasted.otherEngine > 0) words << "; " << pasted.otherEngine << " of another engine: shared slots only";
    else if (pasted.leftOut > 0) words << "; " << pasted.leftOut << (pasted.leftOut == 1 ? " slot" : " slots") << " did not fit";
    else if (pasted.locked > 0) words << "; " << pasted.locked << " locked";
    setNotice (words);
}

bool EditionPage::canPaste()
{
    return ! clipboard().isEmpty() || (markersCopiedLast() && ! markerClipboard().isEmpty());
}

void EditionPage::copySelection (bool cut)
{
    if (! view.hasRoll()) return;
    // Stage 4e.5, as bach: with a slot window open, Copy and Cut are about that slot.
    if (copyOfSlotWindow (cut)) return;
    slotCopiedLast() = false;
    if (selection.isEmpty()) { setNotice ("Nothing is selected."); return; }
    if (! selection.markers.empty())
    {
        // Stage 11a: the selected markers are what is copied; Paste then gives markers.
        markerClipboard() = maket::markers::copy (*document, selection.markers);
        markersCopiedLast() = true;
        const auto words = markerClipboard().describe();
        if (! cut) { setNotice ("Copied " + words + "."); return; }
        const auto chosen = selection.markers;
        change (chosen.size() == 1 ? "Cut Marker" : "Cut Markers", [&chosen] (maket::Roll& roll, maket::RollSelection& now)
        {
            now = {};
            return maket::markers::removeAll (roll, chosen) > 0;
        });
        setNotice ("Cut " + words + ".");
        return;
    }
    markersCopiedLast() = false;
    clipboard() = maket::edit::copy (*document, selection);
    const auto count = countOfNotes (clipboard().numNotes());
    if (! cut) { setNotice ("Copied " + count + "."); return; }
    if (change ("Cut", [] (maket::Roll& roll, maket::RollSelection& chosen) { return maket::edit::removeNotes (roll, chosen); }))
        setNotice ("Cut " + count + ".");
    else
        setNotice ("Copied " + count + "; what is locked stays.");
}

void EditionPage::pasteAt (bool keepOnsets, double ms, int firstVoice, bool replacing)
{
    const auto& clip = clipboard();
    const double grid = snapsPitch() ? pitchGrid() : 0.0;
    const auto timeStep = view.timeGrid();      // (stage 11e: the beat grid in musical time)
    const bool onsets = snapsOnsets(), tails = snapsTails();
    const bool done = change (replacing ? "Paste in place of the selection" : "Paste", [=, &clip] (maket::Roll& roll, maket::RollSelection& chosen)
    {
        if (replacing) maket::edit::removeNotes (roll, chosen);
        if (! maket::edit::paste (roll, chosen, clip, keepOnsets, ms, firstVoice)) return false;
        // As bach (`snap_onset_tail_pitch_to_grid_for_selection_if_needed`): what was pasted goes onto the grids that are on.
        if (onsets) maket::edit::snapOnsets (roll, chosen, timeStep);
        if (tails)  maket::edit::snapTails (roll, chosen, timeStep);
        if (grid > 0.0) maket::edit::snapPitches (roll, chosen, grid);
        return true;
    });
    if (done) setNotice ("Pasted " + countOfNotes ((int) selection.notes.size()) + ".");
    else      setNotice ("Nothing was pasted: the copy would land below the roll's last voice.");
}

void EditionPage::pasteClip (Paste how)
{
    if (! view.hasRoll()) return;
    // Stage 4e.5, as bach: when a slot was copied last, Paste gives it to the selected notes.
    if (how == Paste::atMouse && slotCopiedLast() && ! slotClipboard().isEmpty()) { pasteSlotClip (0, false); return; }
    if (markersCopiedLast() && ! markerClipboard().isEmpty())
    {
        // Stage 11a: markers were copied last. They land with the first one under the mouse (at the playhead when
        // the mouse is not over the paper); "in place" at the times they came from; "replace" in place of the
        // selected markers, the first at the first of those.
        const auto place = view.mousePlace();
        const auto& clip = markerClipboard();
        const bool keep = how == Paste::inPlace;
        double at = place.voice >= 0 ? place.ms : view.playhead();
        std::set<int> away;
        if (how == Paste::replace)
        {
            if (selection.markers.empty()) { setNotice ("No marker is selected: this paste puts the copied markers in place of the selected ones."); return; }
            away = selection.markers;
            at = document->markers[(size_t) *away.begin()].position;
            for (const int each : away) at = juce::jmin (at, document->markers[(size_t) each].position);
        }
        at = juce::jmax (0.0, at);
        change (clip.markers.size() == 1 ? "Paste Marker" : "Paste Markers", [&] (maket::Roll& roll, maket::RollSelection& now)
        {
            if (! away.empty()) maket::markers::removeAll (roll, away);
            now = {};
            now.markers = maket::markers::paste (roll, clip, keep, at);
            return ! now.markers.empty();
        });
        setNotice ("Pasted " + clip.describe() + (keep ? " at the times they were copied from." : " from " + juce::String (juce::roundToInt (at)) + " ms on."));
        return;
    }
    if (clipboard().isEmpty()) { setNotice ("Nothing was copied yet."); return; }
    const auto mouse = view.mousePlace();
    if (how == Paste::replace)
    {
        double first = 0.0, last = 0.0;
        if (! maket::edit::onsetSpan (*document, selection, first, last))
        {
            setNotice ("Nothing is selected: this paste puts the copy in place of the selection.");
            return;
        }
        pasteAt (false, first, maket::edit::topmostVoice (selection), true);
    }
    else if (how == Paste::inPlace)
        pasteAt (true, 0.0, mouse.voice, false);            // away from the paper: the voices they came from
    else if (mouse.voice >= 0)
        pasteAt (false, mouse.ms, mouse.voice, false);
    else
        pasteAt (false, view.playhead(), -1, false);        // the mouse is not over the paper (the menu bar was used): at the playhead
}

void EditionPage::alignSelection()
{
    if (! view.hasRoll()) return;
    if (selection.isEmpty()) { setNotice ("Nothing is selected."); return; }
    if (! change ("Align in time", [] (maket::Roll& roll, maket::RollSelection& chosen) { return maket::edit::alignOnsets (roll, chosen); }))
        setNotice ("Nothing to align: select chords that start at different times (what is locked stays).");
}

void EditionPage::distributeSelection()
{
    if (! view.hasRoll()) return;
    if (selection.isEmpty()) { setNotice ("Nothing is selected."); return; }
    if (! change ("Distribute in time", [] (maket::Roll& roll, maket::RollSelection& chosen) { return maket::edit::distributeOnsets (roll, chosen); }))
        setNotice ("Nothing to distribute: select three chords or more (the first and the last stay where they are).");
}

void EditionPage::legatoSelection()
{
    if (! view.hasRoll()) return;
    if (selection.isEmpty()) { setNotice ("Nothing is selected."); return; }
    if (! change ("Legato", [] (maket::Roll& roll, maket::RollSelection& chosen) { return maket::edit::legato (roll, chosen); }))
        setNotice ("Nothing changed: these notes already last until the next chord of their voice, or have none after them.");
}

void EditionPage::rippleDeleteSelection()
{
    if (! view.hasRoll()) return;
    if (selection.isEmpty()) { setNotice ("Nothing is selected."); return; }
    if (! change ("Ripple delete", [] (maket::Roll& roll, maket::RollSelection& chosen) { return maket::edit::rippleDelete (roll, chosen); }))
        setNotice ("What is locked stays.");
}

// --- Stage 4d.2: groups; align and merge ---------------------------------------------

void EditionPage::toggleGroup()
{
    if (! view.hasRoll()) return;
    if (selection.isEmpty()) { setNotice ("Nothing is selected."); return; }
    auto made = std::make_shared<bool> (false);
    if (change ("Group", [made] (maket::Roll& roll, maket::RollSelection& chosen) { return maket::edit::toggleGroup (roll, chosen, *made); }))
        setNotice (*made ? "Grouped." : "Ungrouped.");
    else
        setNotice ("A group needs two chords or more.");
}

void EditionPage::alignMergeSelection()
{
    if (! view.hasRoll()) return;
    if (selection.isEmpty()) { setNotice ("Nothing is selected."); return; }
    if (! change ("Align and merge", [] (maket::Roll& roll, maket::RollSelection& chosen) { return maket::edit::alignAndMerge (roll, chosen); }))
        setNotice ("Nothing to align or merge: select chords that start at different times, or several chords of one voice (what is locked stays).");
}

// --- Stage 4c.1: the keys on notes ---------------------------------------------------

void EditionPage::noteKey (NoteKey key)
{
    if (! view.hasRoll()) return;
    if (selection.isEmpty()) { setNotice ("Nothing is selected."); return; }
    using K = NoteKey;
    namespace edit = maket::edit;
    const bool showed = view.firstSelectedShows();
    const int division = juce::jmax (1, view.toneDivision());
    const double gridStep = 200.0 / division;
    const double grid = pitchGrid();
    const auto* layout = &view.layout();

    // As bach: with the snap on, an arrow goes from line to line of the time grid, and five times as far is a main line.
    const auto gridStepFor = [this] (bool fast)
    {
        const double step = view.gridStepMs();
        return fast ? juce::jmax (step, view.gridMainMs()) : step;
    };
    // Stage 11e: in musical time an arrow goes from line to line of the beat grid (from beat to beat with the key that
    // goes faster). The first selected note lands on the next line and the others keep their distance from it in the
    // music, so that every note keeps its note value where the tempo differs. An end goes to its own next line.
    const auto alongBeats = [this] (double sign, bool fast, bool ends, bool trim)
    {
        const auto lines = fast ? view.beatsGrid() : view.timeGrid();
        const int direction = sign > 0.0 ? 1 : -1;
        if (ends)
            return change (trim ? "Trim" : "Duration", [lines, direction, trim] (maket::Roll& roll, maket::RollSelection& chosen)
            {
                return edit::retimeEnds (roll, chosen, [&lines, direction] (double ms) { return lines.next (ms, direction); }, trim);
            }, true);
        const double first = edit::firstOnset (*document, selection);
        if (first < 0.0) return false;
        const double target = lines.next (first, direction);
        if (std::abs (target - first) < 1.0e-9) return false;
        const auto clock = view.clock();
        const double wholes = clock.wholesAt (target) - clock.wholesAt (first);
        return change ("Move in time", [clock, wholes] (maket::Roll& roll, maket::RollSelection& chosen)
        {
            return edit::retime (roll, chosen, [&clock, wholes] (double ms) { return clock.msAt (clock.wholesAt (ms) + wholes); });
        }, true);
    };
    const auto inTime = [this, gridStepFor, alongBeats] (double sign, bool fast)
    {
        if (onBeatGrid()) return alongBeats (sign, fast, false, false);
        const double ms = sign * (settings.isOn ("snapOnsets") ? gridStepFor (fast) : edit::keyStepMs (view.horizontalZoom(), fast));
        return change ("Move in time", [ms] (maket::Roll& roll, maket::RollSelection& chosen)
        {
            edit::Move how;
            how.ms = ms;
            return edit::move (roll, chosen, how);
        }, true);
    };
    const auto inLength = [this, gridStepFor, alongBeats] (double sign, bool fast, bool trim)
    {
        if (onBeatGrid()) return alongBeats (sign, fast, true, trim);
        const double ms = sign * (settings.isOn ("snapTails") ? gridStepFor (fast) : edit::keyStepMs (view.horizontalZoom(), fast));
        return change (trim ? "Trim" : "Duration", [ms, trim] (maket::Roll& roll, maket::RollSelection& chosen)
        {
            return trim ? edit::trimEnd (roll, chosen, ms) : edit::changeDuration (roll, chosen, ms);
        }, true);
    };
    // --- Stage 4e.2: with glide points or tails selected the arrows are theirs, as in bach: up and down the pitch
    //     of the points; left and right (with or without the key of "longer") the duration, when only tails are
    //     selected; the trim keys trim. ---
    // --- Stage 4e.6: with dynamics selected, up and down make them a step louder or softer (K48, K49). ---
    if (! selection.texts.empty())
    {
        if (key == K::up)           stepTexts (1);
        else if (key == K::down)    stepTexts (-1);
        else setNotice ("That key is for notes: select notes first.");
        return;
    }
    if (! selection.points.empty())
    {
        const bool tails = edit::onlyTails (selection);
        double cents = 0.0, sign = 0.0;
        bool fast = false, trim = false;
        switch (key)
        {
            case K::up:             cents = gridStep;   break;
            case K::down:           cents = -gridStep;  break;
            case K::octaveUp:       cents = 1200.0;     break;
            case K::octaveDown:     cents = -1200.0;    break;
            case K::later: case K::longer:                      sign = 1.0;  break;
            case K::earlier: case K::shorter:                   sign = -1.0; break;
            case K::laterFast: case K::longerFast:              sign = 1.0;  fast = true; break;
            case K::earlierFast: case K::shorterFast:           sign = -1.0; fast = true; break;
            case K::trimLonger:     sign = 1.0;  trim = true; break;
            case K::trimShorter:    sign = -1.0; trim = true; break;
            case K::trimLongerFast: sign = 1.0;  trim = true; fast = true; break;
            case K::trimShorterFast: sign = -1.0; trim = true; fast = true; break;
            case K::octaveUpVoices: case K::octaveDownVoices:
            case K::pitchC: case K::pitchD: case K::pitchE: case K::pitchF: case K::pitchG: case K::pitchA: case K::pitchB:
            case K::respell: case K::snapToGrid: case K::retranscribe:
                setNotice ("That key is for notes: select notes first.");
                return;
        }
        bool done = false;
        if (! juce::exactlyEqual (cents, 0.0))
            done = change ("Pitch of glide points", [cents] (maket::Roll& roll, maket::RollSelection& chosen)
                           { return edit::movePoints (roll, chosen, 0.0, cents, 0.0, false); }, true);
        else if (! tails)
            { setNotice ("Left and right change a duration: select tails only."); return; }
        else
        {
            const double ms = sign * (settings.isOn ("snapTails") ? gridStepFor (fast) : edit::keyStepMs (view.horizontalZoom(), fast));
            done = change (trim ? "Trim" : "Duration", [ms, trim] (maket::Roll& roll, maket::RollSelection& chosen)
                           { return edit::movePoints (roll, chosen, ms, 0.0, 0.0, trim); }, true);
        }
        if (! done) setNotice ("What is locked stays.");
        else if (! showed) setNotice ({});
        return;
    }

    const auto inPitch = [this, grid, layout] (double cents, bool voices)
    {
        return change (std::abs (cents) >= 1200.0 ? "Octave" : "Pitch", [cents, grid, voices, layout] (maket::Roll& roll, maket::RollSelection& chosen)
        {
            edit::Move how;
            how.cents = cents;
            how.pitchGrid = grid;
            how.mayChangeVoice = voices;
            how.octavesKeepNames = true;
            return edit::move (roll, chosen, how, layout);
        }, true);
    };
    const auto toLetter = [this] (int degree)
    {
        return change ("Pitch name", [degree] (maket::Roll& roll, maket::RollSelection& chosen) { return edit::setPitchClass (roll, chosen, degree); });
    };

    bool done = false;
    switch (key)
    {
        case K::later:              done = inTime (1.0, false); break;
        case K::earlier:            done = inTime (-1.0, false); break;
        case K::laterFast:          done = inTime (1.0, true); break;
        case K::earlierFast:        done = inTime (-1.0, true); break;
        case K::longer:             done = inLength (1.0, false, false); break;
        case K::shorter:            done = inLength (-1.0, false, false); break;
        case K::longerFast:         done = inLength (1.0, true, false); break;
        case K::shorterFast:        done = inLength (-1.0, true, false); break;
        case K::trimLonger:         done = inLength (1.0, false, true); break;
        case K::trimShorter:        done = inLength (-1.0, false, true); break;
        case K::trimLongerFast:     done = inLength (1.0, true, true); break;
        case K::trimShorterFast:    done = inLength (-1.0, true, true); break;
        case K::up:                 done = inPitch (gridStep, false); break;
        case K::down:               done = inPitch (-gridStep, false); break;
        case K::octaveUp:           done = inPitch (1200.0, false); break;
        case K::octaveDown:         done = inPitch (-1200.0, false); break;
        case K::octaveUpVoices:     done = inPitch (1200.0, true); break;
        case K::octaveDownVoices:   done = inPitch (-1200.0, true); break;
        case K::pitchC:             done = toLetter (0); break;
        case K::pitchD:             done = toLetter (1); break;
        case K::pitchE:             done = toLetter (2); break;
        case K::pitchF:             done = toLetter (3); break;
        case K::pitchG:             done = toLetter (4); break;
        case K::pitchA:             done = toLetter (5); break;
        case K::pitchB:             done = toLetter (6); break;
        case K::respell:
            done = change ("Spelling", [division] (maket::Roll& roll, maket::RollSelection& chosen) { return edit::respellNext (roll, chosen, division); });
            if (! done) setNotice ("No other spelling: these pitches can be written in one way only, or the notes are locked.");
            break;
        case K::snapToGrid:
            done = change ("Snap Pitch To Grid", [gridStep] (maket::Roll& roll, maket::RollSelection& chosen) { return edit::snapPitches (roll, chosen, gridStep); });
            if (! done) setNotice ("The selected notes are on the pitch grid already.");
            break;
        case K::retranscribe:
            done = change ("Retranscribe Pitches", [] (maket::Roll& roll, maket::RollSelection& chosen) { return edit::retranscribe (roll, chosen); });
            if (! done) setNotice ("The selected notes are spelled the automatic way already.");
            break;
    }
    // A note that showed is followed when the keys take it out of sight.
    if (done && showed && ! view.firstSelectedShows()) view.revealSelection();
}

// --- Stage 11e: musical time and re-barring ---------------------------------------------

namespace
{
    /** How many chords do not begin on a line of that grid (within half a millisecond). */
    int chordsOffGrid (const maket::Roll& roll, const maket::edit::TimeGrid& grid)
    {
        int off = 0;
        for (const auto& voice : roll.voices)
            for (const auto& chord : voice.chords)
                if (std::abs (grid.snap (chord.onset) - chord.onset) > 0.5) ++off;
        return off;
    }

    /** What the Re-bar window held last, for the next time. */
    struct RebarMemory { juce::String metres = "4/4", bars = "all", tempo = "60"; int how = 0; };
    RebarMemory& lastRebar()
    {
        static RebarMemory memory;
        return memory;
    }
}

void EditionPage::setMusicalTime (bool on, bool tell)
{
    if (! view.hasRoll()) return;
    if (on && tell && ! hasBars())
    {
        setNotice ("This roll has no bars yet, so it has no musical time. Draw the bars first (the paper's menu: Add Bar Line), or lay bars over the notes with Re-bar in the Edition menu.", true);
        return;
    }
    if (on == musicalTime) return;
    musicalTime = on;
    applyViewSettings();
    refreshInspector();
    if (tell)
    {
        if (onMusicalTimeChanged) onMusicalTimeChanged (on);
        if (on)
        {
            const int off = chordsOffGrid (*document, view.timeGrid());
            juce::String said = "Musical time, on a beat grid of " + settings.get ("beatUnits") + ". Notes snap to it (control held: free), moves go along the beats, a bar's tempo takes its notes along.";
            if (off > 0)
                said << " " << juce::String (off) << (off == 1 ? " chord is" : " chords are") << " not on a line: Snap to the Beat Grid (Edition menu) takes them there.";
            setNotice (said);
        }
        else
            setNotice ("Linear time: the even time grid is back, and nothing follows the bars.");
    }
    if (onEditStateChanged) onEditStateChanged();
}

void EditionPage::snapToBeatGrid()
{
    if (! view.hasRoll()) return;
    const auto layout = maket::bars::layout (*document, document->length() + 20000.0);
    if (layout.isEmpty()) { setNotice ("This roll has no bars, so there is no beat grid to snap to.", true); return; }
    std::vector<maket::quantize::Rational> units;
    if (maket::musical::parseUnits (settings.get ("beatUnits"), units).failed()) maket::musical::parseUnits ("1/16", units);
    maket::edit::TimeGrid grid;
    grid.lines = maket::musical::gridLines (layout, units);
    const bool everything = selection.notes.empty() && selection.voice < 0;
    const bool done = change ("Snap to the Beat Grid", [&grid, everything] (maket::Roll& roll, maket::RollSelection& chosen)
    {
        auto which = everything ? maket::edit::everything (roll) : chosen;
        const bool onsets = maket::edit::snapOnsets (roll, which, grid);
        const bool tails = maket::edit::snapTails (roll, which, grid);
        if (! everything) chosen = which;
        return onsets || tails;
    });
    setNotice (done ? juce::String (everything ? "All notes" : "The selected notes") + " begin and end on the nearest lines of the beat grid (" + maket::musical::unitsText (units) + ")."
                    : juce::String (everything ? "All notes" : "The selected notes") + " are on the beat grid already (" + maket::musical::unitsText (units) + "); what is locked stays.");
}

void EditionPage::rebar()
{
    if (! view.hasRoll()) return;
    namespace musical = maket::musical;
    const auto layout = maket::bars::layout (*document);
    const bool hasBarsNow = ! layout.isEmpty();
    auto& memory = lastRebar();
    juce::String words;
    if (hasBarsNow)
    {
        int withMusic = 0;
        for (const auto& bar : layout.bars) withMusic += bar.start < document->length() - 1.0e-6 && bar.end > 0.0 ? 1 : 0;
        words << "The bars of this roll (" << juce::String (withMusic) << " with music in them) are taken out and drawn anew under other time signatures. The music stays the same.\n\n";
    }
    else
        words << "This roll has no bars yet. Bars of one tempo are laid over the notes as they sound, from the start to the last note.\n\n";
    words << "Time signatures: one, such as 3/4, or a row that is taken in turn, such as 3/4 2/4; groups as 2+3/8. When the passage does not end with a whole bar, its last bar gets the signature of what is left.\n\n"
          << "Bars: all, or a passage by the numbers the bars have now: 5-12, 5- (to the end), or one number.\n\n"
          << "Tempo: as it sounds keeps every note where it is, with its note value; where the old tempo changes inside a new bar, that bar gets division markers at its beats. "
             "A new tempo is typed as 72, or as 1/8 144 for another note value than the quarter.";
    auto* w = new juce::AlertWindow ("Re-bar", words, juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("metres", memory.metres, "Time signatures");
    w->addTextEditor ("bars", hasBarsNow ? memory.bars : juce::String ("all"), "Bars");
    juce::StringArray ways;
    if (hasBarsNow)
    {
        ways.add ("As it sounds: no note moves");
        ways.add ("A new tempo: the notes keep their note values and move in time");
    }
    ways.add ("A new tempo: the notes stay where they sound and get other note values");
    w->addComboBox ("how", ways, "Tempo");
    w->getComboBoxComponent ("how")->setSelectedItemIndex (hasBarsNow ? juce::jlimit (0, 2, memory.how) : 0, juce::dontSendNotification);
    w->addTextEditor ("tempo", memory.tempo, "The new tempo");
    w->addButton ("Re-bar", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<juce::AlertWindow> window (w);
    juce::Component::SafePointer<EditionPage> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, window, hasBarsNow] (int answer)
    {
        if (answer == 0 || safe == nullptr || window == nullptr) return;
        auto& page = *safe;
        if (! page.view.hasRoll()) return;
        auto& kept = lastRebar();
        kept.metres = window->getTextEditorContents ("metres").trim();
        kept.tempo = window->getTextEditorContents ("tempo").trim();
        if (hasBarsNow)
        {
            kept.bars = window->getTextEditorContents ("bars").trim();
            kept.how = window->getComboBoxComponent ("how")->getSelectedItemIndex();
        }
        musical::Rebar how;
        how.tempo = ! hasBarsNow ? musical::Rebar::Tempo::notesStay
                  : kept.how == 1 ? musical::Rebar::Tempo::notesMove : kept.how == 2 ? musical::Rebar::Tempo::notesStay : musical::Rebar::Tempo::asItSounds;
        if (const auto r = musical::parseMetres (kept.metres, how.metres); r.failed()) { page.setNotice ("Not re-barred. " + r.getErrorMessage(), true); return; }
        if (const auto r = musical::parseBarRange (window->getTextEditorContents ("bars"), how.fromBar, how.toBar); r.failed()) { page.setNotice ("Not re-barred. " + r.getErrorMessage(), true); return; }
        if (how.tempo != musical::Rebar::Tempo::asItSounds)
        {
            // A tempo without a note value is counted in the beat of the first new time signature.
            if (const auto r = maket::bars::parseTempo (kept.tempo, how.metres.front().beat(), how.figure, how.perMinute); r.failed()) { page.setNotice ("Not re-barred. " + r.getErrorMessage(), true); return; }
        }
        auto facts = std::make_shared<musical::RebarFacts>();
        auto trouble = std::make_shared<juce::String>();
        const bool done = page.change ("Re-bar", [how, facts, trouble] (maket::Roll& roll, maket::RollSelection& chosen)
        {
            const auto r = musical::rebar (roll, how, *facts);
            if (r.failed()) { *trouble = r.getErrorMessage(); return false; }
            chosen.markers.clear();         // (the markers are other ones now)
            return true;
        });
        if (! done) { page.setNotice ("Not re-barred. " + (trouble->isNotEmpty() ? *trouble : juce::String ("Nothing changed.")), true); return; }
        page.setNotice (facts->remark());
    }), true);
}

// --- Stage 4c.2: the View settings -----------------------------------------------------

void EditionPage::applyViewSettings()
{
    view.setGrid (settings.isOn ("gridFixed"), settings.getDouble ("gridPeriod"), settings.getInt ("gridParts"));
    view.setShown (settings.isOn ("showStems"), settings.isOn ("showDurationLines"), settings.isOn ("showGroups"));
    view.setBars (settings.isOn ("showBars"), settings.isOn ("showBeats"), settings.isOn ("showBarTempi"));      // stage 11a
    view.setBeatGrid (musicalTime, settings.get ("beatUnits"));                                                   // stage 11e
    view.setSlotText (settings.isOn ("showSlotText"), settings.getInt ("slotTextSize"));
    // Stage 4e.4: the curves behind the notes.
    std::vector<int> curveSlots;
    juce::StringArray numbers;
    numbers.addTokens (settings.get ("curveSlots"), " ", "");
    for (const auto& word : numbers)
        if (word.getIntValue() > 0) curveSlots.push_back (word.getIntValue());
    view.setCurves (settings.isOn ("showCurves"), curveSlots, settings.getInt ("curveStrength"));
    view.setChordTexts (settings.isOn ("showDynamics"), settings.isOn ("showLyrics"), settings.isOn ("showAnnotations"));
}

void EditionPage::settingsChanged()
{
    applyViewSettings();        // another roll's bar, or the preferences, may have changed them
}

void EditionPage::setSetting (const char* key, const juce::String& value)
{
    const auto result = settings.set (key, value);
    if (result.failed()) { setNotice (result.getErrorMessage()); return; }
    settings.save();
    applyViewSettings();
    if (onEditStateChanged) onEditStateChanged();
}

void EditionPage::showViewSettings()
{
    enum { pitch = 1, onsets, tails, fixedGrid, linearSnap, linearJump, linearSound, stems, lines, groups, slotText, curvesOn, dynamicsOn, lyricsOn, annotationsOn, barsOn, beatsOn, barTempiOn, musicalOn, stripOn, stripFrameNotes, periodFirst = 100, beatUnitsFirst = 700, slotSizeFirst = 400, partsFirst = 200, stepFirst = 300, curveSlotFirst = 500, curveStrengthFirst = 600 };
    static const int periods[] = { 250, 500, 1000, 2000, 5000, 10000 };
    static const int parts[] = { 1, 2, 3, 4, 5, 8, 10, 16 };
    static const int steps[] = { 10, 25, 50, 100, 125, 200, 250, 500, 1000 };
    const auto toggle = [this] (juce::PopupMenu& menu, int id, const char* key, const juce::String& name) { menu.addItem (id, name, true, settings.isOn (key)); };
    const auto numbers = [this] (const int* values, size_t count, int first, const char* key, const juce::String& unit)
    {
        juce::PopupMenu sub;
        const int now = settings.getInt (key);
        bool listed = false;
        for (size_t i = 0; i < count; ++i)
        {
            sub.addItem (first + (int) i, juce::String (values[i]) + unit, true, values[i] == now);
            listed = listed || values[i] == now;
        }
        if (! listed) sub.addItem (first + 99, juce::String (now) + unit + "  (typed in the preferences)", true, true);
        sub.addSeparator();
        sub.addItem (first + 98, "Any other value: Utilities > Preferences > Editing a roll", false, false);
        return sub;
    };

    juce::PopupMenu menu;
    menu.addSectionHeader ("Snap when editing");
    toggle (menu, pitch, "snapPitch", "Pitch to the pitch grid");
    toggle (menu, onsets, "snapOnsets", "Onsets to the time grid");
    toggle (menu, tails, "snapTails", "Ends to the time grid");
    menu.addSectionHeader ("Time grid");
    menu.addItem (fixedGrid, "Follows the zoom, as the ruler", true, ! settings.isOn ("gridFixed"));
    menu.addItem (fixedGrid + 1000, "A fixed size: " + juce::String (settings.getInt ("gridPeriod")) + " ms in " + juce::String (settings.getInt ("gridParts")) + " parts", true, settings.isOn ("gridFixed"));
    menu.addSubMenu ("Period", numbers (periods, std::size (periods), periodFirst, "gridPeriod", " ms"));
    menu.addSubMenu ("Parts of a period", numbers (parts, std::size (parts), partsFirst, "gridParts", ""));
    // Stage 13a.2
    menu.addSectionHeader ("Proportion strip");
    menu.addItem (stripOn, "The proportion strip under the time ruler", document != nullptr, strip.shown);
    menu.addItem (stripFrameNotes, "The selected notes as its frame", canFrameSelection(), false);
    // Stage 11e: musical time, and the note values its beat grid shows.
    static const char* const beatUnitChoices[] = { "1/8", "1/8 1/12", "1/16", "1/16 1/12", "1/16 1/12 1/20", "1/16 1/24", "1/32", "1/32 1/24" };
    menu.addSectionHeader ("Musical time");
    menu.addItem (musicalOn, "This roll is in musical time: the beat grid of its bars", true, musicalTime);
    {
        juce::PopupMenu sub;
        const auto now = settings.get ("beatUnits");
        bool listed = false;
        for (size_t i = 0; i < std::size (beatUnitChoices); ++i)
        {
            sub.addItem (beatUnitsFirst + (int) i, beatUnitChoices[i], true, now == beatUnitChoices[i]);
            listed = listed || now == beatUnitChoices[i];
        }
        if (! listed) sub.addItem (beatUnitsFirst + 99, now + "  (typed in the preferences, or taken from Quantize)", true, true);
        sub.addSeparator();
        sub.addItem (beatUnitsFirst + 98, "Any other list: Utilities > Preferences > Editing a roll", false, false);
        menu.addSubMenu ("Note values of the beat grid", sub);
    }
    menu.addSectionHeader ("Entry note by note");
    menu.addSubMenu ("Time step", numbers (steps, std::size (steps), stepFirst, "linearStep", " ms"));
    toggle (menu, linearSnap, "linearSnap", "By the time grid, when that has a fixed size");
    toggle (menu, linearJump, "linearJump", "Go on to the end of the note");
    toggle (menu, linearSound, "linearSound", "Let the chord sound");
    menu.addSectionHeader ("Show");
    toggle (menu, stems, "showStems", "Stems");
    toggle (menu, lines, "showDurationLines", "Duration lines");
    toggle (menu, groups, "showGroups", "Groups as beams");
    toggle (menu, barsOn, "showBars", "Bars from the markers: lines and numbers");
    toggle (menu, beatsOn, "showBeats", "The beats of those bars");
    toggle (menu, barTempiOn, "showBarTempi", "The tempo of each bar");
    toggle (menu, slotText, "showSlotText", "The text of slot 1 beside the notes");
    {
        // The size of those letters, picked from a list (Joost at the test of 4e.3, in place of "smaller" and "larger").
        juce::PopupMenu sizes;
        const int now = settings.getInt ("slotTextSize");
        bool listed = false;
        for (int size : { 7, 8, 9, 10, 11, 12, 13, 14, 16, 18, 20, 24 })
        {
            sizes.addItem (slotSizeFirst + size, juce::String (size) + " pt", true, size == now);
            listed = listed || size == now;
        }
        if (! listed) sizes.addItem (slotSizeFirst + now, juce::String (now) + " pt", true, true);     // one set under Preferences
        menu.addSubMenu ("   Size of that text", sizes, settings.isOn ("showSlotText"));
    }
    // Stage 4e.6: what the chords say at the staff.
    toggle (menu, dynamicsOn, "showDynamics", "Dynamics");
    toggle (menu, lyricsOn, "showLyrics", "Lyrics");
    toggle (menu, annotationsOn, "showAnnotations", "Annotations");
    // Stage 4e.4: the curves behind the notes, slot by slot.
    toggle (menu, curvesOn, "showCurves", "Curves behind the notes");
    {
        juce::StringArray chosenSlots;
        chosenSlots.addTokens (settings.get ("curveSlots"), " ", "");
        juce::PopupMenu which;
        const auto slotsOfRoll = document != nullptr ? maket::slots::curveSlots (*document) : std::vector<int>();
        const bool projectTable = document != nullptr && maket::slots::follows (*document, plan());
        for (int number : slotsOfRoll)
        {
            const auto* info = document->slot (number);
            auto name = juce::String (number) + "   " + (info != nullptr ? info->name : juce::String());
            if (projectTable)
                if (const auto meaning = plan().describe (number); meaning.isNotEmpty() && meaning != (info != nullptr ? info->name : juce::String()))
                    name << juce::String::fromUTF8 ("   \xc2\xb7   ") << meaning;
            which.addItem (curveSlotFirst + number, name, true, chosenSlots.contains (juce::String (number)));
        }
        if (slotsOfRoll.empty()) which.addItem (curveSlotFirst, "This roll's slot table has no curves", false, false);
        which.addSeparator();
        which.addItem (curveSlotFirst + 40, "All of them", ! slotsOfRoll.empty());
        which.addItem (curveSlotFirst + 41, "None", ! chosenSlots.isEmpty());
        menu.addSubMenu ("   Which slots", which, settings.isOn ("showCurves"));

        juce::PopupMenu strengths;
        const int now = settings.getInt ("curveStrength");
        bool listed = false;
        for (int strength : { 25, 40, 55, 70, 85, 100 })
        {
            strengths.addItem (curveStrengthFirst + strength, juce::String (strength) + " %", true, strength == now);
            listed = listed || strength == now;
        }
        if (! listed) strengths.addItem (curveStrengthFirst + now, juce::String (now) + " %", true, true);
        menu.addSubMenu ("   How strongly", strengths, settings.isOn ("showCurves"));
    }

    juce::Component::SafePointer<EditionPage> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (viewSettingsButton), [safe] (int chosen)
    {
        if (safe == nullptr || chosen == 0) return;
        auto& page = *safe;
        const auto flip = [&page] (const char* key) { page.setSetting (key, page.settings.isOn (key) ? "off" : "on"); };
        if (chosen > slotSizeFirst && chosen <= slotSizeFirst + 100) { page.setSetting ("slotTextSize", juce::String (chosen - slotSizeFirst)); return; }
        if (chosen > curveStrengthFirst && chosen <= curveStrengthFirst + 100) { page.setSetting ("curveStrength", juce::String (chosen - curveStrengthFirst)); return; }
        if (chosen > curveSlotFirst && chosen <= curveSlotFirst + 41)
        {
            // A slot's tick is flipped; "all" names every curve slot of this roll, "none" no slot at all.
            juce::StringArray slotsNow;
            slotsNow.addTokens (page.settings.get ("curveSlots"), " ", "");
            const int number = chosen - curveSlotFirst;
            if (number == 41) slotsNow.clear();
            else if (number == 40)
            {
                if (page.document != nullptr)
                    for (int n : maket::slots::curveSlots (*page.document)) slotsNow.addIfNotAlreadyThere (juce::String (n));
            }
            else if (slotsNow.contains (juce::String (number))) slotsNow.removeString (juce::String (number));
            else slotsNow.add (juce::String (number));
            page.setSetting ("curveSlots", slotsNow.joinIntoString (" "));
            return;
        }
        const auto pick = [&page, chosen] (const int* values, size_t count, int first, const char* key)
        {
            const int index = chosen - first;
            if (index >= 0 && index < (int) count) { page.setSetting (key, juce::String (values[index])); return true; }
            return false;
        };
        switch (chosen)
        {
            case pitch:             flip ("snapPitch"); return;
            case onsets:            flip ("snapOnsets"); return;
            case tails:             flip ("snapTails"); return;
            case fixedGrid:         page.setSetting ("gridFixed", "off"); return;
            case fixedGrid + 1000:  page.setSetting ("gridFixed", "on"); return;
            case linearSnap:        flip ("linearSnap"); return;
            case linearJump:        flip ("linearJump"); return;
            case linearSound:       flip ("linearSound"); return;
            case stems:             flip ("showStems"); return;
            case lines:             flip ("showDurationLines"); return;
            case groups:            flip ("showGroups"); return;
            case barsOn:            flip ("showBars"); return;
            case beatsOn:           flip ("showBeats"); return;
            case barTempiOn:        flip ("showBarTempi"); return;
            case musicalOn:         page.setMusicalTime (! page.inMusicalTime()); return;
            case stripOn:           page.toggleStrip(); return;
            case stripFrameNotes:   page.frameSelection(); return;
            case slotText:          flip ("showSlotText"); return;
            case curvesOn:          flip ("showCurves"); return;
            case dynamicsOn:        flip ("showDynamics"); return;
            case lyricsOn:          flip ("showLyrics"); return;
            case annotationsOn:     flip ("showAnnotations"); return;

            default: break;
        }
        if (chosen >= beatUnitsFirst && chosen < beatUnitsFirst + (int) std::size (beatUnitChoices)) { page.setSetting ("beatUnits", beatUnitChoices[chosen - beatUnitsFirst]); return; }
        if (pick (periods, std::size (periods), periodFirst, "gridPeriod") || pick (parts, std::size (parts), partsFirst, "gridParts")) { page.setSetting ("gridFixed", "on"); return; }
        pick (steps, std::size (steps), stepFirst, "linearStep");
    });
}

// --- Stage 4c.2: entry note by note (bach's linear editing) ------------------------------

void EditionPage::toggleLinearEdit()
{
    if (! view.hasRoll()) return;
    if (linear.on) { leaveLinear(); return; }
    const auto& layout = view.layout();
    // At the first selected note: its voice, its onset, the line or space it is drawn on.
    if (! selection.isEmpty())
    {
        const auto first = *selection.notes.begin();
        const auto* chord = maket::edit::chordAt (*document, first.voice, first.chord);
        const auto* note = maket::edit::noteAt (*document, first);
        if (chord != nullptr && note != nullptr)
        {
            enterLinear (first.voice, chord->onset, maket::notation::spellAs (note->pitchName, note->cents, juce::jmax (1, view.toneDivision())).steps);
            return;
        }
    }
    // Else at the playhead, in the first voice that shows, on the middle of its staves.
    for (const auto& place : layout.voices)
        if (! place.hidden)
        {
            enterLinear (place.voice, view.playhead(), place.clef.middleStep);
            return;
        }
}

void EditionPage::enterLinear (int voice, double ms, int step)
{
    if (! view.hasRoll() || voice < 0 || voice >= (int) document->voices.size()) return;
    const bool began = ! linear.on;
    linear.on = true;
    linear.voice = voice;
    linear.ms = juce::jmax (0.0, ms);
    linear.step = step;
    if (onBeatGrid())                                            linear.ms = view.timeGrid().snap (linear.ms);       // stage 11e
    else if (view.gridIsFixed() && settings.isOn ("linearSnap")) linear.ms = maket::edit::snapMs (linear.ms, view.gridStepMs());
    else linear.ms = std::round (linear.ms);
    // A click near a chord means that chord.
    const int near = maket::edit::chordAtOnset (*document, voice, linear.ms, 3.0 / juce::jmax (0.001, view.horizontalZoom() * 0.1));
    if (near >= 0) linear.ms = document->voices[(size_t) voice].chords[(size_t) near].onset;
    view.grabKeyboardFocus();
    cursorMoved();
    if (began)
        setNotice ("Entry note by note: A to G and the digits put notes at the cursor, N adds a note, + and - alter, the arrows move, Esc ends it.");
    if (onEditStateChanged) onEditStateChanged();
}

void EditionPage::leaveLinear()
{
    if (! linear.on) return;
    linear.on = false;
    view.setLinearCursor (linear);
    setNotice ({});
    if (onEditStateChanged) onEditStateChanged();
}

void EditionPage::cursorMoved()
{
    linear.ms = juce::jmax (0.0, linear.ms);
    view.setLinearCursor (linear);
    view.revealTime (linear.ms);
}

double EditionPage::linearStepMs (bool faster) const
{
    // As bach: by the time grid when that is fixed and the switch says so (a main line with shift), else by the time step (four of them with shift).
    if (view.gridIsFixed() && settings.isOn ("linearSnap")) return faster ? view.gridMainMs() : view.gridStepMs();
    return settings.getDouble ("linearStep") * (faster ? 4.0 : 1.0);
}

double EditionPage::linearDurationFor (int digit) const
{
    const int count = digit == 0 ? 10 : digit;
    if (onBeatGrid())
    {
        // Stage 11e: a digit gives that many steps of the beat grid, from the cursor on.
        const auto lines = view.timeGrid();
        double end = linear.ms;
        for (int i = 0; i < count; ++i) end = lines.next (end, 1);
        return juce::jmax (1.0, end - linear.ms);
    }
    return count * (view.gridIsFixed() && settings.isOn ("linearSnap") ? view.gridStepMs() : settings.getDouble ("linearStep"));
}

void EditionPage::soundChordAt (int voice, double ms)
{
    if (! settings.isOn ("linearSound")) return;
    const int at = maket::edit::chordAtOnset (*document, voice, ms, 0.5);
    if (at < 0) return;
    maket::RollSelection chord;
    maket::edit::addChord (*document, chord, voice, at);
    if (chord.isEmpty()) return;
    if (transport.isPlaying()) stopPlaying();
    const auto notes = maket::edit::onlySelected (*document, chord, true);
    startPlaying (0.0, false, &notes);
}

bool EditionPage::keyPressed (const juce::KeyPress& key)
{
    return linear.on && view.hasRoll() && linearKey (key);
}

bool EditionPage::linearKey (const juce::KeyPress& key)
{
    namespace edit = maket::edit;
    const auto mods = key.getModifiers();
    const bool shift = mods.isShiftDown(), alt = mods.isAltDown(), command = mods.isCommandDown();
   #if JUCE_MAC
    const bool control = mods.isCtrlDown();
   #else
    const bool control = false;             // away from the Mac the control key is the command key
   #endif
    const int code = key.getKeyCode();
    const auto typed = key.getTextCharacter();
    const int division = juce::jmax (1, view.toneDivision());
    const double cursorCents = maket::notation::centsAtStep ((double) linear.step);
    const int voice = linear.voice;
    const auto chordHere = [this, voice] { return edit::chordAtOnset (*document, voice, linear.ms, 0.5); };
    const auto& chords = document->voices[(size_t) voice].chords;

    if (code == juce::KeyPress::escapeKey) { leaveLinear(); return true; }

    // --- The arrows ---
    if (code == juce::KeyPress::leftKey || code == juce::KeyPress::rightKey)
    {
        const double sign = code == juce::KeyPress::rightKey ? 1.0 : -1.0;
        if (command)
        {
            // To the chord before or after; from a chord whose notes end before the next one begins, first to that end (as bach).
            const int here = chordHere();
            if (sign > 0.0)
            {
                int next = -1;
                for (size_t c = 0; c < chords.size() && next < 0; ++c)
                    if (chords[c].onset > linear.ms + 0.5) next = (int) c;
                const double end = here >= 0 ? edit::endOf (chords[(size_t) here]) : 0.0;
                if (next >= 0 && (here < 0 || end > chords[(size_t) next].onset - 1.0)) linear.ms = chords[(size_t) next].onset;
                else if (here >= 0) linear.ms = end;
            }
            else
            {
                int before = -1;
                for (size_t c = 0; c < chords.size(); ++c)
                    if (chords[c].onset < linear.ms - 0.5) before = (int) c;
                if (before >= 0)
                {
                    const double end = edit::endOf (chords[(size_t) before]);
                    linear.ms = end > linear.ms - 1.0 ? chords[(size_t) before].onset : end;
                }
            }
        }
        else if (alt)   linear.ms = std::round (linear.ms + sign * (shift ? 10.0 : 1.0));
        else if (onBeatGrid())
        {
            // Stage 11e: from line to line of the beat grid; with shift from beat to beat.
            linear.ms = (shift ? view.beatsGrid() : view.timeGrid()).next (linear.ms, sign > 0 ? 1 : -1);
        }
        else            linear.ms += sign * linearStepMs (shift);
        cursorMoved();
        return true;
    }
    if (code == juce::KeyPress::upKey || code == juce::KeyPress::downKey)
    {
        const int sign = code == juce::KeyPress::upKey ? 1 : -1;
        if (command)
        {
            // The voice above or below that shows.
            const auto& places = view.layout().voices;
            for (int v = voice - sign; v >= 0 && v < (int) places.size(); v -= sign)
                if (! places[(size_t) v].hidden) { linear.voice = v; break; }
        }
        else linear.step = juce::jlimit (-35, 42, linear.step + sign * (shift ? 7 : 1));
        cursorMoved();
        return true;
    }
    if (command) return false;              // undo, save and the like go their own way

    // --- Which digit, on the row of an azerty keyboard too (Joost's: & e-acute " ' ( section-sign e-grave ! c-cedilla a-grave) ---
    int digit = -1;
    if (typed >= '0' && typed <= '9') digit = (int) (typed - '0');
    else if (code >= juce::KeyPress::numberPad0 && code <= juce::KeyPress::numberPad9) digit = code - juce::KeyPress::numberPad0;
    else if (! shift && ! alt && ! control)
    {
        static const juce::juce_wchar row[10] = { 0x00E0, '&', 0x00E9, '"', '\'', '(', 0x00A7, 0x00E8, '!', 0x00E7 };      // 0, 1 ... 9
        for (int i = 0; i < 10; ++i)
            if (typed == row[i] || code == (int) row[i]) digit = i;
    }
    const bool plus = typed == '+' || code == '+' || code == juce::KeyPress::numberPadAdd;
    const bool minus = typed == '-' || code == '-' || code == juce::KeyPress::numberPadSubtract;
    const int letter = (! control && ! alt && code >= 'a' && code <= 'g') ? code : (! control && ! alt && code >= 'A' && code <= 'G') ? code - 'A' + 'a' : 0;

    const auto jump = [this, voice]
    {
        // On to the end of the chord just entered, ready for the next (bach's autojump).
        if (! settings.isOn ("linearJump")) return;
        const int at = edit::chordAtOnset (*document, voice, linear.ms, 0.5);
        if (at >= 0) linear.ms = edit::endOf (document->voices[(size_t) voice].chords[(size_t) at]);
    };
    const auto newChord = [this, voice, cursorCents] (int digitFor, int degree)
    {
        const double ms = linear.ms, duration = linearDurationFor (digitFor);
        const double cents = degree >= 0 ? edit::nearestOfLetter (cursorCents, degree) : cursorCents;
        return change ("Enter a note", [=] (maket::Roll& roll, maket::RollSelection&) { return edit::insertChord (roll, voice, ms, cents, duration, 100).voice >= 0; });
    };

    if (plus || minus)
    {
        const int at = chordHere();
        const int sign = plus ? 1 : -1;
        if (control)
        {
            // The duration of the chord at the cursor, or else the time step itself: by 1 ms, by 10 with shift, doubled or halved with alt.
            const double ms = alt ? 0.0 : sign * (shift ? 10.0 : 1.0), factor = alt ? (plus ? 2.0 : 0.5) : 1.0;
            if (at >= 0)
                change ("Duration", [=] (maket::Roll& roll, maket::RollSelection&) { return edit::linearStretch (roll, voice, at, ms, factor); }, true);
            else
            {
                const double step = juce::jlimit (1.0, 60000.0, alt ? settings.getDouble ("linearStep") * factor : std::round (settings.getDouble ("linearStep") + sign));
                setSetting ("linearStep", juce::String (juce::roundToInt (step)));
                setNotice ("The time step of entry note by note: " + juce::String (juce::roundToInt (step)) + " ms.");
            }
        }
        else if (at >= 0 && change (plus ? "Raise" : "Lower", [=] (maket::Roll& roll, maket::RollSelection&) { return edit::linearAlter (roll, voice, at, cursorCents, sign, division); }))
            soundChordAt (voice, linear.ms);
        cursorMoved();
        return true;
    }

    if (letter != 0)
    {
        const int degree = ((letter - 'a') + 5) % 7;       // a is the sixth note from c
        const int at = chordHere();
        if (at >= 0)
        {
            if (change ("Pitch name", [=] (maket::Roll& roll, maket::RollSelection&) { return edit::linearPitch (roll, voice, at, cursorCents, degree, division); }))
                soundChordAt (voice, linear.ms);
        }
        else if (newChord (linearLastDigit, degree))
        {
            soundChordAt (voice, linear.ms);
            jump();
        }
        cursorMoved();
        return true;
    }

    if (digit >= 0 && ! control && ! alt)
    {
        linearLastDigit = digit;
        const int at = chordHere();
        const double duration = linearDurationFor (digit);
        const bool done = at >= 0 ? change ("Duration", [=] (maket::Roll& roll, maket::RollSelection&) { return edit::linearDuration (roll, voice, at, duration); })
                                  : newChord (digit, -1);
        if (done) soundChordAt (voice, linear.ms);
        if (done || at >= 0) jump();
        cursorMoved();
        return true;
    }

    if ((code == 'n' || code == 'N') && ! control && ! alt && ! shift)
    {
        const int at = chordHere();
        if (at >= 0 && change ("Add a note", [=] (maket::Roll& roll, maket::RollSelection&) { return edit::linearAddNote (roll, voice, at, cursorCents, 100); }))
        {
            soundChordAt (voice, linear.ms);
            jump();
        }
        cursorMoved();
        return true;
    }

    if (code == juce::KeyPress::backspaceKey || code == juce::KeyPress::deleteKey)
    {
        const int at = chordHere();
        if (at >= 0)
        {
            if (shift)  change ("Delete a note", [=] (maket::Roll& roll, maket::RollSelection& chosen) { chosen.clear(); return edit::linearDeleteNote (roll, voice, at, cursorCents, division); });
            else        change ("Delete a chord", [=] (maket::Roll& roll, maket::RollSelection& chosen) { chosen.clear(); return edit::linearDeleteChord (roll, voice, at); });
        }
        cursorMoved();
        return true;
    }

    // As in bach: a letter that is not one of the mode's own does nothing here, so that a slip of the hand
    // while entering notes does not run a command (L, the loop). The key that ends the mode goes through.
    const bool anyLetter = (code >= 'a' && code <= 'z') || (code >= 'A' && code <= 'Z');
    if (anyLetter && key != keys::pressOf (bindings.get ("roll.linearEdit")))
        return true;
    return false;
}

void EditionPage::flushChanges()
{
    if (! keepLater.isTimerRunning()) return;
    keepLater.stopTimer();
    if (onRollChanged) onRollChanged (*document);
}

void EditionPage::show (const std::shared_ptr<const maket::Roll>& roll, const maket::RollSelection& chosen)
{
    if (roll == nullptr) return;
    // Stage 4e.4: the window of a curve stays over an undo or a redo, as long as its note is still the selected one,
    // so that a point can be tried, taken back and tried again.
    const int curveSlot = slotWindow.showsCurve() ? slotWindow.slotNumber() : 0;
    document = roll;
    selection = chosen;
    keepSlotWindow = curveSlot > 0;
    applied();
    keepSlotWindow = false;
    if (curveSlot > 0)
    {
        maket::NoteRef now;
        if (slotNote (now) && now == slotOwner) showSlot (curveSlot, false);
        else slotWindow.close();
    }
}

void EditionPage::undo()
{
    if (const auto* step = history.undo())
    {
        const auto what = step->what;
        // Stage 13a.2: a step of the proportion strip leaves the notes as they are.
        if (step->stripBefore != nullptr)   showStrip (*step->stripBefore, true);
        if (step->before != step->after || step->stripBefore == nullptr) show (step->before, step->selectedBefore);
        setNotice ("Undone: " + what);
    }
}

void EditionPage::redo()
{
    if (const auto* step = history.redo())
    {
        const auto what = step->what;
        if (step->stripAfter != nullptr)    showStrip (*step->stripAfter, true);
        if (step->before != step->after || step->stripAfter == nullptr) show (step->after, step->selectedAfter);
        setNotice ("Redone: " + what);
    }
}

void EditionPage::selectionChanged()
{
    // Stage 4e.3: the window is of one note; with another selection it closes.
    maket::NoteRef now;
    if (slotWindow.isOpen() && ! (slotNote (now) && now == slotOwner)) slotWindow.close();
    updateBar();
    refreshInspector();
    refreshEditionPanel();
    if (onEditStateChanged) onEditStateChanged();
}

// --- Stage 9a: the Edition commands ---------------------------------------------------------

juce::StringArray EditionPage::soundNames (int voiceIndex) const
{
    juce::StringArray names;
    if (document == nullptr || voiceIndex < 0 || voiceIndex >= (int) document->voices.size()) return names;
    const auto& voice = document->voices[(size_t) voiceIndex];
    const auto engine = maket::slots::enginesOf (*document)[(size_t) voiceIndex];
    // The programs seen for this voice: those of this roll, and those the library knows of the project.
    if (engine == maket::playing::VoiceEngine::conTimbre)
    {
        // (Stage 7b: those of its instrument, whatever the voices that play on it are called.)
        maket::slots::gatherPrograms (*document, voice.playsOn(), names);
        if (programNames)
            for (const auto& name : programNames (voice.playsOn())) names.addIfNotAlreadyThere (name);
        names.sortNatural();
    }
    // Stage 8c.2: on VSTi/MIDI, the names of the instrument's list.
    if (engine == maket::playing::VoiceEngine::midi && projectMidiDestinations)
    {
        const auto destinations = projectMidiDestinations();
        if (const auto found = destinations.find (voice.playsOn()); found != destinations.end())
            for (const auto& entry : found->second.sounds.list) names.add (entry.first);
    }
    // Stage 4g.2: what the synth and the soundfonts can be told.
    if (engine == maket::playing::VoiceEngine::synth) names = maket::SynthNote::shapeNames();
    if (engine == maket::playing::VoiceEngine::soundfont && synth.soundfonts() != nullptr) names = synth.soundfonts()->soundNames();
    return names;
}

std::set<maket::NoteRef> EditionPage::editionNotes() const
{
    std::set<maket::NoteRef> notes;
    if (document == nullptr) return notes;
    notes = selection.notes;
    auto wholeChord = [this, &notes] (int voice, int chord)
    {
        if (const auto* c = maket::edit::chordAt (*document, voice, chord))
            for (int n = 0; n < (int) c->notes.size(); ++n) notes.insert ({ voice, chord, n });
    };
    for (const auto& text : selection.texts) wholeChord (text.voice, text.chord);
    for (const auto& point : selection.points) notes.insert (point.owner());
    for (int voice : selection.allVoices())
        if (voice >= 0 && voice < (int) document->voices.size())
            for (int c = 0; c < (int) document->voices[(size_t) voice].chords.size(); ++c) wholeChord (voice, c);
    return notes;
}

EditionPanel::State EditionPage::editionState() const
{
    if (editionStateKnown) return editionStateKept;
    editionStateKnown = true;
    auto& state = editionStateKept;
    state = EditionPanel::State();
    state.hasRoll = view.hasRoll() && document != nullptr;
    state.applyKey = bindings.get ("edition.again").toDisplay();
    state.newSeedKey = bindings.get ("edition.againNewSeed").toDisplay();
    state.scripts = scriptdesk::desk().saved;       // stage 9f.1
    if (! state.hasRoll) return state;
    state.canMakeSnippet = makeSnippetOf != nullptr;

    const auto notes = editionNotes();
    state.notes = (int) notes.size();
    // The curve slots of the voices of the selected notes (with nothing selected: of the first voice, so that the
    // list is never empty for no reason).
    std::set<int> voices;
    for (const auto& note : notes) voices.insert (note.voice);
    // Stage 9c: the sounds the first of those voices offers, for "Sounds by Chance".
    if (! voices.empty())
    {
        state.sounds = soundNames (*voices.begin());
        state.soundsOf = document->voices[(size_t) *voices.begin()].name.trim();
        if (state.soundsOf.isEmpty()) state.soundsOf = "voice " + juce::String (*voices.begin() + 1);
    }
    if (voices.empty() && ! document->voices.empty()) voices.insert (0);
    const auto table = plan();
    for (int voice : voices)
        for (const auto& shown : maket::slots::shownSlots (*document, voice, table))
        {
            if (shown.kind != "function" || ! maket::curves::frameOf (*document, shown.number, 1000.0).isCurve) continue;
            bool known = false;
            for (const auto& choice : state.slots) known = known || choice.number == shown.number;
            if (known) continue;
            EditionPanel::SlotChoice choice;
            choice.number = shown.number;
            choice.label = shown.label;
            choice.holding = maket::edition::holding (*document, notes, shown.number);
            choice.unit = unitShown (voice, shown.number);
            state.slots.push_back (choice);
        }
    std::sort (state.slots.begin(), state.slots.end(), [] (const EditionPanel::SlotChoice& a, const EditionPanel::SlotChoice& b) { return a.number < b.number; });

    // Which slot: the one chosen by hand in the panel; else the one whose window is open; else the one used last,
    // when a selected note holds a curve there; else the first that any selected note holds a curve in.
    auto find = [&state] (int number) -> const EditionPanel::SlotChoice*
    {
        for (const auto& choice : state.slots)
            if (choice.number == number) return &choice;
        return nullptr;
    };
    const int last = maket::edition::memory().slot;
    if (find (editionSlot) != nullptr)                                                                  state.slot = editionSlot;
    else if (slotWindow.isOpen() && slotWindow.showsCurve() && find (slotWindow.slotNumber()) != nullptr) state.slot = slotWindow.slotNumber();
    else if (find (last) != nullptr && find (last)->holding > 0)                                        state.slot = last;
    else
    {
        for (const auto& choice : state.slots)
            if (state.slot == 0 && choice.holding > 0) state.slot = choice.number;
        if (state.slot == 0 && find (last) != nullptr) state.slot = last;
        if (state.slot == 0 && ! state.slots.empty()) state.slot = state.slots.front().number;
    }
    return state;
}

void EditionPage::refreshEditionPanel()
{
    editionStateKnown = false;
    if (editionPanel.isVisible()) editionPanel.setState (editionState());
}

void EditionPage::setEditionPanelShown (bool shouldShow)
{
    if (editionPanel.isVisible() == shouldShow) return;
    editionPanel.setVisible (shouldShow);
    resized();
    refreshEditionPanel();
    placeSlotWindow();
    repaint();
}

juce::String EditionPage::editionSettingsInWords (const juce::String& commandId) const
{
    const auto* command = maket::edition::find (commandId);
    if (command == nullptr || command->settings.empty()) return {};
    const auto state = editionState();
    const maket::slots::Unit* unit = nullptr;
    for (const auto& choice : state.slots)
        if (choice.number == state.slot) unit = &choice.unit;
    const auto texts = maket::edition::memory().textsOf (*command);
    return maket::edition::inWords (*command, maket::edition::memory().valuesOf (*command), unit, &texts);
}

void EditionPage::runEdition (const juce::String& commandId)
{
    auto tell = [this] (const juce::String& text, bool isProblem = false)
    {
        setNotice (text, isProblem);
        editionPanel.setResult (text, isProblem);
    };
    const auto* command = maket::edition::find (commandId);
    if (command == nullptr) { tell ("No Edition command was used yet: choose one in the Edition menu or in the Edition panel."); return; }
    editionPanel.takeTyped();
    editionPanel.choose (commandId);            // (it is the one used last from now on)
    if (! view.hasRoll() || document == nullptr) return;

    const juce::String label (command->label);
    const auto notes = editionNotes();
    // Stage 9f.1: a script, by its name: the text the script window holds of it, or else its file. (Stage 9f.2: with
    // nothing selected too: a script may make new material.)
    if (commandId == maket::edition::scriptCommand)
    {
        const auto name = maket::edition::memory().textsOf (*command).at ("script");
        if (name.isEmpty()) { tell (label + juce::String::fromUTF8 (": choose a script in the Edition panel first, or write one in the script window (Edit\xe2\x80\xa6 beside it).")); return; }
        const auto source = scriptSource (name);
        if (source.trim().isEmpty()) { tell (label + ": the script \"" + name + "\" was not found in the Scripts folder (" + settings.getFolder ("scriptsFolder").getFullPathName() + ").", true); return; }
        startScript (name, source, false);
        return;
    }
    if (notes.empty()) { tell (label + ": select the notes first. An Edition command changes the selected notes only."); return; }
    if (command->acts == maket::edition::Command::onNotes) { runEditionOnNotes (*command, notes); return; }
    const auto state = editionState();
    if (state.slot == 0) { tell (label + ": the voice of the selected notes shows no curve slot."); return; }

    auto& memory = maket::edition::memory();
    const auto values = memory.valuesOf (*command);
    const int slot = state.slot;

    // Stage 9b. "Keep as Curve B" changes no note: it keeps the curve of the first selected note that holds one.
    if (command->needs == maket::edition::Command::readsOnly)
    {
        maket::NoteRef from;
        const auto curve = maket::edition::firstCurve (*document, notes, slot, &from);
        if (curve.empty()) { tell (label + ": the selected notes hold no curve in slot " + juce::String (slot) + "."); return; }
        juce::String pitch;
        if (const auto* note = maket::edit::noteAt (*document, from))
            pitch = maket::notation::shortName (maket::notation::spellAs (note->pitchName, note->cents, view.toneDivision()));
        memory.curveB = curve;
        memory.curveBFrom = pitch + ", slot " + juce::String (slot) + " in \"" + title + "\"";
        memory.save();
        tell ("Kept as Curve B: " + juce::String ((int) curve.size()) + (curve.size() == 1 ? " point" : " points") + " from " + memory.curveBFrom + ".");
        if (onEditionChanged) onEditionChanged();
        return;
    }
    maket::edition::Extra extra;
    extra.texts = memory.textsOf (*command);        // (stage 9e: a formula)
    if (command->needs == maket::edition::Command::curveB)
    {
        if (memory.curveB.empty()) { tell (label + ": no Curve B is kept yet. Select a note and apply \"Keep as Curve B\" first."); return; }
        extra.curveB = memory.curveB;
    }
    // A command from slot to slot needs the slot it goes to: another curve slot of these notes' voices.
    for (const auto& setting : command->settings)
        if (setting.kind == maket::edition::Setting::slot)
        {
            const int to = juce::roundToInt (values.at (setting.id));
            bool offered = false;
            for (const auto& choice : state.slots) offered = offered || (choice.number == to && to != slot);
            if (! offered) { tell (label + ": choose in the Edition panel which slot the curve of slot " + juce::String (slot) + " goes to."); return; }
        }

    const auto setAs = editionSettingsInWords (commandId);
    const bool goesToSlot = juce::String (command->id).startsWith ("slot.");       // ("…, slot 2 to slot 3")
    const juce::String what = label + (setAs.isNotEmpty() && ! goesToSlot ? " (" + setAs + ")" : juce::String()) + ", slot " + juce::String (slot)
                              + (goesToSlot ? " " + setAs : juce::String());
    if (memory.slot != slot) { memory.slot = slot; memory.save(); }

    maket::edition::Outcome outcome;
    if (memory.asNewSnippet && makeSnippetOf)
    {
        // The snippet that is open stays as it is: the result goes into a new one beside it.
        maket::Roll copy = *document;
        outcome = maket::edition::apply (copy, notes, slot, *command, values, extra);
        if (outcome.changed == 0) { tell (what + ": nothing changed (" + outcome.inWords (slot) + "). No snippet was made."); return; }
        const auto done = what + ": " + outcome.inWords (slot) + ".";
        const auto trouble = makeSnippetOf (copy, title + " (" + label.toLowerCase() + ")", done + " This is the new snippet; \"" + title + "\" is as it was.");
        if (trouble.isNotEmpty()) tell (trouble, true);
        else                      tell (done + " The result is in a new snippet; this one is as it was.");
        return;
    }

    // The window of a curve stays open over the change when its note is among the changed ones (as over an undo).
    const int curveSlot = slotWindow.showsCurve() ? slotWindow.slotNumber() : 0;
    keepSlotWindow = curveSlot > 0;
    change (what, [&] (maket::Roll& roll, maket::RollSelection&)
    {
        outcome = maket::edition::apply (roll, notes, slot, *command, values, extra);
        return outcome.changed > 0;
    });
    keepSlotWindow = false;
    if (curveSlot > 0)
    {
        maket::NoteRef now;
        if (slotNote (now) && now == slotOwner) showSlot (curveSlot, false);
        else slotWindow.close();
    }
    tell (outcome.changed > 0 ? what + ": " + outcome.inWords (slot) + "."
                              : what + ": nothing changed (" + outcome.inWords (slot) + ").");
    if (onEditionChanged) onEditionChanged();
}

void EditionPage::runEditionNewSeed (const juce::String& commandId)
{
    // Stage 9d.1 (Joost, 16 Dec 2026): a new seed first, then applied, so that the seed shown is the one of the result.
    if (const auto* command = maket::edition::find (commandId))
        if (maket::edition::usesChance (*command) && view.hasRoll() && ! editionNotes().empty())
        {
            maket::edition::memory().newSeed (*command);
            maket::edition::memory().save();
            if (onEditionChanged) onEditionChanged();
        }
    runEdition (commandId);
}

void EditionPage::runEditionOnNotes (const maket::edition::Command& command, const std::set<maket::NoteRef>& notes)
{
    // Stage 9c: a command that changes the notes themselves; no slot is asked.
    auto tell = [this] (const juce::String& text, bool isProblem = false)
    {
        setNotice (text, isProblem);
        editionPanel.setResult (text, isProblem);
    };
    auto& memory = maket::edition::memory();
    const auto values = memory.valuesOf (command);
    maket::edition::NotesContext context;
    context.texts = memory.textsOf (command);
    context.soundsOf = [this] (int voice) { return soundNames (voice); };
    context.standardPitch = standardPitch();
    context.playhead = view.playhead();
    // Stage 9d.2: a command along Curve B needs one.
    if (command.needs == maket::edition::Command::curveB)
    {
        if (memory.curveB.empty())
        {
            tell (juce::String (command.label) + ": no Curve B is kept yet. Select a note with a curve in a slot and apply \"Keep as Curve B\" first.");
            return;
        }
        context.curveB = memory.curveB;
    }
    const auto table = plan();
    context.soundKindOf = [this, table] (int voice)
    {
        return document != nullptr ? maket::slots::shownSlot (*document, voice, table, 1).kind : juce::String();
    };

    const juce::String label (command.label);
    const auto setAs = editionSettingsInWords (command.id);
    const juce::String what = label + (setAs.isNotEmpty() ? " (" + setAs + ")" : juce::String());
    auto said = [&what] (const maket::edition::Outcome& outcome)
    {
        const auto words = outcome.inWords (0);
        return outcome.changed > 0 ? what + ": " + words + "."
                                   : what + ": nothing changed" + (words.isNotEmpty() ? " (" + words + ")." : juce::String ("."));
    };

    maket::edition::Outcome outcome;
    if (memory.asNewSnippet && makeSnippetOf)
    {
        maket::Roll copy = *document;
        auto there = notes;
        outcome = maket::edition::applyToNotes (copy, there, command, values, context);
        if (outcome.changed == 0) { tell (said (outcome) + " No snippet was made."); return; }
        const auto trouble = makeSnippetOf (copy, title + " (" + label.toLowerCase() + ")", said (outcome) + " This is the new snippet; \"" + title + "\" is as it was.");
        if (trouble.isNotEmpty()) tell (trouble, true);
        else                      tell (said (outcome) + " The result is in a new snippet; this one is as it was.");
        return;
    }

    // The notes may change places: a window of one note's slot would be of another note afterwards.
    if (slotWindow.isOpen()) slotWindow.close();
    change (what, [&] (maket::Roll& roll, maket::RollSelection& selected)
    {
        auto there = notes;
        outcome = maket::edition::applyToNotes (roll, there, command, values, context);
        if (outcome.changed == 0) return false;
        selected.clear();
        selected.notes = there;
        return true;
    });
    tell (said (outcome));
    if (onEditionChanged) onEditionChanged();
}

// --- Stage 9f.1: presets and scripts ---------------------------------------------------------

void EditionPage::runPreset (const juce::String& commandId, const juce::String& presetName)
{
    const auto* command = maket::edition::find (commandId);
    const auto* preset = command != nullptr ? maket::edition::presets().find (*command, presetName) : nullptr;
    if (preset == nullptr) return;
    editionPanel.takeTyped();
    auto& memory = maket::edition::memory();
    maket::edition::takeOver (memory, *command, *preset);
    memory.save();
    if (preset->slot > 0 && command->acts != maket::edition::Command::onNotes) editionSlot = preset->slot;
    refreshEditionPanel();
    runEdition (commandId);
}

/** One run of a script: the engine on its own thread, with what it was started on. */
struct EditionPage::ScriptJob : public juce::Thread
{
    ScriptJob() : juce::Thread ("Maket script", 4 * 1024 * 1024) {}
    ~ScriptJob() override       { engine.stop(); stopThread (4000); }

    void run() override
    {
        engine.onPost = [this] (const juce::String& line)
        {
            const juce::ScopedLock lock (postedLock);
            fresh.add (line);
        };
        // Stage 15f: the run stands still at a marked line; the page hears of it when it next looks.
        engine.onStopped = [this] (const maket::script::Stopped& at)
        {
            const juce::ScopedLock lock (postedLock);
            standsAt = at;
            freshStop = true;
        };
        engine.run (job, &session);
    }

    /** The stop the run came to since the last time this was asked, if it came to one. */
    bool takeStop (maket::script::Stopped& at)
    {
        const juce::ScopedLock lock (postedLock);
        if (! freshStop) return false;
        freshStop = false;
        at = standsAt;
        return true;
    }

    /** What was posted since the last time this was asked. */
    juce::StringArray takePosted()
    {
        const juce::ScopedLock lock (postedLock);
        juce::StringArray taken;
        taken.swapWith (fresh);
        return taken;
    }

    maket::script::Engine engine;
    maket::script::Run job;
    maket::script::Session session;                 // stage 9f.2: the script's own copy of the roll, and what it may read
    juce::CriticalSection postedLock;
    juce::StringArray fresh;
    maket::script::Stopped standsAt;                // stage 15f
    bool freshStop = false;
    bool tryOnly = false;                           //            run to tell what it would change; nothing is changed

    juce::String name;                              // "" for a script that was never saved
    bool expression = false;
    bool asNew = false;
    std::set<maket::NoteRef> notes;                 // what was selected when it started
    std::shared_ptr<const maket::Roll> rollAtStart;
    int posted = 0;
};

maket::script::Reading EditionPage::scriptReading() const
{
    maket::script::Reading reading;
    reading.title = title;
    reading.playhead = view.playhead();
    reading.standardPitch = standardPitch();
    reading.curveB = maket::edition::memory().curveB;
    reading.plan = plan();
    reading.soundsOf = [this] (int voice) { return soundNames (voice); };
    reading.unitOf = [this] (int voice, int slot) { return unitShown (voice, slot); };
    // Stage 9f.2: what the Edition commands a script calls need, what new material may name, and what was copied last.
    const auto table = reading.plan;
    reading.soundKindOf = [this, table] (int voice)
    {
        return document != nullptr ? maket::slots::shownSlot (*document, voice, table, 1).kind : juce::String();
    };
    reading.synthSounds = maket::SynthNote::shapeNames();
    if (projectInstruments)
        for (const auto& one : projectInstruments())
            reading.instruments.push_back ({ one.name, maket::slots::engineId (one.engine) });
    const auto& clip = clipboard();
    for (int v = 0; v < (int) clip.voices.size(); ++v)
        for (const auto& chord : clip.voices[(size_t) v])
            for (const auto& note : chord.notes)
            {
                maket::script::Reading::Copied one;
                one.voice = v;
                one.onset = juce::jmax (0.0, chord.onset - clip.onset);
                one.mc = note.cents;
                one.dur = note.duration;
                one.vel = note.velocity;
                reading.clipboard.push_back (one);
            }
    return reading;
}

juce::String EditionPage::scriptSource (const juce::String& name) const
{
    juce::String source;
    if (name.isEmpty()) return source;
    if (scriptdesk::desk().textOf && scriptdesk::desk().textOf (name, source)) return source;
    return maket::script::Shelf (settings.getFolder ("scriptsFolder")).sourceOf (name);
}

void EditionPage::fillGround (maket::helper::Ground& ground) const
{
    if (! view.hasRoll() || document == nullptr) return;
    const auto* command = maket::edition::find (maket::edition::scriptCommand);
    const auto& memory = maket::edition::memory();
    auto& session = ground.session;
    session.roll = *document;
    session.notes = editionNotes();
    session.reading = scriptReading();
    session.reading.freeze (*document);
    session.presets = maket::edition::presets();
    session.givenAtStart = (int) maket::script::given (*document, session.notes).size();
    const maket::script::Shelf shelf (settings.getFolder ("scriptsFolder"));
    ground.libraries = shelf.libraries();
    ground.scripts.clear();
    if (settings.isOn ("helperUsesScripts"))
        for (const auto& name : shelf.saved()) ground.scripts.push_back ({ name, shelf.sourceOf (name) });
    // (The seed and the tick of the panel: what a run would give is what the trial gives.)
    if (command != nullptr) ground.seed = (juce::int64) juce::roundToInt (memory.valuesOf (*command).at ("seed"));
    ground.asNew = memory.asNewSnippet && makeSnippetOf != nullptr;
    ground.limitSeconds = (double) juce::jlimit (1, 100, settings.getInt ("scriptSeconds"));
    ground.showNotes = settings.isOn ("helperSeesNotes");
}

juce::String EditionPage::scriptActsOn() const
{
    if (! view.hasRoll() || document == nullptr) return "No snippet is open.";
    const int n = (int) maket::script::given (*document, editionNotes()).size();
    return (n == 0 ? juce::String ("Nothing") : juce::String (n) + (n == 1 ? " note" : " notes")) + " selected in \"" + title + "\""
           + (n == 0 ? ": what a script returns becomes a new snippet." : ".");
}

void EditionPage::runScript (const juce::String& name, const juce::String& source, bool withNewSeed)
{
    const auto* command = maket::edition::find (maket::edition::scriptCommand);
    if (command == nullptr) return;
    auto& memory = maket::edition::memory();
    if (name.isNotEmpty() && memory.textsOf (*command).at ("script") != name) memory.setText (*command, "script", name);
    if (withNewSeed) memory.newSeed (*command);
    memory.save();
    if (name.isNotEmpty()) editionPanel.choose (maket::edition::scriptCommand);        // (it is the command used last: "again" runs it)
    refreshEditionPanel();
    if (onEditionChanged) onEditionChanged();
    startScript (name, source, false);
}

void EditionPage::runScript (const juce::String& name, const juce::String& source, const scriptdesk::How& how)
{
    // (As above; a run that is only tried leaves the Edition panel's memory as it is, but for a new seed that was asked for.)
    const auto* command = maket::edition::find (maket::edition::scriptCommand);
    if (command == nullptr) return;
    auto& memory = maket::edition::memory();
    if (name.isNotEmpty() && memory.textsOf (*command).at ("script") != name) memory.setText (*command, "script", name);
    if (how.newSeed) memory.newSeed (*command);
    memory.save();
    if (name.isNotEmpty()) editionPanel.choose (maket::edition::scriptCommand);
    refreshEditionPanel();
    if (onEditionChanged) onEditionChanged();
    startScript (name, source, false, how);
}

void EditionPage::runExpression (const juce::String& expression)
{
    startScript ({}, expression, true);
}

void EditionPage::startScript (const juce::String& name, const juce::String& source, bool expression, const scriptdesk::How& how)
{
    using Line = scriptdesk::Line;
    auto& desk = scriptdesk::desk();
    if (scriptJob != nullptr)
    {
        desk.say ("A script is still running: stop it first.", Line::problem);
        setNotice ("A script is still running: Stop in the script window ends it.", true);
        return;
    }
    if (! view.hasRoll() || document == nullptr) { desk.say ("Open a snippet first.", Line::problem); return; }
    const auto* command = maket::edition::find (maket::edition::scriptCommand);
    if (command == nullptr) return;
    auto& memory = maket::edition::memory();

    auto job = std::make_unique<ScriptJob>();
    job->name = name;
    job->expression = expression;
    job->notes = editionNotes();
    job->rollAtStart = document;
    job->asNew = ! expression && memory.asNewSnippet && makeSnippetOf != nullptr;
    // Stage 9f.2: the script works on a copy of the roll that is its own, with everything it may read asked for now,
    // so that its thread touches nothing of the page.
    job->session.roll = *document;
    job->session.notes = job->notes;
    job->session.reading = scriptReading();
    job->session.reading.freeze (*document);
    job->session.presets = maket::edition::presets();
    job->session.givenAtStart = (int) maket::script::given (*document, job->notes).size();
    job->job.source = source;
    job->job.expression = expression;
    job->job.seed = (juce::int64) juce::roundToInt (memory.valuesOf (*command).at ("seed"));
    job->job.limitSeconds = (double) juce::jlimit (1, 100, settings.getInt ("scriptSeconds"));
    job->job.libraries = maket::script::Shelf (settings.getFolder ("scriptsFolder")).libraries();
    if (! expression)
    {
        // Stage 15f: tried only, and the lines at which the run stands still.
        job->tryOnly = how.tryOnly;
        job->job.stopLines = how.stopLines;
        job->job.stopAtFirst = how.stopAtFirst;
    }
    if (! expression && name.isNotEmpty())
        for (const auto& asked : maket::script::settingsIn (source))
        {
            const auto typed = memory.extraOf (*command, "@" + name + "@" + asked.name);
            if (typed.isNotEmpty()) job->job.settings[asked.name] = typed;
        }

    if (expression) desk.say ("> " + source, Line::heading);
    else
    {
        const int given = job->session.givenAtStart;
        desk.say ((name.isNotEmpty() ? "\"" + name + "\"" : juce::String ("The script")) + " on " + (given == 0 ? juce::String ("nothing") : juce::String (given) + (given == 1 ? " note" : " notes"))
                  + " of \"" + title + "\", seed " + juce::String (job->job.seed) + (job->tryOnly ? ", tried only:" : ":"), Line::heading);
    }

    scriptJob = std::move (job);
    desk.stop = [this] { if (scriptJob != nullptr) scriptJob->engine.stop(); };
    scriptJob->startThread();
    // Most scripts are done in no time; one that takes longer goes on while Maket stays awake for Stop.
    if (scriptJob->waitForThreadToExit (200)) { finishScript(); return; }
    if (desk.running) desk.running (true);
    setNotice (juce::String::fromUTF8 ("The script runs\xe2\x80\xa6 Stop in the script window ends it."));
    scriptPoll.fire = [this] { pollScript(); };
    scriptPoll.startTimer (40);
}

void EditionPage::pollScript()
{
    if (scriptJob == nullptr) return;
    for (const auto& line : scriptJob->takePosted()) { scriptdesk::desk().say (line, scriptdesk::Line::posted); ++scriptJob->posted; }
    // Stage 15f: the run came to a stop: the script window shows the line and the values, and sends it on.
    maket::script::Stopped at;
    if (scriptJob->takeStop (at))
    {
        auto& desk = scriptdesk::desk();
        desk.goOn = [this] (bool step)
        {
            scriptdesk::desk().goOn = nullptr;
            if (scriptJob == nullptr) return;
            setNotice (juce::String::fromUTF8 ("The script runs\xe2\x80\xa6 Stop in the script window ends it."));
            scriptJob->engine.resume (step ? maket::script::Go::step : maket::script::Go::on);
        };
        if (desk.stoppedAt) desk.stoppedAt (at.line, at.values);
        else scriptJob->engine.resume (maket::script::Go::on);         // (no window to show it: the run goes on)
        setNotice ("The script stands still at line " + juce::String (at.line) + ": Continue, Step or Stop in the script window.");
    }
    if (scriptJob->isThreadRunning()) { scriptPoll.startTimer (60); return; }
    finishScript();
}

void EditionPage::finishScript()
{
    using Line = scriptdesk::Line;
    auto& desk = scriptdesk::desk();
    if (scriptJob == nullptr) return;
    scriptPoll.stopTimer();
    scriptJob->waitForThreadToExit (-1);
    auto job = std::move (scriptJob);
    desk.stop = nullptr;
    desk.goOn = nullptr;
    if (desk.running) desk.running (false);
    for (const auto& line : job->takePosted()) { desk.say (line, Line::posted); ++job->posted; }

    const auto& run = job->job;
    const juce::String shown = job->name.isNotEmpty() ? "\"" + job->name + "\"" : juce::String ("The script");
    auto tell = [this, &desk] (const juce::String& text, bool isProblem = false)
    {
        desk.say (text, isProblem ? Line::problem : Line::plain);
        setNotice (text, isProblem);
        editionPanel.setResult (text, isProblem);
    };

    if (job->expression)
    {
        if (run.ok) desk.say (run.value, Line::value);
        else desk.say (run.error, Line::problem);
        return;
    }
    if (! run.ok)
    {
        if (run.errorLine > 0 && desk.errorAt) desk.errorAt (run.errorLine);
        tell (shown + ": " + run.error + (run.stopped ? "" : " Nothing was changed."), true);
        return;
    }
    const juce::String took = run.seconds >= 1.0 ? " (it ran " + juce::String (run.seconds, 1) + " s)" : juce::String();
    const juce::String lines = job->posted > 0 ? "; " + juce::String (job->posted) + (job->posted == 1 ? " line" : " lines") + " in the console" : juce::String();
    const juce::String what = juce::String ("Run a Script") + (job->name.isNotEmpty() ? " (\"" + job->name + "\")" : juce::String());
    // (Stage 15f: a marked line on which no statement begins any more.)
    for (const auto& moved : run.stopsMoved) desk.say ("Marked " + moved + ".", Line::plain);

    if (job->tryOnly)
    {
        // Stage 15f: what a run would change is told, note by note, and nothing is changed.
        const auto listed = maket::script::wouldChange (job->session, run);
        auto tried = maket::script::productOf (job->session, run, job->asNew);
        const auto words = tried.outcome.inWords();
        juce::String told = shown + ", tried only, so nothing was changed. ";
        if (tried.what == maket::script::Product::nothing)
            told << (run.result.isEmpty() && job->session.commandsRun.isEmpty() ? "It returned nothing: a run would change nothing either."
                                                                                : "A run would change nothing" + (words.isNotEmpty() ? " (" + words + ")." : juce::String (".")));
        else if (tried.what == maket::script::Product::newSnippet)
            told << "A run would make a new snippet" + (words.isNotEmpty() ? ": " + words + "." : juce::String ("."));
        else
            told << "A run would give: " + words + ".";
        for (const auto& one : listed) desk.say ("  " + one, Line::plain);
        tell (told + took, tried.outcome.problem.isNotEmpty());
        return;
    }

    // Stage 9f.2: what the run came to: nothing, other notes in the place of the selected ones, or a new snippet.
    auto product = maket::script::productOf (job->session, run, job->asNew);
    const auto& outcome = product.outcome;
    auto said = [&] ()
    {
        const auto words = outcome.inWords();
        return product.what != maket::script::Product::nothing ? what + ": " + words + "." + took
                                                               : what + ": nothing changed" + (words.isNotEmpty() ? " (" + words + ")." : juce::String (".")) + took;
    };
    if (product.what == maket::script::Product::nothing)
    {
        if (run.result.isEmpty() && job->session.commandsRun.isEmpty())
            tell (shown + ": it returned nothing, so nothing was changed" + lines + "." + took);
        else if (job->session.givenAtStart == 0 && run.result.removeCharacters (" \t\r\n") == "[]")
            tell (shown + ": nothing is selected and the script returned no notes, so there is nothing to make a snippet of.");
        else
            tell (said(), outcome.problem.isNotEmpty());
        return;
    }
    if (product.what == maket::script::Product::newSnippet)
    {
        // The snippet that is open stays as it is: the result goes into a new one beside it.
        if (makeSnippetOf == nullptr)
        {
            tell (shown + ": what it returned is new material, which goes into a new snippet, and a new snippet can be made in a project only. This roll was opened from a file outside any project.", true);
            return;
        }
        const juce::String by = job->name.isNotEmpty() ? job->name : juce::String ("script");
        const auto name = product.isNewMaterial ? by : title + " (" + by + ")";
        const auto trouble = makeSnippetOf (product.roll, name, said() + (product.isNewMaterial ? " This is the new snippet the script made." : " This is the new snippet; \"" + title + "\" is as it was."));
        if (trouble.isNotEmpty()) tell (trouble, true);
        else                      tell (said() + (product.isNewMaterial ? " The new material is in a new snippet; this one is as it was." : " The result is in a new snippet; this one is as it was."));
        return;
    }
    if (document != job->rollAtStart || ! view.hasRoll())
    {
        tell (shown + ": the roll was changed while the script ran, so what it returned was not used. Run it again.", true);
        return;
    }

    // The notes may change places: a window of one note's slot would be of another note afterwards.
    if (slotWindow.isOpen()) slotWindow.close();
    change (what, [&] (maket::Roll& roll, maket::RollSelection& selected)
    {
        roll = product.roll;
        selected.clear();
        selected.notes = product.notes;
        return true;
    });
    tell (said(), outcome.problem.isNotEmpty());
    if (onEditionChanged) onEditionChanged();
}

void EditionPage::selectAll()
{
    if (! view.hasRoll()) return;
    selection = maket::edit::everything (*document);
    view.setSelection (selection);
    selectionChanged();
}

void EditionPage::stepSelection (maket::edit::Step step)
{
    if (! view.hasRoll()) return;
    if (selection.isEmpty())
    {
        // bach: with nothing selected the arrows to the sides scroll.
        if (step == maket::edit::Step::left)        view.scrollByPages (-0.5);
        else if (step == maket::edit::Step::right)  view.scrollByPages (0.5);
        return;
    }
    if (! maket::edit::step (*document, selection, step)) return;
    view.setSelection (selection);
    view.revealSelection();
    selectionChanged();
}

void EditionPage::toggleFlag (int flag)
{
    if (selection.isEmpty()) { setNotice ("Nothing is selected."); return; }
    change (flag == maket::flagLocked ? "Lock or unlock" : flag == maket::flagMuted ? "Mute or unmute" : "Solo or unsolo",
            [flag] (maket::Roll& roll, maket::RollSelection& chosen) { return maket::edit::toggleFlag (roll, chosen, flag); });
}

void EditionPage::soundSelection()
{
    if (selection.isEmpty()) { setNotice ("Nothing is selected."); return; }
    if (transport.isPlaying()) stopPlaying();
    const auto notes = maket::edit::onlySelected (*document, selection, true);
    startPlaying (0.0, false, &notes);
}

void EditionPage::playSelection()
{
    if (selection.isEmpty()) { setNotice ("Nothing is selected."); return; }
    if (transport.isPlaying()) stopPlaying();
    const auto notes = maket::edit::onlySelected (*document, selection, false);
    startPlaying (maket::edit::summary (*document, selection).firstOnset, true, &notes);
}

maket::transfer::ExportPlan& EditionPage::lastExportPlan()
{
    static maket::transfer::ExportPlan plan;
    return plan;
}

void EditionPage::exportRoll()
{
    if (! view.hasRoll()) return;
    namespace transfer = maket::transfer;

    // Stage 4e.8: the numbers the curves are written in; stage 4e.9: and the MIDI channel of every voice.
    const auto inUse = transfer::curveSlotsInUse (*document);
    auto plan = projectExportPlan ? projectExportPlan() : lastExportPlan();
    if (plan.preset != "own") plan = transfer::ExportPlan::of (plan.preset, *document);     // a preset is worked out for this roll; own ranges are kept as typed

    auto* w = new juce::AlertWindow ("Export: how the roll is written",
                                     juce::String (inUse.empty() ? "" : "Maket keeps the heights of a curve from 0 to 1. Choose what they become in the file: the bottom and the top of each "
                                                                        "slot's range. The file's slot table names the same range, so bach, ScAst and Maket read the curves back as they are. ")
                                         + "The MIDI channels are those the voices have, the code of their engine (1 conTimbre, 2 VSTi/MIDI, 5 synth, 4 silent, 6 soundfont, 7 open); "
                                           "type others when the file should say something else.",
                                     juce::MessageBoxIconType::NoIcon);
    juce::StringArray titles;
    for (const auto& name : transfer::ExportPlan::presets()) titles.add (transfer::ExportPlan::titleOf (name));
    w->addComboBox ("preset", titles, "Curves");
    w->getComboBoxComponent ("preset")->setEnabled (! inUse.empty());
    w->getComboBoxComponent ("preset")->setSelectedItemIndex (juce::jmax (0, transfer::ExportPlan::presets().indexOf (plan.preset)), juce::dontSendNotification);
    for (const auto& slot : inUse)
    {
        const auto range = plan.rangeFor (slot);
        w->addTextEditor ("slot" + juce::String (slot.number), transfer::rangeText (range.first, range.second),
                          "Slot " + juce::String (slot.number) + " (" + slot.name + "), " + juce::String (slot.notes) + (slot.notes == 1 ? " note" : " notes")
                              + ": bottom and top");
    }
    juce::StringArray voiceNames;
    for (const auto& voice : document->voices) voiceNames.add (voice.name);
    w->addTextEditor ("channels", transfer::channelsText (*document),
                      "MIDI channel of each voice, in their order (" + voiceNames.joinIntoString (", ").substring (0, 60) + (voiceNames.joinIntoString (", ").length() > 60 ? juce::String::fromUTF8 ("\xe2\x80\xa6") : juce::String()) + ")");
    juce::Component::SafePointer<juce::AlertWindow> window (w);
    const auto roll = std::make_shared<maket::Roll> (*document);
    w->getComboBoxComponent ("preset")->onChange = [window, roll, inUse]
    {
        if (window == nullptr) return;
        const auto name = transfer::ExportPlan::presets()[window->getComboBoxComponent ("preset")->getSelectedItemIndex()];
        if (name == "own") return;                                  // the fields stay as they are, to be typed over
        const auto chosen = transfer::ExportPlan::of (name, *roll);
        for (const auto& slot : inUse)
            if (auto* field = window->getTextEditor ("slot" + juce::String (slot.number)))
            {
                const auto range = chosen.rangeFor (slot);
                field->setText (transfer::rangeText (range.first, range.second), false);
            }
    };
    w->addButton (juce::String::fromUTF8 ("Choose the file\xe2\x80\xa6"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<EditionPage> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, window, roll, inUse] (int result)
    {
        if (result != 1 || safe == nullptr || window == nullptr) return;
        auto& page = *safe;
        const auto name = transfer::ExportPlan::presets()[juce::jmax (0, window->getComboBoxComponent ("preset")->getSelectedItemIndex())];
        const auto preset = transfer::ExportPlan::of (name, *roll);
        transfer::ExportPlan chosen;
        chosen.preset = name;
        bool asPreset = true;
        for (const auto& slot : inUse)
        {
            double low = 0.0, high = 1.0;
            const auto read = transfer::readRange (window->getTextEditorContents ("slot" + juce::String (slot.number)), low, high);
            if (read.failed()) { page.setNotice ("Not exported. Slot " + juce::String (slot.number) + ": " + read.getErrorMessage(), true); return; }
            const auto meant = preset.rangeFor (slot);
            if (std::abs (meant.first - low) > 1.0e-9 || std::abs (meant.second - high) > 1.0e-9) asPreset = false;
            if (std::abs (slot.low - low) > 1.0e-9 || std::abs (slot.high - high) > 1.0e-9) chosen.ranges[slot.number] = { low, high };
        }
        if (! asPreset) chosen.preset = "own";                      // a preset typed over is one's own
        else if (name != "own") chosen = preset;
        lastExportPlan() = chosen;
        if (page.keepExportPlan) page.keepExportPlan (chosen);      // (the channels are of this export only)
        const auto channels = transfer::readChannels (window->getTextEditorContents ("channels"), (int) roll->voices.size(), chosen.channels);
        if (channels.failed()) { page.setNotice ("Not exported. " + channels.getErrorMessage(), true); return; }
        page.chooseExportFile (chosen);
    }), true);
}

void EditionPage::chooseExportFile (const maket::transfer::ExportPlan& plan)
{
    if (! view.hasRoll()) return;
    const auto folder = current.existsAsFile() ? current.getParentDirectory() : settings.getFolder ("importsFolder");
    const auto name = current.existsAsFile() ? current.getFileName() : juce::File::createLegalFileName (title) + ".txt";
    exportChooser = std::make_unique<juce::FileChooser> ("Export as a bach.roll text file", folder.getChildFile (name), "*.txt");
    exportChooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                                [this, plan] (const juce::FileChooser& fc)
                                {
                                    auto file = fc.getResult();
                                    if (file == juce::File()) return;
                                    if (file.getFileExtension().isEmpty()) file = file.withFileExtension ("txt");
                                    const bool asKept = plan.changesNothing (*document);
                                    const auto wrote = maket::writeBachRollFile (file, asKept ? *document : maket::transfer::forExport (*document, plan));
                                    if (wrote.failed()) { setNotice (wrote.getErrorMessage(), true); return; }
                                    juce::StringArray written;
                                    if (plan.channels.size() == document->voices.size() && maket::transfer::channelsText (*document) != maket::transfer::channelsText (maket::transfer::forExport (*document, plan)))
                                        written.add ("channels " + maket::transfer::channelsText (maket::transfer::forExport (*document, plan)));
                                    for (const auto& [number, range] : plan.ranges)
                                        written.add ("slot " + juce::String (number) + " as " + maket::transfer::rangeText (range.first, range.second).replace (" ", " to "));
                                    // The full path fills the bar by itself; with ranges to tell, the file's name and folder are enough.
                                    if (asKept || written.isEmpty()) setNotice ("Exported to " + file.getFullPathName());
                                    else setNotice ("Exported " + file.getFileName() + " to " + file.getParentDirectory().getFileName() + "; " + written.joinIntoString (", "));
                                    if (current != juce::File()) { unkept = false; if (onEditStateChanged) onEditStateChanged(); }
                                });
}

// --- Stage 10a: the roll as a MIDI file ---

namespace
{
    /** What was chosen at the last export as a MIDI file, for the next one (of this session). */
    struct MidiExportChoices { juce::String tempo = "120"; int what = 0; int markers = 0; };
    MidiExportChoices& lastMidiExport()
    {
        static MidiExportChoices choices;
        return choices;
    }
}

void EditionPage::exportMidi()
{
    if (! view.hasRoll()) return;
    namespace midifile = maket::midifile;
    const auto engines = maket::slots::enginesOf (*document);
    const auto instruments = projectMidiDestinations ? projectMidiDestinations() : maket::midi::Destinations();
    const auto plan = midifile::planFor (*document, engines, instruments);

    // How each voice is written, for the one who exports to read before the file is made.
    juce::StringArray lines;
    int shown = 0, unwritten = 0;
    for (size_t v = 0; v < plan.voices.size(); ++v)
    {
        if (! plan.voices[v].written) ++unwritten;
        if (shown >= 24) continue;
        const auto name = document->voices[v].name.trim();
        lines.add ((name.isNotEmpty() ? name : "voice " + juce::String ((int) v + 1)) + " (" + maket::slots::engineLabel (engines[v]) + "): " + plan.voices[v].inWords());
        ++shown;
    }
    if ((int) plan.voices.size() > shown) lines.add (juce::String::fromUTF8 ("\xe2\x80\xa6 and ") + juce::String ((int) plan.voices.size() - shown) + " more voices, by the same rule.");
    if (unwritten == (int) plan.voices.size()) { setNotice ("Not exported: no voice of the roll has notes that sound.", true); return; }

    auto* w = new juce::AlertWindow ("Export as a MIDI file",
                                     "The file holds the messages the roll's instruments send to a port when it plays, a track for each voice. A voice on VSTi/MIDI is written as its instrument is set. "
                                     "A voice on another engine is written on a row of four channels with a bend range of two semitones, its curves as controllers 1 (slot 2) and 11 (slot 3); "
                                     "on one channel when none of its notes leaves its key. The roll counts in milliseconds: the tempo only says how the file counts them, "
                                     "and where a notation program draws its bars.",
                                     juce::MessageBoxIconType::NoIcon);
    w->addTextBlock (lines.joinIntoString ("\n") + (plan.remarks.isEmpty() ? juce::String() : "\n\n" + plan.remarks.joinIntoString (" ")));
    w->addTextEditor ("tempo", lastMidiExport().tempo, "Tempo (quarter notes a minute; at 60 a quarter note is a second)");
    w->addComboBox ("what", { "What plays: muted notes and voices are left out, with a solo only that is written", "Everything, muted or not" }, "Notes");
    w->getComboBoxComponent ("what")->setSelectedItemIndex (lastMidiExport().what, juce::dontSendNotification);
    w->addComboBox ("markers", { "The roll's markers as markers of the file", "No markers" }, "Markers");
    w->getComboBoxComponent ("markers")->setSelectedItemIndex (lastMidiExport().markers, juce::dontSendNotification);
    w->addButton (juce::String::fromUTF8 ("Choose the file\xe2\x80\xa6"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<juce::AlertWindow> window (w);
    juce::Component::SafePointer<EditionPage> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, window] (int result)
    {
        if (result != 1 || safe == nullptr || window == nullptr) return;
        auto& page = *safe;
        if (! page.view.hasRoll()) return;
        auto& kept = lastMidiExport();
        const auto typed = window->getTextEditorContents ("tempo").trim().replaceCharacter (',', '.');
        const double tempo = typed.getDoubleValue();
        if (! typed.containsOnly ("0123456789.") || tempo < 10.0 || tempo > 1000.0)
        {
            page.setNotice ("Not exported. The tempo is a number between 10 and 1000 (quarter notes a minute), such as 120 or 62.5.", true);
            return;
        }
        kept.tempo = typed;
        kept.what = juce::jmax (0, window->getComboBoxComponent ("what")->getSelectedItemIndex());
        kept.markers = juce::jmax (0, window->getComboBoxComponent ("markers")->getSelectedItemIndex());

        const auto folder = page.current.existsAsFile() ? page.current.getParentDirectory() : page.settings.getFolder ("importsFolder");
        const auto name = (page.current.existsAsFile() ? page.current.getFileNameWithoutExtension() : juce::File::createLegalFileName (page.title)) + ".mid";
        page.exportChooser = std::make_unique<juce::FileChooser> ("Export as a MIDI file", folder.getChildFile (name), "*.mid");
        page.exportChooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                                         [safe, tempo] (const juce::FileChooser& fc)
                                         {
                                             auto file = fc.getResult();
                                             if (file == juce::File() || safe == nullptr || ! safe->view.hasRoll()) return;
                                             auto& p = *safe;
                                             if (file.getFileExtension().isEmpty()) file = file.withFileExtension ("mid");
                                             // The plan is made anew, for the roll as it is at this moment.
                                             const auto enginesNow = maket::slots::enginesOf (*p.document);
                                             auto planNow = maket::midifile::planFor (*p.document, enginesNow,
                                                                                      p.projectMidiDestinations ? p.projectMidiDestinations() : maket::midi::Destinations());
                                             planNow.tempo = tempo;
                                             planNow.whatPlays = lastMidiExport().what == 0;
                                             planNow.markers = lastMidiExport().markers == 0;
                                             planNow.title = p.title;
                                             maket::midifile::Written facts;
                                             const auto wrote = maket::midifile::writeFile (*p.document, enginesNow, planNow, file, &facts);
                                             if (wrote.failed()) { p.setNotice ("Not exported. " + wrote.getErrorMessage(), true); return; }
                                             p.setNotice ("Exported " + file.getFileName() + " to " + file.getParentDirectory().getFileName() + ": " + facts.summary()
                                                          + (planNow.remarks.isEmpty() ? juce::String() : " Some voices share channels."));
                                         });
    }), true);
}

// --- Stage 10b: the roll as an OpenMusic instance; stage 10c: as SPEAR partials ---

namespace
{
    struct OtherExportChoices { int omWhat = 0; int omScale = 0; int spearWhat = 0; };
    OtherExportChoices& lastOtherExport()
    {
        static OtherExportChoices choices;
        return choices;
    }
}

void EditionPage::exportOpenMusic()
{
    if (! view.hasRoll()) return;
    namespace om = maket::openmusic;
    juce::StringArray lines;
    int shown = 0;
    for (size_t v = 0; v < document->voices.size(); ++v)
    {
        if (shown >= 24) break;
        const auto& voice = document->voices[v];
        const auto name = voice.name.trim();
        lines.add ((name.isNotEmpty() ? name : "voice " + juce::String ((int) v + 1)) + ": "
                   + (voice.omGrid.isNotEmpty() ? om::gridInWords (voice.omGrid) + ", as it came from OpenMusic" : om::gridInWords (om::gridByPitches (voice)) + ", by its pitches"));
        ++shown;
    }
    if ((int) document->voices.size() > shown) lines.add (juce::String::fromUTF8 ("â¦ and ") + juce::String ((int) document->voices.size() - shown) + " more voices, by the same rule.");

    auto* w = new juce::AlertWindow ("Export as an OpenMusic instance",
                                     "The file is an instance as OpenMusic saves one (.omi): a chord-seq for a roll of one voice, a multi-seq of chord-seqs for more. "
                                     "It holds each note's pitch in cents, its onset and duration in milliseconds and its velocity. Glides, slots and markers have no place in a chord-seq and are left out. "
                                     "The scale is the one OpenMusic draws the notes in; the pitches in the file are exact to the cent whichever you choose.",
                                     juce::MessageBoxIconType::NoIcon);
    w->addTextBlock ("With \"each voice its own\":\n" + lines.joinIntoString ("\n"));
    w->addComboBox ("what", { "What plays: muted notes and voices are left out, with a solo only that is written", "Everything, muted or not" }, "Notes");
    w->getComboBoxComponent ("what")->setSelectedItemIndex (lastOtherExport().omWhat, juce::dontSendNotification);
    juce::StringArray scales { "Each voice its own" };
    for (const auto& grid : om::grids()) scales.add (grid.name + " (" + grid.value + ")");
    w->addComboBox ("scale", scales, "OpenMusic's scale");
    w->getComboBoxComponent ("scale")->setSelectedItemIndex (juce::jlimit (0, scales.size() - 1, lastOtherExport().omScale), juce::dontSendNotification);
    w->addButton (juce::String::fromUTF8 ("Choose the file\xe2\x80\xa6"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<juce::AlertWindow> window (w);
    juce::Component::SafePointer<EditionPage> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, window] (int result)
    {
        if (result != 1 || safe == nullptr || window == nullptr) return;
        auto& page = *safe;
        if (! page.view.hasRoll()) return;
        auto& kept = lastOtherExport();
        kept.omWhat = juce::jmax (0, window->getComboBoxComponent ("what")->getSelectedItemIndex());
        kept.omScale = juce::jmax (0, window->getComboBoxComponent ("scale")->getSelectedItemIndex());

        const auto folder = page.current.existsAsFile() ? page.current.getParentDirectory() : page.settings.getFolder ("importsFolder");
        const auto name = (page.current.existsAsFile() ? page.current.getFileNameWithoutExtension() : juce::File::createLegalFileName (page.title)) + ".omi";
        page.exportChooser = std::make_unique<juce::FileChooser> ("Export as an OpenMusic instance", folder.getChildFile (name), "*.omi");
        page.exportChooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                                         [safe] (const juce::FileChooser& fc)
                                         {
                                             auto file = fc.getResult();
                                             if (file == juce::File() || safe == nullptr || ! safe->view.hasRoll()) return;
                                             auto& p = *safe;
                                             if (file.getFileExtension().isEmpty()) file = file.withFileExtension ("omi");
                                             maket::openmusic::WritePlan plan;
                                             plan.whatPlays = lastOtherExport().omWhat == 0;
                                             const int scale = lastOtherExport().omScale;
                                             const auto& all = maket::openmusic::grids();
                                             if (scale >= 1 && scale <= (int) all.size()) plan.grid = all[(size_t) (scale - 1)].value;
                                             maket::openmusic::Written facts;
                                             const auto wrote = maket::openmusic::writeFile (*p.document, plan, file, &facts);
                                             if (wrote.failed()) { p.setNotice ("Not exported. " + wrote.getErrorMessage(), true); return; }
                                             p.setNotice ("Exported " + file.getFileName() + " to " + file.getParentDirectory().getFileName() + ": " + facts.summary());
                                         });
    }), true);
}

void EditionPage::exportSpear()
{
    if (! view.hasRoll()) return;
    const auto pitch = standardPitch();
    auto* w = new juce::AlertWindow ("Export as SPEAR partials",
                                     "The file is a text of partials as SPEAR writes and imports one (its text format \"partials\"): a partial for each note, with a point every 10 ms. "
                                     "Its frequency follows the note's pitch and its glide, counted from a' = " + juce::String (pitch, 1).upToLastOccurrenceOf (".0", false, false) + " Hz. "
                                     "Its amplitude follows the note's velocity (127 is 0.1, 1 lies 60 dB lower) and the curve of slot 2. The other slots and the markers are left out: "
                                     "a partial has frequency and amplitude alone.",
                                     juce::MessageBoxIconType::NoIcon);
    w->addComboBox ("what", { "What plays: muted notes and voices are left out, with a solo only that is written", "Everything, muted or not" }, "Notes");
    w->getComboBoxComponent ("what")->setSelectedItemIndex (lastOtherExport().spearWhat, juce::dontSendNotification);
    w->addButton (juce::String::fromUTF8 ("Choose the file\xe2\x80\xa6"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<juce::AlertWindow> window (w);
    juce::Component::SafePointer<EditionPage> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, window] (int result)
    {
        if (result != 1 || safe == nullptr || window == nullptr) return;
        auto& page = *safe;
        if (! page.view.hasRoll()) return;
        lastOtherExport().spearWhat = juce::jmax (0, window->getComboBoxComponent ("what")->getSelectedItemIndex());

        const auto folder = page.current.existsAsFile() ? page.current.getParentDirectory() : page.settings.getFolder ("importsFolder");
        // (SPEAR's own name for such a file ends in "(partials)"; a roll that came from one has it already.)
        const auto stem = page.current.existsAsFile() ? page.current.getFileNameWithoutExtension() : juce::File::createLegalFileName (page.title);
        const auto name = stem + (stem.endsWithIgnoreCase ("(partials)") ? ".txt" : " (partials).txt");
        page.exportChooser = std::make_unique<juce::FileChooser> ("Export as SPEAR partials", folder.getChildFile (name), "*.txt");
        page.exportChooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                                         [safe] (const juce::FileChooser& fc)
                                         {
                                             auto file = fc.getResult();
                                             if (file == juce::File() || safe == nullptr || ! safe->view.hasRoll()) return;
                                             auto& p = *safe;
                                             if (file.getFileExtension().isEmpty()) file = file.withFileExtension ("txt");
                                             maket::spear::WritePlan plan;
                                             plan.whatPlays = lastOtherExport().spearWhat == 0;
                                             plan.standardPitch = p.standardPitch();
                                             maket::spear::Written facts;
                                             const auto wrote = maket::spear::writeFile (*p.document, plan, file, &facts);
                                             if (wrote.failed()) { p.setNotice ("Not exported. " + wrote.getErrorMessage(), true); return; }
                                             p.setNotice ("Exported " + file.getFileName() + " to " + file.getParentDirectory().getFileName() + ": " + facts.summary());
                                         });
    }), true);
}

// --- The menus of the right button (bach's popup menus; the entries of later stages come with those stages) ---

void EditionPage::showMenu (int where, const maket::NoteRef& clicked, double ms)
{
    enum { inspect = 1, lock, unlock, mute, unmute, solo, unsolo, noSolos, noMutes, sound, tillHere, fromHere, deleteThem, sliceNote,
           snapToGrid, retranscribe, rippleDeleteThem, copyThem, pasteReplace, alignThem, distributeThem, legatoThem, pasteHere, pasteOriginal,
           alignMergeThem, groupThem, copyLineOfIt, pasteLineToThem, addMarkerHere, addBarLineHere,
           notesOfBlock, showBlock, renderAgainHere,
           spellingFirst = 100, slotFirst = 300, copySlotFirst = 400, pasteSlotFirst = 500 };
    const auto clickedPlace = view.mousePlace();        // the menu opens under the mouse: the voice a "Paste" on empty paper goes to
    const bool onNote = where != 0;
    juce::PopupMenu menu;
    juce::String clickedSource;         // stage 14b: where the clicked note came from, when it was rendered
    std::vector<maket::notation::Spelling> spellings;
    if (onNote)
    {
        if (where == 2)
        {
            // On a duration line bach offers "Slice Note" alone; here it leads the note's menu.
            menu.addItem (sliceNote, "Slice Note", ! maket::edit::isLocked (*document, clicked));
            menu.addSeparator();
        }
        const int locked = maket::edit::flagState (*document, selection, maket::flagLocked);
        const int muted = maket::edit::flagState (*document, selection, maket::flagMuted);
        const int soloed = maket::edit::flagState (*document, selection, maket::flagSolo);
        menu.addItem (inspect, "Open Inspector", true, false);
        menu.addItem (deleteThem, "Delete Selection");
        menu.addItem (rippleDeleteThem, "Ripple Delete Selection");
        {
            // Stage 4d.1, as bach: Copy and Paste are submenus (the duration line and the slots join them with stage 4e).
            juce::PopupMenu copyMenu, pasteMenu;
            copyMenu.addItem (copyThem, "Copy Selection");
            copyMenu.addItem (copyLineOfIt, "Copy Duration Line");               // stage 4e.2
            pasteMenu.addItem (pasteReplace, "Paste Replace Selection", canPaste());
            pasteMenu.addItem (pasteLineToThem, "Paste Duration Line", canPasteLine());
            {
                // Stage 4e.5, as bach: Copy Slot and Paste Slot, with the slots of the clicked note's voice by name.
                juce::PopupMenu copySlots, pasteSlots;
                const auto& clip = slotClipboard();
                const bool oneSlot = ! clip.isEmpty() && clip.what != maket::slots::SlotClip::What::allSlots;
                copySlots.addItem (copySlotFirst, "All Slots");
                copySlots.addSeparator();
                pasteSlots.addItem (pasteSlotFirst, clip.what == maket::slots::SlotClip::What::allSlots ? "All Slots" : "To Original Slot", ! clip.isEmpty());
                pasteSlots.addSeparator();
                const auto* clickedNote = maket::edit::noteAt (*document, clicked);
                for (const auto& shown : maket::slots::shownSlots (*document, clicked.voice, plan()))
                {
                    const auto name = juce::String (shown.number) + juce::String::fromUTF8 ("  \xc2\xb7  ") + shown.label;
                    copySlots.addItem (copySlotFirst + shown.number, name, true, clickedNote != nullptr && maket::slots::holds (*clickedNote, shown.number));
                    pasteSlots.addItem (pasteSlotFirst + shown.number, name, oneSlot && maket::slots::fits (*document, clip, shown.number));
                }
                copyMenu.addSubMenu ("Copy Slot", copySlots);
                pasteMenu.addSubMenu ("Paste Slot", pasteSlots, ! clip.isEmpty());
            }
            menu.addSubMenu ("Copy", copyMenu);
            menu.addSubMenu ("Paste", pasteMenu);
        }
        {
            // Stage 4e.3, bach's Slots submenu: the slots this voice shows; a tick at those the note holds something in.
            juce::PopupMenu slotMenu;
            const auto* note = maket::edit::noteAt (*document, clicked);
            for (const auto& shown : maket::slots::shownSlots (*document, clicked.voice, plan()))
            {
                const auto key = bindings.get ("slot.open." + juce::String (shown.number)).toDisplay();
                slotMenu.addItem (slotFirst + shown.number, juce::String (shown.number) + "   " + shown.label + (key.isNotEmpty() ? "      " + key : juce::String()),
                                  true, note != nullptr && maket::slots::holds (*note, shown.number));
            }
            if (slotMenu.getNumItems() > 0) menu.addSubMenu ("Slots", slotMenu);
        }
        menu.addSeparator();
        // Stage 4c.1, as bach: the spellings of the clicked note, then two entries for the whole selection.
        if (const auto* note = maket::edit::noteAt (*document, clicked))
        {
            const int division = view.toneDivision();
            spellings = maket::notation::spellings (note->cents, division);
            const auto now = maket::notation::spellAs (note->pitchName, note->cents, division);
            const bool free = ! maket::edit::isLocked (*document, clicked);
            juce::PopupMenu sub;
            for (size_t i = 0; i < spellings.size(); ++i)
            {
                const bool writable = i == 0 || maket::notation::pitchNameFor (spellings[i], note->cents).isNotEmpty();
                sub.addItem (spellingFirst + (int) i, maket::notation::shortName (spellings[i]), free && writable, spellings[i] == now);
            }
            menu.addSubMenu ("Enharmonicity", sub);
        }
        menu.addItem (snapToGrid, "Snap Pitch To Grid");
        menu.addItem (retranscribe, "Retranscribe Pitches");
        menu.addSeparator();
        menu.addItem (groupThem, maket::edit::groupOfAll (*document, selection) > 0 ? "Ungroup" : "Group");      // Maket's own entry; bach has the key only
        menu.addSeparator();
        menu.addItem (alignThem, "Align In Time");
        menu.addItem (alignMergeThem, "Align In Time And Merge Into One Chord");
        menu.addItem (distributeThem, "Evenly Distribute In Time");
        menu.addItem (legatoThem, "Legato");
        menu.addSeparator();
        menu.addItem (lock, "Lock", locked != 1);
        menu.addItem (unlock, "Unlock", locked != 0);
        menu.addItem (mute, "Mute", muted != 1);
        menu.addItem (unmute, "Unmute", muted != 0);
        menu.addItem (solo, "Solo", soloed != 1);
        menu.addItem (unsolo, "Unsolo", soloed != 0);
        menu.addSeparator();
        menu.addItem (noSolos, "No Solos");
        menu.addItem (noMutes, "No Mutes");
        menu.addItem (addMarkerHere, "Add Marker");      // stage 4f.2 (P12)
        menu.addItem (addBarLineHere, "Add Bar Line");   // stage 11a
        menu.addSeparator();
        menu.addItem (sound, "Dump Selection: let it sound at once");
        // Stage 14b: a rendered note knows its block.
        if (const auto* note = maket::edit::noteAt (*document, clicked); note != nullptr && note->source.isNotEmpty())
        {
            clickedSource = note->source;
            menu.addSeparator();
            menu.addItem (notesOfBlock, "Select the Notes of This Block");
            menu.addItem (showBlock, "Show Its Block on the Build Surface", (bool) onShowSourceBlock);
        }
        if (canRenderAgain && canRenderAgain())
        {
            if (clickedSource.isEmpty()) menu.addSeparator();
            menu.addItem (renderAgainHere, juce::String::fromUTF8 ("Render Again\xe2\x80\xa6"));
        }
    }
    else
    {
        menu.addItem (noSolos, "No Solos");
        menu.addItem (noMutes, "No Mutes");
        menu.addSeparator();
        menu.addItem (addMarkerHere, "Add Marker");      // stage 4f.2 (P33)
        menu.addItem (addBarLineHere, "Add Bar Line");   // stage 11a
        menu.addItem (tillHere, "Select All Items Till Here");
        menu.addItem (fromHere, "Select All Items From Here");
        menu.addSeparator();
        menu.addItem (pasteHere, "Paste", canPaste() && clickedPlace.voice >= 0);
        menu.addItem (pasteOriginal, "Paste At Original Position", canPaste());
        if (canRenderAgain && canRenderAgain())         // stage 14b
        {
            menu.addSeparator();
            menu.addItem (renderAgainHere, juce::String::fromUTF8 ("Render Again\xe2\x80\xa6"));
        }
    }

    juce::Component::SafePointer<EditionPage> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options(), [safe, ms, clicked, spellings, clickedPlace, clickedSource] (int chosen)
    {
        if (safe == nullptr || chosen == 0) return;
        auto& page = *safe;
        if (chosen >= spellingFirst && chosen < spellingFirst + (int) spellings.size())
        {
            const auto wanted = spellings[(size_t) (chosen - spellingFirst)];
            const int division = page.view.toneDivision();
            page.change ("Spelling", [clicked, wanted, division] (maket::Roll& roll, maket::RollSelection&) { return maket::edit::respell (roll, clicked, wanted, division); });
            return;
        }
        const auto mark = [&page] (const char* what, int flag, bool on)
        {
            page.change (what, [flag, on] (maket::Roll& roll, maket::RollSelection& s) { return maket::edit::setFlag (roll, s, flag, on); });
        };
        // Stage 4e.5: Copy Slot (of the clicked note) and Paste Slot (to the selected notes).
        if (chosen >= copySlotFirst && chosen <= copySlotFirst + 30)   { page.copySlotOf (clicked, chosen - copySlotFirst); return; }
        if (chosen >= pasteSlotFirst && chosen <= pasteSlotFirst + 30) { page.pasteSlotClip (chosen - pasteSlotFirst, false); return; }
        // Stage 4e.3: a slot of the clicked note (the right button has selected it).
        if (chosen > slotFirst && chosen <= slotFirst + 30)
        {
            maket::RollSelection one;
            one.notes.insert (clicked);
            if (! page.selection.has (clicked)) { page.selection = one; page.view.setSelection (one); page.selectionChanged(); }
            page.slotOwner = clicked;
            page.showSlot (chosen - slotFirst, true);
            return;
        }
        switch (chosen)
        {
            case inspect:   page.inspectWithKeys(); break;
            case lock:      mark ("Lock", maket::flagLocked, true); break;
            case unlock:    mark ("Unlock", maket::flagLocked, false); break;
            case mute:      mark ("Mute", maket::flagMuted, true); break;
            case unmute:    mark ("Unmute", maket::flagMuted, false); break;
            case solo:      mark ("Solo", maket::flagSolo, true); break;
            case unsolo:    mark ("Unsolo", maket::flagSolo, false); break;
            case noSolos:   page.change ("No Solos", [] (maket::Roll& roll, maket::RollSelection&) { return maket::edit::clearFlag (roll, maket::flagSolo); }); break;
            case noMutes:   page.change ("No Mutes", [] (maket::Roll& roll, maket::RollSelection&) { return maket::edit::clearFlag (roll, maket::flagMuted); }); break;
            case sound:     page.soundSelection(); break;
            case deleteThem: page.deleteSelection(); break;
            case rippleDeleteThem:  page.rippleDeleteSelection(); break;
            case copyThem:          page.copySelection (false); break;
            case copyLineOfIt:      page.copyDurationLine (&clicked); break;
            case pasteLineToThem:   page.pasteDurationLine(); break;
            case pasteReplace:      page.pasteClip (Paste::replace); break;
            case alignThem:         page.alignSelection(); break;
            case alignMergeThem:    page.alignMergeSelection(); break;
            case groupThem:         page.toggleGroup(); break;
            case distributeThem:    page.distributeSelection(); break;
            case legatoThem:        page.legatoSelection(); break;
            case pasteHere:         page.pasteAt (false, ms, clickedPlace.voice, false); break;      // bach: at the clicked time, in the clicked voice
            case pasteOriginal:     page.pasteAt (true, 0.0, -1, false); break;                      // bach: the original times and voices
            case snapToGrid:    page.noteKey (NoteKey::snapToGrid); break;
            case retranscribe:  page.noteKey (NoteKey::retranscribe); break;
            case sliceNote:
                if (! page.change ("Slice a note", [clicked, ms] (maket::Roll& roll, maket::RollSelection& chosenNotes) { return maket::edit::slice (roll, chosenNotes, clicked, ms); }))
                    page.setNotice ("The note is not cut: the click was too near one of its ends.");
                break;
            case addMarkerHere: page.addMarker (ms); break;
            case addBarLineHere: page.addBarLine (ms); break;
            case notesOfBlock:      page.selectNotesOfBlock (maket::render::NoteSource::fromText (clickedSource).block); break;      // stage 14b
            case showBlock:         if (page.onShowSourceBlock) page.onShowSourceBlock (clickedSource); break;
            case renderAgainHere:   if (page.onRenderAgain) page.onRenderAgain(); break;
            case tillHere:
            case fromHere:
                page.selection = chosen == tillHere ? maket::edit::until (*page.document, ms) : maket::edit::from (*page.document, ms);
                page.view.setSelection (page.selection);
                page.selectionChanged();
                break;
            default: break;
        }
    });
}

// --- Stage 14b: a render ----------------------------------------------------------

void EditionPage::selectNotesOfBlock (const juce::String& block)
{
    if (block.isEmpty()) return;
    maket::RollSelection found;
    const auto& roll = *document;
    for (size_t v = 0; v < roll.voices.size(); ++v)
        for (size_t c = 0; c < roll.voices[v].chords.size(); ++c)
        {
            const auto& notes = roll.voices[v].chords[c].notes;
            for (size_t n = 0; n < notes.size(); ++n)
                if (notes[n].source.isNotEmpty() && maket::render::NoteSource::fromText (notes[n].source).block == block)
                    found.notes.insert ({ (int) v, (int) c, (int) n });
        }
    if (found.notes.empty()) return;
    selection = found;
    view.setSelection (selection);
    selectionChanged();
    setNotice (juce::String ((int) found.notes.size()) + (found.notes.size() == 1 ? " note" : " notes") + " of that block selected");
}

bool EditionPage::selectedStretch (double& from, double& to, juce::StringArray& voices) const
{
    if (selection.notes.empty()) return false;
    const auto sum = maket::edit::summary (*document, selection);
    from = sum.firstOnset;
    to = sum.lastEnd;
    voices.clear();
    for (const auto& ref : selection.notes)
        if (ref.voice >= 0 && ref.voice < (int) document->voices.size())
            voices.addIfNotAlreadyThere (document->voices[(size_t) ref.voice].name.trim());
    return to > from;
}

bool EditionPage::renderAgain (const maket::render::Rendered& fresh, double origin, const maket::render::Part& part, maket::render::Again& done)
{
    return change ("Render Again", [&] (maket::Roll& roll, maket::RollSelection& chosen)
    {
        done = maket::render::renderAgain (roll, fresh, origin, part);
        chosen = {};                    // (what was selected may be gone)
        return done.removed + done.added > 0 || ! done.newVoices.isEmpty();
    });
}

// --- The inspector ----------------------------------------------------------------

void EditionPage::inspectWithKeys()
{
    if (showInspectorPanel) showInspectorPanel();
    refreshInspector();
    if (inspector != nullptr) inspector->takeKeys();
}

bool EditionPage::inspectorKey (const juce::KeyPress& key)
{
    using maket::edit::Step;
    const auto go = [this] (Step step)
    {
        if (selection.isEmpty())
        {
            // From nothing: into the roll, at the first chord of the first voice that has one.
            if (step != Step::right && step != Step::son) return;
            for (int v = 0; v < (int) document->voices.size() && selection.isEmpty(); ++v)
            {
                maket::RollSelection voice;
                voice.voice = v;
                if (maket::edit::step (*document, voice, Step::son)) selection = voice;
            }
        }
        else if (! maket::edit::step (*document, selection, step))
        {
            // Out of the outermost element: the keys go back to the roll.
            if (step == Step::father) view.grabKeyboardFocus();
            return;
        }
        view.setSelection (selection);
        view.revealSelection();
        selectionChanged();
    };
    if (keys::is (bindings, "inspector.next", key))     { go (Step::right); return true; }
    if (keys::is (bindings, "inspector.previous", key)) { go (Step::left); return true; }
    if (keys::is (bindings, "inspector.above", key))    { go (Step::up); return true; }
    if (keys::is (bindings, "inspector.below", key))    { go (Step::down); return true; }
    if (keys::is (bindings, "inspector.son", key))      { go (Step::son); return true; }
    if (keys::is (bindings, "inspector.father", key))   { go (Step::father); return true; }
    if (keys::is (bindings, "inspector.field", key))    { if (inspector != nullptr) inspector->editNextField(); return true; }
    return false;
}

juce::String EditionPage::typedNumber (const juce::String& typed, double& value) const
{
    const auto text = typed.trim().replaceCharacter (',', '.');
    if (text.isEmpty() || ! text.containsOnly ("0123456789.-+") || ! text.containsAnyOf ("0123456789")) return "Type a number.";
    value = text.getDoubleValue();
    return {};
}

void EditionPage::refreshInspector()
{
    if (inspector == nullptr || ! isShowing() || ! view.hasRoll()) return;
    using Field = Inspector::Field;
    using maket::edit::numberText;
    const auto& roll = *document;
    std::vector<Field> fields;
    juce::String kind, name, note;

    const auto marks = [] (int itemFlags)
    {
        juce::StringArray words;
        if (itemFlags & maket::flagLocked) words.add ("locked");
        if (itemFlags & maket::flagMuted)  words.add ("muted");
        if (itemFlags & maket::flagSolo)   words.add ("solo");
        return words.isEmpty() ? juce::String ("none") : words.joinIntoString (", ");
    };
    const auto voiceLabel = [&roll] (int v)
    {
        const auto& voice = roll.voices[(size_t) v];
        return voice.name.isNotEmpty() ? voice.name + "  (voice " + juce::String (v + 1) + ")" : "voice " + juce::String (v + 1);
    };
    const auto markKeys = juce::String ("Marks change with ") + bindings.get ("roll.lock").toDisplay() + " (lock), " + bindings.get ("roll.mute").toDisplay()
                          + " (mute) and " + bindings.get ("roll.solo").toDisplay() + " (solo).";

    // Typed values: each goes through `change`, so it can be undone, and answers with what is wrong.
    const auto durationField = [this] (const juce::String& shown)
    {
        return Field { "Duration (ms)", shown, [this] (const juce::String& typed)
        {
            double ms = 0.0;
            const auto wrong = typedNumber (typed, ms);
            if (wrong.isNotEmpty()) return wrong;
            if (ms < 1.0) return juce::String ("A note lasts at least 1 ms.");
            change ("Duration", [ms] (maket::Roll& r, maket::RollSelection& s) { return maket::edit::setDuration (r, s, ms); });
            return juce::String();
        } };
    };
    const auto velocityField = [this] (const juce::String& shown)
    {
        return Field { "Velocity (1 to 127)", shown, [this] (const juce::String& typed)
        {
            double value = 0.0;
            const auto wrong = typedNumber (typed, value);
            if (wrong.isNotEmpty()) return wrong;
            if (value < 1.0 || value > 127.0) return juce::String ("A velocity lies between 1 and 127.");
            const int velocity = juce::roundToInt (value);
            change ("Velocity", [velocity] (maket::Roll& r, maket::RollSelection& s) { return maket::edit::setVelocity (r, s, velocity); });
            return juce::String();
        } };
    };
    const auto onsetField = [this] (int v, int c, double onset)
    {
        return Field { "Onset (ms)", numberText (onset), [this, v, c] (const juce::String& typed)
        {
            double ms = 0.0;
            const auto wrong = typedNumber (typed, ms);
            if (wrong.isNotEmpty()) return wrong;
            if (ms < 0.0) return juce::String ("A roll begins at 0.");
            change ("Onset", [v, c, ms] (maket::Roll& r, maket::RollSelection& s) { return maket::edit::setOnset (r, s, v, c, ms); });
            return juce::String();
        } };
    };
    // Stage 11e: where the chord begins as a place in its bar, when the roll has bars; it can be typed.
    const auto placeField = [this] (int v, int c, double onset)
    {
        return Field { "In its bar", maket::musical::placeText (view.barLayout(), onset), [this, v, c, onset] (const juce::String& typed)
        {
            double ms = 0.0;
            if (const auto read = maket::musical::parsePlace (view.barLayout(), typed, ms); read.failed()) return read.getErrorMessage();
            if (onBeatGrid())
            {
                // In musical time the chord keeps its note values on the way.
                const auto map = view.clock();
                const double wholes = map.wholesAt (ms) - map.wholesAt (onset);
                change ("Onset", [map, wholes] (maket::Roll& r, maket::RollSelection& s) { return maket::edit::retime (r, s, [&map, wholes] (double t) { return map.msAt (map.wholesAt (t) + wholes); }); });
            }
            else
                change ("Onset", [v, c, ms] (maket::Roll& r, maket::RollSelection& s) { return maket::edit::setOnset (r, s, v, c, ms); });
            return juce::String();
        } };
    };
    const auto pitchField = [this] (const maket::NoteRef& ref, const maket::Note& n)
    {
        return Field { "Pitch (cents, or a name as C#5)", maket::edit::pitchText (n), [this, ref] (const juce::String& typed)
        {
            double cents = 0.0;
            juce::String asNamed;
            if (! maket::edit::readPitch (typed, cents, asNamed))
                return juce::String ("Type cents (6000 is middle C) or a note name (C5 is middle C, C#5, Eb4).");
            change ("Pitch", [ref, cents, asNamed] (maket::Roll& r, maket::RollSelection&) { return maket::edit::setPitch (r, ref, cents, asNamed); });
            return juce::String();
        } };
    };
    const auto holds = [] (const maket::Note& n)
    {
        juce::StringArray parts;
        if (! n.breakpoints.empty()) parts.add ("a glide of " + juce::String ((int) n.breakpoints.size()) + " points");
        if (! n.slots.empty())
        {
            // Stage 4e.1: which slots, by their numbers (their content is shown from stage 4e.3 on).
            juce::StringArray numbers;
            for (const auto& slot : n.slots) numbers.add (juce::String (slot.number));
            parts.add ((n.slots.size() == 1 ? "slot " : "slots ") + numbers.joinIntoString (", "));
        }
        return parts.joinIntoString (", ");
    };
    // One value for all selected notes, or "mixed".
    const auto shared = [&roll, this] (const std::function<juce::String (const maket::Note&)>& of)
    {
        juce::String value;
        bool first = true;
        for (const auto& r : selection.notes)
            if (const auto* n = maket::edit::noteAt (roll, r))
            {
                const auto text = of (*n);
                if (first) value = text;
                else if (text != value) return juce::String ("mixed");
                first = false;
            }
        return value;
    };

    // Stage 4c.1 (Joost, at the test of 4b): with several notes selected, each one's velocity, and while they are
    // dragged by how much. In the order of the roll; a long list is cut.
    const auto eachVelocity = [&roll, this]
    {
        juce::StringArray values;
        int more = 0;
        for (const auto& r : selection.notes)
            if (const auto* n = maket::edit::noteAt (roll, r))
            {
                if (values.size() < 24) values.add (juce::String (n->velocity));
                else                    ++more;
            }
        auto text = values.joinIntoString (", ");
        if (more > 0) text << juce::String::fromUTF8 (" \xe2\x80\xa6 and ") << more << " more";
        if (velocityDragged != 0)
            text << "   (this drag: " << (velocityDragged > 0 ? "+" : "") << velocityDragged << ")";
        return text;
    };

    if (! selection.markers.empty())
    {
        // Stage 4f.3: markers selected.
        const int index = *selection.markers.begin();
        if (selection.markers.size() == 1 && index < (int) roll.markers.size())
        {
            const auto& marker = roll.markers[(size_t) index];
            name = marker.nameAsText();
            auto set = [this, index] (const char* what, const std::function<juce::Result (maket::Roll&, int&)>& how)
            {
                juce::String wrong;
                change (what, [&] (maket::Roll& r, maket::RollSelection& now)
                {
                    int at = index;
                    const auto done = how (r, at);
                    if (done.failed()) { wrong = done.getErrorMessage(); return false; }
                    now = {};
                    now.markers.insert (at);
                    return true;
                });
                return wrong;
            };
            fields.push_back ({ "Name", name, [set] (const juce::String& typed)
            {
                return set ("Rename Marker", [&typed] (maket::Roll& r, int& at) { return maket::markers::rename (r, at, typed); });
            } });
            fields.push_back ({ "At (ms)", numberText (marker.position), [set] (const juce::String& typed)
            {
                const auto text = typed.trim().replaceCharacter (',', '.');
                if (text.isEmpty() || ! text.containsOnly ("0123456789.")) return juce::String ("A time is a number of milliseconds.");
                return set ("Move Marker", [&text] (maket::Roll& r, int& at) { at = maket::markers::move (r, at, text.getDoubleValue()); return juce::Result::ok(); });
            } });
            const auto role = marker.role.isEmpty() ? juce::String ("none") : marker.role;
            const auto value = maket::markers::valueText (marker);
            fields.push_back ({ "Role", role, [set, value] (const juce::String& typed)
            {
                // (stage 4g.1: chosen from a list; the words are bach's own)
                const auto wanted = typed.trim().toLowerCase();
                return set ("Marker Role", [&] (maket::Roll& r, int& at)
                {
                    // A time signature or a tempo starts with a usual value, or keeps the one it had.
                    const auto with = wanted == "timesig" ? (r.markers[(size_t) at].role == "timesig" && value.isNotEmpty() ? value : juce::String ("4 4"))
                                    : wanted == "tempo"   ? (r.markers[(size_t) at].role == "tempo" && value.isNotEmpty() ? value : juce::String ("1/4 60")) : juce::String();
                    return maket::markers::setRole (r, at, wanted, with);
                });
            }, maket::markers::allRoles() });
            if (role == "timesig" || role == "tempo")
                fields.push_back ({ role == "timesig" ? "Time signature" : "Tempo", value, [set, role] (const juce::String& typed)
                {
                    return set (role == "timesig" ? "Time Signature" : "Tempo", [&] (maket::Roll& r, int& at) { return maket::markers::setRole (r, at, role, typed); });
                } });
            // Stage 11a: the bar that begins at this marker, and its tempo, which can be typed.
            const auto barLayout = maket::bars::layout (roll);
            if (const auto* bar = barLayout.ofMarker (index); bar != nullptr && bar->kind == maket::bars::Bar::Kind::drawn)
                fields.push_back ({ "Tempo of its bar", bar->tempoText(), [this, set] (const juce::String& typed)
                {
                    if (! onBeatGrid())
                        return set ("Tempo of a Bar", [&typed] (maket::Roll& r, int& at) { return maket::bars::setTempo (r, at, typed); });
                    // Stage 11e: in musical time the bar's notes go with its tempo, and all that follows moves along.
                    maket::musical::Moved moved;
                    const auto wrong = set ("Tempo of a Bar", [&typed, &moved] (maket::Roll& r, int& at) { return maket::musical::setTempo (r, at, typed, moved); });
                    if (wrong.isEmpty())
                    {
                        juce::String said = "The bar has its new tempo and its notes went along";
                        if (std::abs (moved.afterMs) >= 0.5) said << "; what follows is " << juce::String (juce::roundToInt (std::abs (moved.afterMs))) << " ms " << (moved.afterMs > 0.0 ? "later" : "earlier");
                        said << ".";
                        if (moved.lockedChords > 0) said << " " << juce::String (moved.lockedChords) << (moved.lockedChords == 1 ? " locked chord" : " locked chords") << " stayed.";
                        setNotice (said);
                    }
                    return wrong;
                } });
            note = juce::String::fromUTF8 ("Drag it to move it; \xe2\x8c\xab deletes it. The role is chosen from a list. "
                                           "A time signature is typed as 3 4, a tempo as 60 (a quarter note) or 1/8 72.");
            if (const auto words = maket::bars::describe (barLayout, index); words.isNotEmpty())
                note = words + (onBeatGrid() ? juce::String::fromUTF8 (". Musical time: a tempo typed for the bar (72, or 1/8 144) takes its notes along, and all that follows moves with it.\n")
                                             : juce::String::fromUTF8 (". A tempo typed for the bar (72, or 1/8 144) moves the next bar line alone: what follows it stays.\n")) + note;
        }
        else
        {
            name = juce::String ((int) selection.markers.size()) + " selected";
            note = juce::String::fromUTF8 ("\xe2\x8c\xab deletes them. Copy, Cut and Paste work on them: a paste lands with the first one under the mouse.");
        }
        inspector->showFields (this, "Marker", name, std::move (fields), note);
        return;
    }
    if (! selection.texts.empty())
    {
        // Stage 4e.6: dynamics, lyrics or annotations selected by themselves.
        const auto first = *selection.texts.begin();
        const auto textKind = (maket::dynamics::Kind) first.kind;
        kind = first.kind == 0 ? "Dynamics" : first.kind == 1 ? "Lyrics" : "Annotation";
        if (selection.texts.size() == 1)
        {
            name = maket::dynamics::textOf (roll, first.voice, first.chord, textKind);
            fields.push_back ({ first.kind == 0 ? "Marks and hairpins" : "Text", name, [this, first, textKind] (const juce::String& typed)
            {
                juce::String wrong;
                change (first.kind == 0 ? "Dynamics" : first.kind == 1 ? "Lyrics" : "Annotation", [&] (maket::Roll& r, maket::RollSelection&)
                {
                    bool changed = false;
                    const auto result = maket::dynamics::setText (r, first.voice, first.chord, textKind, typed, changed);
                    if (result.failed()) wrong = result.getErrorMessage();
                    return changed;
                });
                return wrong;
            } });
            if (const auto* chord = maket::edit::chordAt (roll, first.voice, first.chord))
                fields.push_back ({ "Of the chord at (ms)", numberText (chord->onset), nullptr });
            fields.push_back ({ "Voice", voiceLabel (first.voice), nullptr });
        }
        else name = juce::String ((int) selection.texts.size()) + " selected";
        note = first.kind == 0 ? juce::String::fromUTF8 ("\xe2\x86\x91 and \xe2\x86\x93 make dynamics a step louder or softer. Enter or a double click types them, \xe2\x8c\xab deletes them. "
                                                         "Marks: pppp to ffff, mp, mf, sfz, fp, o (to nothing), and words such as sub. or cresc. "
                                                         "Hairpins after a mark: <  >  <<  >>  _<_  _>_  _ ; a number from 0 to 1 before a mark places it along the note.")
                               : juce::String::fromUTF8 ("Enter or a double click types it, \xe2\x8c\xab deletes it.")
                                     + (first.kind == 1 ? " A syllable that ends with - gets dashes to the next piece of lyrics." : juce::String());
        inspector->showFields (this, kind, name, std::move (fields), note);
        return;
    }
    const auto sum = maket::edit::summary (roll, selection);
    if (! selection.points.empty())
    {
        // Stage 4e.2: glide points and tails selected by themselves.
        const auto first = *selection.points.begin();
        const auto* owner = maket::edit::noteAt (roll, first.owner());
        if (selection.points.size() == 1 && owner != nullptr)
        {
            const auto& b = owner->breakpoints;
            const bool tail = first.isTail();
            const int index = tail ? (int) b.size() - 1 : first.point;
            const maket::Breakpoint point = index >= 1 && index < (int) b.size() ? b[(size_t) index] : maket::Breakpoint { 1.0, 0.0, 0.0, false, 0 };
            kind = tail ? "Tail" : "Glide point " + juce::String (index) + " of " + juce::String (juce::jmax (0, (int) b.size() - 2));
            name = maket::notation::shortName (maket::notation::spell (owner->cents + point.cents, view.toneDivision()));
            if (tail)
                fields.push_back ({ "Duration of its note (ms)", numberText (owner->duration), [this, first] (const juce::String& typed)
                {
                    double ms = 0.0;
                    const auto wrong = typedNumber (typed, ms);
                    if (wrong.isNotEmpty()) return wrong;
                    if (ms < 1.0) return juce::String ("A note lasts at least 1 ms.");
                    change ("Duration", [ms, first] (maket::Roll& r, maket::RollSelection&)
                            {
                                maket::RollSelection one;
                                one.notes.insert (first.owner());
                                return maket::edit::setDuration (r, one, ms);
                            });
                    return juce::String();
                } });
            else
                fields.push_back ({ "After the note's start (ms)", numberText (point.position * owner->duration), [this, first] (const juce::String& typed)
                {
                    double ms = 0.0;
                    const auto wrong = typedNumber (typed, ms);
                    if (wrong.isNotEmpty()) return wrong;
                    if (! change ("Glide point", [ms, first] (maket::Roll& r, maket::RollSelection&) { return maket::edit::setPoint (r, first, &ms, nullptr, nullptr); }))
                        return juce::String ("A point stays between its neighbours.");
                    return juce::String();
                } });
            fields.push_back ({ "Pitch from its note (cents)", numberText (point.cents), [this, first] (const juce::String& typed)
            {
                double cents = 0.0;
                const auto wrong = typedNumber (typed, cents);
                if (wrong.isNotEmpty()) return wrong;
                change ("Glide point", [cents, first] (maket::Roll& r, maket::RollSelection&) { return maket::edit::setPoint (r, first, nullptr, &cents, nullptr); });
                return juce::String();
            } });
            fields.push_back ({ "Slope of the line to it (-1 to 1)", numberText (point.slope), [this, first] (const juce::String& typed)
            {
                double slope = 0.0;
                const auto wrong = typedNumber (typed, slope);
                if (wrong.isNotEmpty()) return wrong;
                if (slope < -1.0 || slope > 1.0) return juce::String ("A slope lies between -1 and 1.");
                change ("Slope", [slope, first] (maket::Roll& r, maket::RollSelection&) { return maket::edit::setPoint (r, first, nullptr, nullptr, &slope); });
                return juce::String();
            } });
            note = tail ? juce::String::fromUTF8 ("The end of a note. Left and right change the duration, up and down the pitch the note glides to; \xe2\x8c\xab brings the tail back to the note's pitch; Esc makes the line to it straight.")
                        : juce::String::fromUTF8 ("Up and down change its pitch; drag it in time and pitch. \xe2\x8c\xab takes it away; Esc makes the line to it straight.");
        }
        else
        {
            int tails = 0;
            for (const auto& p : selection.points) if (p.isTail()) ++tails;
            const int inner = (int) selection.points.size() - tails;
            kind = "Glide points";
            name = juce::String ((int) selection.points.size()) + " selected";
            if (inner > 0) fields.push_back ({ "Points", juce::String (inner), nullptr });
            if (tails > 0) fields.push_back ({ "Tails", juce::String (tails), nullptr });
            note = juce::String::fromUTF8 ("Up and down change their pitch; with tails only, left and right change the durations. \xe2\x8c\xab takes the points away; Esc makes the lines to them straight.");
        }
    }
    else if (selection.isEmpty())
    {
        kind = "Roll";
        name = title;
        fields.push_back ({ "Voices", juce::String ((int) roll.voices.size()), nullptr });
        fields.push_back ({ "Notes", juce::String (roll.numNotes()) + " in " + juce::String (roll.numChords()) + " chords", nullptr });
        fields.push_back ({ "Length (ms)", numberText (roll.length()), nullptr });
        note = "Nothing is selected. Click a note, or drag a rectangle from empty paper; " + bindings.get ("mouse.roll.add").toDisplay() + " adds.";
    }
    else if (selection.voice >= 0)
    {
        const auto& voice = roll.voices[(size_t) selection.voice];
        kind = "Voice";
        name = voice.name.isNotEmpty() ? voice.name : "voice " + juce::String (selection.voice + 1);
        fields.push_back ({ "Number", juce::String (selection.voice + 1) + " of " + juce::String ((int) roll.voices.size()), nullptr });
        fields.push_back ({ "Clef", voice.clef.isNotEmpty() ? voice.clef : juce::String ("not given"), nullptr });
        fields.push_back ({ "MIDI channel", juce::String (voice.midiChannel), nullptr });
        fields.push_back ({ "Engine", maket::slots::engineLabel (maket::slots::enginesOf (roll)[(size_t) selection.voice]), nullptr });
        if (projectInstruments) fields.push_back ({ "Instrument", voice.playsOn().isNotEmpty() ? voice.playsOn() : juce::String ("none (the voice has no name)"), nullptr });      // stage 7b
        fields.push_back ({ "Holds", juce::String (sum.notes) + (sum.notes == 1 ? " note in " : " notes in ") + juce::String (sum.chords) + (sum.chords == 1 ? " chord" : " chords"), nullptr });
        fields.push_back ({ "Marks", marks (voice.flags), nullptr });
        note = markKeys + " A click on a voice's name or clefs selects it. The engine is changed by a click on it under the name; the right button on the name or the clefs opens the voice's menu (rename, clef, instrument, ensemble, insert, move, delete).";
    }
    else if (sum.chords == 1)
    {
        const auto first = *selection.notes.begin();
        const auto& chord = roll.voices[(size_t) first.voice].chords[(size_t) first.chord];
        const auto& n = chord.notes[(size_t) first.note];
        const bool wholeChord = sum.wholeChords == 1;

        if (sum.notes == 1)
        {
            // One note: a chord of one note (then it is the chord, and its onset can be typed), or one note of a larger chord.
            kind = wholeChord ? "Chord of one note" : "Note of a chord of " + juce::String ((int) chord.notes.size());
            name = maket::notation::shortName (maket::notation::spellAs (n.pitchName, n.cents, view.toneDivision()));
            if (wholeChord) fields.push_back (onsetField (first.voice, first.chord, chord.onset));
            if (wholeChord && ! view.barLayout().isEmpty() && view.barLayout().at (chord.onset) != nullptr) fields.push_back (placeField (first.voice, first.chord, chord.onset));
            else            fields.push_back ({ "Onset of its chord (ms)", numberText (chord.onset), nullptr });
            fields.push_back (pitchField (first, n));
            fields.push_back (durationField (numberText (n.duration)));
            fields.push_back (velocityField (juce::String (n.velocity)));
            fields.push_back ({ "Marks", marks (wholeChord ? (chord.flags | n.flags) : n.flags), nullptr });
            if (holds (n).isNotEmpty()) fields.push_back ({ "Also holds", holds (n), nullptr });

            // Stage 4e.3: the slots this voice shows. A text or a message is typed here too; the other kinds
            // are listed when the note holds something in them.
            for (const auto& shown : maket::slots::shownSlots (roll, first.voice, plan()))
            {
                const bool typed = maket::slots::isTyped (shown.kind);
                if (! typed && ! maket::slots::holds (n, shown.number)) continue;
                const auto key = bindings.get ("slot.open." + juce::String (shown.number)).toDisplay();
                const auto label = juce::String (shown.number) + juce::String::fromUTF8 ("  \xc2\xb7  ") + shown.label + (key.isNotEmpty() ? "   (" + key + ")" : juce::String());
                auto value = maket::slots::contentText (n, shown.number, shown.kind);
                if (! typed)
                {
                    const auto* held = n.slot (shown.number);
                    value = shown.kind == "function" ? "a curve of " + juce::String (held != nullptr ? held->content.size() : 0) + " points"
                                                     : value.substring (0, 60);
                    fields.push_back ({ label, value, nullptr });
                    continue;
                }
                const int number = shown.number;
                const auto kindOfSlot = shown.kind;
                // Stage 4g.1: on a synth voice the waveshape (slot 1) and the filter (slot 4) are chosen from a list.
                juce::StringArray choices;
                const auto engineOfVoice = maket::slots::enginesOf (roll)[(size_t) first.voice];
                if (engineOfVoice == maket::slots::VoiceEngine::synth && number == 1) choices = maket::SynthNote::shapeNames();
                if ((engineOfVoice == maket::slots::VoiceEngine::synth || engineOfVoice == maket::slots::VoiceEngine::soundfont) && number == 4)
                    choices = { "no filter", "lp  (low pass)", "hp  (high pass)", "bp  (band pass)" };
                fields.push_back ({ label, value, [this, first, number, kindOfSlot] (const juce::String& given)
                {
                    // (A choice of the list is its first word; "no filter" empties the slot.)
                    const auto typedText = given.startsWith ("no filter") ? juce::String() : given.contains ("  (") ? given.upToFirstOccurrenceOf (" ", false, false) : given;
                    juce::String wrong;
                    change ("Slot " + juce::String (number), [&] (maket::Roll& r, maket::RollSelection&)
                    {
                        bool different = false;
                        const auto set = maket::slots::setContent (r, { first }, number, kindOfSlot, typedText, different);
                        if (set.failed()) wrong = set.getErrorMessage();
                        return set.wasOk() && different;
                    });
                    return wrong;
                }, choices });
            }
        }
        else
        {
            kind = wholeChord ? "Chord" : juce::String (sum.notes) + " notes of a chord of " + juce::String ((int) chord.notes.size());
            juce::StringArray names;
            std::vector<const maket::Note*> byPitch;
            for (const auto& r : selection.notes) byPitch.push_back (&chord.notes[(size_t) r.note]);
            std::stable_sort (byPitch.begin(), byPitch.end(), [] (const maket::Note* a, const maket::Note* b) { return a->cents < b->cents; });
            for (const auto* each : byPitch) names.add (maket::notation::shortName (maket::notation::spellAs (each->pitchName, each->cents, view.toneDivision())));
            name = names.joinIntoString (", ");
            if (wholeChord) fields.push_back (onsetField (first.voice, first.chord, chord.onset));
            if (wholeChord && ! view.barLayout().isEmpty() && view.barLayout().at (chord.onset) != nullptr) fields.push_back (placeField (first.voice, first.chord, chord.onset));
            else            fields.push_back ({ "Onset of the chord (ms)", numberText (chord.onset), nullptr });
            fields.push_back (durationField (shared ([] (const maket::Note& each) { return numberText (each.duration); })));
            fields.push_back (velocityField (shared ([] (const maket::Note& each) { return juce::String (each.velocity); })));
            fields.push_back ({ "Each velocity", eachVelocity(), nullptr });
            if (wholeChord) fields.push_back ({ "Marks of the chord", marks (chord.flags), nullptr });
        }
        fields.push_back ({ "Voice", voiceLabel (first.voice), nullptr });
        // Stage 8b.1: why a note cannot be played with its exact pitch, for the notes that carry the mark.
        {
            juce::StringArray reasons;
            for (const auto& ref : selection.notes) reasons.addIfNotAlreadyThere (view.pitchRemarkOf (ref));
            reasons.removeEmptyStrings();
            if (! reasons.isEmpty()) fields.push_back ({ "Not as written", reasons.joinIntoString ("; "), nullptr });     // (stage 8c.2: slot 1 can be a reason too)
        }
        note = markKeys;
    }
    else
    {
        kind = "Selection";
        name = juce::String (sum.notes) + " notes in " + juce::String (sum.chords) + " chords";
        fields.push_back ({ "From, to (ms)", numberText (sum.firstOnset) + "  to  " + numberText (sum.lastEnd), nullptr });
        fields.push_back ({ "Voices", juce::String (sum.voices), nullptr });
        fields.push_back (durationField (shared ([] (const maket::Note& each) { return numberText (each.duration); })));
        fields.push_back (velocityField (shared ([] (const maket::Note& each) { return juce::String (each.velocity); })));
        fields.push_back ({ "Each velocity", eachVelocity(), nullptr });
        note = "A typed duration or velocity goes to every selected note. " + markKeys;
    }

    // Stage 14b: where the selected notes were rendered from, and whether a hand has changed them since.
    if (! selection.notes.empty() && selection.points.empty())
    {
        juce::StringArray blocks;
        juce::String oneSource;
        int rendered = 0, changed = 0, marked = 0;
        for (const auto& ref : selection.notes)
        {
            const auto* each = maket::edit::noteAt (roll, ref);
            const auto* chord = maket::edit::chordAt (roll, ref.voice, ref.chord);
            if (each == nullptr || chord == nullptr || each->source.isEmpty()) continue;
            const auto source = maket::render::NoteSource::fromText (each->source);
            if (! source.isSet()) continue;
            ++rendered;
            if (blocks.isEmpty()) oneSource = each->source;
            blocks.addIfNotAlreadyThere (source.block);
            if (source.mark.isNotEmpty()) { ++marked; if (maket::render::changedByHand (chord->onset, *each)) ++changed; }
        }
        const int all = (int) selection.notes.size();
        const bool aRender = rendered > 0 || (canRenderAgain && canRenderAgain());
        if (aRender)
        {
            juce::String from;
            if (rendered == 0)                  from = all == 1 ? "no block: added by hand" : "no block: added by hand";
            else if (blocks.size() == 1)        from = describeSource ? describeSource (oneSource) : juce::String ("a block of the build surface");
            else                                from = juce::String (blocks.size()) + " blocks";
            if (rendered > 0 && rendered < all) from << "; " << (all - rendered) << (all - rendered == 1 ? " note added by hand" : " notes added by hand");
            fields.push_back ({ "Rendered from", from, nullptr });
            if (marked > 0)
                fields.push_back ({ "Since then", changed == 0 ? juce::String (marked == 1 ? "as it was rendered" : "as they were rendered")
                                                               : marked == 1 ? juce::String ("changed by hand")
                                                                             : juce::String (changed) + " of " + juce::String (marked) + " changed by hand", nullptr });
        }
    }

    // Stage 13a.2: where the selected notes lie in the frame of the proportion strip.
    if (strip.shown && sum.notes > 0 && selection.voice < 0)
        if (const auto f = stripFrame(); f.isValid())
        {
            const auto in = stripFrameName (f);
            const bool outside = sum.lastEnd <= f.start + 1.0e-6 || sum.firstOnset >= f.end() - 1.0e-6;
            const bool all = std::abs (sum.firstOnset - f.start) < 1.0e-6 && std::abs (sum.lastEnd - f.end()) < 1.0e-6;
            if (outside || all)
                fields.push_back ({ "In " + in, view.proportions().describeStretch (sum.firstOnset, sum.lastEnd), nullptr });
            else
            {
                const auto& dens = strip.denominators;
                fields.push_back ({ "Begins in " + in + " at", maket::proportion::describe (f.proportionOf (sum.firstOnset), dens), nullptr });
                fields.push_back ({ "Ends in " + in + " at", maket::proportion::describe (f.proportionOf (sum.lastEnd), dens), nullptr });
                fields.push_back ({ "Its part of " + in, maket::proportion::describe ((sum.lastEnd - sum.firstOnset) / f.length, dens), nullptr });
            }
        }

    inspector->showFields (this, kind, name, std::move (fields), note);
    inspector->onKey = [this] (const juce::KeyPress& key) { return inspectorKey (key); };
}

// --- Stages 11b and 11c: the quantizer ------------------------------------------------------

namespace
{
    struct QuantizeChoices { maket::quantize::Settings settings; int result = 0; juce::String set; };
    QuantizeChoices& lastQuantize()
    {
        static QuantizeChoices choices;
        return choices;
    }

    juce::File quantizeSetsFile()
    {
        return maket::edition::Memory::defaultFile().getSiblingFile ("quantize sets.json");
    }

    const juce::StringArray quantizeSearches { "Greedy: each piece as it suits best, the first way that fills the beat (bach's own at the start)",
                                               "Exhaustive: all ways, the one that differs least",
                                               "Exhaustive, greedy first: the same, tried in greedy's order" };
}

void EditionPage::quantize()
{
    if (! view.hasRoll()) return;
    namespace q = maket::quantize;
    const auto layout = maket::bars::layout (*document);
    if (layout.isEmpty())
    {
        setNotice ("The roll has no bars yet, so there is nothing to fit the notes into. Draw the bars first: a marker with the role \"time signature\" where the music begins, "
                   "and a \"bar line\" marker at every bar (the paper's menu: Add Bar Line).", true);
        return;
    }
    const bool inProject = makeSnippetOf != nullptr;
    auto sets = std::make_shared<q::Sets>();
    sets->load (quantizeSetsFile());
    const auto others = [] (const q::Settings& given)
    {
        q::Settings plain = given;
        plain.setUnits (q::Settings().unitsText());
        plain.algorithm = q::Settings::Algorithm::greedy;
        const auto text = plain.differencesText();
        return text.isEmpty() ? juce::String ("The other settings are bach's own.") : "The other settings: " + text + ".";
    };
    auto* w = new juce::AlertWindow ("Quantize",
                                     "The notes are fitted into the bars the markers draw (" + juce::String ((int) layout.bars.size()) + " bars), as bach.quantize does it: each beat of a bar is cut in "
                                     "equal parts of one smallest unit from the list, and every note begins and ends on such a part.\n\n"
                                     "Smallest units: parts of a whole note, such as 1/16 1/12 (sixteenths or triplet eighths). With \"dynamic\" the list depends on how much happens in a beat: "
                                     "dynamic [ 1/16 1/12 ] 10 [ 1/16 1/24 ] 15 [ 1/32 1/24 ] takes the first list below 10 events for each whole note, the second below 15, else the third.\n\n"
                                     + others (lastQuantize().settings) + "\n\nThis roll stays as it is.",
                                     juce::MessageBoxIconType::NoIcon);
    juce::StringArray setNames { "As they stand", "bach's own settings" };
    setNames.addArray (sets->names());
    w->addComboBox ("set", setNames, "Settings");
    w->addTextEditor ("units", lastQuantize().settings.unitsText(), "Smallest units");
    w->addComboBox ("algorithm", quantizeSearches, "Search");
    w->getComboBoxComponent ("algorithm")->setSelectedItemIndex ((int) lastQuantize().settings.algorithm, juce::dontSendNotification);
    // The results, by their kind: 0 a snippet (in a project only), 1 a bach.score, 2 MusicXML, 3 MusicXML with the names of slot 1.
    juce::StringArray results;
    if (inProject) results.add ("A new snippet with the notes on the grid, beside this one");
    results.add (juce::String::fromUTF8 ("A bach.score file\xe2\x80\xa6"));
    results.add (juce::String::fromUTF8 ("A MusicXML file, for MuseScore, Dorico or Sibelius\xe2\x80\xa6"));
    results.add (juce::String::fromUTF8 ("A MusicXML file, with the names of slot 1 as text over the staff\xe2\x80\xa6"));
    w->addComboBox ("result", results, "Result");
    w->getComboBoxComponent ("result")->setSelectedItemIndex (juce::jlimit (0, results.size() - 1, lastQuantize().result - (inProject ? 0 : 1)), juce::dontSendNotification);
    w->addTextEditor ("name", {}, "Name of a set, to keep or to remove");
    w->addButton ("Quantize", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Preview", 5, juce::KeyPress ('p', juce::ModifierKeys::commandModifier, 0));      // stage 11d
    w->addButton (juce::String::fromUTF8 ("All settings\xe2\x80\xa6"), 2, juce::KeyPress ('a', juce::ModifierKeys::commandModifier, 0));
    w->addButton ("Keep set", 3);
    w->addButton ("Remove set", 4);
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<juce::AlertWindow> window (w);
    juce::Component::SafePointer<EditionPage> safe (this);

    // Taking a set fills the fields; what the fields do not show is taken when a button is pressed.
    const int namedIndex = lastQuantize().set.isEmpty() ? -1 : sets->names().indexOf (lastQuantize().set, true);
    w->getComboBoxComponent ("set")->setSelectedItemIndex (namedIndex >= 0 ? namedIndex + 2 : 0, juce::dontSendNotification);
    w->getComboBoxComponent ("set")->onChange = [window, sets]
    {
        if (window == nullptr) return;
        const int index = window->getComboBoxComponent ("set")->getSelectedItemIndex();
        if (index < 1) return;
        const q::Settings chosen = index == 1 ? q::Settings() : sets->sets[(size_t) juce::jlimit (0, (int) sets->sets.size() - 1, index - 2)].settings;
        window->getTextEditor ("units")->setText (chosen.unitsText(), false);
        window->getComboBoxComponent ("algorithm")->setSelectedItemIndex ((int) chosen.algorithm, juce::dontSendNotification);
    };

    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, window, inProject, sets] (int answer)
    {
        if (answer == 0 || safe == nullptr || window == nullptr) return;
        auto& page = *safe;
        if (! page.view.hasRoll()) return;
        // The settings: the set that was taken (or the ones that stood), with what the fields say.
        const int setIndex = window->getComboBoxComponent ("set")->getSelectedItemIndex();
        q::Settings chosenSettings = lastQuantize().settings;
        juce::String setName = lastQuantize().set;
        if (setIndex == 1) { chosenSettings = q::Settings(); setName.clear(); }
        else if (setIndex >= 2 && setIndex - 2 < (int) sets->sets.size()) { chosenSettings = sets->sets[(size_t) setIndex - 2].settings; setName = sets->sets[(size_t) setIndex - 2].name; }
        const auto typed = window->getTextEditorContents ("units");
        if (const auto r = chosenSettings.setUnits (typed); r.failed()) { page.setNotice ("Not quantized. " + r.getErrorMessage(), true); return; }
        chosenSettings.algorithm = (q::Settings::Algorithm) juce::jlimit (0, 2, window->getComboBoxComponent ("algorithm")->getSelectedItemIndex());
        const int chosen = juce::jmax (0, window->getComboBoxComponent ("result")->getSelectedItemIndex()) + (inProject ? 0 : 1);
        const bool asSnippet = chosen == 0;
        lastQuantize().settings = chosenSettings;
        lastQuantize().set = setName;
        lastQuantize().result = chosen;
        if (answer == 2) { page.quantizeSettings(); return; }
        if (answer == 5)
        {
            // Stage 11d: the strip under the roll shows what these settings give; nothing is made or written.
            page.showPreview (true);
            page.setNotice (juce::String::fromUTF8 ("The engraved preview under the roll shows what these settings give. It follows the roll while you change it; Quantize (\xe2\x8c\xa5\xe2\x8c\x98U) opens this window again."));
            return;
        }
        if (answer == 3 || answer == 4)
        {
            auto name = window->getTextEditorContents ("name").trim();
            juce::String said;
            bool changed = false;
            if (answer == 3)
            {
                if (name.isEmpty()) name = setName;
                if (name.isEmpty()) said = "No set is kept: type a name for it in the Quantize window first.";
                else
                {
                    const bool was = sets->find (name) != nullptr;
                    sets->put (name, chosenSettings);
                    lastQuantize().set = name;
                    said = "The settings are kept as \"" + name + "\"" + (was ? " (in the place of the set of that name)." : ".");
                    changed = true;
                }
            }
            else
            {
                if (name.isEmpty() && setIndex >= 2) name = setName;
                if (name.isEmpty() || sets->find (name) == nullptr) said = name.isEmpty() ? juce::String ("No set is removed: take it in the list or type its name first.") : "There is no set \"" + name + "\".";
                else
                {
                    sets->remove (name);
                    if (lastQuantize().set.equalsIgnoreCase (name)) lastQuantize().set.clear();
                    said = "The set \"" + name + "\" is removed. The settings stand as they were.";
                    changed = true;
                }
            }
            if (changed && ! sets->save (quantizeSetsFile())) said << " The file of the sets could not be written: " << quantizeSetsFile().getFullPathName();
            page.setNotice (said, ! changed);
            juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->quantize(); });
            return;
        }

        auto result = std::make_shared<q::Result>();
        if (const auto r = q::quantize (*page.document, chosenSettings, *result); r.failed()) { page.setNotice ("Not quantized. " + r.getErrorMessage(), true); return; }
        const auto said = result->facts.remark();

        if (asSnippet)
        {
            maket::Roll quantized;
            juce::StringArray remarks;
            if (const auto r = q::asRoll (*page.document, *result, quantized, remarks); r.failed()) { page.setNotice ("Not quantized. " + r.getErrorMessage(), true); return; }
            // Stage 11e: the new snippet is in musical time and remembers this one, its linear original. The beat grid
            // takes the units that were quantized with when they are a plain list.
            juce::String grid;
            if (page.makeQuantizedSnippetOf != nullptr)
            {
                std::vector<q::Rational> plain;
                if (maket::musical::parseUnits (chosenSettings.unitsText(), plain).wasOk() && page.settings.set ("beatUnits", maket::musical::unitsText (plain)).wasOk()) page.settings.save();
                grid = " It is in musical time, on a beat grid of " + page.settings.get ("beatUnits") + "; Open the Linear Original in the Edition menu brings this one back.";
            }
            const auto& make = page.makeQuantizedSnippetOf != nullptr ? page.makeQuantizedSnippetOf : page.makeSnippetOf;
            const auto trouble = make (quantized, page.title + " (quantized)", said + " This is the new snippet, with the notes on the grid; \"" + page.title + "\" is as it was." + grid);
            if (trouble.isNotEmpty()) page.setNotice (trouble, true);
            else                      page.setNotice (said + " The result is in a new snippet; this one is as it was.");
            return;
        }

        const auto folder = page.current.existsAsFile() ? page.current.getParentDirectory() : page.settings.getFolder ("importsFolder");
        const auto stem = page.current.existsAsFile() ? page.current.getFileNameWithoutExtension() : juce::File::createLegalFileName (page.title);
        if (page.preview.isVisible()) page.refreshPreview();    // (the settings may have changed)

        if (chosen >= 2)
        {
            // Stage 11d: as MusicXML.
            maket::musicxml::WriteOptions options;
            options.title = page.title;
            options.toneDivision = page.view.toneDivision();
            options.technique = chosen == 3;
            const auto written = std::make_shared<maket::musicxml::Written>();
            const auto text = std::make_shared<juce::String> (maket::musicxml::write (*page.document, *result, options, written.get()));
            page.exportChooser = std::make_unique<juce::FileChooser> ("Write the quantized music as a MusicXML file", folder.getChildFile (stem + ".musicxml"), "*.musicxml");
            page.exportChooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                                             [safe, text, written, said] (const juce::FileChooser& fc)
                                             {
                                                 auto file = fc.getResult();
                                                 if (file == juce::File() || safe == nullptr) return;
                                                 if (file.getFileExtension().isEmpty()) file = file.withFileExtension ("musicxml");
                                                 if (! file.replaceWithText (*text, false, false, "\n"))
                                                 {
                                                     safe->setNotice ("Not written: " + file.getFullPathName() + " could not be written.", true);
                                                     return;
                                                 }
                                                 safe->setNotice (said + " Written to " + file.getFileName() + " in " + file.getParentDirectory().getFileName() + " as " + written->summary());
                                             });
            return;
        }

        const auto scoreList = std::make_shared<maket::Llll> (q::asScore (*page.document, *result));
        page.exportChooser = std::make_unique<juce::FileChooser> ("Write the quantized music as a bach.score text file", folder.getChildFile (stem + " (score).txt"), "*.txt");
        page.exportChooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                                         [safe, scoreList, said] (const juce::FileChooser& fc)
                                         {
                                             auto file = fc.getResult();
                                             if (file == juce::File() || safe == nullptr) return;
                                             if (file.getFileExtension().isEmpty()) file = file.withFileExtension ("txt");
                                             if (! file.replaceWithText (maket::writeLlllText (*scoreList), false, false, "\n"))
                                             {
                                                 safe->setNotice ("Not written: " + file.getFullPathName() + " could not be written.", true);
                                                 return;
                                             }
                                             safe->setNotice (said + " Written as a bach.score to " + file.getFileName() + " in " + file.getParentDirectory().getFileName()
                                                              + ": a bach.score in Max opens it with its read message.");
                                         });
    }), true);
}

void EditionPage::quantizeSettings()
{
    namespace q = maket::quantize;
    using S = q::Settings;
    const auto& now = lastQuantize().settings;
    auto* w = new juce::AlertWindow ("Quantize: all settings",
                                     {},
                                     juce::MessageBoxIconType::NoIcon);
    const auto combo = [w] (const char* name, const juce::StringArray& items, int index, const char* label)
    {
        w->addComboBox (name, items, label);
        w->getComboBoxComponent (name)->setSelectedItemIndex (index, juce::dontSendNotification);
    };
    combo ("priority", { "Linear: from the first piece to the last", "Backwards", "Notes first, the longest first", "Notes first, the shortest first",
                         "Rests first, the longest first", "Rests first, the shortest first" }, (int) now.priority, "Order of the search");
    w->addTextEditor ("width", juce::String (now.approxWidth), "Width of the search");
    combo ("small", { "Delete", "Merge into a neighbour", "Make grace notes" }, (int) now.smallNotes, "Small notes");
    combo ("merging", { "To the next", "To the previous", "To the smallest neighbour", "To the biggest neighbour", "To both" }, (int) now.merging, "Merging");
    w->addTextEditor ("thresholds", juce::String (now.smallPercent) + "  " + juce::String (now.edgePercent) + "  " + juce::String (now.gracePercent),
                      "Thresholds: small notes, box edge, grace (%)");
    combo ("avoid", { "No: a piece may get no length where that is nearest", "Yes: every piece gets a length where it can" }, now.avoidGrace ? 1 : 0, "Try to avoid grace notes");
    combo ("discard", { "Never", "Tied to the next", "Tied to the previous", "Tied to the next and the previous", "Tied to the next or the previous", "Each note has a tie" },
           (int) now.discardGrace, "Discard grace notes when");
    combo ("sync", { "No: each voice by itself", "Yes: all voices are cut together" }, now.sync ? 1 : 0, "Preserve synchronicities");
    combo ("tempi", { "None", "From tempo markers", "From bar lines: one for each bar", "From divisions: one for each beat" }, (int) now.tempi, "Tempi");
    combo ("compensation", { "At tempo change", "At each measure", "At each division" }, (int) now.compensation, "Tempo compensation");
    w->addTextEditor ("digits", juce::String (now.tempoDigits), "Decimals of the tempi");
    w->addTextBlock (" ");      // (room above the buttons: with this many rows the window comes out a row short)
    w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("bach's own", 2);
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<juce::AlertWindow> window (w);
    juce::Component::SafePointer<EditionPage> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, window] (int answer)
    {
        if (safe == nullptr || window == nullptr) return;
        if (answer == 1 || answer == 2)
        {
            auto& all = lastQuantize().settings;
            const auto index = [&window] (const char* name) { return juce::jmax (0, window->getComboBoxComponent (name)->getSelectedItemIndex()); };
            const auto typed = [&window] (const char* name, double least, double most, double otherwise)
            {
                const auto text = window->getTextEditorContents (name).trim().replaceCharacter (',', '.');
                return text.containsOnly ("0123456789.") && text.isNotEmpty() ? juce::jlimit (least, most, text.getDoubleValue()) : otherwise;
            };
            if (answer == 2)
            {
                S fresh;
                fresh.setUnits (all.unitsText());
                fresh.algorithm = all.algorithm;
                all = fresh;
                lastQuantize().set.clear();
            }
            else
            {
                all.priority = (S::Priority) index ("priority");
                all.approxWidth = juce::roundToInt (typed ("width", 0, 8, all.approxWidth));
                all.smallNotes = (S::SmallNotes) index ("small");
                all.merging = (S::Merging) index ("merging");
                {
                    // Three numbers; one that is missing or no number leaves its threshold as it was.
                    juce::StringArray words;
                    words.addTokens (window->getTextEditorContents ("thresholds").replaceCharacter (',', '.').replaceCharacter (';', ' '), " \t", "");
                    words.removeEmptyStrings();
                    double* into[] = { &all.smallPercent, &all.edgePercent, &all.gracePercent };
                    for (int i = 0; i < 3 && i < words.size(); ++i)
                        if (words[i].containsOnly ("0123456789.")) *into[i] = juce::jlimit (0.0, 100.0, words[i].getDoubleValue());
                }
                all.avoidGrace = index ("avoid") == 1;
                all.discardGrace = (S::DiscardGrace) index ("discard");
                all.sync = index ("sync") == 1;
                all.tempi = (S::Tempi) index ("tempi");
                all.compensation = (S::Compensation) index ("compensation");
                all.tempoDigits = juce::roundToInt (typed ("digits", 0, 6, all.tempoDigits));
                lastQuantize().set.clear();     // (no longer the set as it is kept, until it is kept again)
            }
        }
        // Back to the first window, whatever was pressed.
        juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->quantize(); });
    }), true);
}

// --- Stage 11d: the engraved preview ------------------------------------------------------------

void EditionPage::showPreview (bool shown)
{
    if (shown == preview.isVisible()) { if (shown) refreshPreview(); return; }
    preview.setVisible (shown);
    previewLater.stopTimer();
    resized();
    if (shown) refreshPreview();
}

void EditionPage::refreshPreview()
{
    if (! preview.isVisible()) return;
    if (! view.hasRoll()) { preview.showNothing ("Engraved preview: there is no roll in front."); return; }
    if (maket::bars::layout (*document).isEmpty())
    {
        preview.showNothing ("No engraved preview yet: the roll has no bars. Draw them first, with a time signature marker where the music begins and a bar line marker at every bar.");
        return;
    }
    preview.show (*document, lastQuantize().settings);
}
