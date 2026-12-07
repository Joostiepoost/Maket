// CurveGraph.h — stage 4e.4: the curve of a function slot, drawn and edited
// with the mouse inside the slot window (bach's slot window of a function).
//
// A click adds a point; a point is dragged, alone or with the other selected
// ones; a segment is dragged up and down, or bent; a double click places a
// point between its neighbours; a rectangle selects. Which added key does
// what is read from Keys and mouse. The heights are shown in the real values
// of the voice's engine (decibels, controller values).
//
// The graph tries a drag on its own row of points and gives the result to
// its owner once, when the mouse is let go: one step to undo.

#pragma once

#include <JuceHeader.h>
#include <functional>
#include <vector>

#include "../Model/CurveEdit.h"
#include "../Model/SlotEdit.h"
#include "../Model/Bindings.h"

class CurveGraph : public juce::Component
{
public:
    struct Content
    {
        std::vector<maket::curves::Point> points;
        maket::curves::Frame frame;         // across it already reaches the last point
        maket::slots::Unit unit;
        std::vector<double> snapTo;         // the heights a point snaps to, as the slot keeps them
        double noteLength = 0.0;            // ms
    };

    // Where the curve lies inside the graph: room for the values at the left, for the read-out below.
    static constexpr int leftMargin = 46, rightMargin = 12, topMargin = 9, bottomMargin = 22;

    CurveGraph();

    void setBindings (const maket::Bindings* b)     { bindings = b; }
    /** Another curve: nothing is selected. */
    void show (const Content&);
    /** The same curve with other points (typed values): the selection is dropped. */
    void setPoints (const std::vector<maket::curves::Point>&);
    const Content& shown() const                    { return content; }

    bool hasChosen() const                          { return ! chosen.empty(); }
    void clearChosen();
    /** The delete key: the selected points go. */
    bool deleteChosen();

    /** The points after a gesture, and what it was ("Move curve points"). Answers whether they were taken over. */
    std::function<bool (const std::vector<maket::curves::Point>&, const juce::String& what)> onChanged;
    /** A click with the right button on a point: its values are to be typed. */
    std::function<void (int index)> onValuesWanted;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    enum class Drag { none, points, segment, slope, rectangle };

    juce::Rectangle<float> plot() const;
    float xOf (double x) const;
    float yOf (double y) const;
    double xAt (float px) const;
    double yAt (float py) const;
    int pointAt (juce::Point<float>) const;
    int segmentNear (juce::Point<float>) const;
    juce::Path pathOf (const std::vector<maket::curves::Point>&, bool closedBelow) const;
    juce::String timeText (double x) const;
    juce::String valueText (double y) const;
    bool mouseIs (const char* gesture, const juce::ModifierKeys&) const;
    bool isChosen (int index) const;
    bool commit (const juce::String& what);
    juce::Colour curveColour() const;

    Content content;
    const maket::Bindings* bindings = nullptr;

    std::vector<maket::curves::Point> points;       // as drawn now: the content's, or a drag's trial
    std::vector<int> chosen;                        // the selected points, rising
    Drag drag = Drag::none;
    std::vector<maket::curves::Point> base;         // the points at the press
    std::vector<int> moving, chosenAtPress;
    int grabbed = -1, grabbedNow = -1, segment = -1;
    juce::Point<float> pressedAt;
    int axis = 0;                                   // a drag kept to one direction: 1 across, 2 up and down
    bool added = false;                             // this press added the point it drags
    bool addedByThisClick = false;                  // the first click of a double click added a point
    juce::Rectangle<float> rectangle;
    juce::String pendingWhat;
    int hoverPoint = -1;
    juce::Point<float> hoverAt;
    bool hovering = false;
};
