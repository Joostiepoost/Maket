# The roll: looking and playing

A snippet of notes opens as a roll: proportional notation on paper, as bach.roll draws it. Time runs from left to right in milliseconds, every voice has its staves and clefs, and a note is a head with a duration line as long as the note lasts.

## What is on the paper

- Voices under one another, each with its name at the left and a tag under the name that says what it plays on (conTimbre, synth, soundfont, VSTi/MIDI, open, silent).
- Accidentals on the pitch grid chosen above the roll: semitones, quarter tones or eighth tones, with bach's signs.
- A glide is a duration line that leaves its level: the note slides to other pitches along its length.
- Markers are vertical lines with a name. Some have a role: a bar line, a time signature, a tempo, a division of a bar. Where a roll has bars, a strip along the top shows each bar's number, its metre and its tempo.
- Behind the notes, faintly: the curves of the slots chosen in View settings, and beside a note the text of slot 1 (its sound).
- Velocity shows as grey, as a colour from blue to red, or as transparency: a choice in View settings.
- Muted notes are paler, locked ones have their own colour, solo ones too; a voice's name takes the colour of its state.

## Zoom and scroll

- ⌘= and ⌘- zoom in time; ⌥⌘= and ⌥⌘- make the staves larger and smaller; ⌘0 shows the whole roll.
- The wheel or two fingers scroll. With ⌘ held the wheel zooms in time, with ⌥ it zooms the staves.
- ⌥⌘ and a drag on the paper zooms into the dragged stretch; ⌥⇧⌘ and a drag zooms out. ⌃⌥ and a drag moves the paper by hand.
- Drag on a voice's clef with ⇧ to change the space above the voice, with ⌥⇧ the space under it.

## View settings

The button View settings above the roll opens the choices of what the roll shows: stems, duration lines, groups as beams, bars, beats and tempi, the text of slot 1 and its size, dynamics, lyrics, annotations, the curves behind the notes and which slots they come from, the time grid, and the two snaps. They are preferences of this Mac and are also on Utilities > Preferences under Editing a roll.

## Playing

The second row above the roll holds the transport: Play, Play ps, Stop, Loop, and where the playhead is.

- Space plays from the playhead and stops. After Stop the playhead is back where play began; ⌥Space plays on from where it stopped; Return puts the playhead at the start.
- A click in the time ruler puts the playhead there.
- ⇧Space is Play prescheduled: the same sound, with nothing on the screen following it. For heavy and tightly timed passages.
- ⌥⇧Space plays only the selected notes. ⌥V lets the selection sound at once, all together, to hear the pitches; so does ⌘ and a click on empty paper.
- The loop: drag in the ruler with ⌥ held. The region shows in the ruler and the Loop button switches it on and off; ⌥ click in the ruler takes it away.
- A note that already sounds where play begins plays what is left of it, at the pitch its glide has reached and with its curves at that moment.
- Mute and solo follow bach: what is muted does not play (a note, a chord or a voice); when anything is solo, only that plays. ⌘U mutes, ⌘J solos, ⌘L locks the selection; a voice's menu (right click on its name) does it for the voice.
- One thing sounds at a time: playing a snippet stops the build surface, and the other way round.

After Play a line under the roll names what stayed silent and why: an instrument without a port or a plugin, a soundfont that is missing, a voice the project has no instrument for.

## The inspector

With something selected the inspector shows it: a note with its pitch, onset, length, velocity and slots; a chord; a voice with its name, clefs and instrument; a marker with its name and role. Values can be typed. ⌘I gives the inspector the keys: the arrows then go from element to element, Return goes into a chord's notes, Escape goes out, Tab opens the next field.

## The proportion strip

Under the time ruler lies a strip that cuts a frame into fractions: the whole snippet, the selected notes, or a span you drag on it. It draws halves, thirds, quarters and finer as the zoom allows, and series over them (the golden section, Fibonacci, harmonic, primes). Notes, tails and markers catch on its lines. Named marks can be put on it. The strip is shown and hidden in the Edit menu; its own menu opens with a click on its label at the left.

## The engraved preview

Edition > Engraved Preview (⌥⌘P) shows a strip under the roll with the roll as engraved music, quantized with the settings of Quantize as they stand. It needs bars. It is read only and follows the roll.
