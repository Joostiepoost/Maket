# Instruments and engines

A voice plays on an instrument of the project, and an instrument plays on an engine. The project's instruments are on Utilities > Instruments (also File > Instruments). A voice plays on the instrument that has its name: the voice "cello" plays on the instrument "cello" in every snippet and on the build surface. The voice's menu (right click on its name), Instrument, gives it another one.

The list looks after itself: a voice with a name gets its instrument when its snippet is kept, and an instrument Maket made goes when no voice plays on it. An instrument you added or changed by hand stays until you take it away.

## The engines

- conTimbre: the conTimbre ePlayer in Max, over OSC.
- Synth: Maket's own simple synth.
- Soundfont: SoundFont 2 files (.sf2), played inside Maket.
- VSTi/MIDI: a plugin inside Maket (Audio Unit or VST3), or a MIDI port to another program.
- Open: a patch of your own, in Max or anything else that reads OSC.
- Silent: the voice is kept and shown, and does not play.

The tag under a voice's name shows its engine.

## conTimbre

- The line above the list of instruments says where the ePlayer of this project listens (new: 127.0.0.1, port 46001). A click changes it. A project keeps its own address.
- Each conTimbre instrument has a number: it plays on the ePlayer's voice that is named voice1, voice2 and so on in the orchestra. A click on Plays on gives it another number.
- Slot 1 of a note names the program (the technique), slot 2 is the dynamic along the note, slot 3 the gain, slot 4 messages to the ePlayer. A marker whose name begins with cpe is sent to the ePlayer as a command.
- Notes go by number as the standard: every note has a number of its own, so two sounding notes of one pitch are two notes. An instrument can be set to by pitch, the way ScAst plays.
- The standard pitch of the project is sent to the ePlayer at the start of every play.
- Levels are set in the ePlayer; Maket has no level for a conTimbre instrument.

Nothing of conTimbre is in Maket. Each user needs their own conTimbre.

## The synth

Slot 1 names the sound: sine, triangle, saw, square and the others the slot window lists. Slot 2 is the amplitude, slot 3 the waveshape, slots 4 to 6 a filter (its type, cutoff and resonance). Its level is the instrument's own, or Synth level of the preferences.

## Soundfonts

Import a .sf2 file (File > Import, or drop it on the library): it is copied to the project's folder Soundfonts and read at once. A project can hold several. No soundfont is built into Maket; without one in the project a soundfont voice is silent, and the line under the roll says so.

- Slot 1 of a note names the preset, with or without its file: Flute, or GeneralUser-GS.sf2 Flute. The slot window lists every preset of the project's soundfonts; type a few letters to narrow the list.
- Slot 2 is the level along the note, slot 3 the voice's volume in dB, slots 4 to 6 the synth's filter after the soundfont's own sound.
- Every note sounds at its exact pitch, eighth tones and any other cents included, and a glide is followed.

## Plugins

- Look for plugins, at the bottom of the Instruments page, lists the Audio Units and VST3 instruments of the Mac. Each plugin is looked at by a helper, so that one that crashes takes only the helper with it; it is then left out and named with the reason.
- Click an instrument's Plays on and choose a plugin under A Plugin inside Maket. Click again for Open the Window of the plugin.
- A plugin's settings belong to the instrument and are kept in the project's folder Plugins. Two instruments on the same plugin are two copies.
- On a Mac without the plugin the row says so; the instrument is silent and its kept settings are left alone.
- A plugin runs inside Maket, so a plugin that crashes takes Maket with it. The next start then says which plugin was loading, keeps it switched off for that instrument until you try it again, and offers to open the project without its plugins.

## MIDI ports

An instrument on VSTi/MIDI can play on a MIDI port in place of a plugin: one of Maket's own ports (Maket 1 to Maket 4, which other programs find among their MIDI inputs) or an output the Mac has, with a channel.

## Exact pitch on VSTi/MIDI

The column Exact pitch says how microtones and glides reach an instrument:

- Nearest key: no bend. For tempered music or an instrument tuned inside the plugin.
- One channel: a bend before each note. For a single line.
- Fixed channels: a row of channels, each with a deviation in cents you write down ("0 50" for quarter tones).
- A row of channels: Maket places every note on a channel that is bent as it needs, or bends a silent one. With the switch under it the row follows the rules of MPE.
- By hand: the bend as you write it in a lane.

The same menu holds the instrument's bend range, which must be the same as the plugin's own.

## The curves of an instrument

Under the list, the panel The curves of the instrument clicked last says where each curve slot goes: a controller, the channel's pressure, a dial of the plugin, or nothing, with the range the curve covers. Slot 2 goes to controller 1 and slot 3 to controller 11 unless you say otherwise; Add a lane adds a slot.

## The open engine

A voice on the engine open is played by a patch of your own. Maket sends each note at its moment as one OSC message, in the form bach.roll gives a note on its playout outlet, to the host, port and address of the instrument (new: port 46010, address /maket/note). The patch Max/Maket open engine.maxpat of the repository receives it.

The patch also hears the transport: /maket/play, /maket/stop, /maket/end, /maket/loop, /maket/playhead and /maket/marker, and /maket/alloff after Stop. A curve in a slot the instrument names can arrive value by value as /maket/slot. All of it is set in the window behind Plays on of the instrument, and its second window, Transport and Streams.

## In time together

The ePlayer takes a moment from a command to its sound. Maket's own sound (synth, soundfonts, plugins, sound files) is delayed by the preference Synth timing so that both sound together; MIDI and OSC leave when the ePlayer's commands leave.
