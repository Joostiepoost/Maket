// Surface.h — a build surface: tracks, and blocks of sound placed on them (stage 3d).
//
// A block (a placement) is one appearance of a snippet on the surface: it
// says which snippet, on which track, where it begins, which part of the
// sound it uses, and its own gain and fades. The snippet itself is not
// copied: every block of one snippet uses the same sound. Kept as one JSON
// file per surface in the project's Surfaces folder. No interface code.
//
// Stage 13a: the surface also keeps its proportion strip: which frame is
// measured, the divisions and series shown, and the named marks (the strip
// itself is in ProportionStrip.h, which the edition view shares from 13a.2).

#pragma once

#include <JuceHeader.h>
#include <vector>

#include "ProportionStrip.h"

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
    // Stage 13c, for a block of notes only (a sound is never stretched): how slowly the block plays its snippet,
    // in ms of the surface for every ms of the roll (1.5: half as long again), and which of the two kinds of
    // Projet it is. The kind says only what an edge and a typed length do: a "stretch" block keeps its part of
    // the roll and changes its scale, a "window" block keeps its scale and shows more or less of the roll. So
    // switching between the two changes nothing that sounds.
    double scale = 1.0;
    bool stretch = false;

    double end() const          { return start + length; }
    /** How much of its snippet the block uses, in the snippet's own ms. */
    double inner() const        { return length / scale; }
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
    /** A new block. Stage 13b.1, `ofSound`: a block of sound gets the standard fade-out (`standardFade`), so that
        a block that stops inside its sound does not click; a block of notes has no fades. */
    Placement& addPlacement (const juce::String& snippetId, const juce::String& trackId, double start, double soundLength, bool ofSound = false);
    void removePlacement (const juce::String& placementId);

    // --- Stage 13b: several blocks at once, a cut, a swap, typed values ---
    /** Copies of these blocks, as a group: each copy lies as far after its block as the group is long, so the
        copies begin where the last of the blocks ends and keep the layout they had among each other. One block:
        its copy right after it. Returns the copies' ids, in the order of `ids` (unknown ids are left out). */
    juce::StringArray duplicateAfter (const juce::StringArray& ids);
    /** Cuts a block in two at a time on the surface. The block ends there; a new block on the same track carries
        on from there with the rest of the snippet. The outer fades stay at the outer ends; each side of the cut
        gets `standardFade` (stage 13b.1, as in Projet), which is passed over in playing while both parts lie where
        they are, so that the sound runs on unbroken there. Returns the id of the second part;
        empty when the time does not lie inside the block, at least `shortestBlock` from each end. */
    juce::String cutAt (const juce::String& placementId, double atMs);
    /** Two blocks change places, as in Projet: the later one goes to the start and the track of the earlier one,
        and the earlier one to the track of the later one, ending where that one ended. Each keeps its length. */
    bool swap (const juce::String& a, const juce::String& b);
    /** How far a group can move as a whole: `byMs` and `byTracks` limited so that no block begins before 0 and
        none leaves the tracks there are (`extraTracks` more may be counted below the last one). */
    void limitMove (const juce::StringArray& ids, double& byMs, int& byTracks, int extraTracks = 0) const;
    /** Typed values. Each gives back what is wrong with the value (and then nothing changes), or nothing.
        `most`: how long the block may be from where it begins in its snippet (0: no limit known). */
    /** A typed time for a block: "12'00", "1'05.455", "65.455". While the strip shows it can also be a proportion
        of the strip's frame ("1/3", "golden", a mark's name), unless that frame is this very block: as a place that
        point of the frame, as a length that part of the frame's length. Below 0: not understood. */
    double typedTime (const juce::String& text, bool asLength, const juce::String& forPlacement) const;
    juce::String setStart (const juce::String& placementId, double ms);
    juce::String setLength (const juce::String& placementId, double ms, double most);
    /** Stage 13c (a stretch block's typed length, above, changes its scale: `most` does not count for it).
        The scale of a block of notes: the block keeps its start and its part of the roll, and becomes that much
        longer or shorter. */
    juce::String setScale (const juce::String& placementId, double scale);
    /** The kind of a block of notes: stretch, or window. Nothing else changes. */
    bool setStretch (const juce::String& placementId, bool stretch);
    /** A dragged edge of a block, by its kind (`from`: the block as it was when the drag began; `byMs`: how far
        the edge has gone; `whole`: the length of its snippet, 0 when not known). A window block shows more or
        less of its snippet at its scale; a stretch block keeps its part and changes its scale, the other edge
        staying where it is. */
    static void dragStart (Placement& block, const Placement& from, double byMs, double whole);
    static void dragEnd (Placement& block, const Placement& from, double byMs, double whole);
    /** A typed scale: "1.5", "x1.5", "150 %", "3/2", "1,5". Below 0: not understood. */
    static double typedScale (const juce::String& text);
    static juce::String scaleText (double scale);
    juce::String setGain (const juce::String& placementId, double dB);
    juce::String setFades (const juce::String& placementId, double fadeInMs, double fadeOutMs);

    juce::String toJson() const;
    static juce::Result fromJson (const juce::String& text, Surface& result);

    static constexpr double shortestBlock = 10.0;      // ms
    /** Stage 13b.1, by Joost's word of 22 Dec: the fade each side of a cut gets, as in Projet, and the fade-out a new
        block of sound begins with. */
    static constexpr double standardFade = 5.0;        // ms
    /** Stage 13c: how far a block of notes can be stretched either way. */
    static constexpr double smallestScale = 0.01, largestScale = 100.0;
private:
    juce::String newId (const char* prefix) const;
};

} // namespace maket
