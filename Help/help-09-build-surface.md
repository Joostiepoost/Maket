# The build surface

The tab Build surface (⌘2) holds the project's surface: tracks under one another, and on them blocks. A block is one appearance of a snippet of the library: a snippet of notes, a sound, or a container. The same snippet can stand on the surface many times; the blocks stay linked to it, and when the snippet changes, every block of it plays the new notes.

## Tracks

- + Track (⇧⌘T) adds a track. At its left: the name (double click to change it), M (mute) and S (solo), the gain and the place between left and right (drag; double click for the middle value).
- A right click on that part renames the track, moves it up or down, or removes it.
- A track's gain and pan act on its blocks of sound; its mute and solo act on notes too.

## Blocks

- Drag a snippet from the list on the left onto a track. The list shows the library with its folders, its search field (⌥⌘F) and its colours; a block shows the colour of its snippet's folder as a band along its upper edge.
- Drag a block to another time or another track. Drag its left or right edge to show less of its snippet, or more again.
- A block of sound has handles for its level and its fades. ⇧ while dragging the level changes it finely. A block gets a short fade at each side by itself (5 ms), so that a cut does not click.
- Where two blocks of sound on one track overlap, the earlier fades out while the later fades in.
- A double click on a block of notes opens its snippet in Library and edition; Escape there comes back to the surface.
- ⌘D duplicates, ⌫ removes the block from the surface (its snippet stays in the library), ⌘T cuts at the playhead.
- A right click on a block opens its menu; the inspector shows the selected block and takes typed values: where it begins and ends, its length, its level.

## Several blocks at once

- ⇧ and a click adds a block to the selected ones or takes it out. A drag over the tracks, begun on an empty place, draws a frame that selects what it touches. ⌘A selects every block; Escape selects nothing.
- Dragging one of the selected blocks moves them all. ⌘D puts the copies as a group right after the last of them.

## Snapping

With Snap on, a dragged block, edge or playhead catches on the edges of other blocks, on the lines of the proportion strip and on marks. ⌘ held during the drag turns it the other way round: free while Snap is on, catching while it is off.

## Stretch and window

A block of notes plays its snippet at a scale: ×1.00 is the snippet's own tempo, ×1.50 half as long again. The snippet itself is not touched.

- A window block keeps its scale; its edges show more or less of the snippet. A new block is a window at ×1.
- A stretch block keeps its part of the snippet; its edges change the scale, and the notes stretch with them.
- Kind and Scale are in the inspector and in the block's menu. A scale is typed as 1.5, 150 % or 3/2.

## Containers

- ⌘G groups the selected blocks into a container: one block with tracks and a timeline of its own, drawn in violet with a miniature of its inside. ⇧⌘G ungroups it.
- A double click, or ⌘↓, goes inside: the surface shows the container's own tracks and its own time. The row of names at the top goes back up to any level; ⌘↑ goes up one. Play inside plays the inside alone.
- A container is moved, duplicated, cut, stretched, muted and faded as one.
- Keep in the Library (the container's menu, or the Edit menu) makes it a snippet. Every block of it is then linked: a change inside one of them is a change in all. Such a block is drawn in green with a diamond.
- Make Unique turns one linked block into a container of its own, a variant.

## The proportion strip

Under the time ruler lies the strip of Projet: it cuts a frame into fractions. The frame is the whole surface (as far as the blocks reach, or a length you set), a span you drag on the strip, or a block. It draws halves, thirds and finer as the zoom allows, and series over them (golden section, Fibonacci, harmonic, primes). Blocks and edges catch on its lines, and a block's length can be typed as a proportion of the frame. Named marks can be put on it. The Proportions button beside Snap shows and hides it; its menu opens with a click on its label.

## Playing

- Space plays from the playhead and stops; ⇧Space plays prescheduled. A click in the ruler or on empty tracks puts the playhead there. ⌥ and a drag in the ruler marks a loop.
- Notes and sound play together, each voice on its instrument as in the library.
- A change to a block of notes is heard from the next play; a change to a block of sound is heard at once.
- ⌘Z and ⇧⌘Z undo and redo everything on the surface. Every change is kept at once in the project.

To record what you hear, send Maket's output and the ePlayer's through a virtual sound card (Loopback, BlackHole) into a recorder. Maket has no capture of its own.
