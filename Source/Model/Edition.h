// Edition.h — step 9: the commands that change a whole curve, or many
// notes, in one go (the modules of EDITION in ScAst, the cage functions of
// BUILD, and what bach.roll and Trajet have besides).
//
// Stage 9a: the frame, and the first commands on a curve in a slot.
//
// A command is declared once, in commands(): its name, the group it stands
// under, the ScAst module it comes from, and its settings. The menu
// "Edition", the Edition panel, the keys of the preferences and the checks
// all read that one table; a new command is one more entry there, and its
// case in applyTo().
//
// A command on slot content acts on ONE slot of the notes it is given, and
// only on notes that hold a curve there. A note that is locked is left as it
// is. What was done is told in an Outcome.
//
// The settings a command was last used with are kept in a small file,
//
//     ~/Library/Application Support/Maket/edition.json
//
// so that a key or a menu item can apply the command again as it was set.
//
// No interface code.

#pragma once

#include <JuceHeader.h>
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
        height,     // a place in the slot's range, kept as 0 (its bottom) to 1 (its top), shown in the slot's own unit
        choice      // one of a few, by its place in `choices`
    };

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
    const char* module;         // the module of ScAst it comes from, or ""
    const char* help;           // one or two sentences
    std::vector<Setting> settings;
};

/** Every command, in the order of the menu and the panel. */
const std::vector<Command>& commands();
const Command* find (const juce::String& id);

/** The settings of a command by their ids. */
using Values = std::map<juce::String, double>;
/** A command's settings as they are when it was never set. */
Values standardValues (const Command&);
/** `given`, with what it does not name at its standard value and every value made one the setting can have. */
Values complete (const Command&, const Values& given);
/** The settings in a few words, for a menu item or a notice: "2 steps", "to 20 … 100", "" when there are none.
    Heights are told in `unit` (as a percentage of the slot's range when it is not given). */
juce::String inWords (const Command&, const Values&, const slots::Unit* unit = nullptr);

// --- What the commands of 9a do to a row of points (as CurveEdit keeps them, in the order of their x) ---

/** The values change places, the last first; every point keeps its time and the bend of the line that leads to it
    (Joost's own script "y-axis retrograde"). */
std::vector<curves::Point> reverseValues (std::vector<curves::Point>);
/** The distances between the points change places, the last first; the values stay in their order. The first and
    the last point stay where they are. */
std::vector<curves::Point> reverseSpacing (std::vector<curves::Point>);
/** The curve backwards in time, mirrored between `low` and `high` across: the last point becomes the first, and
    every line keeps its bend as it is heard backwards (it moves to the neighbouring point and changes its sign). */
std::vector<curves::Point> retrograde (const std::vector<curves::Point>&, double low, double high);
/** Upside down between `low` and `high`: what was at `low` comes at `high`. */
std::vector<curves::Point> invert (std::vector<curves::Point>, double low, double high);
/** Every value moves `steps` points earlier, those at the front going round to the end (negative: later). Times
    and bends stay. */
std::vector<curves::Point> rotateValues (std::vector<curves::Point>, int steps);
/** The distances between the points move `steps` places earlier, going round. The values stay in their order. */
std::vector<curves::Point> rotateSpacing (std::vector<curves::Point>, int steps);
/** The curve's own lowest value goes to `toLow`, its highest to `toHigh`, everything between in proportion.
    A flat curve cannot be stretched: it is returned as it is, and `wasFlat` says so. */
std::vector<curves::Point> scale (std::vector<curves::Point>, double toLow, double toHigh, bool& wasFlat);

/** The command on one curve that lies in `frame`. */
std::vector<curves::Point> applyTo (const Command&, const Values&, const std::vector<curves::Point>&, const curves::Frame&);

// --- A command on the notes of a roll ---

struct Outcome
{
    int changed = 0;        // notes whose curve is another now
    int same = 0;           // notes whose curve came out as it was (a curve of one point turned round, a flat one scaled)
    int without = 0;        // notes that hold no curve in that slot
    int locked = 0;         // notes left alone because they are locked

    int asked() const       { return changed + same + without + locked; }
    /** "3 notes changed; 1 holds no curve in slot 2; 1 is locked". */
    juce::String inWords (int slot) const;
};

/** Applies a command on slot content to slot `slot` of those notes. */
Outcome apply (Roll&, const std::set<NoteRef>& notes, int slot, const Command&, const Values&);

/** How many of those notes hold a curve in that slot. */
int holding (const Roll&, const std::set<NoteRef>& notes, int slot);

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

    /** The command used or chosen last ("" at first). */
    juce::String last;
    /** The slot a command on slot content was last applied to (0 at first). */
    int slot = 0;
    /** Whether the result goes to a new snippet beside the one that is open. */
    bool asNewSnippet = false;
    /** Whether the Edition panel shows. */
    bool panelShown = false;

private:
    juce::File file;
    std::map<juce::String, Values> kept;
};

/** The one memory of the running app (read when first asked for). */
Memory& memory();

} // namespace maket::edition
