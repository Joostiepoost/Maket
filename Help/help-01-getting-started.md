# Getting started

Maket is an editor for composing with snippets. A snippet is a passage of notes in proportional notation, as in bach.roll, in which every note carries slots; or it is a sound file. Snippets live in the library of a project, are edited in the tab Library and edition, and are placed, stretched and nested on the Build surface. Everything plays through several engines at once: the conTimbre ePlayer over OSC, plugins and MIDI ports, soundfonts, Maket's own synth, and patches of your own.

This topic goes through what a Mac that never ran Maket has to be told, and through a first project. Nothing needs setting to look around: Maket opens, and its own synth plays without anything else.

## The window

- Three tabs at the top: Library and edition (⌘1), Build surface (⌘2) and Utilities (⌘3).
- A list on the left of each tab (⌥⌘L hides and shows it) and the inspector on the right (⌥⌘I). Both edges can be dragged.
- The Audio switch at the right of the tab row opens and closes Maket's own sound (⇧⌘A). Play turns it on when a voice needs it.
- A tooltip tells what a button or a field is for: let the mouse rest on it.

## What to set on a new Mac

All of it is on Utilities > Preferences. A click on a setting shows what it is for in the inspector.

- Audio output. Where Maket's own sound goes: the synth, soundfonts, plugins and sound files. Left unset, Maket takes the Mac's standard output. The line under it tells the device, its sample rate and its delay once the audio is on.
- conTimbre ePlayer (OSC): Host and Port. Where the ePlayer listens. New they are 127.0.0.1 and 46001: the ePlayer in Max on this same Mac. They are what a new project starts with; each project then keeps its own address (Utilities > Instruments, the line above the list).
- Folders. Projects (new: ~/Documents/Maket), Imports, Exports and Scripts. They are made when they are first needed. A project can also be made anywhere else: New project asks where.
- Standard pitch. New 442 Hz. It is what a new project starts with; a project keeps its own (File menu).
- Synth timing (ms). Only matters when Maket's own sound has to be in time with the ePlayer: it is the time the ePlayer takes from a command to its sound. 0 when you do not use conTimbre.

Maket needs no conTimbre to run. Without the ePlayer the voices on conTimbre are silent and everything else plays.

## conTimbre, when you use it

Nothing of conTimbre is inside Maket: you need your own conTimbre with the ePlayer for Max. Open the ePlayer in Max, let it receive OSC on the port of the preferences (46001), and load an orchestra. Maket plays a conTimbre instrument on the ePlayer's voice named voice1, voice2 and so on: the number of each instrument is on Utilities > Instruments and can be changed there. The topic Instruments and engines says more.

## A first project

- On the start panel, or in the File menu: New project (⇧⌘N). Give it a name, a sample rate and the place where its folder is made. A project is a folder; its name is the folder's name.
- New snippet (⌘N) makes an empty snippet of notes: its name, the engine its voices start on, and its voices. Choose the synth for a first try.
- Double click on the paper to add a note. Drag it, drag its tail for the length. Space plays and stops.
- Import (⇧⌘I) brings files into the library: bach.roll and bach.score text files, bach shelves, MIDI files, OpenMusic instances, SPEAR analyses, MusicXML files, sound files and soundfonts. Files can also be dropped on the window.
- Go to the Build surface (⌘2), drag snippets from the list onto tracks, and press Space.

Everything you do is kept at once in the project's folder. There is no Save: Save As (⇧⌘S) and Save a Copy copy the whole project to another place.

## Where to read on

- Keys and mouse, as they are set now: every key and gesture, as this Mac has them. All of them can be changed on Utilities > Keys and mouse.
- The topics in the list on the left follow the order of the work: the library, the roll, notes, slots, instruments, Edition, scripts, the build surface, render, bars and quantising, import and export.
- The search field above the list searches all of Help.
