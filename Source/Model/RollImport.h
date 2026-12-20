// RollImport.h — stage 4e.9: a roll that comes into a project.
//
// What used to be three things done after the import (the engines of the
// voices, "Engines from the MIDI channels", "Apply the project's slot
// table") is one set of choices made at the import itself, an ImportPlan
// (agreed with Joost on 8 Dec 2026, rows A to I of the sign-off doc):
//
//   the engine of every voice   Maket's guess, the MIDI channels (ScAst's
//                               code), or all voices on one engine; a single
//                               voice can be given another
//   conTimbre voice names       a voice the project's orchestra does not have
//                               can become one it has
//   the slot table              the roll's own, or the project's; with the
//                               project's, slots can be moved to another
//                               number first ("6 to 3")
//   ranges                      a curve slot whose range the file does not
//                               name gets one
//
// A plan can be kept under a name as a preset. The plan a snippet came in
// with is kept with the snippet, and applied again when the snippet is
// brought up to date from its file.
//
// No interface code.

#pragma once

#include <JuceHeader.h>
#include <map>
#include <vector>

#include "Roll.h"
#include "SlotPlan.h"

namespace maket::transfer
{

struct ImportPlan
{
    juce::String name;                                      // of a preset; empty for choices that were not named
    juce::String engines = "guess";                         // "guess", "channels", or the id of the engine all voices get
    std::map<juce::String, juce::String> voiceEngines;      // a single voice, by its name -> the id of its engine
    std::map<juce::String, juce::String> voiceNames;        // a voice's name in the file -> the orchestra's voice it becomes
    bool applyTable = false;                                // the project's slot table instead of the roll's own
    std::map<int, int> moves;                               // slot N -> slot M, before the project's table is applied
    std::map<int, std::pair<double, double>> ranges;        // the range of a curve slot whose range the file does not name
    bool midiCurves = false;                                // stage 10a, MIDI files: controllers 1 and 11 become the curves of slots 2 and 3
    bool midiPerTrack = false;                              // the channels of a track are one voice
    // Stage 10c, SPEAR analyses: how partials become notes (see Formats/Spear.h).
    juce::String spearWay = "notes";                        // notes, segments or chords
    bool spearGlides = true;                                // a partial whose pitch moves is a note with a glide
    double spearShortest = 50.0;                            // ms: shorter partials are left out
    double spearSoftest = -60.0;                            // dB under the loudest point: softer partials are left out
    int spearMost = 1000;                                   // at most so many notes (0: all)
    double spearStep = 100.0;                               // chords: a chord every so many ms
    int spearVoices = 1;                                    // stage 10e: the notes spread over so many voices (1 to 16) by register
    juce::String midiCents;                                 // with midiPerTrack: "0 25 50 75", the cents of channels 1, 2, 3…; empty: none
    // Stage 11a (Joost's call 88 of step 10): the rolls of a shelf that are not ticked in the import window, each as
    // `shelfKey` names it. Counts for one import only: it is not kept with the choices made last nor in a preset.
    juce::StringArray leftOut;
    /** Stands for the empty name in a project file that is repaired while it is read (see `Project::open`). */
    static constexpr const char* unnamedVoiceKey = "(voice without a name)";
    static juce::String shelfKey (const juce::File& shelf, const juce::String& item)   { return shelf.getFullPathName() + "\n" + item; }

    bool changesNothing() const;        // Maket's guess, the roll's own table: what an import was before this stage
    juce::var toVar() const;
    void fromVar (const juce::var&);
};

/** "6 to 3, 7 to 5" (also "6>3", "6 3") -> the moves. Fails with a reason: a number outside 1 to 30, a slot moved
    twice, two slots moved to one number, a slot moved to itself. */
juce::Result readMoves (const juce::String& typed, std::map<int, int>& moves);
juce::String movesText (const std::map<int, int>& moves);

/** What a plan does to one roll, to show before it is done. */
struct Preview
{
    struct VoiceLine
    {
        juce::String name;              // in the file
        int channel = 0;
        juce::String guess, byChannel;  // engine ids: Maket's guess, and what the channel stands for
        juce::String engine;            // what the plan gives
        bool conTimbre = false;         // it plays on conTimbre by the plan
        bool known = false;             // the orchestra has a voice of that name
        juce::String becomes;           // the orchestra's voice it becomes; empty: it keeps its name
    };
    struct OpenRange { int slot = 0; juce::String name; double low = 0.0, high = 1.0; int notes = 0; };

    std::vector<VoiceLine> voices;
    std::vector<OpenRange> openRanges;  // curve slots in use whose range the file does not name: the plan's range, or a guess from the numbers
    juce::StringArray lost;             // in plain words, what would be lost (a line each)
    int notesLosing = 0;
};
Preview preview (const Roll&, const ImportPlan&, const slots::Plan& table, const juce::StringArray& orchestra);

struct Imported
{
    int renamed = 0;        // voices that got an orchestra voice's name
    int moved = 0;          // slot contents moved to another number
    int notesLosing = 0;    // slot contents lost when the project's table was applied
    bool tableApplied = false;
    juce::String summary() const;       // a short line for the bar; empty when the plan changed nothing worth telling
};
/** Brings the roll in by the plan: ranges, moves, engines (every voice names its engine afterwards and has its
    channel code), names, then the project's table. */
Imported apply (Roll&, const ImportPlan&, const slots::Plan& table);

} // namespace maket::transfer
