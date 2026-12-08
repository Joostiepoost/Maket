// SlotsPage.h — stage 4e.1: the page "Slots" of the Utilities tab.
//
// It shows the project's slot table: the thirty slots of a note, what kind each
// is, its key, the name it has in the file, and what each engine reads in it.
// Below the table a slot can be added for the open type (a name, a kind and a
// free number), and an added slot can be taken out again.
//
// Stage 4e.7: under it the velocity each dynamic mark stands for, which
// "Dynamics to velocities" and "Dynamics to the level curve" use.

#pragma once

#include <JuceHeader.h>
#include <functional>

#include <memory>
#include <vector>

#include "../Model/SlotPlan.h"
#include "../Model/DynamicsApply.h"

class SlotsPage : public juce::Component
{
public:
    SlotsPage();

    /** The table to show; when not set, or when it gives false, the standard table is shown and nothing can be added. */
    std::function<bool (maket::slots::Plan&)> projectPlan;
    std::function<juce::Result (int number, const juce::String& name, const juce::String& kind)> addSlot;
    std::function<juce::Result (int number)> removeSlot;

    /** Stage 4e.7: the project's velocities of the dynamic marks; when not set, or false, the standard ones are shown and cannot be changed. */
    std::function<bool (maket::dynamics::Levels&)> projectLevels;
    std::function<juce::Result (const juce::String& mark, int velocity)> setLevel;
    std::function<juce::Result()> resetLevels;

    /** Reads the table again (the page was shown, a project was opened or closed). */
    void refresh();

    int getHeightFor (int width) const;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    int tableBottom() const;
    juce::Rectangle<int> removeBounds (int row) const;
    int levelsTop() const;
    void takeLevel (int index);

    maket::slots::Plan plan;
    bool inProject = false;
    juce::String notice;
    bool noticeIsProblem = false;

    juce::Label nameLabel, kindLabel, numberLabel;
    juce::TextEditor nameField;
    juce::ComboBox kindBox, numberBox;
    juce::TextButton addButton;

    maket::dynamics::Levels levels;
    std::vector<std::unique_ptr<juce::TextEditor>> levelFields;     // one for each name of Levels::names()
    juce::TextButton standardButton;
    juce::String levelsNotice;
    bool levelsNoticeIsProblem = false;
};
