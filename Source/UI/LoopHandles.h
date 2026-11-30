// LoopHandles.h — the loop region in a ruler: its two ends and the bar under
// it, which can be dragged (stage 4a). The same in the ruler of a roll, of a
// sound and of the build surface.
//
// An end is caught within a few pixels of it; the bar is the lowest strip of
// the ruler between the ends. A click on either without a drag is still a
// click in the ruler: it sets the playhead.

#pragma once

#include <JuceHeader.h>

namespace loophandles
{

enum class Part { none, start, end, bar };

constexpr int barHeight = 7;        // of the bar under the loop, at the foot of the ruler
constexpr int reach = 5;            // pixels to either side of an end
constexpr double shortest = 50.0;   // ms: no end is dragged nearer to the other than this

/** `startX`, `endX`: where the loop's ends are drawn. */
inline Part partAt (juce::Point<int> point, juce::Rectangle<int> ruler, int startX, int endX, bool hasLoop)
{
    if (! hasLoop || ! ruler.contains (point)) return Part::none;
    const bool nearStart = std::abs (point.x - startX) <= reach, nearEnd = std::abs (point.x - endX) <= reach;
    if (nearStart && nearEnd) return 2 * point.x < startX + endX ? Part::start : Part::end;
    if (nearStart) return Part::start;
    if (nearEnd)   return Part::end;
    return point.x > startX && point.x < endX && point.y >= ruler.getBottom() - barHeight - 1 ? Part::bar : Part::none;
}

inline juce::MouseCursor cursorFor (Part part)
{
    return part == Part::start || part == Part::end ? juce::MouseCursor::LeftRightResizeCursor
         : part == Part::bar ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor;
}

/** The bar, drawn at the foot of the ruler. */
inline void drawBar (juce::Graphics& g, juce::Rectangle<int> ruler, int startX, int endX, juce::Colour loopColour, bool loopOn)
{
    g.setColour (loopColour.darker (0.35f).withAlpha (loopOn ? 1.0f : 0.6f));
    g.fillRect (startX, ruler.getBottom() - barHeight, endX - startX, barHeight - 1);
}

} // namespace loophandles
