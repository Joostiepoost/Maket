// HelpWindow.cpp — see HelpWindow.h.

#include "HelpWindow.h"
#include "BinaryData.h"
#include "Theme.h"
#include "../Model/AppInfo.h"

namespace
{
    /** The files built into the app whose names end as told: name and text of each. */
    std::vector<std::pair<juce::String, juce::String>> builtIn (const juce::String& ending)
    {
        std::vector<std::pair<juce::String, juce::String>> files;
        for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
        {
            const juce::String name (BinaryData::originalFilenames[i]);
            if (! name.endsWithIgnoreCase (ending)) continue;
            int size = 0;
            if (const char* data = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size))
                files.push_back ({ name, juce::String::fromUTF8 (data, size) });
        }
        return files;
    }

    std::vector<maket::help::Topic> written()
    {
        std::vector<std::pair<juce::String, juce::String>> files;
        for (auto& file : builtIn (".md"))
            if (file.first.startsWithIgnoreCase ("help-")) files.push_back ({ file.first.substring (5), file.second });
        return maket::help::topicsFrom (std::move (files));
    }
}

std::vector<std::pair<juce::String, juce::String>> HelpBoard::writtenTopics()
{
    std::vector<std::pair<juce::String, juce::String>> titles;
    for (const auto& topic : written()) titles.push_back ({ topic.title, topic.id });
    return titles;
}

juce::String HelpBoard::credits()
{
    const auto files = builtIn ("credits.txt");
    return files.empty() ? juce::String() : files.front().second.trim();
}

HelpBoard::HelpBoard (const maket::Bindings& b) : bindings (b)
{
    list.setModel (this);
    list.setRowHeight (24);
    list.setColour (juce::ListBox::backgroundColourId, Theme::panel);
    addAndMakeVisible (list);

    search.setTextToShowWhenEmpty ("Search in Help", Theme::textMuted);
    search.setTooltip ("Shows the topics that hold every word typed here, and the first place of the first word in the topic that is chosen. Escape empties the field.");
    search.onTyped = [this]
    {
        const auto before = current;
        shown = maket::help::found (topics, search.typed());
        list.updateContent();
        // The topic in front stays when it is among those found; otherwise the first that was found comes.
        const bool still = std::find (shown.begin(), shown.end(), before) != shown.end();
        showTopic (still ? before : (shown.empty() ? before : shown.front()));
    };
    search.onDone = [this] { page.grabKeyboardFocus(); };
    addAndMakeVisible (search);

    page.setMultiLine (true, true);
    page.setReadOnly (true);
    page.setScrollbarsShown (true);
    page.setCaretVisible (false);
    page.setIndents (22, 16);
    page.setLineSpacing (1.25f);
    page.setColour (juce::TextEditor::backgroundColourId, Theme::background);
    page.setColour (juce::TextEditor::outlineColourId, Theme::background);
    page.setColour (juce::TextEditor::focusedOutlineColourId, Theme::background);
    page.setColour (juce::TextEditor::highlightColourId, Theme::accent.withAlpha (0.35f));
    addAndMakeVisible (page);

    rebuild();
    showTopic (0);
}

void HelpBoard::rebuild()
{
    const auto before = current >= 0 && current < (int) topics.size() ? topics[(size_t) current].id : juce::String();
    topics = written();
    for (auto& made : maket::help::madeTopics (bindings, credits())) topics.push_back (std::move (made));
    const auto licenceFiles = builtIn ("LICENSE.md");
    if (! licenceFiles.empty())
    {
        maket::help::Topic licence;
        licence.id = "licence";
        licence.title = "The licence in full (GNU AGPL, version 3)";
        licence.text = licenceFiles.front().second;
        licence.made = true;
        topics.push_back (licence);
    }
    shown = maket::help::found (topics, search.typed());
    current = 0;
    for (int i = 0; i < (int) topics.size(); ++i) if (topics[(size_t) i].id == before) current = i;
    list.updateContent();
}

void HelpBoard::show (const juce::String& topicId)
{
    rebuild();
    int index = current;
    if (topicId.isNotEmpty())
    {
        for (int i = 0; i < (int) topics.size(); ++i) if (topics[(size_t) i].id == topicId) index = i;
        // (A topic asked for by name shows whatever the search field holds.)
        if (std::find (shown.begin(), shown.end(), index) == shown.end()) { search.setText ({}, false); shown = maket::help::found (topics, {}); list.updateContent(); }
    }
    showTopic (index);
}

void HelpBoard::showTopic (int index)
{
    if (topics.empty()) { page.setText ("The Help texts are not built into this app."); return; }
    current = juce::jlimit (0, (int) topics.size() - 1, index);
    using Kind = maket::help::Block::Kind;

    // The page is written anew only when it is another one, or its text has changed (the keys, set anew): a long
    // page takes a moment to lay out, and the search field asks for this at every letter.
    const auto& topic = topics[(size_t) current];
    if (shownText != topic.text)
    {
        shownText = topic.text;
        page.clear();
        // Pieces that follow each other in one look are written in one go.
        juce::String gathered;
        auto look = Kind::text;
        auto write = [this, &gathered, &look]
        {
            if (gathered.isEmpty()) return;
            page.setFont (look == Kind::title ? Theme::font (22.0f, true) : look == Kind::heading ? Theme::font (16.5f, true)
                          : look == Kind::sub ? Theme::font (14.0f, true) : look == Kind::code ? Theme::mono (12.5f) : Theme::font (14.0f));
            page.setColour (juce::TextEditor::textColourId, look == Kind::title || look == Kind::heading ? Theme::text
                                                            : look == Kind::code ? Theme::accent : Theme::text.withAlpha (0.9f));
            page.moveCaretToEnd();
            page.insertTextAtCaret (gathered);
            gathered.clear();
        };
        bool first = true;
        auto before = Kind::text;
        for (const auto& block : maket::help::blocksOf (topic.text))
        {
            const bool heading = block.kind == Kind::title || block.kind == Kind::heading || block.kind == Kind::sub;
            // (A paragraph and a list item look alike.)
            const auto itsLook = block.kind == Kind::bullet ? Kind::text : block.kind;
            if (itsLook != look) { write(); look = itsLook; }
            // A list, and lines of code, are closed by an empty line.
            if (! first && (before == Kind::bullet || before == Kind::code) && block.kind != before) gathered << "\n";
            if (! first && heading) gathered << "\n";
            gathered << (block.kind == Kind::bullet ? juce::String::fromUTF8 ("\xe2\x80\xa2  ") : block.kind == Kind::code ? juce::String ("    ") : juce::String()) << block.words << "\n";
            if (block.kind != Kind::code && block.kind != Kind::bullet) gathered << "\n";
            first = false;
            before = block.kind;
        }
        write();
        page.setCaretPosition (0);
        page.scrollEditorToPositionCaret (0, 0);
    }

    // With something typed in the search field: the first place of its first word in this topic.
    juce::StringArray words;
    words.addTokens (search.typed(), " \t", {});
    words.removeEmptyStrings();
    const int at = words.isEmpty() ? -1 : page.getText().indexOfIgnoreCase (words[0]);
    if (at >= 0)
    {
        page.setCaretPosition (at);
        page.setHighlightedRegion ({ at, at + words[0].length() });
    }
    else
        page.setHighlightedRegion ({ page.getCaretPosition(), page.getCaretPosition() });

    const auto row = (int) (std::find (shown.begin(), shown.end(), current) - shown.begin());
    if (row < (int) shown.size()) list.selectRow (row, false, true); else list.deselectAllRows();
    list.repaint();
    repaint();
}

int HelpBoard::getNumRows()     { return (int) shown.size(); }

void HelpBoard::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool)
{
    if (row < 0 || row >= (int) shown.size()) return;
    const int index = shown[(size_t) row];
    const auto& topic = topics[(size_t) index];
    if (index == current)
    {
        g.setColour (Theme::accent.withAlpha (0.22f));
        g.fillRoundedRectangle (juce::Rectangle<int> (0, 0, width, height).reduced (3, 1).toFloat(), 3.0f);
    }
    // (A thin line above the first page Maket makes itself.)
    if (topic.made && index > 0 && ! topics[(size_t) index - 1].made && search.typed().isEmpty()) { g.setColour (Theme::line); g.fillRect (8, 0, width - 16, 1); }
    g.setColour (index == current ? Theme::text : Theme::text.withAlpha (topic.made ? 0.7f : 0.88f));
    g.setFont (Theme::font (13.5f, index == current));
    g.drawText (topic.title, 12, 0, width - 16, height, juce::Justification::centredLeft, true);
}

void HelpBoard::listBoxItemClicked (int row, const juce::MouseEvent&)
{
    if (row >= 0 && row < (int) shown.size()) showTopic (shown[(size_t) row]);
}

void HelpBoard::selectedRowsChanged (int row)
{
    // (The arrow keys in the list.)
    if (row >= 0 && row < (int) shown.size() && shown[(size_t) row] != current) showTopic (shown[(size_t) row]);
}

void HelpBoard::resized()
{
    auto area = getLocalBounds();
    auto left = area.removeFromLeft (juce::jlimit (220, 320, getWidth() / 3));
    search.setBounds (left.removeFromTop (44).reduced (10, 9));
    list.setBounds (left.reduced (2, 0).withTrimmedBottom (6));
    area.removeFromLeft (1);
    page.setBounds (area);
}

void HelpBoard::paint (juce::Graphics& g)
{
    g.fillAll (Theme::panel);
    g.setColour (Theme::line);
    g.fillRect (page.getX() - 1, 0, 1, getHeight());
    if (shown.empty())
    {
        g.setColour (Theme::textMuted);
        g.setFont (Theme::font (12.5f));
        g.drawFittedText ("No topic holds all of that.", list.getBounds().reduced (12, 10).removeFromTop (40), juce::Justification::topLeft, 2);
    }
}

HelpWindow::HelpWindow (const maket::Bindings& bindings)
    : juce::DocumentWindow ("Maket Help", Theme::panel, juce::DocumentWindow::closeButton | juce::DocumentWindow::minimiseButton, true),
      board (bindings)
{
    setUsingNativeTitleBar (true);
    setContentNonOwned (&board, false);
    setResizable (true, true);
    setResizeLimits (620, 380, 4000, 3000);
    centreWithSize (980, 700);
}

// --- About -------------------------------------------------------------------------------------

class AboutWindow::Content : public juce::Component
{
public:
    explicit Content (AboutWindow& w) : window (w)
    {
        text.setMultiLine (true, true);
        text.setReadOnly (true);
        text.setCaretVisible (false);
        text.setScrollbarsShown (true);
        text.setIndents (0, 4);
        text.setLineSpacing (1.2f);
        text.setColour (juce::TextEditor::backgroundColourId, Theme::panel);
        text.setColour (juce::TextEditor::outlineColourId, Theme::panel);
        text.setColour (juce::TextEditor::focusedOutlineColourId, Theme::panel);
        addAndMakeVisible (text);
        notices.setButtonText (juce::String::fromUTF8 ("Licence and notices\xe2\x80\xa6"));
        notices.onClick = [this] { if (window.onNotices) window.onNotices(); };
        close.setButtonText ("Close");
        close.onClick = [this] { window.setVisible (false); };
        addAndMakeVisible (notices);
        addAndMakeVisible (close);
        fill();
    }

    void fill()
    {
        text.clear();
        auto say = [this] (const juce::String& words, bool heading)
        {
            text.setFont (Theme::font (heading ? 13.0f : 13.5f, heading));
            text.setColour (juce::TextEditor::textColourId, heading ? Theme::textMuted : Theme::text.withAlpha (0.92f));
            text.moveCaretToEnd();
            text.insertTextAtCaret (words + (heading ? "\n" : "\n\n"));
        };
        const auto credits = HelpBoard::credits();
        if (credits.isNotEmpty()) { say ("CREDITS", true); say (credits, false); }
        say ("BACH", true);
        say (maket::help::bachStatement(), false);
        say ("LICENCE", true);
        say ("Maket is free software under the GNU Affero General Public License, version 3, and comes without any warranty. "
             "What it is built on (JUCE, Verovio, Bravura, TinySoundFont, QuickJS) is named, each with its licence, under Licence and notices.", false);
        text.setCaretPosition (0);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (Theme::panel);
        const auto& app = maket::appInfo();
        auto head = getLocalBounds().reduced (24, 0).removeFromTop (86);
        g.setColour (Theme::text);
        g.setFont (Theme::font (30.0f, true));
        g.drawText (app.name, head.removeFromTop (58).withTrimmedTop (18), juce::Justification::centredLeft, false);
        g.setColour (Theme::textMuted);
        g.setFont (Theme::font (13.0f));
        g.drawText (juce::String ("Version ") + app.version + ", build stage " + app.stage
                    + juce::String::fromUTF8 ("  \xc2\xb7  an editor for composing with snippets"),
                    head, juce::Justification::topLeft, true);
        g.setColour (Theme::line);
        g.fillRect (24, 92, getWidth() - 48, 1);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (24, 0);
        area.removeFromTop (102);
        auto buttons = area.removeFromBottom (52).withTrimmedTop (10).withTrimmedBottom (14);
        close.setBounds (buttons.removeFromRight (90));
        buttons.removeFromRight (8);
        notices.setBounds (buttons.removeFromRight (180));
        text.setBounds (area);
    }

private:
    AboutWindow& window;
    juce::TextEditor text;
    juce::TextButton notices, close;
};

AboutWindow::AboutWindow()
    : juce::DocumentWindow ("About Maket", Theme::panel, juce::DocumentWindow::closeButton, true)
{
    setUsingNativeTitleBar (true);
    content = std::make_unique<Content> (*this);
    setContentNonOwned (content.get(), false);
    setResizable (false, false);
    centreWithSize (640, 520);
}

AboutWindow::~AboutWindow() = default;
