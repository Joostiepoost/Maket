// RollEdit.h — what is selected in a roll, the changes that can be made to
// it, and the way back (stage 4a: the first stage of editing).
//
// A selection holds notes, or one voice as such. As in bach.roll, a chord
// whose notes are all selected IS the selected chord: locking, muting and
// soloing then change the chord's own flag, not its notes'
// (`move_preselecteditems_to_selection` and `lock_unlock_selection` in
// bach's source). A chord of one note is therefore always taken as the chord.
//
// Every change here works on a Roll value and returns whether anything
// changed; the editor keeps the roll before a change in a RollHistory.
//
// No interface code.

#pragma once

#include <JuceHeader.h>
#include <memory>
#include <set>
#include <vector>

#include "Roll.h"

namespace maket
{

/** A note by its place: the voice, the chord in the voice, the note in the chord (as they stand in the Roll). */
struct NoteRef
{
    int voice = -1, chord = -1, note = -1;

    bool operator== (const NoteRef& o) const    { return voice == o.voice && chord == o.chord && note == o.note; }
    bool operator!= (const NoteRef& o) const    { return ! (*this == o); }
    bool operator<  (const NoteRef& o) const
    {
        if (voice != o.voice) return voice < o.voice;
        if (chord != o.chord) return chord < o.chord;
        return note < o.note;
    }
};

struct RollSelection
{
    std::set<NoteRef> notes;
    int voice = -1;             // a voice selected as such (reached by going out from a chord); then `notes` is empty

    bool isEmpty() const                        { return notes.empty() && voice < 0; }
    bool has (const NoteRef& r) const           { return notes.find (r) != notes.end(); }
    void clear()                                { notes.clear(); voice = -1; }
    bool operator== (const RollSelection& o) const  { return notes == o.notes && voice == o.voice; }
    bool operator!= (const RollSelection& o) const  { return ! (*this == o); }
};

namespace edit
{
    const Note* noteAt (const Roll&, const NoteRef&);
    Note* noteAt (Roll&, const NoteRef&);
    const Chord* chordAt (const Roll&, int voice, int chord);

    /** Takes out of the selection what the roll does not have. */
    void fit (const Roll&, RollSelection&);

    /** True when every note of that chord is selected (and it has at least one). */
    bool wholeChord (const Roll&, const RollSelection&, int voice, int chord);
    void addChord (const Roll&, RollSelection&, int voice, int chord);
    /** A click with "add": the note goes in, or out when it was in. */
    void toggle (RollSelection&, const NoteRef&);

    RollSelection everything (const Roll&);
    /** bach's "Select All Items Till Here": every chord that begins before `ms`. */
    RollSelection until (const Roll&, double ms);
    /** bach's "Select All Items From Here": every chord that begins at `ms` or later. */
    RollSelection from (const Roll&, double ms);

    struct Summary
    {
        int notes = 0, chords = 0, wholeChords = 0, voices = 0;
        double firstOnset = 0.0, lastEnd = 0.0;
    };
    Summary summary (const Roll&, const RollSelection&);

    // --- Locked, muted, solo -----------------------------------------------------------

    /** bach's ⌘L, ⌘U, ⌘J: every selected item goes to its other state. An item is a selected voice, a chord
        whose notes are all selected, or a single selected note. */
    bool toggleFlag (Roll&, const RollSelection&, int flag);
    /** The menu's "Lock" and "Unlock" (and so on): every selected item gets that state. */
    bool setFlag (Roll&, const RollSelection&, int flag, bool on);
    /** The menu's "No Solos" and "No Mutes": the flag off in the whole roll, on voices, chords and notes. */
    bool clearFlag (Roll&, int flag);
    /** How many of the selected items carry the flag: 0 none, 1 all, 2 some. */
    int flagState (const Roll&, const RollSelection&, int flag);

    // --- Typed values (the inspector) ----------------------------------------------------

    /** A chord's onset. The chords of a voice stay in the order of their onsets, as bach keeps them, so the
        chord may get another place; the selection follows. Not below 0. */
    bool setOnset (Roll&, RollSelection&, int voice, int chord, double ms);
    /** The duration of every selected note; at least 1 ms. A glide keeps its shape: its points are placed by ratio. */
    bool setDuration (Roll&, const RollSelection&, double ms);
    /** The velocity of every selected note, 1 to 127. */
    bool setVelocity (Roll&, const RollSelection&, int velocity);
    /** One note's pitch in cents; `name` is the note name it was typed as (C#5), or empty. */
    bool setPitch (Roll&, const NoteRef&, double cents, const juce::String& name);

    /** A typed pitch: cents as a number (6050), or a note name as bach writes them (C5 is middle C; C#5, Eb4).
        False when the text is neither. */
    bool readPitch (const juce::String& text, double& cents, juce::String& name);
    /** The pitch as a typed pitch would read: the name the file gave when it still stands, else the cents. */
    juce::String pitchText (const Note&);
    /** A number without needless decimals: 1500, 1500.5, 0.125. */
    juce::String numberText (double);

    // --- From element to element (bach's ⌘-arrows, and the arrows of the inspector) -----

    enum class Step { left, right, up, down, son, father };
    /** Moves the selection to the neighbouring element. False when there is none (the selection stays).
        Left and right: the chord before or after, in the voice. Up and down: the note above or below in the
        chord; from the outer note, or from a whole chord, the chord nearest in time in the voice above or
        below. Son: from a voice its first chord, from a chord its lowest note. Father: from a note its chord,
        from a chord its voice. With several things selected, left and up start from the first of them,
        right and down from the last. */
    bool step (const Roll&, RollSelection&, Step);

    // --- For playing ---------------------------------------------------------------------

    /** The roll with nothing but the selected notes (voices, header and markers stay, so every voice keeps
        its place and its name). `atOnce`: every chord at time 0, for bach's off-line play. */
    Roll onlySelected (const Roll&, const RollSelection&, bool atOnce);
}

/** The way back and forth: for every change the roll and the selection before it and after it. */
class RollHistory
{
public:
    struct Step
    {
        std::shared_ptr<const Roll> before, after;
        RollSelection selectedBefore, selectedAfter;
        juce::String what;          // the change, in a few words
    };

    void clear();
    /** A change was made. Forgets what was undone. */
    void record (Step);
    bool canUndo() const                { return position > 0; }
    bool canRedo() const                { return position < (int) steps.size(); }
    juce::String undoName() const       { return canUndo() ? steps[(size_t) position - 1].what : juce::String(); }
    juce::String redoName() const       { return canRedo() ? steps[(size_t) position].what : juce::String(); }
    /** One step back: the step to go to the `before` of; null when there is none. The pointer holds until the next call. */
    const Step* undo();
    /** One step forth: the step to go to the `after` of; null when there is none. */
    const Step* redo();
    int numUndos() const                { return position; }

    /** How many steps are kept for a roll of that size: 200 for an ordinary roll, fewer for a very large one
        (each step keeps the whole roll), never fewer than 20. */
    static int stepsFor (int numNotes);

private:
    std::vector<Step> steps;
    int position = 0;           // the steps before this one are done, the others undone
};

} // namespace maket
