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
/** The onset, tail or glide point nearest to `ms`, when one lies within `within` ms of it; else `ms` itself. */
double snapTarget (const Roll&, double ms, double within);

} // namespace maket::markers
