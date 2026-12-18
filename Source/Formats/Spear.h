// Spear.h — stage 10c: SPEAR analyses, read as notes and written as partials.
//
// SPEAR (Michael Klingbeil's program for sinusoidal analysis) keeps a sound as
// partials: lines of frequency and amplitude over time. It exports them as
// text, in two formats, and as SDIF. Maket reads all three:
//
//   par-text-partials-format   a partial after the other, each with its points (time, frequency, amplitude)
//   par-text-frame-format      a frame after the other, each with the partials that sound at that time
//   SDIF                       frames of the kinds 1TRC and RBEP (also 1HRM): index, frequency, amplitude, phase
//
// A partial becomes a note in one of three ways, which come from Mikrolab
// (`partialsToVoice`, read on 18 Dec 2026; the ways are its own, the code is
// written anew):
//
//   notes      a note for each partial, from its first point to its last
//   segments   a partial is cut wherever its pitch leaves the pitch it had so far by more than
//              half a semitone, and every piece is a note
//   chords     the analysis is looked at every so many milliseconds; the loudest partials of that
//              moment are a chord of that length
//
// What a note gets, in the first two ways:
//   pitch      by the project's standard pitch, so that a partial of 440 Hz sounds at 440 Hz.
//              With "glides": a partial that stays within 10 cents of its mean is a note on that
//              mean; one that moves more is a note with a glide, thinned to 5 cents. Without: the
//              mean pitch, weighted by loudness (Mikrolab's way).
//   velocity   from the partial's loudest point, measured in dB under the loudest point of the
//              whole analysis: 0 dB is 127, the softest that is still taken is 1.
//   level      the course of its amplitude as the curve of slot 2, measured in dB under the
//              partial's own loudest point (its top is the top of the slot), thinned.
//
// Two limits keep small things out: partials shorter than so many ms, and
// partials whose loudest point lies more than so many dB under the loudest of
// all. A third keeps a roll workable: at most so many notes, the strongest
// staying.
//
// Writing gives the partials text format: a partial for each note, a point
// every 10 ms, its frequency from the pitch and the glide, its amplitude from
// the velocity and the curve of slot 2.

#pragma once

#include <juce_core/juce_core.h>

#include "../Model/Roll.h"
#include "../Model/SlotPlan.h"

namespace maket::spear
{

/** True for a file that is a SPEAR analysis: a text that begins with one of the two format lines, or an SDIF file. */
bool looksLikeAnalysis (const juce::File&);
juce::String pattern();     // "*.sdif" (the text formats are .txt files)

struct Partial
{
    std::vector<double> times;      // ms
    std::vector<double> freqs;      // Hz
    std::vector<double> amps;       // as the file has them (linear)
};

struct Analysis
{
    std::vector<Partial> partials;
    juce::String format;            // "text, partials", "text, frames", "SDIF 1TRC", "SDIF RBEP"
    double frameMs = 10.0;          // the usual distance between two points of a partial
    double loudest = 0.0;           // the largest amplitude of all
    double lengthMs = 0.0;
    int points = 0;
};

juce::Result readAnalysisText (const char* text, size_t bytes, Analysis&);
juce::Result readAnalysisSdif (const void* data, size_t bytes, Analysis&);
juce::Result readAnalysis (const juce::File&, Analysis&);

enum class Way { notes, segments, chords };
juce::String nameOf (Way);              // "notes", "segments", "chords"
Way wayNamed (const juce::String&);     // (anything else: notes)

struct Options
{
    Way way = Way::notes;
    bool glides = true;             // a partial whose pitch moves is a note with a glide
    double shortestMs = 50.0;       // partials (or pieces) shorter than this are left out
    double softestDb = -60.0;       // partials whose loudest point lies lower than this under the loudest of all are left out
    int mostNotes = 1000;           // at most so many notes, the strongest staying; 0: all
    double chordStepMs = 100.0;     // chords: a chord every so many ms
    int mostPerChord = 12;          // chords: the loudest so many of each moment
    double splitCents = 50.0;       // segments: a new note where the pitch leaves its mean so far by more than this
    double stillCents = 10.0;       // glides: a partial that stays within this of its mean is a plain note
    double glideCents = 5.0;        // glides: how far a thinned glide may lie from the partial
    double levelTolerance = 0.02;   // how far a thinned level curve may lie from the partial, of the slot's height
    double standardPitch = 440.0;
    int voices = 1;                 // stage 10e: the notes spread over so many voices (1 to 16) by register: bands of equal width in pitch
                                    // between the lowest and the highest note, the first voice the highest band
    const slots::Plan* table = nullptr;     // the slot table the roll gets (null: Maket's own)
};

struct Facts
{
    juce::String format;
    Way way = Way::notes;
    int partials = 0, points = 0, notes = 0;
    int tooShort = 0, tooSoft = 0, overTheMost = 0;
    int glides = 0, curves = 0, chords = 0;
    double lengthMs = 0.0;
    std::vector<int> perVoice;          // stage 10e: with more voices than one, the notes of each, from the first (the highest band)
    double bandCents = 0.0;             //            and the width of a band

    juce::String remark() const;        // one or two sentences, never empty
};

/** The analysis as a roll: one voice, "Partials", or `options.voices` voices by register, "Partials 1" (the highest) to
    "Partials n". Fails with a sentence when no note is left. */
juce::Result toRoll (const Analysis&, const Options&, Roll&, Facts* = nullptr);
juce::Result readFile (const juce::File&, Roll&, juce::StringArray& remarks, const Options& = {}, Facts* = nullptr);

// --- Writing ---

struct WritePlan
{
    bool whatPlays = true;          // muted notes, chords and voices are left out, and with a solo only that is written
    double stepMs = 10.0;           // a point every so many ms
    double standardPitch = 440.0;
    double loudest = 0.1;           // the amplitude of a note of velocity 127 at the top of its level curve
    double rangeDb = 60.0;          // velocity 1, and the bottom of the level curve, lie so many dB lower
};

struct Written
{
    int partials = 0, points = 0;
    int slotsLeftOut = 0;           // notes with content in other slots than 2
    double lengthMs = 0.0;
    juce::String summary() const;
};

/** The roll as text in SPEAR's partials format: a partial for each note. */
juce::Result write (const Roll&, const WritePlan&, juce::String& text, Written* = nullptr);
juce::Result writeFile (const Roll&, const WritePlan&, const juce::File&, Written* = nullptr);

} // namespace maket::spear
