// MusicXml.h — stage 11d: a quantized roll written as MusicXML, and a MusicXML
// file read as a roll.
//
// Writing. The quantizer (Quantize.h) gives every voice its measures, each a
// row of rests and chords whose lengths are exact parts of a whole note. A
// notation program wants more than lengths: note values, dots, ties, tuplets
// and beams. They are worked out here, beat by beat:
//
//  - a piece that lasts exactly one beat, or several whole beats that add up
//    to one plain or dotted value, is one note (a half note over two quarter
//    beats);
//  - inside a beat the cuts lie on a grid. When the grid divides the beat by
//    two, four, eight … (or a dotted beat by three, six …) the values are
//    plain; else the beat is a tuplet: 3 in the time of 2, 5 or 6 or 7 in the
//    time of 4, 9 in the time of 8 (in a dotted beat 6 and 12 are plain);
//  - a length that is no single value (five sixteenths) is cut at the
//    strongest place of the beat and tied;
//  - notes shorter than a quarter are beamed within their beat, and a rest
//    breaks the beam.
//
// Pitch. A note is written on the step and with the accidental the roll
// draws (Spelling.h; a note the file named keeps its letter), with the names
// MusicXML has for bach's signs (natural-up, quarter-sharp, sharp-down …) and
// the alteration as a real number of semitones, so that a pitch off the grid
// stays exact for a program that plays it. An accidental holds for its
// measure, as in a printed score. On a clef of several staves every note
// goes to the staff it lies on, also inside a chord (as bach's own MusicXML
// has it). Two notes of the roll that sound on one written pitch at once are
// one note head: a chord never holds the same note twice.
//
// What else is written: the tempi of the quantizer as metronome marks; the
// dynamics slot as marks and hairpins, at their places along the note; lyrics
// and the annotation; articulations and note heads, when the roll has such
// slots; the name in slot 1 as text over the staff where it changes, if
// wanted; a glide as glissando lines: every tied piece of a gliding note is
// written at the pitch the glide has there, with a line to the next, and a
// small note without a stem shows where the glide ends.
//
// Reading (Joost, 20 Dec 2026): a MusicXML file from MuseScore or Dorico
// comes in as a roll, as a bach.score does. Every part is a voice; a note
// gets the time its measure, its place and the tempi give it; tied notes
// become one note (through a grace note too, and a grace note tied to the
// note it leads to is one note that begins before the beat, as in bach); a
// grace note takes its time before the note it leads to, by bach's rule (an
// eighth of its written value times the grace note equivalent, at the tempo
// of that place); a part that sounds another pitch than it is written
// (a clarinet in B flat) is brought to the pitch that sounds; a part on
// several staves is one voice with a clef of several staves; the bars and
// tempi become markers, so that the roll shows them and a later
// quantize finds them; dynamics set the velocities and are kept in the
// dynamics slot; lyrics go to the lyrics slot; a glissando becomes a glide
// to the pitch of the note it leads to; words over the staff go to the
// annotation, and a single short word under it (cresc., dolce) to the
// dynamics. A file without a tempo comes in at a quarter = 120, as notation
// programs play it. A compressed file (.mxl) is opened as it is. Left
// behind: slurs, articulations, ornaments, chord symbols, repeats (a repeat
// is not played out: every measure comes once).
//
// No interface code.

#pragma once

#include <JuceHeader.h>

#include "../Model/Quantize.h"
#include "../Model/Roll.h"
#include "../Model/SlotPlan.h"

namespace maket::musicxml
{

// --- Writing ----------------------------------------------------------------------------

struct WriteOptions
{
    juce::String title;             // the work's title; empty: none
    int toneDivision = 8;           // the grid the roll is shown on: 2 semitones, 4 quarter tones, 8 eighth tones
    bool dynamics = true;           // the dynamics slot as marks and hairpins
    bool texts = true;              // lyrics and the annotation
    bool signs = true;              // articulations and note heads
    bool glides = true;             // glides as glissando lines
    bool technique = false;         // the name in slot 1 as text over the staff, where it changes
    bool date = true;               // the day of writing in the file (the checks leave it out)
};

/** What was written, for the line that tells of it. */
struct Written
{
    int parts = 0, measures = 0;
    int notes = 0;                  // notes of the roll that are in the score
    int heads = 0;                  // note heads written (a tied note has several)
    int rests = 0, ties = 0, tuplets = 0, graceNotes = 0;
    int marks = 0, hairpins = 0;    // of the dynamics
    int texts = 0;                  // lyrics, annotations, names of slot 1
    int signs = 0;                  // articulations and note heads
    int glides = 0;                 // notes written with glissando lines
    int glidesBent = 0;             // of them: with points between that the tied pieces do not show
    int tempi = 0;
    int divisions = 1;              // parts of a quarter note the lengths are counted in

    /** "MusicXML of 2 parts and 34 measures: 148 notes as 211 note heads, 63 ties, 12 tuplets …" */
    juce::String summary() const;
};

/** The quantized roll as the text of a MusicXML file (score-partwise, version 4.0). */
juce::String write (const Roll&, const quantize::Result&, const WriteOptions& = {}, Written* = nullptr);
juce::Result writeFile (const Roll&, const quantize::Result&, const juce::File&, const WriteOptions& = {}, Written* = nullptr);

/** The note values of one measure in a short text, for the checks: "4 8. 16 (3:2 8 8 8) r4"; a tie to the next
    piece of the same chord is "~", beams are left out. */
juce::String rhythmText (const quantize::Measure&);

// --- Reading ----------------------------------------------------------------------------

struct ReadOptions
{
    const slots::Plan* table = nullptr;     // the project's slot table; null: the standard one
    double graceEquivalent = 1.0 / 64.0;    // a grace note lasts an eighth of its written value times this, times 8,
                                            // as bach's "grace note equivalent": a small eighth note a 64th
    bool barMarkers = true;                 // the bars and tempi as markers
};

struct ReadFacts
{
    juce::String software;          // what wrote the file, as it says itself
    int parts = 0, measures = 0, notes = 0;
    int tiesJoined = 0, graceNotes = 0, tempi = 0;
    int microtones = 0;             // notes off the semitones
    int marks = 0;                  // dynamics kept
    int lyrics = 0, glides = 0;
    int repeats = 0;                // repeat signs and endings: not played out
    int transposed = 0;             // parts written at another pitch than they sound: brought to sounding pitch
    double lengthMs = 0.0;
    juce::StringArray leftBehind;   // "slurs", "articulations" …

    juce::String remark() const;
};

/** A file with the ending .musicxml or .mxl, or an .xml file that holds a score-partwise or score-timewise. */
bool looksLikeMusicXml (const juce::File&);
/** For a file chooser: "*.musicxml;*.mxl;*.xml". */
juce::String pattern();

/** A roll from the text of a MusicXML file. */
juce::Result read (const juce::String& xmlText, Roll&, const ReadOptions& = {}, ReadFacts* = nullptr);
/** From a file, plain or compressed. `remarks` gets one line that tells what was done. */
juce::Result readFile (const juce::File&, Roll&, juce::StringArray& remarks, const ReadOptions& = {}, ReadFacts* = nullptr);

} // namespace maket::musicxml
