# When something goes wrong

## No sound

- After Play, read the line under the roll or under the build surface: it names what stayed silent and why.
- A voice on the synth, a soundfont or a plugin needs Maket's audio: the Audio switch at the right of the tab row (⇧⌘A). Utilities > Preferences, Audio output, says which device is used and whether it opened.
- A voice on conTimbre needs the ePlayer open in Max with an orchestra loaded, listening on the host and port of the project (Utilities > Instruments, the line above the list). The instrument's number must be a voice of that orchestra: number 3 plays on the voice named voice3.
- A soundfont voice needs a .sf2 file in the project (File > Import).
- An instrument on VSTi/MIDI needs a plugin or a port (Utilities > Instruments, Plays on).
- The tag under a voice's name says which engine it is on; "silent" plays nothing on purpose. A muted voice, or a solo elsewhere, also silences it.

## conTimbre plays the wrong sound, or late

- Slot 1 of a note names the program as the orchestra names it, letter for letter.
- A sound lasts from note to note until another is named, also across the place play starts from.
- When Maket's own sound and conTimbre are not together, set Synth timing in the preferences: it delays Maket's own sound by the time the ePlayer takes from a command to its sound. The Timing test page (see Preferences, keys and what Maket remembers) helps to find it.

## A plugin brought Maket down

Start Maket again. It says which plugin was loading or which plugin windows were open, and offers the project with or without its plugins. A plugin that brought Maket down while loading stays switched off for that instrument until you click its row to try it again. Look for plugins leaves out a plugin that crashed its helper and names it with the reason.

## A project does not open, or looks empty

- Open project takes the project's own folder: the one that holds project.json.
- A project that was moved or renamed in the Finder is fine: the folder is the project. The list of projects opened last marks one it no longer finds; open it from where it is now.
- Nothing is ever deleted by Maket. A snippet removed from the library is in the project's Trash folder.
- A settings file that cannot be read is set aside under another name and the standards are used; the Preferences page says so.

## A key does nothing

- Some keys count only while a roll is in front, or only on the build surface. The page Keys and mouse, as they are set now, says where each counts.
- While a slot window, a text field or the script window has the keys, letters are typed there. Escape gives the keys back.
- A key may have been changed: Utilities > Keys and mouse shows what is set, and sets a row back to its standard.

## A script does not do what it should

Use Try to see what it would change without changing anything, post() to print values, and marked lines to stand still inside it; see the topic Scripts. A fault names its line in the console.

## Quantize gives odd rhythms

Look at the bars first: the strip along the top of the paper shows the metre and the tempo each bar was given. A tempo that looks wrong means a bar line stands in the wrong place. The engraved preview (⌥⌘P) shows the notation while you move onsets and bar lines. Then look at the smallest units: too fine a unit gives tuplets where none were meant.

## Maket was built from a clone and does not start

On a Mac, an app that was built there starts without any approval. An app that was copied from another Mac is stopped by macOS the first time: allow it under System Settings, Privacy and Security, Open Anyway. The README of the repository has the steps for building.

## Telling what happened

Maket's version and build stage are at the right of the tab row and in Help > About Maket. When something goes wrong, note the stage, what you did, and the line Maket showed; a crash report of macOS says where it happened.
