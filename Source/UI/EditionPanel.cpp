// EditionPanel.cpp — see EditionPanel.h.

#include "EditionPanel.h"
#include "Theme.h"
#include "../Model/Script.h"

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

    // Stage 9f.1: what the preset box does besides choosing a preset.
    enum PresetItem { presetSave = 1001, presetRename, presetDelete, presetExport, presetImport };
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

    presetBox.setWantsKeyboardFocus (false);
    presetBox.setTooltip ("A preset is this command's settings under a name. Choosing one fills them in; nothing is applied before Apply. "
                          "\"Save as a preset\" keeps the settings as they are now");
    presetBox.onChange = [this] { if (! filling) presetChosen(); };
    addAndMakeVisible (presetBox);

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
            // Stage 9f.1: beside the name of a script, the script window.
            if (command != nullptr && i < (int) command->settings.size() && command->settings[(size_t) i].kind == maket::edition::Setting::script)
            {
                if (onEditScript) onEditScript();
                return;
            }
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
        return kind == maket::edition::Setting::text || kind == maket::edition::Setting::formula || kind == maket::edition::Setting::words;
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
    // (Stage 9f.2: a script runs with nothing selected too: it may make new material.)
    const bool isScript = chosen == maket::edition::scriptCommand;
    applyButton.setEnabled (state.hasRoll && (isScript || (state.notes > 0 && (onNotes() || (choice != nullptr && (draws || choice->holding > 0))))));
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
    showChosenRow();
    repaint();
    if (other && onChanged) onChanged();
}

void EditionPanel::showChosenRow()
{
    // The chosen row is brought into view.
    for (int r = 0; r < (int) list.rows.size(); ++r)
        if (list.rows[(size_t) r].id == chosen)
        {
            const int top = r * List::rowHeight;
            if (top < listView.getViewPositionY()) listView.setViewPosition (0, top);
            else if (top + List::rowHeight > listView.getViewPositionY() + listView.getViewHeight())
                listView.setViewPosition (0, top + List::rowHeight - listView.getViewHeight());
        }
}

void EditionPanel::showSettings()
{
    using Kind = maket::edition::Setting;
    const auto* command = maket::edition::find (chosen);
    numSettings = command != nullptr ? juce::jmin (maxSettings, (int) command->settings.size()) : 0;
    const auto values = command != nullptr ? maket::edition::memory().valuesOf (*command) : maket::edition::Values();
    const auto texts = command != nullptr ? maket::edition::memory().textsOf (*command) : maket::edition::Texts();
    const auto* choice = slotChoice();

    // Stage 9f.2: what the chosen script asks for comes as fields of its own under the command's.
    extra.clear();
    extraScript = {};
    if (command != nullptr && juce::String (command->id) == maket::edition::scriptCommand && scriptSettings)
    {
        extraScript = texts.count ("script") > 0 ? texts.at ("script") : juce::String();
        if (extraScript.isNotEmpty()) extra = scriptSettings (extraScript);
        if ((int) extra.size() > maxSettings - numSettings) extra.resize ((size_t) (maxSettings - numSettings));
    }
    const bool otherExtras = numExtra != (int) extra.size();
    numExtra = (int) extra.size();

    filling = true;
    for (int i = 0; i < maxSettings; ++i)
    {
        if (i >= numSettings && i < numSettings + numExtra)
        {
            // A setting of the script: a plain field; left empty, it is at the value the script names itself.
            const auto& asked = extra[(size_t) (i - numSettings)];
            const auto typed = maket::edition::memory().extraOf (*command, extraKey (i));
            fields[i].setVisible (true);
            choices[i].setVisible (false);
            seedButtons[i].setVisible (false);
            fields[i].setTextToShowWhenEmpty (asked.standard, Theme::textMuted);
            fields[i].setTooltip ("A setting of the script \"" + extraScript + "\": " + (asked.isNumber ? juce::String ("a number") : juce::String ("words"))
                                  + ". Left empty, it is what the script names itself (" + (asked.standard.isNotEmpty() ? asked.standard : juce::String ("nothing")) + ")");
            fields[i].setText (typed.isNotEmpty() ? typed : asked.standard, false);
            fieldLabels[i] = asked.name;
            fieldSuffixes[i] = {};
            continue;
        }
        const bool used = i < numSettings;
        const auto* setting = used ? &command->settings[(size_t) i] : nullptr;
        const bool isBox = used && (setting->kind == Kind::choice || setting->kind == Kind::slot || setting->kind == Kind::script);
        fields[i].setVisible (used && ! isBox);
        choices[i].setVisible (isBox);
        seedButtons[i].setVisible (used && (setting->kind == Kind::seed || setting->kind == Kind::text || setting->kind == Kind::script));
        fields[i].setTextToShowWhenEmpty ({}, Theme::textMuted);
        if (used && setting->kind == Kind::script)
        {
            seedButtons[i].setButtonText (juce::String::fromUTF8 ("Edit\xe2\x80\xa6"));
            seedButtons[i].setEnabled (true);
            seedButtons[i].setTooltip ("Opens the script window, where scripts are written, tried and saved");
        }
        else if (used && setting->kind == Kind::words)
        {
            fields[i].setTextToShowWhenEmpty ("3:5:2:1", Theme::textMuted);
            fields[i].setTooltip ("The lengths of the pieces as they stand to each other, with colons between them: 3:5:2:1 cuts every selected note in four pieces, "
                                  "the first three elevenths of it long. Spaces serve as well as colons; a comma is a decimal comma");
        }
        else if (used && setting->kind == Kind::text)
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
            case Kind::words:
                fields[i].setText (texts.count (setting->id) > 0 ? texts.at (setting->id) : juce::String(), false);
                break;
            case Kind::script:
            {
                // The saved scripts, then the examples Maket brings; the one chosen is kept by its name.
                const auto name = texts.count (setting->id) > 0 ? texts.at (setting->id) : juce::String();
                choices[i].clear (juce::dontSendNotification);
                choices[i].setTextWhenNothingSelected (name.isNotEmpty() ? name + " (not found)" : juce::String ("which script?"));
                choices[i].setTextWhenNoChoicesAvailable ("no scripts yet");
                int next = 1, selected = 0;
                for (const auto& saved : state.scripts)
                {
                    if (saved == name) selected = next;
                    choices[i].addItem (saved, next++);
                }
                if (! state.scripts.isEmpty()) choices[i].addSeparator();
                for (const auto& example : maket::script::Shelf::examples())
                {
                    if (state.scripts.contains (example)) continue;         // (a saved script of that name comes in its place)
                    if (example == name) selected = next;
                    choices[i].addItem (example, next++);
                }
                choices[i].setSelectedId (selected, juce::dontSendNotification);
                break;
            }
            case Kind::rate:
                fields[i].setText (plain (value), false);
                fieldSuffixes[i] = "a second";
                break;
        }
    }
    filling = false;
    showPresets();
    if (otherExtras) { resized(); repaint(); }
}

juce::String EditionPanel::extraKey (int index) const
{
    const int e = index - numSettings;
    return e >= 0 && e < (int) extra.size() ? "@" + extraScript + "@" + extra[(size_t) e].name : juce::String();
}

maket::edition::Texts EditionPanel::textsForPreset (const maket::edition::Command& c) const
{
    const auto& memory = maket::edition::memory();
    auto texts = memory.textsOf (c);
    if (juce::String (c.id) == maket::edition::scriptCommand && chosen == c.id)
        for (const auto& asked : extra)
        {
            const auto typed = memory.extraOf (c, "@" + extraScript + "@" + asked.name);
            texts["@" + asked.name] = typed.isNotEmpty() ? typed : asked.standard;
        }
    return texts;
}

void EditionPanel::takeField (int index)
{
    using Kind = maket::edition::Setting;
    const auto* command = maket::edition::find (chosen);
    if (filling || command == nullptr || index < 0 || index >= numSettings + numExtra) return;
    if (index >= numSettings)
    {
        // A setting of the script: kept as typed, with the script's name (a number with a decimal comma or point).
        const auto& asked = extra[(size_t) (index - numSettings)];
        auto& memory = maket::edition::memory();
        auto typed = fields[index].getText().trim();
        if (asked.isNumber)
        {
            typed = typed.replaceCharacter (',', '.');
            const bool isNumber = typed.isNotEmpty() && typed.containsOnly ("0123456789.-+") && typed.containsAnyOf ("0123456789");
            if (! isNumber) typed = {};         // (not a number: the script's own value again)
        }
        if (typed == asked.standard) typed = {};
        const bool other = memory.extraOf (*command, extraKey (index)) != typed;
        if (other) { memory.setText (*command, extraKey (index), typed); memory.save(); }
        showSettings();
        if (other && onChanged) onChanged();
        return;
    }
    const auto& setting = command->settings[(size_t) index];
    auto& memory = maket::edition::memory();
    if (maket::edition::Setting::isWords (setting.kind))
    {
        // Words: kept as typed; a list of names tidied (one comma and one space between them); a script by the name chosen.
        const auto typed = setting.kind == Kind::script ? (choices[index].getSelectedId() > 0 ? choices[index].getText() : memory.textsOf (*command).at (setting.id))
                         : setting.kind == Kind::text   ? maket::edition::namesIn (fields[index].getText()).joinIntoString (", ")
                                                        : fields[index].getText().trim();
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

// --- Stage 9f.1: presets ------------------------------------------------------------------

int EditionPanel::slotForPreset() const
{
    return onNotes() ? 0 : state.slot;
}

void EditionPanel::showPresets()
{
    const auto* command = maket::edition::find (chosen);
    const bool wasFilling = filling;
    filling = true;
    presetBox.clear (juce::dontSendNotification);
    if (command != nullptr)
    {
        const auto& presets = maket::edition::presets();
        const auto& memory = maket::edition::memory();
        const auto kept = presets.of (*command);
        const auto now = presets.matching (*command, memory.valuesOf (*command), textsForPreset (*command), slotForPreset());
        int selected = 0;
        for (int i = 0; i < (int) kept.size(); ++i)
        {
            presetBox.addItem (kept[(size_t) i].name, i + 1);
            if (kept[(size_t) i].name == now) selected = i + 1;
        }
        if (! kept.empty()) presetBox.addSeparator();
        const bool reads = command->needs == maket::edition::Command::readsOnly && command->settings.empty();
        presetBox.addItem (juce::String::fromUTF8 ("Save as a preset\xe2\x80\xa6"), presetSave);
        presetBox.setItemEnabled (presetSave, ! reads);
        presetBox.addItem (juce::String::fromUTF8 ("Rename this preset\xe2\x80\xa6"), presetRename);
        presetBox.setItemEnabled (presetRename, selected > 0);
        presetBox.addItem ("Delete this preset", presetDelete);
        presetBox.setItemEnabled (presetDelete, selected > 0);
        presetBox.addSeparator();
        presetBox.addItem (juce::String::fromUTF8 ("Export all presets\xe2\x80\xa6"), presetExport);
        presetBox.setItemEnabled (presetExport, presets.count() > 0);
        presetBox.addItem (juce::String::fromUTF8 ("Import presets\xe2\x80\xa6"), presetImport);
        presetBox.setTextWhenNothingSelected (kept.empty() ? juce::String ("none saved yet") : juce::String ("choose, or save these"));
        presetBox.setSelectedId (selected, juce::dontSendNotification);
    }
    filling = wasFilling;
}

void EditionPanel::askPresetName (const juce::String& title, const juce::String& text, const juce::String& value, std::function<juce::Result (const juce::String&)> take)
{
    auto* w = new juce::AlertWindow (title, text, juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", value);
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<EditionPanel> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w, take] (int answer)
    {
        if (safe == nullptr) return;
        if (answer == 1)
        {
            const auto taken = take (w->getTextEditorContents ("name").trim());
            if (taken.failed()) safe->setResult (taken.getErrorMessage(), true);
        }
        safe->showPresets();
        if (safe->onChanged) safe->onChanged();
        if (safe->onDone) safe->onDone();
    }), true);
    if (auto* field = w->getTextEditor ("name")) { field->grabKeyboardFocus(); field->selectAll(); }
}

void EditionPanel::presetChosen()
{
    const auto* command = maket::edition::find (chosen);
    if (command == nullptr) return;
    takeTyped();
    auto& presets = maket::edition::presets();
    auto& memory = maket::edition::memory();
    const int id = presetBox.getSelectedId();
    const auto kept = presets.of (*command);
    const juce::String label (command->label);
    const auto current = presets.matching (*command, memory.valuesOf (*command), textsForPreset (*command), slotForPreset());
    auto written = [this] (const juce::String& done)
    {
        const auto saved = maket::edition::presets().save();
        setResult (saved.wasOk() ? done : saved.getErrorMessage(), saved.failed());
        return saved;
    };

    if (id >= 1 && id <= (int) kept.size())
    {
        // A preset: its settings are the command's own from now on. Nothing is applied.
        const auto& preset = kept[(size_t) (id - 1)];
        maket::edition::takeOver (memory, *command, preset);
        memory.save();
        if (preset.slot > 0 && ! onNotes() && onSlotChosen) onSlotChosen (preset.slot);
        showSettings();
        setResult ("Preset \"" + preset.name + "\": its settings are filled in. Apply uses them.", false);
        if (onChanged) onChanged();
        return;
    }
    if (id == presetSave)
    {
        const auto textsNow = memory.textsOf (*command);
        const auto setAs = maket::edition::inWords (*command, memory.valuesOf (*command), slotChoice() != nullptr ? &slotChoice()->unit : nullptr, &textsNow);
        juce::Component::SafePointer<EditionPanel> safe (this);
        const juce::String commandId (command->id);
        askPresetName ("Save as a preset", "A name for the settings of \"" + label + "\" as they are now" + (setAs.isNotEmpty() && setAs.length() < 60 ? " (" + setAs + ")" : juce::String())
                                           + ". A preset of that name is replaced.",
                       current, [safe, commandId, written] (const juce::String& name) -> juce::Result
        {
            const auto* c = maket::edition::find (commandId);
            if (safe == nullptr || c == nullptr) return juce::Result::ok();
            maket::edition::Preset preset;
            preset.name = name;
            preset.values = maket::edition::memory().valuesOf (*c);
            preset.texts = safe->textsForPreset (*c);
            preset.slot = safe->slotForPreset();
            const auto stored = maket::edition::presets().keep (*c, preset);
            if (stored.failed()) return stored;
            return written ("Saved as the preset \"" + name + "\" of " + juce::String (c->label) + ".");
        });
    }
    else if (id == presetRename && current.isNotEmpty())
    {
        const juce::String commandId (command->id);
        askPresetName ("Rename the preset", "Another name for the preset \"" + current + "\" of \"" + label + "\".", current,
                       [commandId, current, written] (const juce::String& name) -> juce::Result
        {
            const auto* c = maket::edition::find (commandId);
            if (c == nullptr) return juce::Result::ok();
            const auto renamed = maket::edition::presets().rename (*c, current, name);
            if (renamed.failed()) return renamed;
            return written ("The preset \"" + current + "\" is called \"" + name + "\" now.");
        });
    }
    else if (id == presetDelete && current.isNotEmpty())
    {
        // (The settings stay as they are in the panel; only the name for them goes.)
        if (presets.remove (*command, current)) written ("The preset \"" + current + "\" of " + label + " is deleted. The settings are still as they were.");
    }
    else if (id == presetExport || id == presetImport)
    {
        const bool exporting = id == presetExport;
        const auto start = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Maket presets.json");
        presetChooser = std::make_unique<juce::FileChooser> (exporting ? "Export all presets as one file" : "Import presets from a file", exporting ? start : start.getParentDirectory(), "*.json");
        juce::Component::SafePointer<EditionPanel> safe (this);
        presetChooser->launchAsync (exporting ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting
                                              : juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                    [safe, exporting, written] (const juce::FileChooser& fc)
        {
            const auto file = fc.getResult();
            if (safe == nullptr || file == juce::File()) return;
            auto& all = maket::edition::presets();
            if (exporting)
            {
                const auto done = all.exportTo (file.withFileExtension ("json"));
                safe->setResult (done.wasOk() ? juce::String (all.count()) + (all.count() == 1 ? " preset" : " presets") + " written to " + file.withFileExtension ("json").getFileName() + "."
                                              : done.getErrorMessage(), done.failed());
            }
            else
            {
                int added = 0, replaced = 0;
                const auto done = all.importFrom (file, added, replaced);
                if (done.failed()) safe->setResult (done.getErrorMessage(), true);
                else written (juce::String (added + replaced) + (added + replaced == 1 ? " preset" : " presets") + " taken in from " + file.getFileName()
                              + (replaced > 0 ? " (" + juce::String (replaced) + " of them in the place of one of the same name)." : juce::String (".")));
            }
            safe->showPresets();
            if (safe->onChanged) safe->onChanged();
        });
    }
    showPresets();          // (the box shows the preset of now again, not the item that was chosen)
    if (onChanged) onChanged();
}

void EditionPanel::takeTyped()
{
    for (int i = 0; i < numSettings + numExtra; ++i)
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
    const int under = 92 + (asksSlot ? 30 : 0) + (numSettings + numExtra + textRows) * 30 + (showsCurveB ? 36 : 0) + 30 + 30 + 40 + 44 + 64;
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
        if (i >= numSettings + numExtra) { settingAreas[i] = {}; continue; }
        row = area.removeFromTop (30).withTrimmedTop (3).withTrimmedBottom (3);
        settingAreas[i] = row;
        if (i >= numSettings)
        {
            // (A setting of the script: its name, and the field over the rest of the width, for words as for a number.)
            fields[i].setBounds (row.withTrimmedLeft (86));
            continue;
        }
        if (choices[i].isVisible() && seedButtons[i].isVisible())
        {
            // (The script by its name, and the button to its window.)
            seedButtons[i].setBounds (row.removeFromRight (58));
            row.removeFromRight (6);
            choices[i].setBounds (row);
            settingAreas[i] = {};
        }
        else if (choices[i].isVisible()) { choices[i].setBounds (row); settingAreas[i] = {}; }      // a choice says itself what it is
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
    row = area.removeFromTop (30).withTrimmedTop (3).withTrimmedBottom (3);
    presetLabelArea = row.removeFromLeft (58);
    presetBox.setBounds (row);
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
    // (Stage 9f.1: when the panel first gets its size, the command used last may stand far down the list.)
    if (chosenRowToShow && listView.getViewHeight() > 0)
    {
        chosenRowToShow = false;
        showChosenRow();
    }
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
    if (! presetLabelArea.isEmpty()) g.drawText ("Preset", presetLabelArea, juce::Justification::centredLeft, true);
    for (int i = 0; i < numSettings + numExtra; ++i)
    {
        if (settingAreas[i].isEmpty()) continue;
        g.setColour (Theme::text);
        if (i >= numSettings)
        {
            g.drawText (fieldLabels[i], settingAreas[i].withWidth (84), juce::Justification::centredLeft, true);
            continue;
        }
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
    else if (state.notes == 0 && chosen == maket::edition::scriptCommand)
                                        actsOn = "Nothing selected: the script gets no notes. What it returns becomes a new snippet.";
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
