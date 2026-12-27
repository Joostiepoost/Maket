# Scripts

A script is a piece of JavaScript that gets the selected notes and gives notes back: what it returns stands in their place, changed, fewer or more. It is the Edition command Run a Script, and one undo takes it back. Scripts are written, tried and looked into in the script window: Edition > Script Window, ⌥⌘E, or Edit in the Edition panel.

## The script window

- Left, the scripts: those saved, then the examples. A click shows one in the editor.
- Run (⌘Return) runs the text as it stands in the editor, saved or not, on what is selected in the snippet in front. Run with new seed takes a new seed first.
- Try runs the script and changes nothing: the console lists what a run would change, note by note, and what it would give.
- Stop ends a script that runs long. A script is also stopped by itself after the time of the preference How long a script may run (20 s when new). A stopped script changes nothing.
- Save (⌘S) and Save as (⇧⌘S). A script is a plain text file with the ending .js in the Scripts folder of the preferences, so it can be edited in any editor and passed on.
- The console shows what the script posts, what was changed, and a fault with its line; the line is selected in the editor.
- Under the console is a line for one expression, answered with Return: notes().length, or help(). It changes nothing.

## What a script gets

- notes() gives the selected notes that are not locked, in the order of time. Each has onset and dur in ms, mc (the pitch in midicents; 6000 is C5), vel (0 to 127), voice, sound (the name in slot 1), glide (its points), slots (the other slots by number; a curve is a list of points) and dyn.
- Voices are counted from 0 in a script: n.voice of a note in the first voice is 0, and roll.voices[0] is the first voice. Everywhere else in Maket the first voice is voice 1.
- mapNotes(f) calls f on every note and gives the list back. Returning null takes the note out; returning a list puts several notes in its place.
- roll, to read: name, length, playhead, standardPitch, selection, voices (each with name, instrument, engine, sounds, slots), markers and curveB.
- post(...) writes a line in the console.
- random(a, b), randInt(a, b) and seed(n) draw from the seed the panel shows; the same seed gives the same result.
- help() lists every function with a line on what it does.
- A script can also be described in words and written by a language model on your own Mac: see the topic The script helper.

A first script:

    // Every second note an octave lower and softer.
    return mapNotes((n, i) => {
      if (i % 2 === 1) { n.mc -= 1200; n.vel = n.vel * 0.8; }
      return n;
    });

## What a script gives back

- With return: the notes that stand in the place of the selected ones. Nothing returned, nothing changed.
- A returned note keeps whatever the script did not change. A note without an id is a new note: an onset and an mc are enough.
- A script may return new material, as in Mikrolab: a voice (what chordSeq or melody gives), a list of voices, or midicents alone. With nothing selected it becomes a new snippet beside the open one.
- n.dyn = "ff" writes a marking in the dynamics slot.

## Mikrolab's functions

They are there under their own names, so that a Mikrolab script runs in Maket as it is: series and lists (arithmSer, geomSer, xToDx, dxToX, omScale, interpolation, rotate, group, flat), chance (nthRandom, permutRandom), pitch (mcToF, fToMc, approxM, mcName), spectra (harmSeries, fmSpectrum, rmSpectrum, freqShift), curves (bpf, bpfSample), voices (chordSeq, melody, hairpin) and dynamics. mcToF and fToMc go by the project's standard pitch, and mcName names middle C "C5", as Maket and bach do.

## Edition commands and settings from a script

- edition("Transpose", { by: 50 }) runs an Edition command on the notes the script holds and gives them back. What is not named is at its standard. A command on a curve names its slot.
- preset("Up a fourth") runs a saved preset.
- setting("cents", 50) makes a field in the Edition panel under the seed; what is typed there is what the script gets. A preset of Run a Script keeps these values with the script.

## Looking into a script: the debugger

- Mark a line: click left of its number, or press ⌘B on the line of the caret. A red dot shows the mark. A second click takes it away.
- Run with marked lines stands still at the first marked line it reaches, before that line is done. The line gets a band, and the panel beside the console lists the script's names with their values at that moment, the nearest first. Long values are cut short.
- While the run stands still, Run reads Continue: it goes on to the next marked line. Step (⌥⌘Return) goes one line on, into called functions too. Stop ends the run, and nothing is changed.
- Step with no run going begins one that stands still at its first line.
- The time a run stands still does not count for the time a script may run.
- A run can stop only where a statement begins. A mark on another line moves to the next line that can stop, and the console says so. The line after an if or an else without braces cannot stop: give it braces.
- post(value) prints values while a script runs, without stopping it.
- A fault tells its line in the console and selects it in the editor. The example "a fault to find" has one to try this on.
- Marks belong to the window: a script run from the Edition panel or the menu does not stop.

## Libraries

A library is a plain text file in the folder Libraries inside the Scripts folder. Every function that stands at its left margin is there for every script, and Maket's own functions can be used inside it. In the script window the list has a part Libraries, and New asks whether to make a script or a library. With a library in the editor, Run reads Check: it says which functions the library offers, or names the line of a mistake. help() lists the functions of the libraries too.
