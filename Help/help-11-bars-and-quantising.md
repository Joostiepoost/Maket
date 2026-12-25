# Bars, quantising and musical time

A roll is in linear time: every note has its place in milliseconds. Bars are drawn into it with markers, as in bach.roll, and from there a passage can be quantized into measured music, written out for a notation program, or worked on in musical time.

## Bars

- A marker with the role bar line or time signature begins a bar. Markers with the role measure division place the beats inside a bar. The role is set in the inspector of the marker, or in its menu.
- When a roll has at least one such marker, a strip along the top of the paper shows each bar's number, its metre where it changes, and its tempo.
- The tempo of a bar is worked out, not typed: it is the tempo at which the bar's metre fills the time between its two bar lines. Three quarters in 3000 ms are a quarter at 60.
- Before any time signature the metre is 4/4. Bars that no marker begins (before the first, after the last) are drawn with a dashed line.
- 5/8 counts as 3+2 and 7/8 as 3+4 unless division markers say otherwise.
- The beats are faint lines. View settings shows and hides bars, beats and tempi.

The rules are those of bach.quantize with its measures on auto.

## Quantize

Edition > Quantize (⌥⌘U) fits the notes of the roll in front into its bars. The roll itself stays as it is. The window asks:

- The smallest units, as in bach.quantize: the note values a beat may be cut into.
- The result: a new snippet, a bach.score file, a MusicXML file for MuseScore, Dorico or Sibelius, or a MusicXML file with the names of slot 1 as text over the staff.
- Settings: as they stand, bach's own settings, or a set kept under a name. All settings opens the second window with every setting bach.quantize has. Keep set keeps them all under a name, for all projects.

Without bars Quantize says so. The line under the roll tells what was written.

## The engraved preview

Edition > Engraved Preview (⌥⌘P) shows the roll as engraved music in a strip under it, quantized with the settings as they stand. It follows the roll while you work, which shows at once what a change of an onset does to the notation.

## MusicXML

A MusicXML file holds the quantized notes with their note values, ties, tuplets and beams; a part for each voice; the tempi as metronome marks; the pitch as the roll draws it, with the accidentals by eighths of a tone and the exact alteration, so that a program that plays the file has the exact pitch; the dynamics as marks and hairpins; lyrics and annotations. Dorico and MuseScore show the microtones. MusicXML files also come in through File > Import.

## Musical time

Edition > Musical Time puts the roll in front in musical time, or back in linear time. It needs bars.

- The paper shows the beat grid in place of the even time grid: the note values of View settings, Note values of the beat grid, inside every beat of every bar. "1/16 1/12" draws each beat in four and in three at once.
- Notes begin and end on those lines when they are added, dragged or pasted. Begin the drag first and then hold ⌃ to leave a note between the lines.
- A move goes along the beats: every note keeps its note value where the tempo differs.
- The arrows go from line to line.
- A tempo typed for a bar takes its notes along: select a bar line and type in Tempo of its bar. The bar gets longer or shorter, what is in it keeps its place in the bar, and everything after it moves along.
- Quantize into a new snippet gives a snippet in musical time. Edition > Open the Linear Original opens the snippet it came from.

In both times the inspector of a chord has a field In its bar (bar 3, beat 2 + 1/16), which can be typed, and Edition > Snap to the Beat Grid takes the selected notes to the nearest lines.

## Re-bar

Edition > Re-bar writes the same music under other time signatures, and at another tempo if wanted. It also lays bars over a roll that has none.
