// SurfaceNotes.h — what the note blocks of a build surface play (stage 3e).
//
// A note block is one appearance of a notes snippet on the surface: it is
// linked to the snippet's roll (the roll is not copied), stands at a time,
// and uses a part of the roll, as a block of sound uses a part of its sound.
//
// For playing, all note blocks together are written out as ONE roll, which
// the transport plays as it plays any roll: from any point, round a loop,
// with a stop that ends what sounds. In that roll
//
//   - the voices are the project's voices for the ePlayer, in their order,
//     so that a voice's place is its number in the ePlayer's orchestra. A
//     voice of a snippet that plays on conTimbre goes to the voice of its
//     name, whichever snippet it comes from;
//   - one more voice takes every note that plays on Maket's synth, and one those of the soundfonts;
//   - stage 8d: after them one voice for every MIDI port and channel in use, with the notes of the voices whose
//     instrument on VSTi/MIDI goes there;
//   - stage 15c: and one voice for every address in use on the open engine, with the notes of the voices whose
//     instrument goes there, as their snippets keep them;
//   - mute and solo are a snippet's own affair: they are applied to each
//     snippet by itself (a solo in one snippet does not silence another);
//   - the markers that lie in a block's part come along at their moments (a
//     marker whose name begins with `cpe` is a command to the ePlayer);
//   - a block that uses a part of its roll plays that part as a play from
//     the middle and a stop do: a note sounding where the part begins plays
//     its remainder, a note sounding where it ends ends there;
//   - stage 13c: a block with a scale plays its part that much slower or
//     faster: onsets, durations, the curves whose times are in ms and the
//     markers are stretched (`playing::stretchTime`); glides and curves
//     that lie along their note as a share of it follow by themselves.
//
// No interface code.

#pragma once

#include <map>
#include <JuceHeader.h>
#include <memory>
#include <vector>

#include "../Model/Roll.h"
#include "MidiMapping.h"
#include "OpenEngine.h"
#include "Playing.h"

namespace maket
{

struct NoteBlock
{
    std::shared_ptr<const Roll> roll;
    double start = 0.0;         // ms on the surface
    double offset = 0.0;        // ms into the roll: where the block's part begins
    double length = 0.0;        // ms
    /** Which engine each voice of the roll plays on; empty: `playing::defaultEngines`. (The library's page
        of a roll gives the choice made there by its voice tags.) */
    std::vector<playing::VoiceEngine> engines;
    /** Stage 13c: how slowly the block plays its roll, in ms of the surface for every ms of the roll. The block
        plays the roll from `offset` to `offset + length / scale`, over `length`. */
    double scale = 1.0;
};

struct SurfaceRoll
{
    Roll roll;
    std::vector<playing::VoiceEngine> engines;      // one per voice of `roll`
    juce::StringArray unknownVoices;                // conTimbre voices whose name the project's list does not have: they do not play
    int conTimbreNotes = 0, synthNotes = 0;           // (synthNotes: those of Maket's own sound, the synth and the soundfonts)
    juce::StringArray withoutPort;                  // stage 8d: VSTi/MIDI voices whose instrument has no port yet: they do not play
    int midiNotes = 0;
    juce::StringArray withoutAddress;               // stage 15c: voices on the open engine whose instrument has no address yet: they do not play
    int openNotes = 0;
};


/** The note blocks as one roll; `voiceTable` is the project's list of ePlayer voices. A synth or soundfont voice
    whose instrument has a level gets it on every note (`Note::playLevel`). Stage 7e, `byPitch`: the names in the
    list whose notes go to the ePlayer by pitch (`Voice::playByPitch` on the roll that is made). Stage 8d, `midiOut`:
    the port and channel of the project's instruments on VSTi/MIDI, by name (`Voice::playPort`, `playChannel`).
    Stage 15c, `openOut`: where the project's instruments on the open engine go, by name (`Voice::playOpen`). */
SurfaceRoll rollOfNoteBlocks (const std::vector<NoteBlock>& blocks, const juce::StringArray& voiceTable, const InstrumentLevels& levels = {},
                              const juce::StringArray& byPitch = {}, const midi::Destinations& midiOut = {},
                              const openEngine::Destinations& openOut = {});

} // namespace maket
