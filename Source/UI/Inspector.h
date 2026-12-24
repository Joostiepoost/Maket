// Inspector.h — the panel on the right of the main window.
//
// One inspector serves all four tabs and shows what belongs to the tab in
// front. While nothing is selected it says what it will show in that tab.
// The first thing that can be selected is a setting on the preferences page.
//
// Stage 4a: what is selected in a roll is shown as fields, some of which can
// be typed in (a click, or Tab while the inspector has the keys). ⌘I gives
// the inspector the keys; the keys it does not use itself (the arrows,
// Return, Esc) are offered to whoever filled it, so that they can go from
// element to element as in bach's inspector.
//
// Stage 14b: when the fields are more than the panel is high, the wheel
// moves them (a thin bar on the right says where one is), and a field that
// is opened for typing comes into sight.

#pragma once

#include <JuceHeader.h>
#include <functional>
#include <vector>

class Inspector : public juce::Component
{
public:
    Inspector();

    static constexpr int width = 280;

    /** The tab in front (one of Tabs::Index). Changing tab clears the detail. */
    void setTab (int tabIndex);

    /** Shows what is selected: a heading (what kind of thing), its name, and
        lines of label and value. */
    void showDetail (const juce::String& kind, const juce::String& name,
                     const juce::StringPairArray& labelledLines);

    /** Back to "nothing is selected". */
    void clearDetail();

    // --- Stage 4a: fields, typed values, the keys ---

    struct Field
    {
        juce::String label, value;
        /** Set for a value that can be typed: takes the typed text and returns what is wrong with it, or nothing. */
        std::function<juce::String (const juce::String& typed)> commit;
        /** Stage 4g.1: when given, the value is chosen from this list instead of typed; `commit` gets the chosen word. */
        juce::StringArray choices;

        Field() = default;
        Field (juce::String labelToShow, juce::String valueToShow, std::function<juce::String (const juce::String&)> onCommit = nullptr, juce::StringArray list = {})
            : label (std::move (labelToShow)), value (std::move (valueToShow)), commit (std::move (onCommit)), choices (std::move (list)) {}
    };
    /** Shows what is selected as fields. `owner` names who filled it (see `onKey`); `note`: a few lines under the fields. */
    void showFields (const void* owner, const juce::String& kind, const juce::String& name, std::vector<Field> fields, const juce::String& note = {});
    /** Who filled the inspector with fields last, or null. */
    const void* fieldsOwner() const         { return owner; }
    /** The owner goes away: its fields and its keys with it. */
    void release (const void* goingOwner);

    /** Gives the inspector the keyboard. */
    void takeKeys();
    bool hasKeys() const                    { return hasKeyboardFocus (true); }
    /** While the inspector has the keys and nothing is being typed: a key it does not use itself. True when used. */
    std::function<bool (const juce::KeyPress&)> onKey;
    /** Opens the next field that can be typed in (the first, when none is open). */
    void editNextField();

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    /** Stage 14b: fields that do not fit in the panel's height are reached with the wheel. */
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void focusGained (FocusChangeType) override     { repaint(); }
    void focusLost (FocusChangeType) override       { repaint(); }
    void focusOfChildComponentChanged (FocusChangeType) override    { repaint(); }

private:
    int tab = 0;
    bool hasDetail = false;
    juce::String detailKind, detailName;
    juce::StringPairArray detailLines;

    // Fields (stage 4a).
    bool hasFields = false;
    const void* owner = nullptr;
    std::vector<Field> fields;
    std::vector<juce::Rectangle<int>> valueBounds;
    juce::String fieldsNote, problem;
    int problemField = -1, editing = -1;
    int scrolled = 0, fieldsBottom = 0;         // stage 14b: how far the fields are moved up, and where they end when they are not
    void showField (int field);
    juce::TextEditor editor;
    // Tab in a value being typed takes it over and opens the next one. The toolkit would otherwise move the
    // keyboard to another component before the inspector hears of the key, so it is caught at the field itself.
    struct TabCatcher : public juce::KeyListener
    {
        explicit TabCatcher (Inspector& i) : owner (i) {}
        bool keyPressed (const juce::KeyPress& key, juce::Component*) override
        {
            if (key != juce::KeyPress (juce::KeyPress::tabKey)) return false;
            owner.editNextField();
            return true;
        }
        Inspector& owner;
    };
    TabCatcher tabCatcher { *this };
    void layoutFields();
    void beginEditing (int field);
    void endEditing (bool takeOver);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Inspector)
};
