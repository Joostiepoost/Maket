// Quantize.h — stage 11b: the quantizer, first part.
//
// Fits the notes of a roll into the bars its markers draw (Bars.h), the way
// bach.quantize does. The method is read from bach's own code (quantize.c):
//
//  - every beat of a bar is a "box" (a quarter in 3/4, a dotted quarter in
//    6/8, 3+2 in 5/8, or the bar's measure-division markers). Time inside a
//    box is spread evenly over what the box stands for, so the tempo of the
//    score follows the bar lines;
//  - a voice is cut at every moment something changes in it (a note begins,
//    a note ends), and at every box edge. Each piece is a rest or a chord;
//    a note that goes on over a cut is tied;
//  - a moment that stands closer to a box edge than a small part of the
//    smallest unit is laid on the edge ("box edge threshold");
//  - in each box all pieces become multiples of ONE smallest unit, chosen
//    for that box from the list (a sixteenth, a triplet eighth ...): units
//    are not mixed inside a box, as bach's "forbid" says, so no 15-tuplets
//    arise. The list can depend on how much happens in the box ("dynamic":
//    more events, finer units);
//  - "greedy" takes the unit that fits the first piece of the box best and
//    lays each cut on the nearest line of that grid; "exhaustive" tries
//    every unit and keeps the grid on which the lengths differ least from
//    the played ones (the least sum of squares, bach's Euclidean distance);
//  - a piece that gets no length disappears: a rest or the tied part of a
//    note simply goes; a whole note that gets no length is kept as a grace
//    note before the next piece (stage 11c refines small notes);
//  - each bar gets the tempo that makes its metre fill its time, rounded to
//    a number of decimals.
//
// The result is a measured voice per voice of the roll. `asScore` writes it
// as a bach.score (which bach.score opens, and which Maket's own reader of
// stage 11a.1 turns into a roll again, with the notes on the grid).
//
// Stage 11c, the second part, follows bach's code more closely still:
//
//  - the search itself is bach's: every length gets a few candidates (the
//    multiples of each unit around its own best one, "approximation width"),
//    and the pieces are taken one after the other, each judged with the error
//    the ones before left behind. "Greedy" keeps the first way that fills
//    the box; "exhaustive" walks on and keeps the way whose lengths differ
//    least. The order in which the pieces are taken is the "priority";
//  - small pieces: below a part of the smallest unit ("small notes
//    threshold") a piece is given up before the search, and so is the
//    shortest piece when no way fills the box. What happens to it is the
//    "small notes policy": deleted, merged into a neighbour, or kept as a
//    grace note, with bach's choices for which grace notes are dropped;
//  - "try to avoid grace notes": no piece may get no length in the search;
//  - "preserve synchronicities": all voices are cut together, so what
//    sounded together stays together;
//  - tempi: none, from tempo markers, one for each bar, or one for each beat,
//    rounded so that the rounding does not let the score drift
//    ("compensation").
//
// Not here: mixing units inside a box, several measures between two bar
// lines, "merge with repetitions" (a chord of Maket holds a note once).
//
// No interface code.

#pragma once

#include <JuceHeader.h>
#include <vector>

#include "Bars.h"
#include "Llll.h"
#include "Roll.h"

namespace maket::quantize
{

/** A part of a whole note, exact. */
struct Rational
{
    juce::int64 num = 0, den = 1;

    Rational() = default;
    Rational (juce::int64 n, juce::int64 d = 1);
    double value() const                        { return (double) num / (double) den; }
    bool isZero() const                         { return num == 0; }
    Rational operator+ (const Rational& o) const { return { num * o.den + o.num * den, den * o.den }; }
    Rational operator- (const Rational& o) const { return { num * o.den - o.num * den, den * o.den }; }
    Rational operator* (juce::int64 k) const     { return { num * k, den }; }
    bool operator== (const Rational& o) const    { return num == o.num && den == o.den; }
    bool operator!= (const Rational& o) const    { return ! (*this == o); }
    bool operator< (const Rational& o) const     { return num * o.den < o.num * den; }
    /** How many times `unit` goes into it; -1 when not a whole number of times. */
    juce::int64 timesOf (const Rational& unit) const;
    /** "3/16", "1". */
    juce::String text() const;
    /** From "1/16" or "1"; false when it is no positive part of a whole note. */
    static bool parse (const juce::String&, Rational&);
};

struct Settings
{
    // The smallest units. `dynamic`: the list depends on how many events a box holds for each whole note, as in
    // bach ("dynamic [ 1/16 1/12 ] 10 [ 1/16 1/24 ] 15 [ 1/32 1/24 ]": below 10 events the first list, below 15 the
    // second, else the third). Not dynamic: `units` everywhere.
    bool dynamic = true;
    std::vector<Rational> units { { 1, 16 }, { 1, 12 } };
    struct Step { std::vector<Rational> units; double below = 0.0; };     // `below` 0: the last one, for everything denser
    std::vector<Step> steps { { { { 1, 16 }, { 1, 12 } }, 10.0 }, { { { 1, 16 }, { 1, 24 } }, 15.0 }, { { { 1, 32 }, { 1, 24 } }, 0.0 } };

    // The search (bach: algorithm, quantizationpriority, approxwidth, maxiterations).
    enum class Algorithm { greedy, exhaustive, exhaustiveGreedyFirst };
    Algorithm algorithm = Algorithm::greedy;
    enum class Priority { linear, backwards, notesFirstDecreasing, notesFirstIncreasing, restsFirstDecreasing, restsFirstIncreasing };
    Priority priority = Priority::linear;
    int approxWidth = 2;            // so many multiples of a unit on each side of the nearest one are tried for a length
    int maxIterations = 0;          // tries for one box; 0: bach's own bound of 1000

    // Small pieces (bach: durthresh, boxedgetiedurthresh, smalleventshandling, mergingpolicy), in per cent of the
    // smallest unit of the box.
    double smallPercent = 5.0;      // a piece no longer than this is given up before the search
    double edgePercent = 20.0;      // the same for a rest or a tied piece at the edge of a box
    enum class SmallNotes { remove, merge, grace };
    SmallNotes smallNotes = SmallNotes::grace;
    enum class Merging { toNext, toPrevious, toSmallest, toBiggest, toBoth };
    Merging merging = Merging::toSmallest;       // where the time of a piece that is given up goes (and its notes, with `merge`)

    // Grace notes (bach: trytoavoidgrace, discardgrace, gracedeletethresh; grace rests are always dropped).
    bool avoidGrace = false;        // no piece may get no length in the search
    enum class DiscardGrace { never, tiedToNext, tiedToPrevious, tiedToBoth, tiedToEither, eachNoteTied };
    DiscardGrace discardGrace = DiscardGrace::eachNoteTied;
    double gracePercent = 2.5;      // a piece no longer than this never becomes a grace note

    bool sync = false;              // all voices cut together (bach: sync)

    // Tempi (bach: tempohandling, tempocompensation, tempodigits).
    enum class Tempi { none, fromTempoMarkers, fromBarLines, fromDivisions };
    Tempi tempi = Tempi::fromBarLines;
    enum class Compensation { atTempoChange, eachMeasure, eachDivision };
    Compensation compensation = Compensation::eachMeasure;
    int tempoDigits = 2;            // decimals of the tempi

    /** The units as bach writes them: "1/16 1/12", or "dynamic [ 1/16 1/12 ] 10 [ 1/16 1/24 ] 15 [ 1/32 1/24 ]". */
    juce::String unitsText() const;
    /** Reads that text (round or square brackets); fails with a reason, and then changes nothing. */
    juce::Result setUnits (const juce::String& text);
    /** The units for a box with that many events for each whole note. */
    const std::vector<Rational>& unitsFor (double density) const;
    /** The smallest unit of all. */
    Rational smallestUnit() const;

    /** All of it as an object of names and values (for a set of settings kept under a name), and back: what an
        object does not name stays as it is; a value that is none of the choices is passed over. */
    juce::var toVar() const;
    void fromVar (const juce::var&);
    /** The settings that differ from bach's own at the start, in words; empty when none does. */
    juce::String differencesText() const;
};

/** Settings kept under a name, in one file for all projects (beside the Edition memory). */
struct Sets
{
    struct Set { juce::String name; Settings settings; };
    std::vector<Set> sets;      // in the order of their names

    const Set* find (const juce::String& name) const;
    /** Keeps the settings under the name; the same name again (capitals aside) takes the place of the first. */
    void put (const juce::String& name, const Settings&);
    bool remove (const juce::String& name);
    juce::StringArray names() const;

    juce::String toText() const;
    void fromText (const juce::String&);
    void load (const juce::File&);
    bool save (const juce::File&) const;
};

/** A rest or a chord of the measured voice. */
struct Piece
{
    Rational length;                        // zero for a grace chord
    bool grace = false;
    struct Sounding { int chord = 0, note = 0; bool tiedOn = false; };     // a note of the roll, by its place in the voice; tied to the next piece
    std::vector<Sounding> notes;            // empty: a rest
    bool isRest() const                     { return notes.empty(); }
};

/** A tempo written in a measure. */
struct TempoMark
{
    Rational place;                         // from the start of the measure
    bars::Figure figure;                    // the note value it is counted in
    double value = 60.0;                    // rounded
};

struct Measure
{
    bars::Metre metre;
    bars::Figure figure;                    // the note value the tempo is counted in
    double tempo = 60.0;                    // of the whole bar, rounded
    std::vector<TempoMark> tempi;           // what the score writes in this measure (empty: the tempo goes on)
    std::vector<Rational> boxes;            // stage 11d: the beats it was cut in, in order (what each stands for) ...
    std::vector<double> boxMs;              // ... and where each begins in the roll
    double startMs = 0.0, endMs = 0.0;      // in the roll
    std::vector<Piece> pieces;
};

struct Facts
{
    int voices = 0, measures = 0, boxes = 0;
    int notes = 0;                  // of the roll
    int graceNotes = 0;             // notes that got no length and stand as grace notes
    int deletedNotes = 0;           // notes that got no length and are gone
    int mergedNotes = 0;            // notes that got no length and sound with a neighbour
    int boxesGivenUp = 0;           // boxes where no way was found until pieces were given up
    int tempi = 0;                  // tempi written
    double driftMs = 0.0;           // the score ends so much later (+) or earlier than the bars, by the rounding of the tempi
    int moved = 0;                  // notes whose beginning was moved by more than 1 ms
    double meanShiftMs = 0.0, maxShiftMs = 0.0;     // of the beginnings of the notes
    int maxShiftBar = 0;
    int boxesWithoutUnit = 0;       // no unit of the list divides the box: cut in equal parts near the smallest unit
    juce::StringArray unitsUsed;    // "1/16: 31 boxes", in the order of the list
    double leadMs = 0.0;            // the first measure begins so long before the start of the roll
    /** One or two sentences for the bar under the library. */
    juce::String remark() const;
};

struct Result
{
    std::vector<std::vector<Measure>> voices;       // the same measures in every voice
    Facts facts;
};

/** Fits every voice of the roll into its bars. Fails when the roll has no bar (no bar line or time signature
    marker) or no note. */
juce::Result quantize (const Roll&, const Settings&, Result&);

/** The result as a bach.score: the header of the roll (clefs, voice names, slot definitions ...), the markers that
    are no bar markers, and the measured voices. */
Llll asScore (const Roll&, const Result&);

/** The result as a roll again: the notes on the grid, the bars as markers (through the score reader of 11a.1). */
juce::Result asRoll (const Roll& source, const Result&, Roll& quantized, juce::StringArray& remarks);

/** The beginnings of the notes of a measured voice, as places in their measures: "3: 0 1/4 5/16" a measure.
    For laying two scores side by side. */
struct Attack { int measure = 0; Rational place; };
std::vector<Attack> attacksOf (const std::vector<Measure>& voice);
/** The same of a voice of a bach.score list (voice counted from 0); empty when it has none. */
std::vector<Attack> attacksOfScore (const Llll& score, int voice);

} // namespace maket::quantize
