// Script.h — stage 9f.1: scripts on the selected notes (Joost, 15 and 17 Dec
// 2026: "the commands don't cover every single edition-option and the
// scripting offers a welcome extension").
//
// A script is JavaScript, as in Mikrolab and in Projet's glyphs. It is run
// by the engine JUCE brings (QuickJS), shut in: it can compute and nothing
// else (no files, no network, no other program), and it is stopped when it
// runs longer than its limit or when Stop is pressed.
//
// What a script gets:
//
//   notes()         the selected notes that are not locked, in the order of
//                   time, each as
//                     { id, chord, voice, onset, mc, dur, vel, sound, glide, slots }
//                   onset and dur in ms, mc in midicents (6000 is C5), vel 0 to
//                   127, voice counted from 0 (roll.voices[n.voice]);
//                   sound    the name in slot 1 ("" when there is none);
//                   glide    the glide points [position 0..1, cents beside mc, bend],
//                            none for a note that does not glide;
//                   slots    the other slots by number: a curve as points
//                            [x, y, bend] with x from 0 to 1 along the note and
//                            y as the slot window shows it; anything else as text;
//                   id       which of the given notes it was (what the script does
//                            not see of a note, the spelling of its pitch for one,
//                            stays with it through its id);
//                   chord    which chord it stood in: notes that keep the same
//                            chord number and the same onset stay one chord.
//   mapNotes (f)    calls f (note, index, voice) on each of them and gives the list
//                   back: f changes the note it is handed; null or false takes the
//                   note out, a list puts several in its place (Mikrolab's way).
//   roll            what else can be read: name, length, playhead, standardPitch,
//                   selection { start, end }, voices [ { name, instrument, engine,
//                   sounds, slots } ], markers [ { onset, name, role } ], curveB.
//   post (...)      writes a line in the console.
//   seed (n), random (a, b), randInt (a, b)
//                   chance from the seed the command shows; Math.random draws
//                   from it too, so that the same seed gives the same result.
//
// What a script gives back: with `return`, the notes that stand in the place
// of the selected ones: changed, fewer or more. Nothing returned, nothing
// changed. A returned note of which only some things are named keeps the rest
// from the note its id names; one without an id is a new note.
//
// Stage 9f.2 (Joost's words on the points F8, F10, F11, F12 of the layout):
//
//   Mikrolab's functions, under their names, so that a Mikrolab script runs
//   here as it is: arithmSer, geomSer, xToDx, dxToX, omScale, interpolation,
//   repeatN, rotate, flat, matTrans, group, clip; nthRandom, permutRandom;
//   mcToF, fToMc, approxM, mcName, harmSeries, fmSpectrum, rmSpectrum,
//   freqShift; bpf, bpfSample; chordSeq, melody, hairpin, clipboard; dynLevel,
//   dynName, levelToVel, velToLevel. (Their code is Mikrolab's own, taken from
//   claude.ai/artifact/LshaVzuZ6vDWvJR1PkLsjN as it was on 17 Dec 2026, with
//   two differences: mcToF and fToMc go by the project's standard pitch, and
//   mcName names middle C "C5" as Maket and bach do.) `help()` posts the list.
//
//   New material: a script may return a voice (what chordSeq gives), a list
//   of voices, or midicents, as in Mikrolab. With "As a new snippet" ticked,
//   or with nothing selected, that becomes a new snippet; otherwise it stands
//   in the place of the selection. A `dyn` of a note ("p<ff>p", levels, an
//   envelope) becomes the marking of the dynamics slot.
//
//   edition (name, settings)    runs an Edition command on the notes the script
//                               holds and gives them back; settings that are not
//                               named are at their standard.
//   preset (name)               the same with a saved preset.
//   setting (name, standard)    a value the Edition panel shows a field for.
//
//   Files of own functions: every function at the left margin of a file in
//   `Scripts/Libraries` is there for every script.
//
// No interface code.

#pragma once

#include <JuceHeader.h>
#include <atomic>
#include <condition_variable>
#include <functional>
#include <map>
#include <mutex>
#include <set>
#include <vector>

#include "Edition.h"
#include "SlotPlan.h"

namespace maket::script
{

/** What a script may read besides the notes; the page fills it in. */
struct Reading
{
    juce::String title;                 // the snippet's name
    double playhead = 0.0;              // ms
    double standardPitch = 440.0;
    edition::Row curveB;                // as edition::toUnit gives it; empty: none kept
    slots::Plan plan;                   // the project's slot table
    /** The sounds a voice can name in slot 1. */
    std::function<juce::StringArray (int voice)> soundsOf;
    /** What a slot's heights are shown in (when not given: slots::unitOf with the plan). */
    std::function<slots::Unit (int voice, int slot)> unitOf;

    // --- Stage 9f.2 ---
    /** The kind of slot 1 in a voice ("text" mostly), for the Edition commands a script calls. */
    std::function<juce::String (int voice)> soundKindOf;
    /** The sounds the synth can be told (a voice of new material that names one of them plays it). */
    juce::StringArray synthSounds;
    /** The project's instruments: name and engine id (a voice of new material that names one plays on it). */
    std::vector<std::pair<juce::String, juce::String>> instruments;
    /** What was copied last, for `clipboard()`: onsets from 0. */
    struct Copied { int voice = 0; double onset = 0.0, mc = 6000.0, dur = 1000.0; int vel = 100; };
    std::vector<Copied> clipboard;

    /** A script runs on a thread of its own: this asks the three functions above for every voice and slot of the
        roll, keeps the answers, and lets the functions go, so that nothing of the page is touched from that thread. */
    void freeze (const Roll&);
    juce::StringArray sounds (int voice) const;
    juce::String soundKind (int voice) const;

    bool frozen = false;
    std::vector<juce::StringArray> keptSounds;
    std::vector<juce::String> keptSoundKinds;
    std::map<std::pair<int, int>, slots::Unit> keptUnits;
};

/** The notes a script is handed: those of `notes` that are not locked, in the order of time (then of the voices,
    then as they stand in their chord). */
std::vector<NoteRef> given (const Roll&, const std::set<NoteRef>& notes, int* locked = nullptr);

/** Everything the script can read, as JSON: { "notes": [...], "roll": {...} }. */
juce::String inputOf (const Roll&, const std::set<NoteRef>& notes, const Reading&);

// --- Stage 9f.2 ---

/** A setting a script asks for: `const cents = setting("cents", 50);`. */
struct Asked
{
    juce::String name;
    bool isNumber = true;
    juce::String standard;      // as text ("50", or the words)
};

/** The settings a script asks for, in the order they stand in its text (each name once, six at most). */
std::vector<Asked> settingsIn (const juce::String& source);

/** The functions that stand at the left margin of a library's text (what a script can call of it), in their order.
    Those whose name begins with an underscore are the library's own helpers and are not named (Mikrolab's way). */
juce::StringArray functionsIn (const juce::String& librarySource);
/** For `help()`: each of those functions as it is written ("accel(n, from, to, curve = 0)") with the comment lines
    that stand directly above it. */
std::vector<std::pair<juce::String, juce::String>> helpIn (const juce::String& librarySource);

/** What a script works on while it runs: its own copy of the roll, in which the Edition commands it calls do their
    work, and what it may read. Nothing of it belongs to the page, so the script's thread may use it freely. */
struct Session
{
    Roll roll;
    std::set<NoteRef> notes;                    // the notes the script holds, in `roll`
    Reading reading;                            // frozen
    edition::Presets presets { juce::File() };  // a copy of the saved presets
    int givenAtStart = 0;
    juce::StringArray commandsRun;              // the Edition commands the script called that changed something
};

/** One run of a script: what it is given, and what came of it. */
struct Run
{
    juce::String source;                // the script as typed
    juce::String input;                 // from inputOf
    juce::int64 seed = 1;
    double limitSeconds = 20.0;
    bool expression = false;            // `source` is one expression: its value is told, nothing is returned to the roll
    // Stage 9f.2:
    std::map<juce::String, juce::String> settings;                      // the script's settings as typed in the panel
    std::vector<std::pair<juce::String, juce::String>> libraries;       // files of own functions: name and text

    bool ok = false;                    // it ran to its end
    bool stopped = false;               // by Stop or by the limit
    juce::String error;                 // in words
    int errorLine = 0;                  // the line of the script, from 1; 0: not known
    juce::String brokenLibrary;         // stage 9f.2: the library that could not be read ("" when all could)
    int libraryLine = 0;                // and the line of it, from 1; 0: not known
    juce::String result;                // JSON: the list of notes it returned; "" when it returned nothing
    juce::String parts;                 // stage 9f.2, JSON: the voices it returned them in ([ { name, clef, instrument } ]; "" for plain notes)
    juce::String value;                 // for an expression: its value as text
    juce::StringArray posted;
    double seconds = 0.0;               // how long it ran (stage 15f: the time it stood still at a stop not counted)

    // Stage 15f, the debugger: lines (from 1) at which the run stops and waits; `stopAtFirst` stops it at the first
    // line on which a statement begins. With neither, the script is run exactly as written.
    std::set<int> stopLines;
    bool stopAtFirst = false;
    int stops = 0;                      // how many times it stopped
    juce::StringArray stopsMoved;       // remarks: a marked line on which no statement begins, and where its stop went
};

// --- Stage 15f: the debugger ---
//
// QuickJS has no debugger to ask, so a run that is to stop is prepared: at the beginning of every line on which a
// statement begins, a call is written that asks whether the run stops there (the lines keep their numbers). At a
// stop the run waits, on its own thread, with the values of the script's names told, until it is sent on.

/** The lines of a script (from 1) on which a statement begins, so that a run can be stopped there. A line in the
    middle of a statement, of a text or of a list is none; neither is the line after an `if (...)` or `else` without
    braces (a call written there would take the place of what the `if` governs). */
std::vector<int> stoppableLines (const juce::String& source);
/** The names a script declares: after const, let and var, and the parameters of its functions; each once, in the
    order they stand in the text. */
juce::StringArray namesIn (const juce::String& source);
/** The script with a stop made ready at the beginning of each of `lines`; every line keeps its number. */
juce::String withStops (const juce::String& source, const std::vector<int>& lines, const juce::StringArray& names);

/** Where a run stands still, and what the script's names hold there (those that have a value at that place, the
    one declared last first; functions are left out; long values are cut short). */
struct Stopped
{
    int line = 0;
    std::vector<std::pair<juce::String, juce::String>> values;
};

/** How a stopped run goes on: to the next marked line, to the next line on which a statement begins, or not at all. */
enum class Go { on, step, end };

/** Runs scripts. run() does not come back before the script has ended; stop() may be called from another thread. */
class Engine
{
public:
    /** With a session the script gets its notes from it (Run::input is made here) and may call Edition commands. */
    void run (Run&, Session* session = nullptr);
    void stop();
    /** Called for every posted line, on the thread run() is on. */
    std::function<void (const juce::String&)> onPost;

    /** Stage 15f: called when the run stands still at a stop, on the thread run() is on; the run then waits until
        `resume` (or `stop`) is called from another thread. */
    std::function<void (const Stopped&)> onStopped;
    void resume (Go);
    bool isStopped() const              { return standing; }

    /** No more lines than this are kept of what one run posts. */
    static constexpr int mostPosted = 2000;

private:
    juce::String command (Session&, Run&, const juce::String& name, const juce::String& presetName, const juce::String& settingsJson, const juce::String& listJson);
    void say (Run&, const juce::String& line);
    std::mutex guard;
    juce::JavascriptEngine* running = nullptr;
    std::atomic<bool> stopAsked { false };
    // Stage 15f: a run that stands still at a stop waits here.
    std::condition_variable wake;
    std::atomic<bool> standing { false };
    bool answered = false;
    Go sentOn = Go::on;
};

/** What giving a script's result to the roll did. */
struct Outcome
{
    int given = 0;          // notes the script was handed
    int changed = 0;        // of those, how many came back as other notes
    int same = 0;           // and how many as they were
    int made = 0;           // notes that are new
    int gone = 0;           // given notes that did not come back
    int leftOut = 0;        // returned notes that could not be used
    int locked = 0;         // selected notes that were not handed over
    juce::StringArray remarks;
    juce::String problem;   // the result could not be read at all

    bool anything() const   { return changed + made + gone > 0; }
    /** "3 notes changed; 1 new; 1 came out as it was". */
    juce::String inWords() const;
};

/** Puts what the script returned (`resultJson`, from Run::result) in the place of the notes it was given. `notes`
    are the selected notes as inputOf saw them; afterwards they are the notes that stand there now. With nothing to
    change the roll is not touched. */
Outcome apply (Roll&, std::set<NoteRef>& notes, const juce::String& resultJson, const Reading&, const juce::String& partsJson = {});

// --- Stage 9f.2 ---

/** Stage 15f, for a run that is only tried: what the notes the script returned would change, note by note, against
    the notes the script holds (call it before `productOf`, which puts them in the session's roll). A line for every
    note that would be another, be new or be taken out; `most` lines at most, then how many more. Voices count from 0,
    as a script sees them. Empty when the script returned nothing, or new material. */
juce::StringArray wouldChange (const Session&, const Run&, int most = 40);

/** What a run came to, ready for the page. */
struct Product
{
    enum What { nothing, inPlace, newSnippet };
    What what = nothing;
    Roll roll;                      // inPlace: the snippet's roll as it is now; newSnippet: the roll of the new snippet
    std::set<NoteRef> notes;        // inPlace: the notes that stand there now
    bool isNewMaterial = false;     // newSnippet: made of what the script returned alone (not a copy of the open snippet)
    Outcome outcome;
};

/** After a run that ended well: gives what the script returned its place. New material (voices; or notes when
    nothing was selected) becomes a roll of its own when `asNewSnippet` is set or nothing was selected; anything else
    stands in the place of the notes the script was given, in the session's roll. */
Product productOf (Session&, const Run&, bool asNewSnippet);

/** The saved scripts: each a plain text file `name.js` in one folder; and the examples Maket brings itself. */
class Shelf
{
public:
    explicit Shelf (const juce::File& folderToUse) : folder (folderToUse) {}

    juce::File getFolder() const            { return folder; }
    /** The names of the saved scripts (file names without ".js"), in the order of their names. */
    juce::StringArray saved() const;
    /** The examples, which need no file. */
    static juce::StringArray examples();
    static juce::String exampleSource (const juce::String& name);
    static bool isExample (const juce::String& name)    { return examples().contains (name); }
    /** What a new script starts with. */
    static juce::String blank();

    bool isSaved (const juce::String& name) const       { return name.trim().isNotEmpty() && fileOf (name).existsAsFile(); }
    /** The saved script of that name, or else the example of that name; "" when there is neither. */
    juce::String sourceOf (const juce::String& name) const;
    juce::Result write (const juce::String& name, const juce::String& source) const;
    juce::File fileOf (const juce::String& name) const;

    // Stage 9f.2: files of own functions, in the folder `Libraries` inside the Scripts folder; and the one Maket
    // brings (Mikrolab's example library), which a file of the same name takes the place of.
    juce::File librariesFolder() const              { return folder.getChildFile ("Libraries"); }
    juce::StringArray savedLibraries() const;
    static juce::StringArray builtInLibraries();
    static juce::String builtInLibrarySource (const juce::String& name);
    juce::File libraryFileOf (const juce::String& name) const;
    juce::String librarySourceOf (const juce::String& name) const;
    juce::Result writeLibrary (const juce::String& name, const juce::String& source) const;
    /** Every library a script gets: the saved ones, and the built-in ones no saved one has the name of. */
    std::vector<std::pair<juce::String, juce::String>> libraries() const;
    /** A name as it can be a file name ("" when nothing is left of it). */
    static juce::String legalName (const juce::String& typed);

private:
    juce::File folder;
};

} // namespace maket::script
