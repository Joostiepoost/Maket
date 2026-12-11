// SlotEdit.h — stage 4e.3: what a voice shows of its notes' slots, and the
// edits of a slot that is typed (a text, a message).
//
// A roll has one slot table for all its voices. When that table is the
// project's (see SlotPlan.h), a voice shows the slots of its own engine, under
// the names that engine gives them: "program" for slot 1 of a conTimbre voice,
// "CC1" for slot 2 of a VSTi/MIDI voice. A roll that still has its own table
// (an imported one, before "Apply the project's slot table") shows every slot
// of that table under its own name.

#pragma once

#include <JuceHeader.h>
#include <vector>

#include "SlotPlan.h"
#include "RollEdit.h"
#include "CurveEdit.h"

namespace maket::slots
{

/** One slot as a voice shows it. */
struct Shown
{
    int number = 0;
    juce::String label;     // the engine's name for it, or the roll's own
    juce::String kind;      // bach's type: text, llll, function, dynamics, articulations, notehead ...
};

/** The slots a voice shows, in the order of their numbers (the general ones, 20 to 24, at their place). */
std::vector<Shown> shownSlots (const Roll&, int voice, const Plan&);
/** That slot as the voice shows it; `number` 0 in the answer when the voice does not show it. */
Shown shownSlot (const Roll&, int voice, const Plan&, int number);
/** The slot after (`step` 1) or before (-1) `number` among those the voice shows, going round; 0 when it shows none. */
int neighbourSlot (const Roll&, int voice, const Plan&, int number, int step);

/** True for the kinds whose content is typed: a text and a message (bach's llll). */
bool isTyped (const juce::String& kind);

/** What a note holds in a slot, as text: of a text slot the text itself; of any other kind its content as bach
    writes it. Empty when the note holds nothing there. */
juce::String contentText (const Note&, int number, const juce::String& kind);
/** Whether the note holds anything in that slot. */
bool holds (const Note&, int number);

/** Puts typed text into that slot of those notes (locked ones are passed over). A text slot takes the text as it
    is; any other kind reads it as bach's llll text, and fails with what is wrong when it cannot be read. Empty
    text empties the slot. `changed` tells whether any note is different afterwards. */
juce::Result setContent (Roll&, const std::vector<NoteRef>&, int number, const juce::String& kind, const juce::String& text, bool& changed);

/** The texts of slot 1 of the notes of the conTimbre voice of that name (every conTimbre voice when the name is
    empty), each once, added to `names`. */
void gatherPrograms (const Roll&, const juce::String& voiceName, juce::StringArray& names);     // (stage 7b: `voiceName` is the name of the voices' instrument)

// --- Stage 4e.4: the real values of a curve ---

/** How the heights of a curve are shown in a voice. In the project's table every curve is kept from 0 to 1; the
    engine of the voice says what that stands for: decibels for conTimbre's gain (0.5 is 0 dB), 0 to 127 for a
    controller. A roll with a table of its own shows the range that table gives the slot. */
struct Unit
{
    double low = 0.0, high = 1.0;   // what the bottom and the top of the slot's range are shown as
    juce::String suffix;            // "dB", or empty
    double step = 0.05;             // the round values, as shown, that a height snaps to when the table names none

    /** A shown value as text: "-3.5 dB", "64", "0.25". */
    juce::String text (double shown) const;
};
Unit unitOf (const Roll&, int voice, const Plan&, int number);
/** A height as the slot keeps it, as it is shown; and back (kept inside the slot's range). */
double shownValue (const curves::Frame&, const Unit&, double kept);
double keptValue (const curves::Frame&, const Unit&, double shown);
/** What a height snaps to in that slot: the table's own values, or the unit's round ones. As the slot keeps them. */
std::vector<double> snapHeights (const curves::Frame&, const Unit&);
/** The curve slots (functions that lie along the note) of the roll's table, by their numbers. */
std::vector<int> curveSlots (const Roll&);

} // namespace maket::slots
