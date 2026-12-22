// MusicalTime.h — stage 11e: musical time in a roll, and re-barring.
//
// A roll is in linear time: every note has its place in milliseconds. The
// bars its markers draw (Bars.h) give every moment a second address: a bar,
// a beat, and a part of that beat. A roll "in musical time" is one whose
// notes are meant to keep that second address: they stand on a grid of note
// values inside the beats, and when a bar gets another tempo they go with it.
// The times in milliseconds stay what is stored and played; nothing else is
// added to a bach file than the markers with roles it already has.
//
// This file holds what that needs:
//
//  - the clock of the bars: every moment as a count of whole notes from the
//    first bar, and back (time runs evenly inside each beat, as in the
//    quantizer);
//  - the beat grid: the lines a list of note values ("1/16 1/12") draws in
//    every beat. A value that does not go into a beat a whole number of
//    times cuts it into the nearest number of equal parts, as the quantizer
//    does;
//  - a moment said and read as "bar 3, beat 2 + 1/16";
//  - the tempo of a bar changed with its notes: the bar gets longer or
//    shorter, what is in it keeps its place in the bar, and all that follows
//    moves along;
//  - re-barring: the same music under other time signatures, and under
//    another tempo if wanted (see `Rebar`).
//
// No interface code.

#pragma once

#include <JuceHeader.h>
#include <vector>

#include "Bars.h"
#include "Quantize.h"
#include "Roll.h"

namespace maket::musical
{

using quantize::Rational;

/** The clock of the bars: where every beat begins, in ms and in whole notes counted from the first bar. Before the
    first beat and after the last, time goes on at the pace of the nearest one. */
struct TimeMap
{
    std::vector<double> ms, wholes;         // one entry for the beginning of each beat, and one for the end of the last bar
    bool isEmpty() const                    { return ms.size() < 2; }
    double wholesAt (double ms) const;
    double msAt (double wholes) const;
};
TimeMap mapOf (const bars::Layout&);

/** Note values as they are typed for the grid: "1/16", "1/16 1/12" (commas allowed). Fails with a reason. */
juce::Result parseUnits (const juce::String& typed, std::vector<Rational>& units);
juce::String unitsText (const std::vector<Rational>& units);

/** The lines of the beat grid, in ms, in order: every beat of every bar, cut by each of the units, and the end of the
    last bar. Empty when there are no bars. */
std::vector<double> gridLines (const bars::Layout&, const std::vector<Rational>& units);

/** "bar 3, beat 2", "bar 3, beat 2 + 1/16" (the note value that lies between the beat and the moment), or
    "bar 3, beat 2 + 37 %" when no plain note value fits within half a millisecond. Empty outside the bars. */
juce::String placeText (const bars::Layout&, double ms);
/** Reads a place: "3" (the bar), "3 2" (bar and beat), "3 2 1/16" (and a note value after the beat); the words and
    signs of `placeText` are allowed. Fails with a reason. */
juce::Result parsePlace (const bars::Layout&, const juce::String& typed, double& ms);

/** What a change of the bars did to the notes. */
struct Moved
{
    int notes = 0;              // notes that begin or end at another time than before
    int lockedChords = 0;       // chords that stayed because they are locked (or their voice is)
    double largestMs = 0.0;     // the furthest a note's beginning went, among the notes inside the changed bars
    double afterMs = 0.0;       // what follows the changed bars moved by so much (+ later)
};

/** The tempo of the bar that begins at `marker`, typed as for `bars::setTempo` ("72", "1/8 144"), with its notes:
    the bar gets the length that tempo gives it, everything in it keeps its place in the bar, and all that follows
    (notes and markers) moves along. A tempo marker that stands at the bar's own bar line says the new tempo
    afterwards. Fails with a reason. */
juce::Result setTempo (Roll&, int marker, const juce::String& typed, Moved&);

/** Re-barring: the bars of a passage are taken out and new ones are drawn.

    `metres` is the row of time signatures the new bars get, in turn; it is repeated, or its last one goes on. When
    the passage does not end with a whole bar, the last bar gets the metre of what is left (2/4 after bars of 3/4).

    The tempo:
     - `asItSounds`: the new bar lines stand where the music reaches them now, so every note keeps its note value
       and (all but) its time. Where the old tempo changes inside a new bar, the bar gets division markers at its
       beats, so that every beat keeps its own time. A note moves only where the old tempo changes inside a beat.
     - `notesMove`: the new bars have one tempo; the notes keep their note values and so move in time, and what
       follows the passage moves along.
     - `notesStay`: the new bars have one tempo and are laid over the notes as they sound; the notes do not move
       and get other note values (quantize again). The only way for a roll that has no bars yet.

    `fromBar` and `toBar` are numbers of the bars as they are now; `toBar` 0: to the end. */
struct Rebar
{
    std::vector<bars::Metre> metres { bars::Metre() };
    bool repeat = true;
    enum class Tempo { asItSounds, notesMove, notesStay };
    Tempo tempo = Tempo::asItSounds;
    bars::Figure figure;            // the note value the tempo is counted in ...
    double perMinute = 60.0;        // ... and so many of them a minute
    int fromBar = 1, toBar = 0;
};

struct RebarFacts
{
    int firstBar = 1, lastBar = 0;      // the passage, in the numbers the bars had
    int barsBefore = 0, barsAfter = 0;  // how many bars it had and has
    bool toEnd = false;                 // it ran to the end of the music
    bool hadBars = true;
    juce::String metres;                // the row, as text
    juce::String lastMetre;             // the metre of the last bar when that is another one than the row gives (what was left)
    int barsWithDivisions = 0;          // bars that got division markers
    Rebar::Tempo tempo = Rebar::Tempo::asItSounds;
    juce::String tempoText;             // "1/4 = 72" for the two with a tempo
    Moved moved;
    /** A sentence or two for the bar under the roll. */
    juce::String remark() const;
};

/** "3/4", "3/4 2/4", "2+3/8 3/8" (commas allowed). Fails with a reason. */
juce::Result parseMetres (const juce::String& typed, std::vector<bars::Metre>& metres);
/** "all" or nothing (1 and 0), "5-12", "5 to 12", "5-" (from 5 to the end), "5" (that bar alone). Fails with a reason. */
juce::Result parseBarRange (const juce::String& typed, int& from, int& to);

juce::Result rebar (Roll&, const Rebar&, RebarFacts&);

} // namespace maket::musical
