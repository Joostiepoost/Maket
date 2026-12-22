// Bars.h — stage 11a: the bars a roll's markers draw.
//
// Joost draws his bars in the roll with markers that have a role (bar line,
// time signature, measure division, measure subdivision, tempo), and
// bach.quantize derives the measures and a tempo for each from them ("auto"
// as its measureinfo). This file works out the same bars, by the rules of
// bach's own code (quantize.c, `markers_to_measureinfo_and_rat_durations`,
// with bach.quantize's settings as they stand when the object is made: the
// tempi set from the bar lines, one measure between two bar lines):
//
//  - a bar begins at every marker that is a bar line or a time signature and
//    lasts until the next one; a time signature counts from its marker on,
//    and before the first one the metre is 4/4;
//  - measure-division markers inside a bar cut it into that many equal parts
//    of the metre; subdivision markers that give the parts unequal counts make
//    a metre in groups (2+3), when the counts fit the metre's upper number;
//  - without division markers the beats are the metre's own (bach's "boxes":
//    quarters in 3/4, dotted quarters in 6/8, 3+2 in 5/8) spread evenly;
//  - the tempo of a bar is what makes the metre fill it, counted in the
//    metre's beat;
//  - the first bar marker rarely stands at 0: when it stands further in than
//    a fifth of a beat, bars of the first bar's length are laid before it
//    back to the start (the first may begin before 0); else the first bar
//    begins at 0;
//  - the last bar marker has no bar line after it: its bar lasts as long as
//    the tempo before it says (a tempo marker that stands at or after the bar
//    marker before it, else the tempo of the bar before it, else 60 for a
//    quarter), and bars of that length follow until the last note has ended.
//
// The quantizer of stage 11b reads its bars from here. No interface code.

#pragma once

#include <JuceHeader.h>
#include <vector>

#include "Roll.h"

namespace maket::bars
{

/** A part of a whole note: 1/4 a quarter, 3/8 a dotted quarter. */
struct Figure
{
    int num = 1, den = 4;
    double whole() const                { return (double) num / (double) den; }
    bool operator== (const Figure& o) const { return num * o.den == o.num * den; }
    juce::String text() const           { return juce::String (num) + "/" + juce::String (den); }
};

struct Metre
{
    std::vector<int> groups { 4 };      // the upper number, in its groups: { 3 } for 3/4, { 2, 3 } for 2+3/8
    int lower = 4;

    int upper() const;
    double whole() const                { return (double) upper() / (double) lower; }    // its length in whole notes
    /** "3/4", "2+3/8". */
    juce::String text() const;
    /** The beats bach gives it (its beaming boxes), in the order of the bar. */
    std::vector<Figure> beats() const;
    /** The note value its tempo is counted in (bach: `ts_to_division`). */
    Figure beat() const;
    bool operator== (const Metre& o) const  { return groups == o.groups && lower == o.lower; }
    bool operator!= (const Metre& o) const  { return ! (*this == o); }
};

/** A time signature as a marker holds it: [ 3 4 ], [ [ 2 3 ] 8 ]. False when the content is none. */
bool metreOf (const Marker&, Metre&);
/** A tempo as a marker holds it: [ 1/4 60 ] or [ 60 ] (then counted in `beat`). False when the content is none. */
bool tempoOf (const Marker&, Figure& figure, double& perMinute, const Figure& beat);

struct Beat
{
    double ms = 0.0;        // where it begins
    Figure length;          // what it stands for
    bool marked = false;    // a division marker stands there (the first beat: the bar's own marker)
};

struct Bar
{
    enum class Kind
    {
        drawn,      // between two bar markers
        open,       // from the last bar marker on: its length comes from the tempo
        before,     // laid before the first bar marker, back to the start
        after       // follows the last bar, until the last note has ended
    };

    int number = 1;                 // counted from 1 over all bars, as the measures of the score will be
    Kind kind = Kind::drawn;
    double start = 0.0, end = 0.0;  // ms; a bar laid before the first marker may begin before 0
    int marker = -1;                // the marker it begins at, by its place in the roll's list; -1 for a bar no marker begins
    Metre metre;
    bool metreShown = false;        // the first bar, and every bar whose metre is another than the one before it
    Figure figure;                  // the note value the tempo is counted in
    double tempo = 60.0;            // so many of them a minute
    std::vector<Beat> beats;        // the first one at the bar's start
    std::vector<double> subdivisions;   // where subdivision markers stand in it

    double length() const           { return end - start; }
    /** Its tempo counted in quarters. */
    double quarterTempo() const     { return tempo * figure.whole() * 4.0; }
    /** "1/4 = 49.9" (one decimal; none when it is a whole number). */
    juce::String tempoText() const;
};

struct Layout
{
    std::vector<Bar> bars;

    bool isEmpty() const            { return bars.empty(); }
    /** The bar that holds that time; null before the first and after the last. */
    const Bar* at (double ms) const;
    /** The bar that begins at that marker; null when none does. */
    const Bar* ofMarker (int marker) const;
    /** How many bars a marker begins. */
    int numDrawn() const;
};

/** The bars of a roll, as far as its last note (and its last marker). Empty when no marker is a bar line or a time
    signature. */
Layout layout (const Roll&);
/** The same, as far as `until` ms. */
Layout layout (const Roll&, double until);

/** "Bar 5 of 34: 3/4, 1/4 = 49.9, 3607 ms" for the bar that begins at that marker; empty when none does. */
juce::String describe (const Layout&, int marker);

/** A tempo as it is typed: "60" (counted in `own`), "1/8 72", "1/8 = 72". Fails with a reason. */
juce::Result parseTempo (const juce::String& typed, const Figure& own, Figure& figure, double& perMinute);

/** Gives the bar that begins at `marker` the tempo `perMinute` (counted in the bar's own beat, or in `figure` when
    that is given as "1/8"): the bar marker after it goes to where the bar then ends, alone. Fails with a reason:
    no bar begins there, no bar marker follows it, the tempo is none. Returns through `moved` where that marker
    stands in the list afterwards. */
juce::Result setTempo (Roll&, int marker, const juce::String& typed, int* moved = nullptr);

} // namespace maket::bars
