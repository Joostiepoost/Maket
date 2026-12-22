// SurfacePage.cpp — see SurfacePage.h.

#include "../Engine/Soundfont.h"
#include "SurfacePage.h"
#include "Keys.h"
#include "LoopHandles.h"
#include "Theme.h"
#include "PlayheadFlag.h"
#include <algorithm>
#include <cmath>

namespace
{
    const juce::Colour paper (0xfffaf9f5), paperAlt (0xfff4f2ec), ink (0xff26262b), gridLine (0xffe1dfd8), playColour (0xff57de33), loopColour (0xffad7ab0);
    const juce::Colour card (0xffe6e2d5), cardSelected (0xfff2e4bd), chosen (0xff2f6fb7), crossColour (0xff2f6fb7);
    const juce::Colour noteCard (0xffdbe3ea);       // a block of notes is a shade of blue, a block of sound a shade of sand

    juce::String timeText (double ms, bool tenths)
    {
        const double seconds = ms / 1000.0;
        const int minutes = (int) (seconds / 60.0);
        const double rest = seconds - minutes * 60.0;
        return juce::String (minutes) + "'" + (tenths ? juce::String (rest, 1).paddedLeft ('0', 4) : juce::String ((int) rest).paddedLeft ('0', 2)) + "\"";
    }

    /** To the millisecond: 1'02.345". */
    juce::String preciseTime (double ms)
    {
        const auto whole = (juce::int64) std::llround (juce::jmax (0.0, ms));
        return juce::String (whole / 60000) + "'" + juce::String ((whole / 1000) % 60).paddedLeft ('0', 2) + "." + juce::String (whole % 1000).paddedLeft ('0', 3) + "\"";
    }

    /** How long each block fades in and out, in ms: its own fades, and the crossing over with its neighbour on the track
        (the rule of buildArrangement). */
    std::map<juce::String, std::pair<double, double>> fadesOf (const maket::Surface& surface, const std::function<bool (const juce::String& snippetId)>& sounds)
    {
        std::map<juce::String, std::pair<double, double>> fades;
        for (const auto& track : surface.tracks)
        {
            std::vector<const maket::Placement*> blocks;
            for (const auto& p : surface.placements) if (p.trackId == track.id && sounds (p.snippetId)) blocks.push_back (&p);      // a block without its sound takes no part
            std::stable_sort (blocks.begin(), blocks.end(), [] (const maket::Placement* a, const maket::Placement* b) { return a->start < b->start; });
            for (const auto* p : blocks) fades[p->id] = { juce::jmin (p->fadeIn, p->length), juce::jmin (p->fadeOut, p->length) };
            for (size_t i = 1; i < blocks.size(); ++i)
            {
                const auto& a = *blocks[i - 1];
                const auto& b = *blocks[i];
                const double overlap = a.end() - b.start;
                if (overlap <= 0.0 || b.end() <= a.end()) continue;
                const double over = juce::jmin (overlap, a.length, b.length);
                fades[a.id].second = juce::jmax (fades[a.id].second, over);
                fades[b.id].first = juce::jmax (fades[b.id].first, over);
            }
        }
        return fades;
    }
}

//==============================================================================
// The left end of a track: its name, mute and solo, its gain and its pan.

class SurfacePage::Header : public juce::Component
{
public:
    Header (SurfacePage& p, const juce::String& id) : trackId (id), page (p)
    {
        name.setEditable (false, true, false);
        name.setFont (Theme::font (13.5f, true));
        name.setMinimumHorizontalScale (1.0f);
        name.setTooltip ("The track's name; double click to change it");
        name.onTextChange = [this]
        {
            const auto text = name.getText().trim();
            page.trackChanged (trackId, [text] (maket::SurfaceTrack& t) { if (text.isNotEmpty()) t.name = text; });
        };
        name.addMouseListener (this, false);
        addAndMakeVisible (name);

        mute.setTooltip ("Mute: the track is silent");
        solo.setTooltip ("Solo: only the tracks on solo sound");
        mute.setColour (juce::TextButton::buttonOnColourId, Theme::warning);
        for (auto* b : { &mute, &solo })
        {
            b->setClickingTogglesState (true);
            b->setWantsKeyboardFocus (false);
            b->setMouseClickGrabsKeyboardFocus (false);
            addAndMakeVisible (*b);
        }
        mute.onClick = [this] { const bool on = mute.getToggleState(); page.trackChanged (trackId, [on] (maket::SurfaceTrack& t) { t.mute = on; }); };
        solo.onClick = [this] { const bool on = solo.getToggleState(); page.trackChanged (trackId, [on] (maket::SurfaceTrack& t) { t.solo = on; }); };

        gain.setRange (-60.0, 12.0, 0.1);
        gain.setSkewFactorFromMidPoint (-12.0);
        gain.setDoubleClickReturnValue (true, 0.0);
        gain.textFromValueFunction = [] (double v) { return v <= -60.0 ? juce::String ("silent") : (v > 0.0 ? "+" : "") + juce::String (v, 1) + " dB"; };
        gain.setTooltip ("The track's gain; drag, double click for 0 dB");
        pan.setRange (-100.0, 100.0, 1.0);
        pan.setDoubleClickReturnValue (true, 0.0);
        pan.textFromValueFunction = [] (double v) { const int n = juce::roundToInt (v); return n == 0 ? juce::String ("middle") : juce::String (n < 0 ? "left " : "right ") + juce::String (std::abs (n)); };
        pan.setTooltip ("The track's place between left and right; drag, double click for the middle");
        for (auto* s : { &gain, &pan })
        {
            s->setSliderStyle (juce::Slider::LinearBar);
            s->setScrollWheelEnabled (false);           // scrolling the page over a header changes nothing
            s->setWantsKeyboardFocus (false);
            s->setColour (juce::Slider::trackColourId, Theme::lineStrong);
            s->setColour (juce::Slider::backgroundColourId, Theme::panel2);
            s->setColour (juce::Slider::textBoxTextColourId, Theme::text);
            s->setColour (juce::Slider::textBoxOutlineColourId, Theme::line);
            s->onDragStart = [this] { page.beginGesture(); };
            s->onDragEnd = [this] { page.endGesture(); };
            s->updateText();
            addAndMakeVisible (*s);
        }
        gain.onValueChange = [this] { const double v = gain.getValue(); page.trackChanged (trackId, [v] (maket::SurfaceTrack& t) { t.gainDb = v; }); };
        pan.onValueChange  = [this] { const double v = pan.getValue() / 100.0; page.trackChanged (trackId, [v] (maket::SurfaceTrack& t) { t.pan = v; }); };
    }

    void set (const maket::SurfaceTrack& t, bool isCurrent)
    {
        if (! name.isBeingEdited()) name.setText (t.name, juce::dontSendNotification);
        mute.setToggleState (t.mute, juce::dontSendNotification);
        solo.setToggleState (t.solo, juce::dontSendNotification);
        gain.setValue (t.gainDb, juce::dontSendNotification);
        pan.setValue (t.pan * 100.0, juce::dontSendNotification);
        if (current != isCurrent) { current = isCurrent; repaint(); }
    }

    void rename()       { name.showEditor(); }

    void resized() override
    {
        auto area = getLocalBounds().reduced (10, 8);
        auto top = area.removeFromTop (24);
        solo.setBounds (top.removeFromRight (26));
        top.removeFromRight (4);
        mute.setBounds (top.removeFromRight (26));
        top.removeFromRight (6);
        name.setBounds (top);
        area.removeFromTop (6);
        gain.setBounds (area.removeFromTop (20));
        area.removeFromTop (5);
        pan.setBounds (area.removeFromTop (20));
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (current ? Theme::panel2 : Theme::panel);
        if (current) { g.setColour (Theme::accent); g.fillRect (0, 0, 3, getHeight()); }
        g.setColour (Theme::line);
        g.fillRect (0, getHeight() - 1, getWidth(), 1);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        page.setCurrentTrack (trackId);
        if (e.mods.isPopupMenu()) page.showTrackMenu (trackId);
    }

    const juce::String trackId;

private:
    SurfacePage& page;
    juce::Label name;
    juce::TextButton mute { "M" }, solo { "S" };
    juce::Slider gain, pan;
    bool current = false;
};

//==============================================================================
// The list on the left: the sounds of the library, each with its small picture. A sound is dragged from here
// onto a track; a double click puts it at the playhead.

class SurfacePage::Shelf : public juce::Component
{
public:
    explicit Shelf (SurfacePage& p) : page (p), rows (*this)
    {
        viewport.setViewedComponent (&rows, false);
        viewport.setScrollBarsShown (true, false);
        viewport.setScrollBarThickness (10);
        addAndMakeVisible (viewport);
    }

    void refresh()
    {
        rows.setSize (juce::jmax (1, viewport.getMaximumVisibleWidth()), juce::jmax (1, (int) sounds().size() * rowHeight()));
        rows.repaint();
        repaint();
    }

    std::vector<const maket::SnippetInfo*> sounds() const
    {
        std::vector<const maket::SnippetInfo*> list;
        if (page.project.isOpen())
            for (const auto& info : page.project.getSnippets()) list.push_back (&info);       // sounds and notes (stage 3e)
        return list;
    }

    int rowHeight() const       { return juce::jlimit (34, 150, juce::roundToInt ((float) getWidth() * 0.2f)) + captionHeight + 10; }

    void resized() override
    {
        viewport.setBounds (getLocalBounds().withTrimmedTop (headHeight).withTrimmedRight (1));
        refresh();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (Theme::panel);
        g.setColour (Theme::line);
        g.fillRect (getWidth() - 1, 0, 1, getHeight());
        g.fillRect (0, headHeight - 1, getWidth(), 1);
        auto head = getLocalBounds().removeFromTop (headHeight).reduced (12, 0);
        g.setColour (Theme::text);
        g.setFont (Theme::font (13.5f, true));
        g.drawText ("Snippets", head.removeFromTop (40), juce::Justification::centredLeft, true);
        g.setColour (Theme::textMuted);
        g.setFont (Theme::font (12.0f));
        g.drawText (sounds().empty() ? juce::String::fromUTF8 ("none yet: File > Import\xe2\x80\xa6") : juce::String ("drag one onto a track"),
                    head.removeFromTop (28), juce::Justification::topLeft, true);
    }

    static constexpr int headHeight = 80, captionHeight = 20;

private:
    struct Rows : public juce::Component, public juce::SettableTooltipClient
    {
        explicit Rows (Shelf& s) : shelf (s)      { setTooltip ("Drag onto a track; a double click puts it at the playhead, on the track clicked last"); }

        void paint (juce::Graphics& g) override
        {
            const auto list = shelf.sounds();
            const int height = shelf.rowHeight(), width = getWidth();
            const auto clip = g.getClipBounds();
            for (int i = 0; i < (int) list.size(); ++i)
            {
                const juce::Rectangle<int> row (0, i * height, width, height);
                if (! row.intersects (clip)) continue;
                const auto& info = *list[(size_t) i];
                if (info.id == pressed) { g.setColour (Theme::accent.withAlpha (0.16f)); g.fillRect (row); }

                // The small picture: from the lowest to the highest value, column by column (as in the library's list).
                const juce::Rectangle<float> mini (10.0f, (float) row.getY() + 7.0f, (float) width - 20.0f, (float) (height - captionHeight - 10));
                g.setColour (paper);
                g.fillRoundedRectangle (mini, 3.0f);
                const auto inner = mini.reduced (4.0f, 4.0f);
                if (! info.isAudio())
                {
                    // Notes: every note a line, across by time, up and down by pitch (the library's picture).
                    if (const auto* lines = shelf.page.miniatureOf ? shelf.page.miniatureOf (info.id) : nullptr)
                        for (const auto& l : *lines)
                        {
                            g.setColour (ink.withAlpha (0.3f + 0.65f * l.weight));
                            const float x0 = inner.getX() + l.x0 * inner.getWidth(), x1 = juce::jmax (x0 + 1.0f, inner.getX() + l.x1 * inner.getWidth());
                            g.drawLine (x0, inner.getY() + l.y0 * inner.getHeight(), x1, inner.getY() + l.y1 * inner.getHeight(), 1.0f);
                        }
                }
                const int columns = info.isAudio() ? (int) info.overview.size() / 2 : 0;
                g.setColour (ink.withAlpha (0.85f));
                const float middle = inner.getCentreY(), half = inner.getHeight() * 0.5f;
                for (int c = 0; c < columns; ++c)
                {
                    const float x = inner.getX() + inner.getWidth() * (float) c / (float) columns;
                    const float top = middle - info.overview[(size_t) c * 2 + 1] * half, bottom = middle - info.overview[(size_t) c * 2] * half;
                    g.fillRect (x, top, juce::jmax (1.0f, inner.getWidth() / (float) columns), juce::jmax (1.0f, bottom - top));
                }
                auto caption = row.withTrimmedTop (height - captionHeight - 2).withHeight (captionHeight).reduced (12, 0);
                g.setColour (Theme::textMuted);
                g.setFont (Theme::font (11.5f));
                g.drawText (timeText (info.length, true), caption.removeFromRight (58), juce::Justification::centredRight, false);
                g.setColour (Theme::text);
                g.setFont (Theme::font (12.5f));
                g.drawText (info.name, caption, juce::Justification::centredLeft, true);
            }
        }

        juce::String idAt (int y) const
        {
            const auto list = shelf.sounds();
            const int index = y / juce::jmax (1, shelf.rowHeight());
            return y >= 0 && index < (int) list.size() ? list[(size_t) index]->id : juce::String();
        }

        void mouseDown (const juce::MouseEvent& e) override       { pressed = idAt (e.y); dragging = false; repaint(); }

        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (pressed.isEmpty()) return;
            if (! dragging && e.getDistanceFromDragStart() < 5) return;
            dragging = true;
            shelf.page.shelfDragged (pressed, e.getEventRelativeTo (&shelf.page).getPosition(), e.mods);
        }

        void mouseUp (const juce::MouseEvent& e) override
        {
            if (dragging && pressed.isNotEmpty()) shelf.page.shelfDropped (pressed, e.getEventRelativeTo (&shelf.page).getPosition(), e.mods);
            pressed.clear();
            dragging = false;
            repaint();
        }

        void mouseDoubleClick (const juce::MouseEvent& e) override
        {
            const auto id = idAt (e.y);
            if (id.isNotEmpty()) shelf.page.shelfPicked (id);
        }

        Shelf& shelf;
        juce::String pressed;
        bool dragging = false;
    };

    SurfacePage& page;
    juce::Viewport viewport;
    Rows rows;
};

//==============================================================================

SurfacePage::SurfacePage (maket::SurfaceEngine& e, const maket::Project& p, maket::Settings& set, maket::OscScheduler& sched, maket::Synth& syn)
    : engine (e), project (p), settings (set), scheduler (sched), synth (syn), transport (sched, 5)       // 5: the mark on this transport's commands (a roll's page has 4)
{
    transport.setSynth (&synth);
    shelf = std::make_unique<Shelf> (*this);
    addChildComponent (*shelf);
    snapButton.onClick = [this] { snapOn = ! snapOn; updateBar(); };
    snapButton.setToggleState (true, juce::dontSendNotification);
    stripButton.onClick = [this] { toggleStrip(); };
    stripButton.setTooltip ("The proportion strip under the time ruler: it cuts a frame (the whole surface, a span, or a block) into fractions. "
                            "Click its name at the left of it for its menu.");
    addTrackButton.setTooltip ("Add a track at the bottom");
    addSoundButton.setTooltip ("Put a snippet of the library, a sound or notes, at the playhead, on the track clicked last");
    keysChanged();
    playButton.onClick = [this] { if (! isPlaying()) playOrStop(); };
    stillButton.onClick = [this] { playPrescheduled(); };
    stopButton.onClick = [this] { stopPlaying(); };
    loopButton.onClick = [this] { toggleLoop(); };
    addTrackButton.onClick = [this] { addTrack(); };
    addSoundButton.onClick = [this] { showSoundsMenu(); };
    zoomOutButton.onClick = [this] { zoomAcross (-1); };
    zoomInButton.onClick  = [this] { zoomAcross (1); };
    fitButton.onClick     = [this] { zoomToFit(); };
    setOpaque (true);       // it fills its whole area: what lies behind it need not be drawn
    for (auto* b : { &playButton, &stillButton, &stopButton, &loopButton, &addTrackButton, &addSoundButton, &snapButton, &stripButton, &zoomOutButton, &zoomInButton, &fitButton })
    {
        b->setWantsKeyboardFocus (false);
        b->setMouseClickGrabsKeyboardFocus (false);
        addAndMakeVisible (*b);
    }
    headerHolder.setInterceptsMouseClicks (false, true);
    addAndMakeVisible (headerHolder);
    for (auto* bar : { &scrollBar, &downBar })
    {
        bar->addListener (this);
        bar->setAutoHide (false);
        addAndMakeVisible (*bar);
    }
    setWantsKeyboardFocus (true);
    updateBar();
}

SurfacePage::~SurfacePage()
{
    transport.stop();
    engine.halt();
    engine.setArrangement (nullptr);
}

//==============================================================================
// The surface and its sounds

void SurfacePage::projectChanged()
{
    if (! project.isOpen())
    {
        if (loadedFolder == juce::File()) return;
        engine.halt();
        engine.setArrangement (nullptr);
        playing = false;
        stopTimer();
        loadedFolder = juce::File();
        transport.stop();
        surface = maket::Surface();
        sounds.clear();
        rolls.clear();
        undoStack.clear();
        redoStack.clear();
        selected.clear();
        currentTrack.clear();
        notice.clear();
        derive();
        syncHeaders();
        if (clearDetail) clearDetail();
        updateBar();
        resized();
        return;
    }
    if (project.getFolder() != loadedFolder) load();
    else { shelf->refresh(); repaint(); }       // the library's sounds or their names may have changed
}

void SurfacePage::setListWidth (int width)
{
    if (listWidth == width) return;
    listWidth = width;
    resized();
}

void SurfacePage::setListVisible (bool shouldShow)
{
    if (listVisible == shouldShow) return;
    listVisible = shouldShow;
    resized();
}

juce::Rectangle<int> SurfacePage::workArea() const
{
    return getLocalBounds().withTrimmedLeft (listVisible && project.isOpen() ? juce::jmin (listWidth, getWidth() / 2) : 0);
}

void SurfacePage::load()
{
    engine.halt();
    playing = false;
    stopTimer();
    transport.stop();
    loadedFolder = project.getFolder();
    sounds.clear();
    rolls.clear();
    undoStack.clear();
    redoStack.clear();
    selected.clear();
    notice.clear();
    noticeIsProblem = false;
    playhead = playedFrom = 0.0;
    loopStart = loopEnd = 0.0;
    loopOn = false;
    scrollY = 0;

    const auto read = project.loadSurface (surface);
    if (read.failed()) setNotice ("The project's surface could not be read: " + read.getErrorMessage(), true);
    currentTrack = surface.tracks.empty() ? juce::String() : surface.tracks.front().id;

    juce::MouseCursor::showWaitCursor();
    rebuild();                          // reads the sounds its blocks use
    juce::MouseCursor::hideWaitCursor();
    syncHeaders();
    if (clearDetail) clearDetail();
    resized();                          // the list of sounds takes its place
    zoomToFit();
    updateBar();
}

void SurfacePage::save()
{
    if (! project.isOpen()) return;
    const auto written = project.saveSurface (surface);
    if (written.failed()) setNotice (written.getErrorMessage(), true);
}

std::shared_ptr<const maket::Sound> SurfacePage::soundOf (const juce::String& snippetId)
{
    const auto found = sounds.find (snippetId);
    if (found != sounds.end()) return found->second;

    std::shared_ptr<const maket::Sound> result;
    const auto* info = project.find (snippetId);
    if (info != nullptr && info->isAudio())
    {
        auto sound = std::make_shared<maket::Sound>();
        const auto read = maket::readSoundFile (project.soundFile (snippetId), *sound);
        if (read.wasOk()) result = sound;
        else setNotice ("\"" + info->name + "\": " + read.getErrorMessage(), true);
    }
    sounds[snippetId] = result;
    return result;
}

std::shared_ptr<const maket::Roll> SurfacePage::rollOf (const juce::String& snippetId)
{
    const auto found = rolls.find (snippetId);
    if (found != rolls.end()) return found->second;

    std::shared_ptr<const maket::Roll> result;
    const auto* info = project.find (snippetId);
    if (info != nullptr && ! info->isAudio())
    {
        auto roll = std::make_shared<maket::Roll>();
        juce::StringArray remarks;
        const auto read = project.loadRoll (snippetId, *roll, remarks);
        if (read.wasOk()) result = roll;
        else setNotice ("\"" + info->name + "\": " + read.getErrorMessage(), true);
    }
    rolls[snippetId] = result;
    return result;
}

bool SurfacePage::isNotes (const juce::String& snippetId) const
{
    const auto* info = project.find (snippetId);
    return info != nullptr && ! info->isAudio();
}

/** The whole length of a snippet, sound or notes. */
double SurfacePage::soundLength (const juce::String& snippetId) const
{
    const auto found = sounds.find (snippetId);
    if (found != sounds.end() && found->second != nullptr) return found->second->lengthMs();
    const auto* info = project.find (snippetId);
    return info != nullptr ? info->length : 0.0;
}

std::vector<maket::NoteBlock> SurfacePage::noteBlocks()
{
    bool anySolo = false;
    for (const auto& t : surface.tracks) anySolo = anySolo || t.solo;
    std::vector<maket::NoteBlock> blocks;
    for (const auto& p : surface.placements)
    {
        const int track = surface.trackIndex (p.trackId);
        if (track < 0 || ! isNotes (p.snippetId)) continue;
        const auto& t = surface.tracks[(size_t) track];
        if (t.mute || (anySolo && ! t.solo)) continue;
        if (auto roll = rollOf (p.snippetId)) blocks.push_back ({ roll, p.start, p.offset, p.length, {} });
    }
    return blocks;
}

void SurfacePage::rebuild()
{
    if (! project.isOpen()) { engine.setArrangement (nullptr); derive(); return; }
    // Every block's sound or roll is read, also of a muted track: its blocks are drawn all the same.
    double notesEnd = 0.0;
    for (const auto& p : surface.placements)
    {
        if (isNotes (p.snippetId)) { rollOf (p.snippetId); notesEnd = juce::jmax (notesEnd, p.end()); }
        else soundOf (p.snippetId);
    }
    engine.setArrangement (maket::buildArrangement (surface, project.getSampleRate(), [this] (const juce::String& id) { return soundOf (id); }, notesEnd));
    derive();
}

void SurfacePage::derive()
{
    ++stripVersion;         // (stage 13a) the strip's frame may be a block that moved
    const int count = (int) surface.placements.size();
    drawn.order.resize ((size_t) count);
    for (int i = 0; i < count; ++i) drawn.order[(size_t) i] = i;
    std::stable_sort (drawn.order.begin(), drawn.order.end(), [this] (int a, int b) { return surface.placements[(size_t) a].start < surface.placements[(size_t) b].start; });
    const auto fades = fadesOf (surface, [this] (const juce::String& id) { const auto f = sounds.find (id); return f != sounds.end() && f->second != nullptr; });
    drawn.fadeIn.assign ((size_t) count, 0.0);
    drawn.fadeOut.assign ((size_t) count, 0.0);
    for (int i = 0; i < count; ++i)
    {
        const auto f = fades.find (surface.placements[(size_t) i].id);
        if (f != fades.end()) { drawn.fadeIn[(size_t) i] = f->second.first; drawn.fadeOut[(size_t) i] = f->second.second; }
    }
}

void SurfacePage::snippetChanged (const juce::String& id)
{
    if (! project.isOpen()) return;
    sounds.erase (id);
    rolls.erase (id);
    // A snippet that became shorter: its blocks keep within it.
    bool fitted = false;
    if (project.find (id) != nullptr)
    {
        const double length = isNotes (id) ? soundLength (id) : soundOf (id) != nullptr ? soundOf (id)->lengthMs() : 0.0;
        if (length > 0.0)
            for (auto& p : surface.placements)
                if (p.snippetId == id && p.offset + p.length > length + 0.5)
                {
                    p.offset = juce::jmin (p.offset, juce::jmax (0.0, length - maket::Surface::shortestBlock));
                    p.length = juce::jmax (maket::Surface::shortestBlock, length - p.offset);
                    fitted = true;
                }
    }
    if (fitted) save();
    rebuild();
    showSelection();
    viewChanged();
}

void SurfacePage::instrumentsRenamed()
{
    if (! project.isOpen()) return;
    rolls.clear();
    rebuild();
    viewChanged();
}

void SurfacePage::beginGesture()
{
    if (gestureOpen) return;
    beforeGesture = surface;
    gestureOpen = true;
    gestureChanged = false;
}

void SurfacePage::touched()
{
    gestureChanged = true;
    rebuild();
    repaint();
}

void SurfacePage::endGesture()
{
    if (! gestureOpen) return;
    gestureOpen = false;
    if (gestureChanged)
    {
        undoStack.push_back (std::move (beforeGesture));
        if ((int) undoStack.size() > undoMost) undoStack.erase (undoStack.begin());
        redoStack.clear();
        save();
    }
    syncHeaders();
    showSelection();
    viewChanged();
    updateBar();
    if (onChanged) onChanged();
}

void SurfacePage::edit (const std::function<void()>& change)
{
    endGesture();
    beginGesture();
    change();
    touched();
    endGesture();
}

void SurfacePage::restore (const maket::Surface& s)
{
    const bool stripWasShown = surface.strip.shown;
    surface = s;
    if (surface.find (selected) == nullptr) selected.clear();
    if (surface.trackIndex (currentTrack) < 0) currentTrack = surface.tracks.empty() ? juce::String() : surface.tracks.front().id;
    rebuild();
    save();
    if (stripWasShown != surface.strip.shown) resized();        // the tracks begin higher or lower
    syncHeaders();
    showSelection();
    viewChanged();
    updateBar();
    if (onChanged) onChanged();
}

void SurfacePage::undo()
{
    endGesture();
    if (undoStack.empty()) return;
    redoStack.push_back (surface);
    const auto back = std::move (undoStack.back());
    undoStack.pop_back();
    restore (back);
}

void SurfacePage::redo()
{
    endGesture();
    if (redoStack.empty()) return;
    undoStack.push_back (surface);
    const auto again = std::move (redoStack.back());
    redoStack.pop_back();
    restore (again);
}

void SurfacePage::syncHeaders()
{
    bool same = headers.size() == (int) surface.tracks.size();
    for (int i = 0; same && i < headers.size(); ++i) same = headers[i]->trackId == surface.tracks[(size_t) i].id;
    if (! same)
    {
        headers.clear();
        for (const auto& t : surface.tracks) headerHolder.addAndMakeVisible (headers.add (new Header (*this, t.id)));
    }
    for (int i = 0; i < headers.size(); ++i)
    {
        headers[i]->set (surface.tracks[(size_t) i], surface.tracks[(size_t) i].id == currentTrack);
        headers[i]->setBounds (0, i * trackHeight - scrollY, headerWidth, trackHeight);
    }
}

void SurfacePage::setNotice (const juce::String& text, bool isProblem)
{
    notice = text;
    noticeIsProblem = isProblem;
    repaint();
}

void SurfacePage::select (const juce::String& placementId)
{
    if (selected == placementId) return;
    selected = placementId;
    showSelection();
    repaint();
    if (onChanged) onChanged();
}

void SurfacePage::showSelection()
{
    const auto* p = surface.find (selected);
    if (p == nullptr) { if (clearDetail) clearDetail(); return; }
    if (! showDetail) return;
    const auto* info = project.find (p->snippetId);
    const int track = surface.trackIndex (p->trackId);
    const double whole = soundLength (p->snippetId);
    juce::StringPairArray lines;
    lines.set ("Starts at", preciseTime (p->start));
    lines.set ("Ends at", preciseTime (p->end()));
    lines.set ("Length", preciseTime (p->length));
    // Stage 13a: where it lies in the frame the proportion strip measures (not when it is that frame itself).
    if (const auto f = surface.frame(); surface.strip.shown && f.isValid() && f.key != p->id)
    {
        namespace pr = maket::proportion;
        const auto& dens = surface.strip.denominators;
        const bool outside = p->end() <= f.start + 1.0e-6 || p->start >= f.end() - 1.0e-6;
        lines.set ("In " + frameName (f), outside ? juce::String (p->start < f.start ? "before it" : "after it")
                                                  : "from " + pr::describe (f.proportionOf (p->start), dens) + " to " + pr::describe (f.proportionOf (p->end()), dens)
                                                    + ", " + pr::describe (p->length / f.length, dens) + " long");
    }
    const bool notes = isNotes (p->snippetId);
    lines.set (notes ? "Part of its roll" : "Part of its sound",
               whole <= 0.0 ? juce::String ("its snippet is not in the library: the block is silent")
               : p->offset < 0.5 && p->length > whole - 0.5 ? juce::String (notes ? "the whole roll (" : "the whole sound (") + preciseTime (whole) + ")"
                                                           : "from " + preciseTime (p->offset) + " to " + preciseTime (p->offset + p->length) + " of " + preciseTime (whole));
    if (notes)
    {
        // Which voice plays where: the ePlayer voice of its name in the project's list, the synth, or nothing.
        const auto found = rolls.find (p->snippetId);
        if (found != rolls.end() && found->second != nullptr)
        {
            const auto& roll = *found->second;
            const auto engines = maket::playing::defaultEngines (roll);
            juce::StringArray plays;
            for (size_t v = 0; v < roll.voices.size() && v < engines.size(); ++v)
            {
                const auto name = roll.voices[v].name.trim().isNotEmpty() ? roll.voices[v].name.trim() : "voice " + juce::String ((int) v + 1);
                const int number = project.voiceNumber (roll.voices[v].playsOn());         // (stage 7b: of its instrument)
                plays.add (name + juce::String::fromUTF8 (" \xe2\x86\x92 ")
                           + (engines[v] == maket::playing::VoiceEngine::synth ? juce::String ("synth")
                              : engines[v] == maket::playing::VoiceEngine::silent ? juce::String ("silent")
                              : engines[v] == maket::playing::VoiceEngine::soundfont ? juce::String ("soundfont")
                              : engines[v] != maket::playing::VoiceEngine::conTimbre ? maket::slots::engineLabel (engines[v]) + " (silent for now: that engine comes later)"
                              : number > 0 ? "the ePlayer's voice" + juce::String (number) : juce::String ("not in the project's list of voices: silent")));
            }
            lines.set ("Its voices play on", plays.joinIntoString ("\n"));
        }
    }
    else
    {
        lines.set ("Gain", (p->gainDb > 0.0 ? "+" : "") + juce::String (p->gainDb, 1) + " dB");
        lines.set ("Fades", p->fadeIn > 0.0 || p->fadeOut > 0.0 ? "in " + preciseTime (p->fadeIn) + ", out " + preciseTime (p->fadeOut) : juce::String ("none of its own"));
    }
    showDetail (juce::String::fromUTF8 ("Block  \xc2\xb7  ") + (track >= 0 ? surface.tracks[(size_t) track].name : juce::String ("no track")),
                info != nullptr ? info->name : juce::String ("a snippet that is not in the library"), lines);
}

//==============================================================================
// Tracks

void SurfacePage::addTrack()
{
    if (! project.isOpen()) return;
    edit ([this] { currentTrack = surface.addTrack().id; });
    // Bring the new track in view.
    scrollY = juce::jmax (0, (int) surface.tracks.size() * trackHeight - lanesArea().getHeight());
    viewChanged();
}

void SurfacePage::trackChanged (const juce::String& trackId, const std::function<void (maket::SurfaceTrack&)>& change)
{
    const int index = surface.trackIndex (trackId);
    if (index < 0) return;
    if (gestureOpen) { change (surface.tracks[(size_t) index]); touched(); }
    else edit ([&] { change (surface.tracks[(size_t) index]); });
}

void SurfacePage::setCurrentTrack (const juce::String& trackId)
{
    if (currentTrack == trackId) return;
    currentTrack = trackId;
    syncHeaders();
    repaint();
}

void SurfacePage::moveTrack (const juce::String& trackId, int by)
{
    const int from = surface.trackIndex (trackId), to = from + by;
    if (from < 0 || to < 0 || to >= (int) surface.tracks.size()) return;
    edit ([&] { std::swap (surface.tracks[(size_t) from], surface.tracks[(size_t) to]); });
}

void SurfacePage::showTrackMenu (const juce::String& trackId)
{
    const int index = surface.trackIndex (trackId);
    if (index < 0) return;
    int blocks = 0;
    for (const auto& p : surface.placements) blocks += p.trackId == trackId ? 1 : 0;

    juce::PopupMenu m;
    m.addItem (1, juce::String::fromUTF8 ("Rename\xe2\x80\xa6"));
    m.addItem (2, "Move up", index > 0);
    m.addItem (3, "Move down", index + 1 < (int) surface.tracks.size());
    m.addSeparator();
    m.addItem (4, blocks == 0 ? juce::String ("Remove the track") : "Remove the track and its " + juce::String (blocks) + (blocks == 1 ? " block" : " blocks"));
    m.showMenuAsync (juce::PopupMenu::Options(), [safe = juce::Component::SafePointer<SurfacePage> (this), trackId] (int picked)
    {
        if (safe == nullptr || picked == 0) return;
        auto& page = *safe;
        if (picked == 1) { for (auto* h : page.headers) if (h->trackId == trackId) h->rename(); }
        else if (picked == 2) page.moveTrack (trackId, -1);
        else if (picked == 3) page.moveTrack (trackId, 1);
        else if (picked == 4) page.edit ([&page, trackId]
        {
            page.surface.removeTrack (trackId);
            if (page.surface.find (page.selected) == nullptr) page.selected.clear();
            if (page.currentTrack == trackId) page.currentTrack = page.surface.tracks.empty() ? juce::String() : page.surface.tracks.front().id;
        });
    });
}

//==============================================================================
// Blocks

juce::PopupMenu SurfacePage::soundsMenu (int firstId, std::vector<juce::String>& ids) const
{
    juce::PopupMenu m;
    for (const auto& s : project.getSnippets())
    {
        m.addItem (firstId + (int) ids.size(), s.name + "     " + timeText (s.length, true)
                                               + (! s.isAudio() ? juce::String ("  notes, ") + juce::String (s.voices) + (s.voices == 1 ? " voice" : " voices")
                                                                : juce::String (s.channels == 2 ? "  sound, stereo" : "  sound, mono")));
        ids.push_back (s.id);
    }
    if (ids.empty()) m.addItem (firstId, juce::String::fromUTF8 ("The library has no snippets yet: File > Import\xe2\x80\xa6"), false);
    return m;
}

void SurfacePage::addBlock (const juce::String& snippetId, const juce::String& trackId, double atMs)
{
    juce::MouseCursor::showWaitCursor();
    const bool notes = isNotes (snippetId);
    const bool there = notes ? rollOf (snippetId) != nullptr : soundOf (snippetId) != nullptr;
    juce::MouseCursor::hideWaitCursor();
    if (! there) return;                // (the notice says why)
    const double length = soundLength (snippetId);
    edit ([&]
    {
        auto track = trackId;
        if (surface.trackIndex (track) < 0) track = surface.addTrack().id;
        currentTrack = track;
        selected = surface.addPlacement (snippetId, track, atMs, length).id;
    });
}

void SurfacePage::showSoundsMenu()
{
    if (! project.isOpen()) return;
    auto ids = std::make_shared<std::vector<juce::String>>();
    auto m = soundsMenu (100, *ids);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (addSoundButton), [safe = juce::Component::SafePointer<SurfacePage> (this), ids] (int picked)
    {
        if (safe == nullptr || picked < 100 || picked - 100 >= (int) ids->size()) return;
        safe->addBlock ((*ids)[(size_t) (picked - 100)], safe->currentTrack, safe->playhead);
    });
}

void SurfacePage::showLaneMenu (int trackIndex, double atMs)
{
    auto ids = std::make_shared<std::vector<juce::String>>();
    juce::PopupMenu m;
    const juce::String trackId = trackIndex >= 0 ? surface.tracks[(size_t) trackIndex].id : juce::String();
    m.addSubMenu (trackIndex >= 0 ? "Add a snippet here, at " + timeText (atMs, true) : juce::String ("Add a snippet on a new track"), soundsMenu (100, *ids));
    m.addSeparator();
    m.addItem (1, "Add a track");
    m.showMenuAsync (juce::PopupMenu::Options(), [safe = juce::Component::SafePointer<SurfacePage> (this), ids, trackId, atMs] (int picked)
    {
        if (safe == nullptr || picked == 0) return;
        if (picked == 1) safe->addTrack();
        else if (picked >= 100 && picked - 100 < (int) ids->size()) safe->addBlock ((*ids)[(size_t) (picked - 100)], trackId, atMs);
    });
}

void SurfacePage::showBlockMenu (const juce::String& placementId)
{
    const auto* p = surface.find (placementId);
    if (p == nullptr) return;
    const double whole = soundLength (p->snippetId);
    juce::PopupMenu m;
    m.addItem (1, "Duplicate, right after it     " + keys::signs (bindings, "surface.duplicate"));
    m.addItem (2, "Use the whole snippet again", whole > 0.0 && (p->offset > 0.5 || p->length < whole - 0.5));
    m.addItem (4, "Gain back to 0 dB", std::abs (p->gainDb) > 0.049);
    m.addItem (5, "Take its fades away", p->fadeIn > 0.0 || p->fadeOut > 0.0);
    m.addSeparator();
    // Stage 13a.
    if (surface.frame().key == p->id) m.addItem (7, "The proportion strip measures the whole surface again");
    else                              m.addItem (6, "Use as the frame of the proportion strip");
    m.addSeparator();
    m.addItem (3, "Remove the block     " + keys::signs (bindings, "surface.remove"));
    m.showMenuAsync (juce::PopupMenu::Options(), [safe = juce::Component::SafePointer<SurfacePage> (this), placementId, whole] (int picked)
    {
        if (safe == nullptr || picked == 0) return;
        auto& page = *safe;
        page.selected = placementId;
        if (picked == 1) page.duplicateSelected();
        else if (picked == 3) page.deleteSelected();
        else if (picked == 6) page.stripEdit ([&page, placementId] { page.surface.strip.shown = true; page.surface.frameBlock (placementId); });
        else if (picked == 7) page.stripEdit ([&page] { page.surface.frameSurface(); });
        else if (picked == 4 || picked == 5) page.edit ([&page, placementId, picked]
        {
            if (auto* block = page.surface.find (placementId))
            {
                if (picked == 4) block->gainDb = 0.0;
                else block->fadeIn = block->fadeOut = 0.0;
            }
        });
        else if (picked == 2) page.edit ([&page, placementId, whole]
        {
            if (auto* block = page.surface.find (placementId))
            {
                // The sound stays where it sounds: the block grows around it.
                const double startOfSound = block->start - block->offset;
                block->start = juce::jmax (0.0, startOfSound);
                block->offset = block->start - startOfSound;
                block->length = whole - block->offset;
            }
        });
    });
}

void SurfacePage::shelfDragged (const juce::String& snippetId, juce::Point<int> at, const juce::ModifierKeys& mods)
{
    // A sound held over the tracks shows where it would land: on the track under it, or on a new one below the last.
    ghostSnippet = snippetId;
    ghostTrack = -1;
    snapLine = -1.0;
    if (lanesArea().contains (at))
    {
        const int tracks = (int) surface.tracks.size();
        ghostTrack = at.y >= trackTop (tracks) ? tracks : trackIndexAt (at.y);
        double start = juce::jmax (0.0, msAt (at.x));
        if (snapping (mods))
        {
            const double length = soundLength (snippetId), reach = snapReach();
            const auto targets = snapTargets ({}, true);
            const auto lines = stripLines();      // stage 13a: a snippet dropped from the list catches on the strip as a dragged block does
            double atStart = -1.0, atEnd = -1.0;
            const double byStart = snapTo (start, targets, lines, reach, &atStart) - start;
            const double byEnd = snapTo (start + length, targets, lines, reach, &atEnd) - (start + length);
            if (atStart >= 0.0 && (atEnd < 0.0 || std::abs (byStart) <= std::abs (byEnd))) { start += byStart; snapLine = atStart; }
            else if (atEnd >= 0.0 && start + byEnd >= 0.0)                                  { start += byEnd; snapLine = atEnd; }
        }
        ghostMs = juce::jmax (0.0, start);
    }
    repaint();
}

void SurfacePage::shelfDropped (const juce::String& snippetId, juce::Point<int> at, const juce::ModifierKeys& mods)
{
    shelfDragged (snippetId, at, mods);
    const int track = ghostTrack;
    const double ms = ghostMs;
    ghostSnippet.clear();
    ghostTrack = -1;
    snapLine = -1.0;
    if (track >= 0)         // (one past the last track: addBlock makes the track)
        addBlock (snippetId, track < (int) surface.tracks.size() ? surface.tracks[(size_t) track].id : juce::String(), ms);
    repaint();
}

void SurfacePage::shelfPicked (const juce::String& snippetId)
{
    addBlock (snippetId, currentTrack, playhead);
}

void SurfacePage::deleteSelected()
{
    if (surface.find (selected) == nullptr) return;
    edit ([this] { surface.removePlacement (selected); selected.clear(); });
}

void SurfacePage::duplicateSelected()
{
    const auto* p = surface.find (selected);
    if (p == nullptr) return;
    const auto original = *p;
    edit ([&]
    {
        auto& copy = surface.addPlacement (original.snippetId, original.trackId, original.end(), original.length);
        const auto id = copy.id;
        copy = original;
        copy.id = id;
        copy.start = original.end();
        selected = id;
    });
}

juce::Rectangle<int> SurfacePage::blockBounds (const maket::Placement& p) const
{
    int index = surface.trackIndex (p.trackId);
    if (index < 0) return {};
    if (newTrackBelow && drag == Drag::move && p.id == selected) index = (int) surface.tracks.size();      // shown on the track it is about to make
    const int x0 = xOf (p.start), x1 = xOf (p.end());
    return { x0, trackTop (index) + 5, juce::jmax (3, x1 - x0), trackHeight - 11 };
}

const maket::Placement* SurfacePage::blockAt (juce::Point<int> at) const
{
    if (! lanesArea().contains (at)) return nullptr;
    // The edges and handles of the selected block can always be taken, also where another block lies over them.
    if (const auto* s = surface.find (selected))
    {
        const auto part = partAt (*s, at);
        if (part != Part::none && part != Part::body) return s;
    }
    // Otherwise: a block that begins later lies over one that begins earlier.
    const maket::Placement* found = nullptr;
    for (const auto& p : surface.placements)
        if (blockBounds (p).contains (at) && (found == nullptr || p.start >= found->start)) found = &p;
    return found;
}

SurfacePage::Part SurfacePage::partAt (const maket::Placement& p, juce::Point<int> at) const
{
    const auto b = blockBounds (p);
    if (! b.contains (at)) return Part::none;
    const bool roomy = b.getWidth() >= 44 && ! isNotes (p.snippetId);      // a narrow block has no handles (zoom in for them), nor has a block of notes
    if (roomy && gainTagBounds (p).contains (at)) return Part::gain;
    if (roomy && at.y < b.getY() + 14)
    {
        // The fade handles stand at the top, where each fade ends.
        const int inX = b.getX() + juce::roundToInt (p.fadeIn * pixelsPerMs), outX = b.getRight() - juce::roundToInt (p.fadeOut * pixelsPerMs);
        const int toIn = std::abs (at.x - inX), toOut = std::abs (at.x - outX);
        if (toIn <= 9 || toOut <= 9) return toIn <= toOut ? Part::fadeIn : Part::fadeOut;
    }
    const int edge = juce::jmin (7, b.getWidth() / 3);
    return at.x < b.getX() + edge ? Part::start : at.x >= b.getRight() - edge ? Part::end : Part::body;
}

juce::Rectangle<int> SurfacePage::gainTagBounds (const maket::Placement& p) const
{
    const auto b = blockBounds (p);
    return { b.getX() + 4, b.getBottom() - 19, 58, 15 };
}

void SurfacePage::setHovered (const juce::String& placementId)
{
    if (hovered == placementId) return;
    for (const auto& id : { hovered, placementId })
        if (const auto* p = surface.find (id)) repaint (blockBounds (*p).expanded (6));
    hovered = placementId;
}

std::vector<double> SurfacePage::snapTargets (const juce::String& exceptPlacement, bool withPlayhead) const
{
    std::vector<double> targets { 0.0 };
    if (withPlayhead) targets.push_back (playhead);
    if (loopEnd > loopStart) { targets.push_back (loopStart); targets.push_back (loopEnd); }
    for (const auto& p : surface.placements)
        if (p.id != exceptPlacement) { targets.push_back (p.start); targets.push_back (p.end()); }
    // Stage 13a: the ends of the strip's frame and its marks hold as strongly as the blocks do.
    if (surface.strip.shown && surface.strip.snap)
    {
        const auto f = surface.frame();
        if (f.isValid())
        {
            // (not those of a frame that is the block being moved: they move with it)
            if (f.key != exceptPlacement || exceptPlacement.isEmpty())
            {
                targets.push_back (f.start);
                targets.push_back (f.end());
                for (const auto* m : surface.marksShown()) if (m->id != dragMark) targets.push_back (f.at (m->position));
            }
        }
    }
    return targets;
}

std::vector<double> SurfacePage::stripLines() const
{
    std::vector<double> lines;
    if (! (surface.strip.shown && surface.strip.snap)) return lines;
    const auto f = surface.frame();
    if (! f.isValid()) return lines;
    for (const auto& k : stripTicks()) lines.push_back (f.at (k.position));
    return lines;
}

double SurfacePage::snapTo (double ms, const std::vector<double>& targets, const std::vector<double>& lines, double reach, double* caught) const
{
    double at = -1.0;
    double result = maket::snapTime (ms, targets, reach, &at);
    if (at < 0.0 && ! lines.empty()) result = maket::snapTime (ms, lines, reach * 0.75, &at);
    if (caught != nullptr) *caught = at;
    return result;
}

//==============================================================================
// Play

void SurfacePage::playPrescheduled()
{
    if (isPlaying()) return;
    still = true;
    playOrStop();
    still = isPlaying() && still;
}

void SurfacePage::playOrStop()
{
    if (isPlaying()) { stopPlaying(); return; }
    if (! project.isOpen()) return;
    endGesture();
    if (onWillPlay) onWillPlay();

    const auto trouble = turnAudioOn ? turnAudioOn() : juce::String();
    if (trouble.isNotEmpty()) { setNotice (trouble, true); return; }
    notice.clear();
    noticeIsProblem = false;

    rebuild();
    // The play's times fall on whole samples of the project's rate, so that the sound (which counts samples) and the
    // notes (which go by the clock) go round a loop of exactly the same length.
    const double perSample = 1000.0 / project.getSampleRate();
    const auto onSample = [perSample] (double ms) { return std::round (ms / perSample) * perSample; };
    const double loopFrom = onSample (loopStart), loopTo = onSample (loopEnd);
    const bool round = loopOn && loopTo - loopFrom >= maket::Transport::shortestLoop;
    double from = onSample (playhead);
    if (round && from >= loopTo) from = loopFrom;                               // past the loop: from the loop's start
    else if (! round && from >= surface.length() - 1.0) from = 0.0;
    playhead = playedFrom = from;

    // The note blocks, as one roll on the transport (stage 3e).
    bool notesPlay = false;
    const auto blocks = noteBlocks();
    if (! blocks.empty())
    {
        const auto made = maket::rollOfNoteBlocks (blocks, project.getVoices(), project.instrumentLevels(), project.voicesByPitch(), project.midiDestinations());
        if (! made.withoutPort.isEmpty())           // stage 8d
            setNotice ("Silent. No port or plugin yet: " + made.withoutPort.joinIntoString (", ") + "  (Utilities > Instruments)", true);
        else if (made.midiNotes > 0 && midiPortProblem)
        {
            juce::StringArray closed;
            for (const auto& entry : project.midiDestinations())
                if (! maket::midi::isPluginPort (entry.second.port) && midiPortProblem (entry.second.port).isNotEmpty()) closed.addIfNotAlreadyThere (entry.second.port);
            if (! closed.isEmpty()) setNotice ("Silent. MIDI port not open: " + closed.joinIntoString (", ") + "  (Utilities > Instruments)", true);
        }
        if (! made.unknownVoices.isEmpty())
            setNotice (juce::String::fromUTF8 ("Not in the project's list of instruments on conTimbre, so silent: ") + made.unknownVoices.joinIntoString (", ")
                       + juce::String::fromUTF8 ("  (File > Instruments\xe2\x80\xa6)"), true);
        // Stage 7e: the ePlayer of the project.
        if (project.hasPlayerAddress()) scheduler.setPlayer (project.getPlayerHost(), project.getPlayerPort());
        else scheduler.setPlayer (settings.get ("ePlayerHost"), settings.getInt ("ePlayerPort"));
        synth.setStandardPitch (project.getStandardPitch());
        synth.setLevel (settings.getDouble ("synthLevel"));
        synth.setEnvelope (settings.getDouble ("synthAttack"), settings.getDouble ("synthRelease"));
        if (auto* fonts = synth.soundfonts()) fonts->setLevel (settings.getDouble ("soundfontLevel"));
        transport.setRoll (made.roll);
        transport.setEngines (made.engines);
        transport.setSynthOffset (settings.getDouble ("synthOffset"));
        transport.setGainStep (settings.getDouble ("gainStep"));
        transport.setLoop (loopFrom, loopTo);
        transport.setLoopOn (round);
        juce::String nothing;
        notesPlay = transport.play (from, project.getStandardPitch(), nothing);    // (false when no note lies ahead: the sound then plays alone)
    }
    // The sound begins for the moment the notes begin: the ePlayer's commands are due at the transport's moment and are
    // heard the ePlayer's delay later (the setting "synth timing"), as the synth's notes are.
    if (notesPlay) engine.playAt (from, transport.clockStartOfPlay() + settings.getDouble ("synthOffset"), round, loopFrom, loopTo);
    else           engine.play (from, round, loopFrom, loopTo);
    playing = true;
    startTimerHz (still ? 4 : 30);      // without a moving playhead the timer only looks whether the play has ended
    updateBar();
}

void SurfacePage::stopPlaying()
{
    if (! playing) return;
    transport.stop();
    engine.stop();
    playing = false;
    still = false;
    playhead = playedFrom;              // back to where the play began, as in the roll
    stopTimer();
    updateBar();
    repaint();
}

void SurfacePage::toggleLoop()
{
    loopOn = ! loopOn;
    if (loopOn && loopEnd <= loopStart) setNotice ("No loop is set: drag in the ruler with " + keys::mouseSigns (bindings, "mouse.ruler.loop") + " held.");
    else if (isPlaying())               setNotice ("The loop takes effect at the next play.");
    updateBar();
}

void SurfacePage::toStart()
{
    if (isPlaying()) return;
    playhead = 0.0;
    scrollMs = 0.0;
    viewChanged();
}

void SurfacePage::audioChanged (bool isOn)
{
    if (isOn || ! playing) return;
    transport.stop();
    engine.halt();
    playing = false;
    still = false;
    playhead = playedFrom;
    stopTimer();
    updateBar();
}

void SurfacePage::timerCallback()
{
    if (! playing) { stopTimer(); return; }
    transport.service();                // hands the next rounds of a loop to the send thread
    if (! engine.isPlaying())
    {
        // It came to the end of the last block.
        transport.stop();
        playing = false;
        still = false;
        stopTimer();
        playhead = playedFrom;
        updateBar();
        return;
    }
    if (still) return;                  // no moving playhead: nothing to draw
    const double before = playhead;
    playhead = engine.positionMs();
    const double visible = lanesArea().getWidth() / pixelsPerMs;
    if (playhead < scrollMs || playhead > scrollMs + visible)
    {
        scrollMs = juce::jmax (0.0, playhead - visible * 0.05);        // turn the page
        viewChanged();
    }
    else repaintPlayhead (before, playhead);
}

void SurfacePage::repaintPlayhead (double before, double after)
{
    // Only the strip of the playhead is drawn again, with the time that rides on it: see PlayheadFlag.h.
    const auto ruler = rulerArea(), lanes = lanesArea();
    for (double ms : { before, after })
        repaint (xOf (ms) - playheadflag::reach, ruler.getY(), 2 * playheadflag::reach, lanes.getBottom() - ruler.getY());
}

void SurfacePage::updateBar()
{
    const bool open = project.isOpen();
    playButton.setEnabled (open && ! playing);
    stillButton.setEnabled (open && ! playing);
    stopButton.setEnabled (playing);
    loopButton.setEnabled (open);
    loopButton.setToggleState (loopOn, juce::dontSendNotification);
    addTrackButton.setEnabled (open);
    addSoundButton.setEnabled (open);
    snapButton.setEnabled (open);
    snapButton.setToggleState (snapOn, juce::dontSendNotification);
    stripButton.setEnabled (open);
    stripButton.setToggleState (open && surface.strip.shown, juce::dontSendNotification);
    for (auto* b : { &zoomOutButton, &zoomInButton, &fitButton }) b->setEnabled (open);
    repaint();
    if (playing != wasPlaying)
    {
        wasPlaying = playing;
        if (onChanged) onChanged();
    }
}

//==============================================================================
// The view

juce::Rectangle<int> SurfacePage::rulerArea() const
{
    return workArea().withTrimmedTop (2 * rowHeight).removeFromTop (rulerHeight).withTrimmedLeft (headerWidth).withTrimmedRight (barThickness);
}

juce::Rectangle<int> SurfacePage::lanesArea() const
{
    const int strip = project.isOpen() && surface.strip.shown ? stripHeight : 0;
    return workArea().withTrimmedTop (2 * rowHeight + rulerHeight + strip).withTrimmedBottom (barThickness).withTrimmedLeft (headerWidth).withTrimmedRight (barThickness);
}

juce::Rectangle<int> SurfacePage::stripArea() const
{
    if (! (project.isOpen() && surface.strip.shown)) return {};
    return workArea().withTrimmedTop (2 * rowHeight + rulerHeight).removeFromTop (stripHeight).withTrimmedLeft (headerWidth).withTrimmedRight (barThickness);
}

juce::Rectangle<int> SurfacePage::stripLabelArea() const
{
    if (! (project.isOpen() && surface.strip.shown)) return {};
    return workArea().withTrimmedTop (2 * rowHeight + rulerHeight).removeFromTop (stripHeight).removeFromLeft (headerWidth - 1);
}

double SurfacePage::msAt (int x) const        { return scrollMs + (x - lanesArea().getX()) / pixelsPerMs; }
int SurfacePage::xOf (double ms) const        { return lanesArea().getX() + juce::roundToInt ((ms - scrollMs) * pixelsPerMs); }
int SurfacePage::trackTop (int index) const   { return lanesArea().getY() + index * trackHeight - scrollY; }

int SurfacePage::rowsToShow() const
{
    return (int) surface.tracks.size() + (drag == Drag::move && gestureOpen ? 1 : 0);
}

int SurfacePage::trackIndexAt (int y) const
{
    const int index = (int) std::floor ((y - lanesArea().getY() + scrollY) / (double) trackHeight);
    return index >= 0 && index < (int) surface.tracks.size() ? index : -1;
}

void SurfacePage::viewChanged()
{
    const auto lanes = lanesArea();
    const double visible = lanes.getWidth() / pixelsPerMs;
    // (Stage 13a) A surface with a set length shows all of it, also past its last block.
    const double length = juce::jmax (surface.length(), surface.strip.surfaceLength);
    scrollMs = juce::jlimit (0.0, juce::jmax (0.0, length - visible * 0.5), scrollMs);
    scrollBar.setRangeLimits (0.0, juce::jmax (length + visible * 0.5, scrollMs + visible), juce::dontSendNotification);
    scrollBar.setCurrentRange (scrollMs, visible, juce::dontSendNotification);

    const int all = rowsToShow() * trackHeight;
    scrollY = juce::jlimit (0, juce::jmax (0, all - lanes.getHeight()), scrollY);
    downBar.setVisible (all > lanes.getHeight());
    downBar.setRangeLimits (0.0, (double) juce::jmax (all, lanes.getHeight()), juce::dontSendNotification);
    downBar.setCurrentRange ((double) scrollY, (double) lanes.getHeight(), juce::dontSendNotification);

    for (int i = 0; i < headers.size(); ++i) headers[i]->setBounds (0, i * trackHeight - scrollY, headerWidth, trackHeight);
    repaint();
}

void SurfacePage::scrollBarMoved (juce::ScrollBar* bar, double newRangeStart)
{
    if (bar == &scrollBar) scrollMs = newRangeStart;
    else                   scrollY = juce::roundToInt (newRangeStart);
    viewChanged();
}

void SurfacePage::zoomAround (double factor, double anchorMs)
{
    const double before = (anchorMs - scrollMs) * pixelsPerMs;
    // From half an hour across the view down to a pixel for every sample at 48 kHz.
    const double least = juce::jmax (1, lanesArea().getWidth()) / 1800000.0, most = 48.0;
    pixelsPerMs = juce::jlimit (least, most, pixelsPerMs * factor);
    scrollMs = anchorMs - before / pixelsPerMs;
    viewChanged();
}

void SurfacePage::zoomAcross (int direction)
{
    const double middle = scrollMs + lanesArea().getWidth() / pixelsPerMs * 0.5;
    const double playheadX = (playhead - scrollMs) * pixelsPerMs;
    const bool playheadShows = playheadX >= 0.0 && playheadX <= lanesArea().getWidth();
    zoomAround (direction > 0 ? 1.5 : 1.0 / 1.5, playheadShows ? playhead : middle);
}

void SurfacePage::zoomToFit()
{
    const int width = lanesArea().getWidth();
    if (width <= 0) return;
    // The whole surface with some air after it; an empty surface shows half a minute.
    pixelsPerMs = (width - 24) / juce::jmax (30000.0, juce::jmax (surface.length(), surface.strip.surfaceLength) * 1.08);
    scrollMs = 0.0;
    viewChanged();
}

void SurfacePage::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (keys::mouseIs (bindings, "mouse.wheel.zoom", e.mods)) { zoomAround (std::pow (1.5, wheel.deltaY * 4.0), msAt (e.x)); return; }
    const bool tracksOverflow = (int) surface.tracks.size() * trackHeight > lanesArea().getHeight();
    if (std::abs (wheel.deltaX) > std::abs (wheel.deltaY) || e.mods.isShiftDown() || ! tracksOverflow)
    {
        const double delta = std::abs (wheel.deltaX) > std::abs (wheel.deltaY) ? wheel.deltaX : wheel.deltaY;
        scrollMs -= delta * 400.0 / pixelsPerMs;
    }
    else scrollY -= juce::roundToInt (wheel.deltaY * 300.0f);
    viewChanged();
}

void SurfacePage::mouseMagnify (const juce::MouseEvent& e, float scale)     { zoomAround (scale, msAt (e.x)); }

//==============================================================================
// Stage 13a: the proportion strip

namespace
{
    const juce::Colour seriesColour (0xff14806f), markColour (0xffb4501f);

    // The geometric series the strip's menu offers (as Projet's).
    struct GeometricPreset { const char* factor; const char* until; const char* label; };
    const GeometricPreset geometricPresets[] = {
        { "2", "16", "\xc3\x97 2, up to 16 (1, 2, 4, 8 of 16)" },
        { "2", "32", "\xc3\x97 2, up to 32" },
        { "2", "64", "\xc3\x97 2, up to 64" },
        { "2", "128", "\xc3\x97 2, up to 128" },
        { "3", "81", "\xc3\x97 3, up to 81 (1, 3, 9, 27 of 81)" },
        { "1.5", "16", "\xc3\x97 1.5, up to 16" },
        { "phi", "phi^5", "\xc3\x97 \xcf\x86, up to \xcf\x86\xe2\x81\xb5" },
        { "phi", "phi^8", "\xc3\x97 \xcf\x86, up to \xcf\x86\xe2\x81\xb8" },
    };
    constexpr int numGeometricPresets = (int) (sizeof (geometricPresets) / sizeof (geometricPresets[0]));
}

const std::vector<maket::proportion::Tick>& SurfacePage::stripTicks() const
{
    const auto f = surface.frame();
    const double width = f.length * pixelsPerMs;
    if (tickCacheVersion != stripVersion || std::abs (tickCacheWidth - width) > 1.0e-9)
    {
        tickCache = f.isValid() ? maket::proportion::ticks (surface.strip.denominators, surface.strip.series, width, surface.strip.finer)
                                : std::vector<maket::proportion::Tick>();
        tickCacheVersion = stripVersion;
        tickCacheWidth = width;
    }
    return tickCache;
}

juce::String SurfacePage::frameName (const maket::ProportionFrame& f) const
{
    if (f.key == "surface") return "the surface";
    if (f.key == "span") return "the span";
    if (const auto* block = surface.find (f.key))
        if (const auto* info = project.find (block->snippetId)) return juce::String::fromUTF8 ("\xe2\x80\x9c") + info->name + juce::String::fromUTF8 ("\xe2\x80\x9d");
    return "the block";
}

juce::String SurfacePage::readoutFor (const juce::String& edge, double ms) const
{
    const auto f = surface.frame();
    if (! f.isValid()) return edge + "  " + preciseTime (ms);
    return maket::proportion::readout (edge, f.proportionOf (ms), frameName (f), preciseTime (ms), surface.strip.denominators);
}

const maket::ProportionMark* SurfacePage::markAt (juce::Point<int> at) const
{
    const auto strip = stripArea();
    if (! strip.contains (at)) return nullptr;
    const auto f = surface.frame();
    if (! f.isValid()) return nullptr;
    const maket::ProportionMark* best = nullptr;
    int nearest = 6;
    for (const auto* m : surface.marksShown())
    {
        const int distance = std::abs (at.x - xOf (f.at (m->position)));
        if (distance < nearest) { nearest = distance; best = m; }
    }
    return best;
}

void SurfacePage::stripTouched()
{
    gestureChanged = true;
    ++stripVersion;
    repaint();
}

void SurfacePage::stripEdit (const std::function<void()>& change)
{
    endGesture();
    beginGesture();
    const bool wasShown = surface.strip.shown;
    change();
    stripTouched();
    if (wasShown != surface.strip.shown) resized();
    endGesture();
}

void SurfacePage::toggleStrip()
{
    if (! project.isOpen()) return;
    stripEdit ([this] { surface.strip.shown = ! surface.strip.shown; });
}

void SurfacePage::markAtPlayhead()
{
    if (! project.isOpen()) return;
    const auto f = surface.frame();
    const double at = f.proportionOf (playhead);
    if (! f.isValid() || at < 0.0 || at > 1.0)
    {
        setNotice ("The playhead lies outside " + frameName (f) + ", which the strip measures: a mark lies inside its frame.", true);
        return;
    }
    if (! surface.strip.shown) stripEdit ([this] { surface.strip.shown = true; });
    newMarkAt (at);
}

void SurfacePage::ask (const juce::String& title, const juce::String& message, const juce::StringPairArray& fields,
                       std::function<juce::String (const juce::StringArray& typed)> take)
{
    auto* w = new juce::AlertWindow (title, message, juce::MessageBoxIconType::NoIcon);
    const auto labels = fields.getAllKeys();
    for (int i = 0; i < labels.size(); ++i) w->addTextEditor ("f" + juce::String (i), fields[labels[i]], labels[i]);
    w->addButton ("Take over", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<SurfacePage> safe (this);
    juce::Component::SafePointer<juce::AlertWindow> window (w);
    const int count = labels.size();
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, window, count, take] (int result)
    {
        if (result != 1 || safe == nullptr || window == nullptr) return;
        juce::StringArray typed;
        for (int i = 0; i < count; ++i) typed.add (window->getTextEditorContents ("f" + juce::String (i)));
        const auto problem = take (typed);
        if (problem.isNotEmpty()) safe->setNotice (problem, true);
    }), true);
    if (auto* field = w->getTextEditor ("f0")) { field->grabKeyboardFocus(); field->selectAll(); }      // ready to type over
}

void SurfacePage::newMarkAt (double position)
{
    const auto f = surface.frame();
    juce::StringPairArray fields;
    fields.set ("Name", surface.freeMarkName ("m"));
    ask ("New mark", "At " + maket::proportion::describe (position, surface.strip.denominators) + " of " + frameName (f)
                     + " (" + preciseTime (f.at (position)) + "). It follows its frame.",
         fields, [this, position] (const juce::StringArray& typed) -> juce::String
    {
        juce::String problem;
        stripEdit ([&]
        {
            if (surface.addMark (typed[0], position) == nullptr)
                problem = "No mark was made: a mark's name begins with a letter, has letters, digits and _ only, and is not yet a mark of this frame "
                          "(phi, golden, pi, sqrt and of are taken).";
        });
        if (problem.isEmpty()) setNotice ("mark " + (typed[0].trim().isEmpty() ? juce::String ("made") : typed[0].trim()) + " at "
                                          + maket::proportion::describe (position, surface.strip.denominators) + " of " + frameName (surface.frame()));
        return problem;
    });
}

void SurfacePage::showMarkMenu (const juce::String& markId)
{
    const auto* mark = surface.findMark (markId);
    if (mark == nullptr) return;
    const auto f = surface.frame();
    const auto name = mark->name, expression = mark->expression;
    juce::PopupMenu m;
    m.addSectionHeader (name + " = " + maket::proportion::describe (mark->position, surface.strip.denominators) + " of " + frameName (f)
                        + "   " + preciseTime (f.at (mark->position)));
    m.addItem (1, "Rename...");
    m.addItem (2, "Type its proportion...");
    m.addItem (3, "Move it to the playhead", f.isValid() && f.proportionOf (playhead) >= 0.0 && f.proportionOf (playhead) <= 1.0);
    m.addItem (4, "Put the playhead on it", ! isPlaying());
    m.addSeparator();
    m.addItem (5, "Remove the mark");
    m.showMenuAsync (juce::PopupMenu::Options(), [safe = juce::Component::SafePointer<SurfacePage> (this), markId, name, expression] (int picked)
    {
        if (safe == nullptr || picked == 0) return;
        auto& page = *safe;
        if (picked == 1)
        {
            juce::StringPairArray fields;
            fields.set ("Name", name);
            page.ask ("Rename the mark " + name, "Marks that name it in their proportion follow the new name.", fields,
                      [safe, markId] (const juce::StringArray& typed) -> juce::String
            {
                if (safe == nullptr) return {};
                juce::String problem;
                safe->stripEdit ([&] { const auto r = safe->surface.renameMark (markId, typed[0]); if (r.failed()) problem = r.getErrorMessage(); });
                return problem;
            });
        }
        else if (picked == 2)
        {
            juce::StringPairArray fields;
            fields.set ("Proportion", expression);
            page.ask ("The proportion of " + name,
                      juce::String::fromUTF8 ("Of its frame, from 0 to 1: 3/11, 0.2727, 27.3%, 3:8, golden, 1/phi, 2/3 of 3/4, or with another mark of this frame: a1 + 1/12."),
                      fields, [safe, markId] (const juce::StringArray& typed) -> juce::String
            {
                if (safe == nullptr) return {};
                juce::String problem;
                safe->stripEdit ([&] { const auto r = safe->surface.setMark (markId, typed[0]); if (r.failed()) problem = r.getErrorMessage(); });
                return problem;
            });
        }
        else if (picked == 3) page.stripEdit ([&page, markId] { page.surface.moveMark (markId, page.surface.frame().proportionOf (page.playhead)); });
        else if (picked == 4)
        {
            if (const auto* k = page.surface.findMark (markId)) { page.playhead = page.surface.frame().at (k->position); page.repaint(); }
        }
        else if (picked == 5) page.stripEdit ([&page, markId] { page.surface.removeMark (markId); });
    });
}

void SurfacePage::showStripMenu()
{
    if (! project.isOpen()) return;
    namespace prop = maket::proportion;
    const auto& strip = surface.strip;
    const auto f = surface.frame();
    const auto series = strip.series;
    const auto& dens = strip.denominators;

    juce::PopupMenu frame;
    frame.addItem (10, "The whole surface (" + preciseTime (surface.wholeLength()) + (strip.surfaceLength > 0.0 ? ", set" : ", as far as the blocks reach") + ")", true, f.key == "surface");
    const bool spanThere = strip.spanEnd - strip.spanStart >= maket::Surface::shortestBlock;
    frame.addItem (11, spanThere ? "The span (" + preciseTime (strip.spanStart) + juce::String::fromUTF8 (" \xe2\x80\x93 ") + preciseTime (strip.spanEnd) + ")"
                                 : juce::String ("A span: drag on the strip"), spanThere, f.key == "span");
    if (const auto* block = surface.find (selected))
    {
        const auto* info = project.find (block->snippetId);
        frame.addItem (12, "The selected block" + (info != nullptr ? ": " + info->name : juce::String()), true, f.key == block->id);
    }
    else if (f.key != "surface" && f.key != "span") frame.addItem (12, "The block " + frameName (f), true, true);
    else frame.addItem (12, "A block (select one first)", false);

    juce::PopupMenu divisions;
    for (int d = 2; d <= 20; ++d) divisions.addItem (200 + d, "1/" + juce::String (d), true, prop::indexOf (dens, (double) d) >= 0);
    divisions.addSeparator();
    bool anyOwn = false;
    for (auto d : dens)
        if (std::abs (d - std::round (d)) > 1.0e-9 || d > 20.0)
        {
            if (! anyOwn) divisions.addSectionHeader ("Your own (click to remove)");
            anyOwn = true;
            divisions.addItem (400 + prop::indexOf (dens, d), "1/" + prop::formatNumber (d), true, true);
        }
    divisions.addItem (20, "Add your own denominator (for example 7.5)...");
    divisions.addSeparator();
    divisions.addItem (21, "Halves to sixths, and eighths");
    divisions.addItem (22, "Up to twelfths");
    divisions.addItem (23, "Every denominator up to 20");
    divisions.addItem (24, "Prime denominators up to 19");
    divisions.addItem (25, "None");

    const int golden = prop::seriesPart (series, "golden").getIntValue();
    const int fib = prop::seriesPart (series, "fibonacci").getIntValue();
    const int harmonic = prop::seriesPart (series, "harmonic").getIntValue();
    const int primes = prop::seriesPart (series, "primes").getIntValue();
    const auto geometric = prop::seriesPart (series, "geometric");
    const auto geometricTo = prop::seriesPart (series, "geometric.to");
    const auto geometricFrom = prop::seriesPart (series, "geometric.from");
    const auto ownSeries = prop::seriesPart (series, "custom");
    juce::PopupMenu seriesMenu;
    auto direction = [&] (juce::PopupMenu& into, const juce::String& key, int base, bool on)
    {
        const auto dir = prop::seriesPart (series, key + ".dir");
        juce::PopupMenu d;
        d.addItem (base, "From the start", true, dir != "reversed" && dir != "both");
        d.addItem (base + 1, "From the end (reversed)", true, dir == "reversed");
        d.addItem (base + 2, "Both", true, dir == "both");
        into.addSeparator();
        into.addSubMenu ("Direction", d, on);
    };
    auto title = [] (const juce::String& name, const juce::String& chosenPart) { return chosenPart.isEmpty() ? name : name + ": " + chosenPart; };

    juce::PopupMenu goldenMenu;
    goldenMenu.addItem (500, "Off", true, golden == 0);
    for (int level = 1; level <= 3; ++level)
        goldenMenu.addItem (500 + level, juce::String (level) + (level == 1 ? " level (0.382, 0.618)" : " levels"), true, golden == level);
    seriesMenu.addSubMenu (title ("Golden section", golden > 0 ? juce::String (golden) + (golden == 1 ? " level" : " levels") : juce::String()), goldenMenu, true, juce::Image(), golden > 0);

    juce::PopupMenu fibMenu;
    fibMenu.addItem (510, "Off", true, fib == 0);
    for (int n : { 5, 8, 13, 21, 34, 55 }) fibMenu.addItem (510 + n, "Parts of " + juce::String (n), true, fib == n);
    direction (fibMenu, "fibonacci", 700, fib > 0);
    seriesMenu.addSubMenu (title ("Fibonacci", fib > 0 ? "parts of " + juce::String (fib) : juce::String()), fibMenu, true, juce::Image(), fib > 0);

    juce::PopupMenu harmonicMenu;
    harmonicMenu.addItem (600, "Off", true, harmonic == 0);
    for (int n : { 4, 6, 8, 12, 16, 24, 32, 64 }) harmonicMenu.addItem (600 + n, "Up to 1/" + juce::String (n), true, harmonic == n);
    direction (harmonicMenu, "harmonic", 710, harmonic > 0);
    seriesMenu.addSubMenu (title ("Harmonic (1/2, 1/3 ...)", harmonic > 0 ? "up to 1/" + juce::String (harmonic) : juce::String()), harmonicMenu, true, juce::Image(), harmonic > 0);

    juce::PopupMenu primesMenu;
    primesMenu.addItem (1100, "Off", true, primes == 0);
    bool listed = primes == 0;
    for (int n : { 7, 11, 13, 17, 19, 23, 29, 31, 37, 43, 53 })
    {
        primesMenu.addItem (1100 + n, "Up to " + juce::String (n) + " (in " + juce::String (n) + " parts)", true, primes == n);
        listed = listed || primes == n;
    }
    if (! listed) primesMenu.addItem (1100 + juce::jlimit (0, 199, primes), "Up to " + juce::String (primes) + " (in " + juce::String (primes) + " parts)", true, true);
    primesMenu.addItem (30, "Another value...");
    direction (primesMenu, "primes", 720, primes > 0);
    seriesMenu.addSubMenu (title ("Primes (2, 3, 5, 7 ...)", primes > 0 ? "up to " + juce::String (primes) : juce::String()), primesMenu, true, juce::Image(), primes > 0);

    juce::PopupMenu geometricMenu;
    geometricMenu.addItem (1300, "Off", true, geometric.isEmpty());
    listed = geometric.isEmpty();
    for (int i = 0; i < numGeometricPresets; ++i)
    {
        const auto& g = geometricPresets[i];
        const bool on = geometric == g.factor && geometricTo == g.until && (geometricFrom.isEmpty() || geometricFrom == "1");
        geometricMenu.addItem (1301 + i, juce::String::fromUTF8 (g.label), true, on);
        listed = listed || on;
    }
    const auto own = juce::String::fromUTF8 ("\xc3\x97 ") + geometric + ", up to " + (geometricTo.isEmpty() ? juce::String ("64") : geometricTo)
                     + (geometricFrom.isEmpty() ? juce::String() : ", from " + geometricFrom);
    if (! listed) geometricMenu.addItem (31, "Yours: " + own, true, true);
    geometricMenu.addItem (31, "Your own start, factor and end...");
    direction (geometricMenu, "geometric", 730, geometric.isNotEmpty());
    seriesMenu.addSubMenu (title ("Geometric (1, then times a factor)", geometric.isNotEmpty() ? own : juce::String()), geometricMenu, true, juce::Image(), geometric.isNotEmpty());

    juce::PopupMenu ownMenu;
    ownMenu.addItem (32, ownSeries.isNotEmpty() ? "Change it (" + ownSeries + ")..." : juce::String ("Type it..."));
    ownMenu.addItem (33, "Off", ownSeries.isNotEmpty());
    direction (ownMenu, "custom", 740, ownSeries.isNotEmpty());
    seriesMenu.addSubMenu (title ("Your own", ownSeries), ownMenu, true, juce::Image(), ownSeries.isNotEmpty());
    seriesMenu.addSeparator();
    seriesMenu.addItem (34, "All series off", series.isNotEmpty());

    juce::PopupMenu m;
    m.addSectionHeader ("Proportion strip");
    m.addSubMenu ("Frame: " + frameName (f), frame);
    m.addItem (13, "Set the length of the surface...");
    m.addItem (14, "The surface as long as its blocks reach", strip.surfaceLength > 0.0);
    m.addItem (15, "Remove the span", spanThere);
    m.addSeparator();
    m.addSubMenu ("Divisions", divisions);
    m.addItem (16, "Finer divisions appear as you zoom in", true, strip.finer);
    m.addSubMenu ("Series", seriesMenu);
    m.addItem (17, "Blocks, marks and the playhead catch on the strip", true, strip.snap);
    m.addSeparator();
    m.addItem (18, "New mark at the playhead");
    m.addItem (19, "Split the frame by a ratio into marks...", f.isValid());
    m.addItem (26, "Remove the marks of this frame", ! surface.marksShown().empty());
    m.addSeparator();
    m.addItem (27, "Hide the strip");

    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (stripLabelArea())),
                     [safe = juce::Component::SafePointer<SurfacePage> (this)] (int r)
    {
        if (safe == nullptr || r == 0) return;
        auto& page = *safe;
        auto& s = page.surface;
        namespace pr = maket::proportion;
        const auto setSeries = [&page] (const juce::String& key, const juce::String& value)
        {
            page.stripEdit ([&] { page.surface.strip.series = pr::withSeriesPart (page.surface.strip.series, key, value); });
        };
        const auto number = [] (int v) { return v > 0 ? juce::String (v) : juce::String(); };

        if (r == 10) page.stripEdit ([&] { s.frameSurface(); });
        else if (r == 11) page.stripEdit ([&] { s.strip.frame = "span"; });
        else if (r == 12) { if (s.find (page.selected) != nullptr) page.stripEdit ([&] { s.frameBlock (page.selected); }); }
        else if (r == 13)
        {
            juce::StringPairArray fields;
            fields.set ("Length", s.strip.surfaceLength > 0.0 ? preciseTime (s.strip.surfaceLength) : juce::String());
            page.ask ("The length of the surface", "As minutes and seconds (12'00\", 12:00, 1'05.455\") or as seconds (65.455). "
                      "Left empty, the surface is as long as its blocks reach. The proportion strip measures this length when its frame is the whole surface.",
                      fields, [safe] (const juce::StringArray& typed) -> juce::String
            {
                if (safe == nullptr) return {};
                const auto text = typed[0].trim();
                const double ms = text.isEmpty() ? 0.0 : maket::timeFromText (text);
                if (ms < 0.0 || (text.isNotEmpty() && ms < maket::Surface::shortestBlock)) return "That is not a length: type 12'00\", 12:00 or a number of seconds.";
                safe->stripEdit ([&] { safe->surface.strip.surfaceLength = ms; });
                return {};
            });
        }
        else if (r == 14) page.stripEdit ([&] { s.strip.surfaceLength = 0.0; });
        else if (r == 15) page.stripEdit ([&] { s.strip.spanStart = s.strip.spanEnd = 0.0; if (s.strip.frame == "span") s.frameSurface(); });
        else if (r == 16) page.stripEdit ([&] { s.strip.finer = ! s.strip.finer; });
        else if (r == 17) page.stripEdit ([&] { s.strip.snap = ! s.strip.snap; });
        else if (r == 18) page.markAtPlayhead();
        else if (r == 19)
        {
            juce::StringPairArray fields;
            fields.set ("Ratio", "2:3:5:8");
            fields.set ("Names begin with", "r");
            page.ask ("Split the frame by a ratio into marks", "The parts, with colons between them: 2:3:5:8 gives marks at 1/9, 5/18 and 5/9; 1:1:1 at 1/3 and 2/3.",
                      fields, [safe] (const juce::StringArray& typed) -> juce::String
            {
                if (safe == nullptr) return {};
                int made = 0;
                safe->stripEdit ([&] { made = safe->surface.splitIntoMarks (typed[0], typed[1]); });
                if (made == 0) return "That is not a ratio: type parts with colons between them, as 2:3:5:8.";
                safe->setNotice (juce::String (made) + (made == 1 ? " mark made" : " marks made") + " in " + safe->frameName (safe->surface.frame()));
                return {};
            });
        }
        else if (r == 20)
        {
            juce::StringPairArray fields;
            fields.set ("Denominator", "7.5");
            page.ask ("Your own denominator", "A number above 1, also with decimals: 7.5 gives seven whole parts and a half part at the end.",
                      fields, [safe] (const juce::StringArray& typed) -> juce::String
            {
                if (safe == nullptr) return {};
                const auto value = pr::parse (typed[0]);
                if (! value.ok) return value.error;
                if (value.value <= 1.0 || value.value > 1000.0) return "A denominator lies above 1, and at most at 1000.";
                safe->stripEdit ([&]
                {
                    auto& list = safe->surface.strip.denominators;
                    if (pr::indexOf (list, value.value) < 0) list.add (value.value);
                    std::sort (list.begin(), list.end());
                });
                return {};
            });
        }
        else if (r >= 21 && r <= 25) page.stripEdit ([&]
        {
            auto& list = s.strip.denominators;
            list.clear();
            if (r == 21) for (double d : { 2.0, 3.0, 4.0, 5.0, 6.0, 8.0 }) list.add (d);
            if (r == 22) list = pr::denominatorsUpTo (12);
            if (r == 23) list = pr::denominatorsUpTo (20);
            if (r == 24) for (double d : { 2.0, 3.0, 5.0, 7.0, 11.0, 13.0, 17.0, 19.0 }) list.add (d);
        });
        else if (r == 26) page.stripEdit ([&]
        {
            const auto key = s.frame().key;
            auto& marks = s.strip.marks;
            marks.erase (std::remove_if (marks.begin(), marks.end(), [&] (const maket::ProportionMark& k) { return k.frame == key; }), marks.end());
        });
        else if (r == 27) page.toggleStrip();
        else if (r == 30)
        {
            juce::StringPairArray fields;
            fields.set ("In how many parts", number (pr::seriesPart (s.strip.series, "primes").getIntValue()));
            page.ask ("Primes", "The frame in N parts, with a point at each prime below N. N from 3 to 1000.", fields, [safe] (const juce::StringArray& typed) -> juce::String
            {
                if (safe == nullptr) return {};
                const int n = typed[0].trim().getIntValue();
                if (n < 3 || n > 1000) return "Type a whole number from 3 to 1000.";
                safe->stripEdit ([&] { safe->surface.strip.series = pr::withSeriesPart (safe->surface.strip.series, "primes", juce::String (n)); });
                return {};
            });
        }
        else if (r == 31)
        {
            juce::StringPairArray fields;
            fields.set ("Start", pr::seriesPart (s.strip.series, "geometric.from").isEmpty() ? juce::String ("1") : pr::seriesPart (s.strip.series, "geometric.from"));
            fields.set ("Factor", pr::seriesPart (s.strip.series, "geometric").isEmpty() ? juce::String ("2") : pr::seriesPart (s.strip.series, "geometric"));
            fields.set ("Up to (the frame's end)", pr::seriesPart (s.strip.series, "geometric.to").isEmpty() ? juce::String ("64") : pr::seriesPart (s.strip.series, "geometric.to"));
            page.ask ("A geometric series", "From the start, each term the one before times the factor, up to the end value, which is the frame's end. "
                      "Numbers or expressions: 1.5, phi, sqrt(2), phi^5.", fields, [safe] (const juce::StringArray& typed) -> juce::String
            {
                if (safe == nullptr) return {};
                auto spec = safe->surface.strip.series;
                spec = pr::withSeriesPart (spec, "geometric", typed[1]);
                spec = pr::withSeriesPart (spec, "geometric.to", typed[2]);
                spec = pr::withSeriesPart (spec, "geometric.from", typed[0].trim() == "1" ? juce::String() : typed[0]);
                const auto worked = pr::geometricSeries (spec);
                if (! worked.ok) return worked.problem.isEmpty() ? juce::String ("Type a factor above 1.") : worked.problem;
                safe->stripEdit ([&] { safe->surface.strip.series = spec; });
                return {};
            });
        }
        else if (r == 32)
        {
            juce::StringPairArray fields;
            fields.set ("Proportions", pr::seriesPart (s.strip.series, "custom"));
            page.ask ("Your own series", "Proportions of the frame with commas between them: 1/7, 3/7, golden of 1/2.", fields, [safe] (const juce::StringArray& typed) -> juce::String
            {
                if (safe == nullptr) return {};
                for (const auto& part : juce::StringArray::fromTokens (typed[0], ",", ""))
                    if (part.trim().isNotEmpty())
                        if (const auto value = pr::parse (part); ! value.ok) return "\"" + part.trim() + "\": " + value.error;
                safe->stripEdit ([&] { safe->surface.strip.series = pr::withSeriesPart (safe->surface.strip.series, "custom", typed[0]); });
                return {};
            });
        }
        else if (r == 33) setSeries ("custom", {});
        else if (r == 34) page.stripEdit ([&] { s.strip.series.clear(); });
        else if (r >= 200 && r <= 220) page.stripEdit ([&]
        {
            auto& list = s.strip.denominators;
            const int at = pr::indexOf (list, (double) (r - 200));
            if (at >= 0) list.remove (at); else list.add ((double) (r - 200));
            std::sort (list.begin(), list.end());
        });
        else if (r >= 400 && r < 500) page.stripEdit ([&] { if (r - 400 < s.strip.denominators.size()) s.strip.denominators.remove (r - 400); });
        else if (r >= 500 && r <= 503) setSeries ("golden", number (r - 500));
        else if (r >= 510 && r <= 565) setSeries ("fibonacci", number (r - 510));
        else if (r >= 600 && r <= 664) setSeries ("harmonic", number (r - 600));
        else if (r >= 700 && r <= 742)
        {
            const char* keys[] = { "fibonacci", "harmonic", "primes", "geometric", "custom" };
            const int which = (r - 700) / 10, dir = (r - 700) % 10;
            if (which >= 0 && which < 5 && dir <= 2)
                setSeries (juce::String (keys[which]) + ".dir", dir == 1 ? "reversed" : dir == 2 ? "both" : "");
        }
        else if (r >= 1100 && r < 1300) setSeries ("primes", number (r - 1100));
        else if (r >= 1300 && r <= 1300 + numGeometricPresets) page.stripEdit ([&]
        {
            auto spec = s.strip.series;
            const bool off = r == 1300;
            spec = pr::withSeriesPart (spec, "geometric", off ? juce::String() : juce::String (geometricPresets[r - 1301].factor));
            spec = pr::withSeriesPart (spec, "geometric.to", off ? juce::String() : juce::String (geometricPresets[r - 1301].until));
            spec = pr::withSeriesPart (spec, "geometric.from", {});
            if (off) spec = pr::withSeriesPart (spec, "geometric.dir", {});
            s.strip.series = spec;
        });
    });
}

void SurfacePage::paintStrip (juce::Graphics& g, juce::Rectangle<int> strip, juce::Rectangle<int> lanes, int tracksEnd) const
{
    const auto f = surface.frame();
    g.setColour (paperAlt);
    g.fillRect (strip);
    g.setColour (ink.withAlpha (0.35f));
    g.fillRect (strip.getX(), strip.getBottom() - 1, strip.getWidth(), 1);
    if (! f.isValid())
    {
        g.setColour (ink.withAlpha (0.55f));
        g.setFont (Theme::font (11.0f));
        g.drawText ("Nothing to measure yet: put a block on the surface, or drag here for a span.", strip.reduced (8, 0), juce::Justification::centredLeft, true);
        return;
    }
    const int x0 = xOf (f.start), x1 = xOf (f.end());
    // What lies outside the frame is a shade darker.
    g.setColour (ink.withAlpha (0.07f));
    if (x0 > strip.getX()) g.fillRect (strip.getX(), strip.getY(), x0 - strip.getX(), strip.getHeight() - 1);
    if (x1 < strip.getRight()) g.fillRect (x1, strip.getY(), strip.getRight() - x1, strip.getHeight() - 1);

    const auto clip = g.getClipBounds();
    const int through = tracksEnd - strip.getBottom();
    struct Label { int x; juce::String text; double key; juce::Colour colour; };
    std::vector<Label> labels;
    for (const auto& k : stripTicks())
    {
        const int x = xOf (f.at (k.position));
        if (x < clip.getX() - 2 || x > clip.getRight() + 2) continue;
        const int height = juce::roundToInt ((float) (strip.getHeight() - 13) * k.height);
        g.setColour (k.series ? seriesColour : ink.withAlpha (k.rank <= 3.0 ? 0.9f : 0.5f));
        g.fillRect (x, strip.getBottom() - 1 - height, k.series ? 2 : 1, height);
        // The lines that carry a label go on through the tracks, faintly.
        if (k.labelled && through > 0)
        {
            g.setColour (k.series ? seriesColour.withAlpha (0.35f) : ink.withAlpha (k.rank <= 3.0 ? 0.16f : 0.08f));
            g.fillRect (x, strip.getBottom(), 1, through);
        }
        if (k.labelled) labels.push_back ({ x, k.label, k.series ? 3.5 : k.rank, k.series ? seriesColour : ink.withAlpha (k.rank <= 3.0 ? 0.95f : 0.7f) });
    }
    // The frame's two ends.
    g.setColour (ink);
    g.fillRect (x0, strip.getY() + 2, 2, strip.getHeight() - 3);
    g.fillRect (x1 - 1, strip.getY() + 2, 2, strip.getHeight() - 3);
    if (f.key != "surface")
    {
        g.setColour (ink.withAlpha (0.3f));
        if (through > 0) { g.fillRect (x0, strip.getBottom(), 1, through); g.fillRect (x1, strip.getBottom(), 1, through); }
    }

    // Labels: the simplest fractions first, each only where there is room for it.
    std::stable_sort (labels.begin(), labels.end(), [] (const Label& a, const Label& b) { return a.key < b.key; });
    std::vector<juce::Range<int>> taken;
    const auto font = Theme::font (10.0f);
    g.setFont (font);
    const auto place = [&] (int x, const juce::String& text, juce::Colour colour, bool bold)
    {
        if (bold) g.setFont (Theme::font (10.5f, true)); else g.setFont (font);
        const int width = juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), text) + 6;
        const juce::Range<int> wanted (x + 2, x + 2 + width);
        for (const auto& t : taken) if (t.intersects (wanted)) return;
        taken.push_back (wanted.expanded (3));
        g.setColour (colour);
        g.drawText (text, wanted.getStart() + 1, strip.getY() + 1, width, 12, juce::Justification::centredLeft, false);
    };
    // The marks: a line with its name, and a dashed line through the tracks. Their names come before the fractions.
    for (const auto* m : surface.marksShown())
    {
        const int x = xOf (f.at (m->position));
        if (x < clip.getX() - 120 || x > clip.getRight() + 2) continue;
        g.setColour (markColour);
        g.fillRect (x, strip.getY() + 1, 2, strip.getHeight() - 2);
        juce::Path flag;
        flag.addTriangle ((float) x + 2.0f, (float) strip.getY() + 1.0f, (float) x + 8.0f, (float) strip.getY() + 4.5f, (float) x + 2.0f, (float) strip.getY() + 8.0f);
        g.fillPath (flag);
        if (through > 0)
            for (int y = strip.getBottom(); y < tracksEnd; y += 7) g.fillRect (x, y, 1, 4);
        place (x + 7, m->name, markColour, true);
    }
    for (const auto& l : labels) place (l.x, l.text, l.colour, false);
    juce::ignoreUnused (lanes);
}

//==============================================================================
// The mouse and the keys

void SurfacePage::mouseMove (const juce::MouseEvent& e)
{
    // Stage 13a: on the proportion strip a mark, an end of the span and the end of the whole can be dragged.
    if (stripLabelArea().contains (e.getPosition())) { setMouseCursor (juce::MouseCursor::PointingHandCursor); setHovered ({}); return; }
    if (stripArea().contains (e.getPosition()))
    {
        const auto f = surface.frame();
        const auto near = [&] (double ms) { return std::abs (e.x - xOf (ms)) <= 5; };
        const bool handle = markAt (e.getPosition()) != nullptr || (f.key == "span" && (near (f.start) || near (f.end())))
                            || (f.key == "surface" && f.isValid() && near (f.end()));
        setMouseCursor (handle ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
        setHovered ({});
        return;
    }
    // In the ruler the ends of the loop and the bar under it show that they can be dragged (stage 4a).
    if (keys::addedKeys (e.mods) == 0)
    {
        const auto part = loophandles::partAt (e.getPosition(), rulerArea(), xOf (loopStart), xOf (loopEnd), loopEnd > loopStart);
        if (part != loophandles::Part::none) { setMouseCursor (loophandles::cursorFor (part)); return; }
    }
    auto shape = juce::MouseCursor::NormalCursor;
    const auto* p = blockAt (e.getPosition());
    if (p != nullptr)
        switch (partAt (*p, e.getPosition()))
        {
            case Part::start: case Part::end:       shape = juce::MouseCursor::LeftRightResizeCursor; break;
            case Part::fadeIn: case Part::fadeOut:  shape = juce::MouseCursor::CrosshairCursor; break;
            case Part::gain:                        shape = juce::MouseCursor::UpDownResizeCursor; break;
            case Part::none: case Part::body:       break;
        }
    setMouseCursor (shape);
    setHovered (p != nullptr ? p->id : juce::String());       // its handles show
}

void SurfacePage::mouseExit (const juce::MouseEvent&)       { setHovered ({}); }

void SurfacePage::mouseDoubleClick (const juce::MouseEvent& e)
{
    // Stage 13a: a double click on the proportion strip makes a mark there.
    if (stripArea().contains (e.getPosition()))
    {
        if (const auto* mark = markAt (e.getPosition())) { showMarkMenu (mark->id); return; }
        const auto f = surface.frame();
        if (! f.isValid())
        {
            setNotice ("The strip has nothing to measure yet: put a block on the surface, or set the surface's length in the strip's menu.", true);
            return;
        }
        double ms = msAt (e.x);
        if (snapping (e.mods)) ms = snapTo (ms, snapTargets ({}, true), stripLines(), snapReach());
        const double at = f.proportionOf (ms);
        if (at < 0.0 || at > 1.0) { setNotice ("A mark lies inside the frame: between its two ends.", true); return; }
        newMarkAt (at);
        return;
    }
    // A double click on a handle sets it back: the gain to 0 dB, a fade to nothing.
    const auto* p = blockAt (e.getPosition());
    if (p == nullptr) return;
    const auto part = partAt (*p, e.getPosition());
    const auto id = p->id;
    if (part == Part::body)
    {
        // A double click on the block itself opens its snippet in the library; Escape there comes back.
        if (onOpenSnippet && project.find (p->snippetId) != nullptr) onOpenSnippet (p->snippetId);
        return;
    }
    if (part != Part::gain && part != Part::fadeIn && part != Part::fadeOut) return;
    edit ([&]
    {
        if (auto* block = surface.find (id))
        {
            if (part == Part::gain) block->gainDb = 0.0;
            else if (part == Part::fadeIn) block->fadeIn = 0.0;
            else block->fadeOut = 0.0;
        }
    });
}

void SurfacePage::mouseDown (const juce::MouseEvent& e)
{
    if (! project.isOpen()) return;
    grabKeyboardFocus();
    drag = Drag::none;
    downAt = e.getPosition();
    const auto ruler = rulerArea(), lanes = lanesArea();
    const double at = juce::jmax (0.0, msAt (e.x));
    // The playhead and the loop's ends catch on the blocks' starts and ends.
    const double ms = snapping (e.mods) ? maket::snapTime (at, snapTargets ({}, false), snapReach()) : at;

    // Stage 13a: the proportion strip, and its name left of it.
    if (stripLabelArea().contains (e.getPosition())) { showStripMenu(); return; }
    if (stripArea().contains (e.getPosition()))
    {
        dragMark.clear();
        if (const auto* mark = markAt (e.getPosition()))
        {
            if (e.mods.isPopupMenu()) { showMarkMenu (mark->id); return; }
            drag = Drag::mark;
            dragMark = mark->id;
            return;
        }
        if (e.mods.isPopupMenu()) { showStripMenu(); return; }
        const auto f = surface.frame();
        const auto near = [&] (double edge) { return std::abs (e.x - xOf (edge)) <= 5; };
        if (f.key == "span" && near (f.start))                              drag = Drag::spanStart;
        else if (f.key == "span" && near (f.end()))                         drag = Drag::spanEnd;
        else if (f.key == "surface" && f.isValid() && near (f.end()))       drag = Drag::wholeEnd;
        else                                                                drag = Drag::span;      // a drag makes a span; a click moves the playhead
        dragAnchor = pressedMs = ms;
        return;
    }
    if (ruler.contains (e.getPosition()))
    {
        if (keys::mouseHolds (bindings, "mouse.ruler.loop", e.mods))
        {
            drag = Drag::loop;
            dragAnchor = ms;
            loopStart = loopEnd = 0.0;      // a click with the key held, without a drag, takes the loop away
            loopCaught = 0;
            updateBar();
        }
        else if (const auto part = keys::addedKeys (e.mods) == 0 ? loophandles::partAt (e.getPosition(), ruler, xOf (loopStart), xOf (loopEnd), loopEnd > loopStart)
                                                                 : loophandles::Part::none;
                 part != loophandles::Part::none)
        {
            // Stage 4a: an end of the loop or the bar under it. Without a drag it is a click: see mouseUp.
            drag = Drag::loop;
            loopCaught = (int) part;
            loopCaughtMoved = false;
            loopStartAtPress = loopStart;
            loopEndAtPress = loopEnd;
            pressedMs = ms;
        }
        else if (! isPlaying()) { drag = Drag::playhead; playhead = ms; repaint(); }
        return;
    }
    if (! lanes.contains (e.getPosition())) return;

    const int track = trackIndexAt (e.y);
    if (track >= 0) setCurrentTrack (surface.tracks[(size_t) track].id);

    if (const auto* p = blockAt (e.getPosition()))
    {
        const auto part = partAt (*p, e.getPosition());
        grabbed = *p;
        select (grabbed.id);
        if (e.mods.isPopupMenu()) { showBlockMenu (grabbed.id); return; }
        drag = part == Part::start ? Drag::trimStart : part == Part::end ? Drag::trimEnd
             : part == Part::fadeIn ? Drag::fadeIn : part == Part::fadeOut ? Drag::fadeOut
             : part == Part::gain ? Drag::gain : Drag::move;
        grabMs = msAt (e.x);
        return;
    }

    select ({});
    if (e.mods.isPopupMenu()) { showLaneMenu (track, ms); return; }
    if (! isPlaying()) { drag = Drag::playhead; playhead = ms; repaint(); }
}

void SurfacePage::mouseDrag (const juce::MouseEvent& e)
{
    if (drag == Drag::none) return;
    const bool snap = snapping (e.mods);
    const double reach = snapReach();
    snapLine = -1.0;

    // Stage 13a: a mark, the span or the end of the whole, on the proportion strip.
    if (drag == Drag::mark || drag == Drag::span || drag == Drag::spanStart || drag == Drag::spanEnd || drag == Drag::wholeEnd)
    {
        if (! gestureOpen && e.getPosition().getDistanceFrom (downAt) < 3) return;
        beginGesture();
        const double at = juce::jmax (0.0, msAt (e.x));
        if (drag == Drag::mark)
        {
            const auto f = surface.frame();
            const double ms = snap ? snapTo (at, snapTargets ({}, true), stripLines(), reach, &snapLine) : at;
            surface.moveMark (dragMark, f.proportionOf (ms));
            if (const auto* mark = surface.findMark (dragMark))
            {
                readoutMs = f.at (mark->position);
                readout = readoutFor (mark->name, readoutMs);
            }
        }
        else
        {
            // The frame's own lines move with it: only the blocks, the playhead and the loop hold it.
            std::vector<double> targets { 0.0, playhead };
            if (loopEnd > loopStart) { targets.push_back (loopStart); targets.push_back (loopEnd); }
            for (const auto& p : surface.placements) { targets.push_back (p.start); targets.push_back (p.end()); }
            const double ms = snap ? maket::snapTime (at, targets, reach, &snapLine) : at;
            auto& strip = surface.strip;
            if (drag == Drag::span)             surface.frameSpan (dragAnchor, ms);
            else if (drag == Drag::spanStart)   surface.frameSpan (juce::jmin (ms, strip.spanEnd - maket::Surface::shortestBlock), strip.spanEnd);
            else if (drag == Drag::spanEnd)     surface.frameSpan (strip.spanStart, juce::jmax (ms, strip.spanStart + maket::Surface::shortestBlock));
            else                                strip.surfaceLength = juce::jmax (maket::Surface::shortestBlock, ms);
            const auto f = surface.frame();
            readoutMs = drag == Drag::spanStart ? f.start : drag == Drag::span && ms < dragAnchor ? f.start : f.end();
            readout = (f.key == "span" ? "the span: " + preciseTime (f.start) + juce::String::fromUTF8 (" \xe2\x80\x93 ") + preciseTime (f.end()) + ", "
                                       : juce::String ("the surface: ")) + preciseTime (f.length) + " long";
        }
        stripTouched();
        return;
    }

    if (drag == Drag::loop || drag == Drag::playhead)
    {
        const double at = juce::jmax (0.0, msAt (e.x));
        const double ms = snap ? snapTo (at, snapTargets ({}, false), stripLines(), reach, &snapLine) : at;
        if (drag == Drag::loop && loopCaught != 0)
        {
            // An end, or the whole loop by its bar; the loop stays on or off as it was.
            if (! loopCaughtMoved && e.getPosition().getDistanceFrom (downAt) < 3) return;
            loopCaughtMoved = true;
            const auto part = (loophandles::Part) loopCaught;
            if (part == loophandles::Part::start)       loopStart = juce::jmin (ms, loopEndAtPress - loophandles::shortest);
            else if (part == loophandles::Part::end)    loopEnd = juce::jmax (ms, loopStartAtPress + loophandles::shortest);
            else
            {
                const double length = loopEndAtPress - loopStartAtPress;
                double start = juce::jmax (0.0, loopStartAtPress + msAt (e.x) - msAt (downAt.x));
                if (snap) start = maket::snapTime (start, snapTargets ({}, false), reach, &snapLine);
                loopStart = start;
                loopEnd = start + length;
            }
            updateBar();
            repaint();
        }
        else if (drag == Drag::loop)
        {
            loopStart = juce::jmin (dragAnchor, ms);
            loopEnd = juce::jmax (dragAnchor, ms);
            if (loopEnd - loopStart >= 20.0) loopOn = true;
            updateBar();
        }
        else if (! isPlaying()) { playhead = ms; repaint(); }
        return;
    }

    // A block: nothing moves until the mouse has gone a few pixels, so that a click is only a click.
    if (! gestureOpen && e.getPosition().getDistanceFrom (downAt) < 3) return;
    auto* p = surface.find (selected);
    if (p == nullptr) return;
    beginGesture();
    double moved = msAt (e.x) - grabMs;
    const double whole = soundLength (grabbed.snippetId);
    const auto targets = snap ? snapTargets (grabbed.id, true) : std::vector<double>();
    // (Stage 13a) The strip's lines hold a block too, unless the strip measures this very block.
    const auto lines = snap && surface.frame().key != grabbed.id ? stripLines() : std::vector<double>();
    juce::String edgeShown;                 // the edge the readout speaks of

    if (drag == Drag::move)
    {
        // Its start or its end catches on what is near, whichever is nearer.
        double start = juce::jmax (0.0, grabbed.start + moved);
        if (snap)
        {
            double atStart = -1.0, atEnd = -1.0;
            const double byStart = snapTo (start, targets, lines, reach, &atStart) - start;
            const double byEnd = snapTo (start + grabbed.length, targets, lines, reach, &atEnd) - (start + grabbed.length);
            if (atStart >= 0.0 && (atEnd < 0.0 || std::abs (byStart) <= std::abs (byEnd))) { start += byStart; snapLine = atStart; }
            else if (atEnd >= 0.0 && start + byEnd >= 0.0)                                  { start += byEnd; snapLine = atEnd; edgeShown = "end"; }
        }
        p->start = juce::jmax (0.0, start);
        if (edgeShown.isEmpty()) edgeShown = "start";
        // Near the bottom edge the tracks scroll up, so that the room under the last track can be reached.
        const auto lanes = lanesArea();
        if (e.y > lanes.getBottom() - 16) scrollY = juce::jmin (scrollY + 16, juce::jmax (0, rowsToShow() * trackHeight - lanes.getHeight()));
        else if (e.y < lanes.getY() + 16) scrollY = juce::jmax (0, scrollY - 16);
        // Below the last track: the block goes to a new track, made when it is let go (as in Projet).
        newTrackBelow = e.y >= trackTop ((int) surface.tracks.size());
        const int track = trackIndexAt (e.y);
        if (track >= 0) p->trackId = surface.tracks[(size_t) track].id;
        currentTrack = p->trackId;
    }
    else if (drag == Drag::trimStart)
    {
        // The sound stays where it sounds; the block begins later or earlier in it.
        double caught = -1.0;
        if (snap) moved = snapTo (grabbed.start + moved, targets, lines, reach, &caught) - grabbed.start;
        edgeShown = "start";
        const double by = juce::jlimit (-juce::jmin (grabbed.offset, grabbed.start), grabbed.length - maket::Surface::shortestBlock, moved);
        p->start = grabbed.start + by;
        p->offset = grabbed.offset + by;
        p->length = grabbed.length - by;
        if (caught >= 0.0 && std::abs (p->start - caught) < 1.0e-6) snapLine = caught;
    }
    else if (drag == Drag::trimEnd)
    {
        double caught = -1.0;
        if (snap) moved = snapTo (grabbed.end() + moved, targets, lines, reach, &caught) - grabbed.end();
        edgeShown = "end";
        const double most = whole > 0.0 ? whole - grabbed.offset : grabbed.length;
        p->length = juce::jlimit (maket::Surface::shortestBlock, juce::jmax (maket::Surface::shortestBlock, most), grabbed.length + moved);
        if (caught >= 0.0 && std::abs (p->end() - caught) < 1.0e-6) snapLine = caught;
    }
    else if (drag == Drag::fadeIn)
        p->fadeIn = juce::jlimit (0.0, juce::jmax (0.0, grabbed.length - grabbed.fadeOut), grabbed.fadeIn + moved);
    else if (drag == Drag::fadeOut)
        p->fadeOut = juce::jlimit (0.0, juce::jmax (0.0, grabbed.length - grabbed.fadeIn), grabbed.fadeOut - moved);
    else if (drag == Drag::gain)
    {
        // Up is louder: a fifth of a dB for every pixel, a fiftieth with shift held.
        const double perPixel = keys::mouseHolds (bindings, "mouse.surface.fine", e.mods) ? 0.02 : 0.2;
        p->gainDb = juce::jlimit (-60.0, 24.0, std::round ((grabbed.gainDb + (downAt.y - e.y) * perPixel) * 10.0) / 10.0);
    }
    // A block made shorter keeps its fades within it.
    p->fadeIn = juce::jmin (p->fadeIn, p->length);
    p->fadeOut = juce::jmin (p->fadeOut, p->length - p->fadeIn);
    // Stage 13a: where the edge lies in the strip's frame, said while it moves.
    readout.clear();
    if (edgeShown.isNotEmpty() && surface.strip.shown)
    {
        readoutMs = edgeShown == "end" ? p->end() : p->start;
        // A block that is the frame itself has no place in it: only the time is said.
        readout = surface.strip.frame == p->id ? edgeShown + "  " + preciseTime (readoutMs) : readoutFor (edgeShown, readoutMs);
    }
    touched();
    syncHeaders();
    showSelection();
}

void SurfacePage::mouseUp (const juce::MouseEvent&)
{
    if (drag == Drag::move && newTrackBelow && gestureOpen)
    {
        const auto id = surface.addTrack().id;
        if (auto* p = surface.find (selected)) p->trackId = id;
        currentTrack = id;
        touched();
    }
    newTrackBelow = false;
    if (drag == Drag::loop && loopCaught != 0 && ! loopCaughtMoved && ! isPlaying())
    {
        playhead = pressedMs;           // a click on an end of the loop, or on its bar: the playhead, as anywhere in the ruler
        repaint();
    }
    loopCaught = 0;
    // Stage 13a: a click on the strip that was no drag moves the playhead, as a click in the ruler.
    if (drag == Drag::span && ! gestureOpen && ! isPlaying()) playhead = pressedMs;
    if (drag == Drag::span && gestureOpen && surface.strip.spanEnd - surface.strip.spanStart < maket::Surface::shortestBlock)
        surface.strip = beforeGesture.strip;        // too short to be a span: the strip is as it was
    dragMark.clear();
    if (readout.isNotEmpty() || drag == Drag::span) { readout.clear(); repaint(); }
    if (snapLine >= 0.0) { snapLine = -1.0; repaint(); }
    const bool wasBlock = drag != Drag::none && drag != Drag::playhead && drag != Drag::loop;
    drag = Drag::none;                  // (before the gesture ends: the view then no longer keeps room for one more track)
    if (wasBlock) endGesture();
}

bool SurfacePage::snapping (const juce::ModifierKeys& m) const
{
    return snapOn != keys::mouseHolds (bindings, "mouse.surface.snap", m);
}

void SurfacePage::keysChanged()
{
    // The tooltips name the keys as they stand in the preferences (stage 4a).
    const auto key = [this] (const char* id) { const auto s = keys::signs (bindings, id); return s.isEmpty() ? juce::String() : "  (" + s + ")"; };
    snapButton.setTooltip ("Snap: while you drag, a block's start and end, the playhead and the loop's ends catch on the starts and ends of the other blocks, "
                           "on the playhead, on the loop and on the start of the surface. Hold " + keys::mouseSigns (bindings, "mouse.surface.snap") + " while dragging for the opposite.");
    playButton.setTooltip ("Play the surface from the playhead through Maket's audio output" + key ("transport.play"));
    stopButton.setTooltip ("Stop" + key ("transport.play"));
    loopButton.setTooltip ("Go round the loop" + key ("transport.loop") + ". Set the loop by dragging in the ruler with " + keys::mouseSigns (bindings, "mouse.ruler.loop")
                           + " held; a click with it takes the loop away.");
    stillButton.setTooltip ("Play without a moving playhead: nothing on screen follows the sound, so that drawing costs nothing" + key ("transport.playPs"));
}

bool SurfacePage::keyPressed (const juce::KeyPress& key)
{
    // The keys of the table (stage 4a); without a table, the defaults.
    const auto is = [this, &key] (const char* id)
    {
        if (bindings != nullptr) return keys::is (*bindings, id, key);
        return juce::String (id) == "surface.remove" ? (key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey) : key == juce::KeyPress::escapeKey;
    };
    if (is ("surface.remove"))
    {
        if (! hasSelection()) return false;
        deleteSelected();
        return true;
    }
    if (is ("surface.deselect") && hasSelection()) { select ({}); return true; }
    return false;
}

//==============================================================================

void SurfacePage::resized()
{
    const auto work = workArea();
    shelf->setVisible (work.getX() > 0);
    shelf->setBounds (0, 0, work.getX(), getHeight());
    auto top = work.withHeight (rowHeight).reduced (10, 6);
    fitButton.setBounds (top.removeFromRight (54));
    top.removeFromRight (14);
    zoomInButton.setBounds (top.removeFromRight (30));
    top.removeFromRight (4);
    zoomOutButton.setBounds (top.removeFromRight (30));

    auto second = work.withTrimmedTop (rowHeight).withHeight (rowHeight).reduced (10, 6);
    playButton.setBounds (second.removeFromLeft (56));
    second.removeFromLeft (4);
    stillButton.setBounds (second.removeFromLeft (72));
    second.removeFromLeft (4);
    stopButton.setBounds (second.removeFromLeft (56));
    second.removeFromLeft (12);
    loopButton.setBounds (second.removeFromLeft (56));
    second.removeFromLeft (20);
    addTrackButton.setBounds (second.removeFromLeft (72));
    second.removeFromLeft (4);
    addSoundButton.setBounds (second.removeFromLeft (76));
    second.removeFromLeft (20);
    snapButton.setBounds (second.removeFromLeft (56));
    second.removeFromLeft (4);
    stripButton.setBounds (second.removeFromLeft (92));

    const auto lanes = lanesArea();
    headerHolder.setBounds (work.getX(), lanes.getY(), headerWidth, lanes.getHeight());
    scrollBar.setBounds (lanes.getX(), lanes.getBottom(), lanes.getWidth(), barThickness);
    downBar.setBounds (lanes.getRight(), lanes.getY(), barThickness, lanes.getHeight());
    viewChanged();
}

void SurfacePage::paintBlock (juce::Graphics& g, const maket::Placement& p, juce::Rectangle<int> lanes, double crossingInMs) const
{
    const auto b = blockBounds (p);
    const auto shown = b.getIntersection (lanes).getIntersection (g.getClipBounds());      // only the part that is to be drawn now
    if (shown.isEmpty()) return;
    const bool isSelected = p.id == selected;
    const auto found = sounds.find (p.snippetId);
    const auto* sound = found != sounds.end() ? found->second.get() : nullptr;
    const auto* info = project.find (p.snippetId);
    const bool notes = info != nullptr && ! info->isAudio();
    const auto foundRoll = rolls.find (p.snippetId);
    const bool rollThere = notes && foundRoll != rolls.end() && foundRoll->second != nullptr;

    g.saveState();
    g.reduceClipRegion (shown);
    // Where it comes in over the end of the block before it, that block shows through.
    const int crossing = juce::jlimit (0, b.getWidth(), juce::roundToInt (crossingInMs * pixelsPerMs));
    const auto colour = isSelected ? cardSelected : notes ? noteCard : card;
    g.setColour (colour.withAlpha (0.55f));
    g.fillRect (b.withWidth (crossing));
    g.setColour (colour);
    g.fillRect (b.withTrimmedLeft (crossing));

    if (rollThere)
    {
        // A block of notes: the roll's small picture, at the block's scale of time; the part the block uses.
        if (const auto* lines = miniatureOf ? miniatureOf (p.snippetId) : nullptr)
        {
            const double whole = juce::jmax (1.0, info->length);
            const float top = (float) b.getY() + 18.0f, height = (float) b.getHeight() - 24.0f;
            for (const auto& l : *lines)
            {
                const float x0 = (float) b.getX() + (float) ((l.x0 * whole - p.offset) * pixelsPerMs);
                const float x1 = juce::jmax (x0 + 1.0f, (float) b.getX() + (float) ((l.x1 * whole - p.offset) * pixelsPerMs));
                if (x1 < (float) shown.getX() || x0 > (float) shown.getRight()) continue;
                g.setColour (ink.withAlpha (0.35f + 0.6f * l.weight));
                g.drawLine (x0, top + l.y0 * height, x1, top + l.y1 * height, 1.3f);
            }
        }
    }
    else if (sound == nullptr)
    {
        // Its sound is not there: a hatched block, silent.
        g.setColour (Theme::warning.withAlpha (0.55f));
        for (int x = shown.getX() - b.getHeight(); x < shown.getRight(); x += 9)
            g.drawLine ((float) x, (float) b.getBottom(), (float) (x + b.getHeight()), (float) b.getY(), 1.0f);
    }
    else
    {
        // The waveform: for every pixel across, from the lowest to the highest value it covers, of both channels.
        const float middle = (float) b.getCentreY() + 5.0f, half = (float) (b.getHeight() - 16) * 0.48f;
        const double perPixel = sound->sampleRate / 1000.0 / pixelsPerMs;
        const int length = sound->numSamples(), channels = sound->numChannels();
        const bool fromOverview = perPixel >= maket::Sound::overviewStep && ! sound->overview.empty();
        const float gain = (float) maket::gainFromDb (p.gainDb);       // the picture follows the block's gain
        juce::RectangleList<float> columns;
        for (int x = shown.getX(); x < shown.getRight(); ++x)
        {
            const double from = (p.offset + (x - b.getX()) / pixelsPerMs) * sound->sampleRate / 1000.0;
            const int first = juce::jmax (0, (int) from), last = juce::jmin (length, juce::jmax ((int) from + 1, (int) (from + perPixel) + 1));
            if (first >= length || last <= first) continue;
            float low = 1.0f, high = -1.0f;
            for (int c = 0; c < channels; ++c)
            {
                if (fromOverview)
                {
                    const auto& ranges = sound->overview[(size_t) c];
                    const int ra = first / maket::Sound::overviewStep, rb = juce::jmin ((int) ranges.size(), last / maket::Sound::overviewStep + 1);
                    for (int i = ra; i < rb; ++i) { low = juce::jmin (low, ranges[(size_t) i].low); high = juce::jmax (high, ranges[(size_t) i].high); }
                }
                else
                {
                    const auto r = juce::FloatVectorOperations::findMinAndMax (sound->samples.getReadPointer (c) + first, last - first);
                    low = juce::jmin (low, r.getStart()); high = juce::jmax (high, r.getEnd());
                }
            }
            if (low > high) continue;
            const float top = middle - juce::jlimit (-1.0f, 1.0f, high * gain) * half, bottom = middle - juce::jlimit (-1.0f, 1.0f, low * gain) * half;
            columns.addWithoutMerging ({ (float) x, top, 1.0f, juce::jmax (1.0f, bottom - top) });
        }
        g.setColour (ink.withAlpha (0.82f));
        g.fillRectList (columns);
        if (crossing > 0)
        {
            // In the crossing its own waveform is drawn lighter, so that the two can be told apart.
            g.setColour (colour.withAlpha (0.45f));
            g.fillRect (b.withWidth (crossing).withTrimmedTop (16));
        }
    }

    g.setColour (ink);
    g.setFont (Theme::font (11.5f, true));
    g.drawText (info != nullptr ? info->name : juce::String ("snippet not in the library"), b.getX() + 6, b.getY() + 2, juce::jmax (0, b.getWidth() - 10), 15,
                juce::Justification::centredLeft, false);
    g.restoreState();

    g.setColour (ink.withAlpha (0.5f));
    g.drawRect (b, 1);
}

void SurfacePage::paintHandles (juce::Graphics& g, const maket::Placement& p) const
{
    const auto b = blockBounds (p);
    if (b.getWidth() < 44 || isNotes (p.snippetId)) return;
    const bool active = p.id == selected || p.id == hovered;
    if (active)
    {
        // Fade handles: a small square at the top where each fade ends.
        for (int end = 0; end < 2; ++end)
        {
            const int x = end == 0 ? b.getX() + juce::roundToInt (p.fadeIn * pixelsPerMs) : b.getRight() - juce::roundToInt (p.fadeOut * pixelsPerMs);
            const juce::Rectangle<int> square (juce::jlimit (b.getX(), b.getRight() - 8, x - 4), b.getY() + 1, 8, 8);
            g.setColour (juce::Colours::white);
            g.fillRect (square);
            g.setColour (crossColour);
            g.drawRect (square, 2);
        }
    }
    if (active || std::abs (p.gainDb) > 0.049)
    {
        // The gain: a small tag at the bottom left, dragged up and down.
        const auto tag = gainTagBounds (p);
        g.setColour (active ? crossColour : ink.withAlpha (0.55f));
        g.fillRoundedRectangle (tag.toFloat(), 3.0f);
        g.setColour (juce::Colours::white);
        g.setFont (Theme::font (10.5f, true));
        g.drawText (p.gainDb <= -60.0 ? juce::String ("silent") : (p.gainDb > 0.0 ? "+" : "") + juce::String (p.gainDb, 1) + " dB", tag, juce::Justification::centred, false);
    }
}

void SurfacePage::paint (juce::Graphics& g)
{
    g.fillAll (Theme::background);

    // The two rows of the bar.
    const auto work = workArea();
    const int left = work.getX();
    auto top = work.withHeight (rowHeight).reduced (14, 0).withTrimmedRight (150);
    g.setColour (Theme::text);
    g.setFont (Theme::font (15.0f, true));
    const juce::String title ("Build surface");
    const int titleWidth = juce::roundToInt (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), title)) + 16;
    g.drawText (title, top.removeFromLeft (titleWidth), juce::Justification::centredLeft, true);
    g.setColour (Theme::textMuted);
    g.setFont (Theme::font (12.5f));
    if (project.isOpen())
    {
        const int tracks = (int) surface.tracks.size(), blocks = (int) surface.placements.size();
        g.drawText (project.getName() + juce::String::fromUTF8 ("   \xc2\xb7   ") + juce::String (tracks) + (tracks == 1 ? " track, " : " tracks, ")
                    + juce::String (blocks) + (blocks == 1 ? " block" : " blocks") + juce::String::fromUTF8 ("   \xc2\xb7   ") + timeText (surface.length(), true)
                    + juce::String::fromUTF8 ("   \xc2\xb7   ") + juce::String (project.getSampleRate() / 1000.0, 0) + " kHz",
                    top, juce::Justification::centredLeft, true);
    }

    auto second = work.withTrimmedTop (rowHeight).withHeight (rowHeight).reduced (14, 0).withTrimmedLeft (532 + 96);
    g.setColour (noticeIsProblem ? Theme::warning : Theme::textMuted);
    juce::String text = notice;
    if (text.isEmpty() && project.isOpen())
        text = (isPlaying() ? juce::String (still ? "playing without a moving playhead, from " + timeText (playedFrom, true) : juce::String ("playing")) : "from " + timeText (playhead, true))
               + (loopEnd > loopStart ? juce::String::fromUTF8 ("   \xc2\xb7   loop ") + timeText (loopStart, true) + juce::String::fromUTF8 (" \xe2\x80\x93 ") + timeText (loopEnd, true) : juce::String());
    g.drawText (text, second, juce::Justification::centredLeft, true);

    const auto ruler = rulerArea(), lanes = lanesArea();
    if (! project.isOpen())
    {
        g.setColour (Theme::textMuted);
        g.setFont (Theme::font (14.0f));
        g.drawText ("No project is open. Open or make one in the tab Library and edition; its build surface shows here.",
                    getLocalBounds().withTrimmedTop (2 * rowHeight), juce::Justification::centred, true);
        return;
    }

    // The corner over the track headers, and what lies under the last header.
    g.setColour (Theme::panel);
    g.fillRect (left, ruler.getY(), headerWidth, getHeight() - ruler.getY());
    g.setColour (Theme::line);
    g.fillRect (left + headerWidth - 1, ruler.getY(), 1, getHeight() - ruler.getY());
    g.fillRect (left, ruler.getBottom() - 1, headerWidth, 1);
    // Stage 13a: the name of the proportion strip, left of it; a click opens its menu.
    if (const auto label = stripLabelArea(); ! label.isEmpty())
    {
        const auto f = surface.frame();
        g.setColour (Theme::line);
        g.fillRect (label.getX(), label.getBottom() - 1, headerWidth, 1);
        g.setColour (Theme::text);
        g.setFont (Theme::font (11.5f));
        g.drawText ("Proportion: " + frameName (f) + (f.isValid() ? "  " + timeText (f.length, true) : juce::String()),
                    label.reduced (12, 0).withTrimmedRight (14), juce::Justification::centredLeft, true);
        juce::Path arrow;
        const float ax = (float) label.getRight() - 16.0f, ay = (float) label.getCentreY() - 2.0f;
        arrow.addTriangle (ax, ay, ax + 8.0f, ay, ax + 4.0f, ay + 5.0f);
        g.setColour (Theme::textMuted);
        g.fillPath (arrow);
    }

    const bool newTrackShows = (newTrackBelow && drag == Drag::move) || (ghostSnippet.isNotEmpty() && ghostTrack == (int) surface.tracks.size());
    if (newTrackShows)
    {
        const juce::Rectangle<int> cell (left, trackTop ((int) surface.tracks.size()), headerWidth - 1, trackHeight);
        if (cell.getY() >= lanes.getY() - trackHeight)
        {
            g.saveState();
            g.reduceClipRegion (left, lanes.getY(), headerWidth, lanes.getHeight());
            g.setColour (Theme::accent.withAlpha (0.14f));
            g.fillRect (cell);
            g.setColour (Theme::accent);
            g.setFont (Theme::font (13.5f, true));
            g.drawText ("New track", cell.reduced (14, 0), juce::Justification::centredLeft, true);
            g.restoreState();
        }
    }

    // The paper: ruler and lanes.
    g.setColour (paper);
    g.fillRect (ruler.getUnion (lanes));
    g.saveState();
    g.reduceClipRegion (ruler.getUnion (lanes));

    for (int i = 0; i < (int) surface.tracks.size(); ++i)
    {
        const int y = trackTop (i);
        if (y >= lanes.getBottom() || y + trackHeight <= lanes.getY()) continue;
        if (i % 2 == 1) { g.setColour (paperAlt); g.fillRect (lanes.getX(), juce::jmax (lanes.getY(), y), lanes.getWidth(), trackHeight - juce::jmax (0, lanes.getY() - y)); }
    }
    const int tracksEnd = juce::jlimit (lanes.getY(), lanes.getBottom(), trackTop ((int) surface.tracks.size()));
    if (tracksEnd < lanes.getBottom()) { g.setColour (juce::Colour (0xffeceae3)); g.fillRect (lanes.getX(), tracksEnd, lanes.getWidth(), lanes.getBottom() - tracksEnd); }

    // Ruler: a mark at a step that leaves the labels room.
    const double steps[] = { 1, 2, 5, 10, 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 30000, 60000, 120000, 300000, 600000 };
    double step = 600000.0;
    for (double s : steps) if (s * pixelsPerMs >= 70.0) { step = s; break; }
    g.setFont (Theme::font (11.0f));
    for (double t = std::floor (scrollMs / step) * step; t < scrollMs + lanes.getWidth() / pixelsPerMs; t += step)
    {
        if (t < 0.0) continue;
        const int x = xOf (t);
        g.setColour (gridLine);
        g.fillRect (x, ruler.getY() + 18, 1, tracksEnd - ruler.getY() - 18);
        g.setColour (ink.withAlpha (0.8f));
        g.drawText (step < 1000.0 ? juce::String (t / 1000.0, step < 10.0 ? 3 : step < 100.0 ? 2 : 1) + "\"" : timeText (t, false),
                    x + 4, ruler.getY() + 2, 80, 16, juce::Justification::centredLeft, false);
    }
    g.setColour (ink.withAlpha (0.35f));
    g.fillRect (ruler.getX(), ruler.getBottom() - 1, ruler.getWidth(), 1);
    // Stage 13a: the proportion strip, with its lines on through the tracks.
    if (const auto strip = stripArea(); ! strip.isEmpty()) paintStrip (g, strip, lanes, tracksEnd);
    g.setColour (ink.withAlpha (0.14f));
    for (int i = 1; i <= (int) surface.tracks.size(); ++i)
    {
        const int y = trackTop (i) - 1;
        if (y > lanes.getY() && y < lanes.getBottom()) g.fillRect (lanes.getX(), y, lanes.getWidth(), 1);
    }

    // A block dragged below the last track: the track it will make.
    if (newTrackShows)
    {
        const int y = trackTop ((int) surface.tracks.size());
        const juce::Rectangle<int> row (lanes.getX(), y, lanes.getWidth(), trackHeight);
        g.setColour (Theme::accent.withAlpha (0.14f));
        g.fillRect (row);
        g.setColour (Theme::accent.withAlpha (0.8f));
        g.drawRect (row, 1);
    }

    // The loop, behind the blocks.
    if (loopEnd > loopStart)
    {
        const int a = xOf (loopStart), b = xOf (loopEnd);
        g.setColour (loopColour.withAlpha (loopOn ? 0.22f : 0.10f));
        g.fillRect (a, ruler.getY(), b - a, lanes.getBottom() - ruler.getY());
        g.setColour (loopColour.withAlpha (loopOn ? 0.9f : 0.45f));
        g.fillRect (a, ruler.getY(), 1, lanes.getBottom() - ruler.getY());
        g.fillRect (b, ruler.getY(), 1, lanes.getBottom() - ruler.getY());
        loophandles::drawBar (g, ruler, a, b, loopColour, loopOn);
    }

    if (surface.tracks.empty())
    {
        g.setColour (ink.withAlpha (0.6f));
        g.setFont (Theme::font (14.0f));
        g.drawText ("No tracks yet. \"+ Track\" adds one; \"+ Sound\" puts a sound of the library on a track.", lanes, juce::Justification::centred, true);
    }

    // The blocks, the earlier first so that a later one lies over it; the selected one last.
    g.saveState();
    g.reduceClipRegion (lanes);
    // (The order and the fades come from `drawn`, worked out when the surface last changed.)
    const bool derived = drawn.order.size() == surface.placements.size();
    const auto clipNow = g.getClipBounds();
    if (derived)
        for (int i : drawn.order)
        {
            const auto& p = surface.placements[(size_t) i];
            const double in = drawn.fadeIn[(size_t) i];
            paintBlock (g, p, lanes, in > p.fadeIn + 0.01 ? in : 0.0);
        }

    // Fades and crossings: the line of each block's level at its ends.
    g.setColour (crossColour);
    for (size_t n = 0; derived && n < surface.placements.size(); ++n)
    {
        const double fadeInNow = drawn.fadeIn[n], fadeOutNow = drawn.fadeOut[n];
        if (fadeInNow * pixelsPerMs < 2.0 && fadeOutNow * pixelsPerMs < 2.0) continue;       // nothing to show: most blocks at most scales
        const auto& p = surface.placements[n];
        const auto b = blockBounds (p);
        if (b.isEmpty() || ! b.intersects (lanes) || ! b.intersects (clipNow)) continue;
        const bool crossedIn = fadeInNow > p.fadeIn + 0.01, crossedOut = fadeOutNow > p.fadeOut + 0.01;
        for (int end = 0; end < 2; ++end)
        {
            const double fade = end == 0 ? fadeInNow : fadeOutNow;
            const float width = (float) (fade * pixelsPerMs);
            if (width < 2.0f) continue;
            const bool equalPower = end == 0 ? crossedIn : crossedOut;
            juce::Path line;
            for (int i = 0; i <= 16; ++i)
            {
                const float t = (float) i / 16.0f;
                const float level = equalPower ? std::sin (t * juce::MathConstants<float>::halfPi) : t;
                const float x = end == 0 ? (float) b.getX() + t * width : (float) b.getRight() - t * width;
                const float y = (float) b.getBottom() - level * (float) b.getHeight();
                if (i == 0) line.startNewSubPath (x, y); else line.lineTo (x, y);
            }
            // What the fade takes away lies under a veil: the corner above the line.
            juce::Path corner (line);
            corner.lineTo (end == 0 ? (float) b.getX() : (float) b.getRight(), (float) b.getY());
            corner.closeSubPath();
            g.setColour (paper.withAlpha (0.6f));
            g.fillPath (corner);
            g.setColour (crossColour);
            g.strokePath (line, juce::PathStrokeType (1.6f));
        }
    }
    // The handles of the block under the mouse and of the selected one; a gain other than 0 dB always shows.
    for (const auto& p : surface.placements)
        if ((p.id == selected || p.id == hovered || std::abs (p.gainDb) > 0.049) && blockBounds (p).intersects (clipNow)) paintHandles (g, p);

    // A track that does not sound now (muted, or others are on solo) lies under a veil.
    bool anySolo = false;
    for (const auto& t : surface.tracks) anySolo = anySolo || t.solo;
    for (int i = 0; i < (int) surface.tracks.size(); ++i)
    {
        const auto& t = surface.tracks[(size_t) i];
        if (! (t.mute || (anySolo && ! t.solo))) continue;
        g.setColour (paper.withAlpha (0.6f));
        g.fillRect (lanes.getX(), trackTop (i), lanes.getWidth(), trackHeight - 1);
    }

    // The selected block's outline over everything, so that it shows also where another block lies over it.
    if (const auto* s = surface.find (selected))
    {
        g.setColour (chosen);
        g.drawRect (blockBounds (*s), 2);
    }

    // Stage 13a: the block the proportion strip measures has a dashed outline.
    if (surface.strip.shown)
        if (const auto* framed = surface.find (surface.frame().key))
        {
            const auto b = blockBounds (*framed).toFloat().reduced (1.0f);
            juce::Path outline, dashed;
            outline.addRectangle (b);
            const float dashes[] = { 6.0f, 4.0f };
            juce::PathStrokeType (1.6f).createDashedStroke (dashed, outline, dashes, 2);
            g.setColour (ink);
            g.fillPath (dashed);
        }

    // A sound dragged from the list: where it would land.
    if (ghostSnippet.isNotEmpty() && ghostTrack >= 0)
    {
        const int x0 = xOf (ghostMs), x1 = xOf (ghostMs + soundLength (ghostSnippet));
        const juce::Rectangle<int> ghost (x0, trackTop (ghostTrack) + 5, juce::jmax (3, x1 - x0), trackHeight - 11);
        g.setColour (Theme::accent.withAlpha (0.3f));
        g.fillRect (ghost);
        g.setColour (Theme::accent);
        g.drawRect (ghost, 2);
        if (const auto* info = project.find (ghostSnippet))
        {
            g.setColour (ink);
            g.setFont (Theme::font (11.5f, true));
            g.drawText (info->name, ghost.reduced (6, 2), juce::Justification::topLeft, false);
        }
    }
    g.restoreState();

    // Where a drag has caught on.
    if (snapLine >= 0.0)
    {
        g.setColour (chosen);
        g.fillRect (xOf (snapLine), ruler.getY(), 1, lanes.getBottom() - ruler.getY());
    }

    // Stage 13a: where the edge that is being moved lies in the strip's frame.
    if (readout.isNotEmpty())
    {
        g.setFont (Theme::font (11.5f, true));
        const int width = juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), readout) + 16;
        const auto area = ruler.getUnion (lanes);
        const int at = xOf (readoutMs);
        const int boxX = at + 10 + width <= area.getRight() ? at + 10 : juce::jmax (area.getX(), at - 10 - width);
        const juce::Rectangle<int> box (boxX, ruler.getBottom() + 5, width, 20);
        g.setColour (ink.withAlpha (0.92f));
        g.fillRoundedRectangle (box.toFloat(), 4.0f);
        g.setColour (paper);
        g.drawText (readout, box, juce::Justification::centred, false);
    }

    // The playhead.
    const int x = xOf (playhead);
    g.setColour (playColour);
    g.fillRect (x, ruler.getY(), 2, lanes.getBottom() - ruler.getY());
    juce::Path head;
    head.addTriangle ((float) x - 5.0f, (float) ruler.getY(), (float) x + 7.0f, (float) ruler.getY(), (float) x + 1.0f, (float) ruler.getY() + 9.0f);
    g.fillPath (head);
    if (isPlaying() && ! still) playheadflag::draw (g, playheadflag::bounds (x, ruler.getY(), ruler.getRight()), playhead, playColour);
    g.restoreState();
}
