# Maket

A standalone macOS application for composing with snippets. A snippet is a passage of notes in proportional notation in which every note carries slots, a fragment of audio, or a curve. Snippets are placed and nested on a build surface, rendered into a roll that is edited by hand, and played through several engines at once: the conTimbre ePlayer over OSC, instrument plugins and MIDI ports, a simple synth, custom engines in Max, and audio tracks.

Maket grows out of the Max/bach patch ScAst beta 4. It takes code and working method from [Projet](https://github.com/Joostiepoost/Projet), [Trajet](https://github.com/Joostiepoost/Trajet), Effet and Goblet, and is the first of a new family of score-based applications with ties to OpenMusic and Max/MSP.

macOS, Apple Silicon only. Built with [JUCE](https://juce.com) 9 and CMake. The full design is in the Maket proposal doc.

**Where the build stands: version 0.2.0 rc18c: the first full version** (0.2.0 rc15f, tested by Joost on 25 and 26 Dec 2026) **with the first version of the script helper.** Projects with a library of snippets in folders, the roll with all of bach.roll's editing and its slots, six engines (conTimbre, synth, soundfonts, plugins and MIDI ports, an open engine over OSC), the Edition commands and scripts with a debugger and, if you set one up, a helper that writes them with a language model on your own Mac, the build surface with containers, render, quantising with MusicXML, and a Help menu. See *Status* below; **if you are a colleague who wants to build and try Maket, read *Building* and *A first run* and then use Help inside the app**: the long sections further down are the record of how each stage was built and tested.

## Building

Requirements: a Mac with an Apple processor, Xcode (opened once, licence accepted), Homebrew, CMake (`brew install cmake`) — the same as for Projet, Trajet and Effet.

In Terminal:

```
git clone https://github.com/Joostiepoost/Maket.git
cd Maket
./build.sh
```

(With the repository already on the Mac: `git pull` in its folder, then `./build.sh`.)

The first build downloads JUCE and takes a few minutes; later builds are much faster. The app opens when the build finishes, and lives at `build/Maket_artefacts/Release/Maket.app`.

Since stage 11d the build also downloads Verovio 6.4.1 (the engraving library that draws the engraved preview, about 50 MB) and builds it into Maket. That happens once, at the first build after the pull, and takes some minutes more (about 300 source files); `./build.sh tests` then uses the same copy. To use a copy of Verovio that is already on the Mac: `cmake -B build -DMAKET_VEROVIO_PATH=/path/to/verovio` (the tag `version-6.4.1`), once.

If Terminal answers `permission denied`, run `chmod +x build.sh` once and try again.

To skip the JUCE download, point the build at the copy Projet (or Trajet) already downloaded:

```
cmake -B build -DMAKET_JUCE_PATH=../Projet/build/_deps/juce-src
./build.sh
```

(Adjust the path to where your Projet folder is. Only needed once; the setting is remembered.)

Other options:

- `./build.sh debug` — Debug build (slower, more checks)
- `./build.sh xcode` — generate and open an Xcode project, for debugging
- `./build.sh tests` — build and run the console test program (see *Using stage 0b* below)

## A first run

For a colleague who built Maket from a clone, on a Mac that never ran it:

- **Maket opens without anything being set.** There is no ePlayer address to give, no folder to make and no project needed first. It says on its start panel that it is new on this Mac, and the Help window opens beside it on *Getting started*, which goes through what there is to set: the audio output, where the conTimbre ePlayer listens (only when you use conTimbre), the folders, the standard pitch. All of it is on *Utilities > Preferences*.
- **Without conTimbre everything else works.** Maket's own synth, soundfonts (.sf2 files you bring into a project), plugins (Audio Units and VST3 instruments the Mac has) and sound files play by themselves. Nothing of conTimbre is in Maket: voices on conTimbre need your own conTimbre with its ePlayer for Max, listening for OSC on port 46001.
- **Help is in the app**: the *Help* menu, or the *Help* button on the start panel. Fifteen topics follow the order of the work, and three pages list every key and mouse gesture as it is set on your Mac, every preference and every Edition command. Its search field searches all of it.
- **A project is a folder.** To open one that was sent to you, unzip it anywhere and choose *Open project…* (or drop the folder on the window). To try Maket without one, run `./build.sh tests` once: it writes trial projects into `Temp/written by Maket/` (the last one is *Last stage of 15f by Maket*), and ends with `All 945 checks passed.` when everything on your Mac is as it is here.
- **The app** lies at `build/Maket_artefacts/Release/Maket.app` and can be dragged to *Applications*. Built on your own Mac it starts without any approval; a copy taken from another Mac is stopped by macOS the first time (System Settings > Privacy & Security > *Open Anyway*), because Maket is not signed with a Developer ID.
- **To get a newer Maket**: `git pull`, `./build.sh`.
- **Where Maket keeps things on the Mac**: `~/Library/Application Support/Maket` (preferences, keys, presets, the plugins it found) and, when you make them, `~/Documents/Maket` (projects, scripts, exports). Deleting the first makes Maket new on the Mac again; no project is touched.
- Maket is free software under the GNU AGPL, version 3 (*Help > About Maket*, and *Licence* below). It comes without any warranty.

## Status

Each step is cut into sub-stages that add one thing and are tested on Joost's Mac before the next begins. The sub-stages of a step are laid out when that step begins.

| Stage | Content | State |
| --- | --- | --- |
| 0a | Skeleton: repository, build script, the window with four empty tabs and the inspector | done |
| 0b | Skeleton: console test program and its report; this status table | done |
| 0c | Skeleton: preferences page and settings file (folders, OSC host and port) | done |
| 0d | Skeleton: buttons to hide and show the list and the inspector | done |
| 1a | Gate: list type and bach text reader | done |
| 1b | Gate: bach text writer | done |
| 1c | Gate: OSC sender, and a Max test patch that logs when each message arrives | done |
| 1d | Gate: timing tests of the OSC connection | done |
| 1e | Gate: the full conTimbre mapping (program, dynamic, gain, glissando, markers) | done; tested by Joost on 23 Nov. **The gate is passed** (Joost, 23 Nov) |
| 1f | Addressing by note, tuning (chords: abandoned on 24 Nov) | done, in the parts below |
| 1f.1 | The ways of the Max patch by switch (order, glissando to 0, spacing), to hear whether any of them matters; the comparison sets apart what is known of the patch | done; tested by Joost on 23 Nov: no difference, Maket keeps its own way |
| 1f.2 | A study of the ePlayer: one figure sent in ten ways (by pitch or by number, timing of the dynamics, dynamic correction), to find out what makes it follow its ramps | done; run by Joost on 23 Nov |
| 1f.3 | The second run of the study: is a note by number louder as such; which part of the timing matters by number; do slow starts come from the note before | done; run by Joost on 23 Nov |
| 1f.4 | A roll played by number (Maket's default from here on); the third run of the study: fast repeated notes, a glide by number, a chord-mode program | done; run by Joost on 24 Nov |
| 1f.5 | By number, the target of a dynamic ramp as a whole number; any command typed on the OSC test page; the fourth run of the study: one ramp per note in each form, plucked repeated notes | done; tried by Joost on 24 Nov: the form makes no difference, a ramp by number is a step from where the note is |
| 1f.6 | By number, a dynamic ramp sent as a step from the level before; the fifth run of the study: how such steps behave (it replaces the fourth run) | set aside on 24 Nov: the idea of steps did not hold (see 1f.7) |
| 1f.7 | By number, the target of a dynamic ramp on the ePlayer's scale from 0 to 1; the sixth run of the study: that scale beside the ramps by pitch, on the cello and the bass clarinet (it replaces runs four and five) | done; run by Joost on 24 Nov: by number and by pitch give the same dynamics |
| 1f.8 | Tuning: the standard pitch as a setting, sent to the ePlayer (`kammerton`) at the start of every play; a tuning check of 48 seconds | done; run by Joost on 24 Nov: the A lands on the frequency sent, within a third of a cent |
| 2 | Roll view and transport: staves, microtonal accidentals, duration lines, breakpoints, markers; play through conTimbre and the synth | in parts |
| 2a | A roll opens in *Library and edition*: staves and clefs per voice, notes with stems and duration lines in proportional time, a time ruler, zoom and scroll; on paper, as bach.roll. No accidentals yet | done; tested by Joost on 25 Nov. 2a.1: the direction of a stem by bach's own rule |
| 2b | Accidentals: bach's sign for every step of the eighth-tone grid, placed left of the chord by bach's method; the semitone grid as the other choice; a note the file gives by name keeps its letter | done; tested by Joost on 25 Nov. 2b.1: clusters as bach's small tree; velocity shown in grey, colour or alpha |
| 2c | Glides (pitch breakpoints) along the duration line, markers with their names and roles, the colours of what is locked, muted or solo | done; tested by Joost on 25 Nov |
| 2d | Transport on conTimbre: a playhead, play from any point, play prescheduled, stop, a loop region; voice names and the percussion clef as in ScAst | done; tested by Joost on 25 Nov |
| 2e | Sound from Maket itself: the audio output as a setting, a first plain synth (one sine per note), and per voice the choice of conTimbre, synth or silent | done; tested by Joost on 26 Nov. On his Mac the synth waits 91 ms for the ePlayer (*Synth timing*) |
| 2f | The closing of step 2: speed with a very large roll (measured, and made faster where it was slow), the looks gone through once more | done; tested by Joost on 26 Nov. **Step 2 is closed** |
| 3a | Audio on / Audio off in the tab row; panels of adjustable width; the window remembers how it was left; small tags when staves stand close; the sound card's clock held against the Mac's | done; tested by Joost on 26 Nov |
| 3b | Projects (a folder), a start panel with the projects opened last, the library for notes: bach rolls imported, a miniature of each, several open at once as tabs | done; tested by Joost on 27 Nov (3b and 3b.1) |
| 3c | Audio snippets in the library: import as lossless copies at the project's rate, a waveform miniature, a waveform view with play, stop and loop | done; tested by Joost on 28 Nov (a first round, also against Reaper; he goes on testing) |
| 3d | The build surface with audio: tracks, blocks, edges, gain, fades, crossfades, play and loop, undo. In parts: **3d.1** tracks, blocks, moving, edges, crossings, play, undo; **3d.2** drawing while playing made light, a block dragged below the last track makes a track; **3d.3** play without a moving playhead; **3d.4** a block's own gain and fades, the list of sounds to drag from, snapping | done; all four parts tested by Joost on 28 Nov |
| 3e | Note blocks on the build surface, linked to their snippets, playing in time with the sound; the project's list of voices for the ePlayer | done; tested by Joost on 29 Nov |
| 3f | The closing: one project, one orchestra (the library plays by the project's list too); a double click on a block opens its snippet; the timing project and the large surface for the closing tests; **3f.1** a redraw of a large surface made lighter | 3f tested by Joost on 29 Nov; 3f.1 built 29 Nov |
| 4a | Roll editing, first stage: selecting with the mouse and the keys as in bach.roll, the menus of the right button, lock, mute and solo, typed values in the inspector, undo, every change kept in the snippet, export as bach text, playing the selection, zoom by region and the dragging hand, the loop's ends and bar; every key and mouse gesture changeable under Utilities > Keys and mouse | tested by Joost on 1 Dec |
| 4b | The mouse on notes: adding and deleting, dragging pitch and onset (with a change of voice), duration and glide by the tail, velocity, copying, trimming, bach's dilation rectangle, slicing; the pitch names in the inspector as "F5 -1/8" | done; tested by Joost on 1 Dec |
| 4c | The keyboard and linear editing. In parts: **4c.1** the paper scrolls along with a drag; the arrows on notes (onset, duration, pitch, octave), ⌃A to ⌃G, the next spelling of a pitch, Snap Pitch To Grid, Retranscribe Pitches; the selection sounds on ⌥V and with ⌘-click on empty paper; **4c.2** what the test of 4c.1 found (keys on the Mac, the pointer of a trim, the larger signs), the time grid and its snapping, the View settings, entry note by note (linear editing) with the digit row of an azerty keyboard | 4c.1 tested by Joost on 1 Dec; 4c.2 tested by Joost on 1 Dec |
| 4d | Copy and paste, align, groups. In parts: **4d.1** what the test of 4c.2 left (settings kept after quitting; letters do nothing inside entry note by note); cut, copy, paste where the mouse is, at the original times and in place of the selection, also from one snippet to another; align and distribute in time; legato (with a key); ripple delete. **4d.2** bach's groups (⌘G), read from and written to bach's files, selected together and shown as beams; align in time and merge into one chord (⌥⌘Y) | 4d.1 tested by Joost on 1 Dec; 4d.2 tested by Joost on 2 Dec |
| 4e | Slots and engines, as agreed on 3 Dec (Claude doc "Maket — slots and engines: final proposal for stage 4e"). In parts: **4e.1** the project's slot table, an engine for every voice, new snippets, "Apply the project's slot table", slots for the open type, ScAst's MIDI channels; **4e.2** glide points and tails; **4e.3** the slot window, text and message slots, hot keys, program names; **4e.4** curves; **4e.5** copy and paste of slots; **4e.6** dynamics, lyrics, annotation; **4e.7** dynamics to velocities and to the level curve; **4e.8** a roll that goes out (the numbers its curves are written in), and the gain of conTimbre in steps; **4e.9** a wizard for rolls that come in | 4e.1 and 4e.2 tested by Joost on 6 Dec, 4e.3, 4e.4 and 4e.5 on 7 Dec, 4e.6, 4e.7, 4e.8 and 4e.9 on 8 Dec |
| 4f | Voices and markers, in parts: **4f.1** the voices (their menu, clefs, names, order, ensembles, the space between them); **4f.2** markers; **4f.3** markers selected, time signatures and tempi | 4f.1, 4f.2 and 4f.3 tested by Joost on 9 Dec |
| 4g | The synth's sounds and the soundfont engine, in parts: **4g.1** the synth's sounds (waveshapes, the curve from sine to saw, the filter, fade in and out); **4g.2** the soundfont engine (.sf2), and a sound that lasts from note to note | 4g.1 tested by Joost on 9 Dec; 4g.2 on 10 Dec |
| 4h | The closing test of step 4: a passage written from scratch on several engines, reopened and exported to bach | tested by Joost on 10 Dec: **step 4 is closed**, and the plan's steps 5 and 6 (the slots) with it |
| 7a | Step 7, the instruments. 7a: the project's list of instruments on its own page under Utilities, in place of the list "Voices of the ePlayer"; a level per instrument on the synth and on a soundfont | tested 11 Dec |
| 7b | A voice plays on an instrument: "Instrument" in the voice's menu, a renamed voice keeps its instrument, the tag names the instrument when it is not the voice's own name, and an instrument that Maket made goes when nothing uses it | tested 12 Dec |
| 7e | conTimbre's settings with the project: the ePlayer's address (host and port) is the project's own; a conTimbre instrument can have its notes addressed by pitch in place of by number | tested 12 Dec |
| 7f | The synth's further timbres: five sounds beside the five waves (bell, reed, pluck, organ, pad), named in slot 1, with slot 3 as their colour | tested 12 Dec |
| 7g | The closing test of step 7: ScAst's mixed roll on its instruments, with conTimbre and the synth, a sound alongside on the build surface, solo and mute | tested by Joost on 13 Dec: **step 7 is closed** |
| 7h | Closing step 7: the first roll of a project counts its conTimbre voices only, so they play on the ePlayer's voices 1, 2, 3 | tested 13 Dec |
| 8d | Step 8, plugins and MIDI. 8d, built first: an instrument on VSTi/MIDI goes to a MIDI port on a channel (Maket's own ports "Maket 1" to "Maket 4", or a port of the Mac); its notes play on the nearest key, slot 2 as controller 1 and slot 3 as controller 11 | tested 13 Dec |
| 8a | An instrument on VSTi/MIDI plays through a plugin inside Maket (Audio Unit or VST3): Maket finds the plugins with a helper, the plugin is chosen on the page Instruments, has its own window, a level, and settings kept with the project; what is written down so that a plugin that brings Maket down is known at the next start | tested 13 Dec |
| 8a.1 | The MIDI channel of an instrument with a plugin, chosen as for a port; several instruments can play through one plugin, each on its channel | tested 14 Dec |
| 8b.1 | Exact pitch through a plugin or a port, chosen per instrument: a bend before each note on one channel (glides as a moving bend), a row of fixed channels with their deviations, or the bend written by hand in a lane; a mark on notes that cannot be played as written | tested 14 Dec |
| 8b.2 | Exact pitch, second part: a row of channels in which every note finds a channel with its deviation and a glide has one to itself; the same by the rules of MPE | tested 14 Dec |
| 8c.1 | The routing table of the curves: each curve slot of an instrument on VSTi/MIDI goes to a controller, to the channel's pressure or to nothing, with a from and a to | tested 14 Dec |
| 8c.2 | What slot 1 sends on VSTi/MIDI: a name, and a list per instrument that says what the name sends just before the note (a keyswitch by its MIDI note number, a program change, a bank, a controller); it lasts until another name | tested 15 Dec |
| 8c.3 | A curve can go to a dial of the plugin itself: picked from the plugin's list, or learnt by turning the dial in the plugin's window | tested 15 Dec |
| 8e | The closing test of step 8: a plugin plays quarter tones and a glide with two controller curves; a project to do it with; an instrument keeps its channel while it has no port | tested by Joost on 15 Dec: **step 8 is closed** |
| 9a | Step 9, edition. 9a: the Edition menu and the Edition panel beside the roll; a command is chosen, set and applied to the selected notes, with one undo, a key of its own if wanted, and its result as a new snippet if wanted; the first seven commands, on a curve in a slot: reverse the values, reverse the spacing, play the curve backwards, turn upside down, rotate the values, rotate the spacing, scale the values | tested by Joost on 15 Dec |
| 9b | Ten more Edition commands: shuffle the values, shuffle the spacing, repeat the curve, repeat in rising steps, thin the curve; keep a curve as Curve B, join with it, morph towards it; copy or move a curve to another slot. A seed for chance. A button for the Edition panel in the tab row. No word of ScAst in the interface | tested by Joost on 16 Dec |
| 9c | Commands on notes: play the notes backwards, mirror the pitches, notes to one gliding note, vary by chance. Sounds by chance in slot 1. The choice "the bends travel with the values" for Reverse, Rotate and Shuffle the Values | tested by Joost on 16 Dec |
| 9d.1 | Time and pitch of the selected notes by an amount: stretch in time, move in time, transpose, shift the frequencies, rotate in time. "Apply with new seed" for the commands that use chance | tested by Joost on 16 Dec |
| 9d.2 | "Rotate in Time" cuts the note that crosses the end of the circle and brings the rest in at the start. "Repeat, Faster or Slower" (rubato repetitions). Along Curve B: velocities, speed, transposition, frequency shift | tested by Joost on 17 Dec |
| 9e | "Cut the Notes" (bach's slice) and "Chords to Single Notes". Trajet's curve tools: smooth, and a wave, chance or a formula drawn into a slot. "Curve B over the Notes" (the patch's "apply mod-env selection") | tested by Joost on 17 Dec |
| 9f.1 | Presets: a command's settings saved under a name, with one button. "Run a Script": JavaScript on the selected notes, with a script window (editor, console, the saved scripts) and a Stop. A fifth way to cut notes, in proportions (3:5:2:1) | tested by Joost on 17 Dec |
| 9f.2 | Scripts, second sitting: Mikrolab's functions under their names, new material from a script into a new snippet, Edition commands and presets called from a script, a script's own settings as fields in the panel, and libraries (files of own functions) | tested by Joost on 18 Dec |
| 9 | Edition: editing commands and scripting | closed on 18 Dec with the test of 9f.2 (no closing test 9g, by Joost's word) |
| 10a | Step 10, interchange. 10a: MIDI files. A snippet or roll is written as a MIDI file with the messages its instruments send to a port (a track for each voice, exact pitch by bends, the curves as controllers); a MIDI file is imported as a snippet, or opened by itself. With it: `hairpin` in a script marks the first and the last note only | tested by Joost on 18 Dec |
| 10b, 10c | OpenMusic instances and SPEAR analyses, built together by Joost's word of 18 Dec. An instance (`.omi`) with a chord-seq or a multi-seq is imported as a snippet, and a roll is written as one; OpenMusic's scale (`:approx`) is kept. A SPEAR analysis (text or SDIF) is imported as notes in one of three ways (a note for each partial, partials cut where their pitch moves on, a chord every so many ms), and a roll is written as partials. With it: channel 10 is a channel like any other in the MIDI export | tested by Joost on 18 Dec |
| 10d, 10e | The bach shelf and the closing test of step 10, in one stage by Joost's word of 18 Dec. A shelf (the JSON file a `bach.shelf` in Max writes) is imported, each roll on it a note snippet; ticked note snippets are written as a shelf. From his test of 10c: a SPEAR analysis can be spread over 1 to 16 voices by register, and File > Open of an analysis asks how its partials become notes | tested by Joost on 20 Dec |
| 10 | Interchange: MIDI files (10a), OpenMusic instances (10b), SPEAR (10c), the bach shelf (10d), the closing test (10e) | closed on 20 Dec with the test of 10d and 10e |
| 11a | Step 11, quantize and musical time. 11a: the bars made comfortable. The roll draws the bars its markers give (bar lines, time signatures, divisions): a line and a number for each, the metre where it changes, the beats, and the tempo of each bar worked out from its length. The selected markers are copied, cut and pasted; "Add Bar Line"; all markers, or those of one role, selected in one step; a bar's tempo typed. With it, from the test of 10d: a tick for each roll of a shelf in the import window | tested by Joost on 20 Dec |
| 11a.1 | bach.score items turned into rolls (brought forward by Joost on 20 Dec, before the quantizer). A bach.score, as a text file or as an item of a bach shelf, comes in as a roll through Open, Import and "Update from file": every chord at the time bach gives it when it plays the score (tempi, tempi that move, tuplets), tied notes as one note, grace chords before their beat, the measures and tempi kept as bar markers that the roll draws | tested by Joost on 20 Dec |
| 11b | The quantizer, first part. Edition > Quantize (⇧⌘U) fits the notes of a roll into the bars its markers draw, by the method of bach.quantize: each beat a box, one smallest unit for each box from a list (plain or "dynamic"), a greedy or an exhaustive search, a tempo for each bar. The result is a new snippet with the notes on the grid, or a bach.score file. Laid beside bach's own scores of Joost's examples | tested by Joost on 20 Dec |
| 11c | The quantizer, second part: the rest of bach.quantize's settings. The search is bach's own (greedy, exhaustive, exhaustive greedy first; the order of the search; its width), small notes (delete, merge, grace notes; the merging policy; the thresholds), grace notes (try to avoid them; when they are dropped), voices kept together, tempi (none, from tempo markers, for each bar, for each beat; compensation; decimals). All of it in a second window of Edition > Quantize (now ⌥⌘U), and sets of settings kept under a name | tested by Joost on 21 Dec |
| 11d | MusicXML out and in, and the engraved preview. A quantized roll is written as MusicXML for MuseScore, Dorico and Sibelius (two more results of Edition > Quantize): note values, dots, ties, tuplets and beams worked out per beat, the accidentals by eighths of a tone with the alteration as a real number, tempi, dynamics and hairpins, lyrics, the annotation, the names of slot 1 if wanted, glides as glissando lines. A MusicXML file (`.musicxml`, `.mxl`, `.xml`) from MuseScore, Dorico or bach comes in as a roll, as a bach.score does. Edition > Engraved Preview (⌥⌘P) shows the quantized roll as engraved music in a strip under the roll, drawn by Verovio 6.4.1, which is now built into Maket | tested by Joost on 21 Dec |
| 11e | Musical time and re-barring. A roll can be put in musical time (Edition > Musical Time): its paper shows note values inside the beats of its bars, its notes begin and end on them, moves and the arrows go along the beats so that every note keeps its note value where the tempo differs, and a tempo typed for a bar takes its notes along. Quantize into a new snippet gives a snippet in musical time that remembers its linear original. Edition > Re-bar draws the bars anew under other time signatures: as it sounds, or under a new tempo with the notes moving or staying; it also lays the first bars over a roll that has none. Edition > Snap to the Beat Grid, and a chord's place in its bar in the inspector | tested by Joost on 22 Dec, every row and call OK |
| 11 | Quantize, musical time and MusicXML export, in five stages (11a to 11e, with 11a.1): the bars, bach.score items turned into rolls, the quantizer in two parts, MusicXML export and import with the engraved preview, musical time and re-barring. The closing test (11f) was left out by Joost's word of 22 Dec: quantizing and the exchange with Dorico and MuseScore are tested by long use in his composing | closed on 22 Dec with the test of 11e |
| 12 | BPF snippets: curve editor, curves on the surface, baking into slots | dropped on 21 Dec by Joost's word; after step 11 comes step 13 |
| 13a | Step 13, the build surface, second part. 13a: the proportion strip. A strip under the time ruler of the build surface cuts a frame into proportions: the whole surface (as far as its blocks reach, or a length you set), a span drawn on the strip, or a block. Its divisions follow the zoom (halves, thirds … twentieths, your own denominators), and series can be laid over them (golden section, Fibonacci, harmonic, primes, geometric, your own). Blocks, the playhead and marks catch on its lines, and while an edge moves a label says where it lies ("start 3/11 of the surface"). Named marks stand at a proportion of their frame, which can be typed, also by the names of other marks (`m1 + 1/8`, `golden of m2`), and a ratio (`3:5:8`) splits the frame into marks. One layer, by Joost's word | tested by Joost on 22 Dec: every row and call marked OK in the sign-off doc |
| 13a.2 | The proportion strip in the edition view, put in at Joost's request of 22 Dec while he tested 13a. The same strip lies under the time ruler of a roll. Its frame is the whole snippet (as far as its notes reach, or a length set for the strip), the stretch of the notes that were selected when they were taken as the frame, or a span drawn on the strip. Notes that are dragged, the end of a note, markers, a new chord, the playhead and the marks catch on its lines, with the same label that says where an edge lies. Divisions, series, named marks with typed proportions and the ratio split are as on the build surface. Every change is a step of the roll's undo, and the strip is kept with the snippet in the project | tested by Joost on 22 Dec |
| 13b | The build surface made comfortable. Several blocks selected at once (⇧ click, a frame drawn over the tracks, ⌘A) and moved, duplicated and removed together; a block cut in two at the playhead (⌘T, as in Projet), a cut that is not heard in a block of sound; two blocks swapped; start, end and length typed in the inspector, as a time or as a proportion of the strip's frame, and for a block of sound its gain and fades as well. The surface's proportion strip now runs on the same code as the roll's (Joost's word on call 186). A snippet can be duplicated in the library, with its proportion strip (his word on call 183) | tested by Joost on 22 Dec |
| 13b.1 | After his test of 13b: no click where a block of sound stops inside its sound. A cut gives each side a fade of 5 ms, as in Projet; a new block of sound begins with a fade-out of 5 ms; where the two parts of a cut still lie together the sound runs on unbroken | tested by Joost on 23 Dec |
| 13c | Stretch for a block of notes, as in Projet. A block of notes has a scale (×1.50: half as long again) and one of two kinds: a stretch block, whose edges and typed length stretch its notes, or a window block, whose edges and typed length show more or less of its snippet at the scale it has. Starts, lengths, the curves whose times are in ms and the markers are stretched; glides and curves that lie along their note follow. *Kind* and *Scale* in the inspector, the same in the block's menu, the scale on the block, the miniature at the block's scale. Switching between the two kinds changes nothing that sounds. A sound is never stretched | tested by Joost on 23 Dec |
| 13d | Containers, as in Projet. Selected blocks are grouped (⌘G) into a container: a block with tracks and a timeline of its own, drawn with a miniature of its inside. Double click (or ⌘↓) goes inside, the row of names at the top (or ⌘↑) comes back up. A container is a stretch container or a window, as a block of notes is: stretched, the notes inside stretch and of a sound only the start moves. Mute for a container and for any block; a container's gain and fades act on the sounds inside and leave the notes as they are. A cut through a container plays unbroken while its parts lie together. Containers in containers. Ungroup (⇧⌘G) puts the blocks back where they sound. A container lives where it stands: keeping one in the library and linking are 13e | tested by Joost on 23 Dec |
| 13d.1 | Folders in the list of snippets (15a of the plan, pulled forward by Joost's word of 23 Dec). Folders are made (*+ Folder*), named and nested; a snippet is dragged into a folder or put there with *Move to* in its menu; a folder is moved into another with all that lies in it; a click opens or closes a folder. Taking a folder away removes no snippet. The same folders stand in the list beside the build surface. The folders are a place in the list, kept in the project's file; the snippets' files stay where they are | tested by Joost on 23 Dec |
| 13e | Nesting and linking, the last stage of step 13. *Keep in the Library* makes a container a snippet of the library, and every block of it, on the surface or inside another container, is linked: a change inside one is a change in all, while each block keeps its own place, window, scale, gain, fades and mute. *Make Unique* breaks one block off as a variant. Containers of the library lie inside one another, and one can never hold itself. A container snippet is in both lists with a picture of its inside, is dragged onto a track like any snippet, and is duplicated, renamed and removed in the library. Several snippets of the list are picked with ⇧ click (a range) and ⌘ click (one more or one less) and moved into a folder together (Joost's row 287). The checks measure a surface of 2400 blocks through three levels of linked containers and write a project that uses the whole step | tested by Joost on 23 Dec: every row and call OK |
| 13 | Build surface, second part, in five stages (13a to 13e, with 13a.2, 13b.1 and 13d.1): the proportion strip as in Projet, the same strip in the edition view, the surface made comfortable, stretch for a block of notes, containers, nesting and linking. No closing-test stage, by Joost's word of 23 Dec: the step closes with his test of 13e, whose checks hold the speed at scale and the project that uses the whole step, and he goes on testing with his own composition projects. No warp, transposition or voice map, by his word of 21 Dec | closed on 23 Dec by Joost's test of 13e |
| 14a | The render. *Render…* on the build surface (Edit menu, the menu of a block or of an empty place on a track) writes the whole surface, the selected blocks, the loop's stretch of time or the container that is shown out as one snippet of notes: one voice for every voice name, each note at the time, length and scale its block gives it, through every container, with its slots; windows cut notes where they cut the sound of them; what is muted is left out. Every block of sound becomes a placeholder note in a silent voice, as long as the block, with the sound's name and its file in slot 1, one voice for every track that holds sound. The markers of the snippets come along, with a marker of each block's name, and so does the proportion strip. Every note remembers the block and the note it came from. The render is a snippet in the folder *Renders* of the library and opens in the edition view. The empty Render tab and the empty Capture page are gone: three tabs, Utilities on ⌘3 | tested by Joost on 24 Dec: every row OK |
| 14b | Where a note comes from, and what follows from it; the last stage of step 14. The inspector says for every note of a render which block it came from and whether a hand has changed it since. *Select the Notes of This Block* and *Show Its Block on the Build Surface* in a note's menu. **Render Again…** (Edit menu, the menu of a note or of empty paper) replaces the whole render, the loop's stretch or the stretch of the selected notes, in all voices or in the voices of the selection, by a fresh copy from the build surface as it is now, after a warning that counts the notes changed and added by hand there; one undo brings them back. In the Render window, *And then: One block of the render takes the place of the blocks of notes*. A placeholder's text now also says where in the sound the block begins, its gain and its fades (Joost's answer on call 338). The inspector moves with the wheel when its fields are more than the window is high. With it the checks a closing test would have held: the speed on the large nested surface of 13e and a trial project of the whole step | tested by Joost on 24 Dec: every row and call OK |
| 14 | Render, in two stages (14a, 14b), without a closing-test stage. By Joost's word of 23 Dec a render is not made for playing: it is a new starting point, to work on in Maket or to export, so it is a snippet of the library and has no tab, no list and no kind of file of its own; sounds are placeholder notes, not lanes; freeze is no separate command. 14b: where a note came from in the inspector, the notes of a block selected, a stretch rendered again, a render put in the place of the blocks it was made from, the speed at scale and a project that uses the whole step | closed on 24 Dec by Joost's test of 14b |
| 15b | A project where you want it; the first stage of step 15. **New project…** has a third field, *Where*: the projects folder of the preferences is the first offer, then the folders your last projects lie in, then *Another place…*, which opens a folder dialog. **Save As…** (File menu, ⇧⌘S) copies the whole project folder under a new name, in a place you choose, and goes on in the copy, with the tabs that were open; **Save a Copy…** does the same and stays where you are. The copy holds everything in the folder, sounds and soundfonts too, but not the project's Trash folder; the project it was made from stays as it was. A window shows how far the copy is and can break it off. The list of projects opened last says where each project lies. A project is never made inside another project | built, 24 Dec; tested by Joost on 25 Dec, every row and call OK |
| 15c | The open engine, notes out. A voice on the engine **open** is played by a patch of your own. Each instrument on that engine has an address of its own in the project (Utilities > Instruments, click its *Plays on*): the computer and the port your patch listens on, the address of the OSC message (`/maket/note` unless you name another), the voice number and the channel a note carries, and a delay in ms. Every note of its voices goes out at its moment as **one OSC message** that holds all the note has, in the form bach.roll gives a note when it plays: `note <voice> <channel> [ <onset> [ <cents> <duration> <velocity> [breakpoints …] [slots …] <flags> ] <chord flags> ]`. Its arguments are the words of that list, every bracket a word of its own, so that Max hands bach's objects the list as they read it (`bach.playkeys`, `bach.keys`). From a snippet and from the build surface; Play from the middle sends a note that sounds there with what is left of it, its curves going on from where they were; Stop forgets the notes that wait. `Max/Maket open engine.maxpat` receives the notes and shows them | tested by Joost, 25 Dec |
| 15d | The open engine, the rest. **The transport**: the place of every open instrument is told when play begins and where (`/maket/play`), when a loop is played and each time it goes round (`/maket/loop`), where the playhead is (`/maket/playhead`, every 100 ms unless you set another time), each marker at its moment in the form bach.roll gives one (`/maket/marker`), the end (`/maket/end`) or Stop (`/maket/stop`); after Stop every open instrument gets **all notes off** (`/maket/alloff` with its voice number and channel). From a snippet and from the build surface, also when only sounds play there. **A curve as a stream**: a curve in a slot the instrument names is left out of its note and sent value by value while the note sounds (`/maket/slot` with the voice, the channel, the slot, the value, and the onset and pitch of its note), one every 10 ms unless you set another time; every other curve goes whole with its note, as bach does. The settings are with the instrument (Utilities > Instruments, *Plays on*, the button *Transport and Streams…*) and kept in the project. A fault of 15c is repaired: a snippet of open voices alone stopped where its last note began. The patch in the folder Max shows all of it | tested by Joost, 25 Dec: 912 checks, every row and call OK |
| 15f | The last stage: by Joost's word of 25 Dec the two stages that were left (15h and 15f) built as one. **A debugger for scripts**: a line of the script window is marked, a run stands still there with the values of the script's names, goes on to the next mark or line by line, or is stopped; *Try* runs a script without changing anything and lists what it would change. **The list of snippets searched** by name as he types, in the Library and beside the build surface, with the folders that hold a find opened. **A colour for a folder**, on its row, on the rows of its snippets and as a band on their blocks. **A Help menu**: fifteen topics, pages made of Maket's own tables (every key as set now, every preference, every Edition command), About with the credits, the statement on bach, the licence and the notices. **A first start** on a Mac that never ran Maket says what to set. The test pages of the first steps are put away under one preference, and the greyed-out entries Plugins, Orchestra and Quantize are gone from Utilities. The part *A first run* of this README is for colleagues | tested by Joost, 25 and 26 Dec: 945 checks, every row and call OK |
| 0.2.0 rc15f | **The first full version.** By Joost's word of 26 Dec after his test of 15f: Maket calls itself *version 0.2.0 rc15f* (the stage is no longer named apart, in the window, in About, in Help, in the MusicXML it writes and in the test report), and the credits in About and in Help are his own words | built, 26 Dec |
| 15 | The final step, for now. Its first two stages were added by Joost on 22 Dec after his test of 13b: 15a folders in the list of snippets (pulled forward and built as stage 13d.1 on 23 Dec), 15b a project made where he wants it and "Save as" (the whole project folder copied under a new name). Then the custom engine (playout over OSC, no live input) and sharing (a build for colleagues, when the whole first version stands). Put together by Joost on 22 Dec from what was left of steps 15 and 17. By his words of 23 Dec: *New Project* lets him choose the place (15b); capture is not built (he records with Loopback); plugins apart from Maket are not needed for now; search in the list of snippets and colours for folders (15g) and a debugger for scripts (15h) are built before sharing, which gets an extensive Help menu and stays last. By his words of 24 Dec: no Windows build; a build for Linux (15i) comes before sharing, and search and folder colours go into the sharing stage (15f), which is the very last. The order was 15b, 15c, 15d, 15h, 15i, 15f. By his word of 25 Dec the Linux build leaves the step: it is a step of its own after sharing, built apart from this one, and adds its part to this README then. Step 15 was then 15b, 15c, 15d, 15h, 15f; by his word of 25 Dec (evening) the last two are built as one stage, 15f, the last of the first full version | built and tested: 15b, 15c, 15d on 25 Dec, 15f on 25 and 26 Dec; the first full version, 0.2.0 rc15f, stands since 26 Dec |
| 16 | Orchestra generator for conTimbre | set aside on 22 Dec by Joost's word |
| 17 | Sharing | now part of step 15, by Joost's word of 22 Dec |
| 18a | The script helper, first version; a step of its own after the first full version, by Joost's word of 26 Dec. **A field under the editor of the script window**: he describes a script in words, a language model on his own Mac (or in the home network) writes it, Maket tries it on a copy of the snippet and hands an error back with its line, three times at most. A script that ran comes into the editor, unsaved and not applied. *Change this script* sends the script in the editor along. Switched off as long as the preferences hold no address of a model server; an address on the internet is refused. **Copy for a chat** puts what Maket's scripts can do on the clipboard, for any assistant. **A bench** (`./build.sh bench`) puts 24 requests with a known answer to a model and counts | signed off by Joost, 27 Dec (962 checks passed on his Mac; Qwen3.8-27B in oMLX wrote him a correct microtonal scale in about 3 minutes; the bench on his Mac still to be run) |
| 18b | Toward a trained helper, first piece: **examples to train on**. `./build.sh examples` puts a file of his own requests to a stronger model on his own machine. Maket tries each script on a test roll of its own, the model checks once more whether it does what was asked, and what passes is kept in the form training programs read. Nothing in the app itself changes | built, 27 Dec; waits for Joost's requests |
| 18c | **The helper uses the composer's libraries.** The functions told to the model are found better (words that say nearly the same, a function or library that is named, functions whose arguments run over several lines), up to 18 of them; the model is told to prefer them to code of its own; after an error the function that was called is explained once more. `./build.sh examples --libraries` makes requests for training that the libraries answer | built, 28 Dec; waits for Joost's test |

The plan's steps 5 and 6 (the slots) were built inside step 4 and closed with it. The steps from 9 on are in the order Joost set on 15 Dec 2026; their numbers are new (see "The order of the steps from 15 Dec" below).

## Using stage 0a

Stage 0a adds one thing: the main window.

- **Four tabs** along the top, in this order: Library and edition, Build surface, Render, Utilities. The tab in front is in bold with an amber line under it.
- **Switching tabs**: click a tab, press Cmd-1 to Cmd-4, or choose it in the **View** menu, which ticks the tab in front.
- **Each tab is empty.** Its page names the tab, says what will come there and at which build step.
- **The inspector** is the panel on the right. One inspector serves all four tabs; for now it names the tab in front and says what it will show there.
- The right end of the tab row reads `Maket 0.0.1` and the build stage, so that it is clear which build is open. The transport comes there at step 2.

Maket always opens on the first tab.

### Testing stage 0a

1. `./build.sh` finishes without an error and Maket opens.
2. The window's title is Maket, and the menu bar shows Maket next to the Apple menu.
3. The four tabs are there in the order above; Library and edition is in front.
4. A click on each tab brings it in front: the amber line moves, the page and the inspector change with it.
5. Cmd-1, Cmd-2, Cmd-3 and Cmd-4 do the same, and so do the four entries of the View menu.
6. The window can be resized, made small and made full screen; the inspector keeps its width on the right.
7. Cmd-Q quits.

## Using stage 0b

Stage 0b adds one thing: the console test program. It has no window. It builds the parts of Maket that hold no interface code, runs checks on them and writes a report. From step 1a on, every step adds its own section to that report: file round trips, counts against bach's, the timing of the OSC messages.

```
./build.sh tests
```

- The first run builds the program, which takes a minute or two. It uses the JUCE the app build already has, so nothing is downloaded again.
- Terminal shows the sections as they run and ends with a verdict, such as `All 5 checks passed.`, and the place of the report.
- **The report** is `Measurements/report.md`, a text file in Markdown. It is written again at every run. Open it in any text editor.
- At stage 0b the report has two sections. **The test program** has five checks: the version and the stage read correctly, a work folder can be made and removed, a file reads back byte for byte, the report folder can be written. **Test material**, always the last section, lists the files in `Temp` and says whether the files the coming stages need are there.
- `Measurements/report-cloud-test-machine.md` is the same report from the machine the code is written on, for comparison.

If you commit and push `Measurements/report.md` after a run, the results of your Mac can be read where the code is written. That matters from step 1c on, when the report holds timings that only your Mac with Max and the ePlayer can produce.

## Using stage 0c

Stage 0c adds one thing: Maket's settings, with a page to change them. Nothing in Maket points at a folder or a port that exists on one Mac only; whatever differs from one Mac to another is a setting with a default.

**Where.** The Utilities tab (Cmd-4). The list on the left chooses the page. Preferences is the only page so far; the others are listed in grey with the step that brings them.

**The settings.**

| Setting | Default | What it is for |
| --- | --- | --- |
| Projects | `~/Documents/Maket` | where new projects are made and where opening a project starts |
| Imports | `~/Documents/Maket/Imports` | where the file dialog starts when something is imported |
| Exports | `~/Documents/Maket/Exports` | where the file dialog starts when something is exported |
| conTimbre search data | not set | the `search_data` folder of conTimbre, for the orchestra generator (step 14) |
| Host | `127.0.0.1` | the computer on which Max runs with the ePlayer; 127.0.0.1 is this Mac |
| Port | `46001` | the port on which the Max patch listens |

Nothing uses these values yet. The host and the port come into use at stage 1c, the folders from step 2 on.

**Changing a setting.**

- Type in the field and press Return, or leave the field by Tab or a click elsewhere. Escape puts back what was there.
- For a folder, **Choose…** opens the usual folder dialog.
- **Default** puts a setting back to its default; the button is grey while the setting has its default.
- A change is saved at once; there is no Save button. A value still being typed when you quit is saved too.
- A value that makes no sense is refused: the field goes back to what it was, and a line under it says why. A port is a whole number from 1 to 65535; a host has no spaces; a folder is a whole path starting with `/` or `~`.
- The line under a folder shows where it is on this Mac and whether it exists. A folder need not exist yet.
- A folder inside your home folder is kept as `~/…`, so the settings do not carry your user name.

**The inspector** shows the setting whose field has the keyboard: what it is for, its default, and its name in the settings file.

**The settings file** is `~/Library/Application Support/Maket/settings.json`, plain text in JSON. It is made at the first change. **Show in Finder**, at the bottom of the page, leads to it. If the file is damaged, Maket sets it aside as `settings (unreadable).json`, starts with the defaults, and says so at the top of the preferences page.

**The test report** has a new section 2, Settings, with eleven checks on a settings file of its own; it never touches the real one. The report now has 16 checks in all.

### Testing stage 0c

1. `git pull`, then `./build.sh`. Maket opens, and the right end of the tab row reads `Maket 0.0.1 · stage 0c`.
2. Cmd-4 shows the Utilities tab: the list on the left with Preferences in front, and the settings with their defaults.
3. Click in the Port field. The inspector shows the setting. Type `7400` and press Return: the Default button of that row lights up.
4. Type `99999` in the Port field and press Return: the field goes back to `7400` and a red line says why.
5. Press **Choose…** next to Projects and pick any folder: the field shows it (with `~` if it is in your home folder), and the line under it says that the folder exists.
6. Type a host, for example `studio.local`, and quit with Cmd-Q **without** pressing Return.
7. Open Maket again (`./build.sh`) and go to the Utilities tab: port, folder and host are as you left them. This is the test of the stage.
8. **Show in Finder** shows `settings.json`; opened in a text editor, it holds the settings by name.
9. Press **Default** on the three rows you changed: they go back, and the buttons turn grey.
10. `./build.sh tests` ends with `All 16 checks passed.`

## Using stage 0d

Stage 0d adds one thing, asked for after 0c: the list on the left of a tab and the inspector on the right can be hidden, so that the page has the whole window.

- **Two buttons** at the right end of the tab row. Each draws a small window with a bar on the side of its panel: the left one is for the list, the right one for the inspector. The bar is filled while the panel shows and empty while it is hidden.
- **Shortcuts:** Cmd-Alt-L for the list, Cmd-Alt-I for the inspector (the same as the panel in Projet). Both are in the View menu too, which reads Hide or Show according to the state.
- **The list** is, for now, the list of pages in the Utilities tab. In a tab without a list the left button is grey. The choice holds for all tabs: when the library gets its list at step 3, the same button hides it.
- Maket opens with both panels showing. What was hidden is not remembered from one start to the next yet.

### Testing stage 0d

1. `git pull`, then `./build.sh`. The two buttons stand at the right end of the tab row.
2. Cmd-4, then click the left button: the list of pages goes away and the preferences take its place. Click again: it is back.
3. Click the right button: the inspector goes away and the page widens. Click again: it is back.
4. Cmd-Alt-L and Cmd-Alt-I do the same, and so do the two entries at the bottom of the View menu.
5. In another tab (Cmd-1) the left button is grey; the right one still works.

## Using stage 1a

Stage 1a is the first stage of step 1, the gate: the tests that must pass before anything is built on top. It adds what Maket needs to read a bach.roll file. Nothing changes in the window, apart from `stage 1a` at the right of the tab row; the work shows in the test report.

- **The list type.** bach keeps everything in nested lists of numbers and words. Maket now has the same: whole numbers, real numbers, fractions, pitch names, words and lists, to any depth. Every number and word keeps the way it was written in the file (`117.0` stays `117.0`), which stage 1b needs to write a file back byte for byte.
- **The reader of bach's text.** It follows bach's own rules, taken from bach's source: round and square brackets mean the same; a backtick makes a word of anything (bach writes `` `1 `` for the text 1, and `` `G8vb `` because `G8vb` alone would be read as a pitch); quotes and backslashes keep spaces; `nil` is an empty list and `null` is nothing. A file with a bracket too many or too few is refused, with the line.
- **The roll reader.** It turns the list of a saved bach.roll into Maket's roll: the header (slot definitions, clefs, voice names, MIDI channels, markers, and every entry Maket does not use yet, kept as it is), then voices, chords and notes, each note with its pitch, duration, velocity, breakpoints, slots and flags (locked, muted, solo).
- **The test** holds the reader against bach itself, with the files Joost made in Max and put in `Temp`: bach's counts of voices, chords, notes and markers, and bach's dump of every note it plays. Each dumped note is looked up in Maket's roll and compared in full: duration, velocity, breakpoints and the content of every slot.

Two things to know. bach's dump leaves out muted notes (one in doodsbed), so the test expects 306 of 307 there. And bach writes a dynamics slot differently when it plays than when it saves (`[ [ auto 0 0.5 ] mf > ]` against `[ auto mf > ]`); the test brings the first back to the second before comparing.

### Testing stage 1a

1. `git pull`, then `./build.sh`: Maket opens as before, with `stage 1a` at the right of the tab row.
2. `./build.sh tests` ends with `All 47 checks passed.`
3. Open `Measurements/report.md` and look at section 3, *Reading bach rolls*: for each of the two rolls a table with Maket's reader on the left, bach on the right, and `yes` in every row. Below each table, one line says what was read from the roll: how many notes glide, and which slots are filled in how many notes. Check that line against what you know of the two pieces.
4. Push `Measurements/report.md`, as before.

## Using stage 1b

Stage 1b adds the other direction: Maket can write a roll as a bach.roll file. Again nothing changes in the window, apart from `stage 1b`; the work shows in the test report and in three files the test writes.

- **The text writer** lays a list out as bach.roll's `writetxt` does: a tab per level, every list on a line of its own, square brackets, no line end after the last line. The layout and the rules below are bach's own, taken from its source.
- **Numbers and texts.** What was read from a file and not changed is written exactly as the file spelled it. What Maket makes itself is written by bach's rules: a real number with at most six decimals and always a point (`7100.0`), a whole number without one (`88`), a text with a backtick or in quotes when it needs one to be read back as a text (`` `gain\ (dB) ``, `"baan getreden"`).
- **The roll writer** builds the file the way bach builds it when it saves: the header entries in the order they came in, then the voices; in each note the pitch, duration, velocity, breakpoints, slots and flag. Onsets, pitches, durations, velocities, breakpoints, marker times and flags are written from the roll's values, not copied from the text they were read from. A header keeps the entries it came with; none are added.
- **The test** is the one agreed for this stage: each of the two rolls, read and written back, is byte for byte the file it was. It is done through the list alone and through the roll, and also for the two files bach saved again. As a further check, every number and word in the files is written from its value alone and compared with the file's spelling: 5342 of 5342 in doodsbed, 1849 of 1849 in the mixed example.

`./build.sh tests` writes three files into `Temp/written by Maket/` (a folder git leaves alone):

- `doodsbed final v1c.txt` and `mixed_roll_example_01h.txt`, the same byte for byte as your originals;
- `mixed_roll_example_01h changed by Maket.txt`, the mixed example with two changes made in the roll: a marker named `Maket test (1b)` at 1.0 s, and the first note of voice 3 (`synth1a`, at 1.45 s) 50 cents higher (6975 became 7025 cents). This is the first file bach reads that bach did not write itself.

### Testing stage 1b

1. `git pull`, then `./build.sh`: Maket opens as before, with `stage 1b` at the right of the tab row.
2. `./build.sh tests` ends with `All 71 checks passed.` Section 4 of `Measurements/report.md`, *Writing bach rolls*, has `yes` in every row.
3. In Max, open `Temp/written by Maket/doodsbed final v1c.txt` and `Temp/written by Maket/mixed_roll_example_01h.txt` in a bach.roll (`read`). They should look and play as your own files do; since they are the same bytes, bach cannot tell them apart.
4. In Max, open `Temp/written by Maket/mixed_roll_example_01h changed by Maket.txt`. It should open without a message in the Max window and show a marker `Maket test (1b)` at 1 second, and the first note of the third voice (`synth1a`) a quarter tone higher than in the original (6975 became 7025 cents). Everything else should be as in the original.
5. Push `Measurements/report.md`, as before.

## Using stage 1c

Stage 1c is Maket's first word to Max: it sends OSC messages to the conTimbre ePlayer. It adds a test page in Maket and a small logging patch for Max.

- **The OSC test page** is a new entry at the bottom of the list in the Utilities tab (the list is now clickable). It sends a single note, or a run of 8 rising notes (one every 250 ms, 200 ms long), to the voice you name. A note is `noteon <voice> <pitch> <dynamic>` now and `noteoff <voice> <pitch>` after its duration; with a program name filled in, `program <voice> <name>` goes first. The pitch is a MIDI note number with decimals (60 is middle C, 60.5 a quarter tone higher), as the ScAst patch sends it.
- **Where the messages go** is set on the Preferences page: the ePlayer's host and port (127.0.0.1 and 46001), and a new setting, the logging patch's port (46002).
- **The send log** on the page shows, for every message, when it was due, how many milliseconds after that it left Maket, and where it went (P the ePlayer, L the logging patch). **Save log…** writes it as a text file.
- **A thread of its own** sends each message at its time, so a busy window does not hold a message up. **All notes off** sends `all_notes_off` and drops what still waits. When Maket quits while a note sounds, its note-off is sent at once.
- **One thing the test had to settle:** how the command word must be written. Maket writes `noteon`, as Max's own udpsend object does, and the ePlayer takes that (tested 22 Nov). The option to write them with a slash (`/noteon`) was therefore removed at stage 1d.

A message that left Maket has not necessarily arrived: this kind of network message gets no answer. Whether Max got it shows in Max, by the sound and in the logging patch.

### The logging patch

`Max/Maket OSC log.maxpat` listens on port 46002 and gives every message that arrives a number and the time on the computer's clock, in milliseconds since the last **reset**. The lines are kept in a `coll`: double-click it to see them, click **write** to save them as a text file. A line reads `12, 3410.52 noteon voice1 60. 100;`. It does not pass anything on to the ePlayer: Maket sends each message twice, once to the ePlayer and once to this patch.

The patch was written outside Max; its first version opened and worked in Max 9 on 22 Nov. Stage 1d added to it (see *Using stage 1d*). Its core, should it ever need rebuilding:

- `udpreceive 46002` into `t l b b`.
- The right outlet of the `t` into `cpuclock`, that into the left inlet of `- 0.`, that into the right inlet of `pack 0 0.`.
- The middle outlet of the `t` into the left inlet of `int`. The `int` into `+ 1`, and `+ 1` back into the right inlet of the `int`. The `int` also into the left inlet of the `pack`.
- The `pack` into `prepend set`, that into `prepend 0`. The left outlet of the `t` into the same `prepend 0`. The `prepend 0` into `coll maket_osc_log`.
- For the reset: a message `reset` (and `loadbang`) into `t b b b`. Its right outlet into a second `cpuclock`, that into the right inlet of `- 0.`. Its middle outlet into a message `1`, that into the right inlet of the `int`. Its left outlet into a message `clear`, that into the `coll`.
- A message `write` into the `coll`.

### Testing stage 1c

1. `git pull`, then `./build.sh`: `stage 1c` at the right of the tab row. `./build.sh tests` ends with `All 82 checks passed.`
2. In Max, open the ePlayer with an orchestra, as you do for ScAst. Check that the port it listens on is the port on Maket's Preferences page (Cmd-4, Preferences).
3. In Max, open `Max/Maket OSC log.maxpat`. Look at the Max window: no error should show.
4. In Maket: Cmd-4, then **OSC test** at the bottom of the list. In *Voice*, type the name of a voice of the loaded orchestra, exactly as the ePlayer shows it.
5. **Play note.** A middle C should sound for one second.
6. Type a program name of that voice in *Program* and play again: the voice should change to it.
7. Change the pitch to `60.5`: a quarter tone higher.
8. Click **reset** in the logging patch, then **Play 8 notes** in Maket: a rising run of eight short notes. Maket's log shows 16 lines (8 note-ons, 8 note-offs); the number in the patch runs to 16; double-clicking the `coll` shows 16 lines with their times.
9. Save both logs into the repository's `Temp` folder: **write** in the patch (as `1c max log.txt`), **Save log…** in Maket (as `1c maket log.txt`).
10. Set the duration to `10000`, play a note and quit Maket (Cmd-Q) while it sounds: the note should stop at once.
11. Push `Measurements/report.md` and the two logs.

## Using stage 1d

Stage 1d is the measurement the gate is about: do Maket's messages arrive in Max evenly enough to play music with, also when there are many of them, for a long time, and while Max is busy? And how does that compare with bach.roll playing the same notes inside Max, as ScAst does now?

- **The Timing test page** is a new entry in the list of the Utilities tab. One take is one click: Maket tells the logging patch to start a fresh log, plays a fixed passage, tells the patch where to write its log, reads that file, and files the result.
- **Two passages.** *Dense*: 1403 notes in 23 seconds, in four parts: a line of 40 notes a second, chords of eight notes four times a second, an irregular part of about 95 notes a second, and a burst of 200 notes a second. *Long*: a note every 100 ms for five minutes.
- **What is measured.** For every note-on and note-off Maket sends a numbered tick to the logging patch, and, when the box is ticked, the real note to the ePlayer, so that the ePlayer is at work as in a piece. The patch notes when each tick arrives. Maket's clock and Max's clock start at different moments, so the delay itself cannot be measured, only the evenness: the arrival times are shifted as a whole until the middle message sits exactly on its time, and the result says how far the others lie from theirs.
- **The reference.** *Write the passages as bach.roll files* writes both passages as bach.roll files. The new patch `Max/Maket bach reference.maxpat` holds a bach.roll whose playout goes to the same logging patch. *Start a bach.roll take* freshens the log; you press play in Max; *Finish the bach.roll take* has the log written and read. When bach.roll plays while Maket runs, both are measured in the one take.
- **The results** go to the folder set as *Test results* (at this stage still called *Timing results*) on the Preferences page: `timing results.md` (one line per take), `timing details.txt` (the same in words, with every part of the passage apart), and per take the patch's log and Maket's send log. They also show on the page.
- **The logging patch** now obeys two words from Maket, `reset` and `write <file>`, and logs what any patch sends to `s maket_log_in`. Its buttons still do both by hand.
- **Removed:** the option to write commands with a slash. When Maket quits while messages still wait, they are dropped and the ePlayer gets `all_notes_off`.

How to read a result: *half within 0.05 ms* means that half of the messages arrived no more than 0.05 ms from their time; *95 in 100 within* and *99 in 100 within* likewise; *the farthest* is the single worst one. For the ear, differences under a millisecond or two between notes that should sound together are not heard as such; the farthest ones and the chords (part 2) are what to look at.

### Testing stage 1d

Before the takes:

1. `git pull`, then `./build.sh`: `stage 1d`. `./build.sh tests` ends with `All 95 checks passed.`
2. Cmd-4, Preferences, *Timing results*: **Choose…** a new folder `timing 1d` inside the repository's `Temp` folder, so that the files can be pushed.
3. In Max: the ePlayer with an orchestra, audio on, as for ScAst. Open `Max/Maket OSC log.maxpat` (the new version) and `Max/Maket bach reference.maxpat`. No error should show in the Max window.
4. In Maket: Cmd-4, **Timing test**. Click **Write the passages as bach.roll files**. In the reference patch, click **read** and choose `timing passage dense.txt` in the timing folder. The passage should show in the bach.roll.

Then the takes. Before each, type in *Condition* what the state of Max is; the result is filed under those words. *Voice* is a voice of the loaded orchestra; the dense passage is not music, so keep the dynamic low, or untick the ePlayer box if it is too much.

| Take | Max | What to do in Maket |
| --- | --- | --- |
| 1 | your usual settings; say in the condition what they are: Overdrive on or off, Scheduler in Audio Interrupt on or off (Audio Status window), the signal vector size | **Run from Maket** |
| 2 | the same | **Start a bach.roll take**, press **play** in the reference patch, wait until it has played to the end, **Finish the bach.roll take** |
| 3 | the same, both at once | **Run from Maket** and press **play** in the reference patch right after it |
| 4 | Overdrive off (Options menu) | **Run from Maket**; then a bach.roll take |
| 5 | Overdrive on, Scheduler in Audio Interrupt the other way than usual | **Run from Maket**; then a bach.roll take |
| 6 | usual settings, Max kept busy: during the run, drag and resize a Max window, or scroll through a large roll | **Run from Maket** |
| 7 | usual settings, the Mac left alone | choose the *Long* passage, **Run from Maket** (five minutes) |

After the takes: push the `timing 1d` folder and `Measurements/report.md`.

### After the first takes (22 Nov): what they showed and what changed

The takes are in `Temp/Timing 1d`; the test report lists them all in its section 6, compared once more.

- **With Overdrive on** (and Scheduler in Audio Interrupt off) Maket's messages arrive as evenly as bach.roll's own notes: 99 in 100 within about half a millisecond for both. A rare single message, about one in 1600, arrives 1 to 8 ms late; in the takes where both played at once, bach.roll's late notes fall at the same moments on Max's clock, so those are moments at which Max itself was held up.
- **With Overdrive off** both are uneven (95 in 100 within 7 to 9 ms, single ones 30 to 40 ms). Overdrive must be on, as it must for ScAst.
- **With Scheduler in Audio Interrupt on** Maket's messages land within 3 ms; bach.roll's own notes within 14 ms.
- **Five minutes untouched:** 6000 messages, the farthest 0.4 and 0.6 ms from its time.
- **The one fault found** (take 7): when another app was used while Maket played, macOS slowed Maket down and messages left up to 99 ms late. Maket now tells macOS that it is busy for as long as messages wait (`Source/UI/KeepAwake.h`, `Source/Platform/BusyActivity`), and its `Info.plist` asks not to be napped at all. A first attempt, with a class of JUCE's, had no effect and crashed Maket five seconds after the last message (take 8): that class lets go of the system's token too early. Maket now holds the token itself.
- **Waiting for Max's log:** Max writes its log when its interface is free, so not while a window is being dragged. Maket now goes on waiting instead of giving up after 8 seconds; **Stop** ends the wait, and **Read the log again** files the take later.

Two things to do with this version:

1. `git pull`, `./build.sh`, and `./build.sh tests`, which ends with `All 95 checks passed.`
Take 9 (22 Nov, 22:22) confirmed it: five minutes with other apps in front, every message left Maket within 0.32 ms of its time, and no crash. In that take 12 of the 6000 messages arrived in Max between 1 and 13 ms late although they had left on time: the Mac was busy with the other apps.

The steps of that last test, for the record:

2. **Take 9:** your usual settings, the *Long* passage, **Run from Maket**. After about a minute, bring another app to the front and use it for a minute or two, as in takes 7 and 8a. The stream should stay even, and in the result *Leaving Maket … the latest* should stay under a millisecond. Maket should not crash at the end; wait ten seconds after the last note to be sure.
3. Push the `Timing 1d` folder and `Measurements/report.md`. Should Maket crash again: the report macOS writes is in `~/Library/Logs/DiagnosticReports` (a file whose name starts with `Maket`); copy it into `Temp`.

## Using stage 1e

Stage 1e is the full conTimbre mapping: every note of a roll becomes the series of commands for the ePlayer that the Max patch `cpe_poly` makes of it. Until now Maket could only send single test notes.

- **What a note becomes** (the voice's name comes first in every command; the pitch is the note's pitch in cents divided by 100):

  | In the roll | Command | When |
  | --- | --- | --- |
  | slot 1, the timbre | `program <voice> <name>` | at the onset, before the note |
  | slot 3, the gain curve | `gain <voice> <dB>`, one for every point, and from stage 4e.8 also along a rising or falling piece (Preferences: "Gain curve: a value every (ms)") | at the time of each point, and evenly between two points |
  | the note | `noteon <voice> <pitch> <velocity>`, followed by the first two items of slot 4 when it is filled | at the onset |
  | | `noteoff <voice> <pitch>` | at the end |
  | slot 2, the dynamic curve | `dynamic <voice> <pitch> <value of the next point> <ms to it>`, one for every point but the last | at the time of each point, rounded to a whole millisecond |
  | pitch breakpoints | `glissando <voice> <pitch> <semitones at the next breakpoint> <ms to it>`, one for every breakpoint but the last | at each breakpoint, rounded to a whole millisecond |
  | a marker named `cpe ...` | what follows `cpe`, as a command of its own | at the marker |

  Muted notes, chords and voices send nothing, and neither does a voice without a name. The value of the first point of the dynamic curve is not sent: the note starts at its velocity, as in the patch.
- **The conTimbre test page** is a new entry in the list of the Utilities tab. **Choose…** a roll file (or drop one on the page). The voices that have a name appear with a tick each; the table under *Results* says what each voice gives.
- **Play** sends the roll to the ePlayer; **Stop** ends it and sends `all_notes_off`. *from, in seconds* starts in the middle: the notes that begin from there on, and before them each voice gets the last timbre and the last gain it was given earlier, so that a passage sounds the same as in a run from the start.
- **The message-by-message check.** The logging patch has a new part, the *tap*: while it is on, every command that a patch in Max sends to the ePlayer (to `s contimbre_eplayer`, where `cpe_poly` ends) is logged too. **Start a ScAst take** empties the log and switches the tap on; you play the roll in ScAst; **Finish the ScAst take** switches the tap off, has the log written, and holds Maket's own commands for the roll against it. The result says, per kind of command, how many are the same on both sides; what only ScAst sends; what only Maket sends; for a command without a partner, Maket's nearest one of that kind beside it; whether commands due at the same moment come in the same order; and whether a number is whole on one side and real on the other.
- **Files**, in the folder set as *Test results* on the Preferences page (the setting that was called *Timing results*): per take the patch's log (`... scast max log.txt`) and Maket's own commands with their times (`... scast maket commands.txt`), and `mapping results.txt`, to which every comparison is added. **Compare with a log file…** does the comparison for a log saved by hand.
- `MaketTests --compare <roll file> <log file>` does the same comparison in Terminal.

What is not in this stage: chords as one command and the addressing of a note by a number of its own (1f), and anything about tuning.

### Testing stage 1e

Before the tests:

1. `git pull`, then `./build.sh`: `stage 1e`. `./build.sh tests` ends with `All 109 checks passed.` Should git refuse to pull because of `Max/Maket OSC log.maxpat` (Max saved it once more on your Mac): `git checkout -- "Max/Maket OSC log.maxpat"`, then pull again.
2. Cmd-4, Preferences, *Test results*: **Choose…** a new folder `Mapping 1e` inside the repository's `Temp` folder.
3. In Max: ScAst with doodsbed, and the ePlayer with the `doodsbed kwintet` orchestra, as you play it. Close the old logging patch and open the new `Max/Maket OSC log.maxpat`; no error should show in the Max window.

**Test 1, the check, command by command:**

4. In Maket: Cmd-4, **conTimbre test**, **Choose…** `Temp/support materials/doodsbed final v1c.txt`. It must be the roll that is open in ScAst; if that one has changed since, save it from ScAst and choose that file. The table should list eight voices, 306 notes in all.
5. **Start a ScAst take.** In the logging patch the switch of the tap goes on.
6. In ScAst: play the roll from its very start to its end, as you usually do.
7. In Maket: **Finish the ScAst take.** The result appears under *Results*, and the status line says in one sentence how it went: either *The same commands on both sides*, or how many differ.

**Test 2, by ear:**

8. **Play** in Maket, and compare with ScAst playing the same roll: timbres, dynamics, glissandi, balance. *from, in seconds* takes you to a spot.
9. **Stop** in the middle: silence at once.

**Test 3, if you like, the second piece:** the same two tests with the Bult roll and its orchestra.

After the tests: push the `Mapping 1e` folder and `Measurements/report.md`. Whatever the check shows, the files say exactly what differs, so there is nothing you need to write down beyond what you hear.

Please keep the orchestra files (`.cePlayerOrc`) out of the repository: they hold conTimbre's sample names and the repository is public. Git now ignores files with that ending.

### After the test of 23 Nov

Joost's four takes are in `Temp/Mapping 1e`. Every `program`, `gain`, `noteon` and `noteoff` of both pieces is the same in Maket and in ScAst. Three things differ, all on ScAst's side: ScAst sends a `glissando` to 0 for every note without pitch breakpoints; in a chord, ScAst sends every `dynamic` and `glissando` with the pitch of the chord's last note, so that the lower note of a double stop gets no curve (Maket gives each note its own); and what goes through a delay in the patch (`gain`, `dynamic`, `glissando`) comes after the note-on. The `set_window_titles` in the logs is the ePlayer's own.

The test material now lives in `Temp/support materials`; the test program looks there first.

## Using stage 1f.1

The check of stage 1e showed three ways in which the stream of the Max patch differs from Maket's, and the recordings of the cello's opening left one thing open: over its first four notes Maket's takes were a few dB louder than ScAst's. Stage 1f.1 makes each of the three ways a switch, so that Maket can send exactly as the patch does and the difference can be looked for by ear and by measurement.

- **Three switches on the conTimbre test page**, under the voices; all off is Maket's own way:
  - *note-on before gain, dynamic, glissando*: the patch's order. Of the notes of a voice that begin together, first every program and note-on, then every gain, dynamic and glissando. Maket's own order is, per note: program, gain, note-on, dynamic, glissando.
  - *glissando to 0 without breakpoints*: the patch sends `glissando <voice> <pitch> 0. <duration>` for every note that has no pitch breakpoints.
  - *0.1 ms between commands*: the commands of one voice that are due at the same moment leave 0.1 ms after each other, as they do from Max. Otherwise Maket sends them as fast as it can, about 0.03 ms apart.
- The switches hold for **Play** and for the comparison alike. What stays Maket's in every case: in a chord each note gets its own dynamic and glissando (the patch sends them with the pitch of the chord's last note).
- **Every run writes a send log** in the *Test results* folder (`... maket play send log.txt`): its first line says which way was played, and for every command when it was due and how long after that it left Maket.
- **The comparison keeps apart what is known of the Max patch**: its glissandi to 0, the chord commands with the last note's pitch, `all_notes_off` at a stop, and what the ePlayer's own Max side sends (`set_window_titles`, `end_dialog`). What is left over after that is new. Your takes of 23 Nov are now part of the test program: `./build.sh tests` compares both of them and expects nothing left over.

### Testing stage 1f.1

1. `git pull`, then `./build.sh`: `stage 1f.1`. `./build.sh tests` ends with `All 117 checks passed.`
2. Cmd-4, Preferences, *Test results*: **Choose…** a new folder `Order 1f1` inside the repository's `Temp` folder.
3. ScAst with doodsbed and the ePlayer with the `doodsbed kwintet` orchestra, as on 23 Nov. In Maket: **conTimbre test**, **Choose…** `Temp/support materials/doodsbed final v1c.txt`, and untick every voice but `Vlc`.
4. Record the cello's opening nine times, in this order, each time from the start until just after the note at 35 s has begun (about 40 s), stopping at the same place every time so that the ePlayer is in the same state when the next take begins:

   | Take | Played by | Switches |
   | --- | --- | --- |
   | S1, S2, S3 | ScAst | |
   | A1, A2, A3 | Maket | all three off |
   | B1, B2, B3 | Maket | all three on |

   in the order S1, A1, B1, S2, A2, B2, S3, A3, B3. Names with those letters and numbers in them are enough.
5. Send the nine recordings, and push the `Order 1f1` folder (Maket's send logs of the six runs) and `Measurements/report.md`.

What the recordings will say: if the B takes lie with ScAst's and the A takes apart, one of the three ways is heard, and the switches tell which; if A and B lie together and ScAst's apart, it is something outside the commands; if all nine lie within each other's spread, the difference of 23 Nov was chance.

### After the test of 1f.1 (23 Nov)

Nine recordings of the cello's opening (three from ScAst, three from Maket its own way, three from Maket in the patch's ways) cannot be told apart by group: two takes of one kind lie as far from each other as takes of different kinds, and in each kind about one dynamic ramp in five ends 5 dB or more short of the best take. Maket keeps its own way. The switches stay on the conTimbre test page for now.

## Using stage 1f.2

The ePlayer makes about one dynamic ramp in five only in part, whoever sends it. Stage 1f.2 is a study of that: Maket plays one short figure many times and changes one thing at a time, so that one recording shows whether anything on Maket's side makes the player follow more surely. It is also the first time Maket addresses a note by a number of its own.

- **The ePlayer study page**, a new entry in the list of the Utilities tab.
- **The figure**: two notes of one voice, the second beginning while the first still sounds, each with a crescendo (the second in three ramps). Four seconds per figure.
- **Ten ways of sending it**, played in turns:
  - by pitch as Maket sends now; timed as ScAst (the first `dynamic` 0.7 ms after the note-on, each next ramp 1.4 ms before the end of the one before);
  - the first `dynamic` 5 ms and 20 ms after the note-on;
  - each next ramp 0.6 ms after, and 5 ms before, the end of the one before;
  - the note addressed by number (`ctnote`, `ctdynamic`, `ctnoteoff`), as Maket sends now and timed as ScAst;
  - by pitch and by number with the player's dynamic correction off. Maket sends `dynamic_correction` before every figure and switches it back on at the end of the run and at Stop.
- **Addressing by number** needs a voice whose name is `voice` and a number. The study plays on `voice1` with the program `sul tasto`; both can be changed on the page.
- **Files** in the *Test results* folder: `... player study plan.txt` (the ways, and when each figure begins) and `... player study send log.txt` (when each command left).

### Testing stage 1f.2

1. `git pull`, then `./build.sh`: `stage 1f.2`. `./build.sh tests` ends with `All 126 checks passed.`
2. Cmd-4, Preferences, *Test results*: **Choose…** a new folder `Study 1f2` inside the repository's `Temp` folder.
3. In the ePlayer: load the orchestra `Maket test 1f2`, which Claude made from your own doodsbed orchestra and sent in the chat (not in this repository). It has two voices with the same cello programs, `Vlc` and `voice1`. Leave the dynamic correction at its default.
4. In Maket: Cmd-4, **ePlayer study**.
   - **Try one figure by pitch**: two notes, each growing louder.
   - **Try one figure by number**: the same should sound. If nothing sounds, or the ePlayer complains: untick *with the ways that address a note by number* and say so; the study then runs with the other ways.
5. Start a recording, then **Run the study**: 200 figures, 13 minutes 20. It needs no attention; the status line says where it is. Stop the recording when the status says the run is over.
6. Send the recording, and push the `Study 1f2` folder and `Measurements/report.md`. Afterwards load your own orchestra in the ePlayer again.

### After the run of 1f.2 (23 Nov)

- The ePlayer takes a note by number over OSC (`ctnote`, `ctdynamic`, `ctnoteoff`) as Maket sends it.
- The dynamic correction makes no measurable difference; it stays at its default.
- By pitch, when the dynamics are sent does not help: none of the timings makes the figures more regular.
- By number a note starts far more evenly (10 % of the figures low early in the first note, against 31 % by pitch), and with Maket's own tight timing it is the most regular way of all (2 of 20 figures low anywhere); timed as ScAst it is the least regular (13 of 20).
- By number sounds louder at soft dynamics (about 7 dB early in the first note, equal at the top of the crescendo).

## Using stage 1f.3

A second run on the same page, **Run the second study**, to settle what the first left open. Played in turns, 10 minutes 56:

- **Single notes without any dynamic**, 1.5 s long, at the velocities 15, 36, 60, 100 and 127, by pitch and by number: is a note by number louder as such, or does its crescendo set in sooner?
- **The figure by number in four timings**, beside the figure by pitch: as Maket sends now; timed as ScAst; only the first `dynamic` as ScAst (0.7 ms after the note-on); only the next ramps as ScAst (1.4 ms before the end of the one before). Which of the two distances makes it irregular?
- **The figure by pitch after three seconds of silence**: do the slow starts come from the note before?

Files: `... player study 2 plan.txt` and `... player study 2 send log.txt` in the *Test results* folder.

### Testing stage 1f.3

1. `git pull`, then `./build.sh`: `stage 1f.3`. `./build.sh tests` ends with `All 129 checks passed.`
2. *Test results* may stay on `Study 1f2`. In the ePlayer: the orchestra `Maket test 1f2`, as for 1f.2.
3. Start a recording, then Cmd-4, **ePlayer study**, **Run the second study**. Stop the recording when the status says the run is over.
4. Send the recording, and push the folder and `Measurements/report.md`.

### After the run of 1f.3 (23 Nov)

- Without a dynamic the ePlayer plays a note exactly the same every time (eight repeats within 0.1 dB), and by number exactly as by pitch. All unevenness lies in its dynamic ramps; nothing Maket sends differently changes it.
- A ramp does not end where a note struck at that value lies: a note struck at 15 and ramped to 60 ends about 12 dB up (by number about 17 dB), where a note struck at 60 is 5.4 dB up.
- **Decided by Joost on 23 Nov: by number is Maket's default way of addressing conTimbre**, by pitch the fallback. Maket is for new pieces; older ones stay with ScAst.

## Using stage 1f.4

- **A roll by number.** On the conTimbre test page, the switch *by number* sends every note with a number of its own (`ctnote`, `ctdynamic`, `ctglissando`, `ctnoteoff`). The voice at place k of the roll then plays on the ePlayer's voice named `voice` + k, whatever its name in the roll; `program` and `gain` go to that name. For doodsbed: the cello on `voice3`, flute `voice4`, clarinet `voice5`, viola `voice6`, the piano's hands `voice7` and `voice8`. Where instruments get their voice number in the finished Maket is a matter for step 7.
- **The third run of the study** (**Run the third study** on the ePlayer study page, 4 minutes 20), on the same orchestra:
  - one pitch struck eight times, every 120 ms and every 70 ms, the notes overlapping by 30 ms, meeting exactly, or 20 ms apart, by pitch and by number;
  - a glide of two semitones by pitch (`glissando`) and by number (`ctglissando`);
  - a note with the number 2000000;
  - the flute's program `harmonic`, which is in chord mode: `chordon voice4 60. 79.` beside a plain note-on.

### Testing stage 1f.4

1. `git pull`, then `./build.sh`: `stage 1f.4`. `./build.sh tests` ends with `All 136 checks passed.`
2. In the ePlayer: load the orchestra `doodsbed by number`, which Claude made from your doodsbed orchestra and sent in the chat (not in this repository): the same voices and programs, named `voice3` to `voice8`.
3. **By ear:** conTimbre test page, the doodsbed roll, untick `Mezzo`, tick *by number*, **Play**. It should be doodsbed as you know it, with stronger dynamic curves. Listen for the piano's repeated notes and anything that hangs or is cut short. **Stop** in the middle: silence at once?
4. **The run:** start a recording, ePlayer study page, **Run the third study**; stop the recording when the status says the run is over.
5. Send the recording and what you heard at step 3; push the *Test results* folder and `Measurements/report.md`.

### After the run of 1f.4 (24 Nov)

- **Dynamics by number went wrong, and the form of a number is the suspect.** In the recording of doodsbed by number, a note that has a dynamic curve goes to about the same loud level after every ramp, whatever the ramp's target; only a ramp to 0 comes down. The cello's low note at 62 s (struck at 70, ramps to 22, 14, 11, 2) sounds 20 to 30 dB louder than by pitch. Maket sent the target of `ctdynamic` as a real number (`22.4`), as it does for `dynamic` by pitch; the measurements fit a player that takes such a target for the top. The second run fits it too: there the ramps by number lay about 5 dB over those by pitch at the start of a crescendo and met them at its top. So "the ramps by number are stronger and start more evenly", reported after 1f.2 and 1f.3, was this fault and no gain. Stage 1f.5 sends the target as a whole number and tests it.
- Notes without a curve are right by number (piano, short notes), no note hung after the end, and all 295 notes got their note-off.
- A glide by number equals a glide by pitch (both two semitones, the same course in all 16). A note with the number 2000000 sounds and ends as any other.
- Repeated notes on a bowed sound: where the notes do not overlap, by pitch and by number are the same sound to 0.0 dB at one note every 120 ms; at one every 70 ms a few items of both have a hole (5 of 16 by pitch, 2 of 16 by number: too few to tell them apart). Where the notes overlap by 30 ms, by pitch is steady and by number varies from item to item (two notes of one sample sound at once and add up differently each time). A bowed sound has no attacks to count, so this goes once more on a plucked one in 1f.5.
- `chordon voice4 60. 79.` was refused by the ePlayer ("chord_on: bad parameters"), and a plain note-on on the chord-mode program gave silence. The right form is not known; the typed command line of 1f.5 is there to try forms by hand.

## Using stage 1f.5

- **The target of a ramp by number as a whole number.** On the conTimbre test page, under *by number*, a second switch (on by default): a ramp to 22.4 is sent as `ctdynamic <number> 22 <duration>`. Off: as a real number, as in 1f.4.
- **Any command, typed** (OSC test page): a line such as `ctdynamic 1 20 1000.` is sent as it stands when you press Return. `20` is a whole number, `20.` a real one, anything else text; a text with spaces goes in double quotes (`program voice3 "sul tasto"`). Several commands with `;` between them leave at the same moment, in the order typed. The list under it shows what was sent.
- **The fourth run of the study** (**Run the fourth study**, 6 minutes 14), on the orchestra `doodsbed by number`:
  - one note of 1.9 s on the cello (`sul tasto`), struck at 40 or at 100; 0.2 s later one ramp over 0.8 s to 0, 10, 40, 80 or 127: by pitch, by number with the target as a whole number, by number with the target as a real number, and the struck note without any ramp (4 of each);
  - one pitch plucked eight times (`pizz`), every 120 or 70 ms, overlapping by 30 ms or 20 ms apart, by pitch and by number (6 of each).

### Testing stage 1f.5

1. `git pull`, then `./build.sh`: `stage 1f.5`. `./build.sh tests` ends with `All 143 checks passed.`
2. In the ePlayer: the orchestra `doodsbed by number`, as for 1f.4.
3. **By ear, one minute** (OSC test page, the typed line; Return after each):
   - `program voice3 "sul tasto"`
   - `ctnote 3 1 60. 60 20000.` : a cello note that goes on sounding;
   - `ctdynamic 1 20 1000.` : it should get softer over a second;
   - `ctdynamic 1 20. 1000.` : the same target with a point. If the idea is right, it now gets loud instead;
   - `ctdynamic 1 20 1000.` once more, then `ctnoteoff 1`.
4. **By ear:** conTimbre test page, the doodsbed roll, untick `Mezzo`, tick *by number* (the switch under it stays on), **Play**. Are the dynamics now those you know from ScAst?
5. **The run:** start a recording, ePlayer study page, **Run the fourth study**; stop the recording when the status says the run is over.
6. **Chords, if you have five minutes** (the typed line again; `All notes off` between tries). Which of these gives the flute's harmonic, and what does the ePlayer say to each?
   - `program voice4 harmonic` first;
   - `noteon voice4 60. 80 ; noteon voice4 79. 80` (two plain note-ons at the same moment);
   - `chordon voice4 60 79`
   - `chordon voice4 60. 79. 80`
   - `chordon voice4 80 60. 79.`
7. Send the recording and what you heard at steps 3, 4 and 6; push the *Test results* folder and `Measurements/report.md`.

### After the first try of 1f.5 (24 Nov)

Joost, by ear with the typed line, on a note struck at 33: `ctdynamic 1 20 1000.` and `ctdynamic 1 20. 1000.` both made it louder, `ctdynamic 1 -40 1000.` made it softer, and so on through thirteen commands. So the form of the number is not the cause, and `ctdynamic` does not go to a target as the manual says: it moves the note from where it is, up for a number above 0 and down for one below. That explains the recording of doodsbed by number as well: all numbers of a dynamic curve are above 0, so every ramp went up until the top was reached.

## Using stage 1f.6

- **A ramp by number as a step.** On the conTimbre test page, under *by number*, a new switch (on by default): each ramp is sent as the way from the level before it. A note struck at 70 whose curve goes to 22, then 14, gets `ctdynamic <number> -48 ...`, then `-8`. The steps of a note, added to its velocity, end exactly on its last target. This assumes that a step counts in the same units as a velocity; the fifth run measures whether it does.
- **The fifth run of the study** (**Run the fifth study**, 7 minutes 24), on the orchestra `doodsbed by number`, the cello on `voice3` (`sul tasto`). It replaces the fourth run.
  - a note struck at 60 with one step of -60, -40, -20, -10, 0, +10, +20, +40, +60;
  - steps from a note struck at 30 and at 100 that land on the same sums;
  - a step as a real number; a step over 0.2 s and over 1.5 s;
  - three steps one after the other: +20 +20 +20; +30 -30 +30; -30 -30 +60; +40 0 0; +60 +60 -60; -60 -60 +60 (do they add up, come back, stop at the top and at the bottom, and what does 0 do);
  - beside them the ramps by pitch from 60 to 0, 20, 40, 50, 70, 80, 100, 120, and the notes struck at 30, 60, 100 alone;
  - one pitch plucked eight times (`pizz`), every 120 or 70 ms, overlapping or apart, by pitch and by number.
  Four of each, in turns.

### Testing stage 1f.6

1. `git pull`, then `./build.sh`: `stage 1f.6`. `./build.sh tests` ends with `All 146 checks passed.`
2. In the ePlayer: the orchestra `doodsbed by number`.
3. **By ear:** conTimbre test page, the doodsbed roll, untick `Mezzo`, tick *by number* (the two switches under it stay on), **Play**. Are the dynamics those you know from ScAst?
4. **The run:** start a recording, ePlayer study page, **Run the fifth study**; stop the recording when the status says the run is over.
5. The chord forms of 1f.5, step 6, if not yet tried.
6. Send the recording and what you heard; push the *Test results* folder and `Measurements/report.md`.

### After the tries of 24 Nov (Joost, by hand with the typed line)

- **`ctdynamic` goes to an absolute target, as the manual says, but on a scale from 0. to 1.**, not from 0 to 127 as `dynamic`. That accounts for everything seen that day: any target of 1 or more is the top (the doodsbed recording by number; "20 makes it louder"), anything under 0 is the bottom ("-40 makes it softer"; the bass clarinet that knew only its softest and its loudest), and 0 is silence. The ideas of 1f.5 (the form of the number) and 1f.6 (steps from the level before) are set aside; their study runs stay in the code but left the page.
- **Chord mode is abandoned.** `chordon` takes whole numbers only, so only tempered pitches, which does not fit multiphonics. Joost keeps such programs in note mode and picks the key by hand, as in ScAst. Maket will not send `chordon`.

## Using stage 1f.7

- **By number, a ramp's target from 0 to 1.** Maket divides the roll's target (0 to 127) by 127 when it sends `ctdynamic`; the roll itself is not changed. On the conTimbre test page this is the one switch under *by number*, on by default (off: the roll's target as it stands, as in 1f.4).
- **The sixth run of the study** (**Run the sixth study**, 6 minutes 37), on the orchestra `doodsbed by number`: the cello on `voice3` (`sul tasto`) and the bass clarinet on `voice5` (`ordinario`, pitch 50). On each:
  - a note struck at 40 with one ramp by number to 0, 0.1, 0.25, 0.5, 0.75 or 1, and beside each the ramp by pitch to 127 times that (0, 12.7, 31.75, 63.5, 95.25, 127); the same from a note struck at 100 to 0.1, 0.5 and 1;
  - the notes struck at 40 and at 100 alone;
  - by number, three ramps in a row to 0.25, 0.75, 0.25 (does it come back) and to 0.5, 0.5, 0.5 (does it stay).
  And the cello's pitch plucked eight times (`pizz`), every 120 or 70 ms, overlapping or apart, by pitch and by number. Three of each ramp, four of each plucked way, in turns.

### Testing stage 1f.7

1. `git pull`, then `./build.sh`: `stage 1f.7`. `./build.sh tests` ends with `All 147 checks passed.`
2. In the ePlayer: the orchestra `doodsbed by number`.
3. **By ear:** conTimbre test page, the doodsbed roll, untick `Mezzo`, tick *by number* (the switch under it stays on), **Play**. Are the dynamics those you know from ScAst?
4. **The run:** start a recording, ePlayer study page, **Run the sixth study**; stop the recording when the status says the run is over.
5. Send the recording and what you heard at step 3; push the *Test results* folder and `Measurements/report.md`.

### After the run of 1f.7 (24 Nov)

- **The scale holds.** A ramp by number to a target from 0 to 1 lands where the ramp by pitch to 127 times it lands: over the 18 pairs the difference is -0.2 dB in the middle, and 0.0 to 0.6 dB wherever the takes are steady. The bass clarinet is graded like the cello.
- **Doodsbed by number and by pitch are the same** within what two takes of one way differ: -0.2 dB in the middle, within 3 dB for 86 % of the time, one place of half a second further apart.
- **Ramps stray equally in both ways:** 9 of 54 by number and 11 of 54 by pitch end 3 dB or more from the middle of their kind. It is the ePlayer's own variation, known since 1e.
- **Where a ramp ends depends on its target only**, not on the velocity the note was struck at; and a ramp to 0 is not silence but the softest dynamic (on the cello about 2 dB under a note struck at 40, on the bass clarinet 9 dB).
- **A later ramp goes to its own target** from wherever the note is (0.25, 0.75, 0.25 comes back); a repeated target leaves the note where it is.
- **Plucked repeated notes:** all eight attacks sound in every item, every 120 and every 70 ms, by pitch and by number alike. With the bowed notes of 1f.4, no measurement shows by number to repeat notes better or worse than by pitch.

- The one place where the two doodsbed recordings lay further apart (43.3 s) was looked into by Joost: the version by number is the right one there; in the version by pitch a note took over a gain meant for the next note and became too loud again. Filed as an exception with a known cause.

## Using stage 1f.8

- **The standard pitch** (Preferences, under *Tuning*): the frequency of the A above middle C, 442 Hz by default, which is also the ePlayer's own default. From 380 to 480, with up to three decimals. For now it is one value for all of Maket; it moves into the project when projects come.
- **Maket sends it to the ePlayer** as `kammerton <Hz>` at the start of every play on the conTimbre test page, a quarter of a second before the first command of the roll. The page shows the value in its top line, and the send log has it as its first line.
- **The tuning check** (ePlayer study page, **Run the tuning check**, 48 seconds), on the orchestra `doodsbed by number`: the A above middle C on the cello, 24 times, each after `kammerton` with another frequency: 442, 440, 430, 415.3 (a semitone under 440) and 466.16 (a semitone over); 440 and 430 also as whole numbers; and three notes that begin at 442 and get `kammerton 430` while they sound. At its end, and at Stop, the standard pitch of the Preferences is sent again. It answers: does the player take the command, in which form of the number, is the A exactly at the frequency sent, and does a sounding note follow.

### Testing stage 1f.8

1. `git pull`, then `./build.sh`: `stage 1f.8`. `./build.sh tests` ends with `All 150 checks passed.`
2. Preferences: under *Tuning* stands `Standard pitch (Hz)`, 442.
3. In the ePlayer: the orchestra `doodsbed by number`. Start a recording, ePlayer study page, **Run the tuning check**; stop the recording when the status says the run is over. By ear you should hear the A step down and up, by a semitone at the widest.
4. If you like, by ear: set the standard pitch to 466.16 in the Preferences and play the start of doodsbed on the conTimbre test page: a semitone higher. Then press **Default** to go back to 442 and play again.
5. Send the recording; push the *Test results* folder and `Measurements/report.md`.

### After the run of 1f.8 (24 Nov)

- **The ePlayer takes `kammerton` over OSC, as a real number and as a whole number alike.** In all 21 notes the A lies within 0.3 cents of the frequency sent (442, 440, 430, 415.3, 466.16 Hz).
- **A note that already sounds keeps its pitch**; the next note has the new one. The three notes that got `kammerton 430` while sounding stayed at 442 Hz to their end. So sending the standard pitch once before a play, as Maket does, is the right moment.
- The change is in place within the 145 ms between the command and the note (no shorter time was tried).
- The start of doodsbed played at 466.16 Hz lies 92 cents over the same at 442 Hz (expected: 92.1).

Step 1 is complete with this.

## Using stage 2a

- **Open a roll:** the **Open…** button of the tab *Library and edition*, *File > Open* (⌘O), or a bach.roll text file dropped on the window. The file is only read.
- **What is drawn:** every voice on the staves of its clef, stacked as bach stacks them (the voice spacing of the file's header is followed, a hidden voice is left out, the parts of a voice ensemble share their staves); the voice names; each note as a head on its line or space, with ledger lines, a stem per chord and a duration line that ends in a small tick; soft notes lighter and loud notes blacker, as in ScAst's bach.roll. The roll is light with dark notation.
- **Where a note sits** follows bach's own spelling on the eighth-tone grid (C sharp, E flat, F sharp, A flat, B flat for the black keys). The accidentals themselves are not drawn yet, so a C sharp looks like a C for now.
- **Time:** a ruler at the top, a faint grid behind the staves. The stem of a chord stands at its onset.
- **Zoom:** the two pairs of − and + in the bar (time detail, staff size) and **Fit**; ⌘+ and ⌘− for time, ⌥⌘+ and ⌥⌘− for the staves, ⌘0 for the whole roll; pinching on the trackpad and ⌘ with the scroll wheel zoom the time around the pointer, ⌥ with the wheel the staves.
- **Scroll:** the trackpad or wheel in both directions (⇧ with a wheel goes sideways), and the two scroll bars. The clefs and names stay at the left, the ruler at the top.
- Not yet: accidentals (2b); glides and markers (2c); playing (2d); what is in the slots (step 5); selecting and editing (step 4).

### After the test of 2a (25 Nov)

Joost: all checks passed on his Mac; the rolls look as expected and as in ScAst. One difference seen: a middle C on a piano system (clef FG) had its stem up in Maket and down in ScAst. **2a.1** takes over bach's rule: a stem points down when its chord lies on or above the middle bach takes for the clef, and for a clef of several staves that is one place for all of them (middle C for FG and FFGG), not the middle line of the nearest staff; the parts of a voice ensemble take turns, the first up, the second down. `./build.sh tests` now ends with `All 160 checks passed.`

### Testing stage 2a

1. `git pull`, then `./build.sh`: `stage 2a`. `./build.sh tests` ends with `All 159 checks passed.`
2. *Library and edition*, **Open…**, a roll from `Temp/Roll view 2/roll txt`. Beside it the same roll in bach.roll.
3. For each roll you care to look at: the same voices with the same clefs, in the same order and at about the same distances? The notes at the same times and on the same lines and spaces (mind: no accidentals yet)? Chords: the same notes on the stem?
4. Zoom and scroll: is it smooth with Bult (1189 notes), also zoomed far out? Does anything jump or lag?
5. What looks wrong or unlike bach.roll in a way that bothers you: sizes, thickness of lines, the greys, the stems, the place of the names. A screenshot with a remark is the quickest.
6. Push `Measurements/report.md`.

## Using stage 2b

- **Accidentals are drawn.** Every altered note carries its own sign, a natural note none: that is what bach.roll does (its "Classically" is, in a roll, "altered notes, no naturals").
- **The signs** are bach's, one per step of the eighth-tone grid:

  | Above a white key | Sign | Under a white key | Sign |
  | --- | --- | --- | --- |
  | an eighth tone | natural with an arrow up | an eighth tone | natural with an arrow down |
  | a quarter tone | half sharp (one upright stroke) | a quarter tone | reversed flat |
  | three eighths | half sharp with an arrow up | three eighths | reversed flat with an arrow down |
  | a semitone | sharp | a semitone | flat |

  Which of the two a pitch gets is bach's choice, as since 2a: from C upwards plain, arrow up, half sharp, half sharp with arrow, sharp; then towards D reversed flat with arrow, reversed flat, arrow down, D. The black keys are C sharp, E flat, F sharp, A flat, B flat.
- **Where they stand:** left of the chord, by bach's own method: half a staff space from the head; when two signs of a chord are in each other's way, the lowest stands at the heads, then the highest, and the ones between go further left. The signs come from Maket's font (Bravura), so their shapes and widths differ a little from bach's own font; the arrowheads are heavier.
- **A note the file gives by name** (bach writes `G#6` and not `8000.` when the spelling was chosen by hand) keeps that letter, as in bach: in `Bult` the clarinet's run at 33.9 s has a G sharp and an A sharp that would otherwise be drawn as A flat and B flat.
- **The grid:** a menu in the bar, *Eighth tones* (as ScAst's roll) or *Semitones*. A pitch between two steps is drawn as the nearest one; on *Semitones* every note is plain, sharp or flat. The choice is not kept between runs yet and is not in the roll file (bach keeps it with the object too, not in the file).
- **Time zero** stands two staff spaces further from the clefs than in 2a, and further still when the chords that begin the roll need the room, so that their accidentals are not cut off.
- Not yet: bach's other ways of showing an alteration (as a fraction, in cents); double sharps and flats, and a named note more than a semitone from its letter (drawn by its pitch); keys other than C major (all your rolls name C major).

### Testing stage 2b

1. `git pull`, then `./build.sh`: `stage 2b`. `./build.sh tests` ends with `All 172 checks passed.` and writes `Temp/written by Maket/Accidentals by Maket.txt`.
2. Open that file in ScAst's bach.roll and, beside it, in Maket (*Library and edition*, **Open…**). It has five voices:
   - **every step**: the 49 eighth-tone steps from middle C up to the next C. Is it the same sign on the same line or space, note for note?
   - **chords**: eight chords whose signs are in each other's way. The same signs? About the same arrangement: which sign stands at the heads, which further left? (Exact distances will differ a little with the font.)
   - **off the grid**: pitches between the steps (4800, 4810, 4812, 4813, 4820, 4837, 4838, 4850, 4862, 4863, 4875, 4887, 4888, 4900 cents). Maket changes sign from 4812 to 4813, from 4837 to 4838, from 4862 to 4863 and from 4887 to 4888. Does bach change at the same notes?
   - **two staves**: four chords on a piano system.
   - **named**: seven pitches, each twice under two names (C sharp then D flat, D sharp then E flat, E sharp then F ...). Does bach draw them as named, as Maket does?
3. In Maket, switch the menu to *Semitones*: only sharps and flats remain. (In bach the same is `tonedivision 2` in the inspector, if you care to compare.)
4. Open a few of your own rolls in both. Anything that looks wrong or unlike bach.roll in a way that bothers you: size or weight of the signs, their distance to the heads, the heavier arrowheads. A screenshot with a remark is the quickest.
5. Push `Measurements/report.md`.

### After the test of 2b (25 Nov)

Joost: all checks passed on his Mac; the test roll looks the same in ScAst and in Maket but for the clusters (voice 2 at 21 s, voice 4 at 6 and 12 s), which bach.roll draws as a small tree. He asked for that, and for other ways to show velocity. **2b.1** does both:

- **Clusters.** The heads of a chord are now placed by bach's own method, read in its source. Notes at one height (C and C sharp) sit beside each other; a third and further note at that height goes further out and gets a small branch from the stem (bach calls these auxiliary stems). With the stem down, the lower of two neighbours is the left one, as in bach.
- **The onset is the middle of the head**, not the stem: bach.roll's own alignment ("Notehead Center" in your inspector). Notes stand half a head further left (stem up) or right (stem down) than in 2b.
- **Velocity** has a menu in the bar: *grey* (bach's colour scale, as ScAst: soft is light), *colour* (blue is soft, through green and yellow to red for loud) or *alpha* (bach's: soft is see-through). bach's own colour spectrum runs the other way round (red is soft, through green and blue to magenta) and is paler; say so if you would rather have that one. The choice is not kept between runs yet.
- The duration line now has bach's thickness (a third of a staff space) and starts at the right edge of the head; the tail is bach's short block.

From your inspector screenshots (`Temp/Roll view 2/inspector`): tone division 8, accidentals "Classically", stems "Main And Auxiliary", velocity "Colorscale", chords aligned at the notehead centre, duration line width 2, breakpoint size 3, markers with smart name placing, and bach's default colours for locked, muted, solo and markers. Maket follows these.

## Using stage 2c

- **Glides.** A note with pitch breakpoints draws its duration line through them: from point to point along bach's curve (the slope of each piece), a small diamond at each point between head and tail, the tail at the height where the note ends. Heights are bach's: the line starts at the head, and a point lies where its pitch lies between the white keys.
- **Markers.** A green line over the whole height and the name in bold at the top; names that would run into each other go a line lower (bach's smart placing). A marker with a role is dashed in the role's colour with the role written beside it in small capitals, one letter under the other (BARLINE, TIME SIG, TEMPO, DIVISION ...); a time signature or tempo shows what it holds (3 4) where a plain marker shows its name.
- **Locked, muted, solo.** Notes take bach's colours: red for locked, blue for muted, olive for solo, the mean of them when several hold. A note counts as locked (muted, solo) when it is so itself or its chord or its voice is. A voice that is locked, muted or solo also has its staff lines and clefs in that colour. Velocity still shows on top (a soft muted note is pale blue).
- Not yet: glides drawn with small note heads (bach's "breakpoints have noteheads"; yours is off), velocities of breakpoints, selecting anything (step 4), and all that comes from the slots: techniques, dynamics, the curves (step 5).

### Testing stage 2c

1. `git pull`, then `./build.sh`: `stage 2c`. `./build.sh tests` ends with `All 183 checks passed.` and writes two rolls into `Temp/written by Maket`.
2. Open **`Accidentals by Maket.txt`** again in Maket: the three clusters you marked (voice 2 at 21 s, voice 4 at 6 and 12 s) should now be small trees as in ScAst.
3. Open **`Glides and markers by Maket.txt`** in ScAst's bach.roll and in Maket, side by side:
   - **glides**: seven notes. The same lines? Straight up a fifth; down a fifth, once bending late and once early; a line through three diamonds; from C sharp up a tone; held, then up; a chord whose top note alone glides.
   - **flags**: a G every two seconds: plain, locked, muted, solo, locked and muted, muted and solo, all three; then a muted chord, a chord with one locked note, a solo chord. The same colours?
   - **muted voice**, **locked voice**: staff, clef and notes in blue and in red.
   - **velocities**: eight chords from velocity 1 to 127. Try the three displays in Maket's menu.
   - **markers**: `first`, `second close by` (a line lower), `third`, `fourth`, `section B`, a bar line, a time signature showing 3 4, `end`.
4. Open Doodsbed (57 notes with glides, 35 bar lines and time signatures) and one or two other rolls in both.
5. Push `Measurements/report.md`; screenshots with remarks for whatever differs.

### After the test of 2c (25 Nov)

Joost: all 183 checks passed on his Mac. The clusters are trees as in ScAst; glides, markers, and the colours of locked, muted and solo look the same; velocity answers to all three displays. His screenshots of three rolls in both programs are in `Temp/Roll view 2`. What still differs in them, none of it asked for yet:

- ScAst centres the voice names in their column and writes the name of a muted or locked voice in that colour; Maket writes them at the left, in black.
- A name that the file holds as one word with spaces in it shows in ScAst with quotes or backslashes (`"muted voice"`, `` `Maket\ test\ (1b) ``); Maket shows it plain. When Maket comes to write names itself (voices at step 7, markers at step 4) it should write the words separately, as bach does, so that ScAst shows them plain too.
- The percussion clef is Bravura's two bars, not bach's open box.
- Everything that comes from the slots (techniques, the curves, dynamics with hairpins, articulations, the shape of note heads) is step 5.

## Using stage 2d

The roll in *Library and edition* plays on the conTimbre ePlayer, through the mapping of step 1 as it stands: every note by a number of its own, dynamics from 0 to 1, the standard pitch of the settings sent first. As on the conTimbre test page, the voice at place 1 of the roll plays on the ePlayer's `voice1`, and so on, and the ePlayer has its orchestra loaded by hand. A voice without a name does not play.

- **The second row of the bar** holds the transport: **Play**, **Play ps**, **Stop**, **Loop**, and beside them where the playhead is.
- **The playhead** is the green line with a small flag in the ruler. A click in the ruler puts it there (drag to move it). Play begins at the playhead.
- **Play** (space): the playhead follows the sound, and when it reaches the right edge the page turns, as in ScAst.
- **Play ps** (⇧space), "play prescheduled": the same sound, but nothing on screen follows it. The playhead stays where play began. In Maket the sound never waits for the screen in either way of playing: every command is handed to the send thread ahead of time with its moment. What Play ps saves is the drawing, 30 times a second, of the playhead.
- **Stop** (space again): every sounding note is ended, and the playhead goes back to where play began. The view stays on the page it was on. **⌥space** plays on from where it stopped. **Return** puts the playhead at the start.
- **A note already sounding at the playhead** plays its remainder, as in ScAst: it enters at the pitch its glide has reached, with the rest of its glide. Its dynamics go, in 20 ms, to the value their curve has at that moment and on from there. (ScAst lets such a note start at its velocity and go from there to the next point.)
- **The loop.** Drag in the ruler with ⌥ held: the region shows in purple and **Loop** switches on (L switches it off and on; ⌥-click in the ruler removes the region). With the loop on, play goes from the playhead to the loop's end and then round the loop. At the loop's end every sounding note is ended; at its start the notes sounding there enter as described above. A play that begins beyond the loop's end runs to the end of the roll. A change to the loop while it plays takes effect at the next play.
- **Muted and solo**, bach's rule: what is muted does not play (a note, its chord or its voice); when anything in the roll is solo, only that plays.
- **Looks**, after your remarks: voice names stand in the middle of their column and take the colour of a muted, locked or solo voice; the percussion clef is the open box.
- Not yet: playing only what is selected (step 4); sound from Maket itself (2e).

### Testing stage 2d

With the ePlayer in Max. The roll view plays by number, so the ePlayer needs an orchestra whose voices are named `voice1`, `voice2` ... by their place in the roll:

- for Doodsbed (the roll is the one you always used, `doodsbed final v1c.txt` or `Temp/Roll view 2/roll txt/Doodsbed.txt`): the orchestra **`doodsbed by number`** of stage 1f.4. It has no `voice1`, so the Mezzo's notes are sent and not heard, as when Mezzo was unticked on the test page;
- for Maket's own test rolls (step 7): **`Maket test 2d`**, sent in the chat on 25 Nov: `voice1` to `voice5`, each a copy of the cello voice of `doodsbed kwintet`, gain 0. The test rolls name no technique, so each voice plays the program that is selected for it in the ePlayer.

Orchestra files stay out of the repository.

1. `git pull`, then `./build.sh`: `stage 2d`. `./build.sh tests` ends with `All 194 checks passed.`
2. Open Doodsbed in *Library and edition* and press space. Does it sound as it did from the test page (by number)? Is the playhead where the sound is? Does the page turn at the right edge?
3. Space again: does everything stop, with no note hanging? The playhead is back at the start. ⌥space: does it play on from where it stopped?
4. Click in the ruler somewhere in the middle of long notes (around 1'00") and press space: do the notes that are sounding there come in at once, at a sensible level? If you like, compare with ScAst from the same place.
5. Drag in the ruler with ⌥ held over a few bars (for instance 0'46" to 0'58") and press space. Does it go round without a hole and without a hanging note? L while stopped switches the loop off and on; ⌥-click in the ruler removes it.
6. ⇧space (Play ps): the same sound with the playhead standing still. If a heavy score ever stutters in normal play and not here, I would like to know.
7. Open `Temp/written by Maket/Glides and markers by Maket.txt` and play it: it holds solo items, so only the solo G at 6 s and the solo chord at 18 s should sound (on `voice2` of the orchestra `Maket test 2d`).
8. Looks: the voice names (centred; blue and red for the muted and the locked voice of that roll), and the percussion clef in the mixed example.
9. Push `Measurements/report.md`. A recording of anything that sounds wrong helps, as before.

### After the test of 2d (25 Nov)

All of it passed on Joost's Mac: looping without hiccups or hanging notes, play prescheduled, entering midway with the 20 ms ramp, the loop's seam, and the keys staying quiet while a text field is typed in. His recording of Doodsbed played from the roll view was compared with the one from the test page (by number): the two differ no more than two takes of the ePlayer differ from each other.

## Using stage 2e

Maket makes sound of its own for the first time, next to the ePlayer.

- **A tag under every voice name** says what plays the voice: `conTimbre` (the ePlayer, as before), `synth` (Maket's own) or `silent`. A click on the tag goes to the next of the three. Maket's first guess when a roll opens: a voice whose notes name a technique in words in slot 1 goes to conTimbre; a voice with a percussion clef or no clef is silent; every other voice goes to the synth. So Doodsbed plays as it did (its Mezzo, which names no technique and has no clef, is now silent instead of sent to a voice the orchestra does not have), and in the mixed example only `L1a` and `L2a` go to the ePlayer. The choice is per open roll and not kept; from step 7 it belongs to the instrument in the project.
- **The synth** is as plain as can be: one sine per note. Its pitch is exact, eighth tones and any pitch in between, glides with bach's curves, on the standard pitch of the preferences. Its loudness is the note's velocity times the modulation curve of slot 2 when the note has one (0 to 127, in ms), under the level of the preferences. A note fades in over 10 ms and out over 50 ms. Other timbres, and the waveshape slot, wait for the discussion on the synth.
- **In time with the ePlayer**: both are driven from the one clock. A synth note sounds at the very moment its command would leave for the ePlayer; the ePlayer then needs a moment of its own before its sample is heard, so the synth will be a little early. *Synth timing (ms)* in the preferences moves the synth: positive is later.
- **Preferences → Sound from Maket**: *Audio output* (Choose lists what this Mac has; not set is the Mac's default output; the line under it says what is open now), *Synth level (dB)* (how loud one note at full velocity is; -18 at first), *Synth timing (ms)*. The audio output is opened as soon as an open roll has a voice on the synth; a roll with only conTimbre voices opens none.
- Mute and solo, entering midway, the loop, Stop and play prescheduled work for the synth as for conTimbre.

Not yet: the choice of engine is not kept with the roll; a change of tag, level or timing during play takes effect at the next play.

### Testing stage 2e

With the ePlayer in Max and the orchestra **`Maket test 2d`** (its `voice1` is the cello).

1. `git pull`, then `./build.sh`: `stage 2e`. `./build.sh tests` ends with `All 208 checks passed.` (it also writes the roll of step 2).
2. Open `Temp/written by Maket/Synth and conTimbre by Maket.txt` and play it. It has three voices: `cello` (conTimbre), `synth` and `synth alone`.
   - 1 to 8 s: eight plucked notes on the cello, each with a short high tone of the synth. Do they fall together? If not: which comes first, and roughly by how much?
   - 10 to 16 s: the same A, bowed and on the synth. Is it one pitch, without beating?
   - 18 s: nine notes rising by eighth tones. 25 s: a glide up a fifth and back. 30 s: a note that swells and fades. 35 s: eight notes at once: clean, without distortion?
3. A recording of the first 16 seconds with both the ePlayer and Maket in it would let me measure how far apart they are, to the millisecond, and set *Synth timing* to the right number for your Mac. Or set it by ear: try 10, 20, 30.
4. *Utilities → Preferences → Sound from Maket*: what does the line under *Audio output* say (device, rate, block size, delay)? Choose another output and play again: does the synth move there?
5. Set *Synth level* to -12: louder? Back to -18, or to what suits you.
6. The mixed example: are the tags as described above? Play; click a few tags and play again; Stop in the middle of long notes: is everything silent at once?
7. Doodsbed with its orchestra `doodsbed by number`: as before. Then click the Mezzo's tag to `synth` and play: its line as a plain tone with the ensemble.
8. On any roll with synth voices: click in the ruler in the middle of a long or gliding note and play (it should come in at once, at the pitch the glide has reached); a loop over synth notes; ⇧space.
9. Push `Measurements/report.md`.

### After the test of 2e (26 Nov)

Joost: all 208 checks passed on his Mac; every section of `Synth and conTimbre by Maket` sounds as expected; changing the audio output and the level works; Doodsbed by number sounds as before, also with the Mezzo on the synth; Stop in the middle of the mixed example silences everything.

His recording of the test roll (`Contimbre & synth test2.ogg`, attached in the chat), measured:

- The synth is exactly on its clock: its eight tones begin 1000.00 ms apart, within 0.05 ms, and its attack is the 10 ms it should be.
- The cello's plucks begin **90 to 93 ms after the synth's tones** (mean 91.5 ms). They alternate between two moments 2.67 ms apart, which is one block of 128 samples at 48000: the ePlayer starts a note on a block of Max's audio.
- The held A is at 221.0 Hz, as it should be on 442.

Joost first found the two together by ear at 35 to 40 ms; listening again with the measured figure he confirmed it: at **91 ms** they fall exactly together. That is his setting of *Synth timing*. It belongs to his Mac, his audio output and Max's audio settings (it is the time the ePlayer needs from a command to its sound), so the setting's first value in the code stays 0.

## Using stage 2f

The closing of step 2. Nothing new to play with; what was asked of this stage is speed with large rolls and one more look at everything beside ScAst.

**Speed.** The test program now writes a roll far larger than any of yours, `Temp/written by Maket/Large roll by Maket.txt` (24 voices, 20 minutes, 74157 notes, half of the voices on conTimbre and half on the synth), and times what Maket does with it (section 11 of the report). Three things were slow with it and are changed:

- *The start of a play.* Working out a play of the whole roll took most of a second on the test machine, and the clock was read before that work: the first second of music came late and bunched together. The clock is now read after the work, so however large the roll, the opening is in time; a very large roll starts a moment after the press instead.
- *A loop.* Every round of a loop was worked out from the whole roll (0.3 s per round with this roll, during which the window stood still). The roll is now made ready once, and a round is worked out from its own stretch: 6 ms.
- *Handing over.* Commands go to the send thread a few thousand at a time and in order, so the first ones are on their way while the rest of a very large roll is still being handed over. The synth gets room for its notes without the sound having to wait.

With your own rolls none of this was noticeable; they are a hundred times smaller.

**Drawing times.** *View > Show drawing times* (⌥⌘T) writes in the lower left corner of the roll how long the last drawing of the paper took and how many notes were in view. On the test machine (no graphics card, so slower than your Mac): your rolls at full view about 10 ms (Draaikolk, 424 notes in view); the large roll about 14 ms at its opening zoom (480 notes in view) and 240 to 320 ms with 22000 to 28000 notes in view at once. Nearly all of that time goes to drawing note heads and accidentals one by one. If the figures on your Mac call for it, they can be drawn several times faster; I would rather decide that on your figures than on mine.

**Looks.** Six more of your rolls (Draaikolk, FMmod, Mexican Bird, Priem boventonen, both Capriccios) were set beside your ScAst screenshots. Staves, notes, accidentals, velocities, markers and the colour of muted voices agree. Two things were found and changed:

- Voices that share their staves (Draaikolk's `sample1` and `sample2`) now show both names, one under the other as in ScAst, each with its own tag; before, the second voice had no name and no tag to click.
- A roll whose voices have short names or none now keeps room for the tags beside the staves (they were cut off or lay over the clefs).

What still differs from ScAst is what the slots hold (techniques, curves, dynamics, articulations, note head shapes): step 5.

### Testing stage 2f

1. `git pull`, then `./build.sh`: `stage 2f`. `./build.sh tests` ends with `All 214 checks passed.`; it takes a few seconds longer than before, and writes the large roll.
2. Open `Temp/written by Maket/Large roll by Maket.txt` and switch on *View > Show drawing times*. What does the line in the corner say as it opens, and after Fit? Scroll and zoom: where does it feel slow, if anywhere?
3. Play it from the start (the ePlayer may stay closed for this roll: twelve of its voices play on the synth, and it is a wall of sound, not music). Does it begin at once and in time, does the playhead run evenly, do the pages turn? Stop: silent at once?
4. Make a loop of some ten seconds somewhere in the middle and play: does it go round without the window hesitating at each round?
5. The looks, once more with rolls of your choice beside ScAst; Draaikolk for the two names on one staff. Anything that differs, apart from what the slots hold, I would like to hear.
6. Push `Measurements/report.md`: its section 11 holds your Mac's times.

With that, step 2 is closed: real files look as in bach.roll, eighth tones are right, play, stop and loop work, on conTimbre and on Maket's own synth.

### After the test of 2f (26 Nov): step 2 is closed

Joost, on his Mac (Apple M4): all 214 checks passed. Scrolling is very smooth except for brusque large changes; play of the large roll starts with a minuscule delay (the quarter second estimated), from the middle at once; Stop is instant; a loop goes round without hiccups. The large roll played for several minutes in the background with all 24 voices on the synth took about 22 % of one processor on average, and less with 12 voices on conTimbre and 12 on the synth.

Read from what he sent:

- His report, section 11: reading the large roll 192 ms, making it ready 69 ms, a loop round 2.8 ms, press of Play to everything scheduled 138 ms, the first note keeps 98 ms of lead, the synth with 128 gliding notes 7.7 % of the time it lasts.
- His screen video: the drawing takes 9 to 73 ms; 72.8 ms with 5525 notes in view, which is 13 millionths of a second per note, the same as on the test machine. So the Mac is not faster at this than the test machine was, and a roll with tens of thousands of notes in view at once would take a few tenths of a second per drawing. With his own rolls (hundreds of notes in view) it is a few ms. The remedy stays noted and is not needed now: draw the signs as font glyphs through the system's glyph cache instead of as outlines.
- His recording (six minutes, twelve voices on the ePlayer and twelve on the synth): no holes in the sound anywhere. The recording itself reaches full scale in places (0.5 % of its samples), which is the sum of the two in the recording, not a fault in Maket's sound.
- Seen in the video: when the staves stand close together (down 42 %), the tags lie over the neighbouring names. To be tidied at 3a.

Asked for on the same day, and taken into step 3: an Audio on / Audio off switch as in Trajet and Goblet; panels of adjustable width; several snippets open at once as tabs.

## Step 3: what was agreed (26 Nov)

Step 3 is the first part of the build surface. Its sub-stages are in the table at the top. Joost's answers to the questions put before it:

- An audio snippet is the whole sound file in the library; each block on the surface has its own part of it, its own gain and fades, as in Projet and Reaper.
- Sound files are copied into the project without loss (FLAC, 24-bit). His files run from under 5 seconds to 2 minutes at most; longer material he cuts before importing.
- A project has a sample rate: 48 kHz by default, 96 kHz as an option; files of another rate are converted on import.
- Audio is never stretched. Looping a fragment is wanted, possibly, and not in step 3.
- Tracks have gain, pan, mute and solo; mono and stereo files; one stereo output for now.
- File > Open of a single bach file stays for a quick look outside a project; Import brings a roll into the library.
- Maket opens with a start window that shows recent projects. Later it also carries thanks to the makers of the bach library and a few others who were an inspiration, the statement that bach is their intellectual property, and Maket's licence.
- Asked the same day and taken in: the Audio switch, panels of adjustable width, several snippets open at once as tabs (one of them playing).

## Using stage 3a

- **Audio on / Audio off**, the button in the tab row (also Transport > Audio on, ⇧⌘A), as in Trajet and Goblet. Off closes the audio output: Maket makes no sound of its own and spends no processor time on it. conTimbre is not touched: its commands go over OSC as before. Maket starts with audio off, and **a play that needs Maket's own sound turns it on**: a roll with a voice on the synth. A roll with only conTimbre voices leaves it off. Before 3a the output opened as soon as such a roll was opened, and never closed.
- Switching audio off while a roll plays silences the synth's voices; the ePlayer plays on.
- **The inspector and the list can be dragged wider or narrower** by their edge (the edge lights up under the mouse); a double click on the edge gives the first width back. The list is, for now, the one of the Utilities tab; the library's list at 3b uses the same edge.
- **Maket remembers how its window was left**: its place and size, the tab in front, whether the list and the inspector show, and their widths. It is kept in `~/Library/Application Support/Maket/window.json`, beside the settings.
- **Tags when the staves stand close**: where a name with its tag under it no longer fits between the staves, every tag becomes a small one left of the name, with one letter: `c` conTimbre, `s` synth, `–` silent. A click still changes it.
- **The two clocks.** Sound files (from 3c) will run on the sound card's clock; the ePlayer's commands run on the Mac's. With audio on, Maket now measures how far the two run apart. The line under *Audio output* in the preferences shows it after 20 seconds and renews itself: `its clock 12.3 millionths fast against the Mac's (over 4'10")`. One millionth is 0.6 ms in ten minutes. The figure decides how the build surface keeps audio and notes together.

### Testing stage 3a

1. `git pull`, then `./build.sh`: `stage 3a`. `./build.sh tests` ends with `All 219 checks passed.`
2. Start Maket: the button says **Audio off**. Open Doodsbed and play: it stays off. Open `Synth and conTimbre by Maket` and play: it goes on by itself, and the synth sounds (your *Synth timing* of 91 ms still holds).
3. With nothing playing, look at Maket in Activity Monitor with audio on, then press **Audio off** (or ⇧⌘A): what are the two figures?
4. Audio off in the middle of a play: the synth falls silent, the ePlayer plays on. The next play turns audio on again.
5. Leave audio on for five minutes or more (playing or not), then read the line under *Audio output* in the preferences: what does it say about the clock? If you use more than one output (the Mac's own, an interface), the figure for each would help.
6. Drag the inspector's edge and the list's edge (Utilities tab); double click one of them. Hide the list; go to another tab; move and resize the window. Quit, start again: is everything as you left it?
7. The large roll, zoomed out until the staves stand close: small tags left of the names, nothing over anything else? Click one.
8. Push `Measurements/report.md`.

### After the test of 3a (26 Nov)

Joost: all 219 checks passed. Audio off behaves as expected; Maket takes 0.8 % of a processor with audio off and 1 to 2 % idle with audio on; the synth falls silent at once when audio goes off and plays again at the next play; the ePlayer works in every case. The panel edges work and are remembered. The small tags are clear.

**The two clocks on his Mac: the sound card runs 2.8 millionths slow against the Mac's clock**, which is 1.7 ms in ten minutes. That is small enough that a surface with audio and notes stays together over a whole piece without special care, on this output; to be looked at again at 3d, and with another output if he uses one.

He could not read the end of the line under *Audio output*: it was cut off. It now has two lines.

## Using stage 3b

Maket now works in **projects**. A project is a folder; what was a single roll opened from a file becomes a **snippet in the project's library**.

- **The start panel.** Maket opens on it: *New project…*, *Open project…*, *Open a bach roll…*, and under them the projects opened last (a click opens one). The thanks to the makers of bach and to others, the statement that bach is theirs, and Maket's licence come to this panel at a later stage.
- **New project** (File menu, ⇧⌘N) asks for a name and a sample rate (48 kHz, or 96 kHz) and makes the folder in the *Projects* folder of the preferences. **Open project** (⇧⌘O) takes the folder. A project's folder can also be dropped on the window.
- **The library** is the list on the left of the *Library and edition* tab (the list button and its edge work as in the Utilities tab). **Import…** (File > Import bach rolls, ⌘I) brings in bach.roll text files, several at once; they can also be dropped on the window. A file is read and **kept in the project as a copy**; the file itself is never touched, and the snippet does not change when the file changes later.
- Each snippet shows a **miniature**: its notes as lines, across by time, up and down by pitch, darker for louder.
- **A click on a snippet opens it in a tab.** Several can be open at once; each tab has its own zoom, scroll position, playhead, loop, and tags. The cross closes a tab (⌘W), which changes nothing in the library.
- **One thing sounds at a time.** Play starts the snippet in front and stops whichever was playing. A snippet that plays goes on while another tab is in front; its tab shows a small green triangle. To stop it, bring its tab to the front, or just play another.
- **A right click on a snippet**: Open, Rename, *Update from its file* (reads the file it came from again and takes its notes; an open tab follows), Show its file in Finder, Show the snippet's own files in Finder, *Remove from the library* (its files go to the project's `Trash` folder; Maket deletes nothing).
- **The standard pitch belongs to the project** (File > The project's standard pitch); a new project starts with the one of the preferences, which stays in use for a roll opened outside a project. The list's head shows it.
- **Open a bach roll** (⌘O) still opens a single file for a look, outside any project, in a tab of its own.

**How a project is kept.** `project.json` (rate, pitch, the order of the library); in `Snippets`, for every snippet a small `<ID>.json` (its name, where it came from) and `<ID>.roll.txt`, **the notes as bach.roll text, byte for byte what bach would save**. So every note snippet of a project opens in bach.roll or ScAst as it is. This departs from the proposal, which had the notes inside a JSON file of Maket's own: the bach text is proven to come back unchanged, it keeps the library readable from Max, and nothing is lost by it. What bach has no place for goes in the JSON beside it.

Not yet: sounds in the library (3c); editing (step 4); the order of the library by dragging; what was open is not reopened at the next start.

### Testing stage 3b

1. `git pull`, then `./build.sh`: `stage 3b`. `./build.sh tests` ends with `All 227 checks passed.`
2. Start Maket: the start panel. *New project…*, a name, 48 kHz. The empty library appears on the left.
3. *Import…*: choose several of your rolls at once (Doodsbed, Draaikolk, the mixed example, others). Are the miniatures recognisable?
4. Click three of them: three tabs. Zoom and scroll each differently, set a loop in one; go back and forth: does each tab keep its own view?
5. Play one, bring another to the front while it plays (the green triangle stays on the first), look around in it; then press Play there: the first stops, this one plays.
6. Right click: rename one. Change one of the original files in ScAst and save it; the snippet in Maket stays as it was; *Update from its file*: now it follows, also in its open tab. Remove one: it is in the project's `Trash` folder.
7. In Finder, open the project's `Snippets` folder and read one of the `.roll.txt` files into ScAst: is it the roll, unchanged?
8. Quit and start again: the project is in the list of the start panel; a click opens it with everything in it.
9. File > The project's standard pitch: set 440, play, set it back.
10. With audio on for a while, the line under *Audio output* in the preferences: readable to its end now?
11. Push `Measurements/report.md`.

### After the test of 3b (27 Nov), and stage 3b.1

Joost: all 227 checks passed. The name of a new project can be typed straight away; the tabs keep their own view; play starts the snippet in front; the project's standard pitch works; the line under *Audio output* is readable (his MacBook Air's speakers at 96 kHz: 19.3 ms delay, the clock 3.1 millionths slow).

Two things were wrong or wanting, and 3b.1 changes them:

- **Maket crashed when a project was opened by a click in the list of projects opened last** (not through *Open project…*). The cause: opening the project rebuilds that list, and so the button was done away with while its own click was still being handled. The opening now waits until the click has ended. This could not be made to happen on the test machine, where the same mistake went unpunished; the Mac is where it shows.
- **The miniatures were too small.** A miniature now takes the whole width of the list, with the name and the counts on one line under it, so that it is more than twice as wide as before at the same list width, and **grows when the list is dragged wider**. Where the line under it is short of room, the counts give way before the name does.
- A snippet whose voices are muted had an empty miniature (FMmod in his screenshot). Muted notes are now drawn too, paler.

To test 3b.1: `git pull`, `./build.sh` (`stage 3b.1`), `./build.sh tests` (`All 227 checks passed.`). Open a project from the list of the start panel, several times, also right after closing a project (File > Close the project). Drag the list wider and narrower: are the miniatures recognisable now, and at which width do you like them?

## Using stage 3c

Sound files come into the library, beside the rolls.

- **Import…** (⌘I, or dropping files) now takes sound files too: WAV, AIFF, FLAC, Ogg, and on the Mac also MP3, AAC (m4a) and CAF; rolls and sounds can be chosen together. A sound is **copied into the project without loss**: `Sounds/<ID>.flac`, 24 bits, at the project's sample rate. A file of another rate is converted while it is imported (a long one takes a moment; the pointer shows it). One and two channels are kept as they are; of more than two, the first two are taken, and Maket says so. Your file is not touched.
- In the list a sound shows its **waveform** as miniature, and `sound, stereo` or `mono` with its length.
- **A click opens it in a tab**, as a roll: the waveform of each channel over a time ruler. Zoom across with the − and + buttons, ⌘= and ⌘−, a pinch, or ⌘ with the wheel; *Fit* shows all of it. Zoomed far in, the single samples show.
- **Play** (space) plays from the playhead through Maket's audio output, which goes on by itself; **Stop** (space) fades out in a few thousandths of a second. A click in the ruler or the waveform sets the playhead. **A loop**: drag in the ruler with ⌥ held (⌥-click takes it away); *Loop* (L) switches it. After Stop the playhead is back where the play began.
- Only one thing sounds at a time here too: playing a sound stops a roll that plays, and the other way round.
- *Update from its file*, *Rename*, *Remove* (the FLAC goes to the project's `Trash`) work as for rolls.

How the sound is treated: at the project's rate it is played **sample for sample** as it is in the file. Where rates differ (a 44.1 kHz file in a 48 kHz project; a 48 kHz project through your output at 96 kHz), the sound is read between its samples with a long windowed sinc; in the checks, what is not the tone lies 100 dB or more under it, and going down in rate nothing folds back. This reader is written for Maket and is the one the build surface will use; it follows the same method as the one in Projet and Effet but is not a copy of their code.

This is a view for looking and listening. Which part of a sound a block uses, its gain and its fades are set on the build surface (3d), not here.

Known limits: starting one sound while another plays cuts the first off at once (no fade); at the seam of a loop the sound dips for a moment instead of crossing over; a very long import holds the window still while it runs.

### Testing stage 3c

1. `git pull`, then `./build.sh`: `stage 3c`. `./build.sh tests` ends with `All 233 checks passed.`
2. Open your project and import a handful of sound files of different kinds: WAV and AIFF, 44.1, 48 and 96 kHz, mono and stereo, an MP3 if you have one, a short one and one of a minute or two. Does each arrive, and how long does the longest take?
3. The miniatures: recognisable? Open one: the waveform, zoom far in and out, scroll, *Fit*.
4. Play, Stop, click somewhere and play from there, a loop with ⌥-drag. Any click or crackle at a start, a stop, or the loop's seam?
5. **Against Reaper:** the same file in Reaper and in Maket, one after the other: the same level, the same pitch, the same sound? Above all a 44.1 kHz file (converted on import) and any file through your 96 kHz output.
6. Play a roll, then play a sound in another tab: the roll stops. And the other way round.
7. In Finder, the project's `Sounds` folder: drag one of the `.flac` files into Reaper beside its original: the same?
8. *Update from its file* after changing a sound file; *Remove* one.
9. Push `Measurements/report.md`.

### After the test of 3c (28 Nov)

All checks passed on Joost's Mac; a first round of testing found everything working, the comparison with Reaper included. He goes on testing; 3d was started in the meantime.

## Using stage 3d.1

The tab **Build surface** now holds the project's surface: tracks under one another, and on them blocks of sound from the library. Stage 3d comes in two parts; this is the first.

- **Tracks.** *+ Track* (or ⇧⌘T) adds one. On its left: the name (double click to change it), **M** (mute) and **S** (solo), the gain (drag; double click for 0 dB) and the place between left and right (drag; double click for the middle). A right click on that part: rename, move up or down, remove. The track clicked last has an amber strip; that is where *+ Sound* puts its sound.
- **Blocks.** *+ Sound* puts a sound of the library at the playhead. A right click in a track puts one at that spot. A block is one appearance of a sound: the same sound can stand on the surface many times, and the library's copy is never changed.
- **Moving and cutting.** Drag a block to another time or another track. Drag its left or right edge to use less of its sound, or more again; the sound itself stays where it sounds. A right click on a block: duplicate (⌘D), *Use the whole sound again*, remove (also ⌫).
- **Crossing over.** Where two blocks on one track overlap, the earlier fades out while the later fades in, at equal power; two blue curves show it. A block that begins later lies over one that begins earlier. On different tracks nothing fades: they add up.
- **Play.** Space plays from the playhead and stops; a click in the ruler or in an empty part sets the playhead; ⌥-drag in the ruler sets a loop, **L** turns it on and off. Every change is heard at once, also while it plays.
- **Undo.** ⌘Z and ⇧⌘Z, in the new *Edit* menu, for everything on the surface.
- **Kept.** Every change is written at once to `Surfaces/main.json` in the project's folder.
- The inspector shows the selected block: where it starts and ends, which part of its sound it uses.
- A sound taken out of the library leaves its blocks on the surface, hatched and silent.

Not yet (3d.4): a block's own gain and fades with handles, dragging a sound from the library's list onto the surface, snapping. Not yet (3e): note blocks. For now one thing sounds at a time: a play on the surface stops a roll or sound playing in the library, and the other way round.

### Testing stage 3d.1

1. `git pull`, then `./build.sh`: `stage 3d.1`. `./build.sh tests` ends with `All 239 checks passed.`
2. Open your project, go to *Build surface*. Add three or four tracks, put sounds on them (both ways: *+ Sound*, and a right click in a track).
3. Move blocks in time and to other tracks; drag edges in and out. Does it feel direct? Is anything hard to take hold of?
4. Overlap two blocks on one track and listen to the crossing; make the overlap long and short. Then the same two on two tracks.
5. Gain, pan, mute and solo while it plays. Hard left and hard right on headphones.
6. A loop over a busy part; change things while it goes round.
7. Undo a row of changes back to the start, and redo them.
8. Quit Maket, start it again: is the surface as you left it?
9. **Against Reaper or Projet:** build the same small arrangement there (same files, same times; the inspector gives the times to the millisecond). Does it sound the same?
10. Activity Monitor while a busy surface plays: Maket's share of the processor.
11. Push `Measurements/report.md`.

### After the test of 3d.1 (28 Nov), and stage 3d.2

All checks passed on Joost's Mac. Moving, edges, crossings, track controls, changes during a loop, undo and redo, and closing and reopening all worked; a small construction sounded the same in Reaper.

**Found: Maket used far more of the processor while playing than Reaper** (24 to 40 % against 11 % for the same files, whatever the device's rate). His screen capture shows macOS's WindowServer rising along with Maket, and the sound engine by itself measures well under 1 % for 24 tracks: so it is the drawing, not the sound. The cause: on the Mac, all parts of a window that are to be drawn again within one frame are taken together as one rectangle around them. The running time in the bar at the top and the playhead in the view together made nearly the whole page be drawn again 30 times a second. The roll and the sound's view had the same fault in a milder form.

Stage 3d.2:

- **While something plays, only the strip of the playhead is drawn again.** The running time now rides on the playhead as a small green flag (in the build surface, the roll and the sound's view); the bar says `playing`. Drawing a strip no longer works out the parts outside it.
- **A block dragged below the last track makes a new track** when let go, as in Projet: the room under the last track lights up with *New track* while you hold the block there. Near the bottom edge the tracks scroll, so that the room can be reached when the tracks fill the view. One undo takes back the move and the track.
- A new track gets the next number that no track has (no two "Track 10").

### Testing stage 3d.2

1. `git pull`, then `./build.sh`: `stage 3d.2`. `./build.sh tests` ends with `All 239 checks passed.`
2. The surface of your screen capture, the same loop, play: what does Activity Monitor say for Maket now, and for WindowServer? And Reaper beside it?
3. Should it still be high: while it plays, switch to the tab *Utilities* (the sound goes on, nothing of the surface is drawn) and read Maket's figure again. That tells drawing from sound.
4. The time riding on the playhead: easy to read? Also in a roll and in a sound's view.
5. Play the large roll once more: Maket's share against the 22 % of before.
6. Drag a block below the last track; then undo. With so many tracks that they fill the view: hold the block at the bottom edge and move it a little, the tracks scroll.
7. Push `Measurements/report.md`.

### After the test of 3d.2 (28 Nov), and stage 3d.3

All checks passed on Joost's Mac. The time on the playhead reads well; dragging a block down to a new track works.

The processor, six tracks playing: with the build surface in front Maket now takes about 15 % (half of before) and WindowServer about 20 %; with the *Utilities* tab in front, where nothing of the surface is drawn, Maket takes 3 %. The large roll, all voices on the synth: 20 % each for Maket and WindowServer with the roll in front, 8 % and 14 % with *Utilities* in front; conTimbre playback about 10 %.

So the sound costs 3 %, and what is left is still drawing: about 12 % for a strip of the playhead thirty times a second, in the surface and in the roll alike. That is more than Maket's own drawing of such a strip can explain. It looks like a fixed cost per drawing of the way a JUCE window is handed to macOS by default (the window's whole picture is renewed even when a small part changed), which is the very thing JUCE's Metal layer is there to avoid.

Stage 3d.3:

- **Play without a moving playhead** (Joost's wish: he often listens with his eyes closed, and a heavily loaded surface should spend nothing on drawing). *Play ps* (⇧space) now also works on the build surface and in a sound's view: the playhead stays where the play began and nothing is drawn while it sounds. The bar says `playing without a moving playhead, from …`.
- **An experiment: `./build.sh metal`** builds the same Maket drawn through JUCE's Metal layer, beside the normal one (in `build-metal/`; its stage reads `3d.3 Metal`). Nothing else differs. It is not the default, because it changes how the whole app is drawn and could not be tried in the cloud.
- The pages now say that they fill their whole area, so that what lies behind them is not drawn first.

### Testing stage 3d.3

1. `git pull`, then `./build.sh`: `stage 3d.3`. `./build.sh tests` ends with `All 239 checks passed.`
2. Build surface, your six tracks: *Play ps* or ⇧space. The playhead stays; Activity Monitor: Maket and WindowServer? (Expected: as with *Utilities* in front.) The same in a sound's view.
3. Plain play once more, for the figure with the moving playhead in this build.
4. Quit Maket. `./build.sh metal` (the first time it builds everything again, a few minutes). The stage reads `3d.3 Metal`.
5. In the Metal build: the same surface, plain play: Maket and WindowServer? The large roll with the synth: the same two figures?
6. In the Metal build, look around: does text look the same (sharpness, weight)? Scrolling and zooming a roll, resizing the window, dragging the panel edges, the menus and the hints over buttons: anything that flickers, lags, or is drawn wrongly?
7. Quit it; `./build.sh` gives the normal build again. Push `Measurements/report.md`.

### After the test of 3d.3 (28 Nov)

All checks passed on Joost's Mac. With *Play ps* Maket takes 4 % of a processor, in the build surface and in the library alike. **The Metal build made no difference**: the same figures in every case. So the reading given above (a fixed cost of the default way of handing the window to macOS) was not borne out, and what the remaining 12 % or so for a moving playhead goes to is not known.

Decided with Joost: Maket stays on the normal build, and no more time goes into this. *Play ps* is the answer for heavy combinations of rolls and sounds; for single ones about 20 % of one processor core leaves room enough. `./build.sh metal` and its option were taken out again (the folder `build-metal/` on your Mac can be thrown away).

## Using stage 3d.4

The last part of 3d: what a block can do by itself, and two things that make building quicker.

- **The list of sounds.** On the left of the build surface stands the library's list of sounds, each with its small picture. Drag one onto a track: an amber outline shows where it will land, also below the last track for a new track. A double click puts it at the playhead on the track clicked last. The list has the width of the library's list (drag its edge) and is hidden and shown with the same button, top right.
- **A block's gain.** The block under the mouse, and the selected one, show a small tag at the bottom left with the gain. Drag it up and down (a fifth of a dB per pixel; with ⇧ a fiftieth); a double click sets it back to 0 dB. The waveform grows and shrinks with it, and a gain other than 0 dB always stays visible.
- **A block's fades.** Two small squares at the top, where the block begins and ends: drag them inward for a fade in and a fade out. The fades run in a straight line; a pale corner shows what they take away. A double click on a square takes the fade away. Where two blocks cross over on a track, the longer of the two (the crossing, or the block's own fade) counts.
- **Snapping.** While you drag, a block's start and end, a sound from the list, the playhead and the ends of the loop catch on the starts and ends of the other blocks, on the playhead, on the loop and on the start of the surface; a thin line shows where. *Snap* in the bar turns it off and on; holding ⌘ while dragging gives the opposite for that drag.
- The block's menu (right click) has *Gain back to 0 dB* and *Take its fades away*. The inspector shows gain and fades.

### Testing stage 3d.4

1. `git pull`, then `./build.sh`: `stage 3d.4`. `./build.sh tests` ends with `All 239 checks passed.`
2. Drag sounds from the list onto tracks, also below the last track, and double click one. Make the list wider and narrower; hide and show it.
3. Gain: drag a block's tag while it plays in a loop; ⇧ for fine steps; double click. Is a fifth of a dB per pixel a good speed?
4. Fades: a short and a long fade in and out; listen to them; fade a block that also crosses over another.
5. Snapping: put a block exactly against another one, a block's start on the playhead, the playhead on a block's start, a loop exactly around a block. Then with ⌘ held, and with *Snap* off. Is the reach (8 pixels) right, or does it grab too soon or too late?
6. Are the handles easy to take hold of, and do they ever get in the way of moving a block or dragging its edges?
7. Undo through a row of these; quit and reopen: gains and fades as you left them.
8. Against Reaper or Projet: a block with a fade in, a fade out and a gain, the same there (straight-line fades): does it sound the same?
9. Push `Measurements/report.md`.

### After the test of 3d.4 (28 Nov)

All checks passed on Joost's Mac; nothing unexpected in testing. Stage 3d is closed.

## Using stage 3e

Notes come onto the build surface.

- **Blocks of notes.** The list on the left (now *Snippets*) shows the library's notes snippets as well as its sounds. A notes snippet is dragged onto a track like a sound, and becomes a block: a shade of blue, with the roll's small picture in it. It can be moved, put on another track, cut at its edges (it then plays that part of its roll), duplicated and removed, as a block of sound. It has no gain tag and no fades.
- **Linked, not copied.** A block is an appearance of its snippet: all blocks of one snippet play that snippet's roll. When the snippet changes (*Update from its file* in the library), every block of it plays the new notes.
- **How a block of notes plays.** As the roll plays in the library: a voice whose notes name a technique plays on the conTimbre ePlayer, another voice on Maket's synth, a voice without a pitched clef not at all; mute and solo inside the snippet hold (a solo in one snippet does not silence another snippet). A block that begins in the middle of its roll plays the remainder of a note that sounds there; a note still sounding at the block's end ends there.
- **In time with the sound.** Play, stop, loop and *Play ps* drive notes and sound together. The sound starts for the very moment the notes start: the ePlayer's commands are handed over ahead of time as before, and Maket's own sound (blocks of sound and the synth) is delayed by the setting *Synth timing* (Preferences; on Joost's Mac 91 ms), which is the time the ePlayer takes from a command to its sound.
- **The project's voices for the ePlayer** (*File > Voices of the ePlayer…*). On the surface, snippets with different voices sound together, so the place of a voice in its own roll can no longer be its number on the ePlayer. The project now keeps one list of voice names: the voice on the first line plays on the voice that is *named* `voice1` in the ePlayer's orchestra, the one on the second line on `voice2`, and so on. A voice of any snippet plays on the ePlayer voice that its name leads to. The list makes itself: the first roll of the library gives its voices in their order (so that roll keeps the numbers it had), every later roll adds the names of its conTimbre voices that are new. Change the order in the window to match your orchestra; a line without a name is a number that is passed over. The inspector shows for a selected block of notes where each of its voices plays. (Corrected at 3f: an earlier wording spoke of "the order of the voices in the orchestra". The ePlayer goes by the *names* voice1, voice2 …, not by their order.)

To know:

- **In the library a roll still plays by the place of its voices in that roll**, as before; on the surface by the project's list. For the first roll these are the same. Whether the library should follow the list too is a question for Joost.
- A change to a block of notes (moving it, cutting it, muting its track) is heard **from the next play**; the notes of a play are handed to the ePlayer ahead of time. Changes to blocks of sound are still heard at once.
- A track's gain and pan act on its blocks of sound only. Its mute and solo act on notes too (from the next play).
- The sound runs on the sound card's clock, the notes on the Mac's. On Joost's Mac these differ by about 3 millionths: 2 ms after ten minutes. Nothing corrects that yet.

### Testing stage 3e

1. `git pull`, then `./build.sh`: `stage 3e`. `./build.sh tests` ends with `All 242 checks passed.`
2. Open your project. *File > Voices of the ePlayer…*: the list made from your rolls. Put it in the order of the orchestra you load in the ePlayer.
3. Build surface: drag a notes snippet onto a track and play. Does it sound as it does in the library?
4. **Notes against sound.** Take a notes snippet whose first note begins at the very start of the roll and has a clear attack, once on the ePlayer and once on the synth. Put a short, sharp sound (a click) on another track and let its start snap to the start of the notes block. Do click and note sound together? If not: by how much, and which comes first?
5. The same inside a loop that goes round many times: do they stay together?
6. A long surface (five to ten minutes) with a click and a note together near its end: still together?
7. Two different snippets that share a voice name, at the same time: the same instrument for both? A snippet with a voice the list does not have: the bar names it.
8. Cut a block of notes at its start and its end: the notes cut through behave as described?
9. Stop in the middle of long notes: silence at once, on the ePlayer and the synth.
10. *Play ps* with a busy surface; Activity Monitor.
11. Push `Measurements/report.md`.

### After the test of 3e (29 Nov)

All checks passed on Joost's Mac and the tests went as expected. **Decided by Joost: one project, one orchestra.** The ePlayer becomes unstable with many voice names, and loading an orchestra is slow (about two minutes for the eight to ten voices of Doodsbed), so he loads all voices in one orchestra; adding a voice to one orchestra is faster and steadier than changing orchestras.

## How a voice of a roll reaches a voice of the ePlayer

1. **In the roll** a voice has a name (bach's `voicenames`), say `Vlc`, and each of its notes may name a technique in slot 1, say `pizz`.
2. **In the project** the list of voices (*File > Voices of the ePlayer…*) gives every name a number: its line. Say `Vlc` stands on line 3.
3. **Maket sends**, for a note of that voice: `program voice3 pizz` (the word `voice3` as text: the technique is set on the ePlayer voice of that *name*), then `ctnote 3 <note number> <pitch> <velocity> <duration>` (the voice as the number 3, and a number of its own for the note). Everything that follows for that note goes by the note's number alone: `ctdynamic <note number> …`, `ctglissando <note number> …`, `ctnoteoff <note number>`. A `gain` goes to `voice3` like the program.
4. **The ePlayer** plays `ctnote 3 …` on the voice of its orchestra that is *named* `voice3`. It does not count the voices of the orchestra: their order in the file does not matter, their names do (measured at stage 1f.3: a note for number 1 sounded on the voice named `voice1` although another voice stood first). The technique `pizz` must be a program of that name on that orchestra voice.

So the chain is: **name in the roll → line in the project's list → `voiceN` → the orchestra voice of that name → its program of the technique's name.** The names in your rolls never reach the ePlayer; only `voiceN` does. That is why the orchestra `doodsbed by number` has its voices named `voice3` … `voice8`.

Why not send the roll's own names, as ScAst does (`noteon Vlc 57. 110`)? Because that way of the ePlayer addresses a note by its voice and pitch, so two sounding notes of one pitch in one voice cannot be told apart; and the way that gives every note a number (`ctnote`) takes the voice as a number only. It was chosen on 23 Nov for that reason.

Until 3e a roll in the library took N from the place of the voice in that roll. From 3f every roll of a project takes it from the project's list. A roll opened outside any project (*File > Open a bach roll*) still goes by the place of its voices.

## Using stage 3f

- **One project, one orchestra.** A roll of the project now plays in the library on the same ePlayer voices as on the build surface: by the project's list. A voice whose name the list does not have is silent and named in the bar. The choice made with a voice's tag (conTimbre, synth, silent) holds as before.
- **A double click on a block** of the build surface opens its snippet in *Library and edition*. **Escape** there comes back to the build surface (so does ⌘2 at any time).
- The voices window shows the lines as `voice1:`, `voice2:` …, the names the ePlayer's orchestra must carry.
- A marker whose name begins with `cpe` (a command to the ePlayer) is now sent from note blocks on the surface too.
- **Two projects for the closing tests** are written by `./build.sh tests` into `Temp/written by Maket`:
  - **Timing project by Maket**: the roll *Synth and conTimbre by Maket* (a plucked cello and the synth together at 1 to 8 s, held from 10 s) and a sound with a click on each of those moments, both at the start of the surface. Its list of voices puts the cello on `voice1`, as the orchestra of stage 2e has it.
  - **Large surface by Maket**: 25 tracks, ten minutes, over two thousand blocks of six made-up sounds with gains, fades and crossings, and the roll ten times.

### Testing stage 3f

1. `git pull`, then `./build.sh`: `stage 3f`. `./build.sh tests` ends with `All 244 checks passed.`
2. Your own project: play a roll in the library and the same snippet on the build surface: the same instruments? Then a roll whose voices are not the first roll's: does it play on the right voices now?
3. Double click a block of notes and a block of sound; Escape.
4. **Timing, measured.** Open `Temp/written by Maket/Timing project by Maket` (*File > Open project*), load the orchestra of stage 2e in the ePlayer, and record Maket's output and the ePlayer's together, as you did at 2e: play the surface once from the start to 16 s. Then the same with a loop from 0 to 9 s, five rounds. Send the recording: I measure click against pluck against synth.
5. **Speed.** Open `Temp/written by Maket/Large surface by Maket`. How long does it take to open? Zoom, scroll, drag a block, drag a track's gain: does anything lag? Play it (plain and *Play ps*) with Activity Monitor.
6. Push `Measurements/report.md`.

### After the test of 3f (29 Nov): the closing of step 3

All checks passed on Joost's Mac. Rolls play the same in the library as on the surface ("this works well and is very clear"); a double click opens the snippet.

**The timing, measured** from his recording of the timing project (one play from the start, then twelve rounds of a loop of 9.023 s; 104 moments, each with a click in the sound, a plucked cello note on the ePlayer and a synth note):

| | against the click | spread |
| --- | --- | --- |
| The synth's notes (Maket's own, timed by the Mac's clock) | together: within 2 ms (the measure itself is no finer) | 0.15 ms |
| The cello's pluck on the ePlayer: where its attack begins | about 6 ms after the click | |
| The cello's pluck: half-way up its attack | 11 ms after the click | between 9 and 13.5 ms |
| The cello's pluck: its first peak | 18 ms after the click | |

- The pluck's times move within a window of 2.6 ms, in a sawtooth from note to note: that is the ePlayer starting notes on its blocks of 128 samples. Maket cannot make that finer.
- With *Synth timing* at 91 ms the click therefore comes just before the pluck's attack rather than in its middle. That is close to what the ear takes as together for sounds with different attacks. A few ms more (97 to 100) would put the click further into the attack; that is a matter of ear, and Joost's to set.
- **The loop holds:** every round is 9.02325 s long, to the sample, and the pluck stands in the same place against the click in round 12 as in round 1. Sound and notes go round a loop of the same length.
- **The two clocks:** over the 108 s of the loop the synth's notes moved 0.3 ms against the clicks: 3 millionths, the same figure as measured at 3a between the sound card's clock and the Mac's. So a surface of ten minutes ends 2 ms apart. Left as it is.

**Speed, the large surface** (25 tracks, 2188 blocks): with *Play ps* about 8 % of a core, with a moving playhead about 40 %. As with the six tracks at 3d: the sound is cheap, the redraw of the playhead's strip is not. Part of that was Maket's own doing: every redraw sorted all blocks and worked out all crossings anew. **Stage 3f.1** keeps these from one change of the surface to the next. What remains is the cost of drawing itself, which was looked into at 3d.3 and left; *Play ps* is the way for heavy surfaces.

Step 3 is closed with this. Still open, noted for later: changes to note blocks heard while playing; a track's gain for notes; typing values in the inspector; several blocks selected at once; looping of a fragment of sound; the start window's credits, the statement on bach and the licence (Joost's wording to come).

## Step 4: what was agreed (29 and 30 Nov)

Step 4 makes a roll editable. Joost uses Maket next to bach.roll in Max every day, so the gestures stay bach's wherever nothing speaks against it. He went through all of bach.roll's commands, row by row (35 of the mouse, 60 of the keyboard, 26 of the slot windows, 38 entries of the popup menus) and marked each "keep", "not needed" or how it should differ; that list, with his remarks, is the Claude doc "Maket — step 4: bach.roll's mouse and keyboard commands". The rows are named M1 to M35, K1 to K60, S1 to S26 and P1 to P38; the keys page of Maket and the checklists name them the same way.

Where Maket differs from bach, by his decision:

- **The playhead and the loop live in the ruler only.** bach's ⌥-click and ⌥-drag for the playhead and ⌃-drag for the loop are not taken over. The loop is marked with ⌥-drag in the ruler; its ends, and the bar under it, are dragged there.
- **⇧Space stays *Play ps*** (in bach: pause). The selection plays on ⌥⇧Space and with the button *Play sel*; V lets it sound at once, as in bach.
- **L turns the loop on and off**, in the place of bach's ⌘L and ⇧⌘L with nothing selected.
- **⌘I gives the keys to the inspector**; Import moved to ⇧⌘I.
- **The menus of the right button open on a real right click only** (two fingers on the trackpad). A ⌃-click stays free for bach's ⌃ gestures.
- **A double click on empty paper adds a chord** (stage 4b). bach's ⌘-click on empty paper does not add one any more: since 1 Dec it lets the selection sound at once (stage 4c.1). ⌘-click on a notehead deletes the note, as in bach.
- **The selection sounds at once on ⌥V** (1 Dec; in bach: V). The letters without an added key stay free for the hot keys of the slots.
- **⌥E goes through the spellings of a pitch** (stage 4c.1): C sharp, D flat, and back. bach has only the menu "Enharmonicity".
- **Linear editing will start with ⇧N** (stage 4c), beside bach's ⌃-click on a staff.
- **Number slots are not built**: Joost uses llll slots for numbers. A roll that holds one will show it as text.
- **Every key and every added key of a mouse gesture can be changed** under Utilities > Keys and mouse. What a gesture is made on (a note, the paper, the ruler) stays fixed.

Each sub-stage ends with a checklist that Joost signs off row by row: the Claude doc "Maket — step 4: sign-off checklists".

## Using stage 4a

Open a note snippet of a project, or a single bach roll with ⌘O.

**Selecting.** A click on a notehead or on its duration line selects the note; it is drawn in bach's selection colour. A click on a stem selects the whole chord. ⇧ with the click adds the note or takes it out. A drag that starts on empty paper draws a rectangle and selects the notes whose heads lie in it; with ⇧ they are added to what was selected. A click on empty paper selects nothing. ⌘A selects everything. As in bach, a chord whose notes are all selected counts as the chord: a chord of one note is always "the chord".

**From element to element.** ⌘→ and ⌘← go to the chord after and before, ⌘↑ and ⌘↓ through the notes of a chord and on to the chord nearest in time of the voice above or below. With nothing selected ⌘→ and ⌘← scroll by half a page.

**Lock, mute, solo.** ⌘L, ⌘U and ⌘J put every selected item into its other state, as in bach: a single note of a chord gets the mark itself, a whole chord gets it as a chord. Locked is drawn red, muted blue, solo yellow-green, as in bach.roll (a selected note shows the selection colour until something else is selected).

**The right button** (two fingers on the trackpad) on a note opens bach's menu with the entries that are built: Open Inspector, Lock and Unlock, Mute and Unmute, Solo and Unsolo, No Solos, No Mutes, Dump Selection. On empty paper: No Solos, No Mutes, Select All Items Till Here, Select All Items From Here. The other entries of bach's menus arrive with their stages.

**The inspector** shows what is selected. For one note: onset, pitch, duration, velocity, its marks, what else it holds (a glide, slots) and its voice. A value in a box can be typed: click it, type, Return. A pitch is typed in cents (6000 is middle C) or as a note name as bach writes them (C5 is middle C; C#5, Eb4). With several notes selected a typed duration or velocity goes to all of them. ⌘I gives the inspector the keys (its heading then says "has the keys"): → and ← go to the next and the previous chord, ↑ and ↓ through the notes, Return into a chord's lowest note, Esc out to the chord and then to the voice, and from the voice the keys go back to the roll. Tab opens the next value for typing.

**Undo.** ⌘Z takes back the last change and ⇧⌘Z does it again; the Edit menu names the change. The selection comes back with the roll. 200 steps are kept, fewer for a roll of more than 2000 notes (each step keeps the whole roll), never fewer than 20.

**Kept and exported.** A snippet's notes are written to its file in the project a moment after every change, as the text bach.roll itself saves: there is no Save command. The library's small picture follows, and a block of that snippet on the build surface plays the new notes from its next play on. File > Export as a bach roll (⇧⌘E) writes the roll in front to a file of your choice. "Update from its file" in the library's menu asks first when the snippet was changed in Maket, since it puts the file's notes over them. A roll opened with ⌘O is not part of a project: its changes are in Maket only until it is exported; its tab says "changed, not exported", and closing the tab or quitting asks first.

**Playing the selection.** *Play sel* and ⌥⇧Space play the selected notes only, in time, from the first of them, with the playhead following. V lets them sound at once, all together. A change made while the roll plays is heard from the next play on.

**Zoom and scroll.** ⌥⌘-drag marks a stretch of time that then fills the width; with ⇧ as well the zoom shrinks by the same ratio. ⌃⌥-drag moves the paper with a dragging hand; with ⇧⌘ as well, at a quarter of the speed.

**The loop.** ⌥-drag in the ruler marks it, ⌥-click takes it away, L turns it on and off. New: drag one of its ends, or the dark bar under it at the foot of the ruler, to move it; the loop stays on or off as it was. A click there without a drag sets the playhead, as anywhere in the ruler. The same in the ruler of a sound and of the build surface.

**Keys and mouse.** Utilities > Keys and mouse lists every key command and every mouse gesture with the key it has. To change a key: click it, press the new key. A second click instead leaves the command without a key. To change a mouse gesture: hold the added keys you want and click its keys. A key that another command has, which could be meant at the same moment, is refused, and the row says who has it; the same key may serve in the roll and on the build surface. *Default* puts one row back, *All back to the defaults* all of them. Changes are kept in `~/Library/Application Support/Maket/keys.json`, which holds only what differs from the defaults. The menus and the tooltips name the keys as they stand.

Not yet at 4a, and when: adding, deleting and dragging notes (4b); the arrow keys on notes and linear editing (4c); copy and paste (4d); breakpoints and slots (4e); selecting markers, and changing a voice's name, clef and channel (4f).

### Testing stage 4a

1. `./build.sh tests` should end with "All 255 checks passed"; please push the report. Section 16 of the report is new: the keys table, selecting, marking as bach does, typed values, the steps from element to element, undo, and a change through the file with `mixed_roll_example_01h`.
2. Then the checklist of stage 4a in the Claude doc "Maket — step 4: sign-off checklists": one row per double-check, with a cell for your verdict.

Three things I could not try on the test machine here, which has no Mac keyboard and no menu bar; they are rows of the checklist:

- On the page Keys and mouse, while a row waits for its new key, a key that a menu command has (⌘W, say) must be taken as the new key (and refused, since it is taken), not carried out by the menu.
- ⌘Q with a changed roll from outside a project should ask before quitting.
- ⌃⌥-drag for the dragging hand (here the control key counts as the command key, so I tried it with other added keys).

### After the test of 4a (1 Dec)

Joost went through the checklist: every row OK, no bugs. Two remarks. The pitch in the inspector should read shorter, "F5 -1/8" and "D3 +1/4" in the place of "F5 eighth flat": done at 4b. And his reservation about the loop keys is lifted: nothing is needed in the roll for the loop, the ruler is enough.

## Using stage 4b

Everything here is bach.roll's, row by row from the list of commands (M1 to M6, M13, K1, P2, P23), with the added keys as in bach. All of them can be changed under Utilities > Keys and mouse.

**Adding and deleting.** (Changed at stage 4c.1: ⌘-click on empty paper no longer adds a chord, it lets the selection sound; the double click adds.) ⌘-click on empty paper adds a chord of one note at the clicked time and pitch, in the voice whose room was clicked; a double click on empty paper does the same. The note is a tenth of what the paper shows long, as in bach, at velocity 100. ⌘-click on a notehead deletes that note. ⌫ deletes what is selected; so does "Delete Selection" in the menu of the right button.

**Dragging notes.** Drag a notehead or a duration line: left and right move the chord's onset, up and down the pitch. Everything selected moves along, by the same time and the same interval. A chord moves as a whole in time, also when one of its notes is dragged. Nothing goes before time 0. A note dragged out of the room of its voice into that of another goes over to that voice at the same height, as in bach.

- ⇧ while dragging: only the direction the drag began in.
- ⇧⌘ while dragging: fine steps (the mouse counts for a twenty-fifth), and notes stay in their voice.
- ⇧⌃ while dragging left or right: trim. The start moves, the end stays, and the points of a glide keep their times.
- ⌥-drag: the selected notes are copied into new chords, and the copies are dragged. ⌥⇧-drag up or down: the copies go into the same chords.
- ⌃-drag up or down on a notehead: velocity, one step per pixel at 100 % of vertical zoom.

One thing is Maket's own: a direction only starts to follow the mouse once it has gone 4 pixels that way, so that a drag sideways does not change the pitch by the tremble of a hand. In bach both follow from the first pixel.

**Snap pitch to the grid when editing** (Edit menu, on when Maket starts, as bach's `snappitch`): dragged and added notes land on the pitch grid chosen above the roll (semitones, quarter tones, eighth tones). Off, a pitch follows the mouse freely. Until the View settings of stage 4c this switch is kept only while Maket runs.

**The tail.** Drag the end of a duration line: left and right change the duration, up and down the pitch the note glides to. A glide's shape stretches with the note. With ⇧⌃ the end is trimmed: a glide's points keep their times, and those the note no longer reaches go. Everything selected changes along.

**The dilation rectangle.** Drag a selection rectangle and press ⌘ before letting go: the rectangle stays, with eight handles. The handles on its left and right edges spread the selected notes out in time or draw them together, from the opposite edge; durations follow. Those on its top and bottom edges do the same to the pitches; the corners do both. A drag inside it moves the selection. A click outside it takes it away.

**Slice Note.** The right button on a duration line: "Slice Note" cuts the note in two at the clicked time. A glide is cut where it stands at that moment.

What is locked is left alone by all of these. Each drag is one step for undo.

Not yet: a drag does not scroll the paper when the mouse leaves it; "Slice Note" gives the slots of the note to both halves as they are (cutting a function slot in two comes with the slots, stage 4e); a note's tail cannot be selected by itself (4e).

### Testing stage 4b

1. `./build.sh tests` should end with "All 263 checks passed"; please push the report. Section 17 is new: the way from a height on the paper to a pitch and a voice, and what adding, deleting, moving, trimming, copying, dilating and slicing do to a roll.
2. Then the checklist of stage 4b in the Claude doc "Maket — step 4: sign-off checklists".

On the test machine here the control key is the command key, so I tried ⌃-drag (velocity) and ⇧⌃ (trim) with other added keys set in the keys file; they are rows of the checklist.

### After the test of 4b (1 Dec)

All checks passed and every new command worked. What Joost found and asked for, all taken into stage 4c.1:

- A note dragged to the edge of the paper went out of sight, since the paper did not scroll along (his screen capture). Now it does.
- The whole of `Large roll by Maket` (74,000 notes) follows a drag slowly; with half its voices it is smooth. Not a problem for his work, but noted: every move of a drag still works out the notation of the whole roll anew.
- V is to stay free as a hot key for a slot: the selection sounds on ⌥V.
- He adds chords with the double click only. ⌘-click on empty paper is free for something else: it lets the selection sound.

And from his verdicts in the checklist of 4b:

- A new note of a tenth of what the paper shows is long; a twentieth reads better, or a length of his own (he would often take 500 ms). Both are in 4c.1: a twentieth, and a preference.
- During a trim (⇧⌃) bach's mouse pointer becomes a bracket, [ on a note and ] on its tail. Maket's does so now.
- While velocities are dragged, the inspector should show the separate values. It lists them now, with the change of the drag.
- The 4 pixels a direction needs before it follows the mouse: "Maket's way, nice little feature". Kept.
- The dilation rectangle compared with bach.roll: "seems 1:1 similar so far".

## Using stage 4c.1

Stage 4c is cut in two. This first part holds the keys on the notes that are selected; the second (4c.2) will hold the time grid, entry note by note and the View settings.

**The paper scrolls along with a drag.** Hold a dragged note, a tail, the dilation rectangle or a selection rectangle at an edge of the paper, or past it: the paper scrolls that way, faster the further out the mouse is, and what you drag waits at the edge, in sight. The same in the ruler, for the playhead and the loop. bach does this by putting the mouse pointer back at the edge; Maket leaves the pointer alone.

**The arrows on the selection**, as bach has them (menu Notes):

- → and ←: the selected chords start later or earlier, by 20 ms at a zoom across of 100 % and more when zoomed out (at 22 %: 91 ms). With ⇧: five times as far. Nothing goes before time 0.
- ⌥→ and ⌥←: the selected notes get longer or shorter; a glide stretches with its note. With ⇧: five times as far.
- ⌃⌥→ and ⌃⌥←: the same, but the points of a glide keep their places in time (trim). With ⇧: five times as far.
- ↑ and ↓: up or down by a step of the pitch grid chosen above the roll (a semitone, a quarter tone, an eighth tone). The notes stay in their voice.
- ⇧↑ and ⇧↓: by an octave. A note keeps the spelling it has: a D flat stays a D flat.
- ⌃⇧↑ and ⌃⇧↓: by an octave, and a note that lands in the room of another voice goes over to it. (bach's list of commands says that these keys keep the notes in their voice; its source does the opposite, and Maket follows the source. Please say which you know from bach.)
- ⌃A to ⌃G: every selected note becomes the natural note of that letter nearest to where it is.

When the grid of time comes (4c.2), → and ← will step by it where it is shown, as in bach.

A key held down, or pressed again within two thirds of a second, is one step for undo: ⌘Z takes the whole run back. In bach every press is a step of its own.

A note that was in sight and is moved out of it by the keys is followed by the paper.

**The spelling of a pitch.**

- ⌥E: every selected note goes to its next spelling, and from the last back to the first: C sharp, D flat, C sharp. The pitch does not change. This is Maket's own key (Joost's wish of 30 Nov).
- The right button on a note: "Enharmonicity" lists the spellings of that note, with a tick at the one it has.
- "Retranscribe Pitches" (the same menu, and the menu Notes): the automatic spelling again.
- "Snap Pitch To Grid": the selected notes go onto the pitch grid.

Maket offers the spellings it can draw with one sign: the neighbouring natural notes within a semitone. So C sharp or D flat, E flat or D sharp, E an eighth tone high or F three eighths low, C or B sharp; a D, G or A has one spelling only. bach's menu also offers spellings with a double sharp, a double flat or a larger microtonal sign; Maket does not draw those signs. A spelling other than the automatic one is written to the file as a pitch name of bach's (`Db4`, `Fdv5`), which bach.roll reads as that spelling.

**The selection sounds at once** on ⌥V, and with ⌘-click on empty paper (the selection stays as it is). ⌘-click on a notehead still deletes that note.

**The length of a new note.** A note added with a double click is a twentieth of what the paper shows long (before: a tenth, as in bach). Utilities > Preferences > Editing a roll > "Length of a new note (ms)" sets a length of your own, such as 500; emptied again ("not set"), it is the twentieth.

**The pointer of a trim.** With ⇧⌃ held over a note the mouse pointer is a bracket: [ on the head or the duration line (the start is trimmed), ] on the tail (the end is trimmed), as in bach; also while you drag.

**Velocities in the inspector.** With several notes selected the inspector lists each note's velocity under the velocity field, in the order of the roll, and while you drag velocities (⌃-drag) it says by how much: "65, 72, 40   (this drag: +5)".

**The switch "Snap pitch to the grid when editing"** moved from the menu Edit to the menu Notes.

All of these keys are on the page Utilities > Keys and mouse, under "Roll: notes with the keys".

Not yet: the time grid and its snapping, entry note by note (⇧N), the digit row, the View settings (4c.2); the arrows on selected tails and on a glide's points (4e).

### Testing stage 4c.1

1. `./build.sh tests` should end with "All 271 checks passed"; please push the report. Section 18 is new: how far an arrow moves, the steps of the pitch grid and the octaves, ⌃A to ⌃G, the spellings of a pitch and their names, and a run of one key as one step for undo.
2. Then the checklist of stage 4c.1 in the Claude doc "Maket — step 4: sign-off checklists".

On the test machine here the control key is the command key: the keys with ⌃ (trim with the arrows, the octave into another voice, ⌃A to ⌃G) were tried with other keys set in the keys file, or as plain letters.

### After the test of 4c.1 (1 Dec)

All checks passed. What Joost found, and what was done about it in 4c.2:

- **⌃⌥→ and ⌃⌥← did the same as ⌥→ and ⌥←; an arrow held down gave the alert sound.** Neither happens on the test machine here, which has no menu bar. On the Mac the items of the menu Notes carried their keys as the menu bar's own, and the menu bar is known to match a key with the control key loosely (it took the item of ⌥→) and it stood between a held key and Maket. These items no longer hand their key to the menu bar: Maket takes the key presses itself, matches them exactly and takes every repeat, and the item's name ends in its key. This is the likely cause, not a proven one; hence the key log below.
- **The bracket pointer of a trim never showed.** Its point was given in the pixels it is drawn in, twice the size it is shown at, and so lay on the image's edge; the Mac then showed nothing. Found by reading the pointer's image on the test machine. Fixed.
- **Spellings with a double sharp, a double flat or a larger microtonal sign**, for scores that players read: offered now, as in bach's menu.
- With nothing selected the keys on notes gave the alert sound; they now say "Nothing is selected." in the roll's bar.

## Using stage 4c.2

**The keys on the Mac.** The items of the menu Notes show their key behind their name ("Later      →") instead of at the right edge. Nothing else changes in their use.

**The key log.** Utilities > Keys and mouse > "Copy the key log" puts on the clipboard the last 200 key presses Maket got and the commands that ran, each with the way it came: "by its key, taken by Maket" or "from the menu bar". When a key does something else than its row on that page says: press it, copy the log, paste it where you report it.

**The spellings of a pitch** are bach's three now: the automatic one, then the natural note below and the one above with the sign that leads to the pitch, the smaller sign first. ⌥E on a C sharp: D flat, B double sharp, C sharp again. A D: C double sharp, E double flat. The new signs: the sharp and the flat with an arrow (five eighths), the sharp with three strokes and the two flats back to back (three quarters), those with an arrow (seven eighths), the double sharp and the double flat. A neighbour that would need more than a whole tone is left out.

**View settings** is a button in a roll's bar. Its menu holds, for all rolls and kept between runs (they are also in Utilities > Preferences > Editing a roll, where any value can be typed):

- *Snap when editing*: pitch to the pitch grid (as before; the switch of the menu Notes is the same one); onsets to the time grid; ends to the time grid.
- *Time grid*: the lines of the paper follow the zoom, as the ruler does (as before), or have a fixed size: a period in ms divided in parts (bach's gridperiodms and numgridsubdivisions; 1000 ms in 10 parts). Parts that would lie closer than five pixels are left out.
- *Entry note by note*: its time step (100 ms); whether it goes by the time grid when that has a fixed size; whether the cursor goes on to the end of a note just entered; whether a chord sounds when it is entered.
- *Show*: stems, duration lines.

**Snapping to the time grid** goes by the lines you see. With "onsets" on, a chord you drag or add starts on a line, and → and ← move it from line to line (with ⇧: from main line to main line). With "ends" on, the same for the end of a note, with the tail and with ⌥→ and ⌥←. While you drag, the notes show at once where they will lie (bach snaps when you let go). Hold ⌃ while dragging to go between the lines, as in bach; a trim (⇧⌃) never snaps.

**Entry note by note** is bach's linear editing.

- Begin: ⇧N (the menu Notes: "Entry note by note"). The cursor comes at the first selected note, or else at the playhead in the first voice. Or ⌃-click on a staff, not on a note: the cursor comes there; inside the mode the same click moves it.
- The cursor is an ochre line through the staves of one voice, with a tick on a line or space: a time, and a natural note.
- → ←: by the time step; with ⇧ four steps. ⌥→ ⌥←: by 1 ms, with ⇧ by 10. ⌘→ ⌘←: to the next or previous chord, or first to the end of a chord whose notes end before the next begins. With a time grid of a fixed size (and the switch on): from line to line, with ⇧ from main line to main line.
- ↑ ↓: the tick a line or space up or down; with ⇧ an octave. ⌘↑ ⌘↓: to the voice above or below.
- A to G: where no chord starts at the cursor, a new note of that letter, the one nearest to the tick, as long as the last digit you pressed (at first 4 steps); where a chord starts there, the note drawn on the tick becomes that letter, or all its notes when none is drawn there.
- 1 to 9 and 0 (ten): where no chord starts at the cursor, a new note on the tick, that many time steps long; where one does, that becomes the duration of its notes. On an azerty keyboard the row & é " ' ( § è ! ç à counts as 1 to 0 without ⇧; the digits themselves and the number pad work too. (bach's code takes only 1 to 8; its list says 1 to 0, and so does Maket.)
- N: one more note in the chord at the cursor, on the tick.
- + and -: the note on the tick (or all) a step of the pitch grid up or down, keeping its letter. ⌃+ and ⌃-: the duration of the chord at the cursor by 1 ms, with ⇧ by 10, with ⌥ doubled or halved; where no chord starts at the cursor, the same for the time step itself.
- ⌫: the chord at the cursor goes. ⇧⌫: only its note on the tick.
- After a note is entered the cursor goes on to its end, and the chord sounds (both can be turned off in the View settings).
- End: Esc, ⇧N again, or any press of the mouse that is not the ⌃-click.

Every step can be undone. Inside the mode the keys are bach's and fixed for now; ⇧N and the ⌃-click are on the page Keys and mouse.

Not yet: the arrows on selected tails and on a glide's points (4e); the font size of slots shown in the background (4e, with the slots).

### Testing stage 4c.2

1. `./build.sh tests` should end with "All 276 checks passed"; please push the report. Section 19 is new: the time grid's snapping, the chord and the note at the cursor, what each key of entry note by note does, the new settings.
2. Then the checklist of stage 4c.2 in the Claude doc "Maket — step 4: sign-off checklists".

The test machine here has no menu bar, so the first point above (the keys through the Mac's menu bar) could not be tried here at all; and its control key is the command key, so ⌃-click was tried with another key.

### After the test of 4c.2 (1 Dec)

Joost signed off every row of 4c.2 but one, and answered the open question.

- **The View settings were not kept after quitting.** Found: the Preferences page writes back, when Maket quits, every field in which a value "is still being typed", and it took a field to be that whenever its text differed from the setting. A setting changed in a roll's View settings menu made the page's field differ, so quitting put the older value back. Now a field only counts as typed in when its text differs from what it last showed, and the page hears of every change made elsewhere and shows it at once (and a roll's paper hears of a change made on the page). The same fault would have undone the "Snap pitch" switch of the menu Edit and the time step changed with ⌃+ and ⌃-.
- **Letters inside entry note by note** (row 31): as bach. A letter that is not A to G or N does nothing there, with or without ⇧ or ⌥ (L no longer sets the loop while you enter notes); keys with ⌘ work as always, and so does the key that ends the mode.
- **For the manual, when it is written** (row 13): to drag a note between the lines of the time grid, begin the drag first and then hold ⌃; ⌃ held before the press is the drag of the velocity.
- The run of one held arrow is one step for ⌘Z (row 3): signed off.

## Using stage 4d.1

Everything here is as bach.roll does it, unless said. The keys can be changed on Utilities > Keys and mouse, under "Roll: copy, paste, align".

**Copy and cut.** ⌘C copies the selected notes; ⌘X copies and deletes them (what is locked stays). Of a chord only the selected notes are copied. There is one copy for all of Maket: it can be pasted into another snippet, and it stays until you copy again or quit. It is Maket's own, not the Mac's clipboard (as bach's is Max's own).

**Paste.**

- ⌘V: where the mouse is. The first copied chord comes at the mouse's time and the others keep their distances. The copy's first voice that holds something lands in the voice the mouse is over, the others in the voices below it; what would fall below the roll's last voice is left out.
- ⇧⌘V: at the times they were copied from, from the voice the mouse is over down. (bach's list says "at the original position"; its code takes the voice from the mouse, and Maket follows the code.)
- ⌥⌘V: in place of the selection. The selection is deleted and the copy comes at its first onset, from its first voice down.
- The right button on empty paper: "Paste" (at the clicked time, in the clicked voice) and "Paste At Original Position" (the original times and the original voices).
- The pasted notes are new chords of their own, also where a chord already stands at that moment, and they are what is selected afterwards. They go onto the pitch grid and the time grid when those snap switches are on.
- Maket's own: with the mouse not over the paper (when you choose Paste in the menu bar, for instance) ⌘V pastes at the playhead and ⇧⌘V at the original times, both in the voices they were copied from. Over the paper every height belongs to a voice, as in bach: above the first voice is the first voice, below the last one the last.
- In a text field ⌘X, ⌘C and ⌘V are the field's own, as everywhere on the Mac.

**Align in time** (⌘Y; the menu Notes; "Align In Time" under the right button): every chord that has something selected starts when the first of them starts. A chord moves as a whole, also when only one of its notes is selected.

**Distribute evenly in time** (⌘F; "Evenly Distribute In Time"): the chords that have something selected, in the order of their onsets and across voices, start at equal distances between the first and the last. It needs three chords or more.

**Legato** (⌥L, Maket's own key, as you asked; the menu Notes; "Legato" under the right button): every selected note lasts until the next chord of its voice begins. The last chord of a voice stays as it is; a glide keeps its shape. Where two chords of a voice start at the same moment, each lasts until the next one that starts later (bach would give the first of them no length at all).

**Ripple delete** (the menu Edit; "Ripple Delete Selection" under the right button; no key until you give it one): the selection is deleted, and every chord and marker that began at or after the *last selected onset* moves earlier by the distance between the first and the last selected onset. So it closes the stretch between the first and the last chord you selected; one chord alone is simply deleted. This is exactly bach's rule; locked chords stay where they are.

Every one of these is one step for ⌘Z.

Not yet: groups (⌘G), which come as stage 4d.2; copying a duration line or a slot, and ⇧⌘C for all slots of a note (with the slots, 4e); markers in a copy (4f, when markers can be selected).

### Testing stage 4d.1

1. `./build.sh tests` should end with "All 284 checks passed"; please push the report. Section 20 is new (copy, paste, align, distribute, legato, ripple delete); section 19 has one more row (a change of a setting is told to every place that shows it).
2. Then the checklist of stage 4d.1 in the Claude doc "Maket — step 4: sign-off checklists".

For stage 4d.2 I would like one thing from you: a small roll saved from bach.roll as text **with two groups in it** (three or four chords grouped with ⌘G, and two others grouped), pushed to `Temp`. None of the rolls in the repository has a group, and Maket must write groups exactly as bach does.

The test machine here has no menu bar: the items of the menus Edit and Notes, and ⌘C, ⌘X and ⌘V in a text field while these menu items exist, could not be tried here.

### After the test of 4d.1 (1 Dec)

Joost signed off all 29 rows (⇧⌘V with the voice from the mouse, ripple delete of one chord and ⌥L for Legato included), pushed a roll with 21 groups (`Temp/Roll editing 4d/roll with groups.txt`) and asked for a variation on Align in time that also merges the chords into one. Both are stage 4d.2.

## Using stage 4d.2

**Groups** (bach's ⌘G, row K13). The key can be changed on Utilities > Keys and mouse, under "Roll: copy, paste, align".

- Select two chords or more and press ⌘G: they are a group. With chords selected that are all in one and the same group, ⌘G dissolves that group (it is enough to have one of its chords selected). Chords that were in other groups leave those for the new one. The same is under the right button on a note ("Group" or "Ungroup", Maket's own entry) and in the menu Notes.
- A click on a note of a grouped chord selects the whole group, across voices; so does a selection rectangle that touches one of its chords, and ⇧-click adds or takes away the whole group. So a drag, the arrows, copy, delete and the rest work on the group as one.
- To change one chord of a group by itself: click it a second time. When nothing but that group (or part of it) is selected, a click on one of its notes selects that note alone. A click on another chord of the group selects the whole group again.
- **Shown as beams**, bach's default ("Show Groups: Beams"): the stems of a group's chords all point one way and end on one level beam. Within one voice the direction is that of a chord of all the group's notes; a group across voices has its beam above. Grouped chords keep their stems when "Stems" is switched off. View settings > Show > "Groups as beams" hides the beams (the groups still work).
- Groups are read from bach's files and written back as bach writes them, so a roll goes to bach.roll and back with its groups. Your roll with 21 groups is written back byte for byte (a check in the test report).
- A copy, a pasted chord and a chord made by slicing are in no group, as in bach. A group that is left with one chord is no group any more.

**Align in time and merge into one chord** (⌥⌘Y, as you proposed; the menu Notes; under the right button on a note). Maket's own. The chords that have something selected start when the first of them starts, as with ⌘Y, and those of the same voice then become one chord, with all their notes from low to high. Every note keeps its own length, velocity, glide and slots. Chords of different voices cannot be one chord: they are aligned and stay apart. Two chords that already start together are merged too. What is locked stays out. One step for ⌘Z.

Not yet: bach's other ways of showing groups (lines, colours); say if you use them.

### Testing stage 4d.2

1. `./build.sh tests` should end with "All 289 checks passed"; please push the report. Section 21 is new (groups; align and merge); one of its rows reads your roll with groups and writes it back.
2. Then the checklist of stage 4d.2 in the Claude doc "Maket — step 4: sign-off checklists".

How bach.roll draws the beams could not be compared here: there is no picture of your roll in bach in the repository. The checklist asks you to put the two side by side.

### After the test of 4d.2 (2 Dec)

Every row of the checklist was signed off. Groups stay shown as beams only (bach's other ways of showing them are not built). When "align in time and merge" brings two notes of the same pitch into one chord, both stay.

## Using stage 4e.1

Stage 4e.1 is the ground under the slots: where they are defined, and which engine reads them. Nothing in a note's slots can be edited yet (that starts with 4e.3); what is new is everything around them.

**One slot table per project.** A roll file has one slot table for all its voices; that is bach's rule and Maket keeps it, so every snippet still opens in bach and ScAst. The project has one table of 30 slots, shown under **Utilities > Slots**:

| Slots | Kind | Key | conTimbre | synth | soundfont | VSTi/MIDI |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | text | T | program | sound | program | CCs, preset |
| 2 | curve 0 to 1 | M | ctdynamic | amplitude | amplitude | CC1 |
| 3 | curve 0 to 1 | V | gain (played as -20 to +20 dB) | waveshape | volume | CC11 |
| 4 | message (llll) | O | messages | filter type | | |
| 5, 6 | curve 0 to 1 | P, I | | cutoff, resonance | | lanes |
| 7 to 19 | curve 0 to 1 | W X C B N Y U J K for 7 to 15 | | | | lanes |
| 20 to 24 | dynamics, lyrics, articulations, notehead, annotation | D L R H A | for every engine | | | |
| 25 to 30 | curve 0 to 1 | | | | | lanes |

In the file the slots have neutral names (sound, level, depth, message, lane 5 ...), because one name has to serve every engine. The keys are listed for later: they open a slot from stage 4e.3 on, and L stays the loop's key until then.

**An engine for every voice.** Under each voice's name stands its engine: conTimbre, synth, soundfont, VSTi/MIDI, open or silent. A click on it opens a menu to choose another. The engine is kept with the snippet, in the project (in the snippet's `.json` beside its roll), not in the roll file; in the roll file the voice gets a MIDI channel that stands for the engine (1 conTimbre, 2 VSTi/MIDI, 5 synth, 6 soundfont, 7 open, 4 silent). Inside Maket the channel decides nothing; it only says what a voice is when a roll leaves Maket or comes in. Only conTimbre and the synth sound today: a voice on the soundfont player (stage 4g), on VSTi/MIDI (step 8) or on the open type is kept and shown, and silent. Until 4e.1 a click on the engine went round conTimbre, synth and silent, and the choice was forgotten when the roll was closed.

When the voice's notes hold slots of the engine it leaves, Maket asks: **Empty them** (the voice starts clean on the new engine; slot 2 and the slots 20 to 24 stay), or **Keep them** (nothing is taken away, for instance to hear a conTimbre voice on the synth for a while). Going to "silent" never empties anything. One undo brings back the engine and the slots together. The same rule holds for a note that is dragged or pasted into a voice of another engine: it keeps slot 2 and 20 to 24 and loses the rest, in the same undo step.

A snippet imported from a bach roll starts as before: Maket guesses the engines from the notes. **Notes > Engines From The MIDI Channels** (also in the engine's menu) puts every voice on the engine of its channel instead (1 conTimbre; 2 VSTi/MIDI; 3 and 5 synth; 6 soundfont; 4 silent; 7 and 8 open); it empties nothing.

**New snippet** (File > New Snippet, ⌘N, or the button "New…" above the library): a name, a type (the engine every voice starts on) and the voices, one on every line as `name, clef` (G when the clef is left out). The snippet is empty, has the project's slot table and opens at once. Notes are written into it as in any roll.

**Apply the project's slot table** (Notes menu, and the engine's menu): an imported roll keeps its own table, and plays as before, because Maket reads the range of slots 2 and 3 from the roll's own table. This command first lists, for every slot that holds something, whether it is kept, kept and brought to 0 to 1, or lost because the project's table has another kind of slot on that number; nothing happens until you confirm, and one undo brings the roll back.

**Slots for the open type** (Utilities > Slots, below the table): a name, a kind (text, message, curve) and a free number. An added slot takes the place of one of the lanes 7 to 19 and 25 to 30; it can be taken out again. A roll file has 30 slots and no more.

There is no slot window yet to look into a note with. Until then the inspector tells which slots a selected note holds ("Also holds: slots 1, 2, 22"), and a selected voice's engine.

### After the build of 4e.1 (3 Dec): the MIDI channels

Agreed the same afternoon: Maket needs its five engines only (conTimbre, synth, soundfont, VSTi/MIDI, and one open type that sends OSC out), and a roll made in Maket does not have to play in ScAst. The channel of a voice is a code for its engine in the file, nothing more. Reading: 1 conTimbre; 2 VSTi/MIDI; 3 and 5 the synth; 6 the soundfont player (in the first push of 4e.1 channel 6 went to VSTi/MIDI, and a soundfont voice had no channel of its own); 4 silent; 7 and 8 the open type. An import and export wizard, as the last part of 4e, will let these be set per roll.

### Testing stage 4e.1

1. `./build.sh tests` should end with "All 299 checks passed"; please push the report. Section 22 is new (slots and engines).
2. Then the checklist of stage 4e.1 in the Claude doc "Maket — step 4: sign-off checklists".

Tried on the virtual screen here: the "New…" window and the snippet it makes, the engine menu, the question "Empty them / Keep them", undo of an engine change, "Engines From The MIDI Channels" and "Apply The Project's Slot Table" on the mixed roll of ScAst, the page Utilities > Slots with a slot added and taken out. Not tried here: ⌘N and the menu items (there is no menu bar on the test machine), and anything that sounds.

### After the test of 4e.1 (6 Dec)

Every row of the checklist was signed off. One change asked for: on a VSTi/MIDI voice slot 2 (key M) is **CC1** and slot 3 (key V) is **CC11**; the table above has it so. The MIDI channels as settled on 3 Dec (see above) are in this push too: channel 6 reads as the soundfont player, and a voice put on the soundfont player gets channel 6.

## Using stage 4e.2

Stage 4e.2 is about the duration line of a note: its glide points (bach's pitch breakpoints) and its tail. All of it follows bach.roll; the added keys can be changed under Utilities > Keys and mouse ("Mouse: the roll").

- **Add a point:** ⌥-click on a duration line. The point lies on the line where you clicked, so the glide keeps its shape; keep the mouse down and drag on, and the point follows at once (one step to undo).
- **Delete a point:** ⌘-click on it, or select it and press ⌫.
- **Select:** a click on a point, or on the tail of a note that is not selected, selects that point or tail by itself; it turns the colour of the selection, and the inspector shows it. ⇧-click adds another point or tail, or takes it out again. Points and notes are never selected together.
- **Drag** the selected points: left and right in time (a point stays between its neighbours), up and down in pitch (onto the pitch grid when "snap pitch" is on, as a tail already did). ⇧ keeps to one direction, ⇧⌘ gives fine steps. A selected tail dragged left or right changes the duration of its note, with ⌃⇧ it trims.
- **Arrows** on selected points: ↑ and ↓ change the pitch by a step of the tone division, ⇧↑ and ⇧↓ by an octave. With tails only selected, ← and → (and ⌥← ⌥→) change the durations, as in bach; the trim keys trim.
- **⌫** on a selected tail brings it back to the pitch of its note (the glide to the tail goes; the other points stay).
- **Bend a segment:** ⌃-drag on a duration line, up or down. The segment under the mouse bends the way the hand goes; the whole way from one extreme to the other is 120 pixels at 100 % of vertical zoom, as in bach. A straight line without points has nothing to bend.
- **Esc** with points selected makes the segments that lead to them straight again. (Esc is also "Back to the build surface"; with points selected the roll's meaning wins, as agreed for K41.)
- **The inspector** on one point: its time after the start of its note, its pitch from the note in cents, the slope of the line to it; all three can be typed. On a tail: the duration of its note, the pitch it glides to, the slope.
- **Copy Duration Line / Paste Duration Line** (right button on a note or its line, under Copy and Paste): the selected notes get the copied line at the same places along their own duration, which stays. A straight line pasted takes a glide away.

Two things are different from before this stage. ⌥-drag copies notes when it starts on a **notehead or a stem**; on a duration line ⌥ now adds a point, as in bach. And a click on the tail of a note that is not selected selects the tail, not the note; the tail of a selected note still changes the durations of everything selected, as it did.

### Testing stage 4e.2

1. `./build.sh tests` should end with "All 309 checks passed"; please push the report. Section 23 is new (glide points and tails).
2. Then the checklist of stage 4e.2 in the Claude doc "Maket — step 4: sign-off checklists".

Tried on the virtual screen here: adding a point and dragging it in the same press, undo and redo of it, bending a segment, Esc, the arrows on a point, deleting a point with a click, selecting a tail and a second one, the arrows and ⌫ on a tail, the inspector on a point and on a tail, Copy Duration Line and Paste Duration Line from the menu of the right button. The test machine has no ⌃ key apart from ⌘, so the bend was tried with the gesture put on other keys. Not tried here: anything that sounds, and typing values into the inspector.

### After the test of 4e.2 (6 Dec)

Every row was signed off; three remarks were answered in the next push:

- **Selecting a voice** was only possible with the keys. Now a click on a voice's name, or on its clefs left of the paper, selects the voice, as in bach; the inspector then shows its clef, MIDI channel and engine.
- **The pointer says what a press will do** on a duration line: with ⌃ held over a glide, an arc with an arrow up and down (bend); with ⌥ held over a line, a diamond with a plus (add a point); with ⌘ held over a point, a diamond with a cross (delete it). The pointers follow the keys set under Keys and mouse.
- **The inspector jumped to a summary** a moment after a value was typed for a glide point. The cause was older than the glide points: a roll is kept a moment after every change, the build surface behind it then read the project again, and its selected block took the inspector over. The build surface now writes into the inspector only while it is in front.

## Using stage 4e.3

Stage 4e.3 opens the slots of a note: bach's slot window, for the slots that are typed (a text, a message).

**Which slots a note has.** In a roll with the project's slot table a voice shows the slots of its own engine, under that engine's names: a conTimbre voice has 1 program, 2 ctdynamic, 3 gain, 4 messages, and the five general ones (20 dynamics, 21 lyrics, 22 articulations, 23 notehead, 24 annotation). A roll that still has its own table (an imported one, before "Apply the project's slot table") shows every slot of that table under its own name, as bach does.

**Opening a slot** of the selected note (the leftmost one when several are selected):

- its **key**: T M V O for slots 1 to 4, P I for 5 and 6, W X C B N Y U J K for the lanes 7 to 15, D L R H A for 20 to 24. Every slot has its own entry under Utilities > Keys and mouse ("Slots"), so each key can be changed, and the slots without a key can get one. The digits are not used: they do not work on an azerty keyboard.
- the right button on a note > **Slots**, which lists the slots of that voice with a tick at those the note holds something in;
- the menu Notes > Slots;
- the **inspector**: with one note selected it lists the typed slots of its voice, and a text or a message can be typed there directly.

**The window** opens beside the note. For a text or a message the content stands selected in a field, ready to be typed over: this is one step shorter than bach, where the window opens first and a double click starts the typing.

- **Enter** takes over what was typed; the window stays, showing it. **⌥Enter** gives it to every selected note.
- **Esc** closes the window and leaves the slot as it was. Any click in the roll closes it too.
- **⇧Tab** and **⇧⌥Tab** go to the next and the previous slot of the voice; what was typed is taken over first.
- A **double click in the window** starts typing again. A **double click on its header** opens the content as text in a larger editor, for any kind of slot; **⌘-double click on the header** empties the slot.
- The **corner** at the lower right is dragged to change the window's size, which is kept per slot number.
- A message is read as bach's llll: words, numbers, lists in square brackets. Text that cannot be read is refused, with the reason under the field.
- A slot of another kind (a curve, dynamics, articulations, a notehead) is shown but not edited in place yet: curves come with 4e.4, dynamics and the like with 4e.6.

**Program names.** In slot 1 of a conTimbre voice the window lists the program names already used for the voice of that name anywhere in the project. Type a few letters to narrow the list, ↓ and ↑ walk it, Enter takes the chosen one, Tab writes it into the field. It only suggests: any text can be typed, and a name that is new gets the line "not seen before in this project". The names are not yet read from the ePlayer's orchestra file.

**The text of slot 1 beside the notes**, small, right of the head, as bach shows a slot in the background. View settings > Show has the switch and the size of the letters.

**Two keys changed.** L is now the lyrics' slot; the loop first went to ⇧L and has had no key at all since 7 Dec (see "After the test of 4e.3"). And while a slot window is open, ⇧Tab belongs to it.

### Testing stage 4e.3

1. `./build.sh tests` should end with "All 316 checks passed"; please push the report. Section 24 is new.
2. Then the checklist of stage 4e.3 in the Claude doc "Maket — step 4: sign-off checklists".

Tried on the virtual screen here: opening slot 1 with its key, the program names and choosing one with the arrows, Enter, ⇧Tab to the next slot, a message that cannot be read and one that can, the double click on the header and ⌘-double click, ⌥Enter on 68 selected notes, the slot text beside the notes, the inspector's list. Not tried here: dragging the corner, the menu of the right button and the menu bar, ⇧⌥Tab (the test machine did not pass the alt key with Tab), and anything that sounds.

### After the test of 4e.3 (7 Dec)

Every row was signed off or answered:

- **⇧⌥Tab typed a tab** into the field of the slot it went to. A slot's field now never takes a tab, and after a step from slot to slot the field opens a moment later, when the key press is done with.
- **The text of slot 1 beside the notes** only changed after a click in the roll: the paper is now drawn again at once. Its size is picked from a list (View settings > Show > Size of that text) in place of "smaller" and "larger".
- **The loop has no key any more.** It is set in the ruler, as before, and switched with its button; whoever wants a key gives it one under Keys and mouse (Transport).
- **The digits** stay unused for slots: the keys per slot are enough.
- **Double click in the slot window** (bach's S25) and **⌘-double click on its header** (S10) stay as they are. They are gestures inside the small slot window, when it shows its text after Enter; a double click in the roll itself adds a chord, as it always did.

## Using stage 4e.4

Stage 4e.4 is about curves: the slots bach calls functions (a conTimbre voice's dynamic and gain, a controller of a VSTi/MIDI voice, the lanes).

**The window of a curve.** Open the slot as any other (its key, the right button > Slots, Notes > Slots). The window lies under the note and is as wide as the note is long, so that a point stands under the moment it belongs to; under a short note it is wider than the note. The corner at the lower right changes its height. Esc closes it; so does a click in the roll.

**Real values.** In the project's table every curve is kept from 0 to 1. The window shows what that means in the voice it belongs to: **-20 to +20 dB** for conTimbre's gain (the middle is 0 dB), **0 to 127** for conTimbre's dynamic and for every curve of a VSTi/MIDI voice, 0 to 1 elsewhere (the synth and the soundfont get their own values when their sounds are built, in 4g). A roll that still has its own table shows the range that table gives the slot. The line under the curve reads the time and the value under the mouse, or of the point in the hand.

**The gestures**, as in bach's slot window:

- **Click** on free ground adds a point; keep the button down to drag it on at once.
- **Drag a point** to move it. It stops at its neighbours and at the edges. When it was selected, all selected points move with it.
  - with **⇧**: only across, or only up and down, whichever way the drag began;
  - with **⇧⌥**: the height snaps: to the slot's own values (bach's `ysnap`, when the roll's table names some), else to round values of what is shown: whole decibels, whole controller values, twentieths;
  - with **⇧⌃**: every point after it moves along across, so that a stretch of the curve gets longer or shorter;
  - with **⌥**: the point goes on past its neighbours, and the ones it passes are deleted.
- **⌘-click** on a point deletes it (all selected ones when it was selected).
- **Drag a segment** to move it up or down with both its ends; **⌃-drag** on a segment bends it (up bends it upward).
- **Double click** on a point puts it midway between its neighbours; with **⇧** at the height of the point before it, with **⌥** at that of the point after it.
- **⇧-drag** from free ground draws a rectangle: the points in it join the selection, selected ones leave it. A **click on the header** clears the selection. **⌫** deletes the selected points; while a curve's window is open that key never deletes notes.
- New, not in bach: a click with the **right button on a point** asks for its time, its value and its slope, to be typed.

Each gesture is one step for Undo, and the window stays open over an undo or a redo. The nine added keys stand under Utilities > Keys and mouse ("Mouse: a curve in a slot window").

**Curves behind the notes.** A note's curves are drawn thin along its duration line, each in its slot's colour: the top of the slot's range two staff spaces above the line, the bottom two below it (so a gain of 0 dB runs on the line itself). View settings > Show has the switch, **Which slots** (a tick per curve slot of the roll; 2 and 3 to begin with) and **How strongly**.

**Slice Note** now cuts the curves too: each half gets a point at the cut, at the height the curve has at that moment, so the two halves together sound as the whole note did.

Three choices of mine that you may want otherwise:

- **⇧⌃-drag** moves the following points across only; their heights stay. bach's text says "together with all the following ones" and no more.
- **Snapping without `ysnap`.** The project's table names no `ysnap` values, so there ⇧⌥ snaps to round values. Your ScAst tables do name some (1 for the modulation, 0 for the gain): in a roll with such a table every snap goes to that one value, as the table says.
- **Slice Note** copies the text slots (the program) into both halves, as it did before; bach's `copywhensplit` would leave a text out of the second half, which would then have no sound.

### Testing stage 4e.4

1. `./build.sh tests` should end with "All 329 checks passed"; please push the report. Section 25 is new.
2. Then the checklist of stage 4e.4 in the Claude doc "Maket — step 4: sign-off checklists".

Tried on the virtual screen here: a curve's window under its note in an imported roll and in a new conTimbre snippet (dB and 0 to 127), adding points, dragging one and a selected group, the rectangle, ⌫ with and without selected points, ⌘-click, the double click with and without ⇧ and ⌥, a segment up and down, ⇧ and ⇧⌥ and ⌥ while dragging, the typed values, undo with the window open, the corner, View settings (the list of slots, how strongly), the curves behind a note, Slice Note. The two gestures with ⌃ (bending, the following points) were tried with other keys set for them, since the test machine has no ⌃ apart from ⌘. Not tried here: the page Keys and mouse with its new group, a locked note, and anything that sounds.

### After the test of 4e.4 (7 Dec)

All 31 rows passed on Joost's Mac. His three "your call" rows stay as built (⇧⌃-drag moves the following points across only; ⇧⌥ snaps to round values where the table names no `ysnap`; Slice Note copies a text into both halves). Two things came out of the test:

- **Exported curves run from 0 to 1** (conTimbre's dynamic too), where ScAst expects 0 to 127. Agreed: the export wizard of stage 4e.8 lets you choose, per curve slot, the range the heights are scaled to when a roll leaves Maket; nothing changes before that.
- **A way to scale the points of a curve**, as the roll's dilation rectangle scales notes: built in stage 4e.5, below.

## Using stage 4e.5

Stage 4e.5 copies and pastes what notes hold in their slots, and adds the dilation rectangle for the points of a curve.

**The dilation rectangle for points** (your request of 7 Dec; it works as the one in the roll). In the window of a curve, drag a selection rectangle with ⇧ and press **⌘ before you let go**: the rectangle stays, with eight handles.

- A handle on an edge or a corner stretches the selected points away from the opposite edge, which stays where it is: across, in height, or both. The read-out shows the factors.
- A drag inside the rectangle moves the selected points as a group.
- A press anywhere else takes the rectangle away.

Where you draw the rectangle decides what stays put: drawn down to the bottom of the window, the top handle scales every height from the lowest value on (a gain curve drawn down to -20 dB, a dynamic curve down to 0). The key is under Keys and mouse ("Dilation rectangle for the points").

**Copying from a slot**, as in bach:

- **⌘C with a slot window open** copies that slot's content. When points of a curve are selected, only those points are copied. **⌘X** cuts: the slot is emptied, or the selected points are taken out.
- **⇧⌘C with a slot window open** copies all slots of that note. Without a slot window it is the same as ⌘C.
- Right button on a note > **Copy ▸ Copy Slot**: All Slots, or one slot by name (a tick shows which slots the note holds).

In the window of a text slot the field is active as soon as it opens, so ⌘C there copies the selected text, as in any text field; with no text selected it copies the slot.

**Pasting**: Maket remembers what was copied last, notes or something from a slot, and ⌘V pastes that.

- A copied slot goes **to every selected note** that is not locked, into the slot it came from. It replaces what the note held there; the copy of an empty slot empties it.
- **All slots** replace all slots of the selected notes. A note in a voice of another engine keeps its own engine slots and gets the dynamic (slot 2) and the general slots 20 to 24: the rule for notes that change engine.
- **Copied points** go into the open curve, the first of them **where the mouse is**. The points that stood between the first and the last pasted one are deleted; with **⌃⌘V** they are kept. Points that would land after the note's end are left out. With no curve open, the points go to the selected notes at the times they were copied from.
- Right button on a note > **Paste ▸ Paste Slot**: To Original Slot, or into another slot by name. Only slots of the same kind can be chosen: a curve goes into any curve slot, a text into a text slot. A curve that lands in a slot with another range keeps its shape: a point at three quarters of the range stays at three quarters.

One copy serves all of Maket: a slot copied in one snippet can be pasted in another. When that roll's table has another kind of slot under a number, that slot is left out, and the bar says so.

Two choices of mine that you may want otherwise:

- **Pasting all slots replaces everything**: a slot the note held and the copied note did not, is emptied. bach's text only says the content of all slots is copied.
- **A pasted curve keeps its times in milliseconds.** Pasted to a shorter note, the points after its end stay in the slot (the curve's window shows them on darker ground) but are not played.

Also new: a notice in the bar that is too long for one line now takes two smaller lines instead of being cut.

### Testing stage 4e.5

1. `./build.sh tests` should end with "All 335 checks passed"; please push the report. Section 26 is new, and section 25 has one more row.
2. Then the checklist of stage 4e.5 in the Claude doc "Maket — step 4: sign-off checklists".

Tried on the virtual screen here, in a new conTimbre snippet: the dilation rectangle (let go with the key, a handle at the top, one at the side, a drag inside), copying selected points and pasting them at the mouse, copying a whole slot and pasting it to another note, cutting points and cutting a slot, pasting it back with the window open, ⌘C in a text slot with no text selected, ⇧⌘C with a slot window open, the menus Copy Slot and Paste Slot (pasting a gain curve into the dynamic slot by name), a notice in the smaller print. Not tried here: a notice long enough to need its second line, ⌃⌘V (the test machine has no ⌃ apart from ⌘; the tests cover what it does), pasting to a voice of another engine and into another snippet (tests only), the two new entries of the Edit menu, and anything that sounds.


### After the test of 4e.5 (7 Dec)

All rows passed on Joost's Mac. One choice was turned round: **pasting all slots** now leaves a slot alone when it was empty in the copied note (before, it emptied the target's). A pasted curve keeps its times in milliseconds, as built.

## Using stage 4e.6

Stage 4e.6 brings the dynamics, the lyrics and the annotation of a chord: drawn at the staff and typed there, as in bach.roll.

**Typing them under the staff.** Select a note or a chord and press **⇧⌘D** for dynamics or **⇧⌘L** for lyrics (also in the Notes menu). A field opens under the staff, at that chord.

- **Enter** takes over what you typed and closes the field.
- **Tab** takes it over and goes on to the next chord of the voice; **⇧Tab** to the one before. So a phrase is typed in one go: `p<` Tab `f>` Tab `o`.
- **Esc** closes the field without taking over what is in it. A click elsewhere takes it over.
- Emptying the field takes the dynamics or the lyrics away.

**What to type for dynamics**, as in bach:

- Marks: `pppp` to `ffff`, `mp`, `mf`, `sfz`, `sf`, `fz`, `fp`, and `o` for niente (drawn as a small circle). Any other word is written in letters beside the signs: `sub. p`, `cresc.`.
- A hairpin after a mark: `<` crescendo, `>` diminuendo, `<<` and `>>` the same but opening slowly and then fast, `_<_` and `_>_` dashed, `_` a dashed line.
- Several marks on one note stand along it: the first at its start, the last at its end, the others evenly between. `p<f>p` on one long note is a swell. A number from 0 to 1 before a mark places it: `p< 0.8 f`.
- A hairpin after the last mark runs on to the next chord of the voice that has dynamics.

**Lyrics.** A syllable that ends with `-` gets dashes to the next piece of lyrics: `Glo-` Tab `ri-` Tab `a`.

**The annotation** is a short text over the staff, at its chord: key **A** (the window of slot 24), or the right button > Slots.

**Selecting them.** A click on dynamics, lyrics or an annotation selects them (⇧ adds); they turn purple and the inspector shows them, with a field to type in.

- **↑ and ↓** make selected dynamics a step louder or softer: p, mp, mf, f… from pppp to ffff. `o`, the sforzati, `fp` and words stay as they are.
- **⌫** deletes them. **Enter** or a **double click** types them.

**In the slot windows.** Dynamics, lyrics and the annotation are slots 20, 21 and 24 of one note of the chord (the one that holds them already, else the first). Key D now opens the dynamics as a field to type in; they can be copied and pasted as any slot.

**View settings > Show** has Dynamics, Lyrics and Annotations.

**Slice Note**: the second half of a cut note does not repeat the dynamics, the lyrics and the annotation of the first. Its sound and its curves it keeps.

Choices of mine that you may want otherwise:

- **Esc discards** what is in the field, as in Maket's slot windows. bach's text says only "end editing".
- **Where they stand**: dynamics under the staff and under the lowest note of the voice, on one line for the whole voice; the lyrics under the dynamics; the annotation over the staff and over the highest stems.
- **↑ and ↓ leave the sforzati alone**, and stop at pppp and ffff.

Not in this stage: dynamics change nothing in the sound yet. "Dynamics to velocities" is stage 4e.7; what it will do is written down for your word at the end of the 4e.6 checklist.

### Testing stage 4e.6

1. `./build.sh tests` should end with "All 341 checks passed"; please push the report. Section 27 is new.
2. Then the checklist of stage 4e.6 in the Claude doc "Maket — step 4: sign-off checklists".

Tried on the virtual screen here, in a new snippet of three notes: ⇧⌘D with Tab from chord to chord, hairpins from one chord to the next, a row of marks on one note (sfz> p<<ff), ⇧⌘L with a dash, an annotation through the slot window, a click on dynamics with ↑, ⌫ on selected dynamics, a double click on lyrics, the dynamics slot window, View settings > Lyrics, ⇧Tab and Esc in the field, a place written before a mark, the dashed hairpins. Not tried here: keys A and D for the slot windows (on the test machine a plain letter that also has a ⌃ key acts as that ⌃ key), Slice Note (tests only), and a roll from ScAst with its own dynamics.

### After the test of 4e.6 (8 Dec)

All 341 checks passed on Joost's Mac and every row of the checklist is OK, the three choices of mine among them: Esc discards what is in the field, dynamics stand under the staff with the lyrics under them and the annotation above, and ↑ and ↓ leave the sforzati alone. Nothing had to change.

His answers on what the dynamics should do to the sound (rows A to K at the end of that checklist) are what stage 4e.7 builds.

## Using stage 4e.7

Stage 4e.7 lets the dynamics change what sounds. Two commands in the **Notes menu**, both for the selected chords, or for the whole roll when nothing is selected. Neither has a key of its own (bach has none); you can give them one under Utilities > Keys and mouse, group "Dynamics and lyrics".

**Dynamics to velocities** (bach's `dynamics2velocities`). Every note gets the velocity of the dynamics in force when it begins.

- **A mark holds** until the next mark of the voice.
- **Hairpins**: between a mark with `<` or `>` and the next mark, the chords get the velocities in between, by their onsets, on a straight line. `<<` and `>>` are bent: slow first, then fast. A hairpin with no mark after it changes nothing.
- **A note with several marks** (`p<f` on one long note) gets the velocity of its first mark. The change inside the note is for the level curve, below.
- **`o`** (niente) is velocity 1.
- **sfz, sf, fz** are an accent on their chord only: it does not hold, the next chord is back at the level before. **fp** is f on its chord, and p holds after it.
- **Words** (`sub.`, `cresc.`, `dolce`) change nothing by themselves; `sub. f` counts as f.
- Notes **before the first dynamics** of their voice keep their velocity; so do **locked** notes. The bar says how many.

**Dynamics to the level curve.** Every note gets a curve in **slot 2** that follows the same marks and hairpins in time, also inside a long note. Slot 2 is the dynamic of a conTimbre voice, the amplitude of the synth, CC1 of a VSTi or MIDI voice. The curve the note had there is **replaced**. Velocities stay as they are.

- A held level is a level line; a hairpin is a slope, over as many notes as it lasts.
- `<<` and `>>` inside one note are one bent piece; over several notes they are followed in small straight steps.
- A new mark without a hairpin inside a note (`p = f`) is a step.
- `o` is 0.
- An accent, or the loud beginning of an fp, stands at its moment and falls to the level in force in 150 ms (in half the rest of a shorter note).
- The curves are ordinary curves afterwards: open one with **M** and change it as any other.

One undo takes either command back.

**The velocity of each mark** is a table at the bottom of **Utilities > Slots**:

| ppppp | pppp | ppp | pp | p | mp | mf | f | ff | fff | ffff | fffff | sfz, sf, fz |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 4 | 10 | 24 | 36 | 50 | 63 | 77 | 88 | 96 | 105 | 116 | 127 | 96 |

These are Joost's values of 8 Dec, with room above ffff for the rare fffff. Type another number in a field and press Enter: it is kept with the project (in project.json, only what differs) and shown in yellow. **Standard values** brings the table back. In the level curve the same numbers are read on the scale 0 to 127.

Choices of mine that you may want otherwise:

- **The accents have their own field** in the table. It starts at ff's 96, as agreed, but does not follow when you change ff.
- **ppppp is 4 and fffff 127**; anything softer or louder reads as those.
- **The fall of an accent in the level curve takes 150 ms.**
- **`sfz>` followed by a mark** is read as a hairpin that begins at the accent's level.
- **A level that does not move is still written as a curve** (two points), so every note after the first mark has one and the level does not depend on what the note before left behind.

Not in this stage: velocities to dynamics (bach's `velocities2dynamics`), moved to a later stage; baking the dynamics into a BPF-snippet, which waits for those snippets.

### Testing stage 4e.7

1. `./build.sh tests` should end with "All 355 checks passed"; please push the report. Section 28 is new.
2. Then the checklist of stage 4e.7 in the Claude doc "Maket — step 4: sign-off checklists".

Tried on the virtual screen here, in a new snippet of five notes with `p<`, `f>`, `pp` under them: Dynamics to velocities on the whole roll (50, 63, 75, 88, 36) and on two selected notes only, with undo between; Dynamics to the level curve on the whole roll, the curves behind the notes and in the window of slot 2; a long note with `sfz> p<<ff` (a line down and one bent piece up) and with `p = 0.4 f = 0.7 o` (two steps), and a point of a step dragged; the table under Utilities > Slots: another value for mf, a refused 0, Standard values. Not tried here: the two commands through the Notes menu (the test machine has no menu bar; they were given a key for the trial), the sound of it on conTimbre and the synth, a voice on VSTi/MIDI.

### After the test of 4e.7 (8 Dec)

All 355 checks passed on Joost's Mac and all 30 rows of the checklist are OK. The choices of mine stand: a note that begins during a long note's hairpin takes the hairpin's value of that moment; an accent falls in 150 ms; ppppp is 4, fffff 127, and the accents have a field of their own; a level that does not move is written as a curve of two points ("often small curve-tweaks are made anyway"); `sfz>` begins at the accent's level.

One thing came out of the test, on conTimbre's gain (slot 3): the ePlayer leads a dynamic to its target by itself, but takes a gain at once. A crescendo drawn in slot 3 was therefore heard as jumps from point to point. That is the first half of stage 4e.8.

## Using stage 4e.8

**The gain of conTimbre in steps.** Along a rising or falling piece of a gain curve (slot 3 of a conTimbre voice) Maket now sends the values in between itself, evenly spread and at most a set number of milliseconds apart, each at the height the curve has there, its bend included. A level piece gets nothing in between, and neither does a jump (two points at one moment).

- The step is a preference: **Utilities > Preferences > conTimbre ePlayer (OSC) > "Gain curve: a value every (ms)"**. It starts at **200**. 50 is very smooth; 0 sends the points alone (rough, as ScAst sends them); anything from 10 to 2000 is taken. A change counts from the next play.
- It holds wherever a roll is played: in a roll's own tab and on the build surface.
- Only the gain: the dynamic (slot 2) and the glides are led by the ePlayer itself, as before.
- Playing from the middle of a rise starts at the last value sent before that moment and goes on in steps from there.

**A roll that goes out.** File > Export as a bach roll (⇧⌘E) now asks first in which numbers the curves are written, when the roll holds any. Maket keeps every curve from 0 to 1; ScAst expects the dynamic of conTimbre from 0 to 127 and its gain in dB.

- **Preset**: "As Maket keeps them" (nothing changes); "For ScAst" (slot 2 from 0 to 127, slot 3 from -20 to +20, the rest as kept); "Own ranges".
- Under it one field for **every curve slot that notes hold something in**, with its bottom and top: `0 127`, `-20 20`, `0 1`. Choosing a preset fills the fields; you can type over any of them (the choice then counts as your own ranges).
- The exported file's **slot table names the same range**, so bach, ScAst and Maket itself read the curve as it was meant. Such a file imported into Maket again plays as the roll it came from.
- Times, bends, and every other slot are written as they are. The roll in Maket does not change.
- The choice is **kept with the project** (project.json) and offered again at the next export. A roll without curves is exported as before, without the question.

The second half of what was called 4e.8, **a wizard for rolls that come in** (the engine of every voice, conTimbre names against the orchestra, the slot table with "move slot N to slot M", kept as a preset), is stage **4e.9**. The questions that decide it are in the sign-off doc under "Stage 4e.9: proposal".

### Testing stage 4e.8

1. `./build.sh tests` should end with "All 363 checks passed"; please push the report. Section 29 is new; section 9 has three new rows on the gain.
2. Then the checklist of stage 4e.8 in the Claude doc "Maket — step 4: sign-off checklists".

Tried on the virtual screen here: the export question on a new snippet with level curves, the three presets in the list, "For ScAst" filling the field with `0 127`, the file chooser after it, the written file (its slot table says `range 0. 127.` for slot 2 and `range -20. 20.` for slot 3), the choice kept in project.json. Not tried here: anything that sounds, so the gain in steps is covered by the automatic checks only and waits for your ears; the preference on the Preferences page; own ranges typed in the field; ScAst reading the file.

### After the test of 4e.8 (8 Dec)

All 363 checks passed on Joost's Mac and the checklist is OK. Three things changed by his word:

- **The gain step starts at 100 ms** (it was 200). A step you set yourself in Preferences stays as you set it.
- **The lanes on export** are set in the export question, slot by slot; they need no preset. That is how it was built, so nothing changed.
- **The MIDI channels can be set at export too**, without a preset: the export question now has a field for them (below).

## Using stage 4e.9

**Import asks how the rolls come in.** Import… (in the library) now opens one window for all the rolls you chose; sound files come in as before. The choices count for each of the rolls:

- **Engines**: Maket's guess (a voice that names a technique on conTimbre, the others on the synth); from the MIDI channels, ScAst's code (1 conTimbre, 2 VSTi/MIDI, 3 and 5 synth, 4 silent, 6 soundfont, 7 and 8 open); or all voices on one engine.
- **Voices**: one line for every voice name of the files, with its channel. A single voice can get another engine than the choice above gives. A conTimbre voice that the project's orchestra does not have gets a second list: it keeps its name (and is added to the orchestra, as before), or becomes one of the orchestra's voices.
- **Slot table**: keep the roll's own, or apply the project's. Applying brings every curve to 0 to 1 by the range the file names, as the command "Apply the project's slot table" does.
- **Move slots**, with the project's table only: `6 to 3, 7 to 5`. The content of slot 6 and its definition go to slot 3 before the table is applied; two slots can change places (`3 to 6, 6 to 3`).
- **A curve whose range the file does not name** gets a line of its own with a range filled in from what its numbers look like (0 to 1, -20 to 20, 0 to 127); type another if you know better.
- **The box** under the choices tells, file by file, what they give: every voice with its engine, and with the project's table whether it fits or what would be lost ("slot 7 (remarks, text): 1 note loses it"). It changes as you choose. Nothing is done before you press Import.
- **Keep as preset**: type a name and the choices are kept under it with the project; the list at the top offers the presets, "The choices made last", and "As before". Remove preset takes the chosen one away.
- **The tick at the bottom** makes later imports go without asking, with these choices. Utilities > Preferences > Import and export > "Ask at every import" switches the window on again.

The choices a snippet came in with are kept with it. **Update from its file** (right button on a snippet in the library) brings a changed file in by the same choices, without asking.

**Export**: the question before the file chooser now also has **the MIDI channel of each voice**, in their order, filled in with the channels the voices have (the code of their engine). Type others when the file should say something else. They count for that export only; the roll in Maket keeps its own. Because of this field the question now comes for every roll, also one without curves.

Choices of mine that you may want otherwise:

- **Nothing is emptied at import** when a voice goes to another engine: the notes keep all their slots, as with "Engines from the MIDI channels".
- **A voice is renamed only when it plays on conTimbre** by the choices; another voice keeps its name whatever the list says.
- **With the roll's own table a range you give is written into that table**, so the curve is read rightly later; without the project's table the heights themselves do not change.
- **Cancel imports nothing**, the sound files you chose with the rolls included.
- **One line per voice name**: a voice called the same in several files gets the same choice in all of them.

### Testing stage 4e.9

1. `./build.sh tests` should end with "All 369 checks passed"; please push the report. Section 30 is new.
2. Then the checklist of stage 4e.9 in the Claude doc "Maket — step 4: sign-off checklists".

Tried on the virtual screen here: the export question with the channel field (a roll exported "For ScAst" on channel 5; the file says `midichannels 5`); that file imported through the window: the voice line with its channel, the three lists, "All voices on conTimbre", "Apply the project's slot table" with the box saying it fits, a preset name; after Import the snippet in the project is on conTimbre with its curves from 0 to 1, and the preset and the snippet's choices are in the project's files. Not tried here: several files at once, the list "becomes" for a voice the orchestra does not have, moves, a curve without a range, removing a preset, the tick and the preference, Update from its file (all of these are in the automatic checks, on the model), anything that sounds.

### After the test of 4e.9 (8 Dec)

All 369 checks passed on Joost's Mac and the checklist is OK; nothing had to change. A curve whose range the file does not name could not be tried: bach and ScAst always write a bottom and a top for a curve slot, so that line of the import window is a safety net only. His calls: Cancel imports nothing; nothing is emptied at import; only conTimbre voices are renamed; one line per voice name; the export question comes for every roll. Stage 4e is closed.

## Using stage 4f.1

Stage 4f.1 is about the voices of a roll (rows M7, M9 to M11 and P24 to P32 of the commands doc). Markers are stage 4f.2.

**The voice's menu.** The right button (or two fingers) on a voice's clefs or on its name, left of the paper, selects the voice and opens its menu, as in bach:

- **Open Inspector**: the inspector shows the voice. **Rename…** opens the field described below.
- **Create Voice Ensemble With The Voice Below**: the voice and the one under it share one set of staves, their names one under the other. On an ensemble the entry reads "Add The Voice Below To This Ensemble". All parts get the clef of the first. **Break Voice Ensemble** gives every part its own staves again.
- **Clef ▸**: Auto, and bach's 23 clefs (G, F, FG, FF, GG, FFG, FGG, FFGG, the octave clefs, Soprano, Mezzo, Alto, Tenor, Barytone, Percussion, None). The clef in use has a tick. Auto works one out from the notes: G, F, or FG when they go far both ways. An ensemble has one clef.
- **Engine…**: the list you also get by clicking the engine tag under the name.
- **Delete Voice** (on an ensemble: Delete Voice Ensemble, all its parts): the voice goes with its notes; the bar says how many, and ⌘Z brings it back. The last voice of a roll and a locked voice stay.
- **Insert Voice Before This, Insert Voice After This**: an empty voice with the clef and the engine of the clicked one and a name of its own ("voice 6"). Beside an ensemble it comes before or after the whole ensemble.
- **Move Voice Up, Move Voice Down**: the voice, with its ensemble, changes places with its neighbour.
- **Lock, Unlock, Mute, Unmute, Solo, Unsolo** for the whole voice; **No Solos, No Mutes** for the roll.

**A voice's name** (M7): a double click on it opens a field in its place. Enter or a click elsewhere takes the name, Esc leaves it as it was; an empty name is refused.

**The space between voices** (M9, M10): hold **⇧** and drag up or down on a voice's clefs: the voice moves with every voice under it (the space above it). With **⇧⌥** the voice stays and the voices under it move (the space under it). A space never goes under nothing. Both keys can be changed under Utilities > Keys and mouse, "Mouse: the roll".

Everything is one step to undo, and is written into the roll's header as bach keeps it (clefs, voicenames, numparts, voicespacing), so a roll exported from Maket opens in bach with the same voices.

Choices of mine that you may want otherwise:

- **Ensembles are made with the voice below**, from the menu of one voice. bach joins the voices you selected; Maket selects one voice at a time, so there is no such selection to join.
- **No "Midichannel ▸" in the menu** (P28). Since 4e.2 a voice's channel is the code of its engine, and since 4e.9 the export question sets the channels a file names. "Engine…" stands where bach has the channel.
- **No "Key ▸"** (P27), as you said: the rolls are atonal.
- **A new voice gets the name "voice N"** with the first free number; rename it with a double click.
- **Delete Voice on an ensemble deletes the whole ensemble**, as bach; break the ensemble first to delete one part.

### Testing stage 4f.1

1. `./build.sh tests` should end with "All 374 checks passed"; please push the report. Section 31 is new.
2. Then the checklist of stage 4f.1 in the Claude doc "Maket — step 4: sign-off checklists".

Tried on the virtual screen here, in the snippet with five voices: the menu on a clef (all its entries), Insert Voice After This, Create Voice Ensemble With The Voice Below (two names beside one staff), a double click on a name and a new name typed, ⇧-drag on a clef (the voice and those under it went down); four undos gave the roll's file back byte for byte. Not tried here: the Clef list, Delete, Move Up and Down, Break, the lock, mute and solo entries, ⇧⌥-drag (all in the automatic checks on the model, except the flags), anything that sounds.

### After the test of 4f.1 (9 Dec)

All 374 checks passed on Joost's Mac and the checklist is OK. Two things changed by his word, both in stage 4f.2:

- **Several voices can be selected and joined to an ensemble**, as in bach: a click on a voice's clefs or name selects it; a click with **⇧** adds another voice to the selection, or takes it out. With two voices or more selected, the menu of one of them has "Create Voice Ensemble (the N selected voices)". They have to stand next to each other; if a voice lies between them that is not selected, the bar says which. With one voice selected the entry "Create Voice Ensemble With The Voice Below" is still there.
- **After Insert Voice the name field opens at once**, with "voice N" selected to type over. Esc keeps that name.

On the clefs ⇧ is also the key of the space before a voice: a press that ends without a drag is the click that selects, a drag changes the space. His other answers: no channel list in the menu; Delete Voice on an ensemble deletes all its parts.

## Using stage 4f.2

Stage 4f.2 is about markers (rows M29 to M33, P12 and P33 of the commands doc). All gestures are bach's; each key can be changed under Utilities > Keys and mouse, group "Mouse: markers".

- **Add a marker**: **⇧⌥-click** on empty paper, or "Add Marker" in the menu of the right button (on a note and on empty paper). It stands at the clicked time under a name of its own, "marker 1", "marker 2" and so on.
- **Delete a marker**: **⌘-click** on its line or its name, or Delete Marker in its menu.
- **Move a marker**: drag its line or its name. While dragging:
  - **⇧**: it lands on the nearest chord onset, note tail or glide point when one is near;
  - **⇧⌘**: fine steps, a twenty-fifth of what the mouse goes;
  - **⌃**: every chord and marker from its place on goes along with it (locked chords stay);
  - **⌃⌘**: what lies between the marker before it (or the start of the roll) and this one is stretched or squeezed, onsets and durations by one factor; what comes after goes along.
- **Duplicate a marker**: **⌥-drag** it. The marker stays and a copy goes with the mouse under a new name: "reprise" gives "reprise 2".
- **Rename a marker**: a double click on its name opens a field in its place, as for a voice's name. Enter takes the name, Esc leaves it.
- **A marker's menu** (right button on its line or name): Rename…, Role ▸, Delete Marker. The roles Maket can give are None (a plain marker), Bar Line, Measure Division and Measure Subdivision. A tempo or time-signature marker that a file brings is shown, moved, duplicated and deleted like any other; its role is listed in the menu as the file has it.

A marker is taken by its name, or by its line where no note lies under the mouse: a note on a marker's line is still the note. Each of these is one step to undo; a whole drag is one step. Markers are written into the roll as bach keeps them.

Choices of mine that you may want otherwise:

- **A marker cannot be selected** by a click, as it can in bach: every command of the list works on the marker under the mouse, so nothing needed a selection. That also means ⌫ does not delete a marker and the inspector does not show one.
- **Tempo and time-signature roles cannot be given in Maket**, only kept: they need a value (a tempo, a metre) that would have to be typed, and your rolls are in milliseconds.
- **A new marker is named "marker N"** and the name field does not open by itself (for a new voice it now does).
- **With ⌃⌘ what comes after the marker goes along**, so the stretched region does not run into it.
- **Markers are not part of a copy** (⌘C of notes): the note at 4d.1 that promised this for 4f is still open.

### Testing stage 4f.2

1. `./build.sh tests` should end with "All 379 checks passed"; please push the report. Section 32 is new.
2. Then the checklist of stage 4f.2 in the Claude doc "Maket — step 4: sign-off checklists".

Tried on the virtual screen here, in the snippet with five voices: two markers added with ⇧⌥-click; one dragged; a double click on a name and a new name typed; ⌥-drag gave "intro 2"; ⌘-click deleted it; the marker's menu; two voices selected with ⇧-click and joined from the menu (the file then says `numparts 1 2 1 1`). Not tried here: ⇧, ⇧⌘, ⌃ and ⌃⌘ while dragging (on the test machine ⌃ and ⌘ are one key; all four are in the automatic checks on the model), the Role list, Add Marker in the menus, the name field after Insert Voice, anything that sounds.

### After the test of 4f.2 (9 Dec)

All 379 checks passed on Joost's Mac and the checklist is OK. Two of his answers are stage 4f.3: markers are to be selectable, and tempo and time-signature markers are needed ("vital for the future quantisation and musicxml-export"). The others stand: with ⌃⌘ what comes after the marker goes along; a new marker's name field does not open by itself; markers are not part of a copy of notes.

## Using stage 4f.3

**A marker can be selected.** A click on its line or its name selects it: line and name turn to the selection's colour, the line a little thicker. **⇧-click** adds another marker, or takes one out. A click elsewhere lets go, as with notes. Markers are selected by themselves, not together with notes.

- **⌫** deletes the selected markers.
- **The inspector** shows a selected marker: its name, its time in milliseconds, its role, and for a time signature or a tempo its value. Each can be typed there.
- A marker that was dragged, added or duplicated is the selected one afterwards.

**Time signatures and tempi.** A marker's menu (right button) now lists every role of bach under Role ▸: None, Bar Line, Measure Division, Measure Subdivision, **Time Signature…** and **Tempo…**. The last two ask for their value:

- a time signature as two whole numbers, `3 4` (also `7/8`, and `2+3 8` for a numerator in groups); the lower number is 1, 2, 4, 8, 16 …;
- a tempo as the beats a minute, `60`, for a quarter note, or with a note value before it: `1/8 72`, `3/8 = 60`.

What is typed wrongly is refused with a line in the bar. In the inspector the role is typed as a word (none, barline, division, subdivision, timesig, tempo) and the value in the field under it. Such markers are drawn as before (dashed, with TIME SIG or TEMPO along the line and the value at the top) and are written into the roll as bach keeps them, so they are there for quantisation and MusicXML later.

Not in this stage: a rectangle dragged over the paper selects notes, not markers; the arrow keys do not move a selected marker.

### Testing stage 4f.3

1. `./build.sh tests` should end with "All 381 checks passed"; please push the report. Section 32 has two new rows.
2. Then the checklist of stage 4f.3 in the Claude doc "Maket — step 4: sign-off checklists".

Tried on the virtual screen here: a click selects a marker and the inspector shows it; Role ▸ Time Signature… opens its question; "7 8" typed in the inspector's field shows at the marker; a second marker selected and deleted with ⌫. Found there and corrected: the question's field did not have the keyboard, so typing went nowhere; it now has it, with the value selected. That correction itself was not tried on the screen again. Not tried: Tempo…, ⇧-click on a second marker, the name and the time typed in the inspector.

### After the test of 4f.3 (9 Dec)

All 381 checks passed on Joost's Mac and the checklist is OK. One answer changed something: the marker's role in the inspector is now **chosen from a list** instead of typed as a word. That an added marker is named after its place in time, and not after the last name, stays.

## Using stage 4g.1

**The synth has sounds.** Until now a voice on Maket's synth played a sine and nothing else. From this stage a note on a synth voice carries its sound in its slots, as the slot table of 3 December planned it:

| Slot | Key | On a synth voice | What it takes |
|---|---|---|---|
| 1 | T | sound | the waveshape the note starts as: `sine`, `triangle`, `saw`, `square` or `noise`. Empty, or a word the synth does not know, is a sine. |
| 2 | M | amplitude | the level along the note (as before) |
| 3 | V | waveshape | a curve from 0 to 1 that leads the note **from a sine (0) to a saw (1)**. When a note has this curve, it decides the shape and slot 1 is not looked at. |
| 4 | O | filter type | `lp` (low pass), `hp` (high pass) or `bp` (band pass). Empty: no filter. |
| 5 | P | cutoff | a curve from 0 to 1: **0 is 20 Hz, 1 is 20 kHz**, in even steps per octave (0.5 is 640 Hz). Without a curve the cutoff stands at 0.5. |
| 6 | I | resonance | a curve from 0 to 1: 0 is none, 1 rings at the cutoff. |

- **In the inspector** the sound (slot 1) and the filter type (slot 4) of a selected note on a synth voice are **chosen from a list**: click the field. They can still be typed in their slot windows (T and O), and for several notes at once there.
- Slots 5 and 6 only count when slot 4 names a filter.
- The waves are made without the false tones a sharp edge gives at high pitches, so a high saw stays clean.
- Playing from the middle of a note goes on from the values its curves have at that moment.
- **Fade in and fade out.** Utilities > Preferences > Sound from Maket has two new settings: "Synth fade in (ms)" (10) and "Synth fade out (ms)" (50), the values the synth always had. Longer ones make every synth note swell and die away. They are preferences of the Mac, not of a note.

**Two faults found on the way and corrected.**

- On the way Play takes, a synth voice's **level curve** (slot 2) was read as 0 to 1 of 127 instead of 0 to 127: a synth note with a level curve played about 127 times too soft, as good as silent. It is read rightly now. (The checks only covered the other way to the synth; a check now covers both.)
- On the Preferences page a setting that was added later took the place of another group's: since 4e.8 "Gain curve: a value every (ms)" stood under "Tuning" and "Standard pitch" under "Sound from Maket". Every setting stands under its own heading again. Two labels that were cut off are shorter: "Ask at every import".

Not in this stage: the soundfont engine (4g.2); a filter on conTimbre voices; drawing the sound's name beside a synth note other than as the slot 1 text already shown.

### Testing stage 4g.1

1. `./build.sh tests` should end with "All 386 checks passed"; please push the report. Section 10 (Maket's own sound) has five new rows.
2. Then the checklist of stage 4g.1 in the Claude doc "Maket — step 4: sign-off checklists". This stage is one for the ears: nothing of it could be listened to here.

Tried on the virtual screen here: a voice put on the synth, its note's sound chosen from the inspector's list (saw) and its filter (bp, then "no filter", which empties the slot); the Preferences page with every setting under its own heading and the two new ones. What the sounds are is checked by measuring them (the strength of each overtone of each wave, what each filter takes away), not by ear.

### After the test of 4g.1 (9 Dec)

All 386 checks passed on Joost's Mac and the checklist is OK but for one row. Two things came out of it, both built in 4g.2:

- **A sound must last.** "Notes with no value in slot 1 should take the last indicated sound in slot 1 (or sine if no previous note carries a slot 1 value); the sound-choice should work as a program message in the ePlayer." It does now; see below.
- **Row 14** (several notes take a typed slot value at once) did not work as the checklist said. The fault was in the checklist: since 4e.3 **Enter** gives what was typed to the note of the window, and **⌥Enter** to every selected note. With a sound that lasts, typing it into many notes is rarely needed anyway.
- The four "Your call" rows stay as they are (resonance at 1, the fades of 10 and 50 ms, saw and square louder than a sine, a conTimbre voice's gain curve read as waveshape on the synth).

## Using stage 4g.2

### A sound lasts, as a program does on the ePlayer

On a voice of the synth and on a voice of a soundfont, **slot 1 names the sound from that note on**. A note without slot 1 takes the sound of the note before it in its voice, until a note names another one.

- On the synth: write `saw` on one note and all that follow in that voice are saws; write `sine` on a later note to go back. Before any sound is named a note is a sine, as it was.
- It goes **by time** within the voice (in a chord: in the order of its notes), and it counts what came before the place play starts from: Play from the middle of a passage sounds as it would in a run from the start.
- A **muted** note names nothing, as a muted note sends no program to the ePlayer.
- The roll itself is not changed: the notes after the `saw` still have an empty slot 1. Only what is played takes it over.
- The **waveshape curve** (slot 3) and the **filter** (slots 4 to 6) of the synth do not last: they belong to the one note, as before. (Say if the filter type should last too.)
- On the **build surface** a snippet's sound stays inside it: the next snippet starts as a sine again unless it names a sound itself.
- The slot window of slot 1 (T) on a synth voice now **lists the five waveshapes**, and that of slot 4 (O) lists lp, hp and bp: click one, or ⌥click to give it to every selected note.

### The soundfont engine

A voice whose engine is **soundfont** now sounds: it plays the presets of SoundFont 2 files (.sf2) inside Maket, like the synth, without Max and without the ePlayer.

**Bringing a soundfont into a project.** A project has a folder **Soundfonts**. In the library, **Import…** takes .sf2 files as well (or drop the file on the library): the file is copied into that folder under its own name and read at once; the bar says how many presets it holds. A project can hold several. When a project opens, its soundfonts are read (a large one takes a moment). Compressed soundfonts (.sf3) are not read.

**Which sound a note plays: slot 1 (T).** The text names the file and the preset, such as `GeneralUser-GS.sf2 Flute`. The slot window lists every preset of the project's soundfonts: type a few letters (`flu`) to narrow the list and click a name. As on the synth, the sound lasts from note to note.

- The preset's name alone (`Flute`) is enough: it is then looked for in every soundfont of the project.
- Capitals do not matter. A preset that is not found plays the file's first preset; a file that is not in the project plays the preset from another file that has it, or the first file's first preset. A voice without any slot 1 plays the first preset of the first soundfont (in a General MIDI file: the piano), so a new soundfont voice sounds at once.
- Without a soundfont in the project the voice is silent, and the bar says so when you press Play ("No soundfont in this project: Import… a .sf2 file.").

**What the slots do on a soundfont voice.**

| Slot | Key | On a soundfont voice | What it takes |
|---|---|---|---|
| 1 | T | program | the soundfont and its preset; it lasts |
| 2 | M | amplitude | the level along the note, as on the synth: the curve scales the note's loudness |
| 3 | V | volume | the voice's volume in dB, -20 to +20, as conTimbre's gain. It stays where the last curve ended, for the notes after it, as the ePlayer's gain does |
| 4 | O | filter type | `lp`, `hp` or `bp`: the synth's filter, after the soundfont's own sound. Empty: no filter |
| 5 | P | cutoff | 0 to 1: 20 Hz to 20 kHz. Without a curve it stands at 0.5 (640 Hz) |
| 6 | I | resonance | 0 to 1 |

- **Velocity** is given to the soundfont: it chooses the layer and the loudness as the file defines them.
- **Pitch.** Every note sounds at its exact pitch on the project's standard pitch, eighth tones and any other cents included, and a **glide** is followed. A soundfont player is made for twelve keys to the octave; Maket gives every sounding note a small player of its own and tunes it, so notes do not disturb each other's pitch.
- **A note's end.** At its end the key is released and the soundfont's own release sounds (a piano dies away, an organ stops).
- **Stop** silences all soundfont notes within a few hundredths of a second.
- **Level.** Utilities > Preferences > Sound from Maket: "Soundfont level (dB)", -12 as standard. Soundfonts are loud: a few notes together reach full scale at 0.
- **Timing.** The soundfont notes are on the same clock as the synth's, and "Synth timing (ms)" moves both.
- On the **build surface** soundfont voices sound as well.
- Up to 48 notes of one soundfont sound together; one more takes the place of the oldest note that is dying away.

**What TinySoundFont does not do**, so that you know what to expect of a file: the soundfont's "modulators" (finer rules some files use, for instance for how velocity opens the sound), its reverb and chorus, and compressed files. A file's own filter and envelopes are played.

**The test soundfont.** `Temp/Soundfont 4g2/GeneralUser-GS.sf2` (GeneralUser GS, 287 presets) is in the repository. Bring it into your test project with Import…, and FluidR3GM and merlin from your Mac as you like.

Not in this stage: a list of the presets in the inspector (the slot window has it); showing on a note which sound it has taken over from an earlier one.

### Testing stage 4g.2

1. **First the repository, once.** See the reply in the chat of 9 Dec: `git fetch origin`, then `git reset --hard origin/main`, and no `git pull` before it.
2. `./build.sh tests` should end with "All 397 checks passed"; please push the report. Section 33 is new: the soundfont engine and the sound that lasts. It also says how long reading the soundfont took and what 32 notes cost.
3. Then the checklist of stage 4g.2 in the Claude doc "Maket — step 4: sign-off checklists". Again one for the ears.

Tried on the virtual screen here: a soundfont in the test project, a voice put on the soundfont engine, slot 1 opened with the list of presets, "flu" typed and Flute clicked (the note shows `GeneralUser-GS.sf2 Flute`), Play pressed without a problem. Not tried there: Import… of a .sf2 through the file window, and anything by ear. What sounds is checked by playing GeneralUser GS into memory and measuring it: pitch to the cent, the glide, level and volume, the filter on both sides, where a note begins and how it ends.

### After the test of 4g.2 (10 Dec)

All 397 checks passed on Joost's Mac and every row of the checklist is OK. The six "Your call" rows stay as they are: a muted note names no sound for the notes after it; a soundfont voice's volume stays where the last curve ended; the soundfont level stands at -12 dB; a project waits for its soundfonts when it opens; the list of slot 1 keeps the soundfont's name in front of the preset; the filter type belongs to its one note.

## Using stage 4h

Stage 4h builds nothing new to use: it is **the closing test of step 4**. The proposal set it as: a passage is written from scratch, reopened and exported to bach.

- **By hand**: that is yours to do in the app, on your own Mac, with the ePlayer and ScAst beside it. The checklist of stage 4h leads through it.
- **By the code**: the test program now does the same walk at every run, through the functions under the gestures (section 34 of the report). It makes a new project with a soundfont, writes a passage for a cello on conTimbre, a voice on the synth and an organ from the soundfont (notes added, dragged, copied, pasted, joined, grouped, bent; slots typed and drawn; dynamics turned into velocities; a voice inserted and joined into an ensemble; markers with a time signature and a tempo), keeps it, opens the project anew and compares, writes it for ScAst, reads that file into a second project and compares again, and plays it.
- What it leaves behind, to open and to listen to:
  - `Temp/written by Maket/Closing project by Maket`: the project (File > Open project), with the snippet "Passage from scratch". Its cello is on `voice1` with the techniques `pizz` and `ordinario`, as the orchestra of stage 2e has them.
  - `Temp/written by Maket/Closing passage by Maket (for ScAst).txt`: the same passage as exported for ScAst.

Two small corrections on the way: the start panel now says that Import takes soundfonts too; and this README no longer speaks of "an exported sound file" in the notes on 4g.2 (Maket does not export sound yet; that was a slip).

### Testing stage 4h: the closing test of step 4

1. `git pull` (it works as usual again), then `./build.sh tests` should end with "All 404 checks passed"; please push the report. Section 34 is new.
2. The checklist of stage 4h in the Claude doc "Maket — step 4: sign-off checklists". It has three parts: your own passage from scratch; the passage the tests wrote; and the list of what step 4 leaves open, for your word on each.

Tried on the virtual screen here: the closing project opened and its passage shown (four voices, the organ's two staves as one ensemble, the dynamics under the cello, the markers at the start). Not tried there: anything by ear, the ePlayer, and ScAst in Max.

### After the test of 4h (10 Dec): step 4 is closed

All 404 checks passed on Joost's Mac. He wrote his own passage from scratch, went through every row of the checklist (all OK), opened the passage the tests wrote, and opened its export in ScAst: "playback is practically identical". On the plan's step 6 test, writing slots against bach.roll: "only after early testing: Maket performs a lot smoother and is more flexible". Nothing in the flow was slower or clumsier than in bach "so far"; he keeps testing in daily use and reports what he finds.

With this, **step 4 (roll editing) is closed, and the plan's steps 5 and 6 (the slots) with it**: they were built inside stage 4e. What step 4 left for later, by Joost's word of 10 Dec: velocities to dynamics (not expected to be needed); copy and paste of markers (with quantising); the build surface's open points (with its second part, after plugins and MIDI, to be discussed first); the start window's credits (at the very end). Not wanted: selecting markers by a rectangle, a note showing the sound it took over, a list of presets in the inspector.

The proposal ("Maket — proposal") is brought up to date with all of this. Next by the plan: step 7, the instruments.

## Step 7: the instruments

Joost's words on the layout (10 Dec): the list of instruments and a voice finding its instrument by name are wanted (7a, 7b); mute and solo per instrument are **not** (the roll's and the surface's tracks have them); a level per instrument only for what sounds inside Maket (conTimbre's levels he sets in the ePlayer itself); the one "Synth timing" delay stays as it is; no tuning per instrument; stereo is enough; the ePlayer's address goes to the project and "by pitch" is a switch per instrument (7e); the synth's further timbres are welcome after a discussion (7f); then the closing test (7g).

## Using stage 7a

**Utilities > Instruments** is a real page now (File > Instruments… opens it too; it was "Voices of the ePlayer…"). It lists what the voices of the project play on:

| Column | What it shows | A click on it |
|---|---|---|
| Name | the instrument's name: the voices of that name play on it, in every snippet and on the build surface | renames it |
| Engine | conTimbre, synth, soundfont, VSTi/MIDI, open or silent | nothing yet: in this stage the engine is still the voice's own (the tag under its name); stage 7b gives it to the instrument |
| Plays on | for conTimbre: the ePlayer's voice, such as "voice3 of the ePlayer" | asks for another number. A number that another instrument has is refused; the others keep theirs |
| Level | for the synth and the soundfonts: the instrument's level in dB, or the level of the preferences | asks for a level, from -60 to +12 dB; empty gives it back to the preference |
| Used by | how many snippets have a voice of that name on that engine; "no snippet" in red when none | |
| × | | takes the instrument out of the list |

- **The list makes itself.** A voice with a name gets its instrument when its snippet is kept: on conTimbre a line with the next number, as before; on the synth or a soundfont an instrument of that engine. "Add an instrument…" makes one by hand.
- **The numbers of the ePlayer no longer depend on the order of a list**: each conTimbre instrument has its number, and can be given another. What was the list "Voices of the ePlayer" is read as it was: your projects keep their numbers.
- **Levels.** An instrument on the synth or on a soundfont with a level of its own plays at that level, everywhere in the project. Without one it plays at "Synth level" or "Soundfont level" of the preferences, as until now. conTimbre has no level here: you set those in the ePlayer, and slot 3 does the fine balance.
- **What you will see and may not expect.** A voice that began on conTimbre and was then put on the synth leaves its conTimbre line behind, marked "no snippet"; so does a voice that was renamed. The × clears them. Stage 7b ends this: there the engine belongs to the instrument, and a renamed voice keeps its instrument.

Not in this stage: choosing a voice's instrument in its menu, and the engine on the instrument (7b); the ePlayer's address in the project and "by pitch" per instrument (7e).

### Testing stage 7a

1. `git pull`, then `./build.sh tests` should end with "All 407 checks passed"; please push the report. Section 35 is new.
2. The checklist of stage 7a in the Claude doc "Maket — step 4: sign-off checklists" (it goes on there, under a heading for step 7).

Tried on the virtual screen here: the page with the instruments of the closing project, a level typed for the synth's instrument (-24), another ePlayer voice typed for one on conTimbre. Not tried there: renaming, the ×, "Add an instrument…", and anything by ear.

### After the test of 7a (11 Dec)

All of the checklist came back "OK", with no remark. So 7a stands as built, and its three questions stay as they were answered by the build: the level's range is -60 to +12 dB, the × does not ask first, and the leftover lines marked "no snippet" were bearable until this stage, which ends them.

## Using stage 7b

Until now a voice found its instrument by its name and by nothing else. So a voice that was renamed, or put on another engine, got a new instrument and left the old one behind, marked "no snippet". From this stage on **a voice plays on an instrument**, and Maket keeps the two together.

**The rule in four lines**

1. A voice plays on the instrument that has its name. Nothing changes there: "cello" plays on "cello", in every snippet.
2. **The voice's menu has "Instrument"** (the right button on the voice's name or clefs; it is also in the menu of the tag under the name). It lists the project's instruments by engine, with a tick at the one the voice plays on. Choose one, and the voice plays on that instrument, whatever the voice is called. If the instrument is on another engine, the voice goes to that engine with it, and Maket asks the same question as when you change the engine by hand (empty the slots of the old engine, or keep them). "The Instrument Of Its Own Name" brings it back.
3. **A renamed voice keeps its instrument.** What happens exactly depends on whose instrument it was:
   - the new name is the name of an instrument that is there (on the same engine): the voice plays on that one. Renaming "viola" to "horn" in a project that has a horn means: play on the horn;
   - no instrument has the new name, and the old instrument is shared with another voice anywhere in the project, or you set something of it by hand: the voice keeps it. "violin" renamed to "solo" still plays on "violin";
   - no instrument has the new name, and the instrument was this voice's alone and Maket made it: the instrument takes the new name, and keeps its number on the ePlayer.
4. **The list looks after itself.** An instrument that Maket made goes when no voice plays on it any more. An instrument you added, renamed, or gave a number or a level by hand stays until you take it away with the ×; unused, it is marked "no snippet" as before.

**What you see**

- **The tag under a voice's name** shows the engine, as before. When the voice plays on an instrument of another name, the tag names it: "soundfont: organ" under a voice called "pedal". When the staves stand close and the tags are small, a small corner on the tag tells the same; the inspector of the voice has a line "Instrument".
- **The bar above the roll** says so when a renamed voice keeps an instrument of another name, or joins one that was there. An ordinary renaming says nothing.
- **Utilities > Instruments.** "Used by" counts the voices too when several share an instrument ("2 voices in 1 snippet"). Renaming an instrument there no longer loses its voices: they keep playing on it, in every snippet, under their own names. The page follows the rolls while it is open.

**Numbers on the ePlayer**

- A new conTimbre instrument gets the number after the last one, as before.
- An instrument that went and comes back gets **the number it had**, when that is free still: a voice put on the synth and back on conTimbre, an undo, or an instrument taken away with the × while a voice still plays on it. The orchestra in the ePlayer is set up by number, so a voice that comes back should find its sound.

**Where it is kept.** What a voice plays on is kept with the snippet in the project, like its engine; bach's file holds the voice's name only. A roll written out for ScAst therefore says nothing about instruments: there a voice is what its name says.

**Your projects from before this stage.** The instruments that your snippets use are looked after from now on: they follow their voices and keep their numbers. What stood in a list unused (typed ahead, or left over from 7a) stays where it is, because Maket cannot tell which of the two it is: the × clears what you do not want.

**The engine.** An instrument is a name on an engine: "lead" on the synth and "lead" on conTimbre are two instruments. A voice that changes engine by its tag goes to the instrument of the same name on the new engine (made if it is not there), and the one it leaves goes if Maket made it and nothing else uses it. The Engine column of the page is not changed by a click: moving an instrument, with all its voices in all snippets, to another engine at once is asked in the checklist, not built.

Not in this stage: the ePlayer's address in the project and "by pitch" per instrument (7e).

### Testing stage 7b

1. `git pull`, then `./build.sh tests` should end with "All 414 checks passed"; please push the report. Section 35 has seven new rows.
2. The checklist of stage 7b in the Claude doc "Maket — step 4: sign-off checklists", under "Step 7: the instruments".

Tried on the virtual screen here, with the closing project: "Instrument" in a voice's menu (the lower organ staff pointed at "organ": the tag read "soundfont: organ", the instrument "organ low" went from the list); that voice renamed to "pedal" (it kept "organ"); the synth's voice renamed (its instrument took the new name; undo and redo took it back and forth); the instrument "cello" renamed on the page (the open roll's tag read "conTimbre: violoncello" at once); the small tags with their corner; the project closed and opened again (the choices were there); and, from the menu of a tag, the synth's voice pointed at "organ" on the soundfont (the question about the slots came, "Keep them" was answered, undo put the voice and its instrument back). Not tried there: the build surface, a project from before this stage, and anything by ear.

### After the test of 7b (12 Dec)

All 17 rows came back "OK". The five questions: the rule for a renamed voice, the tag's wording and the numbers of new and returning conTimbre instruments stay as built ("Your suggestion"); a roll written out for ScAst keeps naming voices only, to be looked at again with the export of step 15. **Moving an instrument with all its voices to another engine from the list is "not needed and not preferred"**: it is not built, and a click on an instrument's Engine keeps doing nothing. With this, point B of the step-7 layout (a voice plays on an instrument) has been seen in action and stands.

One fault showed on the Mac and not here: a check of 7b read a list after the list was gone (a fault of the check, not of Maket). It was corrected the same morning, and since then every stage's checks are also run once here under a memory checker (AddressSanitizer on Maket's own code and the checks), which catches this kind of fault on Linux too.

## Using stage 7e

Two settings of conTimbre move to where they belong. (Stages 7c and 7d were dropped on 10 Dec, so 7e follows 7b.)

**The ePlayer's address is the project's own**

- Until now the host and the port of the ePlayer were preferences of the Mac. From this stage a project keeps them itself, in its `project.json`, so that a project carries its address to another Mac.
- **Utilities > Instruments** shows it above the list: "The conTimbre ePlayer of this project listens at 127.0.0.1, port 46001". A click on it asks for a host and a port; they count from the next Play, in the snippets and on the build surface.
- A project that has no address yet gets the Mac's preference when it is opened: a new project, and each of your projects from before, the first time you open it in this stage. The library says so once, in the bar under the snippets. Nothing changes in what you hear.
- The two preferences under "conTimbre ePlayer (OSC)" stay. They are what a new project starts with, and what a roll outside a project and the test pages use. Changing them no longer changes a project that has its own address.

**By number or by pitch, per instrument**

- By number stays the standard, as decided on 23 Nov: every note goes to the ePlayer with a number of its own (`ctnote`, `ctdynamic`, `ctglissando`, `ctnoteoff`), so two sounding notes of one pitch are two notes.
- A conTimbre instrument can be set to **by pitch**, the way ScAst plays: `noteon`, `dynamic`, `glissando` and `noteoff` with the voice and the pitch. In the list the column "Notes / level" shows "by number" or "by pitch" for an instrument on conTimbre (for one on the synth or on a soundfont the same column shows its level). A click opens a menu with the two.
- The voice of the ePlayer is the same either way: an instrument on number 3 plays on the voice named `voice3`, and `program` and `gain` go there as before. So the orchestra in the ePlayer needs no change when you switch.
- What differs by pitch: the target of a level curve is sent from 0 to 127 (by number it is from 0 to 1); and two sounding notes of one pitch on one instrument are one note to the ePlayer, so the second note-off ends both and a curve reaches both. That is the reason by number is the standard.
- The choice is the instrument's: every voice that plays on it, in every snippet and on the build surface, goes that way. It counts from the next Play. An instrument set to by pitch counts as set by hand, so it stays in the list when unused.
- When playing stops, the notes that sound are ended each in its own way (by number, or by voice and pitch), and `all_notes_off` follows as before.

Not in this stage: the orchestra file with the instrument (step 14), and the synth's further timbres (7f, after a talk).

### Testing stage 7e

1. `git pull`, then `./build.sh tests` should end with "All 418 checks passed"; please push the report. Section 35 has four new rows.
2. The checklist of stage 7e in the Claude doc "Maket — step 4: sign-off checklists", under "Step 7: the instruments".

Tried on the virtual screen here, with the closing project: the project got the preference's address when it was opened, and the library said so; the address line and its window; "by pitch" from the menu of the list. Then, with a small listener program in the place of Max: the project's port set to 3000, the snippet played, and the messages arrived on port 3000 and none on 46001, the cello's notes as `noteon voice1 <pitch> <velocity>`, `dynamic voice1 <pitch> 127. 750.`, `glissando voice1 …` and `noteoff voice1 <pitch>`; stopped in the middle, `all_notes_off` came. Not tried here: the ePlayer itself (what by pitch sounds like, and that it takes the commands as the listener did), the build surface on screen, and a project on a second Mac.

### After the test of 7e (12 Dec)

All 13 rows came back "OK", and the three questions "As built": one column "Notes / level", a project from before gets the preferences' address at its first opening, and the address is set on the page Instruments only.

The talk on the synth's further timbres was answered the same day (the table "Stage 7f" in the sign-off doc):

- **Which:** Mikrolab's three (bell, reed, pluck) "plus add indeed an organ-like soft hum and a soft pad". So five.
- **How a note asks for one:** by its name in slot 1, as suggested.
- **Whose recipe:** "Pick which one you see fit the best, starting from Mikrolab seems fine."
- **Slot 3:** "Bell: FM depth. Reed: hollow to buzzy. Pluck: round to metallic. Without a curve: 0.25 default."
- **Velocity makes the three brighter:** OK. **How long bell and pluck ring:** as suggested (no control of its own at first). **Exact pitch and glides:** OK. **The filter, and how it is tested:** as suggested.

## Using stage 7f

The synth had five waves (sine, triangle, saw, square, noise). It now has **five sounds** beside them. A sound is named in slot 1 exactly like a wave, lasts from note to note like a wave, and the inspector and the slot window offer all ten names.

| Name in slot 1 | What it is | Its colour (slot 3), from 0 to 1 |
|---|---|---|
| `bell` | Struck. Two sines of which one bends the other (FM) at a ratio that is no harmonic, so the partials are a bell's. It rings out by itself, low notes longer than high ones | The depth of the bending: from soft and round to hard and clangorous |
| `reed` | Held as long as the note | From hollow (the odd partials only, like a clarinet) to buzzy (every partial, like a harmonium) |
| `pluck` | Struck. All its harmonics at the start, darker as it rings out | From round (it darkens fast) to metallic (a partial off the harmonics comes in, and it stays bright for longer) |
| `organ` | Held. A soft hum of the harmonics 1, 2, 3, 4, 6 and 8, like flue pipes | From one soft stop to a fuller chorus |
| `pad` | Held. Three voices a few cents apart, so the sound breathes slowly | From dark and still to bright and wide (3 to 14 cents apart) |

- **The colour.** Slot 3 keeps its name "waveshape". On a wave it still leads from a sine to a saw; on a sound it is the colour of the table. **Without a curve the colour is 0.25.** A curve moves it along the note.
- **The velocity.** On bell, reed and pluck a louder note is also brighter, as on real instruments. On organ and pad, and on the five waves, the velocity is the level alone.
- **Pitch.** Every sound stands on the note's pitch to the cent, on the project's standard pitch, and follows its glide. None of them is made with a delay line. A quarter of the bell is always the plain pitch of the note, so that the note is heard for what it is while its partials clang.
- **How long they last.** Bell and pluck ring out by themselves: at middle C the bell falls to about a third in 2.8 s and the pluck in 1.5 s, lower notes longer, higher ones shorter. They stop at the note's end. Slot 2 (the level) still shapes them on top. A bell or a pluck that is played from its middle (Play from there) rings on from that moment; it is not struck again.
- **Their own fades.** The two preferences "Synth fade in" and "Synth fade out" stay what they are for the waves and the reed. A struck sound begins at once (3 ms at most). The organ speaks in 20 ms and ends in 80 ms at least. The pad swells in over 300 ms (less than half the note for a short one) and dies away over 450 ms. The bell fades over 150 ms when its note ends. A longer preference still counts.
- **The filter** (slots 4 to 6) works on the sounds as on the waves.
- **Level.** Reed and organ are as loud as a sine of the same note, and the pad is on the long run; bell and pluck begin a little under it and ring out.

**The recipes are made anew, not taken from Mikrolab.** I said I would read Mikrolab's code first. Its page can be read here only in slices of some 5,200 lines, without a way to search it; after two slices that held other parts of it I stopped, and since you had left the choice to me, I built the five sounds from what each is meant to be. They are of the same kinds as Mikrolab's but will not sound the same. If you want one of them closer to Mikrolab's, paste me its `INSTRUMENTS` part and I adjust it.

**To listen.** Every run of `./build.sh tests` leaves a small project in `Temp/written by Maket/Synth sounds by Maket`, with two snippets: "The ten sounds" (each wave and each sound on two notes, the name on the first only) and "Their colours" (reed, organ and pad on one long note each with the colour going from 0 to 1; bell and pluck on three notes at 0, 0.5 and 1).

### Testing stage 7f

1. `git pull`, then `./build.sh tests` should end with "All 427 checks passed"; please push the report. Section 10 has nine new rows.
2. The checklist of stage 7f in the Claude doc "Maket — step 4: sign-off checklists", under the talk on the timbres. It is mostly a matter of listening.

What could be measured is in the checks: the bell's partials, the ringing out, the reed's and the organ's partials, the pad's swell and its slow movement, each sound in tune and gliding, the colour, the velocity, the level, a high note without false tones. Tried on the virtual screen: the project to listen to opens, the inspector's list offers the ten names, both snippets play. **Nothing was listened to**: whether the five sounds are pleasant and useful is yours to tell, and I expect to adjust them after your ears.

### After the test of 7f (12 Dec)

All 18 rows came back "OK", by ear too, and the four questions as built: what the colour does on organ and pad, the recipes made anew, the sounds' own fades, and how long bell and pluck ring. "All OK so far" for the rest. So the five sounds stand as they are until use says otherwise.

## Stage 7g: the closing test of step 7

The plan's closing test for step 7 reads: "`mixed roll example 01h` plays with conTimbre and synth, audio alongside; solo and mute act in the ePlayer." Nothing new is built for it. It is the moment to try the whole of step 7 on a roll of ScAst's, with the ePlayer.

- **In code** the walk is section 36 of the checks: the mixed roll (18 voices) comes into a new project with the engines its MIDI channels stand for; its voices get their instruments; it is played (what goes to the ePlayer, what sounds inside Maket); the things of step 7 are used on it (numbers by hand, a level, one instrument for two voices, by pitch, a bell); voices are muted and soloed; a sound stands beside it on the build surface.
- **A project to open** is left by every run of the checks: `Temp/written by Maket/Closing project of step 7 by Maket`. It holds the mixed roll as it came in, a drone of eight seconds made by the checks, and a build surface with the drone on one track and the roll, one second in, on another.

**One small change came with it.** The first roll of a project lists every voice by its place, so that each conTimbre voice keeps the number of its place; the lines of the voices that do not play on conTimbre used to stay until the roll's first change, marked "no snippet". They are now left out at once when the roll comes in. In the mixed roll the three conTimbre voices L1a, L1b and L2a therefore come in on the ePlayer's voices 12, 13 and 16 (their places among the 18), and nothing else is listed for conTimbre. Whether they should rather count 1, 2, 3 is asked in the checklist.

### Testing stage 7g

1. `git pull`, then `./build.sh tests` should end with "All 432 checks passed"; please push the report. Section 36 is new, with five rows.
2. The checklist of stage 7g in the Claude doc "Maket — steps 4 to 7: sign-off checklists" (its title until 13 Dec: "Maket — step 4: sign-off checklists"): the plan's test with your ePlayer, and four questions that close step 7.

Tried on the virtual screen here: the project opens; the page Instruments shows the three conTimbre instruments on voices 12, 13 and 16, the four of the synth, the two of the soundfont and the voices of later steps, none unused; the build surface shows the two tracks with their blocks. With a listener program in the place of Max, playing the roll from the library sent its six notes as `ctnote` on the voices 12, 13 and 16, with their programs and level curves. **Not tried: playing the build surface.** The virtual machine's sound output has no clock of its own, so the surface, which goes by the sound's clock, stops at once there; what the surface plays is checked in code only. And nothing was listened to.

### After the test of 7g (13 Dec): step 7 is closed

Joost ran the plan's closing test with his ePlayer: every row OK, with the note that he tests further in daily use and reports what he finds. His four words on the questions: a first roll should count its conTimbre voices 1, 2, 3 (stage 7h, below); the sign-off doc is now titled "Maket — steps 4 to 7: sign-off checklists"; step 7 closes as it stands; step 8 begins with a layout for his review before anything is built.

**What step 7 built** (11 to 13 Dec, stages 7a, 7b, 7e, 7f, 7g, 7h): the project's list of instruments on its own page; a level per instrument on the synth and a soundfont; a voice plays on an instrument, which can be another than its own name, and several voices can share one; the ePlayer's address is the project's own; a conTimbre instrument can be addressed by pitch; ten sounds on the synth. **Named in the plan for step 7 and not built**, each by Joost's word or because it was not missed: moving an instrument with all its voices to another engine ("not needed and not preferred", 12 Dec); solo and mute per instrument (the roll's own and those of the surface's tracks are enough); a level for conTimbre or the open engine (set in the ePlayer and in Max); a delay and a tuning offset per instrument (the one "Synth timing" delay stays, and the project's standard pitch); more outputs than one stereo pair.

## Stage 7h: a first roll counts its conTimbre voices

Until now the first roll of a project listed every voice by its place, so a conTimbre voice kept the number of its place in the roll: in ScAst's mixed roll L1a, L1b and L2a played on the ePlayer's voices 12, 13 and 16. From this stage a first roll is treated as every later one: only its conTimbre voices get a number, in their order, so the three play on voices 1, 2 and 3.

- **New projects only.** A project that exists keeps the numbers it has; nothing is renumbered behind your back. A number can always be changed by hand on the page Instruments.
- **The step numbers in the interface follow the new order** (see below): on the Utilities tab Orchestra now says step 15, Capture step 14 and Quantize step 11; the empty Render tab says step 13.
- **Your orchestra file must agree.** The ePlayer's voice 1 has to hold the instrument that Maket's first conTimbre voice plays. For a roll that comes from ScAst with its conTimbre voices in front (the usual case) nothing changes; for a mixed roll with other voices in front, either the orchestra counts the conTimbre voices only, or you give them their old numbers by hand.

### Testing stage 7h

1. `git pull`, then `./build.sh tests` should end with "All 432 checks passed"; please push the report. No check is new: the row on the project's voices in section 15 (the build surface) and the note under the first row of section 36 changed with the rule.
2. The two rows of stage 7h at the end of the Claude doc "Maket — steps 4 to 7: sign-off checklists".

Tried here: the checks with both compilers, and the closing project of step 7 made anew, where the page Instruments shows L1a, L1b and L2a on voices 1, 2 and 3. Not listened to.

### After the test of 7h (13 Dec)

All four rows OK; counting a first roll's conTimbre voices from 1 is right for the pieces Joost starts now, and Maket is used for new projects only. With it the sign-off doc of steps 4 to 7 is complete.

## Step 12 is dropped (21 Dec)

On 21 Dec 2026, while stage 11d was being built, Joost dropped step 12, the BPF snippets: "I don't need the BPF-snippets, since we already have a 'curve B over the notes' command. Whatever work I need to do solely with curves, I can do in Trajet, which was build specifically for that." After step 11 the build goes on with step 13, the second part of the build surface. The steps keep their numbers. What waited for those snippets falls away with them: dynamics baked into a BPF snippet, and a curve editor that uses the curve generators of step 9 again.

The same day, at his request, step 13 was laid out in the proposal doc (section 17, after step 11): eight stages, 13a to 13h (the surface made comfortable, the proportion strip, the settings of a block of notes, warp, the voice map, containers, nesting and linking, the closing test), with points S1 to S12 for his word. Nothing of it is built before that.

He answered the points that afternoon and confirmed the outcome in the evening. Step 13 now has six stages, 13a to 13f: the proportion strip (one layer), the surface made comfortable, stretch for a block of notes as in Projet, containers, nesting and linking, the closing test. Left out by his word: warp and transposition on the surface (for a block and for a container), the voice map (a snippet played by other instruments is a variation, and so a snippet in its own right), a track's gain for notes, looping of sound, folders of tracks and a second surface. A change to a block is heard at the next play, not while playing. Gain and fades are for sound only. The proposal doc has the stage table, his answers, and the first layout with his comments.

## Live input and the orchestra generator leave the plan (22 Dec)

On 22 Dec 2026, with his test of stage 11d, Joost took two more things out of the plan.

- **Step 15, the custom engine, is built without live input.** Live input would have mixed the input pairs of an audio device (BlackHole or Loopback carrying Max's output) into Maket's output. It is not needed.
- **Step 16, the conTimbre orchestra generator, is set aside for now.** "If I would need to build contimbre-orchestra's algorithmically, I'll build another app for that purpose with broader functionality." Until then he makes his orchestra files his own way, and Maket uses them as it does now.

The steps keep their numbers. One thing follows from the first point: a capture to a sound file inside Maket (step 15, "if still wanted") would hold what sounds inside Maket, and not what the ePlayer plays.

## Step 11 is closed without a closing test (22 Dec)

On 22 Dec 2026, with his test of stage 11e (every row and call OK), Joost proposed to leave out stage 11f, the closing test, and to close step 11 there: "everything regarding quantising and xml-exchange with Dorico & Musescore will take much more testing than one closing test can tell. I'll need to slowly integrate this new system in my composition workflow. So far it seems to work well, but only time and multiple different projects can tell that." That is how it stands. Step 11 is closed with five stages built and tested (11a, 11a.1, 11b, 11c, 11d, 11e), and the build goes on with step 13. What his use brings up later about the quantizer, musical time or MusicXML is taken up when it comes, as a repair or a small stage of its own.

## The order of the steps from 15 Dec

On 15 Dec 2026, while testing stage 8e and starting a new piece in Maket, Joost changed the order once more: edition first, then interchange and sharing, then quantize; BPF snippets and the second part of the build surface follow. Nothing in the three steps that come first needs a step that now comes later. The custom engine, which shared a step with interchange and sharing, becomes a step of its own.

| From 15 Dec | Step | From 13 to 15 Dec | Before 13 Dec |
|---|---|---|---|
| 8 | Plugins and MIDI | 8 | 8 |
| 9 | Edition: editing commands and scripting | 10 | 16 |
| 10 | Interchange | part of 14 | 15 |
| 11 | Quantize, musical time and MusicXML export | 11 | 13 |
| 12 | BPF snippets | 9 | 11 |
| 13 | Build surface, second part, with a proportional ruler beside the time ruler, as in Projet | 12 | 9 |
| 14 | Render and freeze | 13 | 10 |
| 15 | Custom engine | part of 14 | 12 |
| 16 | The conTimbre orchestra generator | 15 | 14 |
| 17 | Sharing | part of 14 | 17 |

Later the same day Joost moved sharing out of step 10 to the very end, as a step after the whole first version: his colleagues are coders who can build Maket from a clone of this repository. Step 10 is interchange alone, with the bach shelf last in it.

Notes written from 13 to 15 Dec, the sign-off doc of step 8 among them, call BPF snippets step 9. The stages of steps 9, 10 and 11 are laid out in the proposal doc (section 17), with points for Joost's word; nothing of them is built before that.

## The order of the steps from 13 Dec (replaced on 15 Dec)

Joost uses Maket for his running composition work from 13 Dec 2026 and set the order of what is left by its use to him. The steps are numbered anew; older notes, sign-off docs and the build logs up to step 7 use the old numbers.

| New | Step | Old number |
|---|---|---|
| 8 | Plugins and MIDI | 8 |
| 9 | BPF snippets | 11 |
| 10 | Edition: editing commands and scripting | 16 |
| 11 | Quantize, musical time and MusicXML export | 13 |
| 12 | Build surface, second part, with a proportional ruler beside the time ruler, as in Projet | 9 |
| 13 | Render and freeze | 10 |
| 14 | Custom engine, interchange and sharing | 12, 15 and 17 |
| 15 | The conTimbre orchestra generator | 14 |

Each step has its own sign-off doc from step 8 on.

## Step 8: what was agreed (13 Dec)

Joost's words on the layout of step 8 (proposal doc, section 17, points A to P):

- **The plugins to design against:** OT Sine Player, NI Kontakt, Audio Modeling's SWAM instruments, UVI's player; Surge XT as a plugin both sides have.
- **As proposed:** a plugin or a port is chosen on the page Instruments, in the column "Plays on"; a plugin's settings are kept per instrument with the project; glides become continuous bend; a routing table per instrument, with slot 2 to controller 1 and slot 3 to controller 11 to begin with; a note without a curve sends nothing; Maket's own ports "Maket 1" to "Maket 4" beside the Mac's; a level per plugin instrument, one stereo output, no effects.
- **Three talks before their stages:** the microtone methods (before 8b); what slot 1 says, where Joost names a controller set once, a program change and a keyswitch note (before 8c); and whether plugins run inside Maket or apart from it, with every failsafe either way allows (before 8a).
- **The order:** the ports early. Since the hosting waits for its talk, the ports are built first: this stage, 8d. The stages keep the letters of the layout.

## Using stage 8d

A voice on the engine VSTi/MIDI was silent until now. From this stage it plays as soon as its instrument has a MIDI port.

- **Give an instrument its port.** Utilities > Instruments. An instrument on VSTi/MIDI shows "no MIDI port yet" under "Plays on". Click it: a menu offers Maket's own ports (Maket 1 to Maket 4), the MIDI outputs the Mac has now, the channel (1 to 16, once a port is chosen) and "No port". The choice is kept in the project.
- **Maket's own ports** are made by Maket the moment a project asks for one, and stay until Maket quits. Another program (Reaper, Max, a plugin's own standalone program) finds "Maket 1" among its MIDI inputs, as it found `scast_out_1` from the Max patch. Start Maket and open the project first, so that the port is there when the other program looks.
- **What is sent.** A note is a note-on with its velocity and a note-off at its end, on the key nearest to its pitch; a pitch exactly between two keys goes to the upper one. **Exact pitch is not there yet:** quarter tones sound on a neighbouring key and a glide is not played, until stage 8b (after the talk on the microtone methods). The curve of slot 2 (key M) goes out as controller 1 and that of slot 3 (key V) as controller 11, read every 10 ms and sent only when the value changes; a note without a curve sends no controller, so it stays where the last curve left it. Slot 1 and the lanes send nothing yet (stage 8c).
- **When.** The messages leave at the moment the ePlayer's commands leave, without the "Synth timing" delay that Maket's own sound gets: a receiver in Max is in time with conTimbre. A program that sounds faster or slower than the ePlayer is set right on its own side for now.
- **One key, one note.** A second note on a key that still sounds on the same channel ends the first there, as MIDI has it.
- **Play from anywhere, loop, stop** as for the other engines: a note that sounds where play begins is struck there, with its curve at the value of that moment; Stop ends every key that is down and sends "all notes off" to every port and channel in use.
- **On the build surface** the blocks of a snippet send their MIDI at the blocks' times.
- **What stays silent is said in one notice** after Play: instruments without a port, a port that is not open, a missing soundfont. (Before, the last of these hid the others.) On the page Instruments a port that could not be made or found says so in its row.

Not in this stage: plugins inside Maket; pitch bend; the routing table, slot 1 and the lanes; a second way to reach a port's channels per note.

### Testing stage 8d

1. `git pull`, then `./build.sh tests` should end with "All 441 checks passed"; please push the report. Section 37 is new, with nine rows: the messages a roll makes, their order and times, and the send thread, with a stand-in for the ports.
2. The checklist "Stage 8d" in the Claude doc "Maket — step 8: plugins and MIDI, sign-off checklists".

Tried on the virtual screen here: the page Instruments with its menu for a VSTi/MIDI instrument; the choice kept in the project's file; a play of ScAst's mixed roll with the notice of what stays silent. **Not tried: a real port.** The cloud machine has no MIDI system, so making "Maket 1" fails there (the row then says "the port could not be made", which is how that failure looks). Whether the ports appear in other programs on the Mac, and whether the notes arrive in time, only your Mac can show.

### After the test of 8d (13 Dec)

All rows OK on Joost's Mac: Maket's own ports appear in other programs, notes and controllers arrive. The MIDI comes slightly late against conTimbre, by an amount that depends on the receiving plugin; Joost adjusts that on the receiving side, and no delay per port is built. The channel after the port and 10 ms between controller values stay as they are.

His words on the talk "plugins inside Maket, or apart from it": the ports first, so that MIDI voices are usable through another host (done); then plugins inside Maket, behind one doorway in the code, with the four failsafes named; running plugins apart from Maket moves to a later stage at the end; after an unexpected close Maket asks first.

## Using stage 8a

An instrument on VSTi/MIDI can now play through a plugin that runs inside Maket, in place of a MIDI port.

**Finding the plugins.** Utilities > Instruments, at the bottom of the page: **Look for plugins**. Maket lists the Audio Units and VST3 plugins of the Mac and looks at each one that it does not know yet. This takes a while the first time (the line beside the button says how far it is) and can be stopped; what was found so far is kept, and a later look goes on with the rest. Maket does not look by itself at a start.

- *The helper.* Looking at a plugin means letting its code run for a moment, which is where plugins crash most. So each plugin is looked at by a helper: Maket's own program started a second time, without a window, for that one plugin. A plugin that crashes or keeps the helper busy for more than 90 seconds takes only the helper with it; it is **left out**, named with the reason under the button, and not looked at again until you press "Look again at the … left out".
- What was found is kept beside the preferences (`plugins-found.xml`), not in a project.

**Giving an instrument its plugin.** Click the instrument's "Plays on". The menu now begins with "A Plugin inside Maket": the instruments found, by maker, each with its kind (AU or VST3). Below it the MIDI ports, as before; an instrument has the one or the other. The row then says "plugin:" and the plugin's name, and beside it "loading…" until it is in.

- **Its window:** click "Plays on" again, "Open the Window of …". A plugin without a window of its own gets a plain panel of its dials.
- **Its level:** the column beside it, in dB (0 dB when nothing is set); click to change.
- **Its settings** (the sound you set in its window) belong to the instrument and are kept in the project's folder `Plugins`, one file per instrument. They are written when you close the plugin's window, before every Play, when the project closes and when Maket quits.
- **Every instrument has a plugin of its own:** two instruments on the same plugin are two copies, each with its own sound.
- **On another Mac** without the plugin the row says "not on this computer"; the instrument is silent and its kept settings are left alone.

**The notice after Play** now also names an instrument whose plugin is not loaded, and says "No port or plugin yet" for an instrument that has neither.

**What plays.** The same as on a port (stage 8d): notes on the nearest key with their velocity, slot 2 as controller 1, slot 3 as controller 11, on channel 1 of the plugin. **Exact pitch is still to come** (8b). The plugin's sound is Maket's own sound: it needs Audio on (Play turns it on), goes through the "Synth timing" delay as the synth does, and its notes land on their exact sample.

**When a plugin brings Maket down.** A plugin runs inside Maket, so a plugin that crashes takes Maket with it. What Maket does about it:

- Plugins are loaded one at a time, and before each one Maket writes down which. If it goes down while loading, the next start says so and names the plugin, and that plugin stays **switched off** for that instrument until you click its row (the column beside "Plays on") to try it again.
- After any unexpected end the next start **asks first**: it says what is known (the plugin that was loading; the plugin windows that were open) and offers the project that was open: "Open It", "Open It without Its Plugins", "Not Now".
- A project opened **without its plugins** shows a button "Load this project's plugins" on the page Instruments. Holding the Option key while a project opens does the same without a crash before.
- Your rolls are on disk after every change, and the plugins' settings as said above: a crash costs the open windows and no work.

Not in this stage: pitch bend (8b); the routing table, slot 1 and the lanes (8c); plugins apart from Maket (a later stage at the end).

### Testing stage 8a

1. `git pull`, then `./build.sh` and `./build.sh tests`; the tests should end with "All 445 checks passed"; please push the report. Section 38 is new, with four rows: the project's side, the rack that gives a plugin its notes at their sample, the transport's way to it, and the notes that name a plugin after a crash. **The first build takes longer than usual**: the code that hosts plugins is large.
2. The checklist "Stage 8a" in the Claude doc "Maket — step 8: plugins and MIDI, sign-off checklists".

Tried here, on the virtual screen, with a small test instrument of our own (a VST3 built outside the repository, the only plugin that machine has): the helper found it; it was chosen for an instrument, loaded, and showed its window; a dial was turned, Maket quit, and at the next start the dial stood where it was left; Maket was ended abruptly with the window open, and the next start asked first and named the window; the test instrument was made to crash while being loaded, Maket went down, and the next start named it and kept it switched off until it was asked for again; it was made to crash while being looked at, and was left out with the reason while Maket carried on. **Not tried:** any Audio Unit (they exist on a Mac only), any plugin of yours, and nothing was listened to.

### After the first build of 8a on the Mac (13 Dec)

The tests built and passed, but the app did not link: `Undefined symbols … _OBJC_CLASS_$_AUGenericView`. That is the plain panel macOS gives an Audio Unit without a window of its own; it lives in the Mac's CoreAudioKit framework, which the build did not name. (Trajet gets it through another JUCE module that Maket does not use; the cloud machine builds no Audio Unit code, so it could not show there.) The framework is now linked by name. Nothing else changed: `git pull`, then `./build.sh`.

### After the test of 8a (13 Dec)

With the framework linked the app built on Joost's Mac, and every row he tried was OK: his plugins are found, load, show their windows, sound, and keep their settings. His calls: a plugin's window opens only when asked; keys stay with the plugin's window while it is in front; looking only by the button, and 0 dB as a plugin's starting level, stay as built. (Rows 15 and 17, the forced quit and the Option key, have no verdict yet.)

One remark, built as stage 8a.1: a plugin needs a choice of MIDI channel as a port has, because a player such as Sine carries a different instrument on every channel.

## Using stage 8a.1

- **A channel for a plugin.** In the menu of "Plays on", "On channel" now works for an instrument with a plugin as it does for one on a port: Maket sends its notes and controllers into the plugin on that channel. The row shows it: "SINE Player, ch 3".
- **One plugin for several instruments.** The same menu has "The Plugin of Another Instrument": it lists the instruments that have a plugin of their own. An instrument that chooses one plays through that plugin, on its own channel, in place of a port or a plugin of its own. So one Sine Player, loaded once for the instrument "violin" on channel 1, can also play "viola" on channel 2 and "cello" on channel 3. The row says "plugin of violin, ch 2".
  - The plugin, its window, its settings and its level stay with the instrument that owns it; the others' menu opens the same window.
  - A sharing instrument gets the lowest channel that nobody on that plugin uses yet; "On channel" changes it.
  - When the owner's plugin goes (another plugin, "No Plugin", a port, or the instrument itself is taken away), the instruments that played through it have none and are silent, and say so. When the owner is renamed they follow.
- Exact pitch is still to come (8b); its talk is laid out in the proposal doc under "Before stage 8b".

### Testing stage 8a.1

1. `git pull`, then `./build.sh` and `./build.sh tests`; the tests should end with "All 446 checks passed"; please push the report. One row is new in section 38.
2. The checklist "Stage 8a.1" in the Claude doc "Maket — step 8: plugins and MIDI, sign-off checklists".

Tried here on the virtual screen with the test instrument: the channel in the menu and in the row, a second instrument playing through the first one's plugin, and what the project's file keeps. In code: both instruments' notes reach the one plugin, each on its channel. Not tried: a plugin that really holds different instruments on its channels, which only your Sine Player or Kontakt can show.

### After the test of 8a.1 (14 Dec)

All rows OK on Joost's Mac; playing through another instrument's plugin, and the plugin staying with the instrument that chose it first, are "OK as is".

The talk on exact pitch (proposal doc, "Before stage 8b") has his words. The table of his plugins is right: the bend range of the Sine Player and of UVI is 2 semitones each way, Kontakt's differs per library, and Spitfire's BBCSO takes no bends, so it gets no microtuning. The four ways are taken, with a fifth of his own (the bend written by hand in a lane). Built in two stages: 8b.1 (this one) and 8b.2 (a channel per deviation with glides, and MPE). A keyswitch will be written by its MIDI note number only (stage 8c).

## Using stage 8b.1

The Instruments page (Utilities) has a new column, **Exact pitch**, for instruments on VSTi/MIDI. Click it for the menu. An instrument has one of four ways:

- **Nearest key: no bend.** As before. For tempered music, or an instrument that is tuned inside the plugin. Maket sends no bend at all.
- **One channel: a bend before each note.** For a single line (a SWAM instrument, any solo voice). The note is played on the nearest key and a bend for what is left goes just before it. A glide is a bend that moves along the note, read every 5 ms.
  - Notes that sound together on the channel share its bend. A note that is bent by another one gets a mark (below).
  - A glide reaches as far as the bend range from the key that is played. Where it does not fit from its own key, Maket plays a key between its start and its end: C to E on a range of 2 semitones is played on D, bent from 2 semitones down to 2 up. A sampled instrument then plays D's sample. A glide wider than twice the range stops at the range, and the note gets a mark.
- **Fixed channels.** A row of channels from the instrument's channel on, each with a deviation in cents that you write down: "0 50" is two channels for quarter tones, "0 25 50 75" four for eighth tones. A note goes to the channel whose deviation fits it; its controller curves go with it. Load the same sound on each of these channels in the plugin.
  - Maket sends each channel's bend once at the start of a play. Switch "Send each fixed channel's bend" off when you tuned the channels inside the plugin: then no bend is sent and any deviations can be written.
  - A note whose deviation has no channel plays on the nearest one and gets a mark. A glide is not played on fixed channels and gets a mark.
  - "Plays on" shows the row: "Maket 1, ch 2–5".
- **By hand: the bend as it is written in a lane.** You name a lane (slot 30 to begin with). Maket plays the nearest key and sends what you wrote in that lane as the bend: the middle of the lane is no bend, its top and bottom are the bend range. The slot window shows the lane in cents ("ct": −200 to +200 on a range of 2 semitones), so a point at +50 is a quarter tone up. One point is the bend before the note; a curve is a bend that moves; a note with nothing in the lane sets the bend back to none. Nothing is marked here.

Under the ways, the same menu has:

- **The instrument's bend range**, 2 semitones each way to begin with. It must be the same as the instrument's own. Maket sends the standard message that sets it at the start of a play, which some instruments follow; "Send the bend range" switches that off.
- **A bend goes ahead of its note by…** As a rule 10 ms on a port and none in a plugin (where it lands on the note's own sample, just before it). Set it by hand for an instrument that needs more or less.

**Rows of channels.** When an instrument joins another's plugin it gets the first channel after which its whole row is free. Maket never moves a channel by itself afterwards. When two rows on one port or plugin run into each other, both say "overlaps:" and the other's name, and the page says what to do; nothing is moved. A row that would run past channel 16 is refused.

**The mark.** A note that cannot be played with its exact pitch has a small orange triangle above its head in the roll. Select it: the inspector says why under "Exact pitch" ("shares its channel's bend with another note", "glide wider than the bend range", "no channel with this deviation", "a glide is not played on fixed channels"). Nothing in the roll is changed. The marks follow the instruments: change an instrument's way and they are found again.

When an instrument's way is changed, Maket sends "no bend" to its channels at once, so that none is left bent by the way it had before.

Still to come in 8b.2: a channel per deviation (notes and glides find a free channel by themselves), and MPE.

### Testing stage 8b.1

1. `git pull`, then `./build.sh` and `./build.sh tests`; the tests should end with "All 454 checks passed"; please push the report. Section 39 is new.
2. The test run leaves a project to open: `Temp/written by Maket/Exact pitch by Maket`. Its roll has a voice for each way, all to the port "Maket 1" (one channel on channel 1; fixed channels 0 and 50 on 2 and 3; by hand from slot 30 on channel 4; the nearest key on 5), and four notes that carry the mark.
3. The checklist "Stage 8b.1" in the Claude doc "Maket — step 8: plugins and MIDI, sign-off checklists".

Tried here on the virtual screen: the column and its menu, the box for the fixed channels, the row of channels in "Plays on", an overlap and its notice, the bend range, what the project's file keeps, and the marks in the roll with their reason in the inspector. In code (section 39): the keys, channels, bends and their times for every way. Also seen: the lane of the voice "by hand" in its slot window, from −200 to +200 cents with the first note's point at +50. Not tried here: any sound (how an instrument answers a bend is yours to hear) and a real plugin.

### After the test of 8b.1 (14 Dec)

All rows OK on Joost's Mac. His calls: the mark can be a quarter larger (done); "Exact pitch" as a column of its own is fine; a wide glide on a key between its ends is fine; a glide read every 5 ms is "sufficiently smooth".

One thing put right on the way: by hand (the bend from a lane) nothing is marked, as the README said; notes with different bends that sound together were still getting the mark.

## Using stage 8b.2

The menu of "Exact pitch" has a fifth way, and a switch on it.

- **A row of channels.** You say how many channels the instrument has, from its own channel on (2 to 16), and load the same sound on each of them in the plugin. Maket then places every note by itself:
  - a note goes to a channel that is already bent so that a key there gives its pitch, whether that channel sounds or not. No bend is sent;
  - if there is none, it goes to a silent channel, which is bent first: the one that has been silent longest, so that a tail still ringing out is not bent;
  - a gliding note always takes a silent channel and has it to itself until it ends. Afterwards that channel serves the deviation the glide left it with.
  - With two channels and quarter tones the channels settle on "no deviation" and "a quarter tone" after one bend each, and hardly a bend is sent after that: the bach2midi set-up, found by itself. Unlike fixed channels, other deviations and glides are played too, as long as a channel is free.
  - When no channel is free, a note plays on the channel whose bend is nearest to what it needs, without a bend of its own (and a glide without its glide), and gets the mark: "no free channel for this deviation", "no free channel for this glide". More channels in the row is the remedy.
  - All voices of one instrument share its row. "Plays on" shows it: "Maket 1, ch 6–9".
- **The row by the rules of MPE.** The switch under it, for instruments that know MPE (a SWAM instrument in its MPE mode, Falcon):
  - the row's first channel carries no notes; every note is alone on one of the others, the one that has been silent longest. A row of 9 from channel 1 gives 8 notes at once;
  - at the start of a play Maket tells the instrument how many channels for notes follow, and sets a bend range of 48 semitones on each (both unless "Send the bend range" is off). Switching MPE on sets the bend range here to 48; switching it off sets it back to 2;
  - more notes at once than channels: the note shares a channel and gets the mark "more notes at once than channels";
  - a note's controller curves go on its own channel, so two notes that sound together each keep their own curve. Which curve goes to MPE's pressure or controller 74 comes with the routing table (stage 8c);
  - MPE's own rule has the row begin on channel 1; Maket says so when it does not, and plays all the same.

### Testing stage 8b.2

1. `git pull`, then `./build.sh` and `./build.sh tests`; the tests should end with "All 456 checks passed"; please push the report. Section 39 has two new rows.
2. The project `Temp/written by Maket/Exact pitch by Maket` now has two more voices: "a row of 2" (channels 6 and 7 of "Maket 1") and "MPE" (a row of five from channel 1 of "Maket 2"). Seven notes carry the mark.
3. The checklist "Stage 8b.2" in the Claude doc "Maket — step 8: plugins and MIDI, sign-off checklists".

Tried here on the virtual screen: the two new lines of the menu, the box for the number of channels, the row in "Plays on", MPE switched on (bend range 48, the notice), the project's file, and the seven marks in the roll. In code (section 39): which channel, key and bend every note gets, and what a pass begins with. Not tried here: any sound, and an instrument that knows MPE.

### After the test of 8b.2 (14 Dec)

All rows OK on Joost's Mac. A note or a glide that finds no channel plays on the nearest one and is marked: fine as built. His SWAM instruments seem to need MPE set in their own settings; with "Send the bend range" on it seems to work, to be tried further.

Stage 8c is built in parts, each tested before the next: 8c.1 the routing table of the curves (this one), 8c.2 what slot 1 sends (keyswitch, program change, controller). The dials of a plugin itself, as a place a curve can go to, are not in 8c.1: they need a second way into the plugin beside MIDI, and are proposed as a part of their own after slot 1.

## Using stage 8c.1

On the Instruments page, under the list and the buttons, there is a panel: **The curves of "…"**. It shows the instrument on VSTi/MIDI that you clicked last in the list (a yellow bar at its left marks it).

- One line per curve slot that has a say: **slot 2**, **slot 3**, and every **lane** you add with "Add a lane…".
- **Where it goes** (click it): a controller (1, 2, 7, 11, 74 are offered, "Another controller…" takes any number), the channel's pressure, or nothing. As a rule slot 2 goes to controller 1 and slot 3 to controller 11, as before; a lane goes to nothing until you add it.
- **From and to** (click it): what the bottom and the top of the curve become, each 0 to 127. "0 127" is the whole range, "40 100" a part of it, "127 0" upside down.
- The cross at the right of a lane's line takes its route away.
- A note without a curve in a slot sends nothing for it: the controller stays where the last curve left it.
- The curve goes on its note's channel. On fixed channels, in a row and by MPE, two notes that sound together each keep their own curve. By MPE, the channel's pressure and controller 74 are the two things an instrument expects per note beside the bend.
- The lane that an instrument takes its bend from ("By hand" in "Exact pitch") is the bend, and is shown so here.
- Controllers 6, 38, 96 to 101 and 120 to 127 are refused: they carry the bend range and the channel's own commands.
- In the slot window of a note, a slot whose "from" and "to" you set is shown in those numbers.

### Testing stage 8c.1

1. `git pull`, then `./build.sh` and `./build.sh tests`; the tests should end with "All 458 checks passed"; please push the report. Section 40 is new.
2. In the project `Temp/written by Maket/Exact pitch by Maket`, the instrument "MPE" now sends slot 3 to the channel's pressure and lane 25 to controller 74, and the lowest note of its first chord has a curve in each.
3. The checklist "Stage 8c.1" in the Claude doc "Maket — step 8: plugins and MIDI, sign-off checklists".

Tried here on the virtual screen: the panel, choosing another instrument, the menu of where a slot goes, the box for from and to, "Add a lane…", and what the project's file keeps. In code (section 40): the messages a curve makes for every kind of route. Not tried here: any sound.

### After the test of 8c.1 (14 Dec)

All rows he tried are OK on Joost's Mac (by MPE for the single test he could do: he lacks good polyphonic MPE plugins and tests that further in use). The panel under the buttons is "fine as is". The dials of a plugin itself, as a place a curve can go to, come after slot 1 as a part of their own.

## Using stage 8c.2

Slot 1 of a note on an instrument on VSTi/MIDI now does something: it holds a **name**, and the instrument has a **list** that says what each name sends just before the note. So a roll reads "arco", "pizz", "con sord" whatever library plays it, and changing library means changing the list, not the notes.

**The list** is on the Instruments page, in the panel under the curves: "What slot 1 sends for …", for the instrument you clicked last.

- "Add a name…": the name, a colon, and what it sends, for example `pizz: key 25`.
- What a name can send, with commas between several:
  - `key 24`: a keyswitch, the key with MIDI note number 24, pressed just before the note and let go at once. Only numbers, no note names (Joost, 14 Dec). A velocity may follow, `key 24 64`, for libraries that read it; it is 100 otherwise.
  - `program 12`: a program change; `bank 0 3 program 12` with its bank (controllers 0 and 32) before it.
  - `cc 32 5`: a controller set once.
  - Every number goes out as it is written, 0 to 127.
- Click a line to change what the name sends; the cross takes the name away.
- "It goes ahead of its note by 10 ms": click for another lead. A keyswitch is let go half-way.
- "Take the list of another instrument…" copies a list; after that the two are changed apart.

**In the roll**: select a note and press T (slot 1). The names of the instrument's list are offered while you type. You can also write the commands themselves in slot 1, `key 24`, for a quick try without a list.

- **It lasts.** A note without slot 1 sends nothing: what the last note said still holds, across all voices of the instrument. The same name twice in a row is sent once. Play from the middle of a roll: Maket first sends what holds at that place.
- **A row of channels** (fixed channels, a row): what slot 1 sends goes to every channel of the row. By MPE it goes to the row's first channel only.
- **A name that is not in the list** sends nothing, and the note gets the orange mark; the inspector says why under "Not as written" (that line was called "Exact pitch"; it now also gives slot 1's reason).
- Special keyswitches that must be held you write as low notes in the roll, as before.
- The roll now shows numbers in slot 1 too: "key 24" stands whole above its note.

### Testing stage 8c.2

1. `git pull`, then `./build.sh` and `./build.sh tests`; the tests should end with "All 463 checks passed" (462 until the fault below was put right); please push the report. Section 41 is new.
2. The project `Temp/written by Maket/Exact pitch by Maket` has a seventh voice, "keyswitches" (channel 8 of "Maket 1"), with the names arco, pizz and trem in its list and in its notes; its last note says "flautando", which is not in the list, and carries the mark.
3. The checklist "Stage 8c.2" in the Claude doc "Maket — step 8: plugins and MIDI, sign-off checklists".

Tried here on the virtual screen: the list in the panel, "Add a name…" with its box, the project's file, the names offered in slot 1's window, the words above the notes and the mark. In code (section 41): what is sent, when, and on which channels. Not tried here: any sound, changing a line, the cross, the lead's menu and "Take the list of another instrument…" by hand (each is checked in code through the project).

### One failing check on Joost's Mac after 8c.2, and its cause (14 Dec, late)

One of 462 checks failed on Joost's Mac, every time he ran the tests: section 38, "A roll with one instrument on a plugin and one on a port…". It did not fail here. My first reading (the check reading two counters of the send thread at a bad moment) was wrong; his report, with every part of the row written out, showed the real cause.

**The fault, in Maket since stage 8a:** a message "for now" to a plugin (what Stop sends: the note-offs and "all notes off"; and "no bend" when an instrument's way changes) is given the time 0, so that it comes before everything that waits. Its place in the audio block was worked out from the distance between that time and the clock, which counts the milliseconds since the computer started. That distance was turned into a whole number before it was limited to the block, and it did not fit: for about 12 of every 25 hours since the Mac started, the message landed on the block's last sample in place of its first, and so after any note of that block. In use that means a Stop reaching a plugin up to one audio block late (some 5 to 10 ms) during those hours. It never showed here because the cloud machine is started fresh for every session, and it had passed on the Mac in five stages because of the hour at which the tests happened to run.

**Put right:** the place is limited to the block first (`Source/Engine/PluginRack.cpp`). A new check in section 38 plays a message for now with the clock at 10 minutes, 17 hours, 30 hours and 40 days after the start; run against the old code it fails at 17 hours and at 40 days, as on the Mac. 463 checks. The synth and the soundfont player work in clock times throughout and have no such step.

The row that failed keeps the two changes made while looking: it waits for the send thread's counters to add up, and a failure writes every part of the row into the report.

### After the test of 8c.2 (15 Dec)

All rows he tried are OK on Joost's Mac, with 463 checks after the fault of the plugin rack was put right. A keyswitch let go half-way is long enough for now (he tests it further in the coming days); velocity 100, program numbers as written, the mark on older rolls and the line "Not as written" are fine. Keyswitches that read a velocity wait for a library that has them.

## Using stage 8c.3

In the panel "The curves of …" on the Instruments page, the menu of where a slot goes has two more lines for an instrument that plays through a plugin (its own, or another instrument's):

- **A dial of the plugin**: the list of the dials the plugin lets a host turn, by the names the plugin gives them. A plugin with many dials shows them in groups of 40.
- **A dial of the plugin: turn it in the plugin's window…**: the plugin's window opens, the line says "turn a dial in the plugin's window…", and the first dial you move there is taken. Click the line again to give up.

Then:

- The line reads: the plugin's dial "Cutoff", 0 to 100 %. **From and to** are per cent of the dial's travel: "20 60" a part of it, "100 0" upside down.
- While a note with a curve in that slot sounds, the dial follows the curve, read every 10 ms and set before the audio block in which that moment lies. A note without a curve leaves the dial where it is. After Stop it stays where it was.
- A dial belongs to the plugin, not to a channel: where several notes sound together (a row, MPE), the last curve to speak wins. For something per note use a controller or the pressure.
- The plugin's window shows the dial moving only if the plugin redraws for changes from outside; most do.
- An instrument on a MIDI port has no dials: the two lines are not offered there, and such a route sends nothing.
- If the plugin is not loaded the list is empty and the menu says so. A route to a dial that the plugin does not have (another plugin was chosen since) does nothing.
- A plugin often lists a dial "Bypass" among its own: it is the plugin's, and silences it.

### Testing stage 8c.3

1. `git pull`, then `./build.sh` and `./build.sh tests`; the tests should end with "All 464 checks passed"; please push the report. Section 40 has one new row.
2. The checklist "Stage 8c.3" in the Claude doc "Maket — step 8: plugins and MIDI, sign-off checklists".

Tried here on the virtual screen with the test instrument: the list of its dials in the menu, choosing one, the line and its "0 to 100 %", the project's file; and a play of a note whose curve goes to the dial: the plugin's kept settings differ after no play, after 1.3 seconds and after the whole curve, so the dial was turned. In code (section 40): the settings a curve makes and what the rack does with them. Not tried here: turning a dial in a plugin's window to have it taken (the test instrument's window cannot be driven on the virtual screen), Audio Units, and any sound.

### After the test of 8c.3 (15 Dec)

All rows he tried are OK on Joost's Mac: his plugins show their dials, a curve turns one, and a dial is taken by turning it in the plugin's window. A dial set before its audio block, and a dial that keeps its place after the note, are fine as built.

## Stage 8e: the closing test of step 8

The plan's words for the end of step 8: "a plugin plays quarter tones and a glide with two controller curves". Nothing new is built for playing; this stage gives the test its material and closes what was left open.

- **A project to do the test with**, left by every test run: `Temp/written by Maket/Closing project of step 8 by Maket`. Its roll "Closing test of step 8" has:
  - on the voice "solo": a scale in quarter tones from C (eight notes, half a second apart, the first saying "arco" in slot 1), then a glide from D up three quarter tones over three seconds, with a rising curve in slot 2 and a swell in slot 3, saying "sul tasto";
  - on the voice "chord": C, E a quarter tone high and G an eighth tone high together.
  - The instrument "solo" is on one channel with a bend before each note (range 2 semitones), with the names arco (key 24) and sul tasto (key 26, cc 20 100) in its list for slot 1. The instrument "chord" has a row of four channels. Both go to the port "Maket 1" until you give them a plugin.
- **The same walk in code** (section 42 of the report): the roll is played through the transport into the plugin rack, where a made-up plugin writes down what it is given, block by block: the eight notes at their samples with their bends just before them, the glide as a rising bend while controller 1 rises and controller 11 swells, the chord on three channels of the row, a play from the middle of the glide, and a Stop.
- **Left open, now closed:** an instrument on VSTi/MIDI that loses its port or plugin keeps the channel it was given (it was 1 again after the project was reopened).

### Testing stage 8e

1. `git pull`, then `./build.sh` and `./build.sh tests`; the tests should end with "All 469 checks passed"; please push the report. Section 42 is new.
2. The checklist "Stage 8e" in the Claude doc "Maket — step 8: plugins and MIDI, sign-off checklists": the closing test by ear with one of your plugins, and the rows of earlier stages that have no verdict yet.

Tried here on the virtual screen: the project opens, and its roll shows the scale, the glide with its two curves and the chord, without a mark. In code: section 42. Not tried here: any sound, and a real plugin.

### After the test of 8e (15 Dec): step 8 is closed

All 469 checks passed on Joost's Mac, and every row he tried by ear with his own plugins was OK: the quarter-tone scale, the glide with its two curves, the keyswitches, a play from the middle and a Stop, and everything back after a restart. The rows of earlier stages that had no verdict (a forced quit with a plugin's window open; Option held while a project opens) "both turned out OK", and Pianoteq in MPE mode "seems to perform fine so far". One row has no verdict: the chord on a row of four channels. Plugins running apart from Maket stay at the end of the whole plan. **Step 8 is closed.**

## Using stage 9a: the Edition menu, the Edition panel, and the first commands on a curve

Step 9 brings the commands that change a whole curve, or many notes, in one go: the modules of EDITION in ScAst, the cage functions of BUILD, what is missing from bach.roll's messages, Trajet's tools for curves, and scripts. This stage builds the frame they all stand in, and the first seven commands.

**The frame.**

- **The Edition panel** stands beside the roll, at its right: Edition > Show the Edition Panel, or ⌘E. It lists the commands under their headings. A click chooses one: under the list stand its name, the ScAst module it comes from, what it does, and its settings. The panel shows in every roll that is open, and Maket remembers whether it was shown.
- **Apply** acts on the selected notes, and only on those (a selected voice counts as all its notes). With nothing selected nothing happens, and the roll's bar says so. A double click on a command in the list applies it too.
- **The slot.** A command on a curve changes ONE slot of the selected notes: the one the panel's "Slot" names. It follows the slot window that is open; otherwise it is the slot used last, or the first one a selected note holds a curve in. The list beside it says how many of the selected notes hold a curve there ("3 of 4"). Notes without a curve in that slot, and locked notes, are left alone; the line under Apply and the roll's bar say how many were changed.
- **One undo** takes a command back, whatever number of notes it changed.
- **The Edition menu** has every command, with the settings it would use ("Rotate the Values · 2 steps"). An item applies the command at once with those settings; they are changed in the panel. "Again" (⌘R) applies the command used last once more, to what is selected now.
- **Keys.** Every command has a line under Utilities > Keys and mouse, heading "Edition", without a key at first: give the ones you use a key of their own. A key applies the command at once, as the menu does.
- **As a new snippet.** With this ticked in the panel, the snippet that is open stays as it is and the result goes into a new snippet beside it in the library, named after the command ("phrase (reverse the values)"), which opens. Not ticked (the standard way): the notes are changed in place. In a roll opened from a file outside a project the tick is not offered.
- **What is kept:** the settings each command was last used with, the command used last, the tick and whether the panel shows, in `~/Library/Application Support/Maket/edition.json`.

**The seven commands on a curve in a slot.** The numbers are those of the test curve, which has five points at 0, 100, 300, 700 and 1000 ms with the values 0, 127, 32, 96 and 64 as ScAst counts slot 2.

| Command | In ScAst | What it does | The test curve becomes |
|---|---|---|---|
| Reverse the Values | `REV_Y` | The values change places, the last first. Every point keeps its time and the bend of its line. As Joost's own script "y-axis retrograde" | 64, 96, 32, 127, 0 at the same times |
| Reverse the Spacing | `REV_X` | The distances between the points change places, the last first. The values stay in their order | the same values at 0, 300, 700, 900, 1000 ms |
| Play the Curve Backwards | none | Both at once, and every line keeps its bend as it is heard backwards: the curve mirrored in time within the note | 64, 96, 32, 127, 0 at 0, 300, 700, 900, 1000 ms |
| Turn Upside Down | `INVERT_Y` | Every value mirrored, within the slot's whole range or within the curve's own lowest and highest (a choice in the panel) | 127, 0, 95, 31, 63 |
| Rotate the Values | `ROT_Y` | Every value moves to the point before it, the first going round to the end; so many steps, a negative number the other way | by 1: 127, 32, 96, 64, 0 |
| Rotate the Spacing | `ROT_X` | The distances between the points move one place earlier, going round; the values stay in their order | by 1: points at 0, 200, 600, 900, 1000 ms |
| Scale the Values | `SCALE_Y` | The curve's lowest value goes to "Lowest", its highest to "Highest", the others in proportion; typed in the slot's own unit | to 32 … 96: 32, 96, 48.1, 80.4, 64.3 |

**What is certain and what is not.** "Reverse the Values" follows Joost's own bell script. For the other modules I have their names and their common skeleton from my reading of the ScAst patch in November (the curve is split into times, values and bends, one of the three is changed, and they are put together again), but the patch itself is no longer on the cloud machine, so the exact wiring of each module could not be read again for this stage. The commands above are what the names and the skeleton say. Two things settle it: the test beside ScAst below, and the patch itself, if Joost attaches `ScAst v4 - main v1d.maxpat` and the folder `edition/slot editor/scripts` again. November's notes also name three modules the plan's list does not have: `INVERT_X`, `CONCAT_A+B` and the interpolation between the slot editors A and B; they are asked about for stage 9b.

**Not in this stage:** a seed for commands that use chance (none of the seven does; it comes with the first that does, in 9b); a preview before Apply (the slot window shows the result at once, and one undo takes it back).

### Testing stage 9a

1. `git pull`, then `./build.sh` and `./build.sh tests`; the tests should end with "All 479 checks passed"; please push the report. Section 43 is new.
2. The test run leaves a folder `Temp/written by Maket/Edition test of 9a by Maket` with three things: a project to try the commands in (`Edition project of 9a by Maket`), the test curve alone in one note for ScAst (`Edition test curve (for ScAst).txt`, slot 2 from 0 to 127), and what Maket makes of that curve with each command (`Maket's results on the test curve.txt`).
3. The checklist "Stage 9a" in the Claude doc "Maket — step 9: edition, sign-off checklists".

Tried here on the virtual screen: the panel beside the roll with ⌘E, a command chosen and its settings typed (a comma or a point for decimals), Apply on one note and on all, the slot window that stays open and shows the changed curve, "again" by its key, a double click on a command, the result as a new snippet that opens with its notice, the notice with nothing selected, and everything kept over a restart. Not tried here: the Edition menu in the Mac's menu bar (the virtual screen has no menu bar), a key given to a command under Keys and mouse, and any comparison with ScAst.

### After the test of 9a (15 Dec)

All 479 checks passed on Joost's Mac and every row he tried was OK. His words: a menu item or a key applying its command at once is "OK as is"; the names: "Plain names, textual references to ScAst can be discared"; the panel's place is OK, with "in the right upper corner maybe also a button that shows the editor", next to the buttons of the list and the inspector. The test beside ScAst could not be done as planned ("the different nature of the slot-editor in bach: it doesn't have a temporal value"); checking by hand "seems to show correct results". He put the ScAst patch into the repository (`Max/ScAst patches`), and wants `INVERT_X`, `CONCAT_A+B` and the A/B interpolation "if possible".

**What the patch says about the commands of 9a** (read on 15 Dec; section 44 of the report has it as a check). Every slot module of EDITION splits the curve into three lists (times, values, bends), changes one list, and puts the points together again by their place in the lists; bach then has them in the order of their times.

| Module | What it does to its list | Which makes it, in Maket |
|---|---|---|
| `REV_Y` | the values turned round | Reverse the Values, exactly |
| `ROT_Y` | the values rotated (`bach.rot`, to the left) | Rotate the Values, exactly |
| `INVERT_Y` | values through `bach.scale 0. 1. 1. 0.` | Turn Upside Down within the slot's whole range, exactly |
| `SCALE_Y` | values through `bach.scale 0. 1. min max` | Scale the Values **from the slot's whole range**: a choice added in 9b (the standard way stays "from the curve's own lowest and highest", as Joost tested it) |
| `REV_X` | the times turned round, paired anew with the values | the values of Reverse the Values at the same times, the bends travelling with their values |
| `ROT_X` | the times rotated, paired anew | the values of Rotate the Values the other way, the bends travelling along |
| `INVERT_X` | times through `bach.scale 0. 1. 1. 0.` | the times and values of Play the Curve Backwards. Maket hands each line's bend to the point it now leads to, so that the curve sounds exactly mirrored; the patch (and the script "full retrograde v1") leaves each bend on its point, which shifts the bends by one line |

So "Reverse the Spacing" and "Rotate the Spacing" are Maket's own: the patch has nothing that changes the distances between the points. They stay, as tested. `SLOT_DUMP` only fills the three lists and is no command.

## Using stage 9b: ten more commands, a seed, Curve B, and from slot to slot

**Changed in what 9a built.**

- **No word of ScAst in the interface.** The panel no longer names a module, and the lines under Keys and mouse carry the plain names only.
- **A button for the Edition panel** in the tab row at the top right, between the buttons of the list and the inspector: a window with a bar of three lines. It does what ⌘E does, and is grey on the tabs that have no roll.
- **Scale the Values** has a choice: "from the curve's own lowest and highest" (as it was), or "from the slot's whole range" (the patch's `SCALE_Y`).

**On one curve** (heading "A curve in a slot"):

| Command | Setting | What it does | The test curve (0, 127, 32, 96, 64 at 0, 100, 300, 700, 1000 ms) becomes |
|---|---|---|---|
| Shuffle the Values | Seed | The values in an order left to chance; every point keeps its time and bend (`SCRM_Y`; `SCRM_X` gives the same with the bends travelling) | seed 1: 32, 127, 64, 96, 0 |
| Shuffle the Spacing | Seed | The distances between the points in an order left to chance; the values stay in their order (Maket's own) | seed 1: points at 0, 400, 500, 800, 1000 ms |
| Repeat the Curve | Times | The curve so many times in a row, squeezed into the note (`REPEAT`) | twice: the curve from 0 to 500 ms and again from 500 to 1000 ms |
| Repeat in Rising Steps | Times | The same, each copy a step higher: the copies share the slot's range, the first at the bottom (`SERIES`) | twice: 0 to 63.5 in the first half, 63.5 to 127 in the second |
| Thin the Curve | Tolerance | Points are left out as long as the curve stays within the tolerance of what it was; the first and the last point stay (`REDUCE`; Trajet's "thin") | at 2 % all five stay; at the whole range two are left |

**Chance and its seed.** A command that uses chance shows its seed in the panel. The same seed gives the same result again, on any machine; "New" beside it takes another one. With several notes selected each note gets its own order from the one seed.

**Two curves** (heading "Two curves"). ScAst has three slot editors: the active one, A and B. Maket has the curves in the notes themselves, so it keeps one curve aside, **Curve B**:

- **Keep as Curve B** keeps the curve of the selected note (the first selected one that holds a curve in the slot). No note is changed. The panel says what Curve B holds and where it came from. It is kept over a restart, and it is kept free of its note and slot: it fits a note of any length and a slot of any range.
- **Join with Curve B** squeezes the note's own curve into the first half of the note and lets Curve B follow in the second half (`CONCAT_A+B`).
- **Morph towards Curve B**, with an amount: 0 % leaves the curve, 100 % makes it Curve B. When both have as many points, each point goes towards the point with its number, in time, value and bend (the patch's "interp A/B", which needs as many points in both). With other numbers of points the result has a point wherever either curve has one, at the blended height.

**From slot to slot** (heading "From slot to slot"): **Copy to Another Slot** and **Move to Another Slot** put the curve into another curve slot of the same note, chosen in the panel ("to slot 3 · …"), at the same places of the note and the same heights of that slot's range. What the other slot held is replaced; "Move" empties the slot the curve came from.

**Not built, and why.** `RANDOM_SLOTS` writes a number left to chance into slot 1 of every chord of the edit roll. In Maket slot 1 holds the name of the sound, so I do not know what it should become: a question in the checklist.

### Testing stage 9b

1. `git pull`, then `./build.sh` and `./build.sh tests`; the tests should end with "All 488 checks passed"; please push the report. Section 44 is new.
2. The project of stage 9a serves again: `Temp/written by Maket/Edition test of 9a by Maket/Edition project of 9a by Maket`.
3. The checklist "Stage 9b" in the Claude doc "Maket — step 9: edition, sign-off checklists".

Tried here on the virtual screen: the new button in the tab row showing and hiding the panel; the list of seventeen commands, which scrolls; "Shuffle the Values" with seed 1 and "Repeat the Curve" twice, each seen in the slot window; "Keep as Curve B" and the line that says what it holds; "Join with Curve B" on another note; "Copy to Another Slot" before and after a slot is chosen. In code: everything in section 44. Not tried here: the "New" button's result, the keys page, the Mac's menu bar, voices on conTimbre and VSTi/MIDI.

### After the test of 9b (16 Dec)

Joost: all checks passed (488 on his Mac), every row OK. His words on the open points: Curve B in the place of the editors A and B is OK; "Play the Curve Backwards" keeps Maket's way (the exact mirror); Thin's tolerance and the drawing on the button are OK; for the commands on values he also wants **the option of travelling bends**; and `RANDOM_SLOTS` **should be built**: "an important function to mimic improvisation; it should not write a number but a random sound's name from the available programs in that voice in slot 1 of every selected note". Both are in stage 9c.

## Using stage 9c: commands on notes, sounds by chance, bends that travel

**Changed in what 9a and 9b built.** "Reverse the Values", "Rotate the Values" and "Shuffle the Values" have a choice now: *the bends stay with their lines* (as they were, and still the standard way) or *the bends travel with the values*. With the second, every value moves together with the bend of the line that leads to it, which is exactly what the patch's `REV_X`, `ROT_X` and `SCRM_X` give. The panel's list scrolls to the chosen command also when its settings take more room.

**Commands on notes** stand under a new heading, "Notes". They change the notes themselves, so the panel asks for no slot. As before: they act on the selected notes (or the notes of a selected voice), a locked note is left as it is, one undo takes the command back, and "As a new snippet" puts the result beside the snippet that is open.

| Command | What it does | Its settings | In the patch |
|---|---|---|---|
| Play the Notes Backwards | The note that ended last begins first: every note begins as long before the end of the span as it used to end after its start. The glide of a note and the curves in its slots are turned round with it. A chord whose notes differ in length comes apart | Turned *within the span of the selected notes* (standard) or *within the whole roll*; *the markers stay* (standard) or *the markers in that span turn along* | `RETROGRADE`, which always turns the whole roll with its markers |
| Mirror the Pitches | Every pitch as far on the other side of an axis; a glide is mirrored with its note | *Around the pitch typed below* (in cents; 6000 is middle C), *around the first selected note*, or *around the middle of the selected notes* | `INVERSION_LIGHT`, around a typed pitch |
| Notes to One Gliding Note | The selected notes of a voice become one note: it begins as the first (its pitch, velocity and slots) and glides in straight lines, reaching every next pitch where that note began | *It ends where the last note ended*, holding the last pitch (standard), or *where the last note began* | "cents2bps" (`NOTES2BREAKPOINTS`), which ends at the last note's start and puts the new note an octave lower |
| Vary by Chance | Starts, pitches, lengths and velocities each moved by chance, by at most the amount given | Four amounts (ms, cents, ms, velocity; 0 leaves that one alone) and a seed | "randomize parameters", with its four switches and numbers |

Some things to know. In "Notes to One Gliding Note" a note that begins together with one already taken (the second note of a chord) is left as it is, a glide that a note had of its own is not carried over, and the patch's octave is not copied: tell me if it was meant. In "Vary by Chance" the notes of a chord keep one start; every note has its own throw for pitch, length and velocity; pitches move by whole cents, so they leave the tone grid ("Snap pitches" brings them back). What one amount gives does not depend on the others: with the same seed the velocities come out the same whether or not the pitches are varied too.

**Sounds by Chance** (heading "Sounds") is what `RANDOM_SLOTS` ("random articulations") becomes. Every selected note gets a sound's name in slot 1, drawn by chance.

- **From which sounds.** The field "From these sounds" takes names with commas between them: `clbat, pizz, pizz cl, pizzBartok`. A name of two words stays one name. A name typed twice comes twice as often. Left empty, the sounds are drawn from all that the note's voice offers: the same list the slot window of slot 1 offers (on conTimbre the programs seen in the project for that instrument, on VSTi/MIDI the instrument's list of sounds, on the synth its ten sounds, on a soundfont its presets). The button **List all** fills the field with that list, to take out what is not wanted.
- **Repeats.** *A sound may come twice in a row* (standard), or *never the same sound twice in a row*.
- **Seed.** The same seed gives the same row of sounds again; "New" throws again.
- The notes are gone through in time, voice by voice. With several voices selected and nothing typed, each voice draws from its own sounds; notes of a voice that offers none are left alone, and the notice says so.

In the patch the list of names was typed into a slot editor and the whole edit roll got them; here the list is typed in the panel (and kept for next time), and the selected notes get them.

**Where the rest of the patch's menu goes.** "rotate" (`cage.rot`), "apply vel env", "apply tempo env", "transpose", "frequency shift" and "rubato repetitions" are cage functions and come in 9d; "chords 2 single notes" (bach's `explodechords`) comes with the missing bach messages in 9e; "dyn2vel" and "dyn2mod selection" are in Maket since step 4.

### Testing stage 9c

1. `git pull`, then `./build.sh` and `./build.sh tests`; the tests should end with "All 498 checks passed"; please push the report. Section 45 is new.
2. The test run leaves a project to try the commands in: `Temp/written by Maket/Edition test of 9c by Maket/Edition project of 9c by Maket`, with the snippet "Edition test of 9c". Its voice "line" has C5 at 0 s, D5 at 1 s with a glide, E5 at 2.5 s with a curve in slot 2, a chord of a short and a long note at 3.5 s and a locked note at 5 s, with markers at 0.2, 1.8 and 2.9 s. Its voice "sounds" has 24 short notes, on Maket's own synth, so that "Sounds by Chance" can be heard at once.
3. The checklist "Stage 9c" in the Claude doc "Maket — step 9: edition, sign-off checklists".

Tried here on the virtual screen, in that project: the two new headings in the list; "Sounds by Chance" with "List all" (the synth's ten sounds filled in) and Apply on everything (29 notes changed, the locked one left, the names showing behind the notes); "Play the Notes Backwards" on everything; "Notes to One Gliding Note" on the voice "line"; "Vary by Chance" on the voice "sounds" with amounts typed in three fields; "Mirror the Pitches" around the middle of the selected notes; undo after each. In code: everything in section 45, among it the bends that travel. Not tried here: the sound of any of it, the Mac's menu bar, a conTimbre or VSTi/MIDI voice (their lists of sounds come through the same code as the slot window's), the markers turning along on screen, "As a new snippet" with a command on notes.

### After the test of 9c (16 Dec)

Joost: all checks passed (498 on his Mac), every row OK. On the open points: "Play the Notes Backwards" keeps Maket's way and leaves the markers where they are unless chosen otherwise; "Notes to One Gliding Note" stays as built, the octave in the patch being a bug there; the others "your suggestion". And a wish: **for operations by chance, two versions of Apply**: one as it works now, and a second that applies with a new seed, "so you don't have to click new seed always for a new aleatoric result". It is in stage 9d.1.

## Using stage 9d.1: time and pitch by an amount, and "Apply with new seed"

**Apply with new seed.** When the chosen command uses chance (Shuffle the Values, Shuffle the Spacing, Vary by Chance, Sounds by Chance), the panel shows two buttons side by side: **Apply**, as before, and **Apply with new seed**. The second takes a new seed first and then applies, so the seed shown in the panel is always the one the result came from: plain Apply (after an undo) gives that same result again. The Edition menu has "Again with a New Seed" for the command used last, with the key ⇧⌘R (changeable under Utilities > Keys and mouse); ⌘R stays "again, as it is set".

It applies to the notes as they are at that moment. For "Sounds by Chance" and the two shuffles every press simply gives another throw. "Vary by Chance" pressed several times moves the notes further and further from where they began, each throw starting from the last: ⌘Z first if the throw before should not count.

**Time and pitch** is a new heading in the panel and the menu, with five commands on notes. Each takes an amount that is typed; a negative amount goes the other way. They follow the cage functions the patch uses, on the selected notes where the patch takes a whole roll.

| Command | What it does | Its settings | In the patch |
|---|---|---|---|
| Stretch in Time | Starts and lengths of the selected notes stretched or squeezed, from the start of the first of them. A glide keeps its shape along its note; a curve in a slot is stretched with its note | *To a percentage* (100 % changes nothing) or *to a length* in ms (the span from the first start to the last end becomes that long) | `cage.timestretch` in BUILD, where the factor comes from the block's length |
| Move in Time | The selected notes begin that much later (earlier with a negative amount). Nothing can begin before the start of the roll: the first note stops there and the others keep their distances | An amount in ms | `cage.offset` in BUILD |
| Transpose | That many cents higher (lower with a negative amount). 100 is a semitone, 50 a quarter tone, 25 an eighth tone; any number is taken | An amount in cents | `cage.transp` in BUILD |
| Shift the Frequencies | Every pitch moves by the same number of Hz. Low notes move further on the staff than high ones, so intervals change; the results lie off the tone grid. A glide is shifted point by point | An amount in Hz | `cage.freqshift` in EDITION, there along a curve |
| Rotate in Time | The selected notes go round a circle of time: with a positive amount each begins that much earlier, and one that would begin before the start of the circle comes in at its end. Lengths stay | An amount in ms; *within the span of the selected notes* (standard) or *within the whole roll* | "rotate" (`cage.rot`: positive rotates left) |

Some things to know. For "Shift the Frequencies", A5 is the project's standard pitch (442 Hz in a new project): the patch's `cage.freqshift` has 440 Hz unless told otherwise. In "Rotate in Time" the circle is the span from the first start to the last end as it is at that moment; a note that comes to stand near the end keeps its whole length (cage cuts the roll at the end of the circle), so rotating back by the same amount does not always give the notes as they were: ⌘Z does. Arrow keys and drags already move and transpose by steps; these commands are for amounts no step gives, and for use in saved commands and scripts later in this step.

**Still to come in 9d.2:** the same along a curve: velocities ("apply vel env"), speed ("apply tempo env", the warp), transposition and frequency shift following a curve over the span of the selection, with Curve B as the curve; and "rubato repetitions" (`cage.agogics`).

### Testing stage 9d.1

1. `git pull`, then `./build.sh` and `./build.sh tests`; the tests should end with "All 505 checks passed"; please push the report. Section 46 is new.
2. The project of stage 9c serves again: `Temp/written by Maket/Edition test of 9c by Maket/Edition project of 9c by Maket`.
3. The checklist "Stage 9d.1" in the Claude doc "Maket — step 9: edition, sign-off checklists".

Tried here on the virtual screen, in that project: the new heading with its five commands; the two buttons for "Sounds by Chance"; "Apply with new seed" pressed twice (another seed and another row of sounds each time, the seed shown in the panel and in the notice); the same by its key; "Stretch in Time" to 150 % and "Transpose" by -350 cents on the voice "sounds", each with the amount typed. In code: everything in section 46. Not tried here: the sound of any of it, the Mac's menu bar, "Move in Time", "Shift the Frequencies" and "Rotate in Time" on screen.

(The cloud machine these stages are built on was set up anew on 16 Dec; nothing in the repository depends on it.)

### After the test of 9d.1 (16 Dec)

Joost: all checks passed (505 on his Mac), rows 1 to 12 and 15, 16 OK; "Apply with new seed" working on the notes as they are "can stay as is"; ⇧⌘R OK; the other calls "your suggestion". One thing was not as it should be, **the rotation**: "the selection should rotate circular, relative to a point within itself; that means it should always start at the same timepoint, and the bit of note that is cut off at the end, should appear back in the beginning as a new note with the same pitch as the cut off one and the length that was cut off", with three screenshots of the patch's "rotate". Stage 9d.2 rebuilds it so.

## Using stage 9d.2: the rotation that cuts, repetitions faster or slower, and time and pitch along Curve B

(Note names in these sections are Maket's and bach's: middle C, 6000 cents, is C5, and the A of the standard pitch, 6900 cents, is A5. The sections of 9c and 9d.1 above were written with C4 for middle C at first; they are put right.)

**Rotate in Time, as it is now.** The circle of time stays where it is: it begins at the first start of the selected notes and ends at their last end (or it is the whole roll, when chosen), before and after. With a positive amount every note begins that much earlier; what falls off the start comes in at the end. A note that would reach across the end of the circle is **cut** there: its first part stays at the end, and the rest comes in at the very start as a note of its own, on the same pitch, as long as what was cut off. A glide is cut where it is (the second part begins on the pitch the glide had reached), a curve in a slot likewise; the sound named in slot 1 and the velocity go with both parts. The bar says how many notes were cut.

With "within the whole roll" this is the patch's "rotate" exactly: the five notes of Joost's screenshots (from 0.2 s on, in a roll of 2.75 s), rotated by 1000 ms, come out as in his picture, the second note in two parts (200 ms at the start, 300 ms at the end) and the silence before the first note turning along; rotated once more, as in his second picture. This is a check in section 47. Rotating back by the same amount puts every note where it was; a note that was cut stays in its two parts, one right after the other (⌘Z gives the one note back).

**Repeat, Faster or Slower** (heading "Time and pitch") is the patch's "rubato repetitions" (`cage.agogics`). The selected notes, as one cell from the first start to the last end, are repeated a number of times, one cell after the other, and the speed changes evenly from the first note to the last: an accelerando or a rallentando. The first cell begins where it began.

- **Times**: how many cells in all (4: the notes and three repetitions).
- **To a speed at the end**: 2 is twice as fast at the end as at the start, 0.5 half as fast, 1 gives plain repetitions.
- **To a length of the whole**: the length in ms that all the cells together must take; Maket works out the speed at the end and names it in the bar. (As in cage, two of the three numbers fix the third.)

The repetitions are new notes with everything the notes hold; all of them are selected afterwards. Notes that already stand where the repetitions come are not moved out of the way.

**Along Curve B** is a new heading with four commands. Each needs a Curve B ("Keep as Curve B", under "Two curves": any curve of any note serves). The curve is laid over the span of the selected notes, its left end at the first start and its right end at the last end, and every note takes what the curve says **at its start**. Two numbers say what the bottom and the top of the curve stand for; at first they are the ranges of the patch's slot editor.

| Command | What it does | Bottom and top at first | In the patch |
|---|---|---|---|
| Velocities along Curve B | Every velocity is multiplied by what the curve says (1 leaves it as it is). A velocity stays between 1 and 127 | times 0 to 2 | "apply vel env" (`cage.volume`, slot 4 of the slot editor) |
| Speed along Curve B | Time is warped: the curve is the speed at every moment. 2 is twice as fast there, so notes come closer and get shorter; 0.5 half as fast. Starts and lengths follow, and a curve in a slot is stretched with its note | 0.2 to 5 | "apply tempo env" (`cage.timewarp`, the curve as speed; slot 5) |
| Transpose along Curve B | Every note is transposed by what the curve says, in cents | -1200 to 1200 cents | "transpose" (`cage.transp`, slot 6) |
| Shift the Frequencies along Curve B | Every note is shifted by what the curve says, in Hz | -900 to 900 Hz | "frequency shift" (`cage.freqshift`, slot 7) |

Some things to know. A level Curve B at half height says the middle of the range: with the first ranges that is a velocity factor of 1, no transposition and no shift, but a speed of 2.6; for the speed, set bottom and top so that the middle is what is wanted (0.5 and 1.5, say). The first selected note begins where it began. In "Transpose along Curve B" a note moves as a whole, by the amount at its start; its own glide goes along as it is.

**Still open from the patch's menu:** "apply mod-env selection (midi / norm)", which lays one envelope over the selected notes and writes each note its piece into a slot. It comes with the curve tools in stage 9e, as "Curve B over the notes"; say if it should come sooner.

### Testing stage 9d.2

1. `git pull`, then `./build.sh` and `./build.sh tests`; the tests should end with "All 512 checks passed"; please push the report. Section 47 is new.
2. The test run leaves a new project: `Temp/written by Maket/Edition test of 9d by Maket/Edition project of 9d by Maket`, snippet "Edition test of 9d". Voice "line": the five notes of the screenshots (E5, F5, G5, A5, B5 from 0.2 s on, half a second each). Voice "cell": C5 and D5, a quarter of a second each, from 1 s. Voice "three": A5 three times, a second each. Voice "curve": one long low note whose slot 2 holds a straight line from bottom to top, to keep as Curve B.
3. The checklist "Stage 9d.2" in the Claude doc "Maket — step 9: edition, sign-off checklists".

Tried here on the virtual screen, in that project: the list with "Repeat, Faster or Slower" and the heading "Along Curve B"; "Rotate in Time" by 1200 ms on the voice "line" (six notes afterwards, still from 200 to 2750 ms, the bar naming the cut); "Keep as Curve B" on the note of the voice "curve"; "Velocities along Curve B" on the voice "three" (velocities 1, 67, 127 in the inspector); "Repeat, Faster or Slower" on the voice "cell" (eight notes, each shorter than the one before). In code: everything in section 47, among it the numbers of the screenshots. Not tried here: the sound of any of it, the Mac's menu bar, the other three commands along Curve B on screen, undo in this stage.

### After the test of 9d.2 (17 Dec)

Joost: every row OK, the calls OK as built. For 9e: "not needed: glissando (I will use our existing 'notes to one gliding note', it's exactly doing the same), 'select by condition' (only appears in the composition process in earlier stages when still sketching in OpenMusic or Max) and merge (I will use the existing 'align in time and merge into one chord'). Needed: slice, chord to single notes and Trajet's curve tools - maybe that can all go in one build?" It can: stage 9e has them, with "Curve B over the Notes", which he had agreed to for this stage.

## Using stage 9e: cut notes, chords to single notes, Trajet's curve tools, Curve B over the notes

**Cut the Notes** (heading "Notes") is bach's slice, with more ways to say where. A cut makes two notes of one: the first ends at the cut, the second begins there, on the same pitch. A glide is cut where it is (the second piece begins on the pitch the glide had reached), a curve in a slot too; the sound named in slot 1 and the velocity go with every piece. All pieces are selected afterwards.

| How | What is cut |
|---|---|
| at the playhead (standard) | every selected note that sounds where the playhead stands. Click in the ruler to put the playhead, select, apply |
| at the time typed below | the same, at a time in ms from the start of the roll |
| into equal parts | every selected note into so many pieces of the same length |
| every so many ms | every selected note on a grid that begins at the first selected start, so that the cuts of all the notes fall together |

No piece is shorter than 1 ms; a cut just at a note's start or end cuts nothing. The notes of a chord are cut together and stay chords.

**Chords to Single Notes** (heading "Notes") is bach's explodechords, the patch's "chords 2 single notes": every selected note that stands in a chord with others gets a chord of its own at the same time, so that the notes can be moved, timed and trimmed one by one. Nothing sounds different. A note that stood alone already stays as it is.

**Smooth the Curve** (heading "A curve in a slot") is Trajet's smooth: every value between the two ends becomes a quarter of each neighbour and half of itself, so that corners get rounder; "Times" does it that often in one go. Times and bends stay.

**Three commands that draw a curve** (same heading) are Trajet's generators, baked to points at once. They write into the slot of every selected note **whether the note held a curve there or not**, in the place of what was there; the panel's Slot box says which slot. "Lowest" and "Highest" are heights in the slot's own numbers.

| Command | What it draws | Its settings |
|---|---|---|
| Draw a Wave | Trajet's LFO: a sine (it begins at the bottom), a triangle, a square, a saw going up or going down | Shape; Cycles a second; Begins at (so many % into the cycle); Lowest, Highest |
| Draw by Chance | Trajet's random: values left to chance, in steps (each held to the next), rounded into each other, or as a slow drift | Mode; Values a second; Lowest, Highest; Seed (so it has "Apply with new seed" too). Each note gets its own values from the one seed |
| Draw a Formula | Trajet's formula language, its own code copied into Maket (`Source/Model/Formula.h`): `t` runs from 0 to 1 over the note, `s` is the seconds since its start. What the formula gives, from 0 to 1, lies between Lowest and Highest | Formula; Lowest, Highest. A formula that cannot be read draws nothing, and the bar says what is wrong |

The straight shapes are exact: a triangle has a point at every corner, and a square or a saw has two points at one time where it jumps. The round ones (the sine, the rounded chance, the drift, a formula) are drawn finely and then thinned, as Trajet does when it bakes, so that they stay within half a percent of the range of the true shape with a few dozen points a cycle. A fast wave over a long note makes many points: 10 cycles a second over 10 s are some thousands.

The formula language, from Trajet's README: variables `t`, `s`, `b` (here the same as `s`), `pi`, `e`; operators `+ - * / % ^` and comparisons (`t > 0.5` gives 1 or 0); functions `sin cos tan asin acos atan abs sqrt exp log log10 floor ceil round frac sign min max pow clamp mod step mix tri saw sq noise rand`. An example: `0.5 + 0.5*sin(2*pi*4*t)*(1-t)`, four cycles that die away. The field's tooltip has this list.

**Curve B over the Notes** (heading "Two curves") is the patch's "apply mod-env selection". Curve B is laid over the selected notes, its left end at the first start and its right end at the last end, and every note gets its piece of it in the slot, in the place of what was there: one long shape over many notes, each note holding its part. It draws too, so the notes need not hold a curve yet. The bottom and the top of Curve B are the bottom and the top of the slot's range (the patch had two menu items, for a slot from 0 to 127 and one from 0 to 1; here the slot's own range serves). Notes that overlap each get the piece for their own time; where there is a silence between notes, that part of Curve B is not used.

### Testing stage 9e

1. `git pull`, then `./build.sh` and `./build.sh tests`; the tests should end with "All 522 checks passed"; please push the report. Section 48 is new.
2. The test run leaves a new project: `Temp/written by Maket/Edition test of 9e by Maket/Edition project of 9e by Maket`, snippet "Edition test of 9e". Voice "three": A5 three times, a second each. Voice "chords": a chord of C5, E5 and G5 (the G5 half as long) and a single C6. Voice "long": one note of 4 s to draw curves into. Voice "curve": a long low note whose slot 2 holds a hill, to keep as Curve B.
3. The checklist "Stage 9e" in the Claude doc "Maket — step 9: edition, sign-off checklists".

Tried here on the virtual screen, in that project: "Draw a Wave" (a sine of 2 cycles a second) on the long note, which held no curve: eight cycles show behind the note; "Draw a Formula" with `0.5 + 0.5*sin(2*pi*4*t)*(1-t)` typed: four cycles that die away; "Cut the Notes" at the playhead, put at 1.25 s by a click in the ruler (the second A5 in two pieces); "Chords to Single Notes" on the voice "chords" (4 notes in 4 chords in the inspector); "Keep as Curve B" on the hill and "Curve B over the Notes" on the four notes of "three" (one hill over the four); "Draw by Chance" in steps on the long note, "Apply with new seed" (other heights) and ⌘Z (the first heights are back); "Smooth the Curve" on those steps, once and three times more. In code: everything in section 48. Not tried here: the sound of any of it, the Mac's menu bar, the other ways to cut on screen.

One thing seen that is worth knowing: "Smooth the Curve" works on the values of the points, as Trajet's does. On a curve of slopes it rounds the corners. On a curve of steps the jumps stay jumps and the heights draw towards each other, so that the steps get lower each time; it does not turn a step into a slope.

### After the test of 9e (17 Dec)

Joost: every row OK, the calls OK as built. Three things came with it.

- **Saved commands need no stage of their own.** "Just a save-button to save a preset with parameters would be sufficient", and "wouldn't it be logical to integrate this step together with the script-editor in a single stage?" So the stages after 9e are now: **9f, presets and scripts**, in two sittings (9f.1 and 9f.2), and **9g, the closing test**. There is no 9h.
- **His words on the layout of 9f** (points F1 to F15 in the proposal doc): all as proposed, with these: no keys for presets, the menu is enough (F3); a script may run 20 s, with a button to abort, and a small debugger that catches mistakes before Apply may come at a later stage (F13); he has no further bell scripts (F14).
- **A fifth way of cutting notes**: "according to a proportional description, for example: 3:5:2:1".

## Using stage 9f.1: presets, the cut in proportions, and scripts

### Cut the Notes, in proportions

"Cut the Notes" has a fifth way: **in the proportions typed below**. Type the lengths of the pieces as they stand to each other, with colons between them: `3:5:2:1` cuts every selected note in four pieces, the first three elevenths of the note long, the second five, and so on. A note of 1100 ms gives pieces of 300, 500, 200 and 100 ms. Spaces serve as well as colons, and a comma is a decimal comma (`1,5:2`). As with the other ways, a glide and the curves of the slots are cut with their note, the sound of slot 1 goes with every piece, the notes of a chord are cut together, and no piece is shorter than 1 ms. With nothing typed, or something that is no proportion, nothing is cut and the bar says how they are typed.

### Presets

A **preset** is a command's settings under a name: every number, every choice, the words (a formula, proportions, a list of sounds), the seed, and for a command on a slot the slot. The tick "As a new snippet" is not part of it.

- The Edition panel has a box **Preset**, above "As a new snippet". It lists the presets of the chosen command.
- **Save as a preset…** (in that box) asks a name and keeps the settings as they are now. A preset of the same name is replaced.
- **Choosing a preset** fills its settings into the panel. Nothing is applied by that: Apply uses them. The box shows a preset's name as long as the settings are exactly its own.
- **Rename this preset…** and **Delete this preset** are in the same box, for the preset it shows. Deleting takes the name away; the settings in the panel stay.
- **In the Edition menu** a command that has presets becomes a small menu of its own: the command as it is set now, and under it each preset, which is **applied at once** to the selected notes.
- Presets have no keys of their own (Joost, 17 Dec). The command itself can have one, as before, and ⌘R applies again what was applied last, a preset's settings included.
- **Where they are kept:** on the Mac, for all projects, in `~/Library/Application Support/Maket/presets.json`, beside the Edition memory. **Export all presets…** writes them into one file to pass to another Mac; **Import presets…** takes such a file in, adding its presets and replacing those of the same command and name.

Examples: "Up a quarter tone" and "Down a quarter tone" (Transpose with 50 and -50 cents); "Slow tremolo" (Draw a Wave: a sine, 4 a second, into slot 2); "3:5:2:1" (Cut the Notes).

### Run a Script

The last command of the panel, under its own heading "Scripts". A script is **JavaScript**, as in Mikrolab and in Projet's glyphs. It gets the selected notes and **what it returns stands in their place**: changed, fewer or more. One undo takes it back. It works on the selected notes of the open snippet; it does not change markers, voices or other snippets, and it does not play.

**In the panel:** a box with the scripts (the saved ones, then three examples), **Edit…** which opens the script window, a **Seed**, and Apply. Because it has a seed, "Apply with new seed", "Again" (⌘R) and "Again with a New Seed" (⇧⌘R) serve it as they serve every command with chance; "As a new snippet" works too, and it can have presets (a script with a seed).

**The script window** (Edit…, or Edition > Script Window, ⌥⌘E):

- Left, the scripts: those saved, then the examples. A click shows one in the editor; with unsaved changes in the editor Maket asks first.
- The editor, with line numbers and colours. A dot before the script's name says that it holds changes that are not saved.
- **Run** (⌘↩ in the editor) runs the text as it stands in the editor, saved or not, on what is selected in the snippet in front. **Run with new seed** (⇧⌘↩) takes a new seed first. The line beside "Console" says what is selected.
- **Stop** ends a script that runs long. A script is also stopped by itself after 20 s (Preferences, "How long a script may run"). A stopped script changes nothing.
- **Save** (⌘S) and **Save as…** (⇧⌘S). A script is a plain text file `name.js` in the Scripts folder (Preferences, Folders, "Scripts"; at first `~/Documents/Maket/Scripts`), so it can be edited in any editor and passed on. "Show folder" opens that folder. An example is saved under a name of your own before it can be changed for good.
- The **console**: what the script posts, what was changed, and an error with its line (the line is selected in the editor).
- Under the console, a line for **one expression**, answered with Return: `notes().length`, `roll.voices[0].sounds`, `notes()[0]`. It changes nothing.
- While the window has the keys, cut, copy, paste, undo, redo and "select all" are the editor's; ⌘W hides the window.

**What a script gets:**

| Name | What it is |
|---|---|
| `notes()` | the selected notes that are not locked, in the order of time, each `{ id, chord, voice, onset, mc, dur, vel, sound, glide, slots }` |
| `onset`, `dur` | in ms |
| `mc` | the pitch in midicents (6000 is C5) |
| `vel` | 0 to 127 (given back as a whole number) |
| `voice` | which voice, counted from 0: `roll.voices[n.voice].name` |
| `sound` | the name in slot 1 ("" when there is none) |
| `glide` | the glide points `[position, cents, bend]`: position from 0 to 1 along the note, cents beside the note's own pitch; none for a note that does not glide |
| `slots` | the other slots by number. A curve is a list of points `[x, y, bend]`: x from 0 to 1 along the note, y as the slot window shows it, the bend of the line that leads to the point. Anything else is text. `delete n.slots[3]` empties slot 3 |
| `id`, `chord` | which of the given notes it was, and which chord it stood in. What a script does not see of a note stays with it through its `id`; notes with the same `chord` and the same onset stay one chord |
| `mapNotes(f)` | calls `f(note, index)` on every note and gives the list back. What `f` changes in the note is what comes back; `return null` takes the note out; returning a list puts several notes in its place |
| `roll` | to read: `name`, `length`, `playhead`, `standardPitch`, `selection.start` and `.end`, `voices` (each with `name`, `instrument`, `engine`, `sounds`, `slots`), `markers` (each `onset`, `name`, `role`), `curveB` |
| `post(...)` | writes a line in the console |
| `random(a, b)`, `randInt(a, b)`, `seed(n)` | chance from the seed the panel shows; JavaScript's own `Math.random` draws from it too, so the same seed gives the same result |

**What a script gives back.** With `return`: the notes that stand in the place of the selected ones. Nothing returned, nothing changed. A returned note keeps from the note its `id` names whatever the script did not change. A note without an `id` is a new note (`{ onset, mc }` is enough: it gets 1000 ms and velocity 100, in the voice of the first selected note). A note whose length the script changes takes its curves along. What cannot be used is left out and counted in the bar: a pitch outside 0 to 12700, a length under 1 ms, an onset before 0, a voice the roll does not have.

**Three scripts**, the examples of the list:

```js
// Every second of the selected notes an octave lower and a little softer.
return mapNotes((n, i) => {
  if (i % 2 === 1) {
    n.mc -= 1200;
    n.vel = n.vel * 0.8;
  }
});
```

The other two are the bell scripts of the ScAst slot editor (`Max/ScAst patches/slot editor/scripts`), in JavaScript: "the values of a curve backwards" is "y-axis retrograde" and gives what the command "Reverse the Values" gives; "a curve backwards in time" is "full retrograde" and gives what "Play the Curve Backwards" gives. A check holds each against its command with every build. They are meant as patterns for scripts on curves; the slot is named in their first line.

**Shut in.** A script can compute and nothing else: nothing that reads or writes files, reaches the network or starts another program is there for it. It runs beside Maket, which stays awake for Stop. The roll is touched only when the script has ended well; if the roll was changed by hand in the meantime, what the script returned is not used.

**Not yet (stage 9f.2):** Mikrolab's functions (`chordSeq`, `harmSeries`, `interpolation` and the others), a script that makes new material into a new snippet, Edition commands called from a script, settings that a script shows in the panel, and files of own functions. In 9f.1 a script needs selected notes to give anything back; with nothing selected it can still post and answer expressions.

### Testing stage 9f.1

1. `git pull`, then `./build.sh` and `./build.sh tests`; the tests should end with "All 536 checks passed"; please push the report. Section 49 is new (14 rows).
2. The test run leaves a new project: `Temp/written by Maket/Edition test of 9f.1 by Maket/Edition project of 9f.1 by Maket`, snippet "Edition test of 9f.1". Voice "eleven": A5 twice, each 1100 ms long. Voice "chords": a chord of C5, E5 and G5 and a single C6. Voice "curve": a C5 with a curve of five points and bent lines in slot 2 and the sound "bell", and a D5 without a curve.
3. The checklist "Stage 9f.1" in the Claude doc "Maket — step 9: edition, sign-off checklists".

Tried here on the virtual screen, in that project: "Cut the Notes" in the proportions 3:5:2:1 on the voice "eleven" (8 notes in 8 chords, the bar says "cut in 8 pieces"); "Save as a preset…" with a name, after which the Preset box shows that name; "Run a Script" with the first example chosen in the panel's box and Apply ("1 note changed; 1 came out as it was", the curve another); the script window from "Edit…": the example in the editor with colours and line numbers, an expression answered in the console, Run and Run with new seed, a script with a mistake on its third line (the console names line 3 and the line is selected), an endless script stopped with Stop while Maket stayed awake, "Save as…" (the file `Quarter tone up.js` in the Scripts folder, the script in the list and in the panel's box), "again" with its key after selecting anew, and two undos; after a restart the panel on "Run a Script" with that script and its seed; a change typed into a saved script (a dot before its name) and a click on another script (the question "Save the changes?", answered with "Do not save": the other script shows, the file is as it was).

Not tried here: everything of the Mac's menu bar (the virtual screen has none): the presets under their command in the Edition menu, "Script Window" and its key ⌥⌘E, and that cut, copy, paste and undo go to the editor while the script window has the keys. Also not: the script window's title bar and its close button, ⌘W, "Show folder", renaming, deleting, exporting and importing presets on screen (in code, section 49), the limit of 20 s on screen (in code with 0.3 s), and the sound of anything.

Known and left for later: the script window does not remember where it stood between two runs of Maket. A script that fills the memory without end is stopped by the time limit, not sooner. A change of the Scripts folder in the Preferences is seen by the panel's box when the script window is next shown.

### After the test of 9f.1 (17 Dec)

All 536 checks passed on Joost's Mac, and every row of the checklist was fine. His words on the three calls:

- **The script window stays above the roll's window** (row 22): "Should stay as is (that is above the roll's window)". Nothing changed.
- **`voice` counts from 0 in a script** (row 24): "OK, should be explicitly mentioned in a future manual".
- **For the manual, when it is written** (row 24): in a script, voices are counted from 0. `n.voice` of a note in the first voice is 0, and `roll.voices[0]` is the first voice. Everywhere else in Maket (the voice headers, the inspector) the first voice is voice 1.
- The seed in the console's heading line stays as it is (row 25).

A new idea of his, for after the first full version: **a language model as a helper for writing scripts**, linked through an MCP server or run on his own machine. It is noted in the proposal doc with what is feasible; nothing of it is built.

## Using stage 9f.2: Mikrolab's functions, new material, commands from a script, settings, libraries

The second sitting of the scripts, by Joost's words on the points F8, F10, F11 and F12 of the layout. Everything of 9f.1 stays as it was. A script that only changes the selected notes runs as before.

### Mikrolab's functions

They are there under their own names and with their own arguments, so that **a Mikrolab script runs in Maket as it is**. Two of Mikrolab's own examples stand in the script window, letter for letter ("Mikrolab: transform the current score" and "Mikrolab: Markov melody"), and a check runs both with every build.

| Group | Functions |
|---|---|
| Series and lists | `arithmSer(begin, end, step)`, `geomSer(begin, factor, n)`, `xToDx(list)`, `dxToX(start, list)`, `omScale(list, min, max)`, `interpolation(a, b, n, curve)`, `repeatN(fn or value, n)`, `rotate(list, n)`, `group(list, sizes)`, `flat(list)`, `matTrans(lists)`, `clip(x, lo, hi)` |
| Chance | `nthRandom(list)`, `permutRandom(list)`, beside `seed`, `random`, `randInt` |
| Pitch | `mcToF(mc)`, `fToMc(hz)`, `approxM(mc, div)`, `mcName(mc)` |
| Spectra | `harmSeries(fundMc, n, {from, dist})`, `fmSpectrum(carrierHz, modHz, index)`, `rmSpectrum(hzA, hzB)`, `freqShift(hzList, shiftHz)` |
| Curves | `bpf(points)`, `bpfSample(points, n)` |
| Voices | `chordSeq({mc, onset or delta, dur, vel, dyn, name, clef, instrument})`, `melody(mcs, durs)`, `hairpin(voice, from, to, peak)`, `clipboard()` |
| Dynamics | `dynLevel("mp")`, `dynName(5)`, `levelToVel(level)`, `velToLevel(vel)` |

Their code is Mikrolab's own, taken from the artifact as it was on 17 Dec 2026. **Two things differ, on purpose:** `mcToF` and `fToMc` go by the project's standard pitch (A5 is 442 Hz in a project at 442), and `mcName` names middle C "C5", as Maket and bach do (Mikrolab says C4). `score` is there as in Mikrolab: the notes the script was given, by voice (`score.voices[0].notes`).

**`help()`** in a script, or typed in the expression line of the script window, lists every function with a line of what it does, those of the libraries included.

### New material, into a new snippet

A script may return, as in Mikrolab:

- **a voice** (what `chordSeq` or `melody` gives), or **a list of voices**;
- **midicents alone**: a number is one note, a list is a row of chords of one second each (`return [6000, [6400, 6700], 7200];`).

Where it goes:

| What is selected | "As a new snippet" | What happens |
|---|---|---|
| nothing | either | what the script returns becomes **a new snippet** beside the open one |
| notes | not ticked | the returned voice stands **in the place of the selection**: in the voice of the roll that has its name, or else in the voice of the selection |
| notes | ticked | returned voices become a snippet of their own; notes that were only changed become a copy of the open snippet with the change (as in 9f.1) |

A voice of a new snippet takes its **name** and **clef** from the script (without a clef, the one that fits its notes). Its **`instrument`** is an instrument of the project, by its name (capitals aside), or a sound of the synth ("saw", "sine" and the others), which is then written in slot 1 of its first note. Anything else plays on the synth, and the bar says so. The new snippet has the slot table of the project, and is named after the script.

"Run a Script" can therefore be applied **with nothing selected**: the panel's Apply stays lit for it, and the line above it says what will happen.

**A `dyn` of a note becomes the marking of the dynamics slot** (slot 20). `n.dyn = "ff"` writes ff and leaves the velocity alone. `hairpin(notes(), "pp", "ff")` writes a crescendo over the selected notes, in the markings and in the velocities (since 18 Dec with a marking on the first and the last note only, see "After the test of 9f.2"). A roll without a dynamics slot keeps the velocities and the bar says that the markings had no place.

### Edition commands and presets, from inside a script

```js
edition("Transpose", { by: 50 });
const pieces = edition("Cut the Notes", {
  how: "in the proportions typed below",
  proportions: "3:1"
});
return pieces.map((n, i) => { if (i % 2 === 1) n.vel = 40; return n; });
```

- **`edition(name, settings)`** runs an Edition command on the notes the script holds, and gives them back as they are afterwards. The command is named as in the panel ("Cut the Notes") or by its id (`notes.slice`); a setting by its label ("By", capitals aside) or its id; a choice by its words or its number. **What is not named is at its standard**, not at what the panel happens to show, so a script gives the same result every time.
- **`edition(name, settings, someNotes)`**: handed a list of notes, the command works on those alone and gives those back. The other notes the script holds stay as they are. (`notes()` always gives everything the script holds.)
- A command **on a curve** names its slot: `edition("Reverse the Values", { slot: 2 })`. Heights are written as the slot window shows them.
- A command with chance takes **the seed of the script**, unless the script names one.
- **`preset("Up a fourth")`** runs a saved preset, with the command and the settings it was saved with. When several commands have a preset of that name: `preset("Transpose", "Mine")`.
- Each command says in the console what it did, as the bar does: "Transpose (by 50 cents): 2 notes changed."
- The whole script is **one undo**, whatever it called. A script that stops on an error changes nothing, whatever its commands did before.
- Not for a script: "Run a Script" itself, and "Keep as Curve B" (which keeps something for the panel; `roll.curveB` is the kept curve, to read).

What is wrong with a call is told with the line it stands on: a command that does not exist, a setting the command does not have (with the ones it has), a curve command without its slot.

### A script's own settings

```js
const cents = setting("cents", 50);          // a number
const mark = setting("dynamic", "mf");       // words
return mapNotes(n => { n.mc += cents; n.dyn = mark; });
```

For every `setting("name", standard)` in the text of the chosen script the Edition panel shows **a field under the seed**, with the script's own value in it. What is typed there is what the script gets. Left empty (or with something that is no number where a number is wanted) the script gets its standard. Six settings at most; each name once; a number takes a decimal comma or point.

- What is typed is kept **per script**, over a restart.
- **A preset of "Run a Script" keeps them**, with the script and the seed. So one script can have several presets: "a quarter tone up, mf" and "an eighth tone down, pp" of the same script, each one item of the Edition menu.
- The name and the standard must be written out in the call (`setting("cents", 50)`); the panel reads them from the text. The script window's Run uses what the panel holds for that script.

### Libraries: files of own functions

A library is a plain text file in the folder **`Libraries` inside the Scripts folder**. Every function that stands at its left margin is there **for every script**, and Maket's own functions can be used inside it.

- In the script window the list has a third part, **LIBRARIES**. "New" now asks: a new script, or a new library.
- With a library in the editor, **Run reads "Check"**: it reads the library as a script would get it, says which functions it offers, or names the line of a mistake. Saving a library checks it too.
- A library takes effect **once it is saved** (the script window runs scripts from the editor, but libraries from their files).
- **A library with a mistake stops every script** before it runs, and the console names the library and the line. This is on purpose: a script that silently ran without one of its libraries would give something else than was meant.
- Maket brings one: **"Rhythm and series tools"**, Mikrolab's example library (`fibRhythm`, `accel`, `markov`) with a random `walk`. Saved under that name, a file of your own takes its place.
- A function whose name begins with an underscore is the library's own helper: it works, and `help()` does not list it. The comment lines directly above a function are what `help()` says about it (Mikrolab's way).

### An error and its line

An error is told with the line **of the script**, also when it happens inside one of Maket's functions or of a library's: the line is the one of the script that called it. This was not so in 9f.1 for errors inside a function called from within the script.

### Testing stage 9f.2

1. `git pull`, then `./build.sh` and `./build.sh tests`; the tests should end with "All 554 checks passed"; please push the report. Section 50 is new (18 rows).
2. The test run leaves a new project: `Temp/written by Maket/Edition test of 9f.2 by Maket/Edition project of 9f.2 by Maket`, snippet "Edition test of 9f.2", with the three voices of 9f.1. Beside it the folder `Scripts to copy`, with one script and, in its `Libraries`, one library.
3. The checklist "Stage 9f.2" in the Claude doc "Maket — step 9: edition, sign-off checklists".

Tried here on the virtual screen, in that project: "Run a Script" with nothing selected and the example "new material: two voices" (a new snippet of two voices opens in its own tab, the line in the treble clef with its crescendo written under it, the bass in the bass clef; the bar says "14 new. This is the new snippet the script made"); the example "a script with settings" (the fields "cents" and "dynamic" appear under the seed with 50 and mf; 25 and pp typed and applied: both notes an eighth tone higher with pp under them); "Save as a preset…" with those settings, another value typed (the Preset box shows no name any more), the preset chosen again (25 and pp are back); the example "Edition commands: up and cut" (four pieces, the console and the bar name both commands) and one undo that takes all of it back; the script window: the examples and the part LIBRARIES in the list, `help()` in the expression line, the library Maket brings in the editor with "Check" in the place of "Run", New with its two choices, a new library with a mistake (the console names line 8 and the line is selected), the same library saved after the mistake was taken out, a new script that calls its function, and Mikrolab's "Markov melody" run on two selected notes ("28 new; 2 taken out").

Not tried here: everything of the Mac's menu bar (the presets of "Run a Script" as items of the Edition menu), "Show folder" with a library in the editor, the sound of the new snippets (an instrument of the project named by a script; the synth's sound named on the first note), and a project with conTimbre instruments. In code and not on screen: `clipboard()`, `preset()`, a command on a curve, notes handed to a command, a library that takes the place of the one Maket brings.

Known and left as it is: a script's settings are read from its text, so `setting(name, 50)` with the name in a variable gets no field. A library that is open in the script window with unsaved changes is not what scripts get until it is saved.

### After the test of 9f.2 (18 Dec)

All 554 checks passed on Joost's Mac, and all 28 rows of the checklist are answered. **Step 9 is closed with this test.** There is no closing test 9g: "Since the edition on the ScAst works differently, it would take a very long time right now to test every module. I rather start using the scripts in new composition projects and keep an eye out on whether they behave as expected." What he meets in use comes first, as a bug or a wish, before the stage that is being built.

- **A script does not see what the panel shows** (row 25): "OK as is, panel doesn't need to be seen by the script". Nothing changed.
- **`hairpin` marks the first and the last note only** (row 26): "Only first and last notes with a hairpin between them". Built with stage 10a. `hairpin(notes, "pp", "ff")` still gives every note its velocity on the line, but the markings are now `pp <` under the first note and `ff` under the last, voice by voice; with a peak (`hairpin(notes, "p", "pp", "ff")`) a third marking stands where the peak falls, `ff >`. A marking that stood on a note in between is taken away, so that the hairpin reads as one. A `dyn` typed by hand that ends on a hairpin (`n.dyn = "mp<"`) keeps it.
- **The time limit of a script** (row 27): "OK as is".
- **The closing of step 9** (row 28): "Close now with the checklist as it is, move to 10".

## Using stage 10a: MIDI files

Step 10 is the interchange with other programs. Its order, by Joost's words of 15 Dec: MIDI files (10a), OpenMusic instances (10b), SPEAR (10c), the bach shelf (10d), the closing test (10e). Sharing between Maket's own projects is step 17, at the very end.

### Export as a MIDI file

**File > Export as a MIDI File… (⌥⇧⌘E)** writes the roll in front. The key can be changed under Utilities > Keys and mouse ("Export as a MIDI file").

The file holds **the messages the roll's instruments send to a port when it plays**: the same note-ons and note-offs, bends, controllers and program changes, at the same times. There is a track for each voice, named after it, and a first track with the roll's name, the tempo and the markers.

A window opens first. It lists how each voice will be written, and asks three things.

| Voice | How it is written |
|---|---|
| On VSTi/MIDI, with an instrument of the project | As its instrument is set: its channel or row of channels, its way of exact pitch (nearest key, one channel with a bend before each note, fixed channels, a bend for each deviation, MPE), its routes for the curves, its list for slot 1 |
| On conTimbre, the synth or a soundfont, with a note that leaves its key or glides | On a row of **four channels with a bend range of two semitones**. A note finds a channel that is bent to its deviation, so a chord of a key and a quarter tone sounds right. The track begins by setting the bend range of its channels. The curve of slot 2 is controller 1, that of slot 3 controller 11 |
| The same, with every note on its key and no glide | On **one channel**, without any bend. A notation program then reads the voice as it is |
| Without notes, or on the silent engine | Not written |

The rows of the voices follow each other and do not overlap. So the file also plays right in a program that reads all tracks into one instrument. Four voices with microtones fill the sixteen channels (1 to 4, 5 to 8, 9 to 12, 13 to 16); with a fifth the rows begin again from channel 1 and the window says so: such a file plays right where every track has its own instrument. (Until stage 10b channel 10, the drums of General MIDI, was left free; since Joost's word of 18 Dec it is a channel like any other.)

- **Tempo.** A roll counts in milliseconds, a MIDI file in ticks of a quarter note. The tempo only says how the file counts: at 120 a second is two quarter notes, at 60 one. Nothing in the sound changes with it. It decides where a notation program draws its bars. The file has 960 ticks to the quarter note, so at 120 a tick is about half a millisecond. The bar is 4/4.
- **Notes.** "What plays" leaves out muted notes, chords and voices, and with a solo writes only that. "Everything" writes them all.
- **Markers.** The roll's markers become markers of the file, or are left out.

The bar under the roll then tells what was written: "Exported x.mid to folder: 2 tracks, 14 notes, 6.0 s, 2 markers."

What a MIDI file has no place for: a curve that goes to **a dial of a plugin** (it is left out, and the bar says how many), the names of conTimbre's techniques and of the synth's sounds in slot 1 (only an instrument on VSTi/MIDI has a list of what its names send), dynamics markings, lyrics, and the spelling of notes.

### A MIDI file into a project

**File > Import (⇧⌘I)** and dragging into the library take MIDI files (`.mid`, `.midi`, `.smf`) beside bach.roll texts and sounds. A MIDI file becomes a note snippet:

- the notes with their velocities, the file's tempo (and its changes) turned into milliseconds;
- **a voice for every track and channel** that has notes, named after its track ("Piano"; "Piano ch 1" and "Piano ch 2" when a track has notes on two channels; "track 3" for a track without a name);
- notes that begin together are a chord;
- markers and cue points are the roll's markers;
- each voice gets the clef that fits its notes, and the synth as its engine unless the import window says otherwise.

The import window shows three more choices when a MIDI file is among the files. They are kept with the choices of the import, in a preset too, and "Update from file" reads the file again with them.

| Choice | What it does |
|---|---|
| Controllers 1 and 11 become the curves of slots 2 and 3 | Controller 1 under a note becomes the curve of its slot 2, controller 11 that of slot 3, thinned to the points that matter (a straight ramp of a hundred values is two points). A note under which nothing new is said gets the value that still holds. Without the tick the controllers are left out, and the bar says that the file had some |
| A track is one voice | The notes of all channels of a track become one voice. For a file in which the channels of a track carry the microtones: a voice Maket wrote on a row of four channels, or a file from OpenMusic. Without it such a track comes in as a voice for each channel |
| Channels as cents | With the tick above: the cents each channel adds, for channels 1, 2, 3 and on. With `0 25 50 75` a note on channel 3 stands a quarter tone above its key. The list begins again after its end, so channels 5 to 8 are a row like 1 to 4. Empty: every note on its key |

**Bends are not turned back into microtones** (point I5 of the layout): a note with a bend comes in on its key, and the bar says how many bends the file had. The microtones of a file with fixed channels do come back, with "Channels as cents".

**File > Open (⌘O)** opens a MIDI file by itself, outside any project, as it opens a bach.roll text. Nothing is written back to the MIDI file.

### Testing stage 10a

1. `git pull`, then `./build.sh` and `./build.sh tests`; the tests should end with "All 618 checks passed"; please push the report. Section 51 is new (64 rows).
2. The test run leaves three files in `Temp/written by Maket`, to open in a sequencer and in a notation program without doing anything in Maket first: `MIDI file of 10a by Maket - 1 scale in two voices.mid` (quarter notes and half notes at 120, on keys: for the notation program), `- 2 quarter tones and a glide.mid` (a scale in quarter tones, a chord of a key and a quarter tone, a glide over a fifth, on channels 1 to 4 with a bend range of 2) and `- 3 curves and markers.mid` (two long notes with controller 1 up and down, controller 11 up, two markers).
3. The checklist "Stage 10a" in the new Claude doc "Maket — step 10: interchange, sign-off checklists".

Tried here on the virtual screen: see the checklist's column "Tried here". Not tried here: the files in a sequencer and in a notation program (there is none on the cloud machine; the files were read back by Maket and, byte by byte, by a second reader), the Mac's menu bar and its file windows, and a voice on a plugin of the project.

Known and left as it is: the export window's choices (tempo, what is written, markers) are remembered until Maket is closed, not longer. A voice with microtones that Maket wrote comes back as two or more voices unless "A track is one voice" is ticked. A glide is written as a moving bend and read back as a note on its key.


### After the test of 10a (18 Dec)

All 618 checks passed on Joost's Mac and every row of the checklist is OK. One row could not be tried: he has no MIDI file with microtones spread over channels at hand, and will try "Channels as cents" in his next composition project. His answers to the calls: a voice for every track and channel stays the way a MIDI file is read; bends are not read back as microtones and no fourth tick is wanted; tempo 120, 960 ticks and the 4/4 bar stay, and the window's choices are remembered for a session.

One call changed the build: **channel 10 is a channel like any other.** Joost uses General MIDI nowhere, so nothing is gained by leaving its drum channel free, and a row of sixteen channels now holds four voices with microtones instead of three. (The README of 10a said that four such voices fill the sixteen channels with channel 10 left free. That was wrong: three did. It is right now.)


## Using stages 10b and 10c: OpenMusic instances and SPEAR analyses

Built together, by Joost's word of 18 Dec. Both come in through **File > Import (⇧⌘I)**, by dragging into the library, and by **File > Open (⌘O)**; both go out through the File menu.

### An OpenMusic instance into a project (10b)

An instance is the file OpenMusic writes when an object is exported from a patch (`.omi`). Maket reads the two classes Joost uses:

- a **chord-seq** becomes a note snippet of one voice;
- a **multi-seq** becomes a snippet with a voice for each of its chord-seqs.

Each note gets its pitch in cents, its onset and duration in milliseconds and its velocity, exactly as the file has them. Notes that begin together are a chord. The voice is named after the object when it has a name, else "voice 1", "voice 2". OpenMusic's own rules for lists of unequal length are followed (a list of durations that ends goes on with its last value; the last distance between onsets repeats), and so is its legato: with a legato above 0 the durations are that percentage of the time to the next chord.

What a roll has no place for is said in the import window and in the bar under the roll: a note that stood after the onset of its chord (an **offset**) becomes a chord of its own at that time, and the **MIDI channels** of the notes are not kept.

Other classes (voice, poly, bpf and the rest) are refused with a sentence that names the class found: a voice and a poly are written in musical time, which is step 11.

**OpenMusic's scale is kept.** A chord-seq names the scale OpenMusic draws it in (`:approx`). The value is a key into OpenMusic's list of 68 scales: 2 is "12 EDO_#" (semitones), 4 is "24 EDO_#" (quarter tones), 8 is "48 EDO_om" (eighth tones), 480.0 is "48 EDO_#" and 480.1 "48 EDO_b" (eighth tones too, spelled with sharps or with flats). So the 480 in Joost's files is the grid of 48 steps to the octave, as he guessed on 16 Nov. Maket keeps the value with each voice of the snippet and writes it back at export. It does not change how Maket draws the notes: a roll shows every pitch to the cent.

### Export as an OpenMusic instance (10b)

**File > Export as an OpenMusic Instance…** writes the roll in front: a chord-seq for a roll of one voice, a multi-seq for more. It has no key until you give it one under Utilities > Keys and mouse.

A window opens first and asks two things:

- **Notes.** "What plays" leaves out muted notes, chords and voices, and with a solo writes only that. "Everything" writes them all.
- **OpenMusic's scale.** "Each voice its own" gives a voice the scale it came with from OpenMusic; a voice made in Maket gets the coarsest of semitones, quarter tones and eighth tones that holds all its pitches. The window lists what each voice gets. Or one of OpenMusic's 68 scales for every voice. The pitches in the file are exact to the cent whichever is chosen: the scale only says how OpenMusic draws them.

The file follows OpenMusic's own form. Joost's chord-seq example, imported and exported again, is his file letter for letter but for one entry: the empty patch OpenMusic had attached to the object (`set-patch-pairs`), which Maket writes as none. OpenMusic's own code takes an empty list there. A chord-seq has no place for **glides, slots and markers**: they are left out and the bar says how many. Pitches are rounded to a whole cent and times to a whole millisecond (OpenMusic counts in both), and the bar says how many were. Every note is written on MIDI channel 1.

### A SPEAR analysis into a project (10c)

SPEAR keeps a sound as partials: lines of frequency and amplitude over time. Maket reads what SPEAR exports:

| File | What it is |
|---|---|
| Text, "partials" | A partial after the other, each with its points |
| Text, "frames" | A frame after the other, each with the partials sounding then |
| SDIF | Frames of the kinds 1TRC, RBEP and 1HRM, as "resampled frames" or "exact interpolated" |

Joost's analysis (21 partials, 7.7 s) gives the same partials from the text and from both SDIF files.

The import window shows two more rows when an analysis is among the files. Their choices are kept with the choices of the import, in a preset too, and "Update from file" reads the file again with them.

| Way | What it gives |
|---|---|
| A note for each partial | Every partial is one note, as long as the partial |
| Partials cut where their pitch moves on | A partial that wanders becomes several notes: a new one each time it leaves the pitch it had by more than 50 cents |
| A chord every so many ms | The analysis is looked at every 100 ms (or the step you give); the loudest partials sounding then, twelve at most, are a chord of that length |

The three ways are Mikrolab's (`partialsToVoice`); the code is written anew.

- **A partial whose pitch moves is a note with a glide.** With the tick a note whose partial leaves its mean pitch by more than 10 cents gets a glide that follows the partial (bach's pitch breakpoints), thinned so that it stays within 5 cents of the partial. Without it every note stays on its mean pitch, weighted by loudness. Chords never glide.
- **Left out.** Partials (or pieces) of 50 ms or shorter; partials whose loudest point lies more than 60 dB under the loudest point of the whole analysis; and, when more than 1000 notes come out, the weakest. The three numbers can be changed. The box in the window says how many were left out by each.

What a note gets: its **pitch** from the frequency by the project's standard pitch, so that a partial of 442 Hz in a project at 442 Hz is the A above middle C; its **velocity** from the partial's loudest point (the loudest of the analysis is 127, the softest still taken is 1); and the course of its loudness as **the curve of slot 2**, measured in dB under the partial's own loudest point. All notes stand in one voice, "Partials", on the synth unless the window says otherwise. (Since stage 10e they can be spread over more voices; see below.)

The box of the import window is counted anew at every change, so the three ways can be compared before anything is imported: for Joost's analysis it says 21 notes (5 with a glide) for the first way, and 73 chords with 486 notes for the third.

**File > Open (⌘O)** opens an analysis by itself. (In 10c with the standard choices; since stage 10e it asks, see below.)

### Export as SPEAR partials (10c)

**File > Export as SPEAR Partials…** writes the roll in front as a text in SPEAR's "partials" format: a partial for each note, with a point every 10 ms. Its frequency follows the note's pitch and its glide, by the project's standard pitch. Its amplitude follows the velocity (127 is 0.1, 1 lies 60 dB lower) and the curve of slot 2. The other slots and the markers are left out. The window asks one thing: what plays, or everything. No key until you give it one.

### Testing stages 10b and 10c

1. `git pull`, then `./build.sh` and `./build.sh tests`; the tests should end with "All 684 checks passed"; please push the report. Sections 52 (OpenMusic) and 53 (SPEAR) are new; section 51 (MIDI files) has one row more and its rows on channels are changed for channel 10.
2. The test run leaves three files in `Temp/written by Maket`, to open in OpenMusic and in SPEAR without doing anything in Maket first: `OpenMusic instance of 10b by Maket - 1 chord-seq.omi`, `OpenMusic instance of 10b by Maket - 2 multi-seq.omi` and `SPEAR partials of 10c by Maket - harmonic series.txt`.
3. Two rows of sections 52 and 53 read Joost's own example files when they lie in `Temp/from Joost` (a folder git does not keep): `S1_harmonie_chordseq.omi`, `multiseq-example.omi`, `Ab_low_001 (partials).txt`, `Ab_low_001 - EI.sdif`, `Ab_low_001 - RF.sdif`. Without them the rows pass and say that the files are not there. The files themselves are not in the repository.
4. The checklist "Stage 10b and 10c" in the Claude doc "Maket — step 10: interchange, sign-off checklists".

Tried here on the virtual screen: see the checklist's column "Tried here". Not tried here: the written files in OpenMusic and in SPEAR (neither is on the cloud machine; the instances were compared letter for letter with Joost's own, and the partials were read back by Maket), the Mac's menu bar and its file windows.

Not built, and said plainly: Mikrolab's script functions `partials()` and `partialsToVoice()` are not among Maket's script functions (a script cannot open a file; the import window does their work). Mikrolab's joining of chord notes that go on from one step to the next is not built: every chord of the third way has notes of one step's length. The numbers behind the ways (50 cents for a cut, 10 cents before a note glides, twelve notes in a chord) are fixed for now; they are calls in the checklist.

Known and left as it is: the choices of the two export windows are remembered until Maket is closed, not longer. An instance is read with the notes' offsets worked into the chords, so an instance with offsets does not come back letter for letter. A roll written as partials and read again comes back as one voice.


### After the test of 10b and 10c (18 Dec)

All 684 checks passed on Joost's Mac and every row of the checklist is OK. His answers to the calls are "OK" but for two wishes, both built in the next stage:

- the partials of a SPEAR analysis spread over a number of voices, 1 to 16, by frequency band;
- File > Open of an analysis should ask how its partials become notes, as Import does.

Mikrolab's `partials()` and `partialsToVoice()` are not needed in scripts.


## Using stages 10d and 10e: the bach shelf, and the closing test of step 10

One stage, by Joost's word of 18 Dec.

### What a shelf is

In Max a `bach.shelf` object keeps lists under names, and ScAst keeps its library on one: each item is a bach.roll under the snippet's name. The object writes its content to a JSON file (message `write`) and reads it back (`read`, or `readappend` to add to what it holds). That file is what Maket reads and writes. Its form is taken from bach's own code: the names first, then each list as Max atoms, 4096 to a line, a real number as a marker followed by the two halves of its 64 bits, so that no digit of a pitch or a time is lost.

### A shelf into a project

**File > Import (⇧⌘I)**, or a drag into the library: a `.json` file that a bach.shelf wrote. Every roll on it becomes a note snippet under the name it has on the shelf.

- The import window opens as for bach.roll text files, with one line for each roll in its box and, before the first, a line that says what the shelf holds. The choices count for every roll of the shelf alike: the engines (by ScAst's channel codes, or one engine for all), the project's slot table and the moves of slots, a preset. Older shelves have other slot layouts than ScAst's of today; "Move slots" is there for those.
- **A bach.score on a shelf is passed over** and named in the bar under the library, and so is anything that is no roll. (Scores become rolls in step 11, Joost's word of 15 Dec. Since stage 11a.1 they do: a score on a shelf comes in as a roll.)
- **"Update from file"** on such a snippet reads its roll again from the shelf, by its name. When the shelf no longer holds that name the snippet stays as it was and the bar says so.
- File > Open (⌘O) on a shelf brings it into the open project the same way. A shelf cannot be one tab, as it holds many rolls; without a project the bar says so.

### The library as a shelf

**File > Export the Library as a bach Shelf…** It has no key until you give it one under Utilities > Keys and mouse.

A window lists the note snippets of the library, each with a tick, all ticked at first; "All" and "None" tick or clear them. Under the list is one choice, **Curves**: as Maket keeps them (heights from 0 to 1), or as ScAst reads them (slot 2 from 0 to 127, slot 3 in dB), the same choice as in File > Export. Each ticked snippet goes on the shelf as the bach.roll that File > Export would write for it, with the engine codes of its voices as MIDI channels.

- A name stands once on a shelf: of two snippets called "phrase" the second is written as "phrase 2".
- Sound snippets have no place on a shelf and are not listed.
- In Max: send `read` to the bach.shelf and choose the file, or `readappend` to keep what is there.

### SPEAR: over more voices, and Open asks

From Joost's test of 10c.

- **Voices.** The import window has a field "Voices" beside the way, 1 to 16. With more than 1 the notes are spread by register: the span from the lowest to the highest note is cut in so many bands of equal width in pitch, and each note goes to the voice of its band. "Partials 1" holds the highest band, as the top staff of a score. Each voice gets the clef that fits its notes. A band that holds no note keeps its voice, so there are always as many voices as asked. The box says how many notes each voice gets and how wide a band is.
- **File > Open (⌘O) of an analysis asks first**: the way, glides or not, the voices, what is left out, the time between chords. The window says what the choices give, and counts again at every change, as the import window does. It remembers the choices until Maket is closed.

### The closing test of step 10

The plan's closing test has four parts. Three are tested already in their own stages:

| Part | Where |
|---|---|
| Both `.omi` examples are read, written and open in OpenMusic | 10b, rows 35 to 43: OK |
| A SPEAR analysis becomes a snippet | 10c, rows 44 to 53: OK |
| A MIDI file written by Maket plays with the right pitches in another program | 10a, rows 1 to 24: OK but row 17, which waits for a file of that kind |
| An exported shelf loads in `bach.shelf` | this stage |

So the closing checklist is the shelf's rows and one passage through all four formats with material of his own.

### Testing stages 10d and 10e

1. `git pull`, then `./build.sh` and `./build.sh tests`; the tests should end with "All 707 checks passed"; please push the report. Section 54 (the bach shelf) is new, and section 53 (SPEAR) has four rows more.
2. The test run leaves `bach shelf of 10d by Maket.json` in `Temp/written by Maket`, to load in a bach.shelf in Max without doing anything in Maket first.
3. One row of section 54 reads Joost's own shelves when they lie in `Temp/from Joost` (any `.json` file a bach.shelf wrote), and writes each roll back to see that nothing changes. Without them the row passes and says none is there. The files themselves are not in the repository.
4. The checklist "Stage 10d and 10e" in the Claude doc "Maket — step 10: interchange, sign-off checklists".

Not tried here: a shelf of Joost's own (none is on the cloud machine: the shelves of the checks are written by hand in the form bach's code gives them, and a survey of his shelves in November read them with the same rules), and the written shelf in Max. Both are rows of the checklist.

Known and left as it is: a shelf is imported whole; rolls cannot be picked from it in the import window (they can be deleted from the library afterwards). The window of File > Open for an analysis has no presets.


### After the test of 10d and 10e (20 Dec)

All 707 checks passed on Joost's Mac and every row of the checklist is OK; step 10 is closed by his word. Of his answers to the calls one asks for something: a tick for each roll of a shelf in the import window, built in stage 11a. MIDI row 17 (a file with pitch bends from another program) stays open until such a file turns up.


## Using stage 11a: the bars made comfortable

Step 11 turns a passage of a roll into measured music. Joost draws his bars in the roll with markers, as in bach.roll: a marker with the role "bar line" or "time signature" begins a bar, "measure division" markers place its beats. This stage makes that work lighter and shows what the markers say, before any note is quantized. Nothing of it changes how a roll sounds or how it is written to a file.

### The bars in the roll

When a roll has at least one marker that is a bar line or a time signature, Maket lays out its bars and draws them:

- **A strip along the top of the paper** holds each bar's number, its metre where that changes (3/4), and its tempo as a small note and a number (♩ = 49.9). The marker names stand under the strip.
- **The tempo of a bar is worked out**, not typed: it is the tempo at which the bar's metre fills the time between its two bar lines. Three quarters in 3000 ms are a quarter at 60. It is counted in the note value bach uses for the metre: a quarter in 3/4 and 4/4, a dotted quarter in 6/8, a half in 2/2. One decimal is shown, none for a whole number.
- **The beats** are faint lines: at the bar's "measure division" markers when it has them, else at equal parts by its metre. They are left out where they would stand closer than a few points (zoom in to see them).
- **Bars that no marker begins** have a dashed line and a paler number: the bars laid before the first bar marker back to the start of the roll, and the bars that follow the last bar marker until the last note has ended.

The rules are those of bach.quantize with its settings as they come ("auto" measures, tempo from the bar lines), read from bach's own code:

- Before any time signature the metre is 4/4. A time signature counts from its marker on.
- A bar line and a time signature on one place begin one bar.
- A first bar marker that stands closer to the start than a fifth of a beat gets no bar before it: its bar begins at 0.
- The bar of the last bar marker has no bar line to end it. It takes the tempo of the bar before it, or of a "tempo" marker that stands in that bar.
- Division markers cut their bar into beats. Subdivision markers that give the beats unequal counts (2 and 3 in a 5/8 bar) make a metre in groups (2+3/8); counts that do not fit the metre are dropped.

Two places where Maket goes its own way, both calls in the checklist: a metre such as 5/8 without division markers is counted 3+2 (bach's quantizer counts it 2+3, its notation 3+2); and a roll with a single bar marker takes the tempo of a tempo marker that stands before it (bach takes a quarter at 60).

Three switches under **View settings > Show** (and under Utilities > Preferences, "Editing a roll"): "Bars from the markers: lines and numbers", "The beats of those bars", "The tempo of each bar". All are on at first.

### Working with the markers

- **Copy, Cut and Paste (⌘C, ⌘X, ⌘V) work on the selected markers**, with their roles and values. A paste lands with the first marker under the mouse and the others at their distances from it; with the mouse away from the paper, at the playhead. "Paste At Original Position" in the paper's menu puts them at the times they were copied from, which is the way to carry the bars of one roll into another. A name the roll already has is made unique ("reprise 2"). As with notes and slots, Paste gives what was copied last.
- **A marker's menu** (right button on the marker) has Copy and Cut for that marker, or for all selected markers when it is one of several; "Paste Markers in Place of This One"; **"Select All Markers"** and **"Select All Markers With This Role"** (all bar lines of the roll in one step, to copy or delete them).
- **"Add Bar Line"** in the paper's menu (right button on empty paper or on a note) puts a marker there that is a bar line at once. The bar under the roll's name tells which bar it begins, its metre, tempo and length.
- **The inspector of a marker that begins a bar** says which bar it is ("Bar 3 of 36: 3/4, 1/4 = 41.2, 4367.79 ms") and has a field **"Tempo of its bar"**. A tempo typed there (72, or 1/8 144 to count in eighths) moves the bar line that ends the bar, alone: everything after it stays where it is, so the next bar becomes shorter or longer. It is refused, with a sentence, for the bar of the last bar marker and when the bar would run past the bar line after the next.
- Dragging a marker, renaming it and the Role menu are as before; the bars follow at once, and every change is one undo.

### A tick for each roll of a shelf

From Joost's test of 10d. When a bach shelf is among the files of an import, the window shows **"Rolls of the shelf"**: the names of its rolls, each with a tick, all ticked at first, with "All" and "None". A roll without its tick stays on the shelf: it brings no voices into the list, the box says "not ticked, stays on the shelf", and the bar under the library names what was left. Which rolls were ticked counts for that one import: it is not kept with "the choices made last" nor in a preset. With "import without asking" switched on, a shelf comes in whole, as before.

### Testing stage 11a

1. `git pull`, then `./build.sh` and `./build.sh tests`; the tests should end with "All 718 checks passed"; please push the report. Section 55 (the bars from the markers) is new, with ten rows; section 54 (the bach shelf) has one row more.
2. The last row of section 55 lays out the bars of four of Joost's rolls in `Temp/Roll view 2/roll txt` and names what it finds (Doodsbed: 36 bars in 3/4, a quarter from 18.5 to 67.8).
3. The checklist "Stage 11a" in the Claude doc "Maket — step 11: quantize and musical time, sign-off checklists".

Tried here on a virtual screen with Doodsbed: the strip with numbers, metre and tempi, the dashed first bar, a marker's menu, a bar line copied and pasted under the mouse (the bars renumber and the tempi of the two halves show), the inspector with "Tempo of its bar", the paper's menu with "Add Bar Line", the three switches in View settings. Not tried here: the keys with ⌘ on a Mac, the look of the small tempo note on a Retina screen, and the import window with a shelf (no shelf of Joost's is on the cloud machine; the model under the ticks is checked in section 54).

Known and left for later: markers are selected by click and ⇧-click, not by a rectangle, and several selected markers cannot be dragged together (copy and paste does that work for now). The bar numbers count the bars laid before the first marker too, as the measures of the score will be numbered. Nothing is quantized yet: that is stage 11b, which needs Joost's bach.quantize settings first.


### After the test of 11a (20 Dec): a project that did not open again

All 718 checks passed on Joost's Mac and every row of the checklist is OK. His words on the calls: a metre such as 5/8 or 7/8 without division markers counts 3+2 and 3+4 in the quantizer too; no rectangle for markers; bach.score items come first, before the quantizer.

He found a fault that is older than 11a: a new project, closed after a few imports, was greyed in the list of projects and refused with "project.json is not a Maket project file". The cause found here: in the import window an engine (or a name of the orchestra) chosen for **a voice that has no name**. The choices for single voices were written with the voices' names as the keys of a JSON object, and an object with an empty key cannot be read back; they are kept with the project ("the choices made last") and with each snippet, so both files became unreadable. Corrected the same day:

- The choices for single voices are written as a list of pairs. Older projects are read as before.
- **A project that was written in the unreadable way opens again**: it is read with that entry mended and written anew, and the bar under the library says once that it was repaired. The file as it was is kept beside it as `project before repair.json`. Snippet files with the same fault are mended with it; no snippet is lost.
- Nothing that cannot be read back is written over a project file any more: the text is read back before the file is replaced.
- A project.json that cannot be read says why ("project.json cannot be read: …" with the place in the file), in place of "is not a Maket project file".

One row in section 54 of the report makes such a project, breaks it the old way and opens it again: 719 checks. Should a project still refuse to open after this, the sentence in the bar names the reason; the `project.json` itself, put in `Temp` (not in `Temp/from Joost`, which git leaves out), shows the rest.

A build from nothing, when wanted: `rm -rf build build-tests`, then `./build.sh`. It was not needed for this fault, and the update of macOS had no part in it.


## Using stage 11a.1: a bach.score comes in as a roll

Maket works in proportional time: its paper is a roll. A bach.score is measured music, so it comes in **as the roll bach itself would play**: each chord stands at the millisecond at which bach sounds it, and the measures stay visible as bar markers, which the roll draws since stage 11a.

### Where a score comes in

Everywhere a bach.roll does, and nothing new has to be chosen:

- **File > Import** (⌘I) and a drop on the library: a text file that begins with `score` becomes a note snippet. The import window shows its voices as for a roll.
- **A bach shelf**: an item that holds a score becomes a note snippet like the rolls beside it (before, it was passed over). The line under the library says how many of the items were scores, by name. A score without a single note is still passed over, and named.
- **File > Open a bach roll** (⌘O), outside any project.
- **Update from file** reads the score again and converts it again.

The line under the library says what was done, for instance: "A bach.score of 2 voices and 2 measures, turned into a roll: 11 notes, 6 ties joined. The bars are kept as markers."

### What becomes of what

- **Time.** A duration is a part of a whole note; a whole note lasts 240 / tempo seconds (tempo counted in quarters; a tempo in another note value, such as a dotted quarter = 40, is counted over). A score without a tempo plays at a quarter = 60, as in bach. A tempo that begins inside a measure counts from its place.
- **A tempo that moves** (accelerando, rallentando: bach's interpolation switch) changes evenly towards the next tempo, by bach's own rule, so the notes stand where bach plays them.
- **Tuplets, beams and the other levels of the rhythmic tree** need no care: every chord carries its own written duration, and the levels are passed through.
- **Rests** take their time and leave no note.
- **Tied notes are one note** of their whole length. The note keeps the velocity, the slots and the breakpoints of the first of the tied notes. A tie does not reach over a rest. A tie with no note of that pitch after it is left, and counted in the line under the library.
- **Grace chords** stand before the chord they lead to. Each takes an eighth of its written value times bach's grace note equivalent (1/64 by default): a grace eighth at a quarter = 60 lasts 62.5 ms. When they would need more time than the chord before them has, they are pressed together into nine tenths of it.
- **Slots, breakpoints, velocities, voice names, clefs, MIDI channels, the slot definitions**: kept as they are; a roll has the same places for them.
- **Articulations** are left behind and counted (a roll has no place for them, and Joost uses none).
- **The measures become markers**: a time signature marker where the metre is set or changes, a bar line marker at every other measure, a bar line that closes the last measure, and a tempo marker at each tempo. With them the roll draws the bars, numbers, metres and tempi of the score (View settings > Bars), and they are what the quantizer of 11b will read. The score's own markers are kept, those tied to a place in a measure at the time of that place.
- **Voices with different measures** (bach allows that): the bar markers follow the first voice, since a roll has one row of markers. The line under the library says so.

The rules are read from bach's own code (`notation_commons.c`, `score_api.c`), not guessed.

### Limits, known

- The roll does not go back into a score here: that is the quantizer's work (11b onward).
- The bar line that closes the last measure opens a bar of its own after the music, as every last bar marker of a roll does since 11a.
- A tempo marker in the roll shows the tempo at that moment; of a tempo that moves, the roll's bars show the tempo worked out from each bar's length, as for any roll.


## Testing stage 11a.1

1. `git pull`, then `./build.sh tests`. Expected last line: **All 729 checks passed.** Push `Measurements/report.md` as always. Section 56 of the report is new; its last row reads every bach.score in `Temp/from Joost`, `Temp/scores` and `Temp/quantise examples` and lays each beside the roll it was quantized from.
2. `./build.sh`, open a project, and import the score of "voorzin" (`voorzin_score_v1a.txt`; File > Import). It should arrive as a note snippet of 18 voices. Put in `Temp/from Joost` (which git leaves out) together with its `_roll` file, it is also read by the test program at every run. Open it: the notes stand at their times, the bars are drawn with numbers, metres and tempi.
3. The same with one of the five scores in `Temp/quantise examples` (the files with an `s`), and its roll (the file with an `r`) beside it: the two snippets should look alike, the score's notes on its grid.
4. The best check is against bach itself: send a score through `bach.score2roll` in Max, write that roll to a file, and import both into Maket. The two snippets should look and play the same.
5. A shelf with a score on it: import it; the score is a snippet among the rolls.

The checklist with its rows is in the sign-off document of step 11.

Tried here: all 729 checks with both compilers, without warnings; the memory checker; the score of bach's own help file for `bach.score2roll` (two voices, tuplets of three and five, chains of ties, a marker tied to a place in a measure), which is one of the checks; a score file opened and imported on a virtual screen.

### Joost's own scores (20 Dec)

Joost sent the score of "voorzin" (kept out of the repository, in `Temp/from Joost` on the cloud machine) (18 voices, 19 measures, 27 tempi that move) and pushed five pairs in `Temp/quantise examples`: a roll and the score bach.quantize made of it. All six scores come in. The first version refused three of them: bach writes a `tupletinfo` note inside a tuplet's level, which the help file's score does not have; such notes are now passed over like `leveltype`.

Laid beside the roll each was quantized from (the first notes on each other), the notes of the converted score stand where the roll has them, as near as the quantizing left them:

| Score | Notes | Half of the notes within | Nine in ten within |
|---|---|---|---|
| 1s, strong pulse (accelerando) | 20, as the roll | 9 ms | 30 ms |
| 2s, irregular rhythms | 37, as the roll | 248 ms | 973 ms |
| 3s, chords | 49, as the roll | 0 ms | 125 ms |
| 4s, independent voices | 201, as the roll | 121 ms | 397 ms |
| 5s, long glissandi | 25 (the roll: 18, in fewer voices) | 43 ms | 107 ms |

Two things in these files are worth knowing, and are no fault of the conversion:

- **`2s` holds no tempo at all** (every measure has an empty tempo), so bach, and Maket with it, plays it at a quarter = 60, while the roll's bars stand for about 48. That is why its notes drift from the roll's. If that score was meant to carry its tempi, the export from Max left them out.
- **Scores 1, 4 and 5 begin later than their rolls** (2.5 s, 2.7 s, 0.6 s): they have an empty measure or two before the music where the roll has less time before its first bar. The converted roll keeps what the score says.

The file `voorzin_score_v1a_roll.txt` has 232 notes where the converted score has 246; as its name is the one the Python script gives its output, the difference is taken to be that script's (Joost: "it still had a lot of bugs"). The Python script was not used as a model: the rules come from bach's code.

Not tried here: a comparison against a roll that `bach.score2roll` itself made in Max of one of these scores (row 4 above). The times are worked out by bach's rules as read from its code; the pairs above confirm the plain tempi and the tuplets, but for the tempi that move (voorzin) and for grace chords there is no roll of bach's own here to lay beside.


### After the test of 11a.1 (20 Dec)

All 729 checks passed on Joost's Mac and every row and call of the checklist is OK. He added one wish (row 56): **MusicXML files exported from MuseScore and Dorico come in as roll snippets**, as a bach.score does. By his choice it is built in the same stage as the MusicXML export.


## Using stage 11b: the quantizer, first part

**Edition > Quantize…** (⇧⌘U) fits the notes of the roll in front into the bars its markers draw. The roll itself stays as it is: the result is a new snippet, or a bach.score file.

It needs bars: a marker with the role "time signature" where the music begins and a "bar line" marker at every bar (stage 11a). Without them it says so.

### The window

- **Smallest units.** Parts of a whole note, typed as in bach: `1/16 1/12` allows sixteenths and triplet eighths. In each beat every note begins and ends on a multiple of ONE of these units: units are not mixed inside a beat (bach's "forbid"), so triplets and sixteenths do not make 15-tuplets. What tuplets can arise is decided here: `1/12` and `1/24` give triplets, `1/20` quintuplets, `1/28` septuplets; a list without them gives none.
- **`dynamic`** makes the list depend on how much happens in a beat, as bach's default does: `dynamic [ 1/16 1/12 ] 10 [ 1/16 1/24 ] 15 [ 1/32 1/24 ]` takes the first list in beats with fewer than 10 events for each whole note, the second below 15, the third for everything denser. This is what stands in the field at the start. Round brackets read too.
- **Search.** *Greedy* (bach's default): the unit that suits the first note of the beat best. *Exhaustive*: every unit is tried and the one on which the lengths differ least from the played ones is kept.
- **Result.** *A new snippet* named "… (quantized)" beside the one in front: the same notes on the grid, with their velocities, slots and breakpoints, and the bars as markers. Or *a bach.score file*, which a bach.score in Max opens with `read`.

The field, the search and the result are remembered until Maket quits. Sets of settings saved under a name come in 11c.

### What it does, by bach's own rules

- **Each beat of a bar is a box**: a quarter in 3/4, a dotted quarter in 6/8, 3+2 in 5/8, or the bar's own "measure division" markers. Time inside a box is spread evenly, so the tempo follows the bar lines.
- **The tempo of each bar** is what makes its metre fill its time, rounded to two decimals, and written in the score where it changes.
- **Bars before the first marker.** When the first bar marker stands further in than a fifth of a beat, whole bars are laid before it until the start of the roll is covered, so the first measure may begin before 0 (in example 1: 2532 ms). bach does the same. The line of facts says by how much.
- **Near the edge of a beat**: a note that begins or ends closer to the edge than a fifth of the smallest unit is laid on the edge (bach's "box edge threshold", 20 %). A note played a hair before the bar line begins the next bar.
- **A note over several beats** is cut at the beats and tied.
- **A note that gets no length** on the grid (two notes for one line) is kept as a grace note before the next one, and counted. A rest or the tied end of a note that gets no length simply goes.
- **Every voice** of the roll is fitted by itself into the same bars.

After the command the line under the roll says what was done: how many beginnings were moved, by how much on average and at most (with the bar of the largest move), which units were used in how many beats, and how many notes became grace notes.

### Limits, known (stage 11c)

- Voices are not kept in step with each other ("preserve synchronicities"), and chords whose notes end at slightly different times are cut at each ending.
- The choices for small notes (delete, merge, grace notes, their thresholds), "try to avoid grace notes", the priority of the search and mixing units inside a beat are not there yet: this stage does what bach does with Joost's defaults as far as the plain cases go.
- Several measures between two bar lines, tempo from tempo markers or from divisions, and a tempo that compensates drift at each division are not there: one measure between two bar lines, one tempo for each bar.
- Slots whose points are placed in milliseconds are copied as they are; they are not stretched to the new length of a note.


## Testing stage 11b

1. `git pull`, then `./build.sh tests`. Expected last line: **All 738 checks passed.** Push `Measurements/report.md`. Section 57 is new; its last row lays your five examples beside bach's own scores.
2. `./build.sh`. Import `1r - strong pulse (accelerando).txt` from `Temp/quantise examples` into a project and open it. Edition > Quantize, leave everything, press Quantize. A snippet "… (quantized)" appears; the line under it tells what moved.
3. Import `1s - strong pulse (accelerando).txt` (bach's score of the same roll) beside it. The two should look the same, note for note, but one: with *Greedy* one note of measure 9 stands a hair earlier than bach's (on a triplet line where bach has a sixteenth line); with *Exhaustive* all twenty stand as in bach's.
4. Quantize again with the result "A bach.score file", open that file in a bach.score in Max: it should show the same music as bach.quantize's own result.
5. Type other units (`1/8`, `1/16 1/20`, `dynamic [ 1/8 1/12 ] 10 [ 1/32 1/24 ]`) and see the grid change. Type nonsense: it is refused with a reason.
6. The same with `2r - irregular rhythms.txt` beside `2s`.

Tried here: all 738 checks with both compilers, without warnings; the memory checker; the window opened on a virtual screen over example 1 (the click through to a new snippet in a project was not tried on the screen: the same steps are in the checks).

### Beside bach's own scores

How many of the note beginnings of bach's score stand in the same measure at the same place in Maket's, with bach's own smallest units:

| Example | Greedy | Exhaustive |
|---|---|---|
| 1, strong pulse (accelerando) | 19 of 20 | 20 of 20 |
| 2, irregular rhythms | 18 of 35 | 21 of 35 |
| 3, chords | 6 of 7 | 6 of 7 |
| 4, independent voices | 76 of 177 | 71 of 177 |
| 5, long glissandi | 18 of 18 | 18 of 18 |

Examples 1 and 5 come out as bach's. Example 2 does not yet, and here is what is known: nearly every note that differs stands one line of the grid earlier in bach's score than in Maket's, also where the played note lies nearer to the later line. With the roll and the bars as they are in the file, no setting of the search explains that; it looks as if the score was made from a roll whose notes stood a little earlier (some 50 to 100 ms) against the bars, or with settings I do not have. **The settings file that went with the examples did not arrive** (it lay in `Temp/from Joost`, which git leaves out). With the settings of each example the comparison can be made exactly; examples 3 and 4 also wait for stage 11c (chords, voices, small notes).


### After the test of 11b (20 Dec)

All rows OK. Joost's calls: the key becomes ⌥⌘U; the order of the settings for 11c as proposed; the line of facts under the roll is enough feedback for now. Example 2: bach's own score of it stands far from the roll as well (Joost quantized it again in bach with bach's own settings: the same score, up to 300 ms beside the roll). What that comes from is under "Examples 2 and 4" in stage 11c; the words "made with other settings" that stood here were a wrong reading of mine.


## Using stage 11c: the quantizer, second part

**Edition > Quantize…** is now **⌥⌘U**. Its window has two more rows and three more buttons:

- **Settings** (at the top). *As they stand* (what was used last, until Maket quits), *bach's own settings*, or a set kept under a name. Taking a set fills the units and the search; the other settings of the set are taken when a button is pressed.
- **All settings…** (⌘A) opens the second window. OK there brings back the first one.
- **Name of a set**, with **Keep set** and **Remove set**. Keep set keeps all settings as they stand now (the fields of this window and everything of the second) under the typed name; the same name again takes the place of the first. Without a typed name it keeps them under the name of the set that is taken. Remove set removes the set whose name is typed, or the one taken in the list. Both bring the window back.
- The text of the window says which of the other settings differ from bach's own.

The sets are in `~/Library/Application Support/Maket/quantize sets.json`, for all projects. After a change in the second window the list stands at *As they stand*: the kept set itself is not changed until it is kept again.

### The second window

| Setting | bach's name | What it does |
|---|---|---|
| Order of the search | quantizationpriority | The order in which the pieces of a beat get their length; each next piece is judged with the error the ones before left behind. Linear, backwards, notes first (longest or shortest first), rests first |
| Width of the search | approxwidth | How many multiples of a unit are tried on each side of the nearest one for a piece. 2 at the start |
| Small notes | smalleventshandling | What becomes of a piece that gets no room: deleted, merged into a neighbour, or a grace note |
| Merging | mergingpolicy | Which neighbour gets the time of such a piece (and its notes, with "merge"): the next, the previous, the smallest, the biggest, both |
| Thresholds (first number) | durthresh | Small notes: a piece no longer than this part of the smallest unit is given up before the search. 5 % |
| Thresholds (second number) | boxedgetiedurthresh | Box edge: the same for a rest or a tied piece at the edge of a beat. 20 % |
| Thresholds (third number) | gracedeletethresh | Grace notes: a piece no longer than this never becomes a grace note. 2.5 % |
| Try to avoid grace notes | trytoavoidgrace | Off: a piece may get no length where that is the nearest. On: every piece gets a length where it can |
| Discard grace notes when | discardgrace | Which pieces without length are dropped at once, by their ties. "Each note has a tie" at the start. A rest without length is always dropped (your table: always checked) |
| Preserve synchronicities | sync | All voices are cut together and share the unit of each beat, so what sounded together stays together |
| Tempi | tempohandling | None; from tempo markers; one for each bar; one for each beat (which follows "measure division" markers) |
| Tempo compensation | tempocompensation | When a tempo is rounded against the drift the rounding before left behind: only where the tempo changes, at each measure, at each division |
| Decimals of the tempi | tempodigits | 2 at the start |

The three thresholds are one field with three numbers, in per cent of the smallest unit: `5  20  2.5`. bach's "maxiterations" has no field: the search stops at bach's own bound of 1000 tries for a beat.

The button **bach's own** puts everything in this window back to bach's settings at the start.

### What changed under the hood

- The search is now bach's own, piece by piece with candidates, where 11b laid every cut on the nearest line. With the settings of 11b it gives the same result on your five examples but for a few notes of example 4.
- The edge of a beat follows bach more closely: only a rest or a tied piece at the edge is laid on it (11b laid every moment near an edge on it), and the per cents count from the smallest unit of the beat's own list.
- The tempi are rounded as bach rounds them, against the drift, so a tempo can differ by 0.01 from 11b's.
- The line of facts also tells notes that are gone or merged, beats where pieces had to be given up, the number of tempi and what their rounding costs.

### Not built, by choice

- **Mixing units inside a beat** (bach's "allow" and "smart mix"): your table has "forbid" as the usual one.
- **Several measures between two bar lines**: never used, by your table.
- **Merge with repetitions**: a chord of Maket holds a note once, so it would equal "merge".
- **Incoherent subdivisions**: belongs to how the bars are laid (11a), where such markers are dropped, bach's own default.

Say if one of these is wanted after all.

### Examples 2 and 4: why bach's score and Maket's differ (21 Dec)

Joost made the score of example 2 again in bach.quantize on 20 Dec, with bach's own settings (`2s - irregular rhythms v1b.txt`). It puts every note where the old score did; the old one only lacks the tempi. So the score was not made with other settings, as I had written: bach and Maket differ on this roll with the same settings.

Laid beside the roll measure by measure, bach's score shows one thing throughout: its notes stand earlier and earlier against the bars as the piece goes on. In the fourth measure a note is some 30 ms early, in the thirteenth 100 to 200 ms. The last note is played on the bar line of measure 14 (0.8 ms after it) and bach writes it a triplet sixteenth before that bar line, 208 ms early. The bars themselves are right: the tempi bach writes give the bar lines of the roll within 1 ms. It is the notes that slip against them.

The trial that shows it is in the checks (section 57, the row of the examples): the same roll with every note a little earlier, the bars left alone.

| Example | As the roll is | Notes 0.2 % earlier | Notes 0.3 % earlier |
|---|---|---|---|
| 2, irregular rhythms | 18 of 35 | 29 of 35 | 31 of 35 |
| 4, independent voices | 76 of 177 | 147 of 177 | 129 of 177 |

With that slip Maket lands on bach's score for nearly all notes, in both examples. So the search is not what parts them. Example 4 is the same story (there from about measure 16 on bach's notes stand a sixteenth early).

Examples 1, 3 and 5 show no slip.

**With bach's own source (21 Dec, later).** Joost sent bach's source (the archive `bach-master`, version 0.8.3 by its package file). It is kept outside this repository and only read. What it shows:

1. **The beats of a measure in turned order.** Where a measure has no division markers, bach.quantize lays its beats the other way round: `ts_to_beaming_boxes` gives 3/8 + 2/8 for a 5/8, and the loop in `markers_to_measureinfo_and_rat_durations` (`quantize.c`) walks that list from its end. So bach.quantize cuts a 5/8 as 2+3 and a 7/8 as 4+3. Maket cuts 3+2 and 3+4 (Joost's call in 11a). In 3/8, 4/8, 6/8 and n/4 it makes no difference.
2. **How a slip can travel.** bach quantizes each beat by itself, strings the results of all beats together and cuts that string into measures again. A beat that comes out short pulls every later note earlier.
3. **No loss in the code as it stands.** I followed every step with the roll of example 2: the hand-over from bach.roll (`roll_quantize`), the rough rounding to 4 ms that carries its error on to the next note (`ms_to_rat_durations`), the cutting into beats (`split_rhythm_to_boxes`), the stretching of each beat to its width, the small pieces, the tied pieces and the search. Each keeps the time whole to within 8 ms. A copy of those steps (written here in Python, not in the repository), fed with the roll file, gives 18 of 35: the score Maket makes with the beats turned, not bach's.
4. **The slip measured.** The same copy gives bach's score note for note, 35 of 35, when the notes are made shorter: every note by 3.5 to 3.9 ms, or all notes earlier by 0.32 to 0.36 %. (5.5 to 6 ms for each beat, or 10 ms for each measure, fit as well; example 2 alone cannot tell these apart.) Maket's own quantizer with the beats turned and the notes 0.35 % earlier also gives 35 of 35.

**Settled with Joost's print (21 Dec, noon).** Joost runs bach 0.8.9, whose source is not public, and sent what bach.quantize prints with `verbose 1` for example 2: the lengths in every beat as they enter the search. They show the notes already early when they enter (8 ms at the second note, 20 ms at the fourth, 28 ms at the eighth), so the loss happens before the search, in the rough rounding to 4 ms. In the 0.8.3 source that rounding carries its error on to the next length the right way: too short so far, so round the next one up. With the error carried the wrong way (too short so far, so round down again) the copy made here gives the very fractions of his print (`403/10080 3377/10080` in the second measure, `3209/20160 139/3360 139/3360 163/20160` in the fifth) and bach's score note for note, 35 of 35. The upshot in 0.8.9: every note is rounded down to 4 ms and every beat up, so each note loses 2 ms on average and each beat gains 2, and the notes slide earlier against the bars for as long as the piece lasts. Examples with rests or few notes hide it under a grid line.

Maket does not copy the slip: it lays each note on the line nearest to where it was played (Joost measured 0 to 10 ms for most notes in his test of 11b). `2s … v1b.txt` and `2s … v1c.txt` in the repository are the same file byte for byte, so the score with the tempi from divisions is not there yet.

### The build on the Mac (21 Dec)

The first push of 11c did not build on the Mac: one line in the order of the search left the kind of its answer to the compiler, and Apple's standard library gives an entry of a list of yes and no another kind than a plain yes or no. GCC and Clang with the GNU library accept it, which is why it passed here. Repaired, and from now on every source is also compiled here with Clang and Apple's kind of library (libc++) before a push.


## Testing stage 11c

1. `git pull`, then `./build.sh tests`. Expected last line: **All 751 checks passed.** Push `Measurements/report.md`. Section 58 is new.
2. `./build.sh`. Open `1r - strong pulse (accelerando).txt` in a project. Press ⌥⌘U: the Quantize window. (⇧⌘U does nothing any more; if you had set a key of your own in Utilities > Keys, that one stays.)
3. Quantize with everything as it stands: the same result as in 11b.
4. ⌥⌘U, **All settings…**: set "Small notes" to Delete, "Try to avoid grace notes" to Yes, OK. The first window is back and its text names what differs from bach's own. Type a name under "Name of a set" and press **Keep set**: the window comes back with the set in the list at the top.
5. Quit Maket, start it, ⌥⌘U: the set is still in the list. Take it, Quantize.
6. Tempi: with "From divisions" and the result as a bach.score file, the score in Max should show a tempo at every beat where the beats are uneven; with "None" no tempo at all.
7. A roll with two or more voices (`4r - independent voices.txt`): quantize once with "Preserve synchronicities" at No and once at Yes, and compare notes that sound together.
8. Take the set in the list and press **Remove set**.

Tried here: all checks with both compilers without warnings, every source compiled with libc++ as well (since 21 Dec), the memory checker, both windows on a virtual screen.


## Using stage 11d: MusicXML out and in, and the engraved preview

### A quantized roll as MusicXML

**Edition > Quantize…** (⌥⌘U) has two more results in its list:

- **A MusicXML file, for MuseScore, Dorico or Sibelius…**
- **A MusicXML file, with the names of slot 1 as text over the staff…** The same, with the name in slot 1 written over the staff wherever it changes.

Quantize asks where to write the file (`.musicxml`) and the line under the roll says what was written: parts, measures, notes and note heads, ties, tuplets, tempi.

The quantizer gives lengths; a notation program wants note values. They are worked out when the file is written, beat by beat (the beats are those of the quantizer, 5/8 as 3+2):

- A note that lasts one beat or several whole beats that make one value is one note (a half note over two quarter beats, a dotted half over both beats of 6/8).
- Inside a beat: plain values where the beat is cut in two, four, eight (a dotted beat in three, six); else a tuplet, 3 in the time of 2, 5, 6 or 7 in the time of 4, 9 in the time of 8.
- A length that is no single value (five sixteenths) is cut at the strongest place and tied. A value has one dot at most.
- Notes shorter than a quarter are beamed within their beat.

What is written with the notes:

| In the roll | In the file |
|---|---|
| Pitch | The step and accidental the roll draws, with MusicXML's names by eighths of a tone (`natural-up`, `quarter-sharp`, `sharp-down` …) and the alteration as a real number (0.25, 0.5 …), so that a program that plays the file has the exact pitch. An accidental holds for its measure |
| Voices | One part for each voice, with its name. A clef of several staves (FG, FFGG) is one part with those staves, every note on the staff it lies on, also inside a chord |
| Tempi of the quantizer | Metronome marks, with the tempo a program plays |
| Dynamics slot | Marks (`p`, `mf`, a `n` for nothing) and hairpins, at their places along the note |
| Lyrics, annotation | Syllables under the notes (a hyphen joins them), text over the staff |
| Articulations, note heads | Written when the roll has such slots |
| A glide | Glissando lines: every tied piece of the gliding note stands at the pitch the glide has reached there, with a line to the next in place of the tie, and a small note without a stem shows where the glide ends |
| Grace notes of the quantizer | Small eighths with a stroke |

### A MusicXML file into a roll

A MusicXML file comes in wherever a bach.roll or a bach.score does: **File > Open**, the library's **Import**, **Update from file**. Plain files (`.musicxml`), compressed ones (`.mxl`) and files with the ending `.xml` that hold a score are taken. The line under the roll says what came in and what was left behind.

- Every part is a voice with the part's name. A part on several staves (a piano) is one voice with a clef of several staves; several voices within a part go into the one voice of the roll.
- Every note gets the time its measure, its place and the tempi give it. An upbeat measure is as long as what stands in it. A file without a tempo comes in at a quarter = 120, as notation programs play it.
- Tied notes become one note, also through a grace note. A grace note takes its time before the note it leads to, by bach's rule (as a bach.score does).
- A note keeps the letter the file wrote it with (D flat stays D flat), and microtones come in by their alteration.
- A part that sounds another pitch than it is written (a clarinet in B flat) is brought to the pitch that sounds.
- The bars and tempi become markers, so that the roll draws them and a later quantize finds them.
- Dynamics go to the dynamics slot and set the velocities; hairpins begin at the note under which they begin. Lyrics go to the lyrics slot, words over the staff to the annotation. A glissando becomes a glide to the pitch of the note it leads to.
- Left behind, and named in the line: slurs, articulations, ornaments, fermatas, chord symbols, pedal marks. Repeats are not played out: every measure comes once.

### The engraved preview

**Edition > Engraved Preview** (⌥⌘P) shows a strip under the roll with the roll as engraved music: what the quantizer makes of it with the settings as they stand, written as MusicXML and drawn from that very text by Verovio. The **Preview** button of the Quantize window (⌘P there) shows the strip with the settings of the window, without writing anything.

- The strip is read only. It follows the roll half a second after every change, and the settings each time Quantize or Preview is pressed.
- Its head says how many measures are drawn and with which smallest units, or why there is no picture (a roll without bars, for one).
- Drag its upper edge to make it higher; the cross at the right closes it, as does ⌥⌘P.
- The music is one long system; the strip scrolls sideways and down.

### Limits, known (stage 11d)

- Verovio joins tied notes by the key they would have on a piano. Where two notes of a chord lie less than a semitone apart and both are tied, it can draw a tie to the wrong one of the two or leave one out (example 3 has three such places). The file itself has every tie on the right note, and MuseScore and Dorico read it so.
- The preview draws the whole roll. A very long roll takes a few seconds; the window stays free meanwhile.
- A glide with points between its ends is written by the pitch it has where each tied piece begins; a bend inside one piece is not in the file.
- On import, a single short word under the staff is taken for a dynamics word (cresc., dolce); other words go to the annotation.
- bach's own MusicXML writes no tempo when a score has none of its own, pitches to the semitone in Joost's examples, and no glides. Such a file comes in as it is.

### Repaired on the way

bach writes a level of grace chords as `[ [ leveltype 32 ] g [ 1/8 … ] ]`, the `g` after the level's type. Stage 11a.1 looked for the `g` first, so such a grace chord came in as a chord with a length of its own. bach's own MusicXML of example 3 showed it: the two files disagreed on that chord. It is a grace chord now, also in `voorzin_score_v1a.txt`.

### Beside bach's files

`Temp/quantise examples` has bach's own MusicXML beside each of bach's scores. Read by Maket, the two agree: the same voices, the same notes, every note at the time and with the length the score gives it (examples 1, 3, 4 and 5; the file of example 2 has no tempo). Section 59 of the report has the numbers.


## Testing stage 11d

1. `git pull`, then `./build.sh tests`. This first build downloads and builds Verovio, so it takes some minutes longer than usual. Expected last line: **All 777 checks passed.** Push `Measurements/report.md`. Section 59 is new.
2. The tests leave the MusicXML of your five examples in `Temp/written by Maket/MusicXML of 11d by Maket`. Open them in Dorico and in MuseScore: note values, tuplets, microtonal accidentals, tempi; in example 5 the dynamics and the glissando lines; in example 3 the chords on four staves.
3. `./build.sh`. Open `5r - long glissandi.txt` and press ⌥⌘P: the strip appears under the roll with the music engraved. Drag its upper edge up. Move a note in the roll: the strip follows.
4. ⌥⌘U, change the smallest units, press **Preview**: the strip shows the result of those settings. Compare it with the same file in the notation program.
5. ⌥⌘U, Result **A MusicXML file, for MuseScore, Dorico or Sibelius…**, Quantize, and open the file you wrote in Dorico or MuseScore. Once more with the names of slot 1.
6. Import: export a score of your own from MuseScore and one from Dorico as MusicXML (also once compressed, `.mxl`) and open them with File > Open, or Import in a project. Look at the bars, the tempi, tied notes, grace notes, dynamics, and play it.
7. Open one of bach's own files, `4s - independent voices.musicxml`, beside `4s - independent voices.txt`.

Tried here: all checks with both compilers without warnings, every source compiled with libc++ as well, the memory checker, the strip, the Preview button, the result list and the opening of a MusicXML file on a virtual screen. Not tried here: the build of Verovio on a Mac, and the files in Dorico, MuseScore and Sibelius.


## Using stage 11e: musical time and re-barring

A roll is in linear time: every note has its place in milliseconds. The bars its markers draw give every moment a second address: a bar, a beat and a part of that beat. This stage lets a roll be worked on by that second address, and lets the bars themselves be drawn anew.

### Musical time

**Edition > Musical Time** puts the roll in front in musical time, or back in linear time (also in **View settings**, under *Musical time*). It needs bars. A project keeps the choice with the snippet; a roll opened by itself has it for as long as it is open.

In musical time:

- **The paper shows the beat grid** in place of the even time grid: the note values of **View settings > Note values of the beat grid** inside every beat of every bar. `1/16 1/12`, the start value, draws each beat in four and in three at once. A value that does not go into a beat a whole number of times cuts it into the nearest number of equal parts, as the quantizer does. The lines of the beats are a little darker. Lines that would stand closer than four pixels are not drawn, but they are there.
- **Notes begin and end on those lines** when they are added, dragged or pasted, whatever the two Snap switches say. The control key held leaves a note between the lines, as in linear time.
- **A move goes along the beats.** The first of the dragged notes lands on the line nearest to the mouse; the others keep their distance from it in the music. So every note keeps its note value where the tempo differs: an eighth dragged from a bar at 120 into a bar at 80 lasts 375 ms there instead of 250.
- **The arrows go from line to line** (left and right), and from beat to beat with the key that goes faster. The arrows for the length take each end to its own next line.
- **Entry note by note** steps along the lines, and a digit gives a note of that many steps.
- **A tempo typed for a bar takes its notes along.** Select a bar line and type in *Tempo of its bar* (72, or 1/8 144): the bar gets longer or shorter, what is in it keeps its place in the bar, and everything after it, notes and markers, moves along. A tempo marker at that bar line says the new tempo. In linear time this field moves the next bar line alone, as before.

Two things work in both times, as soon as a roll has bars:

- The inspector of a chord has a field **In its bar**: `bar 3, beat 2 + 1/16`. It can be typed, as `3 2 1/16`, as `3 2` or as `3`.
- **Edition > Snap to the Beat Grid** takes the selected notes (all of them when none is selected) to the nearest lines, beginnings and ends.

**Quantize into a new snippet** now gives a snippet in musical time. Its beat grid takes the smallest units it was quantized with, and it remembers the snippet it came from: **Edition > Open the Linear Original** opens that one, which stayed as it was.

Nothing new is written into a bach file: musical time is the markers with roles the roll already has. On the build surface a snippet in musical time is a snippet like any other.

### Re-bar

**Edition > Re-bar…** takes the bars of the roll out and draws new ones. One undo takes it back.

| Field | What is typed |
|---|---|
| Time signatures | One, such as `3/4`, or a row taken in turn, such as `3/4 2/4`. Groups as `2+3/8` |
| Bars | `all`, or a passage by the numbers the bars have now: `5-12`, `5-` (to the end), or one number |
| Tempo | One of the three ways below |
| The new tempo | `72` (counted in the beat of the first time signature), or `1/8 144` |

The three ways:

- **As it sounds: no note moves.** The new bar lines stand where the music reaches them now, so every note keeps its note value and its time. Where the old tempo changes inside a new bar, that bar gets division markers at its beats, so that each beat keeps its own time (a 5/8 bar gets a marker at every eighth, as bach reads groups).
- **A new tempo: the notes keep their note values and move in time.** The new bars have one tempo. What follows the passage moves along, and a tempo marker says the tempo.
- **A new tempo: the notes stay where they sound and get other note values.** Bars of one tempo are laid over the notes. This is also how a roll without bars gets its first bars; quantize afterwards to see the note values.

When a passage does not end with a whole bar, its last bar gets the time signature of what is left (two bars of 4/4 into 3/4 give 3/4, 3/4, 2/4). The bar after a passage keeps its time signature; its bar line says so from then on. Markers that are no part of the bars stay with the music. Locked chords stay where they are and are counted in the line under the roll.

### Keys

The four commands have no key until you give them one (Utilities > Keys and mouse): Musical time, Snap to the beat grid, Re-bar, Open the linear original.

### Limits, known (stage 11e)

- Re-bar as it sounds: where an old tempo change falls inside a new *beat*, that beat gets one tempo, and the notes in it move to keep their note values. The line under the roll says by how much at most. In your example 2 re-barred into 3/4 that is 55 ms, in example 5 it is 62 ms; examples 1, 3 and 4 move nothing.
- With several note values on the grid (`1/16 1/12`) a move puts the first note on a line; a note that keeps its distance from it can come to stand between two lines. Snap to the Beat Grid takes it to the nearest one.
- The beat grid goes on for twenty seconds after the last note, in bars like the last one.
- When a note gets longer or shorter by a move along the beats, the points of a glide and of its curves keep their places by ratio.
- A roll opened by itself, outside a project, is in linear time each time it is opened.

## Testing stage 11e

1. `git pull`, then `./build.sh tests`. Expected last line: **All 791 checks passed.** Push `Measurements/report.md`. Section 60 is new (Test material is now section 61).
2. `./build.sh`. Open `Temp/written by Maket/Musical time of 11e by Maket.txt`, which the tests wrote: three bars of 4/4 at a quarter = 120, 80 and 60, a voice on the grid and a voice of three notes beside it. Choose **Edition > Musical Time**. The paper shows the beat grid, wider in the slower bars, and the line under the roll says that three chords are not on a line.
3. Drag a note of the lower voice: it lands on a line, and the inspector says where (*In its bar*). Drag once with control held. Press the left and right arrows, also with the key that goes faster. Select the three notes and choose **Edition > Snap to the Beat Grid**.
4. Select a few notes of the first bar and drag them into the second: they keep their note values, so they are longer there.
5. Click the bar line of bar 2 and type 60 in *Tempo of its bar*: the bar is longer with its notes, and all that follows is a second later. Undo.
6. **Edition > Re-bar…**, `3/4`, all, as it sounds: four bars of 3/4, two of them with division markers, no note moved. Undo. Once more for bars `1-2` with a new tempo of 60 and the notes keeping their values. Undo. Once more with the notes staying where they sound.
7. In a project: open one of your quantise examples, ⌥⌘U, result **A new snippet…**. The new snippet opens in musical time. Edit it on the beat grid, re-bar a passage, look at it in the preview (⌥⌘P), and choose **Edition > Open the Linear Original**. Close the project and open it again: the snippet is still in musical time.
8. Open a roll without bars and use Re-bar on it.

Tried here: all checks with both compilers without warnings, every source compiled with libc++ as well, the memory checker (it found one fault before the push, a bar read after its list of bars was gone, which is repaired), and on a virtual screen the beat grid, a drag, the arrows, Snap to the Beat Grid, a bar's tempo typed in the inspector, the Re-bar window, and Quantize into a snippet in musical time inside a project. Not tried here: the four menu items by the mouse (the virtual screen has no menu bar; they were reached by keys given for the trial), Open the Linear Original, and anything by ear.


## Using stage 13a: the proportion strip

Step 13 is the second part of the build surface. Its first stage brings the strip that Projet has under its time ruler: a way to lay out a form by proportions. There is one strip, in one layer.

### The strip and its frame

The strip lies under the time ruler of the build surface. It is shown in every project, old ones too, until you hide it: the **Proportions** button beside Snap, **Edit > Proportion Strip**, or *Hide the strip* in its menu. Its menu opens with a click on its label at the left ("Proportion: the surface 1'00.0"") or with a right click on the strip.

The strip measures a **frame**, and everything on it is a proportion of that frame. There are three kinds (menu, *Frame*):

- **The whole surface.** As far as the blocks reach, or a length you set: *Set the length of the surface…* takes 12'00", 12:00, 1'05.455" or a number of seconds. A set length is where the piece ends, so a form can be laid out before any block is there. The dark line at the end of the frame can be dragged, which sets the length too. *The surface as long as its blocks reach* takes the set length away.
- **A span.** Drag on the strip: from where you press to where you let go. Its two ends can be dragged afterwards. *Remove the span* gives the whole surface back.
- **A block.** Right click a block, *Use as the frame of the proportion strip* (or select it and choose it in the strip's *Frame* menu). The block gets a dashed outline, and the strip moves and changes length with it. When the block is removed, the strip measures the whole surface again.

Outside the frame the strip is greyed.

### Divisions and series

The lines of the strip are fractions of the frame: halves, thirds, quarters and so on up to twentieths. How many are drawn follows the zoom: a finer denominator joins when its lines stand at least 7 pixels apart, and a line gets its fraction written when there is room. The longest lines are the simplest fractions. The labelled lines run on faintly through the tracks. *Divisions* in the menu chooses the denominators one by one, or by a set (halves to sixths and eighths; up to twelfths; every one up to 20; primes up to 19; none), and takes your own denominator, also with decimals (7.5 gives seven whole parts and a half one). *Finer divisions appear as you zoom in* can be switched off: then every denominator you chose is drawn at every zoom, however close its lines come.

*Series* lays other points over them, in green: the golden section (one to three levels: 0.382 and 0.618, then the golden sections of those parts), Fibonacci (parts of 5, 8, 13, 21, 34, 55), harmonic (1/2, 1/3, 1/4 … up to a number), primes (the frame in N parts, a point at each prime below N), geometric (1, then times a factor, up to an end value: × 2, × 3, × 1.5, × φ, or your own start, factor and end), and a series you type (`1/7, 3/7, golden of 1/2`). Each can be measured from the start, from the end, or both.

### Catching, and the readout

With Snap on, and *Blocks, marks and the playhead catch on the strip* ticked in the menu, a block's start or end, a trimmed edge, a snippet dropped from the list, the playhead clicked on the strip and a dragged mark catch on the strip's lines. The order is: block edges, the playhead, the loop, the ends of the frame and the marks hold first (within 8 pixels); the strip's lines after them (within 6). Only lines that are drawn catch, so zooming in gives finer places. ⌘ held during a drag switches catching off, as before (*Snapping the other way round* in Keys and mouse).

While an edge moves, a dark label under the time ruler says where it lies: `start 3/11 of the surface  0'16.364"`. It speaks of the edge that was caught. An exact fraction is written as one; between the lines it is a decimal with the nearest fraction (`0.4661 ≈ 7/15`). At the ends it says "at the start of" and "at the end of". For a selected block the inspector has a line *In the surface* (or the span, or the block): from where to where, and how long, as proportions.

A block that is itself the frame is not caught by its own lines, and its label gives the time only.

### Marks

A **mark** is a named place on the strip, at a proportion of its frame. It belongs to that frame: a mark of the surface is shown when the frame is the surface, a mark of a block when that block is the frame, and it moves with it. Its line runs dashed through the tracks, and blocks and the playhead catch on it.

- Make one with a double click on the strip (it asks for the name, and catches on a line), or with **Edit > New Mark at the Playhead** (named m1, m2 …).
- Drag it. Right click it for *Rename…*, *Type its proportion…*, *Move it to the playhead*, *Put the playhead on it*, *Remove the mark*.
- A typed proportion is kept as typed and can name other marks of the same frame: `3/11`, `golden`, `1-1/phi`, `2/3 of 3/4`, `m1 + 1/8`, `golden of m2`, `(m1 + m2) / 2`, `27.3%`, `3:8` (the first part of 3 + 8). A mark that names another follows it when that one moves. A circle of names, an unknown name and a place outside the frame are refused with a line in the bar. Renaming a mark renames it in the proportions that use it.
- *Split the frame by a ratio into marks…*: `3:5:8` puts marks at 3/16 and 1/2, named with the letters you give (r1, r2 …).
- *Remove the marks of this frame* takes them all away.

A name begins with a letter and has letters, digits and `_`; phi, golden, pi, sqrt and of are words of the proportions and cannot be names.

Every change to the strip can be undone, is saved with the surface (`Surfaces/main.json`, under `proportions`), and changes nothing of what sounds.

### Keys

The two commands have no key until you give them one (Utilities > Keys and mouse, under Build surface): *Show or hide the proportion strip* and *New mark at the playhead*.

### Limits, known (stage 13a)

- One strip in one layer, by your word: no second layer, no proportions that a block keeps when its frame changes, no pinning of a block to a mark. A block that was caught on a line stays at its time when the frame changes afterwards.
- Marks are places only: they have no length and no colour of their own.
- The golden section's own labels (0.382, 0.618) are hidden where a mark stands on them.
- In a very short frame (a block of a few pixels) the labels crowd; zoom in.

## Testing stage 13a

1. `git pull`, then `./build.sh tests`. Expected last line: **All 805 checks passed.** Push `Measurements/report.md`. Section 61 is new (Test material is now section 62).
2. `./build.sh`. Open the project `Temp/written by Maket/Proportions of 13a by Maket`, which the tests wrote, and go to the Build surface. It is a one-minute surface with three blocks; "middle" begins on the small golden section (0'22.918") and "ending" on the large one (0'37.082"), where the marks "small" and "large" stand.
3. Zoom in and out: finer fractions join and leave. Open the strip's menu from its label and try *Divisions* and *Series*.
4. Drag a block along a track: its edge catches on lines and marks, and the label says where. Trim an edge. Drop a snippet from the list. Once with ⌘ held.
5. Double click the strip, name the mark, drag it, and give it a typed proportion (`small + 1/8`). Drag "small": the mark that names it follows. Rename "small".
6. *Split the frame by a ratio into marks…* with `3:5:8`. Undo it.
7. *Set the length of the surface…* to 1'30": the strip, its marks and the fit of the view follow. Drag the frame's end. Then *The surface as long as its blocks reach*.
8. Drag on the strip to make a span, move its ends, remove it. Right click a block and make it the frame; move and trim the block; make a mark inside it; choose the whole surface again and come back to the block.
9. Hide and show the strip. Close the project and open it again: the strip is as you left it.
10. The test of the plan: lay out a small form by proportions, beside the same in Projet.

Tried here: all checks with both compilers without warnings, every source compiled with libc++ as well, the memory checker, and on a virtual screen the strip with its fractions and marks, its menu, a block caught on 1/2 with the label, a new mark by a double click with a typed name, a mark's menu, a mark dragged, a span drawn, a block as the frame (moved, with a mark inside, and undo), a ratio split into marks, a typed surface length, hiding and showing, and the saved file. Five things were found and repaired on the way (the fit of the view ignored a set length; the typing field of the windows had no keyboard; the label of a block that is the frame; the bar's line of text under the new button; the wording at the frame's ends). Not tried here: the two menu items of the Edit menu by the mouse (the virtual screen has no menu bar; they were reached by keys given for the trial), zooming by the trackpad, and a real form beside Projet.


## Using stage 13a.2: the proportion strip in the edition view

Joost asked for this stage on 22 Dec, while he tested 13a: the same strip in the edition view, measuring the snippet, selected notes or a span. It is the strip of 13a with everything it has there. This section says what is different in a roll; the divisions, the series, the marks and what can be typed as a proportion are described under stage 13a above.

### Where it is

The strip lies under the time ruler of every roll in the Library and edition tab, between the ruler and the paper. It is shown until you hide it, and each snippet has its own. To hide and show it: **Edit > Proportion Strip** (the same menu item as for the build surface; it acts on what is in front), **View settings > The proportion strip under the time ruler**, or *Hide the strip* in the strip's menu. The strip's menu opens with a click on its label at the left ("the snippet", "the span 0'04.3"", "the 3 notes") or with a right click on the strip.

### The frame

- **The whole snippet.** From 0 to where its last note ends. A length can be set for the strip alone (*Set the length of the snippet for the strip…*, or drag the dark line at the frame's end), so that the strip measures a form that is not filled yet; nothing of the notes changes. *The snippet as long as its notes reach* takes the set length away.
- **The selected notes.** Select one note or several and choose **Edit > Selected Notes as the Strip's Frame** (also in View settings and in the strip's *Frame* menu, where it says how many notes and from where to where). The frame runs from where the first of them begins to where the last one ends; one note alone gives its own length. A selected voice counts as all its notes. The stretch is taken at that moment: it stays where it is when the notes are moved afterwards (see the limits). The *Frame* menu keeps it as *The notes taken before* so that you can come back to it from the snippet or the span.
- **A span.** Drag on the strip. Its ends can be dragged afterwards, and they catch on where notes begin and end, on the markers, the loop and the playhead. *Remove the span* gives the whole snippet back.

Outside the frame the strip is greyed. The lines with a written fraction run on faintly through the paper, the series in green, the marks dashed, and the two ends of a frame of notes or of a span as grey lines.

### Catching, and the label

With *Notes, markers and the playhead catch on the strip* ticked in the strip's menu:

- **Notes that are dragged** catch as one stretch: where the first of them begins or where the last one ends, whichever comes nearer to a line. A copy that is dragged does the same.
- **The end of a note** that is dragged catches (of several, the one that ends last).
- **A marker** that is dragged, and **a new chord** made with a double click on the paper.
- **The playhead** clicked on the strip, **a mark** that is dragged, and a new mark.

The ends of the frame and the marks hold first, within 8 pixels; the drawn lines after them, within 6. Where the strip catches, the even time grid of View settings is left out for that move; where it does not, the grid works as before. The control key held leaves a note between all lines, as it always did in a roll. On the strip itself ⌘ held turns catching the other way round for a mark or a span, as on the build surface.

In **musical time** the beat grid holds the notes: nothing in the paper catches on the strip there. The strip is still drawn, and its marks and its span catch as described.

While notes, an end or a marker are dragged, a dark label on the strip says where they lie: `start 1/4 of the 2 notes  0'02.933"`, `end 0.618 ≈ 8/13 of the snippet  0'04.944"`. For selected notes the inspector has three lines at the bottom: where they begin in the frame, where they end, and which part of it they are.

While notes are dragged the frame stays as it was when the drag began, also when it is the whole snippet and its last note is among them; it follows when the mouse is let go.

### Marks

As on the build surface: a double click on the strip, **Edit > New Mark at the Playhead**, drag, the right-click menu, typed proportions that can name other marks, the ratio split. A mark belongs to one of the three frames (the snippet, the notes, the span) and is shown when that frame is chosen.

### Undo, and where it is kept

Every change to the strip is a step of the roll's own undo, in the order in which things were done, between the changes to the notes. In a project the strip is kept with the snippet (in its file under `Snippets`, as `proportions`) and is there again when the snippet is opened. A roll opened outside a project keeps its strip as long as it is open. The strip changes nothing of what sounds and is not written into an exported file.

### Keys

Three commands, without a key until you give them one (Utilities > Keys and mouse, under *Roll: selecting and marking*): *Show or hide the proportion strip*, *New mark at the playhead*, *The selected notes as the strip's frame*. The two of the build surface keep their own entries.

### Limits, known (stage 13a.2)

- A frame of notes is taken once and does not follow the notes when they are moved, stretched or deleted afterwards: notes in a roll have no lasting name to follow them by. Select them again and take them again. The marks of the notes frame keep their proportions in the stretch that is taken next.
- When the last note of the snippet is moved, the whole-snippet frame changes with it, and so do its lines. A length set for the strip keeps it still.
- Notes that begin or end on an end of the frame catch back on it when they are dragged only a little; hold control to get past it.
- Only what the mouse drags catches: the arrow keys, paste, typed values, glide points, the dilation rectangle, bach's trim and entry note by note do not.
- The divisions and series are chosen per snippet; they are not shared between snippets or with the build surface.
- Snippets of sound have no strip.
- (Until 13b the build surface drew its own strip with the code of 13a. Since 13b both run on the same code.)

## Testing stage 13a.2

1. `git pull`, then `./build.sh tests`. Expected last line: **All 815 checks passed.** Push `Measurements/report.md`. Section 62 is new (Test material is now section 63).
2. `./build.sh`. Open the project `Temp/written by Maket/Proportions of 13a.2 by Maket`, which the tests wrote. It has three snippets: "phrase" (twelve notes in 16 seconds, a new strip), "golden" (eight notes in 8 seconds, the golden section shown, the marks "small" at 0'03.056" and "large" at 0'04.944") and "plain" (its strip hidden).
3. Open "golden". Zoom in and out, open the strip's menu from its label, try *Divisions* and *Series*.
4. Drag a note along the paper: its start or its end catches on lines and marks, and the label says where. Drag several notes together. Drag the end of a note onto "large". Once with control held.
5. Double click on empty paper near "small": the new chord begins on the mark. Add a marker (⌥⇧ click) and drag it.
6. Select two or three notes and choose **Edit > Selected Notes as the Strip's Frame**. Look at the inspector's last three lines. Move one of the notes: the frame stays. Take them again.
7. Drag on the strip for a span; move its ends; make a mark in it with a double click; **Edit > New Mark at the Playhead**; give a mark a typed proportion; *Split the frame by a ratio into marks…* with `3:5:8`.
8. ⌘Z several times: the strip's changes and the notes' changes come back in their order. Redo.
9. Choose the whole snippet again, *Set the length of the snippet for the strip…* to 20", then drag the frame's end, then *The snippet as long as its notes reach*.
10. Hide and show the strip (Edit menu, View settings). Open "plain" and show its strip. Close the project and open it again: each snippet has its strip as you left it.
11. Put a snippet with bars in musical time: its notes stay on the beat grid, the strip is drawn over it.
12. The test of the plan: lay out a phrase by proportions in "phrase", as you would on the build surface.

Tried here: all checks with both compilers without warnings, every source compiled with libc++ as well, the memory checker, and on a virtual screen the strip in "golden" with its marks and lines through the paper, its menu, two notes taken as the frame, notes dragged onto 1/4 with the label, the end of a note caught on "large", a new chord caught on "small", a marker dragged with its label, a span, a mark by a double click with a typed name, a mark at the playhead, a mark's menu and a typed proportion, a mark dragged onto 3/4, the ratio split, the frame's end dragged to 10", undo and redo of several of these, hiding and showing, View settings, and the strip kept over closing and opening the project. The build surface of the 13a trial project was opened as well, to see that its strip is as it was. Two things were found and repaired on the way: a dragged note end did not catch, and the inspector's one line was too long to read. Not tried here: the three menu items of the Edit menu by the mouse (the virtual screen has no menu bar; they were reached by keys given for the trial), musical time with the strip, a roll outside a project, and anything by ear.


## Using stage 13b: the build surface made comfortable

What step 3 left open on the build surface, handled as in Projet where Projet has it. Two things came along by your word on 13a.2: the surface's proportion strip runs on the same code as the roll's, and a snippet can be duplicated in the library.

### Several blocks at once

- **⇧ click** a block: it joins the selected ones, or leaves them. (⌘ was taken: it turns catching the other way round during a drag. The key can be changed under Utilities > Keys and mouse, *Mouse: the build surface*.)
- **Drag over the tracks**, starting on an empty place: a frame is drawn, and every block it touches is selected. With ⇧ held the blocks that were selected stay selected.
- **⌘A** (Edit > Select All) selects every block of the surface.
- A plain click on a block selects it alone. A click on empty tracks selects nothing and puts the playhead there (it catches on block edges; not while the surface plays).

The selected blocks have a blue outline. **Dragging one of them moves them all**, keeping their distances. The group stops at 0 and at the first and last track. It catches on the strip, on marks and on other blocks with the start or the end of the block you hold; the label on the strip speaks of that block. A click without a drag on one of several selected blocks selects that one alone.

**Duplicate** (⌘D) puts the copies as a group right after the last of the selected blocks, and selects the copies, so that ⌘D again repeats the passage. **Remove** (⌫) takes them all off the surface. Both are one step of undo.

While several blocks are selected the inspector says how many, on which tracks, where they begin and end together and how long that is, and, while the strip shows, where that lies in its frame. *Begin at* can be typed: the group moves as one.

Of several selected blocks none shows its handles (trim, fades, gain): select one to work on it.

### Cut at the playhead

**⌘T**, **Edit > Cut at the Playhead**, or the block's right-click menu. The selected blocks under the playhead are cut in two there; with nothing selected, every block under it. The second parts are selected afterwards, as in Projet, and the bar says how many were cut. With nothing under the playhead it says so.

- The two parts play what the block played. In a block of sound the cut is not heard while the parts lie where they were cut: they meet on the same sample. The fade at the block's beginning stays with the first part, the fade at its end with the second, and both keep the gain. Since 13b.1 each side of the cut has a fade of 5 ms, as in Projet (see stage 13b.1 below).
- In a block of notes, a note that sounds across the cut ends there and is struck again in the second part for the rest of its length. That is how a block plays a part of its roll since step 3, and it is audible on an instrument with an attack. Cut between notes when that matters.
- A cut closer than 10 ms to an end of the block is not made.
- A block that is the frame of the proportion strip: the strip stays with the first part.

### Swap two blocks

Select exactly two blocks, then **Edit > Swap the Two Blocks** or the right-click menu. As in Projet: the later one goes to where the earlier began, the earlier one ends where the later ended, and each keeps its length. On two tracks they change tracks as well. Swapped once more they are back. The command has no key until you give it one (Utilities > Keys and mouse, under Build surface).

### Typed values

Select one block. In the inspector **Starts at**, **Ends at** and **Length** are fields: click, type, Return. For a block of sound **Gain**, **Fade in** and **Fade out** are fields too.

- A time: `1'05.455"`, `1:05.455` or `65.455` (seconds).
- While the proportion strip shows, start, end and length also take a **proportion of its frame**: `1/3`, `golden`, `1-1/phi`, the name of a mark, `turn + 1/8`. As a start or an end it is that point of the frame; as a length it is that part of the frame. This is how a block is put exactly on a line that is too fine to catch. The block that is itself the frame takes times only.
- Gain: `-3.5`, `+2`, `0` (dB, from -60 to +24, kept to a tenth).
- Fades take a time. Together they cannot be longer than the block.

What cannot be taken is refused with a red line under the field, and nothing changes: a start before 0, a length under 10 ms, a block of sound longer than its sound has left from where the block begins in it, a gain out of range. A block made shorter keeps its fades within it. Every typed value is a step of undo.

### The right-click menu of a block

*Duplicate*, *Cut at the playhead*, *Swap the two blocks*, then the three of before for one block (*Use the whole snippet again*, *Gain back to 0 dB*, *Take its fades away*), the strip's frame, and *Remove*. A right click on one of several selected blocks keeps them selected and acts on all of them; a right click on another block selects that one.

### The proportion strip, on the shared code

The strip of the build surface is drawn and handled by the same code as the strip of a roll since this stage. It should look and behave as in 13a: the label at the left with its menu, divisions and series, marks, the span, the frame's end, the label that says where a dragged edge lies, the lines through the tracks.

### Duplicating a snippet

In the library, right click a snippet: **Duplicate**. The copy is a snippet of its own, right after the original, called "name copy" (then "name copy 2"). It has the same notes or the same sound in a file of its own, the engines and instruments of its voices, musical time and bars, and **the proportion strip of the original** with its marks, series and span. From then on the two are separate. The copy has no file to be updated from. A change that still waits in an open tab is written first, so the copy is of the notes as you see them.

### Keys

| Command | Key | Where to change it |
|---|---|---|
| Add a block to the selected ones, or take it out | ⇧ click, ⇧ with a frame | Mouse: the build surface |
| Select every block | ⌘A | Build surface |
| Cut at the playhead | ⌘T | Build surface |
| Swap the two blocks | none | Build surface |
| Duplicate, Remove | ⌘D, ⌫ (as before, now for several) | Build surface |

### What changed from before

- A drag on empty tracks used to move the playhead along; now it draws the selection frame, and a click there puts the playhead. The ruler and the strip move the playhead as before.
- A block of sound is put on the sample grid by where it begins and where it ends (before: by where it begins and how long it is). A block can sound one sample longer or shorter than before; nothing else moves.

### Limits, known (stage 13b)

- A group moves only among the tracks there are; only a single block makes a new track when it is dragged below the last one.
- Several blocks duplicate as a group after the last of them. Projet puts each copy after its own block; say so if you want that instead.
- Trim, fades and gain by the mouse are for one block. Typed values are for one block too, except the beginning of a group.
- No copy and paste of blocks, and no cut of a time range across all tracks: these were not in the plan.
- Start, end and length of a block of notes are typed as times or proportions, not in bars and beats.
- A cut does not look at the notes: it cuts where the playhead is.

## Testing stage 13b

1. `git pull`, then `./build.sh tests`. Expected last line: **All 828 checks passed.** Push `Measurements/report.md`. Section 63 is new (Test material is now section 64).
2. `./build.sh`. The test of the plan is your running project: the handling you know from Projet. For a first look there is `Temp/written by Maket/Comfort of 13b by Maket`, which the tests wrote: seven blocks on three tracks, notes and sound.
3. ⇧ click three blocks; drag one of them: all move. Draw a frame over the tracks. ⌘A. Click one of the selected blocks without dragging.
4. ⌘D on a group, twice. ⌫. ⌘Z for each.
5. Put the playhead inside a block of sound and press ⌘T. Play across the cut: nothing is heard of it. Cut a block of notes, once between two notes and once through a note.
6. With nothing selected, put the playhead where two or three blocks lie under it and press ⌘T.
7. Select two blocks and choose Edit > Swap the Two Blocks; again.
8. Select one block of sound and type a start (`12.5`), a length, a gain (`-4`), a fade in (`0.5`). Type a length that is too long.
9. With the strip showing, type `1/3` or `golden` as the start of a block; make a mark and type its name.
10. Look over the strip as in 13a: its menu, a mark dragged, a span, a block as the frame, a block caught on a line with the label. It should be as you left it.
11. In the library, duplicate a snippet that has a strip with marks; open the copy; change a mark in the copy and look at the original.

Tried here: all checks with both compilers without warnings, every source compiled with libc++ as well, the memory checker, and on a virtual screen: three blocks selected with ⇧ and moved together, a block taken out of the selection, a click on one of several, the selection frame, ⌘A, a group duplicated and removed with undo, a group moved a track down, a cut of a selected block and a cut with nothing selected, the block menu, a swap on two tracks and its undo, typed start (`1/3`), gain, fade and a refused length, a typed beginning of a group (`1/2`), the strip's menu, a mark dragged with its label, a span, a mark at the playhead, a mark's menu, a block dragged with its label, playhead and loop across the strip, and a snippet duplicated in the library with its strip. Not tried here: how any of it sounds (the cut in sound is checked sample by sample in section 63), and your running project.

## Using stage 13b.1: no click at the end of a block of sound

In your test of 13b you heard a loud click when the playhead passed the end of a block of sound. A block had no fade unless you gave it one, so a block that stopped inside its sound stopped on a full sample. Three things change, by your words on rows 192 and 208.

- **A cut gives each side 5 ms**, as in Projet: the first part gets a fade-out of 5 ms, the second a fade-in of 5 ms. The fades at the outer ends stay, within what is left of each part.
- **A new block of sound begins with a fade-out of 5 ms.** It is an ordinary fade: you see it in the inspector, you can type another length or 0, drag its handle, or take it away with *Take its fades away*. There is no standard fade-in, so that an attack at the very start of a sound stays as sharp as it is.
- **Where the two parts of a cut still lie together** (the second begins on the sample where the first ends, in time and in the sound, and both have the same gain), the two 5 ms fades are passed over in playing and the sound runs on unbroken. Move one part, remove it, or give the parts different gains, and the fades count. A fade longer than 5 ms at such a place is taken as made by hand and always counts. In Projet the level dips for 10 ms at a cut; here it does not.

A fade of 5 ms is too short to see at most zooms: the inspector shows it. At a cut whose parts lie together the two fades are still shown there, though they are passed over in playing.

### Limits, known (stage 13b.1)

- Blocks that were on a surface before this stage keep the fades they have. To give one the standard: select it and type `0.005` in *Fade out*.
- A copy made with ⌘D has the fades of its block, as before.
- The fades are straight lines. Where blocks overlap on a track they cross over at equal power, as before.

## Testing stage 13b.1

1. `git pull`, then `./build.sh tests`. Expected last line: **All 829 checks passed.** Push `Measurements/report.md`. Section 63 has one more row.
2. `./build.sh`. Drop a sound on a track and trim its end so that it stops inside the sound. Play past the end: no click. The inspector shows a fade-out of 0'00.005".
3. Cut a block of sound with ⌘T and play across the cut: nothing is heard of it.
4. Move the second part away, or remove it, and play: the first part ends without a click. Play the second part alone: it begins without a click.
5. A block that was on a surface before today still clicks if it stops inside its sound: type `0.005` in *Fade out*.

Tried here: all checks with both compilers without warnings, every source compiled with libc++ as well, and the memory checker. The levels at the end of a block and at a cut are checked in section 63 (a steady level falls to silence over the last 5 ms; parts that lie together play every sample as the uncut block did, also through a device at 44.1 and 96 kHz). Not tried here: listening.

## Using stage 13c: stretch for a block of notes

A block of notes can now play its snippet slower or faster. It is the stretch of Projet's containers, for a block: the snippet itself is not touched, and every block of one snippet has its own scale.

### Scale and kind

- **The scale** says how slowly the block plays its snippet: ×1.00 is the snippet's own tempo, ×1.50 half as long again, ×0.50 twice as fast. A block that is not at ×1 shows its scale in a small tag at its bottom right, and its miniature is drawn at that scale.
- **The kind** is one of the two of Projet. It says only what an edge and a typed length do:
  - a **stretch** block keeps its part of the snippet and changes its scale. Drag its end and the notes stretch with it; drag its start and they stretch towards the end, which stays where it is. Its tag reads *stretch ×1.50*.
  - a **window** block keeps its scale and shows more or less of the snippet, as every block did until now: the notes stay where they sound, and the block goes no further than the snippet does.
- A new block is a window at ×1. So nothing changes for the surfaces you have.
- **Switching between the two changes nothing that sounds.** A block that was stretched to ×1.50 and is then made a window still plays at ×1.50; its edges now trim it.

### Where you set them

- **The inspector** of a block of notes has two more fields. *Kind* is a list: window or stretch. *Scale* is typed: `1.5`, `1,5`, `x1.5`, `150 %` or `3/2`. A typed scale keeps the block's start and its part of the snippet, and makes the block that much longer or shorter.
- *Length* and *Ends at* follow the kind: for a stretch block they change the scale (and can be a proportion of the strip's frame, as before, so a block can be stretched to exactly a third of the surface); for a window block they show more or less.
- **The block's menu** (right-click) has *Stretch: an edge stretches the notes*, *Window: an edge shows more or less of the snippet* (the one that counts is ticked) and *Back to the snippet's own tempo (×1)*.
- While you drag an edge of a stretch block with the proportion strip shown, the readout tells the scale beside the time. Edges catch on the strip's lines and on other blocks as before, so a block can be stretched onto a proportion.

### What stretches

- The start and the length of every note, and the places of the markers that lie in the block's part (a `cpe` marker is sent at its stretched moment).
- A curve whose times are in ms, such as the level in slot 2, the gain in slot 3 and the controller curves: it reaches the note's new end.
- A glide and a curve that lies along its note as a share of it need no change: they follow their note.
- What does not stretch: pitch, velocity, the sound itself. A synth note's attack and release, a soundfont's or the ePlayer's samples and their own vibrato or tremolo are what they are; a note twice as long is held twice as long.
- A cut (⌘T) inside a stretched block gives two blocks with the same scale and kind; the second carries on in the snippet where the first stops. A duplicate keeps scale and kind. *Use the whole snippet again* shows the whole snippet at the block's scale.

### Limits, known (stage 13c)

- Only blocks of notes. A block of sound has no scale and no kind: a sound is never stretched (your word of 21 Dec).
- A scale from ×0.01 to ×100, and no block shorter than 10 ms.
- No keys yet for the kind or the scale: the inspector and the menu.
- Several blocks selected cannot be stretched together yet: one block at a time. Containers (13d) will do that for a group.
- When a snippet is made shorter in the edition view, its blocks keep their scale and show what is left, whichever their kind.
- A note that sounds where a block's part begins plays its remainder, as before, now at the block's scale.
- No warp (a scale that changes along the block), no transposition, no voice map: out of the plan by your word.

## Testing stage 13c

1. `git pull`, then `./build.sh tests`. Expected last line: **All 838 checks passed.** Push `Measurements/report.md`. Section 64 is new (Test material is now section 65).
2. `./build.sh` and open `Temp/written by Maket/Stretch of 13c by Maket` (written by the checks). The build surface has the snippet *figure* four times: as written, as a stretch block at ×1.50, as a window block at ×0.50, and a part of it at ×2.
3. **Against its snippet.** Play the first block, then the stretch block: the same figure, half as long again. The fourth note's glide takes longer, the last note's swell too. Then the block at ×0.50: twice as fast.
4. **Stretch by the edge.** Drag the end of the stretch block: the notes stretch, the tag follows. Drag its start: the end stays. With the proportion strip shown, let the end catch on a line of the strip.
5. **Window.** Right-click the block and choose *Window*: nothing changes in what plays. Now drag its end: it trims, at the same scale. Choose *Stretch* again.
6. **Typed.** In the inspector type `3/2` in *Scale*, then `2/3`, then `1`. For a stretch block type a length, or a proportion (`1/3`) with the strip shown: the scale follows.
7. **A part.** The block on the third track uses the snippet from 1 to 2.5 s at ×2. Drag its edges: more or less of the snippet, the notes staying where they sound.
8. **Cut.** Put the playhead inside the stretch block and press ⌘T: two blocks, both *stretch ×1.50*, playing what the one played.
9. With conTimbre or a plugin on a voice: a stretched block there, with a dynamics curve on a long note. The curve should reach the end of the longer note.

Tried here: all checks with both compilers without warnings, every source compiled with libc++ as well, and the memory checker. What a stretched block plays is checked note for note against *Stretch in Time* of the Edition tab, which is another piece of code (section 64). On a virtual screen: a block stretched by its end, the kind switched in the menu and in the inspector, a scale typed as `3/4`, a word refused in *Scale*, and both edges of a window block at ×2. Not tried here: listening, the ePlayer and plugins, the readout while an edge is dragged.

## Using stage 13d: containers

Selected blocks can now be grouped into a **container**: one block that holds them, with tracks and a timeline of its own. It is the container of Projet. A container is moved, duplicated, cut, stretched, muted and faded as one, and you can go inside it to work on what it holds.

### Making one, and the way back

- Select the blocks (click, ⇧-click, a frame, ⌘A) and press **⌘G**, or choose *Group into a container* in the block's menu or in the Edit menu. In their place stands one container on the upper of their tracks, from where the first began to where the last ended. It is named *group 1*, *group 2* and so on; the name is typed in the inspector.
- Nothing changes in what you hear. The container's inside has the tracks the blocks were on, each with the gain and the place left and right it had more than the container's own track.
- A container is drawn in a shade of violet with a double line, its name at the top, and a **miniature of its inside**: a row for every inner track, a bar for every block (blue for notes, sand for sound, violet for a container, with its own inside in it).
- **Ungroup** (**⇧⌘G**, or the menu) is the way back: the container goes and its blocks stand on the tracks they came from, where they sound. A container that was moved to another track first lays its blocks out from that track down, and a track is added where there is none.

### Going inside

- **Double-click** a container, or select it and press **⌘↓**: the surface shows its inside, with its own tracks, its own time from 0 and a proportion strip of its own. Everything of the build surface works there: blocks dragged in from the list, moved, cut, grouped again.
- The title at the top becomes a **row of names**: *Build surface › phrase › group 1*. Click a name to go back up to that level; **⌘↑** goes up one level. The container you come out of is selected.
- **Play, inside, plays the inside alone**, from its own beginning and at its own tempo (not at the container's scale). Back on the surface you hear it in its place.
- A container that shows all of its inside goes on doing so: add a block further on inside and the container is that much longer when you come out (at its scale). One that you have made shorter, so that it shows only a part, keeps its window.
- Undo and redo count per level: going inside or back up starts a new count.

### Stretch, window, scale

- A container has the two kinds and the scale of a block of notes (stage 13c). **A new container is a stretch container at ×1**, as in Projet: drag its end and what is inside stretches. As a window, its edges show more or less of its inside.
- **Stretched, the notes inside stretch** (starts, lengths, curves in ms, markers), and a container inside it stretches too. **A sound is never stretched: only its start moves.** At ×2 a sound begins twice as far into the container and plays as it is; at ×0.50 it begins half as far and is cut where the container ends.
- *Kind* and *Scale* are in the inspector and in the menu, as for a block of notes; *Length* and *Ends at* follow the kind and take a proportion of the strip's frame. *Show all of its inside again* in the menu undoes a window.
- Ungrouped while stretched, the blocks stand at their stretched places, the blocks of notes with the container's scale times their own.

### Mute, gain and fades

- **Mute**: *Muted* in the menu and in the inspector. A muted container plays nothing of its inside. Mute is there for every block now, not only for containers (a block that comes out of a muted container is muted too, and this is how you let it sound again). A muted block is drawn pale with the word.
- **Gain and fades** of a container are the handles you know from a block of sound: the squares at the top for the fades, the tag at the bottom left for the gain, and the fields of the inspector. They **act on the sounds inside and leave the notes as they are** (a note's loudness is its velocity and its curves). Fades of a container in a container work one times the other.
- Tracks inside have their own mute and solo: a solo inside silences the other tracks of that inside only. The mute and solo of the track a container stands on count for all of it.

### Cutting and copying

- **⌘T** cuts a container like any block: two containers, each with the whole inside, the first showing it up to the cut and the second from there. While the two lie together the sound runs on unbroken; apart, each sound that the cut went through ends or begins with the short fade of a cut (5 ms).
- A duplicate (⌘D) is a container of its own: changing the inside of one does not change the other. Containers that stay the same everywhere, kept in the library and linked, are the next stage (13e).

### Limits, known (stage 13d)

- A container lives only where it stands (your word, S8): no *Keep in the library*, no linking, no *Make unique* yet. That is 13e.
- A container stands on one track of the surface, however many tracks its inside has. Its sounds do not cross over with the blocks beside it on that track: crossings are made inside one level.
- Undo counts per level, and going inside or up forgets the steps of the level you leave.
- Play inside plays the inside alone, at ×1. To hear it at the container's scale, play it from the level above.
- Ungroup gives up the container's own fades (its gain goes to the sounds). A sound that a window container cut into gets the short fade of a cut on that side.
- The length of a container that shows all of its inside follows the last block inside. A container whose blocks were all removed keeps its length and is empty.
- The tracks of the level above are not drawn while you are inside (Projet's context strip is not there).
- No warp, no transposition, no voice map: out of the plan by your word.

## Testing stage 13d

1. `git pull`, then `./build.sh tests`. Expected last line: **All 853 checks passed.** Push `Measurements/report.md`. Section 65 is new (Test material is now section 66).
2. `./build.sh` and open `Temp/written by Maket/Containers of 13d by Maket` (written by the checks). The build surface has one phrase (two blocks of notes and two of sound on three tracks) five times: as the container *phrase*, as *phrase, slow* at ×1.50, as *phrase, soft* with -6 dB and fades, inside *two levels* (a container in a container, with a block of notes beside it), and as four loose blocks at the end.
3. **Group.** Select the four loose blocks and press ⌘G. Play before and after: the same. Rename the container in the inspector.
4. **Inside.** Double-click *phrase*. Move a block, drag a snippet in from the list, play. Click *Build surface* in the row of names: the container shows what you did, and is longer if you added something beyond its end.
5. **Stretch.** Drag the end of *phrase*: the notes stretch, the two sounds keep their length and move. Compare with *phrase, slow*. Type `1` in *Scale*.
6. **Window.** In the menu choose *Window*, then drag the end to the left: the blocks beyond it are no longer played. *Show all of its inside again* brings them back.
7. **Mute, gain, fades.** Mute *phrase, slow* in the menu. On *phrase, soft* drag the fade handles and the gain tag: the sounds follow, the notes do not.
8. **Two levels.** Double-click *two levels*, then the container inside it; come back with ⌘↑ twice, or with the row of names.
9. **Cut.** Put the playhead inside *phrase*, where a sound plays, and press ⌘T: play across the cut (no click, no gap), then move the second part away and play each (no click).
10. **Ungroup.** ⇧⌘G on *phrase, slow*: the blocks stand where they sounded, the notes at ×1.50.
11. With conTimbre or a plugin on a voice: a container with such notes, stretched, and one inside another.

Tried here: all checks with both compilers without warnings, every source compiled with libc++ as well, and the memory checker. What a container plays is checked against the same blocks placed by hand, notes and samples (section 65). On a virtual screen: four blocks grouped with ⌘G, a container opened by double click and two levels deep, back up by the row of names and by ⌘↑, the menu, the inspector of a container, a container stretched by its end, ungroup of a stretched container. Not tried here: listening, the ePlayer and plugins, the fade and gain handles of a container with the mouse.

## Using stage 13d.1: folders in the list of snippets

The list of snippets in the Library tab can now be ordered in folders. This is 15a of the plan, built now by your word of 23 Dec. A folder is a place in the list and nothing else: the snippets' own files stay where they are in the project's folder, a block on the build surface does not care in which folder its snippet lies, and nothing is ever removed by a folder.

### Making and ordering

- **+ Folder**, under *Import…* at the top of the list, makes a folder at the top of the list and asks for its name. *New folder inside…* in a folder's menu (right-click) makes one inside it; a right-click under the last row offers *New folder…* too.
- **A snippet goes into a folder** in two ways. Drag its row onto the folder (the folder gets a frame while you are over it), or onto a snippet that lies where it should lie; drag it under the last row to bring it back to the top of the list. Or right-click it and choose **Move to**: the top of the list, any folder, or *A new folder…*, which makes one and puts the snippet in it.
- **A folder goes into a folder** the same way, by dragging or by *Move to* in its menu, with all that lies in it. It cannot go into itself or into a folder that lies in it.
- **A click on a folder** opens or closes it; the small triangle shows which. The number at the right says how many snippets lie in it, the folders inside it counted too. Which folders are open is kept with the project.
- *Rename…* in the folder's menu. *Remove the folder* takes only the folder away: what lay in it goes to the folder it lay in, or to the top of the list.
- In each folder the folders come first, in the order they were made or moved there, then the snippets in the library's order.
- A duplicated snippet lies in the folder of its original. An imported or new snippet comes at the top of the list.

### Beside the build surface

- The list beside the build surface shows the same folders. A click opens or closes a folder there (for as long as the project is open: which folders are open is kept by the library's list); a snippet is dragged from inside a folder onto a track as before.
- Folders are made and ordered in the Library tab.

### Limits, known (stage 13d.1)

- No keys for the folders, and no arrow keys in the list.
- One row is dragged at a time. There is no order by hand inside a folder: folders first, then snippets in the library's order.
- A new or imported snippet comes at the top of the list, not in the folder you last looked at.
- No search in the list yet, and no colours for folders.
- 15b (a project made where you want it, *Save as*) is still in step 15.

## Testing stage 13d.1

1. `git pull`, then `./build.sh tests`. Expected last line: **All 859 checks passed.** Push `Measurements/report.md`. Section 66 is new (Test material is now section 67).
2. `./build.sh` and open `Temp/written by Maket/Folders of 13d by Maket` (written by the checks): nine snippets, four of them in *themes* (two of those in *themes / fast and low*), two in *sketches*, which is closed, a sound in *sounds*, and two at the top.
3. **Open and close.** Click *sketches*, then *themes*.
4. **Drag.** Drag *bridge* onto *themes*; drag it back under the last row. Drag *sketches* onto *themes*, then onto itself (nothing happens).
5. **Menu.** Right-click *ending*: *Move to* > *sounds*; then *Move to* > *A new folder…*.
6. **+ Folder**, a name; right-click it: *New folder inside…*, *Rename…*, *Remove the folder*: what lay in it is still in the list.
7. **Beside the surface.** In the Build surface tab the list has the same folders; open one and drag a snippet from it onto a track.
8. Close the project and open it again: the folders are as you left them.
9. One of your own projects with many snippets: order it.

Tried here: all checks with both compilers without warnings, every source compiled with libc++ as well, and the memory checker. On a virtual screen: a folder opened and closed, a snippet dragged into a folder, a folder made with *+ Folder*, the menus of a snippet and of a folder, the folders beside the build surface and a snippet dragged from one onto a track. Not tried here: *Move to* chosen in the menu, a folder dragged into a folder, a list long enough to scroll while dragging.

## Using stage 13e: nesting and linking

A container can now be **kept in the library**. It becomes a snippet, and from then on every block of it is **linked**: what the blocks hold is the snippet's, so a change inside one of them is a change in all of them. This is your S8, and it closes step 13.

### Keep in the Library

- Select a container and choose **Keep in the Library** in its menu (right-click) or in the Edit menu. The container becomes a snippet with the container's name. It appears in the list beside the surface and in the Library tab, with a picture of its inside and a small **diamond** before its name.
- The block you kept is the first block of it. It is drawn in a **green shade with a diamond** before its name, where a container that lives only where it stands is violet.
- **Drag the snippet from the list onto a track** for another block of it, on the surface or inside any container. A new block shows all of the container at ×1.
- A duplicate (⌘D) and the two halves of a cut (⌘T) of a linked block are linked blocks too.

### One change, everywhere

- **Go inside** any block of it (double click, ⌘↓) and work as you do in any container. The title line says *in the library, N blocks of it*, and every change is kept with the snippet at once: all the other blocks hold it, on every level, and so does the picture in the lists.
- **What belongs to the block stays the block's own**: where it lies, its track, its kind (stretch or window), its scale, its gain, fades and mute. So the same container can stand at ×1 in one place, at ×1.50 in another and as a window on its first half in a third.
- A block that **shows all** of the container goes on doing so: make the container longer inside and that block is longer (at its scale). A block you made a **window** keeps its window.
- Undo inside a linked container undoes it in all blocks.
- **The name** of a linked container is the snippet's: rename it in the library (*Rename…* in the snippet's menu) and every block has the new name.

### Make Unique

- **Make Unique**, in the menu of a linked block or in the Edit menu, breaks that one block off: it is a container of its own again, named *… variant*, holding what the snippet held at that moment. Changes in the snippet no longer reach it, and what you change in it stays there.
- *Keep in the Library* on a variant makes it a snippet of its own.
- A block of notes has no *Make Unique*: for a variant of a snippet of notes, duplicate the snippet in the library (your S7).

### Containers in containers

- A container of the library can hold blocks of another one, to any depth: a *phrase* that holds *cell* twice, a *section* that holds *phrase* three times. Change *cell* and every phrase and every section has the change.
- Stretch, window, mute, gain and fades pass down through the levels as in 13d: the scales multiply, a muted container silences all of its inside, gain and fades act on the sounds inside.
- **A container can never hold itself.** Dragging *phrase* into *phrase*, or into *cell* when the phrase holds the cell, is refused with a line that says why. The check goes through every level.

### In the library

- A container snippet stands in the list with its picture and *container, N blocks, length*. **A click on it shows it on the build surface**, inside the first block of it that stands there (a container is looked into and changed from a block of it). When no block of it stands on the surface itself, a line says so: drag it onto a track first.
- *Duplicate* makes a container snippet of its own with the same inside. *Rename…* renames every block. *Show the snippet's own files in Finder* shows `Snippets/<id>.surface.json`, which holds what the container holds.
- **Remove from the library** removes only the snippet: every block of it, on the surface and inside other containers, becomes a container of its own with what it held. Nothing that sounds is lost. The file goes to the project's Trash folder.
- When a snippet of notes that lies inside a container becomes shorter in the edition view, its blocks in the container keep within it, as blocks on the surface do.

### Several snippets into a folder at once (your row 287)

- In the Library tab, **⇧ click** picks every snippet from the one you clicked before (or the open one) up to the one you click, as the list shows them, as in Finder. **⌘ click** adds one snippet or takes it out again. Picked snippets are drawn with a frame.
- **Drag** one of the picked snippets onto a folder, onto a snippet that lies where they should lie, or under the last row: all of them go.
- Or **right-click** one of them: the menu says *N snippets* and offers **Move them to**: the top of the list, any folder, or *A new folder…*.
- A plain click picks nothing and opens the snippet, as before. A range passes over what lies in a closed folder.

### In the project's folder

- A container snippet is two files in `Snippets`: `<id>.json` (name, kind `container`, length) and `<id>.surface.json` (its tracks and blocks). A block of another container in it is written by its link alone.
- The surface's file names a linked block by its link and holds nothing of its inside, so a surface with many blocks of the same containers stays small.
- **A project saved by this stage should not be opened by an older build** once it holds containers of the library: an older Maket does not know the links and would show such blocks empty. Keep a copy of a real project before you open it in a newer build, as agreed.

### Limits, known (stage 13e)

- No keys for *Keep in the Library* and *Make Unique* until you give them one in Utilities > Keys (they are in the table under *Build surface*).
- A container snippet is looked into from a block of it on the surface, not in a tab of the Library.
- Several snippets can be moved together, not removed or duplicated together. The picking is in the Library tab; the list beside the surface drags one snippet at a time.
- *Make Unique* acts on one block. To break off several, do it for each, or duplicate the snippet in the library and drag the copy in.
- A block of a container that was removed from the library cannot be linked again to the old snippet (which is in the Trash); *Keep in the Library* makes a new one.
- Undo counts per level, as in 13d; removing or renaming a snippet in the library is not undone on the surface.
- Render and freeze are step 14.

## Testing stage 13e

1. `git pull`, then `./build.sh tests`. Expected last line: **All 870 checks passed.** Push `Measurements/report.md`. Section 67 is new (Test material is now section 68). Its last two rows are what a closing test would have held: the speed of a surface of 2400 blocks through three levels of linked containers, and the project for the next steps.
2. `./build.sh` and open `Temp/written by Maket/Step 13 by Maket` (written by the checks). The library has the folders *containers* (*cell*, *phrase*) and *material* (*figure*, *answer*, a sound). The surface of a minute and a half shows its proportion strip with the mark *turn* at the golden section. On it: *phrase* at the start and again from the mark at ×1.25; *cell* alone as a window; *cell variant*; *lives here*, a container that is not in the library; a block of *answer* stretched to ×2; two loose blocks at the end.
3. **Your test of the plan: a nested container placed twice and edited once.** *phrase* stands twice and holds *cell* twice. Double-click the first *phrase*, then a *cell* inside it. Move or remove a block there, or drag *answer* in. Come back up (⌘↑ twice): both phrases, all four cells in them and the lone *cell* on the Notes track have the change, and so have the pictures in the list. *cell variant* and *lives here* have not. Play.
4. **Keep in the Library.** Right-click *lives here*: *Keep in the Library*. It is in the list; drag it from there onto the *Free* track. Change the inside of one: the other follows.
5. **Make Unique.** Right-click the second *phrase*: *Make Unique*. Change its inside: the first phrase stays as it is.
6. **Never itself.** Go inside *phrase* and drag *phrase* from the list onto a track; go inside a *cell* and drag *phrase* in. Both are refused.
7. **Own place, own scale.** Stretch the first *phrase* by its end, mute the lone *cell*, give a block a fade: the other blocks of the same snippet keep theirs.
8. **The two loose blocks.** Select them, ⌘G, *Keep in the Library*, and place the new snippet three times, one of them inside *phrase*.
9. **In the library.** Click *cell* in the Library tab: the surface shows its inside. Rename *phrase* there: the blocks have the new name. Duplicate *cell*. Remove *cell* from the library: its blocks are still there and play, now as containers of their own (violet).
10. **Several snippets.** In the Library tab click *figure*, ⇧ click the sound: three are picked. ⌘ click *answer* to take it out. Drag one of the two onto *containers*. Pick some again, right-click: *Move them to* > *A new folder…*.
11. Close the project and open it again: everything is as you left it.
12. From here on your own projects, as agreed. Keep a copy of a project before you open it in this build.

Tried here: all checks with both compilers without warnings, every source compiled with libc++ as well, and the memory checker. What linked containers play is checked against the same surface with a copy in every block, notes and samples (section 67). On a virtual screen, in the project of step 2: a linked block selected (inspector) and gone into; a block removed inside *phrase* and, two levels down, inside a *cell*, seen in every block and in the list, and the files written; undo inside a linked container; *Keep in the Library* by the menu and the new snippet dragged onto a track; *Make Unique*; a container refused inside itself; a click on a container in the library; three snippets picked with ⇧ click, one taken out with ⌘ click, two dragged into a folder; the menu *N snippets*. Not tried here: listening, the ePlayer and plugins, *Move them to* chosen in the menu, renaming and removing a container snippet by the library's menu (their model is checked in section 67).

## Using stage 14a: the render

**Render** writes what the build surface holds out as one snippet of notes. By your word of 23 Dec a render is not made for playing: you listen to the surface. A render is a new starting point, to work on in Maket or to take elsewhere as a bach.roll, MIDI, OpenMusic or MusicXML file. So it is a snippet of the library like any other, and the empty Render tab is gone.

### Render…

- **Render…** is in the Edit menu, in the menu of a block (right-click) and in the menu of an empty place on a track. It has no key until you give it one in Utilities > Keys (*Build surface* > *Render*).
- A small window asks **what**:
  - **The whole surface**, from 0;
  - **The selected block(s)**, a container with all that is in it; the render begins where the first of them begins;
  - **The loop's stretch of time**, when a loop is drawn in the ruler (it need not be switched on); the render begins where the stretch begins;
  - **The container that is shown**, when you are inside one: its inside in its own time, unstretched.
  The likeliest choice is set: the selected blocks when there are any, else the container you are in, else the whole surface.
- **Name**: left empty, the render is named after what was rendered (*<project> render*, *<block> render*, *2.3 to 12.0 s render*, *<container> render*). A name that is taken gets a number.
- **Markers**: a marker with the name of each block of the rendered level where it begins, or none.
- The render lands in the folder **Renders** at the top of the list of snippets (made for the first one) and opens in the edition view. A line under the list says what it holds: how many notes from how many blocks, how many sounds, how many notes were cut at an edge, and anything that was left out or changed on the way. The surface stays as it is.

### What a render holds

- **The notes where they sound.** Each note stands at the time its block gives it, through every container, with its pitch, velocity, glide and the content of all its slots.
- **Stretch.** A block at ×1.50 gives onsets and lengths one and a half times as long, and the curves whose times are in ms with them, through all levels (the scales multiply).
- **Windows.** A block that shows a part of its snippet gives the notes of that part. A note that began before the part comes along with what is left of it: it begins where the block begins, on the pitch its glide had reached, and its curves go on from the height they had there. A note that sounds where the part ends is cut there. The same holds for the edges of a container and of the stretch of time you render.
- **One voice for every voice name.** Voices of the same name in different snippets fall on one staff, with the clef of the first of them. Two notes of one voice that sound together stay two notes; nothing is merged (*Align and Merge* in the Edition panel does that when you want it). The voices stand in the order of the project's instruments.
- A voice of the same name that plays on **another engine or instrument** gets a staff of its own, *flute (synth)*, and the line under the list says so: the slots of two engines mean different things, so their notes cannot share a staff.
- **What is muted is left out**: muted blocks and containers, muted tracks, the tracks a solo silences, and inside a snippet its muted notes, chords and voices and what a solo there silences. No note of a render is muted or solo.
- **The render has the project's slot table.** A snippet with a table of its own is brought to it on the way, and the line under the list names it.

### Sounds as placeholder notes

- Every block of sound becomes **one note**, as long as the block (as a container's window cuts it), in a **silent voice**: nothing of it plays. Its **slot 1** holds the sound's name in the library and its file in the project's folder, as text: `low tone - Sounds/092c7482.flac`. The roll shows it behind the note.
- There is one such voice **for every track that holds sound**, named after the track: *Tape (sound)*. A sound inside a container goes to the voice of the track the container lies on. These voices stand after the voices of notes, in the order of the tracks, on a percussion clef.
- Two sounds of one track that **cross** get two different pitches, so both stay readable. The pitch means nothing else.
- In a bach.roll file such a voice is on MIDI channel 4, which stands for sound files in your Max patch.

### Markers and the proportion strip

- The **markers of the snippets** come along at their moments, through containers and stretch, the commands to the ePlayer (`cpe…`) among them. The bars and tempi of a snippet in musical time do not: a render is in linear time.
- **A marker with the block's name** stands where each block of the rendered level begins (a container's name for a container). Blocks inside a container get none.
- **The proportion strip** of what you rendered is the render's own. Of the whole surface it measures the surface's length again, with its marks, divisions and series. Where the strip measured a block or a span, the render's strip measures that stretch as a span, with its marks. When you render a part and what the strip measured does not lie in it, the render's strip measures the whole render and the line under the list says that the marks stayed behind.

### Where a note came from

- Every note of a render remembers the block it came from (through its containers) and which note of the snippet it was. Nothing shows it yet: stage 14b uses it (the inspector, *Select the Notes of This Block*, *Render Again*).
- It goes with the note through every edit, copy and duplicate. bach's file has no place for it, so the project keeps it in `Snippets/<id>.sources.json` beside the roll's file. A roll file that was changed outside Maket no longer fits that file; its notes then say nothing, and nothing else is lost.

### What changed around it

- **Three tabs**: Library and edition, Build surface, Utilities. **⌘3 is Utilities now**; ⌘4 does nothing. If you gave the old third tab a key of your own in Utilities > Keys, that key now brings Utilities in front.
- The empty page **Capture** in Utilities is gone, by your word that you record with Loopback.
- A render is dragged from the list onto a track like any snippet of notes. Stage 14b adds the command that puts it in the place of the blocks it was made from.

### Limits, known (stage 14a)

- A render is a copy at one moment: it does not follow the surface afterwards. Render again for a fresh one; *Render Again* for a stretch of an edited render is 14b.
- With a solo on a track, the selected blocks on other tracks are left out, as everything else there. A line says so when nothing is left.
- A placeholder names its sound; it does not say where in the sound the block begins, nor its gain and fades.
- An empty voice of a snippet gives no staff: a render has the voices that hold notes.
- Undo on the build surface does not take a render away; remove it in the library.

## Testing stage 14a

1. `git pull`, then `./build.sh tests`. Expected last line: **All 881 checks passed.** Push `Measurements/report.md`. Section 68 is new (Test material is now section 69).
2. `./build.sh` and open `Temp/written by Maket/Step 14 by Maket` (written by the checks in step 1). Go to the Build surface. It is 40 s long with the mark *turn* at the golden section. On it: *figure* (flute and cello) with *answer* (flute and viola) over its end; two sounds that cross on *Tape* and one on *Room*; the container *cell* of the library at ×1.50; *answer* as a window; a muted *figure*; *figure* once more.
3. **The whole surface.** Edit > *Render…*, leave everything, *Render*. The Library tab shows the new snippet in the folder *Renders*, open. Expect 36 notes in *cello*, *flute*, *viola*, then *Lines (sound)*, *Tape (sound)*, *Room (sound)* with four placeholders that name their sounds; green markers with the blocks' names and *peak* three times; the strip of 40 s with *turn*. The muted block gave nothing.
4. **One staff for a name.** Around 3 to 4.5 s the flute staff holds the end of *figure* and the start of *answer* together. In the *cell* at 12 s everything is one and a half times as long, and the cello's swell with it.
5. **A window.** At 22 s the *answer* shows from 0.8 s for 1.5 s: its first notes are cut where the window begins and ends.
6. **Selected blocks.** Back on the surface select *answer* and ⇧ click *low tone*, right-click > *Render…*, type a name. The render begins where *low tone* begins.
7. **The loop.** ⌥-drag a stretch in the time ruler over the first blocks, *Render…*, choose *The loop's stretch of time*. Notes and sounds that cross its edges are cut there.
8. **A container.** Double-click *cell*, *Render…*: *The container that is shown: cell* is set. The render is the cell in its own time.
9. **Work on it.** Edit a render as any snippet; drag it from the list beside the surface onto a track; export it (bach.roll, MIDI, or MusicXML through Quantize) and open it where you would carry on.
10. **⌘3** brings Utilities in front; there is no Capture page.
11. Then a passage of a project of your own, as agreed. Keep a copy of the project first.

Tried here: all checks with both compilers without warnings, every source compiled with libc++ as well, and the memory checker. On a virtual screen, in the project of step 2: the Render window by a key given to it and from the menu of a block; the whole surface, two selected blocks under a typed name, the loop's stretch and the inside of *cell* rendered, each opened in the edition view with its voices, clefs, placeholders, markers and strip; the renders in the folder *Renders* in both lists; the Utilities tab without its Capture page.

## Using stage 14b: where a note comes from, and Render Again

Stage 14a gave every note of a render the memory of its block. This stage shows it and uses it. It is the last stage of step 14.

### Where a note comes from

- Select a note of a render: the inspector has two more lines under *Voice*.
  - **Rendered from**: `the block "figure", inside "cell", at 0.00 s`. The name is the block's name on the surface as it is now (its snippet's name when the block has none), with the containers it lies in and the moment it begins at its own level (here: at the start of *cell*). When the block has gone from the surface since, the line says so and names the snippet. For several notes: the one block they share, or *3 blocks*. A note you added yourself says *no block: added by hand*.
  - **Since then**: *as it was rendered* or *changed by hand*; for several notes *2 of 8 changed by hand*. A note counts as changed when anything the roll's file holds of it differs from what the render wrote: its onset, pitch, spelling, length, velocity, glide, the content of a slot, its name, or its marks (lock, mute, solo), since Render Again would take those away too. Changing a note back by hand makes it *as it was rendered* again.
- The inspector **moves with the wheel** now when its fields are more than the window is high (a thin bar on the right shows where you are); a field opened with Tab comes into sight. Before, the last fields lay over each other at the bottom of a low window.
- Right-click a note of a render:
  - **Select the Notes of This Block** selects every note in the render that came from the same block, in all voices; a placeholder selects itself.
  - **Show Its Block on the Build Surface** brings the Build surface in front, goes into the containers the block lies in, selects it and puts the playhead at its start. When the block or a container on the way is gone, a line says so.

### Render Again…

- **Render Again…** is in the Edit menu, in the menu of a note and in the menu of empty paper, while a render is in front. It has no key until you give it one in Utilities > Keys (*Roll: selecting and marking* > *Render again*).
- A render remembers **what it was made of**: the whole surface, certain blocks, a stretch of time, or the inside of a container. Render Again makes that again from the surface as the project holds it now and lays it into the render.
- **Where**: the whole render; the loop's stretch of time, when a loop is drawn in the ruler; or the stretch of the selected notes, from the first onset to the last end. **Voices**: all, or the voices of the selected notes.
- **The notes that begin in the stretch give way**, in the voices you took; a note that begins before it and sounds into it stays. The fresh notes that begin in the stretch come in their place. Notes outside the stretch and voices you did not take stay as they are. A voice the surface has gained since gets a staff; a voice that is empty afterwards keeps its staff.
- With **all voices** the markers of the stretch are renewed too (markers you set yourself in that stretch go with them; bar lines and tempi stay). With some voices the markers stay.
- **The warning.** When notes that give way were changed or added by hand, a window counts them first: *Of the 41 notes that give way, 1 note was changed by hand and 1 note was added by hand since the render was made.* Cancel leaves everything. When no hand was there it renders at once.
- It is **one step of undo** in the render. The line under the list says how many notes gave way to how many.
- When a render was made of **certain blocks** and they have moved together since, the render keeps its own beginning: the fresh notes stand later or earlier in it by as much as the blocks moved. What would begin before the start of the render is left out and counted in the line under the list.
- Render Again reads the surface as the project keeps it, which is the surface as you see it: every finished gesture there is saved.

### A render in the place of its blocks

- The Render window has a fourth choice, **And then**: *The surface stays as it is* (as before), or **One block of the render takes the place of the blocks of notes**.
- With the second, the blocks of notes among what you render, and the containers that hold only notes, give way to **one block** of the new render. It lies on the uppermost of their tracks, begins where the first of them began and is as long as the render. You stay on the Build surface; a line says *4 blocks gave way to one block of the render*. One undo on the surface brings the blocks back (the render stays in the library).
- **Sounds stay where they are**, and so does a **container that holds sound**, which the line names. The render made this way holds notes alone, no placeholders: the sounds are still on the surface, and a later render of the surface writes their placeholders from there.
- Muted blocks stay and stay muted. With a solo on a track only that track's blocks give way.
- It works for the whole surface, for selected blocks and for the container that is shown. For **the loop's stretch of time** it does not: a stretch cuts through blocks, and the line says so. The render is made all the same.
- Such a render has nothing left to be rendered again from, and Render Again says so.

### The placeholder's text (your answer on call 338)

- Slot 1 of a placeholder now reads `rain - Sounds/3f2a.flac - from 0.5 s - gain -3 dB - fade in 20 ms - fade out 250.5 ms`: the name, the file, **where in the sound the block begins**, its **gain** and its **fades**. A container's window that cuts into the block moves *from* along. Renders made in 14a keep their shorter text.

### Limits, known (stage 14b)

- **Renders made in stage 14a** do not know what they were made of, so Render Again does not offer itself for them. Their notes do know their block: the inspector's *Rendered from* and the two commands work; *Since then* stays away.
- Notes give way by **where they begin**. A long note that begins just before the stretch stays whole, also when the fresh copy has it differently.
- With all voices, **markers you added by hand** in the stretch are replaced with the others. Take some voices, or set them again.
- A render block's silent *(sound)* voices are notes like any others: when a surface that holds a block of an ordinary render (one with placeholders) is rendered, those placeholders come along as notes of that block. A render made *in the place of* its blocks has none, for that reason.
- The block of a render put in place may lie over a container that stayed on the same track. Nothing changes in what sounds; the container, which begins later, lies on top.
- A roll file changed outside Maket no longer fits the kept memory, as in 14a: its notes then say nothing.

## Testing stage 14b

1. `git pull`, then `./build.sh tests`. Expected last line: **All 889 checks passed.** Push `Measurements/report.md`. Section 69 is new (Test material is now section 70). Its seventh row is the speed on the large nested surface of 13e: 2,400 blocks, 19,200 notes.
2. `./build.sh` and open `Temp/written by Maket/Step 14b by Maket` (written by the checks in step 1). It is the surface of 14a's trial project with two renders in the folder *Renders*, both made **before** the surface moved on: since then *answer* lies at 5 s instead of 3 s, and the last block (32 s) is an *answer* where it was a *figure*.
3. **Where a note comes from.** Open *first render*. Click the cello's note at 12 s: the inspector says *Rendered from: the block "figure", inside "cell", at 0.00 s* and *Since then: as it was rendered*. Turn the wheel over the inspector if the lines are below the edge.
4. **A hand.** The flute's very first note was raised a tone by hand: *changed by hand*. The flute note at 10 s was added: *no block: added by hand*.
5. **The notes of a block.** Right-click the flute note at 22 s > *Select the Notes of This Block*: five notes in flute and viola, the window of *answer*.
6. **Its block.** Right-click the cello's note at 12 s > *Show Its Block on the Build Surface*: you are inside *cell*, with *figure* selected.
7. **Render Again, a stretch.** Back in *first render*, with the five notes of step 5 selected: right-click one > *Render Again…*. *The stretch of the selected notes, 22.00 s to 23.50 s* is set. *Render Again*: no warning, 5 notes gave way to 5.
8. **Render Again, all of it.** Click empty paper, Edit > *Render Again…*, *The whole render*. The warning counts 1 changed and 1 added of 41. *Render Again*: the answer now stands at 5 s, the end holds an answer, your two changes are gone; 39 notes. ⌘Z brings the 41 back.
9. **Some voices.** Select a few flute notes, *Render Again…*, *The voice of the selected notes: flute*: the other voices keep their notes.
10. **Blocks that moved.** Open *two blocks* (the figure and the answer of the start) and render it again: the answer's notes stand two seconds later.
11. **In their place.** On the Build surface, Edit > *Render…*, *And then: One block of the render takes the place of the blocks of notes*, *Render*. Four blocks give way to one on *Lines*; the sounds, *cell* (it holds a sound) and the muted block stay. Play: the same music. ⌘Z brings the four back.
12. **The placeholder's text.** In a render, the notes of the *(sound)* voices show name, file, *from*, *gain* and both fades.
13. Then a passage of a project of your own. Keep a copy of the project first.

Tried here: all 889 checks with both compilers without warnings, every source compiled with libc++ as well, and the memory checker, which found no memory fault (in its slow build two rows that measure time went over their limit: the lead of the first note, as before, and 24 tracks of sound at 96 kHz, which take 15 to 20 % of real time in the ordinary builds). The speed row here, in an ordinary build: 19,200 notes rendered in 0.07 s, kept in 0.2 s, read back in 0.06 s, counted in 0.04 s and rendered again in 0.1 s. On a virtual screen, in the project of step 2: the two inspector lines for a rendered note, a changed note, an added note and a selection; the inspector's wheel in a low window; *Select the Notes of This Block*; *Show Its Block on the Build Surface* into *cell*; Render Again for the stretch of selected notes and for the whole render with its warning and result; the Render window's *And then* and a whole surface rendered in place, with undo; Render Again refused for that render. Not tried here: anything by ear.

## The repository

```
build.sh            builds and opens Maket; with "tests", builds and runs the test program
CMakeLists.txt      what is built, and with which JUCE
Source/             the application
  Main.cpp            the application object and its window
  MainComponent.*     everything inside the window
  UI/                 interface code: tab row (with the Audio switch), panel buttons and edges, pages, the library with its tabs and start panel, preferences, inspector, colours, the roll view, the proportion strip as it lies under a roll's ruler (`ProportionStripView`), the music font, the keys page
  Platform/           what differs per operating system (on macOS: telling the system that Maket is busy)
  Model/              no interface code: the settings; what the window remembers; the project on disk and its library; the name, version and build stage; bach's list type; the roll; the keys and mouse table (`Bindings`); selecting, changing and undoing in a roll (`RollEdit`); the Edition commands and their presets (`Edition`); scripts on the selected notes (`Script`); proportions of a frame, their typed form, divisions and series (`Proportion`, taken over from Projet); the proportion strip that the build surface and a roll share: frame, marks, what a dragged time catches on, its kept form (`ProportionStrip`)
  Formats/            no interface code: reading and writing files (bach's text, bach.roll, bach.score into a roll, the bach shelf, MIDI files, OpenMusic instances, SPEAR analyses, MusicXML out and in)
  Engraving/          the way to Verovio, the engraving library (`Engraver`, built with Verovio's sources into a library of its own), and the texts of its picture (`EngravedText`)
  Engine/             no interface code: OSC messages, the sender and its thread, the ePlayer's commands, the timing test; what of a roll plays from where to where and on which engine (`Playing`), the transport (`Transport`), the synth (`Synth`) and the clock of the audio stream (`StreamClock`)
  Sound/              no interface code: a sound in memory, importing a sound file as a lossless copy, the change of sample rate, the player of one sound
  Audio/              the audio output: the device, and the call in which the synth fills each block
  Notation/           no interface code: which note and accidental a pitch is drawn as, the staves of each clef, how voices are stacked, the heads and accidentals of a chord, glides, the lines of marker names
Resources/Fonts/    the Bravura music font (Steinberg, SIL Open Font License), built into the app
Help/               what the Help window shows: a text file per topic (help-NN-name.md, in a small part of Markdown) and credits.txt; built into the app
ThirdParty/         code of others that is built into the app: TinySoundFont (Bernhard Schelling, MIT licence), which plays the soundfonts
Max/                patches for Max that belong to Maket (the OSC logging patch, the bach.roll reference)
Tests/              the console test program
Measurements/       its reports
Reference/python/   scripts from the design phase (file formats, checks); not part of the app
Temp/               Joost's test material, test saves, crash reports and screen captures
```

`Model/`, `Formats/`, `Engine/` and `Notation/` hold no interface code, so that the test program can build them without the window.

## Licence

Maket is published under the GNU Affero General Public License, version 3 (see `LICENSE.md`), the licence under which JUCE is used here.

The music signs are drawn with the Bravura font by Steinberg, which is built into the app under the SIL Open Font License (`Resources/Fonts/Bravura OFL.txt`). How notes are spelled, staves laid out, heads and accidentals placed and glides drawn follows the source of bach (GPL, version 3), read as a reference.

`Temp/Soundfont 4g2/GeneralUser-GS.sf2` is GeneralUser GS by S. Christian Collins, a soundfont for the tests, under its own licence (the text is beside it). It is not built into the app.

The engraved preview is drawn by Verovio 6.4.1 (RISM Digital Center, GNU Lesser General Public License, version 3). Its source is not in this repository: the build downloads it from github.com/rism-digital/verovio and builds it into the app, and its music fonts (Bravura and Leipzig among them, under the SIL Open Font License) are copied into the app.

`ThirdParty/TinySoundFont/tsf.h` is TinySoundFont by Bernhard Schelling, based on SFZero by Steve Folta, under the MIT licence (the text is beside it). It is built into the app and plays the soundfonts.

Scripts are run by the JavaScript engine JUCE brings, QuickJS by Fabrice Bellard and Charlie Gordon (MIT licence).

Nothing of conTimbre is in this repository or in the app. Each user needs their own conTimbre and points Maket at it.

bach (bach.roll, bach.score and the libraries around them) is the work of Andrea Agostini and Daniele Ghisi. Nothing of bach's code is in Maket, and Maket is no product of its makers. The same statement, the credits (`Help/credits.txt`) and these notices are in the app under *Help > About Maket*.

### After the test of 14b (24 Dec): step 14 is closed

Joost tested 14b on 24 Dec: all 889 checks passed on his Mac (the render of the large surface in 58 ms), and every row (349 to 365) and every call (366 to 379) of the checklist is OK. That closes step 14. Step 15 begins with 15b; its order, by his words of the same day, is 15b, 15c, 15d (the open engine over OSC), 15h (the script debugger), 15i (a build for Linux) and 15f (search in the list, colours for folders and sharing with an extensive Help menu) last. There will be no Windows build.

## Using stage 15b: a project where you want it, Save As

A project is a folder, and the folder's name is the project's name. Until now a new project was always made in the projects folder of the preferences, and a project could only be copied in the Finder. This stage lets you choose the place, and copies a project from within Maket.

### New project…

- The window has a third field, **Where**. Its first offer is *The projects folder* (Utilities > Preferences), as before. Below it come the folders your last projects lie in, when they are other folders, and **Another place…**.
- With *Another place…*, *Make* opens a folder dialog: choose the folder the project is to be made **in**. The project's own folder, with the project's name, is made inside it.
- **A project is not made inside another project.** A place that is a project's folder, or lies anywhere inside one, is refused, and a line says which project it is.
- A name that is taken in that place is refused: a project of that name, or a folder of that name that holds something. An empty folder of that name is used.
- **Names**: anything a folder can be called. Commas, brackets, accents and spaces are fine; `/ \ : * ? " < > |` and a dot at either end are not.

### Save As… and Save a Copy…

- Both are in the **File** menu, under *Open project…*. **Save As…** has the key ⇧⌘S; *Save a Copy…* has none until you give it one (Utilities > Keys > File).
- The window says what will be copied (the number of files and their size), offers a **name** that is free (*piece 2* beside *piece*; *piece copy* for Save a Copy) and asks **Where**: *Beside this project* first, then the projects folder, the folders of your last projects, and *Another place…*.
- **What is copied**: everything in the project's folder. The library and its folders, the rolls, their proportion strips, sounds and their kept files, the orchestra, soundfonts, the build surface and its settings, the plugins' settings, and any file you put in the folder yourself.
- **What is not**: the project's **Trash** folder (what you removed stays behind with the old project) and the Finder's own files (.DS_Store).
- Before the copy, everything that still waits is written: edits in open tabs, the surface, and the settings of the plugins as they are at that moment.
- **Save As** then goes on in the copy: the header shows the new name, the tabs that were open are open again with the same one in front, and the line under the list says *Saved as "piece 2" in … (18 files, 211 KB). You work in the copy now; "piece" stays as it was.* The old project is closed and unchanged; it is second in the list of projects opened last.
- **Save a Copy** stays where you are: *A copy was made: "piece copy" in … You are still in "piece".* The copy is second in the list of projects opened last.
- **While it copies** a window shows how far it is, with *Cancel*. A project of a few megabytes is copied before the window is seen. On the same disk the Mac copies a file without using room for it a second time (the file system, APFS, lets the two share what they have in common until one changes), so a project with gigabytes of sound is copied there at once too; to another disk it takes as long as the Finder would.
- **Cancel**, or a copy that fails halfway (a disk that is full, a disk that was pulled out): what was copied so far is put in the Mac's Trash, and the line says so. Nothing half-made is left as a project: `project.json`, which makes a folder a project, is copied last. Before it starts, the copy checks that the disk has room (not for a copy on the same disk of the Mac, where it needs none).
- The two projects are **independent** from then on. Nothing links them.

### The list of projects opened last

- Each line on the start page now says where the project lies: *piece   in ~/Documents/Maket*. Two projects of the same name in different places can be told apart.
- With the mouse over the project's name above the list of snippets, a tip shows the **whole name and the place**; the heading itself cuts a long name short when the list is narrow.

### Limits, known (stage 15b)

- **Plugins load again** after Save As, as for any project that is opened: a few seconds for large instruments. Their settings are those of the moment of the copy.
- After Save As the **Build surface** shows its top level again, not the container you were inside, and the undo history of the open rolls starts afresh, as after opening a project.
- **Imported files keep pointing where they pointed.** A snippet remembers the file outside the project it was imported from (for *Update from its file* and *Show its file in Finder*); the copy remembers the same file.
- There is **no Rename** for a project. Save As under the new name and throw the old folder away in the Finder, or rename the folder in the Finder while the project is closed (it then shows as *not found* in the list of projects opened last, and opens with *Open project…*).
- Cancel is looked at **between two files**: during one very large sound file it waits until that file is copied.
- When a name is refused the window closes and the line under the list says why; the command has to be given again.

## Testing stage 15b

1. `git pull`, then `./build.sh tests`. Expected last line: **All 894 checks passed.** Push `Measurements/report.md`. Section 70 is new, five rows (Test material is now section 71). The checks copy a project of about 200 KB a few times inside the tests' work folder; they put nothing in the Mac's Trash.
2. `./build.sh`. On the start page (File > *Close the project* if a project opens): the list **Projects opened last** says where each project lies.
3. **New project, another place.** *New project…*, a name with a comma (say `winter, first draft`), *Where*: **Another place…**, *Make*. Choose a folder outside your projects folder, the Desktop for one. The project opens; the Finder shows `Desktop/winter, first draft` with `project.json` in it.
4. **Not inside a project.** *New project…* again, any name, *Another place…*, and choose the folder `winter, first draft` itself (or its `Sounds`). It is refused, and the line names the project.
5. Open `Temp/written by Maket/Step 14b by Maket`, open *first render* and *figure* in two tabs.
6. **Save As.** File > **Save As…** (⇧⌘S). The window counts the files and offers *Step 14b by Maket 2*, *Beside this project*. *Save As*: the header reads the new name, both tabs are open again, the line under the list says what was saved where. In the Finder the new folder lies beside the old one, without a `Trash` folder.
7. **Independent.** Change a note in *figure* of the copy. Open the first project again (File > *Open project…*, or the start page): its *figure* is as it was.
8. **Save a Copy.** File > **Save a Copy…**, *Where*: *The projects folder*. You stay in the project; the line says where the copy went; the copy is second on the start page.
9. **A name that is taken.** *Save As…* with the name of the project itself: refused, nothing made.
10. **A large project and Cancel** (if you have one with a few gigabytes of sound): *Save a Copy…* to another disk or folder, and *Cancel* while the bar moves. The line says the copy was broken off, and the half copy lies in the Mac's Trash under the name you gave.
11. The mouse over the project's name above the list of snippets: the whole name and the place.

### After the test of 15b (25 Dec)

Joost's report of 25 Dec (Apple M4): all 894 checks passed. In the sign-off checklist of step 15 every row (380 to 397) and every call (398 to 411) reads OK, and he added none of his own. Stage 15b stands as built.

## Using stage 15c: the open engine, notes out

A voice on the engine **open** makes no sound in Maket and none in the ePlayer: it is played by a patch of your own, in Max or in anything else that reads OSC. Until this stage such a voice was kept and shown, and silent. Now Maket sends each of its notes, at the note's moment, as one OSC message that holds everything the note has.

### What a note is sent as

One message for every note, in the form bach.roll gives a note on its playout outlet:

```
note <voice> <channel> [ <onset> [ <cents> <duration> <velocity> [breakpoints ...] [slots ...] <flags> ] <chord flags> ]
```

- **voice** and **channel** are the instrument's own numbers (see below). **onset** is the note's time in ms, in the snippet or on the build surface; **cents** its pitch (6000 is middle C), whatever name the note is written with; **duration** in ms; **velocity** from 1 to 127.
- **breakpoints** is there when the note glides: each point with its place along the note (0 to 1), its cents from the note's pitch, and its slope.
- **slots** holds every slot the note has, each with its number, **as the snippet keeps it**: a text as its words, an llll as its list, a curve as its points (ms from the note's start, the value, the slope). Nothing is brought to an engine's units: the level in slot 2 is the 0 to 1 the roll has (for conTimbre Maket makes 0 to 127 of it; your patch gets what you drew).
- The message's **arguments are the words of that list**, one by one: a number is a number, a name is a text, and every bracket is a text of its own (`[` and `]`). Max's `udpreceive` hands them on as one message of atoms, which bach's objects read as the list it is: `udpreceive` > `route /maket/note` > `bach.playkeys cents duration velocity`, or `bach.keys note`, exactly as after bach.roll's playout outlet.
- A name that bach would take for something else when it arrives as an atom (a text slot that says `12`, or `C5`, or holds a bracket) gets a backtick in front, which is how bach itself writes such a name; bach takes it off again.
- Real numbers travel as the 32-bit numbers OSC has, which Max works with too: an onset is exact to a quarter of a millisecond an hour into a piece. The moment a note **arrives** does not depend on that number.

### An instrument's address

**Utilities > Instruments.** An instrument on the engine *open* shows *no address yet* until you give it one. Click its **Plays on** (or what stands to the right of it); one window asks for all of it:

- **Host** and **Port**: the computer (`127.0.0.1` is this one; another computer by its address on the network) and the port your patch listens on (`udpreceive 46010`).
- **Address of the message**: `/maket/note` unless you name another. Two instruments that go to the same port can be told apart by it (`route /grains /filter`).
- **Voice number it carries** and **Channel it carries**: the two numbers after `note` in the message. Your patch can sort by them (`bach.playkeys voicenumber`), as it does after bach.roll. An instrument that has no voice number yet is offered the first one no other has; the channel is 7 until you change it, the number a roll file has for a voice on this engine.
- **Delay (ms)**: how long after its moment a note leaves, from -100 to 5000. A patch that answers faster than the ePlayer gets a delay of some tens of ms to be in step with it, as Maket's own synth has its *synth timing*; a patch that needs time before it sounds can get its notes up to 100 ms early.
- **No Address (silent)** takes the host and the port away and keeps the rest.

Each instrument has its own address: several patches, on several computers, can each play their own voices. The addresses are kept in the project (`project.json`) and go with it.

### Playing

- **From a snippet** (Play, Play ps, Play sel, a loop) and **from the build surface**, alongside conTimbre, the synth, soundfonts and VSTi/MIDI. A note is handed to the thread that also sends the ePlayer's commands, with its moment, and leaves at that moment plus its instrument's delay.
- **Play from the middle**: a note that sounds where play begins is sent there, with what is left of it: the remaining duration, the pitch its glide has reached, the rest of the glide, and **every curve going on from the value it has there**. Texts and lllls stay whole. The same at the start of a block on the build surface that begins inside its snippet.
- **The end of a loop or of a block**: a note that still sounds there is sent with the duration up to that point, its curves ending at the value they have there.
- A block that plays **slower or faster** (stretch) sends its notes that much longer or shorter, their curves stretched with them.
- **Muted and solo** are judged as for every engine.
- **Stop** forgets every note that has not left yet. A note that has left is not called back: your patch has its duration. (A message that says "stop", and one that ends all notes, come with stage 15d.)
- **What stays silent is said**: *No address yet for the open engine: filter (Utilities > Instruments)*, on the line under the transport buttons, for a snippet and for the surface.

### The patch in the repository

`Max/Maket open engine.maxpat` listens on port **46010**, takes the notes that arrive as `/maket/note`, counts them, shows the last one whole, and takes it apart with `bach.playkeys` (voice, channel, onset, cents, duration, velocity, the glide, the slots). It sends every note on to `s maket_note`: put `r maket_note` in a patch of your own and you have the same list bach.roll's playout outlet would give. It was written by hand on a computer without Max and is not tried there: tell me what does not open or connect.

### Limits, known (stage 15c)

- **One message, one packet.** A message of more than 9000 bytes is not sent (a Mac's UDP packet holds 9216): that is a note with some 300 curve points in all. It is counted and said on the line under the buttons; the other notes go.
- **Only notes.** Nothing tells the patch that play began, stopped or went round a loop, where the playhead is, or that a marker passed: stage 15d. A curve is sent whole with its note, as bach does; a stream of values while the note sounds is 15d as well.
- **A curve whose times are a share of its note** (bach's *relative* mode; Maket's own tables keep curves in ms) is not cut when its note is entered in its middle.
- A **roll opened outside a project** has no instruments, so its voices on the open engine have no address and stay silent.
- UDP gives no answer: a note counts as sent when the system took it, whether or not a patch listens. A host name that does not exist is not reported.
- The **build surface** needs an audio output to play at all, as before; the cloud machine has none, so there the surface's notes were checked by the check rows and not in the app.

## Testing stage 15c

1. `git pull`, then `./build.sh tests`. Expected last line: **All 903 checks passed.** Push `Measurements/report.md`. Section 71 is new, nine rows (Test material is now section 72). Two rows send a few notes to listeners inside the test program, on this computer only.
2. In Max, open `Max/Maket open engine.maxpat`. (If it does not open or a cord is missing, that is mine to repair: say what you see.)
3. `./build.sh`, open `Temp/written by Maket/Open engine of 15c by Maket`. **Utilities > Instruments**: *grains* goes to 127.0.0.1, port 46010; *filter* has no address yet.
4. **Library**, open *for a patch*, **Play**. In the patch the count goes to 7, a note a second (none at 3 seconds, where the long note sounds); the third note shows its glide and its slots (a name in 1, a curve in 2 and in 7). The line under the buttons says *No address yet for the open engine: filter*. The voice *tone* is Maket's own synth: the notes of the patch arrive with its ticks.
5. **An address for filter.** Utilities > Instruments, click *Plays on* of *filter*: port 46010 as well, address `/filter`, voice 5, channel 8, delay 150. In the patch nothing of it shows (it routes `/maket/note`); change the patch's `route /maket/note` to `route /maket/note /filter` and connect the second outlet as the first, or give *filter* the address `/maket/note` and see voice 5 and channel 8 arrive between the others, 150 ms late.
6. **From the middle.** Click in the ruler at about 2.5 seconds and Play: the first note that arrives is the long one with a duration of about 1500, a pitch between 6200 and 6500, and curves that begin at the value they had there.
7. **Stop** while it plays: nothing arrives after it.
8. **A loop** over the long note (drag in the ruler with ⌥): every round sends it again.
9. **Build surface**, Play: the snippet whole, then at 10 seconds the part that begins in the long note, then at 15 seconds the same part twice as slow (durations twice as long, curves stretched).
10. **Your own playout patch**: give an instrument the port and the address your patch listens on (or put `r maket_note` in it), with the voice number and channel it expects, and drive a voice of it from a roll and from the surface. Set the **delay** by ear against a conTimbre voice or the synth.

### After the test of 15c (25 Dec)

Joost's report of 25 Dec (Apple M4): all 903 checks passed. In the sign-off checklist of step 15 every row (412 to 433) and every call (434 to 449) reads OK, and he added none of his own: the patch opened in Max, and bach took the notes apart. Stage 15c stands as built, but for one fault found while 15d was written: a snippet that holds voices on the open engine and nothing else stopped where its last note **began**, so that the playhead went back before that note had sounded out. The play now runs to the end of the last note (a check row of section 72).

## Using stage 15d: the transport, the markers, a curve as a stream

With 15c a patch got the notes. Now it can **follow**: it hears when play begins and where, where the playhead is, when a marker passes, when the loop goes round, and when play ends or is stopped. A curve can arrive **value by value** while its note sounds. And Stop tells every open instrument to end what it was sent.

### What the patch hears of the transport

These messages go to the **computer and port of every instrument on the open engine** (each place once, however many instruments go there), at their moment, without any instrument's delay:

| Message | Arguments | When |
|---|---|---|
| `/maket/play` | the place in ms | play begins (Play, Play ps, Play sel, the build surface) |
| `/maket/loop` | the loop's two ends in ms | a play with the loop begins (just before `/maket/play`), and again each time the loop goes round, at that moment |
| `/maket/playhead` | the place in ms | every 100 ms from where play began (your own time per instrument; 0: not sent) |
| `/maket/marker` | `marker <name> <ms> <role>` and what belongs to the role | the playhead reaches a marker |
| `/maket/end` | the place in ms | play has come to the end by itself |
| `/maket/stop` | the place in ms where the playhead was | you stop the play |
| `/maket/alloff` | the voice number and the channel of an instrument | right after `/maket/stop`, once for every open instrument |

- **A marker** has the form bach.roll gives one on its playout outlet, word for word as a note has since 15c: the word `marker`, its name, its place in ms, its role (`none` for a plain marker), and for a role that holds something (a time signature, a tempo) that as a list. A marker with **several names** has them between brackets (`marker [ long note ] 2000. none`), one without a name says `none`; `bach.keys marker` reads it. Every marker of the snippet is sent, whatever its role; on the build surface the markers of the snippets in its blocks, each at its place on the surface.
- **Play from the middle** tells where (`/maket/play 2500.`); markers before that place are not sent.
- **The end and Stop are two messages**, so that a patch can tell a play that ran out from one you broke off. After `/maket/end` no all notes off is sent: every note has had its duration.
- **All notes off** is for the notes a patch was handed and that still sound: Maket cannot call a note back, your patch has its duration. `/maket/alloff 1 7` says "end what you have of voice 1, channel 7". It is sent only when the play had handed over notes of the open engine.
- **Round a loop** the playhead's place starts again from the loop's beginning; no `/maket/end` is sent while the loop is on.
- **On the build surface** the patch is told as from a snippet, with the surface's own time. The play runs to the end of the surface, and the patch is told also when only sounds play there (so a patch can follow a surface that has no open voice in it at all, as long as the project has an open instrument with an address).
- An instrument can be set to **only the notes**: its place is then not told of the transport (unless another instrument at the same place is).

### A curve as a stream of values

bach sends a curve whole with its note, and so does Maket, unless you name the slot: **Utilities > Instruments**, the instrument's *Plays on*, the button **Transport and Streams…**, *Curve slots sent as a stream*: their numbers, such as `2 7`.

- A curve in such a slot is **left out of the note's message** (the note's other slots stay) and goes as messages of its own:

```
/maket/slot <voice> <channel> <slot> <value> <onset> <cents>
```

- **voice** and **channel** are the instrument's numbers, **slot** the slot's number, **value** the curve's value at that moment (as the roll keeps it: the level in slot 2 from 0 to 1), and **onset** and **cents** are those of the note it belongs to, exactly as in the note's own message, so that a patch with several notes at once knows whose value it is.
- The **first value** leaves at the note's moment, right after the note itself; then **one every 10 ms** (your own time per instrument, 5 to 1000); the **last** at the note's end. A value that equals the one before is not sent again (a curve that stays flat costs two messages). Values carry the instrument's **delay**, as its notes do.
- The curve's slopes are worked out: the values lie on the curve as it is drawn.
- **From the middle, at the end of a loop, in a stretched block**: the stream belongs to the note as it is sent. A note entered halfway has its first value from there; a block twice as slow has the same values over twice the time.
- Only **curves** can be streamed (slots of the kind *function*); naming a text or an llll slot is refused with the reason. A note that has no curve in a named slot is sent as before.
- **Address of a stream's values**: `/maket/slot` unless you name another (two instruments at one port can be told apart by it, or by the voice number).

### The settings

The window of 15c (*Where the notes of … go*) has a new button, **Transport and Streams…**: it sets what the window holds and opens a second one, *What else the patch of … hears*:

- **The transport**: *Play, Stop, the loop, the playhead and the markers are sent to this place too*, or *Only the notes*.
- **The playhead's place every (ms)**: 100 unless you change it; from 10 to 10000, or 0 for none. Of several instruments at one place the shortest time counts.
- **Curve slots sent as a stream**, **A value of a stream every (ms)**, **Address of a stream's values**: as above.

The instrument's line on the page says what is not the usual: *…, notes only* and *…, slot 2 as a stream*. All of it is kept in `project.json`; a project of 15c opens with the transport told, the playhead every 100 ms and no streams, so nothing changes for the notes until you ask for it.

### The patch in the repository

`Max/Maket open engine.maxpat` has a second part under the first (scroll down): what does not arrive as `/maket/note` goes on to a second `route`, which shows whether Maket plays, where play began, stopped or ended, the playhead's place, the loop, the last marker, the last all notes off, and the last value of a stream taken apart (voice, channel, slot, value, the note's onset and pitch). For a patch of your own: `r maket_transport` gives every transport message with its word in front (`play 2500.`, `playhead 2600.`, `marker coda 6000. none`, `loop 2000. 4000.`, `end 8000.`, `stop 6392.7`, `alloff 1 7`), and `r maket_slot` the values of the streams. The upper part is as you tried it in 15c. The new part was again written by hand without Max: tell me what does not open or connect.

### The slots of a voice on the open engine

Gone through once more, as the plan asks, and **left as they are**: slot 1 *sound* (a text), 2 *level* (a curve), 3 *depth* (a curve), 4 *message* (an llll), the general slots 20 to 24, and every slot you add yourself in the project (Utilities > Slots), of the kind you choose. Everything a note holds in them is sent, a curve whole or as a stream. Nothing in your ScAst players that I could read asks for another set-up (the players route the whole `note` list to a poly~; what the poly~ patches read is not in the repository). If your players read fixed slot numbers that differ from these, say which: the plan of an open voice is a small table.

### Limits, known (stage 15d)

- **A stream is worked out when Play is pressed**, for the whole play (round a loop: for each round). A play may hold 400,000 values; one that would hold more gets its values further apart, by a whole factor, and the line under the buttons says by how much. (A value every 10 ms for one curve is 100 a second: 400,000 is over an hour of one curve, or 40 curves at once for a hundred seconds.)
- **The transport messages carry no delay.** A patch that plays its notes late by an instrument's delay hears `/maket/play` at the true moment.
- **The playhead's place is sent on a grid from where play began**, not at each screen frame, and independent of *Play ps*.
- Stop sends `/maket/stop` and all notes off **when you stop**; a note that would have left in the same millisecond may have left just before.
- **Markers of every role** are sent (bar lines and tempi of a measured snippet too): `route` or `bach.keys` what you need.
- UDP gives no answer, as in 15c: whether a patch listens is not known to Maket.
- The **build surface** needs an audio output to play, as before: on the cloud machine the surface's transport messages were checked by the check rows, not in the app.

## Testing stage 15d

1. `git pull`, then `./build.sh tests`. Expected last line: **All 912 checks passed.** Push `Measurements/report.md`. Section 72 is new, nine rows (Test material is now section 73). Three rows send messages to a listener inside the test program, on this computer only, and take a few seconds.
2. In Max, open `Max/Maket open engine.maxpat` anew (it changed) and scroll down to *The transport, the markers, a curve as a stream*.
3. `./build.sh`, open `Temp/written by Maket/Open engine of 15d by Maket`. **Utilities > Instruments**: *grains* reads `/maket/note, voice 1, channel 7, slot 2 as a stream`, *filter* `/filter, voice 5, channel 8`; both go to port 46010.
4. **Library**, open *followed*, **Play**. In the patch: *plays* goes on, *began at* 0, the playhead's place counts up in steps of 100, the last marker reads `marker begin 0. none`, then `marker [ long note ] 2000. none` (two names: a list), then `marker coda 6000. none`. At the end *plays* goes off and *ended at* reads 8000. The upper part counts the notes of *grains* as in 15c.
5. **The stream.** While the long note sounds (2 to 4 seconds) the lower row shows slot 2 with a value that goes from 0 up to 1 and back to 0, in steps of 0.05 (a value every 50 ms), with the note's onset 2000 and pitch 6200. The long note itself, in the upper part, shows its slots **without** slot 2 (the name in slot 1 and the curve in slot 7 are there).
6. **Stop** in the middle: *plays* goes off, *stopped at* shows the place, and the all notes off box reads `1 7` (after `5 8`; the Max window shows both when you put a `print` on `r maket_transport`).
7. **From the middle**: click in the ruler at about 2.5 seconds, Play: *began at* about 2500, the stream starts at about 0.5.
8. **A loop**: drag in the ruler with ⌥ over the long note, *Loop* on, Play: *loop from* and *loop to* show its ends, and the playhead's place starts again at each round.
9. **The settings**: Utilities > Instruments, *Plays on* of *grains*, **Transport and Streams…**: put `2 7` under the curve slots and 20 under *A value of a stream every*; Play: slot 7 arrives as a stream too, both with a value every 20 ms, and the long note shows neither curve. Try `4` there: refused, slot 4 holds no curve. Set *The playhead's place every* to 0 for both instruments: no playhead messages. Set both to *Only the notes*: the lower part of the patch stays still.
10. **Build surface**, Play: the patch is told of the play, the playhead runs with the surface's time, the notes and the stream of the two blocks arrive (the second block begins in the middle of the long note: its stream starts at about 0.5), and `/maket/end` comes at the end of the surface.
11. **Your own patch**: a `r maket_transport` in a patch of yours, `route play stop end playhead marker loop alloff`, and what you want it to do with them; a `r maket_slot` for a curve you want as a stream.

### After the test of 15d (25 Dec), and the plan for the end

Joost tested 15d on 25 Dec: all 912 checks passed on his Mac, and every row (450 to 468) and every call (469 to 483) of the checklist is OK. Two things he asked for the same evening:

- **The last two stages as one.** The debugger for scripts (15h) and the stage of search, folder colours, Help and sharing (15f) are built in one go, as stage 15f, so that the first full version stands.
- **Utilities tidied.** The greyed-out entries *Plugins*, *Orchestra* and *Quantize* in the list of Utilities are gone: plugins are on the page Instruments, quantising is in the Edition menu, and the orchestra generator was set aside.

After 15f comes, on his word only: a long round of his own testing with real projects; then the build for Linux, as a step of its own in a thread of its own.

## Using stage 15f: a debugger for scripts, the list searched, colours for folders, Help

The last stage of the first full version. Everything below is also in the app's Help, in the topics *Scripts*, *Projects and the library* and *Maket on another Mac*.

### A debugger for scripts

The engine that runs scripts (QuickJS, through JUCE) has no debugger to ask, so Maket prepares a run that is to stop: at the beginning of every line on which a statement begins it writes a question, *does the run stop here?* The lines keep their numbers, and a script that is run without marks is run as it is written.

- **Mark a line**: click left of its number in the script window, or press **⌘B** on the line of the caret. A red dot shows the mark; a second click takes it away. Marks follow their lines while you type. A new or another script starts without marks.
- **Run** (⌘↩) with marked lines **stands still at the first marked line it reaches, before that line is done**. The line gets a band, and a panel beside the console lists **the script's names with their values at that moment**: the names declared last come first, functions are left out, and a long value is cut short (160 characters; a text at 200).
- While the run stands still, Run reads **Continue** (⌘↩): on to the next marked line. **Step** (⌥⌘↩) goes one line on, into called functions too. **Stop** ends the run; nothing is changed, and the console says the run was stopped.
- **Step with no run going** begins one that stands still at its first line.
- **The time a run stands still does not count** for *How long a script may run*.
- **Where a run can stop.** Only where a statement begins. A mark on another line (the middle of a list, a line that begins with `else`, a closing brace) moves to the next line that can stop, and the console says so. **The line after an `if (...)` or an `else` without braces cannot stop**: the question would take the place of what the `if` governs. Give it braces.
- **Try** runs the script and **changes nothing**: the console lists what a run would change, note by note (`the note at 500 ms, voice 0, mc 6200: vel 64 → 127`; a new note, a note taken out; at most forty lines), and what it would give (*12 notes changed*, a new snippet, and so on).
- **Values while it runs**: `post(...)` writes to the console without stopping, as before.
- **A fault** names its line in the console, and the line is selected in the editor, as before. The examples have a ninth, **a fault to find**, to try all of this on: line 14 adds where it should multiply.
- Marks belong to the script window. A script applied from the Edition panel, the menu or a key **does not stop**.

### The list of snippets, searched

- A field **Search by name** stands above the list in the Library and above the list beside the build surface. **⌥⌘F** (View > *Search in the List of Snippets*) puts the keys in the one of the tab in front, and shows the list when it was hidden. (⌘F is *Distribute evenly in time*, bach's key.)
- **A snippet is found when its name holds every word typed**, in any order; capitals and accents are of no account: `flute long` finds *Long tone, Flûte*.
- While something is typed the list shows **the snippets found, under their folders, with every folder that holds one opened**; folders without a find are left out, and a click on a folder does nothing. Beside the field stands how many were found, or *none found*.
- **Escape** empties the field: the list is as it was, with the folders open that were open. Escape again, or Return, gives the keys back.
- Dragging a found snippet onto a track, a click to open it, and its menu work as always.

### A colour for a folder

- A folder's menu (right-click) has **Colour**: red, orange, yellow, green, teal, blue, purple, pink, grey, or none. The colour is kept with the project.
- The folder's row gets a wash of the colour and a bar at its left; **the rows of its snippets get the bar**, in both lists. A folder inside it without a colour of its own takes it over; a folder with its own colour keeps its own.
- **On the build surface a block shows the colour of its snippet's folder** as a band along its upper edge, a linked container too. *Utilities > Preferences > Build surface > Blocks show the colour of their snippet's folder* switches the bands off.

### Help

- **The Help menu**: *Maket Help*, the fifteen topics, the three pages Maket makes itself, and *About Maket*. On the start panel there are buttons *Help* and *About Maket*. *Maket Help* has no key until you give it one (Utilities > Keys and mouse, *View*).
- **The window**: the topics at the left, the chosen one at the right. The field above the list **searches all of Help**: the list shows the topics that hold every word typed, and the page goes to the first place of the first word.
- **The topics**: Getting started; Projects and the library; The roll: looking and playing; Editing notes; Slots; Instruments and engines; Edition; Scripts; The build surface; Render; Bars, quantising and musical time; Import and export; Preferences, keys and what Maket remembers; When something goes wrong; Maket on another Mac.
- **Three pages are made by Maket of its own tables**, each time the window opens, so they cannot fall behind: *Keys and mouse, as they are set now* (all 246 keys and gestures, with the key each has on this Mac), *The preferences, one by one* (47) and *The Edition commands, one by one* (40).
- **About Maket**: the version (`0.2.0 rc15f`), the credits, the statement that bach is the work of its makers and that nothing of its code is in Maket, the licence (AGPL, version 3) and what Maket is built on (JUCE with QuickJS, Verovio, Bravura, TinySoundFont). The licence in full is the last topic. The start panel carries the same in three lines at its foot.
- **The texts are files**: `Help/help-NN-name.md` in the repository, in a small part of Markdown (`#`, `##`, `###`, paragraphs, `- ` items, lines of code indented by four spaces), built into the app. To change a topic, change its file and build. A new file `help-16-something.md` is a new topic.
- **The credits are `Help/credits.txt`.** Since 26 Dec they are Joost's own words; each line of the file is a line in About and in Help.
- The two lines kept *for the manual, when it is written* are in it: voices are counted from 0 in a script (*Scripts*), and to drag a note between the lines of the time grid you begin the drag first and then hold ⌃ (*Editing notes*).

### A Mac that never ran Maket

Maket knows by the missing settings file that it is new on a Mac. It opens all the same, with the standards (the ePlayer at 127.0.0.1, port 46001; the Mac's own audio output; folders under `~/Documents/Maket`, made when they are first needed), says in a line on the start panel what there is to set, and opens Help on *Getting started*. The settings are written then, so this happens once. The part *A first run* at the top of this README is for the colleague who builds from a clone.

### Utilities

- The list is *Instruments*, *Preferences*, *Keys and mouse*, *Slots*. The greyed-out *Plugins*, *Orchestra* and *Quantize* are gone.
- **The test pages of the first steps are put away** (*OSC test*, *Timing test*, *conTimbre test*, *ePlayer study*). *Preferences > Tests > Show the test pages in Utilities* brings them back at once, at the end of the list.

### Limits, known (stage 15f)

- **A run that stands still holds the script, not Maket**: the roll can be scrolled and looked at, but a second script cannot be run until the first has ended or is stopped, and closing the snippet ends the run.
- **Values are shown, not changed**: there is no way to set a name to another value while a run stands still, and no stop on a condition (write the condition as an `if` with braces and mark the line inside).
- The names shown are those the script declares itself (`const`, `let`, `var`, parameters). A name that is not within reach at the line of the stop (the names inside another function) is left out.
- A script that cannot be prepared at some line (rare forms of JavaScript) leaves that line without a stop; a script that does not parse at all is run as written, and its fault is told as always.
- Search goes by a snippet's **name**, not by what it holds, and not by a folder's name.
- Help's pages are plain text: no pictures, no links between topics. The search finds whole topics and shows the first place only.
- Not tried on the cloud machine: the Help menu itself and *About Maket* in the apple menu (the virtual screen has no menu bar), ⌥⌘F and ⌘B as real keys of a Mac, and the first start on a real Mac.

## Testing stage 15f

1. `git pull`, then `./build.sh tests`. Expected last line: **All 945 checks passed.** Push `Measurements/report.md`. Section 73 is new, 33 rows (Test material is now section 74).
2. `./build.sh`. **Utilities**: the list has four entries; *Preferences > Tests > Show the test pages in Utilities* on: four more; off again.
3. Open `Temp/written by Maket/Last stage of 15f by Maket`. **Library**: type `pizz` in *Search by name*: four snippets, their folders opened, *4 found*. `long tone`: three. Escape: the list as it was (*Percussion* closed). ⌥⌘F puts the keys in the field.
4. **Colours**: *Strings* is blue and *Low strings* inside it too, *Winds* green, *Flutes* orange. Right-click *Percussion*, *Colour*, choose one; then *None*.
5. **Build surface**: the blocks carry the band of their folder's colour; the list there has the same field and colours. The preference *Blocks show the colour of their snippet's folder* off: no bands.
6. **Script window** (⌥⌘E) with a snippet open and some notes selected. Choose the example **a fault to find**. *Try*: the console lists what would change, and nothing changes in the roll.
7. Click left of **line 15**: a red dot. *Run*: it stands still at line 15, the panel shows `louder`, `i`, `n`, `step` and the others. *Continue* a few times; *Step* a few times (it goes to 14, then 15); *Stop*.
8. Read the values of `louder` at the stops: the fault is on line 14 (`+` where `*` belongs). Mend it, take the mark away, *Run*.
9. **A script of your own with a fault in it**: mark a line before the fault, and step.
10. **Help menu**: *Maket Help*; read *Getting started* and one topic of a part you know well, and say what is wrong or missing. Search `soundfont`, `glide`, a word of your own.
11. *Keys and mouse, as they are set now*: give *Maket Help* a key on Utilities > Keys and mouse, open Help again: the page tells the new key.
12. *About Maket* (the Maket menu, the Help menu, the start panel): the credits are the file `Help/credits.txt` (your own words since 26 Dec).
13. **A first start**: quit Maket, move `~/Library/Application Support/Maket` aside (rename it), start Maket: the line on the start panel, Help on *Getting started*. Quit, put your folder back.
14. **A colleague**: the part *A first run* of this README is what they read. When one of them has built Maket and opened a project you sent, say what they stumbled on.

### After the test of 15f (26 Dec): the first full version, 0.2.0 rc15f

Joost tested 15f on 25 and 26 Dec: all 945 checks on his Mac, rows 484 to 506 and calls 507 to 522 OK. His words, and what was done with them:

- **The version.** "I will call it version 0.2.0 rc15f (please remove the stage 15f reference)". Maket's version is 0.2.0, and it shows itself as `0.2.0 rc15f`: at the right of the tab row, in About Maket (`Version 0.2.0 rc15f`), on the page *About Maket* of Help, in the `software` line of the MusicXML it writes, and at the top of the test report. The stage is still set in `CMakeLists.txt` (`MAKET_BUILD_STAGE`), because the release candidate is named after it; nothing shows it apart any more.
- **The credits** are his own: he wrote `Help/credits.txt` himself. Each line of the file is a line of its own in About and on the Help page (the Help page would otherwise have run them together). Three small things were changed in his file, and told to him: its first line names the version he chose in the sign-off checklist (it said v0.50); the licence it names is the AGPLv3, which is the licence of the repository (`LICENSE.md`) and the one JUCE asks for (it said GPLv3); and a line break in the middle of a sentence was taken out.
- **A first run** (row 505): OK, and he will test it more in depth with more colleagues. What they stumble on is repaired as a small stage of its own.

No check was added: the second row of section 1 now also holds that Maket calls itself by the version with the stage behind it as its release candidate, and the row on the page *About Maket* in section 73 that his lines stay lines. `./build.sh tests` ends with `All 945 checks passed.`, and the report begins `Maket 0.2.0 rc15f.`

What comes after this, each on his word: his own long round of testing with real projects; the Linux build, a step of its own; the script helper with a local model.

## Using stage 18a: a helper that writes scripts

The same is in the app's Help, in the topic *The script helper*. The design is in the helper's own proposal doc.

### What is needed beside Maket

Maket holds no model. A program on the Mac runs one and answers at an address; Maket speaks the form that Ollama, LM Studio, oMLX and llama.cpp share (`/v1/chat/completions`). With Ollama:

1. Install it from ollama.com and start it. In its settings set the **context length to 16000 or more**. What Maket tells a model is about 6,000 tokens, and Ollama's own standard can be 4,000: the model would then not see the beginning, and Maket says so in the console.
2. In Terminal: `ollama pull` and the name of a model. On a Mac with 24 GB begin with one whose file is 6 to 10 GB, so that Max and the ePlayer keep their memory.
3. In Maket: *Utilities > Preferences > Script helper > Model server*: `127.0.0.1:11434`. (LM Studio: `127.0.0.1:1234`; oMLX: `127.0.0.1:8000`, with its key if it asks for one.)

Without an address there is no field, no thread and no connection. An address on the internet is refused, and so is `https`: only this Mac and the home network are taken.

### The helper in the script window

- **The field under the editor**: say what the script should do, then Return or *Write*. The line beside *Console* tells what it is doing; the console shows the plan in one sentence, what went wrong at each try, and what the script did on the copy (*On a copy: 12 notes changed*).
- **The script comes into the editor and nothing is applied.** Read it, then *Try* or *Run*. If the text that stood there was not saved, Maket asks about it first.
- ***Change this script***: the text in the editor goes with the request, and the helper changes it, or answers a question about it. It switches itself on after the helper has written, and off when another script is chosen.
- ***Stop*** (or ⌘.) ends it at once, while the model writes and while a script is on trial.
- **The button at the right** names the model and lists those the server has.
- ***Copy for a chat***, beside the line for an expression, needs no model: it copies what a script can do, the voices of the open snippet and the script in the editor. The selected notes are not in it.

### How it works

What a model is told is made when it is needed from Maket's own tables, so it does not grow old: the rules, every function `help()` lists, every Edition command a script can call with its settings, four examples. With a request go the voices of the snippet, the first 16 selected notes, up to 18 library functions that share words with the request (with the call from the library's *Examples* script) and up to two short scripts that do. The model answers with one sentence and one script; Maket runs it on a copy, exactly as *Run* would, but without touching the roll. A script that fails, that returns nothing, that changes nothing, or that takes every note away goes back with the reason and its line.

The preferences: *Model server*, *Model*, *Key*, *Tries for a request* (3), *Time for a request* (3 minutes), *The helper sees the selected notes* (on), *Your saved scripts serve as examples* (on).

### The bench

    ./build.sh bench 127.0.0.1:11434 name-of-the-model

24 requests, each with a test roll and a check of the notes that come out. It counts what was right at the first answer, what within three tries, what ran but did something else, and the seconds, and writes them with every script to `Measurements/helper-bench-<model>.md`. The aims: 85 in 100 right within three tries, at most 5 in 100 that run but do something else, 20 seconds. The scripts in `~/Documents/Maket/Scripts` take part, as they would in the app; `--scripts <folder>` names another folder. The report is written after every request, so a bench that is broken off leaves what it had.

### Limits, known (stage 18a)

- **That a script ran does not mean it is the one you asked for.** Maket cannot check the meaning; that is what the bench measures, and what reading the script is for.
- One request at a time, and no conversation: each request stands alone, but for the script in the editor.
- The helper writes scripts, not libraries.
- The model is not trained on Maket. A trained one is the next step in the proposal.
- The thinking of models that think first is switched off where the server knows how. One that thinks anyway is slow, and may use up its time.

### What a small model did (on the cloud machine)

Qwen 3.5 with 4 billion parameters, a model of 2.7 GB and smaller than what a Mac with 24 GB can run, went through the 24 requests twice:

| | First round | After clearer instructions |
|---|---|---|
| Right at the first answer | 14 (58 %) | 16 (67 %) |
| Right within three tries | 15 (62 %) | 17 (71 %) |
| Ran, but did something else | 8 (33 %) | 3 (12 %) |

The clearer instructions were written after reading its mistakes on these same requests, and for two of them the check was widened to take a second fair reading, to which one of the newly right ones may owe it. So the second column flatters it a little. What it got wrong most: `const notes = notes()`, which hides the function; new notes in the place of changed ones; a voice taken for a list. The time says nothing here: that machine has no graphics card, and a request took about a minute.

## Using stage 18b: examples to train on

    ./build.sh examples 127.0.0.1:8000 name-of-the-model --key your-key

A small model that is trained further on Maket scripts should write them faster than a large one, and better than it does now. It needs examples: a request with a script that is right. The large model that already works on the Mac (the teacher) writes them, and Maket sorts them.

1. The first start makes `~/Documents/Maket/Training/requests.txt`. Write requests in it, one on a line, in the words you would type in the script window; `new:` in front when nothing is selected and the script makes new notes.
2. Start it again. Each request gets a test roll of its own, never one of your snippets. The teacher has three tries, as in the app. A script that ran is put to it once more, with the notes before and after: does it do what was asked?
3. `examples.jsonl` holds what passed; when an error came first, the correction is an example too. `doubtful.md` holds the scripts that ran but that the teacher itself doubted, with its reason, and those that did not run, with the error. `done.txt` holds the requests that were put: break off with ctrl-C at any time, and the next start goes on where it was. To have a request put again, take its line out of `done.txt`.

`--widen 200` asks the teacher for 200 more requests in the manner of yours and adds them to `requests.txt`; read them, take out what you would never ask, then start again without it. `--libraries 200` asks it for 200 requests that functions of your libraries answer: such a line begins with the function in square brackets, `[spGen]`, and its script is kept only if it calls that function; you can write such lines yourself. `--most 20` stops after twenty, `--seconds` is the time for one request (300), `--into` and `--scripts` name other folders.

- **The 24 requests of the bench are left out**, and any that are nearly the same: they stay the measure, before training and after.
- **Every example says which libraries it touches** (`libraries` in its line), so that those of one library can be left out of a training later; `--without FDSDB` leaves a library, and the scripts that name it, out from the start. FDSDB is under CC BY-NC-SA: free for one's own, non-commercial use; whoever passes on something made from it names it, keeps it non-commercial and gives it the same licence.
- The folder is outside the repository. Your saved scripts can stand in the requests as examples for the model to look at, so read before you share it.
- **The teacher's yes is no proof.** Read some of the kept ones; what is wrong there is learned. On the cloud machine a model of 4 billion parameters was no use as a teacher: it called a right major third wrong. One of 9 billion kept two right scripts out of two; that it turns wrong ones down was not tried with a larger model.

## Using stage 18c: the helper and the libraries

A model does not know the libraries; it sees only what Maket tells it with each request: the functions that share words with it, with their arguments, their help line and one call. So the comment above a function decides whether it is found. That holds for functions of your own too: write above it, in the words you would use in a request, what it does.

You can always name one: *use nSpGen*, or a library: *with OMTristan*. Then it is among them for certain.

## Testing stage 18b

1. `git pull`, then `./build.sh tests`. Expected last line: **All 966 checks passed.** Four rows are new since stage 18a, at the end of section 74.
2. `./build.sh examples` with the address, the model and the key: it names the file to write requests in. Write some.
3. Start it again, with `--most 5` for a first look. Open `examples.jsonl` and `doubtful.md`.

## Testing stage 18a

1. `git pull`, then `./build.sh tests`. Expected last line: **All 962 checks passed.** Push `Measurements/report.md`. Section 74 is new, 17 rows (Test material is now section 75). No model is needed for it.
2. `./build.sh`. Script window (⌥⌘E): no field for the helper yet, and *Copy for a chat* at the bottom right.
3. Set up a model server as above and type its address in *Utilities > Preferences > Script helper*. Type `api.example.com:80` first: refused, with the reason.
4. Open a snippet, select some notes, open the script window. Click the model's button: the models of your server. Choose one.
5. `a quarter tone higher`, Return. Read what the console says and the script. *Run*, then ⌘Z in the roll.
6. With *Change this script* on: `the same, but every second note only`. Then a question: `what does line 2 do?`
7. Nothing selected: `a line of 20 quarter-tone pitches that gets faster`. *Run* gives a new snippet.
8. A request of your own, one you would really use, and one that needs your OpenMusic libraries.
9. *Stop* while it writes.
10. Quit the model server and ask again: the console says that nobody answers.
11. *Copy for a chat*, paste it into an assistant with a request under it, and bring the script back.
12. `./build.sh bench 127.0.0.1:11434 name-of-the-model`, for one or two models, when the Mac has nothing else to do. Push `Measurements`.
