// Surface.h — a build surface: tracks, and blocks of sound placed on them (stage 3d).
//
// A block (a placement) is one appearance of a snippet on the surface: it
// says which snippet, on which track, where it begins, which part of the
// sound it uses, and its own gain and fades. The snippet itself is not
// copied: every block of one snippet uses the same sound. Kept as one JSON
// file per surface in the project's Surfaces folder. No interface code.
//
// Stage 13a: the surface also keeps its proportion strip: which frame is
// measured, the divisions and series shown, and the named marks.

#pragma once

#include <JuceHeader.h>
#include <vector>

namespace maket
{

struct SurfaceTrack
{
    juce::String id, name;
    double gainDb = 0.0;        // -60 (taken as silence) to +12
    double pan = 0.0;           // -1 left, 0 middle, 1 right
    bool mute = false, solo = false;
};

struct Placement
{
    juce::String id, snippetId, trackId;
    double start = 0.0;         // ms on the surface
    double offset = 0.0;        // ms into the sound: where this block's part begins
    double length = 0.0;        // ms
    double gainDb = 0.0;
    double fadeIn = 0.0, fadeOut = 0.0;     // ms

    double end() const          { return start + length; }
};

/** Stage 13a. A named point of a frame of the proportion strip. It belongs to one frame and follows it. */
struct ProportionMark
{
    juce::String id, name;
    juce::String frame = "surface";     // "surface", "span", or the id of a block
    juce::String expression;            // its proportion as typed, or as a drag left it: "3/11", "0.381966"
    double position = 0.0;              // the same as a number: 0 the start of the frame, 1 its end
};

/** Stage 13a. The proportion strip under the time ruler: one frame, cut into fractions. */
struct ProportionStrip
{
    bool shown = true;
    juce::String frame = "surface";     // what is measured: "surface" (all of it), "span", or the id of a block
    double surfaceLength = 0.0;         // ms, the length of the whole when it is set; 0: as far as the blocks reach
    double spanStart = 0.0, spanEnd = 0.0;      // ms
    juce::Array<double> denominators;   // of the divisions; 2 to 20 in a new surface
    bool finer = true;                  // finer divisions join as the zoom makes room for them
    juce::String series;                // "golden:2;fibonacci:13" (see Proportion.h)
    bool snap = true;                   // blocks and marks catch on its lines
    std::vector<ProportionMark> marks;

    ProportionStrip();
};

/** A frame as it lies on the surface now. */
struct ProportionFrame
{
    juce::String key = "surface";       // as ProportionStrip::frame
    double start = 0.0, length = 0.0;   // ms
    bool isValid() const                { return length > 1.0e-9; }
    double end() const                  { return start + length; }
    double at (double proportion) const { return start + proportion * length; }
    double proportionOf (double ms) const   { return isValid() ? (ms - start) / length : 0.0; }
};

struct Surface
{
    juce::String id = "main", name = "Surface";
    std::vector<SurfaceTrack> tracks;
    std::vector<Placement> placements;
    ProportionStrip strip;

    // --- Stage 13a: the proportion strip ---
    /** The length of the whole surface as a frame: the set one, or as far as the blocks reach. */
    double wholeLength() const;
    /** The strip's frame as it lies now. A span that is empty or a block that is gone gives the whole surface. */
    ProportionFrame frame() const;
    /** The frame is this block, this span, or the whole surface again. */
    void frameBlock (const juce::String& placementId);
    void frameSpan (double fromMs, double toMs);
    void frameSurface();
    /** The lines of the strip in ms, at this zoom: divisions, series, marks, and the frame's two ends. */
    std::vector<double> stripTimes (double pixelsPerMs) const;
    /** The marks of the frame the strip has now. */
    std::vector<const ProportionMark*> marksShown() const;
    ProportionMark* findMark (const juce::String& markId);
    /** A new mark of the present frame. An empty name gives the next free one ("m1", "m2" ...). Null when the
        name is not a mark's name or is taken. */
    ProportionMark* addMark (const juce::String& markName, double position);
    /** A mark's proportion as typed ("3/11", "golden", "a1 + 1/12": other marks of its frame can be named).
        Fails with the reason, and then nothing changes. */
    juce::Result setMark (const juce::String& markId, const juce::String& expression);
    void moveMark (const juce::String& markId, double position);
    juce::Result renameMark (const juce::String& markId, const juce::String& newName);
    void removeMark (const juce::String& markId);
    /** Marks between the parts of a ratio ("2:3:5:8" gives three), named prefix1, prefix2 ... Returns how many;
        0 when the ratio is not one. */
    int splitIntoMarks (const juce::String& ratio, const juce::String& prefix);
    juce::String freeMarkName (const juce::String& prefix) const;

    double length() const;
    int trackIndex (const juce::String& trackId) const;
    Placement* find (const juce::String& placementId);
    const Placement* find (const juce::String& placementId) const;
    SurfaceTrack& addTrack();
    /** Takes the track away, with the blocks on it. */
    void removeTrack (const juce::String& trackId);
    Placement& addPlacement (const juce::String& snippetId, const juce::String& trackId, double start, double soundLength);
    void removePlacement (const juce::String& placementId);

    juce::String toJson() const;
    static juce::Result fromJson (const juce::String& text, Surface& result);

    static constexpr double shortestBlock = 10.0;      // ms
private:
    juce::String newId (const char* prefix) const;
    void settleMarks (const juce::String& frameKey);        // marks that name other marks follow them
};

/** Stage 13a. A time as it is typed: 12'00", 12:00, 1'05.455", 1:05.455, or a number of seconds (65.455). In ms;
    -1 when it is none of these. */
double timeFromText (const juce::String& text);

/** Snapping: `ms` goes to the nearest of `targets` that lies within `reach` of it, else it stays.
    `caught` (when given) gets that target, or -1 when none was near. */
double snapTime (double ms, const std::vector<double>& targets, double reach, double* caught = nullptr);

} // namespace maket
