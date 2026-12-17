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
// Stage 9f.2 adds Mikrolab's functions, new material into a new snippet,
// Edition commands called from a script, settings and files of own functions.
//
// No interface code.

#pragma once

#include <JuceHeader.h>
#include <atomic>
#include <functional>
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
};

/** The notes a script is handed: those of `notes` that are not locked, in the order of time (then of the voices,
    then as they stand in their chord). */
std::vector<NoteRef> given (const Roll&, const std::set<NoteRef>& notes, int* locked = nullptr);

/** Everything the script can read, as JSON: { "notes": [...], "roll": {...} }. */
juce::String inputOf (const Roll&, const std::set<NoteRef>& notes, const Reading&);

/** One run of a script: what it is given, and what came of it. */
struct Run
{
    juce::String source;                // the script as typed
    juce::String input;                 // from inputOf
    juce::int64 seed = 1;
    double limitSeconds = 20.0;
    bool expression = false;            // `source` is one expression: its value is told, nothing is returned to the roll

    bool ok = false;                    // it ran to its end
    bool stopped = false;               // by Stop or by the limit
    juce::String error;                 // in words
    int errorLine = 0;                  // the line of the script, from 1; 0: not known
    juce::String result;                // JSON: the list of notes it returned; "" when it returned nothing
    juce::String value;                 // for an expression: its value as text
    juce::StringArray posted;
    double seconds = 0.0;               // how long it ran
};

/** Runs scripts. run() does not come back before the script has ended; stop() may be called from another thread. */
class Engine
{
public:
    void run (Run&);
    void stop();
    /** Called for every posted line, on the thread run() is on. */
    std::function<void (const juce::String&)> onPost;

    /** No more lines than this are kept of what one run posts. */
    static constexpr int mostPosted = 2000;

private:
    std::mutex guard;
    juce::JavascriptEngine* running = nullptr;
    std::atomic<bool> stopAsked { false };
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
Outcome apply (Roll&, std::set<NoteRef>& notes, const juce::String& resultJson, const Reading&);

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
    /** A name as it can be a file name ("" when nothing is left of it). */
    static juce::String legalName (const juce::String& typed);

private:
    juce::File folder;
};

} // namespace maket::script
