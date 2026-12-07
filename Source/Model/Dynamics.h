// Dynamics.h — stage 4e.6: the dynamics, the lyrics and the annotation of a
// chord, as bach.roll keeps them: in slots of the chord's notes.
//
// Dynamics are a row of marks ("mp", "ff", "sfz", "o" for niente, or words
// such as "sub." and "cresc.") with a hairpin from each mark to the next:
// "p< f> o" is piano, a crescendo to forte, a diminuendo to nothing. bach
// writes them as text when they are typed and as lists in the file; both
// are read here, and the file form is written as bach saves it.
//
// The marks lie along the note that bears them: the first at its start, the
// last at its end, the others evenly between (or at a place given as a
// number from 0 to 1 before the mark). A hairpin after the last mark runs
// on to the next chord of the voice that has dynamics.
//
// Lyrics and the annotation are plain text slots; what makes them more than
// a slot is that they are drawn under and over the staff and typed there.
//
// No interface code.

#pragma once

#include <JuceHeader.h>
#include <vector>

#include "Roll.h"
#include "RollEdit.h"

namespace maket::dynamics
{

enum class Hairpin { none, crescendo, crescendoExp, diminuendo, diminuendoExp, crescendoDashed, diminuendoDashed, dashed };

/** bach's sign for a hairpin: "<", "<<", ">", ">>", "_<_", "_>_", "_", and "=" for none. */
juce::String hairpinSign (Hairpin);
Hairpin hairpinOf (const juce::String& sign);
/** 1 for a crescendo of any kind, -1 for a diminuendo, 0 otherwise. */
int direction (Hairpin);

struct Mark
{
    enum class At { automatic, manual, breakpoint };

    juce::StringArray words;        // "mp"; "sub." and "p"; none at all for bach's placeholder "|"
    At at = At::automatic;
    double position = 0.0;          // manual: from 0 (the note's start) to 1 (its end)
    int breakpoint = 0;             // breakpoint: which glide point of the note it stands at, from 1
    Hairpin toNext = Hairpin::none;
};

struct Dynamics
{
    std::vector<Mark> marks;
    bool isEmpty() const            { return marks.empty(); }
};

/** What is typed: "mp", "p< f", "0.3 mf> o", "sub. p", "pp<<" (bach's `dynamics_from_textbuf`). */
Dynamics parse (const juce::String& typed);
/** The same as text, as bach shows it in the field: marks and hairpins with spaces between. */
juce::String toText (const Dynamics&);
/** From a slot: the lists bach saves ("[auto mp <] [auto ff =]"), or plain text. */
Dynamics fromContent (const Llll& content);
/** For a slot, as bach saves it. */
Llll toContent (const Dynamics&);

/** bach's "energy" of a word: 0 for "o", 96 to 99 for pppp to p, 100 mp, 101 mf, 102 and up for f, ff…; 200 and up
    for the sforzato family; -1 for a word that is no dynamic sign (it is written in letters: "sub.", "cresc."). */
int energyOf (const juce::String& word);
bool isSign (const juce::String& word);
/** A step louder (+1) or softer (-1) for every sign from pppp to ffff; "o", the sforzati and words stay (K48, K49).
    False when nothing changed. */
bool step (Dynamics&, int delta);
/** Where mark `index` stands along its note, from 0 to 1. `glidePoints`: the places of the note's glide points
    (0 to 1), for a mark that stands at one. */
double placeOf (const Dynamics&, int index, const std::vector<double>& glidePoints = {});

// --- In a roll ---

enum class Kind { dynamics, lyrics, annotation };

/** The slots that bach draws at the staff: by the roll's "link…toslot" entries when it has them, else bach's own
    numbers (20 dynamics, 21 lyrics, 24 annotation), each only when the table has a slot of the fitting kind there.
    0: none. */
struct Linked
{
    int dynamics = 0, lyrics = 0, annotation = 0;
    int of (Kind kind) const        { return kind == Kind::dynamics ? dynamics : kind == Kind::lyrics ? lyrics : annotation; }
};
Linked linkedSlots (const Roll&);

/** The note of a chord that bears that slot: the first that holds it; -1 when none does. */
int bearerOf (const Chord&, int slot);
/** What a chord holds, as it is typed: "p< f", or the text. Empty when it holds nothing. */
juce::String textOf (const Roll&, int voice, int chord, Kind);
/** Gives a chord its dynamics, lyrics or annotation: to the note that bears them, else to its first note. An empty
    text takes them away. A locked chord refuses. */
juce::Result setText (Roll&, int voice, int chord, Kind, const juce::String& text, bool& changed);
/** K48, K49 for one chord. */
bool stepChord (Roll&, int voice, int chord, int delta);
/** The chord of that voice after (or before) `chord`, in time; -1 at the end. */
int neighbourChord (const Roll&, int voice, int chord, int step);
/** "Slice Note": the second half of a cut note does not say its dynamics, lyrics and annotation again. */
void afterSlice (const Roll&, Note& second);

} // namespace maket::dynamics
