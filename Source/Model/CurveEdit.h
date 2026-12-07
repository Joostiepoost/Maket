// CurveEdit.h — stage 4e.4: the curve a note holds in a function slot, and
// the edits of its points (bach's slot window for a function).
//
// A curve is a row of points, each with a place across (x), a height (y) and
// the slope of the segment that leads to it, exactly as bach keeps them in
// the slot. In the project's table x is in milliseconds from the note's
// start and y runs from 0 to 1; an imported roll may have its own range, and
// x from 0 to 1 over the note ("relative"). The Frame says which.
//
// The edits work on a plain row of points and a row of chosen places in it,
// so that the window can try them while the mouse is dragged and give the
// result to the roll once.
//
// No interface code.

#pragma once

#include <JuceHeader.h>
#include <vector>

#include "Roll.h"

namespace maket::curves
{

/** One point as the slot keeps it. */
struct Point
{
    double x = 0.0;
    double y = 0.0;
    double slope = 0.0;     // -1 to 1: the curve of the segment that leads to this point (see notation::slopeCurve)
};

/** How a slot's points lie in a note: what the roll's table says of that slot. */
struct Frame
{
    enum class Time { milliseconds, relative, none };

    bool isCurve = false;               // the table has that slot as a function
    Time time = Time::milliseconds;
    double xLow = 0.0, xHigh = 1.0;     // across: 0 to the note's length (in ms), 0 to 1 (relative), or the slot's domain
    double yLow = 0.0, yHigh = 1.0;     // the slot's range
    std::vector<double> ySnap;          // the table's privileged heights (bach's ysnap), rising; mostly none
    double red = 0.5, green = 0.5, blue = 0.5;     // the slot's colour in the table

    bool alongTheNote() const           { return time != Time::none; }
    /** A place across as milliseconds from the note's start (for a slot that lies along the note). */
    double toMs (double x, double noteLength) const     { return time == Time::relative ? x * noteLength : x; }
    double fromMs (double ms, double noteLength) const  { return time == Time::relative ? (noteLength > 0.0 ? ms / noteLength : 0.0) : ms; }
};

/** The frame of slot `number` for a note of that length. */
Frame frameOf (const Roll&, int number, double noteLength);

/** The points a note holds in a slot, in the order of their x; none when the slot is empty or holds no points. */
std::vector<Point> pointsOf (const Note&, int number);
/** Gives the note those points; no points empties the slot. */
void setPoints (Note&, int number, const std::vector<Point>&);
/** The height of the curve at `x`: along bach's curve between two points, the first point's height before it and
    the last one's after it. 0 for no points. */
double valueAt (const std::vector<Point>&, double x);

// --- The edits (bach's gestures in the window of a function slot) ---

/** A point at that place (S11); it lands inside the frame. Returns its place in the row. */
int addPoint (std::vector<Point>&, double x, double y, const Frame&);

/** Takes the chosen points out (S5, S14). `chosen` is empty afterwards. */
bool removePoints (std::vector<Point>&, std::vector<int>& chosen);

/** How a drag moves points (S15). */
struct Move
{
    double dx = 0.0, dy = 0.0;      // the hand's way since the press, in the slot's own measures
    int grabbed = -1;               // the point under the hand: with `snap`, its height is the one that snaps
    bool following = false;         // every point after the grabbed one moves along across
    bool passing = false;           // a point that is not moved and is passed by one that is, is deleted
    bool snap = false;              // the grabbed point's height goes to the nearest of `snapTo`; nothing moves across
    std::vector<double> snapTo;     // rising
};
/** Moves the chosen points of `from` and returns the new row; `chosen` and `move.grabbed` then name the same points
    in it. Without `passing` the moved points stay between the neighbours that are not moved; no point leaves the
    frame, and a group keeps its shape up and down. */
std::vector<Point> movePoints (const std::vector<Point>& from, std::vector<int>& chosen, Move& move, const Frame&);

/** The dilation rectangle for the points of a curve (Joost, 7 Dec; as the roll's, M13): the chosen points are
    stretched away from a line that stays, across and in height, or moved as they are. */
struct Stretch
{
    double xFactor = 1.0, xFixed = 0.0;     // across: x goes to xFixed + (x - xFixed) * xFactor
    double yFactor = 1.0, yFixed = 0.0;     // in height likewise
    double dx = 0.0, dy = 0.0;              // a drag inside the rectangle: after the call, as far as the points could go
};
/** Stretches or moves the chosen points of `from` and returns the new row; `chosen` then names the same points in
    it. A stretched point stays inside the frame; a moved group keeps its shape. Points may pass others. */
std::vector<Point> stretchPoints (const std::vector<Point>& from, std::vector<int>& chosen, Stretch&, const Frame&);

/** The segment that leads to point `to` goes up or down, both its ends alike (S16). */
bool moveSegment (std::vector<Point>&, int to, double dy, const Frame&);
/** Bends the segment that leads to point `to` (S17): a positive `delta` bends it upward, whichever way it runs. */
bool bendSegment (std::vector<Point>&, int to, double delta);

enum class Place { midway, heightBefore, heightAfter };
/** bach's double click on a point (S18): midway between its neighbours, across and in height; or at the height of
    the point before or after it. The first and the last point have one neighbour only: they take its height. */
bool placePoint (std::vector<Point>&, int index, Place);

/** The point the segment under `x` leads to; -1 before the first point, after the last, or with fewer than two. */
int segmentAt (const std::vector<Point>&, double x);
/** The nearest of `values` (rising); `y` itself when there are none. */
double nearest (double y, const std::vector<double>& values);
/** Round heights between `low` and `high`, `step` apart from `low` on: what a height snaps to when the table names none. */
std::vector<double> steps (double low, double high, double step);

// --- Slicing ---

/** "Slice Note": the curves of a note that is cut at `cutMs` after its start. `first` and `second` are the two
    halves, both still holding what the whole note held; every curve that lies along the note is cut where it stands
    at that moment: the first half ends there, the second begins there. */
void slice (const Roll&, double wholeLength, double cutMs, Note& first, Note& second);

} // namespace maket::curves
