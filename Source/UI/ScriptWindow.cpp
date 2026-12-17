// ScriptWindow.cpp — see ScriptWindow.h.

#include "ScriptWindow.h"
#include "Theme.h"
#include "../Model/Edition.h"

namespace
{
    /** Colours for JavaScript: comments, texts, numbers, the language's own words, and what Maket gives a script. */
    class JavaScriptColours : public juce::CodeTokeniser
    {
    public:
        enum Token { plain = 0, comment, keyword, own, number, text, sign };

        int readNextToken (juce::CodeDocument::Iterator& source) override
        {
            source.skipWhitespace();
            const auto c = source.peekNextChar();
            if (c == 0) { source.skip(); return plain; }
            if (c == '/')
            {
                source.skip();
                const auto next = source.peekNextChar();
                if (next == '/') { source.skipToEndOfLine(); return comment; }
                if (next == '*')
                {
                    source.skip();
                    juce::juce_wchar before = 0;
                    for (;;)
                    {
                        const auto ch = source.nextChar();
                        if (ch == 0 || (before == '*' && ch == '/')) break;
                        before = ch;
                    }
                    return comment;
                }
                return sign;
            }
            if (c == '"' || c == '\'' || c == '`')
            {
                source.skip();
                for (;;)
                {
                    const auto ch = source.nextChar();
                    if (ch == 0 || ch == c) break;
                    if (ch == '\\') { source.skip(); continue; }
                    if ((ch == '\n' || ch == '\r') && c != '`') break;
                }
                return text;
            }
            if (juce::CharacterFunctions::isDigit (c))
            {
                while (juce::CharacterFunctions::isLetterOrDigit (source.peekNextChar()) || source.peekNextChar() == '.') source.skip();
                return number;
            }
            if (juce::CharacterFunctions::isLetter (c) || c == '_' || c == '$')
            {
                juce::String word;
                while (juce::CharacterFunctions::isLetterOrDigit (source.peekNextChar()) || source.peekNextChar() == '_' || source.peekNextChar() == '$')
                    word << juce::String::charToString (source.nextChar());
                static const juce::StringArray words { "const", "let", "var", "function", "return", "if", "else", "for", "while", "do", "break", "continue", "of", "in", "new",
                                                       "true", "false", "null", "undefined", "typeof", "delete", "switch", "case", "default", "throw", "try", "catch", "finally",
                                                       "this", "class" };
                static const juce::StringArray given { "notes", "mapNotes", "roll", "post", "random", "randInt", "seed" };
                return words.contains (word) ? keyword : given.contains (word) ? own : plain;
            }
            source.skip();
            return sign;
        }

        juce::CodeEditorComponent::ColourScheme getDefaultColourScheme() override
        {
            juce::CodeEditorComponent::ColourScheme scheme;
            scheme.set ("Plain", Theme::text);
            scheme.set ("Comment", Theme::textMuted);
            scheme.set ("Keyword", juce::Colour (0xff8fb7e8));
            scheme.set ("Own", Theme::accent);
            scheme.set ("Number", juce::Colour (0xffb5d99c));
            scheme.set ("Text", juce::Colour (0xffe0a58a));
            scheme.set ("Sign", Theme::text.withAlpha (0.8f));
            return scheme;
        }
    };

    void quiet (juce::Button& b)       { b.setWantsKeyboardFocus (false); }
}

// --- The board ------------------------------------------------------------------------------

ScriptBoard::ScriptBoard()
    : tokeniser (std::make_unique<JavaScriptColours>()),
      editor (document, tokeniser.get())
{
    examples = maket::script::Shelf::examples();

    list.setModel (this);
    list.setRowHeight (22);
    list.setColour (juce::ListBox::backgroundColourId, Theme::panel);
    list.setWantsKeyboardFocus (false);
    addAndMakeVisible (list);

    editor.setFont (Theme::mono (14.0f));
    editor.setLineNumbersShown (true);
    editor.setTabSize (2, true);
    editor.setColour (juce::CodeEditorComponent::backgroundColourId, Theme::background);
    editor.setColour (juce::CodeEditorComponent::defaultTextColourId, Theme::text);
    editor.setColour (juce::CodeEditorComponent::lineNumberBackgroundId, Theme::panel);
    editor.setColour (juce::CodeEditorComponent::lineNumberTextId, Theme::textMuted);
    editor.setColour (juce::CodeEditorComponent::highlightColourId, Theme::accent.withAlpha (0.3f));
    editor.addKeyListener (this);
    addAndMakeVisible (editor);
    document.addListener (this);

    console.setMultiLine (true);
    console.setReadOnly (true);
    console.setScrollbarsShown (true);
    console.setCaretVisible (false);
    console.setFont (Theme::mono (12.5f));
    console.setColour (juce::TextEditor::backgroundColourId, Theme::panel);
    console.setColour (juce::TextEditor::outlineColourId, Theme::line);
    console.setColour (juce::TextEditor::focusedOutlineColourId, Theme::line);
    console.addKeyListener (this);
    addAndMakeVisible (console);

    expression.setFont (Theme::mono (13.0f));
    expression.setTextToShowWhenEmpty ("an expression, answered with Return:  notes().length", Theme::textMuted);
    expression.setTooltip ("One expression, answered in the console when Return is pressed: notes().length, roll.voices[0].sounds, notes()[0]. It changes nothing in the roll");
    expression.onReturnKey = [this]
    {
        const auto typed = expression.getText().trim();
        if (typed.isEmpty()) return;
        if (onExpression) onExpression (typed);
        expression.selectAll();
    };
    expression.addKeyListener (this);
    addAndMakeVisible (expression);

    for (auto* b : { &newButton, &saveButton, &saveAsButton, &folderButton, &runButton, &newSeedButton, &stopButton, &clearButton })
    {
        quiet (*b);
        addAndMakeVisible (*b);
    }
    newButton.setTooltip ("A new script, with the few lines every script begins with");
    newButton.onClick = [this] { newScript(); };
    saveButton.onClick = [this] { save(); };
    saveAsButton.setTooltip ("Saves the script under another name: a copy to change");
    saveAsButton.onClick = [this] { saveAs(); };
    folderButton.setTooltip ("Shows the Scripts folder in the Finder: each script is a plain text file there");
    folderButton.onClick = [this]
    {
        const auto folder = shelf().getFolder();
        folder.createDirectory();
        folder.revealToUser();
    };
    runButton.onClick = [this] { run (false); };
    newSeedButton.setTooltip ("Takes a new seed and runs the script with it: another throw of the dice each time");
    newSeedButton.onClick = [this] { run (true); };
    stopButton.setTooltip ("Ends the script that runs. Nothing is changed by a script that was stopped");
    stopButton.setEnabled (false);
    stopButton.onClick = [] { if (scriptdesk::desk().stop) scriptdesk::desk().stop(); };
    clearButton.setTooltip ("Empties the console");
    clearButton.onClick = [this] { console.clear(); };

    // What is said about a run arrives here; what was said before this window was there is shown first.
    auto& desk = scriptdesk::desk();
    desk.console = [this] (const juce::String& text, scriptdesk::Line kind) { say (text, kind); };
    desk.textOf = [this] (const juce::String& wanted, juce::String& source)
    {
        if (wanted.isEmpty() || wanted != name) return false;
        source = document.getAllContent();
        return true;
    };
    desk.running = [this] (bool isRunning)
    {
        running = isRunning;
        stopButton.setEnabled (running);
        runButton.setEnabled (! running);
        newSeedButton.setEnabled (! running);
    };
    desk.errorAt = [this] (int line)
    {
        if (line < 1 || line > document.getNumLines()) return;
        const juce::CodeDocument::Position start (document, line - 1, 0), end (document, line - 1, document.getLine (line - 1).trimEnd().length());
        editor.moveCaretTo (start, false);
        editor.moveCaretTo (end, true);
    };
    for (const auto& line : desk.waiting) say (line.first, line.second);
    desk.waiting.clear();

    document.replaceAllContent (maket::script::Shelf::blank());
    document.clearUndoHistory();
    textAsSaved = document.getAllContent();
    showName();
}

ScriptBoard::~ScriptBoard()
{
    auto& desk = scriptdesk::desk();
    desk.console = nullptr;
    desk.textOf = nullptr;
    desk.running = nullptr;
    desk.errorAt = nullptr;
    document.removeListener (this);
}

maket::script::Shelf ScriptBoard::shelf() const
{
    return maket::script::Shelf (scriptsFolder ? scriptsFolder() : juce::File());
}

bool ScriptBoard::isChanged() const
{
    return document.getAllContent() != textAsSaved;
}

void ScriptBoard::refresh (const juce::String& wanted)
{
    saved = shelf().saved();
    scriptdesk::desk().saved = saved;
    list.updateContent();
    list.repaint();
    if (wanted.isNotEmpty()) showScript (wanted);
    showName();
    if (onScriptsChanged) onScriptsChanged();
}

void ScriptBoard::showScript (const juce::String& wanted)
{
    if (wanted.isEmpty() || wanted == name || isChanged()) return;
    if (shelf().sourceOf (wanted).isNotEmpty()) load (wanted);
}

juce::String ScriptBoard::nameAt (int row) const
{
    if (row < 0) return {};
    if (row < saved.size()) return saved[row];
    // (Between the saved scripts and the examples stands a heading.)
    const int example = row - saved.size() - 1;
    return example >= 0 && example < examples.size() ? examples[example] : juce::String();
}

int ScriptBoard::getNumRows()
{
    return saved.size() + 1 + examples.size();
}

void ScriptBoard::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool)
{
    if (row == saved.size())
    {
        g.setColour (Theme::textMuted);
        g.setFont (Theme::font (11.5f, true));
        g.drawText ("EXAMPLES", 8, 4, width - 12, height - 4, juce::Justification::centredLeft, true);
        return;
    }
    const auto shown = nameAt (row);
    const bool isExample = row > saved.size();
    const bool isCurrent = shown == name && (isExample ? ! saved.contains (shown) : true);
    if (isCurrent)
    {
        g.setColour (Theme::accent.withAlpha (0.22f));
        g.fillRoundedRectangle (juce::Rectangle<int> (0, 0, width, height).reduced (2, 1).toFloat(), 3.0f);
    }
    g.setColour (isCurrent ? Theme::text : Theme::text.withAlpha (0.85f));
    g.setFont (Theme::font (13.0f, isCurrent));
    g.drawText (isExample ? shown.fromFirstOccurrenceOf ("Example - ", false, false) : shown, 14, 0, width - 18, height, juce::Justification::centredLeft, true);
}

void ScriptBoard::listBoxItemClicked (int row, const juce::MouseEvent&)
{
    const auto wanted = nameAt (row);
    list.deselectAllRows();
    if (wanted.isEmpty() || (wanted == name && ! isChanged())) return;
    leaveThen ([this, wanted] { load (wanted); });
}

void ScriptBoard::load (const juce::String& scriptName)
{
    name = scriptName;
    document.replaceAllContent (shelf().sourceOf (scriptName));
    document.clearUndoHistory();
    document.setSavePoint();
    textAsSaved = document.getAllContent();
    editor.moveCaretToTop (false);
    editor.scrollToLine (0);
    list.repaint();
    showName();
    // The Edition panel names the same script from now on: Apply there, or "again", runs this one.
    if (const auto* command = maket::edition::find (maket::edition::scriptCommand))
    {
        auto& memory = maket::edition::memory();
        if (memory.textsOf (*command).at ("script") != name)
        {
            memory.setText (*command, "script", name);
            memory.save();
            if (onScriptsChanged) onScriptsChanged();
        }
    }
}

void ScriptBoard::newScript()
{
    leaveThen ([this]
    {
        name = {};
        document.replaceAllContent (maket::script::Shelf::blank());
        document.clearUndoHistory();
        textAsSaved = document.getAllContent();
        list.repaint();
        showName();
        editor.grabKeyboardFocus();
    });
}

void ScriptBoard::leaveThen (std::function<void()> then)
{
    if (! isChanged()) { then(); return; }
    const auto shown = name.isNotEmpty() ? "\"" + name + "\"" : juce::String ("the new script");
    juce::Component::SafePointer<ScriptBoard> safe (this);
    juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                      .withIconType (juce::MessageBoxIconType::NoIcon)
                                      .withTitle ("Save the changes?")
                                      .withMessage ("The changes to " + shown + " are not saved yet.")
                                      .withButton ("Save")
                                      .withButton ("Do not save")
                                      .withButton ("Cancel")
                                      .withAssociatedComponent (this),
                                  [safe, then] (int result)
    {
        if (safe == nullptr) return;
        if (result == 1) safe->save (then);         // (Save)
        else if (result == 2) then();               // (Do not save)
    });
}

void ScriptBoard::save (std::function<void()> then)
{
    // An example, or a script that has no name yet, is saved under a name first.
    if (name.isEmpty() || (maket::script::Shelf::isExample (name) && ! shelf().isSaved (name))) { saveAs (std::move (then)); return; }
    const auto written = shelf().write (name, document.getAllContent());
    if (written.failed()) { say (written.getErrorMessage(), scriptdesk::Line::problem); return; }
    textAsSaved = document.getAllContent();
    document.setSavePoint();
    say ("Saved as " + shelf().fileOf (name).getFileName() + ".", scriptdesk::Line::plain);
    refresh();
    if (then) then();
}

void ScriptBoard::saveAs (std::function<void()> then)
{
    auto* w = new juce::AlertWindow ("Save the script", "Its name is the name of its file in the Scripts folder (" + shelf().getFolder().getFullPathName() + "). A script of that name is replaced.",
                                     juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", name.startsWith ("Example - ") ? name.fromFirstOccurrenceOf ("Example - ", false, false) : name);
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<ScriptBoard> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w, then] (int result)
    {
        if (result != 1 || safe == nullptr) return;
        const auto wanted = maket::script::Shelf::legalName (w->getTextEditorContents ("name"));
        if (wanted.isEmpty()) { safe->say ("A script needs a name.", scriptdesk::Line::problem); return; }
        const auto written = safe->shelf().write (wanted, safe->document.getAllContent());
        if (written.failed()) { safe->say (written.getErrorMessage(), scriptdesk::Line::problem); return; }
        safe->name = wanted;
        safe->textAsSaved = safe->document.getAllContent();
        safe->document.setSavePoint();
        safe->say ("Saved as " + safe->shelf().fileOf (wanted).getFileName() + ".", scriptdesk::Line::plain);
        if (const auto* command = maket::edition::find (maket::edition::scriptCommand))
        {
            maket::edition::memory().setText (*command, "script", wanted);
            maket::edition::memory().save();
        }
        safe->refresh();
        if (then) then();
    }), true);
    if (auto* field = w->getTextEditor ("name")) { field->grabKeyboardFocus(); field->selectAll(); }
}

void ScriptBoard::run (bool withNewSeed)
{
    if (running) return;
    if (onRun) onRun (name, document.getAllContent(), withNewSeed);
    repaint (actsOnArea);
}

void ScriptBoard::say (const juce::String& text, scriptdesk::Line kind)
{
    using Line = scriptdesk::Line;
    console.setColour (juce::TextEditor::textColourId, kind == Line::problem ? Theme::warning : kind == Line::heading ? Theme::textMuted
                                                       : kind == Line::value ? Theme::accent : Theme::text);
    console.moveCaretToEnd();
    console.insertTextAtCaret (text + "\n");
    console.moveCaretToEnd();
    repaint (actsOnArea);
}

void ScriptBoard::showName()
{
    saveButton.setEnabled (isChanged() || name.isEmpty() || (maket::script::Shelf::isExample (name) && ! shelf().isSaved (name)));
    saveButton.setTooltip (isChanged() ? "The script was changed since it was saved (the dot before its name)" : juce::String());
    repaint (nameArea);
}

bool ScriptBoard::keyPressed (const juce::KeyPress& key, juce::Component*)
{
    const auto mods = key.getModifiers();
    if (! mods.isCommandDown()) return false;
    if (key.isKeyCode (juce::KeyPress::returnKey)) { run (mods.isShiftDown()); return true; }
    if (key.isKeyCode ('S') || key.isKeyCode ('s')) { if (mods.isShiftDown()) saveAs(); else if (saveButton.isEnabled()) save(); return true; }
    if (key.isKeyCode ('.')) { if (scriptdesk::desk().stop) scriptdesk::desk().stop(); return true; }
    return false;
}

void ScriptBoard::visibilityChanged()
{
    if (isShowing()) refresh();
}

void ScriptBoard::resized()
{
    auto area = getLocalBounds();
    auto left = area.removeFromLeft (220);
    listHeadArea = left.removeFromTop (34);
    auto leftButtons = left.removeFromBottom (40).reduced (8, 6);
    newButton.setBounds (leftButtons.removeFromLeft (56));
    leftButtons.removeFromLeft (6);
    folderButton.setBounds (leftButtons);
    list.setBounds (left.reduced (4, 0));

    area.removeFromLeft (1);
    auto top = area.removeFromTop (34).reduced (8, 5);
    stopButton.setBounds (top.removeFromRight (56));
    top.removeFromRight (6);
    newSeedButton.setBounds (top.removeFromRight (138));
    top.removeFromRight (6);
    runButton.setBounds (top.removeFromRight (60));
    top.removeFromRight (14);
    saveAsButton.setBounds (top.removeFromRight (78));
    top.removeFromRight (6);
    saveButton.setBounds (top.removeFromRight (56));
    top.removeFromRight (10);
    nameArea = top;

    auto bottom = area.removeFromBottom (juce::jlimit (120, 260, area.getHeight() / 3));
    consoleHeadArea = bottom.removeFromTop (26);
    clearButton.setBounds (consoleHeadArea.withTrimmedLeft (consoleHeadArea.getWidth() - 62).reduced (4, 3));
    actsOnArea = consoleHeadArea.withTrimmedRight (66).withTrimmedLeft (78);
    expression.setBounds (bottom.removeFromBottom (30).reduced (6, 3));
    console.setBounds (bottom.reduced (6, 0));
    editor.setBounds (area);
}

void ScriptBoard::paint (juce::Graphics& g)
{
    g.fillAll (Theme::panel);
    g.setColour (Theme::line);
    g.fillRect (220, 0, 1, getHeight());
    g.fillRect (221, consoleHeadArea.getY(), getWidth() - 221, 1);
    g.fillRect (0, listHeadArea.getBottom() - 1, 220, 1);

    g.setColour (Theme::text);
    g.setFont (Theme::font (14.0f, true));
    g.drawText ("Scripts", listHeadArea.withTrimmedLeft (11), juce::Justification::centredLeft, true);
    const bool unsavedExample = maket::script::Shelf::isExample (name) && ! shelf().isSaved (name);
    const auto shown = name.isEmpty() ? juce::String ("New script") : unsavedExample ? name.fromFirstOccurrenceOf ("Example - ", false, false) + " (an example)" : name;
    // (A dot before the name: the editor holds changes that are not saved.)
    g.drawText ((isChanged() ? juce::String::fromUTF8 ("\xe2\x80\xa2 ") : juce::String()) + shown, nameArea, juce::Justification::centredLeft, true);

    g.setFont (Theme::font (12.0f, true));
    g.setColour (Theme::textMuted);
    g.drawText ("CONSOLE", consoleHeadArea.withTrimmedLeft (10), juce::Justification::centredLeft, true);
    g.setFont (Theme::font (12.0f));
    g.drawText (running ? juce::String::fromUTF8 ("A script runs\xe2\x80\xa6") : (actsOn ? actsOn() : juce::String()), actsOnArea, juce::Justification::centredLeft, true);
}

// --- The window -------------------------------------------------------------------------------

ScriptWindow::ScriptWindow()
    : juce::DocumentWindow ("Scripts", Theme::panel, juce::DocumentWindow::closeButton | juce::DocumentWindow::minimiseButton, true)
{
    setUsingNativeTitleBar (true);
    setContentNonOwned (&board, false);
    setResizable (true, true);
    setResizeLimits (640, 420, 4000, 3000);
    centreWithSize (940, 660);
}
