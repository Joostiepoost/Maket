// SlotWindow.cpp

#include "SlotWindow.h"
#include "Theme.h"

namespace
{
    constexpr int headerHeight = 22;
    constexpr int nameRow = 18;
    constexpr int maxNames = 8;
    constexpr int remarkHeight = 30;
}

/** A slot's text never holds a tab: the Tab key belongs to the window (the next slot, a suggestion). */
struct NoTabs : public juce::TextEditor::InputFilter
{
    juce::String filterNewText (juce::TextEditor&, const juce::String& typed) override   { return typed.removeCharacters ("\t"); }
};

/** The text field of the window: it gives the keys of the window (Shift-Tab, the arrows on the suggestions) to it. */
class SlotWindow::Field : public juce::TextEditor
{
public:
    std::function<bool (const juce::KeyPress&)> onKey;
    bool keyPressed (const juce::KeyPress& key) override
    {
        if (onKey && onKey (key)) return true;
        return juce::TextEditor::keyPressed (key);
    }
};

SlotWindow::SlotWindow()
    : field (std::make_unique<Field>()), editor (*field), corner (this, &limits)
{
    setOpaque (true);
    setWantsKeyboardFocus (false);

    editor.setMultiLine (true, true);
    editor.setReturnKeyStartsNewLine (false);
    editor.setTabKeyUsedAsCharacter (false);
    editor.setInputFilter (new NoTabs(), true);
    editor.setScrollbarsShown (true);
    editor.setFont (Theme::font (14.0f));
    editor.setColour (juce::TextEditor::backgroundColourId, Theme::background);
    editor.setColour (juce::TextEditor::textColourId, Theme::text);
    editor.setColour (juce::TextEditor::outlineColourId, Theme::accent);
    editor.setColour (juce::TextEditor::focusedOutlineColourId, Theme::accent);
    editor.setColour (juce::TextEditor::highlightColourId, Theme::accent.withAlpha (0.35f));
    editor.onTextChange = [this] { typed(); };
    editor.onReturnKey = [this]
    {
        const auto names = matching();
        const bool all = juce::ModifierKeys::getCurrentModifiers().isAltDown();
        take (chosenName >= 0 && chosenName < names.size() ? names[chosenName] : editor.getText(), all);
    };
    editor.onEscapeKey = [this] { close(); };
    field->onKey = [this] (const juce::KeyPress& key)
    {
        const auto mods = key.getModifiers();
        if (key.getKeyCode() == juce::KeyPress::tabKey && mods.isShiftDown())
        {
            if (onStep) onStep (mods.isAltDown() ? -1 : 1, editor.getText(), true);
            return true;
        }
        if (key.getKeyCode() == juce::KeyPress::tabKey && matching().isEmpty()) return true;     // a Tab with nothing to complete: no key of the field's
        const auto names = matching();
        // Enter with the alt key: for every selected note (the field itself only knows the plain Enter).
        if (key.getKeyCode() == juce::KeyPress::returnKey && mods.isAltDown())
        {
            take (chosenName >= 0 && chosenName < names.size() ? names[chosenName] : editor.getText(), true);
            return true;
        }
        // The arrows walk the suggestions; Tab writes the chosen one (or the only one) into the field.
        if (names.isEmpty()) return false;
        if (key.getKeyCode() == juce::KeyPress::downKey)    { chosenName = juce::jmin (juce::jmin (maxNames, names.size()) - 1, chosenName + 1); repaint(); return true; }
        if (key.getKeyCode() == juce::KeyPress::upKey)      { chosenName = juce::jmax (-1, chosenName - 1); repaint(); return true; }
        if (key.getKeyCode() == juce::KeyPress::tabKey && ! mods.isAnyModifierKeyDown())
        {
            const auto name = names[juce::jmax (0, chosenName)];
            editor.setText (name, false);
            editor.moveCaretToEnd();
            typed();
            return true;
        }
        return false;
    };
    addChildComponent (editor);

    limits.setMinimumSize (150, headerHeight + 30);
    limits.setMaximumSize (900, 600);
    addAndMakeVisible (corner);
    setVisible (false);
}

SlotWindow::~SlotWindow() = default;

void SlotWindow::countNames()
{
    namesShown = juce::jmin (maxNames, matching().size());
    const auto typedNow = editor.isVisible() ? editor.getText().trim() : juce::String();
    hintShown = namesShown == 0 && ! content.names.isEmpty() && typedNow.isNotEmpty() && ! content.names.contains (typedNow);
}

void SlotWindow::setSizesFile (const juce::File& file)
{
    sizesFile = file;
    readSizes();
}

void SlotWindow::readSizes()
{
    sizes.clear();
    if (! sizesFile.existsAsFile()) return;
    const auto parsed = juce::JSON::parse (sizesFile);
    if (const auto* object = parsed.getDynamicObject())
        for (const auto& entry : object->getProperties())
            if (const auto* size = entry.value.getArray(); size != nullptr && size->size() == 2)
            {
                const int number = entry.name.toString().getIntValue();
                if (number >= 1 && number <= 30)
                    sizes[number] = { juce::jlimit (150, 900, (int) (*size)[0]), juce::jlimit (headerHeight + 30, 600, (int) (*size)[1]) };
            }
}

void SlotWindow::writeSizes() const
{
    if (sizesFile == juce::File()) return;
    auto* object = new juce::DynamicObject();
    for (const auto& entry : sizes)
        object->setProperty (juce::String (entry.first), juce::Array<juce::var> { entry.second.x, entry.second.y });
    sizesFile.getParentDirectory().createDirectory();
    sizesFile.replaceWithText (juce::JSON::toString (juce::var (object)) + "\n");
}

juce::StringArray SlotWindow::matching() const
{
    juce::StringArray found;
    if (content.names.isEmpty() || ! editor.isVisible()) return found;
    const auto typedNow = editor.getText().trim();
    // What begins with the typed letters first, then what holds them anywhere.
    for (const auto& name : content.names)
        if (typedNow.isEmpty() || name.startsWithIgnoreCase (typedNow)) found.add (name);
    if (typedNow.isNotEmpty())
        for (const auto& name : content.names)
            if (! name.startsWithIgnoreCase (typedNow) && name.containsIgnoreCase (typedNow)) found.add (name);
    if (found.size() == 1 && found[0] == typedNow) found.clear();       // typed in full: nothing left to offer
    return found;
}

juce::Rectangle<int> SlotWindow::bodyArea() const
{
    auto area = getLocalBounds().withTrimmedTop (headerHeight).reduced (1);
    area.removeFromBottom (extraHeight());
    return area;
}

juce::Rectangle<int> SlotWindow::namesArea() const
{
    return getLocalBounds().reduced (1).removeFromBottom (juce::jmax (0, extraHeight() - 2));
}

void SlotWindow::place (juce::Point<int> anchor, juce::Rectangle<int> within)
{
    anchorNow = anchor;
    withinNow = within;
    auto size = juce::Point<int> (content.kind == "text" ? 250 : 320, headerHeight + (content.kind == "text" ? 34 : 84));
    if (const auto kept = sizes.find (content.number); kept != sizes.end()) size = kept->second;
    countNames();
    const int height = size.y + extraHeight();
    // Right of the notehead and a little under it; back inside the paper when it would leave it.
    juce::Rectangle<int> bounds (anchor.x + 14, anchor.y + 12, size.x, height);
    if (bounds.getBottom() > within.getBottom()) bounds.setY (anchor.y - 12 - height);
    bounds = bounds.constrainedWithin (within);
    placing = true;
    setBounds (bounds);
    placing = false;
    resized();
}

void SlotWindow::open (const Content& what, juce::Point<int> anchor, juce::Rectangle<int> within, bool typing)
{
    content = what;
    problem.clear();
    chosenName = -1;
    editor.setVisible (false);
    editor.setMultiLine (content.kind != "text", true);
    place (anchor, within);
    setVisible (true);
    toFront (false);
    if (typing && content.typed) beginTyping();
    repaint();
}

void SlotWindow::follow (juce::Point<int> anchor, juce::Rectangle<int> within)
{
    if (isVisible()) place (anchor, within);
}

void SlotWindow::close()
{
    if (! isVisible()) return;
    editor.setVisible (false);
    setVisible (false);
    if (onClosed) onClosed();
}

void SlotWindow::beginTyping()
{
    if (! content.typed) return;
    problem.clear();
    chosenName = -1;
    editor.setText (content.text, false);
    editor.setVisible (true);
    place (anchorNow, withinNow);
    editor.grabKeyboardFocus();
    editor.selectAll();
    repaint();
}

void SlotWindow::setProblem (const juce::String& text)
{
    problem = text;
    place (anchorNow, withinNow);       // a line under the field for it
    repaint();
}

void SlotWindow::typed()
{
    const int before = extraHeight();
    problem.clear();
    chosenName = -1;
    countNames();
    if (extraHeight() != before) place (anchorNow, withinNow);
    repaint();
}

void SlotWindow::take (const juce::String& text, bool toAll)
{
    if (onEnter) onEnter (text, toAll);
}

void SlotWindow::resized()
{
    editor.setBounds (bodyArea().reduced (3));
    corner.setBounds (getWidth() - 14, getHeight() - 14, 14, 14);
    if (! placing && isVisible() && content.number > 0)
    {
        // The corner was dragged: this slot's size from now on.
        sizes[content.number] = { getWidth(), getHeight() - extraHeight() };
        writeSizes();
    }
}

void SlotWindow::mouseDown (const juce::MouseEvent& e)
{
    // A click on a suggestion takes it.
    if (namesShown > 0 && namesArea().contains (e.getPosition()))
    {
        const auto names = matching();
        const int row = (e.y - namesArea().getY()) / nameRow;
        if (row >= 0 && row < names.size()) take (names[row], e.mods.isAltDown());
    }
}

void SlotWindow::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (headerArea().contains (e.getPosition()))
    {
        if (e.mods.isCommandDown()) { if (onEraseWanted) onEraseWanted(); }
        else if (onEditorWanted) onEditorWanted();
        return;
    }
    if (bodyArea().contains (e.getPosition()) && ! editor.isVisible()) beginTyping();
}

void SlotWindow::paint (juce::Graphics& g)
{
    g.fillAll (Theme::panel);
    g.setColour (Theme::lineStrong);
    g.drawRect (getLocalBounds(), 1);

    // The header: the slot's number and name, its key, and whose it is.
    auto head = headerArea();
    g.setColour (Theme::header);
    g.fillRect (head.reduced (1));
    g.setColour (Theme::accent);
    g.setFont (Theme::font (13.0f, true));
    const auto title = juce::String (content.number) + juce::String::fromUTF8 ("  \xc2\xb7  ") + content.label;
    g.drawText (title, head.reduced (7, 0), juce::Justification::centredLeft, true);
    g.setColour (Theme::textMuted);
    g.setFont (Theme::font (12.0f));
    const int titleWidth = juce::GlyphArrangement::getStringWidthInt (Theme::font (13.0f, true), title);
    g.drawText ((content.key.isNotEmpty() ? content.key + juce::String::fromUTF8 ("  \xc2\xb7  ") : juce::String()) + content.ofNote,
                head.reduced (7, 0).withTrimmedLeft (titleWidth + 12), juce::Justification::centredRight, true);

    // The content, when nothing is being typed.
    auto body = bodyArea().reduced (6, 4);
    if (! editor.isVisible())
    {
        if (content.remark.isNotEmpty())
        {
            g.setColour (Theme::textMuted);
            g.setFont (Theme::font (12.0f));
            g.drawFittedText (content.remark, body.removeFromBottom (juce::jmin (remarkHeight, body.getHeight() / 2)), juce::Justification::bottomLeft, 2);
        }
        g.setFont (Theme::font (14.0f));
        if (content.text.isEmpty())
        {
            g.setColour (Theme::textMuted);
            g.drawText (content.typed ? "empty: double click to type" : "empty", body, juce::Justification::topLeft, true);
        }
        else
        {
            g.setColour (Theme::text);
            g.drawFittedText (content.text, body, juce::Justification::topLeft, juce::jmax (1, body.getHeight() / 17));
        }
    }

    // The suggestions.
    if (namesShown > 0)
    {
        const auto names = matching();
        auto rows = namesArea();
        g.setColour (Theme::line);
        g.fillRect (rows.withHeight (1).translated (0, -2));
        g.setFont (Theme::font (13.0f));
        for (int i = 0; i < namesShown && i < names.size(); ++i)
        {
            const auto row = rows.removeFromTop (nameRow);
            if (i == chosenName) { g.setColour (Theme::accent.withAlpha (0.25f)); g.fillRect (row); }
            g.setColour (i == chosenName ? Theme::text : Theme::textMuted);
            g.drawText (names[i], row.reduced (8, 0), juce::Justification::centredLeft, true);
        }
    }
    else if (hintShown && problem.isEmpty())
    {
        // Typed, and not among the names seen: said, not refused.
        g.setColour (Theme::textMuted);
        g.setFont (Theme::font (12.0f));
        g.drawText ("not seen before in this project", namesArea().reduced (8, 0), juce::Justification::centredLeft, true);
    }

    if (problem.isNotEmpty())
    {
        g.setColour (Theme::warning);
        g.setFont (Theme::font (12.0f));
        g.drawFittedText (problem, getLocalBounds().reduced (8, 3).removeFromBottom (nameRow), juce::Justification::centredLeft, 1);
    }
}
