# Edition

The Edition commands change many notes, or the curves of many notes, in one go. They come from the EDITION modules of ScAst, from bach and cage, from Trajet's tools for curves, and from Maket itself. The page The Edition commands, one by one lists every one of them with what it does.

## The panel and the menu

- ⌘E shows the Edition panel beside the roll (Edition > Show the Edition Panel). It lists the commands under their headings. A click chooses one: under the list stand what it does and its settings.
- Apply acts on the selected notes, and only on those. A selected voice counts as all its notes. A double click on a command applies it too.
- The Edition menu has every command with the settings it would use; an item applies it at once. Settings are changed in the panel.
- ⌘R applies the command used last again, to what is selected now. ⇧⌘R does so with a new seed, for a command that uses chance.
- One undo takes a command back, whatever number of notes it changed.
- Every command has a line on Utilities > Keys and mouse under Edition, without a key at first: give the ones you use a key of their own.

## Commands on a curve

A command on a curve changes one slot of the selected notes: the one the panel's Slot names. It follows the slot window that is open. The list beside it says how many of the selected notes hold a curve there.

- Reverse the Values, Reverse the Spacing, Play the Curve Backwards, Turn Upside Down.
- Rotate the Values, Rotate the Spacing, Scale the Values, Shuffle the Values, Shuffle the Spacing.
- Repeat the Curve, Repeat in Rising Steps, Thin the Curve, Smooth the Curve.
- Draw a Wave, Draw by Chance, Draw a Formula: these draw a new curve into the slot of every selected note. In a formula t runs from 0 to 1 over the note and s is the seconds since its start.
- Copy to Another Slot, Move to Another Slot.

## Curve B

Keep as Curve B keeps the curve of the selected note aside. Other commands then use it: Join with Curve B, Morph towards Curve B, and Curve B over the Notes, which lays the curve over all selected notes from the first start to the last end and gives every note its piece. Velocities, Speed, Transpose and Shift the Frequencies along Curve B read it as a shape over the passage.

## Commands on notes

- Play the Notes Backwards, Mirror the Pitches, Transpose, Shift the Frequencies.
- Stretch in Time, Move in Time, Rotate in Time, Repeat Faster or Slower.
- Cut the Notes: at the playhead, at a time, in equal parts, every so many ms, or in proportions such as 3:5:2:1.
- Notes to One Gliding Note, Chords to Single Notes.
- Vary by Chance: start, pitch, length and velocity, each by at most the amount given.
- Sounds by Chance: a sound in slot 1 for every selected note, drawn from the names typed or from all the sounds its voice offers.

A command with chance has a seed: the same seed gives the same result again.

## As a new snippet

With As a new snippet ticked in the panel, the open snippet stays as it is and the result goes into a new snippet beside it in the library, named after the command. Not ticked, the notes are changed in place.

## Presets

A preset is a command's settings under a name. The panel's box Preset saves the settings as they are, fills a preset's settings into the panel, renames and deletes. In the Edition menu a command with presets becomes a small menu, and a preset there is applied at once. Presets are kept on the Mac for all projects; Export all presets and Import presets pass them to another Mac.

## Other commands of the Edition menu

- Quantize (⌥⌘U), Engraved Preview (⌥⌘P), Musical Time, Re-bar, Snap to the Beat Grid and Open the Linear Original: see the topic Bars, quantising and musical time.
- Script Window (⌥⌘E) and the command Run a Script: see the topic Scripts.
