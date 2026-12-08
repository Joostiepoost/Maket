// RollExport.h — stage 4e.8: a roll that leaves Maket.
//
// Maket keeps the heights of every curve from 0 to 1 and says so in the
// roll's slot table. Other programs expect other numbers: ScAst reads the
// dynamic of conTimbre (slot 2) from 0 to 127 and its gain (slot 3) in dB.
// An export plan names, per curve slot, the range the heights are written
// as. The exported file's slot table names the same range, so that bach,
// ScAst and Maket itself all read the curve back as it was meant.
//
// Presets: "maket" (as kept, nothing changes), "scast" (slot 2 from 0 to
// 127, slot 3 from -20 to +20, the rest as kept), "own" (typed ranges).
//
// No interface code.

#pragma once

#include <JuceHeader.h>
#include <map>
#include <vector>

#include "Roll.h"

namespace maket::transfer
{

/** A curve slot that notes of the roll hold something in. */
struct CurveSlot
{
    int number = 0;
    juce::String name;              // as the roll's slot table names it
    double low = 0.0, high = 1.0;   // the range the roll keeps it in
    int notes = 0;                  // how many notes hold a curve there
};
std::vector<CurveSlot> curveSlotsInUse (const Roll&);

struct ExportPlan
{
    juce::String preset = "maket";                          // "maket", "scast" or "own"
    std::map<int, std::pair<double, double>> ranges;        // slot -> the range it is written as; a slot not named: as kept
    /** Stage 4e.9: the MIDI channel written for each voice, in their order; empty: the channels the voices have
        (the code of their engine). Chosen at each export, not kept. */
    std::vector<int> channels;

    static const juce::StringArray& presets();              // the three names
    static juce::String titleOf (const juce::String& preset);   // as a menu shows it
    /** The plan of a preset for that roll ("own": no ranges, to be filled in). */
    static ExportPlan of (const juce::String& preset, const Roll&);

    /** The range slot `number` is written as: the plan's, or the roll's own. */
    std::pair<double, double> rangeFor (const CurveSlot&) const;
    bool changesNothing (const Roll&) const;

    juce::var toVar() const;
    void fromVar (const juce::var&);
};

/** "0 127", "-20 20", "0,5 1" -> the two numbers; fails when they are not two numbers with the second above the first. */
juce::Result readRange (const juce::String& typed, double& low, double& high);
juce::String rangeText (double low, double high);
/** "1 1 5 4" -> a channel for each of `voices` voices; fails when the count is another or a number is not 1 to 16. */
juce::Result readChannels (const juce::String& typed, int voices, std::vector<int>& channels);
juce::String channelsText (const Roll&);

/** The roll as it is written: the curves of the slots the plan names scaled to their new range, and the slot
    table naming that range. Everything else is as it was. */
Roll forExport (const Roll&, const ExportPlan&);

} // namespace maket::transfer
