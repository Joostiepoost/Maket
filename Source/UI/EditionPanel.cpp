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
    newSeedButton.setWantsKeyboardFocus (false);
    newSeedButton.onClick = [this] { takeTyped(); if (onApplyNewSeed) onApplyNewSeed(); };
    addChildComponent (newSeedButton);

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
        seedButtons[i].setWantsKeyboardFocus (false);
        seedButtons[i].onClick = [this, i]
        {
            const auto* command = maket::edition::find (chosen);
            const bool isText = command != nullptr && i < (int) command->settings.size() && command->settings[(size_t) i].kind == maket::edition::Setting::text;
            // Beside a seed: another throw of the dice. Above a list of sounds: all that the voice offers, to take names out of.
            fields[i].setText (isText ? state.sounds.joinIntoString (", ") : juce::String (juce::Random::getSystemRandom().nextInt (999999) + 1), false);
            takeField (i);
        };
        addChildComponent (seedButtons[i]);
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

namespace
{
    /** A setting that is typed as words takes two lines in the panel: its label, and the field over the whole width. */
    bool isWords (maket::edition::Setting::Kind kind)
    {
        return kind == maket::edition::Setting::text || kind == maket::edition::Setting::formula;
    }
}

bool EditionPanel::onNotes() const
{
    const auto* command = maket::edition::find (chosen);
    return command != nullptr && command->acts == maket::edition::Command::onNotes;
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
    slotBox.setVisible (! onNotes());
    filling = false;

    const auto* chosenNow = maket::edition::find (chosen);
    asNewButton.setEnabled (state.canMakeSnippet && ! (chosenNow != nullptr && chosenNow->needs == maket::edition::Command::readsOnly));
    asNewButton.setTooltip (state.canMakeSnippet ? "The snippet that is open stays as it is; the result goes into a new snippet beside it in the library"
                                                 : "A new snippet can be made in a project only: this roll was opened from a file outside any project");
    const auto* choice = slotChoice();
    // (Stage 9e: a command that draws the curve itself needs a slot, but no curve in it yet.)
    const bool draws = chosenNow != nullptr && chosenNow->acts == maket::edition::Command::drawsCurve;
    applyButton.setEnabled (state.hasRoll && state.notes > 0 && (onNotes() || (choice != nullptr && (draws || choice->holding > 0))));
    applyButton.setTooltip ("Applies the chosen command to the selected notes. The same from the Edition menu"
                            + (state.applyKey.isNotEmpty() ? "; again with " + state.applyKey : juce::String()));
    // Stage 9d.1: for a command that uses chance, a second button: a new seed, and applied at once.
    newSeedButton.setVisible (chosenNow != nullptr && maket::edition::usesChance (*chosenNow));
    newSeedButton.setEnabled (applyButton.isEnabled());
    newSeedButton.setTooltip ("Takes a new seed and applies the command with it: another throw of the dice each time. The seed shown is the one of the result, so it can be had again"
                              + (state.newSeedKey.isNotEmpty() ? ". The same with " + state.newSeedKey : juce::String()));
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
    setState (state);           // (its settings, and what the tick and the button can do for this command)
    list.repaint();
    resized();                  // (the list may get another height: a command with more settings leaves it less)
    // The chosen row is brought into view.
    for (int r = 0; r < (int) list.rows.size(); ++r)
        if (list.rows[(size_t) r].id == chosen)
        {
            const int top = r * List::rowHeight;
            if (top < listView.getViewPositionY()) listView.setViewPosition (0, top);
            else if (top + List::rowHeight > listView.getViewPositionY() + listView.getViewHeight())
                listView.setViewPosition (0, top + List::rowHeight - listView.getViewHeight());
        }
    repaint();
    if (other && onChanged) onChanged();
}

void EditionPanel::showSettings()
{
    using Kind = maket::edition::Setting;
    const auto* command = maket::edition::find (chosen);
    numSettings = command != nullptr ? juce::jmin (maxSettings, (int) command->settings.size()) : 0;
    const auto values = command != nullptr ? maket::edition::memory().valuesOf (*command) : maket::edition::Values();
    const auto texts = command != nullptr ? maket::edition::memory().textsOf (*command) : maket::edition::Texts();
    const auto* choice = slotChoice();

    filling = true;
    for (int i = 0; i < maxSettings; ++i)
    {
        const bool used = i < numSettings;
        const auto* setting = used ? &command->settings[(size_t) i] : nullptr;
        const bool isBox = used && (setting->kind == Kind::choice || setting->kind == Kind::slot);
        fields[i].setVisible (used && ! isBox);
        choices[i].setVisible (isBox);
        seedButtons[i].setVisible (used && (setting->kind == Kind::seed || setting->kind == Kind::text));
        if (used && setting->kind == Kind::text)
        {
            seedButtons[i].setButtonText ("List all");
            seedButtons[i].setEnabled (! state.sounds.isEmpty());
            seedButtons[i].setTooltip (state.sounds.isEmpty() ? juce::String ("Select notes of a voice that offers sounds for slot 1")
                                                              : "Fills in the " + juce::String (state.sounds.size()) + (state.sounds.size() == 1 ? " sound" : " sounds") + " that \"" + state.soundsOf
                                                                    + "\" offers, to take out those that are not wanted");
            fields[i].setTooltip ("Names with commas between them: clbat, pizz, pizz cl. A name typed twice comes twice as often. Left empty: all the sounds the voice offers");
        }
        else if (used && setting->kind == Kind::formula)
        {
            fields[i].setTooltip ("t runs from 0 to 1 over the note, s is the seconds since its start; pi and e. + - * / % ^ and comparisons (t > 0.5 gives 1 or 0). "
                                  "sin cos tan asin acos atan abs sqrt exp log log10 floor ceil round frac sign min max pow clamp mod step mix; "
                                  "tri saw sq (shapes with a period of 1, from 0 to 1), noise and rand (chance). An example: 0.5 + 0.5*sin(2*pi*4*t)*(1-t)");
        }
        else
        {
            seedButtons[i].setButtonText ("New");
            seedButtons[i].setEnabled (true);
            seedButtons[i].setTooltip ("Another seed: another throw of the dice. The same seed gives the same result again");
            fields[i].setTooltip ({});
        }
        fieldLabels[i] = used ? juce::String (setting->label) : juce::String();
        fieldSuffixes[i] = {};
        if (! used) continue;
        const double value = values.at (setting->id);
        switch (setting->kind)
        {
            case Kind::choice:
            {
                choices[i].clear (juce::dontSendNotification);
                const auto words = juce::StringArray::fromTokens (setting->choices, "|", "");
                for (int w = 0; w < words.size(); ++w) choices[i].addItem (words[w], w + 1);
                choices[i].setSelectedId (juce::roundToInt (value) + 1, juce::dontSendNotification);
                break;
            }
            case Kind::slot:
            {
                // The other curve slots of the selected notes' voices.
                choices[i].clear (juce::dontSendNotification);
                choices[i].setTextWhenNothingSelected ("to which slot?");
                choices[i].setTextWhenNoChoicesAvailable ("no other curve slot");
                for (const auto& other : state.slots)
                    if (other.number != state.slot)
                        choices[i].addItem ("to slot " + juce::String (other.number) + juce::String::fromUTF8 (" \xc2\xb7 ") + other.label, other.number);
                choices[i].setSelectedId (juce::roundToInt (value), juce::dontSendNotification);
                break;
            }
            case Kind::height:
                // A place in the slot's range, shown as the slot shows its values (a percentage when no slot is chosen).
                fields[i].setText (choice != nullptr ? plain (choice->unit.low + value * (choice->unit.high - choice->unit.low)) : plain (value * 100.0), false);
                fieldSuffixes[i] = choice != nullptr ? choice->unit.suffix : juce::String ("%");
                break;
            case Kind::span:
                // A distance in the slot's range, in the slot's numbers.
                fields[i].setText (choice != nullptr ? plain (value * std::abs (choice->unit.high - choice->unit.low)) : plain (value * 100.0), false);
                fieldSuffixes[i] = choice != nullptr ? choice->unit.suffix : juce::String ("%");
                break;
            case Kind::amount:
                fields[i].setText (plain (value * 100.0), false);
                fieldSuffixes[i] = "%";
                break;
            case Kind::steps:
            case Kind::count:
            case Kind::seed:
            case Kind::velocity:
                fields[i].setText (juce::String (juce::roundToInt (value)), false);
                break;
            case Kind::ms:
            case Kind::shift:
                fields[i].setText (plain (value), false);
                fieldSuffixes[i] = "ms";
                break;
            case Kind::percent:
                fields[i].setText (plain (value), false);
                fieldSuffixes[i] = "%";
                break;
            case Kind::interval:
                fields[i].setText (plain (value), false);
                fieldSuffixes[i] = "cents";
                break;
            case Kind::hertz:
                fields[i].setText (plain (value), false);
                fieldSuffixes[i] = "Hz";
                break;
            case Kind::factor:
                fields[i].setText (plain (value), false);
                fieldSuffixes[i] = "times";
                break;
            case Kind::cents:
            case Kind::pitch:
                fields[i].setText (plain (value), false);
                fieldSuffixes[i] = "cents";
                break;
            case Kind::text:
            case Kind::formula:
                fields[i].setText (texts.count (setting->id) > 0 ? texts.at (setting->id) : juce::String(), false);
                break;
            case Kind::rate:
                fields[i].setText (plain (value), false);
                fieldSuffixes[i] = "a second";
                break;
        }
    }
    filling = false;
}

void EditionPanel::takeField (int index)
{
    using Kind = maket::edition::Setting;
    const auto* command = maket::edition::find (chosen);
    if (filling || command == nullptr || index < 0 || index >= numSettings) return;
    const auto& setting = command->settings[(size_t) index];
    auto& memory = maket::edition::memory();
    if (setting.kind == Kind::text || setting.kind == Kind::formula)
    {
        // Words: kept as typed; a list of names tidied (one comma and one space between them).
        const auto typed = setting.kind == Kind::formula ? fields[index].getText().trim()
                                                         : maket::edition::namesIn (fields[index].getText()).joinIntoString (", ");
        const auto texts = memory.textsOf (*command);
        const bool other = ! (texts.count (setting.id) > 0 && texts.at (setting.id) == typed);
        if (other) { memory.setText (*command, setting.id, typed); memory.save(); }
        showSettings();
        if (other && onChanged) onChanged();
        return;
    }
    auto values = memory.valuesOf (*command);
    const double before = values.at (setting.id);
    double value = before;

    if (setting.kind == Kind::choice)
        value = (double) juce::jmax (0, choices[index].getSelectedId() - 1);
    else if (setting.kind == Kind::slot)
        value = (double) choices[index].getSelectedId();
    else
    {
        const auto typed = fields[index].getText().trim().replaceCharacter (',', '.');
        const bool isNumber = typed.isNotEmpty() && typed.containsOnly ("0123456789.-+") && typed.containsAnyOf ("0123456789");
        const auto* choice = slotChoice();
        if (! isNumber) {}
        else if (setting.kind == Kind::steps || setting.kind == Kind::count || setting.kind == Kind::seed || setting.kind == Kind::velocity) value = (double) typed.getIntValue();
        else if (setting.kind == Kind::ms || setting.kind == Kind::cents) value = std::abs (typed.getDoubleValue());
        else if (setting.kind == Kind::pitch || setting.kind == Kind::percent || setting.kind == Kind::shift || setting.kind == Kind::interval || setting.kind == Kind::hertz
                 || setting.kind == Kind::factor || setting.kind == Kind::rate)
            value = typed.getDoubleValue();
        else if (setting.kind == Kind::amount) value = typed.getDoubleValue() / 100.0;
        else if (setting.kind == Kind::span)
        {
            const double whole = choice != nullptr ? std::abs (choice->unit.high - choice->unit.low) : 100.0;
            if (whole > 1.0e-12) value = std::abs (typed.getDoubleValue()) / whole;
        }
        else
        {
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
    const auto* command = maket::edition::find (chosen);
    const bool showsCurveB = command != nullptr && command->needs != maket::edition::Command::nothing;

    auto area = getLocalBounds().withTrimmedLeft (1);
    headerArea = area.removeFromTop (30);
    closeButton.setBounds (headerArea.withTrimmedLeft (headerArea.getWidth() - 28).reduced (4, 5));

    // Everything under the list has a fixed height; the list takes what is left, and scrolls when that is not enough.
    const bool asksSlot = ! onNotes();
    int textRows = 0;
    for (int i = 0; i < numSettings; ++i)
        if (command != nullptr && isWords (command->settings[(size_t) i].kind)) ++textRows;
    const int under = 92 + (asksSlot ? 30 : 0) + (numSettings + textRows) * 30 + (showsCurveB ? 36 : 0) + 30 + 40 + 44 + 64;
    const int listHeight = juce::jlimit (juce::jmin (66, area.getHeight()), juce::jmax (66, (int) list.rows.size() * List::rowHeight + 4), juce::jmax (66, area.getHeight() - under));
    listView.setBounds (area.removeFromTop (listHeight).reduced (4, 0));
    list.setSize (listView.getMaximumVisibleWidth(), (int) list.rows.size() * List::rowHeight);

    area = area.reduced (10, 0);
    area.removeFromTop (8);
    aboutArea = area.removeFromTop (84);
    juce::Rectangle<int> row;
    slotLabelArea = {};
    if (asksSlot)
    {
        row = area.removeFromTop (30).withTrimmedTop (3).withTrimmedBottom (3);
        slotLabelArea = row.removeFromLeft (58);
        slotBox.setBounds (row);
    }
    for (int i = 0; i < maxSettings; ++i)
    {
        if (i >= numSettings) { settingAreas[i] = {}; continue; }
        row = area.removeFromTop (30).withTrimmedTop (3).withTrimmedBottom (3);
        settingAreas[i] = row;
        if (choices[i].isVisible()) { choices[i].setBounds (row); settingAreas[i] = {}; }      // a choice says itself what it is
        else if (isWords (command->settings[(size_t) i].kind))
        {
            // Words: the label with its button on one line, the field over the whole width under it.
            seedButtons[i].setBounds (row.withTrimmedLeft (row.getWidth() - 64));
            settingAreas[i] = row.withTrimmedRight (70);
            fields[i].setBounds (area.removeFromTop (30).withTrimmedTop (1).withTrimmedBottom (5));
        }
        else
        {
            fields[i].setBounds (row.withTrimmedLeft (86).withWidth (78));
            if (seedButtons[i].isVisible()) seedButtons[i].setBounds (row.withTrimmedLeft (86 + 78 + 6).withWidth (52));
        }
    }
    curveBArea = showsCurveB ? area.removeFromTop (36) : juce::Rectangle<int>();
    asNewButton.setBounds (area.removeFromTop (30).withTrimmedTop (3).withTrimmedBottom (3));
    auto applyRow = area.removeFromTop (40).withTrimmedTop (6).withTrimmedBottom (4);
    if (newSeedButton.isVisible())
    {
        // Two ways to apply, side by side: as it is set, or with a new seed.
        newSeedButton.setBounds (applyRow.removeFromRight (applyRow.getWidth() * 58 / 100));
        applyRow.removeFromRight (6);
    }
    applyButton.setBounds (applyRow);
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
    g.setFont (Theme::font (12.0f));
    g.drawFittedText (command->help, about.withTrimmedTop (2), juce::Justification::topLeft, 4, 0.9f);

    g.setColour (Theme::text);
    g.setFont (Theme::font (13.0f));
    if (! slotLabelArea.isEmpty()) g.drawText ("Slot", slotLabelArea, juce::Justification::centredLeft, true);
    for (int i = 0; i < numSettings; ++i)
    {
        if (settingAreas[i].isEmpty()) continue;
        g.setColour (Theme::text);
        if (isWords (command->settings[(size_t) i].kind))
        {
            g.drawText (fieldLabels[i], settingAreas[i], juce::Justification::centredLeft, true);
            continue;
        }
        g.drawText (fieldLabels[i], settingAreas[i].withWidth (84), juce::Justification::centredLeft, true);
        g.setColour (Theme::textMuted);
        g.drawText (fieldSuffixes[i], settingAreas[i].withTrimmedLeft (86 + 78 + 6), juce::Justification::centredLeft, true);
    }

    if (! curveBArea.isEmpty())
    {
        // What Curve B holds.
        const auto& memory = maket::edition::memory();
        const auto points = (int) memory.curveB.size();
        g.setColour (points > 0 ? Theme::text : Theme::textMuted);
        g.setFont (Theme::font (12.0f));
        g.drawFittedText (points > 0 ? "Curve B: " + juce::String (points) + (points == 1 ? " point" : " points") + (memory.curveBFrom.isNotEmpty() ? ", from " + memory.curveBFrom : juce::String())
                                     : juce::String ("Curve B: none kept yet. Select a note and apply \"Keep as Curve B\"."),
                          curveBArea, juce::Justification::topLeft, 2, 0.9f);
    }

    // What Apply would act on.
    juce::String actsOn;
    const auto* choice = slotChoice();
    if (! state.hasRoll)                actsOn = "Open a snippet first.";
    else if (state.notes == 0)          actsOn = "Select the notes first: a command changes the selected notes only.";
    else if (onNotes())                 actsOn = notesWord (state.notes) + " selected.";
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
