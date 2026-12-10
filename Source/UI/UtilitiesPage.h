// UtilitiesPage.h — the Utilities tab.
//
// A list on the left chooses the page; the page fills the rest. At stage 0c
// there is one page, Preferences. The pages still to come are listed in
// grey with the step that brings them.

#pragma once

#include <JuceHeader.h>
#include <functional>

#include "PreferencesPage.h"
#include "KeysPage.h"
#include "SlotsPage.h"
#include "InstrumentsPage.h"
#include "OscTestPage.h"
#include "TimingTestPage.h"
#include "ConTimbreTestPage.h"
#include "PlayerStudyPage.h"
#include "../Model/Settings.h"

class UtilitiesPage : public juce::Component
{
public:
    UtilitiesPage (maket::Settings&, maket::Bindings&, maket::OscScheduler&);

    /** Stage 4a: a key or a mouse gesture was changed on the page "Keys and mouse". */
    std::function<void()> onKeysChanged;
    /** A row of that page was clicked. */
    std::function<void (const maket::BindingInfo&)> onKeySelected;
    /** A problem met when the keys file was read; shown on that page. */
    void setKeysNotice (const juce::String& text)        { keysPage.setNotice (text); }

    /** Stage 4e.1: the page "Slots" (the main window gives it the project's table). */
    SlotsPage& slots()                                   { return slotsPage; }
    /** Stage 7a: the page "Instruments" (the main window gives it the project). */
    InstrumentsPage& instruments()                       { return instrumentsPage; }
    void showInstruments();
    /** The project was opened, closed or changed: the pages "Slots" and "Instruments" read it again. */
    void projectChanged()                                { slotsPage.refresh(); instrumentsPage.refresh(); }

    /** Called when a setting's field gets the keyboard. */
    std::function<void (const maket::SettingInfo&)> onSettingSelected;

    /** A problem met when the settings file was read; shown on the preferences page. */
    void setSettingsNotice (const juce::String& text)    { preferences.setNotice (text); }

    /** Hides or shows the list of pages on the left. */
    /** How wide the list is (stage 3a: it can be dragged; the main window keeps the width). */
    void setListWidth (int width);
    int getListWidth() const            { return listWidth; }
    void setListVisible (bool shouldShow);

    /** See PreferencesPage::commitPendingEdits. */
    void commitPendingEdits()                             { preferences.commitPendingEdits(); }

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:


    void showPage (int index);

    bool listVisible = true;
    int currentPage = 0;            // an index into the list of pages
    PreferencesPage preferences;
    KeysPage keysPage;
    SlotsPage slotsPage;
    InstrumentsPage instrumentsPage;
    OscTestPage oscTest;
    TimingTestPage timingTest;
    ConTimbreTestPage conTimbreTest;
    PlayerStudyPage playerStudy;
    int listWidth = 200;
    juce::Viewport viewport;        // the page scrolls when the window is low

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UtilitiesPage)
};
