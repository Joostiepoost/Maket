// EditionPanel.h — stage 9a: the panel beside the roll that lists the
// Edition commands (Model/Edition), with the settings of the chosen one and
// the button that applies it to what is selected. Stage 9b: a seed with a
// button for a new one, another slot to go to, and what Curve B holds.
// Stage 9c: commands on notes (no slot is asked), up to five settings, and a
// list of sounds typed as words, with a button that fills in all the sounds
// the voice offers.
// Stage 9d.1: fields for a percentage, and for amounts of ms, cents and Hz
// that may be negative; and, for a command that uses chance, a second button
// that takes a new seed and applies at once.
//
// The panel knows nothing of the roll. The page that owns it tells it what
// is selected (State) and is told when Apply is pressed; the command's
// settings are read from and kept in the Edition memory, so that the menu
// and the keys use the same ones.

#pragma once

#include <JuceHeader.h>
#include <functional>
#include <vector>

#include "../Model/Edition.h"

class EditionPanel : public juce::Component
{
public:
    EditionPanel();

    static constexpr int width = 256;

    /** A curve slot the selected notes can hold. */
    struct SlotChoice
    {
        int number = 0;
        juce::String label;
        int holding = 0;                // how many of the selected notes hold a curve there
        maket::slots::Unit unit;        // what its heights are shown in
    };

    /** What the page tells the panel about the roll and the selection. */
    struct State
    {
        bool hasRoll = false;
        int notes = 0;                      // notes selected
        std::vector<SlotChoice> slots;      // the curve slots of their voices
        int slot = 0;                       // the one the command would act on
        bool canMakeSnippet = false;        // the roll is a snippet of a project
        juce::String applyKey;              // the key of "again", as shown
        juce::String newSeedKey;            // stage 9d.1: the key of "again with a new seed", as shown
        // Stage 9c: the sounds the voice of the selected notes offers for slot 1 (of the first voice, when several).
        juce::StringArray sounds;
        juce::String soundsOf;              // that voice's name
    };
    void setState (const State&);

    /** The command in the list that is chosen (the one used last, at first). */
    juce::String chosenCommand() const              { return chosen; }
    void choose (const juce::String& commandId);
    /** What is typed in a field but not yet entered is taken over (before a command is applied). */
    void takeTyped();
    /** A line under the button: what the last command did. */
    void setResult (const juce::String& text, bool isProblem);

    std::function<void()> onApply;
    /** Stage 9d.1: the button "Apply with new seed" was pressed (the page takes the new seed, then applies). */
    std::function<void()> onApplyNewSeed;
    std::function<void (int slot)> onSlotChosen;
    /** A setting or the chosen command changed (the menu names them). */
    std::function<void()> onChanged;
    /** The keys go back to the roll. */
    std::function<void()> onDone;
    std::function<void()> onClose;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class List : public juce::Component
    {
    public:
        explicit List (EditionPanel& p) : owner (p) {}
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        struct Row { bool heading = false; juce::String text, id; };
        std::vector<Row> rows;
        static constexpr int rowHeight = 22;
        int rowAt (int y) const         { return y / rowHeight; }
        EditionPanel& owner;
    };

    void fillList();
    void showSettings();
    void takeField (int index);
    const SlotChoice* slotChoice() const;
    /** Stage 9c: the chosen command changes notes themselves and asks for no slot. */
    bool onNotes() const;

    juce::String chosen;
    State state;
    juce::String result;
    bool resultIsProblem = false;

    List list { *this };
    juce::Viewport listView;
    juce::TextButton closeButton { "x" }, applyButton { "Apply" }, newSeedButton { "Apply with new seed" };
    juce::ComboBox slotBox;
    juce::ToggleButton asNewButton { "As a new snippet" };
    static constexpr int maxSettings = 5;
    juce::TextEditor fields[maxSettings];
    juce::ComboBox choices[maxSettings];
    juce::TextButton seedButtons[maxSettings];          // "New", beside a seed; "List all", above a list of sounds
    juce::String fieldLabels[maxSettings], fieldSuffixes[maxSettings];
    int numSettings = 0;
    juce::Rectangle<int> headerArea, aboutArea, slotLabelArea, settingAreas[maxSettings], curveBArea, actsOnArea, resultArea;
    bool filling = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EditionPanel)
};
