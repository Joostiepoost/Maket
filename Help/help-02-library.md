# Projects and the library

## A project is a folder

A project is a folder on the disk, and the folder's name is the project's name. In it are project.json (the sample rate, the standard pitch, the library's order and folders, the instruments), a folder Snippets with every snippet of notes as bach.roll text, a folder Sounds with the sound files as lossless copies, the build surface, the plugins' settings, and a folder Trash.

- Every snippet of notes is kept as the text bach.roll saves. So a project's snippets open in bach.roll and in ScAst as they are.
- Everything is written the moment it changes. Maket has no Save.
- Maket deletes nothing. What you remove from the library goes to the project's Trash folder, from where it can be taken back by hand.

## New, open, save as

- New project (⇧⌘N) asks a name, a sample rate (48 or 96 kHz) and where: the projects folder of the preferences, the folders of your last projects, or another place. A project is not made inside another project.
- Open project (⇧⌘O) takes the project's folder. A project's folder can also be dropped on the window. The start panel lists the projects opened last, each with the folder it lies in.
- Save As (⇧⌘S) copies the whole project folder under a new name in a place of your choice and goes on in the copy, with the tabs that were open. Save a Copy does the same and stays in the project in front.
- Open a bach roll (⌘O) opens a single file for a look, outside any project.
- The project's standard pitch is in the File menu. The ePlayer's address and the instruments of the project are on Utilities > Instruments.

## The library

The list on the left of Library and edition holds the project's snippets: snippets of notes with a miniature of their notes, sounds with their waveform, and containers kept from the build surface with a picture of their inside and a small diamond. (A soundfont that is imported goes to the project's folder Soundfonts and is chosen on an instrument, not in this list.)

- A click opens a snippet in a tab. Several can be open at once; each tab keeps its own zoom, place, playhead and loop. ⌘W closes the tab in front, which changes nothing in the library.
- A right click on a snippet: open, rename, duplicate, update from its file (reads the file it was imported from again), show its files in the Finder, move to a folder, remove from the library.
- ⇧ click selects several snippets, to move them into a folder together.
- New snippet (⌘N) makes an empty snippet of notes. Import (⇧⌘I) brings files in; the topic Import and export lists the kinds.

## Folders

- + Folder at the top of the list makes a folder; a folder's menu (right click) makes one inside it, renames it, moves it, and removes it. Removing a folder takes only the folder away: what lay in it goes one level up.
- Drag a snippet onto a folder, or use Move to in its menu. A folder goes into a folder the same way.
- A click on a folder opens or closes it. The number at its right counts the snippets in it, those of its inner folders too.
- A folder is a place in the list and nothing else: the snippets' files stay where they are, and blocks on the build surface do not change.
- The folder Renders is made by the first render and holds the renders.

## Searching the list

The field above the list searches the snippets by name as you type, in the Library and beside the build surface. ⌥⌘F puts the keys in it (View > Search in the List of Snippets).

- A snippet is found when its name holds every word typed. Capitals and accents are of no account: "flute long" finds "Long tone, Flûte".
- While something is typed, the list shows the snippets found under their folders, with every folder that holds one opened; folders without a find are left out. The number found stands beside the field.
- Escape empties the field, and the list is as it was, with the folders open that were open.

## Colours

A folder can have a colour: its menu (right click), Colour, one of nine, or none. The folder's row gets a wash of that colour and a bar at its left, and so do the rows of its snippets, in both lists. An inner folder without a colour of its own takes the colour of the folder it lies in.

On the build surface the blocks of a snippet show the colour of its folder as a band along their upper edge. The preference Blocks show the colour of their snippet's folder (Utilities > Preferences, Build surface) switches the bands off.

## Sounds

A sound file that is imported is copied into the project without loss, at the project's sample rate. A click opens it in a tab: its waveform over a time ruler, with Play, Stop and a loop. Which part of a sound a block plays, its level and its fades are set on the build surface, not here.
