// CurveEdit.cpp — see CurveEdit.h.

#include "CurveEdit.h"
#include "../Notation/Glides.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace maket::curves
{

namespace
{
    constexpr double tiny = 1.0e-9;

    bool numbersAt (const Llll* entry, int first, int count)
    {
        if (entry == nullptr || entry->size() < first + count) return false;
        for (int i = first; i < first + count; ++i)
            if (! (*entry)[i].isNumber()) return false;
        return true;
    }

    void sortByX (std::vector<Point>& points)
    {
        std::stable_sort (points.begin(), points.end(), [] (const Point& a, const Point& b) { return a.x < b.x; });
    }
}

Frame frameOf (const Roll& roll, int number, double noteLength)
{
    Frame f;
    const auto* info = roll.slot (number);
    if (info == nullptr || info->type != "function") return f;
    f.isCurve = true;
    // bach's own default for a function is "relative".
    f.time = info->temporalMode == "milliseconds" ? Frame::Time::milliseconds
           : info->temporalMode == "none" ? Frame::Time::none : Frame::Time::relative;

    if (const auto* range = info->all.find ("range"); numbersAt (range, 1, 2) && (*range)[2].value > (*range)[1].value)
    {
        f.yLow = (*range)[1].value;
        f.yHigh = (*range)[2].value;
    }
    if (f.time == Frame::Time::milliseconds)    { f.xLow = 0.0; f.xHigh = std::max (0.0, noteLength); }
    else if (f.time == Frame::Time::relative)   { f.xLow = 0.0; f.xHigh = 1.0; }
    else if (const auto* domain = info->all.find ("domain"); numbersAt (domain, 1, 2) && (*domain)[2].value > (*domain)[1].value)
    {
        f.xLow = (*domain)[1].value;
        f.xHigh = (*domain)[2].value;
    }
    if (const auto* snap = info->all.find ("ysnap"))
    {
        for (int i = 1; i < snap->size(); ++i)
            if ((*snap)[i].isNumber()) f.ySnap.push_back ((*snap)[i].value);
        std::sort (f.ySnap.begin(), f.ySnap.end());
    }
    if (const auto* colour = info->all.find ("color"); numbersAt (colour, 1, 3))
    {
        f.red = (*colour)[1].value;
        f.green = (*colour)[2].value;
        f.blue = (*colour)[3].value;
    }
    return f;
}

std::vector<Point> pointsOf (const Note& note, int number)
{
    std::vector<Point> points;
    const auto* slot = note.slot (number);
    if (slot == nullptr) return points;
    for (const auto& item : slot->content.items)
        if (item.isList() && item.size() >= 2 && item[0].isNumber() && item[1].isNumber())
            points.push_back ({ item[0].value, item[1].value, item.size() > 2 && item[2].isNumber() ? juce::jlimit (-1.0, 1.0, item[2].value) : 0.0 });
    sortByX (points);
    return points;
}

void setPoints (Note& note, int number, const std::vector<Point>& points)
{
    auto found = note.slots.end();
    for (auto it = note.slots.begin(); it != note.slots.end(); ++it)
        if (it->number == number) found = it;
    if (points.empty())
    {
        if (found != note.slots.end()) note.slots.erase (found);
        return;
    }

    auto sorted = points;
    sortByX (sorted);
    Llll content;
    for (const auto& p : sorted)
    {
        Llll item;
        item.items.push_back (Llll::makeReal (p.x));
        item.items.push_back (Llll::makeReal (p.y));
        item.items.push_back (Llll::makeReal (p.slope));
        content.items.push_back (std::move (item));
    }
    if (found != note.slots.end()) { found->content = std::move (content); return; }

    SlotValue value;
    value.number = number;
    value.content = std::move (content);
    auto before = note.slots.begin();           // in the order of the numbers, as bach writes them
    while (before != note.slots.end() && before->number < number) ++before;
    note.slots.insert (before, std::move (value));
}

double valueAt (const std::vector<Point>& points, double x)
{
    if (points.empty()) return 0.0;
    if (x <= points.front().x) return points.front().y;
    for (size_t i = 1; i < points.size(); ++i)
        if (x <= points[i].x)
        {
            const auto& a = points[i - 1];
            const auto& b = points[i];
            const double t = b.x > a.x ? (x - a.x) / (b.x - a.x) : 1.0;
            return a.y + (b.y - a.y) * notation::slopeCurve (t, b.slope);
        }
    return points.back().y;
}

// --- The edits ---

int addPoint (std::vector<Point>& points, double x, double y, const Frame& frame)
{
    Point p;
    p.x = juce::jlimit (frame.xLow, std::max (frame.xLow, frame.xHigh), x);
    p.y = juce::jlimit (frame.yLow, frame.yHigh, y);
    auto at = points.begin();
    while (at != points.end() && at->x <= p.x) ++at;
    const int index = (int) (at - points.begin());
    points.insert (at, p);
    return index;
}

bool removePoints (std::vector<Point>& points, std::vector<int>& chosen)
{
    std::vector<int> gone = chosen;
    std::sort (gone.begin(), gone.end());
    gone.erase (std::unique (gone.begin(), gone.end()), gone.end());
    bool any = false;
    for (auto it = gone.rbegin(); it != gone.rend(); ++it)
        if (*it >= 0 && *it < (int) points.size()) { points.erase (points.begin() + *it); any = true; }
    chosen.clear();
    return any;
}

std::vector<Point> movePoints (const std::vector<Point>& from, std::vector<int>& chosen, Move& move, const Frame& frame)
{
    const int count = (int) from.size();
    const bool grabbed = move.grabbed >= 0 && move.grabbed < count;
    // What goes: 2 a chosen point (across and in height), 1 a point that only follows across.
    std::vector<int> goes ((size_t) count, 0);
    for (int i : chosen)
        if (i >= 0 && i < count) goes[(size_t) i] = 2;
    if (grabbed) goes[(size_t) move.grabbed] = 2;
    if (move.following && grabbed && ! move.snap)
        for (int i = move.grabbed + 1; i < count; ++i)
            if (goes[(size_t) i] == 0) goes[(size_t) i] = 1;

    const double xHigh = std::max (frame.xLow, frame.xHigh);
    double dx = move.snap ? 0.0 : move.dx, dy = move.dy;

    // Up and down: the grabbed point snaps, and a group keeps its shape inside the range.
    if (move.snap && grabbed)
        dy = nearest (juce::jlimit (frame.yLow, frame.yHigh, from[(size_t) move.grabbed].y + dy), move.snapTo) - from[(size_t) move.grabbed].y;
    double up = std::numeric_limits<double>::max(), down = -std::numeric_limits<double>::max();
    for (int i = 0; i < count; ++i)
        if (goes[(size_t) i] == 2)
        {
            up = std::min (up, frame.yHigh - from[(size_t) i].y);
            down = std::max (down, frame.yLow - from[(size_t) i].y);
        }
    dy = down <= up ? juce::jlimit (down, up, dy) : 0.0;

    // Across: the chosen points stay between the neighbours that stay (the edges of the frame when they may pass).
    double left = -std::numeric_limits<double>::max(), right = std::numeric_limits<double>::max();
    for (int i = 0; i < count; ++i)
    {
        if (goes[(size_t) i] != 2) continue;
        double lowWall = frame.xLow, highWall = xHigh;
        if (! move.passing)
        {
            for (int j = i - 1; j >= 0; --j) if (goes[(size_t) j] == 0) { lowWall = std::max (lowWall, from[(size_t) j].x); break; }
            for (int j = i + 1; j < count; ++j) if (goes[(size_t) j] == 0) { highWall = std::min (highWall, from[(size_t) j].x); break; }
        }
        left = std::max (left, lowWall - from[(size_t) i].x);
        right = std::min (right, highWall - from[(size_t) i].x);
    }
    dx = left <= right ? juce::jlimit (left, right, dx) : 0.0;

    struct Kept { Point p; int was; };
    std::vector<Kept> kept;
    for (int i = 0; i < count; ++i)
    {
        auto p = from[(size_t) i];
        if (goes[(size_t) i] == 2)      { p.x += dx; p.y += dy; }
        else if (goes[(size_t) i] == 1) p.x = juce::jlimit (frame.xLow, xHigh, p.x + dx);      // the followers gather at the end
        else if (move.passing)
        {
            // Passed by a point that moves: gone.
            bool passed = false;
            for (int j = 0; j < count && ! passed; ++j)
                if (goes[(size_t) j] == 2)
                {
                    const double was = from[(size_t) j].x, is = was + dx;
                    passed = (was < p.x && is >= p.x) || (was > p.x && is <= p.x);
                }
            if (passed) continue;
        }
        kept.push_back ({ p, i });
    }
    std::stable_sort (kept.begin(), kept.end(), [] (const Kept& a, const Kept& b) { return a.p.x < b.p.x; });

    std::vector<Point> points;
    std::vector<int> chosenNow;
    int grabbedNow = -1;
    for (int i = 0; i < (int) kept.size(); ++i)
    {
        points.push_back (kept[(size_t) i].p);
        const int was = kept[(size_t) i].was;
        if (std::find (chosen.begin(), chosen.end(), was) != chosen.end()) chosenNow.push_back (i);
        if (was == move.grabbed) grabbedNow = i;
    }
    chosen = chosenNow;
    move.grabbed = grabbedNow;
    return points;
}

std::vector<Point> stretchPoints (const std::vector<Point>& from, std::vector<int>& chosen, Stretch& stretch, const Frame& frame)
{
    const int count = (int) from.size();
    std::vector<char> goes ((size_t) count, 0);
    for (int i : chosen)
        if (i >= 0 && i < count) goes[(size_t) i] = 1;
    const double xHigh = std::max (frame.xLow, frame.xHigh);

    // A move: as far as the whole group can go.
    double left = -std::numeric_limits<double>::max(), right = std::numeric_limits<double>::max();
    double down = -std::numeric_limits<double>::max(), up = std::numeric_limits<double>::max();
    for (int i = 0; i < count; ++i)
        if (goes[(size_t) i])
        {
            const double x = stretch.xFixed + (from[(size_t) i].x - stretch.xFixed) * stretch.xFactor;
            const double y = stretch.yFixed + (from[(size_t) i].y - stretch.yFixed) * stretch.yFactor;
            left = std::max (left, frame.xLow - x);     right = std::min (right, xHigh - x);
            down = std::max (down, frame.yLow - y);     up = std::min (up, frame.yHigh - y);
        }
    // (Only a move is held back as a whole; a stretched point that would leave the frame stops at its edge.)
    if (std::abs (stretch.dx) > 0.0) stretch.dx = left <= right ? juce::jlimit (left, right, stretch.dx) : 0.0;
    if (std::abs (stretch.dy) > 0.0) stretch.dy = down <= up ? juce::jlimit (down, up, stretch.dy) : 0.0;

    struct Kept { Point p; int was; };
    std::vector<Kept> kept;
    for (int i = 0; i < count; ++i)
    {
        auto p = from[(size_t) i];
        if (goes[(size_t) i])
        {
            p.x = juce::jlimit (frame.xLow, xHigh, stretch.xFixed + (p.x - stretch.xFixed) * stretch.xFactor + stretch.dx);
            p.y = juce::jlimit (frame.yLow, frame.yHigh, stretch.yFixed + (p.y - stretch.yFixed) * stretch.yFactor + stretch.dy);
        }
        kept.push_back ({ p, i });
    }
    std::stable_sort (kept.begin(), kept.end(), [] (const Kept& a, const Kept& b) { return a.p.x < b.p.x; });
    std::vector<Point> points;
    std::vector<int> chosenNow;
    for (int i = 0; i < count; ++i)
    {
        points.push_back (kept[(size_t) i].p);
        if (goes[(size_t) kept[(size_t) i].was]) chosenNow.push_back (i);
    }
    chosen = chosenNow;
    return points;
}

bool moveSegment (std::vector<Point>& points, int to, double dy, const Frame& frame)
{
    if (to < 1 || to >= (int) points.size()) return false;
    auto& a = points[(size_t) to - 1];
    auto& b = points[(size_t) to];
    const double up = frame.yHigh - std::max (a.y, b.y), down = frame.yLow - std::min (a.y, b.y);
    dy = down <= up ? juce::jlimit (down, up, dy) : 0.0;
    if (std::abs (dy) < tiny) return false;
    a.y += dy;
    b.y += dy;
    return true;
}

bool bendSegment (std::vector<Point>& points, int to, double delta)
{
    if (to < 1 || to >= (int) points.size()) return false;
    auto& b = points[(size_t) to];
    // As a glide's segment (bach's `change_breakpoint_slope`): the hand's way up bends the line upward.
    const double wanted = juce::jlimit (-1.0, 1.0, b.slope + (b.y <= points[(size_t) to - 1].y ? 1.0 : -1.0) * delta);
    if (std::abs (wanted - b.slope) < tiny) return false;
    b.slope = wanted;
    return true;
}

bool placePoint (std::vector<Point>& points, int index, Place place)
{
    const int count = (int) points.size();
    if (index < 0 || index >= count || count < 2) return false;
    auto& p = points[(size_t) index];
    const Point* before = index > 0 ? &points[(size_t) index - 1] : nullptr;
    const Point* after = index + 1 < count ? &points[(size_t) index + 1] : nullptr;
    const auto was = p;
    if (place == Place::heightBefore)       { if (before == nullptr) return false; p.y = before->y; }
    else if (place == Place::heightAfter)   { if (after == nullptr) return false; p.y = after->y; }
    else if (before != nullptr && after != nullptr) { p.x = 0.5 * (before->x + after->x); p.y = 0.5 * (before->y + after->y); }
    else p.y = before != nullptr ? before->y : after->y;
    return std::abs (p.x - was.x) > tiny || std::abs (p.y - was.y) > tiny;
}

int segmentAt (const std::vector<Point>& points, double x)
{
    if (points.size() < 2 || x < points.front().x || x > points.back().x) return -1;
    for (size_t i = 1; i < points.size(); ++i)
        if (x <= points[i].x) return (int) i;
    return -1;
}

double nearest (double y, const std::vector<double>& values)
{
    if (values.empty()) return y;
    double best = values.front();
    for (double v : values)
        if (std::abs (v - y) < std::abs (best - y)) best = v;
    return best;
}

std::vector<double> steps (double low, double high, double step)
{
    std::vector<double> values;
    if (step <= 0.0 || high <= low) return values;
    const int count = juce::jmin (20000, (int) std::floor ((high - low) / step + 1.0e-6));
    for (int i = 0; i <= count; ++i) values.push_back (low + i * step);
    if (high - values.back() > 1.0e-6) values.push_back (high);
    return values;
}

// --- Slicing ---

void slice (const Roll& roll, double wholeLength, double cutMs, Note& first, Note& second)
{
    if (wholeLength <= 0.0 || cutMs <= 0.0 || cutMs >= wholeLength) return;
    std::vector<int> numbers;
    for (const auto& slot : first.slots) numbers.push_back (slot.number);

    for (int number : numbers)
    {
        const auto frame = frameOf (roll, number, wholeLength);
        if (! frame.isCurve || ! frame.alongTheNote()) continue;
        auto points = pointsOf (first, number);
        if (points.empty()) continue;
        for (auto& p : points) p.x = frame.toMs (p.x, wholeLength);

        const double at = valueAt (points, cutMs);
        std::vector<Point> before, after;
        double slopeUnderWay = 0.0;
        bool slopeFound = false;
        for (const auto& p : points)
        {
            if (p.x < cutMs - 1.0e-6)       before.push_back (p);
            else
            {
                if (! slopeFound) { slopeUnderWay = p.slope; slopeFound = true; }
                if (p.x > cutMs + 1.0e-6)   after.push_back ({ p.x - cutMs, p.y, p.slope });
            }
        }
        // Where the cut falls inside the curve, each half gets a point at the cut, at the height the curve has
        // there. A half the curve does not reach holds the height it would have had: one point.
        const bool reachesBefore = ! before.empty(), reachesAfter = ! after.empty() || slopeFound;
        if (reachesBefore && reachesAfter)  before.push_back ({ cutMs, at, slopeUnderWay });
        else if (! reachesBefore)           before.push_back ({ 0.0, at, 0.0 });
        if (reachesBefore || after.empty()) after.insert (after.begin(), { 0.0, at, 0.0 });

        for (auto& p : before) p.x = frame.fromMs (p.x, cutMs);
        for (auto& p : after)  p.x = frame.fromMs (p.x, wholeLength - cutMs);
        setPoints (first, number, before);
        setPoints (second, number, after);
    }
}

} // namespace maket::curves
