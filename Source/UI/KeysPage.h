// KeysPage.h — the page "Keys and mouse" of the Utilities tab (stage 4a).
//
// One row for every key command and every mouse gesture of the table in
// Model/Bindings, under the table's headings. A row shows what the command
// does and the key it has now.
//
//   A key command: click its key, then press the new key. A click on the key
//   again while it waits leaves the command without a key; a click anywhere
//   else leaves everything as it was.
//
//   A mouse gesture: hold the added keys you want (⌘, ⌥, ⌃, ⇧) and click its
//   keys. What the gesture is made on stays as it is.
//
// A key that another command has, which could be meant at the same moment,
// is refused, and the row says which command has it. A change is written to
// the keys file at once, and the menus and tooltips follow.

#pragma once

#include <JuceHeader.h>
#include <functional>
#include <vector>

#include "../Model/Bindings.h"

class KeysPage : public juce::Component
{
public:
    explicit KeysPage (maket::Bindings&);

    /** Called after every change (it is written to the file already). */
    std::function<void()> onChanged;
    /** A row was clicked: for the inspector, which has room for the whole of its help. */
    std::function<void (const maket::BindingInfo&)> onRowSelected;

    /** A message at the top of the page (a problem met when the keys file was read); empty for none. */
    void setNotice (const juce::String& text);

    /** The height the page needs at a given width. */
    int getHeightFor (int width) const;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void focusLost (FocusChangeType) override;

private:
    struct Row
    {
        const maket::BindingInfo* info = nullptr;
        bool firstOfGroup = false;
        juce::Rectangle<int> bounds, box;
        std::unique_ptr<juce::TextButton> toDefault;
    };

    void layout();
    void changed (int row, const juce::Result&);
    void stopWaiting();

    maket::Bindings& bindings;
    std::vector<Row> rows;
    juce::TextButton allToDefault, showFileButton;
    juce::TextButton copyLogButton;     // stage 4c.2: the key log to the clipboard
    juce::String notice, problem;
    int waiting = -1;           // the row whose key is waited for
    int problemRow = -1;
    juce::Rectangle<int> noticeArea, fileArea;
    int neededHeight = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KeysPage)
};
