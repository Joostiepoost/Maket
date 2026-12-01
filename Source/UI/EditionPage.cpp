// EditionPage.cpp

#include "EditionPage.h"
#include "Keys.h"
#include "Theme.h"
#include "../Formats/BachRoll.h"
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
        change ("Add a chord", [=] (maket::Roll& roll, maket::RollSelection& chosen)
        {
            const auto made = maket::edit::insertChord (roll, voice, ms, maket::edit::snapCents (cents, grid), duration, 100);
            if (made.voice < 0) return false;
            chosen.clear();
            chosen.notes.insert (made);
            return true;
        });
    };
    view.onSoundWanted = [this] { soundSelection(); };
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

    // A click on a voice's tag: conTimbre, synth, silent, and round again.
    view.onVoiceTagClicked = [this] (int voice)
    {
        auto engines = transport.getEngines();
        if (voice < 0 || voice >= (int) engines.size()) return;
        using maket::playing::VoiceEngine;
        const bool named = view.voiceName (voice).isNotEmpty();     // a voice without a name is never sent to the ePlayer
        engines[(size_t) voice] = engines[(size_t) voice] == VoiceEngine::conTimbre ? VoiceEngine::synth
                                : engines[(size_t) voice] == VoiceEngine::synth ? VoiceEngine::silent
                                : named ? VoiceEngine::conTimbre : VoiceEngine::synth;
        transport.setEngines (engines);
        showEngines();
        if (transport.isPlaying()) setNotice ("The change takes effect at the next play.");
        else if (! named)          setNotice ("A voice without a name cannot play on conTimbre: it goes between synth and silent.");
    };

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

    view.onViewChanged = [this] { repaint (barArea); };
    addChildComponent (view);
    keysChanged();
    updateBar();
}
EditionPage::~EditionPage()
{
    keepLater.stopTimer();
    if (inspector != nullptr) inspector->release (this);
    stopTimer();
    transport.stop();
}

void EditionPage::keysChanged()
{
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
    chooser = std::make_unique<juce::FileChooser> ("Open a bach.roll text file", start, "*.txt;*.llll");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
                          {
                              const auto file = fc.getResult();
                              if (file != juce::File()) openFile (file);
                          });
}

bool EditionPage::openFile (const juce::File& file)
{
    maket::Roll roll;
    juce::StringArray remarks;
    const auto result = maket::readBachRollFile (file, roll, remarks);
    if (result.failed())
    {
        problem = file.getFileName() + ": " + result.getErrorMessage();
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
    problem.clear();
    detail = facts (roll);
    stopTimer();
    keepLater.stopTimer();          // what waited to be kept belonged to the roll that goes
    document = std::make_shared<const maket::Roll> (roll);
    selection.clear();
    history.clear();
    unkept = transportBehind = selectionPlay = false;
    transport.stop();               // a roll that plays is stopped before another takes its place
    transport.setRoll (roll);       // every voice gets its default engine
    transport.setLoop (0.0, 0.0);
    transport.setLoopOn (false);
    cursor = 0.0;
    notice.clear();
    view.setRoll (roll);
    view.setLoop (0.0, 0.0, false);
    view.setPlayhead (0.0);
    view.setVisible (true);
    showEngines();
    updateBar();
    resized();
    repaint();
    refreshInspector();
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
    juce::StringArray tags;
    for (auto e : transport.getEngines())
        tags.add (e == maket::playing::VoiceEngine::conTimbre ? "conTimbre" : e == maket::playing::VoiceEngine::synth ? "synth" : "silent");
    view.setVoiceTags (tags);
}

bool EditionPage::anyVoiceOnSynth() const
{
    for (auto e : transport.getEngines())
        if (e == maket::playing::VoiceEngine::synth) return true;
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

    scheduler.setPlayer (settings.get ("ePlayerHost"), settings.getInt ("ePlayerPort"));
    synth.setStandardPitch (standardPitch());
    synth.setLevel (settings.getDouble ("synthLevel"));
    transport.setSynthOffset (settings.getDouble ("synthOffset"));
    transport.setVoiceTable (projectVoices ? projectVoices() : juce::StringArray());       // one project, one orchestra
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
    if (! transport.unknownVoices().isEmpty())
        setNotice ("Not in the project's list of ePlayer voices, so silent: " + transport.unknownVoices().joinIntoString (", ")
                   + juce::String::fromUTF8 ("  (File > Voices of the ePlayer\xe2\x80\xa6)"), true);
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
        g.drawText (transportText(), transportTextArea, juce::Justification::centredLeft, true);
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
    maket::edit::fit (*document, selection);
    view.hideDilation();                    // the rectangle belonged to the roll as it was
    view.updateRoll (*document);
    view.setSelection (selection);
    changed();
}

void EditionPage::changed()
{
    detail = facts (*document);
    transportBehind = true;                 // heard from the next play on
    unkept = true;
    keepLater.startTimer (400);             // kept a moment later, so that a run of changes is written once
    if (transport.isPlaying()) setNotice ("The change is heard from the next play.");
    repaint (barArea);
    selectionChanged();
}

// --- Stage 4b: the mouse on notes ---------------------------------------------------

bool EditionPage::snapPitch = true;

double EditionPage::pitchGrid() const
{
    return snapPitch ? 200.0 / juce::jmax (1, view.toneDivision()) : 0.0;
}

void EditionPage::beginDrag()
{
    dragBase = document;
    dragSelection = selection;
    velocityDragged = 0;
}

void EditionPage::drag (const RollView::NoteDrag& how)
{
    if (dragBase == nullptr) return;
    using Kind = RollView::NoteDrag::Kind;
    maket::Roll next = *dragBase;
    auto chosen = dragSelection;
    const double grid = pitchGrid();
    bool any = false;

    switch (how.kind)
    {
        case Kind::notes:
            if (how.copy) any |= maket::edit::copyNotes (next, chosen, how.copyIntoSameChords);
            if (how.trim) any |= maket::edit::trimStart (next, chosen, how.ms);
            else
            {
                maket::edit::Move by;
                by.ms = how.ms;
                by.cents = how.cents;
                by.pitchGrid = grid;
                by.mayChangeVoice = how.mayChangeVoice;
                any |= maket::edit::move (next, chosen, by, &view.layout());
            }
            break;
        case Kind::tail:
            any |= how.trim ? maket::edit::trimEnd (next, chosen, how.ms) : maket::edit::changeDuration (next, chosen, how.ms);
            any |= maket::edit::moveTail (next, chosen, how.cents, grid);
            break;
        case Kind::velocity:
            any |= maket::edit::changeVelocity (next, chosen, how.velocity);
            velocityDragged = juce::roundToInt (how.velocity);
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

    // Back where the drag began: the roll as it was.
    document = any ? std::make_shared<const maket::Roll> (std::move (next)) : dragBase;
    selection = any ? chosen : dragSelection;
    view.updateRoll (*document);
    view.setSelection (selection);
    refreshInspector();
}

void EditionPage::endDrag (const juce::String& what)
{
    velocityDragged = 0;
    if (dragBase == nullptr) return;
    const auto base = dragBase;
    dragBase = nullptr;
    if (document == base) { refreshInspector(); return; }       // nothing moved in the end
    history.record ({ base, document, dragSelection, selection, what });
    changed();
}

void EditionPage::deleteSelection()
{
    if (selection.isEmpty()) { setNotice ("Nothing is selected."); return; }
    if (! change ("Delete", [] (maket::Roll& roll, maket::RollSelection& chosen) { return maket::edit::removeNotes (roll, chosen); }))
        setNotice ("What is locked stays.");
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

    const auto inTime = [this] (double sign, bool fast)
    {
        const double ms = sign * edit::keyStepMs (view.horizontalZoom(), fast);
        return change ("Move in time", [ms] (maket::Roll& roll, maket::RollSelection& chosen)
        {
            edit::Move how;
            how.ms = ms;
            return edit::move (roll, chosen, how);
        }, true);
    };
    const auto inLength = [this] (double sign, bool fast, bool trim)
    {
        const double ms = sign * edit::keyStepMs (view.horizontalZoom(), fast);
        return change (trim ? "Trim" : "Duration", [ms, trim] (maket::Roll& roll, maket::RollSelection& chosen)
        {
            return trim ? edit::trimEnd (roll, chosen, ms) : edit::changeDuration (roll, chosen, ms);
        }, true);
    };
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

void EditionPage::flushChanges()
{
    if (! keepLater.isTimerRunning()) return;
    keepLater.stopTimer();
    if (onRollChanged) onRollChanged (*document);
}

void EditionPage::show (const std::shared_ptr<const maket::Roll>& roll, const maket::RollSelection& chosen)
{
    if (roll == nullptr) return;
    document = roll;
    selection = chosen;
    applied();
}

void EditionPage::undo()
{
    if (const auto* step = history.undo())
    {
        const auto what = step->what;
        show (step->before, step->selectedBefore);
        setNotice ("Undone: " + what);
    }
}

void EditionPage::redo()
{
    if (const auto* step = history.redo())
    {
        const auto what = step->what;
        show (step->after, step->selectedAfter);
        setNotice ("Redone: " + what);
    }
}

void EditionPage::selectionChanged()
{
    updateBar();
    refreshInspector();
    if (onEditStateChanged) onEditStateChanged();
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

void EditionPage::exportRoll()
{
    if (! view.hasRoll()) return;
    const auto folder = current.existsAsFile() ? current.getParentDirectory() : settings.getFolder ("importsFolder");
    const auto name = current.existsAsFile() ? current.getFileName() : juce::File::createLegalFileName (title) + ".txt";
    exportChooser = std::make_unique<juce::FileChooser> ("Export as a bach.roll text file", folder.getChildFile (name), "*.txt");
    exportChooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                                [this] (const juce::FileChooser& fc)
                                {
                                    auto file = fc.getResult();
                                    if (file == juce::File()) return;
                                    if (file.getFileExtension().isEmpty()) file = file.withFileExtension ("txt");
                                    const auto wrote = maket::writeBachRollFile (file, *document);
                                    if (wrote.failed()) { setNotice (wrote.getErrorMessage(), true); return; }
                                    setNotice ("Exported to " + file.getFullPathName());
                                    if (current != juce::File()) { unkept = false; if (onEditStateChanged) onEditStateChanged(); }
                                });
}

// --- The menus of the right button (bach's popup menus; the entries of later stages come with those stages) ---

void EditionPage::showMenu (int where, const maket::NoteRef& clicked, double ms)
{
    enum { inspect = 1, lock, unlock, mute, unmute, solo, unsolo, noSolos, noMutes, sound, tillHere, fromHere, deleteThem, sliceNote,
           snapToGrid, retranscribe, spellingFirst = 100 };
    const bool onNote = where != 0;
    juce::PopupMenu menu;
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
        menu.addItem (lock, "Lock", locked != 1);
        menu.addItem (unlock, "Unlock", locked != 0);
        menu.addItem (mute, "Mute", muted != 1);
        menu.addItem (unmute, "Unmute", muted != 0);
        menu.addItem (solo, "Solo", soloed != 1);
        menu.addItem (unsolo, "Unsolo", soloed != 0);
        menu.addSeparator();
        menu.addItem (noSolos, "No Solos");
        menu.addItem (noMutes, "No Mutes");
        menu.addSeparator();
        menu.addItem (sound, "Dump Selection: let it sound at once");
    }
    else
    {
        menu.addItem (noSolos, "No Solos");
        menu.addItem (noMutes, "No Mutes");
        menu.addSeparator();
        menu.addItem (tillHere, "Select All Items Till Here");
        menu.addItem (fromHere, "Select All Items From Here");
    }

    juce::Component::SafePointer<EditionPage> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options(), [safe, ms, clicked, spellings] (int chosen)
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
            case snapToGrid:    page.noteKey (NoteKey::snapToGrid); break;
            case retranscribe:  page.noteKey (NoteKey::retranscribe); break;
            case sliceNote:
                if (! page.change ("Slice a note", [clicked, ms] (maket::Roll& roll, maket::RollSelection& chosenNotes) { return maket::edit::slice (roll, chosenNotes, clicked, ms); }))
                    page.setNotice ("The note is not cut: the click was too near one of its ends.");
                break;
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
        if (! n.slots.empty())       parts.add (juce::String ((int) n.slots.size()) + (n.slots.size() == 1 ? " slot" : " slots"));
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

    const auto sum = maket::edit::summary (roll, selection);
    if (selection.isEmpty())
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
        fields.push_back ({ "Holds", juce::String (sum.notes) + " notes in " + juce::String (sum.chords) + " chords", nullptr });
        fields.push_back ({ "Marks", marks (voice.flags), nullptr });
        note = markKeys + " A voice's name, clef and channel are changed at stage 4f.";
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
            else            fields.push_back ({ "Onset of its chord (ms)", numberText (chord.onset), nullptr });
            fields.push_back (pitchField (first, n));
            fields.push_back (durationField (numberText (n.duration)));
            fields.push_back (velocityField (juce::String (n.velocity)));
            fields.push_back ({ "Marks", marks (wholeChord ? (chord.flags | n.flags) : n.flags), nullptr });
            if (holds (n).isNotEmpty()) fields.push_back ({ "Also holds", holds (n), nullptr });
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
            else            fields.push_back ({ "Onset of the chord (ms)", numberText (chord.onset), nullptr });
            fields.push_back (durationField (shared ([] (const maket::Note& each) { return numberText (each.duration); })));
            fields.push_back (velocityField (shared ([] (const maket::Note& each) { return juce::String (each.velocity); })));
            fields.push_back ({ "Each velocity", eachVelocity(), nullptr });
            if (wholeChord) fields.push_back ({ "Marks of the chord", marks (chord.flags), nullptr });
        }
        fields.push_back ({ "Voice", voiceLabel (first.voice), nullptr });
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

    inspector->showFields (this, kind, name, std::move (fields), note);
    inspector->onKey = [this] (const juce::KeyPress& key) { return inspectorKey (key); };
}
