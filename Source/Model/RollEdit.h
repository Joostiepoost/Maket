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
#include <functional>
#include <memory>
#include <set>
#include <vector>

#include "Roll.h"
#include "ProportionStrip.h"
#include "../Notation/Spelling.h"
#include "../Notation/Staves.h"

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

/** Stage 4e.2: a point of a note's duration line by its place: the note, and which point. `point` is the index
    of a glide point between head and tail (1 or more, as in `Note::breakpoints`), or -1 for the tail, which
    every note has, glide or not. */
struct PointRef
{
    int voice = -1, chord = -1, note = -1, point = -1;

    NoteRef owner() const                       { return { voice, chord, note }; }
    bool isTail() const                         { return point < 0; }
    bool operator== (const PointRef& o) const   { return voice == o.voice && chord == o.chord && note == o.note && point == o.point; }
    bool operator<  (const PointRef& o) const
    {
        if (voice != o.voice) return voice < o.voice;
        if (chord != o.chord) return chord < o.chord;
        if (note != o.note) return note < o.note;
        return point < o.point;
    }
};

/** Stage 4e.6: the dynamics, the lyrics or the annotation of a chord, as a thing that can be selected (bach selects
    them with a click). `kind`: 0 dynamics, 1 lyrics, 2 annotation (maket::dynamics::Kind). */
struct TextRef
{
    int voice = -1, chord = -1, kind = 0;

    bool operator== (const TextRef& o) const    { return voice == o.voice && chord == o.chord && kind == o.kind; }
    bool operator<  (const TextRef& o) const
    {
        if (voice != o.voice) return voice < o.voice;
        if (chord != o.chord) return chord < o.chord;
        return kind < o.kind;
    }
};

struct RollSelection
{
    std::set<NoteRef> notes;
    int voice = -1;             // a voice selected as such (reached by going out from a chord); then `notes` is empty
    std::set<int> voices;       // stage 4f.2: further voices selected beside `voice` (a click on their clefs with the key that adds); empty when `voice` is -1
    std::set<PointRef> points;  // stage 4e.2: glide points and tails selected by themselves; then `notes` is empty and `voice` -1
    std::set<TextRef> texts;    // stage 4e.6: dynamics, lyrics, annotations selected by themselves; then all the others are empty
    std::set<int> markers;      // stage 4f.3: markers selected, by their place in the roll's list; then all the others are empty

    bool isEmpty() const                        { return notes.empty() && voice < 0 && points.empty() && texts.empty() && markers.empty(); }
    bool has (const NoteRef& r) const           { return notes.find (r) != notes.end(); }
    bool hasPoint (const PointRef& r) const     { return points.find (r) != points.end(); }
    bool hasText (const TextRef& r) const       { return texts.find (r) != texts.end(); }
    bool hasVoice (int v) const                 { return v >= 0 && (voice == v || voices.find (v) != voices.end()); }
    std::vector<int> allVoices() const          { std::set<int> all = voices; if (voice >= 0) all.insert (voice); return { all.begin(), all.end() }; }
    void clear()                                { notes.clear(); voice = -1; voices.clear(); points.clear(); texts.clear(); markers.clear(); }
    bool operator== (const RollSelection& o) const  { return notes == o.notes && voice == o.voice && voices == o.voices && points == o.points && texts == o.texts && markers == o.markers; }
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

    // --- The mouse on notes (stage 4b) ---------------------------------------------------
    //
    // As bach.roll does it. A locked note (locked itself, or through its chord or its voice) is left alone by
    // all of these. After each of them the chords of a voice are in the order of their onsets again, a chord
    // without notes is gone, and the selection has followed its notes.

    /** True when the note, its chord or its voice is locked. */
    bool isLocked (const Roll&, const NoteRef&);

    /** A pitch rounded to a grid of that many cents (0: left as it is). */
    double snapCents (double cents, double grid);

    /** A new chord of one note; where it came to stand. */
    NoteRef insertChord (Roll&, int voice, double onset, double cents, double duration, int velocity);
    /** Deletes the selected notes. */
    bool removeNotes (Roll&, RollSelection&);
    /** Deletes one note; the selection keeps what is left of it. */
    bool removeNote (Roll&, RollSelection&, const NoteRef&);

    struct Move
    {
        double ms = 0.0;                // to the onsets: a chord moves as a whole, also when only one of its notes is selected
        double cents = 0.0;             // to the pitches
        double pitchGrid = 0.0;         // cents; above 0 the moved pitches are rounded to it (bach's "snap pitch to grid when editing")
        bool mayChangeVoice = true;     // a note that comes to lie in the room of another voice goes over to it
        bool octavesKeepNames = false;  // stage 4c.1: a move by whole octaves keeps the spelling a note has (bach's shift + arrow)
    };
    /** Moves the selection in time and pitch (bach's `change_selection_onset` and `change_cents_delta_for_selection`).
        Nothing goes before time 0: the whole selection stops there. With a layout and `mayChangeVoice`, a note
        whose new height lies in another voice's room, and that moved towards it, goes over to that voice at the
        same height, into a chord with exactly its onset when there is one. A moved pitch loses the name the file
        gave it. */
    bool move (Roll&, RollSelection&, const Move&, const notation::RollLayout* layout = nullptr);

    /** Longer or shorter by `ms`, at least 1 ms; a glide and the slots keep their shape (their points are placed by ratio). */
    bool changeDuration (Roll&, const RollSelection&, double ms);
    /** bach's "trim": the end moves by `ms` and the points of a glide keep their places in time; those the note no longer reaches go. */
    bool trimEnd (Roll&, const RollSelection&, double ms);
    /** The same at the start: the chord's onset moves by `ms`, the selected notes keep their ends. */
    bool trimStart (Roll&, RollSelection&, double ms);
    /** The pitch of the tail: the note becomes a glide to it (or stops being one when the tail is back at the head's pitch). */
    bool moveTail (Roll&, const RollSelection&, double cents, double pitchGrid);
    /** Louder or softer by `amount`, each note within 1 to 127. */
    bool changeVelocity (Roll&, const RollSelection&, double amount);

    /** Copies the selected notes, each chord's into a new chord at the same onset, or (`intoSameChords`) into the
        chord they are in. The originals stay; the copies are what is selected afterwards. */
    bool copyNotes (Roll&, RollSelection&, bool intoSameChords);

    /** bach's dilation rectangle, in time: every onset goes to `fixedMs + (onset - fixedMs) * factor`. A note that
        ends before `rightMs` (the rectangle's right edge before the drag) gets `factor` times its duration; of a
        note that reaches beyond it only the part inside is stretched. */
    bool dilateTime (Roll&, RollSelection&, double factor, double fixedMs, double rightMs);
    /** In pitch: every pitch goes to `fixed + (pitch - fixed) * factor`, where `fixed` is the pitch at the height
        `fixedUnits` on the note's own staves. No note changes voice. */
    bool dilatePitch (Roll&, const RollSelection&, double factor, double fixedUnits, const notation::RollLayout&);

    /** bach's "Slice Note": cuts the note in two at the time `ms`; the second half becomes a chord of its own.
        A glide is cut where it stands at that moment. The slots go to both halves as they are (cutting a
        function slot in two comes with the slots, stage 4e). */
    bool slice (Roll&, RollSelection&, const NoteRef&, double ms);

    // --- Stage 4c.1: the keys on notes -----------------------------------------------------

    /** How far one press of an arrow moves an onset or an end, in ms: bach's 20 ms at a zoom across of 100 %,
        more when zoomed out (`CONST_ONSET_SHIFT_FROM_KEYBOARD / zoom_x`), five times that with "fast", rounded
        to whole ms and at least 1. */
    double keyStepMs (double zoomAcross, bool fast);

    /** bach's ⌃A to ⌃G (`change_pitch_to_note_from_diatonic_step_fn`): every selected note becomes the natural
        note of that letter (0 is C, 6 is B) nearest to where it is. The glide of a note keeps its shape. */
    bool setPitchClass (Roll&, const RollSelection&, int degree);

    /** bach's "Snap Pitch To Grid": the selected notes go onto the grid of `grid` cents. A note that has a
        name keeps its letter where the new pitch can still be written with it. */
    bool snapPitches (Roll&, const RollSelection&, double grid);

    /** Every selected note goes to its next spelling (`notation::spellings`, on the grid of `toneDivision`
        steps to the tone), and from the last back to the automatic one. The pitch itself does not change. */
    bool respellNext (Roll&, const RollSelection&, int toneDivision);
    /** One note to one spelling out of `notation::spellings` (the first of them: the automatic one). */
    bool respell (Roll&, const NoteRef&, const notation::Spelling&, int toneDivision);
    /** bach's "Retranscribe Pitches": the selected notes are spelled the automatic way again. */
    bool retranscribe (Roll&, const RollSelection&);

    // --- Stage 4c.2: the time grid ----------------------------------------------------------

    /** A time on the nearest line of a grid of `step` ms that has a line at 0; never before 0. */
    double snapMs (double ms, double step);
    /** bach's snaponset: the selected chords start on the nearest line of the grid. */
    bool snapOnsets (Roll&, RollSelection&, double step);
    /** bach's snaptail: the selected notes end on the nearest line of the grid (never shorter than 1 ms). A glide keeps its shape. */
    bool snapTails (Roll&, const RollSelection&, double step);

    // --- Stage 11e: a grid that need not be even ---

    /** The lines onsets and ends snap to. Either an even one (`step` ms from 0 on, as above) or, for a roll in
        musical time, the lines of its beat grid (`lines`, in order: see MusicalTime.h); outside those lines nothing
        snaps. Neither: no grid. */
    struct TimeGrid
    {
        double step = 0.0;
        std::vector<double> lines;

        bool isOn() const               { return step > 0.0 || ! lines.empty(); }
        /** The line nearest to `ms` (never before 0); `ms` itself without a grid, and beyond the first and last line. */
        double snap (double ms) const;
        /** The next line after `ms` (direction +1) or the one before it (-1), a line that `ms` stands on not counted;
            `ms` itself when there is none. */
        double next (double ms, int direction) const;
        /** The distance between the lines around `ms`: what one step is worth there. 0 without a grid. */
        double stepAt (double ms) const;
    };
    bool snapOnsets (Roll&, RollSelection&, const TimeGrid&);
    bool snapTails (Roll&, const RollSelection&, const TimeGrid&);

    /** Where the selection begins: the earliest onset of a chord with a selected note that is free to move; -1
        without one. */
    double firstOnset (const Roll&, const RollSelection&);
    /** A move through time that is not even, as along the beats of bars with different tempi: every chord with a
        selected note goes where `to` sends its onset (never before 0), as a whole, and its notes end where `to`
        sends their ends (never shorter than 1 ms). What is locked stays. */
    bool retime (Roll&, RollSelection&, const std::function<double (double)>& to);
    /** The selected notes end where `to` sends their ends; an end that would not come after its onset stays.
        `trim`: the points of a glide keep their places in time, as with `trimEnd`. */
    bool retimeEnds (Roll&, const RollSelection&, const std::function<double (double)>& to, bool trim);

    // --- Stage 4c.2: entry note by note (bach's linear editing) ------------------------------
    //
    // A cursor stands in one voice, at a time and on a natural note; letters, digits and a few other keys
    // put notes there or change the chord that starts there. What follows is what those keys do to the
    // roll; where the cursor is and how it moves is the window's affair (UI/EditionPage).

    /** The chord of a voice that starts at `ms`, give or take `tolerance` ms: its index, or -1. */
    int chordAtOnset (const Roll&, int voice, double ms, double tolerance);
    /** When the longest note of a chord ends. */
    double endOf (const Chord&);
    /** The natural note of a letter (0 is C, 6 is B) nearest to a pitch; of two as near, the one in the pitch's own octave (as bach). */
    double nearestOfLetter (double aroundCents, int degree);
    /** The note of a chord that is drawn on the cursor's line or space (`cursorCents`, a natural note), on a grid
        of `toneDivision` steps to the tone: its index, or -1. A C sharp is drawn on C; a D flat on D. */
    int noteOnCursor (const Chord&, double cursorCents, int toneDivision);

    /** A letter (K55): the note on the cursor, or else every note of the chord, becomes that natural note, the one nearest to the cursor. */
    bool linearPitch (Roll&, int voice, int chord, double cursorCents, int degree, int toneDivision);
    /** + and - (K57): the note on the cursor, or else every note of the chord, goes a step of the pitch grid up
        (`direction` 1) or down (-1) and keeps its letter: C, C an eighth sharp ... C sharp, where a sign reaches. */
    bool linearAlter (Roll&, int voice, int chord, double cursorCents, int direction, int toneDivision);
    /** A digit (K54): every note of the chord gets this duration. */
    bool linearDuration (Roll&, int voice, int chord, double duration);
    /** The control key with + and - (K57): every note's duration changes by `ms`, or is multiplied by `factor` when that is not 1. */
    bool linearStretch (Roll&, int voice, int chord, double ms, double factor);
    /** N (K56): one more note in the chord, on the cursor, as long as the chord's first note. False when the chord has that very pitch already. */
    bool linearAddNote (Roll&, int voice, int chord, double cursorCents, int velocity);
    /** Backspace (K58) and shift with it (K59): the chord goes, or only its note on the cursor (the chord with it when that was its last). */
    bool linearDeleteChord (Roll&, int voice, int chord);
    bool linearDeleteNote (Roll&, int voice, int chord, double cursorCents, int toneDivision);

    // --- Stage 4d.1: copy and paste, align, distribute, legato, ripple delete -----------------
    //
    // As bach.roll does them (`roll_copy_selection`, `roll_paste_clipboard`, `align_selection_onsets`,
    // `equally_respace_selection_onsets`, `legato`, `roll_delete_selection` with "ripple").

    /** What a copy holds: for every voice of the roll it came from, the chords that had selected notes, with
        those notes only, and the onset of the first of them. */
    // --- Stage 4e.2: glide points and tails (bach's pitch breakpoints) ---

    /** True when points are selected and every one of them is a tail. */
    bool onlyTails (const RollSelection&);
    /** The notes whose tail is selected, as a selection of notes (for the edits of a duration). */
    RollSelection notesOfTails (const RollSelection&);

    /** bach's ⌥-click on a duration line: a new point at `position` (0 to 1 along the note), on the line as it is,
        so that the glide keeps its shape; a curved segment is cut in two, each with half its slope. Returns the
        point's index, or -1 (a locked note, a place at or beyond the head or the tail). */
    int addPoint (Roll&, const NoteRef&, double position);
    /** bach's ⌘-click on a point: it goes. A tail goes back to the pitch of its note, with a straight line. */
    bool removePoint (Roll&, const PointRef&);
    /** The delete key on selected points: the same for every one; the points that went leave the selection. */
    bool removePoints (Roll&, RollSelection&);
    /** A drag of the selected points: in time (a point stays between its neighbours; a tail changes the duration
        of its note, or trims it) and in pitch (onto the pitch grid when `pitchGrid` is more than 0). */
    bool movePoints (Roll&, const RollSelection&, double ms, double cents, double pitchGrid, bool trim);
    /** The point that ends the segment of the duration line at `position`: an index, -1 when the note has no
        glide points (its line is straight, and a slope would not show). */
    int segmentAt (const Roll&, const NoteRef&, double position);
    /** bach's ⌃-drag on a segment: `delta` more slope on the segment that leads to that point (as the hand moves:
        up bends the line upward), kept within -1 to 1. */
    bool changeSlope (Roll&, const NoteRef&, int point, double delta);
    /** bach's Esc: the segment that leads to each selected point is straight again. */
    bool resetSlopes (Roll&, const RollSelection&);

    /** A typed value for one point: its time in ms from the start of its note (not for a tail: that is the note's
        duration), its pitch in cents from the pitch of its note, the slope of the segment that leads to it. A null
        leaves that value as it is. */
    bool setPoint (Roll&, const PointRef&, const double* ms, const double* cents, const double* slope);

    /** A copied duration line: the points of one note, as places along it and pitches from its own pitch. */
    struct LineClip
    {
        std::vector<Breakpoint> points;     // empty: a straight line (pasting it takes a glide away)
        bool filled = false;
    };
    LineClip copyLine (const Roll&, const NoteRef&);
    /** Gives every selected note that is not locked the copied line; its duration stays. */
    bool pasteLine (Roll&, const RollSelection&, const LineClip&);

    struct Clip
    {
        std::vector<std::vector<Chord>> voices;
        std::vector<juce::String> engines;     // stage 4e.1: the engine of each of those voices (empty: not named)
        double onset = 0.0;

        bool isEmpty() const;
        int numNotes() const;
        int firstVoice() const;         // the first voice that holds something, or -1
    };

    /** The first voice that has something selected, or -1. */
    int topmostVoice (const RollSelection&);
    /** The onset of the first and of the last chord that has something selected; false when nothing is selected. */
    bool onsetSpan (const Roll&, const RollSelection&, double& first, double& last);

    Clip copy (const Roll&, const RollSelection&);

    /** Puts the clip's chords into the roll as new chords and selects them (nothing else stays selected).
        `keepOnsets`: at the times they were copied from; else the first of them comes at `ms` and the rest
        keep their distances. `firstVoice`: the voice in which the clip's first voice with content lands, the
        others following below it; -1 keeps the voices they were copied from. What would land below the
        roll's last voice is left out. False when nothing went in. */
    bool paste (Roll&, RollSelection&, const Clip&, bool keepOnsets, double ms, int firstVoice);

    /** bach's "Align In Time": every chord that has something selected starts when the first of them starts. */
    bool alignOnsets (Roll&, RollSelection&);
    /** bach's "Evenly Distribute In Time": the chords that have something selected, in the order of their
        onsets, start at equal distances between the first and the last of them. */
    bool distributeOnsets (Roll&, RollSelection&);
    /** bach's "Legato": every selected note lasts until the next chord of its voice begins (the next one that
        begins later; a note with no chord after it stays as it is). A glide keeps its shape. */
    bool legato (Roll&, const RollSelection&);
    /** bach's "Ripple Delete Selection": the selection is deleted, and everything that began at or after the
        last selected onset (chords of every voice, markers) moves earlier by the distance between the first
        and the last selected onset. */
    bool rippleDelete (Roll&, RollSelection&);

    // --- Stage 4d.2: bach's groups; align and merge ------------------------------------------
    //
    // A group is a set of chords that are selected together: a click on one of them selects them all
    // (bach's `move_preselecteditems_to_selection` with `use_groups`).

    /** The selection with every group that has something selected taken in whole. */
    RollSelection withGroups (const Roll&, const RollSelection&);
    /** The group that every selected chord is in, when they are all in one and the same; else 0. */
    int groupOfAll (const Roll&, const RollSelection&);
    /** The group of the chord of this note, or 0. */
    int groupAt (const Roll&, NoteRef);
    /** bach's ⌘G (`build_and_append_group_from_selection`, `delete_group`): when every selected chord is in
        one and the same group, that group is dissolved; otherwise the chords that have something selected
        become a new group (leaving the groups they were in). Fewer than two chords make no group.
        `made` tells which of the two happened. False when nothing changed. */
    bool toggleGroup (Roll&, const RollSelection&, bool& made);
    /** A group that is left with one chord is no group any more. Called after every change. */
    void dropLoneGroups (Roll&);

    /** Maket's own, beside "Align In Time": the chords that have something selected start when the first of
        them starts, and those of one voice become one chord, with the notes of all of them from low to
        high. What is locked stays as it is. Chords of different voices stay apart. */
    bool alignAndMerge (Roll&, RollSelection&);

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
        // Stage 13a.2: a change to the proportion strip of the roll is a step as well; the roll is then the same
        // before and after. Null: the strip did not change.
        std::shared_ptr<const ProportionStrip> stripBefore {}, stripAfter {};
    };

    void clear();
    /** A change was made. Forgets what was undone. */
    void record (Step);
    /** Stage 4c.1: the last change went on (a key held down, or pressed again at once): its step now leads to
        this roll instead, so that one undo takes the whole run back. False when there is no step to go on from. */
    bool extendLast (std::shared_ptr<const Roll> after, const RollSelection& selectedAfter);
    bool canUndo() const                { return position > 0; }
    bool canRedo() const                { return position < (int) steps.size(); }
    juce::String undoName() const       { return canUndo() ? steps[(size_t) position - 1].what : juce::String(); }
    juce::String redoName() const       { return canRedo() ? steps[(size_t) position].what : juce::String(); }
    /** One step back: the step to go to the `before` of; null when there is none. The pointer holds until the next call. */
    const Step* undo();
    /** One step forth: the step to go to the `after` of; null when there is none. */
    const Step* redo();
    int numUndos() const                { return position; }
    /** Stage 7b: something the rolls name was renamed outside them (an instrument of the project). Every roll kept
        here goes through `how`, which gives the roll back as it is or a changed copy; the steps stay as they are. */
    void mapRolls (const std::function<std::shared_ptr<const Roll> (const std::shared_ptr<const Roll>&)>& how);

    /** How many steps are kept for a roll of that size: 200 for an ordinary roll, fewer for a very large one
        (each step keeps the whole roll), never fewer than 20. */
    static int stepsFor (int numNotes);

private:
    std::vector<Step> steps;
    int position = 0;           // the steps before this one are done, the others undone
};

} // namespace maket
