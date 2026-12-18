// OpenMusic.h — stage 10b: OpenMusic instances (.omi), read and written.
//
// An instance file is what OpenMusic writes when the content of an editor is
// exported ("Save the instance of this editor"): Lisp text that builds the
// object again when OpenMusic loads it. Maket reads and writes two kinds: a
// chord-seq, and a multi-seq (several chord-seqs under each other).
//
// Reading understands the small part of Lisp such a file uses: lists, quoted
// lists, numbers, strings and comments. It looks for the forms that make a
// chord-seq and takes their lists; it never runs anything.
//
// What a chord-seq carries, and what a roll gets of it:
//   lmidic    the pitches in midicents, a list for each chord     the notes' cents (OpenMusic's 6000 is Maket's 6000)
//   lonset    the onsets in ms; one more value is the end          the chords' onsets
//   ldur      the durations in ms, by chord or by note
//   lvel      the velocities, by chord or by note
//   loffset   a note's own delay after its chord's onset           the note stands at onset + offset
//   lchan     MIDI channels                                        counted and told, not kept
//   legato    0, or durations as a percentage of the time to the next chord
//   approx    the scale OpenMusic shows the pitches on             kept with the voice (Voice::omGrid), written back as found
//
// `approx` is a key into OpenMusic's list of scales (scales.lisp, *scales-list*):
// 2 is "12 EDO_#" (semitones), 4 "24 EDO_#" (quarter tones), 8 "48 EDO_om"
// (eighth tones, OpenMusic's own signs), 480.0 "48 EDO_#" and 480.1 "48 EDO_b"
// (eighth tones again, as 48 equal steps with sharps or flats). The pitches
// themselves are free cents whatever the scale: it decides how they are drawn.
//
// Writing follows OpenMusic's own save code (chordseq.lisp, extras.lisp,
// save.lisp, read on 18 Dec 2026; nothing of it is copied, the form of the text
// is). A roll of one voice is a chord-seq, of more a multi-seq. A chord-seq
// has no place for glides, slots or markers: they are left out and counted.
// OpenMusic counts in whole cents and whole milliseconds: values are rounded.

#pragma once

#include <juce_core/juce_core.h>

#include "../Model/Roll.h"
#include "../Model/SlotPlan.h"

namespace maket::openmusic
{

/** True for a file that is an OpenMusic instance: by its ending (.omi), or by what it says. */
bool looksLikeInstance (const juce::File&);
juce::String pattern();     // "*.omi"

// --- OpenMusic's scales ---

struct Grid
{
    juce::String value;     // as OpenMusic writes it: "2", "480.0"
    juce::String name;      // OpenMusic's own name: "12 EDO_#"
    int steps = 12;         // equal steps to the octave
};
/** All of OpenMusic's scales, in its own order. */
const std::vector<Grid>& grids();
/** The scale of that value, or null when OpenMusic has none of it (it then shows semitones). */
const Grid* gridOf (const juce::String& value);
/** "48 EDO_# (480.0)"; for a value OpenMusic does not know: "480.5 (no scale of OpenMusic: shown in semitones)". */
juce::String gridInWords (const juce::String& value);
/** The coarsest of semitones (2), quarter tones (4) and eighth tones (8) that holds every pitch of the voice to a cent; 8 when none does. */
juce::String gridByPitches (const Voice&);

// --- Reading ---

struct ReadOptions
{
    const slots::Plan* table = nullptr;     // the slot table the roll gets (null: Maket's own)
};

struct ReadFacts
{
    juce::String kind;                      // "chord-seq" or "multi-seq"
    int voices = 0, chords = 0, notes = 0;  // (chords as OpenMusic has them)
    juce::StringArray grids;                // the approx of each voice, as found
    int notesWithOffset = 0;                // notes that stood after their chord's onset
    int voicesWithLegato = 0;
    juce::Array<int> channels;              // the MIDI channels the notes named, sorted
    double lengthMs = 0.0;

    /** One sentence on what was read and what the roll does not keep; never empty. */
    juce::String remark() const;
};

/** Reads the text of an instance into a roll: a voice for each chord-seq. */
juce::Result read (const juce::String& text, Roll&, const ReadOptions& = {}, ReadFacts* = nullptr);
juce::Result readFile (const juce::File&, Roll&, juce::StringArray& remarks, const ReadOptions& = {}, ReadFacts* = nullptr);

// --- Writing ---

struct WritePlan
{
    bool whatPlays = true;      // muted notes, chords and voices are left out, and with a solo only that is written
    juce::String grid;          // empty: each voice's own (as it came from OpenMusic, else by its pitches); else this approx for every voice
    juce::String version = "8.0";       // the version of OpenMusic the header names
};

struct Written
{
    juce::String kind;          // "chord-seq" or "multi-seq"
    int voices = 0, chords = 0, notes = 0;
    juce::StringArray grids;    // the approx each written voice got
    int pitchesRounded = 0;     // notes whose pitch was no whole cent
    int timesRounded = 0;       // onsets or durations that were no whole millisecond
    int glides = 0;             // notes whose glide is left out
    int slots = 0;              // notes with content in a slot, left out
    int markers = 0;            // the roll's markers, left out
    double lengthMs = 0.0;

    juce::String summary() const;
};

/** The roll as the text of an instance. Fails with a sentence when no note would be in it. */
juce::Result write (const Roll&, const WritePlan&, juce::String& text, Written* = nullptr);
juce::Result writeFile (const Roll&, const WritePlan&, const juce::File&, Written* = nullptr);

} // namespace maket::openmusic
