// ImportWindow.cpp — see ImportWindow.h.

#include "ImportWindow.h"
#include "Theme.h"
#include "../Formats/MidiFile.h"
#include "../Model/RollExport.h"

namespace transfer = maket::transfer;
namespace slots = maket::slots;

namespace
{
    constexpr int margin = 18, rowHeight = 28, labelWidth = 150;

    void style (juce::Label& label, const juce::String& text, bool muted = false)
    {
        label.setText (text, juce::dontSendNotification);
        label.setFont (Theme::font (14.0f));
        label.setColour (juce::Label::textColourId, muted ? Theme::textMuted : Theme::text);
    }
}

ImportWindow::ImportWindow (std::vector<File> rollsIn, slots::Plan tableIn, juce::StringArray orchestraIn,
                            std::vector<transfer::ImportPlan> presetsIn, transfer::ImportPlan lastIn)
    : rolls (std::move (rollsIn)), table (std::move (tableIn)), orchestra (std::move (orchestraIn)), presets (std::move (presetsIn)), last (std::move (lastIn))
{
    orchestra.removeEmptyStrings();

    style (presetLabel, "Preset");
    style (enginesLabel, "Engines");
    style (voicesLabel, "Voices");
    style (tableLabel, "Slot table");
    style (movesLabel, "Move slots");
    style (nameLabel, "Keep as preset");
    for (auto* label : { &presetLabel, &enginesLabel, &voicesLabel, &tableLabel, &movesLabel, &nameLabel }) addAndMakeVisible (*label);

    presetBox.addItem ("The choices made last", 1);
    presetBox.addItem ("As before: Maket's guess, the roll's own table", 2);
    for (int i = 0; i < (int) presets.size(); ++i) presetBox.addItem (presets[(size_t) i].name, 10 + i);
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (filling || id == 0) return;
        show (id == 1 ? last : id == 2 ? transfer::ImportPlan() : presets[(size_t) (id - 10)]);
    };
    addAndMakeVisible (presetBox);
    removePreset.onClick = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id < 10) return;
        const auto name = presets[(size_t) (id - 10)].name;
        if (onPresetRemoved) onPresetRemoved (name);
        presetBox.changeItemText (id, name + " (removed)");
        presetBox.setItemEnabled (id, false);
        presetBox.setSelectedId (1, juce::dontSendNotification);
        nameField.setText ({}, false);
        removePreset.setEnabled (false);
    };
    addAndMakeVisible (removePreset);

    enginesBox.addItem ("Maket's guess: a voice that names a technique on conTimbre, the others on the synth", 1);
    enginesBox.addItem ("From the MIDI channels, ScAst's code (1 conTimbre, 2 VSTi/MIDI, 3 and 5 synth, 4 silent, 6 soundfont, 7 and 8 open)", 2);
    for (int i = 0; i < (int) slots::allEngines().size(); ++i)
        enginesBox.addItem ("All voices on " + slots::engineLabel (slots::allEngines()[(size_t) i]), 10 + i);
    enginesBox.onChange = [this] { refresh(); };
    addAndMakeVisible (enginesBox);

    tableBox.addItem ("Keep the roll's own slot table (curves stay in the file's numbers)", 1);
    tableBox.addItem ("Apply the project's slot table (every curve is brought to 0 to 1)", 2);
    tableBox.onChange = [this] { refresh(); };
    addAndMakeVisible (tableBox);

    for (auto* field : { &movesField, &nameField })
    {
        field->setFont (Theme::font (14.0f));
        field->onTextChange = [this] { refresh(); };
        addAndMakeVisible (*field);
    }
    movesField.setTextToShowWhenEmpty ("such as 6 to 3, 7 to 5 (only with the project's table)", Theme::textMuted);
    nameField.setTextToShowWhenEmpty ("a name, to find these choices again; empty: not kept as a preset", Theme::textMuted);

    // Stage 10a: the choices for MIDI files, shown when there is one.
    style (midiLabel, "MIDI files");
    style (centsLabel, "Channels as cents");
    for (auto* tick : { &midiCurves, &midiPerTrack })
    {
        tick->setColour (juce::ToggleButton::textColourId, Theme::text);
        tick->onClick = [this] { if (filling) return; readMidiFiles(); buildRows(); refresh(); };
        addChildComponent (*tick);
    }
    midiCurves.setTooltip ("A MIDI file's controller 1 becomes the curve of slot 2 of each note it lies under, and controller 11 that of slot 3. Without the tick the controllers are left out.");
    midiPerTrack.setTooltip ("Without the tick a track with notes on several channels becomes a voice for each channel. With it the whole track is one voice: "
                             "for a file in which the channels of a track carry the microtones, as Maket and OpenMusic write them.");
    centsField.setFont (Theme::font (14.0f));
    centsField.setTextToShowWhenEmpty ("such as 0 25 50 75: a note on channel 2 is 25 cents above its key; empty: every note on its key", Theme::textMuted);
    centsField.onTextChange = [this] { if (filling) return; readMidiFiles(); refresh(); };
    addChildComponent (centsField);
    addChildComponent (midiLabel);
    addChildComponent (centsLabel);
    for (auto* part : std::initializer_list<juce::Component*> { &midiLabel, &centsLabel, &midiCurves, &midiPerTrack, &centsField }) part->setVisible (hasMidi());

    buildRows();
    rowsView.setViewedComponent (&rowsHolder, false);
    rowsView.setScrollBarsShown (true, false);
    addAndMakeVisible (rowsView);

    summary.setMultiLine (true, true);
    summary.setReadOnly (true);
    summary.setScrollbarsShown (true);
    summary.setFont (Theme::font (13.0f));
    summary.setColour (juce::TextEditor::backgroundColourId, Theme::panel2);
    addAndMakeVisible (summary);

    withoutAsking.setColour (juce::ToggleButton::textColourId, Theme::textMuted);
    addAndMakeVisible (withoutAsking);
    importButton.onClick = [this]
    {
        transfer::ImportPlan chosen;
        if (plan (chosen).failed()) { refresh(); return; }       // the box says what is wrong
        if (onImport) onImport (chosen, withoutAsking.getToggleState());
    };
    cancelButton.onClick = [this] { if (onCancel) onCancel(); };
    addAndMakeVisible (importButton);
    addAndMakeVisible (cancelButton);

    setSize (860, hasMidi() ? 750 : 680);
    presetBox.setSelectedId (1, juce::dontSendNotification);
    show (last);
}

bool ImportWindow::hasMidi() const
{
    for (const auto& file : rolls)
        if (file.midi != juce::File()) return true;
    return false;
}

void ImportWindow::readMidiFiles()
{
    transfer::ImportPlan chosen;
    chosen.midiCurves = midiCurves.getToggleState();
    chosen.midiPerTrack = midiPerTrack.getToggleState();
    chosen.midiCents = centsField.getText().trim();
    const auto options = maket::midifile::optionsOf (&chosen, &table);
    for (auto& file : rolls)
    {
        if (file.midi == juce::File()) continue;
        maket::Roll roll;
        juce::StringArray remarks;
        maket::midifile::ReadFacts facts;
        if (maket::midifile::readFile (file.midi, roll, remarks, options, &facts).failed()) continue;       // (it was read a moment ago: the roll stays as it is)
        file.roll = std::move (roll);
        juce::String told = "A MIDI file: " + juce::String (facts.voices) + (facts.voices == 1 ? " voice" : " voices") + " from " + juce::String (facts.tracks) + (facts.tracks == 1 ? " track, " : " tracks, ")
                            + juce::String (facts.notes) + (facts.notes == 1 ? " note" : " notes") + (facts.markers > 0 ? ", " + juce::String (facts.markers) + (facts.markers == 1 ? " marker" : " markers") : juce::String()) + ".";
        if (facts.curves > 0) told << " " << facts.curves << (facts.curves == 1 ? " curve" : " curves") << " made of controllers 1 and 11 (slots 2 and 3).";
        else if (facts.controllerValues > 0 && ! options.curves) told << " It has controllers 1 or 11: they are left out without the tick above.";
        if (facts.bends > 0) told << " Its " << facts.bends << (facts.bends == 1 ? " bend is" : " bends are") << " not turned into microtones: the notes stand on their keys"
                                  << (facts.centsGiven ? ", raised by the cents of their channels." : ".");
        if (facts.notesWithoutEnd > 0) told << " " << facts.notesWithoutEnd << (facts.notesWithoutEnd == 1 ? " note has" : " notes have") << " no end in the file and get half a second.";
        file.midiFacts = told;
    }
}

void ImportWindow::buildRows()
{
    // What was chosen for a voice stays when the rows are made anew (the voices of a MIDI file change with its choices).
    std::map<juce::String, std::pair<int, int>> chosenBefore;
    for (const auto& row : voiceRows) chosenBefore[row->name] = { row->engine.getSelectedId(), row->becomes.getSelectedId() };
    std::map<int, juce::String> rangesBefore;
    for (const auto& row : rangeRows) rangesBefore[row->slot] = row->field.getText();
    voiceRows.clear();
    rangeRows.clear();

    // One row for every voice name of the files, in the order they come.
    for (const auto& file : rolls)
        for (const auto& voice : file.roll.voices)
        {
            VoiceRow* row = nullptr;
            for (auto& existing : voiceRows) if (existing->name == voice.name) row = existing.get();
            if (row == nullptr)
            {
                voiceRows.push_back (std::make_unique<VoiceRow>());
                row = voiceRows.back().get();
                row->name = voice.name;
                row->engine.addItem ("by the choice above", 1);
                for (int i = 0; i < (int) slots::allEngines().size(); ++i) row->engine.addItem (slots::engineLabel (slots::allEngines()[(size_t) i]), 10 + i);
                row->becomes.addItem ("keeps its name (added to the orchestra)", 1);
                for (int i = 0; i < orchestra.size(); ++i) row->becomes.addItem ("becomes " + orchestra[i], 10 + i);
                const auto before = chosenBefore.find (voice.name);
                row->engine.setSelectedId (before != chosenBefore.end() && before->second.first > 0 ? before->second.first : 1, juce::dontSendNotification);
                row->becomes.setSelectedId (before != chosenBefore.end() && before->second.second > 0 ? before->second.second : 1, juce::dontSendNotification);
                row->engine.onChange = [this] { refresh(); };
                row->becomes.onChange = [this] { refresh(); };
                rowsHolder.addAndMakeVisible (row->label);
                rowsHolder.addAndMakeVisible (row->engine);
                rowsHolder.addChildComponent (row->becomes);
            }
            ++row->files;
            row->fromText = row->fromText || file.midi == juce::File();
        }
    // And one for every curve slot whose range a file does not name.
    for (const auto& file : rolls)
        for (const auto& open : transfer::preview (file.roll, {}, table, orchestra).openRanges)
        {
            bool have = false;
            for (auto& existing : rangeRows) have = have || existing->slot == open.slot;
            if (have) continue;
            rangeRows.push_back (std::make_unique<RangeRow>());
            auto& row = *rangeRows.back();
            row.slot = open.slot;
            style (row.label, "Slot " + juce::String (open.slot) + " (" + open.name + ") names no range. Its curves run from … to …");
            row.field.setFont (Theme::font (14.0f));
            const auto before = rangesBefore.find (open.slot);
            row.field.setText (before != rangesBefore.end() ? before->second : transfer::rangeText (open.low, open.high), false);
            row.field.onTextChange = [this] { refresh(); };
            rowsHolder.addAndMakeVisible (row.label);
            rowsHolder.addAndMakeVisible (row.field);
        }
}

void ImportWindow::show (const transfer::ImportPlan& chosen)
{
    filling = true;
    if (hasMidi())
    {
        midiCurves.setToggleState (chosen.midiCurves, juce::dontSendNotification);
        midiPerTrack.setToggleState (chosen.midiPerTrack, juce::dontSendNotification);
        centsField.setText (chosen.midiCents, false);
        readMidiFiles();
        buildRows();
    }
    int engines = chosen.engines == "channels" ? 2 : 1;
    for (int i = 0; i < (int) slots::allEngines().size(); ++i)
        if (chosen.engines == slots::engineId (slots::allEngines()[(size_t) i])) engines = 10 + i;
    enginesBox.setSelectedId (engines, juce::dontSendNotification);
    tableBox.setSelectedId (chosen.applyTable ? 2 : 1, juce::dontSendNotification);
    movesField.setText (transfer::movesText (chosen.moves), false);
    nameField.setText (chosen.name, false);
    for (auto& row : voiceRows)
    {
        int own = 1, becomes = 1;
        const auto engine = chosen.voiceEngines.find (row->name);
        if (engine != chosen.voiceEngines.end())
            for (int i = 0; i < (int) slots::allEngines().size(); ++i)
                if (engine->second == slots::engineId (slots::allEngines()[(size_t) i])) own = 10 + i;
        const auto other = chosen.voiceNames.find (row->name);
        if (other != chosen.voiceNames.end() && orchestra.contains (other->second)) becomes = 10 + orchestra.indexOf (other->second);
        row->engine.setSelectedId (own, juce::dontSendNotification);
        row->becomes.setSelectedId (becomes, juce::dontSendNotification);
    }
    for (auto& row : rangeRows)
    {
        const auto range = chosen.ranges.find (row->slot);
        if (range != chosen.ranges.end()) row->field.setText (transfer::rangeText (range->second.first, range->second.second), false);
    }
    removePreset.setEnabled (presetBox.getSelectedId() >= 10);
    filling = false;
    refresh();
}

juce::Result ImportWindow::plan (transfer::ImportPlan& chosen) const
{
    chosen = {};
    chosen.name = nameField.getText().trim();
    const int engines = enginesBox.getSelectedId();
    chosen.engines = engines == 2 ? juce::String ("channels") : engines >= 10 ? slots::engineId (slots::allEngines()[(size_t) (engines - 10)]) : juce::String ("guess");
    chosen.applyTable = tableBox.getSelectedId() == 2;
    for (const auto& row : voiceRows)
    {
        if (row->engine.getSelectedId() >= 10) chosen.voiceEngines[row->name] = slots::engineId (slots::allEngines()[(size_t) (row->engine.getSelectedId() - 10)]);
        if (row->becomes.getSelectedId() >= 10) chosen.voiceNames[row->name] = orchestra[row->becomes.getSelectedId() - 10];
    }
    if (hasMidi())
    {
        chosen.midiCurves = midiCurves.getToggleState();
        chosen.midiPerTrack = midiPerTrack.getToggleState();
        chosen.midiCents = chosen.midiPerTrack ? centsField.getText().trim() : juce::String();
        if (chosen.midiCents.isNotEmpty() && maket::midi::deviationsFromText (chosen.midiCents).empty())
            return juce::Result::fail ("Channels as cents: numbers between -1200 and 1200 with spaces between them, sixteen at most, such as 0 25 50 75.");
    }
    const auto moves = transfer::readMoves (movesField.getText(), chosen.moves);
    if (moves.failed()) return juce::Result::fail ("Move slots: " + moves.getErrorMessage());
    for (const auto& row : rangeRows)
    {
        double low = 0.0, high = 1.0;
        const auto range = transfer::readRange (row->field.getText(), low, high);
        if (range.failed()) return juce::Result::fail ("Slot " + juce::String (row->slot) + ": " + range.getErrorMessage());
        chosen.ranges[row->slot] = { low, high };
    }
    return juce::Result::ok();
}

void ImportWindow::refresh()
{
    if (filling) return;
    transfer::ImportPlan chosen;
    const auto read = plan (chosen);
    movesField.setEnabled (tableBox.getSelectedId() == 2);
    centsField.setEnabled (midiPerTrack.getToggleState());
    importButton.setEnabled (read.wasOk());

    juce::StringArray lines;
    if (read.failed()) lines.add (read.getErrorMessage());
    std::map<juce::String, transfer::Preview::VoiceLine> shown;
    for (const auto& file : rolls)
    {
        const auto preview = transfer::preview (file.roll, chosen, table, orchestra);
        juce::StringArray voices;
        for (const auto& voice : preview.voices)
        {
            voices.add (voice.name + " " + juce::String::fromUTF8 ("\xe2\x86\x92") + " " + slots::engineLabel (slots::engineFromId (voice.engine, slots::VoiceEngine::synth))
                        + (voice.becomes.isNotEmpty() ? " as " + voice.becomes : juce::String()));
            if (shown.count (voice.name) == 0) shown[voice.name] = voice;
        }
        lines.add (file.name + ": " + voices.joinIntoString (", ") + ".");
        if (file.midiFacts.isNotEmpty()) lines.add ("    " + file.midiFacts);
        if (chosen.applyTable && preview.lost.isEmpty()) lines.add ("    The project's slot table fits: nothing is lost.");
        for (const auto& lost : preview.lost) lines.add ("    Lost: " + lost + ".");
        if (! chosen.applyTable && ! chosen.moves.empty()) lines.add ("    The moves count only with the project's slot table.");
    }
    summary.setText (lines.joinIntoString ("\n"), false);
    summary.applyColourToAllText (read.failed() ? Theme::warning : Theme::text);

    for (auto& row : voiceRows)
    {
        const auto line = shown.find (row->name);
        if (line == shown.end()) continue;
        const auto& voice = line->second;
        // (The channel is ScAst's code for the engine in a bach.roll text; a voice of a MIDI file has none to show.)
        style (row->label, row->name + (row->fromText ? "   channel " + juce::String (voice.channel) : juce::String())
                               + (row->files > 1 ? juce::String (row->fromText ? ", in " : "   in ") + juce::String (row->files) + " files" : juce::String()));
        const auto byChoice = "by the choice above: " + slots::engineLabel (slots::engineFromId (
                                  chosen.engines == "channels" ? voice.byChannel : slots::isEngineId (chosen.engines) ? chosen.engines : voice.guess, slots::VoiceEngine::synth));
        row->engine.changeItemText (1, byChoice);
        if (row->engine.getSelectedId() == 1) row->engine.setText (byChoice, juce::dontSendNotification);      // (the box shows the old words until it is told)
        // A conTimbre voice the orchestra does not have can become one it has.
        row->becomes.setVisible (voice.conTimbre && ! voice.known && orchestra.size() > 0);
    }
    layoutRows();
}

void ImportWindow::layoutRows()
{
    const int width = juce::jmax (300, rowsView.getWidth() - 14);
    int y = 0;
    for (auto& row : voiceRows)
    {
        row->label.setBounds (0, y, 280, rowHeight - 4);
        row->engine.setBounds (286, y, 250, rowHeight - 4);
        row->becomes.setBounds (544, y, width - 544, rowHeight - 4);
        y += rowHeight;
    }
    for (auto& row : rangeRows)
    {
        row->label.setBounds (0, y, width - 130, rowHeight - 4);
        row->field.setBounds (width - 124, y, 120, rowHeight - 4);
        y += rowHeight;
    }
    rowsHolder.setSize (width, juce::jmax (y, 10));
}

void ImportWindow::resized()
{
    auto area = getLocalBounds().reduced (margin);
    auto line = [&area] (juce::Label& label)
    {
        auto row = area.removeFromTop (rowHeight);
        area.removeFromTop (6);
        label.setBounds (row.removeFromLeft (labelWidth));
        return row;
    };
    area.removeFromTop (44);                    // the heading, painted
    auto preset = line (presetLabel);
    removePreset.setBounds (preset.removeFromRight (130));
    preset.removeFromRight (8);
    presetBox.setBounds (preset);
    enginesBox.setBounds (line (enginesLabel));
    if (hasMidi())
    {
        auto ticks = line (midiLabel);
        midiCurves.setBounds (ticks.removeFromLeft (juce::jmin (420, ticks.getWidth() * 2 / 3)));
        midiPerTrack.setBounds (ticks);
        centsField.setBounds (line (centsLabel));
    }

    auto buttons = area.removeFromBottom (32);
    importButton.setBounds (buttons.removeFromRight (110));
    buttons.removeFromRight (8);
    cancelButton.setBounds (buttons.removeFromRight (100));
    area.removeFromBottom (8);
    withoutAsking.setBounds (area.removeFromBottom (24));
    area.removeFromBottom (6);
    auto name = area.removeFromBottom (rowHeight);
    nameLabel.setBounds (name.removeFromLeft (labelWidth));
    nameField.setBounds (name);
    area.removeFromBottom (8);
    summary.setBounds (area.removeFromBottom (juce::jmax (90, area.getHeight() / 3)));
    area.removeFromBottom (8);
    auto moves = area.removeFromBottom (rowHeight);
    movesLabel.setBounds (moves.removeFromLeft (labelWidth));
    movesField.setBounds (moves);
    area.removeFromBottom (6);
    auto tableRow = area.removeFromBottom (rowHeight);
    tableLabel.setBounds (tableRow.removeFromLeft (labelWidth));
    tableBox.setBounds (tableRow);
    area.removeFromBottom (8);

    voicesLabel.setBounds (area.removeFromLeft (labelWidth).removeFromTop (rowHeight));
    rowsView.setBounds (area);
    layoutRows();
}

void ImportWindow::paint (juce::Graphics& g)
{
    g.fillAll (Theme::panel);
    auto area = getLocalBounds().reduced (margin);
    g.setColour (Theme::text);
    g.setFont (Theme::font (16.0f, true));
    g.drawText (rolls.size() == 1 ? "How \"" + rolls.front().name + "\" comes in" : "How these " + juce::String ((int) rolls.size()) + (hasMidi() ? " files come in" : " rolls come in"),
                area.removeFromTop (22), juce::Justification::centredLeft, true);
    g.setColour (Theme::textMuted);
    g.setFont (Theme::font (13.0f));
    g.drawText ("The choices count for every roll you chose. The box below tells what they give, file by file, before anything is done.",
                area.removeFromTop (18), juce::Justification::centredLeft, true);
}
