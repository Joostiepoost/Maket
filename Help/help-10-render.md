# Render

Render writes what the build surface holds out as one snippet of notes. A render is not made for playing: you listen to the surface. It is a new starting point, to work on by hand in Maket or to take elsewhere as a bach.roll, MIDI, OpenMusic or MusicXML file.

## Render

Render is in the Edit menu, in the menu of a block and in the menu of an empty place on a track. It has no key until you give it one (Utilities > Keys and mouse, Build surface). A small window asks what:

- The whole surface, from 0.
- The selected blocks, a container with all that is in it.
- The loop's stretch of time, when a loop is drawn in the ruler.
- The container that is shown, when you are inside one.

It also asks a name (left empty, the render is named after what was rendered), whether each block gets a marker with its name where it begins, and what happens then: the surface stays as it is, or one block of the render takes the place of the blocks of notes that were rendered (sounds stay where they are). The render lands in the folder Renders of the library and opens. A line under the list says what it holds: how many notes from how many blocks, how many sounds, and anything that was left out.

## What a render holds

- The notes where they sound: each note at the time its block gives it, through every container, with its pitch, velocity, glide and the content of all its slots.
- Stretch: a block at ×1.50 gives onsets and lengths one and a half times as long, and curves with them.
- Windows: a block that shows a part of its snippet gives the notes of that part. A note that began before the part comes along with what is left of it.
- One voice for every voice name: voices of the same name in different snippets fall on one staff. A voice of the same name on another engine or instrument gets a staff of its own.
- What is muted is left out: muted tracks, blocks, voices and notes.
- Sounds become placeholder notes in silent voices: a note as long as the block of sound, with the sound's name and file in slot 1, followed by where in the sound the block begins, its gain and its fades. So you see where in the build each sound begins and ends.

## Where a note comes from

Select a note of a render: the inspector says which block it was rendered from, inside which containers, and whether it is as it was rendered or changed by hand since. A right click on a note offers Select the Notes of This Block and Show Its Block on the Build Surface.

## Render Again

A render remembers what it was made of. While it is in front, Render Again (Edit menu, the menu of a note or of empty paper) makes that again from the build surface as it is now and lays it into the render.

- Where: the whole render, the loop's stretch of time, or the stretch of the selected notes. Voices: all of them, or the voices of the selected notes.
- The notes that begin in the stretch give way to the fresh ones, in the voices you took. Everything else stays as it is.
- When notes that give way were changed or added by hand, a window counts them first, and Cancel leaves everything.
- It is one step of undo.

## From a render to a score

A render is a roll like any other. Draw bars with markers, then Quantize into a new snippet, a bach.score file or a MusicXML file for MuseScore, Dorico or Sibelius; or export it as MIDI or as an OpenMusic instance. See the topics Bars, quantising and musical time, and Import and export.
