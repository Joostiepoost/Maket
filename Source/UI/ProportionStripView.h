// ProportionStripView.h — the proportion strip as it is drawn and handled
// under a time ruler (stage 13a.2).
//
// Stage 13a drew the strip inside the build surface's page. This is the same
// strip as a part of its own, for the edition view: it draws the frame, the
// divisions, the series and the marks, takes the mouse (a click for the
// playhead, a drag for a span, a double click for a mark, the right button and
// its name at the left for the menu) and holds the menus and the small windows
// to type in. It keeps nothing itself: the page it lies on gives it the strip,
// says where a time stands across it, and takes every change, so that the
// page decides how a change is undone and kept.
//
// Since stage 13b the build surface uses this part too (in 13a it drew a strip
// of its own): one place draws and handles the strip of both.

#pragma once

#include <JuceHeader.h>
#include <functional>
#include <vector>

#include "../Model/ProportionStrip.h"

class ProportionStripView : public juce::Component
{
public:
    ProportionStripView();

    static constexpr int stripHeight = 30;

    // --- What the page gives it ---

    /** Where a time stands across this part, and back. */
    std::function<double (double ms)> xOf;
    std::function<double (double x)> msAt;
    /** Where the time axis begins: left of it stands the strip's name, which opens the menu. */
    std::function<int()> axisLeft;
    /** The strip; null when there is nothing to show. */
    std::function<const maket::ProportionStrip* ()> stripNow;
    /** Its frame as it lies now, and what that frame is called ("the snippet", "the span", "3 notes"). */
    std::function<maket::ProportionFrame()> frame;
    std::function<juce::String (const maket::ProportionFrame&)> frameName;
    /** A change. `finished` false: a drag goes on, nothing to undo yet. `finished` true: the change is done and
        `what` names it; an empty `what` says that a drag came to nothing and the strip is as it was. */
    std::function<void (const maket::ProportionStrip& next, bool finished, const juce::String& what)> onChange;
    std::function<double()> playhead;
    /** A click on the strip: the playhead is wanted there. */
    std::function<void (double ms)> onPlayheadSet;
    /** What catches first, beside the frame's ends and the marks: the playhead, the loop, markers, notes. */
    std::function<std::vector<double>()> holds;
    /** Whether a gesture with these keys catches at all. */
    std::function<bool (const juce::ModifierKeys&)> catches;
    std::function<void (const juce::String& text, bool isProblem)> onNotice;
    /** The frames this page offers beside the span: the whole, and what is selected. */
    struct FrameChoice
    {
        juce::String text;
        bool enabled = true, ticked = false;
        std::function<void (maket::ProportionStrip&)> choose;
        bool afterSpan = false;         // in the menu it stands under the span, not over it
    };
    std::function<std::vector<FrameChoice>()> frameChoices;

    /** The words that differ from page to page. */
    struct Words
    {
        juce::String whole = "the snippet";                                             // the whole frame, as in "of the snippet"
        juce::String wholeKey = "snippet";                                              // the key of the whole frame (ProportionStrip::frame)
        juce::String setLength = "Set the length of the snippet for the strip...";      // menu
        juce::String reachLength = "The snippet as long as its notes reach";            // menu
        juce::String lengthTitle = "The length the strip measures";
        juce::String lengthText = "As minutes and seconds (12'00\", 12:00, 1'05.455\") or as seconds (65.455). Left empty, the snippet is as long as "
                                  "its notes reach. Only the proportion strip goes by this length, when its frame is the whole snippet: nothing of "
                                  "the notes changes.";
        juce::String catchItem = "Notes, markers and the playhead catch on the strip";  // menu
        juce::String nothingYet = "Nothing to measure yet: add a note, or drag here for a span.";
    };
    Words words;

    /** How its name at the left is drawn, where the page's own look differs (the build surface's column of
        track headers). Left as it is: the strip's own paper. */
    struct Look
    {
        juce::Colour labelBack { 0xfff4f2ec }, labelText { juce::Colour (0xff26262b).withAlpha (0.85f) },
                     labelArrow { juce::Colour (0xff26262b).withAlpha (0.5f) }, labelLine { juce::Colour (0xff26262b).withAlpha (0.25f) };
        float labelFont = 11.0f;
        int labelInset = 6;
        bool labelUnderline = false;    // a line under the name, as under a track header
    };
    Look look;
    /** What of the page crosses the strip (the playhead, the loop, where a drag caught): drawn over the strip,
        under the readout, in this part's own coordinates. */
    std::function<void (juce::Graphics&, juce::Rectangle<int> strip)> paintOver;
    /** Where a drag on the strip has caught (ms), so that the page can show it; -1: nowhere, or the drag is over. */
    std::function<void (double ms)> onCaught;

    // --- What the page asks of it ---

    /** The strip, its frame or the zoom changed. */
    void refresh();
    /** A label over the strip that says where something lies while it is dragged; empty: none. */
    void setReadout (const juce::String& text, double ms);
    void showMenu();
    /** A new mark where the playhead stands (asks for its name). */
    void newMarkAtPlayhead();
    /** The label for an edge at that time: "start 3/11 of the snippet  0'16.364"". */
    juce::String readoutFor (const juce::String& edge, double ms) const;
    /** "from 1/2 to 0.5667 ≈ 9/16, 1/15 long" for a stretch, or "before it" / "after it". */
    juce::String describeStretch (double startMs, double endMs) const;

    /** The lines to draw on through what lies under the strip. */
    struct Through
    {
        enum class Kind { faint, plain, series, mark, frameEnd };
        double ms = 0.0;
        Kind kind = Kind::faint;
    };
    std::vector<Through> throughLines() const;
    /** What a dragged note or marker catches on: the frame's ends and the marks (they hold first), and the
        divisions and series as they are drawn now. Both empty when the strip is hidden or its catching is off. */
    std::vector<double> catchHolds() const;
    std::vector<double> catchLines() const;
    /** Eight pixels in ms at this zoom. */
    double reachMs() const;

    static const juce::Colour seriesColour, markColour;
    /** A time as the strip writes it: 0'16.364". */
    static juce::String timeText (double ms);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;

private:
    const maket::ProportionStrip* current() const       { return stripNow ? stripNow() : nullptr; }
    maket::ProportionFrame currentFrame() const         { return frame ? frame() : maket::ProportionFrame(); }
    juce::String nameOf (const maket::ProportionFrame& f) const     { return frameName ? frameName (f) : juce::String ("the frame"); }
    double pixelsPerMs() const;
    int left() const                                    { return axisLeft ? axisLeft() : 0; }
    int x (double ms) const                             { return xOf ? juce::roundToInt (xOf (ms)) : 0; }
    bool mayCatch (const juce::ModifierKeys& m) const   { return ! catches || catches (m); }
    void notice (const juce::String& text, bool isProblem = false) const    { if (onNotice) onNotice (text, isProblem); }

    const std::vector<maket::proportion::Tick>& ticks() const;
    mutable std::vector<maket::proportion::Tick> tickCache;
    mutable juce::String tickCacheKey;

    const maket::ProportionMark* markAt (juce::Point<int>) const;
    std::vector<double> allHolds (bool withFrame) const;
    double caught (double ms, bool withFrame, bool withLines) const;
    mutable double caughtAt = -1.0;         // where the last `caught` caught on; -1: nowhere

    /** One change that is done at once. */
    void edit (const juce::String& what, const std::function<void (maket::ProportionStrip&)>& change);
    void ask (const juce::String& title, const juce::String& message, const juce::StringPairArray& fields,
              std::function<juce::String (const juce::StringArray& typed)> take);
    void newMarkAt (double position);
    void showMarkMenu (const juce::String& markId);

    enum class Drag { none, mark, span, spanStart, spanEnd, wholeEnd };
    Drag drag = Drag::none;
    bool dragBegun = false;
    juce::Point<int> downAt;
    double anchorMs = 0.0, pressedMs = 0.0;
    juce::String dragMark;
    maket::ProportionStrip before;          // the strip as it was when the drag began

    juce::String readout;
    double readoutMs = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ProportionStripView)
};
