// ImportWindow.h — stage 4e.9: the choices for the rolls that come in.
//
// Shown once for all the rolls chosen at Import (rows A to I of the sign-off
// doc, agreed with Joost on 8 Dec 2026). The choices count for each of them:
// the engine of every voice (with a list of the voices to give a single one
// another engine, or a conTimbre voice the name of one of the orchestra),
// the slot table (the roll's own or the project's, with slots moved to
// another number), a range for curves whose range the file does not name.
// A box tells, file by file, what the choices give and what would be lost.
// The choices can be kept under a name as a preset.
//
// Stage 10a: MIDI files come in through the same window. With one among the
// files it shows three more choices: controllers 1 and 11 as the curves of
// slots 2 and 3, a track as one voice, and the cents its channels stand for.
// A MIDI file is read anew whenever one of them changes, so that the voices
// and the box always show what the choices give.

#pragma once

#include <map>
#include "../Formats/Spear.h"
#include <JuceHeader.h>
#include <functional>
#include <memory>
#include <vector>

#include "../Model/RollImport.h"

class ImportWindow : public juce::Component
{
public:
    struct File
    {
        juce::String name;
        maket::Roll roll;
        juce::File midi;            // stage 10a: the MIDI file the roll was read from; none for a bach.roll text
        juce::String midiFacts;     // what reading it gave, for the box (a MIDI file, an OpenMusic instance, a SPEAR analysis)
        juce::File spear;           // stage 10c: the SPEAR analysis the roll was read from; none otherwise
        bool engineCodes = true;    // its voices' MIDI channels are ScAst's codes for the engines (a bach.roll text); false for the other kinds
        juce::String heading;       // stage 10d: a line of its own before this one in the box (what a shelf holds, before its first roll)
        juce::File shelf;           // stage 11a: the bach shelf it stands on (its `name` is then its name there); such a roll has a tick
    };

    ImportWindow (std::vector<File> rolls, maket::slots::Plan table, juce::StringArray orchestra,
                  std::vector<maket::transfer::ImportPlan> presets, maket::transfer::ImportPlan last, double standardPitch = 440.0);

    /** Import was pressed: the choices (with a name when they are to be kept as a preset), and whether later
        imports should go without asking. */
    std::function<void (const maket::transfer::ImportPlan&, bool withoutAsking)> onImport;
    std::function<void (const juce::String& presetName)> onPresetRemoved;
    std::function<void()> onCancel;

    /** The choices as the window has them now; fails with what is typed wrongly. */
    juce::Result plan (maket::transfer::ImportPlan&) const;

    void resized() override;
    void paint (juce::Graphics&) override;

private:
    struct VoiceRow
    {
        juce::String name;
        int files = 0;
        bool fromText = false;      // a bach.roll text has this voice (its MIDI channel is then worth showing)
        juce::Label label;
        juce::ComboBox engine, becomes;
    };
    struct RangeRow { int slot = 0; juce::Label label; juce::TextEditor field; };

    void show (const maket::transfer::ImportPlan&);     // fills the controls from a plan
    void buildRows();                                    // the rows of the voices and the ranges, from the rolls as they are read now
    void readMidiFiles();                                // stage 10a: the MIDI files anew, by the choices for them
    bool hasMidi() const;
    void readSpearFiles();                               // stage 10c: the SPEAR analyses turned into notes anew, by the choices for them
    bool hasSpear() const;
    bool hasShelf() const;                               // stage 11a: a roll of a shelf is among them: each has a tick
    bool isTicked (size_t roll) const;                   // false for a roll of a shelf whose tick is off
    int shelfRowsHeight() const;
    void layoutTicks();
    void spearChoices (maket::transfer::ImportPlan&) const;     // what the SPEAR controls say, into a plan (as far as it can be read)
    void refresh();                                      // what the choices give, in the rows and the box
    void layoutRows();

    std::vector<File> rolls;
    maket::slots::Plan table;
    juce::StringArray orchestra;
    std::vector<maket::transfer::ImportPlan> presets;
    maket::transfer::ImportPlan last;

    juce::Label presetLabel, enginesLabel, voicesLabel, tableLabel, movesLabel, nameLabel, midiLabel, centsLabel;
    juce::ToggleButton midiCurves { "Controllers 1 and 11 become the curves of slots 2 and 3" }, midiPerTrack { "A track is one voice" };
    juce::TextEditor centsField;
    // Stage 10c: the choices for SPEAR analyses.
    juce::Label spearLabel, limitsLabel, shortestAfter, softestBefore, softestAfter, mostBefore, mostAfter, stepBefore, stepAfter, voicesBefore;
    juce::TextEditor voicesField;                                   // stage 10e: over how many voices the notes are spread, by register
    juce::ComboBox spearWay;
    juce::ToggleButton spearGlides { "A partial whose pitch moves glides" };
    juce::TextEditor shortestField, softestField, mostField, stepField;
    double standardPitch = 440.0;
    std::map<juce::String, maket::spear::Analysis> analyses;       // each analysis is read from its file once
    juce::ComboBox presetBox, enginesBox, tableBox;
    juce::TextButton removePreset { "Remove preset" }, importButton { "Import" }, cancelButton { "Cancel" };
    juce::TextEditor movesField, nameField, summary;
    juce::ToggleButton withoutAsking { "From now on import without asking, with these choices (Preferences switches the question on again)" };
    // Stage 11a (Joost at the test of 10d): a tick for every roll of a shelf; without it the roll stays on the shelf.
    struct Tick { size_t roll = 0; juce::ToggleButton button; };
    std::vector<std::unique_ptr<Tick>> ticks;
    juce::Label shelfLabel;
    juce::TextButton tickAll { "All" }, tickNone { "None" };
    juce::Viewport ticksView;
    juce::Component ticksHolder;
    juce::Viewport rowsView;
    juce::Component rowsHolder;
    std::vector<std::unique_ptr<VoiceRow>> voiceRows;
    std::vector<std::unique_ptr<RangeRow>> rangeRows;
    bool filling = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ImportWindow)
};
