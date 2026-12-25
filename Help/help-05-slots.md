# Slots

Every note carries slots, as in bach.roll: places that hold a text, a message or a curve along the note. What a slot means depends on the engine the note's voice plays on.

## The project's slot table

A project has one table of 30 slots, shown on Utilities > Slots. A voice shows the slots of its own engine, under that engine's names.

- Slot 1 (key T), a text: the sound. On conTimbre the program (the name of the technique), on the synth the waveshape, on a soundfont the preset, on VSTi/MIDI a name the instrument turns into a program change or controllers.
- Slot 2 (M), a curve: the level along the note. On conTimbre the dynamic, on the synth and soundfonts the amplitude, on VSTi/MIDI controller 1 unless the instrument says otherwise.
- Slot 3 (V), a curve: on conTimbre the gain (from -20 to +20 dB), on the synth the waveshape, on a soundfont the volume, on VSTi/MIDI controller 11.
- Slot 4 (O), a message: on conTimbre messages to the ePlayer with the note, on the synth the filter type.
- Slots 5 and 6 (P, I): on the synth the filter's cutoff and resonance; on VSTi/MIDI lanes.
- Slots 7 to 19 and 25 to 30: lanes, curves that an instrument on VSTi/MIDI sends as controllers, as the channel's pressure, as a plugin's dial or as the bend. Where each lane goes is set per instrument on Utilities > Instruments.
- Slots 20 to 24 (D, L, R, H, A), for every engine: dynamics, lyrics, articulations, notehead, annotation.

A roll that still has a slot table of its own, from bach, keeps it and shows its own names.

## Opening a slot

- Press the slot's key with a note selected: T M V O for slots 1 to 4, and so on. Every slot has its line on Utilities > Keys and mouse, so each key can be changed and a slot without a key can get one. The digits are not used.
- Right click on a note, Slots: the slots of its voice, with a tick at those the note holds something in.
- The inspector lists the typed slots of the selected note; a text or a message can be typed there.

The window opens beside the note.

- For a text or a message the content stands selected, ready to be typed over. Enter takes it over. ⌥Enter gives it to every selected note. Escape closes the window and leaves the slot as it was.
- On a voice of the synth, of a soundfont or of an instrument with named sounds, slot 1 lists the names: click one, or ⌥ click to give it to every selected note.
- ⇧Tab and ⌥⇧Tab go to the next and the previous slot of the voice.
- A double click on the window's header opens the content as text in a larger editor. ⌘ and a double click on the header empties the slot.

## A sound lasts

A sound named in slot 1 counts from that note on: the notes after it in the voice take it too, until a note names another one. So a program is written once, where it changes, as on the ePlayer.

## Curves

The window of a curve slot shows the curve along the note: time across, the value in the slot's own unit upward.

- A click on the line adds a point; drag a point to move it. ⌘ and a click deletes a point.
- ⇧ while dragging keeps to one direction. ⌥⇧ snaps the height to round values. ⌃⇧ takes the points after it along. ⌥ lets a point pass its neighbours, which are deleted.
- ⌃ and a drag on a segment bends it.
- A double click on a point puts it midway between its neighbours; with ⇧ at the height of the point before, with ⌥ at the height of the point after.
- Drag a rectangle with ⇧ to select points. Hold ⌘ when you let go for the dilation rectangle: its handles stretch the selected points across and in height.

A curve stretches with its note when the note gets longer or shorter.

## Copying slots

- ⌘C with a slot window open copies that slot, or the selected points of its curve. ⇧⌘C copies all slots of the note.
- ⌘V pastes what was copied last into the selected notes. ⌃⌘V pastes points and keeps the points that stand between them.
- Right click on a note, Copy, Copy Slot offers one slot by name or all of them.

## Seeing slots on the paper

The text of slot 1 stands beside the notes, and the curves of chosen slots are drawn faintly behind the notes. Which slots, how strongly, and the size of the text are in View settings.

## Changing many curves at once

The Edition commands work on the curve of one slot in all selected notes: reverse, rotate, scale, smooth, thin, draw a wave or a formula, lay Curve B over the notes, copy or move a curve to another slot. See the topic Edition.
