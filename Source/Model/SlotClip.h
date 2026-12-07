// SlotClip.h — stage 4e.5: copying and pasting what notes hold in their slots
// (bach's S6, S7, S8, K36 and the popup menu's Copy Slot and Paste Slot).
//
// Three things can be copied: the content of one slot, some points of a curve,
// or all slots of a note. Pasting gives them to notes: into the slot they came
// from, or into another slot of the same kind. A curve is kept in the clip as
// milliseconds and as parts of its slot's range, so that it fits a slot with
// another range or another way of counting time.
//
// No interface code.

#pragma once

#include <JuceHeader.h>
#include <vector>

#include "Roll.h"
#include "RollEdit.h"
#include "CurveEdit.h"

namespace maket::slots
{

struct SlotClip
{
    enum class What { nothing, slot, points, allSlots };

    /** One copied slot. */
    struct Entry
    {
        int number = 0;                     // the slot it came from
        juce::String kind;                  // its kind in the table it came from: "function", "text", "llll"…
        juce::String name;                  // its name there
        Llll content;                       // what the note held (not used for a curve that lies along the note)
        bool curve = false;                 // a function: `points` hold it
        bool alongTheNote = true;           // … across in milliseconds; else in parts (0 to 1) of the slot's domain
        std::vector<curves::Point> points;  // x as said, y in parts (0 to 1) of the slot's range
        bool empty = true;                  // the note held nothing there
    };

    What what = What::nothing;
    std::vector<Entry> entries;             // one for a slot or for points; all slots of the table for a whole note
    juce::String engine;                    // all slots: the engine of the voice they came from
    double firstX = 0.0;                    // points: where the first of them stood, as its entry counts across;
                                            // the points themselves are counted from there

    bool isEmpty() const                    { return what == What::nothing || entries.empty(); }
    /** "slot 3 (gain)", "3 points of slot 3 (gain)", "all slots of a note". */
    juce::String describe() const;
};

/** The content of one slot of a note (also when the note holds nothing there: pasting that empties). */
SlotClip copySlot (const Roll&, const NoteRef&, int number);
/** Some points of a curve; nothing when the slot is no curve or no point is named. */
SlotClip copyPoints (const Roll&, const NoteRef&, int number, const std::vector<int>& chosen);
/** All slots of a note, the empty ones too. */
SlotClip copyAllSlots (const Roll&, const NoteRef&);

/** True when the clip's one slot (or its points) can go into slot `number` of that roll: the same kind. */
bool fits (const Roll&, const SlotClip&, int number);

struct Pasted
{
    int notes = 0;          // notes that got something
    int locked = 0;         // notes left as they were because they are locked
    int otherEngine = 0;    // all slots: notes of another engine, which got the shared slots only (rule 4)
    int leftOut = 0;        // slots that did not fit the table of this roll
};
/** Gives the clip to every one of those notes that is not locked. `into`: the slot to paste into; 0: the slot (or
    slots) it came from. One slot replaces what the note held there. Of all slots, every one that held something in
    the copy replaces the note's; one that was empty in the copy leaves the note's alone. A note in a voice of
    another engine than the copy's gets slot 2 and 20 to 24 only (rule 4).
    Points go in at the time they were copied from; what the note held between the first and the last of them
    goes, unless `keepBetween`. */
juce::Result paste (Roll&, const std::vector<NoteRef>&, const SlotClip&, int into, bool keepBetween, Pasted&);

/** Copied points into a row of points, the first of them at `atX` (as the frame counts across). What stood between
    the first and the last pasted point is deleted, unless `keepBetween`. Points that would land after the frame's
    end are left out. False when nothing went in. */
bool pastePoints (std::vector<curves::Point>&, const SlotClip&, const curves::Frame&, double noteLength, double atX, bool keepBetween);

/** Empties one slot of a note; false when it is locked or held nothing there. */
bool emptySlot (Roll&, const NoteRef&, int number);

} // namespace maket::slots
