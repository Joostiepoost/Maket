// BachScore.h — stage 11a.1: a bach.score turned into a roll.
//
// A bach.score holds measured music: voices of measures, each measure with a
// time signature and tempi, each chord with a duration as a part of a whole
// note, ties from note to note, grace chords. Its "gathered syntax", as bach
// saves it:
//
//   score  [ header entry ] ...  [ voice ] [ voice ] ...
//   voice:    [ measure measure ... flag ]
//   measure:  [ [ [ 3 4 ] [ tempi ] specifications ] chords-and-levels ... flag ]
//   level:    [ [ leveltype n ] chord-or-level ... ]      (the rhythmic tree: beams and tuplets)
//   grace:    [ g chord-or-level ... ]
//   chord:    [ 1/8  note note ...  [ name ... ]  flag ]   (a rest: a negative duration, no notes)
//   note:     [ cents velocity tie  [ breakpoints ... ] [ slots ... ] ...  flag ]
//   tempo:    [ 60 ]  or  [ 3/8 40 ]  or  [ 1/4 72 1/2 ]  or  [ 1/4 72 1/2 1 ]
//             (figure, value, where in the measure, 1: it moves towards the next tempo)
//
// Maket works in proportional time, so a score comes in as a roll (Joost,
// 15 Dec 2026: "bach.score items become rolls on import"). Every chord gets
// the time bach itself gives it when it plays the score, by bach's rules
// (read from its code: `get_rat_durations_sec_between_timepoints` and
// `calculate_all_chords_remaining_onsets`):
//
// - a duration is a part of a whole note, and a whole note lasts 240 / tempo
//   seconds, the tempo counted in quarters a minute;
// - a tempo counts from its place on; before the first one, the first one
//   counts (60 when the voice has none);
// - between a tempo marked to move and the next one, the time a whole note
//   takes changes evenly (bach: "linear in 1/tau");
// - tied notes become one note, as long as all of them together;
// - grace chords take their time before the chord they lead to: a grace
//   note counts as an eighth of its written value times bach's "grace note
//   equivalent" (1/64 by default), at the tempo of that place.
//
// The bars are kept as markers, so that the roll shows them (stage 11a) and
// a later quantize finds them: a time signature marker where the metre is
// set or changes, a bar line marker at every other bar and at the end, a
// tempo marker at every tempo. The score's own markers are kept, those tied
// to a place in a measure at the time of that place.
//
// What is left behind: the rhythmic tree (beams, tuplet brackets),
// articulations, measure widths and bar line kinds: a roll has none of them.
//
// No interface code.

#pragma once

#include <JuceHeader.h>
#include "../Model/Llll.h"
#include "../Model/Roll.h"

namespace maket::score
{

struct Options
{
    bool barMarkers = true;             // the bars and tempi of the first voice as markers
    double graceEquivalent = 1.0 / 64.0;   // bach's "grace note equivalent"
};

/** What a conversion met, for the remark that tells of it. */
struct Facts
{
    int voices = 0, measures = 0, chords = 0, notes = 0;
    int tiesJoined = 0;         // notes that went into the note before them
    int tiesOpen = 0;           // a tie with no note of that pitch after it
    int graceChords = 0;
    int tempi = 0;              // in the first voice
    int moving = 0;             // tempi that move towards the next one
    int articulations = 0;      // left behind
    bool voicesDiffer = false;  // another voice has other bars or tempi than the first (the markers follow the first)
    double lengthMs = 0.0;

    /** "A bach.score of 3 voices and 12 measures, turned into a roll: 148 notes, 9 ties joined, 4 grace chords; 2 tempi. …" */
    juce::String remark() const;
};

/** True for a list that begins with the word `score`. */
bool looksLikeScore (const Llll& content);

/** The score as the list of a bach.roll (`roll`, the header entries, the voices), which `readBachRoll` reads.
    The bar markers are not in it: `read` adds them. Fails when a voice, measure or chord is not in bach's form. */
juce::Result asRollList (const Llll& scoreContent, Llll& rollList, std::vector<Marker>& barMarkers, Facts& facts, const Options& options = {});

/** A Roll from a bach.score list. `remarks` gets one line that tells what was done. */
juce::Result read (const Llll& scoreContent, Roll& roll, juce::StringArray& remarks, Facts* facts = nullptr, const Options& options = {});

} // namespace maket::score
