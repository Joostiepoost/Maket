// BachShelf.h — stage 10d: the file a `bach.shelf` object in Max writes and reads.
//
// A shelf keeps lists under names. Its file is a Max dictionary saved as JSON, in the form bach's own code gives it
// (shelf.c and llll_store_in_dictionary in the bach sources, read on 18 Dec 2026; nothing of that code is copied):
//
//   "_x_x_x_x_keys_x_x_x_x_" : [ "name", "other name" ]      the names on the shelf
//   "name_0000000000" : [ "roll", "[", "slotinfo", ... ]     the list of that name as Max atoms, 4096 to a chunk
//   "name_0000000001" : [ ... ]
//   "name_count" : [ 2 ]                                      how many chunks
//
// In the atoms a list opens with the symbol "[" and closes with "]"; a whole number is a number; a real number is
// the symbol _x_x_x_x_bach_float64_x_x_x_x_ followed by the low and the high half of its 64 bits as two whole
// numbers, so that nothing of it is lost; a fraction and a pitch name are symbols ("1/4", "C5"); a symbol that would
// read as something else has a backtick before it.
//
// In ScAst a shelf holds the library: each item is what a bach.roll gives out (`roll [slotinfo ...] ... [voices]`).
// Some hold a bach.score; those, and anything that is no roll, are passed over and named (scores become rolls in
// step 11, Joost's word of 15 Dec).
//
// No interface code. Nothing is ever run: the file is only read.

#pragma once

#include <JuceHeader.h>
#include <vector>

#include "../Model/Llll.h"
#include "../Model/Roll.h"

namespace maket::shelf
{

/** A JSON file that holds a shelf's list of names. */
bool looksLikeShelf (const juce::File&);
juce::String pattern();         // "*.json"

/** One name on a shelf with its list: the top-level items, as readLlllText gives those of a text file. */
struct Item
{
    juce::String name;
    Llll content;
};

/** The list as Max atoms (a number or a text each), by bach's rules; and back. */
juce::var atomsOf (const Llll& content);
juce::Result contentOf (const juce::var& atoms, Llll& content);

juce::Result readText (const juce::String& json, std::vector<Item>& items);
juce::Result readFile (const juce::File&, std::vector<Item>& items);
juce::String writeText (const std::vector<Item>& items);
juce::Result writeFile (const juce::File&, const std::vector<Item>& items);

// --- The rolls on a shelf ---

struct RollItem
{
    juce::String name;
    Roll roll;
    juce::StringArray remarks;      // what was odd but readable in it
};

struct ReadFacts
{
    int items = 0, rolls = 0;
    juce::StringArray scores;       // the names of the items that hold a bach.score (since stage 11a.1 they come in as rolls, and count among `rolls`)
    juce::StringArray others;       // the names of the items that are neither, each with why
    juce::String remark() const;    // "a bach shelf of 12 items: 10 rolls. Passed over: ..."
};

/** Every roll on the shelf, in the shelf's order. Fails when the file is no shelf, or holds no roll at all. */
juce::Result readRolls (const juce::File&, std::vector<RollItem>& rolls, ReadFacts* = nullptr);
/** The roll of one name (for "Update from file"). */
juce::Result readRoll (const juce::File&, const juce::String& name, Roll&, juce::StringArray& remarks);

/** A roll as an item, as a bach.roll hands it to the shelf. */
Item itemOf (const juce::String& name, const Roll&);

/** Names for a shelf: none empty, none twice (a second "phrase" becomes "phrase 2"). */
juce::StringArray uniqueNames (const juce::StringArray& wanted);

} // namespace maket::shelf
