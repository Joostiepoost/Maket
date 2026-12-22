// ProportionStrip.h — the proportion strip as it is kept: which frame it
// measures, its divisions and series, and its named marks.
//
// Stage 13a built the strip for the build surface; stage 13a.2 brings it to
// the edition view as well, so what both share stands here. A surface keeps
// one strip (Surface::strip, in its own file), a snippet of notes keeps one
// (SnippetInfo::proportions, in the project's file). What a frame *is*
// differs: on the surface the whole surface, a span or a block; in a roll the
// whole snippet, a span or the stretch of the notes that were selected. The
// place that owns the strip works the frame out (`ProportionFrame`); the
// marks, the divisions and the reading and writing are the same for both.
// No interface code.

#pragma once

#include <JuceHeader.h>
#include <functional>
#include <optional>
#include <vector>

#include "Proportion.h"

namespace maket
{

/** A named point of a frame of the proportion strip. It belongs to one frame and follows it. */
struct ProportionMark
{
    juce::String id, name;
    juce::String frame = "surface";     // the key of its frame: "surface", "span", the id of a block; in a roll "snippet", "span", "notes"
    juce::String expression;            // its proportion as typed, or as a drag left it: "3/11", "0.381966"
    double position = 0.0;              // the same as a number: 0 the start of the frame, 1 its end
};

/** A frame as it lies now. */
struct ProportionFrame
{
    juce::String key = "surface";       // as ProportionStrip::frame
    double start = 0.0, length = 0.0;   // ms
    bool isValid() const                { return length > 1.0e-9; }
    double end() const                  { return start + length; }
    double at (double proportion) const { return start + proportion * length; }
    double proportionOf (double ms) const   { return isValid() ? (ms - start) / length : 0.0; }
};

/** The proportion strip under a time ruler: one frame, cut into fractions. */
struct ProportionStrip
{
    bool shown = true;
    juce::String frame = "surface";     // what is measured (see ProportionMark::frame); a roll's strip begins with "snippet"
    double surfaceLength = 0.0;         // ms, the length of the whole when it is set; 0: as far as the blocks (or the notes) reach
    double spanStart = 0.0, spanEnd = 0.0;      // ms
    double notesStart = 0.0, notesEnd = 0.0;    // ms: stage 13a.2, the stretch of the notes that were taken as the frame of a roll
    juce::String notesName;                     // ... and what they were: "1 note", "5 notes"
    juce::Array<double> denominators;   // of the divisions; 2 to 20 in a new strip
    bool finer = true;                  // finer divisions join as the zoom makes room for them
    juce::String series;                // "golden:2;fibonacci:13" (see Proportion.h)
    bool snap = true;                   // blocks, notes and marks catch on its lines
    std::vector<ProportionMark> marks;

    ProportionStrip();

    /** A span or a stretch of notes shorter than this is none. */
    static constexpr double shortest = 10.0;       // ms

    // --- The frames both places have ---
    bool hasSpan() const                    { return spanEnd - spanStart >= shortest; }
    bool hasNotes() const                   { return notesEnd - notesStart >= shortest; }
    void frameSpan (double fromMs, double toMs);
    void frameNotes (double fromMs, double toMs, const juce::String& what);
    /** The frame of a roll's strip as it lies now: the span, the notes that were taken, or the whole snippet from
        0 to `reach` (the set length when there is one). A span or notes that are too short give the whole. */
    ProportionFrame frameInRoll (double reach) const;

    // --- Marks. `frameKey` is the key of the frame the strip has now. ---
    std::vector<const ProportionMark*> marksOf (const juce::String& frameKey) const;
    ProportionMark* findMark (const juce::String& markId);
    const ProportionMark* findMark (const juce::String& markId) const;
    juce::String freeMarkName (const juce::String& frameKey, const juce::String& prefix) const;
    /** A new mark of that frame. An empty name gives the next free one ("m1", "m2" ...). Null when the name is not a
        mark's name or is taken. */
    ProportionMark* addMark (const juce::String& frameKey, const juce::String& markName, double position);
    /** Stage 13b. A proportion as it is typed for a mark, worked out for the frame `key` without making a mark:
        "1/3", "27.3%", "golden", or with marks of that frame, "a1 + 1/12". Nothing when it is not one. */
    std::optional<double> proportionTyped (const juce::String& key, const juce::String& expression) const;
    /** A mark's proportion as typed ("3/11", "golden", "a1 + 1/12": other marks of its frame can be named). Fails
        with the reason, and then nothing changes. */
    juce::Result setMark (const juce::String& markId, const juce::String& expression);
    void moveMark (const juce::String& markId, double position);
    juce::Result renameMark (const juce::String& markId, const juce::String& newName);
    void removeMark (const juce::String& markId);
    void removeMarksOf (const juce::String& frameKey);
    /** Marks between the parts of a ratio ("2:3:5:8" gives three), named prefix1, prefix2 ... Returns how many; 0
        when the ratio is not one. */
    int splitIntoMarks (const juce::String& frameKey, const juce::String& ratio, const juce::String& prefix);

    /** The lines of the strip in ms for that frame, at this zoom: the frame's two ends, divisions, series, marks. */
    std::vector<double> times (const ProportionFrame&, double pixelsPerMs) const;
    /** The divisions and series alone, in ms: what catches after everything else. */
    std::vector<double> lines (const ProportionFrame&, double pixelsPerMs) const;

    // --- Kept as JSON ---
    juce::var toVar() const;
    /** Reads what `toVar` wrote. `frameIsThere` says whether a frame key still names something (a block that is
        gone does not); a mark of a frame that is gone is left out, and such a frame of the strip becomes `whole`. */
    void readVar (const juce::var&, const juce::String& whole, const std::function<bool (const juce::String& frameKey)>& frameIsThere);

    bool operator== (const ProportionStrip&) const;
    bool operator!= (const ProportionStrip& o) const    { return ! (*this == o); }

private:
    void settleMarks (const juce::String& frameKey);        // marks that name other marks follow them
};

/** A time as it is typed: 12'00", 12:00, 1'05.455", 1:05.455, or a number of seconds (65.455). In ms; -1 when it is
    none of these. */
double timeFromText (const juce::String& text);

/** Snapping: `ms` goes to the nearest of `targets` that lies within `reach` of it, else it stays.
    `caught` (when given) gets that target, or -1 when none was near. */
double snapTime (double ms, const std::vector<double>& targets, double reach, double* caught = nullptr);

/** What a dragged stretch catches on (a block, or the notes that are moved together). `holds` catch first, within
    `reach`; the strip's `lines` after them, within three quarters of it. The start and the end are both tried, and
    the nearer catch wins. */
struct Catch
{
    double shift = 0.0;         // ms to add to the stretch
    double at = -1.0;           // where it caught; -1 when nothing was near
    bool end = false;           // the end caught, not the start
    bool caught() const         { return at >= 0.0; }
};
Catch catchStretch (double start, double end, const std::vector<double>& holds, const std::vector<double>& lines, double reach);
/** The same for one time (an edge, a marker, the playhead). */
Catch catchTime (double ms, const std::vector<double>& holds, const std::vector<double>& lines, double reach);

} // namespace maket
