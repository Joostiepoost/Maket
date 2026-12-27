# Preferences, keys and what Maket remembers

## Preferences

Utilities > Preferences holds the settings of this Mac. A click on one shows what it is for in the inspector; the page The preferences, one by one lists them all. They are kept on the Mac, not in a project.

- Folders: Projects, Imports, Exports, Scripts, and conTimbre search data.
- conTimbre ePlayer (OSC): the host and port a new project starts with.
- Tuning: the standard pitch a new project starts with.
- Sound from Maket: the audio output, the levels of the synth and the soundfonts, the synth's timing against the ePlayer and its fades.
- Editing a roll: the length of a new note, the snaps and the time grid, entry note by note, and everything View settings shows and hides.
- Scripts: how long a script may run.
- Script helper: the address of a model server, the model, and what it is shown. No address when new: no helper.
- Build surface: whether blocks show the colour of their snippet's folder.
- Tests: the switch Show the test pages in Utilities, and what those pages use.

## Keys and mouse

Utilities > Keys and mouse lists every command that can have a key and every gesture of the mouse that takes an added key, under the headings of the menus.

- Click a row and press the keys: the command has that key from then on. A key another command has in the same place is refused, and the row says which command has it.
- A row can be set back to its standard, and all of them at once.
- A command without a key shows none; many have none on purpose (every Edition command, the exports, Render), so that you give keys to the ones you use.
- The letters without an added key open the slots (T, M, V, O and so on). The digits are not used as keys: they do not work on every keyboard layout.

The page Keys and mouse, as they are set now, in this Help, is made from that list each time it is opened.

## Slots

Utilities > Slots shows the project's table of 30 slots: what each slot is called on each engine, its kind and its key.

## Instruments

Utilities > Instruments is the project's list of instruments; see the topic Instruments and engines.

## The test pages

The first steps of Maket's build left four pages in Utilities: OSC test, Timing test, conTimbre test and ePlayer study. They are put away. The preference Show the test pages in Utilities (under Tests) brings them back: the OSC test sends any command typed to the ePlayer, the Timing test measures how evenly messages leave, the conTimbre test plays a roll file straight to the ePlayer.

## What Maket remembers, and where

On the Mac, in ~/Library/Application Support/Maket, for all projects:

- the preferences and the keys;
- how the window was left: the panels, their widths, the tab in front, the projects opened last;
- the Edition panel's memory, the presets, and the quantize sets;
- the plugins that were found.

In the project's folder: everything of the project, the instruments and the ePlayer's address included.

In the Scripts folder of the preferences: the scripts and, in its folder Libraries, the libraries.

Deleting the folder in Application Support makes Maket new on that Mac again; no project is touched by that.
