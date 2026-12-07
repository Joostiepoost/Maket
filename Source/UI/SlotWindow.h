// SlotWindow.h — stage 4e.3: the window of one slot of one note, beside that
// note in a roll (bach's slot window).
//
// It shows what the note holds in the slot. A text or a message is typed in
// place: the window opens with the text selected, Enter takes over what was
// typed, Esc leaves it as it was. Shift-Tab and Shift-Alt-Tab go to the next
// and the previous slot. A double click on the header opens the content as
// text in a larger editor; with the command key it empties the slot. The
// corner is dragged to change the window's size, which is remembered per slot.
//
// For slot 1 of a conTimbre voice the window offers the program names seen in
// the project; it only suggests, any text can be typed.
//
// Stage 4e.4: a curve (bach's function) is drawn and edited in the window
// itself (CurveGraph). Such a window lies under its note and is as wide as
// the note is long, so that a point stands under the moment it belongs to.

#pragma once

#include <JuceHeader.h>
#include <functional>
#include <map>

#include "CurveGraph.h"

class SlotWindow : public juce::Component
{
public:
    struct Content
    {
        int number = 0;
        juce::String label;         // what the voice's engine calls the slot
        juce::String kind;          // text, llll, function ...
        juce::String key;           // its hot key as shown, or empty
        juce::String ofNote;        // "C5, Flute"
        juce::String text;          // what the note holds, as text
        bool typed = false;         // a text or a message: edited in place
        juce::StringArray names;    // suggestions (program names); empty for none
        juce::String remark;        // a line under the content, for a kind that is not edited here yet
        bool curve = false;         // stage 4e.4: a function, edited with the mouse
        CurveGraph::Content graph;  // its points and how they are shown
    };

    SlotWindow();
    ~SlotWindow() override;

    /** Where the sizes of the windows are kept between sessions. */
    void setSizesFile (const juce::File&);
    void setBindings (const maket::Bindings* b)     { graph.setBindings (b); }
    /** Where the note of the window begins and ends across, in the parent's measure: the window of a curve lies
        under that stretch. Given before `open` and `follow`. */
    void setSpan (int left, int right)              { spanLeft = left; spanRight = right; }

    /** Shows the slot beside `anchor` (a point of the parent: the notehead), kept inside `within`. With `typing`
        a typed slot opens with its text selected in the editor. */
    void open (const Content&, juce::Point<int> anchor, juce::Rectangle<int> within, bool typing);
    /** Moves the window with its note (the view was scrolled or zoomed). */
    void follow (juce::Point<int> anchor, juce::Rectangle<int> within);
    void close();
    bool isOpen() const                 { return isVisible(); }
    bool isTyping() const               { return editor.isVisible(); }
    int slotNumber() const              { return content.number; }
    /** What stands in the editor now (the content when nothing is being typed). */
    juce::String typedText() const      { return editor.isVisible() ? editor.getText() : content.text; }
    /** Begins typing (bach's double click in the window). */
    void beginTyping();
    /** A word under the window: why the text was not taken over. */
    void setProblem (const juce::String&);

    // Stage 4e.4: the curve in the window.
    bool showsCurve() const                         { return isVisible() && content.curve; }
    bool hasChosenPoints() const                    { return showsCurve() && graph.hasChosen(); }
    bool deleteChosenPoints()                       { return showsCurve() && graph.deleteChosen(); }
    const CurveGraph::Content& curve() const        { return graph.shown(); }
    void setCurvePoints (const std::vector<maket::curves::Point>& points)   { graph.setPoints (points); }
    /** The points after a gesture in the window, and what it was; answers whether the roll took them. */
    std::function<bool (const std::vector<maket::curves::Point>&, const juce::String& what)> onCurveChanged;
    /** A click with the right button on a point. */
    std::function<void (int index)> onPointValuesWanted;

    // Stage 4e.5: for copying and pasting.
    const std::vector<int>& chosenCurvePoints() const   { return graph.chosenPoints(); }
    bool curveMouseAcross (double& x) const             { return showsCurve() && graph.mouseAcross (x); }
    /** The copy key in the field while no text is selected there: the slot itself is to be copied. */
    std::function<void()> onCopyWanted;

    /** Enter: the typed text; `toAll` with the alt key, for every selected note. */
    std::function<void (const juce::String& text, bool toAll)> onEnter;
    /** Shift-Tab (1) and Shift-Alt-Tab (-1), with what was typed. */
    std::function<void (int step, const juce::String& text, bool wasTyping)> onStep;
    /** A double click on the header; with the command key. */
    std::function<void()> onEditorWanted, onEraseWanted;
    /** Esc, or the window was closed. */
    std::function<void()> onClosed;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    class Field;
    juce::Rectangle<int> headerArea() const     { return getLocalBounds().removeFromTop (22); }
    juce::Rectangle<int> bodyArea() const;
    juce::Rectangle<int> namesArea() const;
    juce::StringArray matching() const;
    void place (juce::Point<int> anchor, juce::Rectangle<int> within);
    void typed();
    void take (const juce::String& text, bool toAll);
    void readSizes();
    void writeSizes() const;

    Content content;
    std::unique_ptr<Field> field;       // the text field (its keys come to the window first)
    juce::TextEditor& editor;           // the same field, as a text editor
    CurveGraph graph;                   // stage 4e.4: a curve's points
    int spanLeft = 0, spanRight = 0;
    juce::ResizableCornerComponent corner;
    juce::ComponentBoundsConstrainer limits;
    juce::String problem;
    int chosenName = -1;                // the suggestion the arrows are on, -1 for none
    int namesShown = 0;
    bool hintShown = false;             // "not seen before": typed, and not among the names
    int extraHeight() const             { const int rows = namesShown + (hintShown || problem.isNotEmpty() ? 1 : 0); return rows > 0 ? rows * 18 + 4 : 0; }
    void countNames();
    juce::Point<int> anchorNow;
    juce::Rectangle<int> withinNow;
    bool placing = false;

    juce::File sizesFile;
    std::map<int, juce::Point<int>> sizes;      // per slot number: width and height of the window without its suggestions
};
