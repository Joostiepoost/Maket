// Spelling.h — which note and which accidental a pitch is drawn as.
//
// The rule is bach's own (`t_pitch::fromMC` in bach's source, `bach_pitch.cpp`,
// with the table that `fill_full_repr_talea_for_major_scale` gives for C major
// and the preference "auto"): the pitch is brought to the nearest step of the
// roll's grid, and every step of the grid has one fixed spelling. In an
// octave of eighth tones, from C:
//
//     C  +1/8  +1/4  +3/8  C#   then towards D:  -3/8  -1/4  -1/8  D ...
//     D ... up to +3/8, then Eb, and towards E: -3/8 -1/4 -1/8
//     E +1/8 +1/4, then F -1/8
//     F ... F#, G ... Ab, A ... Bb, B +1/8 +1/4, then C -1/8
//
// So the black keys are C#, Eb, F#, Ab, Bb, as bach writes them.
//
// Other keys than C major and a preference for sharps or flats are not
// here yet; none of Joost's rolls uses them.
//
// No interface code.

#pragma once

#include <JuceHeader.h>
#include <vector>

namespace maket::notation
{

struct Spelling
{
    int steps = 0;          // diatonic steps above middle C (6000 cents): D above it is 1, the B below it -1
    int alteration = 0;     // in eighths of a tone: 4 a sharp, -4 a flat, 2 a quarter tone up, 1 an eighth tone up

    bool operator== (const Spelling& o) const   { return steps == o.steps && alteration == o.alteration; }
};

/** `toneDivision`: steps per whole tone, as bach's attribute: 2 semitones,
    4 quarter tones, 8 eighth tones. Anything else is taken as 8. */
Spelling spell (double cents, int toneDivision = 8);

/** The cents of a spelled note: the way back, for tests. */
double centsOf (const Spelling&);

/** The same for a note whose pitch the file gives as a name (G#6, Bb4): bach keeps the letter that was named
    (`note_compute_approximation` in its source) and draws the accidental that leads from there to the pitch
    on the grid, so G#6 stays a G sharp where the pitch alone would be drawn as A flat. Without a name, with
    one that cannot be read, or when the note would need more than a double sharp or a double flat: as `spell`.
    (Until stage 4c.2 the limit was a sharp or a flat.) */
Spelling spellAs (const juce::String& pitchName, double cents, int toneDivision = 8);

/** The sign drawn for an alteration, as bach.roll draws it with its own font: an eighth tone is a natural
    with an arrow, a quarter tone the half sharp or the reversed flat, three eighths the quarter-tone sign
    with an arrow that points further away (half sharp with an arrow up, reversed flat with an arrow down).
    A natural note has no sign: in a roll bach gives every altered note its own accidental and never draws
    a natural (its "Classically" is, in a roll, "altered notes, no naturals"). */
enum class Accidental { none, naturalUp, quarterSharp, quarterSharpUp, sharp, naturalDown, quarterFlat, quarterFlatDown, flat,
                        // Stage 4c.2, for a spelling the composer chose: five eighths to a whole tone, either way.
                        sharpUp, sesquiSharp, sesquiSharpUp, doubleSharp, flatDown, sesquiFlat, sesquiFlatDown, doubleFlat };

Accidental accidentalOf (int alteration);

/** The note in words, for a list: "C5", "C5 sharp", "D5 three eighths flat" ... (middle C is C5, as in bach). */
juce::String spellingName (const Spelling&);

/** A short name: the letter and the octave, then what is left as a part of a tone with its sign: "F5 -1/8",
    "D3 +1/4", "B2 -3/8"; a plain sharp or flat is written as one: "C#5", "Eb4"; a natural note just "C5".
    (Joost's wish at the test of stage 4a: shorter than "B2 three eighths flat".) */
juce::String shortName (const Spelling&);

// --- Stage 4c.1: other spellings of the same pitch ---

/** The ways a pitch can be written, on the grid it is shown on, as bach's menu "Enharmonicity" offers them:
    first the automatic spelling (`spell`), then the natural note below and the one above with the sign that
    leads from there to the pitch, the smaller sign first. C sharp gives C sharp, D flat and B double sharp;
    D gives D, C double sharp and E double flat; E an eighth tone high gives that and F three eighths low.
    A neighbour that would need more than a whole tone (bach lists those too) is left out. Until stage 4c.2
    only signs up to a sharp or a flat were offered; Joost asked for the others, for scores that players read. */
std::vector<Spelling> spellings (double cents, int toneDivision = 8);

/** The name to keep with a note so that it is drawn as `drawn` (its letter and octave) and still stands for
    exactly `cents`, in bach's way of writing pitches: the letter, the signs, the octave. # and b are a sharp
    and a flat, q and d a quarter tone up and down, ^ and v an eighth tone up and down, and they add up:
    "Db5", "Cq5", "Fdv5" (F three eighths low), "Dbd5" (D three quarter tones low). Empty when `cents` does
    not lie on a step of eighth tones: such a pitch has no name, and no other spelling than the automatic one. */
juce::String pitchNameFor (const Spelling& drawn, double cents);

} // namespace maket::notation
