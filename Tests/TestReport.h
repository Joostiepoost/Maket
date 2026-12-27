// TestReport.h — the report the test program writes, shared by its files.
//
// A test section writes lines of Markdown with line(), and counts its checks
// with check() or, for a check that is also a row of a table, checkRow().

#pragma once

#include <JuceHeader.h>
#include <iostream>

namespace testreport
{

inline juce::String md;          // the report, in Markdown
inline int checks = 0;
inline int failures = 0;

inline void line (const juce::String& s = {})       { md << s << "\n"; }

/** Counts a check; a failed one is also printed in Terminal. */
inline bool check (bool ok, const juce::String& what)
{
    ++checks;
    if (! ok) { ++failures; std::cout << "  FAIL: " << what << std::endl; }
    return ok;
}

/** A check that is also a row of the table being written. */
inline void checkRow (bool ok, const juce::String& what)
{
    check (ok, what);
    line ("| " + what + " | " + (ok ? "yes" : "**NO**") + " |");
}

} // namespace testreport

/** Stage 1a: the bach text reader (Tests/BachTests.cpp). `temp` is the
    repository's Temp folder with Joost's rolls and bach's own answers. */
void testBachReading (const juce::File& temp);

/** Stage 1b: the bach text writer (Tests/BachWriteTests.cpp). Writes the two
    rolls to `Temp/written by Maket`, for Joost to open in bach.roll. */
void testBachWriting (const juce::File& temp);

/** Stage 1c: OSC messages, the sender and the send thread (Tests/OscTests.cpp). */
void testOsc();

/** Stage 1d: the passages, the log reader and the comparison of the timing
    tests (Tests/TimingTests.cpp). `temp` holds the two logs of stage 1c. */
void testTiming (const juce::File& temp);

/** A file of Joost's test material: in `Temp/support materials`, where he keeps
    it since 23 Nov, or straight in `Temp`, where it was before. */
inline juce::File material (const juce::File& temp, const juce::String& name)
{
    const auto moved = temp.getChildFile ("support materials").getChildFile (name);
    return moved.exists() ? moved : temp.getChildFile (name);
}

/** Stage 1e: a roll's notes as commands for the conTimbre ePlayer, and the
    comparison with a log from Max (Tests/MappingTests.cpp). */
void testConTimbreMapping (const juce::File& temp);

/** Stage 1f.2: the plan of the ePlayer study (Tests/StudyTests.cpp). */
void testPlayerStudy();

// Section 8: where notes sit on the staves (stage 2a), NotationTests.cpp.
void testNotation (const juce::File& temp);
void testPlaying (const juce::File& temp);
void testSynth (const juce::File& temp);
void testSpeed (const juce::File& temp);
void testState (const juce::File& workFolder);
void testProject (const juce::File& workFolder, const juce::File& temp);
void testSound (const juce::File& workFolder);
void testSurface (const juce::File& workFolder, const juce::File& temp);
/** Stage 4a: the keys and mouse table, and the first editing of a roll (Tests/EditTests.cpp). */
void testEditing (const juce::File& workFolder, const juce::File& temp);
/** Stage 4b: what the mouse does to notes (Tests/MouseEditTests.cpp). */
void testMouseEditing (const juce::File& workFolder);

/** Stage 4c.1: what the keys do to notes (Tests/KeyEditTests.cpp). */
void testKeyEditing (const juce::File& workFolder);

/** Stage 4c.2: the time grid and entry note by note (Tests/LinearEditTests.cpp). */
void testLinearEditing (const juce::File& workFolder);

/** Stage 4d.1: copy and paste, align, distribute, legato, ripple delete (Tests/ClipTests.cpp). */
void testClip (const juce::File& workFolder);

/** Stage 4d.2: bach's groups; align and merge (Tests/ClipTests.cpp). */
void testGroups (const juce::File& workFolder, const juce::File& temp);

/** Stage 4e.1: the project's slot table and the engine of every voice (Tests/SlotTests.cpp). */
void testSlots (const juce::File& workFolder, const juce::File& temp);

/** Stage 4e.2: glide points and tails (Tests/GlideTests.cpp). */
void testGlides (const juce::File& workFolder);

/** Stage 4e.3: what a voice shows of its slots, typed slots, the keys of the slots (Tests/SlotEditTests.cpp). */
void testSlotEdit (const juce::File& workFolder, const juce::File& temp);

/** Stage 4e.4: the curves of function slots (Tests/CurveTests.cpp). */
void testCurves (const juce::File& workFolder, const juce::File& temp);

/** Stage 4e.5: copying and pasting slots (Tests/SlotClipTests.cpp). */
void testSlotClip (const juce::File& workFolder);

/** Stage 4e.6: dynamics, lyrics, annotation (Tests/DynamicsTests.cpp). */
void testDynamics (const juce::File& workFolder);
/** Stage 4e.7: dynamics to velocities and to the level curve (Tests/DynamicsApplyTests.cpp). */
void testDynamicsApply (const juce::File& workFolder);
/** Stage 4e.8: the numbers the curves of an exported roll are written in (Tests/RollExportTests.cpp). */
void testRollExport (const juce::File& workFolder);
/** Stage 4e.9: the choices for a roll that comes in (Tests/RollImportTests.cpp). */
void testRollImport (const juce::File& workFolder);
/** Stage 4f.1: changing the voices of a roll (Tests/VoiceEditTests.cpp). */
void testVoiceEdit (const juce::File& workFolder);
/** Stage 4f.2: the markers of a roll (Tests/MarkerEditTests.cpp). */
void testMarkerEdit (const juce::File& workFolder);
/** Stage 4g.2: the soundfont engine, and a sound that lasts from note to note (Tests/SoundfontTests.cpp). */
void testSoundfont (const juce::File& workFolder, const juce::File& material);
/** Stage 4h: the closing test of step 4, a passage written from scratch (Tests/ClosingTests.cpp). */
void testClosing (const juce::File& tempFolder, const juce::File& material);
/** Stage 7a: the project's instruments (Tests/InstrumentTests.cpp). */
void testInstruments (const juce::File& workFolder);
/** Stage 7g: the closing test of step 7 (ScAst's mixed roll on its instruments); leaves a project in `tempFolder`/written by Maket. */
void testClosingStep7 (const juce::File& tempFolder);
/** Stage 8d: an instrument on VSTi/MIDI goes to a MIDI port (Tests/MidiTests.cpp). */
void testMidi (const juce::File& workFolder);
/** Stage 8a: plugins inside Maket, what lies around them (Tests/PluginTests.cpp). */
void testPlugins (const juce::File& workFolder);
/** Stage 8b.1: exact pitch through a plugin or a port (Tests/PitchTests.cpp). */
void testPitch (const juce::File& workFolder, const juce::File& tempFolder);
/** Stage 8c.1: the routing table of the curves (Tests/PitchTests.cpp). */
void testRoutes (const juce::File& workFolder);
/** Stage 8c.2: what slot 1 sends (Tests/PitchTests.cpp). */
void testSounds (const juce::File& workFolder);
/** Stage 8e: the closing test of step 8 (Tests/ClosingStep8Tests.cpp). */
void testClosingStep8 (const juce::File& tempFolder);
/** Stage 9a: the Edition commands, their frame and the first ones on a curve (Tests/EditionTests.cpp). */
void testEdition (const juce::File& workFolder, const juce::File& tempFolder);
/** Stage 9b: shuffle, repeat, thin, two curves, from slot to slot, and what the ScAst patch's modules do. */
void testEditionMore (const juce::File& workFolder);
/** Stage 9c: the commands on notes, sounds by chance, and bends that travel with the values. */
void testEditionNotes (const juce::File& workFolder, const juce::File& tempFolder);
/** Stage 9d.1: time and pitch of the selected notes by an amount, and a new seed with Apply. */
void testEditionTime (const juce::File& workFolder);
/** Stage 9d.2: the rotation that cuts, repetitions faster or slower, and time and pitch along Curve B. */
void testEditionAlong (const juce::File& workFolder, const juce::File& tempFolder);
/** Stage 9e: notes cut in pieces, chords to single notes, Trajet's curve tools, Curve B over the notes. */
void testEditionTools (const juce::File& workFolder, const juce::File& tempFolder);
void testEditionScripts (const juce::File& workFolder, const juce::File& tempFolder);      // stage 9f.1
void testScriptMaterial (const juce::File& workFolder, const juce::File& tempFolder);       // stage 9f.2
void testMidiFiles (const juce::File& workFolder, const juce::File& tempFolder);            // stage 10a
void testOpenMusic (const juce::File& workFolder, const juce::File& tempFolder);            // stage 10b
void testSpear (const juce::File& workFolder, const juce::File& tempFolder);                // stage 10c
void testShelf (const juce::File& workFolder, const juce::File& tempFolder);                // stage 10d
void testBars (const juce::File& workFolder, const juce::File& tempFolder);                 // stage 11a
void testScores (const juce::File& workFolder, const juce::File& tempFolder);               // stage 11a.1
void testQuantize (const juce::File& workFolder, const juce::File& tempFolder);             // stage 11b
void testQuantizeSecond (const juce::File& workFolder, const juce::File& tempFolder);       // stage 11c

/** Stage 11d: a quantized roll as MusicXML, and a MusicXML file as a roll (Tests/MusicXmlTests.cpp). */
void testMusicXml (const juce::File& workFolder, const juce::File& tempFolder);

/** Stage 11e: the clock of the bars, the beat grid, places in bars, the tempo of a bar with its notes, re-barring,
    and the snippet's own "musical time" (Tests/MusicalTimeTests.cpp). */
void testMusicalTime (const juce::File& workFolder, const juce::File& tempFolder);

/** Stage 13a: typed proportions, the divisions, series, frame and marks of the proportion strip, and a project
    with a form in proportions, written to `Temp/written by Maket` (Tests/ProportionTests.cpp). */
void testProportions (const juce::File& workFolder, const juce::File& tempFolder);
/** Stage 13a.2: the proportion strip of a roll: its frames, its marks, what a dragged time catches on, the strip as
    a step of the roll's undo and kept with the snippet; a project to try it on is written to
    `Temp/written by Maket` (Tests/RollStripTests.cpp). */
void testRollStrip (const juce::File& workFolder, const juce::File& tempFolder);
/** Stage 13b: several blocks duplicated and moved together, a block cut in two and how it sounds, two blocks swapped,
    typed start, length, gain and fades, the new keys, and a snippet duplicated in the library with its proportion
    strip; a project to try the stage on, written to `Temp/written by Maket` (Tests/ComfortTests.cpp). */
void testComfort (const juce::File& workFolder, const juce::File& tempFolder);
/** Stage 13c: stretch for a block of notes, as in Projet: scale and kind, edges and typed values by kind, a cut inside a
    stretched block, the surface's file, what a stretched block plays (against the Edition tab's "Stretch in Time"); a
    project to try the stage on, written to `Temp/written by Maket` (Tests/StretchTests.cpp). */
void testStretch (const juce::File& workFolder, const juce::File& tempFolder);
/** Stage 13d: containers, as in Projet: blocks grouped into a block with tracks and a timeline of its own, what a
    container plays as it stands, stretched and as a window, mute, gain and fades for the sounds inside, a container
    in a container, ungroup, the surface's file; a project to try the stage on, written to `Temp/written by Maket`
    (Tests/ContainerTests.cpp). */
void testContainers (const juce::File& workFolder, const juce::File& tempFolder);
/** Stage 13d.1 (15a of the plan, pulled forward): folders in the list of snippets: made, named and nested, snippets
    and folders moved, the list as it is shown, a folder taken away, the folders kept with the project; a project to
    try the stage on, written to `Temp/written by Maket` (Tests/FolderTests.cpp). */
void testFolders (const juce::File& workFolder, const juce::File& tempFolder);
void testLinks (const juce::File& workFolder, const juce::File& tempFolder);

/** Stage 14a: the render (Tests/RenderTests.cpp). Writes a project to try it on to `Temp/written by Maket`. */
void testRender (const juce::File& workFolder, const juce::File& tempFolder);
void testRenderAgain (const juce::File& workFolder, const juce::File& tempFolder);      // stage 14b
void testProjectCopy (const juce::File& workFolder, const juce::File& tempFolder);      // stage 15b

/** Stage 15c: the open engine, every note as one OSC message (Tests/OpenEngineTests.cpp). */
void testOpenEngine (const juce::File& workFolder, const juce::File& tempFolder);
/** Stage 15d: the open engine tells of the transport and the markers, a curve as a stream of values, all notes off on Stop. */
void testOpenFollow (const juce::File& workFolder, const juce::File& tempFolder);
/** Stage 15f, the last of the first build: the debugger for scripts, the list searched, colours for folders, Help
    (Tests/LastStageTests.cpp). `sourceDir` is the repository, for the Help texts. */
void testLastStage (const juce::File& workFolder, const juce::File& tempFolder, const juce::File& sourceDir);

/** Stage 18a: the helper that writes scripts, with a stand-in for the model (Tests/HelperTests.cpp). */
void testHelper();
/** Stage 18a: the bench of the helper, with a real model: `--bench <address> [model]`. */
int runHelperBench (const juce::StringArray& args, const juce::File& outDir);
int runHelperExamples (const juce::StringArray& args);
