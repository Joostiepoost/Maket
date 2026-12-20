// MarkerEdit.h — stage 4f.2: the markers of a roll.
//
// bach's mouse commands on markers (rows M29 to M33 of the commands doc):
// add one, delete one, move one (alone, onto an onset or a tail, with
// everything after it, or stretching the region before it), duplicate one
// under a new name, rename one; and its role. Markers stay in the order of
// time: every function gives back where the marker is afterwards.
//
// No interface code.

#pragma once

#include <JuceHeader.h>

#include <set>

#include "Roll.h"
#include "RollEdit.h"

namespace maket::markers
{

/** A name no marker of the roll has: `base`, or `base` with the first free number after it. */
juce::String uniqueName (const Roll&, const juce::String& base);
/** A marker at that time, named "marker N". Returns its index. */
int add (Roll&, double ms);
bool remove (Roll&, int index);
/** To another time (never before 0). Returns its index afterwards, -1 when there is no such marker. */
int move (Roll&, int index, double toMs);
/** The same, and every chord and marker from the marker's old place on goes along (locked chords stay). */
int moveWithAfter (Roll&, int index, double toMs);
/** The same as `moveWithAfter`, and the region between the marker before it (or the start) and the marker is
    stretched or squeezed to fit: onsets and durations in it change by one factor. */
int stretchBefore (Roll&, int index, double toMs);
/** A copy of the marker at that time, under a new, unique name. Returns the copy's index. */
int duplicate (Roll&, int index, double atMs);
juce::Result rename (Roll&, int index, const juce::String& name);
/** Roles that need nothing more: "none", "barline", "division", "subdivision". */
const juce::StringArray& plainRoles();
juce::Result setRole (Roll&, int index, const juce::String& role);
/** Stage 4f.3 (Joost, 9 Dec: tempo and time-signature markers are needed for quantisation and MusicXML later).
    Every role bach has: "none", "barline", "division", "subdivision", "timesig", "tempo". */
const juce::StringArray& allRoles();
/** As a menu names it: "Time Signature", "Tempo" … */
juce::String roleTitle (const juce::String& role);
/** What a time signature or a tempo holds, as it is typed: "3 4", "1/4 60". Empty for the other roles. */
juce::String valueText (const Marker&);
/** A role with its value. A time signature: two whole numbers, "3 4" or "3/4" (or "2+3 8"). A tempo: beats a
    minute, "60", for a quarter note, or a note value before it, "1/8 72" (also "3/8 = 60"). The other roles take
    no value. Fails with a reason. */
juce::Result setRole (Roll&, int index, const juce::String& role, const juce::String& value);

// --- Stage 11a: the selected markers copied and pasted (Joost, 10 Dec 2026), and a few things that make drawing
// bars lighter ---

/** Markers taken out of a roll, in the order of time. */
struct Clip
{
    std::vector<Marker> markers;
    bool isEmpty() const            { return markers.empty(); }
    /** "3 markers", "1 marker (a bar line)", "4 markers (3 bar lines, a time signature)". */
    juce::String describe() const;
};
Clip copy (const Roll&, const std::set<int>& chosen);
/** Puts the clip's markers into the roll: the first at `atMs` and the others at their distances from it, or all at
    the times they were copied from when `keepTimes`. A name the roll already has is made unique ("reprise" gives
    "reprise 2"); a marker without a name stays without. Returns where the pasted markers stand. */
std::set<int> paste (Roll&, const Clip&, bool keepTimes, double atMs);
/** Takes those markers out. Returns how many went. */
int removeAll (Roll&, const std::set<int>& chosen);
/** The markers of that role ("none" for the plain ones); every marker when `role` is empty. */
std::set<int> withRole (const Roll&, const juce::String& role);
/** A marker at that time with a role that needs no value (a bar line, a division), named as `add` names one. */
int addWithRole (Roll&, double ms, const juce::String& role);

/** The onset, tail or glide point nearest to `ms`, when one lies within `within` ms of it; else `ms` itself. */
double snapTarget (const Roll&, double ms, double within);

} // namespace maket::markers
