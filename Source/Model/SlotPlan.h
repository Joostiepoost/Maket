// SlotPlan.h — the project's slot table and the engines that read it (stage 4e.1).
//
// A roll keeps one slot table, as bach demands. Each voice has an engine,
// and in a voice only that engine's slots are shown and used. The numbers
// below are the same in every new snippet of a project ("the master table"),
// so that notes can go from one snippet to another. Decided with Joost on
// 2 and 3 Dec 2026; see the Claude doc "Maket — slots and engines: final
// proposal for stage 4e".

#pragma once

#include <JuceHeader.h>
#include <vector>

#include "Roll.h"
#include "../Engine/Playing.h"

#include <cmath>

namespace maket::slots
{

using playing::VoiceEngine;

/** The engines in the order they are offered. */
const std::vector<VoiceEngine>& allEngines();
/** How an engine is written in the project's files: conTimbre, synth, soundfont, midi, open, silent. */
juce::String engineId (VoiceEngine);
/** How it is shown: "VSTi/MIDI" for midi, the others as their id. */
juce::String engineLabel (VoiceEngine);
VoiceEngine engineFromId (const juce::String& id, VoiceEngine fallback);
/** True for the engines that sound in this version of Maket (conTimbre and the synth). */
bool sounds (VoiceEngine);
/** Whether the word is the id of an engine. */
bool isEngineId (const juce::String&);

/** The channel as a code for the engine (agreed with Joost on 3 Dec 2026). In Maket the engine of a voice is kept
    with the snippet and the channel decides nothing; in a roll file the channel says what the voice is, read by
    "Engines From The MIDI Channels" and, later, by the import and export wizard. The codes are ScAst's: 1 conTimbre;
    2 MIDI; 3 (bach's ez.synth) and 5 (ScAst's synth) the synth; 4 sound files (silent here: Maket has sound
    snippets for those); 6 (bach's ez.midiplay) the soundfont player; 7 and 8 (custom engines) the open type.
    Maket writes 1, 2, 5, 4, 6 and 7. */
VoiceEngine engineOfChannel (int channel, VoiceEngine fallback);
/** The channel written for an engine; 0 when ScAst has none for it (soundfont, silent): the voice keeps its channel. */
int channelOf (VoiceEngine);

/** One slot of the table. */
struct Planned
{
    int number = 0;
    juce::String kind;      // text, function, llll, dynamics, articulations, notehead
    juce::String name;      // the neutral name written in the file ("sound", "level", "lane 7")
    juce::String key;       // its hot key, a lower-case letter, or empty
    bool general = false;   // 20 to 24: the same for every engine
    bool added = false;     // a slot of the open type, added in this project
};

/** The project's slot table: the standard one, with the slots the project added for its open voices. */
class Plan
{
public:
    Plan();

    const std::vector<Planned>& all() const         { return table; }
    const Planned* slot (int number) const;

    /** What the slot is called in a voice of that engine; empty when the engine does not use it. */
    juce::String labelFor (int number, VoiceEngine) const;
    /** What the engines read in that number, in a few words: "conTimbre gain, synth waveshape, soundfont volume,
        VSTi/MIDI CC1"; for a general slot its name. */
    juce::String describe (int number) const;
    /** The numbers an engine uses, the general ones last. */
    std::vector<int> slotsOf (VoiceEngine) const;

    /** The numbers that can still be given to an open slot: the automation lanes, the last ones first. */
    std::vector<int> freeNumbers() const;
    /** Adds a slot for the open type in the place of a lane. `kind`: text, llll or function. */
    juce::Result add (int number, const juce::String& name, const juce::String& kind);
    /** Gives the number back to the lanes. */
    bool remove (int number);

    /** The table as bach's slotinfo, for a roll's file. */
    std::vector<SlotInfo> slotInfo() const;

    /** The added slots, for the project's file. */
    juce::var toVar() const;
    void fromVar (const juce::var&);

    static constexpr int lastSlot = 30;     // bach's limit

private:
    std::vector<Planned> table;
};

/** True when the roll's table is the plan's (the numbers, kinds, names and ranges). */
bool follows (const Roll&, const Plan&);

/** What bringing a roll to the plan would do, slot by slot. */
struct Fit
{
    struct Line
    {
        int number = 0;
        juce::String oldName, oldKind, newKind;
        juce::String meaning;           // what the engines read in that number by the plan (`Plan::describe`)
        int notes = 0;
        bool kept = false, rescaled = false;
    };
    std::vector<Line> lines;            // only the slots that hold something in the roll
    int notesLosing = 0;                // slot contents that would be lost, counted per note and slot
    juce::String summary() const;       // in plain words, a line per slot
};
Fit examine (const Roll&, const Plan&);
/** Brings the roll to the plan: curves are brought to 0 to 1 by the range their old slot had (a gain in dB by
    -20 to +20), content of a kind that does not fit its number is taken out, and the roll gets the plan's table. */
void apply (Roll&, const Plan&);

/** Rule 4: a note that goes to a voice of another engine keeps slot 2 and the general slots 20 to 24; its other
    slots are emptied. Returns how many slots were emptied. */
int emptyEngineSlots (Note&);
int emptyEngineSlots (Roll&, int voice);

/** The range a function slot has in the roll's own table; false when the table does not say. */
bool rangeOf (const Roll&, int number, double& low, double& high);

// --- The engine of a voice ---

/** The engine of every voice: its own, or Maket's guess from its notes. */
std::vector<VoiceEngine> enginesOf (const Roll&);
/** Writes into every voice that names no engine the one Maket guesses, so that it no longer changes with the notes. */
void nameEngines (Roll&);
/** True when a note that goes from a voice on `from` to a voice on `to` loses its engine slots: two different
    engines, both named, neither of them "silent" (a silent voice reads nothing, so it leaves everything as it is). */
bool losesSlots (const juce::String& from, const juce::String& to);
/** Puts a voice on an engine: the voice names it, and gets the MIDI channel that stands for that engine. With `emptySlots`, the engine slots of its notes
    are emptied when `losesSlots` says so. Returns how many slots were emptied. */
int setEngine (Roll&, int voice, VoiceEngine, bool emptySlots);
/** How many slots `setEngine` would empty. */
int slotsLostBy (const Roll&, int voice, VoiceEngine);
/** Every voice on the engine its MIDI channel stands for (see `engineOfChannel`); a voice on another channel keeps its engine. Nothing is emptied. Returns how many changed. */
int enginesFromChannels (Roll&);
/** Writes the header's `midichannels` from the voices (in the place of the entry the file had, or as a new one). */
void writeMidiChannels (Roll&);

/** Whether a range is this one (ranges are written with a few decimals; nothing closer than a millionth differs). */
inline bool isRange (double low, double high, double wantedLow, double wantedHigh)
{
    return std::abs (low - wantedLow) < 1.0e-6 && std::abs (high - wantedHigh) < 1.0e-6;
}

} // namespace maket::slots
