// EditionPanel.cpp — see EditionPanel.h.

#include "EditionPanel.h"
#include "Theme.h"

#include <cmath>

namespace
{
    juce::String plain (double value)
    {
        if (std::abs (value - std::round (value)) < 1.0e-6) return juce::String (juce::roundToInt (value));
        auto text = juce::String (value, 3);
        while (text.endsWithChar ('0')) text = text.dropLastCharacters (1);
        if (text.endsWithChar ('.')) text = text.dropLastCharacters (1);
        return text;
    }

    juce::String notesWord (int n)      { return juce::String (n) + (n == 1 ? " note" : " notes"); }
}

EditionPanel::EditionPanel()
{
    auto& memory = maket::edition::memory();
    chosen = maket::edition::find (memory.last) != nullptr ? memory.last : juce::String (maket::edition::commands().front().id);

    fillList();
    listView.setViewedComponent (&list, false);
    listView.setScrollBarsShown (true, false);
    listView.setScrollBarThickness (8);
    addAndMakeVisible (listView);

    closeButton.setTooltip ("Hide the Edition panel");
    closeButton.setWantsKeyboardFocus (false);
    closeButton.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible (closeButton);

    applyButton.setWantsKeyboardFocus (false);
    applyButton.onClick = [this] { takeTyped(); if (onApply) onApply(); };
    addAndMakeVisible (applyButton);

    slotBox.setWantsKeyboardFocus (false);
    slotBox.setTooltip ("The slot whose curve the command changes, in every selected note that holds one there");
    slotBox.onChange = [this] { if (! filling && onSlotChosen) onSlotChosen (slotBox.getSelectedId()); };
    addAndMakeVisible (slotBox);

    asNewButton.setColour (juce::ToggleButton::textColourId, Theme::text);
    asNewButton.setColour (juce::ToggleButton::tickColourId, Theme::accent);
    asNewButton.setColour (juce::ToggleButton::tickDisabledColourId, Theme::lineStrong);
    asNewButton.setWantsKeyboardFocus (false);
    asNewButton.setToggleState (memory.asNewSnippet, juce::dontSendNotification);
    asNewButton.onClick = [this]
    {
        auto& m = maket::edition::memory();
        m.asNewSnippet = asNewButton.getToggleState();
        m.save();
    };
    addAndMakeVisible (asNewButton);

    for (int i = 0; i < maxSettings; ++i)
    {
        fields[i].setFont (Theme::font (14.0f));
        fields[i].setSelectAllWhenFocused (true);
        fields[i].onReturnKey = [this, i] { takeField (i); if (onDone) onDone(); };
        fields[i].onFocusLost = [this, i] { takeField (i); };
        fields[i].onEscapeKey = [this] { showSettings(); if (onDone) onDone(); };
        addChildComponent (fields[i]);
        choices[i].setWantsKeyboardFocus (false);
        choices[i].onChange = [this, i] { if (! filling) takeField (i); };
        addChildComponent (choices[i]);
    }
    showSettings();
}

void EditionPanel::fillList()
{
    list.rows.clear();
    juce::String group;
    for (const auto& c : maket::edition::commands())
    {
        if (group != c.group)
        {
            group = c.group;
            list.rows.push_back ({ true, group, {} });
        }
        list.rows.push_back ({ false, c.label, c.id });
    }
    list.setSize (width - 10, (int) list.rows.size() * List::rowHeight);
}

const EditionPanel::SlotChoice* EditionPanel::slotChoice() const
{
    for (const auto& s : state.slots)
        if (s.number == state.slot) return &s;
    return nullptr;
}

void EditionPanel::setState (const State& s)
{
    state = s;
    filling = true;
    slotBox.clear (juce::dontSendNotification);
    for (const auto& choice : state.slots)
        slotBox.addItem (juce::String (choice.number) + juce::String::fromUTF8 (" \xc2\xb7 ") + choice.label
                         + (state.notes > 0 ? "   (" + juce::String (choice.holding) + " of " + juce::String (state.notes) + ")" : juce::String()),
                         choice.number);
    slotBox.setSelectedId (state.slot, juce::dontSendNotification);
    slotBox.setEnabled (! state.slots.empty());
    filling = false;

    asNewButton.setEnabled (state.canMakeSnippet);
    asNewButton.setTooltip (state.canMakeSnippet ? "The snippet that is open stays as it is; the result goes into a new snippet beside it in the library"
                                                 : "A new snippet can be made in a project only: this roll was opened from a file outside any project");
    const auto* choice = slotChoice();
    applyButton.setEnabled (state.hasRoll && state.notes > 0 && choice != nullptr && choice->holding > 0);
    applyButton.setTooltip ("Applies the chosen command to the selected notes. The same from the Edition menu"
                            + (state.applyKey.isNotEmpty() ? "; again with " + state.applyKey : juce::String()));
    showSettings();
    repaint();
}

void EditionPanel::choose (const juce::String& commandId)
{
    if (maket::edition::find (commandId) == nullptr) return;
    const bool other = chosen != commandId;
    chosen = commandId;
    auto& memory = maket::edition::memory();
    if (memory.last != chosen) { memory.last = chosen; memory.save(); }
    if (other) { result = {}; }
    showSettings();
    list.repaint();
    // The chosen row is brought into view.
    for (int r = 0; r < (int) list.rows.size(); ++r)
        if (list.rows[(size_t) r].id == chosen)
        {
            const int top = r * List::rowHeight;
            if (top < listView.getViewPositionY()) listView.setViewPosition (0, top);
            else if (top + List::rowHeight > listView.getViewPositionY() + listView.getViewHeight())
                listView.setViewPosition (0, top + List::rowHeight - listView.getViewHeight());
        }
    resized();
    repaint();
    if (other && onChanged) onChanged();
}

void EditionPanel::showSettings()
{
    const auto* command = maket::edition::find (chosen);
    numSettings = command != nullptr ? juce::jmin (maxSettings, (int) command->settings.size()) : 0;
    const auto values = command != nullptr ? maket::edition::memory().valuesOf (*command) : maket::edition::Values();
    const auto* choice = slotChoice();

    filling = true;
    for (int i = 0; i < maxSettings; ++i)
    {
        const bool used = i < numSettings;
        const auto* setting = used ? &command->settings[(size_t) i] : nullptr;
        const bool isChoice = used && setting->kind == maket::edition::Setting::choice;
        fields[i].setVisible (used && ! isChoice);
        choices[i].setVisible (isChoice);
        fieldLabels[i] = used ? juce::String (setting->label) : juce::String();
        fieldSuffixes[i] = {};
        if (! used) continue;
        const double value = values.at (setting->id);
        if (isChoice)
        {
            choices[i].clear (juce::dontSendNotification);
            const auto words = juce::StringArray::fromTokens (setting->choices, "|", "");
            for (int w = 0; w < words.size(); ++w) choices[i].addItem (words[w], w + 1);
            choices[i].setSelectedId (juce::roundToInt (value) + 1, juce::dontSendNotification);
        }
        else if (setting->kind == maket::edition::Setting::height)
        {
            // A place in the slot's range, shown as the slot shows its values (a percentage when no slot is chosen).
            if (choice != nullptr)
            {
                fields[i].setText (plain (choice->unit.low + value * (choice->unit.high - choice->unit.low)), false);
                fieldSuffixes[i] = choice->unit.suffix;
            }
            else
            {
                fields[i].setText (plain (value * 100.0), false);
                fieldSuffixes[i] = "%";
            }
        }
        else fields[i].setText (juce::String (juce::roundToInt (value)), false);
    }
    filling = false;
}

void EditionPanel::takeField (int index)
{
    const auto* command = maket::edition::find (chosen);
    if (filling || command == nullptr || index < 0 || index >= numSettings) return;
    const auto& setting = command->settings[(size_t) index];
    auto& memory = maket::edition::memory();
    auto values = memory.valuesOf (*command);
    const double before = values.at (setting.id);
    double value = before;

    if (setting.kind == maket::edition::Setting::choice)
        value = (double) juce::jmax (0, choices[index].getSelectedId() - 1);
    else
    {
        const auto typed = fields[index].getText().trim().replaceCharacter (',', '.');
        const bool isNumber = typed.isNotEmpty() && typed.containsOnly ("0123456789.-+") && typed.containsAnyOf ("0123456789");
        if (isNumber && setting.kind == maket::edition::Setting::steps) value = (double) typed.getIntValue();
        else if (isNumber)
        {
            const auto* choice = slotChoice();
            const double low = choice != nullptr ? choice->unit.low : 0.0, high = choice != nullptr ? choice->unit.high : 100.0;
            if (std::abs (high - low) > 1.0e-12) value = (typed.getDoubleValue() - low) / (high - low);
        }
    }

    values[setting.id] = value;
    memory.setValues (*command, values);
    const bool changed = std::abs (memory.valuesOf (*command).at (setting.id) - before) > 1.0e-9;
    if (changed) memory.save();
    showSettings();         // the field shows the value as it was taken (a number outside the range lands on its edge)
    if (changed && onChanged) onChanged();
}

void EditionPanel::takeTyped()
{
    for (int i = 0; i < numSettings; ++i)
        if (fields[i].isVisible() && fields[i].hasKeyboardFocus (false)) takeField (i);
}

void EditionPanel::setResult (const juce::String& text, bool isProblem)
{
    result = text;
    resultIsProblem = isProblem;
    repaint();
}

void EditionPanel::resized()
{
    auto area = getLocalBounds().withTrimmedLeft (1);
    headerArea = area.removeFromTop (30);
    closeButton.setBounds (headerArea.withTrimmedLeft (headerArea.getWidth() - 28).reduced (4, 5));

    // Everything under the list has a fixed height; the list takes what is left, and scrolls when that is not enough.
    const int under = 92 + 30 + numSettings * 30 + 30 + 40 + 44 + 64;
    const int listHeight = juce::jlimit (juce::jmin (66, area.getHeight()), juce::jmax (66, (int) list.rows.size() * List::rowHeight + 4), juce::jmax (66, area.getHeight() - under));
    listView.setBounds (area.removeFromTop (listHeight).reduced (4, 0));
    list.setSize (listView.getMaximumVisibleWidth(), (int) list.rows.size() * List::rowHeight);

    area = area.reduced (10, 0);
    area.removeFromTop (8);
    aboutArea = area.removeFromTop (84);
    auto row = area.removeFromTop (30).withTrimmedTop (3).withTrimmedBottom (3);
    slotLabelArea = row.removeFromLeft (58);
    slotBox.setBounds (row);
    for (int i = 0; i < maxSettings; ++i)
    {
        if (i >= numSettings) { settingAreas[i] = {}; continue; }
        row = area.removeFromTop (30).withTrimmedTop (3).withTrimmedBottom (3);
        settingAreas[i] = row;
        if (choices[i].isVisible()) { choices[i].setBounds (row); settingAreas[i] = {}; }      // a choice says itself what it is
        else                        fields[i].setBounds (row.withTrimmedLeft (86).withWidth (78));
    }
    asNewButton.setBounds (area.removeFromTop (30).withTrimmedTop (3).withTrimmedBottom (3));
    applyButton.setBounds (area.removeFromTop (40).withTrimmedTop (6).withTrimmedBottom (4));
    actsOnArea = area.removeFromTop (44);
    resultArea = area.removeFromTop (juce::jmin (64, area.getHeight()));
}

void EditionPanel::paint (juce::Graphics& g)
{
    g.fillAll (Theme::panel);
    g.setColour (Theme::line);
    g.fillRect (0, 0, 1, getHeight());
    g.fillRect (1, headerArea.getBottom() - 1, getWidth() - 1, 1);
    g.fillRect (1, listView.getBottom() + 3, getWidth() - 1, 1);

    g.setColour (Theme::text);
    g.setFont (Theme::font (14.0f, true));
    g.drawText ("Edition", headerArea.withTrimmedLeft (11), juce::Justification::centredLeft, true);

    const auto* command = maket::edition::find (chosen);
    if (command == nullptr) return;

    auto about = aboutArea;
    g.setFont (Theme::font (14.0f, true));
    g.drawText (command->label, about.removeFromTop (20), juce::Justification::centredLeft, true);
    g.setColour (Theme::textMuted);
    g.setFont (Theme::font (11.5f));
    g.drawText (juce::String (command->module).isNotEmpty() ? "In ScAst: " + juce::String (command->module) : juce::String ("Not a module of ScAst"),
                about.removeFromTop (15), juce::Justification::centredLeft, true);
    g.setFont (Theme::font (12.0f));
    g.drawFittedText (command->help, about.withTrimmedTop (2), juce::Justification::topLeft, 3, 0.9f);

    g.setColour (Theme::text);
    g.setFont (Theme::font (13.0f));
    g.drawText ("Slot", slotLabelArea, juce::Justification::centredLeft, true);
    for (int i = 0; i < numSettings; ++i)
    {
        if (settingAreas[i].isEmpty()) continue;
        g.setColour (Theme::text);
        g.drawText (fieldLabels[i], settingAreas[i].withWidth (84), juce::Justification::centredLeft, true);
        g.setColour (Theme::textMuted);
        g.drawText (fieldSuffixes[i], settingAreas[i].withTrimmedLeft (86 + 78 + 6), juce::Justification::centredLeft, true);
    }

    // What Apply would act on.
    juce::String actsOn;
    const auto* choice = slotChoice();
    if (! state.hasRoll)                actsOn = "Open a snippet first.";
    else if (state.notes == 0)          actsOn = "Select the notes first: a command changes the selected notes only.";
    else if (state.slots.empty())       actsOn = notesWord (state.notes) + " selected. Their voice shows no curve slot.";
    else if (choice != nullptr)
        actsOn = notesWord (state.notes) + " selected; " + (choice->holding == 0 ? juce::String ("none holds") : choice->holding == 1 ? juce::String ("1 holds") : juce::String (choice->holding) + " hold")
                 + " a curve in slot " + juce::String (choice->number) + ".";
    g.setColour (Theme::textMuted);
    g.setFont (Theme::font (12.0f));
    g.drawFittedText (actsOn, actsOnArea, juce::Justification::topLeft, 3, 0.9f);

    if (result.isNotEmpty())
    {
        g.setColour (resultIsProblem ? Theme::warning : Theme::text);
        g.drawFittedText (result, resultArea, juce::Justification::topLeft, 4, 0.9f);
    }
}

// --- The list ---------------------------------------------------------------------------

void EditionPanel::List::paint (juce::Graphics& g)
{
    for (int r = 0; r < (int) rows.size(); ++r)
    {
        const auto& row = rows[(size_t) r];
        const juce::Rectangle<int> bounds (0, r * rowHeight, getWidth(), rowHeight);
        if (row.heading)
        {
            g.setColour (Theme::textMuted);
            g.setFont (Theme::font (11.5f, true));
            g.drawText (row.text.toUpperCase(), bounds.withTrimmedLeft (7).withTrimmedTop (4), juce::Justification::centredLeft, true);
            continue;
        }
        const bool isChosen = row.id == owner.chosen;
        if (isChosen)
        {
            g.setColour (Theme::accent.withAlpha (0.22f));
            g.fillRoundedRectangle (bounds.reduced (2, 1).toFloat(), 3.0f);
        }
        g.setColour (isChosen ? Theme::text : Theme::text.withAlpha (0.85f));
        g.setFont (Theme::font (13.0f, isChosen));
        g.drawText (row.text, bounds.withTrimmedLeft (14), juce::Justification::centredLeft, true);
    }
}

void EditionPanel::List::mouseDown (const juce::MouseEvent& e)
{
    const int r = rowAt (e.y);
    if (r < 0 || r >= (int) rows.size() || rows[(size_t) r].heading) return;
    owner.choose (rows[(size_t) r].id);
}

void EditionPanel::List::mouseDoubleClick (const juce::MouseEvent& e)
{
    // A double click on a command applies it, as Apply does.
    const int r = rowAt (e.y);
    if (r < 0 || r >= (int) rows.size() || rows[(size_t) r].heading) return;
    if (owner.applyButton.isEnabled() && owner.onApply) owner.onApply();
}
