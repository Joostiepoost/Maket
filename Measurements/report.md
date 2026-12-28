# Maket: test report

Maket 0.2.0 rc18c. Machine: Apple M4, Mac OSX 27.3. Date: 28 Dec 2026 1:12:47pm.

## 1. The test program

This program builds Maket's sources that hold no interface code (model, file formats, engines, notation) without the window, runs checks on them and writes this report. This first section shows that the program builds, runs, can work with files and reports a result. Every stage after it adds its own section.

| Check | Passed |
| --- | --- |
| The version reads as three numbers (`0.2.0`) | yes |
| The build stage reads as a step number and a letter, with the number of a part where there is one (`18c`), and Maket calls itself by the version with the stage behind it as its release candidate (`0.2.0 rc18c`) | yes |
| A work folder can be made in the system's temporary folder and removed again | yes |
| A text file of 4114 bytes with accents and both kinds of line ending reads back byte for byte | yes |
| The report folder can be written | yes |

## 2. Settings

Whatever differs from one Mac to another is a setting with a default, kept in one JSON file. The checks below work on a settings file in the test's own work folder; the real settings file of this Mac is never touched by this program.

The settings and their defaults:

| Setting | Kind | Default | Name in the file |
| --- | --- | --- | --- |
| Folders: Projects | folder | `~/Documents/Maket` | `projectsFolder` |
| Folders: Imports | folder | `~/Documents/Maket/Imports` | `importsFolder` |
| Folders: Exports | folder | `~/Documents/Maket/Exports` | `exportsFolder` |
| Folders: Scripts | folder | `~/Documents/Maket/Scripts` | `scriptsFolder` |
| Folders: conTimbre search data | folder | not set | `contimbreDataFolder` |
| conTimbre ePlayer (OSC): Host | host | `127.0.0.1` | `ePlayerHost` |
| conTimbre ePlayer (OSC): Port | port | `46001` | `ePlayerPort` |
| Import and export: Ask at every import | on or off | `on` | `importAsk` |
| conTimbre ePlayer (OSC): Gain curve: a value every (ms) | step | `100` | `gainStep` |
| Tuning: Standard pitch (Hz) | frequency | `442` | `standardPitch` |
| Sound from Maket: Audio output | audio device | not set | `audioOutput` |
| Sound from Maket: Synth level (dB) | level | `-18` | `synthLevel` |
| Sound from Maket: Synth timing (ms) | milliseconds | `0` | `synthOffset` |
| Sound from Maket: Synth fade in (ms) | length | `10` | `synthAttack` |
| Sound from Maket: Synth fade out (ms) | length | `50` | `synthRelease` |
| Sound from Maket: Soundfont level (dB) | level | `-12` | `soundfontLevel` |
| Editing a roll: Length of a new note (ms) | length | not set | `newNoteLength` |
| Editing a roll: Snap pitch to the grid when editing | on or off | `on` | `snapPitch` |
| Editing a roll: Snap onsets to the time grid | on or off | `off` | `snapOnsets` |
| Editing a roll: Snap ends to the time grid | on or off | `off` | `snapTails` |
| Editing a roll: Time grid of a fixed size | on or off | `off` | `gridFixed` |
| Editing a roll: Time grid: period (ms) | length | `1000` | `gridPeriod` |
| Editing a roll: Time grid: parts of a period | count | `10` | `gridParts` |
| Editing a roll: Entry note by note follows the time grid | on or off | `on` | `linearSnap` |
| Editing a roll: Entry note by note: time step (ms) | length | `100` | `linearStep` |
| Editing a roll: Entry note by note: go on to the end of the note | on or off | `on` | `linearJump` |
| Editing a roll: Entry note by note: let the chord sound | on or off | `on` | `linearSound` |
| Editing a roll: Show stems | on or off | `on` | `showStems` |
| Editing a roll: Show duration lines | on or off | `on` | `showDurationLines` |
| Editing a roll: Show groups as beams | on or off | `on` | `showGroups` |
| Editing a roll: Show the bars the markers draw | on or off | `on` | `showBars` |
| Editing a roll: Show the beats of those bars | on or off | `on` | `showBeats` |
| Editing a roll: Show the tempo of each bar | on or off | `on` | `showBarTempi` |
| Editing a roll: Musical time: the note values of the beat grid | note values | `1/16 1/12` | `beatUnits` |
| Editing a roll: Show the text of slot 1 beside the notes | on or off | `on` | `showSlotText` |
| Editing a roll: Size of that text | count | `11` | `slotTextSize` |
| Editing a roll: Show dynamics | on or off | `on` | `showDynamics` |
| Editing a roll: Show lyrics | on or off | `on` | `showLyrics` |
| Editing a roll: Show annotations | on or off | `on` | `showAnnotations` |
| Editing a roll: Show curves behind the notes | on or off | `on` | `showCurves` |
| Editing a roll: The slots whose curves are shown | slot numbers | `2 3` | `curveSlots` |
| Editing a roll: How strongly those curves are drawn | count | `55` | `curveStrength` |
| Scripts: How long a script may run | count | `20` | `scriptSeconds` |
| Script helper: Model server | model server | not set | `helperAddress` |
| Script helper: Model | words | not set | `helperModel` |
| Script helper: Key | words | not set | `helperKey` |
| Script helper: Tries for a request | count | `3` | `helperTries` |
| Script helper: Time for a request (minutes) | count | `3` | `helperMinutes` |
| Script helper: The helper sees the selected notes | on or off | `on` | `helperSeesNotes` |
| Script helper: Your saved scripts serve as examples | on or off | `on` | `helperUsesScripts` |
| Build surface: Blocks show the colour of their snippet's folder | on or off | `on` | `folderColoursOnBlocks` |
| Tests: Show the test pages in Utilities | on or off | `off` | `showTestPages` |
| Tests: Logging patch port | port | `46002` | `logPatchPort` |
| Tests: Test results | folder | `~/Documents/Maket/Exports/Timing` | `timingFolder` |

| Check | Passed |
| --- | --- |
| Every setting has its own name, a label, a help text and a default that is valid | yes |
| Without a settings file every setting has its default, and no file is made | yes |
| Five changed settings are written to the file and read back the same by a fresh start | yes |
| A folder inside the home folder is kept as `~/...` and leads back to the same folder; one outside it keeps its whole path | yes |
| The file is JSON on several lines and holds every setting by name | yes |
| Thirteen values that make no sense (port 0 or 65536, a host with a space, a folder that is not a whole path ...) are refused and change nothing | yes |
| The edges are accepted: ports 1 and 65535, the host `localhost`, conTimbre's folder left unset | yes |
| The standard pitch is 442 Hz by default, takes 380 to 480 with up to three decimals (a comma is read as a point), is kept in the file as a number, and refuses seven values that make no sense | yes |
| A setting put back to its default has it again, and the others keep their values | yes |
| An entry this version does not know is left in the file when it is written again | yes |
| A value in the file that makes no sense is replaced by its default and reported; the rest is read | yes |
| A file that cannot be read is set aside under another name, reported, and the defaults are used | yes |

On this machine the app keeps its settings in `/Users/jvkmuz/Library/Application Support/Maket/settings.json` (the file exists).

## 3. Reading bach rolls

Stage 1a: the list type bach's data comes in, the reader of bach's text, and the reader that makes a roll of it. The rules of the text are bach's own, taken from its source. Joost's two rolls are then checked against what bach itself says about them: its counts, and its dump of every note it would play.

### The text reader

Single words, read by bach's order of trial (whole number, fraction, real number, pitch name, symbol):

| Word | Read as | Value | Note |
| --- | --- | --- | --- |
| `117` | whole number | 117 |  |
| `-5` | whole number | -5 |  |
| `7100.0` | real number | 7100 | 117 and 117.0 are kept apart |
| `-0.2875` | real number | -0.2875 |  |
| `0.` | real number | 0 |  |
| `.5` | real number | 0.5 |  |
| `1e-3` | real number | 0.001 |  |
| `1/4` | fraction | 0.25 |  |
| `-3/2` | fraction | -1.5 |  |
| `C5` | pitch | 6000 | middle C |
| `Eb4` | pitch | 5100 |  |
| `c#5` | pitch | 6100 |  |
| `Dq5` | pitch | 6250 | quarter sharp |
| `Dd5` | pitch | 6150 | quarter flat |
| `C^5` | pitch | 6025 | eighth sharp |
| `Cv5` | pitch | 5975 | eighth flat |
| `bb4` | pitch | 5800 | B flat |
| `C5+1/4t` | pitch | 6050 | a quarter of a tone up |
| `G8vb` | pitch | 10175 | so bach writes this clef name with a backtick |
| `pizz` | symbol |  |  |
| `sul.pont` | symbol |  |  |
| `-eind` | symbol |  |  |
| `uitgegaan...` | symbol |  |  |
| `s3z1+2b.wav` | symbol |  |  |
| `12abc` | symbol |  |  |
| `1.2.3` | symbol |  |  |
| `L1a` | symbol |  |  |
| `Fl` | symbol |  |  |

| Check | Passed |
| --- | --- |
| All 28 words above are read as bach reads them | yes |
| A backtick makes a symbol of anything (`` `1 `` is the text 1, `` `gain\ (dB) `` is "gain (dB)"); quotes and a backslash keep spaces | yes |
| A quoted text keeps its apostrophe and the space at its end; a quote inside it is kept by a backslash | yes |
| Round and square brackets mean the same (bach's older files use round ones) | yes |
| `nil` is an empty list and `null` is nothing | yes |
| A bracket that is never closed, one that closes nothing, and a quote that never ends are refused, with the line | yes |
| Every atom keeps the way it was written, so `117.0` is written back as `117.0` | yes |

### doodsbed final v1c

`doodsbed final v1c.txt`: 57474 characters, 5342 numbers and words, lists 6 deep. Length of the music: 179.2 s. Header entries: slotinfo, commands, clefs, keys, voicenames, groups, markers, stafflines, midichannels, articulationinfo, noteheadinfo, numparts, loop.

| | Maket's reader | bach | The same |
| --- | --- | --- | --- |
| Every character of the file that is not a space comes back, in order, when the list is written out | yes |  | yes |
| Voices | 8 | 8 | yes |
| Chords per voice | 11 1 46 44 30 58 49 13 | 11 1 46 44 30 58 49 13 | yes |
| Notes | 307 | 307 | yes |
| Notes in each chord of each voice | compared one by one |  | yes |
| Markers, each with its time, name, role and content | 49 | 49 | yes |
| Notes bach sends when it plays everything (a muted note is not sent) | 306 = 307 - 1 muted | 306 | yes |
| Sent notes found in Maket's roll, in the same voice at the same onset and pitch | 306 | 306 | yes |
| Of those, with the same duration, velocity, breakpoints and slot contents | 306 | 306 | yes |
| The channel bach sends with each note is the voice's MIDI channel in the header | 306 | 306 | yes |
| Markers bach sends, each with its time, name and role | 49 | 49 | yes |
| The roll as bach saved it again reads to the same voices, chords, notes and markers | yes | bach added to the header: voicespacing, hidevoices, notationstyles | yes |

Read from it: 57 notes glide, with 126 breakpoints between them; 341 slots are filled: slot 1 Timbre (text) in 110 notes; slot 2 Modulation (function) in 89 notes; slot 3 gain (dB) (function) in 124 notes; slot 8 slot filelist (filelist) in 11 notes; slot 22 articulations (articulations) in 1 note; slot 23 notehead (notehead) in 6 notes.

### mixed_roll_example_01h

`mixed_roll_example_01h.txt`: 17614 characters, 1849 numbers and words, lists 6 deep. Length of the music: 7.6 s. Header entries: slotinfo, commands, clefs, keys, voicenames, voicespacing, hidevoices, groups, markers, stafflines, midichannels, notationstyles, articulationinfo, noteheadinfo, numparts, loop.

| | Maket's reader | bach | The same |
| --- | --- | --- | --- |
| Every character of the file that is not a space comes back, in order, when the list is written out | yes |  | yes |
| Voices | 18 | 18 | yes |
| Chords per voice | 2 1 2 2 3 2 1 1 1 2 1 2 2 1 0 2 0 0 | 2 1 2 2 3 2 1 1 1 2 1 2 2 1 0 2 0 0 | yes |
| Notes | 25 | 25 | yes |
| Notes in each chord of each voice | compared one by one |  | yes |
| Markers, each with its time, name, role and content | 0 | 0 | yes |
| Notes bach sends when it plays everything (a muted note is not sent) | 25 = 25 - 0 muted | 25 | yes |
| Sent notes found in Maket's roll, in the same voice at the same onset and pitch | 25 | 25 | yes |
| Of those, with the same duration, velocity, breakpoints and slot contents | 25 | 25 | yes |
| The channel bach sends with each note is the voice's MIDI channel in the header | 25 | 25 | yes |
| Markers bach sends, each with its time, name and role | 0 | 0 | yes |
| The roll as bach saved it again reads to the same voices, chords, notes and markers | yes | saved byte for byte the same | yes |

Read from it: 8 notes glide, with 27 breakpoints between them; 49 slots are filled: slot 1 cpe_timbre (text) in 8 notes; slot 2 modulation (function) in 16 notes; slot 3 cpe_gain-presence dB (function) in 3 notes; slot 6 waveshape (function) in 6 notes; slot 10 vibrato (function) in 2 notes; slot 20 dynamics (dynamics) in 3 notes; slot 22 articulations (articulations) in 2 notes; slot 29 fixed cc (llll) in 1 note; slot 30 iac port & ch (llll) in 8 notes.

## 4. Writing bach rolls

Stage 1b: the writer of bach's text, and the writer that makes a bach.roll file of a roll. The layout and the rules for numbers and texts are bach's own, taken from its source. The test agreed for this stage: Joost's two rolls, read and written back, come out byte for byte as they were, each with the header it came with.

### The text writer

| Check | Passed |
| --- | --- |
| A real number is written with at most six decimals and always a point, a whole number without one (`7100.0`, `0.5`, `35407.0514`, `40452.095651`, `179244.0`, `-0.2875`, `0.333333`, `0.666667`, `0.0`, `117`) | yes |
| bach's layout: a tab per level, every list on its own line, a closing bracket on the last line of its list or alone after an inner list, no line end at the end; round brackets come out square | yes |
| What was written reads back to the same list, and is written the same again | yes |

Texts, and how each is written so that bach and Maket read it back as the same text:

| Text | Written as | Why |
| --- | --- | --- |
| `pizz` | `` pizz `` |  |
| `-eind` | `` -eind `` |  |
| `uitgegaan...` | `` uitgegaan... `` |  |
| `s3z1+2b.wav` | `` s3z1+2b.wav `` |  |
| `1` | `` `1 `` | would be read as a number |
| `7100.0` | `` `7100.0 `` | would be read as a number |
| `G8vb` | `` `G8vb `` | would be read as a pitch |
| `nil` | `` `nil `` | would be read as an empty list |
| `[x]` | `` `[x] `` | brackets |
| `gain (dB)` | `` `gain\ (dB) `` | brackets and a space |
| `a b` | `` "a b" `` | a space |
| `x,y` | `` "x,y" `` | a comma |
| `D'aarde is niet uit haar ` | `` "D'aarde is niet uit haar " `` | spaces, one at the end |
| `say "hi"` | `` "say \"hi\"" `` | a space and quotes |
| `Flöte 1` | `` "Flöte 1" `` | an accent is nothing special |
| `a\b` | `` "a\\b" `` | a backslash |
| `(empty)` | `` "" `` | an empty text |

| Check | Passed |
| --- | --- |
| All 17 texts above are written as expected and read back as themselves | yes |

### doodsbed final v1c

`doodsbed final v1c.txt`: 57474 bytes, 3327 lines.

| Check | Result | Passed |
| --- | --- | --- |
| Read into a list and written out: byte for byte the file | the same | yes |
| Read into a roll and written out from the roll: byte for byte the file, with the header it came with | the same | yes |
| Every number and word of the file, written from its value alone by bach's rules, comes out as the file spelled it | 5342 of 5342 | yes |
| With the velocity of the first note raised by 1 in the roll, the written text differs in exactly one line | 1 line | yes |
| Written as a file, `Temp/written by Maket/doodsbed final v1c.txt`: byte for byte the original | the same | yes |

Of the 5342 numbers and words written from the roll, 2825 come from the roll's values (onsets, pitches, durations, velocities, breakpoints, marker times, flags); the others are kept as the file spelled them (slot contents, header).

### mixed_roll_example_01h

`mixed_roll_example_01h.txt`: 17614 bytes, 946 lines.

| Check | Result | Passed |
| --- | --- | --- |
| Read into a list and written out: byte for byte the file | the same | yes |
| Read into a roll and written out from the roll: byte for byte the file, with the header it came with | the same | yes |
| Every number and word of the file, written from its value alone by bach's rules, comes out as the file spelled it | 1849 of 1849 | yes |
| With the velocity of the first note raised by 1 in the roll, the written text differs in exactly one line | 1 line | yes |
| Written as a file, `Temp/written by Maket/mixed_roll_example_01h.txt`: byte for byte the original | the same | yes |

Of the 1849 numbers and words written from the roll, 332 come from the roll's values (onsets, pitches, durations, velocities, breakpoints, marker times, flags); the others are kept as the file spelled them (slot contents, header).

### A roll changed by Maket

`Temp/written by Maket/mixed_roll_example_01h changed by Maket.txt` is `mixed_roll_example_01h.txt` with two changes made in the roll:

- the first note of voice 3 (`synth1a`, at 1.45 s) is 50 cents, a quarter tone, higher: 6975.0 cents became 7025.0;
- a marker named `Maket test (1b)` stands at 1.0 s. In the file its name is written `` `Maket\ test\ (1b) ``.

| Check | Passed |
| --- | --- |
| The file is written, and read back it holds the higher note and the marker | yes |
| With the two changes taken out again, it is byte for byte the original: nothing else was touched | yes |

The same for the two files as bach saved them again (for doodsbed that is the file with the longer header of the newer bach):

### doodsbed, re-saved by bach

`01b doodsbed roll resave after dump.txt`: 57987 bytes, 3350 lines.

| Check | Result | Passed |
| --- | --- | --- |
| Read into a list and written out: byte for byte the file | the same | yes |
| Read into a roll and written out from the roll: byte for byte the file, with the header it came with | the same | yes |
| Every number and word of the file, written from its value alone by bach's rules, comes out as the file spelled it | 5410 of 5410 | yes |
| With the velocity of the first note raised by 1 in the roll, the written text differs in exactly one line | 1 line | yes |

Of the 5410 numbers and words written from the roll, 2825 come from the roll's values (onsets, pitches, durations, velocities, breakpoints, marker times, flags); the others are kept as the file spelled them (slot contents, header).

### mixed example, re-saved by bach

`02b mixed_roll_example_01h resave after dump.txt`: 17614 bytes, 946 lines.

| Check | Result | Passed |
| --- | --- | --- |
| Read into a list and written out: byte for byte the file | the same | yes |
| Read into a roll and written out from the roll: byte for byte the file, with the header it came with | the same | yes |
| Every number and word of the file, written from its value alone by bach's rules, comes out as the file spelled it | 1849 of 1849 | yes |
| With the velocity of the first note raised by 1 in the roll, the written text differs in exactly one line | 1 line | yes |

Of the 1849 numbers and words written from the roll, 332 come from the roll's values (onsets, pitches, durations, velocities, breakpoints, marker times, flags); the others are kept as the file spelled them (slot contents, header).

## 5. OSC: messages and sending

Stage 1c: Maket's side of the connection to Max. An OSC message is made, turned into the bytes of a network packet, and sent at its time by a thread of its own.

### The bytes of a message

`noteon Fl 60. 100` as it travels, 28 bytes (in groups of four):

```
6e 6f 74 65  6f 6e 00 00  2c 73 66 69  00 00 00 00  46 6c 00 00  42 70 00 00  00 00 00 64
```

That is: the word `noteon` and two zero bytes; the kinds of the arguments `,sfi` (a text, a real number, a whole number) and four zero bytes; `Fl` and two zero bytes; 60.0; 100.

| Check | Passed |
| --- | --- |
| `noteon Fl 60. 100` gives the 28 bytes worked out by hand from the OSC description | yes |
| `all_notes_off`, a command without arguments, gives its 20 bytes | yes |
| The commands read `noteon`, `noteoff`, `program`, without a slash in front; a name with a space stays one argument | yes |
| Five messages (texts with spaces, with an accent, empty, of four letters; negative numbers) read back from their bytes as they were, each a multiple of four bytes long | yes |
| Bytes that are not such a message are refused | yes |

### Sending, on this computer

A listener inside the test program takes the place of Max. This shows that the messages leave whole and in order, and how punctual the send thread is. It says nothing about Max: that is measured with the logging patch.

| Check | Passed |
| --- | --- |
| Without a target nothing is sent; with one, 50 messages arrive at the listener one by one, each as it was sent | yes |
| 200 messages, one every 5 ms, all leave and all arrive, in order | yes |
| None leaves before its time (the earliest: -0.028 ms) | yes |
| 95 in 100 leave within 2 ms after their time (within 0.011 ms; the latest of all: 0.092 ms, a measurement and not a check, since a busy computer can hold any program up for a moment) | yes |
| Six messages with the same time (a chord) leave in the order they were given | yes |
| A note-off that is due in a minute is sent at once when asked; and what still waits can be dropped and `all_notes_off` sent in its place (as when Maket quits) | yes |

How punctual the send thread was in the run of 200 messages, in milliseconds after the time each was due (the thread has the system's realtime priority):

| | Half of them within | 95 in 100 within | The latest |
| --- | --- | --- | --- |
| Left Maket | -0.008 | 0.011 | 0.092 |
| Arrived at the listener in this program | 0.066 | 0.090 | 0.383 |

### A command from a typed line (stage 1f.5)

| Check | Passed |
| --- | --- |
| A typed line becomes a command: a word of digits a whole number, a number with a point a real one, the rest text; quotes keep a text with spaces together and make a number a text | yes |
| What a command prints as can be typed back to the same command; an empty line and an open quote are refused | yes |
| Several commands on one line, with a semicolon between them, are read in their order; a semicolon inside quotes is text | yes |

## 6. Timing tests: the measuring

Stage 1d measures on Joost's Mac how evenly Maket's messages arrive in Max. This section checks the measuring itself. A deviation is always: how far a message arrived from the time it was due, after the two clocks have been laid on each other at the middle message.

### The passages

The dense passage: 1403 notes in 23.0 seconds, so 2806 messages (a note-on and a note-off each):

- part 1: a line, 40 notes a second (240 notes)
- part 2: chords of eight notes, four a second (192 notes)
- part 3: irregular, about 95 notes a second (571 notes)
- part 4: a burst, 200 notes a second (400 notes)

The long passage: a note every 100 ms, 3000 notes in 5.0 minutes.

| Check | Passed |
| --- | --- |
| The passages are the same notes at every run, in order of time | yes |
| Written as a bach.roll file and read back, the dense passage holds the same notes, the chords as chords of eight | yes |

### Reading the logs, and the logs of 22 Nov

| Check | Passed |
| --- | --- |
| The patch's file of 22 Nov reads as 72 lines, each with its number, time and message | yes |
| Maket's send log of 22 Nov reads as 72 lines, each with its due time, lateness and message | yes |
| Both hold the same 72 messages in the same order | yes |
| The comparison of the two gives the numbers worked out separately: typical 0.2415 ms, half within 0.1420, 95 in 100 within 0.5257, the farthest 0.6643 | yes |

### The comparison, on made-up logs with known faults

| Check | Passed |
| --- | --- |
| A log without faults, on a clock that runs two minutes ahead: every message exactly on time, whatever the clocks say | yes |
| A log with a lost message, two that changed places, late ones and an early one: each fault is found and counted (199 of 200, 1 out of order, latest +0.50, earliest -2.00), per part of the passage too | yes |
| bach.roll's playout is read note by note and chord by chord, each line against the onset it carries | yes |
| An empty log gives no numbers, and says why | yes |

### A short run on this computer

The first three seconds of the dense passage go through the send thread to a listener inside the test program, which notes the arrival times on a clock of its own, as the patch does. This checks the whole chain of the measuring; the numbers say nothing about Max.

| Check | Passed |
| --- | --- |
| All 240 messages are found in the listener's log, none out of order | yes |
| 95 in 100 arrive within 2 ms of their time (within 0.11 ms; the farthest 0.29 ms) | yes |

```
Arrived: 240 of 240 messages; out of order: 0.
All messages: half within 0.01 ms of their time, 95 in 100 within 0.11 ms, 99 in 100 within 0.14 ms; the farthest 0.29 ms (earliest -0.03, latest +0.29).
The note-ons alone: half within 0.01 ms of their time, 95 in 100 within 0.05 ms, 99 in 100 within 0.09 ms; the farthest 0.29 ms (earliest -0.03, latest +0.29).
  Part 1 (a line, 40 notes a second): 95 in 100 within 0.11 ms, the farthest 0.29 ms.
Leaving Maket: 95 in 100 within 0.03 ms of their time, the latest 0.01 ms after it.
```

### The takes of 22 Nov on Joost's Mac

Every log in `Temp/Timing 1d`, compared here again: how far the messages arrived in Max from their time, in ms. The conditions are in the names Joost gave the takes.

| Take | Played by | Arrived | Half within | 95 in 100 within | 99 in 100 within | Farthest |
| --- | --- | --- | --- | --- | --- | --- |
| 20261122-192950 dense maket test1 - overdrive IO vector 512 Signal v | Maket | 2806 of 2806 | 0.05 | 0.42 | 0.54 | 2.71 |
| 20261122-193138 dense maket test1 - overdrive IO vector 512 Signal v | Maket | 2806 of 2806 | 0.08 | 0.33 | 0.53 | 8.20 |
| 20261122-193333 dense maket test1 - overdrive IO vector 1024 Signal  | Maket | 2806 of 2806 | 0.07 | 0.36 | 0.48 | 0.83 |
| 20261122-193530 dense maket test1 - overdrive IO vector 512 Signal v | Maket | 2806 of 2806 | 0.05 | 0.42 | 0.61 | 3.13 |
| 20261122-193624 dense maket test1 - overdrive IO vector 512 Signal v | Maket | 2806 of 2806 | 0.06 | 0.38 | 0.56 | 3.66 |
| 20261122-194644 dense maket test1 - overdrive IO vector 512 Signal v | Maket | 2806 of 2806 | 0.07 | 0.31 | 0.42 | 3.24 |
| 20261122-194818 dense maket test1 - overdrive IO vector 512 Signal v | Maket | 2806 of 2806 | 0.07 | 0.33 | 0.45 | 6.91 |
| 20261122-195010 dense maket test4 - overdrive off | Maket | 2806 of 2806 | 0.72 | 8.73 | 18.91 | 29.86 |
| 20261122-195207 dense maket test5 - overdrive on - scheduler in audi | Maket | 2806 of 2806 | 1.18 | 2.48 | 2.81 | 3.17 |
| 20261122-195814 dense maket test6b - overdrive on - io vector 512 -  | Maket | 2806 of 2806 | 0.05 | 0.35 | 0.52 | 0.69 |
| 20261122-200039 long maket test7 - overdrive on - io vector 512 - s | Maket | 6000 of 6000 | 0.04 | 38.88 | 96.71 | 99.36 |
| 20261122-200711 long maket test7b - overdrive on - io vector 512 -  | Maket | 6000 of 6000 | 0.03 | 0.12 | 0.18 | 0.42 |
| 20261122-204355 long maket test7d - overdrive on - io vector 512 -  | Maket | 6000 of 6000 | 0.03 | 0.12 | 0.16 | 0.64 |
| 20261122-213411 long maket Test8 - overdrive on - scheduler in audi | Maket | 6000 of 6000 | 0.06 | 69.78 | 97.40 | 103.10 |
| 20261122-214401 long maket Test 8b - conditions same as 8a - Maket  | Maket | 6000 of 6000 | 0.05 | 0.14 | 0.18 | 1.12 |
| 20261122-222212 long maket Test9 - usual settings - bringing other  | Maket | 6000 of 6000 | 0.05 | 0.16 | 0.22 | 12.99 |
| test2 from max OSC log | Maket | 2806 of 2806 | 0.07 | 0.31 | 0.42 | 3.24 |
| test2 from max OSC log | bach.roll | 1403 of 1403 | 0.03 | 0.15 | 0.20 | 5.27 |
| test3 from max OSC log | Maket | 2806 of 2806 | 0.07 | 0.33 | 0.45 | 6.91 |
| test3 from max OSC log | bach.roll | 1403 of 1403 | 0.03 | 0.12 | 0.18 | 8.57 |
| test4 from max OSC log (overdrive off) | bach.roll | 1403 of 1403 | 0.08 | 6.66 | 38.37 | 40.62 |
| test5 from max OSC log (overdrive on - scheduler in audio interrupt on) | bach.roll | 1403 of 1403 | 4.83 | 13.74 | 14.04 | 14.09 |
| test6b from max OSC log (overdrive on - scheduler in audio interrupt on) | Maket | 2806 of 2806 | 0.05 | 0.35 | 0.52 | 0.69 |

| Check | Passed |
| --- | --- |
| Five of these rows (takes 2, 5, 7 and 7d) give the numbers worked out separately | yes |

## 7. The conTimbre mapping

Stage 1e: every note of a roll becomes the commands for the conTimbre ePlayer that Joost's Max patch `cpe_poly` makes of it. Whether they are the same commands is settled on his Mac, against a log of the patch playing the roll; this section checks the mapping on notes worked out by hand and the comparison itself.

### The mapping, on doodsbed

The first note of the cello (`Vlc`) in the file: 6690 cents, 4511 ms long, velocity 1, at 7200.802301 ms; slot 1 `sul tasto`; slot 2 two points (0 ms: 0, 4267 ms: 16.846475); slot 3 one point (0 ms: 5.777778 dB); two pitch breakpoints (start: 0 cents, end: +50 cents). The commands Maket makes of it, in the order of the Max patch:

```
  7200.802 ms   program Vlc "sul tasto"
  7200.802 ms   gain Vlc 5.777778
  7200.802 ms   noteon Vlc 66.9 1
  7200.802 ms   dynamic Vlc 66.9 16.846475 4267.
  7200.802 ms   glissando Vlc 66.9 0.5 4511.
 11711.802 ms   noteoff Vlc 66.9
```

| Check | Passed |
| --- | --- |
| That note gives program, gain, note-on, dynamic and glissando at its onset, in that order, and its note-off at its end | yes |
| A dynamic curve of five points gives four commands, each to the value of the next point; the moment it is sent is rounded to a whole millisecond, its duration is not | yes |
| Three pitch breakpoints give two glissandi: to 0 semitones over the first stretch, then to 0.25 over the rest | yes |
| (The whole roll: 1188 commands: 306 note-ons and as many note-offs, 109 programs, 218 dynamics, 180 gains, 69 glissandi.) | |
| Every note that is not muted gives a note-on and a note-off, every filled slot and every breakpoint its commands, in order of time; the muted note and the voice without a name give none | yes |
| Playing from 60 seconds in: only the notes that begin from there on, and before them each voice gets the last program and the last gain it was given earlier (the cello: `program Vlc ordinario`) | yes |
| Asked for one voice, Maket makes the commands of that voice only | yes |

### A second piece: Bult

| Check | Passed |
| --- | --- |
| Bult, eleven voices of which seven are played (three have no name, one is muted): 2478 commands, 991 note-ons, 325 programs, 92 gains, 79 dynamics; pitches written as names (`G6`, `C#7`) become numbers | yes |

### The ways of the Max patch, by switch (stage 1f.1)

| Check | Passed |
| --- | --- |
| The patch's order: program, note-on, gain, dynamic, glissando; the same commands, none more or fewer | yes |
| (The viola's double stop at 19.4 s in the patch's order: program, noteon, noteon, dynamic, glissando, dynamic, glissando.) | |
| In a chord every note-on comes before the first gain, dynamic or glissando | yes |
| With the glide to 0 switched on, every note without pitch breakpoints gets one more command (249 in doodsbed), the others none | yes |
| With a spacing of 0.1 ms the five commands of the cello's first note leave at 0, 0.1, 0.2, 0.3 and 0.4 ms after its onset | yes |

### A roll by number (stage 1f.4)

| Check | Passed |
| --- | --- |
| (The cello's first note by number: program voice3 "sul tasto"; gain voice3 5.777778; ctnote 3 12 66.9 1 4511.; ctdynamic 12 0.132649 4267.; ctglissando 12 0.5 4511..) | |
| The cello, third voice of the roll, plays on `voice3`: program and gain by that name, the note and its curves by the note's number | yes |
| By number the roll gives the same commands at the same times as by pitch, each in its form by number; the 306 notes are numbered 1 to 306, and every note-off, dynamic and glissando carries the number of its note | yes |
| (The highest of the 218 targets by number: 1.000.) | |
| By number the target of each of the 218 dynamic ramps is sent from 0 to 1, the target by pitch divided by 127; with the switch off it is the roll's own target (stage 1f.7) | yes |
| In the viola's double stop at 19.4 s each of the two notes has its own number, and each gets its own dynamic | yes |

### Note-on options, a command in a marker, muted notes

| Check | Passed |
| --- | --- |
| The items of slot 4 follow the note-on; a marker named `cpe all_notes_off` sends that command; a muted note, a muted chord, a muted voice and a voice without a name send nothing | yes |

### The comparison with a log from Max, on made-up logs

| Check | Passed |
| --- | --- |
| A log of the same commands on another clock: all 1166 are paired, nothing is left over, and the commands for a voice that was not chosen (Mezzo) are named apart | yes |
| The same commands as they read after travelling as OSC (numbers of 32 bits, such as 66.900002 for 66.9) are still paired | yes |
| A log with one command lost and one velocity changed: both are found, and the changed note-on is shown beside Maket's | yes |
| A log in which a dynamic goes to `0` where Maket sends `0.`: still paired, and the difference in the kind of number is told (34 times) | yes |
| A log in which the cello's gain comes after its note-on instead of before: paired all the same, and the other order is told (12 moments) | yes |
| A log of another piece gives no result, and says why | yes |

### Joost's ScAst takes of 23 Nov, compared here

The logs in `Temp/Mapping 1e`, with every voice but Mezzo (which is not a conTimbre voice).

| Check | Passed |
| --- | --- |
| (doodsbed final v1c.txt: the same 1146 of 1166; glides to 0: 238; chord commands with the last note's pitch: 20; stops: 1; the ePlayer's own: 206 set_window_titles, 1 end_dialog; left over: 0 in the log, 0 in Maket.) | |
| doodsbed final v1c.txt: every command of Maket's is in ScAst's log, apart from the 20 chord commands that the patch sends with another pitch; the log's 238 glides to 0 are told apart; nothing else is left over | yes |
| doodsbed final v1c.txt, with the patch's order and its glides to 0 switched on: 1332 the same, 72 chord commands with another pitch (the patch's glides to 0 of a chord carry the last note's pitch too), nothing left over; the order within a moment differs at 49 moments instead of 96 | yes |
| (Bult - maquette final.txt: the same 2438 of 2438; glides to 0: 971; chord commands with the last note's pitch: 0; stops: 0; the ePlayer's own: 210 set_window_titles; left over: 0 in the log, 0 in Maket.) | |
| Bult - maquette final.txt: every command of Maket's is in ScAst's log, apart from the 0 chord commands that the patch sends with another pitch; the log's 971 glides to 0 are told apart; nothing else is left over | yes |
| Bult - maquette final.txt, with the patch's order and its glides to 0 switched on: 3312 the same, 97 chord commands with another pitch (the patch's glides to 0 of a chord carry the last note's pitch too), nothing left over; the order within a moment differs at 123 moments instead of 166 | yes |

### The study of the ePlayer (stage 1f.2)

One figure of two notes, played in several ways in turns. What the ePlayer does with it is heard and measured on Joost's Mac; checked here is that the plan holds what it should.

| Check | Passed |
| --- | --- |
| The figure by pitch, timed as ScAst: two notes that overlap by 0.2 s, the first dynamic 0.7 ms after each note-on, each next ramp 1.4 ms before the end of the one before | yes |
| The figure by number: `ctnote`, `ctdynamic` and `ctnoteoff` with a number of its own for each note | yes |
| (The run: 10 ways, 20 figures of each, 1803 commands, 13.3 minutes.) | |
| Every way is played as often as every other, the figures follow each other at 4 seconds, the commands are in order of time; program and gain of the voice come first | yes |
| The ways are played in turns, and a way does not always follow the same one | yes |
| Every note addressed by number has a number no other note has | yes |
| The dynamic correction is set before every figure, and the last command of the run switches it back on | yes |
| With both switched off, the run holds the six ways by pitch only, and never switches the correction off | yes |
| A single figure of one way can be played by itself, and leaves the correction on | yes |
| The plan as a text file lists the ways and when each of the 200 figures begins | yes |

### The second run of the study (stage 1f.3)

| Check | Passed |
| --- | --- |
| A single note without any dynamic, 1.5 s long, the same by pitch and by number | yes |
| The two distances of ScAst's timing can be had one at a time: the first dynamic 0.7 ms after the note-on, or each next ramp 1.4 ms before the end of the one before | yes |
| (The second run: 195 items, 1278 commands, 10.9 minutes.) | |
| The second run: 8 single notes of each of the ten kinds, 20 figures of each of five ways, 15 figures after three seconds of silence; in turns, in order of time, at least half a second of silence between any two | yes |

### The third run of the study (stage 1f.4)

| Check | Passed |
| --- | --- |
| One pitch struck eight times: by pitch the note-off of an overlapping note comes 30 ms after the next note-on; where the notes meet exactly, the note-off is sent before the next note-on | yes |
| A glide of two semitones over 1.5 s, by pitch (`glissando`) and by number (`ctglissando`) | yes |
| A note with the number 2000000; the flute's chord-mode program by `chordon` with two pitches, ended by a note-off of the lower | yes |
| (The third run: 124 items, 1981 commands, 4.3 minutes.) | |
| The third run: 8 of each repeated-note and glide way, 4 of the others, each preceded by the program and gain of its voice (the cello on voice3, the flute on voice4) | yes |

### The fourth run of the study (stage 1f.5)

After the recording of doodsbed by number (24 Nov): every ramp by number went to about the same loud level whatever its target, and only a ramp to 0 came down. The suspect is the form of the target, sent as a real number. One note with one ramp, in each form; and the repeated notes once more, plucked.

| Check | Passed |
| --- | --- |
| One note with one ramp, 0.2 s after the note-on, over 0.8 s: by pitch, by number with the target as a whole number (`ctdynamic 1 10 800.`) and as a real one (`ctdynamic 2 10. 800.`), by pitch with a whole target, and the note without a ramp | yes |
| The repeated notes on the plucked program `pizz`, by pitch and by number, every 120 or 70 ms, overlapping or apart | yes |
| (The fourth run: 164 items, 1601 commands, 6.2 minutes.) | |
| The fourth run: 4 of each of the 29 ramp ways and 6 of each of the 8 plucked ways, in turns; 40 ramps by number with a whole target, 20 with a real one | yes |

### The fifth run of the study (stage 1f.6)

Joost found by ear (24 Nov) that `ctdynamic` moves a note from where it is: up for a number above 0, down for one below, unlike the manual. The fifth run measures it: single steps, sequences of steps, and the ramps by pitch to the same levels.

| Check | Passed |
| --- | --- |
| A note struck at 60 with one step by number (`ctdynamic 1 -40 800.`), the same as a real number, over 1.5 s, three steps one after the other (-30, -30, +60, each over 0.6 s, 0.9 s apart), and the ramp by pitch beside them | yes |
| (The fifth run: 176 items, 1509 commands, 7.4 minutes; 148 steps by number, 56 of them down.) | |
| The fifth run: 4 of each of its 44 ways, in turns: 19 single steps, 6 sequences of three, 8 ramps by pitch, 3 struck notes without a ramp, 8 plucked ways | yes |

### The sixth run of the study (stage 1f.7)

Joost found (24 Nov) that `ctdynamic` goes to an absolute target after all, on a scale from 0. to 1. The sixth run holds a ramp by number to a target on that scale beside the ramp by pitch to 127 times it, on the cello and on the bass clarinet.

| Check | Passed |
| --- | --- |
| A note with one ramp by number to a target from 0 to 1 (`ctdynamic 1 0.5 800.`) and the same by pitch to 127 times it (`dynamic voice3 67.4 63.5 800.`); a sequence of three targets; the same on the bass clarinet (voice5, pitch 50) | yes |
| (The sixth run: 164 items, 1413 commands, 6.6 minutes.) | |
| The sixth run: 3 of each of the 44 ramp ways (22 on the cello, 22 on the bass clarinet) and 4 of each of the 8 plucked ways, in turns; every target by number lies from 0 to 1 | yes |

### The tuning check (stage 1f.8)

`kammerton <Hz>` sets the ePlayer's standard pitch. The check plays the A above middle C after `kammerton` with several frequencies, as a real number and as a whole one, and once sends it while the note sounds.

| Check | Passed |
| --- | --- |
| (The tuning check: 24 notes, 48.3 seconds. First commands: kammerton 442.; kammerton 440.; kammerton 440.) | |
| 24 notes of the A on the cello, each 145 ms after its `kammerton` (442, 440, 430, 415.3, 466.16; 440 and 430 also as whole numbers); three notes get a second `kammerton` while they sound; the run ends with the standard pitch of the settings | yes |
| `kammerton` is sent as a real number (`kammerton 442.`, `kammerton 440.5`) | yes |

## 8. Notation: where notes sit on the staves (stages 2a to 2c)

The roll view draws a note with the note name bach gives it, on the staves bach gives the voice. These checks are on that reckoning, which has no interface code; what the view draws from it is judged by eye against bach.roll.

| Check | Passed |
| --- | --- |
| 34 pitches get bach's note and accidental: C sharp, E flat, F sharp, A flat, B flat for the black keys; a quarter and three eighths above a white key, three eighths to one eighth under the next; on the grids of 8, 4 and 2 steps to the tone | yes |
| Over four octaves of eighth tones every spelling stands for its own pitch, with an accidental of a semitone at most | yes |
| 17 of bach's clefs: the number of staves, the top and bottom line, and middle C at the height bach reckons (112 units under the voice's offset for FFGG, 70 for G and FG, 34 for F, 52 for Alto ...) | yes |
| Ledger lines: middle C between the staves of a piano system has one; a note between two staves takes the lines of the nearer staff; none for a note on a staff or in the space next to it | yes |
| A stem points down when its chord lies on or above the middle bach takes for the clef (the middle line of a single staff; middle C for FG and FFGG, so middle C there has its stem down), up when under it; the parts of a voice ensemble take turns | yes |
| The eight voices of `doodsbed final v1c` are stacked by its clefs (None, None, FG, G8vb, F, Alto, FFGG, FFGG), 17 units between them as its header names no spacing: offsets 17, 76, 135, 236, 295, 354, 413 and 598 units | yes |
| The same roll as saved by today's bach (`Roll view 2/roll txt/Doodsbed.txt`) is stacked by the voice spacing in its header (17, 17, 20, 17, 29.3, 17 ...): offsets 17, 76, 138, 239, 310.3, 369.3, 428.3 and 613.3 units | yes |

The rolls Joost gave for the roll view (`Temp/Roll view 2/roll txt`), read and written back:

| Roll | Voices | Staves | Chords | Notes | Markers | Clefs | Lowest and highest note | Length | Written back |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `Bult.txt` | 11 | 29 | 1067 | 1189 | 39 | None, GG, FGG, FG, FFGG | 1825 to 10300 | 191.5 s | byte for byte |
| `Capriccio nazin.txt` | 17 | 32 | 475 | 483 | 14 | G, FG, FFGG, FF | 2100 to 9000 | 44.7 s | byte for byte |
| `Capriccio voorzin.txt` | 18 | 25 | 231 | 246 | 0 | None, FG, FFG, G, F, Tenor | 1400 to 9000 | 53.9 s | byte for byte |
| `Doodsbed.txt` | 8 | 15 | 252 | 307 | 49 | None, FG, G8vb, F, Alto, FFGG | 2100 to 9500 | 179.2 s | byte for byte |
| `Draaikolk.txt` | 19 | 25 | 548 | 577 | 21 | G, FFG, FG, GG, F | 1700 to 10100 | 25.1 s | byte for byte |
| `FMmod.txt` | 1 | 4 | 9 | 94 | 0 | FFGG | 1428 to 10550 | 10.0 s | byte for byte |
| `FMmod_old.txt` | 1 | 4 | 8 | 77 | 0 | FFGG | 1428 to 10550 | 8.0 s | byte for byte |
| `Mexican Bird.txt` | 1 | 2 | 454 | 595 | 0 | GG | 8820 to 10546 | 15.6 s | byte for byte |
| `Mixed_roll_example_01h.txt` | 18 | 18 | 25 | 25 | 0 | Percussion, G, F | 4600 to 8325 | 7.6 s | byte for byte |
| `Priem boventonen.txt` | 5 | 10 | 19 | 68 | 0 | FFGG, G, FG, F | 3425 to 9650 | 18.5 s | byte for byte |

| Check | Passed |
| --- | --- |
| 10 rolls are read | yes |
| Each of them, written back, is byte for byte the file (the test of stage 1b on new files) | yes |
| Every clef in them is one Maket knows, and every note gets a spelling within half a grid step of its pitch | yes |

### Accidentals (stage 2b)

Which sign a note gets and where the signs of a chord stand, by bach's rules; the signs themselves are judged by eye, with the roll this test writes, opened in bach.roll beside Maket.

| Check | Passed |
| --- | --- |
| Each alteration has bach's sign: a natural with an arrow for an eighth tone, the half sharp or the reversed flat for a quarter tone, those two with an arrow further away for three eighths, sharp or flat for a semitone; none for a natural note | yes |
| A note the file gives by name keeps that letter, as in bach: G#6 is drawn as G sharp (the pitch alone gives A flat), A#6 as A sharp, Db5, E#5, Fb5, B#4 and Cb5 as named; without a name, or when the name would need more than a double sharp or a double flat, the pitch decides | yes |
| Of the 48 eighth-tone steps of an octave, 41 carry a sign on the eighth-tone grid (all but the seven white keys); on the semitone grid every one of them is drawn plain, sharp or flat (20 of the 48 with a sign) | yes |
| Heads: left of a stem that goes up, right of one that goes down; notes a third apart sit above each other | yes |
| A second: the lower head left of the stem, the upper right of it, with the stem up or down; three notes a second apart take turns | yes |
| Two notes at one height (C and C sharp) sit beside each other, one on each side of the stem | yes |
| B, C and C sharp, and three notes at one height: the third head goes further out and gets a branch from the stem, as in bach.roll | yes |
| Eight notes three eighths of a tone apart (the last chord of the voice "chords"): no head over another, three of them on a branch | yes |
| One note: its sign ends half a staff space left of its head, on either side of the stem | yes |
| Two sharps an octave apart stand above each other; a chord of natural notes gets no sign | yes |
| C sharp and E flat in one chord: the lower sign at the heads, the upper one left of it, with bach's gap between them | yes |
| Three signs in each other's way (C sharp, E flat, F sharp): the lowest at the heads, then the highest, the middle one furthest left, as bach orders them | yes |
| C sharp, F sharp, A flat: the outer two are clear of each other and both stand at the heads, the middle one left of them | yes |
| A second (C quarter sharp, D quarter flat): the heads on both sides of the stem, both signs left of the left head | yes |
| In the roll written below (89 chords, 10 with two signs or more) no sign lies over another sign or over a head, and no head over another, with the stem up or down | yes |
| The same in the 10 rolls of `Temp/Roll view 2` (3088 chords, 198 with two signs or more) | yes |
| `Temp/written by Maket/Accidentals by Maket.txt` is written (5 voices, 125 notes) and, read back, holds the same notes | yes |

The roll `Accidentals by Maket.txt`, for bach.roll beside Maket (the README tells what to look at):

| Voice | Clef | What it holds |
| --- | --- | --- |
| every step | G | the 49 eighth-tone steps from middle C to the C above, one every 0.6 s |
| chords | G | 8 chords, one every 3 s, whose accidentals are in each other's way: C sharp with E flat; the five black keys; a second; three notes a second apart; four notes three eighths of a tone off a white key; a high chord (stem down); C with C sharp; eight notes three eighths of a tone apart |
| off the grid | F | 14 pitches between the steps, one every 1.8 s: 4800, 4810, 4812, 4813, 4820, 4837, 4838, 4850, 4862, 4863, 4875, 4887, 4888 and 4900 cents |
| two staves | FG | 4 chords, one every 6 s: seven sharps and flats over both staves; B, C and C sharp; four eighth tones around middle C; four quarter tones far apart |
| named | G | 14 notes, one every 2 s, written in the file by name: seven pitches each under two names (C#5 and Db5, D#5 and Eb5, E#5 and F5, F#5 and Gb5, G#5 and Ab5, A#5 and Bb5, B5 and Cb6) |

### Glides and markers (stage 2c)

The line of a note whose pitch moves, and the lines marker names are written on, by bach's rules. The look of it, and of what is locked, muted or solo, is judged by eye with the roll this test writes.

| Check | Passed |
| --- | --- |
| bach's curve: slope 0 is a straight line; with slope 0.5 the line is an eighth of the way at half time, with -0.5 seven eighths; both begin and end where they should | yes |
| The height of a pitch between the notes: C sharp half a step above C, a quarter tone above E half way to F, across octaves | yes |
| A glide begins at the head and goes through its points: from a C sharp, +200 cents lies on D and -100 on B, as in bach; half way along a curved piece the height follows the curve; a note without points has no glide | yes |
| Marker names: a name that would run into the one before goes a line lower, and back to the first line when there is room again | yes |
| In the 10 rolls of `Temp/Roll view 2`: 69 notes glide, each line whole from head to tail; 123 markers; 619 notes locked, muted or solo (themselves, their chord or their voice) | yes |
| `Temp/written by Maket/Glides and markers by Maket.txt` is written (5 voices, 55 notes, 7 of them gliding, 27 locked, muted or solo; 8 markers) and, read back, holds the same; a voice name of two words is written as two words, as bach keeps it, and read back as one name | yes |

The roll `Glides and markers by Maket.txt`, for bach.roll beside Maket (the README tells what to look at):

| Voice | Clef | What it holds |
| --- | --- | --- |
| glides | G | 7 notes, one every 3 s: up a fifth in a straight line; down a fifth with slope 0.5, then with -0.5; three points on the way; from C sharp up a tone (slope -0.6); held, then up; a chord whose top note alone glides |
| flags | G | one G every 2 s: plain, locked, muted, solo, locked and muted, muted and solo, all three; then a muted chord, a chord with one locked note, a solo chord |
| muted voice | F | 7 notes in a voice that is muted |
| locked voice | F | the same notes in a voice that is locked |
| velocities | G | 8 chords of two notes with velocities 1, 18, 36, 54, 72, 90, 108 and 127 |
| markers | | first (1 s), second close by (1.4 s), third (1.8 s), fourth (4.5 s), section B (9 s), a bar line (12 s), a time signature 3 4 (15 s), end (18 s) |

## 9. Playing a roll: from a point, round a loop (stage 2d)

The roll view plays through the same mapping as the conTimbre test page, by number. Before the mapping the roll is cut to what has to sound: muted and solo, the point play begins at, the end of a loop. Whether it sounds right is settled with the ePlayer.

| Check | Passed |
| --- | --- |
| Muted and solo, bach's rule: a muted note, a note of a muted chord and of a muted voice do not play; when a note or a voice is solo only that plays, and what is muted within it still does not | yes |
| A note of 4 s that glides up a tone in its first half, entered after 1 s: it begins there, lasts 3 s, starts a semitone higher and still has a semitone to go, as bach cuts a partial note | yes |
| Its commands: the program and the gain of that moment, the note at the pitch reached, the rest of the glide, and the dynamics: in 20 ms to the value the curve has there (70), then on to 100 and to 20 at their own times | yes |
| From the start the note is sent whole, exactly as the mapping gives it; from after its end it is not sent | yes |
| One pass of a loop from 2 s to 3.5 s: the long note enters at 2 s and is ended at 3.5 s, the short one plays whole, the note after the loop is left out; nothing is sent outside the loop, every note is ended, and the notes carry the numbers the pass was given (11, 12) | yes |
| Which notes sound at a moment (for Stop, which ends each by its number): both at 2.6 s, the long one at 3 s, none after the loop's end | yes |
| A play from 1.5 s with a loop from 2 s to 3 s: the first pass runs from 1.5 s to the loop's end, each later one round the loop with new note numbers; a play from beyond the loop runs to the end of the roll. The position follows from the clock: 1.5 s before the first note, back at 2 s when a pass begins | yes |
| Stop takes back the transport's own waiting commands and leaves what others have waiting | yes |
| doodsbed from the start: the roll view sends the same 1188 commands at the same times as the conTimbre test page does by number | yes |
| doodsbed from 60 s: the 4 notes that sound there enter at 60 s, the 190 later ones follow at their own times, and nothing is sent for an earlier moment | yes |
| doodsbed, one pass of a loop from 60 s to 70 s: 133 commands, all within the loop; each of its 42 notes is ended by the loop's end | yes |
| Stage 4e.8: the gain of a conTimbre voice (slot 3) is sent along a rising or falling piece of its curve, evenly, at most the set number of milliseconds apart; with 0 only the points are sent, as before | yes |
| A bent piece is followed along its bend; a level piece and a jump between two points at one moment get no values in between | yes |
| Playing from the middle of a rise starts at the last value before that moment and goes on in steps; the steps are counted in dB, also in a roll that keeps its gain from 0 to 1; the step is a preference (100 ms; 0 or 10 to 2000) | yes |

## 10. Maket's own sound: the first synth (stage 2e)

A voice plays on conTimbre, on Maket's synth or not at all. The synth is one voice per note (a sine, and from stage 4g.1 the other waveshapes and a filter), timed on the clock of the ePlayer's commands. It is rendered into memory here and measured; how it sounds with the ePlayer is settled on the Mac.

| Check | Passed |
| --- | --- |
| The three new settings: the audio output (not set means the Mac's default output), the synth's level (-60 to 6 dB, default -18) and the synth's timing against the ePlayer (-200 to 200 ms, default 0); a comma is read as a point, a wrong value is refused | yes |
| Pitch: the A is 442 Hz, and 440 Hz when the standard pitch is 440; a quarter tone and an eighth tone above it, middle C, a pitch off the grid and a low C are right within 0.05 cent (furthest off: 0.000 cent) | yes |
| A glide of two semitones over 2 s: 10.0, 100.0 and 190.0 cents above the A after 0.1, 1 and 1.9 s (10, 100, 190); with slope 0.5 the pitch is 25.0 cents up at half time (25: an eighth of the way, bach's curve) | yes |
| Time: a note from 10 ms to 110 ms has its first sound at sample 481 of 48000 a second, exactly, and is silent 50 ms after its end (within a third of a ms), whatever the size of the blocks (blocks of 512: 481 to 7679; 64: 481 to 7679; 37: 481 to 7690; 2048: 481 to 7679) | yes |
| The same notes in blocks of 512 and of 96 samples give the same sound (largest difference -180 dB) | yes |
| Level: a note at full velocity peaks at -18 dB under full scale (the setting), velocity 64 at half of that; half way up the attack of 10 ms after 5 ms; a modulation curve from 0 to 127 and back to 63.5 gives half, all and three quarters of the level at its quarter, middle and three quarters | yes |
| Twelve full notes together stay under full scale (the top is rounded off, peak 0.81); Stop ends a sounding note within its release (silent 52.6458 ms after a stop at 200 ms) | yes |
| When a block is heard: the device's own time plus its delay where the device gives one (the Mac); otherwise counted on from block to block, even when the calls come up to 4 ms early or late (largest step off 0.14 ms), and anew after a break | yes |
| doodsbed: its six instruments name techniques and play on conTimbre, on the same ePlayer voices as before; the Mezzo (no technique, no clef) and the voice without a name are silent (22 commands fewer than at 2d, which went to a voice the orchestra does not have) | yes |
| With the Mezzo set to the synth, its 11 notes go to the synth; in a loop from 60 s to 70 s every synth note lies within the loop | yes |
| The mixed example: 2 voices on conTimbre (L1a, L2a: their notes name a technique in words; the numbers on the iac voices are not one), 13 on the synth, 3 silent (the percussion clefs); the synth gets 17 notes, 8 with a glide and 14 with a modulation curve | yes |
| `Temp/written by Maket/Synth and conTimbre by Maket.txt` is written and, read back, holds the same: a cello on conTimbre (9 notes: eight plucked, one bowed) with the synth on the same moments, then the synth alone (eighth tones, a glide, a swell, eight notes at once; 28 synth notes in all) | yes |
| Two notes that begin together, one on conTimbre and one on the synth: the command of the first is timed 500 ms after the start of play, the synth's note at the same moment, moved by the timing setting (here 12 ms) | yes |
| Play hands the synth its note on the clock of the commands (120 ms ahead, as for the ePlayer) and Stop silences the synth; a roll with only synth voices plays without a single note command to the ePlayer; with every voice silent, play says that nothing plays | yes |
| Stage 4g.1: a note of the synth starts as a sine, a triangle, a saw, a square or noise; each has the overtones it should (a saw all of them, a square and a triangle the odd ones), without the false tones a sharp edge would give | yes |
| The waveshape curve leads the note from a sine (0) to a saw (1): its overtones come in along the note | yes |
| The filter: low pass takes the high overtones away, high pass the low ones, band pass keeps what lies around its cutoff, and resonance lifts it; the cutoff runs from 20 Hz (0) to 20 kHz (1) in even steps per octave and can move along the note | yes |
| The fade at a note's start and at its end are preferences (10 and 50 ms as they were); longer ones make the note swell and die away | yes |
| A synth voice's note carries its sound from its slots: slot 1 the starting waveshape, slot 3 the curve from sine to saw, slot 4 the filter, slot 5 its cutoff, slot 6 its resonance; the level curve is read from 0 to 127 on both ways to the synth (on the way play takes it was read 127 times too soft until this stage); playing from the middle of a note goes on from the values of that moment | yes |
| Stage 7f: beside the five waves the synth has five sounds, named in slot 1 like the waves: bell, reed, pluck, organ, pad | yes |
| The bell: its partials are not harmonics (at 0.4 and 2.4 times the pitch, none at 2 or 3 times), so it sounds struck metal, with the note's own pitch always in it; it rings out by itself, the upper partials first, and a low bell rings longer than a high one | yes |
| The pluck: there at once, with all its harmonics, and darker as it rings out; its colour goes from round (it darkens fast) to metallic (a partial off the harmonics comes in, and it stays bright for longer) | yes |
| The reed: it holds as long as the note. Hollow, it has the odd partials only, like a clarinet; buzzy, every partial, and more of the high ones | yes |
| The organ: the harmonics 1, 2, 3, 4, 6 and 8 and no others, from one soft stop to a fuller chorus, held, and as loud as a sine whatever its colour. The pad: it swells in (300 ms, less for a short note) and dies away (450 ms), and its three voices a few cents apart make it move slowly | yes |
| Each of the five sounds stands on the note's pitch to the cent (an eighth tone above the A, on a standard pitch of 442 and of 440 Hz) and follows its glide: none of them is made with a delay line | yes |
| Slot 3 is the colour of a sound, from 0 to 1: without a curve it is 0.25 (the same sound, sample for sample), and a curve moves it along the note. On bell, reed and pluck a louder note is also brighter; on organ and pad the velocity is the level alone, as on the waves | yes |
| No sound peaks much over the sine or is louder than it, and reed and organ are as loud as the sine while they hold. A very high note keeps clean: the bending is held back so that no partial folds back as a false tone. A bell entered in its middle (play from there) rings on from that moment and is not struck again | yes |
| From the roll: slot 1 names a sound and it lasts until another is named, slot 3 is its colour, and a pass from the middle of a note tells the synth how much of it went before. Two snippets to listen to are left in `Temp/written by Maket/Synth sounds by Maket`: "The ten sounds" (each wave and sound on two notes) and "Their colours" (each sound with its colour from 0 to 1) | yes |

## 11. Speed with a large roll (stage 2f)

A roll far larger than Joost's own is written into `Temp/written by Maket` and timed. The times are those of this machine; the limits are wide and catch a mistake, not a slow machine.

| What | Time here |
| --- | --- |
| The roll: 24 voices, 20 minutes, 41191 chords, 74157 notes, 7518 of them gliding, 239 markers; as a file 5.9 MB | made in 31 ms |
| Writing it as a bach.roll text | 81 ms |
| Reading the file | 91 ms |
| Working out staves, spelling, heads, accidentals and glides for every note | 20 ms |
| Preparing a play of the whole roll: 106273 commands for the ePlayer, 37220 notes for the synth | 70 ms |
| Making the roll ready for the transport (once after opening, and after a change of who plays a voice) | 36 ms |
| After that: a play from the middle to the end | 12 ms |
| After that: one round of a loop of 10 s (963 commands, 322 synth notes) | 1.0 ms |
| From the press of Play to everything being scheduled | 75 ms |
| Stop: taking back what was scheduled | 6.4 ms |
| The synth with 128 gliding notes at once: 10 s of sound | 438 ms (4.4 % of the time it lasts) |
| One block of sound (10.7 ms long) while 37220 synth notes wait their turn | 0.028 ms |

| Check | Passed |
| --- | --- |
| `Temp/written by Maket/Large roll by Maket.txt` is written (74157 notes) and, read back, holds the same | yes |
| Writing, reading and working out the notation each take seconds at most, far less on a fast machine | yes |
| A play of the whole roll, and of a part of it, is prepared in seconds at most | yes |
| A round of a loop is worked out from its own ten seconds, not from the whole roll (1.0 ms), and gives the same commands as the plain way | yes |
| However long the preparing takes, the first note keeps its lead: when everything is scheduled, the start of the roll still lies ahead (here 110 ms), so the opening is not played late or bunched together | yes |
| The synth at full load makes sound several times faster than it is heard, and waiting notes cost next to nothing | yes |

## 12. The window's state and the two clocks (stage 3a)

Maket remembers how its window was left. And it holds the sound card's clock against the computer's: sound files will run on the first, the ePlayer's commands run on the second.

| Check | Passed |
| --- | --- |
| The window's state: first values when there is no file (list 200, inspector 280, both shown, the first tab); nothing is written until something changes; what is written (widths, a hidden list, the tab in front, the window's place) is read back the same | yes |
| A width stays within its limits (list 140 to 520, inspector 200 to 640); values in the file that make no sense, and a file that is no state file at all, give the first values instead | yes |
| A sound card made to run 20 millionths fast, 35 slow, exactly even and 250 fast against the computer is measured as 20.00, -35.00, 0.00, 250.00 after a minute and a half, from the times the device gives | yes |
| Nothing is said in the first 20 seconds; after a break in the sound (three blocks lost) the measuring begins anew and comes to the same figure, instead of taking the break for a fast clock | yes |
| Where the device gives no times, the times of the calls serve (they come up to 4 ms off here): over ten minutes a card 25 millionths fast is measured as 19.6 | yes |

## 13. Projects and the library (stage 3b)

A project is a folder; a note snippet in it is kept as the bach.roll text bach itself would save, with a small file beside it for what bach has no place for.

| Check | Passed |
| --- | --- |
| A new project is a folder with `project.json`, `Snippets` and `Sounds`; a second project in the same folder, and a sample rate other than 48000 or 96000, are refused; opened anew it has its rate and its standard pitch; a folder without `project.json` is not taken for a project | yes |
| 16 of the 19 bach files in `Temp/support materials` and `Temp/Roll view 2/roll txt` are imported; 16 of them are kept in the project byte for byte as the file they came from; not a bach.roll text: 01a doodsbed roll stats.txt, 1c maket log.txt, 1c max log.txt | yes |
| The project opened anew holds the same snippets in the same order, each with its own ID, its name, where it came from, and its counts of voices and notes; each one's notes, read and written again, are the text that is kept | yes |
| A snippet is renamed (an empty name is refused), put at another place in the list, and removed: its two files are then in the project's `Trash` folder, not deleted; all of it is there when the project is opened anew | yes |
| Update from file: a snippet does not change when the file it came from changes; on request it takes the file's notes (25 notes become 24); when the file is no roll any more, or is gone, the snippet stays as it was | yes |
| The standard pitch belongs to the project (set to 440 and kept; 500 refused). A `project.json` that has lost its list of snippets: every snippet in the folder is put back, with a remark for each (15) | yes |
| The miniature of doodsbed: 319 lines, one for every note (a muted one paler) and one for every stretch of a glide, all inside the picture; the large roll's is thinned out to 3234 lines; an empty roll has none | yes |
| The projects opened last: the newest first, each once, ten at most, one that is gone taken off the list; kept with the window's state | yes |

## 14. Sound files in the library (stage 3c)

A sound file is copied into the project without loss, at the project's sample rate, and played from memory. The files here are plain tones made by the test program.

| Check | Passed |
| --- | --- |
| The change of rate: a tone of 1 kHz from 44.1 to 48 kHz comes out as that tone, what is not the tone lying 107 dB under it; 15 kHz from 48 to 96 kHz: 100 dB; 10 kHz from 96 down to 48 kHz: 109 dB; a tone of 30 kHz, which 48 kHz cannot hold, is taken out (-111 dB) instead of folding back; a steady level stays what it was; the lengths are right to the sample | yes |
| Import: a stereo file of 16 bits at the project's rate is kept as FLAC with every sample the very number the file has; a mono file of 44.1 kHz becomes one channel at 48 kHz holding the same tone (107 dB clean); a file that is no sound is refused and leaves nothing behind | yes |
| An audio snippet in the project opened anew: its kind, one or two channels, its length, the rate of the file it came from. Update from its file takes the new sound (1 s becomes 2 s); a broken file leaves the snippet as it was; a removed snippet's sound is in the project's `Trash` folder | yes |
| Playing at the project's rate: every sample out is the sample of the sound, in blocks of 512 and of 37; silence after its end; a sound of one channel goes to both sides alike | yes |
| Begun in the middle, the sound comes in over 4 ms and is then itself; Stop takes it out over 4 ms without a click, then silence; a loop of 100 ms keeps going round, with a dip instead of a click at its seam | yes |
| Played through a device at another rate than the project's 48 kHz, the tones come out as they are (96 kHz: 108 dB; 44.1 kHz: 102 dB clean) | yes |

## 15. The build surface and its engine (stage 3d)

Blocks of sound on tracks, played many at once. The sounds here are made by the test program, so that every sample that should come out is known.

| Check | Passed |
| --- | --- |
| A surface with two tracks and two blocks is written and read back the same (names, gain, pan, solo; each block's place, part, gain and fades), also through a project; a track taken away takes its blocks with it; a new track never gets a name that is in use; a time snaps to the nearest target within reach and stays where none is near | yes |
| A block at 1 s that uses 300 ms of a sound from 100 ms in: every sample out is that sample of the sound, left and right, in blocks of 512 and of 37; silence before and after; the play ends by itself a quarter of a second after the last block | yes |
| Levels: a sound of one channel goes to both sides at its own level; a block at -6 dB is half; a track at +6 dB is double; pan hard left silences the right, pan half right halves the left; a muted track is silent; with a track on solo only that one sounds; two tracks add up | yes |
| A block's own fades run in a straight line (half way up at half the fade). Two blocks on one track that overlap by 200 ms cross over at equal power: the earlier goes out as the later comes in, each at 0.707 in the middle; on two tracks they simply add up | yes |
| A loop of 200 ms goes round without a click; Stop ends in silence; a track muted while it plays falls silent at once; through a device at 96 kHz a tone comes out as it is (110 dB clean) | yes |
| A start for a moment on the clock: the sound's first sample comes out at the very sample that is heard at that moment, silence before it; when the moment has passed it begins that much further on; a stop before the moment leaves silence | yes |
| The project's voices for the ePlayer: every roll adds the names of its conTimbre voices that are new, so the first roll's conTimbre voices count 1, 2, 3 (stage 7h; a list from before, with its numbers by place, stays as it is); learnt at import, kept in project.json, changed by hand, and made from its rolls for a project that has no list yet | yes |
| Note blocks as one roll: a voice plays on the ePlayer voice that carries its name in the project's list, whichever snippet it comes from (flute on voice 1, cello on voice 3); notes of the synth go to one voice of their own; times are the surface's; a block that uses a part of its roll plays the remainder of a note sounding at its start; a solo inside one snippet does not silence another; a voice the list lacks is named and does not play | yes |
| One project, one orchestra: without a list a roll's cello and flute play on the ePlayer's voices 1 and 2 (their places in the roll); with the list Flute, (none), Cello they play on voices 3 and 1 (the places of their names); a voice set to the synth by its tag sends no command; a voice the list lacks is named; a `cpe` marker is sent either way | yes |
| Two projects are written into `Temp/written by Maket`: **Timing project by Maket** (a sound with clicks on the very moments of the roll's notes, sound and roll both at the start of the surface) and **Large surface by Maket** (25 tracks, ten minutes, 2188 blocks). The large one is made ready to play in 0.2 ms, and ten seconds of it play in 0.2 % of real time | yes |
| 24 tracks of stereo sound at once take 0.2 % of real time through a device at the project's rate, and 3.8 % through a device at 96 kHz (where every sample is worked out anew) | yes |

## 16. Editing a roll: keys and mouse, selecting, changes and the way back (stage 4a)

The table of keys and mouse gestures that the menus, the roll and the preferences page all read; and what the editor does to a roll, apart from the window: selecting, marking as bach does, typed values, going from element to element, undo.

| Check | Passed |
| --- | --- |
| Every key and mouse gesture is declared once, with a name of its own, a label and a line of help (246 in all); no two defaults clash; a chord's text reads back as itself and is shown with the Mac's signs in the Mac's order | yes |
| The defaults are what was settled on 30 Nov: Import on ⇧⌘I and the inspector on ⌘I; ⇧Space stays Play ps and the selection plays on ⌥⇧Space; no key for the loop (since 7 Dec); ⌘L, ⌘U, ⌘J as in bach (the selection sounds on ⌥V since 1 Dec); the loop is marked in a ruler with ⌥ | yes |
| A key is refused when macOS keeps it, when it is no key, or when another command that can be meant at the same moment has it; the same key may serve in the roll and on the build surface, or in the inspector and in the window; a mouse gesture takes added keys only and at least one | yes |
| The keys file holds only what differs from the defaults and reads back the same; an entry that clashes or names no command is left at its default and named; one command, or all, can go back to the defaults | yes |
| A chord whose notes are all selected counts as the selected chord; a click with "add" puts a note in or takes it out; "select everything", "till here" and "from here" take the chords by their onsets; what a roll does not have falls out of a selection | yes |
| Lock, mute and solo as in bach: one note of a chord gets the mark itself, a chord whose notes are all selected gets it as a chord, a selected voice as a voice; every selected item goes to its other state; "No Mutes" and "No Solos" clear the whole roll; the marks are written where bach writes them and read back | yes |
| A typed onset moves the chord, keeps the voice's chords in the order of their onsets and takes the selection along; a typed duration or velocity goes to every selected note (a glide keeps its points, the values stay within bach's limits); a pitch is read as cents or as a note name, and the name is written to the file | yes |
| From element to element: right and left to the chord after and before; up and down through the notes of a chord and on to the chord nearest in time of the next voice; into a chord's lowest note and out to the chord and to the voice; at an edge the selection stays | yes |
| For "play the selection" the roll is cut down to the selected notes at their own times, every voice keeping its place and name; for bach's off-line play (V) they all begin at once | yes |
| Undo and redo give back the roll of every earlier and later state, to the letter of the bach text, with the selection as it was before the change and as the change left it; a new change forgets what was undone; 200 steps are kept (fewer for a roll of more than 2000 notes, never fewer than 20) | yes |
| One of Joost's rolls: a change made and taken back leaves the text as bach saved it, byte for byte; a changed note is written and read back with its new values, and the slots, glides, markers and header around it are all still there | yes |

## 17. The mouse on notes (stage 4b)

What adding, deleting, dragging, trimming, copying, dilating and slicing do to a roll, as bach.roll does them; and the way from a height on the paper to a pitch and to a voice.

| Check | Passed |
| --- | --- |
| A height on the staves gives a pitch as in bach (evenly between neighbouring white keys) and back, for every clef; each voice has its room, down to 14 units under the start of the next; a pitch is named shortly, as "F5 -1/8" and "D3 +1/4" | yes |
| A new chord of one note comes to stand by its onset, after a chord that is at that time already; deleting takes the selected notes away and with them a chord that is left empty; a locked note stays; the rest of a selection follows to its new places | yes |
| Dragged in time, a chord moves as a whole, also when one of its notes is selected; the voice's chords stay in the order of their onsets and the selection follows; nothing goes before time 0; what is locked stays | yes |
| Dragged in pitch, the selected notes move by the same interval and are rounded to the pitch grid when it is on; a moved note loses the name the file gave it; a note that comes to lie in another voice's room goes over to that voice at the same height (into a chord at exactly its onset when there is one) and comes back the same way; it stays when notes may not change voice, when it moves away from that room, or when that voice is locked | yes |
| A dragged tail makes the note longer or shorter (at least 1 ms) and a glide keeps its shape; trimming keeps the glide's points at their times instead, at the end and at the start; a tail dragged up or down makes a glide, and none when it is back; velocity stays within 1 to 127; what is locked is left alone | yes |
| Copying leaves the notes where they are and makes copies, each chord's in a new chord at the same onset or in the chord itself; the copies are selected, so that the drag that follows moves them | yes |
| bach's dilation rectangle: in time the onsets spread out from the edge that stays, and durations with them (of a note that reaches beyond the rectangle only the part inside); in pitch the intervals grow or shrink about the height that stays | yes |
| "Slice Note" cuts a note in two at a time; a glide is cut where it stands at that moment, so that the two halves sound as the whole did; the roll after all these changes is written as bach text and read back the same | yes |

## 18. The keys on notes (stage 4c.1)

What bach.roll's arrows, its control key with a letter and its entries for the spelling of a pitch do to a roll; and the keys table after Joost's decisions of 1 Dec 2026.

| Check | Passed |
| --- | --- |
| The defaults after 1 Dec: the selection sounds on ⌥V (V stays free for the slots); ⌘ and a click deletes on a notehead and lets the selection sound on empty paper; the arrows, ⌃A to ⌃G and the next spelling (⌥E) have their keys, and no two defaults clash | yes |
| A mouse gesture made on a note and one made on empty paper may have the same added key; a gesture made anywhere on the paper clashes with both; a keys file of before this stage is still read | yes |
| An arrow moves by bach's 20 ms at a zoom across of 100 %, by 91 ms at 22 %, five times that with the shift key, never less than 1 ms; later and earlier by the same step give the roll back; the earliest chord stops at 0; a glide stretches with its note, or keeps its points in time (trim) | yes |
| Up and down go by a step of the pitch grid and land on it when the snap is on; a jump by octaves keeps the spelling a note has (D flat stays D flat), any other step spells it anew; notes stay in their voice unless the keys allow the change (1 octaves down bring the flute's middle C into the cello's room) | yes |
| ⌃A to ⌃G: every selected note becomes the natural note of that letter nearest to where it is (the lower one when two are as near); a glide keeps its shape; what is locked stays | yes |
| A pitch has bach's three spellings, the automatic one and the natural notes next to it, the smaller sign first: C sharp, D flat, B double sharp; D, C double sharp, E double flat; E an eighth tone high or F three eighths low (no sign reaches further than a whole tone); each is kept as a pitch name of bach's (Db5, Fdv5, Bq^4) that reads back as exactly that pitch and is drawn as that spelling | yes |
| The next spelling goes round (C sharp, D flat, B double sharp, C sharp) without changing a pitch; the menu gives one note one spelling; "Retranscribe Pitches" brings the automatic spelling back; "Snap Pitch To Grid" moves notes onto the grid and keeps a named note's letter; a spelling is written to the file as a name and read back | yes |
| A key held down, or pressed again at once, goes on with the step of the first press: one undo takes the whole run back and one redo does it again | yes |

## 19. The time grid, and entry note by note (stage 4c.2)

Snapping to the time grid as bach's snaponset and snaptail do it, and what the keys of bach's linear editing do to the chord at the cursor.

| Check | Passed |
| --- | --- |
| A time goes to the nearest line of the grid and never before 0; the selected chords start on a line (their lengths stay), the selected notes end on one (a note is never cut to nothing); what is locked or not selected stays | yes |
| The cursor finds the chord that starts where it stands, and in it the note drawn on its line or space (a C sharp is on C, a D flat on D); a letter means the natural note of that name nearest to the cursor | yes |
| A letter gives the note on the cursor that pitch, or every note of the chord when none is drawn there; plus and minus go a step of the pitch grid and keep the letter: E, E an eighth sharp ... E sharp; D flat, D double flat | yes |
| A digit gives every note of the chord its duration; the control key with plus and minus changes it by 1 or 10 ms, or doubles and halves it, never to nothing; N adds a note on the cursor; backspace takes the chord away, with shift only the note on the cursor; a locked chord stays as it is | yes |
| The View settings of a roll are kept with the preferences: the snap switches, the time grid (following the zoom, or 1000 ms in 10 parts), the time step of entry note by note (100 ms), stems and duration lines; a switch is on or off and nothing else | yes |
| A change of a setting is told to whoever listens (the preferences page, every open roll), once, and only when the value really changes; so a page never holds an older value that it could write back | yes |

## 20. Copy and paste, align, distribute, legato, ripple delete (stage 4d.1)

As bach.roll does them: its copy holds the selected notes per voice; a paste puts them in as new chords and selects them.

| Check | Passed |
| --- | --- |
| A copy holds the selected notes voice by voice: of a chord only its selected notes, the onset of the first chord, and which voice comes first | yes |
| Paste at the mouse: the first copied chord comes at that time and the others keep their distances; the copy's first voice lands in the voice under the mouse and the others below it; what falls below the last voice is left out; the pasted notes are new chords and are what is selected | yes |
| Paste at the original times puts every chord back where it was copied from, in its own voice or from the voice under the mouse down | yes |
| Cut is a copy and a delete; paste in place of the selection deletes it and puts the copy at its first onset, from its first voice down | yes |
| Align: every chord with something selected starts when the first of them starts. Distribute: they start at equal distances between the first and the last, across voices; a chord counts once; what is locked stays | yes |
| Legato: every selected note lasts until the next chord of its own voice begins; the last chord of a voice, a locked note and the unselected notes of a chord stay as they are; a glide keeps its shape | yes |
| Ripple delete: the selection goes, and every chord and marker that began at or after its last onset moves earlier by the distance between its first and its last onset; a single chord leaves everything else where it was | yes |

## 21. Groups; align and merge (stage 4d.2)

bach keeps its groups in the file's header, each as the places of its chords. Maket keeps the group with each chord and writes the list anew.

| Check | Passed |
| --- | --- |
| Groups are written as bach writes them, `[ groups [ [ voice chord ] ... ] ... ]` counted from 1, in the order of the groups and of their chords, and read back the same; after a chord has moved the list names its new place | yes |
| `Temp/Roll editing 4d/roll with groups.txt`: its 21 groups are read, and the roll is written back byte for byte | yes |
| A group is selected as a whole; the group key dissolves the group that all selected chords are in, and otherwise makes a new group of them (two chords or more), which they leave their old groups for; a group left with one chord is none; a copy is in no group | yes |
| Align and merge: the selected chords start when the first of them starts, and those of one voice become one chord with all their notes, from low to high, each with its own length; chords of other voices stay apart; what is locked stays out | yes |
| The keys: group or ungroup on command G (bach's), align and merge on option command Y; the setting that shows groups as beams is on to begin with | yes |

## 22. Slots and engines (stage 4e.1)

A roll file has one slot table for all its voices (bach's rule). Maket gives every voice an engine, kept with the snippet beside the roll, and one slot table per project in which every engine reads its own slots.

| Check | Passed |
| --- | --- |
| The standard table: 30 slots; 1 a text, 2 and 3 curves, 4 a message, 20 to 24 dynamics, lyrics, articulations, notehead and annotation; the keys T M V O P I, W X C B N Y U J K for the lanes 7 to 15, D L R H A; every engine names its own slots; a VSTi/MIDI voice has 21 lanes | yes |
| The table is written as bach's `slotinfo` and read back the same: 30 slots, the curves from 0 to 1 with their points in milliseconds, neutral names (sound, level, lane 7) | yes |
| A slot for the open type takes a free lane (7 to 19, 25 to 30): refused on another number, without a name, of another kind, or twice; it is kept and read back; taken out, the number is a lane again | yes |
| A new snippet: a name and one voice at least are asked; it has the project's table (with the slot added for the open type), its voices with their names and clefs, every voice on the engine of its type, with the MIDI channel ScAst knows that engine by; the names of conTimbre voices join the project's list for the ePlayer | yes |
| The engine of every voice is kept with the snippet, beside its roll: after closing and opening the project the voices are on the engines chosen; the roll file itself stays a plain bach roll, with the engine told by the MIDI channel only | yes |
| A voice or a note that goes to another engine keeps slot 2 (the level) and the slots 20 to 24, and loses its other slots, when that is asked: a voice put on another engine (or left as it is: "Keep them"), a note pasted into a voice of another engine; a silent voice takes nothing away | yes |
| "Engines from the MIDI channels" on the mixed roll of ScAst: 1 conTimbre; 2 VSTi/MIDI; 3 and 5 the synth; 4 silent; 6 the soundfont player; 7 and 8 open. The roll's file stays as it was | yes |
| "Apply the project's slot table" on that roll: first the list of what is kept, brought to 0 to 1, or LOST (its slots 29 and 30, messages where the table has lanes); then every curve of slot 2 is its old value divided by 127, of slot 3 its dB from -20 to +20 brought to 0 to 1; no note is lost | yes |
| Played, a roll sounds the same with its own table and with the project's: the engines get slot 2 from 0 to 127 and slot 3 in dB from whichever range the roll's table gives | yes |
| A voice on VSTi/MIDI or on the open type is kept and shown, and silent when played, in a snippet and on the build surface, until its engine exists; a voice on the soundfont player sounds from stage 4g.2 on | yes |

## 23. Glide points and tails (stage 4e.2)

bach's pitch breakpoints: the points of a note's duration line. The head is the first, the tail the last; a place runs from 0 to 1 along the note, a pitch is counted in cents from the pitch of the note.

| Check | Passed |
| --- | --- |
| A point is added on the line as it is: in the middle of a level line, and at a quarter and three quarters of a glide of 400 cents at 100 and 300; not at the head, at the tail or beyond, and not in a locked note | yes |
| A point added on a curved segment lies on the curve, and both halves get half the slope, as in bach | yes |
| Deleting: a point between head and tail goes; a tail goes back to the pitch of its note; a note whose line is level and without points has no glide left; the delete key takes several points of one note at once and leaves a selected tail selected | yes |
| A point is moved in time by the part of its note that the way stands for, and never past a neighbour; several points of one note go together; its pitch goes onto the pitch grid when there is one | yes |
| A selected tail: moved in time it changes the duration of its note (the points keep their places along it), with the trim key they keep their times; moved in pitch the note glides there. Points and tails can be moved together | yes |
| The slope of a segment: a way up of the hand bends a rising and a falling segment upward, as in bach, within -1 to 1; Esc makes the segments that lead to the selected points straight again, and only those | yes |
| Typed in the inspector: a point's time after the start of its note (kept between its neighbours), its pitch from the note, its slope (kept within -1 to 1); a pitch typed for a tail makes the note glide, 0 takes the glide away | yes |
| Copy Duration Line and Paste Duration Line: the selected notes get the copied points at the same places along their own duration, which stays; a straight line pasted takes a glide away; locked notes keep theirs | yes |
| A selection of points keeps only points that their notes have, and never holds notes and points at once; a line made here is written to a bach roll and read back the same | yes |
| The three gestures on a duration line (add a point, delete a point, bend a segment) have bach's added keys, can be changed under Keys and mouse, and do not clash with the same keys on a notehead (copy, delete, velocity) | yes |

## 24. Slots: what a voice shows, texts and messages (stage 4e.3)

| Check | Passed |
| --- | --- |
| With the project's table a voice shows the slots of its engine under that engine's names (conTimbre 1 to 4, the synth 1 to 6, VSTi/MIDI its CCs and lanes, all of them 20 to 24); a roll that still has its own table shows every slot of that table under its own name | yes |
| The next and the previous slot go through the slots the voice shows, and round at the ends | yes |
| A typed text goes into the slot of the notes given, as one text (bach writes it in quotes), in the order of the slot numbers; a locked note is passed over; an empty text empties the slot; written to a bach roll and read back it is the same | yes |
| A typed message is read as bach's llll (words, numbers, lists in square brackets) and shown again as bach writes it; text that cannot be read is refused with the reason and changes nothing | yes |
| The program names offered in slot 1 of a conTimbre voice are the texts of that slot in the notes of the voice of that name, each once; the texts of a synth voice are not among them | yes |
| Every slot has a key of its own under Keys and mouse: by default T M V O for the slots 1 to 4, P I for 5 and 6, W X C B N Y U J K for the lanes 7 to 15, D L R H A for 20 to 24; a key that is taken is refused. The loop has no key any more (L is the lyrics'): it is set in the ruler and with its button | yes |
| Two settings for the text of slot 1 beside the notes: shown or not (on), and the size of its letters (11 points) | yes |

## 25. Curves: the points of a function slot (stage 4e.4)

| Check | Passed |
| --- | --- |
| A curve's frame comes from the roll's slot table: across in milliseconds from the note's start to its end (or from 0 to 1 in a slot that is "relative"), the slot's range, the heights it snaps to and its colour; the project's table has 23 curve slots, an imported roll keeps its own ranges (-20 to 20 for the gain) | yes |
| A curve is read from the slot and written back as bach keeps it (x, y and slope per point, in the order of x); the height between two points follows bach's slope, before the first point and after the last one it holds; no points empties the slot | yes |
| A click adds a point where it falls, inside the note and the slot's range (S11); the chosen points are deleted together (S5, S14) | yes |
| A dragged point moves across and in height and stops at its neighbours and at the edges of the range; several chosen points move as one and keep their shape (S15) | yes |
| With the key for it the dragged point goes on past its neighbours, and those it passes are deleted (S15) | yes |
| With the key for it every point after the dragged one moves along across, so that a stretch of the curve gets longer or shorter (S15) | yes |
| With the key for it the height snaps to the slot's own values (bach's ysnap) or, when the table names none, to round values of what the voice shows (whole decibels for conTimbre's gain); the point does not move across (S15) | yes |
| The dilation rectangle of a curve's points (as the roll's): the selected points are stretched across and in height away from the edge that stays, and stay inside the note and the range; a drag inside it moves them as a group | yes |
| A dragged segment goes up or down with both its ends, as far as the range lets it (S16); with the key for it the drag bends the segment: up bends it upward (S17) | yes |
| A double click puts a point midway between its neighbours, across and in height; with one key at the height of the point before it, with another at that of the point after it (S18) | yes |
| Every curve is kept from 0 to 1 and shown in the real values of the voice's engine: -20 to +20 dB for conTimbre's gain (0.5 is 0 dB), 0 to 127 for conTimbre's dynamic and for every curve of a VSTi/MIDI voice, 0 to 1 elsewhere; a roll with its own table shows that table's range | yes |
| "Slice Note" cuts the curves with the note: each half gets a point at the cut, at the height the curve has there; a half the curve does not reach holds that height; a text is in both halves; the file written from it reads back the same | yes |
| The mouse gestures of a curve stand under Keys and mouse with bach's keys as defaults (nine of bach's, and the dilation rectangle); two gestures on the same thing cannot get the same keys | yes |
| Three settings for the curves behind the notes: shown or not (on), the slots whose curves are drawn (2 and 3) and how strongly (55 %) | yes |

## 26. Copying and pasting slots (stage 4e.5)

| Check | Passed |
| --- | --- |
| The content of one slot is copied and given to every selected note that is not locked (S6, S8); the copy of an empty slot empties the slot | yes |
| A copied curve goes into the slot it came from or into another curve slot (P9): its times stay in milliseconds, its heights keep their place in the range, whatever the range of the slot it lands in; a slot of another kind refuses it | yes |
| Selected points of a curve are copied alone (S6) and pasted at a place in a curve (S8): what stood between the first and the last of them is deleted, or kept with the key for it; points that would land after the note's end are left out | yes |
| All slots of a note are copied together (S7, K36, P6); pasted, every slot that held something replaces the note's, an empty one leaves the note's alone; a note of another engine gets the dynamic and the general slots only (rule 4); a slot that is of another kind in the roll it lands in is left out | yes |
| Cutting a slot empties it, unless the note is locked; "copy all slots" and "paste and keep the points between" have keys of their own under Keys and mouse, as has the dilation rectangle of a curve's points | yes |

## 27. Dynamics, lyrics and annotation (stage 4e.6)

| Check | Passed |
| --- | --- |
| Typed dynamics are read as bach reads them: marks, with a hairpin from each to the next (<, <<, >, >>, _<_, _>_, _, or = for none), a place before a mark (0.3, or @2 for a glide point), words beside the signs (sub. p), and | for the end of a hairpin without a mark | yes |
| Dynamics are kept in the slot as bach saves them (a list per mark: its place, its words, its hairpin) and read from bach's lists or from plain words; dynamics, lyrics and an annotation written to a roll file read back the same | yes |
| A step louder or softer moves every sign from pppp to ffff one place along p, mp, mf, f (K48, K49); o, the sforzati, fp and words stay as they are | yes |
| The marks stand along the note that bears them: the first at its start, the last at its end, the others evenly between; or at the place written before the mark, or at a glide point | yes |
| A chord's dynamics, lyrics and annotation live in slots 20, 21 and 24 of one of its notes (the one that holds them already, else its first); an empty text takes them away; a locked chord refuses; a roll may name other slots for them, and one without such slots says so | yes |
| The second half of a sliced note does not say the dynamics, the lyrics and the annotation again (its sound it keeps); typing dynamics and typing lyrics have bach's keys under Keys and mouse; three settings show or hide them | yes |

## 28. Dynamics to velocities and to the level curve (stage 4e.7)

| Check | Passed |
| --- | --- |
| The velocity of each mark is Joost's table of 8 Dec: pppp 10, ppp 24, pp 36, p 50, mp 63, mf 77, f 88, ff 96, fff 105, ffff 116; fffff has the room above it (127), ppppp 4, o is nothing, and the accents begin as ff | yes |
| Each mark can get another velocity (1 to 127); only what differs from the table is kept, in project.json, and "Standard values" takes it out again | yes |
| A mark holds: every chord after it gets its velocity until the next mark; a chord before the first mark of its voice keeps the velocity it had | yes |
| Between a mark with a hairpin and the next mark the chords get the velocities in between, by their onsets, on a straight line | yes |
| << and >> are bent, slow first (bach's slope 0.6); a hairpin with no mark after it changes nothing, and one typed without a mark begins at the level in force | yes |
| A note with several marks gets the velocity of its first one (the change inside the note is for the level curve); o is velocity 1 | yes |
| sfz, sf and fz are an accent on their chord only, at ff's velocity (their own place in the table); fp is f on the chord and p after it | yes |
| Words in letters change nothing by themselves (cresc. with a dashed line is no hairpin); a sign beside a word counts as the sign | yes |
| With chords selected only they change, in the middle of a hairpin too; a locked note is left alone; a voice without dynamics is not touched | yes |
| Dynamics to the level curve: every note from the first mark on gets a curve in slot 2 that follows the marks and hairpins in time; a held level is a level line; the curve the note had there is replaced, and its velocity stays | yes |
| Inside a long note the curve follows what is typed on it: a hairpin as a line, << and >> as one bent piece, a new mark without a hairpin (p = f) as a step; o is 0 | yes |
| A bent hairpin that runs over several notes is followed in each of them in small straight steps along the bend | yes |
| An accent and the loud beginning of an fp stand at their moment and fall to the level in force in 150 ms (half the rest of a shorter note) | yes |
| A roll whose slot 2 is no curve along the note says so and stays as it is; the two commands stand under Keys and mouse without a key of their own | yes |

## 29. A roll that leaves Maket: the numbers its curves are written in (stage 4e.8)

| Check | Passed |
| --- | --- |
| The curve slots that notes hold something in are found with their range and their number of notes; "As Maket keeps them" writes the roll as it is | yes |
| "For ScAst": slot 2 is written from 0 to 127 and slot 3 from -20 to +20 dB, times and bends as they were; the file's slot table names those ranges; the other slots and the roll in Maket stay as they are | yes |
| Such a file read back into Maket plays as the roll it was made from: the conTimbre dynamic and the gain come out the same | yes |
| Own ranges: any bottom and top per curve slot, typed as two numbers; what is typed wrongly is refused with a reason; a slot that is no curve is left alone. The MIDI channel of every voice can be typed for one export (4e.9); it is not kept | yes |
| The choice made at the last export is kept with the project (project.json) and offered again at the next | yes |

## 30. A roll that comes in: the choices of the import window (stage 4e.9)

| Check | Passed |
| --- | --- |
| The choices are a plan that can be written down and read back; moves are typed as "6 to 3, 7 to 5" and refused with a reason when a slot is moved twice, two slots go to one number, or a number is not a slot; two slots may change places | yes |
| Before anything is done the window can show, voice by voice, what each choice gives: Maket's guess, the MIDI channels (ScAst's code), all voices on one engine, a single voice on another; and which conTimbre voice the orchestra does not have, with the voice it becomes | yes |
| A curve whose range the file does not name is offered a range by what its numbers look like; what the project's table has no place for is listed as lost before anything is done, and a move to a slot that fits takes it off the list | yes |
| Applying the choices: the engines are named, a conTimbre voice gets the orchestra's name, slots are moved, and with the project's table every curve is brought to 0 to 1 by the range the file names or the one given; with the roll's own table the notes stay as the file has them | yes |
| A roll imported with choices is kept in the project as they make it, with the engines of its voices; one imported without is kept as before this stage | yes |
| "Update from its file" brings a changed file in by the choices the snippet came in with; named choices are kept as presets with the project, and the last choices are offered again | yes |

## 31. Voices: insert, delete, move, ensembles, clefs, names, spacing (stage 4f.1)

| Check | Passed |
| --- | --- |
| A voice is inserted before or after another, empty, with that one's clef and engine and a name of its own; a voice is deleted with its notes; the header's lists of clefs, names and channels follow; a locked voice and the last voice of a roll stay | yes |
| Move Voice Up and Down change the order of the voices, with their notes and engines; the top voice cannot go up, the bottom one not down | yes |
| Voices are joined to an ensemble on one set of staves (the header's numparts) and parted again; the parts take the clef of the first; an ensemble moves and is deleted as one, and a new voice comes beside it, not between its parts | yes |
| A voice gets any of bach's 23 clefs; Auto works one out from its notes (G, F, or both when they go far both ways); a voice is renamed, an empty name refused | yes |
| The space before a voice moves it and all voices under it; the space after it moves the voices under it only; a space never goes under 0; written to a bach roll file and read back, names, clefs, ensembles and spaces are as they were | yes |

## 32. Markers; and an ensemble of the selected voices (stage 4f.2)

| Check | Passed |
| --- | --- |
| A marker is added at a time under a name of its own ("marker N"), deleted, renamed, moved, and duplicated under a new unique name; the markers stay in the order of time and the notes are not touched | yes |
| A marker can be a bar line, a division or a subdivision, or plain again; with its key a dragged marker lands on the nearest onset or tail; markers written to a bach roll file come back as they were | yes |
| Dragged with the key for it, a marker takes every chord and marker from its place on along, earlier or later; a locked chord stays where it is | yes |
| Dragged with the key for stretching, a marker stretches or squeezes what lies between it and the marker before it (or the start): onsets and durations by one factor; what comes after goes along | yes |
| The selected voices are joined to one ensemble when they stand next to each other (an ensemble among them joins whole); voices with another between them are refused with a reason; a selection can hold several voices | yes |
| Stage 4f.3: a marker can be a time signature (3 4, 7/8, 2+3 8) or a tempo (60 for a quarter note, 1/8 72), with its value typed; what is typed wrongly is refused with a reason; written to a bach roll file and read back the role and its value are as they were | yes |
| Markers can be selected, by themselves; a selected marker that is gone drops out of the selection | yes |

## 33. The soundfont engine, and a sound that lasts (stage 4g.2)

A voice on the soundfont engine plays presets of SoundFont 2 files (.sf2) inside Maket, with TinySoundFont. Every sounding note has a small player of its own, all of them sharing the samples of the file, so each note has its exact pitch, its glide, its level curve and its filter. The checks play the repository's test soundfont, GeneralUser GS, into memory and measure the result.

| Check | Result |
|---|---|
| A sound named in slot 1 lasts, as a program does on the ePlayer: on a synth voice the notes after a "saw" are saws too, until a note names another sound; before any is named a note is a sine. It goes by time, counts what came before the place play starts from, and leaves the roll as it is | yes |
| A soundfont voice's note carries the soundfont and preset of slot 1, which last from note to note as well; slot 2 is its level, slot 3 the voice's volume in dB (it stays where the last curve ended), slots 4 to 6 the filter. The notes of synth and soundfont voices come in one list, by time | yes |
| On the build surface a snippet's sound stays inside it: a later snippet that names none starts as a sine, or with the soundfont's first preset, whatever sounded before it; and a synth voice's waveshape curve is not taken for a gain there | yes |
| A soundfont is read with its presets by name (GeneralUser GS: 287). Slot 1 finds file and preset whatever the capitals; a preset alone is looked for in every file; a preset that is not found gives the file's first; a file that is no soundfont is refused in words | yes |
| Reading GeneralUser GS (32 MB) from the disk and making it ready took 17.7816 ms | (measured) |
| A project has a folder Soundfonts; a .sf2 file that is brought in is copied there under its own name, and the project's soundfonts are read from it when the project opens. Their level is a preference (-12 dB) | yes |
| Every note sounds at its exact pitch: middle C, a quarter tone above it and a sixth tone under the D are each within a few cents of where they belong (the soundfont's own tuning allowed for), on the standard pitch of the project | yes |
| A glide is followed: a note that rises two semitones is at a fifth of the way, halfway and nearly there when it should be | yes |
| Loudness: the level curve of slot 2 scales the note along its length (half is half), slot 3 is the voice's volume in dB, the velocity is given to the soundfont, and the preference sets the level of all soundfonts | yes |
| The filter of slots 4 to 6 works on a soundfont's note as on the synth's: low pass takes the high overtones away, high pass the low ones, on both sides of the stereo sound | yes |
| A note begins at its own moment whatever the audio block's length; after its end the soundfont's own release sounds and the note is gone; Stop silences all within a few hundredths of a second without a click; eighty notes in quick succession do not break anything | yes |
| One second of 32 organ notes sounding together took 4.7 ms to make (0.5 % of the time it lasts) | (measured) |
| The notes of soundfont voices travel with the synth's and are passed on to the soundfont player: both sound in the same output, on the same clock, and Stop ends both | yes |

## 34. The closing of step 4: a passage written from scratch (stage 4h)

Step 4's closing test is a passage written from scratch, reopened and exported to bach. Joost does it by hand in the app. Here the same walk is made through the code under the gestures: each step calls the function the mouse or the key calls. The passage has a cello on conTimbre, a voice on Maket's synth and an organ from a soundfont. The project is left in `Temp/written by Maket/Closing project by Maket`.

| Check | Result |
|---|---|
| A new project with a soundfont in its folder Soundfonts, and a new snippet of three empty voices: a cello on conTimbre, one on the synth, an organ on the soundfont engine | yes |
| Notes are written as the gestures write them: added one by one in eighth tones, dragged in time and pitch, made louder, copied and pasted, joined end to start, grouped, bent by the tail with a point half-way, moved a fifth up together, and stacked into chords (20 notes) | yes |
| Slots are filled as the slot windows fill them: a technique and typed dynamics on the cello (turned into velocities: p 50, then 71 on the way, f 88), a level and a gain curve, the synth's sound, filter and waveshape curve, the soundfont's preset for a whole chord at once, the voice's volume, an annotation | yes |
| A voice is inserted, named, given a clef and joined into an ensemble with the one above; markers are added, one named, two given a role (a time signature of 3/4 and a tempo of 60) | yes |
| The passage is kept in the project and, with the project opened anew, read back exactly as it was written: every note, glide, slot, group, voice, ensemble, marker and engine, and the project's soundfont with it | yes |
| Exported for ScAst (`Temp/written by Maket/Closing passage by Maket (for ScAst).txt`: the level written from 0 to 127) and read back from that file into a second project: the same notes and glides, the curves from 0 to 1 again, every voice on its engine by its MIDI channel, sounds, annotation, group and markers as they were | yes |
| Played: the cello's nine notes go to the ePlayer with their techniques, dynamics and gain; the synth's five are saws from the first on, one filtered, one changing shape; the organ's seven play the pipe organ (named on the first chord and, for the lower staff, on its own note), the second chord fading by the voice's volume. Maket's own sound of it is there where the notes are and gone after the end | yes |

## 35. The project's instruments (stages 7a, 7b and 7e)

A project has one list of instruments: what its voices play on. An instrument on conTimbre has the number of its voice in the ePlayer; one on the synth or on a soundfont can have a level of its own. A voice finds its instrument by its name, and the list makes itself from the rolls. From stage 7b on a voice can be pointed at another instrument, a renamed voice keeps its instrument, and an instrument that Maket made and that nothing uses any more goes by itself. From stage 7e on the project keeps the address of its ePlayer, and a conTimbre instrument can have its notes addressed by pitch in place of by number.

| Check | Result |
|---|---|
| The list makes itself: a voice on conTimbre gets the ePlayer's voice of its place, a voice on the synth or on a soundfont an instrument of its engine; a second snippet shares the instruments it names, and each instrument tells how many snippets use it. A voice that goes from conTimbre to the synth leaves no line behind on conTimbre (stage 7b) | yes |
| An instrument is added, renamed, taken away and given another voice of the ePlayer by hand; a number that is taken is refused and the others keep theirs. A level is set for an instrument on the synth or on a soundfont, between -60 and +12 dB. All of it is kept with the project | yes |
| Played: a conTimbre voice goes to the ePlayer's voice of its instrument; the notes of a synth voice and of a soundfont voice carry their instrument's level (-24 dB is half of -18 dB), and without one the level of the preferences counts | yes |
| A voice renamed in a snippet still plays on its instrument when another voice of the project shares it: no instrument is made for the new name, the choice is kept with the snippet (bach's file holds only the voice's name), and the notes go to the same voice of the ePlayer. Undo puts it back | yes |
| A voice with an instrument of its own that Maket made: renamed, the instrument takes the new name and keeps its number on the ePlayer (not the end of the list); undo gives the old name the same number. Renamed to the name of an instrument that is there, the voice plays on that one. An instrument set by hand stays as it is, and the renamed voice keeps playing on it | yes |
| A voice is pointed at another instrument of the project: on the same engine two voices of one snippet and a voice of another share the violin and its voice of the ePlayer; on another engine the voice goes to the synth with the instrument "pad", whose level its notes carry, and two snippets share it. No instrument is made for the voices' own names meanwhile | yes |
| An instrument renamed in the list: the voices that play on it play on it still, in every snippet, under their own names; its number stays, no roll file is written again, and it is kept with the project. The rolls an edit page keeps for undo are told too, each once | yes |
| An instrument that Maket made goes when its last voice leaves it (another engine, another name, its snippet deleted), and nothing is left marked "no snippet"; the voice that comes back finds the same number on the ePlayer, unless that was given to another instrument meanwhile. An instrument that was added by hand, or given a number or a level by hand, stays until it is taken away | yes |
| A project from before stage 7b: the instruments its snippets use are looked after from now on (they follow their voices and keep their numbers); what stood in its list unused stays until it is taken away by hand. While the notes of a snippet cannot be read, no instrument is taken away at all | yes |
| The programs offered in slot 1 of a conTimbre voice are those seen on its instrument, whatever the voices that play on it are called | yes |
| The address of the conTimbre ePlayer is the project's own: a host and a port, kept in the project's file and read again, so that a project carries it to another Mac. A new project has none until it is given one (the library gives it the Mac's preference when it opens it); an empty host, a host with a space and a port outside 1 to 65535 are refused | yes |
| A conTimbre instrument can be set to "by pitch": kept with the project, told with the list, carried along when the instrument is renamed and gone when it is taken away. An instrument on another engine, or one that is not there, is refused. By number stays the standard | yes |
| A roll with a flute by number and a cello by pitch: the flute's notes go out as `ctnote` on voice 1 with numbers of their own, the cello's as `noteon voice2 <pitch> <velocity>` and `noteoff voice2 <pitch>`, on the voice of the ePlayer it had; the cello's notes take no numbers. When playing stops, the sounding notes are ended each in its own way. A voice of another name that plays on the cello goes by pitch too | yes |
| The same note with a program, a level curve, a gain and a glide on two voices, the second by pitch: the first sends `ctnote`, `ctdynamic` (target from 0 to 1), `ctglissando`, `ctnoteoff`; the second `noteon`, `dynamic` (target from 0 to 127, as ScAst sends it), `glissando`, `noteoff`, all with `voice2` and the pitch. `program` and `gain` go to the voice's name either way | yes |

## 36. The closing of step 7: ScAst's mixed roll on its instruments (stage 7g)

The plan's closing test of step 7: "`mixed roll example 01h` plays with conTimbre and synth, audio alongside; solo and mute act in the ePlayer". Joost does it by ear with the ePlayer; here the same walk goes through the code under the app, and a project is left to open: `Temp/written by Maket/Closing project of step 7 by Maket`.

| Check | Result |
|---|---|
| (L1a, L1b and L2a came in on the ePlayer's voices 1, 2 and 3) | |
| ScAst's mixed roll (18 voices) comes into a new project with the engines its MIDI channels stand for: three voices on conTimbre, four on the synth, two on a soundfont, the others silent for now (VSTi/MIDI, open, ScAst's sample voices). The three conTimbre voices each get a number on the ePlayer, the voices on Maket's own sound an instrument each, and no instrument is left unused | yes |
| (6 notes to the ePlayer, 7 on the synth, 1 on a soundfont) | |
| (the notes of each voice: sample1 2, sample2 1, synth1a 2, synth1b 2, iac1 3, iac2 2, sample3 1, iac3 1, iac4 1, synth2 2, synth3 1, L1a 2, L1b 2, Custom1a 1, Custom1b 0, L2a 2, Custom2 0, Custom3 0) | |
| It plays: every note of the three conTimbre voices goes to the ePlayer by number, on its voice's number, with its programs; every note of the synth's and the soundfont's voices sounds inside Maket; the silent voices send and sound nothing | yes |
| What step 7 added, on this roll: the conTimbre instruments are numbered 1, 2 and 3 by hand and the notes follow; an instrument on the synth gets a level and its notes carry it; a voice is pointed at another voice's instrument and renamed, and both play on the one voice of the ePlayer; an instrument is set to by pitch and its notes go out as `noteon voice3`; a synth voice is given the bell. All of it is kept with the project and plays the same after it is read again | yes |
| Solo and mute act in the ePlayer: a muted conTimbre voice sends nothing while the others play on; a solo conTimbre voice is the only one that is sent, and Maket's own sound is silent; a solo synth voice leaves the ePlayer silent; two solos, one on each side, play together | yes |
| Audio alongside: a sound is brought into the project and stands on a track of the build surface beside the roll's block, which begins one second in; the surface is kept and read again, and the roll's notes (to the ePlayer and inside Maket) are all one second later, in step with the sound's clock | yes |

## 37. MIDI ports: an instrument on VSTi/MIDI plays (stage 8d)

From this stage a voice on the engine VSTi/MIDI plays when its instrument has a MIDI port and a channel. Its notes go out as note-on and note-off on the nearest key (the exact pitch, from stage 8b.1 on, is section 39), the curve of slot 2 as controller 1 and that of slot 3 as controller 11. The checks read the messages a roll makes, their order and their times, and hand them to the send thread with a stand-in for the ports; the ports themselves exist only in the app and are tried by hand.

| Check | Result |
|---|---|
| An instrument on VSTi/MIDI gets a port and a channel (1 to 16); one on the synth or on conTimbre does not. They are kept in the project's file, go with the instrument when it is renamed, and can be taken away again. Maket's own ports are "Maket 1" to "Maket 4" | yes |
| A roll with two voices on VSTi/MIDI, one on the synth and one on conTimbre: only the two send MIDI, each to its port on its channel, a note-on at a note's start with its velocity and a note-off at its end. The key is the nearest one; a pitch exactly between two keys goes to the upper. Where a note ends as the next begins, the note-off leaves first | yes |
| The curve of slot 2 goes out as controller 1 and that of slot 3 as controller 11, from 0 to 127, read every 10 ms and sent only when the value changes: a rise over one second gives each value once, a level stretch gives nothing. The first value leaves before its note-on; a note without a curve sends no controller, so it stays where the last curve left it. Read every 100 ms the same rise is 11 values and the last | yes |
| In one roll the same curve in slot 3 is a gain from 0 to +20 dB on the conTimbre voice and controller 11 from 64 to 127 on the VSTi/MIDI voice: each engine reads the slot its own way | yes |
| A key sounds once on a channel: a second note on a key that still sounds ends the first at that moment (note-off, then note-on) and is ended by its own note-off; no note-off of the first comes later to cut it short. The same key on another channel is left alone | yes |
| A pass from 250 ms to 750 ms through a note of one second: the note is struck at 250 ms, with its curve at the value it has there (32 of 127) sent first, and ended at 750 ms with the curve at 95. A stop at 400 ms ends the key that is down; a stop between two notes ends none. "All notes off" goes once to every port and channel in use | yes |
| An instrument without a port is silent and is named, so that the page can say which ("keys"); the other voices of the roll play as before: the conTimbre voice sends its commands, the synth's note sounds, the voice with a port sends its MIDI | yes |
| On the build surface two blocks of the snippet send their MIDI at the blocks' times; a block that uses half of the snippet ends its notes where it ends. The surface's roll has one voice for every port and channel in use | yes |
| The send thread hands each message to its port at its time, those of one moment in the order they were given, and counts what a closed port refuses; Stop takes back one play's waiting messages and leaves another's. A play through the transport, stopped while two long notes sound: the two note-ons left, the two note-offs that waited a minute ahead are taken back, and each key is ended at once, with "all notes off" after | yes |

## 38. Plugins inside Maket: the project, the rack, the transport and the guard (stage 8a)

An instrument on VSTi/MIDI can play through a plugin that runs inside Maket, in place of a MIDI port. A real plugin exists only in the app and is tried by hand. These checks cover what lies around it: which instrument has which plugin and where its settings are kept; the rack, which gives a plugin its MIDI at the right sample and mixes its sound at the instrument's level; the transport's way to the rack; and the notes Maket leaves on disk so that a plugin that brings it down is known at the next start. A made-up instrument stands in for the plugin.

| Check | Result |
|---|---|
| An instrument on VSTi/MIDI has a plugin or a port, the one in place of the other. The plugin (its name, its kind and what is needed to find it again) is kept in the project's file; its own settings are a file per instrument in the project's folder Plugins, which follows the instrument's name and goes when the plugin or the instrument goes. An instrument with a plugin can have a level; one on a port cannot | yes |
| An instrument with a plugin sends on the channel it is given (1 to 16), as one on a port does. A second instrument can play through the first one's plugin on a channel of its own: the notes of both then reach the one plugin, each on its channel. The sharing is kept in the project's file and follows the owner's new name; when the owner's plugin goes, the instrument that played through it has none. The level stays the plugin's, set with its owner | yes |
| The rack gives each instrument the MIDI of a block at its sample: a note due 2.5 ms into a block of 10 ms at 48 kHz lands on sample 120, one due at the block's edge on the next block's first sample, two of one moment in the order they were given. The sound of every instrument is added to the output at its level (-6 dB is half). A message for an instrument the rack does not hold is counted and dropped. A stop's message goes ahead of what waits; a block larger than the instruments were prepared for reaches them in parts. A new rate of the audio output is told to every instrument | yes |
| A message for now (a Stop) and a message whose time has passed land on the next block's first sample whatever the clock reads: 10 minutes, 17 hours, 30 hours or 40 days after the computer started. (Until 14 Dec 2026 such a message landed on the block's last sample for half of every 25 hours.) | yes |
| A roll with one instrument on a plugin and one on a port: the transport hands the plugin's notes to the rack and the port's to the send thread. The plugin's note-on is heard exactly the "Synth timing" delay (here 91 ms) after the moment the roll's start is due at the ePlayer, as a note of the synth is; Stop takes back what waited for both and gives the plugin "all notes off" in its next block | yes |
| The notes on disk: an ordinary run leaves none. A run that ends while a plugin is being loaded is found at the next start, which names the project, the instrument and the plugin and switches that one instrument's plugin off until the user asks for it again. A run that ends with a plugin's window open names that plugin and switches nothing off | yes |

## 39. Exact pitch through a plugin or a port (stages 8b.1 and 8b.2)

An instrument on VSTi/MIDI has a way of getting its exact pitch (Joost, 14 Dec 2026): the nearest key without any bend; one channel, with a bend before each note and a glide as a moving bend; a row of fixed channels, each with its own deviation; the bend written by hand in a lane; or (stage 8b.2) a row of channels in which every note finds a channel with its deviation, also by the rules of MPE. The checks read the keys, channels and bends a roll makes, their order and their times, and the reason a note carries when it cannot be played as written. How an instrument answers a bend is tried by hand.

| Check | Result |
|---|---|
| An instrument on VSTi/MIDI keeps its way of getting the exact pitch in the project's file: the way, the bend range, the fixed channels' deviations, the lane. Without one it plays the nearest key, as before this stage. A bend's lead is 10 ms on a port and none in a plugin until one is set by hand. Fixed channels make a row from the instrument's channel on: a row that would run past channel 16 is refused, and so is a deviation beyond the bend range when Maket is to send it. Two instruments on one port whose rows run into each other are both told which the other is, and nothing is moved; the first free row of four beside channels 2 to 5 begins at 6. Deviations are written as "0 25 50 75"; two channels divide the semitone as 0 50. A row of channels for the deviations (stage 8b.2) has 2 to 16 channels, with or without the rules of MPE, and is kept the same way | yes |
| One channel: every note is on the key nearest to its pitch and a bend for what is left goes just before it; a bend that the channel has already is not sent again. C, C a quarter tone higher twice, C an eighth tone higher, on a range of 2 semitones: no bend, a bend of 2048 down on the key C sharp once, 1024 up on C. A pass begins with the standard message that sets the bend range (unless that is switched off). On a range of 12 semitones the same bends are a sixth as large. With a lead of 10 ms each bend leaves 10 ms before its note, the very first at the start of the pass. An instrument on the nearest key sends no bend at all, as before | yes |
| A glide on one channel is a bend that moves, read every 5 ms along the note: C gliding a quarter tone up over one second begins without bend and ends at 2048, each value once, the last at the note's end. A pass from the middle strikes the note with the bend it has there. A glide that does not fit the bend range from its own key is played on a key between its start and its end (Joost, 14 Dec 2026): C to E on a range of 2 semitones is the key D, bent from all the way down to all the way up; C to E flat is the key C sharp, the nearest to C that reaches both ends. A glide wider than twice the range (C to F) keeps its key, stops at the range, and the note carries the reason. On a range of 12 semitones the same glide fits from C | yes |
| On one channel the bend is the channel's: notes that sound together share it. A tempered chord needs none and is left alone. A quarter tone that enters while a tempered note is held bends that note with it: the held note carries the reason, the new one is right. Two notes that only touch are both right. Two with different deviations that begin together both carry it, and so do a gliding note and whatever sounds with it. The same reasons are found on the roll as it is edited, by the instrument's name, for the marks on the page; an instrument on the nearest key has none | yes |
| Fixed channels, here channels 3 and 4 with the deviations 0 and 50 cents: a tempered note goes to channel 3, a quarter tone to channel 4 on the key below it, and its controller curve goes with it on channel 4. No note brings a bend: a pass begins with each channel's bend range and bend (none on 3, 2048 on 4), or with nothing at all when the channels are tuned inside the instrument. An eighth tone has no channel here: it plays on the nearest and carries the reason; with four channels (0 25 50 75) it has its own. A glide is not played and says so. When an instrument's way is changed, "no bend" can be sent to every channel of its row | yes |
| The bend by hand: the instrument plays the nearest key and sends what is written in its lane (here slot 30) as the bend. The lane's middle is no bend, its top and bottom the bend range: one point a quarter of the way up is 50 cents up on a range of 2 semitones and goes before the note; a note with nothing in the lane sets the bend back to none; a curve from the middle to the bottom is a bend that moves from none to all the way down along the note. Another lane can be named; the lane is read the same on any bend range. By hand nothing is marked, also where notes with different bends sound together | yes |
| A row of channels (stage 8b.2), here channels 3 and 4: a note goes to a channel that is bent so that a key there gives its pitch; if there is none, to a silent channel, which is bent first, the one that has been silent longest. A line of C and C a quarter tone higher settles on the two channels after one bend each; a channel bent for one quarter tone serves every quarter tone, on whatever key. A third deviation while both channels sound plays on the nearer one as it is bent, without a bend of its own, and carries the reason. A gliding note has a channel to itself until it ends: a note with no deviation joins the other channel, and after the glide its channel serves the deviation it was left with, without a new bend. A glide that finds no silent channel is played without its glide and says so. Voices of one instrument share its row, also on the roll as it is edited | yes |
| By the rules of MPE (stage 8b.2), here a row of four from channel 1: channel 1 carries no notes, and every note is alone on one of channels 2 to 4, the one that has been silent longest, so a line goes round them. A chord of three has a channel for each note, also where they have the same deviation; a fourth note at once shares a channel and carries the reason. A pass begins with channel 1 saying that three channels for notes follow, then the bend range of 48 semitones on each of them (both unless switched off). On that range a glide of two octaves fits from its own key. A note's controller curve goes on its own channel | yes |
| Through the transport, with the project's instruments: the violin on one channel and the viola on four fixed channels, both on "Maket 1". A pass begins with the bend range of all five channels and the four fixed bends, then the violin's bend, then the notes; every round of a loop begins with them again | yes |
| A project is left to open, `Temp/written by Maket/Exact pitch by Maket`: one roll with a voice for each way. To the port "Maket 1": one channel on channel 1, fixed channels 0 and 50 on 2 and 3, by hand from slot 30 on 4, the nearest key on 5, a row of two on 6 and 7. To "Maket 2": MPE, a row of five from channel 1. Opened again, seven of its notes carry a reason for their pitch: the eighth tone and the glide on the fixed channels, the glide of a fourth and the held note on one channel, two notes that find no channel in the row of two, and the fifth note at once by MPE. For stage 8c.1 the instrument "MPE" sends slot 3 to the channel's pressure and lane 25 to controller 74, and the lowest note of its first chord has a curve in each. For stage 8c.2 the instrument "keyswitches" (channel 8 of "Maket 1") has the names arco, pizz and trem, and its voice says them in slot 1; the last note says a name that is not in the list and carries an eighth reason | yes |

## 40. The routing table of the curves (stage 8c.1)

Every curve slot of an instrument on VSTi/MIDI goes somewhere while a note sounds: to nothing, to a controller, or to the channel's pressure, its bottom and top becoming a "from" and a "to". As a rule slot 2 goes to controller 1 and slot 3 to controller 11 (Joost, 6 Dec 2026), and a lane to nothing. A note without a curve in a slot sends nothing for it.

| Check | Result |
|---|---|
| As a rule slot 2 goes to controller 1 and slot 3 to controller 11, and a lane to nothing. With routes laid over the rule: slot 2 to controller 2 between 40 and 100 (its top is sent as 100), slot 3 to the channel's pressure (a rising curve is rising pressure, each value once), lane 25 to controller 74 from 127 to 0 (the same curve upside down). A slot that goes to nothing is not sent. A note without a curve sends nothing for that slot. The lane of the bend by hand is the bend, whatever its route says. By MPE a note's pressure goes on its own channel. Controllers 6, 38, 96 to 101 and 120 to 127 are not for curves | yes |
| Stage 8c.3: a curve can go to a dial of the plugin itself, by the plugin's own name for that dial. It is read on the same grid as a controller and is a part of the dial's travel: a rising curve in slot 3, from 20 to 60 per cent, turns the dial from 0.2 to 0.6, each value once; one point sets a dial once; nothing is sent after the note. On a MIDI port such a route sends nothing: only a plugin has dials. The rack sets a dial before the block in which its moment lies and passes the block's notes on as before; a stop takes back the settings that still wait | yes |
| The project keeps, per instrument on VSTi/MIDI, the slots that do not follow the rule: here slot 3 to the channel's pressure and lane 25 to controller 74 between 20 and 110. A slot set to what the rule says anyway is not kept. Refused: a slot that holds no curve (1, 20), a controller that is not for curves or does not exist, a "to" beyond 127. The routes are back after the project is opened again, and a lane set back to nothing is forgotten. A dial of the plugin (stage 8c.3) is refused for an instrument on a port, taken for one with a plugin, with its from and to in per cent, and kept the same way | yes |

## 41. What slot 1 sends (stage 8c.2)

On an instrument on VSTi/MIDI, slot 1 of a note holds a name, and the instrument's list says what that name sends just before the note (Joost, 14 Dec 2026): a keyswitch by its MIDI note number, a program change, a bank, a controller set once; or slot 1 holds those commands themselves. It lasts until a later note says something else.

| Check | Result |
|---|---|
| What slot 1 can send is written as key 24 (a keyswitch, by its MIDI note number; a velocity may follow, 100 otherwise), program 12, bank 0 3 program 12, cc 32 5, several with commas between; every number goes out as it is written. A key by a note name, a number above 127, a controller without its value and the channel's own commands (120 to 127) are refused, with the reason. The words of slot 1 are looked up in the instrument's list, capitals not counting; words that are commands themselves are sent as they are; anything else is not known | yes |
| What a note's slot 1 says is sent 10 ms before the note (the lead is the instrument's), a keyswitch pressed then and let go half-way. A note without slot 1 sends nothing: the last name lasts. The same name again sends nothing. A bank goes before its program change; several commands of one name go together. A name that is not in the list sends nothing and the note carries the reason. A pass from the middle first sends what holds at its place. With no lead the keyswitch is pressed and let go at the note's own moment, before the note is struck | yes |
| Where an instrument has a row of channels, what slot 1 sends goes to every channel of the row (here channels 3 and 4); by the rules of MPE only to the row's first channel, which is there for what concerns all notes. The voices of one instrument share what slot 1 said: a name on one voice holds for the notes of another | yes |
| The project keeps, per instrument on VSTi/MIDI, the list of names with what each sends, in the order they were added, and how far ahead of the note it goes (10 ms until it is changed). A name given again, capitals not counting, gets the new commands. Refused: commands that are not understood, a name that is itself a command, an empty name. A list can be taken over from another instrument; after that the two are changed apart. The list is back after the project is opened again; a name can be taken away | yes |

## 42. The closing of step 8: a plugin plays quarter tones and a glide with two controller curves (stage 8e)

The plan's closing test of step 8. Joost does it by ear with one of his plugins; here the same walk goes through the code under the app, with a made-up plugin that writes down what it is given, block by block, and a project is left to open: `Temp/written by Maket/Closing project of step 8 by Maket`.

| Check | Result |
|---|---|
| A project is left to open, `Temp/written by Maket/Closing project of step 8 by Maket`: the instrument "solo" on one channel with a bend before each note, with the names arco and sul tasto for slot 1, and the instrument "chord" with a row of four channels, both on the port "Maket 1" until they are given a plugin. Its roll has a scale in quarter tones, a glide with a curve in slot 2 and one in slot 3, and a chord of three deviations. Opened again, everything is there and no note carries a mark. An instrument that loses its port keeps the channel it was given | yes |
| The scale in quarter tones reaches the plugin as eight notes at their moments (sample for sample: a note every 500 ms, the first one the "Synth timing" delay after the roll's start is due), each on its nearest key with the bend for the rest just before it in the same block: no bend, a quarter tone down from the key above, and so on. Before the first note the plugin gets the bend range and the keyswitch of "arco" | yes |
| The glide reaches the plugin as one note of three seconds on the key D, with a bend that rises from none to three quarter tones, each value once, while controller 1 rises from 0 to 127 (the curve of slot 2) and controller 11 swells from 25 to 127 and falls back to 38 (the curve of slot 3): three things move at once while the note sounds, and nothing of them before or after it. Slot 1's "sul tasto" is pressed 10 ms before the note, with its controller | yes |
| The chord of three deviations reaches its plugin on three channels of the row, each bent for its own note: C without a bend, E a quarter tone high as the key F bent a quarter tone down, G an eighth tone high bent an eighth tone up. Each instrument's plugin got its own notes only, and after the roll nothing waits | yes |
| A play from the middle of the glide first presses the keyswitch that holds there, then strikes the note with the bend and the curve it has at that place (half a second in: 25 of the 150 cents, 21 of 127). Stop takes back everything that waited and ends the sound with "all notes off" in the next block | yes |

## 43. Edition: the frame, and the commands on a curve in a slot (stage 9a)

Step 9 brings the commands that change a whole curve or many notes in one go. This stage has the frame (a table of commands, their settings, what is kept between uses, a command applied to the selected notes) and the first seven commands on a curve. The curve they are tried on has five points in a note of one second, at 0, 100, 300, 700 and 1000 ms, with the values 0, 127, 32, 96 and 64 as ScAst counts slot 2, and three bent lines.

| Check | Result |
|---|---|
| The commands stand in one table (forty since stage 9f.1), each with a name, a heading, a word of help and its settings. Each has an entry under Keys and mouse (heading "Edition"), without a key at first; the Edition panel has ⌘E and "again" ⌘R, and no two keys of Maket clash. A command takes a key that is free and is refused one that is taken | yes |
| "Reverse the Values" (REV_Y, as Joost's own script "y-axis retrograde"): the values come in the order 64, 96, 32, 127, 0 while every point keeps its time and the bend of its line. "Reverse the Spacing" (REV_X): the points come at 0, 300, 700, 900 and 1000 ms, the distances 100, 200, 400, 300 turned round, with the values in their order. Each of them twice gives the curve as it was | yes |
| "Play the Curve Backwards": at every moment the result has the height the curve had at the mirrored moment, inside the bent lines too (tried every 12.5 ms; each bend moves to the neighbouring point and changes its sign). Twice gives the curve as it was. A curve from 200 to 500 ms in a note of one second comes at 500 to 800 ms | yes |
| "Turn Upside Down" (INVERT_Y) within the slot's whole range: at every moment the result is as far under the top as the curve was above the bottom (0 becomes 127, 32 becomes 95), times and bends as they were. Within the curve's own lowest and highest: a curve from 0 to 64 becomes one from 64 to 0, where within the whole range it becomes one from 127 to 64 | yes |
| "Rotate the Values" (ROT_Y) by 1 step: every value moves to the point before it and the first goes to the end (127, 32, 96, 64, 0); by -1 the other way (64, 0, 127, 32, 96); 5 steps of 5 values give the curve as it was, 7 steps are 2. "Rotate the Spacing" (ROT_X) by 1 step: the distances 100, 200, 400, 300 become 200, 400, 300, 100, so the points come at 0, 200, 600, 900 and 1000 ms with the values in their order; the first and the last point never move | yes |
| "Scale the Values" (SCALE_Y): the curve's lowest value goes to "Lowest" and its highest to "Highest", the others in proportion; with a quarter and three quarters of the range, 0, 127, 32, 96, 64 become 31.75, 95.25, 47.75, 79.75, 63.75. "Lowest" above "Highest" turns the curve upside down as it scales. The same in a roll that keeps its curves from 0 to 127. A flat curve cannot be stretched and stays as it is. The settings are told in a few words for the menu | yes |
| Applied to five selected notes of a roll, in slot 2: the two that hold a curve there are changed, a flat one comes out as it was, the one without a curve in that slot and the locked one are left alone, and the outcome says so in words. The same notes' curves in slot 3 and the notes that are not selected stay as they were. A slot that is no curve changes nothing. In a roll written for ScAst, with slot 2 from 0 to 127, "Turn Upside Down" gives 127, 0, 95, 31, 63 | yes |
| What is kept between uses (`edition.json` beside the settings): the settings each command was last used with, the command used last, the slot, "as a new snippet" and whether the panel shows. Written and read back the same; a number that a setting cannot have is made one it can (-3.4 steps are -3, a height under the range is its bottom). A file that cannot be read, or one that names a command Maket does not have, leaves the standard settings | yes |
| "As a new snippet": the result joins the project's library as a snippet of its own, with all the notes, voices and slots of the first; the snippet the command was used on is as it was. Opened again, both are there, the new one with the curve backwards; the project's instruments are the same, since the copy's voices play on them too. A snippet without a name is refused | yes |
| Left for the test beside ScAst, in `Temp/written by Maket/Edition test of 9a by Maket`: the test curve alone in one note as bach.roll text with slot 2 from 0 to 127 (`Edition test curve (for ScAst).txt`; read back: 0, 127, 32, 96, 64 at 0, 100, 300, 700, 1000 ms with its bends), what Maket makes of it with each command, in the same numbers (`Maket's results on the test curve.txt`), and a project to try the commands in (`Edition project of 9a by Maket`: the curve in two voices, a curve of two points, a note with a curve in slot 3 only, a locked note, a flat curve) | yes |

**Beside the patch.** The modules of EDITION were read from the ScAst patch on 15 Dec 2026 (`Max/ScAst patches`); section 44 has a check on what they do. In short: `REV_Y` is "Reverse the Values" and `INVERT_Y` is "Turn Upside Down" within the whole range, exactly; `SCALE_Y` is "Scale the Values" from the slot's whole range; `INVERT_X` mirrors the times, as "Play the Curve Backwards" does; `REV_X` and `ROT_X` turn and rotate the list of times and pair it anew with the values, which gives the values turned or rotated with their bends. The commands on the spacing are Maket's own.

## 44. Edition: shuffle, repeat, thin, two curves, and from slot to slot (stage 9b)

Ten more commands, on the test curve of section 43 (0, 127, 32, 96, 64 at 0, 100, 300, 700 and 1000 ms), and a check on what the modules of the ScAst patch do.

| Check | Result |
|---|---|
| The modules as the patch wires them, worked out here on the test curve. `REV_Y` gives exactly "Reverse the Values", `ROT_Y` "Rotate the Values" (bach.rot turns to the left, as a positive number of steps does), `INVERT_Y` "Turn Upside Down" within the whole range, and `SCALE_Y` "Scale the Values" from the slot's whole range. `REV_X` and `ROT_X` give the values of "Reverse the Values" and of "Rotate the Values" by -1, at the same times, with the bends travelling along. `INVERT_X` gives the times and values of "Play the Curve Backwards"; the bends differ, since Maket hands each line's bend to the point it now leads to | yes |
| "Scale the Values" has a choice: from the curve's own lowest and highest (the standard way, as in 9a), or from the slot's whole range (the patch's way). A curve from a quarter to three quarters of the range, scaled to the lower half: 0, a quarter, a half the first way; an eighth, a quarter, three eighths the second | yes |
| Chance comes from a seed, and the same seed gives the same result on every machine (the order of five things for seed 1 is 2, 1, 4, 3, 0 here, on the Mac and with both compilers). "Shuffle the Values" with seed 1: 32, 127, 64, 96, 0 at the same times, bends in place; the second note of a selection gets another order with the same seed (64, 32, 96, 127, 0). "Shuffle the Spacing" with seed 1: points at 0, 400, 500, 800 and 1000 ms, the same four distances in another order, the values in their order | yes |
| "Repeat the Curve" twice: the curve from 0 to 500 ms and once more from 500 to 1000 ms, ten points, with a jump where the second begins (64 down to 0) and every bend in its place. A curve that ends where it began is joined without a doubled point (an arch twice: five points). "Repeat in Rising Steps" twice: the first copy in the lower half of the range (0, 63.5, 16, 48, 32), the second in the upper half (63.5, 127, 79.5, 111.5, 95.5). A curve that fills only part of its note is repeated with its gaps. Once leaves the curve as it is | yes |
| "Thin the Curve": five points on one straight line become two; points that lie 1 % of the range off the line go at a tolerance of 2 % and stay at half a percent. A hill of seven points thinned at 5 % keeps fewer, and nowhere does the thinned curve lie further than 5 % from the first (tried every 5 ms). The first and the last point always stay. The test curve at a tenth of a percent keeps all its points and bends; at a tolerance as large as the range two points are left, joined by a straight line | yes |
| Curve B is kept free of its note and its slot (across from 0 to 1, in height from 0 to 1), so it serves a note of two seconds in a slot from 0 to 127 as well as the note it came from. "Join with Curve B": the note's own curve from 0 to 500 ms, Curve B from 500 to 1000 ms, each with its bends. "Morph towards Curve B": 0 % leaves the curve, 100 % gives Curve B, 50 % lies half-way in times, values and bends when both have as many points; with other numbers of points the result has a point wherever either has one, at the blended height. Without a Curve B both leave the curve as it is | yes |
| On a roll: "Keep as Curve B" takes the curve of the first selected note that holds one in the slot (here from a note of two seconds) and changes no note. "Join with Curve B" on three notes changes the two that are not locked. "Shuffle the Values" on two notes with one seed gives each its own order, and the same two orders when it is done again from the same curves | yes |
| From slot to slot: "Copy to Another Slot" puts the curve of slot 2 into slot 3 of the same note, replacing what slot 3 held; done again it changes nothing, and says so. "Move to Another Slot" empties slot 2 as well. A locked note is left alone. With no slot chosen, the slot itself, or a slot that is no curve, nothing is done. Between slots that count differently the curve keeps its place in the range: 0, 63.5, 127 of a slot from 0 to 127 become -20, 0, 20 in one from -20 to 20 | yes |
| Curve B, with the words on where it came from, is kept in `edition.json` with the settings, and read back the same after a restart. The new settings are held to what they can be: a curve is repeated at least once, a seed is not negative, an amount is not more than the whole | yes |

## 45. Edition: commands on notes, sounds by chance, and bends that travel (stage 9c)

The commands of this stage change the notes themselves and ask for no slot: the selected notes backwards in time, their pitches mirrored, several notes made into one gliding note, and starts, pitches, lengths and velocities varied by chance. "Sounds by Chance" writes a sound's name, drawn by chance, into slot 1 of every selected note (Joost, 16 Dec 2026: to mimic improvisation). And three commands of the earlier stages can let the bends travel with the values, as the patch's modules on the list of times do.

| Check | Result |
|---|---|
| With this stage, twenty-two commands under five headings: the seventeen on curves, four under "Notes" and one under "Sounds". A command on notes says so, and asks for no slot. Its settings are amounts in ms, cents and velocity (never negative, a velocity at most 127), a pitch, or words; in a menu item they read as "starts ±50 ms, velocities ±10, seed 3", an amount of 0 not being said. A list of sounds is read by its commas, so that a name of two words ("pizz cl") stays one name | yes |
| "The bends travel with the values" (Joost, 16 Dec 2026), a choice of Reverse, Rotate and Shuffle the Values: every value moves together with the bend of the line that leads to it. So Reverse gives exactly what the patch's `REV_X` gives (the list of times turned round and joined again with the values and bends), and Rotate by -1 step what `ROT_X` gives with a shift of 1. Without the choice the bends stay with their lines, as tested in 9a and 9b; each of them done and undone gives the curve as it was | yes |
| A glide backwards: a note on C5 that rises 200 cents in its first quarter and ends 100 cents under its pitch begins, turned round, 100 cents lower (B4), is at 300 cents above that three quarters along, and ends on what was its own pitch. Every line keeps its bend as it is heard backwards. Turned round twice it is as it was; a note without a glide is left alone | yes |
| "Play the Notes Backwards": three notes at 0, 1000 and 2500 ms (the second with a glide, the third with a curve in slot 2) come in the order third, second, first, each beginning as long before the end of the span as it used to end after its start; the glide and the curve are turned round with their notes. Done twice the roll is as it was, to the letter. With two of the three selected they turn within their own span (or within the whole roll, when chosen), and the markers of that span turn along when asked. A chord whose notes differ in length comes apart, as in the patch; a locked note stays where it is | yes |
| "Mirror the Pitches": around 6100 cents the pitches 6000, 6200 and 6400 become 6200, 6000 and 5800, and a glide that rose now falls as far; around the first selected note they become 6000, 5800 and 5600; around the middle of the selected notes 6400, 6200 and 6000. Twice around the same axis gives the roll as it was. A pitch that would leave the range stops at its edge, and the notice says so | yes |
| "Notes to One Gliding Note": the three notes become one, on the first note's pitch and with its velocity and slots, three seconds long, that reaches 200 cents higher where the second note began and 400 cents higher where the third began, and holds that to the end of the third. With "it ends where the last note began" (the patch's way) it is 2500 ms long and arrives at its end. A single note is left as it is. A locked note among the selected stays out of it: the others glide without it | yes |
| "Vary by Chance": starts by at most 80 ms, pitches by 50 cents, lengths by 100 ms and velocities by 12, each note its own throw, no change beyond its amount. The same seed gives the same result again, another seed another. The notes of a chord keep one start. An amount of 0 leaves that one alone (all four at 0: nothing changes), and what one amount gives does not depend on the others: the velocities come out the same with or without the pitches varied | yes |
| "Sounds by Chance": 24 notes of a voice that offers clbat, pizz, pizz cl and pizzBartok each get one of those names in slot 1, by chance; all four come, and one may come twice in a row. The same seed gives the same row again, another seed another row. With "never the same sound twice in a row" no two neighbours are alike. With names typed ("pizz cl, clbat") only those are drawn, in any voice, and a name of two words is written and read back whole in the bach file. A locked note keeps its slot; notes of a voice that offers no sounds, with nothing typed, are left alone, and it is said | yes |
| The list of sounds typed for "Sounds by Chance" is kept in `edition.json` with the numbers, and read back the same after a restart, as are the amounts of "Vary by Chance" and the choice for the bends. A file written by stage 9b is read as before: the bends stay with their lines until chosen otherwise | yes |
| Left to try the commands in, in `Temp/written by Maket/Edition test of 9c by Maket`: the project `Edition project of 9c by Maket` with the snippet "Edition test of 9c". Its voice "line" has the three notes of these checks (C5 at 0 ms; D5 at 1 s with a glide; E5 at 2.5 s with a curve in slot 2), a chord of a short and a long note at 3.5 s, a locked note at 5 s, and markers at 0.2, 1.8 and 2.9 s; its voice "sounds" has 24 short notes for "Sounds by Chance", on Maket's own synth, which offers its ten sounds | yes |

## 46. Edition: time and pitch by an amount, and a new seed with Apply (stage 9d.1)

Five commands under the heading "Time and pitch" change the selected notes by an amount that is typed: stretched in time, moved in time, transposed, shifted in frequency, rotated in time. They follow the cage functions of the patch (`cage.timestretch`, `cage.offset`, `cage.transp`, `cage.freqshift`, `cage.rot`), on the selected notes where the patch takes the whole roll. And a command that uses chance can be applied with a new seed in one go (Joost, 16 Dec 2026).

| Check | Result |
|---|---|
| With this stage, twenty-seven commands under six headings: "Time and pitch" is new, with five commands on notes. Their amounts may be negative (earlier, lower), and a menu item reads "to 150 %", "to a length of 3000 ms", "by -250 ms", "by 350 cents", "by 100 Hz". Four commands use chance and have a seed: Shuffle the Values, Shuffle the Spacing, Vary by Chance and Sounds by Chance | yes |
| "Stretch in Time": to 200 % the notes at 0, 1000 and 2500 ms begin at 0, 2000 and 5000 ms and are twice as long; a glide keeps its shape along its note, and a curve in a slot reaches the note's new end. Back to 50 % the roll is as it was, to the letter; 100 % changes nothing. "To a length" of 1500 ms squeezes the three notes, which span 3000 ms, to half. With two of the three selected they stretch from the start of the first of them, and the third stays | yes |
| "Move in Time": by 250 ms every selected note begins 250 ms later, by -250 ms earlier again, and the roll is as it was. A move to before the start of the roll stops with the first note at 0, the others keeping their distances, and the notice says so. One note of a chord, moved alone, leaves the chord | yes |
| "Transpose": by 350 cents the pitches 6000, 6200 and 6400 become 6350, 6550 and 6750 (three and a half semitones up, an amount no key gives), a glide going along as it is; by -350 cents the roll is as it was. 0 changes nothing; a pitch that would leave the range stops at its edge, and the notice says so | yes |
| "Shift the Frequencies": by 440 Hz, with A5 at 440 Hz, A4 (220 Hz) becomes 660 Hz, a fifth above A5, and A5 becomes A6: the octave between them is a fourth now. A glide from A5 to A6 goes from A6 to the fifth above it (1320 Hz): every point is shifted. The same shift back gives the pitches as they were, within a few thousandths of a cent. A5 is the project's standard pitch: at 442 Hz the same shift takes A5 to 882 Hz, a little under the octave. A pitch that would fall below the range stops at its edge; 0 Hz changes nothing | yes |
| "Rotate in Time": by 1000 ms, within their span of 3000 ms, the notes at 0, 1000 and 2500 ms begin at 2000, 0 and 1500 ms: each 1000 ms earlier, and the one that would begin before the start comes in at the end (cage.rot: a positive amount rotates left). By -1000 ms they go the other way: 1000, 2000 and 500 ms. A full circle of 3000 ms changes nothing. With two of the three selected the circle is their own span, or the whole roll when chosen. (None of these notes crosses the end of its circle; one that does is cut: section 47) | yes |
| "Apply with new seed" (Joost, 16 Dec 2026): a command that uses chance gets another seed, from 1 to 999999 and never the one it had, its other settings staying; then it is applied. The seed is the one that is kept and shown, so the result can be had again with plain Apply: the same seed gives the same notes, the next new seed others. A command without chance has no seed to renew. "Again with a new seed" has a key of its own, ⇧⌘R, which clashes with no other | yes |

## 47. Edition: the rotation that cuts, repetitions faster or slower, and time and pitch along Curve B (stage 9d.2)

"Rotate in Time" turns the selected notes round a circle that stays where it is: a note that crosses the end of the circle is cut there, and the rest comes in at the start as a note of its own (Joost, 16 Dec 2026, with screenshots of the patch's "rotate"). "Repeat, Faster or Slower" is the patch's "rubato repetitions" (`cage.agogics`). And four commands follow Curve B over the span of the selected notes: velocities, speed, transposition and frequency shift (the patch's "apply vel env", "apply tempo env", "transpose" and "frequency shift", which take their curve from its slot editor).

| Check | Result |
|---|---|
| With this stage, thirty-two commands under seven headings. "Repeat, Faster or Slower" joins "Time and pitch"; the new heading "Along Curve B" has four commands on notes, each of which needs a Curve B. Their two numbers say what the bottom and the top of Curve B stand for, in the patch's ranges at first: velocities times 0 to 2, speed 0.2 to 5, transposition -1200 to 1200 cents, shift -900 to 900 Hz | yes |
| A note cut in two: one of 1000 ms cut at 250 ms gives a note of 250 and one of 750 ms. A glide is cut where it is: a note that glides 1000 cents up ends its first part 250 cents up, and the second part begins on that pitch and glides the other 750. A curve in a slot is cut at the same place, each part keeping its piece. The sound named in slot 1 and the velocity go with both parts | yes |
| "Rotate in Time" as in Joost's screenshots: five notes from 200 ms on, the whole roll (2750 ms) rotated by 1000 ms. The second note, which sounds across the cut, comes out in two parts: its last 200 ms at the very start, its first 300 ms at the very end; the 200 ms of silence turn along. Rotated once more, the fourth note is cut likewise. Within the span of the selected notes (the standard way) the circle begins at 200 ms and ends at 2750 ms before and after: by 1000 ms nothing needs cutting, by 1200 ms the third note is cut in parts of 200 and 300 ms. Back by the same amount every note is where it was, the cut note in its two parts one after the other. A whole turn changes nothing | yes |
| "Repeat, Faster or Slower": a cell of two notes of 250 ms, repeated 4 times to twice the speed at the end, gives eight notes, each shorter than the one before, at the moments 2000 * log (1 + t / 2000) that cage.agogics gives; the four cells take 1386 ms where they would take 2000. To half the speed they take 2773 ms; at the same speed they are plain repetitions. "To a length of the whole" works the end speed out: 1386.3 ms gives a speed of 2 again, and the same notes. The first cell stays where it began; once, at speed 1, changes nothing | yes |
| Along Curve B (here a straight line from bottom left to top right, over three notes of 1 s at 0, 1 and 2 s): "Velocities along Curve B" with the patch's range (times 0 to 2) turns velocities of 100 into 1, 67 and 127 (a velocity cannot be 0 or more than 127); from 0.5 to 1.25 into 50, 75 and 100. "Transpose along Curve B" from -1200 to 1200 cents moves the three A5 by -1200, -400 and +400 cents. "Shift the Frequencies along Curve B" from 0 to 660 Hz leaves the first, takes the second to 660 Hz and the third to A6. Without a Curve B nothing happens, and the notice says so | yes |
| "Speed along Curve B" (the patch's tempo envelope, cage.timewarp with the curve as the speed): a level curve that says 2 makes everything twice as fast, the notes at 0, 1000 and 2000 ms beginning at 0, 500 and 1000 ms and half as long, a curve in a slot stretched with its note. A speed of 1 everywhere changes nothing. A speed rising evenly from 1 to 3 puts a moment x at 1500 * log (1 + x / 1500), within a hundredth of a ms: the three seconds take 1648 ms, each note shorter than the one before | yes |
| Left to try the commands in, in `Temp/written by Maket/Edition test of 9d by Maket`: the project `Edition project of 9d by Maket` with the snippet "Edition test of 9d". Voice "line": the five notes of the screenshots (E5, F5, G5, A5, B5 from 0.2 s on, half a second each). Voice "cell": C5 and D5, a quarter of a second each, from 1 s. Voice "three": A5 three times, a second each. Voice "curve": one long low note whose slot 2 holds a straight line from bottom to top, to keep as Curve B | yes |

## 48. Edition: notes cut in pieces, chords to single notes, Trajet's curve tools, Curve B over the notes (stage 9e)

What was still missing of bach's messages, by Joost's word of 17 Dec 2026: "slice" and "chords to single notes" (glissando, merge and select by condition are not needed). Trajet's tools for curves: smooth, and its three generators (LFO, random, formula) as commands that draw a curve into a slot; the formula language is Trajet's own code, copied. And the patch's "apply mod-env selection": Curve B laid over the selected notes, every note getting its piece.

| Check | Result |
|---|---|
| Thirty-nine commands. "A curve in a slot" has four more: Smooth the Curve, and three that draw a curve whether the note held one or not (a wave, chance, a formula). "Two curves" has "Curve B over the Notes", which draws too. "Notes" has "Cut the Notes" and "Chords to Single Notes". "Draw by Chance" has a seed, and so the second Apply with a new seed | yes |
| "Smooth the Curve" (Trajet's smooth): every value between the two ends becomes a quarter of each neighbour and half of itself; the ends, the times and the bends stay. Done 64 times over, every value lies midway between its neighbours. A curve of two points has nothing to smooth | yes |
| "Draw a Wave" (Trajet's LFO): a triangle of 1 cycle a second over 2 s is five points, bottom, top, bottom, top, bottom; a square and the two saws have a jump (two points at one time) where the shape jumps; a quarter of a cycle in, the triangle begins half-way up. These straight shapes are exact. The sine begins at the bottom, is drawn finely and thinned to a few dozen points, and stays within 0.4 % of the range of the true wave | yes |
| "Draw by Chance" (Trajet's random): in steps, 4 values a second over 1 s are four values, each held for 250 ms, with a jump to the next; "rounded into each other" passes through the same four values; "a slow drift" wanders between bottom and top. The same seed gives the same curve, another seed another. A last step that does not fit is cut at the note's end | yes |
| "Draw a Formula" (Trajet's formula language, its own code): `t` is a straight line from bottom to top over the note; `s` reaches a half after half a second; `0.5 + 0.5*sin(2*pi*4*t)*(1-t)`, four cycles that die away, is followed within 0.6 % of the range. What a formula gives is kept between bottom and top. A formula that cannot be read draws nothing and says what is wrong | yes |
| The three commands that draw, on notes that held no curve: a triangle of 1 cycle a second between 25 % and 75 % gives every selected note of 1 s the points 25 %, 75 %, 25 % at 0, 500 and 1000 ms in the slot; a locked note is left alone. Applied once more nothing changes; another wave takes the place of the first. By chance every note gets its own values from the one seed. A formula comes from the words kept beside the numbers; one that cannot be read changes nothing, and the notice says so. A slot that holds no curves is left alone | yes |
| "Curve B over the Notes" (the patch's "apply mod-env selection"): Curve B, here a hill with its top in the middle, is laid over three notes of 1 s from the first start to the last end, and every note gets its third of it in the slot: the first rises to two thirds, the middle one goes over the top, the last falls back. With two notes selected the hill lies over those two. The piece of a curve between two places is cut with a point at each end | yes |
| "Cut the Notes" (bach's slice, with more ways to say where): at the playhead, the one note that sounds there becomes two, and the others stay; at a time outside every note, or just at a note's start, nothing is cut, and the notice says so. Into 4 equal parts a note of 1 s becomes four of 250 ms. Every 300 ms, on a grid from the first selected start, two notes of 1 s are cut at 300, 600, 900, 1200, 1500 and 1800 ms. The notes of a chord are cut together and stay chords. A glide and a curve in a slot are cut with their note, the second piece beginning on the pitch the glide had reached | yes |
| "Chords to Single Notes" (bach's explodechords): a chord of three notes becomes three chords of one note at the same time, every note as it was; a note that stood alone stays as it is. With one note of the chord selected that note alone leaves, and the other two stay a chord. Done once more nothing changes | yes |
| A formula typed for "Draw a Formula" is kept in `edition.json` as it was typed, with the numbers, and read back after a restart. Left to try the commands in, in `Temp/written by Maket/Edition test of 9e by Maket`: the project `Edition project of 9e by Maket` with the snippet "Edition test of 9e". Voice "three": A5 three times, a second each. Voice "chords": a chord of C5, E5 and G5 (the G5 half as long) and a single C6. Voice "long": one note of 4 s to draw curves into. Voice "curve": a long low note whose slot 2 holds a hill, to keep as Curve B | yes |

## 49. Edition: presets, notes cut in proportions, and scripts (stage 9f.1)

By Joost's word of 17 Dec 2026 the saved commands are no stage of their own: a preset is a command's settings under a name, saved with one button, and it is built together with the scripts. A script is one more command, "Run a Script": JavaScript that gets the selected notes and gives them back changed, run shut in, with a limit of 20 s and a Stop. Also his: a fifth way of cutting notes, in proportions (3:5:2:1). Stage 9f.2 brings Mikrolab's functions, new material, commands called from a script and settings.

| Check | Result |
|---|---|
| Forty commands: "Run a Script" is the last, under its own heading "Scripts"; it names its script and has a seed, so that "Apply with new seed" serves it too. "Cut the Notes" has a fifth way, "in the proportions typed below", and says them as they were understood (3:5:2:1) | yes |
| Proportions are read as they are typed: `3:5:2:1`; spaces or semicolons serve as well as colons, and a comma is a decimal comma (`1,5 : 2`). Anything but numbers above 0, or fewer than two of them, is not taken (`3:0:1`, `three:one`, `4`) | yes |
| "Cut the Notes" in the proportions 3:5:2:1 (Joost, 17 Dec): each of two notes of 1100 ms becomes four, of 300, 500, 200 and 100 ms. The notes of a chord are cut together and stay chords (1:3 of 1000 ms: 250 and 750 ms). A curve in a slot is cut with its note, and the sound of slot 1 goes with every piece. With no proportions typed nothing is cut, and the notice says how they are typed | yes |
| A preset is a command's settings under a name: its numbers, its words (a formula) and, for a command on a slot, the slot. Presets are kept in `presets.json` beside the Edition memory, in the order of their names, and read back after a restart. The same name again (capitals aside) takes the place of the first; a preset can be renamed (not to a name that is taken) and deleted. Taking one over makes its settings the command's own. All presets go into one file for another Mac, where taking them in adds them and replaces those of the same name; a file that holds no presets is refused | yes |
| A script that returns nothing runs and changes nothing. `post` writes a line: words as they are, numbers rounded to three decimals, lists and objects as text; of very many lines the first 2000 are kept. One expression is answered with its value (`1 + 1`, `notes().length`, `roll.name`). Chance comes from the seed: the same seed gives the same numbers again, another seed others, and JavaScript's own `Math.random` draws from it too | yes |
| A script that cannot be read (a line that ends too early) is not run, and the error names its line. One that fails while it runs (a function that does not exist, an error thrown, a mistake inside `mapNotes`) stops there, and the error names that line. One that returns something that is no list of notes (a word; a list with a word in it) is told so. In every case nothing is given back to the roll | yes |
| A script that never ends is stopped when its limit is over (here 0.3 s; in the app 20 s, Joost, 17 Dec), and the notice says so; Stop ends one from outside at once ("The script was stopped."). Nothing is given back to the roll by a script that was stopped. A script that ends in time is not touched | yes |
| A script can compute and nothing else: nothing that reads or writes files, reaches the network or starts a program is there for it (`require`, `fetch`, `XMLHttpRequest`, `process`, the engine's own `std` and `os`). JavaScript's own tools are (`JSON`, `Math`, lists, maps), with `notes`, `mapNotes`, `post`, `random` and `roll` | yes |
| What a script is given: the selected notes that are not locked, in the order of time, each with its voice, onset, pitch in midicents, length, velocity, the sound of slot 1, its glide points, and its other slots by number (a curve as points from 0 to 1 along the note, with their bends; a text as text). A locked note is not handed over. Besides: the snippet's name and length, the playhead, the standard pitch, the span of the selection, the voices with their names, engines, sounds and slots, the markers, and Curve B | yes |
| What the script returns stands in the place of the selected notes. Returned as they were given (`return notes();`, or `mapNotes` with nothing done), or nothing returned at all: nothing changes, and the roll is byte for byte what it was. The example "every second note an octave lower": two of four notes go down an octave and get softer (a velocity is a whole number), the other two and everything the script did not touch (a curve, a sound) stay. A note made twice as long takes its curve along: a script sees a curve from 0 to 1 along the note | yes |
| Fewer and more: a note for which `mapNotes` is given `null` is taken out; a list puts several notes in the place of one (an echo half a second later of every note: the echoes of a chord are a chord). One note of a chord that is moved leaves the chord; all of them moved together stay the chord they were. A note can go to another voice. Notes written from nothing are new notes, those at one time a chord. What cannot be used (a pitch outside 0 to 12700, a length under 1 ms, a voice the roll does not have, an onset before 0, something that is no number) is left out and counted, with the reason | yes |
| The two scripts of the ScAst slot editor, as examples in JavaScript: "y-axis retrograde" gives what the command "Reverse the Values" gives, "full retrograde" what "Play the Curve Backwards" gives, point for point with the bends; twice backwards is the curve as it was. A script writes a curve into a note that held none (the points come in the order of their times), empties a slot by taking it out of `slots`, sets the sound and a text. A glide is written as its points; one that does not begin at the note's own pitch moves that pitch. What does not fit a slot (words where a curve belongs, points where a text belongs) is said, and the slot is left as it was | yes |
| A saved script is a plain text file `name.js` in the Scripts folder; the list is the folder's, in the order of the names. Maket brings examples that need no file (three with 9f.1: the two scripts of the slot editor, and "every second note an octave lower"; five more with 9f.2; one with a fault in it, for the debugger, with 15f); a saved script of the same name comes before the example | yes |
| Left to try it in, in `Temp/written by Maket/Edition test of 9f.1 by Maket`: the project `Edition project of 9f.1 by Maket` with the snippet "Edition test of 9f.1". Voice "eleven": A5 twice, each 1100 ms long (cut 3:5:2:1 it gives pieces of 300, 500, 200 and 100 ms). Voice "chords": a chord of C5, E5 and G5 and a single C6. Voice "curve": a C5 with a curve of five points and bent lines in slot 2 and the sound "bell", and a D5 without a curve | yes |

## 50. Scripts: Mikrolab's functions, new material, Edition commands from a script, settings and libraries (stage 9f.2)

The second sitting of 9f, by Joost's words on the points F8, F10, F11 and F12 of the layout (17 Dec 2026): Mikrolab's functions under their own names, so that a Mikrolab script runs in Maket as it is; a script that makes new material, which goes into a new snippet; `edition(...)` and `preset(...)`, which run an Edition command or a saved preset from inside a script; `setting(...)`, for which the Edition panel shows a field; and files of own functions (libraries) that every script can call. The functions' code is Mikrolab's own (claude.ai/artifact/LshaVzuZ6vDWvJR1PkLsjN, as it was on 17 Dec 2026), with two differences: Hertz go by the project's standard pitch, and middle C is named C5, as in Maket and bach.

| Check | Result |
|---|---|
| Mikrolab's lists and series, under their names and with their arguments: `arithmSer` (the end included), `geomSer`, `xToDx` and `dxToX`, `omScale`, `interpolation` (of numbers and of chords), `repeatN` (a function or a value), `rotate` (both ways), `flat`, `matTrans`, `group` (one size, or a list of sizes), `clip` | yes |
| Mikrolab's pitches and spectra: `mcToF` and `fToMc` go by the project's standard pitch (A5 is 442 Hz in a project at 442, and 440 where nothing is said), on numbers and on nested lists; `approxM` rounds to eighth tones unless told otherwise; `mcName` names 6000 "C5" and 6425 "E5+25"; `harmSeries`, `fmSpectrum`, `rmSpectrum`, `freqShift`; `bpf` and `bpfSample` | yes |
| Mikrolab's voices: `chordSeq` makes one voice of chords (numbers or lists) with onsets or the distances between them (`delta`), a short list repeating its last value; `melody` one voice of notes in a row; `hairpin` a crescendo over a whole voice, in the velocities too (p to f over four notes: 49, 57, 66, 74); `dynLevel`, `dynName`, `levelToVel` and `velToLevel` between the names, the levels 0 to 11 and velocity | yes |
| `permutRandom` and `nthRandom` draw from the seed the command shows: the same seed gives the same shuffle again, another seed another; a script that calls `seed(3)` itself, as Mikrolab's examples do, gets its own row of chance from there | yes |
| Mikrolab's example "Transform the current score" runs letter for letter as it stands there, on the selected notes: every pitch mirrored around 6150 and the times stretched by 1.5 (the chord C5 E5 G5 becomes 6300, 5900, 5600 and lasts 1500 ms; the C6 at 1500 ms comes at 2250 ms as 5100). The script works on a copy of the roll that is its own: the roll itself is untouched until the page takes the result | yes |
| Mikrolab's example "Markov melody" runs letter for letter too, with the library it needs (`markov` and `accel`, which Maket brings as the library "Rhythm and series tools"). It selects nothing and returns a voice: that is new material, and becomes a new snippet of one voice "Markov" with 28 notes that speed up from 400 to 90 ms, in the quarter tones between C5 and C6, with the hairpin p to ff to pp in the velocities (49, up to 93, down to 39) and as three marks in the dynamics slot: p with a crescendo on the first note, ff with a diminuendo on the note of the peak, pp on the last, and none on the notes between (Joost, 18 Dec 2026) | yes |
| New material becomes a new snippet. A script may return a voice (what `chordSeq` gives), a list of voices, or midicents alone (a number is one note, a list a row of chords of a second each), as in Mikrolab. A voice takes its name and clef from the script (without a clef, the one that fits its notes); its `instrument` is an instrument of the project (by its name, capitals aside), or a sound of the synth, which is then named on its first note; anything else plays on the synth and is told. Plain notes with nothing selected get a voice like the one they name. With nothing selected and nothing returned, no snippet is made | yes |
| With notes selected and "As a new snippet" not ticked, a returned voice stands in the place of the selection: in the voice of the roll that has its name, or else in the voice of the selection. With "As a new snippet" ticked, returned voices become a snippet of their own; notes that were only changed become a copy of the open snippet with the change, as before | yes |
| A `dyn` of a note becomes the marking of the roll's dynamics slot: `n.dyn = "ff"` writes ff and leaves the velocity alone; `hairpin(notes(), "pp", "ff")` writes the crescendo over the selected notes: in the velocities note by note, and as marks on the first note (pp with the hairpin) and on the last (ff) of each voice, with none on the notes between (Joost, 18 Dec 2026; a mark that stood between is taken away). A `dyn` that ends on a hairpin ("mp>") keeps it. A word that is no dynamic stops the script with its line. A marking that stands there already changes nothing | yes |
| `edition(name, settings)` runs an Edition command from inside a script, on the notes the script holds, and gives them back: one command gives exactly what the command gives from the panel, and says so in the console ("Transpose (by 200 cents): 2 notes changed."). Several run one after the other, and the script may change the notes itself afterwards (a quarter tone up, cut 3:1, every second piece softer). A command is named as in the panel or by its id, a setting by its label or its id, a choice by its words or its number; what is not named is at its standard. Handed a list of notes as third argument, the command works on those alone (changed first, if the script changed them) and gives those back, and the other notes the script holds stay as they are. A command on a curve names its slot, and heights are written as the slot window shows them | yes |
| What is wrong with a call is told in words, with the line of the script it stands on (inside a function of the script too): a command that does not exist, a setting the command does not have (with the ones it has), a curve command without its slot, a choice that is none of the command's. A script cannot run "Run a Script", nor "Keep as Curve B", which keeps something for the panel. A script that stops on an error changes nothing, whatever its commands did before | yes |
| `preset(name)` runs a saved preset from inside a script, with the command and the settings it was saved with (capitals aside): "Up a fourth" and then "Three to one" give the notes a fourth higher, cut 3:1. When several commands have a preset of that name the script is told to name the command too, as `preset("Transpose", "Mine")`; a preset that does not exist is told with its line | yes |
| `setting("cents", 50)` in a script is a value the Edition panel shows a field for: the panel finds the settings in the script's text, in their order, each name once, six at most, a number or words by what the script names as standard. Run with nothing typed, the script gets its own standard; with something typed, that (a decimal comma is read; what is no number where a number is wanted leaves the standard) | yes |
| What is typed for a script's settings is kept with the script's name, so that every script has its own, over a restart too; and a preset of "Run a Script" keeps them with the script and the seed: taken over, the preset fills them in for its script and leaves those of other scripts alone | yes |
| A library is a file of own functions in the folder `Libraries` inside the Scripts folder: every function at its left margin is there for every script, and Maket's own functions can be used inside it. Maket brings one, Mikrolab's example library "Rhythm and series tools" (`fibRhythm`, `accel`, `markov`, and `walk`); a saved library of the same name takes its place. `help()` lists Maket's functions and those of the libraries, each with the comment that stands above it; names that begin with an underscore are a library's own helpers and are not listed. A library with a mistake stops every script before it runs, and is named with the line of the mistake | yes |
| An error is told with the line of the script it comes from, also when it happens inside one of Maket's functions or of a library's (the line is the one of the script that called it), and inside a function of the script itself. What is wrong with the returned notes is told without a line | yes |
| `clipboard()` gives the notes that were copied last, with onsets from 0, each in the voice it was copied from; a script that returns them with nothing selected makes a snippet of them with voices like those. With nothing copied the script is told so. `score` is Mikrolab's: the notes the script was given, by voice (`score.voices[1].notes`) | yes |
| Left to try it with, in `Temp/written by Maket/Edition test of 9f.2 by Maket`: the project `Edition project of 9f.2 by Maket` with the snippet "Edition test of 9f.2" (the three voices of 9f.1), and the folder `Scripts to copy` with the script "9f2 - Echo with own functions" and, in its `Libraries`, the library it needs. The five scripts of this stage stand in the script window as examples: Mikrolab's two ("transform the current score" and "Markov melody"), "Edition commands: up and cut", "a script with settings" and "new material: two voices". Each of them runs here and gives something | yes |

## 51. MIDI files (stage 10a)

A snippet or roll is written as a MIDI file with the messages its instruments send to a port when it plays (Joost, 15 Dec 2026): a voice on VSTi/MIDI by its instrument's settings; a voice on conTimbre, the synth or a soundfont on a row of four channels with a bend range of two semitones, or on one channel when none of its notes leaves its key, with its curves as controllers 1 and 11. A MIDI file is read as notes, one voice for every track and channel, its tempo turned into milliseconds; controllers 1 and 11 become the curves of slots 2 and 3 when asked for, and bends are not turned back into microtones. The checks read what stands in a file that was written, and what a file gives when it is read. How a sequencer and a notation program take the files is tried by hand.

| Check | Result |
|---|---|
| A voice in which no note leaves its key is written on one channel, without any bend | yes |
| A voice with a quarter tone is written on a row of four channels with a bend range of two semitones, the range sent in the file | yes |
| A voice with a glide gets a row of four channels too | yes |
| The rows follow each other and do not overlap: channel 1, channels 2 to 5, 6 to 9, and channel 10, which is a channel like the others (Joost, 18 Dec: no General MIDI anywhere) | yes |
| The plan can still be asked to leave channel 10 free, for a file that goes to a General MIDI player: the fourth voice then stands on channel 11 | yes |
| A voice without notes and a silent voice are not written, and the plan says why | yes |
| The plan in words, for the export window: "channels 2 to 5, a bend for each deviation (range 2)", "channel 1, every note on its key", "not written (it has no notes)" | yes |
| Tempo 120 and 960 ticks to the quarter note unless said otherwise; nothing to remark | yes |
| A voice on VSTi/MIDI is written by its instrument's settings: "as its instrument does: channel 3, a bend before each note (range 12)" | yes |
| The rows of the other voices keep off the instrument's channel: channels 4 to 7 for the quarter tones, channel 1 for the plain voice | yes |
| A voice on VSTi/MIDI whose instrument the project does not know is written by the rule of the other voices | yes |
| Five voices with microtones: four rows fill the sixteen channels (1 to 4, 5 to 8, 9 to 12, 13 to 16), and the fifth begins again from channel 1, with a remark that voices share channels | yes |
| A roll of two voices is a file of three tracks (a MIDI file of type 1, 960 ticks to the quarter note): the first with the name, the tempo and the markers, then a track for each voice, named after it | yes |
| The first track gives the tempo (120: half a second to the quarter note) and a bar of 4/4, so that a notation program has one | yes |
| The roll's markers are markers of the file, at their ticks: 0 begin, 2880 letter B | yes |
| A millisecond is 1.92 ticks at tempo 120: the note at one second lies at tick 1920 (flute, channel 1: 0 k72 c1, 1920 k74 c1) | yes |
| Its end lies at tick 2880 (1500 ms), and it keeps its velocity of 100 | yes |
| The violin's track begins by setting the bend range of its four channels (2 to 5) to two semitones | yes |
| Its quarter tone (6050 cents at 333 ms) is a key with a bend on the same channel, not later than the note: key 61, bend -2048 of 8192, channel 2, tick 639 | yes |
| The curve of slot 2 is written as controller 1 (from 0 to 127, 128 values) and that of slot 3 as controller 11 (down to 64) | yes |
| What the bar tells after writing: "2 tracks, 4 notes, 3.0 s, 2 markers." | yes |
| At tempo 60 the note at one second lies at tick 960; the markers can be left out | yes |
| At tempo 90 (666667 microseconds to the quarter note in the file) the notes come back at their milliseconds to a tick: the ticks are counted by the tempo as the file keeps it | yes |
| A tempo below 10 is refused with a sentence | yes |
| An instrument on one channel with a bend before each note, a glide, a name in slot 1 and a curve: its track holds the very messages a play sends to its port, at their ticks (217 messages) | yes |
| An instrument on a row of fixed channels (0 25 50 75 cents from channel 9): the same as a play, the three notes on channels 10, 11 and 12 (0 k72 c10, 576 k72 c11, 1152 k72 c12) | yes |
| What slot 1 sends is in the file: the name "pizz" as its program change on channel 5 | yes |
| A name that sends a key (a key switch): the key is in the track, and the count of notes the bar tells is the roll's (6 notes, though the file has 7 note-ons) | yes |
| A name in slot 1 that its instrument's list does not have is told after writing; the sound's name of a voice on the synth is no part of a MIDI file and is not counted | yes |
| A curve that goes to a dial of a plugin is left out, counted and told: "1 curve that goes to a dial of a plugin is not in the file: a MIDI file has no place for them." | yes |
| "What plays": a muted voice has no track and a muted note is not in the file (2 tracks, 2 notes) | yes |
| "Everything": the muted voice and the muted note are written too (3 tracks, 4 notes) | yes |
| With a solo voice only that voice is written when "what plays" is chosen | yes |
| When no note would be in the file it is refused with a sentence ("Nothing would be in the file…"), and a file of that name stays as it was | yes |
| A roll written and read again, each track as one voice: the same voices by name, the same onsets and lengths to a tick (a quarter of a millisecond), keys, velocities and the chord of two notes | yes |
| Read the plain way, a voice for each track and channel, the voice with a quarter tone comes back as two voices ("upper ch 1", "upper ch 2"): its notes lay on two channels of its row | yes |
| Its quarter tone comes back on a key, and the bends are counted and told: "there and back: 2 bends in the file were not turned into microtones: every note stands on its key." | yes |
| The marker comes back at its time with its name | yes |
| The roll made of a MIDI file has Maket's slot table and is written and read as a bach.roll text like any other | yes |
| A track with notes on two channels becomes two voices, named after the track and the channel ("Piano ch 1", "Piano ch 2") | yes |
| The file's tempo is turned into milliseconds, a change of tempo too: at 120 two quarters last a second, and after the change to 60 a quarter note lasts a second | yes |
| Notes that begin together are one chord, each with its own length and velocity, the lowest first | yes |
| A note without an end gets half a second, and it is told | yes |
| Markers and cue points of the file are markers of the roll, in the order of time | yes |
| Each voice gets the clef that fits its notes (the low one a bass clef) | yes |
| A MIDI file of type 0 (all in one track) is read the same way: a voice for each channel | yes |
| Two tracks of the same name become "Violin" and "Violin (2)"; a track without a name is "track 3" | yes |
| A file without a tempo is read at 120, as the MIDI file standard says | yes |
| A file that is no MIDI file, and one without notes, are refused with a sentence: "It is not a MIDI file Maket can read.", "The MIDI file has no notes." | yes |
| Unless asked for, controllers 1 and 11 are left out, and it is told that the import window has a tick for them | yes |
| With the tick, controller 1 under a note is the curve of its slot 2: 101 values on a straight line become a curve of 3 points that climbs from the bottom to the top | yes |
| Controller 11, set once before the note, is a flat curve in slot 3 at that height (64 of 127) | yes |
| A later note under which nothing new is said gets the value that still holds (controller 1 stayed at the top) | yes |
| A channel without controllers gets no curves; the bar tells how many were made: "4 curves made of controllers 1 and 11 (slots 2 and 3)." | yes |
| Asked to read a track as one voice, the notes of its four channels are one voice, on their keys | yes |
| With "0 25 50 75" for the cents of the channels, a note on channel 3 stands a quarter tone above its key: 6000, 6050, and the chord 6125 and 6175 cents | yes |
| The list begins again after its end: channels 5 to 8 are a row like 1 to 4 (a note on channel 6 is 25 cents up, one on channel 8 is 75) | yes |
| A voice written by an instrument on fixed channels (0 25 50 75) and read this way comes back with its eighth tones: 7225, 7150 and 6975 cents | yes |
| A MIDI file is known by its ending (.mid, .midi, .smf) or, without one, by how it begins; a bach.roll text is not taken for one | yes |
| One reader takes both kinds of file: the MIDI file and the bach.roll text each give their two notes | yes |
| The three choices for MIDI files (curves, a track as one voice, the cents of the channels) are kept with the choices of an import and read again | yes |
| A MIDI file is imported into a project as a snippet like a bach.roll text: two notes, the voice named after its track, no curves unless asked for | yes |
| Imported with the tick, the snippet has the curve of controller 1 in slot 2 | yes |
| "Update from file" reads the MIDI file again with the choices of its import: the new third note is there with its curve | yes |
| Three files are left in `Temp/written by Maket` to open in a sequencer and a notation program: `MIDI file of 10a by Maket - 1 scale in two voices.mid` (2 tracks, 12 notes, 4.0 s); `MIDI file of 10a by Maket - 2 quarter tones and a glide.mid` (1 track, 12 notes, 6.5 s. 1 note could not be written with the exact pitch (the same notes bear a mark in the roll)); `MIDI file of 10a by Maket - 3 curves and markers.mid` (1 track, 2 notes, 6.0 s, 2 markers) | yes |

## 52. OpenMusic instances (stage 10b)

An instance file (`.omi`) is what OpenMusic writes when the content of an editor is exported. Maket reads a chord-seq and a multi-seq and writes them, in the form OpenMusic's own save code gives (read in its sources on 18 Dec 2026). Reading understands the Lisp such a file uses and runs nothing. `:approx` is a key into OpenMusic's list of scales: 2, 4 and 8 are semitones, quarter tones and eighth tones, and 480.0 is "48 EDO_#", eighth tones again as 48 equal steps. Maket keeps it with each voice and writes it back as found. Whether OpenMusic opens what Maket writes is tried by hand.

| Check | Result |
|---|---|
| A chord-seq in OpenMusic's own form is read: three chords in free cents, each note with its duration and velocity (v0 500: 6000/600/100 6437/600/90 6712/600/80 | 1250: 6050/700/64 | 2000: 5925/600/100 6275/550/100) | yes |
| It is told as a chord-seq of one voice, three chords and six notes; the voice has no name in the file and is "voice 1"; the roll has Maket's slot table | yes |
| Its `:approx 8` is kept with the voice and named as OpenMusic names it: "an OpenMusic chord-seq: 1 voice, 6 notes. OpenMusic's scale: 48 EDO_om (8)." | yes |
| The same in capitals, with 'x for (quote x), over several lines and with comments gives the same notes; a name with a parenthesis and a semicolon in it is read whole | yes |
| A multi-seq is read as a roll of two voices, the second named "line" after its `set-name` | yes |
| Each voice keeps its own scale: `:approx 480.0` is OpenMusic's "48 EDO_#" and `:approx 2` its "12 EDO_#" ("an OpenMusic multi-seq: 2 voices, 10 notes. OpenMusic's scale: voice 1 48 EDO_# (480.0); voice 2 12 EDO_# (2).") | yes |
| OpenMusic's own rules for short lists hold: single pitches are chords of one note, the last distance between onsets goes on, the last duration and velocity go on (v0 0: 6000/250/100 | 500: 6200/250/60 | 1000: 6400/250/60 | 1500: 6500/250/60) | yes |
| With pitches alone the notes get OpenMusic's standard: a second apart, a second long, velocity 100 | yes |
| Lists written with `(list ...)` and `(append ...)`, as OpenMusic writes very long ones, are read like quoted ones | yes |
| A note with an offset stands that much after its chord's onset: the two notes with 250 ms are a chord of their own at 250 ms, and it is told | yes |
| The MIDI channels the notes name are told (1, 2, 3): a roll does not keep them | yes |
| With a legato of 50 every chord lasts half the time to the next one (the last: to the end the file names), and durations and offsets of the lists do not count | yes |
| Refused with a sentence: a file whose parentheses do not close, an instance that holds a voice ("The instance holds voice and no chord-seq. Maket reads a chord-seq and a multi-seq."), a chord-seq without notes, a text that is no instance | yes |
| The question of `:approx 480` is settled by OpenMusic's own list of 68 scales: 480.0 is "48 EDO_#", 480.1 "48 EDO_b" and 8 "48 EDO_om": all three are eighth tones, drawn with other signs | yes |
| 2 is "12 EDO_#", 4 "24 EDO_#", 16 sixteenth tones; 1 and 1.0 are two scales, as in OpenMusic; a value it does not know is said to be shown in semitones | yes |
| A voice that did not come from OpenMusic gets its scale by its pitches: semitones 2, quarter tones 4, eighth tones 8, and 8 for free cents | yes |
| A roll of one voice is written as a chord-seq, letter for letter as OpenMusic's save code writes one: its header, `(in-package :om)`, the lists, the ports, the name | yes |
| The list of onsets has one value more than there are chords: the end of the sequence, as OpenMusic writes it; the scale is 4 because the voice has a quarter tone | yes |
| The parentheses of the text close, and the bar tells: "a chord-seq of 1 voice, 3 notes, 1.5 s. OpenMusic's scale: 24 EDO_# (4)." | yes |
| A roll of two voices is written as a multi-seq that holds two chord-seqs, in OpenMusic's form, with the ports of both | yes |
| Each voice gets its scale: the one that came from OpenMusic the value it came with (480.1), the other by its pitches (8, for free cents) | yes |
| OpenMusic counts in whole cents and milliseconds: one pitch and two times are rounded, and a glide, the slots of one note and a marker are left out; all of it is told ("Left out, a chord-seq has no place for them: 1 glide, the slots of 1 note, 1 marker. 1 pitch was rounded to a whole cent. 2 times were rounded to a whole millisecond.") | yes |
| Read again, the two voices are there with their notes, their scales and their names, a quotation mark and a backslash in a name included (v0 0: 7200/480/80 | 500: 7650/250/100 | 1000: 6012/1000/60 || v1 125: 4800/875/90 | 2000: 4325/333/127) | yes |
| One scale can be asked for all voices (480.0 for both); a scale that is no number is refused with a sentence | yes |
| "What plays" leaves the muted voice and the muted note out (a chord-seq of one note is left); "Everything" writes all three notes as a multi-seq | yes |
| When no note would be in the file it is refused with a sentence, and a file of that name stays as it was | yes |
| An instance is known by its ending `.omi` or, without one, by what it says; a bach.roll text is not taken for one. The file windows offer: *.txt;*.llll;*.mid;*.midi;*.smf;*.omi;*.sdif;*.musicxml;*.mxl;*.xml | yes |
| The one reader for every kind of file takes it: "two voices: an OpenMusic multi-seq: 2 voices, 8 notes. OpenMusic's scale: voice 1 48 EDO_# (480.0); voice 2 12 EDO_# (2)." | yes |
| An instance is imported into a project as a snippet of two voices, and each voice still knows its scale when the snippet is opened | yes |
| After a note is added, the snippet kept and the project opened again, the scales are still there and the export writes them as they were found, with the new note | yes |
| What OpenMusic wrote, read and written again by Maket: the lists of both chord-seqs (pitches, onsets with the end, durations, velocities, offsets, channels, legato, scale) are the same, letter for letter | yes |
| Joost's own two examples, when they lie in `Temp/from Joost` (`S1_harmonie_chordseq.omi`, `multiseq-example.omi`): not there on this machine (they are not in the repository): nothing to read | yes |
| Two files are left in `Temp/written by Maket` to open in OpenMusic: `OpenMusic instance of 10b by Maket - 1 chord-seq.omi` (four chords of four notes, with quarter and eighth tones; scale 8); `OpenMusic instance of 10b by Maket - 2 multi-seq.omi` (a rising line in eighth tones on scale 480.0 over four bass notes on scale 2) | yes |

## 53. SPEAR analyses (stage 10c)

SPEAR keeps a sound as partials: lines of frequency and amplitude over time. Maket reads its two text formats and its SDIF files, and turns the partials into notes in one of three ways that come from Mikrolab: a note for each partial, a partial cut where its pitch moves on, or a chord every so many milliseconds. A note gets its pitch by the project's standard pitch, a glide when its partial moves, its velocity from the partial's loudest point and the course of its amplitude as the curve of slot 2. A roll is written as SPEAR's partials text. What SPEAR makes of that file is tried by hand.

| Check | Result |
|---|---|
| SPEAR's text format by partials is read: four partials, 195 points, a point every 10 ms, 2.39 s long | yes |
| The text format by frames gives the same four partials, put together from the frames by their index | yes |
| An SDIF file with 1TRC frames, as SPEAR writes them, gives the same four partials | yes |
| SDIF frames of the kind RBEP are read too; a partial that is absent for more than two frames and comes back is two partials; a text that is no analysis, and one that is cut short, are refused with a sentence | yes |
| A note for each partial: the steady one on its pitch, the rising one with a glide of a whole tone, the one that jumps with a glide to its second pitch (500: 6900/1010/127 | 1000: 7602/510/85~200 | 2000: 8321/400/98~165) | yes |
| The short soft partial (30 ms long, 66 dB under the loudest) is left out as too soft, and all of it is told: "a SPEAR analysis (text, partials) of 4 partials, read as 3 notes. 2 with a glide, 1 with a level curve in slot 2. Left out: 1 too soft." | yes |
| The partial of 440 Hz stands on 6900 cents at a standard pitch of 440 Hz, without a glide; the loudest point of the whole analysis is velocity 127; a partial lasts one frame longer than its points span | yes |
| Its amplitude, which rises and falls, is the curve of slot 2: at the top where the partial is loudest, 6 dB under it (a tenth of the height lower) at half the amplitude, at the bottom at both ends; 101 points are thinned to 15 | yes |
| The partial that rises evenly by a whole tone is a note on its first pitch with a straight glide of 200 cents: 51 points are thinned to the two that matter. It is 20 dB softer than the loudest: velocity 85. Its amplitude does not move, so it gets no curve | yes |
| At a standard pitch of 442 Hz the same 440 Hz stand at 6892.15 cents, so that the note sounds at 440 Hz as the partial did | yes |
| Without glides every note stands on the mean pitch of its partial, weighted by loudness, as in Mikrolab (500: 6900/1010/127 | 1000: 7702/510/85 | 2000: 8404/400/98) | yes |
| With the limits widened (10 ms, -70 dB) the short soft partial is a note too, 66 dB under the loudest: velocity 8 | yes |
| With the softest at -15 dB the two partials that lie lower are left out and counted | yes |
| "At most one note" keeps the strongest partial (the loud one at 440 Hz) and counts the two that go | yes |
| When the limits leave no note it is refused with a sentence that says how many were too short and too soft | yes |
| "Cut where the pitch moves on": the partial that jumps by 165 cents is two notes of 200 ms, each on its pitch; the steady one stays whole (500: 6900/1010/127 | 1000: 7602/240/85~92 | 1240: 7698/250/85~96 | 2000: 8321/200/98 | 2200: 8486/200/98) | yes |
| The partial that rises a whole tone becomes two notes that follow each other without a gap, a new one when the pitch has left the mean so far by more than half a semitone; its last piece of 20 ms is shorter than the limit and is left out | yes |
| "A chord every 500 ms": what sounds at each moment is a chord of that length, each note on the pitch and at the loudness its partial has just then; where the loud partial begins and ends it lies under the limit and is not in the chord (1000: 6900/500/127 7602/500/85 | 1500: 7802/500/85 | 2000: 8321/500/98) | yes |
| With one note to the chord the loudest partial of each moment is taken | yes |
| A roll is written as SPEAR's partials text: its four header lines, then for every note a line with its number, points, start and end, and a line of points every 10 ms | yes |
| Read again as an analysis: the steady note is a partial of 440 Hz whose loudest point is 0.1, the gliding one runs from 660 Hz a whole tone up at a tenth of that amplitude (on its way within the 5 cents a thinned glide may lie off) | yes |
| And turned into notes again the three notes are back with their pitches, glides and velocities, a frame longer each (500: 6900/1020/127 | 1000: 7602/520/85~200 | 2000: 8321/410/98~165) | yes |
| A note of velocity 127 on 6900 cents is written at the project's standard pitch (442 Hz) with amplitude 0.1; one of velocity 64, 30 dB lower; a muted note only with "Everything"; a name in slot 1 is counted as left out | yes |
| When no note would be in the file it is refused with a sentence | yes |
| A SPEAR text is known by its first line, though it is a `.txt` file like a bach.roll text, and an SDIF file by its ending or its first letters; a bach.roll text is not taken for one | yes |
| The one reader for every kind of file takes all three and gives the same three notes from each | yes |
| The choices for SPEAR (the way, glides, the two limits, the most notes, the chord's step) are kept with the choices of an import and read again; the standard is a note for each partial, with glides, 50 ms, -60 dB, 1000 notes | yes |
| An analysis is imported into a project as a snippet of one voice, "Partials": pitches by the project's standard pitch (442 Hz), the level curve and the glide kept with the notes | yes |
| Imported with the choices "a chord every 250 ms" and -40 dB the same analysis is a row of six chords of that length, the first where the loud partial has risen over the limit | yes |
| "Update from file" reads the analysis again with the choices of its import: the new low partial is there, as chords of 250 ms | yes |
| Joost's own analysis, when it lies in `Temp/from Joost` (`Ab_low_001 (partials).txt`, `Ab_low_001 - EI.sdif`, `Ab_low_001 - RF.sdif`): not there on this machine (it is not in the repository): nothing to read | yes |
| The three notes of the analysis (6900, 7702 and 8404 cents) over three voices: the span from the lowest to the highest note is cut in three bands of equal width in pitch, "Partials 1" holds the highest band, "Partials 3" the lowest; with one voice it is "Partials" as before | yes |
| Over two voices the upper band holds two notes and the lower one; over sixteen there are sixteen voices, thirteen of them without a note (a band that holds nothing keeps its voice) | yes |
| The way with chords over four voices: the same 19 notes at the same 14 moments, each note in the voice of its band | yes |
| The number of voices is kept with the choices of the import (and so with a preset and for "Update from file"); left alone it is 1 | yes |
| A file is left in `Temp/written by Maket` to import in SPEAR as text partials: `SPEAR partials of 10c by Maket - harmonic series.txt`, eight partials of a harmonic series on 110 Hz that enter one after the other, the lowest swelling and fading, the highest gliding down an octave (8 partials, 2508 points, 4) | yes |

## 54. The bach shelf (stage 10d)

A shelf file is read into the library, each roll on it a note snippet, and note snippets are written as a shelf for a `bach.shelf` in Max. The shelves read here are written out in the checks in the form bach's own code gives one. Whether Max reads what Maket writes is tried by hand.

| Check | Passed |
|---|---|
| A shelf as Max writes it (a dictionary as JSON, the names first, each list under `name_0000000000` with `name_count`): four names, in the shelf's own order, a name with a space among them | yes |
| A real number stands in the file as a marker and the two halves of its 64 bits (low half first): 6050.0, 0.5 and 4000.0 come back to the last bit | yes |
| A pitch name is a pitch (`C5` is 6000 cents), a text with a space and brackets is one symbol (`gain (dB)`), the header's names and clefs are read as from a text file | yes |
| The atoms by bach's rules: a backtick makes a symbol of what follows (`` `1 ``, `` `C5 ``, `` `[x] ``), `1/4` is a fraction, `nil` an empty list and `null` nothing, a bracket inside an atom opens or closes a list (`[1` `2]`), a text with a space is one symbol, and the marker of bach's older versions is read alike (-0.25) | yes |
| Refused, each with a sentence: a list that is closed and was never opened, one that is never closed, a JSON file without the shelf's list of names, a text that is no JSON, a file that is cut off | yes |
| A list as Max atoms, as bach hands one to a dictionary: brackets as the symbols `[` and `]`, a whole number as it is, a real number as the marker and two whole numbers, a fraction and a pitch as symbols, a backtick before a symbol that would read as something else (`7`, `nil`, `[b]`) and none before one with a space ("roll" "[" "a" 1 "_x_x_x_x_bach_float64_x_x_x_x_" 0 10716446 ...) | yes |
| The file, letter for letter: the names first, then each list on one line under its name and a ten-digit number, then how many such lines it has | yes |
| A roll of 700 notes is 13825 atoms: written 4096 to a line (4 lines), read back as the same list | yes |
| A shelf has each name once: a second "phrase" becomes "phrase 2", a snippet without a name "untitled" | yes |
| Two rolls with two voices, a microtone, a glide and a curve, written as a shelf and read again: each is the same roll, to the letter of its bach.roll text | yes |
| A shelf with two rolls, a bach.score that holds no note and a plain list: the two rolls come out, the empty score and the list are passed over and named ("a bach shelf of 4 items: 2 rolls. Passed over: 2 items that are no rolls (a score: a bach.score without a note; numbers: it begins with `1`)."). (A score with notes comes in as a roll since stage 11a.1: section 56) | yes |
| A shelf is known by its list of names, another JSON file and a bach.roll text are not taken for one; one roll is read by its name; a name the shelf does not hold, and a shelf without any roll, are refused with a sentence | yes |
| The fault Joost found on 20 Dec 2026: an engine chosen in the import window for a voice without a name. Such a project is written so that it opens again (the choices for single voices as a list of pairs). A project the earlier Maket wrote with the empty name as a key, and a snippet's file with the same, are read with that entry mended, written anew, and open without a remark from then on; the unreadable file is kept as `project before repair.json`. A project.json that cannot be read at all is refused with the reason and left untouched | yes |
| Import of a shelf into a project: each roll is a note snippet under its name on the shelf ("opening", "second phrase" with 2 voices and 7 notes), and the remark names what was passed over | yes |
| The choices of the import window count for every roll of the shelf alike (here: every voice on the synth), and are kept with each snippet | yes |
| Stage 11a: a roll of the shelf that is not ticked in the import window is left on the shelf (of "opening" and "second phrase" only the second comes in, and the remark names the other); which rolls were ticked is not kept with the choices made last nor in a preset | yes |
| The project opened again still knows each snippet's name on the shelf. "Update from file" takes that roll from the changed shelf (7 notes become 10); a snippet whose name is gone from the shelf stays as it was, with a sentence | yes |
| Export of three note snippets as a shelf: each is on it as its bach.roll, to the letter; two snippets of one name are "opening" and "opening 2" | yes |
| With the curves "as ScAst reads them" each roll is written as File > Export writes it with that choice (slot 2 from 0 to 127); with no snippet chosen nothing is written, with a sentence | yes |
| Joost's own shelves, when they lie in `Temp/from Joost` (any `.json` file a bach.shelf wrote): `Doodsbed - priem-harmonie snippets v1e.json`: a bach shelf of 4 items: 4 rolls. 176 notes in all; written and read again each roll is the same | yes |
| A file is left in `Temp/written by Maket` to load in a bach.shelf in Max (message `read`): `bach shelf of 10d by Maket.json`, three rolls: "opening" and "second phrase" (flute and viola, the viola with a glide and a curve in slot 2) and "harp line" (eight notes rising in steps of 175 cents) | yes |

## 55. The bars from the markers; markers copied and pasted (stage 11a)

The bars are worked out from the markers with a role, by the rules of bach.quantize's own code for `auto` (the tempi set from the bar lines, one measure between two bar lines). Whether bach.quantize gives the same bars is seen in stage 11b, on Joost's examples.

| Check | Passed |
|---|---|
| The beats of a metre are bach's: quarters in 3/4, halves in 2/2, two dotted quarters in 6/8, two quarters in 4/8, 3+2 in 5/8, 3+4 in 7/8, the groups of 2+3/8; and the note value its tempo is counted in (a quarter in 3/4, a dotted quarter in 6/8 and 5/8, an eighth in 7/8 and 2+3/8) | yes |
| A time signature 3/4 at 1000 ms and bar lines at 4000 and 6400, the last note ending at 9000: five bars. Each marker begins one; a bar of the first bar's length is laid before the first marker (it begins before 0); the last bar line's bar is as long as the tempo before it says, and one more bar of that length reaches past the last note (1:-2000-1000 2:1000-4000 3:4000-6400 4:6400-8800 5:8800-11200) | yes |
| The tempo of a bar is what makes its metre fill it: three quarters in 3000 ms are a quarter at 60, in 2400 ms at 75. The beats stand evenly in the bar (4000(1/4) 4800(1/4) 5600(1/4)), and the metre is named at the first bar only while it stays the same | yes |
| The bar at a time and the bar a marker begins are found, and a marker's bar is told in a line ("Bar 3 of 5: 3/4, 1/4 = 75, 2400 ms"). A roll without a bar line or a time signature has no bars | yes |
| A first bar line that stands closer to the start than a fifth of a beat gets no bar before it: its bar begins at 0. Before any time signature the metre is 4/4; a time signature counts from its marker on and is named where it changes. A bar line and a time signature on one place begin one bar, not two (1:0-3000 2:3000-6000 3:6000-8000 4:8000-10000 5:10000-12000) | yes |
| A measure-division marker begins a beat: one in a 4/4 bar cuts it into two halves, wherever it stands. Subdivision markers that give the divisions unequal counts (2 and 3 in a 5/8 bar) make the metre one in groups, 2+3/8, with beats of a quarter and a dotted quarter; counts that do not fit the metre (2 and 3 in 4/4) are dropped, as bach.quantize drops them by default | yes |
| The bar of the last bar marker has no bar line to end it: it takes the tempo of the bar before it, or of a tempo marker that stands in that bar (an eighth at 60 makes a 4/4 bar of 8000 ms). A single time signature gives bars at a quarter = 60, or at the tempo of a tempo marker before it (1:0-2000 2:2000-4000 3:4000-6000 4:6000-8000) | yes |
| A tempo typed for a bar moves the bar line that ends it, alone: 90 for the 3/4 bar at 1000 ms puts the next bar line at 3000; "1/8 = 120" counts in eighths. Refused with a sentence: the last bar line's bar, a tempo that would carry the bar past the bar line after the next, and what is no tempo | yes |
| The selected markers are copied with their roles and values and pasted with the first at a time and the others at their distances, or at the times they were copied from (into another roll too). A name the roll already has is made unique, a marker without a name stays without. Markers are deleted together, found by their role, and a bar line is added in one step. Written to a bach roll file and read back, the pasted markers draw the same bars | yes |
| The bars of Joost's rolls follow one another without a gap from before the first note to past the last, and every bar marker begins one. Doodsbed: 36 bars (35 begun by a marker), 3/4, a quarter from 18.5 to 67.8. Bult: 37 bars (36 begun by a marker), 4/4, a quarter from 9.6 to 108.9. Draaikolk: 25 bars (18 begun by a marker), 4/4, a quarter from 85.2 to 387.3. Capriccio nazin: 24 bars (8 begun by a marker), 4/4, a quarter from 70.2 to 207.6. | yes |

## 56. A bach.score turned into a roll (stage 11a.1)

Maket works in proportional time, so a bach.score comes in as a roll: every chord at the time bach gives it when it plays the score, tied notes as one note, grace chords before their beat, the bars and tempi kept as markers (which the roll draws since stage 11a). The rules are read from bach's own code. The scores of these checks are written by hand in the form bach saves, but one: the score of bach's own help file for `bach.score2roll`.

| Check | Passed |
|---|---|
| A voice of two measures, 4/4 at a quarter = 60 and 3/4 at 120: a duration is a part of a whole note, and a whole note lasts 240 / tempo seconds. A rest takes its time and leaves no note; two tied notes are one note (0:6000/1000 1000:6200/1000 3000:6400/1000 4000:6500/1500). The clef, the name of the voice and the velocities are kept. The bars come as markers (0 timesig, 0 tempo, 4000 timesig, 4000 tempo, 5500 barline), and the roll draws the same two bars from them, 4/4 at 60 and 3/4 at 120 (the bar line that closes the last measure opens a bar of its own after the music, as every last bar marker of a roll does) | yes |
| What was done is told in one line ("A bach.score of 1 voice and 2 measures, turned into a roll: 4 notes, 1 tie joined; 2 tempi. The bars are kept as markers.") | yes |
| The levels of the rhythmic tree (beams, a triplet) and what bach notes about them (`leveltype`, `tupletinfo`) are passed through: the chords keep their written durations, a triplet eighth is 1/12. Grace chords take their time before the chord they lead to: each an eighth of its written value times bach's grace note equivalent (1/64), so two grace eighths at a quarter = 60 are 62.5 ms each (0:6000/333 333:6200/333 667:6400/333 875:7000/62 938:7100/62 1000:7200/1000). An articulation is left behind and counted | yes |
| Grace chords that would need more time than the chord before them has are pressed together into nine tenths of it, so that they never begin before it | yes |
| A tempo marked to move towards the next one (60 to 120 over a 4/4 bar): the time a whole note takes changes evenly, as in bach, so the bar lasts 3000 ms and its second half begins at 1750 (0:6000/1750 1750:6100/1250 3000:6200/1000 4000:6300/1000). A tempo in another note value (a dotted quarter = 40 is a quarter = 60) and a tempo that begins inside a measure (0:6000/1500 1500:6100/750). A score without a tempo plays at a quarter = 60, as in bach | yes |
| Ties: a chain of three notes over a bar line is one note of their whole length; in a chord only the tied note goes on; a tie does not reach over a rest, and a tie with no note of its pitch after it is left and counted (0:6000/2500 0:6400/1000 1000:6700/1500 3000:6700/1000) | yes |
| The score of bach's own help file for bach.score2roll, as bach saved it (two voices, tuplets of three and of five, chains of ties): voice 1 0:6950/1000 0:7900/1000 3000:5550/200 4000:7350/1333 5000:6500/1667 6667:7350/1333; voice 2 0:7200/800 800:5750/800 1600:6600/1600 2400:5100/800 2400:5900/1600. The score's own markers are kept, the one tied to a place in a measure (voice 1, measure 1, after 3/10) at the time of that place (0 timesig, 1200 marker 1, 3080 foo, 4000 barline, 8000 barline). The second voice has one measure where the first has two: the bar markers follow the first voice, and the remark says so | yes |
| The roll made from a score is a roll like any other: written as a bach.roll text and read back it holds the same notes and markers | yes |
| A bach.score comes in through every door a bach.roll has: a text file read as a roll file (File > Open, File > Import), an item of a bach shelf ("a bach shelf of 2 items: 2 rolls. Of them 1 is a bach.score, turned into a roll (a score)."), and into a project as a note snippet, where the stored roll holds the notes and the bar markers | yes |
| Joost's own scores in `Temp/from Joost`, `Temp/scores` and `Temp/quantise examples` are turned into rolls, each laid beside the roll it was quantized from where that is there. `voorzin_score_v1a.txt`: 18 voices, 19 measures, 246 notes (107 ties joined), 1 grace chords, 28 tempi (27 moving), 57.1 s. Beside `voorzin_score_v1a_roll.txt` (232 notes): half of the notes stand within 102 ms of a note of the roll, nine in ten within 338 ms, the farthest 962 ms (with the first notes laid on each other: the score begins 0 ms later than the roll). `1s - strong pulse (accelerando) v1b.txt`: 1 voices, 12 measures, 20 notes, 10 tempi, 19.5 s. `1s - strong pulse (accelerando).txt`: 1 voices, 13 measures, 20 notes, 10 tempi, 20.2 s. Beside `1r - strong pulse (accelerando).txt` (20 notes): half of the notes stand within 9 ms of a note of the roll, nine in ten within 30 ms, the farthest 62 ms (with the first notes laid on each other: the score begins 2532 ms later than the roll). `2s - irregular rhythms v1b.txt`: 1 voices, 14 measures, 37 notes (15 ties joined), 13 tempi, 40.1 s. `2s - irregular rhythms v1c.txt`: 1 voices, 14 measures, 37 notes (15 ties joined), 13 tempi, 40.1 s. `2s - irregular rhythms.txt`: 1 voices, 14 measures, 37 notes (15 ties joined), 0 tempi, 32.5 s. Beside `2r - irregular rhythms.txt` (37 notes): half of the notes stand within 248 ms of a note of the roll, nine in ten within 973 ms, the farthest 1525 ms (with the first notes laid on each other: the score begins -626 ms later than the roll). `3s - chords (mu32 - policy divisions).txt`: 1 voices, 5 measures, 49 notes (223 ties joined), 1 grace chords, 6 tempi, 9.4 s. Beside `3r - chords (mu32 - policy divisions).txt` (49 notes): half of the notes stand within 0 ms of a note of the roll, nine in ten within 125 ms, the farthest 125 ms (with the first notes laid on each other: the score begins 0 ms later than the roll). `4s - independent voices.txt`: 4 voices, 36 measures, 201 notes (216 ties joined), 34 tempi, 183.8 s. Beside `4r - independent voices.txt` (201 notes): half of the notes stand within 121 ms of a note of the roll, nine in ten within 397 ms, the farthest 596 ms (with the first notes laid on each other: the score begins 2672 ms later than the roll). `5s - long glissandi.txt`: 15 voices, 7 measures, 25 notes (34 ties joined), 5 tempi, 9.6 s. Beside `5r - long glissandi.txt` (18 notes): half of the notes stand within 43 ms of a note of the roll, nine in ten within 107 ms, the farthest 145 ms (with the first notes laid on each other: the score begins 648 ms later than the roll) | yes |

## 57. The quantizer, first part (stage 11b)

The notes of a roll are fitted into the bars its markers draw, by the method of bach.quantize as read from its code: every beat of a bar is a box, the voice is cut where something changes, and in each box all pieces become multiples of one smallest unit from the list. In the rows a measure is written as its pieces: `1/4 6000` a quarter with the pitch in cents, `r1/8` a rest, `~` a tie to the next piece, `g` a grace chord.

| Check | Passed |
|---|---|
| A bar of 4/4 that lasts 2000 ms, played a little beside the grid, with bach's own smallest units (`dynamic [ 1/16 1/12 ] 10 [ 1/16 1/24 ] 15 [ 1/32 1/24 ]`): measure 1 is `1/4 6000 | 1/8 6200 | r1/8 | 1/12 6400 | 1/12 6500 | 1/12 6700 | 1/4 7200`, measure 2 `1/4 7100~ | 1/4 7100 | r1/4 | r1/4`. The tempo of the bar is worked out from its length (a quarter = 120). The beat with three notes takes triplet eighths, the others stay plain: each beat has one unit, and more events in a beat call for the finer list | yes |
| What was done is told: "Quantized: 1 voice in 2 measures, 7 notes. 5 beginnings were moved, by 5.0 ms on average and at most 10.0 ms (bar 1). Smallest units: 1/16 in 1 beat, 1/24 in 1 beat. 1 tempo written." | yes |
| A note that begins or ends closer to the edge of a beat than a fifth of the smallest unit is laid on the edge (bach's box edge threshold): the note played 10 ms before the bar line begins measure 2, and no sliver of it is left in measure 1. A note that lasts over two beats is two pieces with a tie. The beginnings of the notes, as measure:place: 1:0 1:1/4 1:1/2 1:7/12 1:2/3 1:3/4 2:0 | yes |
| The result is written as a bach.score: measures with their time signature and tempo (`[ [ 4 4 ] [ [ 1/4 120 ] ] ]`), chords with their lengths as parts of a whole note, rests, ties, and every note with its velocity, slots and breakpoints. Read back as a roll (stage 11a.1) the notes stand on the grid: 0/500 500/250 1000/167 1167/167 1333/167 1500/500 2000/1000. The voice's name and clef, the slots and the markers that are no bar markers are kept; the bars are markers again | yes |
| The smallest units are typed as in bach: a plain list (`1/8 1/12`), or `dynamic` with lists and the numbers of events for each whole note between them (`dynamic [ 1/8 1/12 ] 10 [ 1/32 1/24 ]`: below 10 events the first list, else the second). Round and square brackets both read. A wrong word is refused with a reason ("`triplets` is no smallest unit. Write parts of a whole note, such as `1/16 1/12`, or `dynamic [ 1/16 1/12 ] 10 [ 1/32 1/24 ]`.") and changes nothing. What stands at the start is bach's own: `dynamic [ 1/16 1/12 ] 10 [ 1/16 1/24 ] 15 [ 1/32 1/24 ]` | yes |
| With eighths as the only unit the beat of three notes has two lines for three notes: `1/4 6000 | 1/8 6200 | r1/8 | 1/8 6400 | g 6500 | 1/8 6700 | 1/4 7200`. The note that gets no length is kept as a grace note before the next one, and counted in the line of facts (stage 11c brings the other ways to treat such notes) | yes |
| The two ways of searching, on a beat of 1000 ms whose first note lasts 340 ms (nearly a third) and whose other notes are plain sixteenths: greedy stays with the unit that suits the first note best, the triplet (`1/12 6000 | g 6200 | 1/12 6400 | 1/12 6500`); exhaustive weighs the whole beat and takes sixteenths (`1/16 6000 | 1/16 6200 | 1/16 6400 | 1/16 6500`) | yes |
| A roll without bars is not quantized, and says what to do: "The roll has no bars yet. Draw them first: a marker with the role "time signature" where the music begins, and a "bar line" marker at every bar." | yes |
| Joost's examples, each roll quantized with bach's own smallest units and laid beside the score bach.quantize made of it: how many of the note beginnings of bach's score stand in the same measure at the same place in Maket's. `1` (strong pulse (accelerando)): greedy 19 of 20, exhaustive 20 of 20. `2` (irregular rhythms): greedy 18 of 35, exhaustive 21 of 35; greedy 29 of 35 with the notes 0.2 % earlier, 31 of 35 with the notes 0.3 % earlier. `3` (chords (mu32 - policy divisions)): greedy 6 of 7 (Maket has 8 beginnings), exhaustive 6 of 7 (Maket has 8 beginnings). `4` (independent voices): greedy 76 of 177 (Maket has 178 beginnings), exhaustive 71 of 177 (Maket has 178 beginnings); greedy 147 of 177 with the notes 0.2 % earlier, 129 of 177 with the notes 0.3 % earlier. `5` (long glissandi): greedy 18 of 18, exhaustive 18 of 18. Example 1 is the one this stage is held to (all but one at most); its first measure begins 2532 ms before the roll, as in bach's score. Examples 2 and 4: bach's score stands earlier and earlier against the bars as the piece goes on (in example 2 some 30 ms in its fourth measure, 100 to 200 ms in its thirteenth; Joost made the score again in bach on 20 Dec with bach's own settings and it came out the same). Maket lays each note on the line nearest to where it was played, so the two cannot agree there; the trials with the notes of the roll a little earlier show that this drift is what parts them | yes |

## 58. The quantizer, second part (stage 11c)

The rest of bach.quantize's settings, each by bach's own rule as read from its code: the search and its order, what happens to pieces too small for the grid, grace notes, voices kept together, and the tempi. The rolls of these rows have bars of 4/4 that last 2000 ms, so a quarter is 500 ms and a sixteenth 125 ms; a played length is written in ms.

| Check | Passed |
|---|---|
| The three searches of bach. A beat played as 135, 195 and 170 ms with the units `1/16 1/12`: *greedy* takes for the first piece what suits it best (a sixteenth, 125 ms) and goes on from there, each next piece judged with the error left behind: `1/16 6000 | 1/8 6200 | 1/16 6400`. *Exhaustive* walks through all ways and keeps the one whose lengths differ least from the played ones: `1/12 6000 | 1/12 6200 | 1/12 6400`. *Exhaustive, greedy first* walks the same ways in greedy's order and ends with the same | yes |
| The order in which the pieces of a beat are taken (bach's quantization priority) decides which piece carries the error. A note, a rest, a note and a note of 95, 95, 95 and 215 ms on thirty-seconds: *linear* `1/16 6000 | r1/32 | 1/16 6200 | 3/32 6400`; *notes first, decreasing* takes the longest note first and the rest last: `1/16 6000 | r1/16 | 1/32 6200 | 3/32 6400`; *backwards* `1/16 6000 | r1/32 | 1/16 6200 | 3/32 6400`; *rests first, increasing* `1/32 6000 | r1/16 | 1/16 6200 | 3/32 6400` | yes |
| The width of the search (bach's approxwidth, 2 at the start) is how many multiples of a unit are tried on each side of the nearest one. With 0 the pieces above could only be 2, 2, 2 and 3 thirty-seconds, which is one too many for the beat: no way fills it, the shortest piece is given up and it is tried again: `g 6000 | r3/32 | 1/16 6200 | 3/32 6400`. The line of facts says so: "In 1 beat no way filled the grid until the shortest pieces were given up." | yes |
| A piece shorter than the small notes threshold (bach's durthresh: 5 % of the smallest unit, here 6.25 ms) is given up before the search. A note of 5 ms between notes of 240 and 255 ms, on sixteenths; what becomes of it is the small notes policy. *Make grace notes* (at the start): `1/8 6000 | g 6200 | 1/8 6400`. *Delete*: `1/8 6000 | 1/8 6400`, and the line of facts counts it ("1 note was too short for the grid and is gone"). *Merge*: the note sounds with a neighbour, chosen by the merging policy: to the smallest neighbour `1/8 6000 6200 | 1/8 6400`, to the previous `1/8 6000 6200 | 1/8 6400`, to the next `1/8 6000 | 1/8 6400 6200`, to the biggest `1/8 6000 | 1/8 6400 6200`, to both `1/8 6000 6200~ | 1/8 6400 6200`. Its time goes to the same neighbour under every policy | yes |
| The thresholds are per cents of the smallest unit of the beat. A note of 2 ms is below the grace notes threshold (2.5 % of a sixteenth, 3.1 ms): it never becomes a grace note, also with the policy at grace notes: `1/8 6000 | 1/8 6400`; with that threshold at 0 it does: `1/8 6000 | g 6200 | 1/8 6400`. A note of 60 ms with the policy at delete gets a sixteenth while the small notes threshold stands at 5 %: `1/8 6000 | 1/16 6200 | 1/16 6400`; with the threshold at 50 % (62.5 ms) it is given up before the search: `1/8 6000 | 1/8 6400` | yes |
| With the policy at grace notes the search may give a piece no length where that is the nearest (bach's own way at the start). Notes of 190, 60 and 250 ms on sixteenths: the first is nearest to an eighth, and then nothing is left for the second: `1/8 6000 | g 6200 | 1/8 6400`. With *try to avoid grace notes* every piece must get a length: `1/8 6000 | 1/16 6200 | 1/16 6400`. Where that cannot be (five notes in a beat that holds two eighths) the shortest pieces are given up one by one until the rest fits: `g 6000 | 1/8 6100 | g 6200 | 1/8 6300 | g 6400` | yes |
| Which pieces without length are dropped at once is bach's "discard grace chords when". A note of 50 ms begins 10 ms before a quarter ends and outlasts it by 40 ms; on eighths neither of its two pieces finds room. *Each note has a tie* (at the start): in the first piece both notes are tied to something, the second is tied back to the first, so both are dropped and the note is gone: `1/4 6000` (counted: 1 note gone). *Never*: `1/4 6000 | g 6200`. *Tied to the next*: the first piece is kept, since the quarter in it is not tied on: `1/4 6000 | g 6200`, and so it is with *tied to the previous*: `1/4 6000 | g 6200`. A rest without length is always dropped | yes |
| Two voices play a note together at 330 ms. Each voice by itself: the first has two notes in the beat and takes triplets, the second has three and takes sixteenths, so the two notes that sounded together stand apart (at 1/6 and at 3/16): `1/6 6000 | 1/12 6200` and `1/16 7000 | 1/8 7100 | 1/16 7200`. With *preserve synchronicities* all voices are cut as one and share the unit of each beat: `3/16 6000 | 1/16 6200` and `1/16 7000 | 1/8 7100 | 1/16 7200` | yes |
| One tempo for each bar (bach's "from barlines", at the start). Bars of 2003, 2003 and 1999 ms. A tempo is rounded to two decimals, down when the score runs ahead of the bars and up when it runs behind, so that the rounding does not add up (bach's compensation *at each measure*): 1: 1/4 = 119.82, 2: 1/4 = 119.83, 3: 1/4 = 120.06; after three bars the score ends 0.16 ms beside the last bar line. With the compensation *at tempo change* a tempo is written only where the bars change length: 1: 1/4 = 119.82, 3: 1/4 = 120.07 (0.16 ms beside) | yes |
| The decimals of the tempi can be set. With none: 1: 1/4 = 120, 2: 1/4 = 119, 3: 1/4 = 121, and the line of facts tells what the rounding costs: "3 tempi written; by their rounding the score ends 4.7 ms earlier than the bars." | yes |
| The other ways with tempi. *From divisions*: one tempo for each beat, which shows where a "measure division" marker cuts a bar unevenly (the second bar, cut at 2900 ms in two halves of 897 and 1106 ms): 1: 1/4 = 119.82, 2: 1/4 = 133.78, 2+1/2: 1/4 = 108.49, 3: 1/4 = 120.07; in the score a tempo inside a measure is written with its place. With the compensation *at each division* every beat is rounded against the drift: 1: 1/4 = 119.82, 1+1/4: 1/4 = 119.83, 1+1/2: 1/4 = 119.82, 2: 1/4 = 133.77, 2+1/2: 1/4 = 108.5, 3: 1/4 = 120.07, 3+1/4: 1/4 = 120.06. *From tempo markers*: only what the roll's tempo markers say, at their place (3+1/4: 1/4 = 90). *None*: the score has no tempo at all | yes |
| All settings together go into a set that can be kept under a name, as names and values: `{"units": "1/8 1/12", "algorithm": "exhaustive greedy first", "priority": "rests first decreasing", "approximation width": 3, "most tries": 0, "small notes threshold": 7.5, "box edge threshold": 20.0, "small notes": "merge", "merging": "to biggest", "avoid grace notes": true, "discard grace notes": "tied to next or previous", "grace notes threshold": 2.5, "preserve synchronicities": true, "tempi": "from divisions", "tempo compensation": "at each division", "tempo digits": 1}`. Read back they are the same. A value that is none of the choices is passed over and the setting stays as it was; a name that is not known is passed over too. What differs from bach's own settings at the start can be said in a line: "units 1/8 1/12, exhaustive greedy first, rests first decreasing, width 3, small notes below 7.5 %, small notes: merge, merging to biggest, grace notes avoided, grace notes dropped: tied to next or previous, voices kept together, tempi from divisions, compensation at each division, 1 decimals" | yes |
| Sets of settings are kept under a name in one file for all projects (`quantize sets.json`, beside the Edition memory), in the order of their names. The same name again (capitals aside) takes the place of the first; a set can be removed; a file that holds no sets gives none. Kept and read back: fine grid, slow MUSIC | yes |

## 59. MusicXML out and in, and the engraved preview (stage 11d)

A quantized roll is written as MusicXML for MuseScore, Dorico and Sibelius, and a MusicXML file comes in as a roll. The quantizer gives lengths as parts of a whole note; the note values, dots, ties, tuplets and beams are worked out when the file is written. In the rows about rhythm a measure is shown as its note values: `4` a quarter, `8.` a dotted eighth, `r4` a quarter rest, `~` a tie to the next, `(3:2 8 8 8)` three eighths in the time of two. The rolls of the other rows have bars of 4/4 that last 2000 ms, so a quarter is 500 ms.

| Check | Passed |
|---|---|
| Plain values: a quarter, two eighths and a half note are written as such (`4 8 8 2`); a note that lasts two whole beats is one half note, a whole bar one whole note (`1`); a note that ends inside the next beat is cut at the beat and tied, so that every beat can be read (`4~ 8 8 r4 4`); a silent bar is a whole-measure rest | yes |
| Inside a beat: a dotted eighth and a sixteenth (`8. 16 8 16 16 2`); five sixteenths are no single value, so they are a quarter tied to a sixteenth (`4~ 16 8. 2`), seven thirty-seconds an eighth tied to a dotted sixteenth (`8~ 16. 32 4`): a value has one dot at most | yes |
| Tuplets, each within its beat: three triplet eighths, and a triplet quarter with an eighth (`(3:2 8 8 8) 4 (3:2 4 8) 4`); five in the time of four (`(5:4 16 16 16 16 16) 4`), six (`(6:4 16 16 16 16 16 16) r4`) and seven (`(7:4 16 16 16 16 16 16 16)`) | yes |
| Dotted beats: in 6/8 three eighths and a dotted quarter (`8 8 8 4.`), two dotted eighths in a beat without a tuplet (`8. 8. 4 8`), a note over both beats as one dotted half (`2.`); 5/8 counts 3+2 (`4. 4`) and a 2+3/8 bar 2+3 (`4 4.`) | yes |
| A small roll is written as a score-partwise of version 4.0 with one part and two measures. Middle C is C in octave 4. A note a quarter tone high has the alteration 0.5 and the accidental `quarter-sharp`, one an eighth tone low -0.25 and `natural-down`; the same altered note again in the measure gets no second accidental; a note over the bar line is two tied notes, the second without an accidental; the notes of a chord follow each other with `chord`. Told: MusicXML of 1 part and 2 measures: 8 notes as 9 note heads, 1 tie, 1 tempo. | yes |
| The accidentals by eighths of a tone have MusicXML's names, on a G from a double flat to a double sharp: flat-flat, flat-flat-up, three-quarters-flat, flat-down, flat, flat-up, quarter-flat, natural-down, none, natural-up, quarter-sharp, sharp-down, sharp, sharp-up, three-quarters-sharp, double-sharp-down, double-sharp; the alteration is written as a real number of semitones (-2, -1.75 ... 2), so that a program that plays the file has the exact pitch | yes |
| The dynamics slot is written as marks and hairpins: p, a crescendo to f, a diminuendo that ends in nothing (the mark `n`). Lyrics are syllables (`glo-`, `ri-`, `a`: begin, middle, end), the annotation is text over the staff. The name in slot 1 is written as text only when asked for, and then where it changes (`ord` once for two notes, then `flz`) | yes |
| A glide is written as glissando lines. A note that glides up a whole tone over two beats, begun on the second eighth, is an eighth on C, a quarter and an eighth, each at the pitch the glide has reached where it begins (a quarter of the way: C a quarter tone high; three quarters: D a quarter tone low), with a line from each to the next in place of a tie, and a last line to a small note without a stem on D, where the glide ends. A glide inside one beat is one note with a line to its end note. Without the choice for glides the same note is plain tied notes | yes |
| A voice with the clef FG is one part with two staves. Every note goes to the staff it lies on, also inside a chord (a low G on the lower staff and a G two octaves higher on the upper one, as bach's own MusicXML has them); middle C, just between the two, goes to the upper staff | yes |
| Two notes of the roll on the same pitch, the second struck while the first still sounds: the score has that pitch once at a time, a chord never holds the same note twice. The first note ends where the second is struck, and no tie leads into it. Read back: 0/1000/6000 1000/1000/6000 | yes |
| The tempi of the quantizer are written as metronome marks with the tempo a program plays (bars of 3/4 that last 1500 ms: a quarter = 120), in the first part | yes |
| Joost's example `1r - strong pulse (accelerando)`, quantized with the standard settings, is written as MusicXML of 1 part and 12 measures: 20 notes as 20 note heads, 5 tuplets, 12 tempi. Read back from the file it is a roll of 20 notes; 20 of them stand at the very time, with the very length and pitch, of a note of the quantized roll. The engraving library draws all 20 note heads of the file in 12 measures | yes |
| Joost's example `2r - irregular rhythms`, quantized with the standard settings, is written as MusicXML of 1 part and 14 measures: 37 notes as 50 note heads, 13 ties, 2 tuplets, 1 grace note, 13 tempi. Read back from the file it is a roll of 37 notes; 37 of them stand at the very time, with the very length and pitch, of a note of the quantized roll. The engraving library draws all 50 note heads of the file in 14 measures | yes |
| Joost's example `3r - chords (mu32 - policy divisions)`, quantized with the standard settings, is written as MusicXML of 1 part and 5 measures: 49 notes as 271 note heads, 222 ties, 1 tuplet, 1 grace note, 4 tempi. Read back from the file it is a roll of 49 notes; 38 of them stand at the very time, with the very length and pitch, of a note of the quantized roll (the others are in a chord whose ties pass over a grace note: the file joins them into one note, the quantized roll keeps the pieces). The engraving library draws all 271 note heads of the file in 5 measures | yes |
| Joost's example `4r - independent voices`, quantized with the standard settings, is written as MusicXML of 4 parts and 36 measures: 201 notes as 392 note heads, 125 ties, 44 tuplets, 36 tempi, 3 articulations and note heads, 56 glides as glissando lines. 11 glides have points between their starts and their ends: the score shows the pitch where a tied piece begins, not every point. Read back from the file it is a roll of 201 notes (56 of them glide); 201 of them stand at the very time, with the very length and pitch, of a note of the quantized roll. The engraving library draws all 448 note heads of the file in 36 measures | yes |
| Joost's example `5r - long glissandi`, quantized with the standard settings, is written as MusicXML of 11 parts and 6 measures: 18 notes as 51 note heads, 10 ties, 4 tuplets, 6 tempi, 6 dynamic marks, 4 hairpins, 11 glides as glissando lines. 11 glides have points between their starts and their ends: the score shows the pitch where a tied piece begins, not every point. Read back from the file it is a roll of 18 notes (11 of them glide); 18 of them stand at the very time, with the very length and pitch, of a note of the quantized roll. The engraving library draws all 62 note heads of the file in 6 measures | yes |
| All five of Joost's examples in `Temp/quantise examples` were there for these rows; their MusicXML files are in `Temp/written by Maket/MusicXML of 11d by Maket`, to open in Dorico and MuseScore | yes |
| bach's own MusicXML of the five examples (the `.musicxml` files beside Joost's scores) comes in with the bars, the tempi and every note where bach's score has them: `1s` 1 voice, 20 notes (the score: 20), 20 of them at the time and with the length the score gives them; `2s` 1 voice, 37 notes (the score: 37), no tempo in the file, so it comes in at a quarter = 120; `3s` 1 voice, 49 notes (the score: 49), 49 of them at the time and with the length the score gives them; `4s` 4 voices, 201 notes (the score: 201), 201 of them at the time and with the length the score gives them; `5s` 15 voices, 25 notes (the score: 25), 25 of them at the time and with the length the score gives them. bach writes its tempi with two decimals and, in these files, its pitches to the semitone and no glides, so times are held to a few parts in ten thousand and pitches to the semitone. A tie that passes through a grace note is one note, and a grace note tied to the note it leads to is one note that begins before the beat, as in bach | yes |
| Repaired on the way (a fault of stage 11a.1 that example 3 showed): bach writes a level of grace chords as `[ [ leveltype 32 ] g [ 1/8 ... ] ]`, the `g` after the level's type, and such a chord was read as a chord with a length of its own. It is a grace chord now: an eighth at a quarter = 60 stands 62.5 ms before the note it leads to, and that note is on its beat | yes |
| The engraving library built into Maket is Verovio 6.4.1. It turns the MusicXML of a small roll into a picture (SVG, 8070 characters) with its three notes and the quarter-tone sign; it says so plainly when its music fonts are not found ("The music fonts of the engraving library were not found in /…") or when a text is no MusicXML score; asked again after that, it draws the picture again | yes |
| The texts of the engraved picture (a tempo mark, a voice name, a syllable, words over the staff) are nested pieces of SVG text that the drawing of shapes does not lay out. They are taken out of the picture and written by Maket itself, each with its place and size; a sign of the music font, such as the little note of a tempo mark, is drawn from the shapes that come with the engraving library's fonts. Of a small roll: flute, la, * = 120, sul tasto (the star is the note of the tempo mark) | yes |
| A file as MuseScore writes it (an upbeat, a tempo of 90, two voices in one measure) comes in as a roll of one voice, every note at the time its measure, its place and the tempo give it (start/length/pitch): 0/667/6700 667/1000/6900 1667/1000/7050 2625/42/7400 2667/1333/7200 4000/667/7600 4667/2000/6000 4667/2000/6400 5333/1333/5500. The upbeat is as long as what stands in it; the two tied notes are one; the grace note takes a 64th before the note it leads to; the second voice of the last measure is in the same voice of the roll. Told: A MusicXML file from MuseScore 4.4.2 of 1 part and 4 measures, turned into a roll: 9 notes, 1 tie joined, 1 grace note placed before the beat, 1 note off the semitones, 1 glide, 3 dynamic marks (they also set the velocities), 2 syllables of lyrics; 1 tempo. The bars are kept as markers. The file has repeats: they are not played out, every measure comes once. Left behind: slurs. | yes |
| With the notes: the glissando is a glide to the pitch of the note it leads to (400 cents up); the dynamics are in the dynamics slot (`p`, a crescendo from the note where the hairpin begins `| <`, `f`) and set the velocities (50 under p, 88 under f); the lyrics are in the lyrics slot (`la- la`); the bars and the tempo are markers, so that the roll shows them and a later quantize finds them: 0 timesig 3 4, 0 tempo 1/4 90, 667 barline, 2667 barline, 4667 barline, 6667 barline | yes |
| A file as Dorico writes it comes in with a voice for each part. The clarinet in B flat, written a tone above what sounds, is brought to sounding pitch: 0/1000/7200 1000/1000/7500. The piano's two staves are one voice with the clef FG, the left hand (written after a `backup`) in the chord of the right: 0/2000/4800 0/2000/6400 0/2000/6700 2000/1500/6500. A tempo counted in dotted quarters (60) lasts 2000 ms a bar of 6/8; the second tempo, which stands in the piano part, counts for both. Words over the staff are kept as the annotation. Markers: 0 timesig 6 8, 0 tempo 3/8 60, 2000 barline, 2000 tempo 1/4 120, 3500 barline. Told: A MusicXML file from Dorico 5.1.51.2153 of 2 parts and 2 measures, turned into a roll: 6 notes; 2 tempi. The bars are kept as markers. 1 part is written at another pitch than it sounds: the roll has the sounding pitch. Left behind: articulations, slurs. | yes |
| A note keeps the letter the file wrote it with: C sharp and D flat are the same pitch (6100) and stay C sharp and D flat (kept names: - Db5 - Bbd4; written again as MusicXML they have the file's letters, B three quarter tones flat among them). A file without a tempo plays at a quarter = 120, as notation programs do | yes |
| MusicXML files come in by the door of every other kind of file (the library's Import, File > Open, a project's update from file): a plain file (`.musicxml`), a compressed one (`.mxl`) and one with the ending `.xml` that holds a score give the same roll; another `.xml` file is not taken for one. A score written measure by measure (score-timewise), a broken file and a file without notes are refused with a sentence that says why | yes |

## 60. Musical time and re-barring (stage 11e)

A roll is in linear time. Its bars give every moment a second address: a bar, a beat and a part of that beat. These rows are about that second address: the grid of note values in the beats, a bar's tempo changed with its notes, and the same music under other time signatures.

| Check | Passed |
|---|---|
| The clock of the bars: in three bars of 4/4 at a quarter = 120, 80 and 60, 1000 ms is half a whole note in, 3500 ms one and a half, 7000 ms two and a half; back from whole notes to ms the same places come out, and inside a beat time runs evenly | yes |
| The beat grid: 1/16 draws four parts in every beat (125 ms apart in the bar at 120, 187.5 ms in the bar at 80); "1/16 1/12" draws the beat in four and in three at once; a note value that does not go into the beat a whole number of times cuts it into the nearest number of equal parts, as the quantizer does. What is no note value is refused with a reason | yes |
| Snapping to the beat grid: a note at 130 ms goes to 125, one at 4350 ms (in the bar at 80) to 4437.5; the next line after 2000 ms is 2187.5 and the one before it 1875. Snap Onsets and Snap Ends take the selected notes to the lines of the beat grid as they took them to the even grid; a locked chord stays | yes |
| A moment as a place in its bar: 2937.5 ms is "bar 2, beat 2 + 1/16", 3000 ms "bar 2, beat 2 + 1/12", and a moment that lies on no plain note value is said in per cent of its beat. Typed back ("2 2 1/16", or the words as they are shown) a place gives its time again; a bar or a beat that is not there is refused with a reason | yes |
| The tempo of a bar, with its notes: the first of three bars goes from a quarter = 120 to 60 and lasts 4000 ms instead of 2000. Its notes stand where they stood in the bar (the one at 500 ms now at 1000), a note that ends in the next bar ends at the same place there, and everything after the bar, bar lines and markers too, is 2000 ms later; the other bars keep their tempo. Division markers in the bar are spread with it, a locked chord stays and is counted, the bar of the last bar line keeps its own tempo (a tempo marker says it), and a tempo marker at the bar's own bar line says the new tempo | yes |
| Re-bar, as it sounds: three bars of 4/4 at a quarter = 120, 80 and 60 become four bars of 3/4. No note moves and every note keeps its note value: the new bar lines stand where the music reaches them (1500, 3500 and 6000 ms). The two bars that an old tempo change falls into have division markers at their beats, so that each beat keeps its own time; the old bar lines are gone, and a marker that was no part of the bars stays. The quantizer finds every note on its place (largest shift under 0.01 ms) | yes |
| Re-bar, what does not come out even: two bars of 4/4 into 3/4 give 3/4, 3/4 and a last bar of 2/4, and the report says so. A row of signatures ("3/4 2/4") is taken in turn, or once with its last one going on. 3/4 into 6/8 at one tempo needs no markers in the bars. 5/8 over a change of tempo gets a marker at every eighth, so that its beats of three and two eighths are read as bach reads them | yes |
| Re-bar, a passage: bars 1 to 2 of three become two bars of 3/4 and one of 2/4, and the bar after them keeps its 4/4 (its bar line now says so); a single bar in the middle is re-barred with the bars around it untouched. The bars are typed as "all", "5-12", "5-" or one number, the signatures as "3/4" or "2+3/8"; what cannot be read is refused with a reason | yes |
| Re-bar under a new tempo, the notes keeping their note values: bars 1 to 2 (5000 ms at 120 and 80) become two bars of 4/4 at a quarter = 60, 8000 ms long. Each note stands at its old place in the music (the one on the fourth quarter at 3000 ms), the third bar with its notes and a marker in it are 3000 ms later, and a tempo marker says the new tempo. A tempo in another note value (3/4 = 30) reads the same way; a locked chord stays and is counted; a roll without bars is refused with the way out named | yes |
| Re-bar under a new tempo, the notes staying where they sound: a roll without bars gets bars of 4/4 at a quarter = 120 from its start to past its last note, with a time signature, a tempo marker and a closing bar line, and no note moves. Over a passage of bars that are there, the passage keeps its ends: its last bar takes the signature that fits the time left (2/4), and the bar after it keeps its own. The report says that the notes have other note values now | yes |
| A move along the beats, as the arrows and a drag make it in musical time: three notes go a quarter later, two of them over the bar line from the bar at 120 into the bar at 80. Each stands a quarter further in the music and keeps its note value, so the eighth that lasted 250 ms now lasts 375; moved back, every note is where it was. An end alone goes a sixteenth further (187.5 ms where the tempo is 80) and never before its onset. A locked chord stays, and nothing goes before the start of the roll | yes |
| Kept: the note values of the beat grid are a setting ("1/16 1/12" until it is changed; what is no list of note values is refused), and a project keeps with each snippet whether it is in musical time and which snippet it was quantized from. Opened again both are there; saving the notes or renaming the snippet leaves them, and musical time switched off stays off | yes |
| A roll to try this stage on is written to `Temp/written by Maket/Musical time of 11e by Maket.txt`: three bars of 4/4 at a quarter = 120, 80 and 60, a voice of sixteenths, eighths and triplets on the beat grid and a voice of three notes beside it. Read back, its bars and its 18 notes are there, 15 of them on a grid of 1/16 and 1/12 and 3 beside it | yes |
| Joost's five examples, each quantized, turned into a roll on its grid, re-barred into 3/4 as it sounds, quantized again and written as MusicXML (read back as a check). In every one each note keeps its place in the music to a millionth of a whole note, and the second quantizing loses none: `1r` 13 bars into 12 of 3/4, 0 with division markers, largest shift 0.00 ms, 20 notes, 20 read back from the MusicXML; `2r` 15 bars into 11 of 3/4 (the last 5/8), 9 with division markers, largest shift 54.94 ms, 37 notes, 37 read back from the MusicXML; `3r` 6 bars into 3 of 3/4 (the last 2/4), 1 with division markers, largest shift 0.00 ms, 51 notes, 50 read back from the MusicXML; `4r` 37 bars into 36 of 3/4, 0 with division markers, largest shift 0.00 ms, 201 notes, 201 read back from the MusicXML; `5r` 7 bars into 3 of 3/4 (the last 3/8), 1 with division markers, largest shift 62.09 ms, 18 notes, 18 read back from the MusicXML | yes |

## 61. The proportion strip (stage 13a)

Under the time ruler of the build surface lies a strip that cuts a frame into fractions: the whole surface, a span, or a block. These rows are about what can be typed as a proportion, which lines the strip shows at a zoom, the series, the frame, and the named marks. The arithmetic is taken over from Projet, where the strip was first built.

| Check | Passed |
|---|---|
| What can be typed as a proportion: a fraction (3/11, 2.5/11), a decimal with a point or a comma, a percentage, "2/3 of 3/4", phi and golden (0.618), a ratio 3:8 (the first part of eleven), roots, pi, powers and brackets, and the name of a mark (a2 - a1). Six things that are no proportion are refused, each with its reason | yes |
| A place is named by its fraction when it is one (3/11, 5/18; denominators up to 20, and his own, as 5/23), and otherwise by a decimal with the nearest fraction beside it (0.2731 ≈ 3/11) | yes |
| Divisions: halves, thirds and quarters give five lines, each place once and under its simplest name (2/4 is 1/2), the simpler the taller; a denominator of 7.5 gives seven whole parts and a half part at the end | yes |
| The lines follow the zoom: with every denominator up to 20, a frame of 60, 300, 1200, 6000 and 40000 pixels shows 5, 17, 57, 127, 127 lines (of 127), never closer than 7 pixels, labels never closer than 34; with "finer divisions" off all of them show at any zoom; the points of a series always show | yes |
| Series: the golden section in one level (0.382, 0.618) and in two (eight points); Fibonacci by the parts of 13 (1, 2, 3, 5, 8 thirteenths), also from the end; harmonic to 1/8; primes below 13; geometric by 2 up to 64 and by phi up to phi^5; his own (1/7, 3/7, golden of 1/2); several at once; a geometric series with a factor of 1 is refused with its reason | yes |
| A ratio in parts: 2:3:5:8 cuts at 1/9, 5/18 and 5/9, 1:1:1 at 1/3 and 2/3; lengths of 3, 8 and 5 seconds are named 3 : 8 : 5 | yes |
| The frame: the whole surface as far as its blocks reach (11 s here) or at a set length (60 s); a span, whichever way it is drawn; a block, which the frame follows when it moves or changes length; a block that is removed gives the frame back to the whole surface; an empty surface has nothing to measure | yes |
| Marks: a new one gets the next free name (m1) or the typed one; a name that is taken, that is a word of the proportions (phi) or that is no name is refused; a mark's proportion can be typed (golden, a1 + 1/12) and then follows the mark it names, also when that one is dragged or renamed; a place outside the frame, an unknown name and a circle are refused; marks belong to their frame and show only with it; a mark that is removed leaves what named it in place | yes |
| A frame split by a ratio into marks: 2:3:5:8 makes r1, r2 and r3 at 1/9, 5/18 and 5/9, a second split goes on counting (r4), what is no ratio makes nothing, and a beginning that is no name gives way to r | yes |
| What a drag catches on: the frame's two ends, the lines the strip shows at the present zoom (3/11 of 11 s is 3 s; zoomed far out the elevenths are gone and no longer hold), the marks of the frame, and the points of a series | yes |
| The readout while an edge moves: "start 3/11 of the surface  0'03.000"" when it is on the fraction, "end 0.2731 ≈ 3/11 of the span" when it is only close | yes |
| A length typed for the surface: 12'00", 12:00, 1'05.455", 1:05,455, 65.455 and "90 s" are read; five things that are no time are refused | yes |
| Kept with the surface: the frame, a set length, the span, the denominators (also 7.5), the series, the marks with their typed proportions, and whether the strip shows and holds, all come back from the surface's file as they went in; a surface of before this stage gets the strip of a new one (shown, every denominator up to 20); marks of a block that is no longer there are left out | yes |
| A project to try this stage on is written to `Temp/written by Maket/Proportions of 13a by Maket`: a surface of one minute with three blocks of notes, the second beginning at the small golden section (0'22.918") and the third at the large one (0'37.082"), the golden section shown on the strip, and two marks, "small" and "large"; opened again it has all of it | yes |

## 62. The proportion strip of a roll (stage 13a.2)

The strip of stage 13a lies under the time ruler of a roll as well. There it measures the whole snippet, the stretch of the notes that were selected when they were taken as its frame, or a span. These rows are about those frames, the marks in them, what a dragged note catches on, the strip as a step of the roll's undo, and the strip kept with the snippet. The strip's arithmetic is that of section 61: both surfaces use the same code.

| Check | Passed |
|---|---|
| The frame of a roll's strip: the whole snippet from 0 to the end of its last note, or to a length set for the strip; a span, also drawn from right to left; the stretch of the notes that were taken, with their number; the span stays to go back to | yes |
| A span or a stretch of notes under 10 ms is no frame: the strip measures the whole snippet then | yes |
| Selected notes as the frame: three notes of a phrase give the stretch from where the first begins (1000 ms) to where the last one ends (2900 ms); one note alone gives its own length | yes |
| Marks in a roll belong to one frame each (the snippet, the notes, the span): a mark at 1/phi of four taken notes lies at their golden section, and keeps that proportion when other notes are taken; 3:5:8 splits the snippet by marks at 3/16 and 1/2; the marks of one frame are removed without the others | yes |
| The lines of a frame of notes from 2000 to 6000 ms with the divisions 2, 3 and 4: 3000, 3333.33, 4000 ... and the golden section at 4472.14 when it is shown; with the frame's two ends and its marks they are what the strip draws | yes |
| A dragged time catches on the strip: a mark or an end of the frame within the reach (8 pixels) holds first, a drawn line within three quarters of it after that, and further off nothing holds | yes |
| Notes that are dragged together catch as one stretch: where the first of them begins or where the last one ends, whichever is nearer to a line | yes |
| A change to the strip is a step of the roll's undo beside the changes to the notes: undone it gives the strip as it was and leaves the notes; redone it gives the span back | yes |
| The strip of a roll written and read again has its frame, the stretch of the notes that were taken with their number, the span, the set length, its divisions and series and its marks; with nothing kept it is a new strip that measures the whole snippet; a frame it does not know becomes the whole snippet | yes |
| A project to try this stage on is written to `Temp/written by Maket/Proportions of 13a.2 by Maket`: "phrase" (twelve notes in 16 seconds, no strip kept yet), "golden" (eight notes in 8 seconds, the golden section shown, the marks "small" at 0'03.056" and "large" at 0'04.944", and four notes taken once as a frame) and "plain" (its strip hidden); opened again each snippet has what was kept with it | yes |

## 63. The build surface made comfortable (stage 13b)

Several blocks at once, a block cut in two where the playhead stands, two blocks swapped, and start, length, gain and fades as typed values. These rows are about what each of them does to the blocks, and about how a cut block sounds; the mouse and the keys are tried by hand. The last rows are about a snippet duplicated in the library.

| Check | Passed |
|---|---|
| A block duplicated: the copy begins where the block ends, on the same track, with the same part of its snippet, gain and fades; the block itself stays as it was | yes |
| Three blocks on two tracks duplicated together: the copies are a group that begins where the last of the three ends, each on its own track and as far from the others as the three were; a block that was not among them does not move; with nothing given nothing is made | yes |
| A block cut in two: the first part ends at the cut, the second begins there and goes on in its snippet where the first stopped; together they are as long as the block was. The fade at the beginning stays with the first part and the fade at the end with the second, within what is left beside the cut's own fade; each side of the cut gets 5 ms, as in Projet (stage 13b.1). Gain, track and snippet are those of the block. A cut within 10 ms of an end, outside the block or of a block that is not there is refused. A block that was the frame of the proportion strip: the strip stays with the first part | yes |
| A block of sound cut in two sounds as it did uncut while its parts lie where they were cut: with twelve cuts at moments that fall between two samples, in four blocks with a gain and fades, every sample that comes out is the same as before the cut (0 differ); through a device at 44.1 and at 96 kHz as well (the furthest apart: 0.000000000). The 5 ms the cut gave each side are passed over there | yes |
| Stage 13b.1, no click where a block of sound stops inside its sound: a new block of sound begins with a fade-out of 5 ms and no fade-in (a block of notes has neither), and its last 5 ms fall to silence. A cut gives each side 5 ms: with the second part moved away the first ends in 5 ms and the second begins in 5 ms; with the parts together the level runs on unbroken. Parts that lie together at different gains, or with a longer fade made by hand, keep their fades | yes |
| A block of notes cut between two notes plays every note as before. Cut through a sounding note, that note ends at the cut and is struck again there for the rest of its length (the second part plays its notes as a play from the middle does); the other notes are untouched | yes |
| Two blocks swapped: the later one goes to where the earlier began, the earlier one ends where the later ended, each keeps its length, and on two tracks they change tracks as well; swapped once more they are back. Of two that begin together the upper counts as the earlier. A block is not swapped with itself | yes |
| Blocks moved together keep their distances: the group goes no further to the left than its first block can (to 0), and no further up or down than the tracks there are; one block alone may go one track further down, where a new track is made for it | yes |
| A typed start or length is read as a time (`1.5`, `0'02.250"`, `1:05`) or, while the proportion strip shows, as a proportion of its frame (`1/4`, `golden`, the name of a mark, `turn+1/8`): as a start it is that point of the frame, as a length that part of it. The block that is itself the frame takes times only, and so does every block while the strip is hidden; what is neither is refused | yes |
| Typed values are taken or refused with a reason: a start before 0; a length under 10 ms or longer than the block's sound has left (a block of notes may be made as long as wanted); a gain outside -60 to +24 dB (it is kept to a tenth of a dB); two fades that are longer together than the block. A block made shorter keeps its fades within it. What is refused changes nothing | yes |
| The new commands stand under Keys and mouse: Cut at the playhead on cmd+T (as in Projet), Select every block on cmd+A, Swap the two blocks without a key, and shift to add a block to the selected ones; no two of all the keys clash, and a key that is taken is refused | yes |
| A snippet duplicated in the library is a snippet of its own, right after the one it was made from, called "opening copy" (a second one "opening copy 2"), with the same notes in a file of its own and no file it could be updated from; a snippet that is not there is refused | yes |
| The copy has the proportion strip of the snippet it was made from: its series, its marks and its span. From then on each has its own: a mark added in the copy and a note taken out of it leave the original as it was | yes |
| A snippet of sound is duplicated with its sound in a file of its own, sample for sample the same. A project to try this stage on is written to `Temp/written by Maket/Comfort of 13b by Maket`: two snippets of notes, a copy of each kind, a sound, and a surface of half a minute with seven blocks on three tracks (one block of sound with a gain of -6 dB and fades); opened again it has all of it | yes |

## 64. Stretch for a block of notes (stage 13c)

A block of notes has a scale (how slowly it plays its snippet) and one of the two kinds of Projet: a stretch block, whose edges stretch its notes, or a window block, whose edges show more or less of the snippet. These rows are about what the two kinds do to a block, and about what a stretched block plays; the mouse is tried by hand. A sound is never stretched.

| Check | Passed |
|---|---|
| A block of notes has a scale and a kind. A new block plays at its snippet's own tempo and is a window. A typed scale of 1.5 makes a block of 2000 ms 3000 ms long: its start and its part of the roll stay. A window block's typed length shows more or less of the roll at that scale, and no more than the roll has; a stretch block's typed length keeps its part of the roll and changes the scale (4000 ms for a part of 1000 ms: x4). Switching the kind changes nothing else. A scale below x0.01 or above x100, or one that would leave less than 10 ms, is refused | yes |
| A scale can be typed as 1.5, as 1,5, with x or the multiplication sign before it (x1.5), as 150 % or as 3/2, and is shown as x1.50. A word, 0, a negative number or 1/0 is not a scale | yes |
| A dragged edge does what the block's kind says. Stretch: the end dragged 1000 ms further makes a block of 2000 ms x1.50, with the same part of its roll; the start dragged leaves the end where it is; the roll's own length is no limit, the start of the surface and x0.01 are. Window, here at x2: the end shows more of the roll at that scale and stops where the roll ends; the start dragged 500 ms later begins 250 ms later in the roll, and the notes stay where they sound. A block of sound does what it did | yes |
| A block stretched to x1.50 plays its notes half as long again from where it begins: starts at 0, 500, 1000 and 1500 ms of the roll come at 0, 750, 1500 and 2250 ms of the block, each note lasts 600 ms instead of 400, and the markers at 250 and 1250 ms come at 375 and 1875 ms. A glide keeps its shape along its note, a curve whose times are in ms reaches its new end (a point at 100 ms comes at 150 ms), and a curve that lies along its note as a share of it is as it was. Note for note it is what "Stretch in Time" to 150 % in the Edition tab makes of the same roll | yes |
| At x0.50 the block is half as long and its notes come twice as fast. Switching between stretch and window changes nothing that plays, and back at x1 the block plays what it played before, to the thousandth of a ms | yes |
| A block that uses a part of its roll stretches that part: the roll from 750 to 1750 ms at x2 fills 2000 ms. The note sounding where the part begins plays its remainder, twice as long; the note at 1000 ms comes 500 ms into the block and lasts 800 ms; the note sounding where the part ends is cut there; the marker at 1250 ms comes 1000 ms into the block | yes |
| A stretched block cut in two: the second part carries on in the roll where the first one stops (a cut 1875 ms into a block at x1.50 is 1250 ms further in the roll), both keep the scale and the kind, and together they play what the block played. A duplicate keeps scale and kind too | yes |
| The surface's file keeps a block's scale and kind, and a surface opened again has them. A block at its snippet's own tempo is written as before this stage, and a surface of before this stage opens with every block at x1, a window | yes |
| A project to try this stage on is written to `Temp/written by Maket/Stretch of 13c by Maket`: a snippet of eight notes (the fourth glides up a tone, the last one swells and falls back, in the project's own slot table; a marker in the middle), and a surface with it four times: as written, as a stretch block at x1.50, as a window block at x0.50, and a part of it (from 1000 to 2500 ms) at x2. Opened again every block has its scale and kind; at x1.50 the swell of the last note reaches its top 1500 ms into the note instead of 1000 | yes |

## 65. Containers (stage 13d)

Selected blocks are grouped into a container: a block with tracks and a timeline of its own, which is moved, cut short, stretched, muted and faded as one. What plays is the surface without its containers: every block of an inside at the place where its container puts it. These rows are about that: the grouping, what a container plays as it stands, stretched and as a window, mute, gain and fades, a container in a container, and the way back with ungroup. The mouse, the keys and going inside are tried by hand.

| Check | Passed |
|---|---|
| Three of four blocks, on two tracks, are grouped: in their place stands one container on the upper of the two tracks, from where the first began (1000 ms) to where the last ended (7000 ms), named "group 1", a stretch container at x1 as in Projet. Its inside has the two tracks, the lower one with what it had more than the upper (-1 dB, 0.3 to the right), and the three blocks at 0, 1500 and 5000 ms of its own time. The fourth block stays where it was | yes |
| One block alone can be grouped too: the next container is "group 2". Grouping nothing, or a block that is not there, makes no container | yes |
| Grouping changes nothing that sounds: the surface with the two containers plays the same notes (six of them, at the same moments, as long) and the same sound, sample for sample, as before. What plays is the surface without its containers: four blocks, each inner track a track of its own with the level and the place left and right of its container's track added to its own | yes |
| Ungroup is the way back: the container goes and its three blocks stand on the tracks they came from, where they were, as long, at their level, with their fades; all sounds as before. A container that was moved to another track first lays its blocks out from that track down, and a track is added below the last one where there is none. A block that is no container is not ungrouped | yes |
| A container stretched to x2: the notes inside play at half their tempo (four notes one second apart, 800 ms long) and the sound is not stretched: it begins twice as far into the container (at 3000 ms instead of 2000) and plays as it is, one second. Ungrouped then, the blocks stand at those places, the block of notes at x2. At x0.50 the notes are twice as fast, and the sound begins after 500 ms and is cut where the container ends | yes |
| A window container shows a part of its inside (here from 750 to 4500 ms of it, standing at ten seconds): the block of notes that lies across the beginning plays from where the window opens, the sound in the middle plays whole, the block across the end is cut there, and the sound that lies beyond the window is not played. Notes and sound are the same as with the three parts placed by hand | yes |
| Mute: a muted container plays nothing of its inside, notes or sound, and the rest of the surface plays on. A muted block inside is left out alone. Inside, a muted track is silent and a solo track silences the others of that inside only. The track a container stands on, muted, silences all of it, and so does a solo on another track | yes |
| A container's gain and fades act on the sounds inside and leave the notes as they are. A steady sound of one second at the beginning of a container of two seconds, with -6 dB, a fade in of 400 ms and a fade out of 1600 ms: the sound is at half its level, rises over the first 400 ms (a quarter of the way at 100 ms, half at 200) and falls from there along the container's fade out, so that it stands at 5/8 where it ends, halfway the container. The notes play as before. Ungrouped, the sound keeps the -6 dB; the container's fades are given up | yes |
| A container cut in two (here between two samples, through a sound and a block of notes inside): two containers, each with the whole inside, the first showing it up to the cut and the second from there. While the two lie together the sound runs on unbroken, sample for sample as before the cut, and the notes begin where they did. With the second part moved a second further, the sound of the first ends with the short fade of a cut (5 ms) and the sound of the second begins with it: no click | yes |
| A sound's own fade stays where it is in the sound: a sound of two seconds that fades out over its second half, in a window container that ends after 1500 ms, is at three quarters of its level at 1250 ms and at about half where the window ends, and closes there with the short fade of a cut | yes |
| A container can be grouped with other blocks into a container, and each level is reached by its path. The outer one at x2 and the inner one at x0.50: the notes of the inner one play at their own tempo again (x1); the sound in it, two seconds long, is cut short by the inner container alone (one second long) and plays whole now that the outer one makes that window two seconds again; the block of notes beside it plays at x2. The fades of both containers act on the sound, one times the other: with a fade in of 500 ms on the inner one (a second on the surface) and of two seconds on the outer one, the sound stands at 1/2 times 1/4 of its level after half a second | yes |
| A container that shows all of its inside goes on doing so when the inside changes: a block added inside three seconds further makes it three seconds longer (at x2 six seconds for three), and it becomes shorter again when the block is taken away. A container that shows only a part of its inside keeps its window | yes |
| The surface's file keeps the containers with all that is inside them, however deep: written and read again, the container in the container is there with its name, scales, kind, fade and mute, and plays the same notes. A copy of a surface does not share its insides with the original. A surface without containers is written as before | yes |
| The keys, as in Projet: cmd+G groups, shift+cmd+G ungroups, cmd+down goes inside the selected container and cmd+up comes back up one level. They are in the table of keys, under "Build surface", and clash with no other key there | yes |
| A project to try this stage on is written to `Temp/written by Maket/Containers of 13d by Maket`: two snippets of notes and a sound, and a surface of a minute with a phrase of four blocks on three tracks five times: as a container, as a container at x1.50, as a container with -6 dB and fades, as a container inside a container, and as loose blocks to group. Opened again it has all of it: eight blocks on the surface, twenty-one that play | yes |

## 66. Folders in the list of snippets (stage 13d.1)

The list of snippets can be ordered in folders: made, named, one inside another, snippets and folders moved from one to another. A folder is a place in the list; the snippets' files stay where they are in the project's folder. These rows are about the folders themselves and about how they are kept; the list, the menus and dragging are tried by hand.

| Check | Passed |
|---|---|
| Folders are made with a name, at the top of the list or inside another folder, and renamed. A folder without a name, or inside a folder that is not there, is refused. Each knows where it lies: "strings / high" is one deep. In the list the folders of a level come first, in the order they were made, then its snippets | yes |
| A snippet is put in a folder, moved to another and back to the top of the list; the snippets of a folder stand in the library's order. A folder counts what lies in it, the folders inside it too (three in "strings", two of them in "high"). A closed folder shows as one row; what lies in it is left out of the list and is still there | yes |
| A folder is moved into another one with all that lies in it, and back to the top. It cannot go into itself or into a folder that lies in it: that is refused and the list stays as it was | yes |
| Taking a folder away removes no snippet: what lay in it, snippets and folders, goes to the folder it lay in, or to the top of the list. With every folder taken away the list is the plain list again | yes |
| The folders are written as a list and read back the same: names, what lies in what, which are closed. A snippet that is no longer in the library is left out. A damaged list is put right instead of refused: a folder whose own folder is missing comes to the top, two folders that each lie in the other are parted, and every snippet is in the list once | yes |
| A project keeps its folders in its own file: a project without folders is written as before. A change that is refused writes nothing. A duplicated snippet lies in the folder of its original, and a removed snippet leaves its folder. A project to try this stage on is written to `Temp/written by Maket/Folders of 13d by Maket`: nine snippets, four of them in "themes" (two of those in "themes / fast and low"), two in "sketches", which is closed, a sound in "sounds", and two at the top. Opened again it has all of it | yes |

## 67. Nesting and linking (stage 13e)

A container that is kept in the library is a snippet of a kind of its own. Every block of it on the build surface, or inside another container, is linked to it: the block names the snippet, and what the block holds is the snippet's. So a change inside one block is a change in all of them, while each block keeps its own place, window, scale, gain, fades and mute. A block can be broken off again as a variant. Containers of the library can lie inside one another, but never one inside itself. These rows are about that, about how it is kept in the project's folder, about several snippets of the list moved into a folder together, and about the speed of a large surface with containers three levels deep. The menus, the mouse and the list are tried by hand.

| Check | Passed |
|---|---|
| A container that is kept in the library is written in the surface's file by its link alone: the id of its snippet, with the block's own place, window, scale and kind, and nothing of what it holds. Read back, the block takes what the snippet holds and the snippet's name, and keeps its own window: a block that shows a part of its container still shows that part | yes |
| A change in the snippet is a change in every block of it. One container lies in three places: as it is, at x2.00, and as a window on a part of it. The snippet gets a third block and becomes a second longer: all three blocks hold it now, the block that showed all of the container is a second longer, the one at x2.00 two seconds, and the window still shows the part it showed. What plays is what three containers that each held a copy of their own would play, to the sample | yes |
| A block that is made unique is a container of its own again: it holds what it held, and a later change in the snippet does not reach it, while the other blocks follow. A container that is taken out of the library leaves its blocks as containers of their own, each holding what it held: nothing that sounds is lost, and from then on each is written with its inside | yes |
| "Keep in the library" makes a container a snippet of the kind "container": it is in the library's list with its length and its count of blocks and tracks, and what it holds is kept in a file of its own in the project's Snippets folder. A container of the library can hold blocks of another one: "phrase" holds "cell" twice, by its link. The surface's file names its three containers and holds nothing of their insides. Opened again, the project has all of it, without a remark: twelve blocks play, through two levels, exactly as before | yes |
| A change inside a container of the library is kept with its snippet, and everything that holds a block of it follows: "cell" gets a third block, and "phrase", which holds it twice, holds the longer cell twice and is itself longer. On the surface the two blocks of the phrase and the block of the cell are longer, each at its own scale, and seventeen blocks play where twelve did. The files of both snippets say what the library holds; the same content given again writes nothing. After the project is opened again all of it is there | yes |
| A container can never hold itself. Putting "cell" into "cell" is refused, and so is putting "phrase" into "cell", because the phrase holds the cell; the refusal names it, also when the block is hidden inside a container that lives only where it stands. Nothing is written and the snippet stays as it was. A loop that was written into the files by hand does not hang the project: it opens, and one of the two links is cut | yes |
| In the library a container is a snippet like the others. Its copy is a container of its own that holds what the original held, and a change in the copy leaves the original alone. A new name is the name of every block of it. When a snippet of notes that lies inside becomes shorter, its blocks in the container keep within it, the container becomes shorter, and so do the blocks of it that showed all of it. Taken out of the library, its file goes to the project's Trash folder and its blocks, on the surface and inside the other container, are containers of their own that play what they played | yes |
| Several snippets of the list are moved together. A shift click picks every snippet from the one clicked before up to the clicked one, as the list shows them: the folders between are passed over, in either direction, and what lies in a closed folder is not among them. The picked snippets go into a folder, or back to the top of the list, in one go; those that lie there already are not counted, and a folder that is not there moves none | yes |
| "Keep in the library" and "Make unique" are in the table of keys, under "Build surface", without a key of their own: one can be given to each, and a key that is taken (cmd+G, of grouping) is refused | yes |
| A large surface with containers three levels deep: eight sections, each of six groups, each of six cells of eight blocks and two loose blocks, all kept in the library, so that 2400 blocks play. Its file is 3.9 kB, because it names its eight containers and holds nothing of their insides. Reading it and fetching every inside takes 0.1 ms, working out what plays 2.7 ms. One more block in the cell, the innermost container: keeping it, with the two snippets that hold it, takes 0.5 ms, and bringing the surface up to date and working out the 2688 blocks that play then 3.1 ms (each has to stay under half a second, the last under a second) | yes |
| A project to try the whole of step 13 on is written to `Temp/written by Maket/Step 13 by Maket`: two snippets of notes and a sound in the folder "material", and two containers of the library in the folder "containers": "cell" (the figure with a sound under it) and "phrase" (the cell twice, the second time at x1.50, and the answer). The surface of a minute and a half shows its proportion strip with a mark at the golden section. On it the phrase lies at the start and again from that mark at x1.25; the cell lies alone as a window; a variant of the cell holds one block less; a container lives only where it stands; a block of notes is stretched to x2.00; two loose blocks wait to be grouped and kept. Opened again it has all of it | yes |

## 68. The render (stage 14a)

A render writes a level of the build surface out as one roll: a new starting point for work in Maket or elsewhere, not something made for playing. The blocks of notes become notes, at the time, the length and the scale their blocks give them, through every container; there is one voice for every voice name; a block of sound becomes a placeholder note in a silent voice, as long as the block, with the sound's name and file in slot 1. What is muted is left out. The markers and the proportion strip come along, and every note remembers the block and the note it came from. A render is kept as a snippet of notes in the folder "Renders" of the library. These rows are about that; the Render window is tried by hand.

| Check | Passed |
|---|---|
| A block of notes that begins at 2 s gives its notes 2 s later than they stand in the snippet, each with its pitch, length, velocity, glide and the content of its slots as they are, in a voice with the name, the clef and the engine of the snippet's voice. The render has the project's slot table. Every note says which block it came from and which note of the snippet it was | yes |
| Two snippets that both have a voice "flute" lie over each other: the render has one flute staff with the notes of both, in the order of their times, and two notes that sound together stay two notes. With the cello of the one and the viola of the other that makes three voices, in the order of the project's list of instruments. A voice "flute" that plays on another engine gets a staff of its own, "flute (synth)", and a remark says so, because the slots of two engines mean different things | yes |
| A block that shows its snippet from 0.4 s for 2 s gives the notes of that part. A note of 1 s that began before it comes along with the 0.6 s that are left: it begins where the block begins, on the pitch its glide had reached (160 of 400 cents), and its level curve goes on from the height it had there (0.44) to its end. A note that still sounds where the part ends is cut there, and a note after the part is not in the render. A block stretched to x1.50 gives every onset and length one and a half times as long, and the curves with them | yes |
| A container at x2.00 that holds a block of notes and a sound: the notes stand where they sound on the surface, twice as far apart and twice as long as in the snippet, and say that they came from the block inside that container. The sound is not stretched: its placeholder is as long as the sound, in the voice of the track the container lies on. Rendering the level inside the container gives the same blocks in the container's own time, unstretched | yes |
| Left out of a render: a muted block, a muted container with all that is in it, the blocks of a muted track (notes and sound), and with a solo on one track everything on the others, with their markers. Inside a snippet its muted notes, chords and voices are left out, and with a solo there everything that is not solo. No note of a render is muted or solo; a locked note stays locked | yes |
| Every block of sound becomes a placeholder note that begins where the block begins and is as long as the block, with the sound's name and its file in the project as text in slot 1. The placeholders of one track stand in one voice, named after the track ("Tape (sound)"), on the engine "silent", so nothing of it plays; these voices come after the voices of notes, in the order of the tracks. Two sounds of one track that cross get two different pitches, so that both stay readable. Each placeholder says which block it came from | yes |
| The markers of a snippet come along at their moments, through a container as well, a command to the ePlayer among them; a marker outside the part a block shows does not, and neither do the bars of a snippet in musical time. A marker with the name of every block of the rendered level stands where the block begins (the container's name for a container); without that option only the snippets' own markers are there | yes |
| Rendering some of the blocks gives those blocks alone, and the render begins where the first of them begins. Rendering a stretch of time gives what sounds in it, and the render begins where the stretch begins: a note that began before it comes along with what is left of it, a note and a sound that go on after it end with it, and only the blocks that begin in the stretch get a marker with their name | yes |
| The render takes the proportion strip of what was rendered. Of a whole surface of 20 s it measures 20 s again, with the surface's mark at the golden section and its divisions. Where the strip measured a block, the render's strip measures that stretch as a span, with the block's marks. A render of that block alone has the span at its start; a render of another block does not hold what was measured, so its strip measures the whole render and a remark says that the marks stayed behind | yes |
| A render is kept in the project as a snippet of notes with its proportion strip, in the folder "Renders" at the top of the list, which is made for the first one; a second render of the same name is called "whole surface 2". Its voices stand in the order of the project's instruments. Read back from its bach.roll file it has every note and every voice with its name and clef, and the placeholder of the sound names it as "a tone for 14a - Sounds/<its file>". Where each note came from is kept in a file beside the roll's: it comes back with the notes, stays with the other notes when one is taken out, and goes along with a copy of the snippet and into the Trash with a removed one. A roll file that was changed outside Maket no longer fits that file, and its notes then say nothing. A snippet with a slot table of its own is brought to the project's table on the way, and a remark names it. The project opens again without a remark | yes |
| A project to try the render on is written to `Temp/written by Maket/Step 14 by Maket`: a surface of 40 s with its proportion strip and a mark at the golden section, on it a figure for flute and cello, an answer for flute and viola that begins over the figure's end, two sounds that cross on the track "Tape" and one on "Room", the container "cell" of the library (the figure with a sound under it) at x1.50, the answer as a window, a muted block, and the figure once more. Rendered whole it gives 36 notes in the voices cello, flute and viola, 4 placeholders in three voices of sound, 11 markers, and the strip of 40 s with its mark | yes |

## 69. Where a note comes from, and Render Again (stage 14b)

A render remembers what it was made of, and each of its notes what it was when it was rendered. So Maket can tell which notes a hand has changed since, render a stretch of the render or some of its voices again from the build surface as it is now, and put one block of a render in the place of the blocks of notes it was made from. The placeholder of a sound now also says where in the sound the block begins, its gain and its fades (Joost, 24 Dec 2026). These rows are about that; the windows and the menus are tried by hand.

| Check | Passed |
|---|---|
| The placeholder of a sound says in slot 1, after the sound's name and file, how the block plays it: "rain - Sounds/rain.flac - from 0.5 s - gain -3 dB - fade in 20 ms - fade out 250.5 ms" for a block that begins half a second into the sound. A new block of sound reads "from 0 s - gain 0 dB - fade in 0 ms - fade out 5 ms". In a render of a stretch that begins inside the block, the placeholder says where in the sound the stretch begins (1.5 s). The text comes back from a bach.roll file as it was written | yes |
| Every rendered note carries a mark of what it was when it was rendered: its onset, pitch, length, velocity, glide, the content of its slots and its flags, as a roll file holds them. In a fresh render no note counts as changed, and none does after the roll went through its file twice, with notes cut at an edge and stretched at x1.37 among them. Then one change at a time is seen, and only it: a pitch, a length, a velocity, an onset moved by a hundredth of a millisecond, a slot emptied, a glide flattened, a curve redrawn, a note muted, a placeholder shortened. A note that was not rendered counts as added; a copy of a rendered note at another time counts as changed. Counted in a stretch of time or in some voices, only the notes that begin there count | yes |
| Render Again. A render of a figure, an answer and a sound is worked on by hand (two notes changed, one added, a marker added); then the surface moves on: the answer lies two seconds later, two notes of the figure have other pitches, and a new block with a viola is there. Counted first: 2 notes changed and 1 added by hand among the 9 that give way. Rendered again as a whole, the render holds what the surface holds now, note for note, with the viola as a new voice before the voice of the sound and the markers of the surface; no note counts as changed then. Rendered again from 4 to 5.5 s only, the three notes of the answer that began there go and nothing comes (the answer lies outside the stretch now), while the notes before it stay as the hand left them, with the hand's marker; from 6 to 7.5 s the answer comes in. Rendered again for the cello alone, the cello takes its new pitch, the flute keeps the hand's work and no marker is touched | yes |
| A render of two blocks begins where the first of them begins, and keeps that time when it is rendered again. The first block moved a second later: its notes stand a second later in the render. Moved a second earlier: two of its notes would begin before the render does and are left out, with a line that says so. Taken from the surface: its notes go, and the other block's notes stay where they were. What a render was made of (the containers gone into, the blocks, the stretch, the markers, the time it begins at) is the same after it was written and read | yes |
| A render put in the place of its blocks. On a surface with two blocks of notes, a sound, a container of two blocks of notes, a container that holds notes and a sound, and a muted block, three can give way: the two blocks and the container without sound. The container with the sound is named as left out, the sound and the muted block stay. The render made for it holds the notes of those three alone, without placeholders, and begins where the first of them begins. One block of it then lies on the uppermost of their tracks, from that moment, as long as the render; the three are gone and everything else is where it was; of the blocks the render was made of none is left, which is how Render Again knows that it has nothing to render that one from. Rendered as a whole, the surface gives the same notes and the same sounds as before. Asked for some blocks, only the blocks of notes among them give way; with a solo on a track only that track's; and where none can, nothing is changed | yes |
| In a project (the surface of step 14's trial project). A render is kept with what it was made of, in the file beside its roll that says where its notes came from; a render kept without it, as stage 14a did, and a snippet that is no render say that they do not know. Read from the project's folder, kept again and read in the project opened again, no note of the render counts as changed, with its glide, its swell, its stretched and its cut notes. A copy of the render knows what it was made of too. One note changed by hand and kept: one note counts. The answer moved two seconds later on the surface and the render rendered again from 2.9 to 12 s: as many notes come as go, the viola and the cello are the surface's again, the hand's note at the start is still the hand's, and all of it is so after keeping and reading. The inside of the container "cell" rendered: the render names the container, the level is found by it, and it is no longer found once the container is taken away. Put in their place: the four blocks of notes that are heard give way to one block of the render "lines", the cell (which holds a sound) stays; the project opens without a remark, and its surface rendered as a whole gives the same notes and sounds as before | yes |
| The speed, on the large nested surface of stage 13e (eight sections three containers deep, 2400 blocks that play): rendering it gives 19200 notes in one voice and takes 30 ms. Keeping the render in the project (its roll, and the file of 1.1 MB that says where every note came from and what it was) takes 122 ms, reading it back 21 ms. Counting what a hand changed in all of it takes 21 ms (nothing was), and rendering all of it again, with the fresh render that needs, 52 ms (the render has to stay under 3 s, keeping and rendering again under 6 s each) | yes |
| A project to try the whole step on is written to `Temp/written by Maket/Step 14b by Maket`: the surface of step 14's trial project, with two renders in the folder "Renders" that were made before the surface moved on. "first render" is the whole surface, with one flute note changed by hand and one added at 10 s (1 changed and 1 added are counted); "two blocks" is the figure and the answer at the start. Since then the answer lies two seconds later and the figure at the end has become an answer, so that Render Again has something to bring: rendered now, the surface gives 35 notes where it gave 36. The project opens without a remark | yes |

## 70. A project where one wants it, and a copy of a project (stage 15b)

A project is a folder that carries the project's name. Until this stage a new one was always made in the projects folder of the preferences. Now it is made where one chooses, and Save As and Save a Copy copy the whole folder under a new name, in a place of choice: everything in it but its Trash folder. These rows are about where a project may be made, the name that is offered, and the copy; the windows are tried by hand.

| Check | Passed |
|---|---|
| Where a project may be made. A name that a folder can carry is taken, in a place that is there or that is yet to be made, with the spaces around it left off, and commas, brackets and the like are fine; an empty name, a name with / or : or ? in it, and a name with a dot at either end are refused. A place inside a project is refused, its own folder and a folder within it alike: a project is not made inside another. Where a project, a folder that holds something or a file of that name is already there, it is refused; an empty folder is taken. A project made in a place of choice opens under the name of its folder | yes |
| The name that is offered for a copy is free in the place it is offered for: "piece" where nothing of that name is, "piece 2" beside a "piece", "piece 3" beside those two; a number at the end counts on ("piece 7" gives "piece 8"); "piece copy" and then "piece copy 2" for Save a Copy | yes |
| The copy of a project. A project with two rolls, two sounds, a container, a build surface and a render, with a removed snippet in its Trash folder, files of the system's (.DS_Store) and an empty folder, is copied to another place under another name: 15 files, 198.3 KB, which is what was counted beforehand. The copy holds every file of the project byte for byte, the empty folder too, but not the Trash folder and not the system's files. project.json is copied last, and the progress that is told rises from 0 to 1. The project it was copied from is untouched. The copy opens without a remark, under the name of its folder, with the same library, surface and render, each rendered note still knowing its block | yes |
| Two projects from then on. A note added and a snippet removed in the copy change nothing in the project it came from, and the removed snippet lies in the copy's own Trash folder; a note added in the first project changes nothing in the copy. The copy is copied again, beside itself, under the name that is offered ("piece, second version 2"), again without the Trash | yes |
| What is refused, and a copy that is broken off. A project is not copied into itself or onto itself, not onto another project, not onto a folder that holds something, and a folder that is no project is not copied; in each case nothing is made. A copy that is broken off after three files, into an empty folder that was there before, leaves that folder without a project.json, so that it is no project, and says where it is. The project it was copied from is untouched every time | yes |

## 71. The open engine: every note as one OSC message (stage 15c)

A voice on the open engine is played by a patch of one's own. Maket sends every note at its moment as one OSC message, to the address its instrument has in the project, in the form bach.roll gives a note when it plays: `note`, the voice number, the channel, then in brackets the onset, the note with all it has, and the chord's flags. These rows check the list, the message, what the project keeps, which notes a play holds, and that each reaches its own place on this computer. What Max makes of them is tried by hand.

| Check | Passed |
|---|---|
| A note becomes the list bach.roll gives when it plays: note, the voice number, the channel, then the onset, the note (pitch in cents, duration, velocity, the glide, every slot with its number, its flags) and the chord's flags | yes |
| The list travels as one OSC message: every word an argument of its own (a number as a number, a name as a text), every bracket a text of its own, so that Max hands bach's objects the list as they read it; a name bach would take for a number, a pitch or a bracket gets its backtick, a text with spaces stays one argument, and the message read back gives the same list (316 bytes for this note) | yes |
| An instrument on the open engine has an address of its own in the project: a computer, a port, the address of the message, the voice number and the channel a note carries, and a delay; without one it is silent. What cannot be is refused (a host with a space, a port of 0 or 70000, an address with a space, voice 0, channel 17, a delay of 6000 or -150 ms, an instrument on another engine); an instrument that has no voice number yet shows the first one no other has; all of it is kept in the project's file, and taking the address away leaves the rest | yes |
| A play holds one message for every note of a voice on the open engine whose instrument has an address, each for its instrument's own place, with its voice number and channel, in the order they leave; a voice whose instrument has none is named and stays silent. A note is sent as its snippet keeps it: its level from 0 to 1 where conTimbre's goes to 0 to 127, an llll as it stands | yes |
| Play from the middle sends a note that sounds there at once, with what is left of it: its pitch where the glide has come, the rest of the glide, and every curve going on from the value it has there; a note that sounds at the end of a loop or of a block ends there, its curves at the value they have there. A text and an llll stay whole. A block that plays twice as slow sends the note twice as long, its curves with it; what is muted is not sent | yes |
| Round a loop every pass holds the notes of the loop anew, and a note that sounds where the loop begins with what is left of it. A note that holds more than fits in one message (9000 bytes: here a curve of 2000 points) is left out and counted, the others go. A roll outside a project has no addresses: its voices on the open engine are named, and when nothing else plays the play is refused with the reason | yes |
| A play through the transport, heard by two listeners on this computer: each instrument's notes arrive at its own port under its own address, none before its moment, the notes of the instrument with a delay of 150 ms that much after theirs; the note that sounds where play begins comes first, with what is left of it | yes |
| Stop forgets the notes that wait: of four notes a second apart the first has left, three wait, and after Stop none of them is sent | yes |
| A project to try the stage on is written to `Temp/written by Maket/Open engine of 15c by Maket`: the snippet "for a patch" with the voices "grains" and "filter" on the open engine and "tone" on Maket's synth, a note every second, the third of grains long with a glide, a name, a level and a curve in the added slot "spread". The instrument "grains" goes to this computer, port 46010, where the patch "Maket open engine" listens; "filter" has no address yet. The build surface holds the snippet whole, a part of it that begins in the middle of the long note, and that part twice as slow | yes |


## 72. The open engine: the transport, the markers, a curve as a stream (stage 15d)

A patch can follow Maket: the place of an instrument on the open engine is told when play begins and where, when the loop goes round, where the playhead is, each marker at its moment, the end, and Stop. A curve in a slot the instrument names goes as a stream of values while its note sounds, in place of whole with the note. On Stop every open instrument is told to end what it was sent. These rows check the messages, what a play holds, and that a listener on this computer hears them in their order.

| Check | Passed |
|---|---|
| The messages of the transport: `/maket/play`, `/maket/stop`, `/maket/end` and `/maket/playhead` with a place in ms, `/maket/loop` with its two ends, `/maket/alloff` with a voice number and a channel; a marker as bach.roll gives it when it plays (the word marker, its name, its place, its role and what belongs to the role; several names as a list, `none` without one) | yes |
| Who is told: the place of every instrument that follows the transport, each place once (two instruments at one place: the shorter time between two places of the playhead counts; 0 for both: none are sent); an instrument set to notes only and one without an address are not told | yes |
| A curve as a stream: of an instrument that names slots 2 and 7 the notes go without those two curves (the name and the llll stay with the note; an llll that is named too stays as well), and each curve goes as values to `/maket/slot`, with the voice number, the channel, the slot, the value, and the onset and pitch of its note: the first at the note's moment, one every 100 ms, the last at its end, a value that stays not said again; they carry the instrument's delay | yes |
| A note entered in its middle has its stream from there: the first value is the curve's value at the place of entry, the last its value where the pass ends, and the onset and pitch in each value are those of the note as it is sent. In a block twice as slow the same values lie over twice the time. A play that would hold more values than a play may (here 20 for the trial; 400,000 in use) has them further apart, by a whole factor | yes |
| The project keeps for each instrument whether its place is told of the transport, how often the playhead's place is sent, which slots go as streams, how often a stream has a value, and the address of the values. What cannot be is refused (a slot that holds a text or an llll, a slot that does not exist, the playhead every 5 or 20000 ms, a value every 2 or 2000 ms, an address with a space, the address of the notes). A project of stage 15c, which says none of it, opens with the transport told, the playhead every 100 ms and no streams | yes |
| A play from 400 ms, heard by a listener on this computer: `/maket/play 400` first, then the first note; the playhead's place every 100 ms; the markers that lie ahead, each at its moment, the one on the very end too (the one before the place of entry is not sent); the note with a level in a streamed slot without that curve, and right after it the first of the curve's five values; and `/maket/end` when the last note has ended, 1000 ms after the play began. None leaves before its moment. (Until this stage a play of open voices alone ended where its last note began: that is repaired.) | yes |
| Round a loop: `/maket/loop` with its two ends before `/maket/play`, and again each time the loop goes round, at that moment. Stop: what waits is forgotten, `/maket/stop` says where the playhead was, and every open instrument gets `/maket/alloff` with its voice number and channel; nothing arrives after it, and no end is told | yes |
| Where only something else plays (the sounds of the build surface) a patch that follows is told all the same: the play, the playhead's place up to where that ends, and the end there. When nobody follows, such a play is refused as before | yes |
| A project to try the stage on is written to `Temp/written by Maket/Open engine of 15d by Maket`: the snippet "followed" as the one of 15c, with the markers "begin", "long note" and "coda". Both open instruments go to this computer, port 46010, where the patch "Maket open engine" listens: "grains" under /maket/note with its level (slot 2) as a stream, a value every 50 ms, "filter" under /filter. The build surface holds the snippet whole and a part that begins in the middle of the long note | yes |


## 73. The last stage: a debugger for scripts, the list searched, colours for folders, Help (stage 15f)

By Joost's word of 25 Dec 2026 the last two stages of the plan are built as one. A script can be run so that it stops at a marked line, with the values of its names told there, and goes on to the next marked line, line by line, or not at all; a run can be tried, with what it would change listed and nothing changed. The list of snippets is searched by name, a folder has a colour, and Maket has a Help menu. These rows check what can be checked without a window.

### Where a run can stop

The engine that runs scripts has no debugger to ask. A run that is to stop is prepared: at the beginning of every line on which a statement begins a question is written, *does the run stop here?*, and the lines keep their numbers. A line in the middle of a statement, of a list or of a text takes none, and neither does the line after an `if (...)` or an `else` without braces, where the question would take the place of what the `if` governs.

| What | As expected |
|---|---|
| Of a script of 35 lines with a loop, an `if` without braces, a text over two lines, a list in braces with a function in it, a comment over two lines, a `switch`, a `do` with its `while` on a line of its own and a regular expression, these lines can take a stop: 1 2 3 4 5 8 12 15 19 20 21 23 24 26 28 29 32 33 35 | yes |
| The names the script declares, in their order, each once: all sum count i o x z g p q pattern half (after `const`, `let` and `var`, several in one declaration too, and the parameters of its functions) | yes |
| The prepared script has as many lines as the script, so that a fault names the same line; after a comment that ends on a line the question stands behind the comment, not in it | yes |
| Run prepared but with no line of it marked, the script posts what it posts as written (i is 0  and more / one / i is 2  and more / 6 3 13 6.5), and stops nowhere | yes |

### A run that stops

| What | As expected |
|---|---|
| With lines 4, 13 and 33 marked the run stops at 4 4 4 15 33: three times in the loop, then in the function of the list (line 13 is no place for a stop, so its stop went to the next line that is one, and the run says so: "line 13: no statement begins there, so the run stops at line 15"), then at 33 | yes |
| At each stop the names that have a value there are told with it: in the loop `i` 0, then 2 with `sum` 1; in the function `x` 3; at line 33 `z` 6, `half` 6.5 and `o` {"a":1}. A name that is not yet made (`z` in the loop), one that is out of reach (`i` after the loop) and a function (`g`) are not told | yes |
| Begun with Step and sent on line by line, the run stops at every line on which a statement begins, in the order they are run: 1 2 3 4 5 8 4 5 4 5 8 12 19 15 20 21 23 24 28 29 29 29 32 33 35 | yes |
| From a marked line (12) two steps (19, and 15 inside the function), then on: the next stop is the next marked line (32) | yes |
| Ended at a stop, the run is a stopped run: it returns nothing and nothing is changed ("The script was stopped.") | yes |
| A script that may run 1 s stands still three times for half a second and ends well: the time at a stop is not counted (it ran 0.00 s by its own count) | yes |
| A script that never ends is still stopped by its limit after a stop: "The script ran longer than 0.6 s and was stopped. Nothing was changed." | yes |
| Stop, pressed while the run stands still, ends it there | yes |
| A fault in a run with stops names the line it has in the script ("Line 3: ReferenceError: 'nothere' is not defined."); a script that cannot be read is not prepared and says where ("Line 2: SyntaxError: expecting ')'.") | yes |
| Seven scripts in other hands (no semicolons, bodies without braces, a chain of calls over lines, try and catch, a class, a label, a line that begins with a bracket) each give the same when run stepping, with a stop at every place for one (32 stops in all), as when run as written | yes |

### A run that is only tried

*Try* runs the script on a copy of the roll and tells what a run would change, note by note; the roll is not touched.

| What | As expected |
|---|---|
| The example *a fault to find*, tried on five notes: a line for each, with what would change ("the note at 0 ms, voice 0, mc 6000: vel 100 → 40", "the note at 0 ms, voice 1, mc 4800: vel 80 → 127"): the fault shows before a note is touched | yes |
| A script that moves a note and shortens it, sends one to the other voice, takes one out, adds a new one and makes a second note of the first: each is told, and a note that comes back as it was is not (the note at 0 ms, voice 0, mc 6000: onset 0 → 250; dur 400 → 100 | the note at 500 ms, voice 0, mc 6100: voice 0 → 1 | new: voice 0, onset 3000 ms, mc 7250.5, dur 300 ms, vel 100 | new, made of the note at 0 ms, voice 0, mc 6000: voice 0, onset 0 ms, mc 6600, dur 400 ms, vel 100 | taken out: the note at 1000 ms, voice 0, mc 6200) | yes |
| A script that returns the notes as they were has nothing to tell; a long list ends with how many more there are ("and 2 more"); the roll is as it was after all of it | yes |

### The list searched, and a colour for a folder

| What | As expected |
|---|---|
| "pizz" shows the three snippets that have it in their name, each under its folders, which are shown open though *Strings* is closed in the list; the folders that hold none are left out: [Strings] >[Low] >>Cello pizz >>Bass pizz long Loose pizz | yes |
| Every word typed must be in the name, in any order; capitals and accents are of no account ("flute eol" finds Flûte éolienne) | yes |
| A folder whose own name holds what is typed shows all that is in it ("winds": [Winds] >Flûte éolienne >Oboe); what nothing holds shows nothing; nothing typed shows the list as it is | yes |
| A folder is given a colour by its name (one of red, orange, yellow, green, teal, blue, purple, pink, grey); a folder in it without one of its own shows the same, and so does every snippet in them; a snippet in no folder has none | yes |
| A folder's own colour wins over that of the folder it lies in, the colours are kept with the folders in the project's file, and a colour taken away gives the folder the colour of the one it lies in again; the nine colours are nine different ones | yes |
| A library of 3000 snippets in 60 folders is searched six times, as "pizz long" is typed letter by letter, in 93.168 ms here; the last search finds 75 snippets | yes |
| A project to try the stage on is written to `Temp/written by Maket/Last stage of 15f by Maket`: twenty snippets, sixteen of them in five folders (*Strings* blue with *Low strings* in it, *Winds* green with *Flutes* orange in it, *Percussion* without a colour and closed), eight blocks on the build surface. Opened again, "pizz" finds four snippets, "long tone" three, "flute" the three of the folder *Flutes*, and each snippet has the colour of its folder | yes |
| Two preferences: *Blocks show the colour of their snippet's folder* (on), and *Show the test pages in Utilities* (off: the pages of the first steps, OSC test, Timing test, conTimbre test and ePlayer study, are put away until it is set) | yes |

### Help, and a Mac that never ran Maket

The Help window shows topics written for it, which are files of the repository, and pages Maket makes of its own tables of keys, preferences and commands. The window itself is tried by hand; these rows check what it shows.

| What | As expected |
|---|---|
| The Help's topics are the files `Help/help-*.md` of the repository, built into the app: 16 topics (70 thousand characters), each with a title of its own, in the order of their numbers, *Getting started* first | yes |
| A topic is read into what the window shows: its title, headings of two sizes, paragraphs (lines that follow each other are one), list items and lines of code, with the signs of the markup taken out; every topic reads so, its title first | yes |
| Three pages of Help are made by Maket of what it knows of itself, so that they cannot fall behind: *Keys and mouse* with all 246 keys and gestures, *The preferences* with all 54 settings, *The Edition commands* with all 40 commands, each with what it is for | yes |
| The page of the keys tells them as they are set on this Mac: *Search in the list of snippets* with its key, *Maket Help* with "no key"; a key given to it on *Keys and mouse* is on the page the next time it is opened | yes |
| The page *About Maket* holds the version as Maket shows it (`0.2.0 rc18c`, no build stage beside it), the credits (the file `Help/credits.txt`, each of its lines kept a line), the statement that bach is its makers' work and that nothing of its code is in Maket, the licence in a few words (AGPL, version 3, no warranty) and what Maket is built on, each with its licence: JUCE with QuickJS, Verovio, Bravura, TinySoundFont; the licence in full is the last topic | yes |
| Help is searched as a whole: a topic is found when it holds every word typed, capitals of no account ("soundfont" finds 11 topics, *Instruments* among them; "STANDARD pitch" the page of the preferences; "stands still marked line" the topic on scripts; words no topic holds find none), and an empty field shows all 20 | yes |
| The topics hold what was noted for a manual on the way: in a script voices are counted from 0 (*Scripts*); to drag a note between the lines of the time grid, begin the drag first and hold ⌃ after (*Editing notes*); and *Getting started* goes through what a Mac that never ran Maket has to be told: the ePlayer's address, the audio output, the folders, a first project | yes |
| A Mac that never ran Maket has no settings, no keys and no list of projects: each is read as empty without a problem and the standards count (the ePlayer at 127.0.0.1, port 46001; no audio output chosen; every key as built). Maket knows by the missing settings that it is new there, says so on its start panel and opens Help on *Getting started*; the settings are written then, so that it happens once | yes |

## 74. The helper that writes scripts (stages 18a to 18c)

With the address of a model server in the preferences, the script window has a field in which a script is described in words. A language model on this computer or in the home network writes it; Maket tries it on a copy of the roll and hands an error back with its line; only a script that ran comes into the editor, and it is not applied. These checks use no model: a stand-in gives fixed answers, and a small server inside the test program speaks as a model server does. How good a real model is, is measured by `./build.sh bench` on the machine that has one.

| Check | Result |
|---|---|
| The address of a model server is read as it is typed (`127.0.0.1:11434`, `http://localhost:1234/v1`, a computer of the home network); one on the internet, one with https, one without a port and anything else is refused, with the reason in words | yes |
| The preferences of the helper: no address when new, so there is no helper and nothing is sent; the selected notes are seen and saved scripts serve as examples (Joost's words on H4 and H5); three tries | yes |
| What a model is told of Maket ("the card") is made of Maket's own tables: every function `help()` lists and every Edition command a script can call, with its settings; 16275 signs | yes |
| The four examples in the card run as they stand | yes |
| Of the libraries and saved scripts only what is near to the request goes with it: a function that shares its words, with its help line and the call from the library's file of examples; a short script on the same subject; not the rest | yes |
| The snippet in words: its voices with their curve slots, how many notes are selected and the first 16 of them; with that preference off no note is told; with nothing selected the model is told to make new material | yes |
| *Copy for a chat* gives the card, the voices and the script in the editor as one text; the selected notes are not in it, whatever the preference says | yes |
| The script is taken out of an answer in the forms models write: between fences, with thoughts before it or remarks behind it, with the last fence forgotten, without fences; an answer in words is told as words | yes |
| A script that fails goes back to the model with the line and the error ("Line 3: ReferenceError: 'quarter' is not defined."); the second one ran and is given on, with how it went: 12 notes changed | yes |
| The trials are on copies: the roll the helper was handed is as it was | yes |
| A script that runs without doing anything does not pass: one that returns nothing, one that returns every note as it was, one with notes that cannot be used, one that changes a selection that is empty, one that takes every note away; one that only writes in the console does | yes |
| A script that calls what is not there, or hides a function behind a variable of the same name, is told so in words the model can use, and so is a script that comes back unchanged; the helper gives up after its three tries, and after its time; Stop ends it while the model writes, and while a script is on trial | yes |
| The script in the editor goes with a request to change it, and a question about it is answered in words; a server that read far less than it was sent (its context length is too small) is named as the cause | yes |
| A library that cannot be read is told at once: no other try would help | yes |
| A model server is spoken to in the form Ollama, LM Studio, oMLX and llama.cpp share: with no model named the first that can hold a talk is taken from its list, the answer is read while it comes in, in whatever pieces it arrives, and the model is asked not to think at length first | yes |
| What goes wrong is said in words: a model the server does not have, no server at the address; a server that does not know the fields that turn thinking off is asked again without them; Stop breaks the connection off at once | yes |
| The bench has 24 requests, each with a check of the result; a script written by hand passes each of them, and one that does something else passes none | yes |
| For examples to train on, each request gets a test roll of its own, and a script runs on each of sixty; the file of requests leaves out remarks, a request that is there twice, and the bench's own requests, which stay the measure | yes |
| A script that passed gives an example with exactly the words Maket sends, and a second one with the error and its correction when one came first; the model is asked once more whether the script does what was asked, with the notes before and after | yes |
| The composer's libraries come first: "overtones" finds the function for the harmonic series, a function that is named is always told of, arguments that hold a call or go on over a line are read whole, and after an error the function that was called is explained once more | yes |
| A request for examples can name the library function it is there for, and an example says which libraries it touches, so that those of one library can be left out later | yes |

## 75. Test material

The files Joost puts in the repository's `Temp` folder are what the coming steps are tested on. This section lists what the program finds there; nothing is read yet. A missing file is not a failed check at this stage.

| File in `Temp` | Size |
| --- | --- |
| `from Joost/Ab low 001 (partials).txt` | 184.7 KB |
| `from Joost/Ab low 001 - EI.sdif` | 128.2 KB |
| `from Joost/Ab low 001 - RF.sdif` | 128.2 KB |
| `from Joost/bach-master.zip` | 18.1 MB |
| `from Joost/Doodsbed - priem-harmonie snippets v1e.json` | 107.9 KB |
| `from Joost/multiseq-example.omi` | 2.8 KB |
| `from Joost/OMLibs.zip` | 45.0 MB |
| `from Joost/S1 harmonie chordseq.omi` | 1.8 KB |
| `from Joost/Situation3 OMLib.zip` | 886.0 KB |
| `from Joost/voorzin_score_v1a.txt` | 76.9 KB |
| `from Joost/voorzin_score_v1a_roll.txt` | 20.1 KB |
| `library 3b/screenshots/library thumbnails.jpg` | 973.8 KB |
| `Mapping 1e/20261123-090222 doodsbed final v1c scast maket commands.txt` | 38.3 KB |
| `Mapping 1e/20261123-090222 doodsbed final v1c scast max log.txt` | 68.3 KB |
| `Mapping 1e/20261123-091638 doodsbed final v1c scast maket commands.txt` | 38.3 KB |
| `Mapping 1e/20261123-091638 doodsbed final v1c scast max log.txt` | 67.9 KB |
| `Mapping 1e/20261123-120827 Bult - maquette final scast maket commands.txt` | 68.3 KB |
| `Mapping 1e/20261123-120827 Bult - maquette final scast max log.txt` | 152.4 KB |
| `Mapping 1e/20261123-121314 Bult - maquette final scast maket commands.txt` | 68.3 KB |
| `Mapping 1e/20261123-121314 Bult - maquette final scast max log.txt` | 147.4 KB |
| `Mapping 1e/mapping results.txt` | 12.4 KB |
| `Order 1f1/20261123-171128 doodsbed final v1c scast maket commands.txt` | 7.6 KB |
| `Order 1f1/20261123-171128 doodsbed final v1c scast max log.txt` | 6.9 KB |
| `Order 1f1/20261123-171307 doodsbed final v1c scast maket commands.txt` | 7.6 KB |
| `Order 1f1/20261123-171307 doodsbed final v1c scast max log.txt` | 6.9 KB |
| `Order 1f1/20261123-171439 doodsbed final v1c scast maket commands.txt` | 7.6 KB |
| `Order 1f1/20261123-171439 doodsbed final v1c scast max log.txt` | 6.9 KB |
| `Order 1f1/20261123-171748 doodsbed final v1c maket play send log.txt` | 4.3 KB |
| `Order 1f1/20261123-171922 doodsbed final v1c maket play send log.txt` | 4.3 KB |
| `Order 1f1/20261123-172051 doodsbed final v1c maket play send log.txt` | 4.3 KB |
| `Order 1f1/20261123-172231 doodsbed final v1c maket play send log.txt` | 4.7 KB |
| `Order 1f1/20261123-172402 doodsbed final v1c maket play send log.txt` | 4.7 KB |
| `Order 1f1/20261123-172528 doodsbed final v1c maket play send log.txt` | 4.7 KB |
| `Order 1f1/20261123-174650 doodsbed final v1c maket play send log.txt` | 4.7 KB |
| `Order 1f1/20261123-174806 doodsbed final v1c maket play send log.txt` | 4.3 KB |
| `Order 1f1/mapping results.txt` | 5.3 KB |
| `quantise examples/1r - strong pulse (accelerando).txt` | 11.5 KB |
| `quantise examples/1s - strong pulse (accelerando) v1b.txt` | 11.9 KB |
| `quantise examples/1s - strong pulse (accelerando).musicxml` | 23.4 KB |
| `quantise examples/1s - strong pulse (accelerando).txt` | 13.7 KB |
| `quantise examples/2r - irregular rhythms (quantized) xml exp.musicxml` | 15.7 KB |
| `quantise examples/2r - irregular rhythms.txt` | 12.8 KB |
| `quantise examples/2s - irregular rhythms v1b.txt` | 14.9 KB |
| `quantise examples/2s - irregular rhythms v1c.txt` | 14.9 KB |
| `quantise examples/2s - irregular rhythms.musicxml` | 26.7 KB |
| `quantise examples/2s - irregular rhythms.txt` | 14.4 KB |
| `quantise examples/3r - chords (mu32 - policy divisions).txt` | 13.9 KB |
| `quantise examples/3s - chords (mu32 - policy divisions).musicxml` | 126.1 KB |
| `quantise examples/3s - chords (mu32 - policy divisions).txt` | 30.9 KB |
| `quantise examples/4r - independent voices.txt` | 45.8 KB |
| `quantise examples/4s - independent voices.musicxml` | 261.6 KB |
| `quantise examples/4s - independent voices.txt` | 90.8 KB |
| `quantise examples/5r - long glissandi.txt` | 16.8 KB |
| `quantise examples/5s - long glissandi.musicxml` | 79.7 KB |
| `quantise examples/5s - long glissandi.txt` | 32.3 KB |
| `quantise examples/xml exp/5r - long glissandi exp01.musicxml` | 29.9 KB |
| `Roll editing 4d/roll with groups.txt` | 30.0 KB |
| `Roll view 2/inspector/appearance 1.png` | 195.4 KB |
| `Roll view 2/inspector/appearance 2 + behavior.png` | 186.1 KB |
| `Roll view 2/inspector/color.png` | 262.9 KB |
| `Roll view 2/inspector/description + edit.png` | 223.3 KB |
| `Roll view 2/inspector/font & just intonation.jpg` | 175.7 KB |
| `Roll view 2/inspector/notation until play.jpg` | 244.3 KB |
| `Roll view 2/inspector/settings + show 1.jpg` | 231.2 KB |
| `Roll view 2/inspector/show 2 + slots 1.jpg` | 222.7 KB |
| `Roll view 2/inspector/slots 2.jpg` | 283.4 KB |
| `Roll view 2/roll comparisons/doodsbed - maket.jpg` | 1.4 MB |
| `Roll view 2/roll comparisons/doodsbed - scast.jpg` | 1.8 MB |
| `Roll view 2/roll comparisons/mixed_roll_example_01h_changed by maket - maket.jpg` | 558.9 KB |
| `Roll view 2/roll comparisons/mixed_roll_example_01h_changed by maket - scast.jpg` | 730.1 KB |
| `Roll view 2/roll txt/Bult.txt` | 95.3 KB |
| `Roll view 2/roll txt/Capriccio nazin.txt` | 54.4 KB |
| `Roll view 2/roll txt/Capriccio voorzin.txt` | 32.5 KB |
| `Roll view 2/roll txt/Doodsbed.txt` | 57.1 KB |
| `Roll view 2/roll txt/Draaikolk.txt` | 51.5 KB |
| `Roll view 2/roll txt/FMmod.txt` | 11.5 KB |
| `Roll view 2/roll txt/FMmod_old.txt` | 11.0 KB |
| `Roll view 2/roll txt/Mexican Bird.txt` | 30.7 KB |
| `Roll view 2/roll txt/Mixed_roll_example_01h.txt` | 17.2 KB |
| `Roll view 2/roll txt/Priem boventonen.txt` | 12.0 KB |
| `Roll view 2/screenshots/accidental comparison (maket).jpg` | 652.6 KB |
| `Roll view 2/screenshots/accidental comparison (scast).jpg` | 825.1 KB |
| `Roll view 2/screenshots/Bult pic1.jpg` | 1.3 MB |
| `Roll view 2/screenshots/Bult pic2.jpg` | 1.3 MB |
| `Roll view 2/screenshots/Bult pic3.jpg` | 1.9 MB |
| `Roll view 2/screenshots/Bult pic4 (detail).jpg` | 1.3 MB |
| `Roll view 2/screenshots/Capriccio nazin pic1.jpg` | 1.6 MB |
| `Roll view 2/screenshots/Capriccio voorzin pic1.jpg` | 2.0 MB |
| `Roll view 2/screenshots/Doodsbed pic1.jpg` | 1.6 MB |
| `Roll view 2/screenshots/Doodsbed pic2.jpg` | 1.7 MB |
| `Roll view 2/screenshots/Doodsbed pic3 (detail).jpg` | 1.3 MB |
| `Roll view 2/screenshots/Draaikolk pic1.jpg` | 1.9 MB |
| `Roll view 2/screenshots/FMmod pic1.jpg` | 976.4 KB |
| `Roll view 2/screenshots/Mexican Bird pic1.jpg` | 952.9 KB |
| `Roll view 2/screenshots/Mexican Bird pic2 (detail with selection scaling rectangle).jpg` | 665.8 KB |
| `Roll view 2/screenshots/Mix_roll_example_01h pic1.jpg` | 1.4 MB |
| `Roll view 2/screenshots/Mix_roll_example_01h pic2.jpg` | 1.4 MB |
| `Roll view 2/screenshots/Mix_roll_example_01h pic3.jpg` | 1.4 MB |
| `Roll view 2/screenshots/Mix_roll_example_01h pic4 (detail 2).jpg` | 1.1 MB |
| `Roll view 2/screenshots/Mix_roll_example_01h pic4 (detail).jpg` | 1.1 MB |
| `Roll view 2/screenshots/Mix_roll_example_01h pic4.jpg` | 1.4 MB |
| `Roll view 2/screenshots/Priem boventonen pic1.jpg` | 2.0 MB |
| `Soundfont 4g2/GeneralUser-GS LICENSE.txt` | 2.2 KB |
| `Soundfont 4g2/GeneralUser-GS.sf2` | 30.8 MB |
| `Soundfont 4g2/README.md` | 969 bytes |
| `Study 1f2/20261123-182406 player study plan.txt` | 3.9 KB |
| `Study 1f2/20261123-182406 player study send log.txt` | 73.1 KB |
| `Study 1f2/20261123-200617 player study 2 plan.txt` | 4.5 KB |
| `Study 1f2/20261123-200617 player study 2 send log.txt` | 49.7 KB |
| `Study 1f2/20261124-080034 doodsbed final v1c maket play send log.txt` | 20.1 KB |
| `Study 1f2/20261124-080404 doodsbed final v1c maket play send log.txt` | 47.8 KB |
| `Study 1f2/20261124-080522 doodsbed final v1c maket play send log.txt` | 277 bytes |
| `Study 1f2/20261124-080814 player study 3 plan.txt` | 4.1 KB |
| `Study 1f2/20261124-080814 player study 3 send log.txt` | 73.0 KB |
| `Study 1f2/20261124-093655 doodsbed final v1c maket play send log.txt` | 5.4 KB |
| `Study 1f2/20261124-093716 doodsbed final v1c maket play send log.txt` | 1.1 KB |
| `Study 1f2/20261124-093748 doodsbed final v1c maket play send log.txt` | 9.2 KB |
| `Study 1f2/20261124-114506 doodsbed final v1c maket play send log.txt` | 752 bytes |
| `Study 1f2/20261124-114721 doodsbed final v1c maket play send log.txt` | 7.0 KB |
| `Study 1f2/20261124-115012 doodsbed final v1c maket play send log.txt` | 22.3 KB |
| `Study 1f2/20261124-134621 doodsbed final v1c maket play send log.txt` | 7.4 KB |
| `Study 1f2/20261124-134813 doodsbed final v1c maket play send log.txt` | 2.8 KB |
| `Study 1f2/20261124-134920 doodsbed final v1c maket play send log.txt` | 15.3 KB |
| `Study 1f2/20261124-135303 doodsbed final v1c maket play send log.txt` | 47.7 KB |
| `Study 1f2/20261124-135421 doodsbed final v1c maket play send log.txt` | 2.4 KB |
| `Study 1f2/20261124-135816 doodsbed final v1c maket play send log.txt` | 45.4 KB |
| `Study 1f2/20261124-141044 player study 6 plan.txt` | 10.4 KB |
| `Study 1f2/20261124-141044 player study 6 send log.txt` | 53.1 KB |
| `Study 1f2/20261124-154002 doodsbed final v1c maket play send log.txt` | 5.3 KB |
| `Study 1f2/20261124-162037 player study 7 plan.txt` | 2.6 KB |
| `Study 1f2/20261124-162037 player study 7 send log.txt` | 2.9 KB |
| `Study 1f2/20261124-162110 player study 7 plan.txt` | 2.6 KB |
| `Study 1f2/20261124-162110 player study 7 send log.txt` | 5.4 KB |
| `Study 1f2/20261124-162450 doodsbed final v1c maket play send log.txt` | 25.3 KB |
| `Study 1f2/20261124-162554 doodsbed final v1c maket play send log.txt` | 6.9 KB |
| `Study 1f2/20261124-162622 doodsbed final v1c maket play send log.txt` | 6.9 KB |
| `Study 1f2/temp notes.txt` | 2.2 KB |
| `support materials/01a doodsbed roll stats.txt` | 59.7 KB |
| `support materials/01b doodsbed roll resave after dump.txt` | 56.6 KB |
| `support materials/02a mixed_roll_example_01h roll stats` | 8.3 KB |
| `support materials/02b mixed_roll_example_01h resave after dump.txt` | 17.2 KB |
| `support materials/1c maket log.txt` | 3.3 KB |
| `support materials/1c max log.txt` | 2.8 KB |
| `support materials/Bult - maquette final.txt` | 94.2 KB |
| `support materials/Bult maquette.cePlayerOrc` | 3.3 MB |
| `support materials/cpe%.maxpat` | 9.0 KB |
| `support materials/cpe_poly.maxpat` | 44.5 KB |
| `support materials/doodsbed final v1c#.txt.txt` | 57.1 KB |
| `support materials/doodsbed final v1c.txt` | 56.1 KB |
| `support materials/doodsbed kwintet.cePlayerOrc` | 2.4 MB |
| `support materials/mixed_roll_example_01h.txt` | 17.2 KB |
| `support materials/roll tests s1b.maxpat` | 100.8 KB |
| `support materials/ScAst icon inverted.jpg` | 76.7 KB |
| `Timing 1d/20261122-192950 dense maket test1 - overdrive IO vector 512 Signal v max log.txt` | 97.8 KB |
| `Timing 1d/20261122-192950 dense maket test1 - overdrive IO vector 512 Signal v send log.txt` | 188.5 KB |
| `Timing 1d/20261122-193138 dense maket test1 - overdrive IO vector 512 Signal v max log.txt` | 98.6 KB |
| `Timing 1d/20261122-193138 dense maket test1 - overdrive IO vector 512 Signal v send log.txt` | 194.2 KB |
| `Timing 1d/20261122-193333 dense maket test1 - overdrive IO vector 1024 Signal  max log.txt` | 98.6 KB |
| `Timing 1d/20261122-193333 dense maket test1 - overdrive IO vector 1024 Signal  send log.txt` | 194.2 KB |
| `Timing 1d/20261122-193530 dense maket test1 - overdrive IO vector 512 Signal v max log.txt` | 97.9 KB |
| `Timing 1d/20261122-193530 dense maket test1 - overdrive IO vector 512 Signal v send log.txt` | 188.5 KB |
| `Timing 1d/20261122-193624 dense maket test1 - overdrive IO vector 512 Signal v max log.txt` | 97.7 KB |
| `Timing 1d/20261122-193624 dense maket test1 - overdrive IO vector 512 Signal v send log.txt` | 194.0 KB |
| `Timing 1d/20261122-194644 dense maket test1 - overdrive IO vector 512 Signal v max log.txt` | 158.8 KB |
| `Timing 1d/20261122-194644 dense maket test1 - overdrive IO vector 512 Signal v send log.txt` | 193.3 KB |
| `Timing 1d/20261122-194818 dense maket test1 - overdrive IO vector 512 Signal v max log.txt` | 150.0 KB |
| `Timing 1d/20261122-194818 dense maket test1 - overdrive IO vector 512 Signal v send log.txt` | 193.4 KB |
| `Timing 1d/20261122-195010 dense maket test4 - overdrive off max log.txt` | 97.8 KB |
| `Timing 1d/20261122-195010 dense maket test4 - overdrive off send log.txt` | 193.9 KB |
| `Timing 1d/20261122-195207 dense maket test5 - overdrive on - scheduler in audi max log.txt` | 97.8 KB |
| `Timing 1d/20261122-195207 dense maket test5 - overdrive on - scheduler in audi send log.txt` | 194.0 KB |
| `Timing 1d/20261122-195814 dense maket test6b - overdrive on - io vector 512 -  max log.txt` | 98.6 KB |
| `Timing 1d/20261122-195814 dense maket test6b - overdrive on - io vector 512 -  send log.txt` | 194.0 KB |
| `Timing 1d/20261122-200039 long maket test7 - overdrive on - io vector 512 - s max log.txt` | 216.7 KB |
| `Timing 1d/20261122-200039 long maket test7 - overdrive on - io vector 512 - s send log.txt` | 418.8 KB |
| `Timing 1d/20261122-200711 long maket test7b - overdrive on - io vector 512 -  max log.txt` | 216.7 KB |
| `Timing 1d/20261122-200711 long maket test7b - overdrive on - io vector 512 -  send log.txt` | 417.8 KB |
| `Timing 1d/20261122-204355 long maket test7d - overdrive on - io vector 512 -  max log.txt` | 216.7 KB |
| `Timing 1d/20261122-204355 long maket test7d - overdrive on - io vector 512 -  send log.txt` | 418.1 KB |
| `Timing 1d/20261122-213411 long maket Test8 - overdrive on - scheduler in audi max log.txt` | 218.4 KB |
| `Timing 1d/20261122-213411 long maket Test8 - overdrive on - scheduler in audi send log.txt` | 419.3 KB |
| `Timing 1d/20261122-214401 long maket Test 8b - conditions same as 8a - Maket  max log.txt` | 218.4 KB |
| `Timing 1d/20261122-214401 long maket Test 8b - conditions same as 8a - Maket  send log.txt` | 418.2 KB |
| `Timing 1d/20261122-222212 long maket Test9 - usual settings - bringing other  max log.txt` | 216.6 KB |
| `Timing 1d/20261122-222212 long maket Test9 - usual settings - bringing other  send log.txt` | 418.4 KB |
| `Timing 1d/test2 from max OSC log` | 181.8 KB |
| `Timing 1d/test3 from max OSC log` | 180.6 KB |
| `Timing 1d/test4 from max OSC log (overdrive off)` | 82.2 KB |
| `Timing 1d/test5 from max OSC log (overdrive on - scheduler in audio interrupt on)` | 81.6 KB |
| `Timing 1d/test6b from max OSC log (overdrive on - scheduler in audio interrupt on)` | 98.6 KB |
| `Timing 1d/timing details.txt` | 14.7 KB |
| `Timing 1d/timing passage dense.txt` | 54.1 KB |
| `Timing 1d/timing passage long.txt` | 124.9 KB |
| `Timing 1d/timing results.md` | 3.8 KB |
| `written by Maket/A drone for the closing of step 7 by Maket.wav` | 1.1 MB |
| `written by Maket/Accidentals by Maket.txt` | 4.9 KB |
| `written by Maket/bach shelf of 10d by Maket.json` | 80.1 KB |
| `written by Maket/Clicks for Synth and conTimbre by Maket.wav` | 1.6 MB |
| `written by Maket/Closing passage by Maket (for ScAst).txt` | 12.7 KB |
| `written by Maket/Closing project by Maket/project.json` | 540 bytes |
| `written by Maket/Closing project by Maket/Snippets/d2324b89.json` | 296 bytes |
| `written by Maket/Closing project by Maket/Snippets/d2324b89.roll.txt` | 12.7 KB |
| `written by Maket/Closing project by Maket/Soundfonts/GeneralUser-GS.sf2` | 30.8 MB |
| `written by Maket/Closing project of step 7 by Maket/project.json` | 1.2 KB |
| `written by Maket/Closing project of step 7 by Maket/Snippets/0bc21e82.json` | 5.7 KB |
| `written by Maket/Closing project of step 7 by Maket/Snippets/f558d9b6.json` | 637 bytes |
| `written by Maket/Closing project of step 7 by Maket/Snippets/f558d9b6.roll.txt` | 17.2 KB |
| `written by Maket/Closing project of step 7 by Maket/Sounds/0bc21e82.flac` | 150.8 KB |
| `written by Maket/Closing project of step 7 by Maket/Surfaces/main.json` | 1.1 KB |
| `written by Maket/Closing project of step 8 by Maket/project.json` | 829 bytes |
| `written by Maket/Closing project of step 8 by Maket/Snippets/5614db8f.json` | 258 bytes |
| `written by Maket/Closing project of step 8 by Maket/Snippets/5614db8f.roll.txt` | 11.2 KB |
| `written by Maket/Comfort of 13b by Maket/project.json` | 362 bytes |
| `written by Maket/Comfort of 13b by Maket/Snippets/2182d9de.json` | 5.7 KB |
| `written by Maket/Comfort of 13b by Maket/Snippets/7081ffa0.json` | 199 bytes |
| `written by Maket/Comfort of 13b by Maket/Snippets/7081ffa0.roll.txt` | 260 bytes |
| `written by Maket/Comfort of 13b by Maket/Snippets/8a3ddefa.json` | 796 bytes |
| `written by Maket/Comfort of 13b by Maket/Snippets/8a3ddefa.roll.txt` | 302 bytes |
| `written by Maket/Comfort of 13b by Maket/Snippets/de2cdc61.json` | 656 bytes |
| `written by Maket/Comfort of 13b by Maket/Snippets/de2cdc61.roll.txt` | 344 bytes |
| `written by Maket/Comfort of 13b by Maket/Snippets/e17799f2.json` | 5.6 KB |
| `written by Maket/Comfort of 13b by Maket/Snippets/e3176d97.json` | 645 bytes |
| `written by Maket/Comfort of 13b by Maket/Snippets/e3176d97.roll.txt` | 344 bytes |
| `written by Maket/Comfort of 13b by Maket/Sounds/2182d9de.flac` | 52.4 KB |
| `written by Maket/Comfort of 13b by Maket/Sounds/e17799f2.flac` | 52.4 KB |
| `written by Maket/Comfort of 13b by Maket/Surfaces/main.json` | 2.3 KB |
| `written by Maket/Containers of 13d by Maket/project.json` | 314 bytes |
| `written by Maket/Containers of 13d by Maket/Snippets/2db2d906.json` | 199 bytes |
| `written by Maket/Containers of 13d by Maket/Snippets/2db2d906.roll.txt` | 344 bytes |
| `written by Maket/Containers of 13d by Maket/Snippets/5a5cacb8.json` | 5.7 KB |
| `written by Maket/Containers of 13d by Maket/Snippets/95460e8f.json` | 199 bytes |
| `written by Maket/Containers of 13d by Maket/Snippets/95460e8f.roll.txt` | 260 bytes |
| `written by Maket/Containers of 13d by Maket/Sounds/5a5cacb8.flac` | 52.4 KB |
| `written by Maket/Containers of 13d by Maket/Surfaces/main.json` | 13.4 KB |
| `written by Maket/doodsbed final v1c.txt` | 56.1 KB |
| `written by Maket/Edition test of 9a by Maket/Edition project of 9a by Maket/project.json` | 342 bytes |
| `written by Maket/Edition test of 9a by Maket/Edition project of 9a by Maket/Snippets/a6122e42.json` | 256 bytes |
| `written by Maket/Edition test of 9a by Maket/Edition project of 9a by Maket/Snippets/a6122e42.roll.txt` | 11.4 KB |
| `written by Maket/Edition test of 9a by Maket/Edition test curve (for ScAst).txt` | 10.6 KB |
| `written by Maket/Edition test of 9a by Maket/Maket's results on the test curve.txt` | 2.4 KB |
| `written by Maket/Edition test of 9c by Maket/Edition project of 9c by Maket/project.json` | 343 bytes |
| `written by Maket/Edition test of 9c by Maket/Edition project of 9c by Maket/Snippets/aad38c29.json` | 256 bytes |
| `written by Maket/Edition test of 9c by Maket/Edition project of 9c by Maket/Snippets/aad38c29.roll.txt` | 11.9 KB |
| `written by Maket/Edition test of 9d by Maket/Edition project of 9d by Maket/project.json` | 461 bytes |
| `written by Maket/Edition test of 9d by Maket/Edition project of 9d by Maket/Snippets/aab154e9.json` | 282 bytes |
| `written by Maket/Edition test of 9d by Maket/Edition project of 9d by Maket/Snippets/aab154e9.roll.txt` | 11.0 KB |
| `written by Maket/Edition test of 9e by Maket/Edition project of 9e by Maket/project.json` | 463 bytes |
| `written by Maket/Edition test of 9e by Maket/Edition project of 9e by Maket/Snippets/0934fca2.json` | 282 bytes |
| `written by Maket/Edition test of 9e by Maket/Edition project of 9e by Maket/Snippets/0934fca2.roll.txt` | 10.9 KB |
| `written by Maket/Edition test of 9f.1 by Maket/Edition project of 9f.1 by Maket/project.json` | 405 bytes |
| `written by Maket/Edition test of 9f.1 by Maket/Edition project of 9f.1 by Maket/Snippets/0fbfab16.json` | 271 bytes |
| `written by Maket/Edition test of 9f.1 by Maket/Edition project of 9f.1 by Maket/Snippets/0fbfab16.roll.txt` | 10.9 KB |
| `written by Maket/Edition test of 9f.2 by Maket/Edition project of 9f.2 by Maket/project.json` | 405 bytes |
| `written by Maket/Edition test of 9f.2 by Maket/Edition project of 9f.2 by Maket/Snippets/564bf50e.json` | 271 bytes |
| `written by Maket/Edition test of 9f.2 by Maket/Edition project of 9f.2 by Maket/Snippets/564bf50e.roll.txt` | 10.9 KB |
| `written by Maket/Edition test of 9f.2 by Maket/Scripts to copy/9f2 - Echo with own functions.js` | 223 bytes |
| `written by Maket/Edition test of 9f.2 by Maket/Scripts to copy/Libraries/9f2 own functions.js` | 564 bytes |
| `written by Maket/Exact pitch by Maket/project.json` | 2.2 KB |
| `written by Maket/Exact pitch by Maket/Snippets/e516c681.json` | 307 bytes |
| `written by Maket/Exact pitch by Maket/Snippets/e516c681.roll.txt` | 13.0 KB |
| `written by Maket/Folders of 13d by Maket/project.json` | 970 bytes |
| `written by Maket/Folders of 13d by Maket/Snippets/246dd266.json` | 201 bytes |
| `written by Maket/Folders of 13d by Maket/Snippets/246dd266.roll.txt` | 470 bytes |
| `written by Maket/Folders of 13d by Maket/Snippets/302041ae.json` | 199 bytes |
| `written by Maket/Folders of 13d by Maket/Snippets/302041ae.roll.txt` | 386 bytes |
| `written by Maket/Folders of 13d by Maket/Snippets/3782ee31.json` | 199 bytes |
| `written by Maket/Folders of 13d by Maket/Snippets/3782ee31.roll.txt` | 302 bytes |
| `written by Maket/Folders of 13d by Maket/Snippets/3deff3ed.json` | 193 bytes |
| `written by Maket/Folders of 13d by Maket/Snippets/3deff3ed.roll.txt` | 260 bytes |
| `written by Maket/Folders of 13d by Maket/Snippets/74900148.json` | 201 bytes |
| `written by Maket/Folders of 13d by Maket/Snippets/74900148.roll.txt` | 512 bytes |
| `written by Maket/Folders of 13d by Maket/Snippets/afcea338.json` | 200 bytes |
| `written by Maket/Folders of 13d by Maket/Snippets/afcea338.roll.txt` | 218 bytes |
| `written by Maket/Folders of 13d by Maket/Snippets/c8813c30.json` | 206 bytes |
| `written by Maket/Folders of 13d by Maket/Snippets/c8813c30.roll.txt` | 260 bytes |
| `written by Maket/Folders of 13d by Maket/Snippets/d36cac4b.json` | 199 bytes |
| `written by Maket/Folders of 13d by Maket/Snippets/d36cac4b.roll.txt` | 428 bytes |
| `written by Maket/Folders of 13d by Maket/Snippets/eb2824c5.json` | 5.7 KB |
| `written by Maket/Folders of 13d by Maket/Sounds/eb2824c5.flac` | 42.2 KB |
| `written by Maket/Folders of 13d by Maket/Surfaces/main.json` | 885 bytes |
| `written by Maket/Folders of 13d by Maket/Trash/694cc269.json` | 204 bytes |
| `written by Maket/Folders of 13d by Maket/Trash/694cc269.roll.txt` | 344 bytes |
| `written by Maket/Glides and markers by Maket.txt` | 3.1 KB |
| `written by Maket/Large roll by Maket (v1b).txt` | 1.5 MB |
| `written by Maket/Large roll by Maket (v1b2).txt` | 1.5 MB |
| `written by Maket/Large roll by Maket.txt` | 5.7 MB |
| `written by Maket/Large surface by Maket/project.json` | 460 bytes |
| `written by Maket/Large surface by Maket/Snippets/008d53d1.json` | 5.6 KB |
| `written by Maket/Large surface by Maket/Snippets/0f7d731c.json` | 5.6 KB |
| `written by Maket/Large surface by Maket/Snippets/37eea128.json` | 5.6 KB |
| `written by Maket/Large surface by Maket/Snippets/40bd8569.json` | 5.6 KB |
| `written by Maket/Large surface by Maket/Snippets/7344f4f9.json` | 5.6 KB |
| `written by Maket/Large surface by Maket/Snippets/80a2bc48.json` | 5.6 KB |
| `written by Maket/Large surface by Maket/Snippets/aff25e3a.json` | 308 bytes |
| `written by Maket/Large surface by Maket/Snippets/aff25e3a.roll.txt` | 11.1 KB |
| `written by Maket/Large surface by Maket/Sounds/008d53d1.flac` | 353.1 KB |
| `written by Maket/Large surface by Maket/Sounds/0f7d731c.flac` | 262.0 KB |
| `written by Maket/Large surface by Maket/Sounds/37eea128.flac` | 678.0 KB |
| `written by Maket/Large surface by Maket/Sounds/40bd8569.flac` | 100.8 KB |
| `written by Maket/Large surface by Maket/Sounds/7344f4f9.flac` | 474.1 KB |
| `written by Maket/Large surface by Maket/Sounds/80a2bc48.flac` | 179.3 KB |
| `written by Maket/Large surface by Maket/Surfaces/main.json` | 525.6 KB |
| `written by Maket/Last stage of 15f by Maket/project.json` | 1.5 KB |
| `written by Maket/Last stage of 15f by Maket/Snippets/091c8b02.json` | 213 bytes |
| `written by Maket/Last stage of 15f by Maket/Snippets/091c8b02.roll.txt` | 472 bytes |
| `written by Maket/Last stage of 15f by Maket/Snippets/1ceb8658.json` | 210 bytes |
| `written by Maket/Last stage of 15f by Maket/Snippets/1ceb8658.roll.txt` | 472 bytes |
| `written by Maket/Last stage of 15f by Maket/Snippets/291e5f22.json` | 214 bytes |
| `written by Maket/Last stage of 15f by Maket/Snippets/291e5f22.roll.txt` | 388 bytes |
| `written by Maket/Last stage of 15f by Maket/Snippets/3cd260f3.json` | 214 bytes |
| `written by Maket/Last stage of 15f by Maket/Snippets/3cd260f3.roll.txt` | 262 bytes |
| `written by Maket/Last stage of 15f by Maket/Snippets/4ed50339.json` | 208 bytes |
| `written by Maket/Last stage of 15f by Maket/Snippets/4ed50339.roll.txt` | 258 bytes |
| `written by Maket/Last stage of 15f by Maket/Snippets/4f3eb5fe.json` | 208 bytes |
| `written by Maket/Last stage of 15f by Maket/Snippets/4f3eb5fe.roll.txt` | 260 bytes |
| `written by Maket/Last stage of 15f by Maket/Snippets/50e07a30.json` | 201 bytes |
| `written by Maket/Last stage of 15f by Maket/Snippets/50e07a30.roll.txt` | 432 bytes |
| `written by Maket/Last stage of 15f by Maket/Snippets/549decfa.json` | 212 bytes |
| `written by Maket/Last stage of 15f by Maket/Snippets/549decfa.roll.txt` | 516 bytes |
| `written by Maket/Last stage of 15f by Maket/Snippets/650d895d.json` | 205 bytes |
| `written by Maket/Last stage of 15f by Maket/Snippets/650d895d.roll.txt` | 430 bytes |
| `written by Maket/Last stage of 15f by Maket/Snippets/7a7b57cb.json` | 208 bytes |
| `written by Maket/Last stage of 15f by Maket/Snippets/7a7b57cb.roll.txt` | 303 bytes |
| `written by Maket/Last stage of 15f by Maket/Snippets/9dca4812.json` | 203 bytes |
| `written by Maket/Last stage of 15f by Maket/Snippets/9dca4812.roll.txt` | 555 bytes |
| `written by Maket/Last stage of 15f by Maket/Snippets/9eb10283.json` | 207 bytes |
| `written by Maket/Last stage of 15f by Maket/Snippets/9eb10283.roll.txt` | 345 bytes |
| `written by Maket/Last stage of 15f by Maket/Snippets/9f17b21c.json` | 208 bytes |
| `written by Maket/Last stage of 15f by Maket/Snippets/9f17b21c.roll.txt` | 304 bytes |
| `written by Maket/Last stage of 15f by Maket/Snippets/a98627b4.json` | 201 bytes |
| `written by Maket/Last stage of 15f by Maket/Snippets/a98627b4.roll.txt` | 600 bytes |
| `written by Maket/Last stage of 15f by Maket/Snippets/b7c057f1.json` | 205 bytes |
| `written by Maket/Last stage of 15f by Maket/Snippets/b7c057f1.roll.txt` | 472 bytes |
| `written by Maket/Last stage of 15f by Maket/Snippets/b9adbb8e.json` | 208 bytes |
| `written by Maket/Last stage of 15f by Maket/Snippets/b9adbb8e.roll.txt` | 387 bytes |
| `written by Maket/Last stage of 15f by Maket/Snippets/cc776eb4.json` | 204 bytes |
| `written by Maket/Last stage of 15f by Maket/Snippets/cc776eb4.roll.txt` | 514 bytes |
| `written by Maket/Last stage of 15f by Maket/Snippets/cca98247.json` | 203 bytes |
| `written by Maket/Last stage of 15f by Maket/Snippets/cca98247.roll.txt` | 600 bytes |
| `written by Maket/Last stage of 15f by Maket/Snippets/d00adfbe.json` | 203 bytes |
| `written by Maket/Last stage of 15f by Maket/Snippets/d00adfbe.roll.txt` | 559 bytes |
| `written by Maket/Last stage of 15f by Maket/Snippets/f592081e.json` | 209 bytes |
| `written by Maket/Last stage of 15f by Maket/Snippets/f592081e.roll.txt` | 346 bytes |
| `written by Maket/Last stage of 15f by Maket/Surfaces/main.json` | 2.5 KB |
| `written by Maket/logs/1c maket log.txt` | 3.3 KB |
| `written by Maket/logs/1c max log.txt` | 2.8 KB |
| `written by Maket/MIDI file of 10a by Maket - 1 scale in two voices.mid` | 214 bytes |
| `written by Maket/MIDI file of 10a by Maket - 2 quarter tones and a glide.mid` | 1.2 KB |
| `written by Maket/MIDI file of 10a by Maket - 3 curves and markers.mid` | 1.2 KB |
| `written by Maket/mixed_roll_example_01h changed by Maket.txt` | 17.2 KB |
| `written by Maket/mixed_roll_example_01h.txt` | 17.2 KB |
| `written by Maket/Musical time of 11e by Maket.txt` | 1001 bytes |
| `written by Maket/MusicXML of 11d by Maket/1r - strong pulse (accelerando).musicxml` | 11.1 KB |
| `written by Maket/MusicXML of 11d by Maket/2r - irregular rhythms.musicxml` | 16.4 KB |
| `written by Maket/MusicXML of 11d by Maket/3r - chords (mu32 - policy divisions).musicxml` | 72.6 KB |
| `written by Maket/MusicXML of 11d by Maket/4r - independent voices.musicxml` | 148.6 KB |
| `written by Maket/MusicXML of 11d by Maket/5r - long glissandi.musicxml` | 29.6 KB |
| `written by Maket/Open engine of 15c by Maket/project.json` | 839 bytes |
| `written by Maket/Open engine of 15c by Maket/Snippets/b4fd28ee.json` | 260 bytes |
| `written by Maket/Open engine of 15c by Maket/Snippets/b4fd28ee.roll.txt` | 11.5 KB |
| `written by Maket/Open engine of 15c by Maket/Surfaces/main.json` | 1.3 KB |
| `written by Maket/Open engine of 15d by Maket/project.json` | 1.2 KB |
| `written by Maket/Open engine of 15d by Maket/Snippets/a37b09bd.json` | 257 bytes |
| `written by Maket/Open engine of 15d by Maket/Snippets/a37b09bd.roll.txt` | 11.6 KB |
| `written by Maket/Open engine of 15d by Maket/Surfaces/main.json` | 1.1 KB |
| `written by Maket/OpenMusic instance of 10b by Maket - 1 chord-seq.omi` | 909 bytes |
| `written by Maket/OpenMusic instance of 10b by Maket - 2 multi-seq.omi` | 1.7 KB |
| `written by Maket/Proportions of 13a by Maket/project.json` | 314 bytes |
| `written by Maket/Proportions of 13a by Maket/Snippets/49139a1b.json` | 231 bytes |
| `written by Maket/Proportions of 13a by Maket/Snippets/49139a1b.roll.txt` | 10.7 KB |
| `written by Maket/Proportions of 13a by Maket/Snippets/c7451b59.json` | 231 bytes |
| `written by Maket/Proportions of 13a by Maket/Snippets/c7451b59.roll.txt` | 10.7 KB |
| `written by Maket/Proportions of 13a by Maket/Snippets/fb51be75.json` | 232 bytes |
| `written by Maket/Proportions of 13a by Maket/Snippets/fb51be75.roll.txt` | 10.7 KB |
| `written by Maket/Proportions of 13a by Maket/Surfaces/main.json` | 1.7 KB |
| `written by Maket/Proportions of 13a.2 by Maket/project.json` | 314 bytes |
| `written by Maket/Proportions of 13a.2 by Maket/Snippets/17d41bd2.json` | 231 bytes |
| `written by Maket/Proportions of 13a.2 by Maket/Snippets/17d41bd2.roll.txt` | 10.9 KB |
| `written by Maket/Proportions of 13a.2 by Maket/Snippets/1efdfb8f.json` | 1.0 KB |
| `written by Maket/Proportions of 13a.2 by Maket/Snippets/1efdfb8f.roll.txt` | 10.7 KB |
| `written by Maket/Proportions of 13a.2 by Maket/Snippets/b184b9a1.json` | 509 bytes |
| `written by Maket/Proportions of 13a.2 by Maket/Snippets/b184b9a1.roll.txt` | 10.7 KB |
| `written by Maket/screenshots/Marker detail in Inspector.png` | 63.3 KB |
| `written by Maket/screenshots/Marker detail in roll.png` | 60.7 KB |
| `written by Maket/SPEAR partials of 10c by Maket - harmonic series.txt` | 71.3 KB |
| `written by Maket/Step 13 by Maket/project.json` | 645 bytes |
| `written by Maket/Step 13 by Maket/Snippets/07935a65.json` | 185 bytes |
| `written by Maket/Step 13 by Maket/Snippets/07935a65.surface.json` | 1.4 KB |
| `written by Maket/Step 13 by Maket/Snippets/345ec328.json` | 199 bytes |
| `written by Maket/Step 13 by Maket/Snippets/345ec328.roll.txt` | 344 bytes |
| `written by Maket/Step 13 by Maket/Snippets/68fc6622.json` | 5.7 KB |
| `written by Maket/Step 13 by Maket/Snippets/7d4cd559.json` | 183 bytes |
| `written by Maket/Step 13 by Maket/Snippets/7d4cd559.surface.json` | 1.1 KB |
| `written by Maket/Step 13 by Maket/Snippets/b5af705b.json` | 199 bytes |
| `written by Maket/Step 13 by Maket/Snippets/b5af705b.roll.txt` | 260 bytes |
| `written by Maket/Step 13 by Maket/Sounds/68fc6622.flac` | 52.4 KB |
| `written by Maket/Step 13 by Maket/Surfaces/main.json` | 5.7 KB |
| `written by Maket/Step 14 by Maket/project.json` | 467 bytes |
| `written by Maket/Step 14 by Maket/Snippets/06155344.json` | 5.7 KB |
| `written by Maket/Step 14 by Maket/Snippets/45b218a8.json` | 244 bytes |
| `written by Maket/Step 14 by Maket/Snippets/45b218a8.roll.txt` | 11.0 KB |
| `written by Maket/Step 14 by Maket/Snippets/738569f7.json` | 244 bytes |
| `written by Maket/Step 14 by Maket/Snippets/738569f7.roll.txt` | 10.7 KB |
| `written by Maket/Step 14 by Maket/Snippets/b37d76d7.json` | 5.7 KB |
| `written by Maket/Step 14 by Maket/Snippets/c1c9cf6d.json` | 183 bytes |
| `written by Maket/Step 14 by Maket/Snippets/c1c9cf6d.surface.json` | 1.1 KB |
| `written by Maket/Step 14 by Maket/Sounds/06155344.flac` | 73.6 KB |
| `written by Maket/Step 14 by Maket/Sounds/b37d76d7.flac` | 69.7 KB |
| `written by Maket/Step 14 by Maket/Surfaces/main.json` | 3.1 KB |
| `written by Maket/Step 14b by Maket/project.json` | 851 bytes |
| `written by Maket/Step 14b by Maket/Snippets/0a5fee15.json` | 749 bytes |
| `written by Maket/Step 14b by Maket/Snippets/0a5fee15.roll.txt` | 13.6 KB |
| `written by Maket/Step 14b by Maket/Snippets/0a5fee15.sources.json` | 2.1 KB |
| `written by Maket/Step 14b by Maket/Snippets/48effe7f.json` | 244 bytes |
| `written by Maket/Step 14b by Maket/Snippets/48effe7f.roll.txt` | 11.0 KB |
| `written by Maket/Step 14b by Maket/Snippets/515c7b66.json` | 5.7 KB |
| `written by Maket/Step 14b by Maket/Snippets/7bf79a8e.json` | 539 bytes |
| `written by Maket/Step 14b by Maket/Snippets/7bf79a8e.roll.txt` | 11.3 KB |
| `written by Maket/Step 14b by Maket/Snippets/7bf79a8e.sources.json` | 847 bytes |
| `written by Maket/Step 14b by Maket/Snippets/84cfc50d.json` | 5.7 KB |
| `written by Maket/Step 14b by Maket/Snippets/94c46360.json` | 183 bytes |
| `written by Maket/Step 14b by Maket/Snippets/94c46360.surface.json` | 1.1 KB |
| `written by Maket/Step 14b by Maket/Snippets/e7ce7659.json` | 244 bytes |
| `written by Maket/Step 14b by Maket/Snippets/e7ce7659.roll.txt` | 10.7 KB |
| `written by Maket/Step 14b by Maket/Sounds/515c7b66.flac` | 73.6 KB |
| `written by Maket/Step 14b by Maket/Sounds/84cfc50d.flac` | 69.7 KB |
| `written by Maket/Step 14b by Maket/Surfaces/main.json` | 3.1 KB |
| `written by Maket/Stretch of 13c by Maket/project.json` | 282 bytes |
| `written by Maket/Stretch of 13c by Maket/Snippets/4b813943.json` | 199 bytes |
| `written by Maket/Stretch of 13c by Maket/Snippets/4b813943.roll.txt` | 10.9 KB |
| `written by Maket/Stretch of 13c by Maket/Surfaces/main.json` | 1.7 KB |
| `written by Maket/Synth and conTimbre by Maket.txt` | 11.1 KB |
| `written by Maket/Synth sounds by Maket/project.json` | 299 bytes |
| `written by Maket/Synth sounds by Maket/Snippets/4f14aab9.json` | 239 bytes |
| `written by Maket/Synth sounds by Maket/Snippets/4f14aab9.roll.txt` | 11.6 KB |
| `written by Maket/Synth sounds by Maket/Snippets/aec46257.json` | 238 bytes |
| `written by Maket/Synth sounds by Maket/Snippets/aec46257.roll.txt` | 11.5 KB |
| `written by Maket/Timing project by Maket/project.json` | 380 bytes |
| `written by Maket/Timing project by Maket/Snippets/1949e6ca.json` | 4.6 KB |
| `written by Maket/Timing project by Maket/Snippets/3016da86.json` | 308 bytes |
| `written by Maket/Timing project by Maket/Snippets/3016da86.roll.txt` | 11.1 KB |
| `written by Maket/Timing project by Maket/Sounds/1949e6ca.flac` | 10.9 KB |
| `written by Maket/Timing project by Maket/Surfaces/main.json` | 1.1 KB |

Needed for the coming stages:

| File | Needed for | Found |
| --- | --- | --- |
| doodsbed final v1c | 1a and 1b: a roll to read and to write back | yes, as `support materials/doodsbed final v1c.txt` |
| mixed_roll_example_01h | 1a and 1b: a roll to read and to write back | yes, as `Roll view 2/roll txt/Mixed_roll_example_01h.txt` |
| 01a doodsbed roll stats | 1a: bach's own counts and its dump of every note | yes, as `support materials/01a doodsbed roll stats.txt` |
| 02a mixed_roll_example_01h roll stats | 1a: bach's own counts and its dump of every note | yes, as `support materials/02a mixed_roll_example_01h roll stats` |
| 01b doodsbed roll resave after dump | 1b: the roll as bach saves it again | yes, as `support materials/01b doodsbed roll resave after dump.txt` |
| 02b mixed_roll_example_01h resave after dump | 1b: the roll as bach saves it again | yes, as `support materials/02b mixed_roll_example_01h resave after dump.txt` |
| 1c maket log | 1d: Maket's send log of 22 Nov, to check the measuring | yes, as `support materials/1c maket log.txt` |
| 1c max log | 1d: the Max patch's log of 22 Nov, to check the measuring | yes, as `support materials/1c max log.txt` |

All 966 checks passed.
