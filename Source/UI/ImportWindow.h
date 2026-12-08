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

#pragma once

#include <JuceHeader.h>
#include <functional>
#include <memory>
#include <vector>

#include "../Model/RollImport.h"

class ImportWindow : public juce::Component
{
public:
    struct File { juce::String name; maket::Roll roll; };

    ImportWindow (std::vector<File> rolls, maket::slots::Plan table, juce::StringArray orchestra,
                  std::vector<maket::transfer::ImportPlan> presets, maket::transfer::ImportPlan last);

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
        juce::Label label;
        juce::ComboBox engine, becomes;
    };
    struct RangeRow { int slot = 0; juce::Label label; juce::TextEditor field; };

    void show (const maket::transfer::ImportPlan&);     // fills the controls from a plan
    void refresh();                                      // what the choices give, in the rows and the box
    void layoutRows();

    std::vector<File> rolls;
    maket::slots::Plan table;
    juce::StringArray orchestra;
    std::vector<maket::transfer::ImportPlan> presets;
    maket::transfer::ImportPlan last;

    juce::Label presetLabel, enginesLabel, voicesLabel, tableLabel, movesLabel, nameLabel;
    juce::ComboBox presetBox, enginesBox, tableBox;
    juce::TextButton removePreset { "Remove preset" }, importButton { "Import" }, cancelButton { "Cancel" };
    juce::TextEditor movesField, nameField, summary;
    juce::ToggleButton withoutAsking { "From now on import without asking, with these choices (Preferences switches the question on again)" };
    juce::Viewport rowsView;
    juce::Component rowsHolder;
    std::vector<std::unique_ptr<VoiceRow>> voiceRows;
    std::vector<std::unique_ptr<RangeRow>> rangeRows;
    bool filling = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ImportWindow)
};
