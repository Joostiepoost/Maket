// ChordField.h — stage 4e.6: the field under (or over) the staff in which
// the dynamics, the lyrics or the annotation of a chord are typed, as in
// bach.roll. It is a text field that shows every key to its owner first, so
// that Tab can go on to the next chord instead of moving the keyboard focus.

#pragma once

#include <JuceHeader.h>
#include <functional>

class ChordField : public juce::TextEditor
{
public:
    ChordField()
    {
        setMultiLine (false);
        setTabKeyUsedAsCharacter (false);
        setSelectAllWhenFocused (false);
    }

    /** Every key, before the field uses it; true when the owner took it. */
    std::function<bool (const juce::KeyPress&)> onKey;

    bool keyPressed (const juce::KeyPress& key) override
    {
        if (onKey && onKey (key)) return true;
        return juce::TextEditor::keyPressed (key);
    }
};
