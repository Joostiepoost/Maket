// SurfacePage.cpp — see SurfacePage.h.

#include "../Engine/Soundfont.h"
#include "SurfacePage.h"
#include "ContainerPicture.h"
#include "SearchField.h"
#include "Keys.h"
#include "LoopHandles.h"
#include "Theme.h"
#include "PlayheadFlag.h"
#include <algorithm>
#include <set>
#include <cmath>

namespace
{
    const juce::Colour paper (0xfffaf9f5), paperAlt (0xfff4f2ec), ink (0xff26262b), gridLine (0xffe1dfd8), playColour (0xff57de33), loopColour (0xffad7ab0);
    const juce::Colour card (0xffe6e2d5), cardSelected (0xfff2e4bd), chosen (0xff2f6fb7), crossColour (0xff2f6fb7);
    const juce::Colour noteCard (0xffdbe3ea);       // a block of notes is a shade of blue, a block of sound a shade of sand
    const juce::Colour containerCard (0xffe3dcec);  // a container a shade of violet (stage 13d)
    const juce::Colour linkedCard (0xffd6e7e2);     // one that is kept in the library a shade of green (stage 13e)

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
        // Stage 15f: the list searched by name, as in the Library.
        search.setTooltip ("Shows the snippets whose name holds what is typed here (every word of it, capitals and accents of no account), "
                           "each under its folders; a folder's name shows all that is in it. Escape empties the field.");
        search.onTyped = [this] { viewport.setViewPosition (0, 0); refresh(); };
        search.onDone = [this] { page.grabKeyboardFocus(); };
        addAndMakeVisible (search);
        viewport.setViewedComponent (&rows, false);
        viewport.setScrollBarsShown (true, false);
        viewport.setScrollBarThickness (10);
        addAndMakeVisible (viewport);
    }

    void refresh()
    {
        search.setVisible (! sounds().empty());
        rows.layout (juce::jmax (1, viewport.getMaximumVisibleWidth()));
        rows.repaint();
        repaint();
    }

    /** Stage 15f: what is typed in the search field; empty: the whole list shows. */
    juce::String searched() const       { return search.typed(); }
    void startSearch()                  { search.grabKeyboardFocus(); }

    std::vector<const maket::SnippetInfo*> sounds() const
    {
        std::vector<const maket::SnippetInfo*> list;
        if (page.project.isOpen())
            for (const auto& info : page.project.getSnippets()) list.push_back (&info);       // sounds and notes (stage 3e)
        return list;
    }

    /** Stage 13d.1: the list with the library's folders. A click on a folder opens or closes it here; that is not
        kept (the library's list keeps which folders are open), so `flipped` holds the folders that differ from it. */
    bool isOpen (const maket::SnippetFolder& folder) const      { return folder.open != (flipped.count (folder.id) > 0); }

    static constexpr int folderHeight = 24, indent = 12;

    int rowHeight() const       { return juce::jlimit (34, 150, juce::roundToInt ((float) getWidth() * 0.2f)) + captionHeight + 10; }

    void resized() override
    {
        viewport.setBounds (getLocalBounds().withTrimmedTop (headHeight).withTrimmedRight (1));
        search.setBounds (getLocalBounds().removeFromTop (headHeight).removeFromBottom (searchHeight).withTrimmedBottom (7).withTrimmedLeft (10).withTrimmedRight (10 + foundWidth));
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
        if (searched().isNotEmpty() && search.isVisible())
        {
            g.setColour (foundCount == 0 ? Theme::warning : Theme::textMuted);
            g.setFont (Theme::font (11.5f));
            g.drawText (foundCount == 0 ? juce::String ("none found") : juce::String (foundCount) + " found",
                        juce::Rectangle<int> (search.getRight() + 6, search.getY(), foundWidth - 6, search.getHeight()), juce::Justification::centredLeft, false);
        }
    }

    static constexpr int searchHeight = 31, headHeight = 72 + searchHeight, captionHeight = 20, foundWidth = 74;

private:
    struct Rows : public juce::Component, public juce::SettableTooltipClient
    {
        explicit Rows (Shelf& s) : shelf (s)      { setTooltip ("Drag onto a track; a double click puts it at the playhead, on the track clicked last"); }

        struct Placed { bool isFolder = false; juce::String id; int depth = 0, y = 0, height = 0; };
        std::vector<Placed> placed;

        void layout (int width)
        {
            placed.clear();
            int y = 0;
            if (shelf.page.project.isOpen())
            {
                const auto& folders = shelf.page.project.getFolders();
                const auto ids = shelf.page.project.snippetIds();
                // Stage 15f: with something typed in the search field, only what was found, its folders all open.
                const auto& library = shelf.page.project;
                const auto typed = shelf.searched();
                shelf.foundCount = 0;
                const auto shown = typed.isEmpty() ? folders.rows (ids, true)
                                                   : folders.rowsFound (ids, [&library] (const juce::String& id) { const auto* one = library.find (id); return one != nullptr ? one->name : juce::String(); },
                                                                        typed, &shelf.foundCount);
                // Every row, also of closed folders; then what lies in a folder that is closed here is left out.
                juce::StringArray hiddenUnder;
                for (const auto& row : shown)
                {
                    bool hidden = false;
                    const auto inFolder = row.isFolder ? (folders.find (row.id) != nullptr ? folders.find (row.id)->parent : juce::String()) : folders.folderOf (row.id);
                    for (const auto& closed : hiddenUnder) hidden = hidden || folders.isInside (inFolder, closed);
                    if (row.isFolder && ! hidden)
                        if (const auto* folder = folders.find (row.id); folder != nullptr && typed.isEmpty() && ! shelf.isOpen (*folder)) hiddenUnder.add (row.id);
                    if (hidden) continue;
                    const int height = row.isFolder ? folderHeight : shelf.rowHeight();
                    placed.push_back ({ row.isFolder, row.id, row.depth, y, height });
                    y += height;
                }
            }
            setSize (width, juce::jmax (1, y));
        }

        const Placed* at (int y) const
        {
            for (const auto& p : placed) if (y >= p.y && y < p.y + p.height) return &p;
            return nullptr;
        }

        void paint (juce::Graphics& g) override
        {
            const auto clip = g.getClipBounds();
            const auto& library = shelf.page.project;
            const auto ids = library.snippetIds();
            for (const auto& p : placed)
            {
                const int x = p.depth * indent, width = getWidth() - x, height = p.height;
                const juce::Rectangle<int> row (x, p.y, width, height);
                if (! row.intersects (clip)) continue;
                if (p.isFolder)
                {
                    const auto* folder = library.getFolders().find (p.id);
                    if (folder == nullptr) continue;
                    g.setColour (Theme::header.withAlpha (0.55f));
                    g.fillRect (row);
                    // Stage 15f: the folder's colour, as in the Library's list.
                    if (const auto value = maket::SnippetFolders::colourValue (library.getFolders().colourOfFolder (folder->id)); value != 0)
                    {
                        g.setColour (juce::Colour (value).withAlpha (0.22f));
                        g.fillRect (row);
                        g.setColour (juce::Colour (value));
                        g.fillRect (x, p.y, 4, height - 1);
                    }
                    juce::Path triangle;
                    const float cx = (float) x + 13.0f, cy = (float) p.y + (float) height * 0.5f;
                    if (shelf.isOpen (*folder) || shelf.searched().isNotEmpty()) triangle.addTriangle (cx - 4.5f, cy - 2.5f, cx + 4.5f, cy - 2.5f, cx, cy + 3.5f);
                    else                        triangle.addTriangle (cx - 2.5f, cy - 4.5f, cx - 2.5f, cy + 4.5f, cx + 3.5f, cy);
                    g.setColour (Theme::textMuted);
                    g.fillPath (triangle);
                    auto text = row.withTrimmedLeft (24).withTrimmedRight (10);
                    g.setFont (Theme::font (11.0f));
                    g.drawText (juce::String (library.getFolders().count (folder->id, ids)), text.removeFromRight (30), juce::Justification::centredRight, false);
                    g.setColour (Theme::text);
                    g.setFont (Theme::font (12.0f, true));
                    g.drawText (folder->name, text, juce::Justification::centredLeft, true);
                    g.setColour (Theme::line.withAlpha (0.6f));
                    g.fillRect (x, p.y + height - 1, width, 1);
                    continue;
                }
                const auto* found = library.find (p.id);
                if (found == nullptr) continue;
                const auto& info = *found;
                if (info.id == pressed) { g.setColour (Theme::accent.withAlpha (0.16f)); g.fillRect (row); }
                if (const auto value = maket::SnippetFolders::colourValue (library.getFolders().colourOfSnippet (info.id)); value != 0)
                {
                    g.setColour (juce::Colour (value));
                    g.fillRect (x, p.y, 4, height - 1);
                }

                // The small picture: from the lowest to the highest value, column by column (as in the library's list).
                const juce::Rectangle<float> mini ((float) x + 10.0f, (float) row.getY() + 7.0f, (float) width - 20.0f, (float) (height - captionHeight - 10));
                g.setColour (paper);
                g.fillRoundedRectangle (mini, 3.0f);
                const auto inner = mini.reduced (4.0f, 4.0f);
                if (info.isContainer())
                {
                    // Stage 13e: a container of the library, as its blocks on its tracks.
                    if (const auto* inside = library.containerOf (info.id))
                        containerpicture::paint (g, inner, *inside, [&library] (const juce::String& id) { const auto* s = library.find (id); return s != nullptr && s->isNotes(); }, ink);
                }
                else if (! info.isAudio())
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
                    const float cx = inner.getX() + inner.getWidth() * (float) c / (float) columns;
                    const float top = middle - info.overview[(size_t) c * 2 + 1] * half, bottom = middle - info.overview[(size_t) c * 2] * half;
                    g.fillRect (cx, top, juce::jmax (1.0f, inner.getWidth() / (float) columns), juce::jmax (1.0f, bottom - top));
                }
                auto caption = row.withTrimmedTop (height - captionHeight - 2).withHeight (captionHeight).reduced (12, 0);
                g.setColour (Theme::textMuted);
                g.setFont (Theme::font (11.5f));
                g.drawText (timeText (info.length, true), caption.removeFromRight (58), juce::Justification::centredRight, false);
                g.setColour (Theme::text);
                g.setFont (Theme::font (12.5f));
                if (info.isContainer())
                {
                    juce::Path diamond;
                    const auto mark = caption.removeFromLeft (13).toFloat();
                    const float cx = mark.getX() + 4.5f, cy = mark.getCentreY();
                    diamond.addQuadrilateral (cx, cy - 4.5f, cx + 4.5f, cy, cx, cy + 4.5f, cx - 4.5f, cy);
                    g.fillPath (diamond);
                }
                g.drawText (info.name, caption, juce::Justification::centredLeft, true);
            }
        }

        /** The snippet under `y`; empty on a folder or under the list. */
        juce::String idAt (int y) const
        {
            const auto* p = at (y);
            return p != nullptr && ! p->isFolder ? p->id : juce::String();
        }

        /** A click on a folder opens or closes it. */
        bool folderClicked (int y)
        {
            const auto* p = at (y);
            if (p == nullptr || ! p->isFolder) return false;
            if (shelf.searched().isNotEmpty()) return true;        // (while a search shows, folders are open as they are)
            const auto id = p->id;
            if (shelf.flipped.count (id) > 0) shelf.flipped.erase (id); else shelf.flipped.insert (id);
            shelf.refresh();
            return true;
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            dragging = false;
            if (folderClicked (e.y)) { pressed.clear(); return; }
            pressed = idAt (e.y);
            repaint();
        }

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
    std::set<juce::String> flipped;
    int foundCount = 0;             // stage 15f: how many snippets the search shows
    Rows rows;
    SearchField search;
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
    setUpStrip();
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
        selection.clear();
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
    selection.clear();
    notice.clear();
    noticeIsProblem = false;
    playhead = playedFrom = 0.0;
    loopStart = loopEnd = 0.0;
    loopOn = false;
    scrollY = 0;

    const auto read = project.loadSurface (root);
    path.clear();
    surface = root;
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
    commitLevel();
    const auto written = project.saveSurface (root);
    if (written.failed()) setNotice (written.getErrorMessage(), true);
}

//==============================================================================
// Stage 13d: containers. `surface` is the level that is shown; `root` holds everything.

double SurfacePage::wholeOf (const maket::Placement& p) const
{
    return p.isContainer() ? p.inside->length() : soundLength (p.snippetId);
}

void SurfacePage::commitLevel()
{
    if (path.isEmpty()) { root = surface; return; }
    // The level goes back into its container, and every container on the way up follows its inside.
    std::vector<maket::Placement*> chain;
    auto* level = &root;
    for (const auto& id : path)
    {
        auto* c = level->find (id);
        if (c == nullptr || ! c->isContainer()) return;       // (cannot be: the levels above do not change while this one is shown)
        chain.push_back (c);
        level = &*c->inside;
    }
    std::vector<double> before;
    for (const auto* c : chain) before.push_back (c->inside->length());
    *level = surface;
    for (int i = (int) chain.size(); --i >= 0;) maket::Surface::followInside (*chain[(size_t) i], before[(size_t) i]);

    // Stage 13e: a container on the way up that is kept in the library gives what it holds now to its snippet (the
    // innermost first), and every other block of that snippet, wherever it lies, takes it from there.
    bool anyLinked = false;
    for (int i = (int) chain.size(); --i >= 0;)
    {
        const auto* c = chain[(size_t) i];
        if (! c->isLinked()) continue;
        anyLinked = true;
        if (onContainerEdited)
            if (const auto wrong = onContainerEdited (c->link, *c->inside); wrong.isNotEmpty()) setNotice (wrong, true);
    }
    if (anyLinked) project.resolveLinks (root);         // (after this the pointers of `chain` hold no more)
}

juce::String SurfacePage::levelOwner() const
{
    juce::String owner;
    const auto* level = &root;
    for (const auto& id : path)
    {
        const auto* c = level->find (id);
        if (c == nullptr || ! c->isContainer()) break;
        if (c->isLinked()) owner = c->link;
        level = &*c->inside;
    }
    return owner;
}

bool SurfacePage::canKeepInLibrary() const
{
    const auto* p = onlySelected();
    return p != nullptr && p->isContainer() && ! p->isLinked();
}

void SurfacePage::keepSelectedInLibrary()
{
    if (! canKeepInLibrary() || ! onKeepContainer) return;
    endGesture();
    const auto id = selection[0];
    const auto* p = surface.find (id);
    if (p == nullptr) return;
    const auto name = p->name;
    const auto kept = onKeepContainer (name, *p->inside);
    if (kept.isEmpty()) return;                         // (the library said why)
    edit ([&] { if (auto* block = surface.find (id)) block->link = kept; });
    shelf->refresh();
    setNotice ("\"" + name + "\" is in the library now", false);
}

//==============================================================================
// Stage 14a: the render.

bool SurfacePage::canRender() const
{
    return project.isOpen() && (! surface.placements.empty() || ! root.placements.empty());
}

void SurfacePage::showRenderWindow()
{
    if (! canRender() || ! onRender) return;
    endGesture();
    // What can be rendered now; the choice that is likeliest stands first in the list's selection.
    auto whats = std::make_shared<std::vector<RenderWhat>>();
    juce::StringArray labels;
    int likeliest = 0;
    labels.add ("The whole surface");
    whats->push_back (RenderWhat::surface);
    if (! path.isEmpty())
    {
        juce::String shown;
        const auto* level = &root;
        for (const auto& id : path)
        {
            const auto* c = level->find (id);
            if (c == nullptr || ! c->isContainer()) break;
            shown = c->name;
            level = &*c->inside;
        }
        labels.add ("The container that is shown: " + shown);
        whats->push_back (RenderWhat::level);
        likeliest = (int) whats->size() - 1;
    }
    if (loopEnd - loopStart >= maket::Surface::shortestBlock)
    {
        labels.add ("The loop's stretch of time, " + timeText (loopStart, true) + " to " + timeText (loopEnd, true));
        whats->push_back (RenderWhat::loop);
    }
    if (! selection.isEmpty())
    {
        labels.add (selection.size() == 1 ? juce::String ("The selected block") : "The " + juce::String (selection.size()) + " selected blocks");
        whats->push_back (RenderWhat::blocks);
        likeliest = (int) whats->size() - 1;
    }

    auto* w = new juce::AlertWindow ("Render",
                                     "Writes what the blocks hold out as one snippet of notes, in the folder \"" + maket::Project::rendersFolderName() + "\" of the library: "
                                     "a new starting point, to work on here or to export. The notes stand where they sound, one voice for every voice name; every sound "
                                     "becomes a placeholder note with its name in slot 1; what is muted is left out. The surface stays as it is, unless the last choice says otherwise.",
                                     juce::MessageBoxIconType::NoIcon);
    w->addComboBox ("what", labels, "What");
    w->addTextEditor ("name", "", "Name (left empty: named after what is rendered)");
    w->addComboBox ("markers", { "A marker with the name of each block, where it begins", "No markers for the blocks" }, "Markers");
    w->addComboBox ("place", { "The surface stays as it is", "One block of the render takes the place of the blocks of notes" }, "And then");      // stage 14b
    if (auto* box = w->getComboBoxComponent ("what")) box->setSelectedItemIndex (likeliest, juce::dontSendNotification);
    w->addButton ("Render", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<SurfacePage> (this), w, whats] (int result)
    {
        if (result != 1 || safe == nullptr) return;
        const int picked = juce::jlimit (0, (int) whats->size() - 1, w->getComboBoxComponent ("what")->getSelectedItemIndex());
        safe->renderNow ((*whats)[(size_t) picked], w->getTextEditorContents ("name"), w->getComboBoxComponent ("markers")->getSelectedItemIndex() == 0,
                         w->getComboBoxComponent ("place")->getSelectedItemIndex() == 1);
    }), true);
    if (auto* name = w->getTextEditor ("name")) name->grabKeyboardFocus();
}

void SurfacePage::renderNow (RenderWhat what, const juce::String& typedName, bool blockMarkers, bool inPlace)
{
    if (! project.isOpen() || ! onRender) return;
    endGesture();
    commitLevel();              // (the whole surface as it is now, with what was changed on the level that is shown)
    maket::render::Request request;
    request.blockMarkers = blockMarkers;
    const maket::Surface* level = what == RenderWhat::surface ? &root : &surface;
    auto name = typedName.trim();
    juce::String named;
    if (what == RenderWhat::blocks)
    {
        request.blocks = selection;
        if (const auto* first = selection.isEmpty() ? nullptr : surface.find (selection[0]))
        {
            const auto* info = first->isContainer() ? nullptr : project.find (first->snippetId);
            named = first->isContainer() ? first->name : info != nullptr ? info->name : juce::String();
            if (selection.size() > 1) named << " and " << (selection.size() - 1) << " more";
        }
    }
    else if (what == RenderWhat::loop)
    {
        request.hasRange = true;
        request.from = loopStart;
        request.to = loopEnd;
        named = juce::String (loopStart / 1000.0, 1) + " to " + juce::String (loopEnd / 1000.0, 1) + " s";
    }
    else if (what == RenderWhat::level)
    {
        const auto* at = &root;
        for (const auto& id : path)
        {
            const auto* c = at->find (id);
            if (c == nullptr || ! c->isContainer()) break;
            named = c->name;
            at = &*c->inside;
        }
    }
    else named = project.getName();
    if (name.isEmpty()) name = (named.isNotEmpty() ? named + " " : juce::String()) + "render";

    // Stage 14b, "and put it in their place": the blocks of notes that are heard give way to one block of the render.
    // A stretch of time cuts through blocks, so nothing can stand for them; a container with sound in it stays.
    juce::StringArray replaced, leftOut;
    juce::String notPlaced;
    if (inPlace && what == RenderWhat::loop) notPlaced = "Not put in their place: a stretch of time cuts through blocks.";
    else if (inPlace)
    {
        const auto asPlaced = maket::render::forPlacing (*level, request, [this] (const juce::String& id) { return isNotes (id); }, replaced, leftOut);
        if (replaced.isEmpty()) notPlaced = "Not put in their place: no block of notes that is heard is among them.";
        else request = asPlaced;
    }

    auto rendered = maket::render::render (*level, request, project.renderSources());
    if (rendered.isEmpty()) { setNotice ("Nothing to render there: no notes, no sound", true); return; }
    if (! leftOut.isEmpty() && ! replaced.isEmpty())
        rendered.remarks.add ((leftOut.size() == 1 ? "The container \"" + leftOut[0] + "\" holds sound: it" : "These containers hold sound: " + leftOut.joinIntoString (", ") + ". They")
                              + " stayed as " + (leftOut.size() == 1 ? "it is" : "they are") + " and out of the render.");
    if (notPlaced.isNotEmpty()) rendered.remarks.add (notPlaced);
    maket::render::Order order;
    order.known = true;
    order.level = what == RenderWhat::surface ? juce::StringArray() : path;
    order.request = request;
    order.origin = rendered.origin;
    const auto id = onRender (name, rendered, order, ! replaced.isEmpty());
    if (id.isEmpty()) return;
    shelf->refresh();
    if (replaced.isEmpty()) return;

    // The render's block, on the level it was rendered from. (The whole surface rendered from inside a container:
    // the block goes onto the surface itself, so the surface is shown first.)
    if (what == RenderWhat::surface && ! path.isEmpty()) goUp (0);
    const auto* info = project.find (id);
    const double length = info != nullptr ? info->length : rendered.length;
    juce::String made;
    edit ([&] { made = maket::render::putInPlace (surface, replaced, id, rendered.origin, length); selection.clear(); if (made.isNotEmpty()) selection.add (made); });
    setNotice (juce::String (replaced.size()) + (replaced.size() == 1 ? " block gave way" : " blocks gave way") + " to one block of the render", false);
}

void SurfacePage::showBlock (const juce::StringArray& containers, const juce::String& blockId)
{
    if (! project.isOpen()) return;
    if (! path.isEmpty()) goUp (0);
    for (const auto& id : containers)
    {
        const auto* c = surface.find (id);
        if (c == nullptr || ! c->isContainer()) { setNotice ("A container on the way to that block is no longer there", true); return; }
        goInside (id);
    }
    const auto* p = surface.find (blockId);
    if (p == nullptr) { setNotice ("That block is no longer on the build surface", true); return; }
    select (blockId);
    playhead = p->start;                // (the place is easy to find: the playhead stands where the block begins)
    zoomToFit();
    const auto* info = p->isContainer() ? nullptr : project.find (p->snippetId);
    setNotice ("The block \"" + (p->isContainer() ? p->name : info != nullptr ? info->name : juce::String()) + "\" is selected", false);
}

void SurfacePage::showContainerSnippet (const juce::String& snippetId)
{
    const auto* info = project.find (snippetId);
    if (info == nullptr || ! info->isContainer()) return;
    if (! path.isEmpty()) goUp (0);
    for (const auto& p : surface.placements)
        if (p.link == snippetId) { select (p.id); goInside (p.id); return; }
    setNotice ("Drag \"" + info->name + "\" onto a track to look inside it", false);
}

bool SurfacePage::canMakeUnique() const
{
    const auto* p = onlySelected();
    return p != nullptr && p->isLinked();
}

void SurfacePage::makeSelectedUnique()
{
    if (! canMakeUnique()) return;
    const auto id = selection[0];
    juce::String name;
    edit ([&]
    {
        auto* block = surface.find (id);
        if (block == nullptr) return;
        name = block->name;
        block->link.clear();
        block->name = name + " variant";
        block->inside->name = block->name;
    });
    setNotice ("\"" + name + " variant\": a container of its own now", false);
}

void SurfacePage::showLevel()
{
    if (auto* level = root.levelAt (path)) surface = *level;
    else { path.clear(); surface = root; }
    undoStack.clear();
    redoStack.clear();
    currentTrack = surface.tracks.empty() ? juce::String() : surface.tracks.front().id;
    playhead = playedFrom = 0.0;
    loopStart = loopEnd = 0.0;
    loopOn = false;
    scrollY = 0;
    rebuild();
    syncHeaders();
    resized();
    zoomToFit();
    showSelection();
    updateBar();
    if (onChanged) onChanged();
}

bool SurfacePage::canUngroup() const
{
    if (selection.size() != 1) return false;
    const auto* p = surface.find (selection[0]);
    return p != nullptr && p->isContainer();
}

void SurfacePage::groupSelected()
{
    if (selection.isEmpty()) return;
    juce::String made;
    const auto ids = selection;
    edit ([&] { made = surface.group (ids); selection.clear(); if (made.isNotEmpty()) selection.add (made); });
    if (const auto* c = surface.find (made))
        setNotice (juce::String (ids.size()) + (ids.size() == 1 ? " block" : " blocks") + " grouped into \"" + c->name + "\"", false);
}

void SurfacePage::ungroupSelected()
{
    if (! canUngroup()) return;
    const auto id = selection[0];
    juce::StringArray blocks;
    edit ([&] { blocks = surface.ungroup (id, [this] (const juce::String& snippet) { return isNotes (snippet); }); selection = blocks; });
}

void SurfacePage::goInside (const juce::String& containerId)
{
    const auto* c = surface.find (containerId);
    if (c == nullptr || ! c->isContainer()) return;
    const auto name = c->name;
    const auto link = c->link;
    endGesture();
    if (playing) stopPlaying();
    save();
    path.add (containerId);
    selection.clear();
    showLevel();
    const auto up = keys::signs (bindings, "surface.up");
    // Stage 13e: inside a container of the library a change is a change in every block of it.
    const int blocks = link.isNotEmpty() ? root.countLinks (link) : 0;
    // (The line is short: the name and the count of blocks are in the title line above it.)
    if (blocks > 1) setNotice (blocks == 2 ? juce::String ("A change here is a change in both blocks") : "A change here is a change in all " + juce::String (blocks) + " blocks", false);
    else setNotice ("Inside \"" + name + "\"" + juce::String::fromUTF8 ("  \xc2\xb7  ") + (up.isNotEmpty() ? up + " goes back" : juce::String ("a name at the top goes back")), false);
}

void SurfacePage::goUp (int toDepth)
{
    if (toDepth < 0 || toDepth >= path.size()) return;
    endGesture();
    if (playing) stopPlaying();
    save();                                         // (the containers on the way up take the length of their inside)
    const auto cameFrom = path[toDepth];
    while (path.size() > toDepth) path.remove (path.size() - 1);
    selection.clear();
    showLevel();
    setNotice ({}, false);
    if (surface.find (cameFrom) != nullptr) select (cameFrom);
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
    if (info != nullptr && info->isNotes())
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
    return info != nullptr && info->isNotes();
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
    // Stage 13d: what plays is the level without its containers: every block of their insides where it sounds.
    const auto flat = surface.flattened ([this] (const juce::String& id) { return isNotes (id); });
    bool anySolo = false;
    for (const auto& t : flat.tracks) anySolo = anySolo || t.solo;
    std::vector<maket::NoteBlock> blocks;
    for (const auto& p : flat.placements)
    {
        const int track = flat.trackIndex (p.trackId);
        if (track < 0 || ! isNotes (p.snippetId)) continue;
        const auto& t = flat.tracks[(size_t) track];
        if (t.mute || (anySolo && ! t.solo)) continue;
        if (auto roll = rollOf (p.snippetId)) blocks.push_back ({ roll, p.start, p.offset, p.length, {}, p.scale });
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
        if (p.isContainer()) continue;
        if (isNotes (p.snippetId)) rollOf (p.snippetId);
        else soundOf (p.snippetId);
    }
    // Stage 13d: the level without its containers plays.
    const auto flat = surface.flattened ([this] (const juce::String& id) { return isNotes (id); });
    for (const auto& p : flat.placements)
    {
        if (isNotes (p.snippetId)) { rollOf (p.snippetId); notesEnd = juce::jmax (notesEnd, p.end()); }
        else soundOf (p.snippetId);
    }
    engine.setArrangement (maket::buildArrangement (flat, project.getSampleRate(), [this] (const juce::String& id) { return soundOf (id); }, notesEnd));
    derive();
}

void SurfacePage::derive()
{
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
        const auto& p = surface.placements[(size_t) i];
        if (p.isContainer()) { drawn.fadeIn[(size_t) i] = juce::jmin (p.fadeIn, p.length); drawn.fadeOut[(size_t) i] = juce::jmin (p.fadeOut, p.length); }
    }
}

void SurfacePage::snippetChanged (const juce::String& id)
{
    if (! project.isOpen()) return;
    sounds.erase (id);
    rolls.erase (id);
    commitLevel();
    bool changed = false;
    // A snippet that became shorter: its blocks keep within it. (Stage 13d: on every level, also inside the
    // containers; a container that showed all of its inside still does.)
    const auto* info = project.find (id);
    if (info != nullptr && ! info->isContainer())
    {
        const double length = isNotes (id) ? soundLength (id) : soundOf (id) != nullptr ? soundOf (id)->lengthMs() : 0.0;
        if (length > 0.0) changed = root.fitToSnippet (id, length);
    }
    // Stage 13e: the blocks of the library's containers take what their snippets hold and are called now (a block
    // of a notes snippet inside one may have been fitted there; a container snippet may have been renamed, or
    // taken out of the library, which leaves its blocks as containers of their own).
    juce::StringArray links;
    root.addLinksTo (links);
    if (! links.isEmpty())
    {
        project.resolveLinks (root);
        changed = true;
    }
    if (changed)
    {
        if (auto* level = root.levelAt (path)) surface = *level;
        else { path.clear(); surface = root; }
        for (int i = selection.size(); --i >= 0;) if (surface.find (selection[i]) == nullptr) selection.remove (i);
        const auto written = project.saveSurface (root);
        if (written.failed()) setNotice (written.getErrorMessage(), true);
    }
    shelf->refresh();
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
    project.resolveLinks (surface);         // (stage 13e: a container of the library may have changed since that state was kept)
    for (int i = selection.size(); --i >= 0;) if (surface.find (selection[i]) == nullptr) selection.remove (i);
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
    setSelection (placementId.isEmpty() ? juce::StringArray() : juce::StringArray (placementId));
}

void SurfacePage::setSelection (const juce::StringArray& placementIds)
{
    juce::StringArray next;
    for (const auto& id : placementIds) if (surface.find (id) != nullptr) next.addIfNotAlreadyThere (id);
    if (next == selection) return;
    selection = next;
    showSelection();
    repaint();
    if (onChanged) onChanged();
}

const maket::Placement* SurfacePage::onlySelected() const
{
    return selection.size() == 1 ? surface.find (selection[0]) : nullptr;
}

void SurfacePage::selectAll()
{
    juce::StringArray all;
    for (const auto& p : surface.placements) all.add (p.id);
    setSelection (all);
}

double SurfacePage::typedTime (const juce::String& text, bool asLength) const
{
    const auto* p = onlySelected();
    return surface.typedTime (text, asLength, p != nullptr ? p->id : juce::String());
}

void SurfacePage::showSelection()
{
    if (selection.isEmpty()) { if (clearDetail) clearDetail(); return; }
    if (! showFields) return;
    using Field = Inspector::Field;
    std::vector<Field> fields;
    juce::Component::SafePointer<SurfacePage> safe (this);
    const auto f = surface.frame();
    const bool stripMeasures = surface.strip.shown && f.isValid();
    const auto& dens = surface.strip.denominators;
    namespace pr = maket::proportion;
    const juce::String notATime = stripMeasures ? "Type a time (1'05.455\", 65.455), or a proportion of " + frameName (f) + " (1/3, golden, a mark's name)."
                                                : juce::String ("Type a time: 1'05.455\", 1:05.455 or 65.455 (seconds).");

    // --- Several blocks: where they lie together; their beginning can be typed, and they move as one. ---
    if (selection.size() > 1)
    {
        double first = 0.0, last = 0.0;
        juce::StringArray onTracks;
        bool any = false;
        for (const auto& id : selection)
            if (const auto* p = surface.find (id))
            {
                first = any ? juce::jmin (first, p->start) : p->start;
                last = any ? juce::jmax (last, p->end()) : p->end();
                any = true;
                const int track = surface.trackIndex (p->trackId);
                if (track >= 0) onTracks.addIfNotAlreadyThere (surface.tracks[(size_t) track].name);
            }
        fields.push_back ({ "Begin at", preciseTime (first), [safe, notATime] (const juce::String& typed) -> juce::String
        {
            if (safe == nullptr) return {};
            const double ms = safe->surface.typedTime (typed, false, {});
            if (ms < 0.0) return notATime;
            double start = 0.0;
            bool found = false;
            for (const auto& id : safe->selection)
                if (const auto* p = safe->surface.find (id)) { start = found ? juce::jmin (start, p->start) : p->start; found = true; }
            if (! found) return {};
            const auto ids = safe->selection;
            safe->edit ([&] { for (const auto& id : ids) if (auto* p = safe->surface.find (id)) p->start = juce::jmax (0.0, p->start + (ms - start)); });
            return {};
        } });
        fields.push_back ({ "End at", preciseTime (last), nullptr });
        fields.push_back ({ "Together", preciseTime (last - first), nullptr });
        if (stripMeasures)
        {
            // (three short lines, as for one block: a field shows one line)
            const auto in = frameName (f);
            if (last <= f.start + 1.0e-6 || first >= f.end() - 1.0e-6) fields.push_back ({ "In " + in, first < f.start ? "before it" : "after it", nullptr });
            else
            {
                fields.push_back ({ "Begin in " + in + " at", pr::describe (f.proportionOf (first), dens), nullptr });
                fields.push_back ({ "End in " + in + " at", pr::describe (f.proportionOf (last), dens), nullptr });
                fields.push_back ({ "Their part of " + in, pr::describe ((last - first) / f.length, dens), nullptr });
            }
        }
        showFields (juce::String (selection.size()) + " blocks", onTracks.size() == 1 ? "on " + onTracks[0] : "on " + juce::String (onTracks.size()) + " tracks", std::move (fields),
                    "They move, are duplicated and are removed together. Typing where they begin moves them as one.\n\n"
                    "A click on one of them selects it alone; " + keys::mouseSigns (bindings, "mouse.surface.add") + "-click takes one out or adds one.");
        return;
    }

    // --- One block. ---
    const auto* p = surface.find (selection[0]);
    if (p == nullptr) { if (clearDetail) clearDetail(); return; }
    const auto id = p->id;
    const auto* info = project.find (p->snippetId);
    const int track = surface.trackIndex (p->trackId);
    const double whole = wholeOf (*p);
    const bool notes = isNotes (p->snippetId);
    const bool container = p->isContainer();        // stage 13d
    // How long the block can be from where it begins in its snippet (stage 13c: at its scale; a stretch block has no such limit).
    const double most = p->stretch ? 0.0 : whole > 0.0 ? (whole - p->offset) * p->scale : 0.0;
    const juce::String tooLong = juce::String (container ? "Its inside" : notes ? "The roll" : "The sound") + " has only " + preciseTime (most) + " from where this block begins in it"
                               + (juce::approximatelyEqual (p->scale, 1.0) ? juce::String() : " at " + maket::Surface::scaleText (p->scale)) + ".";

    fields.push_back ({ "Starts at", preciseTime (p->start), [safe, id, notATime] (const juce::String& typed) -> juce::String
    {
        if (safe == nullptr) return {};
        const double ms = safe->typedTime (typed, false);
        if (ms < 0.0) return notATime;
        juce::String wrong;
        safe->edit ([&] { wrong = safe->surface.setStart (id, ms); });
        return wrong;
    } });
    fields.push_back ({ "Ends at", preciseTime (p->end()), [safe, id, notATime, most, tooLong] (const juce::String& typed) -> juce::String
    {
        if (safe == nullptr) return {};
        const auto* block = safe->surface.find (id);
        const double ms = safe->typedTime (typed, false);
        if (ms < 0.0 || block == nullptr) return notATime;
        if (ms < block->start + maket::Surface::shortestBlock) return "A block ends after it starts.";
        if (most > 0.0 && ms - block->start > most + 0.0005) return tooLong;
        const double length = ms - block->start;
        juce::String wrong;
        safe->edit ([&] { wrong = safe->surface.setLength (id, length, most); });
        return wrong;
    } });
    fields.push_back ({ "Length", preciseTime (p->length), [safe, id, notATime, most, tooLong] (const juce::String& typed) -> juce::String
    {
        if (safe == nullptr) return {};
        const double ms = safe->typedTime (typed, true);
        if (ms < 0.0) return notATime;
        if (most > 0.0 && ms > most + 0.0005) return tooLong;
        juce::String wrong;
        safe->edit ([&] { wrong = safe->surface.setLength (id, ms, most); });
        return wrong;
    } });
    if (container && p->isLinked())
        fields.insert (fields.begin(), { "Name", p->name });       // stage 13e: the snippet's name, changed in the library
    else if (container)
    {
        fields.insert (fields.begin(), { "Name", p->name, [safe, id] (const juce::String& typed) -> juce::String
        {
            if (safe == nullptr) return {};
            if (typed.trim().isEmpty()) return juce::String ("A container has a name.");
            safe->edit ([&] { if (auto* block = safe->surface.find (id)) { block->name = typed.trim(); block->inside->name = block->name; } });
            return {};
        } });
    }
    // (Mute is there for every block: a block that comes out of a muted container is muted too, and can be let sound again.)
    fields.push_back ({ "Muted", p->mute ? "yes" : "no", [safe, id] (const juce::String& word) -> juce::String
    {
        if (safe == nullptr) return {};
        safe->edit ([&] { if (auto* block = safe->surface.find (id)) block->mute = word == "yes"; });
        return {};
    }, juce::StringArray { "no", "yes" } });
    if (notes || container)
    {
        // Stage 13c: the two kinds of Projet, and the scale.
        const juce::StringArray kinds { "window", "stretch" };
        fields.push_back ({ "Kind", p->stretch ? "stretch" : "window", [safe, id] (const juce::String& word) -> juce::String
        {
            if (safe == nullptr) return {};
            safe->edit ([&] { safe->surface.setStretch (id, word == "stretch"); });
            return {};
        }, kinds });
        fields.push_back ({ "Scale", maket::Surface::scaleText (p->scale), [safe, id] (const juce::String& typed) -> juce::String
        {
            if (safe == nullptr) return {};
            const double scale = maket::Surface::typedScale (typed);
            if (scale <= 0.0) return juce::String ("Type a scale: 1.5, 150 % or 3/2 (1 is its own tempo).");
            juce::String wrong;
            safe->edit ([&] { wrong = safe->surface.setScale (id, scale); });
            return wrong;
        } });
    }
    if (! notes)
    {
        const auto dB = [] (double v) { return (v > 0.0 ? "+" : "") + juce::String (v, 1) + " dB"; };
        const auto plainTime = [] (const juce::String& typed) { return maket::timeFromText (typed); };
        fields.push_back ({ "Gain", dB (p->gainDb), [safe, id] (const juce::String& typed) -> juce::String
        {
            if (safe == nullptr) return {};
            auto text = typed.trim().replaceCharacter (',', '.').upToFirstOccurrenceOf ("d", false, true).trim();
            if (text.startsWith ("+")) text = text.substring (1).trim();
            if (text.isEmpty() || ! text.containsOnly ("-0123456789.") || text.lastIndexOfChar ('-') > 0 || text.retainCharacters (".").length() > 1)
                return juce::String ("Type a number of dB: -3.5, +2 or 0.");
            juce::String wrong;
            const double value = text.getDoubleValue();
            safe->edit ([&] { wrong = safe->surface.setGain (id, value); });
            return wrong;
        } });
        fields.push_back ({ "Fade in", preciseTime (p->fadeIn), [safe, id, plainTime] (const juce::String& typed) -> juce::String
        {
            if (safe == nullptr) return {};
            const auto* block = safe->surface.find (id);
            const double ms = plainTime (typed);
            if (ms < 0.0 || block == nullptr) return juce::String ("Type a time: 0.25 (seconds) or 0'00.250\".");
            juce::String wrong;
            const double out = block->fadeOut;
            safe->edit ([&] { wrong = safe->surface.setFades (id, ms, out); });
            return wrong;
        } });
        fields.push_back ({ "Fade out", preciseTime (p->fadeOut), [safe, id, plainTime] (const juce::String& typed) -> juce::String
        {
            if (safe == nullptr) return {};
            const auto* block = safe->surface.find (id);
            const double ms = plainTime (typed);
            if (ms < 0.0 || block == nullptr) return juce::String ("Type a time: 0.25 (seconds) or 0'00.250\".");
            juce::String wrong;
            const double in = block->fadeIn;
            safe->edit ([&] { wrong = safe->surface.setFades (id, in, ms); });
            return wrong;
        } });
    }
    // Stage 13a: where it lies in the frame the proportion strip measures (not when it is that frame itself).
    if (stripMeasures && f.key != p->id)
    {
        const bool outside = p->end() <= f.start + 1.0e-6 || p->start >= f.end() - 1.0e-6;
        const auto in = frameName (f);
        if (outside) fields.push_back ({ "In " + in, p->start < f.start ? "before it" : "after it", nullptr });
        else
        {
            fields.push_back ({ "Begins in " + in + " at", pr::describe (f.proportionOf (p->start), dens), nullptr });
            fields.push_back ({ "Ends in " + in + " at", pr::describe (f.proportionOf (p->end()), dens), nullptr });
            fields.push_back ({ "Its part of " + in, pr::describe (p->length / f.length, dens), nullptr });
        }
    }

    juce::String note = juce::String (notes ? "Part of its roll: " : "Part of its sound: ")
                      + (whole <= 0.0 ? juce::String ("its snippet is not in the library: the block is silent")
                         : p->offset < 0.5 && p->inner() > whole - 0.5 ? juce::String (notes ? "the whole roll (" : "the whole sound (") + preciseTime (whole) + ")"
                                                                      : "from " + preciseTime (p->offset) + " to " + preciseTime (p->offset + p->inner()) + " of " + preciseTime (whole));
    if (container)
    {
        const auto& in = *p->inside;
        const int tracks = (int) in.tracks.size(), blocks = (int) in.placements.size();
        note = "A container: " + juce::String (blocks) + (blocks == 1 ? " block on " : " blocks on ") + juce::String (tracks) + (tracks == 1 ? " track" : " tracks")
             + " of its own, " + preciseTime (whole) + " long inside. Double-click it to go inside.\n\n"
             + (p->offset < 0.5 && p->inner() > whole - 0.5 ? juce::String ("It shows all of its inside.")
                                                              : "It shows its inside from " + preciseTime (p->offset) + " to " + preciseTime (p->offset + p->inner()) + ".")
             + "\n\n" + (p->stretch ? "A stretch container: dragging an edge, or typing a length or an end, stretches what is inside."
                                     : "A window container: dragging an edge, or typing a length or an end, shows more or less of its inside. The scale stays.")
             + " Notes inside stretch with it; of a sound only the start moves.\n\nGain and fades act on the sounds inside and leave the notes as they are.";
        // Stage 13e.
        if (p->isLinked())
        {
            const int places = root.countLinks (p->link);
            note = "A container of the library" + (places > 1 ? ", one of " + juce::String (places) + " blocks of it" : juce::String())
                 + ": a change inside it is a change in every block of it. Where it lies, its window, scale, gain, fades and mute are this block's own. "
                   "\"Make Unique\" in its menu makes this one a container of its own again.\n\n" + note;
        }
        else note += "\n\n\"Keep in the Library\" in its menu makes it a snippet: it can then lie in several places, and a change inside one is a change in all.";
    }
    if (notes)
        note << "\n\n" << (p->stretch ? "A stretch block: dragging an edge, or typing a length or an end, stretches its notes. The part of the roll stays."
                                      : "A window block: dragging an edge, or typing a length or an end, shows more or less of the roll. The scale stays.")
             << (juce::approximatelyEqual (p->scale, 1.0) ? juce::String (" It plays at the snippet's own tempo.")
                                                           : " It plays " + maket::Surface::scaleText (p->scale) + " as long as the snippet is written: starts, lengths, curves, glides and markers alike.");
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
            note += "\n\nIts voices play on:\n" + plays.joinIntoString ("\n");
        }
    }
    note += "\n\nStart, end and length can be typed" + juce::String (notes ? "" : ", and the gain and the fades") + ": a time as 1'05.455\" or 65.455"
          + (stripMeasures && f.key != p->id ? ", or a proportion of " + frameName (f) + " as 1/3, golden or a mark's name." : juce::String ("."));
    showFields (juce::String::fromUTF8 (container ? "Container  \xc2\xb7  " : "Block  \xc2\xb7  ") + (track >= 0 ? surface.tracks[(size_t) track].name : juce::String ("no track")),
                container ? p->name : info != nullptr ? info->name : juce::String ("a snippet that is not in the library"), std::move (fields), note);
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
            for (int i = page.selection.size(); --i >= 0;) if (page.surface.find (page.selection[i]) == nullptr) page.selection.remove (i);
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
                                               + (s.isContainer() ? juce::String ("  container, ") + juce::String (s.blocks) + (s.blocks == 1 ? " block" : " blocks")
                                                  : s.isNotes() ? juce::String ("  notes, ") + juce::String (s.voices) + (s.voices == 1 ? " voice" : " voices")
                                                                : juce::String (s.channels == 2 ? "  sound, stereo" : "  sound, mono")));
        ids.push_back (s.id);
    }
    if (ids.empty()) m.addItem (firstId, juce::String::fromUTF8 ("The library has no snippets yet: File > Import\xe2\x80\xa6"), false);
    return m;
}

void SurfacePage::addBlock (const juce::String& snippetId, const juce::String& trackId, double atMs)
{
    if (const auto* info = project.find (snippetId); info != nullptr && info->isContainer())
    {
        // Stage 13e: a block of a container of the library. It can lie anywhere but inside itself, however deep.
        const auto owner = levelOwner();
        if (owner.isNotEmpty() && project.containerHolds (snippetId, owner))
        {
            const auto* own = project.find (owner);
            setNotice (snippetId == owner ? "\"" + info->name + "\" cannot lie inside itself"
                                          : "\"" + info->name + "\" holds \"" + (own != nullptr ? own->name : owner) + "\": it cannot lie inside it", true);
            return;
        }
        const auto kept = project.keptLookup() (snippetId);
        if (kept.inside == nullptr) return;
        edit ([&]
        {
            auto track = trackId;
            if (surface.trackIndex (track) < 0) track = surface.addTrack().id;
            currentTrack = track;
            selection = juce::StringArray (surface.addLinked (snippetId, kept, track, atMs).id);
        });
        return;
    }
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
        selection = juce::StringArray (surface.addPlacement (snippetId, track, atMs, length, ! notes).id);     // (13b.1: sound begins with the standard fade-out)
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
    m.addSeparator();
    {
        const auto signs = keys::signs (bindings, "surface.render");
        m.addItem (2, juce::String::fromUTF8 ("Render\xe2\x80\xa6") + (signs.isEmpty() ? juce::String() : "     " + signs), canRender());      // stage 14a
    }
    m.showMenuAsync (juce::PopupMenu::Options(), [safe = juce::Component::SafePointer<SurfacePage> (this), ids, trackId, atMs] (int picked)
    {
        if (safe == nullptr || picked == 0) return;
        if (picked == 1) safe->addTrack();
        else if (picked == 2) safe->showRenderWindow();
        else if (picked >= 100 && picked - 100 < (int) ids->size()) safe->addBlock ((*ids)[(size_t) (picked - 100)], trackId, atMs);
    });
}

void SurfacePage::showBlockMenu (const juce::String& placementId)
{
    const auto* p = surface.find (placementId);
    if (p == nullptr) return;
    const double whole = wholeOf (*p);
    const bool container = p->isContainer();
    const bool several = selection.size() > 1;
    const auto key = [this] (const char* id) { const auto signs = keys::signs (bindings, id); return signs.isEmpty() ? juce::String() : "     " + signs; };
    juce::PopupMenu m;
    if (several) m.addSectionHeader (juce::String (selection.size()) + " blocks");
    m.addItem (1, (several ? "Duplicate them, right after the last" : "Duplicate, right after it") + key ("surface.duplicate"));
    m.addItem (8, (several ? "Cut them at the playhead" : "Cut at the playhead") + key ("surface.cut"), canCutAtPlayhead());
    m.addItem (9, "Swap the two blocks" + key ("surface.swap"), canSwap());
    m.addSeparator();
    // Stage 13d.
    m.addItem (16, (several ? "Group them into a container" : "Group into a container") + key ("surface.group"));
    if (! several && container)
    {
        m.addItem (14, "Ungroup: its blocks back onto the tracks" + key ("surface.ungroup"));
        m.addItem (13, "Go inside (double click)" + key ("surface.inside"));
        // Stage 13e.
        if (p->isLinked()) m.addItem (18, "Make Unique: a container of its own again" + key ("surface.unique"));
        else               m.addItem (17, "Keep in the Library: a snippet that can lie in several places" + key ("surface.keep"));
    }
    m.addItem (15, several ? "Muted (all of them)" : "Muted", true, p->mute);
    m.addSeparator();
    m.addItem (2, container ? "Show all of its inside again" : "Use the whole snippet again", ! several && whole > 0.0 && (p->offset > 0.5 || p->inner() < whole - 0.5));
    if (! several && (container || isNotes (p->snippetId)))
    {
        // Stage 13c.
        m.addSeparator();
        m.addItem (10, container ? "Stretch: an edge stretches what is inside" : "Stretch: an edge stretches the notes", true, p->stretch);
        m.addItem (11, container ? "Window: an edge shows more or less of its inside" : "Window: an edge shows more or less of the snippet", true, ! p->stretch);
        m.addItem (12, juce::String::fromUTF8 (container ? "Back to its own tempo (\xc3\x97" "1)" : "Back to the snippet's own tempo (\xc3\x97" "1)"), ! juce::approximatelyEqual (p->scale, 1.0));
        m.addSeparator();
    }
    m.addItem (4, "Gain back to 0 dB", ! several && std::abs (p->gainDb) > 0.049);
    m.addItem (5, "Take its fades away", ! several && (p->fadeIn > 0.0 || p->fadeOut > 0.0));
    m.addSeparator();
    // Stage 13a.
    if (surface.frame().key == p->id) m.addItem (7, "The proportion strip measures the whole surface again");
    else                              m.addItem (6, "Use as the frame of the proportion strip", ! several);
    m.addSeparator();
    m.addItem (19, juce::String::fromUTF8 ("Render\xe2\x80\xa6") + key ("surface.render"));      // stage 14a
    m.addSeparator();
    m.addItem (3, (several ? "Remove the blocks" : "Remove the block") + key ("surface.remove"));
    m.showMenuAsync (juce::PopupMenu::Options(), [safe = juce::Component::SafePointer<SurfacePage> (this), placementId, whole] (int picked)
    {
        if (safe == nullptr || picked == 0) return;
        auto& page = *safe;
        if (! page.isSelected (placementId)) page.select (placementId);
        if (picked == 1) page.duplicateSelected();
        else if (picked == 3) page.deleteSelected();
        else if (picked == 8) page.cutAtPlayhead();
        else if (picked == 9) page.swapSelected();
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
                // The sound stays where it sounds: the block grows around it (stage 13c: at its scale).
                const double startOfSound = block->start - block->offset * block->scale;
                block->start = juce::jmax (0.0, startOfSound);
                block->offset = (block->start - startOfSound) / block->scale;
                block->length = (whole - block->offset) * block->scale;
            }
        });
        else if (picked == 10 || picked == 11) page.edit ([&page, placementId, picked] { page.surface.setStretch (placementId, picked == 10); });
        else if (picked == 12) page.edit ([&page, placementId] { page.surface.setScale (placementId, 1.0); });
        else if (picked == 16) page.groupSelected();
        else if (picked == 14) page.ungroupSelected();
        else if (picked == 13) page.goInside (placementId);
        else if (picked == 17) page.keepSelectedInLibrary();
        else if (picked == 18) page.makeSelectedUnique();
        else if (picked == 19) page.showRenderWindow();
        else if (picked == 15) page.edit ([&page, placementId]
        {
            // Of several selected blocks all take what the clicked one becomes.
            const auto* clicked = page.surface.find (placementId);
            if (clicked == nullptr) return;
            const bool mute = ! clicked->mute;
            for (auto& block : page.surface.placements)
                if (block.id == placementId || (page.selection.size() > 1 && page.selection.contains (block.id))) block.mute = mute;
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
    if (selection.isEmpty()) return;
    const auto ids = selection;
    edit ([&] { for (const auto& id : ids) surface.removePlacement (id); selection.clear(); });
}

void SurfacePage::duplicateSelected()
{
    // The copies as a group, right after the last end of the blocks; one block: its copy right after it.
    if (selection.isEmpty()) return;
    const auto ids = selection;
    edit ([&] { selection = surface.duplicateAfter (ids); });
}

bool SurfacePage::canCutAtPlayhead() const
{
    // The selected blocks the playhead lies in; with nothing selected, every block it lies in (as in Projet).
    for (const auto& p : surface.placements)
        if ((selection.isEmpty() || isSelected (p.id)) && playhead >= p.start + maket::Surface::shortestBlock && playhead <= p.end() - maket::Surface::shortestBlock)
            return true;
    return false;
}

void SurfacePage::cutAtPlayhead()
{
    if (! project.isOpen()) return;
    if (! canCutAtPlayhead())
    {
        setNotice (selection.isEmpty() ? "Nothing to cut: the playhead lies in no block." : "Nothing to cut: the playhead does not lie in a selected block.", true);
        return;
    }
    juce::StringArray ids;
    for (const auto& p : surface.placements) if (selection.isEmpty() || isSelected (p.id)) ids.add (p.id);
    const double at = playhead;
    edit ([&]
    {
        // The second parts are selected afterwards, as in Projet.
        juce::StringArray seconds;
        for (const auto& id : ids)
            if (const auto second = surface.cutAt (id, at); second.isNotEmpty()) seconds.add (second);
        selection = seconds;
    });
    setNotice (selection.size() == 1 ? "1 block cut at " + preciseTime (at) : juce::String (selection.size()) + " blocks cut at " + preciseTime (at));
}

void SurfacePage::swapSelected()
{
    if (! canSwap()) { setNotice ("Select two blocks to swap them.", true); return; }
    const auto a = selection[0], b = selection[1];
    edit ([&] { surface.swap (a, b); });
}

juce::Rectangle<int> SurfacePage::blockBounds (const maket::Placement& p) const
{
    int index = surface.trackIndex (p.trackId);
    if (index < 0) return {};
    if (newTrackBelow && drag == Drag::move && isSelected (p.id)) index = (int) surface.tracks.size();    // shown on the track it is about to make
    const int x0 = xOf (p.start), x1 = xOf (p.end());
    return { x0, trackTop (index) + 5, juce::jmax (3, x1 - x0), trackHeight - 11 };
}

const maket::Placement* SurfacePage::blockAt (juce::Point<int> at) const
{
    if (! lanesArea().contains (at)) return nullptr;
    // The edges and handles of the selected block can always be taken, also where another block lies over them.
    if (const auto* one = onlySelected())
    {
        const auto part = partAt (*one, at);
        if (part != Part::none && part != Part::body) return one;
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

std::vector<double> SurfacePage::snapTargets (const juce::StringArray& exceptPlacements, bool withPlayhead) const
{
    std::vector<double> targets { 0.0 };
    if (withPlayhead) targets.push_back (playhead);
    if (loopEnd > loopStart) { targets.push_back (loopStart); targets.push_back (loopEnd); }
    for (const auto& p : surface.placements)
        if (! exceptPlacements.contains (p.id)) { targets.push_back (p.start); targets.push_back (p.end()); }
    // Stage 13a: the ends of the strip's frame and its marks hold as strongly as the blocks do
    // (not those of a frame that is the block being moved: they move with it).
    if (! exceptPlacements.contains (surface.strip.frame))
        for (double t : stripView.catchHolds()) targets.push_back (t);
    return targets;
}

std::vector<double> SurfacePage::stripLines() const       { return stripView.catchLines(); }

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
    // Stage 15d: the patches that follow the transport hear of the surface's play too, also where only sounds play.
    const auto openInstruments = project.openDestinations();
    transport.setOpenFollowers (openInstruments);
    transport.setRunsTo (maket::openEngine::followersOf (openInstruments).empty() ? 0.0 : surface.length());
    if (! blocks.empty() || ! maket::openEngine::followersOf (openInstruments).empty())
    {
        const auto made = maket::rollOfNoteBlocks (blocks, project.getVoices(), project.instrumentLevels(), project.voicesByPitch(), project.midiDestinations(),
                                                   project.openDestinations());
        if (! made.withoutAddress.isEmpty())        // stage 15c
            setNotice ("Silent. No address yet for the open engine: " + made.withoutAddress.joinIntoString (", ") + "  (Utilities > Instruments)", true);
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
        if (transport.numNotesTooLarge() > 0)       // stage 15c
            setNotice (juce::String (transport.numNotesTooLarge()) + (transport.numNotesTooLarge() == 1 ? " note of the open engine was" : " notes of the open engine were")
                       + " not sent: what one holds is too much for one message (9000 bytes).", true);
        if (transport.streamsWidenedBy() > 1.0)     // stage 15d
            setNotice ("The streams of the open engine have a value " + juce::String (juce::roundToInt (transport.streamsWidenedBy()))
                       + " times less often than asked (more than " + juce::String (maket::openEngine::mostValuesInAPass) + " values in one play).", true);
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
    placeStrip();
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

juce::Rectangle<int> SurfacePage::stripBounds() const
{
    // Under the time ruler, over the track headers and the tracks; empty when the strip is hidden.
    if (! (project.isOpen() && surface.strip.shown)) return {};
    return workArea().withTrimmedTop (2 * rowHeight + rulerHeight).removeFromTop (stripHeight).withTrimmedRight (barThickness);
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
// The proportion strip (stage 13a). Since stage 13b it is drawn and handled by ProportionStripView, the part
// the edition view uses too: this page gives it the surface's strip and frame, says where a time stands, and
// takes every change into its own undo.

void SurfacePage::setUpStrip()
{
    auto& part = stripView;
    // (Exact, not rounded: the part works out its own scale from these.)
    part.xOf = [this] (double ms)   { return (double) (lanesArea().getX() - stripView.getX()) + (ms - scrollMs) * pixelsPerMs; };
    part.msAt = [this] (double x)   { return scrollMs + (x + stripView.getX() - lanesArea().getX()) / pixelsPerMs; };
    part.axisLeft = [] { return headerWidth; };
    part.stripNow = [this]() -> const maket::ProportionStrip* { return project.isOpen() ? &surface.strip : nullptr; };
    part.frame = [this] { return surface.frame(); };
    part.frameName = [this] (const maket::ProportionFrame& f) { return frameName (f); };
    part.onChange = [this] (const maket::ProportionStrip& next, bool finished, const juce::String& what) { stripChanged (next, finished, what); };
    part.playhead = [this] { return playhead; };
    part.onPlayheadSet = [this] (double ms) { if (! isPlaying()) { playhead = ms; repaint(); } };
    // What holds a mark or an end of the span beside the strip's own: the playhead, the loop and the blocks.
    part.holds = [this]
    {
        std::vector<double> times { playhead };
        if (loopEnd > loopStart) { times.push_back (loopStart); times.push_back (loopEnd); }
        for (const auto& p : surface.placements) { times.push_back (p.start); times.push_back (p.end()); }
        return times;
    };
    part.catches = [this] (const juce::ModifierKeys& m) { return snapping (m); };
    part.onNotice = [this] (const juce::String& text, bool isProblem) { setNotice (text, isProblem); };
    part.onCaught = [this] (double ms)
    {
        if (std::abs (ms - snapLine) < 1.0e-9) return;
        snapLine = ms;
        repaint();
    };
    part.frameChoices = [this]
    {
        using Choice = ProportionStripView::FrameChoice;
        std::vector<Choice> choices;
        const auto f = surface.frame();
        Choice whole;
        whole.text = "The whole surface (" + preciseTime (surface.wholeLength()) + (surface.strip.surfaceLength > 0.0 ? ", set" : ", as far as the blocks reach") + ")";
        whole.ticked = f.key == "surface";
        whole.choose = [] (maket::ProportionStrip& s) { s.frame = "surface"; };
        choices.push_back (whole);
        Choice block;
        block.afterSpan = true;
        if (const auto* one = onlySelected())
        {
            const auto* info = project.find (one->snippetId);
            block.text = "The selected block" + (info != nullptr ? ": " + info->name : juce::String());
            block.ticked = f.key == one->id;
            block.choose = [id = one->id] (maket::ProportionStrip& s) { s.frame = id; };
        }
        else if (f.key != "surface" && f.key != "span") { block.text = "The block " + frameName (f); block.ticked = true; }
        else { block.text = selection.size() > 1 ? "A block (select one alone first)" : "A block (select one first)"; block.enabled = false; }
        choices.push_back (block);
        return choices;
    };
    part.words.whole = "the surface";
    part.words.wholeKey = "surface";
    part.words.setLength = "Set the length of the surface...";
    part.words.reachLength = "The surface as long as its blocks reach";
    part.words.lengthTitle = "The length of the surface";
    part.words.lengthText = "As minutes and seconds (12'00\", 12:00, 1'05.455\") or as seconds (65.455). Left empty, the surface is as long as its blocks reach. "
                            "The proportion strip measures this length when its frame is the whole surface.";
    part.words.catchItem = "Blocks, marks and the playhead catch on the strip";
    part.words.nothingYet = "Nothing to measure yet: put a block on the surface, or drag here for a span.";
    // Its name stands in the column of the track headers, and looks like them.
    part.look.labelBack = Theme::panel;
    part.look.labelText = Theme::text;
    part.look.labelArrow = Theme::textMuted;
    part.look.labelLine = Theme::line;
    part.look.labelFont = 11.5f;
    part.look.labelInset = 12;
    part.look.labelUnderline = true;
    // What crosses the strip on this page: the loop, where a drag caught, and the playhead.
    part.paintOver = [this] (juce::Graphics& g, juce::Rectangle<int> strip)
    {
        const int dx = stripView.getX();
        if (loopEnd > loopStart)
        {
            const int a = xOf (loopStart) - dx, b = xOf (loopEnd) - dx;
            g.setColour (loopColour.withAlpha (loopOn ? 0.22f : 0.10f));
            g.fillRect (a, strip.getY(), b - a, strip.getHeight());
            g.setColour (loopColour.withAlpha (loopOn ? 0.9f : 0.45f));
            g.fillRect (a, strip.getY(), 1, strip.getHeight());
            g.fillRect (b, strip.getY(), 1, strip.getHeight());
        }
        if (snapLine >= 0.0)
        {
            g.setColour (chosen);
            g.fillRect (xOf (snapLine) - dx, strip.getY(), 1, strip.getHeight());
        }
        g.setColour (playColour);
        g.fillRect (xOf (playhead) - dx, strip.getY(), 2, strip.getHeight());
    };
    addChildComponent (stripView);
}

void SurfacePage::placeStrip()
{
    const auto bounds = stripBounds();
    stripView.setVisible (! bounds.isEmpty());
    if (! bounds.isEmpty()) stripView.setBounds (bounds);
}

juce::String SurfacePage::frameName (const maket::ProportionFrame& f) const
{
    if (f.key == "surface") return "the surface";
    if (f.key == "span") return "the span";
    if (const auto* block = surface.find (f.key))
        if (const auto* info = project.find (block->snippetId)) return juce::String::fromUTF8 ("\xe2\x80\x9c") + info->name + juce::String::fromUTF8 ("\xe2\x80\x9d");
    return "the block";
}

void SurfacePage::stripTouched()
{
    gestureChanged = true;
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

void SurfacePage::stripChanged (const maket::ProportionStrip& next, bool finished, const juce::String& what)
{
    // A drag on the strip is one gesture, kept and undone as one; a choice in its menu is done at once.
    if (! gestureOpen) { endGesture(); beginGesture(); }
    const bool wasShown = surface.strip.shown;
    surface.strip = next;
    stripTouched();
    if (wasShown != surface.strip.shown) resized();
    if (! finished) return;
    if (what.isEmpty()) gestureChanged = false;         // the drag came to nothing: the strip is as it was, and there is nothing to undo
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
    stripView.newMarkAtPlayhead();
}

void SurfacePage::paintStripLines (juce::Graphics& g, juce::Rectangle<int> lanes, int tracksEnd) const
{
    if (! stripView.isVisible() || tracksEnd <= lanes.getY()) return;
    using Kind = ProportionStripView::Through::Kind;
    const auto clip = g.getClipBounds();
    const int top = lanes.getY(), height = tracksEnd - top;
    for (const auto& line : stripView.throughLines())
    {
        const int x = xOf (line.ms);
        if (x < clip.getX() - 2 || x > clip.getRight() + 2) continue;
        if (line.kind == Kind::mark)
        {
            g.setColour (ProportionStripView::markColour);
            for (int y = top; y < tracksEnd; y += 7) g.fillRect (x, y, 1, 4);
            continue;
        }
        g.setColour (line.kind == Kind::series ? ProportionStripView::seriesColour.withAlpha (0.35f)
                     : line.kind == Kind::frameEnd ? ink.withAlpha (0.3f)
                     : ink.withAlpha (line.kind == Kind::plain ? 0.16f : 0.08f));
        g.fillRect (x, top, 1, height);
    }
}

//==============================================================================
// The mouse and the keys

void SurfacePage::mouseMove (const juce::MouseEvent& e)
{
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
    // A double click on a handle sets it back: the gain to 0 dB, a fade to nothing.
    const auto* p = blockAt (e.getPosition());
    if (p == nullptr) return;
    const auto part = partAt (*p, e.getPosition());
    const auto id = p->id;
    if (part == Part::body)
    {
        // A double click on the block itself opens its snippet in the library; Escape there comes back.
        if (p->isContainer()) { goInside (id); return; }           // stage 13d: a container is gone into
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
    // Stage 13d: a click on a name of the row at the top goes back up to that level.
    for (size_t i = 0; i < crumbAreas.size(); ++i)
        if (crumbAreas[i].contains (e.getPosition())) { goUp ((int) i); return; }
    const auto ruler = rulerArea(), lanes = lanesArea();
    const double at = juce::jmax (0.0, msAt (e.x));
    // The playhead and the loop's ends catch on the blocks' starts and ends.
    const double ms = snapping (e.mods) ? maket::snapTime (at, snapTargets ({}, false), snapReach()) : at;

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

    // Stage 13b: with the add key a click adds a block to the selection or takes it out, and a frame adds to it.
    const bool adding = keys::mouseIs (bindings, "mouse.surface.add", e.mods) && ! e.mods.isPopupMenu();
    clickedInGroup = false;
    frameDrawn = {};
    if (const auto* p = blockAt (e.getPosition()))
    {
        const auto part = partAt (*p, e.getPosition());
        grabbed = *p;
        if (adding && part != Part::gain)       // (on the level tag the same key makes the drag fine)
        {
            auto next = selection;
            if (next.contains (grabbed.id)) next.removeString (grabbed.id); else next.add (grabbed.id);
            setSelection (next);
            return;
        }
        // One of several selected blocks: they stay selected, so that a drag moves them all; a click without a
        // drag selects this one alone (see mouseUp). The right button keeps them too: its menu is theirs.
        if (isSelected (grabbed.id) && selection.size() > 1) clickedInGroup = ! e.mods.isPopupMenu();
        else select (grabbed.id);
        if (e.mods.isPopupMenu()) { showBlockMenu (grabbed.id); return; }
        const bool several = selection.size() > 1;
        drag = several ? Drag::move         // several blocks only move together: edges, fades and level are one block's
             : part == Part::start ? Drag::trimStart : part == Part::end ? Drag::trimEnd
             : part == Part::fadeIn ? Drag::fadeIn : part == Part::fadeOut ? Drag::fadeOut
             : part == Part::gain ? Drag::gain : Drag::move;
        grabMs = msAt (e.x);
        return;
    }

    if (e.mods.isPopupMenu()) { select ({}); showLaneMenu (track, ms); return; }
    // Empty tracks: a drag draws a selection frame; a click without a drag puts the playhead there (see mouseUp).
    frameBase = adding ? selection : juce::StringArray();
    if (! adding) select ({});
    drag = Drag::frame;
    pressedMs = ms;
}

void SurfacePage::mouseDrag (const juce::MouseEvent& e)
{
    if (drag == Drag::none) return;
    const bool snap = snapping (e.mods);
    const double reach = snapReach();
    snapLine = -1.0;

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

    // Stage 13b: a selection frame over the tracks. What it touches is selected, with what was selected before
    // when the add key was held at the press.
    if (drag == Drag::frame)
    {
        if (frameDrawn.isEmpty() && e.getPosition().getDistanceFrom (downAt) < 3) return;
        const auto lanes = lanesArea();
        frameDrawn = juce::Rectangle<int> (downAt, e.getPosition().withX (juce::jlimit (lanes.getX(), lanes.getRight(), e.x)).withY (juce::jlimit (lanes.getY(), lanes.getBottom(), e.y)));
        if (frameDrawn.getWidth() < 1) frameDrawn.setWidth (1);
        if (frameDrawn.getHeight() < 1) frameDrawn.setHeight (1);
        auto ids = frameBase;
        for (const auto& p : surface.placements)
            if (blockBounds (p).intersects (frameDrawn)) ids.addIfNotAlreadyThere (p.id);
        setSelection (ids);
        repaint();
        return;
    }

    // A block: nothing moves until the mouse has gone a few pixels, so that a click is only a click.
    if (! gestureOpen && e.getPosition().getDistanceFrom (downAt) < 3) return;
    auto* p = surface.find (grabbed.id);
    if (p == nullptr) return;
    beginGesture();
    double moved = msAt (e.x) - grabMs;
    const double whole = wholeOf (grabbed);
    const bool several = selection.size() > 1;
    const auto moving = drag == Drag::move ? selection : juce::StringArray (grabbed.id);
    const auto targets = snap ? snapTargets (moving, true) : std::vector<double>();
    // (Stage 13a) The strip's lines hold a block too, unless the strip measures a block that is being moved.
    const auto lines = snap && ! moving.contains (surface.frame().key) ? stripLines() : std::vector<double>();
    juce::String edgeShown;                 // the edge the readout speaks of

    if (drag == Drag::move)
    {
        // Its start or its end catches on what is near, whichever is nearer. (Of several blocks: the one under the mouse.)
        double start = juce::jmax (0.0, grabbed.start + moved);
        if (snap)
        {
            double atStart = -1.0, atEnd = -1.0;
            const double byStart = snapTo (start, targets, lines, reach, &atStart) - start;
            const double byEnd = snapTo (start + grabbed.length, targets, lines, reach, &atEnd) - (start + grabbed.length);
            if (atStart >= 0.0 && (atEnd < 0.0 || std::abs (byStart) <= std::abs (byEnd))) { start += byStart; snapLine = atStart; }
            else if (atEnd >= 0.0 && start + byEnd >= 0.0)                                  { start += byEnd; snapLine = atEnd; edgeShown = "end"; }
        }
        if (edgeShown.isEmpty()) edgeShown = "start";
        // Near the bottom edge the tracks scroll up, so that the room under the last track can be reached.
        const auto lanes = lanesArea();
        if (e.y > lanes.getBottom() - 16) scrollY = juce::jmin (scrollY + 16, juce::jmax (0, rowsToShow() * trackHeight - lanes.getHeight()));
        else if (e.y < lanes.getY() + 16) scrollY = juce::jmax (0, scrollY - 16);
        const int track = trackIndexAt (e.y);
        if (! several)
        {
            p->start = juce::jmax (0.0, start);
            // Below the last track: the block goes to a new track, made when it is let go (as in Projet).
            newTrackBelow = e.y >= trackTop ((int) surface.tracks.size());
            if (track >= 0) p->trackId = surface.tracks[(size_t) track].id;
        }
        else
        {
            // All of them by the same stretch of time and the same number of tracks, as far as the first of them
            // can go to the left and the outer ones up and down. They were where `beforeGesture` has them.
            double byMs = juce::jmax (0.0, start) - grabbed.start;
            int byTracks = track >= 0 ? track - beforeGesture.trackIndex (grabbed.trackId) : 0;
            beforeGesture.limitMove (moving, byMs, byTracks);
            if (std::abs ((grabbed.start + byMs) - start) > 1.0e-6) snapLine = -1.0;       // held back by the left end: it did not catch there
            for (const auto& id : moving)
            {
                const auto* was = beforeGesture.find (id);
                auto* now = surface.find (id);
                if (was == nullptr || now == nullptr) continue;
                now->start = juce::jmax (0.0, was->start + byMs);
                const int to = beforeGesture.trackIndex (was->trackId) + byTracks;
                if (to >= 0 && to < (int) surface.tracks.size()) now->trackId = surface.tracks[(size_t) to].id;
            }
            newTrackBelow = false;
        }
        currentTrack = p->trackId;
    }
    else if (drag == Drag::trimStart)
    {
        // The sound stays where it sounds; the block begins later or earlier in it. (A stretch block of notes keeps its part.)
        double caught = -1.0;
        if (snap) moved = snapTo (grabbed.start + moved, targets, lines, reach, &caught) - grabbed.start;
        edgeShown = "start";
        maket::Surface::dragStart (*p, grabbed, moved, whole);        // (stage 13c: by the block's kind)
        if (caught >= 0.0 && std::abs (p->start - caught) < 1.0e-6) snapLine = caught;
    }
    else if (drag == Drag::trimEnd)
    {
        double caught = -1.0;
        if (snap) moved = snapTo (grabbed.end() + moved, targets, lines, reach, &caught) - grabbed.end();
        edgeShown = "end";
        maket::Surface::dragEnd (*p, grabbed, moved, whole);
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
    // Stage 13a: where the edge lies in the strip's frame, said on the strip while it moves.
    if (edgeShown.isNotEmpty() && surface.strip.shown)
    {
        const double edgeMs = edgeShown == "end" ? p->end() : p->start;
        // A block that is the frame itself has no place in it: only the time is said.
        stripView.setReadout ((surface.strip.frame == p->id ? edgeShown + "  " + preciseTime (edgeMs) : stripView.readoutFor (edgeShown, edgeMs))
                              + (p->stretch && (drag == Drag::trimStart || drag == Drag::trimEnd) ? "   " + maket::Surface::scaleText (p->scale) : juce::String()), edgeMs);
    }
    else stripView.setReadout ({}, 0.0);
    touched();
    syncHeaders();
    showSelection();
}

void SurfacePage::mouseUp (const juce::MouseEvent&)
{
    if (drag == Drag::move && newTrackBelow && gestureOpen)
    {
        const auto id = surface.addTrack().id;
        if (auto* p = surface.find (grabbed.id)) p->trackId = id;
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
    // Stage 13b: a click on one of several selected blocks, without a drag, selects it alone.
    if (clickedInGroup && ! gestureOpen && drag == Drag::move) select (grabbed.id);
    clickedInGroup = false;
    // Stage 13b: a click on empty tracks, without a frame, puts the playhead there; a frame is done.
    if (drag == Drag::frame)
    {
        if (frameDrawn.isEmpty() && frameBase.isEmpty() && ! isPlaying()) playhead = pressedMs;
        frameDrawn = {};
        frameBase.clear();
        repaint();
    }
    stripView.setReadout ({}, 0.0);
    if (snapLine >= 0.0) { snapLine = -1.0; repaint(); }
    const bool wasBlock = drag != Drag::none && drag != Drag::playhead && drag != Drag::loop && drag != Drag::frame;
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
    placeStrip();
    viewChanged();
}

void SurfacePage::paintBlock (juce::Graphics& g, const maket::Placement& p, juce::Rectangle<int> lanes, double crossingInMs) const
{
    const auto b = blockBounds (p);
    const auto shown = b.getIntersection (lanes).getIntersection (g.getClipBounds());      // only the part that is to be drawn now
    if (shown.isEmpty()) return;
    const bool picked = isSelected (p.id);
    if (p.isContainer()) { paintContainer (g, p, b, shown, picked); return; }       // stage 13d
    const auto found = sounds.find (p.snippetId);
    const auto* sound = found != sounds.end() ? found->second.get() : nullptr;
    const auto* info = project.find (p.snippetId);
    const bool notes = info != nullptr && info->isNotes();
    const auto foundRoll = rolls.find (p.snippetId);
    const bool rollThere = notes && foundRoll != rolls.end() && foundRoll->second != nullptr;

    g.saveState();
    g.reduceClipRegion (shown);
    // Where it comes in over the end of the block before it, that block shows through.
    const int crossing = juce::jlimit (0, b.getWidth(), juce::roundToInt (crossingInMs * pixelsPerMs));
    const auto colour = picked ? cardSelected : notes ? noteCard : card;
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
                const float x0 = (float) b.getX() + (float) ((l.x0 * whole - p.offset) * p.scale * pixelsPerMs);       // (stage 13c: at the block's scale)
                const float x1 = juce::jmax (x0 + 1.0f, (float) b.getX() + (float) ((l.x1 * whole - p.offset) * p.scale * pixelsPerMs));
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

    paintFolderBand (g, p, b);
    g.setColour (ink);
    g.setFont (Theme::font (11.5f, true));
    g.drawText (info != nullptr ? info->name : juce::String ("snippet not in the library"), b.getX() + 6, b.getY() + 2, juce::jmax (0, b.getWidth() - 10), 15,
                juce::Justification::centredLeft, false);
    // Stage 13c: a block of notes tells its kind when it is a stretch block, and its scale when that is not 1.
    if (notes && (p.stretch || ! juce::approximatelyEqual (p.scale, 1.0)))
    {
        const auto tag = (p.stretch ? juce::String ("stretch ") : juce::String()) + maket::Surface::scaleText (p.scale);
        g.setFont (Theme::font (10.5f, true));
        const int width = juce::roundToInt (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), tag)) + 10;
        if (b.getWidth() > width + 6)
        {
            // (At the bottom right, so that a narrow block still shows it beside nothing else.)
            const juce::Rectangle<int> box (b.getRight() - width - 3, b.getBottom() - 16, width, 13);
            g.setColour (ink.withAlpha (0.78f));
            g.fillRoundedRectangle (box.toFloat(), 3.0f);
            g.setColour (juce::Colours::white);
            g.drawText (tag, box, juce::Justification::centred, false);
        }
    }
    g.restoreState();

    g.setColour (ink.withAlpha (0.5f));
    g.drawRect (b, 1);
}

void SurfacePage::searchList()
{
    if (shelf != nullptr && shelf->isShowing()) shelf->startSearch();
}

void SurfacePage::paintFolderBand (juce::Graphics& g, const maket::Placement& p, juce::Rectangle<int> b) const
{
    // Stage 15f: the colour of the folder its snippet lies in, as a band along the upper edge (a preference).
    const auto id = p.isLinked() ? p.link : p.snippetId;       // (a container kept in the library: its snippet there)
    if (id.isEmpty() || ! settings.isOn ("folderColoursOnBlocks")) return;
    const auto value = maket::SnippetFolders::colourValue (project.getFolders().colourOfSnippet (id));
    if (value == 0) return;
    g.setColour (juce::Colour (value));
    g.fillRect (b.withHeight (juce::jmin (4, b.getHeight())));
}

void SurfacePage::paintContainer (juce::Graphics& g, const maket::Placement& p, juce::Rectangle<int> b, juce::Rectangle<int> shown, bool picked) const
{
    g.saveState();
    g.reduceClipRegion (shown);
    const auto colour = picked ? cardSelected : p.isLinked() ? linkedCard : containerCard;
    g.setColour (colour);
    g.fillRect (b);
    if (p.isLinked()) paintFolderBand (g, p, b);

    // The miniature of its inside: a row for every track, a bar for every block, as the container shows them; a
    // container inside it with its own inside in its bar, three levels deep.
    const std::function<void (const maket::Placement&, juce::Rectangle<float>, float, double, int)> miniature
        = [&] (const maket::Placement& box, juce::Rectangle<float> area, float left, double scale, int level)
    {
        const auto& in = *box.inside;
        const int rows = juce::jmax (1, (int) in.tracks.size());
        const float rowTall = area.getHeight() / (float) rows;
        for (const auto& q : in.placements)
        {
            const int row = in.trackIndex (q.trackId);
            if (row < 0) continue;
            const bool stretches = q.isContainer() || isNotes (q.snippetId);       // (of a sound only the start moves)
            const double from = (q.start - box.offset) * scale, to = from + (stretches ? q.length * scale : q.length);
            const float x0 = juce::jmax (area.getX(), left + (float) (from * pixelsPerMs)), x1 = juce::jmin (area.getRight(), juce::jmax (x0 + 2.0f, left + (float) (to * pixelsPerMs)));
            if (x1 <= x0 || x1 < (float) shown.getX() || x0 > (float) shown.getRight()) continue;
            const juce::Rectangle<float> bar (x0, area.getY() + (float) row * rowTall + 1.0f, x1 - x0, juce::jmax (2.0f, rowTall - 2.0f));
            const bool deeper = q.isContainer() && level < 3 && bar.getHeight() >= 8.0f && bar.getWidth() >= 6.0f;
            g.setColour ((q.isLinked() ? juce::Colour (0xff5f9c93) : q.isContainer() ? juce::Colour (0xff8a78a8) : stretches ? juce::Colour (0xff6f8aa3) : juce::Colour (0xffa39878)).withAlpha (deeper ? 0.3f : p.mute || q.mute ? 0.35f : 0.85f));
            g.fillRect (bar);
            g.setColour (ink.withAlpha (0.35f));
            g.drawRect (bar, 1.0f);
            if (deeper) miniature (q, bar.reduced (1.0f), left + (float) (from * pixelsPerMs), scale * q.scale, level + 1);
        }
    };
    miniature (p, { (float) b.getX(), (float) b.getY() + 19.0f, (float) b.getWidth(), juce::jmax (4.0f, (float) b.getHeight() - 38.0f) }, (float) b.getX(), p.scale, 1);

    // (Its fades, which act on the sounds inside, are drawn with those of the blocks.)
    if (p.mute)
    {
        g.setColour (juce::Colours::white.withAlpha (0.5f));
        g.fillRect (b);
    }

    g.setColour (ink.withAlpha (p.mute ? 0.6f : 1.0f));
    g.setFont (Theme::font (11.5f, true));
    int nameX = b.getX() + 6;
    if (p.isLinked() && b.getWidth() > 26)
    {
        // Stage 13e: a small diamond before the name of a container that is kept in the library.
        juce::Path diamond;
        const float cx = (float) b.getX() + 10.0f, cy = (float) b.getY() + 9.5f;
        diamond.addQuadrilateral (cx, cy - 4.5f, cx + 4.5f, cy, cx, cy + 4.5f, cx - 4.5f, cy);
        g.fillPath (diamond);
        nameX += 11;
    }
    g.drawText (p.name + (p.mute ? "  (muted)" : ""), nameX, b.getY() + 2, juce::jmax (0, b.getRight() - 4 - nameX), 15, juce::Justification::centredLeft, false);
    // Its kind and scale, as on a block of notes.
    {
        const auto tag = (p.stretch ? juce::String ("stretch ") : juce::String ("window ")) + maket::Surface::scaleText (p.scale);
        g.setFont (Theme::font (10.5f, true));
        const int width = juce::roundToInt (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), tag)) + 10;
        if (b.getWidth() > width + gainTagBounds (p).getWidth() + 14)        // (the gain tag stands at the bottom left)
        {
            const juce::Rectangle<int> box (b.getRight() - width - 3, b.getBottom() - 16, width, 13);
            g.setColour (ink.withAlpha (0.78f));
            g.fillRoundedRectangle (box.toFloat(), 3.0f);
            g.setColour (juce::Colours::white);
            g.drawText (tag, box, juce::Justification::centred, false);
        }
    }
    g.restoreState();

    // A double line around it tells it from a block.
    g.setColour (ink.withAlpha (0.55f));
    g.drawRect (b, 1);
    if (b.getWidth() > 8) g.drawRect (b.reduced (2), 1);
}

void SurfacePage::paintHandles (juce::Graphics& g, const maket::Placement& p) const
{
    const auto b = blockBounds (p);
    if (b.getWidth() < 44 || isNotes (p.snippetId)) return;
    const bool active = (selection.size() == 1 && isSelected (p.id)) || p.id == hovered;      // (of several selected blocks none shows its handles: they move as one)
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
    crumbAreas.clear();
    if (path.isEmpty()) g.drawText (title, top.removeFromLeft (titleWidth), juce::Justification::centredLeft, true);
    else
    {
        // Stage 13d: inside a container the title is the row of names down to it; a name that is not the last goes back up there.
        juce::StringArray names { title };
        std::vector<bool> kept { false };             // stage 13e: which of them are containers of the library
        const auto* level = &root;
        for (const auto& id : path)
        {
            const auto* c = level->find (id);
            if (c == nullptr || ! c->isContainer()) break;
            names.add (c->name);
            kept.push_back (c->isLinked());
            level = &*c->inside;
        }
        for (int i = 0; i < names.size(); ++i)
        {
            const bool last = i == names.size() - 1;
            g.setFont (Theme::font (15.0f, true));
            g.setColour (last ? Theme::text : crossColour.brighter (0.5f));
            const int width = juce::roundToInt (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), names[i])) + 2;
            if (kept[(size_t) i] && top.getWidth() > 16)
            {
                juce::Path diamond;
                const auto mark = top.removeFromLeft (14).toFloat();
                const float cx = mark.getX() + 5.0f, cy = mark.getCentreY() + 0.5f;
                diamond.addQuadrilateral (cx, cy - 5.0f, cx + 5.0f, cy, cx, cy + 5.0f, cx - 5.0f, cy);
                g.fillPath (diamond);
            }
            const auto area = top.removeFromLeft (juce::jmin (width, top.getWidth()));
            g.drawText (names[i], area, juce::Justification::centredLeft, true);
            if (! last)
            {
                crumbAreas.push_back (area);
                g.setColour (Theme::textMuted);
                g.drawText (juce::String::fromUTF8 ("\xe2\x80\xba"), top.removeFromLeft (20), juce::Justification::centred, false);
            }
        }
        top.removeFromLeft (14);
    }
    g.setColour (Theme::textMuted);
    g.setFont (Theme::font (12.5f));
    if (project.isOpen())
    {
        const int tracks = (int) surface.tracks.size(), blocks = (int) surface.placements.size();
        // Stage 13e: inside a container of the library, in how many places it lies.
        const auto owner = levelOwner();
        const int places = owner.isNotEmpty() ? root.countLinks (owner) : 0;
        g.drawText ((places > 0 ? "in the library, " + juce::String (places) + (places == 1 ? " block of it" : " blocks of it") + juce::String::fromUTF8 ("   \xc2\xb7   ") : juce::String())
                    + project.getName() + juce::String::fromUTF8 ("   \xc2\xb7   ") + juce::String (tracks) + (tracks == 1 ? " track, " : " tracks, ")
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
    // Stage 13a: the lines of the proportion strip, on through the tracks (the strip itself is a part of its own).
    paintStripLines (g, lanes, tracksEnd);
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
            if (p.mute && ! p.isContainer())
            {
                // Stage 13d: a muted block is drawn pale, with the word.
                const auto b = blockBounds (p).getIntersection (lanes);
                g.setColour (juce::Colours::white.withAlpha (0.55f));
                g.fillRect (b);
                g.setColour (ink.withAlpha (0.7f));
                g.setFont (Theme::font (10.5f, true));
                if (b.getWidth() > 44) g.drawText ("muted", b.reduced (5, 3), juce::Justification::topRight, false);
            }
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
        if (((selection.size() == 1 && isSelected (p.id)) || p.id == hovered || std::abs (p.gainDb) > 0.049) && blockBounds (p).intersects (clipNow)) paintHandles (g, p);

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
    g.setColour (chosen);
    for (const auto& id : selection)
        if (const auto* s = surface.find (id))
            if (const auto b = blockBounds (*s); b.intersects (clipNow)) g.drawRect (b, 2);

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
    // Stage 13b: the selection frame while it is drawn.
    if (! frameDrawn.isEmpty())
    {
        g.setColour (chosen.withAlpha (0.12f));
        g.fillRect (frameDrawn);
        g.setColour (chosen.withAlpha (0.9f));
        g.drawRect (frameDrawn, 1);
    }
    g.restoreState();

    // Where a drag has caught on.
    if (snapLine >= 0.0)
    {
        g.setColour (chosen);
        g.fillRect (xOf (snapLine), ruler.getY(), 1, lanes.getBottom() - ruler.getY());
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
