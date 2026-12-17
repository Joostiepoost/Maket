// ScriptWindow.h — stage 9f.1: the window in which the scripts of the Edition
// command "Run a Script" are written, tried and saved.
//
// Left the scripts: those saved in the Scripts folder (plain text files
// `name.js`), then the examples Maket brings, then (stage 9f.2) the libraries:
// files of own functions in `Scripts/Libraries`, which every script can call,
// and the one Maket brings. In the middle the editor, with
// line numbers and colours. Under it the console: what a script posts, what
// was changed, and an error with its line; and a line that takes one
// expression and answers it.
//
// The window knows nothing of the roll. "Run" hands the text to whoever
// listens (the main component gives it to the snippet in front); what comes
// of it arrives through the desk (ScriptDesk.h).
//
// Keys in the window: Cmd-Return runs, Shift-Cmd-Return runs with a new
// seed, Cmd-S saves, Cmd-. stops.

#pragma once

#include <JuceHeader.h>
#include <functional>

#include "../Model/Script.h"
#include "ScriptDesk.h"

class ScriptBoard : public juce::Component,
                    private juce::ListBoxModel,
                    private juce::KeyListener,
                    private juce::CodeDocument::Listener
{
public:
    ScriptBoard();
    ~ScriptBoard() override;

    /** Where the saved scripts are (asked each time, so that a change of the preferences is followed). */
    std::function<juce::File()> scriptsFolder;
    /** Run was pressed: the script's name ("" for one that was never saved) and its text as it stands in the editor. */
    std::function<void (const juce::String& name, const juce::String& source, bool withNewSeed)> onRun;
    /** One expression to answer. */
    std::function<void (const juce::String& expression)> onExpression;
    /** A script was saved, or the list read again: whoever lists the scripts shows them anew. */
    std::function<void()> onScriptsChanged;
    /** What is selected in the snippet in front, in a few words (shown beside Run). */
    std::function<juce::String()> actsOn;

    /** Reads the folder again; with `name` given that script is shown (the one of the Edition panel, at first). */
    void refresh (const juce::String& name = {});
    /** The script the Edition panel names is shown, unless the editor holds something unsaved. */
    void showScript (const juce::String& name);
    juce::String currentName() const        { return name; }

    // What the menu's keys do while this window has them (see MainComponent::perform).
    void editCut()          { if (expressionHasKeys()) expression.cut(); else editor.cutToClipboard(); }
    void editCopy()         { if (expressionHasKeys()) expression.copy(); else if (console.hasKeyboardFocus (false)) console.copy(); else editor.copyToClipboard(); }
    void editPaste()        { if (expressionHasKeys()) expression.paste(); else editor.pasteFromClipboard(); }
    void editUndo()         { editor.undo(); }
    void editRedo()         { editor.redo(); }
    void editSelectAll()    { if (expressionHasKeys()) expression.selectAll(); else if (console.hasKeyboardFocus (false)) console.selectAll(); else editor.selectAll(); }
    void newScript();
    /** Stage 9f.2: a new file of own functions. */
    void newLibrary();

    void paint (juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override;

private:
    // The list.
    int getNumRows() override;
    void paintListBoxItem (int row, juce::Graphics&, int width, int height, bool selected) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    juce::String nameAt (int row) const;
    enum Kind { heading, script, example, library };
    Kind kindAt (int row) const;

    bool keyPressed (const juce::KeyPress&, juce::Component*) override;
    using juce::Component::keyPressed;
    void codeDocumentTextInserted (const juce::String&, int) override      { showName(); }
    void codeDocumentTextDeleted (int, int) override                       { showName(); }

    maket::script::Shelf shelf() const;
    bool isChanged() const;
    bool expressionHasKeys() const          { return expression.hasKeyboardFocus (true); }
    void load (const juce::String& scriptName, bool asLibrary = false);
    /** Stage 9f.2: reads the library in the editor as a script would get it, and says what is wrong with it, if anything. */
    void checkLibrary();
    bool isBuiltInUnsaved() const;
    /** Before the editor's text is replaced: with something unsaved in it, asks first. */
    void leaveThen (std::function<void()> then);
    void save (std::function<void()> then = {});
    void saveAs (std::function<void()> then = {});
    void run (bool withNewSeed);
    void showName();
    void say (const juce::String& text, scriptdesk::Line kind);

    juce::StringArray saved, examples, libraries;
    bool isLibrary = false;         // stage 9f.2: the editor holds a file of own functions
    juce::String name;              // "" for a script that was never saved
    juce::String textAsSaved;       // what the editor held when it was loaded or saved

    juce::ListBox list;
    juce::CodeDocument document;
    std::unique_ptr<juce::CodeTokeniser> tokeniser;
    juce::CodeEditorComponent editor;
    juce::TextEditor console, expression;
    juce::TextButton newButton { "New" }, saveButton { "Save" }, saveAsButton { juce::String::fromUTF8 ("Save as\xe2\x80\xa6") }, folderButton { "Show folder" },
                     runButton { "Run" }, newSeedButton { "Run with new seed" }, stopButton { "Stop" }, clearButton { "Clear" };
    juce::Rectangle<int> nameArea, listHeadArea, consoleHeadArea, actsOnArea;
    bool running = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ScriptBoard)
};

class ScriptWindow : public juce::DocumentWindow
{
public:
    ScriptWindow();
    void closeButtonPressed() override      { setVisible (false); }
    /** (What is selected in the roll may have changed while the roll's window was in front.) */
    void activeWindowStatusChanged() override       { juce::DocumentWindow::activeWindowStatusChanged(); board.repaint(); }
    ScriptBoard board;

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ScriptWindow)
};
