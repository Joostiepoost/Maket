// HelpWindow.h — stage 15f: the Help window and the window About Maket.
//
// Left the topics: those written for Maket (the files of the repository's
// folder Help, built into the app), then the pages Maket makes of what it
// knows of itself (keys, preferences, Edition commands, credits and
// licence), then the licence in full. Above them a field that searches all
// of it. Right the topic that is chosen.

#pragma once

#include <JuceHeader.h>
#include <functional>

#include "../Model/Bindings.h"
#include "../Model/HelpText.h"
#include "SearchField.h"

class HelpBoard : public juce::Component,
                  private juce::ListBoxModel
{
public:
    explicit HelpBoard (const maket::Bindings&);

    /** Shows a topic by its id ("getting-started", "keys", "about" ...); with none, the one shown last. The pages
        Maket makes itself are made anew each time, so that they tell the keys as they are set now. */
    void show (const juce::String& topicId = {});

    /** The titles of the written topics with their ids, for the Help menu. */
    static std::vector<std::pair<juce::String, juce::String>> writtenTopics();
    /** The credits as the repository's Help/credits.txt holds them. */
    static juce::String credits();

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    int getNumRows() override;
    void paintListBoxItem (int row, juce::Graphics&, int width, int height, bool selected) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    void selectedRowsChanged (int lastRowSelected) override;

    void rebuild();
    void showTopic (int index);

    const maket::Bindings& bindings;
    std::vector<maket::help::Topic> topics;
    std::vector<int> shown;             // the topics the list shows (all, or those a search found)
    int current = 0;
    juce::String shownText;             // the text of the topic the page shows now
    juce::ListBox list;
    SearchField search;
    juce::TextEditor page;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HelpBoard)
};

class HelpWindow : public juce::DocumentWindow
{
public:
    explicit HelpWindow (const maket::Bindings&);
    void closeButtonPressed() override      { setVisible (false); }
    HelpBoard board;

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HelpWindow)
};

/** About Maket: the name, the version and the stage, the credits, the statement on bach, the licence in a few
    words; a button opens the Help topic with the notices. */
class AboutWindow : public juce::DocumentWindow
{
public:
    AboutWindow();
    ~AboutWindow() override;
    void closeButtonPressed() override      { setVisible (false); }
    /** "Licence and notices…" was pressed. */
    std::function<void()> onNotices;

private:
    class Content;
    std::unique_ptr<Content> content;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AboutWindow)
};
