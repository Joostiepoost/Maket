// Edition.h — step 9: the commands that change a whole curve, or many
// notes, in one go (what EDITION does in Joost's Max patch ScAst, the cage
// functions of BUILD, and what bach.roll and Trajet have besides).
//
// Stage 9a: the frame, and the first commands on a curve in a slot.
// Stage 9b: the other commands on a curve (shuffle, repeat, thin), two
// curves together (a kept "Curve B": join, morph), a curve copied or moved
// to another slot, and a seed for the commands that use chance.
// Stage 9c: the commands on notes (backwards, mirrored pitches, notes to one
// gliding note, varied by chance), sounds by chance in slot 1, and the
// choice to let the bends travel with the values.
// Stage 9d.1: time and pitch of the selected notes by an amount (stretch,
// move, transpose, shift the frequencies, rotate in time), and "apply with a
// new seed" for the commands that use chance.
// Stage 9d.2: "Rotate in Time" cuts the note that crosses the end of the
// circle and brings the rest in at the start (Joost, 16 Dec 2026); time and
// pitch along Curve B (velocities, speed, transposition, frequency shift);
// and repetitions that get faster or slower (cage.agogics).
// Stage 9e: notes cut in pieces (bach's slice), chords to single notes
// (explodechords), Trajet's curve tools (smooth; a wave, chance or a formula
// drawn into a slot), and Curve B laid over the notes (the patch's "apply
// mod-env selection").
// Stage 9f.1: presets (a command's settings kept under a name), a fifth way
// to cut notes (in proportions, as 3:5:2:1: Joost, 17 Dec 2026), and the
// command "Run a Script", whose work is done by Model/Script.
//
// A command is declared once, in commands(): its name, the group it stands
// under and its settings. The menu "Edition", the Edition panel, the keys
// of the preferences and the checks all read that one table; a new command
// is one more entry there, and its case in applyTo().
//
// A command on slot content acts on ONE slot of the notes it is given, and
// only on notes that hold a curve there. A command on notes (stage 9c) needs
// no slot: it changes the notes themselves. A note that is locked is left as
// it is. What was done is told in an Outcome.
//
// The settings a command was last used with are kept in a small file,
//
//     ~/Library/Application Support/Maket/edition.json
//
// so that a key or a menu item can apply the command again as it was set.
// Curve B is kept there too.
//
// How the commands relate to the modules of ScAst (read from the patch,
// `Max/ScAst patches`, on 15 Dec 2026) is told in the README; the interface
// does not name ScAst (Joost, 15 Dec).
//
// No interface code.

#pragma once

#include <JuceHeader.h>
#include <functional>
#include <map>
#include <set>
#include <vector>

#include "CurveEdit.h"
#include "RollEdit.h"
#include "SlotEdit.h"

namespace maket::edition
{

/** One thing that can be set for a command. */
struct Setting
{
    enum Kind
    {
        steps,      // a whole number, negative too
        count,      // a whole number from 1 (how many times)
        height,     // a place in the slot's range, kept as 0 (its bottom) to 1 (its top), shown in the slot's own unit
        span,       // a distance in the slot's range, kept as a part of it (0 to 1), shown in the slot's own unit
        amount,     // a part, kept as 0 to 1, shown as a percentage
        seed,       // a whole number from 0: what a command with chance starts from
        slot,       // another curve slot of the same notes, by its number (0: none chosen yet)
        choice,     // one of a few, by its place in `choices`
        // Stage 9c:
        ms,         // a stretch of time in ms, from 0
        cents,      // a stretch of pitch in cents, from 0
        velocity,   // a stretch of velocity, 0 to 127
        pitch,      // a pitch in midicents (6000: middle C)
        text,       // words: kept beside the numbers (see Texts); `standard` is not used
        // Stage 9d.1:
        percent,    // 1 to 10000 %
        shift,      // a stretch of time in ms, forwards or backwards
        interval,   // a stretch of pitch in cents, up or down
        hertz,      // a stretch of frequency in Hz, up or down
        // Stage 9d.2:
        factor,     // a number to multiply by, 0 to 100 (1 changes nothing)
        // Stage 9e:
        rate,       // so many a second, 0.001 to 1000
        formula,    // words: a formula in Trajet's language (kept with the Texts)
        // Stage 9f.1:
        words,      // words kept as they are typed (proportions: "3:5:2:1")
        script      // words: the name of a saved script (see Model/Script)
    };

    /** The setting is kept as words (with the Texts), not as a number. */
    static bool isWords (Kind k)    { return k == text || k == formula || k == words || k == script; }

    const char* id;
    const char* label;
    Kind kind;
    double standard;
    const char* choices;        // for a choice: the words, with | between them
};

struct Command
{
    const char* id;             // "curve.reverseValues"; its key in the preferences is "edition." + id
    const char* group;          // the heading it stands under
    const char* label;
    const char* help;           // one or two sentences
    std::vector<Setting> settings;
    /** What it needs besides the curve of the note: nothing, Curve B, or only to read (it changes no note). */
    enum Needs { nothing, curveB, readsOnly };
    Needs needs = nothing;
    /** Stage 9c: what it changes: the curve in one slot of the notes, or the notes themselves (no slot is asked).
        Stage 9e: or it draws a curve into that slot of every selected note, whether the note held one or not. */
    enum Acts { onCurve, onNotes, drawsCurve };
    Acts acts = onCurve;
};

/** Every command, in the order of the menu and the panel. */
const std::vector<Command>& commands();
const Command* find (const juce::String& id);

/** The settings of a command by their ids. */
using Values = std::map<juce::String, double>;
/** Stage 9c: the settings that are words, by their ids. */
using Texts = std::map<juce::String, juce::String>;
/** Stage 9d.1: the command has a seed, so its result is left to chance. */
bool usesChance (const Command&);

/** Stage 9f.1: the command that runs a script (what it does is in Model/Script, not in applyToNotes). */
inline constexpr const char* scriptCommand = "script.run";

/** A command's settings as they are when it was never set. */
Values standardValues (const Command&);
/** `given`, with what it does not name at its standard value and every value made one the setting can have. */
Values complete (const Command&, const Values& given);
/** The settings in a few words, for a menu item or a notice: "2 steps", "to 20 … 100", "" when there are none.
    Heights are told in `unit` (as a percentage of the slot's range when it is not given). */
juce::String inWords (const Command&, const Values&, const slots::Unit* unit = nullptr, const Texts* texts = nullptr);

using Row = std::vector<curves::Point>;

// --- What the commands of 9a do to a row of points (as CurveEdit keeps them, in the order of their x) ---

/** The values change places, the last first; every point keeps its time and the bend of the line that leads to it
    (Joost's own script "y-axis retrograde"). */
Row reverseValues (Row, bool bendsTravel = false);
/** The distances between the points change places, the last first; the values stay in their order. The first and
    the last point stay where they are. */
Row reverseSpacing (Row);
/** The curve backwards in time, mirrored between `low` and `high` across: the last point becomes the first, and
    every line keeps its bend as it is heard backwards (it moves to the neighbouring point and changes its sign). */
Row retrograde (const Row&, double low, double high);
/** Upside down between `low` and `high`: what was at `low` comes at `high`. */
Row invert (Row, double low, double high);
/** Every value moves `steps` points earlier, those at the front going round to the end (negative: later). Times
    and bends stay. */
Row rotateValues (Row, int steps, bool bendsTravel = false);
/** The distances between the points move `steps` places earlier, going round. The values stay in their order. */
Row rotateSpacing (Row, int steps);
/** What lies at `fromLow` goes to `toLow`, what lies at `fromHigh` to `toHigh`, everything else in proportion.
    When `fromLow` and `fromHigh` are the same there is nothing to stretch: the row is returned as it is, and
    `wasFlat` says so. */
Row scale (Row, double fromLow, double fromHigh, double toLow, double toHigh, bool& wasFlat);

// --- Stage 9b ---

/** The numbers 0 to count-1 in an order that depends on the seed alone: the same on every machine. */
std::vector<int> shuffled (int count, juce::int64 seed);
/** The values in the order `shuffled` gives; times and bends stay. */
Row shuffleValues (Row, juce::int64 seed, bool bendsTravel = false);
/** The distances between the points in the order `shuffled` gives; the values stay in their order. */
Row shuffleSpacing (Row, juce::int64 seed);
/** The curve `times` times in a row, squeezed into the stretch from `low` to `high` across. With `rise` every
    copy is squeezed in height too and stands a step above the one before, the steps filling `bottom` to `top`. */
Row repeated (const Row&, int times, double low, double high, bool rise = false, double bottom = 0.0, double top = 1.0);
/** Points are left out as long as the curve stays within `tolerance` of what it was, everywhere. The first and
    the last point stay; a line keeps its bend when both its ends stay, otherwise it becomes straight. */
Row thinned (const Row&, double tolerance);

/** A curve freed from its note and its slot: across from 0 (the note's start) to 1 (its end), in height from 0
    (the bottom of the slot's range) to 1 (its top). Curve B is kept so, to serve notes of any length and slots
    of any range. */
Row toUnit (const Row&, const curves::Frame&);
Row fromUnit (const Row&, const curves::Frame&);
/** `first` in the first half of the stretch from `low` to `high`, `second` in the other half (both as they lie
    in that stretch). */
Row joined (const Row& first, const Row& second, double low, double high);
/** `amount` of the way from `from` to `to` (0: `from` as it is; 1: `to`). With as many points in both, each
    point goes towards the point with its number: time, value and bend. Otherwise the result has a point wherever
    either has one, at the blended height, with straight lines. */
Row morphed (const Row& from, const Row& to, double amount);

/** What a command may need besides the note's own curve. */
struct Extra
{
    Row curveB;             // as toUnit gives it; empty: none kept
    int order = 0;          // the note's place among those the command is applied to (so that chance differs from note to note)
    Texts texts;            // stage 9e: the settings that are words (a formula)
};

// --- Stage 9e: Trajet's curve tools ---

/** Every inner value drawn towards its neighbours (a quarter of each, half of itself), `times` over. The ends,
    the times and the bends stay. (Trajet's "smooth".) */
Row smoothed (Row, int times = 1);

/** A wave over a note of `length` ms, in heights from 0 to 1 and times in ms from 0. `shape`: 0 sine (it starts at
    the bottom), 1 triangle, 2 square, 3 saw up, 4 saw down; `perSecond` cycles a second; `phase` 0 to 1 of a cycle.
    The straight shapes are exact (a jump is two points at one time); the sine is drawn finely and thinned.
    (Trajet's LFO generator, baked to points.) */
Row waveRow (int shape, double perSecond, double phase, double length);

/** Chance over a note. `mode`: 0 stepped (a new value so many times a second, held), 1 smooth (the same values,
    rounded into each other), 2 drift (a slow wandering). (Trajet's random generator, baked to points.) */
Row chanceRow (int mode, double perSecond, juce::int64 seed, double length);

/** A formula over a note: t from 0 to 1 over the note, s and b the seconds since its start; what it gives is kept
    between 0 and 1. Empty, with `error` filled in, when the formula cannot be read. (Trajet's formula generator.) */
Row formulaRow (const juce::String& formula, double length, juce::String& error);

/** The piece of a curve in unit form between two places across (0 to 1), stretched to run from 0 to 1 itself. */
Row pieceOf (const Row& unit, double from, double to);

// --- Stage 9c ---
//
// With `bendsTravel` (Joost, 16 Dec 2026) reverseValues, rotateValues and shuffleValues move every value TOGETHER
// with the bend of the line that leads to it, as the patch's REV_X, ROT_X and SCRM_X do; without it the bends stay
// with their lines, as tested in 9a and 9b.

/** The names in what was typed, with commas (or line ends) between them: "clbat, pizz cl" is two names. */
juce::StringArray namesIn (const juce::String& typed);

/** A note's glide backwards: it begins where it ended (the note's own pitch moves there), every point is mirrored
    in time, and every line keeps its bend as it is heard backwards. True when anything changed. */
bool retrogradeGlide (Note&);

/** What a command on notes may need besides the roll. */
struct NotesContext
{
    Texts texts;
    /** The sounds a voice offers for slot 1 (as its slot window offers them). */
    std::function<juce::StringArray (int voice)> soundsOf;
    /** The kind of slot 1 in that voice ("text" mostly; "" when the voice shows no slot 1). */
    std::function<juce::String (int voice)> soundKindOf;
    /** Stage 9d.1: the frequency of A4, for a shift in Hz (the project's standard pitch). */
    double standardPitch = 440.0;
    /** Stage 9d.2: Curve B, as toUnit gives it (across and up both from 0 to 1); empty: none kept. */
    Row curveB;
    /** Stage 9e: where the playhead stands, in ms (for cutting notes there). */
    double playhead = 0.0;
};

// --- Stage 9f.1 ---

/** The numbers in proportions typed as "3:5:2:1" (spaces or semicolons serve as well as colons; a comma is a
    decimal comma). Empty when what was typed holds anything but numbers above 0, or fewer than two of them. */
std::vector<double> proportionsIn (const juce::String& typed);

// --- Stage 9d.2 ---

/** A note cut in two at `at` ms after its start (inside it): the first part is that long, the second is the rest
    and begins on the pitch the note had reached there. A glide and the curves of the slots are cut at the same
    place; what a slot holds otherwise (a sound's name, a text) goes with both parts. */
std::pair<Note, Note> splitNote (const Roll&, const Note&, double at);

/** The speed at the end of `times` repetitions of a cell of `cell` ms that together last `length` ms, the speed
    changing evenly from 1 (cage.agogics: (vE - 1) tF = times * cell * log (vE)). */
double endingSpeedFor (int times, double cell, double length);

/** The command on one curve that lies in `frame`. (Not for the commands that go from slot to slot, nor for one
    that only reads.) */
Row applyTo (const Command&, const Values&, const Row&, const curves::Frame&, const Extra& = {});

// --- A command on the notes of a roll ---

struct Outcome
{
    int changed = 0;        // notes whose curve is another now
    int same = 0;           // notes whose curve came out as it was (a curve of one point turned round, a flat one scaled)
    int without = 0;        // notes that hold no curve in that slot
    int locked = 0;         // notes left alone because they are locked

    // Stage 9c, for the commands on notes:
    int removed = 0;        // notes that went into another (notes to one gliding note)
    int markers = 0;        // markers that moved along
    juce::StringArray remarks;      // what else is worth telling, each a part of a sentence

    int asked() const       { return changed + same + without + locked; }
    /** "3 notes changed; 1 holds no curve in slot 2; 1 is locked". With slot 0 (a command on notes) no slot is named. */
    juce::String inWords (int slot) const;
};

/** Applies a command to slot `slot` of those notes. For a command from slot to slot the curve goes to the slot
    its setting "to" names (which must be another curve slot of the roll: nothing is done otherwise). */
Outcome apply (Roll&, const std::set<NoteRef>& notes, int slot, const Command&, const Values&, const Extra& = {});

/** Stage 9c: a command on notes. `notes` are the selected notes; when the command returns they are where those
    notes are now (chords may have changed places, and notes may be gone). */
Outcome applyToNotes (Roll&, std::set<NoteRef>& notes, const Command&, const Values&, const NotesContext& = {});

/** How many of those notes hold a curve in that slot. */
int holding (const Roll&, const std::set<NoteRef>& notes, int slot);
/** The curve of the first of those notes that holds one in that slot, as toUnit gives it; `from` is that note. */
Row firstCurve (const Roll&, const std::set<NoteRef>& notes, int slot, NoteRef* from = nullptr);

// --- What is kept between uses ---

class Memory
{
public:
    static juce::File defaultFile();
    explicit Memory (const juce::File& fileToUse);

    /** Reads the file. A missing file is no error; one that cannot be read leaves everything at its standard. */
    juce::Result load();
    juce::Result save() const;

    /** The settings a command was last used with (complete; its standard ones when it was never set). */
    Values valuesOf (const Command&) const;
    void setValues (const Command&, const Values&);
    /** Stage 9d.1: gives a command that uses chance another seed (1 to 999999, not the one it had); returns it,
        or -1 for a command without a seed. */
    juce::int64 newSeed (const Command&);
    /** Stage 9c: the settings that are words. */
    Texts textsOf (const Command&) const;
    void setText (const Command&, const juce::String& settingId, const juce::String& text);
    /** Stage 9f.2: words kept with a command under a key of their own (the settings of a script: "@script@name"). */
    juce::String extraOf (const Command&, const juce::String& key) const;

    /** The command used or chosen last ("" at first). */
    juce::String last;
    /** The slot a command on slot content was last applied to (0 at first). */
    int slot = 0;
    /** Whether the result goes to a new snippet beside the one that is open. */
    bool asNewSnippet = false;
    /** Whether the Edition panel shows. */
    bool panelShown = false;
    /** Curve B (as toUnit gives it), and where it was taken from, in words. */
    Row curveB;
    juce::String curveBFrom;

private:
    juce::File file;
    std::map<juce::String, Values> kept;
    std::map<juce::String, Texts> keptTexts;
};

/** The one memory of the running app (read when first asked for). */
Memory& memory();

// --- Stage 9f.1: presets ---
//
// A preset is a command's settings under a name: every number and every word, and for a command on a slot the
// slot it was set for. Presets are kept for all projects, in
//
//     ~/Library/Application Support/Maket/presets.json
//
// beside the Edition memory. Choosing one makes its settings the command's own (the memory's); nothing is applied
// by that alone.

struct Preset
{
    juce::String name;
    Values values;
    Texts texts;
    int slot = 0;           // 0: the command asks for no slot
};

class Presets
{
public:
    static juce::File defaultFile();
    explicit Presets (const juce::File& fileToUse);

    /** Reads the file. A missing file is no error; one that cannot be read leaves no presets. */
    juce::Result load();
    juce::Result save() const       { return writeTo (file); }

    /** The presets of a command, in the order of their names. */
    std::vector<Preset> of (const Command&) const;
    const Preset* find (const Command&, const juce::String& name) const;
    /** Keeps the preset; one of the same name (capitals aside) is replaced. Fails for a name that is empty. */
    juce::Result keep (const Command&, Preset);
    /** Fails when there is no such preset, the new name is empty, or another preset has it. */
    juce::Result rename (const Command&, const juce::String& from, const juce::String& to);
    bool remove (const Command&, const juce::String& name);
    int count() const;

    /** The name of the preset whose settings are exactly those ("" when none is). */
    juce::String matching (const Command&, const Values&, const Texts&, int slot) const;

    /** All presets as one file, to pass to another Mac. */
    juce::Result exportTo (const juce::File& to) const      { return writeTo (to); }
    /** Takes in the presets of such a file; one of the same command and name is replaced. */
    juce::Result importFrom (const juce::File& from, int& added, int& replaced);

private:
    juce::Result writeTo (const juce::File&) const;
    juce::Result readFrom (const juce::File&, std::map<juce::String, std::vector<Preset>>& into) const;
    juce::File file;
    std::map<juce::String, std::vector<Preset>> kept;       // by the command's id
};

/** The presets of the running app (read when first asked for). */
Presets& presets();

/** Makes a preset's settings the command's own in that memory (and the slot the one used last, when it names one). */
void takeOver (Memory&, const Command&, const Preset&);

} // namespace maket::edition
