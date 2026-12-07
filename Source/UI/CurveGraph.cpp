// CurveGraph.cpp — see CurveGraph.h.

#include "CurveGraph.h"
#include "Keys.h"
#include "Theme.h"
#include "../Notation/Glides.h"

#include <algorithm>
#include <cmath>

namespace curves = maket::curves;

namespace
{
    constexpr float pointReach = 7.0f, segmentReach = 5.0f;

    bool differ (const std::vector<curves::Point>& a, const std::vector<curves::Point>& b)
    {
        if (a.size() != b.size()) return true;
        for (size_t i = 0; i < a.size(); ++i)
            if (std::abs (a[i].x - b[i].x) > 1.0e-9 || std::abs (a[i].y - b[i].y) > 1.0e-9 || std::abs (a[i].slope - b[i].slope) > 1.0e-9) return true;
        return false;
    }

    float distanceToLine (juce::Point<float> p, juce::Point<float> a, juce::Point<float> b)
    {
        juce::Point<float> nearest;
        return juce::Line<float> (a, b).getDistanceFromPoint (p, nearest);
    }
}

CurveGraph::CurveGraph()
{
    setOpaque (true);
    setWantsKeyboardFocus (false);
}

void CurveGraph::show (const Content& what)
{
    content = what;
    points = content.points;
    chosen.clear();
    boxShown = false;
    drag = Drag::none;
    grabbedNow = hoverPoint = -1;
    hovering = false;
    repaint();
}

void CurveGraph::setPoints (const std::vector<curves::Point>& now)
{
    content.points = points = now;
    chosen.clear();
    boxShown = false;
    drag = Drag::none;
    grabbedNow = hoverPoint = -1;
    repaint();
}

void CurveGraph::clearChosen()
{
    if (chosen.empty() && ! boxShown) return;
    chosen.clear();
    boxShown = false;
    repaint();
}

bool CurveGraph::mouseAcross (double& x) const
{
    if (! hovering || ! plot().expanded (2.0f).contains (hoverAt)) return false;
    x = juce::jlimit (content.frame.xLow, std::max (content.frame.xLow, content.frame.xHigh), xAt (hoverAt.x));
    return true;
}

void CurveGraph::hideBox()
{
    if (! boxShown) return;
    boxShown = false;
    repaint();
}

juce::Rectangle<float> CurveGraph::boxBounds() const
{
    return juce::Rectangle<float>::leftTopRightBottom (xOf (box.left), yOf (box.top), xOf (box.right), yOf (box.bottom));
}

CurveGraph::BoxPart CurveGraph::boxPartAt (juce::Point<float> at) const
{
    const auto bounds = boxBounds();
    const float reach = 5.0f;
    if (! bounds.expanded (reach).contains (at)) return BoxPart::none;
    const bool left = std::abs (at.x - bounds.getX()) <= reach, right = std::abs (at.x - bounds.getRight()) <= reach;
    const bool top = std::abs (at.y - bounds.getY()) <= reach, bottom = std::abs (at.y - bounds.getBottom()) <= reach;
    const bool midX = std::abs (at.x - bounds.getCentreX()) <= reach, midY = std::abs (at.y - bounds.getCentreY()) <= reach;
    if (top && left)        return BoxPart::topLeft;
    if (top && right)       return BoxPart::topRight;
    if (bottom && left)     return BoxPart::bottomLeft;
    if (bottom && right)    return BoxPart::bottomRight;
    if (left && midY)       return BoxPart::left;
    if (right && midY)      return BoxPart::right;
    if (top && midX)        return BoxPart::top;
    if (bottom && midX)     return BoxPart::bottom;
    return bounds.contains (at) ? BoxPart::body : BoxPart::none;
}

bool CurveGraph::deleteChosen()
{
    if (chosen.empty()) return false;
    const bool many = chosen.size() > 1;
    points = content.points;
    auto gone = chosen;
    chosen.clear();
    boxShown = false;
    curves::removePoints (points, gone);
    return commit (many ? "Delete curve points" : "Delete a curve point");
}

bool CurveGraph::commit (const juce::String& what)
{
    if (onChanged && onChanged (points, what))
    {
        content.points = points;
        repaint();
        return true;
    }
    points = content.points;
    chosen.clear();
    boxShown = false;
    repaint();
    return false;
}

bool CurveGraph::mouseIs (const char* gesture, const juce::ModifierKeys& mods) const    { return keys::mouseIs (bindings, gesture, mods); }
bool CurveGraph::isChosen (int index) const                                             { return std::find (chosen.begin(), chosen.end(), index) != chosen.end(); }

// --- Places ---

juce::Rectangle<float> CurveGraph::plot() const
{
    return getLocalBounds().toFloat().withTrimmedLeft ((float) leftMargin).withTrimmedRight ((float) rightMargin)
                                     .withTrimmedTop ((float) topMargin).withTrimmedBottom ((float) bottomMargin);
}

float CurveGraph::xOf (double x) const
{
    const auto area = plot();
    const double span = content.frame.xHigh - content.frame.xLow;
    return area.getX() + (span > 0.0 ? (float) ((x - content.frame.xLow) / span) : 0.0f) * area.getWidth();
}

float CurveGraph::yOf (double y) const
{
    const auto area = plot();
    const double span = content.frame.yHigh - content.frame.yLow;
    return area.getBottom() - (span > 0.0 ? (float) ((y - content.frame.yLow) / span) : 0.0f) * area.getHeight();
}

double CurveGraph::xAt (float px) const
{
    const auto area = plot();
    return content.frame.xLow + (double) (px - area.getX()) / juce::jmax (1.0f, area.getWidth()) * (content.frame.xHigh - content.frame.xLow);
}

double CurveGraph::yAt (float py) const
{
    const auto area = plot();
    return content.frame.yLow + (double) (area.getBottom() - py) / juce::jmax (1.0f, area.getHeight()) * (content.frame.yHigh - content.frame.yLow);
}

int CurveGraph::pointAt (juce::Point<float> at) const
{
    int found = -1;
    float best = pointReach;
    for (int i = 0; i < (int) points.size(); ++i)
    {
        const float d = at.getDistanceFrom ({ xOf (points[(size_t) i].x), yOf (points[(size_t) i].y) });
        if (d <= best) { best = d; found = i; }
    }
    return found;
}

int CurveGraph::segmentNear (juce::Point<float> at) const
{
    int found = -1;
    float best = segmentReach;
    for (size_t i = 1; i < points.size(); ++i)
    {
        const auto& a = points[i - 1];
        const auto& b = points[i];
        const float x1 = xOf (a.x), x2 = xOf (b.x), y1 = yOf (a.y), y2 = yOf (b.y);
        const int pieces = std::abs (b.slope) < 1.0e-9 ? 1 : juce::jlimit (4, 200, (int) ((x2 - x1) / 3.0f));
        juce::Point<float> from (x1, y1);
        for (int k = 1; k <= pieces; ++k)
        {
            const double t = (double) k / pieces;
            const juce::Point<float> to (x1 + (x2 - x1) * (float) t, y1 + (y2 - y1) * (float) maket::notation::slopeCurve (t, b.slope));
            const float d = distanceToLine (at, from, to);
            if (d <= best) { best = d; found = (int) i; }
            from = to;
        }
    }
    return found;
}

juce::Path CurveGraph::pathOf (const std::vector<curves::Point>& row, bool closedBelow) const
{
    juce::Path path;
    if (row.empty()) return path;
    const auto area = plot();
    // Before its first point and after its last the curve holds their heights.
    path.startNewSubPath (area.getX(), yOf (row.front().y));
    path.lineTo (xOf (row.front().x), yOf (row.front().y));
    for (size_t i = 1; i < row.size(); ++i)
    {
        const auto& a = row[i - 1];
        const auto& b = row[i];
        const float x1 = xOf (a.x), x2 = xOf (b.x), y1 = yOf (a.y), y2 = yOf (b.y);
        const int pieces = std::abs (b.slope) < 1.0e-9 || std::abs (y1 - y2) < 0.01f ? 1 : juce::jlimit (4, 200, (int) ((x2 - x1) / 3.0f));
        for (int k = 1; k <= pieces; ++k)
        {
            const double t = (double) k / pieces;
            path.lineTo (x1 + (x2 - x1) * (float) t, y1 + (y2 - y1) * (float) maket::notation::slopeCurve (t, b.slope));
        }
    }
    path.lineTo (area.getRight(), yOf (row.back().y));
    if (closedBelow)
    {
        path.lineTo (area.getRight(), area.getBottom());
        path.lineTo (area.getX(), area.getBottom());
        path.closeSubPath();
    }
    return path;
}

juce::String CurveGraph::timeText (double x) const
{
    if (! content.frame.alongTheNote()) return juce::String (x, 3);
    return juce::String (juce::roundToInt (content.frame.toMs (x, content.noteLength))) + " ms";
}

juce::String CurveGraph::valueText (double y) const
{
    return content.unit.text (maket::slots::shownValue (content.frame, content.unit, y));
}

juce::Colour CurveGraph::curveColour() const
{
    auto colour = juce::Colour::fromFloatRGBA ((float) content.frame.red, (float) content.frame.green, (float) content.frame.blue, 1.0f);
    // On the dark ground of the window a dark slot colour is lifted, so that the line can be read.
    if (colour.getPerceivedBrightness() < 0.55f) colour = colour.interpolatedWith (juce::Colours::white, 0.38f);
    return colour;
}

// --- Drawing ---

void CurveGraph::paint (juce::Graphics& g)
{
    g.fillAll (Theme::background);
    const auto area = plot();
    const auto& frame = content.frame;
    const auto colour = curveColour();

    // What lies after the note's end (points of a note that was made shorter) is on darker ground.
    if (frame.time == curves::Frame::Time::milliseconds && frame.xHigh > content.noteLength + 0.5 && content.noteLength > 0.0)
    {
        const float endX = xOf (content.noteLength);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRect (juce::Rectangle<float> (endX, area.getY(), area.getRight() - endX, area.getHeight()));
        g.setColour (Theme::lineStrong);
        g.drawVerticalLine (juce::roundToInt (endX), area.getY(), area.getBottom());
    }

    // The range: five lines, the real values of the bottom, the middle and the top at the left.
    g.setFont (Theme::font (11.0f));
    for (int i = 0; i <= 4; ++i)
    {
        const float y = area.getBottom() - (float) i / 4.0f * area.getHeight();
        g.setColour (i == 0 || i == 4 ? Theme::lineStrong : Theme::line);
        g.drawHorizontalLine (juce::roundToInt (y), area.getX(), area.getRight());
        if (i % 2 == 0)
        {
            g.setColour (Theme::textMuted);
            g.drawText (valueText (frame.yLow + i / 4.0 * (frame.yHigh - frame.yLow)),
                        juce::Rectangle<float> (0.0f, y - 7.0f, (float) leftMargin - 5.0f, 14.0f), juce::Justification::centredRight, false);
        }
    }
    g.setColour (Theme::lineStrong);
    g.drawVerticalLine (juce::roundToInt (area.getX()), area.getY(), area.getBottom());
    g.drawVerticalLine (juce::roundToInt (area.getRight()), area.getY(), area.getBottom());

    if (points.empty())
    {
        g.setColour (Theme::textMuted);
        g.setFont (Theme::font (13.0f));
        g.drawText ("empty: click to add a point", area, juce::Justification::centred, true);
    }
    else
    {
        g.setColour (colour.withAlpha (0.16f));
        g.fillPath (pathOf (points, true));
        g.setColour (colour);
        g.strokePath (pathOf (points, false), juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        for (int i = 0; i < (int) points.size(); ++i)
        {
            const juce::Point<float> at (xOf (points[(size_t) i].x), yOf (points[(size_t) i].y));
            const bool picked = isChosen (i), held = i == grabbedNow || (drag == Drag::none && i == hoverPoint);
            const float r = picked || held ? 5.0f : 4.0f;
            g.setColour (picked ? Theme::accent : Theme::background);
            g.fillEllipse (at.x - r, at.y - r, 2.0f * r, 2.0f * r);
            g.setColour (picked ? Theme::accent : held ? Theme::text : colour);
            g.drawEllipse (at.x - r, at.y - r, 2.0f * r, 2.0f * r, 1.6f);
        }
    }

    if (drag == Drag::rectangle)
    {
        g.setColour (Theme::accent.withAlpha (0.15f));
        g.fillRect (rectangle);
        g.setColour (Theme::accent);
        g.drawRect (rectangle, 1.0f);
    }
    if (boxShown)
    {
        // The dilation rectangle, drawn as the roll's: a dashed outline and eight handles.
        const auto bounds = boxBounds();
        g.saveState();
        g.reduceClipRegion (area.expanded (5.0f).toNearestInt());
        g.setColour (Theme::accent.withAlpha (0.06f));
        g.fillRect (bounds);
        g.setColour (Theme::accent.withAlpha (0.9f));
        const float dashes[2] = { 5.0f, 4.0f };
        juce::Path outline, dashed;
        outline.addRectangle (bounds);
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, outline, dashes, 2);
        g.fillPath (dashed);
        for (const auto& at : { bounds.getTopLeft(), bounds.getTopRight(), bounds.getBottomLeft(), bounds.getBottomRight(),
                                juce::Point<float> (bounds.getX(), bounds.getCentreY()), juce::Point<float> (bounds.getRight(), bounds.getCentreY()),
                                juce::Point<float> (bounds.getCentreX(), bounds.getY()), juce::Point<float> (bounds.getCentreX(), bounds.getBottom()) })
        {
            const auto square = juce::Rectangle<float> (7.0f, 7.0f).withCentre (at);
            g.setColour (Theme::background);
            g.fillRect (square);
            g.setColour (Theme::accent);
            g.drawRect (square, 1.0f);
        }
        g.restoreState();
    }

    // The read-out: the point in the hand, the point under the mouse, or the place of the mouse.
    juce::String words;
    bool strong = true;
    const auto of = [this] (int i)
    {
        const auto& p = points[(size_t) i];
        return timeText (p.x) + juce::String::fromUTF8 ("  \xc2\xb7  ") + valueText (p.y)
               + (std::abs (p.slope) > 0.004 && i > 0 ? juce::String::fromUTF8 ("  \xc2\xb7  slope ") + juce::String (p.slope, 2) : juce::String());
    };
    if (drag == Drag::stretch && boxPart != BoxPart::body)
        words = juce::String::fromUTF8 ("across \xc3\x97 ") + juce::String (stretchedAcross, 2) + juce::String::fromUTF8 ("  \xc2\xb7  height \xc3\x97 ") + juce::String (stretchedInHeight, 2);
    else if (drag == Drag::points && grabbedNow >= 0 && grabbedNow < (int) points.size()) words = of (grabbedNow);
    else if ((drag == Drag::segment || drag == Drag::slope) && segment >= 1 && segment < (int) points.size())
        words = drag == Drag::slope ? "slope " + juce::String (points[(size_t) segment].slope, 2)
                                    : valueText (points[(size_t) segment - 1].y) + juce::String::fromUTF8 ("  \xe2\x86\x92  ") + valueText (points[(size_t) segment].y);
    else if (drag == Drag::rectangle || (! hovering && ! chosen.empty()))
        words = juce::String ((int) chosen.size()) + (chosen.size() == 1 ? " point selected" : " points selected");
    else if (hoverPoint >= 0 && hoverPoint < (int) points.size())
        words = "point " + juce::String (hoverPoint + 1) + " of " + juce::String ((int) points.size()) + juce::String::fromUTF8 ("  \xc2\xb7  ") + of (hoverPoint);
    else if (hovering && area.expanded (2.0f).contains (hoverAt))
    {
        words = timeText (xAt (hoverAt.x)) + juce::String::fromUTF8 ("  \xc2\xb7  ") + valueText (juce::jlimit (frame.yLow, frame.yHigh, yAt (hoverAt.y)));
        strong = false;
    }
    else
    {
        words = juce::String ((int) points.size()) + (points.size() == 1 ? " point" : " points");
        strong = false;
    }
    g.setColour (strong ? Theme::text : Theme::textMuted);
    g.setFont (Theme::font (12.0f));
    g.drawText (words, juce::Rectangle<float> (area.getX(), area.getBottom() + 3.0f, area.getWidth() - 8.0f, (float) bottomMargin - 4.0f), juce::Justification::centredLeft, true);
}

// --- The mouse ---

void CurveGraph::mouseDown (const juce::MouseEvent& e)
{
    drag = Drag::none;
    added = false;
    axis = 0;
    segment = -1;
    grabbed = grabbedNow = -1;
    if (e.getNumberOfClicks() <= 1) addedByThisClick = false;
    const auto at = e.position;
    pressedAt = at;
    base = points = content.points;
    chosenAtPress = chosen;

    const int hit = pointAt (at);
    if (e.mods.isRightButtonDown())
    {
        if (hit >= 0 && onValuesWanted) onValuesWanted (hit);
        return;
    }
    if (boxShown)
    {
        // The dilation rectangle: a handle stretches, its inside moves; a press anywhere else takes it away.
        boxPart = keys::addedKeys (e.mods) == 0 && ! chosen.empty() ? boxPartAt (at) : BoxPart::none;
        if (boxPart != BoxPart::none)
        {
            drag = Drag::stretch;
            boxAtPress = box;
            moving = chosen;
            stretchedAcross = stretchedInHeight = 1.0;
            pendingWhat = boxPart == BoxPart::body ? "Move curve points" : "Stretch curve points";
            return;
        }
        boxShown = false;
    }
    if (hit >= 0)
    {
        if (mouseIs ("mouse.curve.delete", e.mods))
        {
            // The clicked point; when it was selected, every selected point.
            auto gone = isChosen (hit) ? chosen : std::vector<int> { hit };
            const bool many = gone.size() > 1;
            chosen.clear();
            curves::removePoints (points, gone);
            commit (many ? "Delete curve points" : "Delete a curve point");
            return;
        }
        if (! isChosen (hit)) chosen.clear();          // a point outside the selection is dragged alone
        moving = isChosen (hit) ? chosen : std::vector<int> { hit };
        grabbed = grabbedNow = hit;
        drag = Drag::points;
        pendingWhat = moving.size() > 1 ? "Move curve points" : "Move a curve point";
        repaint();
        return;
    }
    if (! plot().expanded (6.0f).contains (at)) return;

    if (mouseIs ("mouse.curve.select", e.mods))
    {
        drag = Drag::rectangle;
        rectangle = { at.x, at.y, 0.0f, 0.0f };
        repaint();
        return;
    }
    if (const int under = segmentNear (at); under >= 1)
    {
        if (mouseIs ("mouse.curve.slope", e.mods))      { drag = Drag::slope;   pendingWhat = "Bend a curve"; }
        else if (keys::addedKeys (e.mods) == 0)         { drag = Drag::segment; pendingWhat = "Move a segment of a curve"; }
        segment = under;
        repaint();
        return;
    }
    if (keys::addedKeys (e.mods) != 0) return;         // an added key that means nothing here adds no point

    // A click on free ground: a point, which the same press can drag on.
    const int index = curves::addPoint (points, xAt (at.x), yAt (at.y), content.frame);
    base = points;
    chosen.clear();
    moving = { index };
    grabbed = grabbedNow = index;
    drag = Drag::points;
    added = addedByThisClick = true;
    pendingWhat = "Add a curve point";
    repaint();
}

void CurveGraph::mouseDrag (const juce::MouseEvent& e)
{
    if (drag == Drag::none) return;
    const auto area = plot();
    const auto d = e.position - pressedAt;
    const double perX = (content.frame.xHigh - content.frame.xLow) / juce::jmax (1.0f, area.getWidth());
    const double perY = (content.frame.yHigh - content.frame.yLow) / juce::jmax (1.0f, area.getHeight());

    if (drag == Drag::rectangle)
    {
        rectangle = juce::Rectangle<float> (pressedAt, e.position);
        chosen.clear();
        for (int i = 0; i < (int) points.size(); ++i)
        {
            const bool inside = rectangle.contains (xOf (points[(size_t) i].x), yOf (points[(size_t) i].y));
            const bool was = std::find (chosenAtPress.begin(), chosenAtPress.end(), i) != chosenAtPress.end();
            if (inside != was) chosen.push_back (i);       // in the rectangle: selected ones leave, the others join
        }
    }
    else if (drag == Drag::points)
    {
        if (! e.mouseWasDraggedSinceMouseDown()) return;
        curves::Move move;
        move.grabbed = grabbed;
        move.dx = d.x * perX;
        move.dy = -d.y * perY;
        if (mouseIs ("mouse.curve.axis", e.mods))
        {
            // The direction the drag began in, kept.
            if (axis == 0 && juce::jmax (std::abs (d.x), std::abs (d.y)) >= 4.0f) axis = std::abs (d.x) >= std::abs (d.y) ? 1 : 2;
            if (axis != 1) move.dx = 0.0;
            if (axis != 2) move.dy = 0.0;
        }
        else axis = 0;
        move.snap = mouseIs ("mouse.curve.snap", e.mods);
        move.snapTo = content.snapTo;
        move.following = mouseIs ("mouse.curve.following", e.mods);
        move.passing = mouseIs ("mouse.curve.passing", e.mods);

        const bool ofSelection = std::find (chosenAtPress.begin(), chosenAtPress.end(), grabbed) != chosenAtPress.end();
        auto now = moving;
        points = curves::movePoints (base, now, move, content.frame);
        grabbedNow = move.grabbed;
        chosen = ofSelection ? now : std::vector<int>();
    }
    else if (drag == Drag::stretch)
    {
        const auto& was = boxAtPress;
        const auto& frame = content.frame;
        const auto part = boxPart;
        const bool movesLeft = part == BoxPart::left || part == BoxPart::topLeft || part == BoxPart::bottomLeft;
        const bool movesRight = part == BoxPart::right || part == BoxPart::topRight || part == BoxPart::bottomRight;
        const bool movesTop = part == BoxPart::top || part == BoxPart::topLeft || part == BoxPart::topRight;
        const bool movesBottom = part == BoxPart::bottom || part == BoxPart::bottomLeft || part == BoxPart::bottomRight;
        const double across = d.x * perX, upward = -d.y * perY;
        const double narrowest = 3.0 * perX, lowest = 3.0 * perY;         // an edge stops three pixels short of the one opposite
        const bool wide = was.right - was.left > narrowest, tall = was.top - was.bottom > lowest;
        box = was;
        curves::Stretch stretch;
        if (movesLeft && wide)
        {
            box.left = juce::jlimit (frame.xLow, was.right - narrowest, was.left + across);
            stretch.xFactor = (was.right - box.left) / (was.right - was.left);
            stretch.xFixed = was.right;
        }
        if (movesRight && wide)
        {
            box.right = juce::jlimit (was.left + narrowest, juce::jmax (was.left + narrowest, frame.xHigh), was.right + across);
            stretch.xFactor = (box.right - was.left) / (was.right - was.left);
            stretch.xFixed = was.left;
        }
        if (movesTop && tall)
        {
            box.top = juce::jlimit (was.bottom + lowest, juce::jmax (was.bottom + lowest, frame.yHigh), was.top + upward);
            stretch.yFactor = (box.top - was.bottom) / (was.top - was.bottom);
            stretch.yFixed = was.bottom;
        }
        if (movesBottom && tall)
        {
            box.bottom = juce::jlimit (frame.yLow, was.top - lowest, was.bottom + upward);
            stretch.yFactor = (was.top - box.bottom) / (was.top - was.bottom);
            stretch.yFixed = was.top;
        }
        if (part == BoxPart::body) { stretch.dx = across; stretch.dy = upward; }
        auto now = moving;
        points = curves::stretchPoints (base, now, stretch, frame);
        chosen = now;
        if (part == BoxPart::body)
        {
            box.left = was.left + stretch.dx;   box.right = was.right + stretch.dx;
            box.top = was.top + stretch.dy;     box.bottom = was.bottom + stretch.dy;
        }
        stretchedAcross = stretch.xFactor;
        stretchedInHeight = stretch.yFactor;
    }
    else if (drag == Drag::segment)
    {
        points = base;
        curves::moveSegment (points, segment, -d.y * perY, content.frame);
    }
    else if (drag == Drag::slope)
    {
        points = base;
        curves::bendSegment (points, segment, -(double) d.y / 60.0);
    }
    repaint();
}

void CurveGraph::mouseUp (const juce::MouseEvent& e)
{
    const auto was = drag;
    drag = Drag::none;
    grabbedNow = -1;
    hoverPoint = pointAt (e.position);
    hoverAt = e.position;
    if (was == Drag::rectangle)
    {
        // Stage 4e.5: let go with the key for it (the key of the rectangle may still be held too), the rectangle
        // stays as the dilation rectangle of the points it selected.
        const int held = keys::addedKeys (e.mods), wanted = keys::mouseKeys (bindings, "mouse.curve.dilation");
        const auto kept = rectangle.getIntersection (plot());
        if (wanted != 0 && (held == wanted || held == (wanted | keys::mouseKeys (bindings, "mouse.curve.select")))
            && ! chosen.empty() && kept.getWidth() >= 4.0f && kept.getHeight() >= 4.0f)
        {
            box.left = xAt (kept.getX());       box.right = xAt (kept.getRight());
            box.top = yAt (kept.getY());        box.bottom = yAt (kept.getBottom());
            boxShown = true;
        }
        repaint();
        return;
    }
    if (was == Drag::none) { repaint(); return; }
    if (differ (points, content.points))
    {
        // (A stretch that the roll does not take leaves no rectangle behind: `commit` sees to that.)
        commit (pendingWhat);
    }
    else
    {
        if (was == Drag::stretch) box = boxAtPress;
        repaint();
    }
}

void CurveGraph::mouseMove (const juce::MouseEvent& e)
{
    hovering = true;
    hoverAt = e.position;
    hoverPoint = pointAt (e.position);
    // The cursor says what a press would do here.
    const bool onSegment = hoverPoint < 0 && segmentNear (e.position) >= 1;
    if (const auto part = boxShown ? boxPartAt (e.position) : BoxPart::none; part != BoxPart::none)
    {
        setMouseCursor (part == BoxPart::body ? juce::MouseCursor::DraggingHandCursor
                        : part == BoxPart::left || part == BoxPart::right ? juce::MouseCursor::LeftRightResizeCursor
                        : part == BoxPart::top || part == BoxPart::bottom ? juce::MouseCursor::UpDownResizeCursor
                        : part == BoxPart::topLeft ? juce::MouseCursor::TopLeftCornerResizeCursor
                        : part == BoxPart::topRight ? juce::MouseCursor::TopRightCornerResizeCursor
                        : part == BoxPart::bottomLeft ? juce::MouseCursor::BottomLeftCornerResizeCursor
                        : juce::MouseCursor::BottomRightCornerResizeCursor);
        repaint();
        return;
    }
    setMouseCursor (hoverPoint >= 0 ? juce::MouseCursor::PointingHandCursor
                    : onSegment ? juce::MouseCursor::UpDownResizeCursor
                    : plot().contains (e.position) ? juce::MouseCursor::CrosshairCursor : juce::MouseCursor::NormalCursor);
    repaint();
}

void CurveGraph::mouseExit (const juce::MouseEvent&)
{
    hovering = false;
    hoverPoint = -1;
    repaint();
}

void CurveGraph::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (addedByThisClick) return;           // the first click made this point: the second one is not bach's double click on it
    const int hit = pointAt (e.position);
    if (hit < 0) return;
    curves::Place place = curves::Place::midway;
    if (mouseIs ("mouse.curve.before", e.mods))         place = curves::Place::heightBefore;
    else if (mouseIs ("mouse.curve.after", e.mods))     place = curves::Place::heightAfter;
    else if (keys::addedKeys (e.mods) != 0)             return;
    drag = Drag::none;
    points = content.points;
    chosen.clear();
    boxShown = false;
    if (curves::placePoint (points, hit, place)) commit ("Place a curve point");
}
