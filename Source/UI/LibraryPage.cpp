// LibraryPage.cpp — see LibraryPage.h.

#include "../Engine/Soundfont.h"
#include "LibraryPage.h"
#include "ContainerPicture.h"
#include "SearchField.h"
#include "../Formats/MidiFile.h"
#include "../Formats/BachShelf.h"
#include "../Formats/RollFiles.h"
#include "../Formats/Spear.h"
#include "Theme.h"
#include "ImportWindow.h"
#include "../Formats/BachRoll.h"
#include "../Sound/Sound.h"
#include "../Model/AppInfo.h"

namespace
{
    juce::String lengthText (double ms)
    {
        const int seconds = juce::roundToInt (ms / 1000.0);
        return juce::String (seconds / 60) + "'" + juce::String (seconds % 60).paddedLeft ('0', 2) + "\"";
    }

    const juce::Colour miniPaper (0xfffaf9f5), miniInk (0xff26262b);

    void styleButton (juce::TextButton& b)
    {
        b.setWantsKeyboardFocus (false);
        b.setMouseClickGrabsKeyboardFocus (false);
    }
}

//==============================================================================
// The library's list.

class LibraryPage::List : public juce::Component,
                          public juce::TooltipClient
{
public:
    explicit List (LibraryPage& o) : owner (o), rows (*this)
    {
        importButton.setButtonText (juce::String::fromUTF8 ("Import\xe2\x80\xa6"));
        importButton.setTooltip (juce::String::fromUTF8 ("Bring bach.roll text files and sound files into the library  (\xe2\x8c\x98I). Files can also be dropped here."));
        importButton.onClick = [this] { owner.chooseRollsToImport(); };
        styleButton (importButton);
        addAndMakeVisible (importButton);
        newButton.setButtonText (juce::String::fromUTF8 ("New\xe2\x80\xa6"));
        newButton.setTooltip (juce::String::fromUTF8 ("Make an empty note snippet: its name, its type and its voices  (\xe2\x8c\x98N)."));
        newButton.onClick = [this] { owner.newSnippet(); };
        styleButton (newButton);
        addAndMakeVisible (newButton);
        // Stage 13d.1: folders.
        folderButton.setButtonText ("+ Folder");
        folderButton.setTooltip ("Make a folder in the list. A snippet is dragged into a folder, or put there with its menu (right-click); a folder can lie in a folder.");
        folderButton.onClick = [this] { owner.newFolder ({}, {}); };
        styleButton (folderButton);
        addAndMakeVisible (folderButton);

        // Stage 15f: the list searched by name.
        search.setTooltip ("Shows the snippets whose name holds what is typed here (every word of it, capitals and accents of no account), "
                           "each under its folders; a folder's name shows all that is in it. Escape empties the field.");
        search.onTyped = [this] { viewport.setViewPosition (0, 0); refresh(); };
        search.onDone = [this] { if (auto* front = owner.front()) front->grabKeyboardFocus(); else owner.grabKeyboardFocus(); };
        addAndMakeVisible (search);

        viewport.setViewedComponent (&rows, false);
        viewport.setScrollBarsShown (true, false);
        viewport.setScrollBarThickness (10);
        addAndMakeVisible (viewport);
    }

    /** Stage 15f: what is typed in the search field; empty: the whole list shows. */
    juce::String searched() const       { return search.typed(); }
    /** Puts the keys in the search field. */
    void startSearch()                  { search.grabKeyboardFocus(); }

    void refresh()
    {
        for (int i = picked.size(); --i >= 0;) if (owner.project.find (picked[i]) == nullptr) picked.remove (i);
        viewport.setVisible (! owner.project.getSnippets().empty() || ! owner.project.getFolders().isEmpty());
        search.setVisible (viewport.isVisible());
        rows.layout (juce::jmax (1, viewport.getMaximumVisibleWidth()));
        rows.repaint();
        repaint();
    }

    void showSelected (const juce::String& id)
    {
        if (selected == id) { rows.repaint(); return; }
        selected = id;
        // Brought into view when it is not (a snippet in a closed folder stays where it is).
        for (const auto& placed : rows.placed)
            if (! placed.row.isFolder && placed.row.id == id)
            {
                const int top = viewport.getViewPositionY(), bottom = top + viewport.getViewHeight();
                if (placed.y < top) viewport.setViewPosition (0, placed.y);
                else if (placed.y + placed.height > bottom) viewport.setViewPosition (0, juce::jmax (0, placed.y + placed.height - viewport.getViewHeight()));
            }
        rows.repaint();
    }

    // --- Stage 13e: several snippets picked at once, to be moved together ---

    /** From the snippet clicked before (or the one that is open) to this one, as the list shows them. */
    void pickUpTo (const juce::String& id)
    {
        std::vector<maket::SnippetFolders::Row> shown;
        for (const auto& p : rows.placed) shown.push_back (p.row);
        const auto isShown = [&shown] (const juce::String& one) { for (const auto& row : shown) if (! row.isFolder && row.id == one) return true; return false; };
        const auto from = isShown (anchor) ? anchor : isShown (selected) ? selected : id;
        const auto between = maket::SnippetFolders::snippetsBetween (shown, from, id);
        if (between.isEmpty()) return;
        picked = between;
        anchor = from;
        rows.repaint();
    }

    /** One more, or one less. */
    void togglePicked (const juce::String& id)
    {
        if (picked.contains (id)) picked.removeString (id);
        else picked.add (id);
        anchor = id;
        rows.repaint();
    }

    void clearPicked (const juce::String& newAnchor)
    {
        const bool any = ! picked.isEmpty();
        picked.clear();
        anchor = newAnchor;
        if (any) rows.repaint();
    }

    /** What a drag or a menu of that snippet moves: all that are picked when it is one of several, else it alone. */
    juce::StringArray movedWith (const juce::String& id) const
    {
        return picked.size() > 1 && picked.contains (id) ? picked : juce::StringArray (id);
    }

    /** Over the heading: the project's whole name, which the heading may have to cut short, and where its folder is (stage 15b). */
    juce::String getTooltip() override
    {
        if (! owner.project.isOpen() || getMouseXYRelative().y >= headHeight) return {};
        return owner.project.getName() + "\nin " + LibraryPage::shownPath (owner.project.getFolder().getParentDirectory());
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (Theme::panel);
        g.setColour (Theme::line);
        g.fillRect (getWidth() - 1, 0, 1, getHeight());

        auto head = getLocalBounds().removeFromTop (headHeight).reduced (12, 0);
        g.setColour (Theme::text);
        g.setFont (Theme::font (14.0f, true));
        g.drawText (owner.project.getName(), head.removeFromTop (34).withTrimmedTop (10).withTrimmedRight (importButton.getWidth() + newButton.getWidth() + 8), juce::Justification::centredLeft, true);
        g.setColour (Theme::textMuted);
        g.setFont (Theme::font (11.5f));
        g.drawText (juce::String (juce::roundToInt (owner.project.getSampleRate() / 1000.0)) + juce::String::fromUTF8 (" kHz  \xc2\xb7  A ")
                    + juce::String (owner.project.getStandardPitch(), 1).trimCharactersAtEnd ("0").trimCharactersAtEnd (".") + " Hz"
                    + juce::String::fromUTF8 ("  \xc2\xb7  ") + juce::String ((int) owner.project.getSnippets().size()) + " snippets",
                    head.removeFromTop (18).withTrimmedRight (folderButton.getWidth() + 2), juce::Justification::centredLeft, true);

        if (owner.project.getSnippets().empty() && owner.project.getFolders().isEmpty())
        {
            g.setFont (Theme::font (12.5f));
            g.drawFittedText (juce::String::fromUTF8 ("The library is empty. Import\xe2\x80\xa6 brings bach.roll text files and sound files in; they can also be dropped here."),
                              getLocalBounds().withTrimmedTop (headHeight + 14).reduced (14, 0).removeFromTop (70), juce::Justification::topLeft, 4);
        }

        // Stage 15f: how many the search found, beside its field.
        if (searched().isNotEmpty() && search.isVisible())
        {
            g.setColour (foundCount == 0 ? Theme::warning : Theme::textMuted);
            g.setFont (Theme::font (11.5f));
            g.drawText (foundCount == 0 ? juce::String ("none found") : juce::String (foundCount) + " found",
                        juce::Rectangle<int> (search.getRight() + 6, search.getY(), foundWidth - 6, search.getHeight()), juce::Justification::centredLeft, false);
        }

        if (owner.notice.isNotEmpty())
        {
            g.setColour (owner.noticeIsProblem ? Theme::warning : Theme::textMuted);
            g.setFont (Theme::font (11.5f));
            g.drawFittedText (owner.notice, getLocalBounds().removeFromBottom (noticeHeight).reduced (12, 4), juce::Justification::centredLeft, 3);
        }
    }

    void resized() override
    {
        auto area = getLocalBounds();
        auto head = area.removeFromTop (headHeight);
        search.setBounds (head.removeFromBottom (searchHeight).withTrimmedBottom (6).withTrimmedLeft (10).withTrimmedRight (10 + foundWidth));
        folderButton.setBounds (head.withTrimmedTop (36).removeFromRight (84).withTrimmedRight (10).withSizeKeepingCentre (74, 20));
        importButton.setBounds (head.removeFromRight (84).withTrimmedRight (10).withSizeKeepingCentre (74, 26).translated (0, -8));
        newButton.setBounds (head.removeFromRight (62).withTrimmedRight (4).withSizeKeepingCentre (58, 26).translated (0, -8));
        area.removeFromRight (1);
        if (owner.notice.isNotEmpty()) area.removeFromBottom (noticeHeight);
        viewport.setBounds (area);
        // The rows follow the width: a miniature a third as high as it is wide, and the line with the name under it.
        snippetHeight = juce::jlimit (70, 300, juce::roundToInt ((float) (area.getWidth() - 20) * 0.34f)) + captionHeight + 10;
        rows.layout (juce::jmax (1, viewport.getMaximumVisibleWidth()));
    }

    static constexpr int captionHeight = 20, searchHeight = 30, headHeight = 62 + searchHeight, noticeHeight = 52, folderHeight = 26, indent = 14;
    static constexpr int foundWidth = 74;

private:
    /** The rows: folders and snippets, as `SnippetFolders::rows` lists them (stage 13d.1). A click on a snippet opens
        it, on a folder opens or closes it; a row is dragged onto a folder, or onto a row of the place it should lie in. */
    struct Rows : public juce::Component
    {
        explicit Rows (List& l) : list (l) {}

        struct Placed { maket::SnippetFolders::Row row; int y = 0, height = 0; };
        std::vector<Placed> placed;

        void layout (int width)
        {
            placed.clear();
            int y = 0;
            // Stage 15f: with something typed in the search field, only what was found, its folders all open.
            const auto& library = list.owner.project;
            const auto typed = list.searched();
            list.foundCount = 0;
            const auto shown = typed.isEmpty() ? library.getFolders().rows (library.snippetIds())
                                               : library.getFolders().rowsFound (library.snippetIds(),
                                                     [&library] (const juce::String& id) { const auto* one = library.find (id); return one != nullptr ? one->name : juce::String(); },
                                                     typed, &list.foundCount);
            for (const auto& row : shown)
            {
                const int height = row.isFolder ? folderHeight : list.snippetHeight;
                placed.push_back ({ row, y, height });
                y += height;
            }
            setSize (width, juce::jmax (y + 40, list.viewport.getMaximumVisibleHeight()));      // (room under the last row, to drop on and to click: the top of the list)
        }

        const Placed* at (int y) const
        {
            for (const auto& p : placed) if (y >= p.y && y < p.y + p.height) return &p;
            return nullptr;
        }

        void paint (juce::Graphics& g) override
        {
            const auto clip = g.getClipBounds();
            const auto& library = list.owner.project;
            const auto ids = library.snippetIds();
            for (const auto& p : placed)
            {
                if (p.y > clip.getBottom() || p.y + p.height < clip.getY()) continue;
                const int x = p.row.depth * indent;
                if (p.row.isFolder)
                {
                    const auto* folder = library.getFolders().find (p.row.id);
                    if (folder == nullptr) continue;
                    const juce::Rectangle<int> row (0, p.y, getWidth(), p.height);
                    g.setColour (Theme::header.withAlpha (0.55f));
                    g.fillRect (row.withTrimmedLeft (x));
                    // Stage 15f: the folder's colour (its own, or that of the folder it lies in), as a wash and a bar on the left.
                    if (const auto value = maket::SnippetFolders::colourValue (library.getFolders().colourOfFolder (folder->id)); value != 0)
                    {
                        g.setColour (juce::Colour (value).withAlpha (0.22f));
                        g.fillRect (row.withTrimmedLeft (x));
                        g.setColour (juce::Colour (value));
                        g.fillRect (x, p.y, 4, p.height - 1);
                    }
                    if (dragging && target == p.row.id) { g.setColour (Theme::accent); g.drawRect (row.withTrimmedLeft (x).reduced (1), 2); }
                    // The small triangle: to the right when closed, down when open (while a search shows, all are open).
                    juce::Path triangle;
                    const float cx = (float) x + 14.0f, cy = (float) p.y + (float) p.height * 0.5f;
                    if (folder->open || list.searched().isNotEmpty()) triangle.addTriangle (cx - 4.5f, cy - 2.5f, cx + 4.5f, cy - 2.5f, cx, cy + 3.5f);
                    else              triangle.addTriangle (cx - 2.5f, cy - 4.5f, cx - 2.5f, cy + 4.5f, cx + 3.5f, cy);
                    g.setColour (Theme::textMuted);
                    g.fillPath (triangle);
                    const int count = library.getFolders().count (folder->id, ids);
                    auto text = row.withTrimmedLeft (x + 26).withTrimmedRight (10);
                    g.setFont (Theme::font (11.0f));
                    g.drawText (juce::String (count), text.removeFromRight (34), juce::Justification::centredRight, false);
                    g.setColour (Theme::text);
                    g.setFont (Theme::font (12.5f, true));
                    g.drawText (folder->name, text, juce::Justification::centredLeft, true);
                    g.setColour (Theme::line.withAlpha (0.6f));
                    g.fillRect (x, p.y + p.height - 1, getWidth() - x, 1);
                }
                else if (const auto* info = library.find (p.row.id))
                {
                    g.saveState();
                    g.setOrigin (x, p.y);
                    list.paintSnippet (g, *info, getWidth() - x, p.height, info->id == list.selected);
                    g.restoreState();
                    // Stage 15f: the colour of its folder, as a bar down the left of its row.
                    if (const auto value = maket::SnippetFolders::colourValue (library.getFolders().colourOfSnippet (info->id)); value != 0)
                    {
                        g.setColour (juce::Colour (value));
                        g.fillRect (x + (info->id == list.selected ? 3 : 0), p.y, 4, p.height - 1);
                    }
                    // Stage 13e: one of several that are picked.
                    if (list.picked.contains (p.row.id))
                    {
                        g.setColour (Theme::accent.withAlpha (0.2f));
                        g.fillRect (x, p.y, getWidth() - x, p.height - 1);
                        g.setColour (Theme::accent.withAlpha (0.85f));
                        g.drawRect (x, p.y, getWidth() - x, p.height - 1, 1);
                    }
                    if (dragging && ! pressed.isFolder && list.movedWith (pressed.id).contains (p.row.id)) { g.setColour (Theme::accent.withAlpha (0.5f)); g.drawRect (x, p.y, getWidth() - x, p.height, 1); }
                }
            }
            // A drop on the top of the list: a line down the left edge.
            if (dragging && targetIsTop) { g.setColour (Theme::accent); g.fillRect (0, 0, 3, getHeight()); }
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            dragging = false;
            const auto* p = at (e.y);
            pressed = p != nullptr ? p->row : maket::SnippetFolders::Row();
            pressedWithShift = e.mods.isShiftDown();
            pressedWithCommand = e.mods.isCommandDown() && ! e.mods.isPopupMenu();
            if (! e.mods.isPopupMenu()) return;
            if (p == nullptr)               list.owner.showListMenu();
            else if (p->row.isFolder)       list.owner.showFolderMenu (p->row.id);
            else                            list.owner.showMenuFor (p->row.id);
            pressed = {};
        }

        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (pressed.id.isEmpty() || e.mods.isPopupMenu()) return;
            if (! dragging && e.getDistanceFromDragStart() < 6) return;
            dragging = true;
            setMouseCursor (juce::MouseCursor::DraggingHandCursor);
            // Where it would go: into the folder under the mouse, or into the folder of the snippet under it; under the last row, to the top.
            const auto& folders = list.owner.project.getFolders();
            const auto* p = at (e.y);
            juce::String into = p == nullptr ? juce::String() : p->row.isFolder ? p->row.id : folders.folderOf (p->row.id);
            if (pressed.isFolder && into.isNotEmpty() && folders.isInside (into, pressed.id)) into = "-";      // (not into itself: nowhere)
            if (into != target || targetIsTop != into.isEmpty()) { target = into; targetIsTop = into.isEmpty(); repaint(); }
            // Near the upper or lower edge the list scrolls along.
            const int inView = e.getEventRelativeTo (&list.viewport).y;
            if (inView < 24) list.viewport.setViewPosition (0, juce::jmax (0, list.viewport.getViewPositionY() - 12));
            else if (inView > list.viewport.getHeight() - 24) list.viewport.setViewPosition (0, list.viewport.getViewPositionY() + 12);
        }

        void mouseUp (const juce::MouseEvent& e) override
        {
            const auto was = pressed;
            const bool dragged = dragging;
            const auto into = target;
            pressed = {};
            dragging = false;
            target.clear();
            targetIsTop = false;
            setMouseCursor (juce::MouseCursor::NormalCursor);
            repaint();
            if (was.id.isEmpty() || e.mods.isPopupMenu()) return;
            if (dragged)
            {
                if (into == "-") return;
                if (was.isFolder) list.owner.moveFolderInto (was.id, into);
                else              list.owner.putSeveralInFolder (list.movedWith (was.id), into);     // (stage 13e: all that are picked go along)
                return;
            }
            const auto* p = at (e.y);
            if (p == nullptr || p->row.id != was.id) return;
            if (was.isFolder) { if (list.searched().isEmpty()) list.owner.toggleFolder (was.id); return; }      // (while a search shows, folders are open as they are)
            // Stage 13e: with shift every snippet from the one clicked before up to this one is picked, with cmd
            // this one more (or one less); they are then moved together. A plain click opens, as before.
            if (pressedWithShift)        list.pickUpTo (was.id);
            else if (pressedWithCommand) list.togglePicked (was.id);
            else
            {
                list.clearPicked (was.id);
                list.owner.openSnippet (was.id);
            }
        }

        List& list;
        maket::SnippetFolders::Row pressed;
        juce::String target;            // while dragging: the folder it would go into ("-": nowhere)
        bool dragging = false, targetIsTop = false;
        bool pressedWithShift = false, pressedWithCommand = false;
    };

    void paintSnippet (juce::Graphics& g, const maket::SnippetInfo& s, int width, int height, bool isSelected) const
    {
        const int openAt = owner.indexOfSnippet (s.id);

        if (isSelected || openAt >= 0)
        {
            g.setColour (isSelected ? Theme::accent.withAlpha (0.16f) : Theme::header.withAlpha (0.6f));
            g.fillRect (0, 0, width, height);
        }
        if (isSelected) { g.setColour (Theme::accent); g.fillRect (0, 0, 3, height); }

        // The miniature: the notes as lines, across by time, up and down by pitch. It takes the width of the list,
        // so that a wider list gives larger miniatures (stage 3b.1).
        const juce::Rectangle<float> mini (10.0f, 7.0f, (float) width - 20.0f, (float) (height - captionHeight - 10));
        g.setColour (miniPaper);
        g.fillRoundedRectangle (mini, 3.0f);
        const auto found = owner.miniatures.find (s.id);
        if (s.isContainer())
        {
            // Stage 13e: a container of the build surface, as its blocks on its tracks.
            const auto& library = owner.project;
            if (const auto* inside = library.containerOf (s.id))
                containerpicture::paint (g, mini.reduced (4.0f, 4.0f), *inside, [&library] (const juce::String& id) { const auto* one = library.find (id); return one != nullptr && one->isNotes(); }, miniInk);
        }
        else if (s.isAudio())
        {
            // A sound: from its lowest to its highest value, column by column.
            const auto inner = mini.reduced (4.0f, 4.0f);
            const int columns = (int) s.overview.size() / 2;
            g.setColour (miniInk.withAlpha (0.85f));
            const float middle = inner.getCentreY(), half = inner.getHeight() * 0.5f;
            for (int c = 0; c < columns; ++c)
            {
                const float x = inner.getX() + inner.getWidth() * (float) c / (float) columns;
                const float top = middle - s.overview[(size_t) c * 2 + 1] * half, bottom = middle - s.overview[(size_t) c * 2] * half;
                g.fillRect (x, top, juce::jmax (1.0f, inner.getWidth() / (float) columns), juce::jmax (1.0f, bottom - top));
            }
        }
        else if (found != owner.miniatures.end())
        {
            const auto inner = mini.reduced (4.0f, 4.0f);
            const float thickness = inner.getHeight() > 90.0f ? 1.5f : 1.0f;
            for (const auto& l : found->second)
            {
                g.setColour (miniInk.withAlpha (0.3f + 0.65f * l.weight));
                const float x0 = inner.getX() + l.x0 * inner.getWidth(), x1 = juce::jmax (x0 + 1.0f, inner.getX() + l.x1 * inner.getWidth());
                g.drawLine (x0, inner.getY() + l.y0 * inner.getHeight(), x1, inner.getY() + l.y1 * inner.getHeight(), thickness);
            }
        }

        // Under it one line: the name, and as much of the counts as there is room for.
        auto caption = juce::Rectangle<int> (12, height - captionHeight - 3, width - 24, captionHeight);
        const auto nameFont = Theme::font (13.0f, openAt >= 0), factsFont = Theme::font (11.0f);
        const int nameWidth = juce::roundToInt (juce::GlyphArrangement::getStringWidth (nameFont, s.name)) + 10;
        const juce::String length = lengthText (s.length);
        const juce::String notes = s.isAudio() ? length : s.isContainer() ? juce::String (s.blocks) + (s.blocks == 1 ? " block, " : " blocks, ") + length
                                                : juce::String (s.notes) + " notes, " + length;
        const juce::String all3 = s.isAudio() ? juce::String (s.channels == 2 ? "sound, stereo, " : "sound, mono, ") + length
                                : s.isContainer() ? "container, " + notes
                                              : juce::String (s.voices) + (s.voices == 1 ? " voice, " : " voices, ") + notes;
        juce::String facts;
        for (const auto& candidate : { all3, notes, length })
            if (facts.isEmpty() && nameWidth + juce::roundToInt (juce::GlyphArrangement::getStringWidth (factsFont, candidate)) <= caption.getWidth())
                facts = candidate;
        g.setColour (Theme::textMuted);
        g.setFont (factsFont);
        g.drawText (facts, caption, juce::Justification::centredRight, false);
        g.setColour (Theme::text);
        g.setFont (nameFont);
        if (s.isContainer())
        {
            juce::Path diamond;
            const auto mark = caption.removeFromLeft (13).toFloat();
            const float cx = mark.getX() + 4.5f, cy = mark.getCentreY();
            diamond.addQuadrilateral (cx, cy - 4.5f, cx + 4.5f, cy, cx, cy + 4.5f, cx - 4.5f, cy);
            g.fillPath (diamond);
        }
        g.drawText (s.name, facts.isEmpty() ? caption : caption.withTrimmedRight (juce::roundToInt (juce::GlyphArrangement::getStringWidth (factsFont, facts)) + 8),
                    juce::Justification::centredLeft, true);

        g.setColour (Theme::line.withAlpha (0.6f));
        g.fillRect (0, height - 1, width, 1);
    }

    LibraryPage& owner;
    juce::Viewport viewport;
    Rows rows;
    juce::String selected;
    juce::StringArray picked;       // stage 13e: the snippets picked with shift or cmd, to be moved together
    juce::String anchor;            //            the snippet clicked last: where a shift click counts from
    int snippetHeight = 90;
    int foundCount = 0;             // stage 15f: how many snippets the search shows
    juce::TextButton importButton, newButton, folderButton;
    SearchField search;
};

//==============================================================================
// The row of tabs, one for every open snippet.

class LibraryPage::Tabs : public juce::Component
{
public:
    explicit Tabs (LibraryPage& o) : owner (o) {}

    void paint (juce::Graphics& g) override
    {
        g.fillAll (Theme::panel);
        g.setColour (Theme::line);
        g.fillRect (0, getHeight() - 1, getWidth(), 1);

        for (int i = 0; i < (int) owner.open.size(); ++i)
        {
            const auto r = tabBounds (i);
            const bool isFront = i == owner.frontIndex;
            const bool plays = owner.open[(size_t) i].isPlaying();
            if (isFront)
            {
                g.setColour (Theme::header);
                g.fillRect (r);
                g.setColour (Theme::accent);
                g.fillRect (r.getX(), r.getBottom() - 2, r.getWidth(), 2);
            }
            g.setColour (Theme::line);
            g.fillRect (r.getRight() - 1, r.getY() + 6, 1, r.getHeight() - 12);

            auto text = r.reduced (10, 0).withTrimmedRight (16);
            if (plays)
            {
                // A small triangle: this one sounds.
                juce::Path triangle;
                const float cx = (float) text.getX() + 4.0f, cy = (float) r.getCentreY();
                triangle.addTriangle (cx - 3.5f, cy - 5.0f, cx - 3.5f, cy + 5.0f, cx + 5.0f, cy);
                g.setColour (juce::Colour (0xff57de33));
                g.fillPath (triangle);
                text.removeFromLeft (14);
            }
            g.setColour (isFront ? Theme::text : Theme::textMuted);
            g.setFont (Theme::font (12.5f, isFront));
            g.drawText (owner.tabTitle (i), text, juce::Justification::centredLeft, true);

            // The cross that closes the tab.
            const auto cross = crossBounds (i).toFloat().reduced (5.0f);
            g.setColour (Theme::textMuted.withAlpha (i == hoverCross ? 1.0f : 0.6f));
            g.drawLine (cross.getX(), cross.getY(), cross.getRight(), cross.getBottom(), 1.3f);
            g.drawLine (cross.getRight(), cross.getY(), cross.getX(), cross.getBottom(), 1.3f);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        for (int i = 0; i < (int) owner.open.size(); ++i)
        {
            if (crossBounds (i).contains (e.getPosition())) { owner.closeTab (i); return; }
            if (tabBounds (i).contains (e.getPosition()))   { owner.bringToFront (i); return; }
        }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        int over = -1;
        for (int i = 0; i < (int) owner.open.size(); ++i)
            if (crossBounds (i).contains (e.getPosition())) over = i;
        if (over != hoverCross) { hoverCross = over; repaint(); }
    }

    void mouseExit (const juce::MouseEvent&) override       { if (hoverCross != -1) { hoverCross = -1; repaint(); } }

private:
    juce::Rectangle<int> tabBounds (int index) const
    {
        const int count = juce::jmax (1, (int) owner.open.size());
        const int width = juce::jlimit (90, 220, getWidth() / count);
        return { index * width, 0, width, getHeight() - 1 };
    }

    juce::Rectangle<int> crossBounds (int index) const
    {
        const auto r = tabBounds (index);
        return { r.getRight() - 24, r.getCentreY() - 9, 18, 18 };
    }

    LibraryPage& owner;
    int hoverCross = -1;
};

//==============================================================================
// The start panel: shown when no snippet is open.

class LibraryPage::Start : public juce::Component
{
public:
    explicit Start (LibraryPage& o) : owner (o)
    {
        newButton.setButtonText (juce::String::fromUTF8 ("New project\xe2\x80\xa6"));
        openButton.setButtonText (juce::String::fromUTF8 ("Open project\xe2\x80\xa6"));
        rollButton.setButtonText (juce::String::fromUTF8 ("Open a bach roll\xe2\x80\xa6"));
        importButton.setButtonText (juce::String::fromUTF8 ("Import\xe2\x80\xa6"));
        newButton.onClick    = [this] { owner.newProject(); };
        openButton.onClick   = [this] { owner.chooseProject(); };
        rollButton.onClick   = [this] { owner.chooseRoll(); };
        importButton.onClick = [this] { owner.chooseRollsToImport(); };
        // Stage 15f: Help is one click away from where Maket opens.
        helpButton.setButtonText ("Help");
        helpButton.setTooltip ("Opens Maket Help: getting started, every part of Maket, and every key, preference and Edition command.");
        helpButton.onClick   = [this] { if (owner.onHelp) owner.onHelp(); };
        aboutButton.setButtonText ("About Maket");
        aboutButton.setTooltip ("The version, the credits, the statement on bach, the licence and what Maket is built on.");
        aboutButton.onClick  = [this] { if (owner.onAbout) owner.onAbout(); };
        for (auto* b : { &newButton, &openButton, &rollButton, &importButton, &helpButton, &aboutButton }) { styleButton (*b); addAndMakeVisible (*b); }
        refresh();
    }

    void refresh()
    {
        recent.clear();
        if (! owner.project.isOpen())
            for (const auto& path : owner.windowState.recentProjects())
            {
                auto* b = recent.add (new juce::TextButton());
                const juce::File folder (path);
                const bool there = maket::Project::isProject (folder);
                // Stage 15b: projects lie where one wants them, so the list says where each is.
                b->setButtonText (folder.getFileName() + "   in " + shownPath (folder.getParentDirectory()) + (there ? juce::String() : juce::String ("  (not found)")));
                b->setTooltip (path);
                b->setEnabled (there);
                // Opening the project rebuilds this very list of buttons. That must not happen while the click on one
                // of them is still being handled (it crashed on the Mac at 3b), so the opening waits for the click to end.
                b->onClick = [safe = juce::Component::SafePointer<LibraryPage> (&owner), folder]
                {
                    juce::MessageManager::callAsync ([safe, folder] { if (safe != nullptr) safe->openProject (folder); });
                };
                styleButton (*b);
                addAndMakeVisible (b);
            }
        const bool inProject = owner.project.isOpen();
        newButton.setVisible (! inProject);
        openButton.setVisible (! inProject);
        importButton.setVisible (inProject);
        aboutButton.setVisible (! inProject);
        resized();
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (Theme::background);
        auto column = columnArea();
        if (column.getWidth() < 160) return;

        g.setColour (Theme::text);
        g.setFont (Theme::font (26.0f, true));
        g.drawText (owner.project.isOpen() ? owner.project.getName() : juce::String ("Maket"), column.removeFromTop (38), juce::Justification::centredLeft, true);
        g.setColour (Theme::textMuted);
        g.setFont (Theme::font (13.5f));
        g.drawFittedText (owner.project.isOpen()
                              ? juce::String ("Click a snippet in the library to open it; several can be open at once, each in a tab. "
                                              "Import brings bach.roll and bach.score text files, bach shelves, MIDI files, OpenMusic instances, SPEAR analyses, MusicXML files, sound files and soundfonts (.sf2) into the project; the files themselves are not touched.")
                              : juce::String ("A project is a folder that holds a library of snippets. Make a new one, open one, "
                                              "or open a single bach.roll text file for a look outside any project."),
                          column.removeFromTop (44), juce::Justification::topLeft, 3);

        if (! owner.project.isOpen() && ! recent.isEmpty())
        {
            g.setColour (Theme::text);
            g.setFont (Theme::font (13.5f, true));
            g.drawText ("Projects opened last", recentHeading, juce::Justification::centredLeft, true);
        }
        if (owner.notice.isNotEmpty() && ! owner.project.isOpen())
        {
            g.setColour (owner.noticeIsProblem ? Theme::warning : Theme::textMuted);
            g.setFont (Theme::font (12.5f));
            g.drawFittedText (owner.notice, noticeArea, juce::Justification::topLeft, 3);
        }
        // Stage 15f: whose work this stands on, and the licence, where Maket opens.
        if (! owner.project.isOpen() && footArea.getHeight() > 30)
        {
            g.setColour (Theme::textMuted.withAlpha (0.85f));
            g.setFont (Theme::font (12.0f));
            g.drawFittedText ("Maket is free software under the GNU Affero General Public License, version 3, and comes without any warranty. "
                              "bach, whose roll Maket follows and whose files it reads and writes, is the work of Andrea Agostini and Daniele Ghisi; "
                              "nothing of its code is in Maket. Credits, licence and what Maket is built on: About Maket.",
                              footArea, juce::Justification::bottomLeft, 4);
        }
    }

    void resized() override
    {
        auto column = columnArea();
        column.removeFromTop (38 + 44 + 12);
        auto row = column.removeFromTop (30);
        for (auto* b : { &newButton, &openButton, &importButton, &rollButton })
            if (b->isVisible()) { b->setBounds (row.removeFromLeft (b == &rollButton ? 150 : 140)); row.removeFromLeft (8); }
        helpButton.setBounds (row.removeFromLeft (juce::jmin (70, row.getWidth())));
        row.removeFromLeft (8);
        aboutButton.setBounds (row.removeFromLeft (juce::jmin (110, row.getWidth())));
        column.removeFromTop (10);
        noticeArea = column.removeFromTop (owner.notice.isNotEmpty() ? 44 : 0);
        column.removeFromTop (14);
        recentHeading = column.removeFromTop (24);
        column.removeFromTop (4);
        for (auto* b : recent) { b->setBounds (column.removeFromTop (28).withWidth (juce::jmin (520, column.getWidth()))); column.removeFromTop (4); }
        // The lines at the foot stand at the bottom of the panel, when the list of projects leaves them room.
        const int footTop = getHeight() - 26 - 64;
        footArea = footTop > column.getY() + 12 ? juce::Rectangle<int> (column.getX(), footTop, juce::jmin (620, column.getWidth()), 64) : juce::Rectangle<int>();
    }

private:
    juce::Rectangle<int> columnArea() const
    {
        const int width = juce::jmin (620, getWidth() - 80);
        return juce::Rectangle<int> (juce::jmax (40, (getWidth() - width) / 2), juce::jmax (30, getHeight() / 7), juce::jmax (0, width), juce::jmax (0, getHeight() - 60));
    }

    LibraryPage& owner;
    juce::TextButton newButton, openButton, rollButton, importButton, helpButton, aboutButton;
    juce::OwnedArray<juce::TextButton> recent;
    juce::Rectangle<int> recentHeading, noticeArea, footArea;
};

//==============================================================================
// Stage 15b: the copy of a project.

/** The copy runs on a thread of its own, so that a project with much sound does not freeze the window; a small
    window shows how far it is and can break it off. */
class LibraryPage::CopyJob : private juce::Thread, private juce::Timer
{
public:
    CopyJob (LibraryPage& o, const juce::File& source, const juce::File& target, bool goOnInCopy)
        : juce::Thread ("Maket project copy"), from (source), to (target), goOn (goOnInCopy), owner (o)
    {
        window = std::make_unique<juce::AlertWindow> (goOn ? "Save As" : "Save a Copy",
                                                      "Copying \"" + from.getFileName() + "\" to " + shownPath (to) + juce::String::fromUTF8 ("\xe2\x80\xa6"),
                                                      juce::MessageBoxIconType::NoIcon);
        window->addProgressBarComponent (shown);
        for (auto* child : window->getChildren())
            if (auto* bar = dynamic_cast<juce::ProgressBar*> (child))
            {
                bar->setColour (juce::ProgressBar::backgroundColourId, Theme::line);
                bar->setColour (juce::ProgressBar::foregroundColourId, Theme::accent.withAlpha (0.75f));
            }
        window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        // The window's answer may come after this job is gone (the window is closed when the job ends, and its answer is
        // given a moment later), so the answer is written into a flag that both hold, never into the job itself.
        window->enterModalState (true, juce::ModalCallbackFunction::create ([flag = brokenOff] (int) { flag->store (true); }), false);
        startThread();
        startTimerHz (20);
    }

    ~CopyJob() override
    {
        stopTimer();
        brokenOff->store (true);
        stopThread (-1);        // it ends after the file it is copying; a thread is never cut off in the middle of one
        if (window != nullptr && window->isCurrentlyModal()) window->exitModalState (0);
    }

    const juce::File from, to;
    const bool goOn;
    juce::Result result { juce::Result::ok() };
    maket::Project::CopyCount count;

private:
    void run() override
    {
        result = maket::Project::copyProject (from, to, &count, [this, flag = brokenOff] (double done)
        {
            fraction = done;
            return ! flag->load() && ! threadShouldExit();
        });
        finished = true;
    }

    void timerCallback() override
    {
        shown = fraction.load();
        if (! finished.load()) return;
        stopTimer();
        // The owner takes the job away, so nothing of it is touched after this call.
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<LibraryPage> (&owner)] { if (safe != nullptr) safe->copyFinished(); });
    }

    LibraryPage& owner;
    std::unique_ptr<juce::AlertWindow> window;
    std::atomic<double> fraction { 0.0 };
    const std::shared_ptr<std::atomic<bool>> brokenOff { std::make_shared<std::atomic<bool>> (false) };
    std::atomic<bool> finished { false };
    double shown = 0.0;
};

//==============================================================================

LibraryPage::LibraryPage (maket::Settings& s, maket::Bindings& b, maket::WindowState& w, maket::OscScheduler& o, maket::Synth& sy, AudioOutput& a, maket::SoundPlayer& sp)
    : settings (s), bindings (b), windowState (w), scheduler (o), synth (sy), audio (a), soundPlayer (sp)
{
    setOpaque (true);       // it fills its whole area: what lies behind it need not be drawn
    list = std::make_unique<List> (*this);
    tabs = std::make_unique<Tabs> (*this);
    start = std::make_unique<Start> (*this);
    addChildComponent (*list);
    addChildComponent (*tabs);
    addAndMakeVisible (*start);
}

LibraryPage::~LibraryPage()
{
    copyJob.reset();            // (stage 15b: a copy that still runs is broken off)
    // Changes that still wait are written while the project and the list are still here; then the editors go.
    flushChanges();
    for (auto& o : open)
        if (o.page != nullptr) o.page->onRollChanged = nullptr;
    open.clear();
}

// --- Stage 4a: a changed roll is kept ---------------------------------------------

void LibraryPage::flushChanges()
{
    for (auto& o : open)
        if (o.page != nullptr) o.page->flushChanges();
}

void LibraryPage::keysChanged()
{
    for (auto& o : open)
    {
        if (o.page != nullptr)  o.page->keysChanged();
        if (o.sound != nullptr) o.sound->keysChanged();
    }
}

juce::StringArray LibraryPage::unexportedRolls() const
{
    juce::StringArray names;
    for (const auto& o : open)
        if (o.page != nullptr && o.id.isEmpty() && o.page->hasUnkeptChanges()) names.add (o.page->getTitle());
    return names;
}

juce::StringArray LibraryPage::programsOf (const juce::String& voiceName)
{
    if (! project.isOpen()) return {};
    if (programsOfFolder != project.getFolder())
    {
        // Every note snippet of the project is read once (a roll is read in a few milliseconds).
        programs.clear();
        programsOfFolder = project.getFolder();
        for (const auto& snippet : project.getSnippets())
        {
            if (snippet.kind != "notes") continue;
            maket::Roll roll;
            juce::StringArray remarks;
            if (project.loadRoll (snippet.id, roll, remarks).failed()) continue;
            for (const auto& voice : roll.voices)       // (stage 7b: by the instrument a voice plays on)
                if (voice.playsOn().isNotEmpty()) maket::slots::gatherPrograms (roll, voice.playsOn(), programs[voice.playsOn()]);
        }
    }
    const auto found = programs.find (voiceName.trim());
    return found != programs.end() ? found->second : juce::StringArray();
}

void LibraryPage::instrumentRenamed (const juce::String& was, maket::playing::VoiceEngine engine, const juce::String& now)
{
    for (auto& o : open)
        if (o.page != nullptr) o.page->instrumentRenamed (was, engine, now);
    programsOfFolder = juce::File();            // the programs seen are kept by instrument: read again when asked
    if (list != nullptr) list->refresh();
}

void LibraryPage::setEditionPanelShown (bool shouldShow)
{
    auto& memory = maket::edition::memory();
    if (memory.panelShown != shouldShow) { memory.panelShown = shouldShow; memory.save(); }
    for (auto& o : open)
        if (o.page != nullptr) o.page->setEditionPanelShown (shouldShow);
    if (onCommandsChanged) onCommandsChanged();
}

void LibraryPage::keepRoll (const juce::String& id, const maket::Roll& roll)
{
    // The snippet's file is bach.roll text: after every change it holds the roll as bach would save it.
    const auto kept = project.saveRoll (id, roll);
    if (kept.failed()) { setNotice ("The change could not be written to the snippet: " + kept.getErrorMessage(), true); return; }
    const int at = indexOfSnippet (id);
    if (at >= 0 && open[(size_t) at].page != nullptr) open[(size_t) at].page->markKept();
    miniatures[id] = maket::notation::miniatureOf (roll);
    if (programsOfFolder == project.getFolder())        // stage 4e.3: the names of this roll join those already read
        for (const auto& voice : roll.voices)
            if (voice.playsOn().isNotEmpty()) maket::slots::gatherPrograms (roll, voice.playsOn(), programs[voice.playsOn()]);
    if (onSnippetChanged) onSnippetChanged (id);        // the build surface's blocks of this snippet play the new notes
    if (list != nullptr) list->refresh();
    if (onCommandsChanged) onCommandsChanged();
}

juce::String LibraryPage::soundFacts (const maket::SnippetInfo& s) const
{
    const int ms = juce::roundToInt (s.length);
    juce::String text = juce::String (s.channels == 2 ? "stereo" : "mono") + ", " + juce::String (project.getSampleRate() / 1000.0) + " kHz, "
                        + juce::String (ms / 60000) + "'" + juce::String ((ms % 60000) / 1000.0, 3).paddedLeft ('0', 6) + "\"";
    if (s.sourceRate > 0.0 && std::abs (s.sourceRate - project.getSampleRate()) > 0.5)
        text << "   (the file it came from has " << juce::String (s.sourceRate / 1000.0) << " kHz; converted on import)";
    return text;
}

EditionPage* LibraryPage::front() const
{
    return frontIndex >= 0 && frontIndex < (int) open.size() ? open[(size_t) frontIndex].page.get() : nullptr;
}

SoundPage* LibraryPage::frontSound() const
{
    return frontIndex >= 0 && frontIndex < (int) open.size() ? open[(size_t) frontIndex].sound.get() : nullptr;
}

bool LibraryPage::anythingPlays() const
{
    for (const auto& o : open) if (o.isPlaying()) return true;
    return false;
}

int LibraryPage::indexOfSnippet (const juce::String& id) const
{
    for (size_t i = 0; i < open.size(); ++i) if (open[i].id == id && id.isNotEmpty()) return (int) i;
    return -1;
}

juce::String LibraryPage::tabTitle (int index) const
{
    const auto& o = open[(size_t) index];
    if (o.id.isNotEmpty())
        if (const auto* s = project.find (o.id)) return s->name;
    return (o.page != nullptr ? o.page->getTitle() : o.sound->getTitle())
           + (o.page != nullptr && o.page->hasUnkeptChanges() ? juce::String::fromUTF8 ("  \xc2\xb7  changed, not exported") : juce::String())
           + (project.isOpen() ? juce::String::fromUTF8 ("  \xc2\xb7  not in the library") : juce::String());
}

void LibraryPage::changed()
{
    if (list != nullptr)
    {
        list->setVisible (project.isOpen() && listVisible);
        list->refresh();
        const auto* f = frontIndex >= 0 ? &open[(size_t) frontIndex] : nullptr;
        list->showSelected (f != nullptr ? f->id : juce::String());
    }
    tabs->setVisible (! open.empty());
    tabs->repaint();
    start->setVisible (open.empty());
    start->refresh();
    resized();
    repaint();
    if (onChanged) onChanged();
}

void LibraryPage::setNotice (const juce::String& text, bool isProblem)
{
    notice = text;
    noticeIsProblem = isProblem;
    if (list != nullptr) { list->resized(); list->repaint(); }
    start->resized();
    start->repaint();
}

//==============================================================================
// The project.

juce::String LibraryPage::shownPath (const juce::File& file)
{
    const auto home = juce::File::getSpecialLocation (juce::File::userHomeDirectory);
    if (file == home) return "~";
    if (file.isAChildOf (home)) return "~/" + file.getRelativePathFrom (home).replaceCharacter ('\\', '/');
    return file.getFullPathName();
}

std::vector<juce::File> LibraryPage::projectPlaces (juce::StringArray& labels, bool beside) const
{
    std::vector<juce::File> places;
    const auto add = [&places, &labels] (const juce::File& place, const juce::String& label)
    {
        if (place == juce::File() || std::find (places.begin(), places.end(), place) != places.end()) return;
        places.push_back (place);
        labels.add (label);
    };
    const auto standard = settings.getFolder ("projectsFolder");
    if (beside && project.isOpen())
        add (project.getFolder().getParentDirectory(), "Beside this project: " + shownPath (project.getFolder().getParentDirectory()));
    add (standard, "The projects folder: " + shownPath (standard));
    // The places of the projects opened last, three at most: where one works is where the next one goes.
    int others = 0;
    for (const auto& path : windowState.recentProjects())
    {
        const auto place = juce::File (path).getParentDirectory();
        if (others >= 3 || ! place.isDirectory() || maket::Project::projectAround (place) != juce::File()) continue;
        const auto before = places.size();
        add (place, shownPath (place));
        if (places.size() > before) ++others;
    }
    labels.add (juce::String::fromUTF8 ("Another place\xe2\x80\xa6"));
    return places;
}

void LibraryPage::newProject()
{
    juce::StringArray labels;
    const auto places = projectPlaces (labels, false);
    auto* w = new juce::AlertWindow ("New project", "A project is a folder that carries the project's name. It is made in the place chosen under Where; "
                                                    "the projects folder of the preferences is the first offer.", juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", "", "Name");
    w->addComboBox ("rate", { "48 kHz", "96 kHz" }, "Sample rate");
    w->addComboBox ("where", labels, "Where");
    w->addButton ("Make", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w, places] (int result)
    {
        if (result != 1) return;
        const auto name = w->getTextEditorContents ("name").trim();
        const double rate = w->getComboBoxComponent ("rate")->getSelectedItemIndex() == 1 ? 96000.0 : 48000.0;
        const int where = w->getComboBoxComponent ("where")->getSelectedItemIndex();
        if (name.isEmpty()) { setNotice ("A project needs a name.", true); return; }
        if (where >= 0 && where < (int) places.size()) { makeProjectIn (places[(size_t) where], name, rate); return; }
        // Another place: the folder that will hold the project's folder.
        chooser = std::make_unique<juce::FileChooser> ("The folder in which the project \"" + name + "\" is made", settings.getFolder ("projectsFolder"));
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                              [this, name, rate] (const juce::FileChooser& fc)
                              {
                                  if (fc.getResult() != juce::File()) makeProjectIn (fc.getResult(), name, rate);
                              });
    }), true);
    if (auto* field = w->getTextEditor ("name")) field->grabKeyboardFocus();
}

void LibraryPage::makeProjectIn (const juce::File& place, const juce::String& name, double sampleRate)
{
    juce::File folder;
    if (const auto can = maket::Project::placeFor (place, name, folder); can.failed()) { setNotice (can.getErrorMessage(), true); return; }
    maket::Project made;
    if (const auto result = maket::Project::create (folder, sampleRate, settings.getDouble ("standardPitch"), made); result.failed())
    {
        setNotice (result.getErrorMessage(), true);
        return;
    }
    openProject (folder);
}

// --- Stage 15b: Save As and Save a Copy ------------------------------------------------------

void LibraryPage::saveProjectAs (bool goOnInCopy)
{
    if (! project.isOpen()) { setNotice ("Open a project first.", true); return; }
    if (copyJob != nullptr) return;
    juce::StringArray labels;
    const auto places = projectPlaces (labels, true);
    const auto count = maket::Project::countForCopy (project.getFolder());
    const auto name = project.getName();
    const auto offered = maket::Project::freeNameIn (project.getFolder().getParentDirectory(), goOnInCopy ? name : name + " copy");
    auto* w = new juce::AlertWindow (goOnInCopy ? "Save As" : "Save a Copy",
                                     "The whole project folder is copied under a new name: its library, sounds, soundfonts, surfaces and settings, "
                                     + juce::String (count.files) + (count.files == 1 ? " file, " : " files, ") + juce::File::descriptionOfSizeInBytes (count.bytes)
                                     + ". The project's Trash folder is left behind. "
                                     + (goOnInCopy ? "Maket goes on in the copy, and \"" + name + "\" stays as it is now."
                                                   : "You stay in \"" + name + "\"; the copy is a project of its own."),
                                     juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", offered, "Name of the copy");
    w->addComboBox ("where", labels, "Where");
    w->addButton (goOnInCopy ? "Save As" : "Save a Copy", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w, places, goOnInCopy] (int result)
    {
        if (result != 1 || ! project.isOpen()) return;
        const auto typed = w->getTextEditorContents ("name").trim();
        const int where = w->getComboBoxComponent ("where")->getSelectedItemIndex();
        if (typed.isEmpty()) { setNotice ("The copy needs a name.", true); return; }
        w->setVisible (false);
        if (where >= 0 && where < (int) places.size()) { copyProjectTo (places[(size_t) where], typed, goOnInCopy); return; }
        chooser = std::make_unique<juce::FileChooser> ("The folder in which the copy \"" + typed + "\" is made", project.getFolder().getParentDirectory());
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                              [this, typed, goOnInCopy] (const juce::FileChooser& fc)
                              {
                                  if (fc.getResult() != juce::File()) copyProjectTo (fc.getResult(), typed, goOnInCopy);
                              });
    }), true);
    if (auto* field = w->getTextEditor ("name")) { field->grabKeyboardFocus(); field->selectAll(); }
}

void LibraryPage::copyProjectTo (const juce::File& place, const juce::String& name, bool goOnInCopy)
{
    if (! project.isOpen() || copyJob != nullptr) return;
    juce::File target;
    if (const auto can = maket::Project::placeFor (place, name, target); can.failed()) { setNotice (can.getErrorMessage(), true); return; }
    // What is still in memory goes to disk first: the notes of the open rolls, and what others keep (the plugins' settings).
    flushChanges();
    if (onBeforeProjectCopy) onBeforeProjectCopy();
    copyJob = std::make_unique<CopyJob> (*this, project.getFolder(), target, goOnInCopy);
}

void LibraryPage::copyFinished()
{
    const auto job = std::move (copyJob);
    if (job == nullptr) return;
    if (job->result.failed()) { setNotice (job->result.getErrorMessage(), true); return; }
    const auto size = juce::String (job->count.files) + (job->count.files == 1 ? " file, " : " files, ") + juce::File::descriptionOfSizeInBytes (job->count.bytes);
    const auto place = shownPath (job->to.getParentDirectory());

    if (! job->goOn)
    {
        // The copy is among the projects opened last, under the one in front.
        if (project.isOpen())
        {
            windowState.addRecentProject (job->to.getFullPathName());
            windowState.addRecentProject (project.getFolder().getFullPathName());
            windowState.save();
        }
        setNotice ("A copy was made: \"" + job->to.getFileName() + "\" in " + place + " (" + size + "). You are still in \"" + job->from.getFileName() + "\".");
        return;
    }

    // Save As: on in the copy, with the tabs that were open (the snippets have the same ids there).
    juce::StringArray ids;
    juce::String frontId;
    for (const auto& o : open) if (o.id.isNotEmpty()) ids.add (o.id);
    if (frontIndex >= 0 && frontIndex < (int) open.size()) frontId = open[(size_t) frontIndex].id;
    if (! openProject (job->to)) return;
    const auto said = noticeIsProblem ? notice : juce::String();
    for (const auto& id : ids)
        if (const auto* info = project.find (id); info != nullptr && ! info->isContainer()) openSnippet (id);
    if (const int front = frontId.isNotEmpty() ? indexOfSnippet (frontId) : -1; front >= 0) bringToFront (front);
    setNotice ("Saved as \"" + job->to.getFileName() + "\" in " + place + " (" + size + "). You work in the copy now; \"" + job->from.getFileName() + "\" stays as it was."
               + (said.isEmpty() ? juce::String() : " " + said), said.isNotEmpty());
}

void LibraryPage::chooseProject()
{
    chooser = std::make_unique<juce::FileChooser> ("Open a project: choose its folder", settings.getFolder ("projectsFolder"));
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                          [this] (const juce::FileChooser& fc)
                          {
                              if (fc.getResult() != juce::File()) openProject (fc.getResult());
                          });
}

bool LibraryPage::openProject (const juce::File& folder)
{
    maket::Project opened;
    juce::StringArray remarks;
    const auto result = maket::Project::open (folder, opened, remarks);
    if (result.failed())
    {
        windowState.removeRecentProject (folder.getFullPathName());
        windowState.save();
        setNotice (result.getErrorMessage(), true);
        changed();
        return false;
    }

    closeProject();
    project = std::move (opened);
    miniatures.clear();
    renderOrders.clear();           // stage 14b
    for (const auto& s : project.getSnippets()) if (s.isNotes()) refreshMiniature (s.id);
    windowState.addRecentProject (folder.getFullPathName());
    windowState.save();
    remarks.addArray (loadSoundfonts());            // stage 4g.2
    // Stage 7e: the ePlayer's address is the project's own. A project without one (a new one, or one from before)
    // starts with the Mac's preference.
    juce::String told;
    if (! project.hasPlayerAddress())
    {
        const auto given = project.setPlayerAddress (settings.get ("ePlayerHost"), settings.getInt ("ePlayerPort"));
        if (given.wasOk() && ! project.getSnippets().empty())
            told = "This project now keeps the ePlayer's address itself: " + project.getPlayerHost() + ", port " + juce::String (project.getPlayerPort())
                 + " (from the preferences; Utilities > Instruments changes it).";
    }
    setNotice (remarks.isEmpty() ? told : remarks.joinIntoString (" "), ! remarks.isEmpty());
    changed();
    return true;
}

juce::StringArray LibraryPage::loadSoundfonts()
{
    auto* fonts = synth.soundfonts();
    if (fonts == nullptr) return {};
    if (! project.isOpen()) { fonts->clear(); return {}; }
    juce::MouseCursor::showWaitCursor();            // a large soundfont takes a moment
    const auto problems = fonts->loadFolder (project.soundfontsFolder());
    juce::MouseCursor::hideWaitCursor();
    return problems;
}

juce::StringArray LibraryPage::soundfontSounds() const
{
    return synth.soundfonts() != nullptr ? synth.soundfonts()->soundNames() : juce::StringArray();
}

void LibraryPage::closeProject()
{
    // The tabs of the project's snippets close with it; a roll from outside stays.
    for (int i = (int) open.size(); --i >= 0;)
        if (open[(size_t) i].id.isNotEmpty()) reallyCloseTab (i);
    project = maket::Project();
    if (auto* fonts = synth.soundfonts()) fonts->clear();          // the soundfonts were the project's
    miniatures.clear();
    renderOrders.clear();           // stage 14b
    notice.clear();
    changed();
}

void LibraryPage::refreshMiniature (const juce::String& id)
{
    maket::Roll roll;
    juce::StringArray remarks;
    if (project.loadRoll (id, roll, remarks).wasOk()) miniatures[id] = maket::notation::miniatureOf (roll);
    else                                              miniatures.erase (id);
}

void LibraryPage::chooseRollsToImport()
{
    if (! project.isOpen()) { setNotice ("Open or make a project first: a library belongs to a project.", true); return; }
    chooser = std::make_unique<juce::FileChooser> ("Import bach.roll and bach.score text files, bach shelves, MIDI files, OpenMusic instances, SPEAR analyses, MusicXML files, sound files and soundfonts (.sf2) into the project", settings.getFolder ("importsFolder"),
                                                   maket::rollFilePattern() + ";" + maket::shelf::pattern() + ";*.sf2;" + maket::soundFilePattern());
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems,
                          [this] (const juce::FileChooser& fc) { importFiles (fc.getResults()); });
}

void LibraryPage::importFiles (const juce::Array<juce::File>& files)
{
    if (files.isEmpty() || ! project.isOpen()) return;

    // Stage 4g.2: soundfonts (.sf2) among them go into the project's folder Soundfonts and are read at once.
    {
        juce::Array<juce::File> others;
        juce::StringArray brought, problems;
        for (const auto& file : files)
        {
            if (! maket::Project::looksLikeSoundfont (file)) { others.add (file); continue; }
            if (const auto copied = project.importSoundfont (file); copied.failed()) problems.add (copied.getErrorMessage());
            else brought.add (file.getFileName());
        }
        if (others.size() != files.size())
        {
            if (auto* fonts = synth.soundfonts())
                for (const auto& name : brought)
                {
                    juce::MouseCursor::showWaitCursor();
                    const auto loaded = fonts->load (project.soundfontsFolder().getChildFile (name));
                    juce::MouseCursor::hideWaitCursor();
                    if (loaded.failed()) { problems.add (loaded.getErrorMessage()); brought.removeString (name); project.soundfontsFolder().getChildFile (name).deleteFile(); }
                }
            juce::StringArray told;
            if (auto* fonts = synth.soundfonts())
                for (const auto& name : brought) told.add (name + " (" + juce::String (fonts->presetNames (name).size()) + " presets)");
            setNotice ((told.isEmpty() ? juce::String() : "In the project's soundfonts: " + told.joinIntoString (", ") + ". A voice on the soundfont engine names its sound in slot 1 (T). ")
                       + problems.joinIntoString (" "), ! problems.isEmpty());
            changed();
            if (others.isEmpty()) return;
            importFiles (others);
            return;
        }
    }

    // Stage 4e.9: the rolls among them come in by choices, asked once for all of them. Sounds have none to make.
    std::vector<ImportWindow::File> rolls;
    for (const auto& file : files)
    {
        if (maket::looksLikeSoundFile (file)) continue;
        if (maket::shelf::looksLikeShelf (file))
        {
            // Stage 10d: a bach shelf holds many rolls; each comes in as a snippet of its name on the shelf.
            std::vector<maket::shelf::RollItem> onShelf;
            maket::shelf::ReadFacts facts;
            if (maket::shelf::readRolls (file, onShelf, &facts).failed()) continue;
            bool first = true;
            for (auto& item : onShelf)
            {
                ImportWindow::File entry;
                entry.name = item.name;
                entry.roll = std::move (item.roll);
                entry.shelf = file;         // stage 11a: it gets a tick in the window
                if (first) entry.heading = file.getFileName() + ", " + facts.remark();
                first = false;
                rolls.push_back (std::move (entry));
            }
            continue;
        }
        maket::Roll roll;
        juce::StringArray remarks;
        // (Stage 10a: a MIDI file is a roll too; the window reads it again by the choices for MIDI files.
        //  Stage 10b and 10c: so are an OpenMusic instance and a SPEAR analysis; the window turns the analysis into notes anew by its choices.)
        const auto kind = maket::kindOfRollFile (file);
        const auto last = project.getLastImportPlan();
        const auto plan = project.getPlan();
        if (maket::readRollFile (file, roll, remarks, maket::rollFileOptionsOf (&last, &plan, project.getStandardPitch())).failed()) continue;
        ImportWindow::File entry;
        entry.name = file.getFileNameWithoutExtension();
        entry.roll = std::move (roll);
        if (kind == maket::RollFileKind::midiFile) entry.midi = file;
        if (kind == maket::RollFileKind::spear) entry.spear = file;
        entry.engineCodes = kind == maket::RollFileKind::bachText;
        if (kind == maket::RollFileKind::openMusic && ! remarks.isEmpty())
        {
            const auto told = remarks[remarks.size() - 1].fromFirstOccurrenceOf (": ", false, false);
            entry.midiFacts = told.substring (0, 1).toUpperCase() + told.substring (1);
        }
        rolls.push_back (std::move (entry));
    }
    if (rolls.empty()) { importFilesWith (files, nullptr); return; }
    if (! settings.isOn ("importAsk"))
    {
        const auto choices = project.getLastImportPlan();       // without asking: the choices made last
        importFilesWith (files, &choices);
        return;
    }

    auto* window = new ImportWindow (std::move (rolls), project.getPlan(), project.getVoices(), project.getImportPresets(), project.getLastImportPlan(), project.getStandardPitch());
    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (window);
    options.dialogTitle = "Import";
    options.dialogBackgroundColour = Theme::panel;
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = true;
    options.resizable = true;
    options.componentToCentreAround = this;
    juce::Component::SafePointer<juce::DialogWindow> dialog (options.launchAsync());
    juce::Component::SafePointer<LibraryPage> safe (this);
    window->onCancel = [dialog] { if (dialog != nullptr) dialog->exitModalState (0); };
    window->onPresetRemoved = [safe] (const juce::String& name) { if (safe != nullptr) safe->project.removeImportPreset (name); };
    window->onImport = [safe, dialog, files] (const maket::transfer::ImportPlan& choices, bool withoutAsking)
    {
        if (dialog != nullptr) dialog->exitModalState (1);
        if (safe == nullptr) return;
        safe->project.keepImportPlan (choices);
        if (withoutAsking) safe->settings.set ("importAsk", "off");
        const auto chosen = choices;            // (the window, and with it `choices`, is on its way out)
        juce::MessageManager::callAsync ([safe, files, chosen] { if (safe != nullptr) safe->importFilesWith (files, &chosen); });
    };
}

void LibraryPage::importFilesWith (const juce::Array<juce::File>& files, const maket::transfer::ImportPlan* choices)
{
    if (files.isEmpty() || ! project.isOpen()) return;
    int done = 0, fromShelves = 0;
    juce::StringArray refused, notes;
    juce::String last;
    juce::MouseCursor::showWaitCursor();            // a long sound at another rate takes a moment
    for (const auto& file : files)
    {
        juce::String id;
        juce::StringArray remarks;
        const bool isSound = maket::looksLikeSoundFile (file);
        if (! isSound && maket::shelf::looksLikeShelf (file))
        {
            // Stage 10d: every roll on a bach shelf.
            juce::StringArray ids;
            const auto brought = project.importShelf (file, ids, remarks, choices);
            if (brought.failed()) { refused.add (file.getFileName()); notes.add (brought.getErrorMessage()); continue; }
            notes.addArray (remarks);
            for (const auto& made : ids) refreshMiniature (made);
            fromShelves += ids.size();
            ++done;
            continue;
        }
        const auto result = isSound ? project.importSound (file, id, remarks) : project.importRoll (file, id, remarks, choices);
        if (result.failed()) { refused.add (file.getFileName()); continue; }
        notes.addArray (remarks);
        if (! isSound) refreshMiniature (id);
        last = id;
        ++done;
    }
    setNotice (juce::String (done) + (done == 1 ? " file imported." : " files imported.")
               + (fromShelves > 0 ? " " + juce::String (fromShelves) + (fromShelves == 1 ? " snippet" : " snippets") + " from the shelf." : juce::String())
               + (refused.isEmpty() ? juce::String() : " Neither a bach.roll or bach.score text, a bach shelf, a MIDI file, an OpenMusic instance, a SPEAR analysis nor a sound Maket can read: " + refused.joinIntoString (", ") + ".")
               + (notes.isEmpty() ? juce::String() : " " + notes.joinIntoString (" ")), ! refused.isEmpty());
    juce::MouseCursor::hideWaitCursor();
    changed();
    if (done == 1 && fromShelves == 0) openSnippet (last);
}

void LibraryPage::editVoices()
{
    if (! project.isOpen()) return;
    auto* w = new juce::AlertWindow ("The project's voices for the ePlayer",
                                     juce::String::fromUTF8 ("One voice of your rolls on every line. The voice on the first line plays on the voice that is NAMED voice1 in the ePlayer's "
                                     "orchestra, the one on the second line on voice2, and so on, in every roll of the project and on the build surface. "
                                     "(The order of the voices inside the orchestra does not matter; their names voice1, voice2 \xe2\x80\xa6 do.) "
                                     "What stands before the colon is there for reading only: the place of a line counts, and the lines are numbered anew. "
                                     "A line without a name is a number that is passed over."), juce::MessageBoxIconType::NoIcon);
    // A field of many lines of its own (the window's own fields have one line); it lives as long as the answer is awaited.
    auto field = std::make_shared<juce::TextEditor>();
    field->setMultiLine (true, false);
    field->setReturnKeyStartsNewLine (true);
    field->setScrollbarsShown (true);
    field->setFont (Theme::font (14.0f));
    field->setSize (420, 320);
    juce::StringArray numbered;
    for (int i = 0; i < project.getVoices().size(); ++i) numbered.add ("voice" + juce::String (i + 1) + ":  " + project.getVoices()[i]);
    field->setText (numbered.joinIntoString ("\n"), false);
    w->addCustomComponent (field.get());
    w->addButton ("Set", 1);
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([this, field] (int result)
    {
        if (result != 1) return;
        juce::StringArray lines, names;
        lines.addLines (field->getText());
        for (const auto& line : lines)
        {
            // "voice3:" or "3:" in front is left out: the line's place is its number.
            const auto text = line.trim();
            const auto afterWord = text.startsWithIgnoreCase ("voice") ? text.substring (5).trimStart() : text;
            const auto digits = afterWord.initialSectionContainingOnly ("0123456789");
            const auto rest = afterWord.substring (digits.length()).trimStart();
            names.add (digits.isNotEmpty() && rest.startsWithChar (':') ? rest.substring (1).trim() : text);
        }
        const auto set = project.setVoices (names);
        setNotice (set.wasOk() ? juce::String (project.getVoices().size()) + " voices for the ePlayer; they hold from the next play." : set.getErrorMessage(), set.failed());
        changed();
    }), true);
    field->grabKeyboardFocus();
}

void LibraryPage::newSnippet()
{
    if (! project.isOpen()) { setNotice ("A new snippet is made in a project: open or make one first.", true); return; }
    using maket::playing::VoiceEngine;
    static const VoiceEngine types[] = { VoiceEngine::conTimbre, VoiceEngine::synth, VoiceEngine::soundfont, VoiceEngine::midi, VoiceEngine::open };

    auto* w = new juce::AlertWindow ("New snippet",
                                     juce::String::fromUTF8 ("An empty note snippet with the project's slot table. Its type is the engine every voice starts on; "
                                     "a voice can go to another engine later, by a click on the engine under its name.\n\n"
                                     "Voices: one on every line, its name, then a comma and its clef (G, F, FG, Alto, Tenor, Percussion \xe2\x80\xa6; G when left out). "
                                     "For conTimbre the name is the voice's name in the project's list for the ePlayer."), juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", "", "Name");
    juce::StringArray labels;
    for (auto type : types) labels.add (maket::slots::engineLabel (type));
    w->addComboBox ("type", labels, "Type");
    auto field = std::make_shared<juce::TextEditor>();
    field->setMultiLine (true, false);
    field->setReturnKeyStartsNewLine (true);
    field->setScrollbarsShown (true);
    field->setFont (Theme::font (14.0f));
    field->setSize (420, 150);
    field->setText ("voice 1, G", false);
    w->addCustomComponent (field.get());
    w->addButton ("Make", 1, juce::KeyPress (juce::KeyPress::returnKey, juce::ModifierKeys::commandModifier, 0));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w, field] (int result)
    {
        if (result != 1) return;
        const int type = juce::jlimit (0, (int) std::size (types) - 1, w->getComboBoxComponent ("type")->getSelectedItemIndex());
        juce::String id;
        const auto made = project.newRoll (w->getTextEditorContents ("name"), maket::Project::voicesFromLines (field->getText()), types[type], id);
        if (made.failed()) { setNotice (made.getErrorMessage(), true); return; }
        refreshMiniature (id);
        changed();
        openSnippet (id);
        setNotice ("\"" + project.find (id)->name + "\" made: " + maket::slots::engineLabel (types[type]) + ", "
                   + juce::String (project.find (id)->voices) + (project.find (id)->voices == 1 ? " voice." : " voices."));
    }), true);
    if (auto* name = w->getTextEditor ("name")) name->grabKeyboardFocus();
}

void LibraryPage::editStandardPitch()
{
    if (! project.isOpen()) return;
    auto* w = new juce::AlertWindow ("The project's standard pitch", "The frequency of the A above middle C, in Hz, for everything in this project.", juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("pitch", juce::String (project.getStandardPitch()), "Standard pitch (Hz)");
    w->addButton ("Set", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w] (int result)
    {
        if (result != 1) return;
        const auto typed = w->getTextEditorContents ("pitch").trim().replaceCharacter (',', '.');
        const auto set = typed.containsOnly ("0123456789.") ? project.setStandardPitch (typed.getDoubleValue()) : juce::Result::fail ("That is not a number.");
        setNotice (set.wasOk() ? juce::String ("The standard pitch is ") + typed + " Hz; it holds from the next play." : set.getErrorMessage(), set.failed());
        changed();
    }), true);
    if (auto* field = w->getTextEditor ("pitch")) field->grabKeyboardFocus();
}

//==============================================================================
// Editors and their tabs.

LibraryPage::Open& LibraryPage::addEditor()
{
    Open o;
    o.page = std::make_unique<EditionPage> (settings, bindings, scheduler, synth, audio);
    auto* page = o.page.get();
    page->setInspector (inspector);
    page->showInspectorPanel = [this] { if (showInspectorPanel) showInspectorPanel(); };
    page->onEditStateChanged = [this] { tabs->repaint(); if (onCommandsChanged) onCommandsChanged(); };
    page->turnAudioOn = [this, page]
    {
        asking = page;                      // what goes wrong is told on the page that asked, not on every open one
        const auto trouble = turnAudioOn ? turnAudioOn() : juce::String();
        asking = nullptr;
        return trouble;
    };
    page->wantEditionPanel = [this] (bool on) { setEditionPanelShown (on); };         // stage 9a
    page->onEditionChanged = [this] { if (onCommandsChanged) onCommandsChanged(); };
    page->onWillPlay = [this, page] { stopAllBut (page); };
    page->onPlayStateChanged = [this] { tabs->repaint(); if (onChanged) onChanged(); };
    addChildComponent (*page);
    open.push_back (std::move (o));
    return open.back();
}

void LibraryPage::openSnippet (const juce::String& id)
{
    const int already = indexOfSnippet (id);
    if (already >= 0) { bringToFront (already); return; }
    const auto* info = project.find (id);
    if (info == nullptr) return;

    if (info->isContainer())
    {
        // Stage 13e: a container is looked into on the build surface, where it lies.
        if (onShowContainer) onShowContainer (id);
        return;
    }
    if (info->isAudio())
    {
        auto sound = std::make_shared<maket::Sound>();
        const auto read = maket::readSoundFile (project.soundFile (id), *sound);
        if (read.failed()) { setNotice ("\"" + info->name + "\": " + read.getErrorMessage(), true); return; }

        Open o;
        o.id = id;
        o.sound = std::make_unique<SoundPage> (soundPlayer);
        auto* page = o.sound.get();
        page->setBindings (&bindings);
        page->turnAudioOn = [this] { return turnAudioOn ? turnAudioOn() : juce::String(); };
        page->onWillPlay = [this, page] { stopAllBut (page); };
        page->onPlayStateChanged = [this] { tabs->repaint(); if (onChanged) onChanged(); };
        page->showSound (sound, info->name, soundFacts (*info));
        addChildComponent (*page);
        open.push_back (std::move (o));
        bringToFront ((int) open.size() - 1);
        return;
    }

    maket::Roll roll;
    juce::StringArray remarks;
    const auto result = project.loadRoll (id, roll, remarks);
    if (result.failed()) { setNotice ("\"" + info->name + "\": " + result.getErrorMessage(), true); return; }

    auto& o = addEditor();
    o.id = id;
    o.page->standardPitchNow = [this] { return project.isOpen() ? project.getStandardPitch() : settings.getDouble ("standardPitch"); };
    o.page->projectVoices = [this] { return project.isOpen() ? project.getVoices() : juce::StringArray(); };       // a snippet plays by the project's list of voices
    o.page->projectInstrumentLevels = [this] { return project.isOpen() ? project.instrumentLevels() : maket::InstrumentLevels(); };
    o.page->projectVoicesByPitch = [this] { return project.isOpen() ? project.voicesByPitch() : juce::StringArray(); };
    o.page->projectMidiDestinations = [this] { return project.isOpen() ? project.midiDestinations() : maket::midi::Destinations(); };      // stage 8d
    o.page->projectOpenDestinations = [this] { return project.isOpen() ? project.openDestinations() : maket::openEngine::Destinations(); };      // stage 15c
    o.page->midiOut = [this] { return midiScheduler; };
    o.page->plugins = [this] { return pluginRack; };       // stage 8a
    o.page->midiPortProblem = [this] (const juce::String& port) { return midiPortProblem ? midiPortProblem (port) : juce::String(); };
    o.page->projectPlayerAddress = [this]
    {
        return project.isOpen() && project.hasPlayerAddress() ? std::pair<juce::String, int> (project.getPlayerHost(), project.getPlayerPort())
                                                              : std::pair<juce::String, int> (juce::String(), 0);
    };
    o.page->projectInstruments = [this] { return project.isOpen() ? project.getInstruments() : std::vector<maket::Project::Instrument>(); };
    o.page->instrumentAfterRename = [this] (const juce::String& playedOn, maket::playing::VoiceEngine engine, const juce::String& newName)
    {
        return project.isOpen() ? project.instrumentAfterRename (playedOn, engine, newName) : juce::String();
    };
    o.page->onRollChanged = [this, id] (const maket::Roll& changedRoll) { keepRoll (id, changedRoll); };
    // Stage 14b: a render's notes know their blocks.
    o.page->describeSource = [this, id] (const juce::String& source) { return describeSource (id, source); };
    o.page->onShowSourceBlock = [this, id] (const juce::String& source) { showSourceBlock (id, source); };
    o.page->canRenderAgain = [this, id] { return renderOrderOf (id).known; };
    o.page->onRenderAgain = [this] { renderAgain(); };
    o.page->projectPlan = [this] { return project.getPlan(); };
    o.page->projectLevels = [this] { return project.getLevels(); };
    o.page->projectExportPlan = [this] { return project.getExportPlan(); };
    o.page->keepExportPlan = [this] (const maket::transfer::ExportPlan& plan) { if (project.isOpen()) project.setExportPlan (plan); };
    o.page->programNames = [this] (const juce::String& voiceName) { return programsOf (voiceName); };
    // Stage 9a: an Edition command whose result is asked "as a new snippet".
    // Stage 11e: what Quantize makes is in musical time and remembers the snippet it came from.
    const auto makeSnippet = [this] (const maket::Roll& changedRoll, const juce::String& name, const juce::String& toSay, const juce::String& quantizedFrom)
    {
        juce::String newId;
        const auto made = project.addRoll (name, changedRoll, newId);
        if (made.failed()) return "The new snippet could not be made: " + made.getErrorMessage();
        if (quantizedFrom.isNotEmpty())
        {
            project.setMusicalTime (newId, true);
            project.setQuantizedFrom (newId, quantizedFrom);
        }
        refreshMiniature (newId);
        changed();
        // Opened a moment later: the command that asked for it is still at work in the editor that is in front now.
        juce::Component::SafePointer<LibraryPage> safe (this);
        juce::MessageManager::callAsync ([safe, newId, toSay]
        {
            if (safe == nullptr) return;
            safe->openSnippet (newId);
            if (auto* page = safe->front()) page->showNotice (toSay);
        });
        return juce::String();
    };
    o.page->makeSnippetOf = [makeSnippet] (const maket::Roll& changedRoll, const juce::String& name, const juce::String& toSay) { return makeSnippet (changedRoll, name, toSay, {}); };
    o.page->makeQuantizedSnippetOf = [makeSnippet, id] (const maket::Roll& changedRoll, const juce::String& name, const juce::String& toSay) { return makeSnippet (changedRoll, name, toSay, id); };
    o.page->onMusicalTimeChanged = [this, id] (bool on)
    {
        const auto kept = project.setMusicalTime (id, on);
        if (kept.failed()) setNotice ("The choice could not be kept with the snippet: " + kept.getErrorMessage(), true);
        changed();
    };
    // Stage 13a.2: the proportion strip of the roll is kept with the snippet.
    o.page->onProportionsChanged = [this, id] (const juce::var& strip)
    {
        const auto kept = project.setProportions (id, strip);
        if (kept.failed()) setNotice ("The proportion strip could not be kept with the snippet: " + kept.getErrorMessage(), true);
    };
    o.page->linearOriginalName = [this, id]
    {
        const auto* self = project.find (id);
        const auto* original = self != nullptr && self->quantizedFrom.isNotEmpty() ? project.find (self->quantizedFrom) : nullptr;
        return original != nullptr ? original->name : juce::String();
    };
    o.page->openLinearOriginal = [this, id]
    {
        const auto* self = project.find (id);
        if (self == nullptr || self->quantizedFrom.isEmpty() || project.find (self->quantizedFrom) == nullptr) return;
        const auto original = self->quantizedFrom;
        juce::Component::SafePointer<LibraryPage> safe (this);
        juce::MessageManager::callAsync ([safe, original] { if (safe != nullptr) safe->openSnippet (original); });
    };
    o.page->showRoll (roll, info->name);
    o.page->setMusicalTime (info->musical, false);
    o.page->setProportions (info->proportions);         // stage 13a.2
    bringToFront ((int) open.size() - 1);
}

void LibraryPage::chooseRoll()
{
    chooser = std::make_unique<juce::FileChooser> ("Open a bach.roll or bach.score text file, a MIDI file, an OpenMusic instance, a SPEAR analysis or a MusicXML file", settings.getFolder ("importsFolder"),
                                                   maket::rollFilePattern() + ";" + maket::shelf::pattern());     // (a bach shelf goes into the open project's library)
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
                          {
                              if (fc.getResult() != juce::File()) openLooseRoll (fc.getResult());
                          });
}

bool LibraryPage::openLooseRoll (const juce::File& file)
{
    for (size_t i = 0; i < open.size(); ++i)
        if (open[i].id.isEmpty() && open[i].file == file) { bringToFront ((int) i); return true; }

    // Stage 10d: a bach shelf holds many rolls, so it cannot be one tab; it comes into a project's library.
    if (maket::shelf::looksLikeShelf (file))
    {
        if (project.isOpen()) { importFiles ({ file }); return true; }
        setNotice (file.getFileName() + " is a bach shelf, which holds several rolls. Open or make a project and bring it in with File > Import.", true);
        return false;
    }
    // Stage 10e: a SPEAR analysis asks first how its partials become notes (Joost, 18 Dec).
    if (maket::kindOfRollFile (file) == maket::RollFileKind::spear) { askSpearThenOpen (file); return true; }
    return openLooseRollWith (file, nullptr);
}

namespace
{
    /** The choices of the last analysis opened by itself, for the next one (of this session). */
    maket::transfer::ImportPlan& lastSpearOpen()
    {
        static maket::transfer::ImportPlan choices;
        return choices;
    }
}

void LibraryPage::askSpearThenOpen (const juce::File& file)
{
    namespace spear = maket::spear;
    const auto analysis = std::make_shared<spear::Analysis>();
    if (const auto read = spear::readAnalysis (file, *analysis); read.failed())
    {
        setNotice ((read.getErrorMessage().startsWith (file.getFileName()) ? juce::String() : file.getFileName() + ": ") + read.getErrorMessage(), true);
        return;
    }
    const double pitch = project.isOpen() ? project.getStandardPitch() : settings.getDouble ("standardPitch");
    const auto& last = lastSpearOpen();
    auto plain = [] (double value) { const auto t = juce::String (value, 3).trimCharactersAtEnd ("0").trimCharactersAtEnd ("."); return t.isEmpty() ? juce::String ("0") : t; };

    auto* w = new juce::AlertWindow ("Open a SPEAR analysis: " + file.getFileName(), " ", juce::MessageBoxIconType::NoIcon);
    w->addComboBox ("way", { "A note for each partial", "Partials cut where their pitch moves on", "A chord every so many ms" }, "Way");
    const auto way = spear::wayNamed (last.spearWay);
    w->getComboBoxComponent ("way")->setSelectedItemIndex (way == spear::Way::segments ? 1 : way == spear::Way::chords ? 2 : 0, juce::dontSendNotification);
    w->addComboBox ("glides", { "A partial whose pitch moves is a note with a glide", "Every note stays on its mean pitch" }, "Glides");
    w->getComboBoxComponent ("glides")->setSelectedItemIndex (last.spearGlides ? 0 : 1, juce::dontSendNotification);
    w->addTextEditor ("voices", juce::String (last.spearVoices), "Voices, 1 to 16 (spread by register)");
    w->addTextEditor ("shortest", plain (last.spearShortest), "Left out: partials of so many ms or shorter");
    w->addTextEditor ("softest", plain (last.spearSoftest), "Left out: partials softer than so many dB");
    w->addTextEditor ("most", juce::String (last.spearMost), "At most so many notes");
    w->addTextEditor ("step", plain (last.spearStep), "A chord every so many ms (third way)");
    w->addButton ("Open", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    juce::Component::SafePointer<juce::AlertWindow> window (w);
    // What the window says: the choices as a plan when they can be read, and what they give for this analysis.
    const auto read = [window] (maket::transfer::ImportPlan& chosen) -> juce::String
    {
        if (window == nullptr) return "The window is gone.";
        auto number = [window] (const char* name, double& out)
        {
            const auto text = window->getTextEditorContents (name).trim().replaceCharacter (',', '.');
            if (text.isEmpty() || ! text.containsOnly ("0123456789.-+") || ! text.containsAnyOf ("0123456789")) return false;
            out = text.getDoubleValue();
            return true;
        };
        const int wayIndex = window->getComboBoxComponent ("way")->getSelectedItemIndex();
        chosen.spearWay = spear::nameOf (wayIndex == 1 ? spear::Way::segments : wayIndex == 2 ? spear::Way::chords : spear::Way::notes);
        chosen.spearGlides = window->getComboBoxComponent ("glides")->getSelectedItemIndex() == 0;
        double voices = 1.0, most = 1000.0;
        if (! number ("voices", voices) || voices < 1.0 || voices > 16.0 || std::abs (voices - std::round (voices)) > 1.0e-9) return "The voices are a whole number from 1 to 16.";
        if (! number ("shortest", chosen.spearShortest) || chosen.spearShortest < 0.0) return "The shortest partial is a number of milliseconds, 0 or more, such as 50.";
        if (! number ("softest", chosen.spearSoftest) || chosen.spearSoftest >= 0.0 || chosen.spearSoftest < -200.0) return "The softest partial is a number of dB under 0, such as -60.";
        if (! number ("most", most) || most < 1.0) return "The most notes is a whole number, 1 or more, such as 1000.";
        if (! number ("step", chosen.spearStep) || chosen.spearStep < 1.0) return "The time from chord to chord is a number of milliseconds, 1 or more, such as 100.";
        chosen.spearVoices = juce::roundToInt (voices);
        chosen.spearMost = juce::roundToInt (most);
        return {};
    };
    const auto tell = [window, analysis, pitch, read]
    {
        if (window == nullptr) return;
        maket::transfer::ImportPlan chosen;
        auto text = read (chosen);
        if (text.isEmpty())
        {
            maket::Roll roll;
            spear::Facts facts;
            const auto made = spear::toRoll (*analysis, maket::rollFileOptionsOf (&chosen, nullptr, pitch).spear, roll, &facts);
            text = made.failed() ? made.getErrorMessage()
                                 : facts.remark().substring (0, 1).toUpperCase() + facts.remark().substring (1) + " " + juce::String (facts.lengthMs / 1000.0, 1) + " s; a' = "
                                       + juce::String (pitch, 1).upToLastOccurrenceOf (".0", false, false) + " Hz.";
        }
        window->setMessage (text);
    };
    for (const char* name : { "way", "glides" }) w->getComboBoxComponent (name)->onChange = tell;
    for (const char* name : { "voices", "shortest", "softest", "most", "step" }) w->getTextEditor (name)->onTextChange = tell;
    tell();

    juce::Component::SafePointer<LibraryPage> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, window, file, read] (int result)
    {
        if (result != 1 || safe == nullptr || window == nullptr) return;
        maket::transfer::ImportPlan chosen;
        const auto wrong = read (chosen);
        if (wrong.isNotEmpty()) { safe->setNotice ("Not opened. " + wrong, true); return; }
        lastSpearOpen() = chosen;
        safe->openLooseRollWith (file, &chosen);
    }), true);
}

bool LibraryPage::openLooseRollWith (const juce::File& file, const maket::transfer::ImportPlan* choices)
{
    for (size_t i = 0; i < open.size(); ++i)
        if (open[i].id.isEmpty() && open[i].file == file) { bringToFront ((int) i); return true; }

    auto& o = addEditor();
    o.file = file;
    if (! o.page->openFile (file, choices))
    {
        removeChildComponent (o.page.get());
        open.pop_back();
        setNotice (file.getFileName() + " is neither a bach.roll or bach.score text file, a MIDI file, an OpenMusic instance nor a SPEAR analysis Maket can read.", true);
        changed();
        return false;
    }
    bringToFront ((int) open.size() - 1);
    return true;
}

// --- Stage 10d: the library, or a choice of it, as a shelf for a bach.shelf in Max ---

namespace
{
    /** The note snippets with a tick each, in a list that scrolls. */
    struct ShelfChoice : public juce::Component
    {
        ShelfChoice (const std::vector<maket::SnippetInfo>& snippets)
        {
            for (const auto& s : snippets)
            {
                if (s.kind != "notes") continue;
                auto* tick = ticks.add (new juce::ToggleButton (s.name + "   (" + juce::String (s.voices) + (s.voices == 1 ? " voice, " : " voices, ") + juce::String (s.notes) + (s.notes == 1 ? " note)" : " notes)")));
                tick->setToggleState (true, juce::dontSendNotification);
                tick->setColour (juce::ToggleButton::textColourId, Theme::text);
                tick->setColour (juce::ToggleButton::tickColourId, Theme::text);
                inner.addAndMakeVisible (tick);
                ids.add (s.id);
            }
            view.setViewedComponent (&inner, false);
            view.setScrollBarsShown (true, false);
            addAndMakeVisible (view);
            for (auto* b : { &all, &none })
            {
                b->setColour (juce::TextButton::buttonColourId, Theme::panel2);
                b->setColour (juce::TextButton::textColourOffId, Theme::text);
                addAndMakeVisible (*b);
            }
            all.onClick = [this] { for (auto* t : ticks) t->setToggleState (true, juce::dontSendNotification); };
            none.onClick = [this] { for (auto* t : ticks) t->setToggleState (false, juce::dontSendNotification); };
            setSize (460, juce::jlimit (90, 330, 34 + 24 * ticks.size()));
        }
        void resized() override
        {
            auto area = getLocalBounds();
            auto buttons = area.removeFromBottom (26);
            all.setBounds (buttons.removeFromLeft (70));
            buttons.removeFromLeft (8);
            none.setBounds (buttons.removeFromLeft (70));
            area.removeFromBottom (6);
            view.setBounds (area);
            inner.setSize (area.getWidth() - 14, 24 * ticks.size());
            for (int i = 0; i < ticks.size(); ++i) ticks[i]->setBounds (0, 24 * i, inner.getWidth(), 22);
        }
        juce::StringArray chosen() const
        {
            juce::StringArray out;
            for (int i = 0; i < ticks.size(); ++i) if (ticks[i]->getToggleState()) out.add (ids[i]);
            return out;
        }
        juce::OwnedArray<juce::ToggleButton> ticks;
        juce::StringArray ids;
        juce::Component inner;
        juce::Viewport view;
        juce::TextButton all { "All" }, none { "None" };
    };
}

void LibraryPage::exportShelf()
{
    if (! project.isOpen()) { setNotice ("Open a project first: a shelf is written from its library.", true); return; }
    flushChanges();                 // (what is still being edited goes on the shelf as it stands)
    auto choice = std::make_shared<ShelfChoice> (project.getSnippets());
    if (choice->ids.isEmpty()) { setNotice ("The library holds no note snippet to put on a shelf.", true); return; }

    namespace transfer = maket::transfer;
    auto* w = new juce::AlertWindow ("Export the library as a bach shelf",
                                     "The file is a shelf as a bach.shelf object in Max writes one: each ticked note snippet is a bach.roll under its name. "
                                     "In Max, send the message read (or readappend, to add to what is there) to the bach.shelf and choose the file. "
                                     "Sound snippets have no place on a shelf.",
                                     juce::MessageBoxIconType::NoIcon);
    w->addCustomComponent (choice.get());
    juce::StringArray curveChoices { transfer::ExportPlan::titleOf ("maket"), transfer::ExportPlan::titleOf ("scast") };
    const auto kept = project.getExportPlan();
    if (kept.preset == "own") curveChoices.add ("The ranges typed at the last Export of this project");
    w->addComboBox ("curves", curveChoices, "Curves");
    w->getComboBoxComponent ("curves")->setSelectedItemIndex (kept.preset == "own" ? 2 : kept.preset == "scast" ? 1 : 0, juce::dontSendNotification);
    w->addButton (juce::String::fromUTF8 ("Choose the file\xe2\x80\xa6"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<juce::AlertWindow> window (w);
    juce::Component::SafePointer<LibraryPage> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, window, choice, kept] (int result)
    {
        if (result != 1 || safe == nullptr || window == nullptr) return;
        const auto ids = choice->chosen();
        if (ids.isEmpty()) { safe->setNotice ("Not exported: no snippet was ticked.", true); return; }
        const int which = window->getComboBoxComponent ("curves")->getSelectedItemIndex();
        maket::transfer::ExportPlan plan;
        if (which == 2) plan = kept;
        else plan.preset = which == 1 ? "scast" : "maket";
        safe->writeShelf (ids, plan);
    }), true);
}

void LibraryPage::writeShelf (const juce::StringArray& ids, const maket::transfer::ExportPlan& plan)
{
    if (! project.isOpen()) return;
    const auto proposed = settings.getFolder ("importsFolder").getChildFile (juce::File::createLegalFileName (project.getName()) + " shelf.json");
    chooser = std::make_unique<juce::FileChooser> ("Export the library as a bach shelf", proposed, "*.json");
    juce::Component::SafePointer<LibraryPage> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                          [safe, ids, plan] (const juce::FileChooser& fc)
                          {
                              auto file = fc.getResult();
                              if (file == juce::File() || safe == nullptr || ! safe->project.isOpen()) return;
                              if (file.getFileExtension().isEmpty()) file = file.withFileExtension ("json");
                              juce::StringArray written, remarks;
                              juce::MouseCursor::showWaitCursor();
                              const auto wrote = safe->project.exportShelf (file, ids, plan, written, remarks);
                              juce::MouseCursor::hideWaitCursor();
                              if (wrote.failed()) { safe->setNotice ("Not exported. " + wrote.getErrorMessage(), true); return; }
                              safe->setNotice ("Shelf written to " + file.getFileName() + " in " + file.getParentDirectory().getFileName() + ": " + juce::String (written.size())
                                               + (written.size() == 1 ? " roll (" : " rolls (") + written.joinIntoString (", ").substring (0, 160)
                                               + (written.joinIntoString (", ").length() > 160 ? juce::String::fromUTF8 ("\xe2\x80\xa6") : juce::String()) + "). "
                                               + remarks.joinIntoString (" "));
                          });
}

void LibraryPage::bringToFront (int index)
{
    if (index < 0 || index >= (int) open.size()) return;
    frontIndex = index;
    for (size_t i = 0; i < open.size(); ++i) open[i].component()->setVisible ((int) i == index);
    changed();
    refreshInspector();
    if (open[(size_t) index].page == nullptr && inspector != nullptr) inspector->clearDetail();
}

void LibraryPage::closeFrontTab()       { closeTab (frontIndex); }

void LibraryPage::closeTab (int index)
{
    if (index < 0 || index >= (int) open.size()) return;

    // Stage 4a: a roll from outside any project lives in Maket alone; its changes go with its tab.
    const auto& o = open[(size_t) index];
    if (o.page != nullptr && o.id.isEmpty() && o.page->hasUnkeptChanges())
    {
        auto* page = o.page.get();
        juce::Component::SafePointer<LibraryPage> safe (this);
        juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                          .withIconType (juce::MessageBoxIconType::QuestionIcon)
                                          .withTitle ("\"" + page->getTitle() + "\" has changes")
                                          .withMessage ("This roll is not part of a project, so its changes are in Maket only. Closing the tab loses them; "
                                                        "File > Export as a bach roll writes them to a file.")
                                          .withButton (juce::String::fromUTF8 ("Export\xe2\x80\xa6"))
                                          .withButton ("Close and lose them")
                                          .withButton ("Keep the tab open")
                                          .withAssociatedComponent (this),
                                      [safe, page] (int chosen)
                                      {
                                          if (safe == nullptr || chosen == 0) return;
                                          for (size_t i = 0; i < safe->open.size(); ++i)
                                              if (safe->open[i].page.get() == page)
                                              {
                                                  if (chosen == 1) page->exportRoll();        // the tab stays; once exported it closes without a question
                                                  else             safe->reallyCloseTab ((int) i);
                                                  return;
                                              }
                                      });
        return;
    }
    reallyCloseTab (index);
}

void LibraryPage::reallyCloseTab (int index)
{
    if (index < 0 || index >= (int) open.size()) return;
    if (open[(size_t) index].page != nullptr)
    {
        open[(size_t) index].page->flushChanges();      // a change that still waits is written to the snippet first
        open[(size_t) index].page->onRollChanged = nullptr;
    }
    open[(size_t) index].stopPlaying();
    removeChildComponent (open[(size_t) index].component());
    open.erase (open.begin() + index);
    if (open.empty())               frontIndex = -1;
    else if (index < frontIndex)    --frontIndex;
    else if (index == frontIndex)   frontIndex = juce::jmin (index, (int) open.size() - 1);
    for (size_t i = 0; i < open.size(); ++i) open[i].component()->setVisible ((int) i == frontIndex);
    changed();
    if (front() != nullptr)         refreshInspector();
    else if (inspector != nullptr)  inspector->clearDetail();
}

void LibraryPage::stopAllBut (const juce::Component* keep)
{
    for (auto& o : open)
        if (o.component() != keep && o.isPlaying()) o.stopPlaying();
    if (keep != nullptr && onWillPlay) onWillPlay();        // the build surface falls silent too
}

void LibraryPage::instrumentsChanged()
{
    for (auto& o : open)
        if (o.page != nullptr) o.page->instrumentsChanged();
}

void LibraryPage::audioChanged (bool isOn, const juce::String& trouble)
{
    for (auto& o : open)
    {
        if (o.page != nullptr) o.page->audioChanged (isOn, asking == nullptr || asking == o.page.get() ? trouble : juce::String());
        else                   o.sound->audioChanged (isOn, trouble);
    }
}

//==============================================================================
// What can be done with a snippet of the library.

void LibraryPage::showMenuFor (const juce::String& id)
{
    const auto* info = project.find (id);
    if (info == nullptr) return;
    juce::PopupMenu m;
    // Stage 13e: one of several that are picked: they are moved together.
    const auto moved = list != nullptr ? list->movedWith (id) : juce::StringArray (id);
    if (moved.size() > 1)
    {
        m.addSectionHeader (juce::String (moved.size()) + " snippets");
        juce::PopupMenu places;
        const auto& folders = project.getFolders();
        places.addItem (99, "The top of the list");
        int n = 0;
        for (const auto& row : folders.rows ({}, true))
            if (const auto* folder = folders.find (row.id))
                places.addItem (100 + n++, folders.path (folder->id));
        places.addSeparator();
        places.addItem (98, juce::String::fromUTF8 ("A new folder\xe2\x80\xa6"));
        m.addSubMenu ("Move them to", places);
        m.showMenuAsync (juce::PopupMenu::Options(), [this, id, moved] (int chosen)
        {
            if (chosen == 99) putSeveralInFolder (moved, {});
            else if (chosen == 98) newFolder (project.getFolders().folderOf (id), moved.joinIntoString ("\n"));
            else if (chosen >= 100)
            {
                const auto rows = project.getFolders().rows ({}, true);
                if (chosen - 100 < (int) rows.size()) putSeveralInFolder (moved, rows[(size_t) (chosen - 100)].id);
            }
        });
        return;
    }
    m.addItem (1, info->isContainer() ? "Show on the build surface" : "Open");
    m.addItem (2, juce::String::fromUTF8 ("Rename\xe2\x80\xa6"));
    m.addItem (7, "Duplicate");         // stage 13b
    {
        // Stage 13d.1: its place in the list.
        juce::PopupMenu places;
        const auto& folders = project.getFolders();
        const auto now = folders.folderOf (id);
        places.addItem (99, "The top of the list", now.isNotEmpty(), now.isEmpty());
        int n = 0;
        for (const auto& row : folders.rows ({}, true))
            if (const auto* folder = folders.find (row.id))
                places.addItem (100 + n++, folders.path (folder->id), folder->id != now, folder->id == now);
        places.addSeparator();
        places.addItem (98, juce::String::fromUTF8 ("A new folder\xe2\x80\xa6"));
        m.addSubMenu ("Move to", places);
    }
    m.addSeparator();
    m.addItem (3, "Update from its file", info->sourcePath.isNotEmpty());
    m.addItem (4, "Show its file in Finder", juce::File (info->sourcePath).existsAsFile());
    m.addItem (5, "Show the snippet's own files in Finder");
    m.addSeparator();
    m.addItem (6, "Remove from the library");
    m.showMenuAsync (juce::PopupMenu::Options(), [this, id] (int chosen)
    {
        const auto* s = project.find (id);
        if (s == nullptr) return;
        if (chosen == 1) openSnippet (id);
        if (chosen == 2) renameSnippet (id);
        if (chosen == 7) { duplicateSnippet (id); return; }
        if (chosen == 99) { putInFolder (id, {}); return; }
        if (chosen == 98) { newFolder (project.getFolders().folderOf (id), id); return; }
        if (chosen >= 100)
        {
            const auto rows = project.getFolders().rows ({}, true);
            if (chosen - 100 < (int) rows.size()) putInFolder (id, rows[(size_t) (chosen - 100)].id);
            return;
        }
        if (chosen == 3)
        {
            // Stage 4a: notes changed in Maket would be lost under the file's.
            if (! s->edited) { updateSnippet (id); return; }
            juce::Component::SafePointer<LibraryPage> safe (this);
            juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                              .withIconType (juce::MessageBoxIconType::WarningIcon)
                                              .withTitle ("\"" + s->name + "\" was changed in Maket")
                                              .withMessage ("Updating from its file puts the file's notes in the place of the snippet's notes: the changes made in Maket are lost, and cannot be brought back with undo.")
                                              .withButton ("Update from the file")
                                              .withButton ("Cancel")
                                              .withAssociatedComponent (this),
                                          [safe, id] (int answer) { if (safe != nullptr && answer == 1) safe->updateSnippet (id); });
            return;
        }
        if (chosen == 4) juce::File (s->sourcePath).revealToUser();
        if (chosen == 5) (s->isAudio() ? project.soundFile (id) : s->isContainer() ? project.containerFile (id) : project.rollFile (id)).revealToUser();
        if (chosen == 6) removeSnippet (id);
    });
}

void LibraryPage::duplicateSnippet (const juce::String& id)
{
    // Stage 13b. What is still being edited in an open tab is written to the snippet first: the copy is of the notes as they stand.
    flushChanges();
    juce::String copyId;
    const auto made = project.duplicate (id, copyId);
    const auto* copy = project.find (copyId);
    if (made.failed() || copy == nullptr) { setNotice (made.failed() ? made.getErrorMessage() : juce::String ("The copy could not be made."), true); return; }
    if (copy->isNotes()) refreshMiniature (copyId);
    changed();
    setNotice ("\"" + copy->name + "\" made: a snippet of its own" + (copy->isContainer() ? juce::String (", holding what the one it was copied from holds now.")
                                                                   : copy->isAudio() ? juce::String (".") : juce::String (", with the proportion strip of the one it was copied from.")));
}

//==============================================================================
// Stage 13d.1: folders in the list of snippets. A folder is a place in the list; the snippets' files stay where they are.

void LibraryPage::newFolder (const juce::String& parentId, const juce::String& snippetToPutIn)
{
    if (! project.isOpen()) return;
    const auto* parent = project.getFolders().find (parentId);
    auto* w = new juce::AlertWindow ("New folder", parent != nullptr ? "In \"" + project.getFolders().path (parentId) + "\"." : juce::String(), juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", "folder", "Name");
    w->addButton ("Make", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w, parentId, snippetToPutIn] (int result)
    {
        if (result != 1) return;
        const auto name = w->getTextEditorContents ("name");
        const auto made = project.changeFolders ([&] (maket::SnippetFolders& folders)
        {
            juce::String id;
            if (const auto said = folders.add (name, parentId, id); said.failed()) return said;
            // (Stage 13e: several picked snippets come as one id on every line.)
            for (const auto& one : juce::StringArray::fromLines (snippetToPutIn))
                if (one.isNotEmpty())
                    if (const auto said = folders.put (one, id); said.failed()) return said;
            return juce::Result::ok();
        });
        setNotice (made.wasOk() ? juce::String() : made.getErrorMessage(), made.failed());
        changed();
    }), true);
    if (auto* field = w->getTextEditor ("name")) { field->grabKeyboardFocus(); field->selectAll(); }
}

void LibraryPage::renameFolder (const juce::String& folderId)
{
    const auto* folder = project.getFolders().find (folderId);
    if (folder == nullptr) return;
    auto* w = new juce::AlertWindow ("Rename the folder", "", juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", folder->name, "Name");
    w->addButton ("Rename", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w, folderId] (int result)
    {
        if (result != 1) return;
        const auto name = w->getTextEditorContents ("name");
        const auto renamed = project.changeFolders ([&] (maket::SnippetFolders& folders) { return folders.rename (folderId, name); });
        setNotice (renamed.wasOk() ? juce::String() : renamed.getErrorMessage(), renamed.failed());
        changed();
    }), true);
    if (auto* field = w->getTextEditor ("name")) field->grabKeyboardFocus();
}

void LibraryPage::removeFolder (const juce::String& folderId)
{
    const auto* folder = project.getFolders().find (folderId);
    if (folder == nullptr) return;
    const auto name = folder->name;
    const auto parent = folder->parent;
    const int held = project.getFolders().count (folderId, project.snippetIds());
    const auto removed = project.changeFolders ([&] (maket::SnippetFolders& folders) { return folders.remove (folderId); });
    if (removed.failed()) setNotice (removed.getErrorMessage(), true);
    else setNotice ("The folder \"" + name + "\" is gone" + (held > 0 ? "; what was in it lies " + (parent.isEmpty() ? juce::String ("at the top of the list") : "in \"" + project.getFolders().path (parent) + "\"")
                                                                       + " now. No snippet was removed." : juce::String (".")), false);
    changed();
}

void LibraryPage::searchList()
{
    if (list != nullptr && list->isShowing()) list->startSearch();
}

void LibraryPage::toggleFolder (const juce::String& folderId)
{
    const auto* folder = project.getFolders().find (folderId);
    if (folder == nullptr) return;
    const bool nowOpen = ! folder->open;
    project.changeFolders ([&] (maket::SnippetFolders& folders) { folders.setOpen (folderId, nowOpen); return juce::Result::ok(); });
    if (list != nullptr) list->refresh();
}

void LibraryPage::putInFolder (const juce::String& snippetId, const juce::String& folderId)
{
    if (project.find (snippetId) == nullptr || project.getFolders().folderOf (snippetId) == folderId) return;
    const auto put = project.changeFolders ([&] (maket::SnippetFolders& folders)
    {
        if (const auto said = folders.put (snippetId, folderId); said.failed()) return said;
        folders.setOpen (folderId, true);         // (so that it is seen where it went)
        return juce::Result::ok();
    });
    setNotice (put.wasOk() ? juce::String() : put.getErrorMessage(), put.failed());
    changed();
}

void LibraryPage::putSeveralInFolder (const juce::StringArray& snippetIds, const juce::String& folderId)
{
    // Stage 13e: the picked snippets go into the folder together (an empty id: to the top of the list).
    if (snippetIds.size() == 1) { putInFolder (snippetIds[0], folderId); return; }
    int moved = 0;
    const auto put = project.changeFolders ([&] (maket::SnippetFolders& folders)
    {
        if (const auto said = folders.putAll (snippetIds, folderId, &moved); said.failed()) return said;
        folders.setOpen (folderId, true);
        return juce::Result::ok();
    });
    const auto* folder = project.getFolders().find (folderId);
    setNotice (put.failed() ? put.getErrorMessage()
               : moved == 0 ? juce::String ("They lie there already.")
               : juce::String (moved) + (moved == 1 ? " snippet" : " snippets") + " moved " + (folder != nullptr ? "into \"" + project.getFolders().path (folderId) + "\"." : juce::String ("to the top of the list.")),
               put.failed());
    changed();
}

//==============================================================================
// Stage 13e: containers of the build surface that are kept in the library.

juce::String LibraryPage::keepContainer (const juce::String& name, const maket::Surface& inside)
{
    juce::String id;
    const auto kept = project.keepContainer (name, inside, id);
    if (kept.failed()) { setNotice (kept.getErrorMessage(), true); return {}; }
    setNotice ("\"" + name + "\" is in the library: a container, to be dragged onto the tracks of the build surface as any snippet.");
    changed();
    return id;
}

juce::String LibraryPage::keepRender (const juce::String& name, const maket::render::Rendered& rendered, const maket::render::Order& madeOf)
{
    juce::String id;
    const auto kept = project.addRender (name, rendered.roll, rendered.strip.toVar(), id, madeOf.known ? &madeOf : nullptr);
    if (kept.failed()) { setNotice (kept.getErrorMessage(), true); return {}; }
    refreshMiniature (id);
    changed();
    if (onSnippetChanged) onSnippetChanged (id);        // (the lists that show the library, and the instruments, follow)
    openSnippet (id);
    const auto* info = project.find (id);
    const auto count = [] (int n, const char* one, const char* many) { return juce::String (n) + " " + (n == 1 ? one : many); };
    juce::String said = "\"" + (info != nullptr ? info->name : name) + "\" rendered into the folder \"" + maket::Project::rendersFolderName() + "\": "
                        + count (rendered.notes, "note", "notes") + " from " + count (rendered.noteBlocks, "block", "blocks");
    if (rendered.sounds > 0) said << ", " << count (rendered.sounds, "sound as a placeholder note", "sounds as placeholder notes");
    if (rendered.cut > 0) said << ", " << count (rendered.cut, "note cut at an edge", "notes cut at an edge");
    said << ".";
    for (const auto& remark : rendered.remarks) said << " " << remark;
    setNotice (said);
    return id;
}

//==============================================================================
// Stage 14b: where a rendered note came from, and Render Again.

const maket::render::Order& LibraryPage::renderOrderOf (const juce::String& id) const
{
    const auto found = renderOrders.find (id);
    if (found != renderOrders.end()) return found->second;
    return renderOrders[id] = project.renderOrder (id);
}

maket::Surface& LibraryPage::surfaceNow() const
{
    const auto file = project.surfaceFile();
    const auto at = file.getLastModificationTime();
    if (file != surfaceKeptOf || at != surfaceKeptAt)
    {
        surfaceKept = {};
        project.loadSurface (surfaceKept);
        surfaceKeptOf = file;
        surfaceKeptAt = at;
    }
    return surfaceKept;
}

bool LibraryPage::canRenderAgain() const
{
    return front() != nullptr && frontIndex >= 0 && open[(size_t) frontIndex].id.isNotEmpty() && renderOrderOf (open[(size_t) frontIndex].id).known;
}

juce::String LibraryPage::describeSource (const juce::String& renderId, const juce::String& sourceText) const
{
    const auto source = maket::render::NoteSource::fromText (sourceText);
    if (! source.isSet()) return {};
    const auto* snippet = project.find (source.snippet);
    juce::String said = snippet != nullptr ? "the block \"" + snippet->name + "\"" : juce::String ("a block whose snippet is gone");
    if (snippet != nullptr && snippet->isAudio()) said = "the block of the sound \"" + snippet->name + "\"";
    // The containers it lay in, and whether it is on the surface still.
    auto& level = surfaceNow();
    const auto& order = renderOrderOf (renderId);
    const maket::Surface* at = level.levelAt (order.level);
    const auto way = juce::StringArray::fromTokens (source.block, "/", "");
    juce::StringArray inside;
    for (int i = 0; at != nullptr && i < way.size() - 1; ++i)
    {
        const auto* c = at->find (way[i]);
        if (c == nullptr || ! c->isContainer()) { at = nullptr; break; }
        inside.add ("\"" + c->name + "\"");
        at = &*c->inside;
    }
    if (! inside.isEmpty()) said << ", inside " << inside.joinIntoString (" in ");
    if (at == nullptr || at->find (way[way.size() - 1]) == nullptr) said << " (no longer on the build surface)";
    else if (const auto* p = at->find (way[way.size() - 1])) said << ", at " << juce::String (p->start / 1000.0, 2) << " s";
    return said;
}

void LibraryPage::showSourceBlock (const juce::String& renderId, const juce::String& sourceText)
{
    const auto source = maket::render::NoteSource::fromText (sourceText);
    if (! source.isSet() || ! onShowBlock) return;
    auto containers = renderOrderOf (renderId).level;
    const auto way = juce::StringArray::fromTokens (source.block, "/", "");
    for (int i = 0; i < way.size() - 1; ++i) containers.add (way[i]);
    flushChanges();
    onShowBlock (containers, way[way.size() - 1]);
}

void LibraryPage::renderAgain()
{
    auto* page = front();
    if (page == nullptr || frontIndex < 0) return;
    const auto id = open[(size_t) frontIndex].id;
    if (! renderOrderOf (id).known)
    {
        setNotice ("Render Again is for a render that knows what it was made of: this snippet is no render, or it was rendered before that was kept.", true);
        return;
    }
    // Where, and which voices: what fits now.
    juce::StringArray wheres, whiches, voices;
    wheres.add ("The whole render");
    double from = 0.0, to = 0.0;
    const bool anySelected = page->selectedStretch (from, to, voices);
    const auto seconds = [] (double ms) { return juce::String (ms / 1000.0, 2) + " s"; };
    if (page->hasLoopStretch()) wheres.add ("The loop's stretch of time, " + seconds (page->loopStretchStart()) + " to " + seconds (page->loopStretchEnd()));
    if (anySelected) wheres.add ("The stretch of the selected notes, " + seconds (from) + " to " + seconds (to));
    whiches.add ("All voices");
    if (anySelected) whiches.add ((voices.size() == 1 ? "The voice of the selected notes: " : "The voices of the selected notes: ") + voices.joinIntoString (", "));

    auto* w = new juce::AlertWindow ("Render Again",
                                     "The notes that begin in the stretch give way to a fresh copy from the build surface as it is now: what the same blocks, or the same "
                                     "stretch of the surface, hold today. With all voices taken the markers of the stretch are renewed as well. Notes outside the stretch, "
                                     "and voices that are not taken, stay as they are. Undo brings back what was there.",
                                     juce::MessageBoxIconType::NoIcon);
    w->addComboBox ("where", wheres, "Where");
    w->addComboBox ("which", whiches, "Voices");
    // The likeliest: the loop when there is one, else the selection, else all of it.
    if (auto* box = w->getComboBoxComponent ("where")) box->setSelectedItemIndex (page->hasLoopStretch() ? 1 : anySelected ? 1 : 0, juce::dontSendNotification);
    w->addButton ("Render Again", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    const bool loopThere = page->hasLoopStretch();
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<LibraryPage> (this), w, id, loopThere] (int result)
    {
        if (result != 1 || safe == nullptr) return;
        // 0: all of it; 1: the loop; 2: the selection.
        int where = w->getComboBoxComponent ("where")->getSelectedItemIndex();
        if (where == 1 && ! loopThere) where = 2;
        w->setVisible (false);              // the warning that may follow is not shown over this window
        safe->renderAgainWith (id, where, w->getComboBoxComponent ("which")->getSelectedItemIndex());
    }), true);
}

void LibraryPage::renderAgainWith (const juce::String& id, int where, int which)
{
    auto* page = front();
    if (page == nullptr || frontIndex < 0 || open[(size_t) frontIndex].id != id) return;
    const auto order = renderOrderOf (id);
    maket::render::Part part;
    double from = 0.0, to = 0.0;
    juce::StringArray voices;
    const bool anySelected = page->selectedStretch (from, to, voices);
    if (where == 1 && page->hasLoopStretch()) { part.hasRange = true; part.from = page->loopStretchStart(); part.to = page->loopStretchEnd(); }
    else if (where == 2 && anySelected)       { part.hasRange = true; part.from = from; part.to = to; }
    if (which == 1 && anySelected) part.voices = voices;

    // The surface as the project keeps it now, and on it the level the render was made from.
    flushChanges();
    maket::Surface root;
    if (const auto read = project.loadSurface (root); read.failed()) { setNotice (read.getErrorMessage(), true); return; }
    const auto* level = root.levelAt (order.level);
    if (level == nullptr) { setNotice ("The container this render was made from is no longer on the build surface.", true); return; }
    // The blocks it was made of: when none is left (a render put in their place took them away) there is nothing to render again from.
    const int gone = maket::render::blocksGone (*level, order.request).size();
    if (gone > 0 && gone == order.request.blocks.size())
    {
        setNotice (gone == 1 ? "The block this render was made of is no longer on the build surface. Nothing was changed."
                             : "The blocks this render was made of are no longer on the build surface. Nothing was changed.", true);
        return;
    }
    const auto fresh = std::make_shared<maket::render::Rendered> (maket::render::render (*level, order.request, project.renderSources()));

    const auto go = [safe = juce::Component::SafePointer<LibraryPage> (this), id, part, fresh, origin = order.origin, gone]
    {
        if (safe == nullptr) return;
        auto* editor = safe->front();
        if (editor == nullptr || safe->frontIndex < 0 || safe->open[(size_t) safe->frontIndex].id != id) return;
        maket::render::Again done;
        if (! editor->renderAgain (*fresh, origin, part, done)) { safe->setNotice ("Rendered again: nothing lies there, now or before."); return; }
        const auto count = [] (int n, const char* one, const char* many) { return juce::String (n) + " " + (n == 1 ? one : many); };
        juce::String said = "Rendered again: " + count (done.removed, "note", "notes") + " gave way to " + count (done.added, "note", "notes") + " from the build surface.";
        if (! done.newVoices.isEmpty()) said << " New in the render: " << done.newVoices.joinIntoString (", ") << ".";
        for (const auto& remark : done.remarks) said << " " << remark;
        if (gone > 0) said << " " << gone << (gone == 1 ? " block it was made of is" : " blocks it was made of are") << " no longer on the build surface.";
        safe->setNotice (said);
    };

    // A warning first, when the work of a hand lies there.
    const auto hand = maket::render::byHand (page->getRoll(), part);
    if (hand.total() == 0) { go(); return; }
    juce::String what;
    if (hand.changed > 0) what << hand.changed << (hand.changed == 1 ? " note was changed by hand" : " notes were changed by hand");
    if (hand.added > 0) what << (what.isEmpty() ? "" : " and ") << hand.added << (hand.added == 1 ? " note was added by hand" : " notes were added by hand");
    juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::WarningIcon, "Render Again",
                                        "Of the " + juce::String (hand.notes) + " notes that give way, " + what + " since the render was made. "
                                        "They are replaced by what the build surface holds now. Undo brings them back.",
                                        "Render Again", "Cancel", this,
                                        juce::ModalCallbackFunction::create ([go] (int result) { if (result == 1) go(); }));
}

juce::String LibraryPage::containerEdited (const juce::String& id, const maket::Surface& inside)
{
    const auto set = project.setContainer (id, inside);
    if (list != nullptr) list->refresh();           // (its picture and its counts)
    return set.failed() ? set.getErrorMessage() : juce::String();
}

void LibraryPage::moveFolderInto (const juce::String& folderId, const juce::String& parentId)
{
    const auto* folder = project.getFolders().find (folderId);
    if (folder == nullptr || folder->parent == parentId || folderId == parentId) return;
    const auto moved = project.changeFolders ([&] (maket::SnippetFolders& folders)
    {
        if (const auto said = folders.moveFolder (folderId, parentId); said.failed()) return said;
        folders.setOpen (parentId, true);
        return juce::Result::ok();
    });
    setNotice (moved.wasOk() ? juce::String() : moved.getErrorMessage(), moved.failed());
    changed();
}

void LibraryPage::showFolderMenu (const juce::String& folderId)
{
    const auto* folder = project.getFolders().find (folderId);
    if (folder == nullptr) return;
    const auto& folders = project.getFolders();
    juce::PopupMenu m;
    m.addItem (1, juce::String::fromUTF8 ("New folder inside\xe2\x80\xa6"));
    m.addItem (2, juce::String::fromUTF8 ("Rename\xe2\x80\xa6"));
    juce::PopupMenu places;
    places.addItem (99, "The top of the list", folder->parent.isNotEmpty(), folder->parent.isEmpty());
    const auto rows = folders.rows ({}, true);
    for (int i = 0; i < (int) rows.size(); ++i)
        if (const auto* other = folders.find (rows[(size_t) i].id))
            places.addItem (100 + i, folders.path (other->id),
                            other->id != folder->parent && ! folders.isInside (other->id, folderId), other->id == folder->parent);
    m.addSubMenu ("Move to", places);
    // Stage 15f: a colour, for its row, the rows of what lies in it, and (a preference) the blocks of its snippets.
    juce::PopupMenu colours;
    const auto& names = maket::SnippetFolders::colourNames();
    const auto shown = folders.colourOfFolder (folderId);
    colours.addItem (50, folder->parent.isNotEmpty() && folders.colourOfFolder (folder->parent).isNotEmpty()
                             ? "None of its own (that of the folder it lies in: " + folders.colourOfFolder (folder->parent) + ")" : juce::String ("None"),
                     true, folder->colour.isEmpty());
    colours.addSeparator();
    for (int i = 0; i < names.size(); ++i)
    {
        juce::PopupMenu::Item item (names[i]);
        item.itemID = 51 + i;
        item.isTicked = folder->colour == names[i];
        item.colour = juce::Colour (maket::SnippetFolders::colourValue (names[i]));
        colours.addItem (item);
    }
    juce::ignoreUnused (shown);
    m.addSubMenu ("Colour", colours);
    m.addSeparator();
    m.addItem (3, "Remove the folder (what is in it stays in the list)");
    m.showMenuAsync (juce::PopupMenu::Options(), [this, folderId, rows, names] (int chosen)
    {
        if (chosen >= 50 && chosen <= 50 + names.size())
        {
            const auto name = chosen == 50 ? juce::String() : names[chosen - 51];
            const auto set = project.changeFolders ([&] (maket::SnippetFolders& all) { return all.setColour (folderId, name); });
            setNotice (set.wasOk() ? juce::String() : set.getErrorMessage(), set.failed());
            changed();
            return;
        }
        if (chosen == 1) newFolder (folderId, {});
        else if (chosen == 2) renameFolder (folderId);
        else if (chosen == 3) removeFolder (folderId);
        else if (chosen == 99) moveFolderInto (folderId, {});
        else if (chosen >= 100 && chosen - 100 < (int) rows.size()) moveFolderInto (folderId, rows[(size_t) (chosen - 100)].id);
    });
}

void LibraryPage::showListMenu()
{
    if (! project.isOpen()) return;
    juce::PopupMenu m;
    m.addItem (1, juce::String::fromUTF8 ("New folder\xe2\x80\xa6"));
    m.showMenuAsync (juce::PopupMenu::Options(), [this] (int chosen) { if (chosen == 1) newFolder ({}, {}); });
}

void LibraryPage::renameSnippet (const juce::String& id)
{
    const auto* info = project.find (id);
    if (info == nullptr) return;
    auto* w = new juce::AlertWindow ("Rename the snippet", "", juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", info->name, "Name");
    w->addButton ("Rename", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w, id] (int result)
    {
        if (result != 1) return;
        const auto renamed = project.rename (id, w->getTextEditorContents ("name"));
        setNotice (renamed.wasOk() ? juce::String() : renamed.getErrorMessage(), renamed.failed());
        // (Stage 13e: the blocks of a container of the library carry its name.)
        if (const auto* now = project.find (id); now != nullptr && now->isContainer() && onSnippetChanged) onSnippetChanged (id);
        changed();
    }), true);
    if (auto* field = w->getTextEditor ("name")) field->grabKeyboardFocus();
}

void LibraryPage::updateSnippet (const juce::String& id)
{
    juce::StringArray remarks;
    const auto updated = project.updateFromFile (id, remarks);
    const auto* info = project.find (id);
    if (updated.failed() || info == nullptr) { setNotice (updated.getErrorMessage(), true); return; }

    const int at = indexOfSnippet (id);
    if (info->isAudio())
    {
        if (at >= 0)
        {
            auto sound = std::make_shared<maket::Sound>();
            if (maket::readSoundFile (project.soundFile (id), *sound).wasOk()) open[(size_t) at].sound->showSound (sound, info->name, soundFacts (*info));
        }
        setNotice ("\"" + info->name + "\" now holds the sound its file holds.");
        if (onSnippetChanged) onSnippetChanged (id);
        changed();
        return;
    }
    refreshMiniature (id);
    if (at >= 0)
    {
        // The open tab takes the new notes (a play of it is stopped).
        maket::Roll roll;
        if (project.loadRoll (id, roll, remarks).wasOk())
        {
            open[(size_t) at].page->showRoll (roll, info->name);
            open[(size_t) at].page->setMusicalTime (info->musical, false);     // stage 11e
            open[(size_t) at].page->setProportions (info->proportions);        // stage 13a.2
        }
    }
    setNotice ("\"" + info->name + "\" now holds what its file holds: " + juce::String (info->notes) + " notes.");
    changed();
}

void LibraryPage::removeSnippet (const juce::String& id)
{
    const auto* info = project.find (id);
    if (info == nullptr) return;
    const auto name = info->name;
    const int at = indexOfSnippet (id);
    if (at >= 0) closeTab (at);
    const auto removed = project.remove (id);
    miniatures.erase (id);
    if (onSnippetChanged) onSnippetChanged (id);
    setNotice (removed.wasOk() ? "\"" + name + "\" is out of the library; its files are in the project's Trash folder." : removed.getErrorMessage(), removed.failed());
    changed();
}

//==============================================================================

void LibraryPage::setListWidth (int width)
{
    if (width == listWidth) return;
    listWidth = width;
    resized();
}

void LibraryPage::setListVisible (bool shouldShow)
{
    listVisible = shouldShow;
    changed();
}

void LibraryPage::filesDropped (const juce::StringArray& files, int, int)
{
    if (files.isEmpty()) return;
    const juce::File first (files[0]);
    if (first.isDirectory())        { openProject (first); return; }
    if (project.isOpen())
    {
        juce::Array<juce::File> all;
        for (const auto& f : files) all.add (juce::File (f));
        importFiles (all);
    }
    else openLooseRoll (first);
}

void LibraryPage::paint (juce::Graphics& g)
{
    g.fillAll (Theme::background);
}

void LibraryPage::resized()
{
    auto area = getLocalBounds();
    if (list->isVisible()) list->setBounds (area.removeFromLeft (juce::jmin (listWidth, juce::jmax (120, getWidth() / 2))));
    if (open.empty())
    {
        start->setBounds (area);
        return;
    }
    tabs->setBounds (area.removeFromTop (tabsHeight));
    for (auto& o : open) o.component()->setBounds (area);
}
