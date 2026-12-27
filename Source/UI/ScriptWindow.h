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
//
// Stage 15f, the debugger. A click beside a line number marks the line (a
// dot; Cmd-B marks the line of the caret): a run started from this window
// stands still there, the line is shown, and the values of the script's
// names are listed beside the console. Run is then "Continue" (to the next
// marked line), Step goes one line on (Alt-Cmd-Return), Stop ends the run.
// Step with no run going begins one that stands still at its first line.
// Try runs the script and lists what it would change, and changes nothing.
//
// Stage 18a, the helper. With a model server set in the preferences, a field
// stands under the editor: what is asked there is written by a language model
// (Model/Helper), tried on a copy of the roll, and put in the editor when it
// ran. It is never applied: Run stays with the composer. "Copy for a chat"
// copies what the helper would be told, for any other assistant.

#pragma once

#include <JuceHeader.h>
#include <functional>

#include "../Model/Script.h"
#include "../Model/Helper.h"
#include "ScriptDesk.h"

class ScriptBoard : public juce::Component,
                    private juce::ListBoxModel,
                    private juce::KeyListener,
                    private juce::CodeDocument::Listener,
                    private juce::Timer
{
public:
    ScriptBoard();
    ~ScriptBoard() override;

    /** Where the saved scripts are (asked each time, so that a change of the preferences is followed). */
    std::function<juce::File()> scriptsFolder;
    /** Run was pressed: the script's name ("" for one that was never saved), its text as it stands in the editor, and
        how it is to be run (stage 15f: tried only, with the marked lines to stop at). */
    std::function<void (const juce::String& name, const juce::String& source, const scriptdesk::How&)> onRun;
    /** One expression to answer. */
    std::function<void (const juce::String& expression)> onExpression;
    /** A script was saved, or the list read again: whoever lists the scripts shows them anew. */
    std::function<void()> onScriptsChanged;
    /** What is selected in the snippet in front, in a few words (shown beside Run). */
    std::function<juce::String()> actsOn;

    // Stage 18a: the helper as the preferences set it, what it works on (false: no snippet is open), and a model
    // picked from the server's list.
    struct HelperSetup
    {
        maket::helper::Address address;
        juce::String model, key;
        int tries = 3;
        double seconds = 180.0;
    };
    std::function<HelperSetup()> helperSetup;
    std::function<bool (maket::helper::Ground&)> helperGround;
    std::function<juce::Result (const juce::String& model)> onModelChosen;
    /** The preferences may have changed: the helper's field is shown or put away. */
    void lookAtHelper();

    /** Reads the folder again; with `name` given that script is shown (the one of the Edition panel, at first). */
    void refresh (const juce::String& name = {});
    /** The script the Edition panel names is shown, unless the editor holds something unsaved. */
    void showScript (const juce::String& name);
    juce::String currentName() const        { return name; }

    // What the menu's keys do while this window has them (see MainComponent::perform).
    void editCut()          { if (auto* f = fieldWithKeys()) f->cut(); else editor.cutToClipboard(); }
    void editCopy()         { if (auto* f = fieldWithKeys()) f->copy(); else if (console.hasKeyboardFocus (false)) console.copy(); else editor.copyToClipboard(); }
    void editPaste()        { if (auto* f = fieldWithKeys()) f->paste(); else editor.pasteFromClipboard(); }
    void editUndo()         { if (helping == nullptr) editor.undo(); }
    void editRedo()         { if (helping == nullptr) editor.redo(); }
    void editSelectAll()    { if (auto* f = fieldWithKeys()) f->selectAll(); else if (console.hasKeyboardFocus (false)) console.selectAll(); else editor.selectAll(); }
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
    /** The field of one line that has the keys: the expression, or what is asked of the helper. */
    juce::TextEditor* fieldWithKeys()       { return expression.hasKeyboardFocus (true) ? &expression : request.hasKeyboardFocus (true) ? &request : nullptr; }
    void load (const juce::String& scriptName, bool asLibrary = false);
    /** Stage 9f.2: reads the library in the editor as a script would get it, and says what is wrong with it, if anything. */
    void checkLibrary();
    bool isBuiltInUnsaved() const;
    /** Before the editor's text is replaced: with something unsaved in it, asks first. */
    void leaveThen (std::function<void()> then);
    void save (std::function<void()> then = {});
    void saveAs (std::function<void()> then = {});
    void run (bool withNewSeed, bool tryOnly = false, bool stepFromStart = false);
    void showName();

    // Stage 15f: the marked lines, and a run that stands still.
    class Marks;
    class Band;
    /** The editor, which tells when it was scrolled (the marks and the shown line go along). */
    struct Editor : public juce::CodeEditorComponent
    {
        using juce::CodeEditorComponent::CodeEditorComponent;
        void editorViewportPositionChanged() override       { juce::CodeEditorComponent::editorViewportPositionChanged(); if (onScrolled) onScrolled(); }
        std::function<void()> onScrolled;
    };
    std::set<int> markedLines() const;
    void toggleMark (int line);
    void clearMarks();
    void placeDebug();
    void standAt (int line, const std::vector<std::pair<juce::String, juce::String>>& values);
    void sendOn (bool step);
    void showButtons();
    bool debugShown() const             { return standingLine > 0 || ! marks.empty(); }
    void say (const juce::String& text, scriptdesk::Line kind);

    // Stage 18a: the helper at work, on a thread of its own.
    struct Helping;
    void askHelper();
    void startHelper (const juce::String& words, bool change);
    void askForModels();
    void stopHelper();
    void helperDone();
    void timerCallback() override;
    void copyForChat();

    juce::StringArray saved, examples, libraries;
    bool isLibrary = false;         // stage 9f.2: the editor holds a file of own functions
    juce::String name;              // "" for a script that was never saved
    juce::String textAsSaved;       // what the editor held when it was loaded or saved

    juce::ListBox list;
    juce::CodeDocument document;
    std::unique_ptr<juce::CodeTokeniser> tokeniser;
    Editor editor;
    juce::TextEditor console, expression, values;
    std::vector<std::unique_ptr<juce::CodeDocument::Position>> marks;      // one for every marked line; each stays with its line while the text is edited
    int standingLine = 0;               // the line a run stands still at; 0: none does
    std::unique_ptr<Marks> marksStrip;
    std::unique_ptr<Band> band;
    juce::Rectangle<int> valuesHeadArea;
    juce::TextButton tryButton { "Try" }, stepButton { "Step" };
    juce::TextButton newButton { "New" }, saveButton { "Save" }, saveAsButton { juce::String::fromUTF8 ("Save as\xe2\x80\xa6") }, folderButton { "Show folder" },
                     runButton { "Run" }, newSeedButton { "Run with new seed" }, stopButton { "Stop" }, clearButton { "Clear" };
    juce::Rectangle<int> nameArea, listHeadArea, consoleHeadArea, actsOnArea;
    bool running = false;

    std::unique_ptr<Helping> helping;
    juce::String helperSays;            // what it is doing at the moment
    bool helperShown = false;
    juce::TextEditor request;
    juce::ToggleButton changeThis { "Change this script" };
    juce::TextButton writeButton { "Write" }, modelButton { "Model" }, chatButton { "Copy for a chat" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ScriptBoard)
};

class ScriptWindow : public juce::DocumentWindow
{
public:
    ScriptWindow();
    void closeButtonPressed() override      { setVisible (false); }
    /** (What is selected in the roll may have changed while the roll's window was in front.) */
    void activeWindowStatusChanged() override       { juce::DocumentWindow::activeWindowStatusChanged(); board.lookAtHelper(); board.repaint(); }
    ScriptBoard board;

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ScriptWindow)
};
