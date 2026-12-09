// VoiceEdit.h — stage 4f.1: changing the voices of a roll.
//
// The commands of bach's voice menu (rows P24 to P32 of the commands doc)
// and its drags on a clef (M9, M10): insert, delete and move a voice, join
// voices to an ensemble on one set of staves and part them, clef, name, the
// space before and after a voice.
//
// A voice's clef, name and channel are fields of the voice; the header's
// lists (clefs, voicenames, midichannels) are written from them. Ensembles
// (numparts), spacing (voicespacing) and hidden voices (hidevoices) live in
// the header only, one item per voice or per ensemble: every change here
// keeps those lists as long as the roll has voices.
//
// No interface code.

#pragma once

#include <JuceHeader.h>
#include <vector>

#include "Roll.h"

namespace maket::voices
{

/** bach's clefs, in the order of its menu. "Auto" is not among them: it is worked out by `autoClef`. */
const juce::StringArray& clefNames();
/** The clef that fits the notes of a voice: G, F, or FG when they go far both ways (G for a voice without notes). */
juce::String autoClef (const Voice&);

/** How many voices share each set of staves, ensemble by ensemble (as the header's numparts; 1 for each when it has none). */
std::vector<int> parts (const Roll&);
/** The first and the last voice of the ensemble a voice is in (both the voice itself when it stands alone). */
void ensembleOf (const Roll&, int voice, int& first, int& last);
/** The space before each voice and after the last one, in the layout's units: one item more than there are voices. */
std::vector<double> spacing (const Roll&);

/** Writes the header's lists from the voices and keeps the others (numparts, voicespacing, hidevoices) as long as
    the roll has voices. Every function below ends with it. */
void syncHeader (Roll&);

/** An empty voice at `index` (0 to the number of voices), with the clef, engine and channel of `like` (-1: a G clef,
    no engine) and a name no other voice has. It stands alone, also between the parts of an ensemble's neighbours.
    Returns its index. */
int insertVoice (Roll&, int index, int like);
/** Before (`after` false) or after the ensemble `voice` is in. Returns the new voice's index. */
int insertBeside (Roll&, int voice, bool after);
/** Takes the voice away, or its whole ensemble when it has several parts (as bach). Fails for the last voice of a
    roll and for a locked voice. `removed`: how many voices went. */
juce::Result deleteVoice (Roll&, int voice, int& removed);
/** The voice, with its ensemble, changes places with the ensemble above (-1) or below (+1). Returns where `voice`
    is afterwards, or -1 when it cannot go further. */
int moveVoice (Roll&, int voice, int direction);
/** Joins the ensemble of `voice` with the one below it on one set of staves; all parts get the clef of the first. */
juce::Result joinWithNext (Roll&, int voice);
/** Stage 4f.2 (Joost, 9 Dec): joins the selected voices to one ensemble. They must stand next to each other;
    ensembles among them join whole. */
juce::Result joinVoices (Roll&, const std::vector<int>& selected);
/** Parts the ensemble `voice` is in: every part stands on its own staves again. */
juce::Result breakEnsemble (Roll&, int voice);

/** "Auto" works the clef out from the notes. An ensemble has one clef: every part gets it. */
juce::Result setClef (Roll&, int voice, const juce::String& clef);
/** A name; an empty one is refused. */
juce::Result setName (Roll&, int voice, const juce::String& name);
/** The space before the voice (its ensemble) changes by `units`, or the space after it (`after`); never under 0. */
void changeSpacing (Roll&, int voice, bool after, double units);

} // namespace maket::voices
