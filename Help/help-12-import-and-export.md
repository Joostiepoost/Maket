# Import and export

## What comes in

File > Import (⇧⌘I) brings files into the project's library; they can also be dropped on the window. A file is read and kept in the project as a copy: the file itself is never touched, and the snippet does not change when the file changes later. Update from its file, in the snippet's menu, reads it again.

- bach.roll text files, and bach.score text files, which are read into a roll with bars.
- bach shelves: every roll of the shelf becomes a snippet.
- MIDI files: a voice for every track and channel that has notes, the file's tempo turned into milliseconds, notes that begin together as a chord, markers and cue points as the roll's markers.
- OpenMusic instances (.omi): a chord-seq or a multi-seq.
- SPEAR analyses, as SPEAR exports them (text by partials or by frames, SDIF): the partials become notes.
- MusicXML files, also with microtones.
- Sound files: WAV, AIFF, FLAC, Ogg, and on the Mac MP3, AAC and CAF. A sound is copied into the project without loss, at the project's sample rate.
- Soundfonts (.sf2), which go to the project's folder Soundfonts.

With the preference Ask at every import on, a window shows the choices for the rolls you bring in: the engine of every voice, conTimbre voice names, the slot table. Off, rolls come in at once with the choices made last. File > Open (⌘O) opens a single file for a look, outside any project.

## What goes out

All of these are in the File menu and write the roll in front.

- Export as a bach roll (⇧⌘E): a bach.roll text file. A project's snippets are bach.roll text already, in its folder Snippets.
- Export as a MIDI file (⌥⇧⌘E): the messages the roll's instruments send to a port when it plays, a track for each voice, exact pitch by bends, the curves as controllers. A window asks the tempo the file counts in, whether muted notes are written, and whether markers are.
- Export as an OpenMusic instance: a chord-seq, or a multi-seq of its voices.
- Export as SPEAR partials: a partial for each note.
- Export the library as a bach shelf: ticked snippets of the library as a shelf that a bach.shelf object in Max reads.
- Quantize (Edition menu) writes bach.score and MusicXML files.

The exports that have no key can get one on Utilities > Keys and mouse.

## Between Maket and Max

- Every snippet of notes in a project is a text that bach.roll reads, with all its slots.
- The patches in the folder Max of the repository belong to Maket: one that receives the open engine's notes, one that logs OSC, a bach.roll reference.
- A voice on the open engine sends its notes to a patch of your own while Maket plays; see the topic Instruments and engines.

## Passing a project on

A project is a folder that holds everything it needs: send the folder (zipped). What it does not hold is what belongs to a Mac: the plugins themselves, conTimbre and its orchestra, and the preferences. On another Mac an instrument whose plugin is missing says so and stays silent, and its kept settings are left alone. Scripts and Edition presets are kept on the Mac for all projects: pass the files of the Scripts folder along, and use Export all presets in the Edition panel.
