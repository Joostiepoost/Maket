// UtilitiesPage.cpp

#include "UtilitiesPage.h"
#include "Theme.h"

#include <iterator>

namespace
{
    // The pages of the Utilities tab (proposal, section 14). `step` is empty
    // for a page that exists. The OSC test page is a test bench for step 1.
    struct PageEntry { const char* name; const char* step; };

    const PageEntry pageList[] =
    {
        { "Instruments",  ""        },
        { "Plugins",      "on Instruments" },      // (since stage 8a a plugin is chosen there, per instrument)
        { "Orchestra",    "step 16" },              // (the numbers of Joost's order of 15 Dec 2026)
        { "Capture",      "step 15" },
        { "Quantize",     "step 11" },
        { "Preferences",  ""        },
        { "Keys and mouse", ""      },
        { "Slots",        ""        },
        { "OSC test",     ""        },
        { "Timing test",  ""        },
        { "conTimbre test", ""      },
        { "ePlayer study", ""       }
    };

    constexpr int instrumentsIndex = 0;     // stage 7a
    constexpr int preferencesIndex = 5;
    constexpr int keysIndex = 6;
    constexpr int slotsIndex = 7;           // stage 4e.1
    constexpr int oscTestIndex = 8;
    constexpr int timingTestIndex = 9;
    constexpr int conTimbreTestIndex = 10;
    constexpr int playerStudyIndex = 11;
    constexpr int entryHeight = 30;
    constexpr int listTop = 14;

    bool exists (int index)     { return juce::String (pageList[index].step).isEmpty(); }
}

UtilitiesPage::UtilitiesPage (maket::Settings& settings, maket::Bindings& bindings, maket::OscScheduler& scheduler)
    : currentPage (preferencesIndex), preferences (settings), keysPage (bindings), oscTest (settings, scheduler), timingTest (settings, scheduler),
      conTimbreTest (settings, scheduler),
      playerStudy (settings, scheduler)
{
    setOpaque (true);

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
    if (index == currentPage || ! exists (index)) return;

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

    const int index = (e.y - listTop) / entryHeight;
    if (index >= 0 && index < (int) std::size (pageList)) showPage (index);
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
        const auto& entry = pageList[i];
        const juce::Rectangle<int> r (0, y, listWidth - 1, entryHeight);
        const bool there = exists (i);

        if (i == currentPage)       // the page in front
        {
            g.setColour (Theme::panel2);
            g.fillRect (r);
            g.setColour (Theme::accent);
            g.fillRect (r.withWidth (3));
        }

        g.setColour (there ? Theme::text : Theme::textMuted.withAlpha (0.6f));
        g.setFont (Theme::font (14.0f, i == currentPage));
        g.drawText (entry.name, r.withTrimmedLeft (16), juce::Justification::centredLeft, true);

        if (! there)
        {
            g.setFont (Theme::font (11.5f));
            g.drawText (entry.step, r.withTrimmedRight (12), juce::Justification::centredRight, true);
        }

        y += entryHeight;
    }
}
