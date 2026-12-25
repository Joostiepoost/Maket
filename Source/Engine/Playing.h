// Playing.h — what of a roll is played, from where to where.
//
// Before the mapping to conTimbre's commands (ConTimbreMapping) the roll is
// cut to what has to sound:
//
//   - what is muted does not play, and when anything in the roll is solo only
//     that plays (bach's rule: a note counts as muted or solo when it is so
//     itself or its chord or its voice is);
//   - play can begin at any point. A note that has begun before it and has
//     not ended plays its remainder, as bach does ("play partial notes"): it
//     begins at the point, at the pitch its glide has reached there, with
//     the rest of its glide and of its dynamics;
//   - play can end at a point (the end of a loop): a note still sounding
//     there ends there.
//
// The cut roll is a roll like any other; the mapping does not know of it.
//
// No interface code.

#pragma once

#include <map>
#include <JuceHeader.h>
#include <vector>

#include "../Model/Roll.h"
#include "ConTimbreMapping.h"
#include "Synth.h"

namespace maket::playing
{

/** Milliseconds a note that is entered in its middle takes to reach the dynamic it would have had there. */
constexpr double catchUpTime = 20.0;

/** What sounds a voice. Stage 4e.1: every voice of a snippet has its engine, kept with the snippet. A voice on
    VSTi/MIDI goes to a MIDI port from stage 8d (MidiMapping.h) or to a plugin inside Maket (stage 8a); a voice on
    the open engine goes out over OSC, a message for every note, from stage 15c (OpenEngine.h). */
enum class VoiceEngine { conTimbre, synth, silent, soundfont, midi, open };

/** The engine each voice gets when nothing is chosen: a voice whose notes name a technique (slot 1) plays on
    conTimbre; a voice without a clef that tells a pitch (Percussion, None) is silent; any other voice plays on
    the synth. */
std::vector<VoiceEngine> defaultEngines (const Roll&);

/** Stage 4e.1: brings the curves of slots 2 and 3 to the units the engines read (slot 2 from 0 to 127, slot 3 in
    dB), from whatever range the roll's own slot table gives them: a roll with the project's table has both from
    0 to 1 (slot 3 then stands for -20 to +20 dB), an older roll from ScAst has them in those units already.
    The roll's entries for the two slots are taken out, so that doing it twice changes nothing. */
void toEngineUnits (Roll&, bool gainInDecibels = true);
/** Stage 4g.1. `gainInDecibels` false, for the synth's voices: slot 3 is their waveshape and stays as the roll
    keeps it; only the level (slot 2) is brought to 0 to 127. */

/** Stage 4e.8: the gain of conTimbre (slot 3) laid out in steps. The ePlayer takes a gain at once and leads it
    nowhere, so a rising or falling piece of the curve gets points along it, evenly spread and at most `step` ms
    apart, each at the height the curve has there (its bend included). The mapping then sends a gain at every
    one of them. A level piece gets none. 0 or less: the roll stays as it is, the points alone are sent. */
void gainInSteps (Roll&, double step);

/** The roll with the voices of one engine only; the others stay in their place, without chords, so that the
    numbers of the voices stay what they are. Its curves are in the engines' units (`toEngineUnits`). */
Roll forEngine (const Roll&, const std::vector<VoiceEngine>& engines, VoiceEngine which);

/** True when a note, a chord or a voice of the roll is solo. */
bool anySolo (const Roll&);

/** The roll without what does not play: muted notes, chords and voices, and, when anything is solo,
    everything that is not. Voices keep their place (an emptied voice stays, without chords). */
Roll audible (const Roll&);

/** The pitch offset of a note's glide at a place along it (0 to 1), in cents. */
double glideCentsAt (const Note&, double position);

/** The part of the roll between `from` and `to` (ms): notes that begin in it, and the remainder of notes
    that sound at `from`. Times stay those of the roll. A note cut at `from` begins there at the pitch its
    glide has reached; its glide and its dynamics (slot 2) go on from where they were, the dynamics reaching
    their value of that moment in `catchUpTime`; its gain (slot 3) starts at the last step before. A note
    still sounding at `to` ends there.
    Stage 15c: a note of a voice on the open engine (`Note::playCurves`) has every curve in ms cut the same way: it
    goes on from the value it has at the new head, and ends at the value it has at the new tail. */
Roll excerpt (const Roll&, double from, double to);

/** Stage 13c: the whole roll `scale` times as slow, from 0: every onset, every duration, the places of the markers,
    and the points of every curve whose times are in ms (by the roll's table; the level and the gain, slots 2 and
    3, also where the table does not have them, since the engines read those in ms). A curve whose times are a
    share of its note, and a glide, follow by themselves. Call it before `toEngineUnits`, which takes slots out
    of the table. */
void stretchTime (Roll&, double scale);

/** The commands for one pass over the part of `roll` from `from` to `to`: `audible`, `excerpt`, the mapping
    by number with notes numbered from `firstNumber`, and before them, at `from`, the last program and gain
    every voice was given earlier in the roll. Times are those of the roll. `numbersUsed` gets how many
    note numbers the pass took. */
std::vector<contimbre::TimedMessage> messagesForPass (const Roll& roll, double from, double to, int firstNumber, int& numbersUsed, double gainStep = 0.0);

/** The same for a roll whose voices play on different engines: the commands of its conTimbre voices. */
std::vector<contimbre::TimedMessage> messagesForPass (const Roll& roll, const std::vector<VoiceEngine>& engines,
                                                     double from, double to, int firstNumber, int& numbersUsed, double gainStep = 0.0);

/** The notes of the synth's and (stage 4g.2, marked `soundfont`) the soundfont's voices for one pass: `audible` and `excerpt` as for conTimbre, so muted and solo, a
    note entered in its middle and the end of a loop are the same for both. `start` and `end` are times of the roll. */
std::vector<SynthNote> synthNotesForPass (const Roll& roll, const std::vector<VoiceEngine>& engines, double from, double to);

/** Stage 4g.2. A sound named in slot 1 lasts, as a program does on the ePlayer: on the synth's and the soundfont's
    voices a note without slot 1 takes that of the note before it in its voice (by time; within a chord in the order
    kept). On a soundfont voice its volume (slot 3) lasts too: a note without the curve stays where the last one
    ended. For the whole audible roll, before a part is cut from it, so that what came before the part counts.
    `fillFirst`: notes before any sound get one written out as well ("sine", "default", the volume's middle); for
    the surface, where the notes of many snippets end up in one voice and must not take each other's sound. */
void carrySounds (Roll&, const std::vector<VoiceEngine>& engines, bool fillFirst = false);

/** `toEngineUnits` voice by voice: the level for all, the gain in dB for all but the synth's voices.
    Stage 15c: a voice on the open engine keeps both as the roll has them: its patch reads what the note holds. */
void toEngineUnits (Roll&, const std::vector<VoiceEngine>& engines);

/** Stage 15c: marks the notes of the voices on the open engine (`Note::playCurves`), with the slots that are curves
    in ms by the roll's own table. To be called while the roll still has its table (before `toEngineUnits`). A note
    that is marked already keeps its mark. */
void markOpenCurves (Roll&, const std::vector<VoiceEngine>& engines);

/** A roll made ready for playing: what is audible, split by engine. Made once when the roll or the engines
    change; every pass after that (a loop goes round many times) only looks at its own part of the roll. */
struct Prepared
{
    Roll conTimbre;                                         // audible, the conTimbre voices only
    Roll synth;                                             // audible, the synth voices only
    Roll soundfont;                                         // audible, the soundfont voices only (stage 4g.2)
    Roll midi;                                              // audible, the VSTi/MIDI voices only (stage 8d); read by midi::notesOf
    Roll open;                                              // audible, the voices on the open engine only (stage 15c), as the roll keeps them; read by openEngine::notesForPass
    std::vector<Marker> markers;                            // stage 15d: the markers of the roll, in order of time (for the patches that follow the transport)
    std::vector<contimbre::TimedMessage> programsAndGains;  // of a run from the start, in order: what `stateBefore` reads
};

/** Stage 15d: the value at `ms` of a curve slot whose points stand in ms (place, value, slope), along bach's curve
    between its points; before the first point its value, after the last the last. False when `content` holds no points. */
bool curveValueAt (const Llll& content, double ms, double& value);

/** `gainStep`: the conTimbre voices get their gain in steps (`gainInSteps`). */
Prepared prepare (const Roll&, const std::vector<VoiceEngine>& engines, double gainStep = 0.0);

/** As `messagesForPass` and `synthNotesForPass` above, from a prepared roll. */
std::vector<contimbre::TimedMessage> messagesForPass (const Prepared&, double from, double to, int firstNumber, int& numbersUsed);
std::vector<SynthNote> synthNotesForPass (const Prepared&, double from, double to);

/** The numbers of the notes that sound at `time` (after their `ctnote`, before their `ctnoteoff`) in a pass. */
std::vector<int> soundingAt (const std::vector<contimbre::TimedMessage>& pass, double time);

/** Stage 7e: the same for the notes addressed by pitch: the `noteoff` of each that sounds at `time`. */
std::vector<OscMessage> noteOffsAt (const std::vector<contimbre::TimedMessage>& pass, double time);

} // namespace maket::playing

namespace maket
{
/** Stage 7a: the level in dB of the project's instruments that sound inside Maket (the synth's and the soundfonts'),
    by `levelKey` of the instrument's engine and name. Used where a roll is made ready for playing (SurfaceNotes.h). */
using InstrumentLevels = std::map<juce::String, double>;
juce::String levelKey (playing::VoiceEngine engine, const juce::String& voiceName);
}
