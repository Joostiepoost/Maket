// Stage 15f: the field the lists of snippets are searched with (the Library's list and the list beside the build surface).
#pragma once

#include <JuceHeader.h>
#include "Theme.h"

/** One line to type in. What is typed is told at once (`onTyped`); Escape empties it, and with nothing in it
    (or with Return) gives the keys back to what was at work before (`onDone`). */
class SearchField : public juce::TextEditor
{
public:
    SearchField()
    {
        setMultiLine (false);
        setSelectAllWhenFocused (true);
        setFont (Theme::font (12.5f));
        setIndents (6, 4);
        setColour (juce::TextEditor::backgroundColourId, Theme::background);
        setColour (juce::TextEditor::outlineColourId, Theme::line);
        setColour (juce::TextEditor::focusedOutlineColourId, Theme::accent);
        setColour (juce::TextEditor::textColourId, Theme::text);
        setTextToShowWhenEmpty ("Search by name", Theme::textMuted);
        onTextChange = [this] { if (onTyped) onTyped(); };
        onReturnKey = [this] { if (onDone) onDone(); };
        onEscapeKey = [this]
        {
            if (getText().isNotEmpty()) { setText ({}, true); return; }
            if (onDone) onDone();
        };
    }

    /** What is typed, without the spaces around it. */
    juce::String typed() const      { return getText().trim(); }

    std::function<void()> onTyped, onDone;
};
