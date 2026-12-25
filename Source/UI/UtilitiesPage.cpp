// UtilitiesPage.cpp

#include "UtilitiesPage.h"
#include "Theme.h"

#include <iterator>

namespace
{
    // The pages of the Utilities tab. The last four are the test pages of the first steps of the build: they show
    // only while the preference "Show the test pages in Utilities" is on (stage 15f). (Until then the list also
    // named, in grey, pages that were planned: Plugins, Orchestra and Quantize. A plugin is chosen per instrument
    // on Instruments, Quantize is a command of the Notes menu, and the orchestra generator left the plan.)
    struct PageEntry { const char* name; bool test; };

    const PageEntry pageList[] =
    {
        { "Instruments",    false },
        { "Preferences",    false },
        { "Keys and mouse", false },
        { "Slots",          false },
        { "OSC test",       true  },
        { "Timing test",    true  },
        { "conTimbre test", true  },
        { "ePlayer study",  true  }
    };

    constexpr int instrumentsIndex = 0;     // stage 7a
    constexpr int preferencesIndex = 1;
    constexpr int keysIndex = 2;
    constexpr int slotsIndex = 3;           // stage 4e.1
    constexpr int oscTestIndex = 4;
    constexpr int timingTestIndex = 5;
    constexpr int conTimbreTestIndex = 6;
    constexpr int playerStudyIndex = 7;
    constexpr int entryHeight = 30;
    constexpr int listTop = 14;
}

bool UtilitiesPage::shows (int index) const
{
    return index >= 0 && index < (int) std::size (pageList) && (! pageList[index].test || settings.isOn ("showTestPages"));
}

void UtilitiesPage::settingsChanged()
{
    // The test pages were put away while one of them was in front: Preferences comes in its place.
    if (! shows (currentPage)) showPage (preferencesIndex);
    repaint();
}

UtilitiesPage::~UtilitiesPage()     { settings.removeListener (this); }

UtilitiesPage::UtilitiesPage (maket::Settings& s, maket::Bindings& bindings, maket::OscScheduler& scheduler)
    : settings (s), currentPage (preferencesIndex), preferences (settings), keysPage (bindings), oscTest (settings, scheduler), timingTest (settings, scheduler),
      conTimbreTest (settings, scheduler),
      playerStudy (settings, scheduler)
{
    setOpaque (true);
    settings.addListener (this);

    preferences.onSettingSelected = [this] (const maket::SettingInfo& info)
    {
        if (onSettingSelected) onSettingSelected (info);
    };

    keysPage.onChanged = [this] { if (onKeysChanged) onKeysChanged(); resized(); };
    keysPage.onRowSelected = [this] (const maket::BindingInfo& info) { if (onKeySelected) onKeySelected (info); };
    viewport.setViewedComponent (&preferences, false);
    viewport.setScrollBarsShown (true, false);
    addAndMakeVisible (viewport);
}

void UtilitiesPage::showPage (int index)
{
    if (index == currentPage || ! shows (index)) return;

    preferences.commitPendingEdits();       // a value still being typed is taken over before the page goes
    currentPage = index;

    if (index == instrumentsIndex)      { instrumentsPage.refresh(); viewport.setViewedComponent (&instrumentsPage, false); }
    else if (index == keysIndex)        viewport.setViewedComponent (&keysPage, false);
    else if (index == slotsIndex)       { slotsPage.refresh(); viewport.setViewedComponent (&slotsPage, false); }
    else if (index == oscTestIndex)     viewport.setViewedComponent (&oscTest, false);
    else if (index == timingTestIndex)  viewport.setViewedComponent (&timingTest, false);
    else if (index == conTimbreTestIndex) viewport.setViewedComponent (&conTimbreTest, false);
    else if (index == playerStudyIndex) viewport.setViewedComponent (&playerStudy, false);
    else                                viewport.setViewedComponent (&preferences, false);

    resized();
    repaint();
}

void UtilitiesPage::showInstruments()      { showPage (instrumentsIndex); }

void UtilitiesPage::mouseDown (const juce::MouseEvent& e)
{
    if (! listVisible || e.x >= listWidth || e.y < listTop) return;

    // (The rows are the pages that show, in their order.)
    int row = (e.y - listTop) / entryHeight;
    for (int i = 0; i < (int) std::size (pageList); ++i)
        if (shows (i) && row-- == 0) { showPage (i); return; }
}

void UtilitiesPage::setListWidth (int width)
{
    if (width == listWidth) return;
    listWidth = width;
    resized();
    repaint();
}

void UtilitiesPage::setListVisible (bool shouldShow)
{
    if (shouldShow == listVisible) return;
    listVisible = shouldShow;
    resized();
    repaint();
}

void UtilitiesPage::resized()
{
    viewport.setBounds (getLocalBounds().withTrimmedLeft (listVisible ? listWidth : 0));

    // The page takes the viewport's width and its own height; a scroll bar
    // appears when that is more than the window has.
    const int width = viewport.getMaximumVisibleWidth();
    const int height = viewport.getMaximumVisibleHeight();
    if (currentPage == instrumentsIndex)
        instrumentsPage.setSize (width, juce::jmax (height, instrumentsPage.getHeightFor (width)));
    else if (currentPage == keysIndex)
        keysPage.setSize (width, juce::jmax (height, keysPage.getHeightFor (width)));
    else if (currentPage == slotsIndex)
        slotsPage.setSize (width, juce::jmax (height, slotsPage.getHeightFor (width)));
    else if (currentPage == oscTestIndex)
        oscTest.setSize (width, juce::jmax (height, oscTest.getHeightFor (width)));
    else if (currentPage == timingTestIndex)
        timingTest.setSize (width, juce::jmax (height, timingTest.getHeightFor (width)));
    else if (currentPage == conTimbreTestIndex)
        conTimbreTest.setSize (width, juce::jmax (height, conTimbreTest.getHeightFor (width)));
    else if (currentPage == playerStudyIndex)
        playerStudy.setSize (width, juce::jmax (height, playerStudy.getHeightFor (width)));
    else
        preferences.setSize (width, juce::jmax (height, preferences.getHeightFor (width)));
}

void UtilitiesPage::paint (juce::Graphics& g)
{
    g.fillAll (Theme::background);
    if (! listVisible) return;

    auto list = getLocalBounds().removeFromLeft (listWidth);
    g.setColour (Theme::panel);
    g.fillRect (list);
    g.setColour (Theme::line);
    g.fillRect (list.getRight() - 1, 0, 1, getHeight());

    int y = listTop;
    for (int i = 0; i < (int) std::size (pageList); ++i)
    {
        if (! shows (i)) continue;
        const juce::Rectangle<int> r (0, y, listWidth - 1, entryHeight);
        if (i == currentPage)       // the page in front
        {
            g.setColour (Theme::panel2);
            g.fillRect (r);
            g.setColour (Theme::accent);
            g.fillRect (r.withWidth (3));
        }
        g.setColour (Theme::text);
        g.setFont (Theme::font (14.0f, i == currentPage));
        g.drawText (pageList[i].name, r.withTrimmedLeft (16), juce::Justification::centredLeft, true);
        y += entryHeight;
    }
}
