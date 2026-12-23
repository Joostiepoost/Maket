// Render.h — a build surface written out as one roll (stage 14a).
//
// A render is a copy of what a surface holds, as notes: a new starting point
// for work in Maket or elsewhere. It is not made for playing (Joost, 23 Dec
// 2026): the build surface is what sounds. So
//
//   - the blocks of notes become notes, each at the time, the length and the
//     scale its block gives it, through every container, with all its slots;
//     a block that shows a part of its snippet gives the notes of that part,
//     a note that crosses an edge of the part cut there (its glide and the
//     curves of its slots with it);
//   - there is one voice for every voice name: voices of the same name in
//     different snippets fall on one staff. (A voice of the same name that
//     plays on another instrument or engine gets a staff of its own, since
//     the slots of two engines mean different things.) Two notes of a voice
//     that sound together stay two notes;
//   - every block of sound becomes a placeholder note in a silent voice, as
//     long as the block, with the sound's name and its file in slot 1; there
//     is one such voice for every track of the rendered level that holds
//     sound;
//   - what is muted is left out: muted blocks and containers, muted tracks,
//     tracks silenced by a solo, and inside a snippet its muted notes, chords
//     and voices and what a solo there silences;
//   - the markers of the snippets come along at their moments (the commands
//     to the ePlayer among them), the bars and tempi of a snippet in musical
//     time do not; a marker with the name of every block of the rendered
//     level stands where the block begins, when asked for;
//   - the surface's proportion strip comes along in the render's own time;
//   - every note remembers the block and the note it came from
//     (`Note::source`).
//
// What is rendered: a level of the surface (the surface itself, or the inside
// of a container), all of it, some of its blocks, or a stretch of its time.
// A render of blocks begins where the first of them begins, a render of a
// stretch where the stretch begins. No interface code.

#pragma once

#include <JuceHeader.h>
#include <functional>
#include <memory>
#include <vector>

#include "ProportionStrip.h"
#include "Roll.h"
#include "SlotPlan.h"
#include "Surface.h"

namespace maket::render
{

/** Where a rendered note came from. */
struct NoteSource
{
    juce::String block;         // the block on the rendered level; for a block inside containers their ids and its own, with "/" between
    juce::String snippet;       // the snippet of that block
    int voice = -1, chord = -1, note = -1;      // the note in the snippet's roll as it was then, each counted from 0; -1 for a sound

    bool isSet() const          { return block.isNotEmpty(); }
    /** As it is kept in `Note::source`: "block|snippet|voice.chord.note". */
    juce::String toText() const;
    static NoteSource fromText (const juce::String&);
};

struct Request
{
    /** Only these blocks of the level (a container with all that is in it); empty: all of them. */
    juce::StringArray blocks;
    /** Only what sounds from `from` to `to` (ms of the level). A note that begins before `from` and still sounds
        there comes along with what is left of it; a note that sounds at `to` ends there. */
    bool hasRange = false;
    double from = 0.0, to = 0.0;
    /** A marker with the name of every block of the level, where it begins. */
    bool blockMarkers = true;
};

/** What the render needs to know of the project. */
struct Sources
{
    std::function<bool (const juce::String& snippetId)> isNotes;
    /** The roll of a notes snippet, its voices naming their engines and instruments; null when it cannot be read. */
    std::function<std::shared_ptr<const Roll> (const juce::String& snippetId)> rollOf;
    /** The name a snippet has in the library. */
    std::function<juce::String (const juce::String& snippetId)> nameOf;
    /** What stands in slot 1 of the placeholder note of a sound. */
    std::function<juce::String (const juce::String& snippetId)> soundText;
    /** The place of an instrument in the project's list, from 0; below 0: not in the list. */
    std::function<int (const juce::String& instrument, const juce::String& engineId)> rank;
    /** The project's slot table: the render's own. A snippet with another table is brought to it first. */
    const slots::Plan* plan = nullptr;
};

struct Rendered
{
    Roll roll;
    ProportionStrip strip;          // the level's strip in the render's time; a roll's strip
    double origin = 0.0;            // the time of the level that is 0 in the render
    double length = 0.0;            // ms
    int noteBlocks = 0, soundBlocks = 0;    // the blocks that gave something
    int notes = 0, sounds = 0;              // notes from notes, placeholder notes of sounds
    int cut = 0;                            // notes that were cut at an edge
    juce::StringArray remarks;              // what was left out or changed on the way, in plain words

    bool isEmpty() const            { return notes + sounds == 0; }
};

Rendered render (const Surface& level, const Request&, const Sources&);

/** The pitches a placeholder note of a sound can have: the first one that is free in its voice at that time. */
const std::vector<double>& placeholderPitches();
/** The MIDI channel of a voice of placeholders: the code for sound files in a roll file (see `slots::engineOfChannel`). */
constexpr int soundChannel = 4;

} // namespace maket::render
