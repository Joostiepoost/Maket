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
                static const juce::StringArray given { "notes", "mapNotes", "roll", "post", "random", "randInt", "seed",
                                                       // (stage 9f.2)
                                                       "edition", "preset", "setting", "help", "score", "chordSeq", "melody", "hairpin", "clipboard",
                                                       "arithmSer", "geomSer", "xToDx", "dxToX", "omScale", "interpolation", "repeatN", "rotate", "flat", "matTrans",
                                                       "group", "clip", "nthRandom", "permutRandom", "mcToF", "fToMc", "approxM", "mcName", "harmSeries",
                                                       "fmSpectrum", "rmSpectrum", "freqShift", "bpf", "bpfSample", "dynLevel", "dynName", "levelToVel", "velToLevel" };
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

// --- Stage 15f: the marked lines and the line a run stands still at --------------------------

/** Lies over the editor's line numbers: a dot for a marked line; a click marks or unmarks. (The line a run stands still at is shown by the band.) */
class ScriptBoard::Marks : public juce::Component,
                           public juce::SettableTooltipClient
{
public:
    explicit Marks (ScriptBoard& b) : board (b)
    {
        setTooltip ("A click here marks the line (a dot): a run started in this window stands still there, and the values of the script's names are shown. Another click takes the mark away");
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void paint (juce::Graphics& g) override
    {
        const int tall = board.editor.getLineHeight(), first = board.editor.getFirstLineOnScreen();
        if (tall <= 0) return;
        for (const int line : board.markedLines())
        {
            const float y = (float) ((line - 1 - first) * tall);
            if (y < -(float) tall || y > (float) getHeight()) continue;
            const float d = juce::jmin (9.0f, (float) tall - 6.0f);
            g.setColour (juce::Colour (0xffd9534f));
            g.fillEllipse (3.0f, y + ((float) tall - d) * 0.5f, d, d);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int tall = board.editor.getLineHeight();
        if (tall > 0) board.toggleMark (board.editor.getFirstLineOnScreen() + e.y / tall + 1);
    }

private:
    ScriptBoard& board;
};

/** Lies over the line a run stands still at; the mouse goes through it. */
class ScriptBoard::Band : public juce::Component
{
public:
    Band()      { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics& g) override
    {
        g.fillAll (Theme::accent.withAlpha (0.2f));
        g.setColour (Theme::accent.withAlpha (0.7f));
        g.drawRect (getLocalBounds(), 1);
    }
};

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

    // Stage 15f: the marks beside the line numbers, the line a run stands still at, and the values of its names.
    marksStrip = std::make_unique<Marks> (*this);
    addAndMakeVisible (*marksStrip);
    band = std::make_unique<Band>();
    addChildComponent (*band);
    editor.onScrolled = [this] { placeDebug(); };
    values.setMultiLine (true);
    values.setReadOnly (true);
    values.setScrollbarsShown (true);
    values.setCaretVisible (false);
    values.setFont (Theme::mono (12.5f));
    values.setColour (juce::TextEditor::backgroundColourId, Theme::panel);
    values.setColour (juce::TextEditor::outlineColourId, Theme::line);
    values.setColour (juce::TextEditor::focusedOutlineColourId, Theme::line);
    values.setColour (juce::TextEditor::textColourId, Theme::text);
    addChildComponent (values);
    tryButton.setTooltip ("Runs the script and lists in the console what it would change, note by note. Nothing is changed");
    tryButton.onClick = [this] { run (false, true); };
    stepButton.onClick = [this] { if (standingLine > 0) sendOn (true); else run (false, false, true); };

    for (auto* b : { &newButton, &saveButton, &saveAsButton, &folderButton, &runButton, &newSeedButton, &stopButton, &clearButton, &tryButton, &stepButton })
    {
        quiet (*b);
        addAndMakeVisible (*b);
    }
    newButton.setTooltip ("A new script, with the few lines every script begins with; or a new library: a file of own functions that every script can call");
    newButton.onClick = [this]
    {
        juce::PopupMenu menu;
        menu.addItem (1, "New script");
        menu.addItem (2, "New library (own functions for every script)");
        juce::Component::SafePointer<ScriptBoard> safe (this);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&newButton), [safe] (int chosen)
        {
            if (safe == nullptr) return;
            if (chosen == 1) safe->newScript();
            else if (chosen == 2) safe->newLibrary();
        });
    };
    saveButton.onClick = [this] { save(); };
    saveAsButton.setTooltip ("Saves the script under another name: a copy to change");
    saveAsButton.onClick = [this] { saveAs(); };
    folderButton.setTooltip ("Shows the Scripts folder in the Finder: each script is a plain text file there");
    folderButton.onClick = [this]
    {
        const auto folder = isLibrary ? shelf().librariesFolder() : shelf().getFolder();
        folder.createDirectory();
        folder.revealToUser();
    };
    runButton.onClick = [this] { if (standingLine > 0) sendOn (false); else run (false); };
    newSeedButton.setTooltip ("Takes a new seed and runs the script with it: another throw of the dice each time");
    newSeedButton.onClick = [this] { run (true); };
    stopButton.setTooltip ("Ends the script that runs. Nothing is changed by a script that was stopped");
    stopButton.setEnabled (false);
    stopButton.onClick = [this] { if (helping != nullptr) stopHelper(); if (scriptdesk::desk().stop) scriptdesk::desk().stop(); };
    clearButton.setTooltip ("Empties the console");
    clearButton.onClick = [this] { console.clear(); };

    // Stage 18a: the helper's field and buttons.
    request.setFont (Theme::font (14.0f));
    request.setTooltip ("Say what the script should do, and press Return. The model of the preferences writes it, Maket tries it on a copy of the roll, and a script that runs comes into the editor. "
                        "The roll is not changed before you press Run");
    request.onReturnKey = [this] { askHelper(); };
    request.addKeyListener (this);
    addChildComponent (request);
    changeThis.setColour (juce::ToggleButton::textColourId, Theme::text);
    changeThis.setColour (juce::ToggleButton::tickColourId, Theme::accent);
    changeThis.setTooltip ("On: the helper gets the script in the editor and changes it as you say (\"the same, but in quarter tones\"), or answers a question about it. Off: it writes a new script");
    writeButton.onClick = [this] { if (helping != nullptr) stopHelper(); else askHelper(); };
    modelButton.setTooltip ("The language model that writes; a click lists the models the server has");
    modelButton.onClick = [this] { askForModels(); };
    for (auto* b : std::initializer_list<juce::Button*> { &changeThis, &writeButton, &modelButton }) { quiet (*b); addChildComponent (*b); }
    chatButton.setTooltip ("Copies what a language model has to know to write scripts for Maket (the functions, the Edition commands, the voices of the open snippet and the script in the editor), "
                           "to paste into any assistant with your request under it. The selected notes are not in it");
    chatButton.onClick = [this] { copyForChat(); };
    quiet (chatButton);
    addAndMakeVisible (chatButton);

    // What is said about a run arrives here; what was said before this window was there is shown first.
    auto& desk = scriptdesk::desk();
    desk.console = [this] (const juce::String& text, scriptdesk::Line kind) { say (text, kind); };
    desk.textOf = [this] (const juce::String& wanted, juce::String& source)
    {
        if (wanted.isEmpty() || wanted != name || isLibrary) return false;
        source = document.getAllContent();
        return true;
    };
    desk.running = [this] (bool isRunning)
    {
        running = isRunning;
        if (! running && standingLine > 0) standAt (0, {});        // (the run ended where it stood)
        showButtons();
    };
    desk.stoppedAt = [this] (int line, const std::vector<std::pair<juce::String, juce::String>>& held) { standAt (line, held); };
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
    stopTimer();
    helping.reset();
    auto& desk = scriptdesk::desk();
    desk.console = nullptr;
    desk.textOf = nullptr;
    desk.running = nullptr;
    desk.errorAt = nullptr;
    desk.stoppedAt = nullptr;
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
    libraries.clear();
    for (const auto& one : shelf().libraries()) libraries.add (one.first);
    scriptdesk::desk().saved = saved;
    list.updateContent();
    list.repaint();
    if (wanted.isNotEmpty()) showScript (wanted);
    showName();
    if (onScriptsChanged) onScriptsChanged();
}

void ScriptBoard::showScript (const juce::String& wanted)
{
    if (wanted.isEmpty() || (wanted == name && ! isLibrary) || isChanged() || helping != nullptr) return;
    if (shelf().sourceOf (wanted).isNotEmpty()) load (wanted);
}

// The rows: the saved scripts; the heading EXAMPLES and the examples; the heading LIBRARIES and the libraries.
ScriptBoard::Kind ScriptBoard::kindAt (int row) const
{
    if (row < 0) return heading;
    if (row < saved.size()) return script;
    row -= saved.size();
    if (row == 0) return heading;
    if (row <= examples.size()) return example;
    row -= 1 + examples.size();
    return row >= 1 && row <= libraries.size() ? library : heading;
}

juce::String ScriptBoard::nameAt (int row) const
{
    switch (kindAt (row))
    {
        case script:    return saved[row];
        case example:   return examples[row - saved.size() - 1];
        case library:   return libraries[row - saved.size() - examples.size() - 2];
        case heading:   break;
    }
    return {};
}

int ScriptBoard::getNumRows()
{
    return saved.size() + 1 + examples.size() + 1 + libraries.size();
}

void ScriptBoard::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool)
{
    const auto kind = kindAt (row);
    if (kind == heading)
    {
        g.setColour (Theme::textMuted);
        g.setFont (Theme::font (11.5f, true));
        g.drawText (row == saved.size() ? "EXAMPLES" : "LIBRARIES", 8, 4, width - 12, height - 4, juce::Justification::centredLeft, true);
        return;
    }
    const auto shown = nameAt (row);
    const bool isCurrent = shown == name && (kind == library) == isLibrary && (kind == example ? ! saved.contains (shown) : true);
    if (isCurrent)
    {
        g.setColour (Theme::accent.withAlpha (0.22f));
        g.fillRoundedRectangle (juce::Rectangle<int> (0, 0, width, height).reduced (2, 1).toFloat(), 3.0f);
    }
    g.setColour (isCurrent ? Theme::text : Theme::text.withAlpha (0.85f));
    g.setFont (Theme::font (13.0f, isCurrent));
    g.drawText (kind == example ? shown.fromFirstOccurrenceOf ("Example - ", false, false) : shown, 14, 0, width - 18, height, juce::Justification::centredLeft, true);
}

void ScriptBoard::listBoxItemClicked (int row, const juce::MouseEvent&)
{
    const auto wanted = nameAt (row);
    const bool asLibrary = kindAt (row) == library;
    list.deselectAllRows();
    if (wanted.isEmpty() || (wanted == name && asLibrary == isLibrary && ! isChanged())) return;
    leaveThen ([this, wanted, asLibrary] { load (wanted, asLibrary); });
}

bool ScriptBoard::isBuiltInUnsaved() const
{
    return isLibrary ? (maket::script::Shelf::builtInLibraries().contains (name) && ! shelf().libraryFileOf (name).existsAsFile())
                     : (maket::script::Shelf::isExample (name) && ! shelf().isSaved (name));
}

void ScriptBoard::load (const juce::String& scriptName, bool asLibrary)
{
    name = scriptName;
    isLibrary = asLibrary;
    changeThis.setToggleState (false, juce::dontSendNotification);
    clearMarks();
    document.replaceAllContent (asLibrary ? shelf().librarySourceOf (scriptName) : shelf().sourceOf (scriptName));
    document.clearUndoHistory();
    document.setSavePoint();
    textAsSaved = document.getAllContent();
    editor.moveCaretToTop (false);
    editor.scrollToLine (0);
    list.repaint();
    showName();
    if (asLibrary) return;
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
        isLibrary = false;
        changeThis.setToggleState (false, juce::dontSendNotification);
        clearMarks();
        document.replaceAllContent (maket::script::Shelf::blank());
        document.clearUndoHistory();
        textAsSaved = document.getAllContent();
        list.repaint();
        showName();
        editor.grabKeyboardFocus();
    });
}

void ScriptBoard::newLibrary()
{
    leaveThen ([this]
    {
        name = {};
        isLibrary = true;
        clearMarks();
        document.replaceAllContent (juce::String::fromUTF8 ("// A library: every function written here at the left margin can be called by every script,\n"
                                                              "// once the library is saved. Maket's own functions (help() lists them) can be used inside.\n"
                                                              "\n"
                                                              "// A fifth above, a quarter tone flat: an example to replace.\n"
                                                              "function lowFifth(mc) {\n"
                                                              "  return mc + 650;\n"
                                                              "}\n"));
        document.clearUndoHistory();
        textAsSaved = document.getAllContent();
        list.repaint();
        showName();
        editor.grabKeyboardFocus();
    });
}

void ScriptBoard::leaveThen (std::function<void()> then)
{
    if (helping != nullptr) { say ("The helper is at work: Stop ends it.", scriptdesk::Line::problem); return; }
    if (! isChanged()) { then(); return; }
    const auto shown = name.isNotEmpty() ? "\"" + name + "\"" : isLibrary ? juce::String ("the new library") : juce::String ("the new script");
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
    if (name.isEmpty() || (! isLibrary && isBuiltInUnsaved())) { saveAs (std::move (then)); return; }
    // (The library Maket brings is saved under its own name: the file takes the place of what Maket brings.)
    const auto written = isLibrary ? shelf().writeLibrary (name, document.getAllContent()) : shelf().write (name, document.getAllContent());
    if (written.failed()) { say (written.getErrorMessage(), scriptdesk::Line::problem); return; }
    textAsSaved = document.getAllContent();
    document.setSavePoint();
    if (isLibrary) { say ("Saved as Libraries/" + shelf().libraryFileOf (name).getFileName() + ": its functions are there for every script from now on.", scriptdesk::Line::plain); checkLibrary(); }
    else say ("Saved as " + shelf().fileOf (name).getFileName() + ".", scriptdesk::Line::plain);
    refresh();
    if (then) then();
}

void ScriptBoard::saveAs (std::function<void()> then)
{
    const bool lib = isLibrary;
    auto* w = new juce::AlertWindow (lib ? "Save the library" : "Save the script",
                                     lib ? "Its name is the name of its file in the folder Libraries inside the Scripts folder (" + shelf().librariesFolder().getFullPathName() + "). A library of that name is replaced."
                                         : "Its name is the name of its file in the Scripts folder (" + shelf().getFolder().getFullPathName() + "). A script of that name is replaced.",
                                     juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", name.startsWith ("Example - ") ? name.fromFirstOccurrenceOf ("Example - ", false, false) : name);
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<ScriptBoard> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w, then, lib] (int result)
    {
        if (result != 1 || safe == nullptr) return;
        const auto wanted = maket::script::Shelf::legalName (w->getTextEditorContents ("name"));
        if (wanted.isEmpty()) { safe->say (lib ? "A library needs a name." : "A script needs a name.", scriptdesk::Line::problem); return; }
        const auto written = lib ? safe->shelf().writeLibrary (wanted, safe->document.getAllContent()) : safe->shelf().write (wanted, safe->document.getAllContent());
        if (written.failed()) { safe->say (written.getErrorMessage(), scriptdesk::Line::problem); return; }
        safe->name = wanted;
        safe->textAsSaved = safe->document.getAllContent();
        safe->document.setSavePoint();
        if (lib)
        {
            safe->say ("Saved as Libraries/" + safe->shelf().libraryFileOf (wanted).getFileName() + ": its functions are there for every script from now on.", scriptdesk::Line::plain);
            safe->checkLibrary();
        }
        else
        {
            safe->say ("Saved as " + safe->shelf().fileOf (wanted).getFileName() + ".", scriptdesk::Line::plain);
            if (const auto* command = maket::edition::find (maket::edition::scriptCommand))
            {
                maket::edition::memory().setText (*command, "script", wanted);
                maket::edition::memory().save();
            }
        }
        safe->refresh();
        if (then) then();
    }), true);
    if (auto* field = w->getTextEditor ("name")) { field->grabKeyboardFocus(); field->selectAll(); }
}

void ScriptBoard::checkLibrary()
{
    // The library is read as a script would get it, with nothing after it: an error in it shows now, with its line.
    maket::script::Engine engine;
    maket::script::Run trial;
    trial.source = "return;";
    trial.limitSeconds = 3.0;
    trial.libraries.push_back ({ name.isNotEmpty() ? name : juce::String ("the new library"), document.getAllContent() });
    engine.run (trial);
    if (trial.ok)
    {
        const auto made = maket::script::functionsIn (document.getAllContent());
        say (made.isEmpty() ? juce::String ("The library reads without an error, but no function stands at its left margin: there is nothing in it for a script to call.")
                            : "The library reads without an error. For every script: " + made.joinIntoString (", ") + ".",
             made.isEmpty() ? scriptdesk::Line::problem : scriptdesk::Line::plain);
        return;
    }
    say (trial.error.upToLastOccurrenceOf (" The script was not run.", false, false).replace ("The library \"the new library\"", "The new library"), scriptdesk::Line::problem);
    if (trial.libraryLine > 0 && scriptdesk::desk().errorAt) scriptdesk::desk().errorAt (trial.libraryLine);
}

void ScriptBoard::run (bool withNewSeed, bool tryOnly, bool stepFromStart)
{
    if (running || standingLine > 0 || helping != nullptr) return;
    if (isLibrary) { checkLibrary(); return; }
    scriptdesk::How how;
    how.newSeed = withNewSeed;
    how.tryOnly = tryOnly;
    how.stopLines = markedLines();
    how.stopAtFirst = stepFromStart;
    if (onRun) onRun (name, document.getAllContent(), how);
    repaint (actsOnArea);
}

// --- Stage 15f: marked lines, and a run that stands still ---

std::set<int> ScriptBoard::markedLines() const
{
    std::set<int> lines;
    for (const auto& mark : marks) lines.insert (mark->getLineNumber() + 1);
    return lines;
}

void ScriptBoard::toggleMark (int line)
{
    if (isLibrary || line < 1 || line > document.getNumLines()) return;
    const bool was = debugShown();
    for (size_t i = 0; i < marks.size(); ++i)
        if (marks[i]->getLineNumber() + 1 == line)
        {
            marks.erase (marks.begin() + (std::ptrdiff_t) i);
            if (was != debugShown()) resized();
            placeDebug();
            return;
        }
    // A mark stands on a line on which a statement begins: one set elsewhere goes to the next such line.
    const auto places = maket::script::stoppableLines (document.getAllContent());
    const auto next = std::lower_bound (places.begin(), places.end(), line);
    if (next == places.end()) { say ("No statement begins on line " + juce::String (line) + " or after it: a run cannot stand still there.", scriptdesk::Line::problem); return; }
    if (*next != line) say ("No statement begins on line " + juce::String (line) + ": the mark went to line " + juce::String (*next) + ".", scriptdesk::Line::plain);
    if (markedLines().count (*next) == 0)
    {
        marks.push_back (std::make_unique<juce::CodeDocument::Position> (document, *next - 1, 0));
        marks.back()->setPositionMaintained (true);
    }
    if (was != debugShown()) resized();
    placeDebug();
}

void ScriptBoard::clearMarks()
{
    if (marks.empty()) return;
    marks.clear();
    resized();
    placeDebug();
}

void ScriptBoard::placeDebug()
{
    if (marksStrip == nullptr || band == nullptr) return;
    const int tall = editor.getLineHeight();
    marksStrip->setBounds (editor.getX(), editor.getY(), 35, juce::jmax (0, editor.getHeight() - 14));
    marksStrip->setVisible (! isLibrary);
    marksStrip->repaint();
    const int row = standingLine - 1 - editor.getFirstLineOnScreen();
    const bool shows = standingLine > 0 && tall > 0 && row >= 0 && (row + 1) * tall <= editor.getHeight() - 10;
    band->setVisible (shows);
    if (shows) band->setBounds (editor.getX() + 35, editor.getY() + row * tall, juce::jmax (0, editor.getWidth() - 35 - 16), tall);
}

void ScriptBoard::standAt (int line, const std::vector<std::pair<juce::String, juce::String>>& held)
{
    const bool was = debugShown();
    standingLine = line >= 1 && line <= document.getNumLines() ? line : 0;
    editor.setReadOnly (standingLine > 0);         // (the run was begun on the text as it stood)
    if (standingLine > 0)
    {
        // The line is brought into view, with some lines around it.
        const int first = editor.getFirstLineOnScreen(), shown = editor.getNumLinesOnScreen();
        if (standingLine - 1 < first + 1 || standingLine - 1 > first + shown - 3) editor.scrollToLine (juce::jmax (0, standingLine - 1 - shown / 3));
        juce::String text;
        int widest = 0;
        for (const auto& one : held) widest = juce::jmax (widest, one.first.length());
        for (const auto& one : held) text << one.first.paddedRight (' ', juce::jmin (widest, 14)) << " = " << one.second << "\n";
        values.setText (held.empty() ? juce::String ("None of the script's names has a value here yet.") : text, false);
        say ("Stands still at line " + juce::String (standingLine) + ".", scriptdesk::Line::heading);
    }
    else values.clear();
    if (was != debugShown()) resized();
    placeDebug();
    showButtons();
    repaint();
}

void ScriptBoard::sendOn (bool step)
{
    if (standingLine <= 0) return;
    const auto goOn = scriptdesk::desk().goOn;
    standAt (0, {});
    if (goOn) goOn (step);
}

void ScriptBoard::showButtons()
{
    const bool stands = standingLine > 0, helped = helping != nullptr;
    // (Stage 9f.2: a library is not run: it is checked.)
    runButton.setButtonText (isLibrary ? "Check" : stands ? "Continue" : "Run");
    runButton.setTooltip (isLibrary ? "Reads the library as a script would get it and tells what is wrong with it, if anything. A library is not run itself: its functions are there for every script once it is saved"
                          : stands ? juce::String::fromUTF8 ("Sends the run on to the next marked line, or to its end  (\xe2\x8c\x98Return)")
                                   : juce::String::fromUTF8 ("Runs the script on the selected notes  (\xe2\x8c\x98Return). With lines marked, the run stands still at each of them"));
    runButton.setEnabled (stands || (! running && ! helped));
    stepButton.setTooltip (stands ? juce::String::fromUTF8 ("Sends the run one line on: to the next line on which a statement begins, also inside a function that is called  (\xe2\x8c\xa5\xe2\x8c\x98Return)")
                                  : juce::String::fromUTF8 ("Begins a run that stands still at its first line; Step then goes on line by line  (\xe2\x8c\xa5\xe2\x8c\x98Return)"));
    stepButton.setEnabled (! isLibrary && (stands || (! running && ! helped)));
    tryButton.setEnabled (! isLibrary && ! running && ! stands && ! helped);
    newSeedButton.setEnabled (! isLibrary && ! running && ! stands && ! helped);
    stopButton.setEnabled (running || stands || helped);
    // Stage 18a.
    writeButton.setButtonText (helped ? "Stop" : "Write");
    writeButton.setTooltip (helped ? "Ends the helper. Nothing is changed" : "The helper writes the script that is described here  (Return)");
    writeButton.setEnabled (helped || (! running && ! stands));
    modelButton.setEnabled (! helped);
    changeThis.setEnabled (! helped && ! isLibrary);
    request.setReadOnly (helped);
    if (! stands) editor.setReadOnly (helped);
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
    saveButton.setEnabled (isChanged() || name.isEmpty() || isBuiltInUnsaved());
    saveButton.setTooltip (isChanged() ? "The text was changed since it was saved (the dot before its name)" : juce::String());
    showButtons();
    if (marksStrip != nullptr) marksStrip->repaint();      // (the marks go along with their lines)
    saveAsButton.setTooltip (isLibrary ? "Saves the library under another name" : "Saves the script under another name: a copy to change");
    folderButton.setTooltip (isLibrary ? "Shows the folder Libraries in the Finder: each library is a plain text file there"
                                       : "Shows the Scripts folder in the Finder: each script is a plain text file there");
    repaint (nameArea);
}

bool ScriptBoard::keyPressed (const juce::KeyPress& key, juce::Component*)
{
    const auto mods = key.getModifiers();
    if (! mods.isCommandDown()) return false;
    if (key.isKeyCode (juce::KeyPress::returnKey))
    {
        // Stage 15f: with a run standing still, Return sends it on (with alt: one line); alt begins a run that stands still at its first line.
        if (standingLine > 0) sendOn (mods.isAltDown());
        else if (mods.isAltDown()) run (false, false, true);
        else run (mods.isShiftDown());
        return true;
    }
    if (key.isKeyCode ('B') || key.isKeyCode ('b')) { toggleMark (editor.getCaretPos().getLineNumber() + 1); return true; }
    if (key.isKeyCode ('S') || key.isKeyCode ('s')) { if (mods.isShiftDown()) saveAs(); else if (saveButton.isEnabled()) save(); return true; }
    if (key.isKeyCode ('.') && helping != nullptr) { stopHelper(); return true; }
    if (key.isKeyCode ('.')) { if (scriptdesk::desk().stop) scriptdesk::desk().stop(); return true; }
    return false;
}

void ScriptBoard::visibilityChanged()
{
    if (isShowing()) { lookAtHelper(); refresh(); }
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
    stepButton.setBounds (top.removeFromRight (50));
    top.removeFromRight (6);
    runButton.setBounds (top.removeFromRight (76));
    top.removeFromRight (6);
    tryButton.setBounds (top.removeFromRight (46));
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
    auto lowest = bottom.removeFromBottom (30).reduced (6, 3);
    chatButton.setBounds (lowest.removeFromRight (124));
    lowest.removeFromRight (6);
    expression.setBounds (lowest);
    if (helperShown)
    {
        auto row = area.removeFromBottom (36).reduced (6, 5);
        modelButton.setBounds (row.removeFromRight (juce::jlimit (90, 180, row.getWidth() / 5)));
        row.removeFromRight (6);
        writeButton.setBounds (row.removeFromRight (60));
        row.removeFromRight (6);
        changeThis.setBounds (row.removeFromRight (152));
        row.removeFromRight (6);
        request.setBounds (row);
    }
    // Stage 15f: with lines marked or a run standing still, the values of the script's names beside the console.
    values.setVisible (debugShown());
    valuesHeadArea = {};
    if (debugShown())
    {
        auto right = bottom.removeFromRight (juce::jlimit (200, 420, bottom.getWidth() * 2 / 5));
        valuesHeadArea = right.removeFromTop (0).withY (consoleHeadArea.getY()).withHeight (consoleHeadArea.getHeight());
        values.setBounds (right.withTrimmedRight (6));
        clearButton.setBounds (clearButton.getBounds().withX (right.getX() - 66));
        actsOnArea = actsOnArea.withRight (right.getX() - 70);
    }
    console.setBounds (bottom.reduced (6, 0));
    editor.setBounds (area);
    placeDebug();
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
    const bool unsavedExample = ! isLibrary && isBuiltInUnsaved();
    const auto shown = isLibrary ? (name.isEmpty() ? juce::String ("New library") : name + (isBuiltInUnsaved() ? " (a library Maket brings)" : " (a library)"))
                     : name.isEmpty() ? juce::String ("New script") : unsavedExample ? name.fromFirstOccurrenceOf ("Example - ", false, false) + " (an example)" : name;
    // (A dot before the name: the editor holds changes that are not saved.)
    g.drawText ((isChanged() ? juce::String::fromUTF8 ("\xe2\x80\xa2 ") : juce::String()) + shown, nameArea, juce::Justification::centredLeft, true);

    g.setFont (Theme::font (12.0f, true));
    g.setColour (Theme::textMuted);
    g.drawText ("CONSOLE", consoleHeadArea.withTrimmedLeft (10), juce::Justification::centredLeft, true);
    g.setFont (Theme::font (12.0f));
    g.drawText (standingLine > 0 ? "The run stands still at line " + juce::String (standingLine)
                                 : helping != nullptr ? "The helper: " + helperSays
                                 : running ? juce::String::fromUTF8 ("A script runs\xe2\x80\xa6") : (actsOn ? actsOn() : juce::String()), actsOnArea, juce::Justification::centredLeft, true);
    if (! valuesHeadArea.isEmpty())
    {
        g.setFont (Theme::font (12.0f, true));
        g.drawText (standingLine > 0 ? "NAMES AT LINE " + juce::String (standingLine) : juce::String ("NAMES (when a run stands still at a marked line)"),
                    valuesHeadArea.withTrimmedLeft (2), juce::Justification::centredLeft, true);
    }
}

// --- Stage 18a: the helper ---------------------------------------------------------------------

/** The helper on its own thread, or the question which models the server has. */
struct ScriptBoard::Helping : public juce::Thread
{
    Helping (const HelperSetup& setup) : juce::Thread ("Maket helper", 4 * 1024 * 1024), model (setup.address, setup.model, setup.key), helper (model)
    {
        helper.onTold = [this] (const maket::helper::Told& one)
        {
            const juce::ScopedLock lock (toldLock);
            if (one.kind == maket::helper::Told::waiting) now = one.text;
            else fresh.add (one.text);
        };
    }
    ~Helping() override         { stop(); stopThread (6000); }

    void stop()                 { stopAsked = true; helper.stop(); }
    void run() override
    {
        if (forModels) names = model.models (stopAsked, 8.0, trouble);
        else result = helper.run (ground, wanted);
    }

    maket::helper::ServerModel model;
    maket::helper::Helper helper;
    maket::helper::Ground ground;
    maket::helper::Request wanted;
    maket::helper::Result result;
    bool change = false;                // the script in the editor is to be changed
    bool forModels = false;
    juce::StringArray names;
    juce::String trouble;
    std::atomic<bool> stopAsked { false };
    juce::CriticalSection toldLock;
    juce::StringArray fresh;            // lines for the console that were not shown yet
    juce::String now;                   // what it is doing
};

void ScriptBoard::lookAtHelper()
{
    const auto setup = helperSetup ? helperSetup() : HelperSetup();
    const bool shown = setup.address.isSet();
    modelButton.setButtonText (setup.model.isNotEmpty() ? setup.model.fromLastOccurrenceOf ("/", false, false) : juce::String ("First model"));
    request.setTextToShowWhenEmpty (juce::String::fromUTF8 ("Describe what the script should do\xe2\x80\xa6"), Theme::textMuted);
    if (shown == helperShown) return;
    helperShown = shown;
    for (auto* c : std::initializer_list<juce::Component*> { &request, &changeThis, &writeButton, &modelButton }) c->setVisible (shown);
    resized();
}

void ScriptBoard::askHelper()
{
    if (helping != nullptr || running || standingLine > 0) return;
    const auto words = request.getText().trim();
    if (words.isEmpty()) { say ("Say in the field what the script should do.", scriptdesk::Line::problem); return; }
    if (changeThis.getToggleState() && ! isLibrary) { startHelper (words, true); return; }
    // (A new script takes the place of the text in the editor: what is not saved there is asked about first.)
    leaveThen ([this, words] { startHelper (words, false); });
}

void ScriptBoard::startHelper (const juce::String& words, bool change)
{
    const auto setup = helperSetup ? helperSetup() : HelperSetup();
    if (helping != nullptr || ! setup.address.isSet()) return;
    auto job = std::make_unique<Helping> (setup);
    if (! helperGround || ! helperGround (job->ground)) { say ("Open a snippet first: the helper tries its scripts on a copy of the snippet in front.", scriptdesk::Line::problem); return; }
    job->wanted.words = words;
    job->wanted.tries = setup.tries;
    job->wanted.seconds = setup.seconds;
    job->change = change;
    if (change) job->wanted.script = document.getAllContent();
    say ("Asked: " + words, scriptdesk::Line::heading);
    helping = std::move (job);
    helperSays = "begins";
    helping->startThread();
    showButtons();
    startTimer (80);
}

void ScriptBoard::askForModels()
{
    const auto setup = helperSetup ? helperSetup() : HelperSetup();
    if (helping != nullptr || ! setup.address.isSet()) return;
    helping = std::make_unique<Helping> (setup);
    helping->forModels = true;
    helperSays = "asks the server for its models";
    helping->startThread();
    showButtons();
    startTimer (80);
}

void ScriptBoard::stopHelper()
{
    if (helping == nullptr) return;
    helperSays = "stops";
    helping->stop();
    repaint (actsOnArea);
}

void ScriptBoard::timerCallback()
{
    if (helping == nullptr) { stopTimer(); return; }
    // (Looked at before the lines are taken, so that none of them is missed at the end.)
    const bool ended = ! helping->isThreadRunning();
    juce::StringArray lines;
    juce::String now;
    {
        const juce::ScopedLock lock (helping->toldLock);
        lines.swapWith (helping->fresh);
        now = helping->now;
    }
    for (const auto& line : lines) say (line, scriptdesk::Line::plain);
    if (now.isNotEmpty() && now != helperSays && ! helping->stopAsked) { helperSays = now; repaint (actsOnArea); }
    if (ended) helperDone();
}

void ScriptBoard::helperDone()
{
    using Line = scriptdesk::Line;
    stopTimer();
    helping->waitForThreadToExit (-1);
    const auto job = std::move (helping);
    helperSays.clear();
    showButtons();
    repaint (actsOnArea);

    if (job->forModels)
    {
        if (job->stopAsked) return;
        if (job->names.isEmpty()) { say (job->trouble, Line::problem); return; }
        juce::PopupMenu menu;
        const auto chosen = helperSetup ? helperSetup().model : juce::String();
        for (int i = 0; i < job->names.size(); ++i) menu.addItem (i + 1, job->names[i], true, job->names[i] == chosen);
        juce::Component::SafePointer<ScriptBoard> safe (this);
        const auto names = job->names;
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&modelButton), [safe, names] (int picked)
        {
            if (safe == nullptr || picked < 1 || picked > names.size() || ! safe->onModelChosen) return;
            const auto done = safe->onModelChosen (names[picked - 1]);
            if (done.failed()) safe->say (done.getErrorMessage(), Line::problem);
            safe->lookAtHelper();
        });
        return;
    }

    const auto& result = job->result;
    const auto took = " (" + juce::String (juce::roundToInt (result.seconds)) + " s)";
    if (result.remark.isNotEmpty()) say (result.remark, Line::problem);
    if (result.stopped) { say ("The helper was stopped. Nothing was changed.", Line::plain); return; }
    if (result.words.isNotEmpty()) { say (result.words + took, Line::posted); request.selectAll(); return; }
    if (! result.ok)
    {
        say ("The helper wrote no script. " + result.problem + took, Line::problem);
        // (What it had last is shown, not put in the editor: it does not run.)
        if (! result.attempts.empty() && result.attempts.back().script.isNotEmpty()) say ("Its last try, which does not run:\n" + result.attempts.back().script, Line::heading);
        return;
    }
    if (! job->change)
    {
        name = {};
        isLibrary = false;
        list.repaint();
    }
    clearMarks();
    document.newTransaction();
    document.replaceAllContent (result.script);
    document.newTransaction();
    if (! job->change) { document.clearUndoHistory(); textAsSaved = maket::script::Shelf::blank(); }
    editor.moveCaretToTop (false);
    editor.scrollToLine (0);
    changeThis.setToggleState (true, juce::dontSendNotification);
    request.selectAll();
    showName();
    say ("On a copy: " + result.outcome + (result.attempts.size() > 1 ? ", at try " + juce::String ((int) result.attempts.size()) : juce::String()) + took
         + ". The script is in the editor and nothing is applied yet: read it, then Run.", Line::value);
}

void ScriptBoard::copyForChat()
{
    maket::helper::Ground ground;
    const bool open = helperGround && helperGround (ground);
    const auto text = document.getAllContent();
    const bool holds = ! isLibrary && text.trim() != maket::script::Shelf::blank().trim();
    const auto copied = maket::helper::textForChat (open ? &ground : nullptr, holds ? text : juce::String());
    juce::SystemClipboard::copyTextToClipboard (copied);
    say ("Copied for a chat: paste it into any assistant and write your request under it. It holds what a script can call" + juce::String (open ? ", the voices of the open snippet" : "")
         + (holds ? ", the script in the editor" : "") + "; the notes are not in it.", scriptdesk::Line::plain);
}

// --- The window -------------------------------------------------------------------------------

ScriptWindow::ScriptWindow()
    : juce::DocumentWindow ("Scripts", Theme::panel, juce::DocumentWindow::closeButton | juce::DocumentWindow::minimiseButton, true)
{
    setUsingNativeTitleBar (true);
    setContentNonOwned (&board, false);
    setResizable (true, true);
    setResizeLimits (800, 420, 4000, 3000);       // (stage 15f: two more buttons in the row)
    centreWithSize (1020, 680);
}
