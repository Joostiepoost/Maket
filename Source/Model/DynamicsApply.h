// DynamicsApply.h — stage 4e.7: what the dynamics do to the notes.
//
// Two commands (agreed with Joost on 8 Dec, rows A to K of the sign-off doc):
//
// "Dynamics to velocities" gives every note the velocity of the dynamics in
// force at its onset: a mark holds until the next one; between a mark with a
// hairpin and the next mark the chords get velocities in between, by their
// onsets (a straight line, bent for << and >>). bach's `dynamics2velocities`.
//
// "Dynamics to the level curve" writes for every note a curve in slot 2 (the
// dynamic of a conTimbre voice, the amplitude of the synth, CC1 of a
// VSTi/MIDI voice) that follows the same marks and hairpins in time, also
// inside a long note. It replaces the curve the note had there.
//
// The velocity of each mark is a table kept with the project (`Levels`).
//
// No interface code.

#pragma once

#include <JuceHeader.h>
#include <map>
#include <set>
#include <vector>

#include "Dynamics.h"
#include "CurveEdit.h"
#include "RollEdit.h"

namespace maket::dynamics
{

/** The velocity (0 to 127) each mark stands for. */
struct Levels
{
    /** The marks of the table, from soft to loud, and "sfz" for the accents (sfz, sf, fz, rf, rfz). */
    static const juce::StringArray& names();
    /** Joost's values of 8 Dec: pppp 10, ppp 24, pp 36, p 50, mp 63, mf 77, f 88, ff 96, fff 105, ffff 116; with
        ppppp 4 and fffff 127 beside them, and the accents as ff. */
    static int standard (const juce::String& name);

    /** The value of a name of the table. */
    int valueOf (const juce::String& name) const;
    void set (const juce::String& name, int velocity);         // 1 to 127; the standard value is not kept
    bool isStandard() const                                     { return changed.empty(); }

    /** The level of a word: "o" is 0 (nothing), pppp to ffff by the table, softer and louder marks by its ends; -1
        for a word that names no level (an accent, a compound such as fp, or a word in letters). */
    double levelOf (const juce::String& word) const;

    juce::var toVar() const;                                    // only what differs from the standard values
    void fromVar (const juce::var&);

private:
    std::map<juce::String, int> changed;
};

/** The dynamics of a voice laid out in time. */
struct Timeline
{
    struct Event
    {
        double time = 0.0;          // ms
        double level = 0.0;         // in force from here on
        double arrive = 0.0;        // what a hairpin before it leads to: the level, or the loud beginning of an fp
        Hairpin toNext = Hairpin::none;
    };
    struct Attack { double time = 0.0; double level = 0.0; };   // an accent, or the loud beginning of an fp: at that moment only

    std::vector<Event> events;      // by time
    std::vector<Attack> attacks;
    bool isEmpty() const            { return events.empty() && attacks.empty(); }
};
Timeline timelineOf (const Roll&, int voice, const Levels&);
/** The level in force at that time, along a hairpin when one is under way. False before the first mark. */
bool levelAt (const Timeline&, double time, double& level);
/** The velocity of a chord that begins at `onset`: an accent there, else the level in force. -1 when there is none. */
int velocityAt (const Timeline&, double onset);

struct Applied
{
    int notes = 0;          // notes that were given a velocity (or a curve)
    int locked = 0;         // notes left alone because they are locked
    int before = 0;         // notes that stand before the first dynamics of their voice: left alone
    int voices = 0;         // voices that have dynamics
};
/** Gives the notes the velocities of the dynamics. `only`: these notes; nullptr: every note of the roll. */
Applied toVelocities (Roll&, const std::set<NoteRef>* only, const Levels&);
/** Gives the notes a curve in `slot` that follows the dynamics; the curve they held there is replaced. Fails when
    that slot is no curve along the note in this roll's table. */
juce::Result toLevelCurves (Roll&, const std::set<NoteRef>* only, const Levels&, Applied&, int slot = 2);
/** The curve of one note: points in milliseconds from its start, heights as levels from 0 to 127. Empty when no
    dynamics are in force at its start. */
std::vector<curves::Point> curveFor (const Timeline&, double onset, double duration);

} // namespace maket::dynamics
