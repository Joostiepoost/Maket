# Editing notes

The gestures and keys of the roll are bach.roll's wherever bach has them, with the added keys as in bach. Every one of them is listed, as set on this Mac, in the page Keys and mouse, and can be changed on Utilities > Keys and mouse. One undo (⌘Z) takes back one change, whatever number of notes it touched; ⇧⌘Z does it again.

## Selecting

- A click selects a note; a click on a chord's stem or a drag of a rectangle selects more. ⇧ adds to the selection or takes out of it.
- ⌘A selects everything. ⌘ with the arrows goes from element to element: left and right through the chords, up and down through the notes of a chord and the voices.
- A click on a voice's name selects the voice: a command then counts all its notes.
- ⌘G makes the selected chords a group, which is then selected as a whole; ⌘G again dissolves it.

## Adding and deleting

- A double click on empty paper adds a chord of one note there, in the voice whose room was clicked. Its length is the preference Length of a new note.
- ⌫ deletes the selection. ⌘ and a click on a notehead deletes that note. What is locked stays.
- Ripple delete (Edit menu) deletes the selection and closes the gap it leaves.

## Dragging

- Drag a notehead or a duration line: left and right move the onset, up and down the pitch. Everything selected moves along. A direction starts to follow the mouse once it has gone a few pixels that way, so that a drag sideways does not change the pitch.
- ⇧ while dragging keeps to the direction the drag began in. ⇧⌘ gives fine steps, and notes stay in their voice.
- ⌥ and a drag copies the selected notes and drags the copies. ⌥⇧ and a drag up or down copies into the same chords.
- ⌃ and a drag up or down on a notehead changes the velocity.
- Drag the tail (the end of a duration line): left and right change the length, up and down the pitch the note glides to.
- ⌃⇧ while dragging left or right trims: on a note its start moves and its end stays, on a tail its end moves; the points of a glide keep their times.

## The grids

- The pitch grid is chosen above the roll: semitones, quarter tones or eighth tones. With Snap pitch to the grid on (Edit menu), dragged and added notes land on it.
- The time grid is drawn on the paper. Snap onsets and Snap ends (View settings) make notes begin and end on its lines.
- To drag a note between the lines of the time grid, begin the drag first and then hold ⌃. With ⌃ held before the press, the drag changes the velocity instead.
- In musical time the grid is the beat grid of the bars; see the topic Bars, quantising and musical time.

## With the keys

- The arrows move the selected chords in time (left and right) and in pitch by a step of the grid (up and down). ⇧ with left and right goes five times as far; ⇧ with up and down goes an octave.
- ⌥ with left and right makes the notes longer and shorter. ⌃⌥ does the same while a glide's points keep their times.
- ⌃ with a letter from A to G takes the selected notes to the nearest note of that name. ⌥E goes through the spellings of the same pitch.
- ⌘Y aligns the selected chords in time; ⌥⌘Y aligns them and merges those of one voice into one chord; ⌘F spreads them evenly; ⌥L makes them legato.

## Cut, copy, paste

- ⌘C copies and ⌘X cuts the selected notes. ⌘V pastes where the mouse is: the first copied chord comes at the mouse's time, in the voice the mouse is over. ⇧⌘V pastes at the times they were copied from. ⌥⌘V pastes in place of the selection.
- Notes can be pasted into another snippet.

## Entry note by note

⇧N begins and ends bach's linear editing; so does ⌃ and a click on a staff. A cursor stands on the staff: the letters A to G add a note, the digits give its length in steps, the arrows move the cursor, N adds a note to the chord, + and - change the octave, ⌫ takes back, Escape leaves. The preferences under Editing a roll set its time step and whether the chord sounds.

## Glides

- ⌥ and a click on a duration line adds a glide point; drag it up and down for its pitch, left and right for its place.
- ⌘ and a click on a glide point deletes it.
- ⌃ and a drag on a segment bends it.

## The dilation rectangle

Draw a selection rectangle and hold ⌘ when you let go: the rectangle stays, with handles. Its corners and edges stretch the selection in time and in pitch; a drag inside it moves the selection. A press anywhere else takes it away.

## Voices

A click on a voice's name or clefs selects the voice; a double click on the name types it. A right click on the name or the clefs opens its menu: its clef, its instrument and engine, mute, solo and lock, a voice inserted before or after it, the voice moved up or down, the voice deleted. The tag under the name shows the engine; a click on it changes it.

## Markers

- ⌥⇧ and a click on empty paper adds a marker; so does Add Marker in the paper's menu (right click).
- Drag a marker to move it. ⇧ lets it land on the nearest onset or tail. ⌃ takes everything after it along. ⌃⌘ stretches what lies between the marker before it and this one. ⌥ and a drag duplicates it.
- ⌘ and a click on a marker deletes it. A double click on its name renames it; the inspector sets its role (bar line, time signature, tempo, division).

## Dynamics and lyrics

- ⇧⌘D opens a field under the staff at the selected chord: type marks and hairpins, such as p< f> o. Enter takes them over, Tab goes on to the next chord.
- ⇧⌘L does the same for lyrics. A syllable that ends with - gets a dashed line to the next.
- Dynamics to velocities and Dynamics to the level curve (Notes menu) turn the markings into what is played.
