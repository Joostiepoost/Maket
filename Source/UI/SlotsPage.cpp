// SlotsPage.cpp

#include "SlotsPage.h"
#include "Theme.h"

namespace
{
    constexpr int margin = 24;
    constexpr int top = 96;
    constexpr int headHeight = 26;
    constexpr int rowHeight = 22;
    constexpr int formHeight = 130;

    using maket::playing::VoiceEngine;
    // (The open type has no column: it reads the slots 1 to 4 and the added ones, under their names in the file.)
    const VoiceEngine columns[] = { VoiceEngine::conTimbre, VoiceEngine::synth, VoiceEngine::soundfont, VoiceEngine::midi };

    // Number, kind, key, name in the file; then one column per engine; at the right the room of "Take out".
    constexpr int fixedWidths[] = { 34, 88, 34, 110 };
    constexpr int fixedWidth = 34 + 88 + 34 + 110;
    constexpr int removeWidth = 74;

    juce::String kindShown (const juce::String& kind)
    {
        return kind == "function" ? juce::String::fromUTF8 ("curve 0\xe2\x80\x93" "1") : kind == "llll" ? juce::String ("message (llll)") : kind;
    }
}

SlotsPage::SlotsPage()
{
    setOpaque (true);
    for (auto* label : { &nameLabel, &kindLabel, &numberLabel })
    {
        label->setFont (Theme::font (13.0f));
        label->setColour (juce::Label::textColourId, Theme::textMuted);
        addAndMakeVisible (*label);
    }
    nameLabel.setText ("Name", juce::dontSendNotification);
    kindLabel.setText ("Kind", juce::dontSendNotification);
    numberLabel.setText ("Number", juce::dontSendNotification);
    nameField.setFont (Theme::font (14.0f));
    nameField.setTextToShowWhenEmpty ("the slot's name", Theme::textMuted);
    addAndMakeVisible (nameField);
    kindBox.addItem ("text", 1);
    kindBox.addItem ("message (llll)", 2);
    kindBox.addItem (juce::String::fromUTF8 ("curve 0\xe2\x80\x93" "1"), 3);
    kindBox.setSelectedId (1, juce::dontSendNotification);
    addAndMakeVisible (kindBox);
    addAndMakeVisible (numberBox);
    addButton.setButtonText ("Add the slot");
    addButton.onClick = [this]
    {
        if (! addSlot) return;
        static const char* const kinds[] = { "text", "llll", "function" };
        const int number = numberBox.getSelectedId();
        const auto added = addSlot (number, nameField.getText(), kinds[juce::jlimit (0, 2, kindBox.getSelectedId() - 1)]);
        notice = added.wasOk() ? "Slot " + juce::String (number) + " added. A roll gets it when the project's table is applied to it, and every new snippet has it."
                               : added.getErrorMessage();
        noticeIsProblem = added.failed();
        if (added.wasOk()) nameField.clear();
        refresh();
    };
    addAndMakeVisible (addButton);
    refresh();
}

void SlotsPage::refresh()
{
    plan = maket::slots::Plan();
    inProject = projectPlan && projectPlan (plan);
    numberBox.clear (juce::dontSendNotification);
    for (int number : plan.freeNumbers()) numberBox.addItem (juce::String (number), number);
    if (numberBox.getNumItems() > 0) numberBox.setSelectedItemIndex (0, juce::dontSendNotification);
    for (auto* c : std::initializer_list<juce::Component*> { &nameLabel, &kindLabel, &numberLabel, &nameField, &kindBox, &numberBox, &addButton })
        c->setVisible (inProject);
    addButton.setEnabled (numberBox.getNumItems() > 0);
    resized();
    repaint();
}

int SlotsPage::tableBottom() const              { return top + headHeight + (int) plan.all().size() * rowHeight; }
int SlotsPage::getHeightFor (int) const         { return tableBottom() + 40 + formHeight + 60; }

juce::Rectangle<int> SlotsPage::removeBounds (int row) const
{
    return { getWidth() - margin - removeWidth + 4, top + headHeight + row * rowHeight + 2, removeWidth - 8, rowHeight - 4 };
}

void SlotsPage::resized()
{
    int y = tableBottom() + 64;
    int x = margin;
    nameLabel.setBounds (x, y, 200, 18);
    nameField.setBounds (x, y + 20, 200, 26);
    x += 212;
    kindLabel.setBounds (x, y, 150, 18);
    kindBox.setBounds (x, y + 20, 150, 26);
    x += 162;
    numberLabel.setBounds (x, y, 80, 18);
    numberBox.setBounds (x, y + 20, 80, 26);
    x += 92;
    addButton.setBounds (x, y + 20, 110, 26);
}

void SlotsPage::mouseDown (const juce::MouseEvent& e)
{
    if (! inProject || ! removeSlot) return;
    for (int row = 0; row < (int) plan.all().size(); ++row)
        if (plan.all()[(size_t) row].added && removeBounds (row).contains (e.getPosition()))
        {
            const int number = plan.all()[(size_t) row].number;
            const auto removed = removeSlot (number);
            notice = removed.wasOk() ? "Slot " + juce::String (number) + " is a lane again. What notes already hold in it stays in their rolls."
                                     : removed.getErrorMessage();
            noticeIsProblem = removed.failed();
            refresh();
            return;
        }
}

void SlotsPage::paint (juce::Graphics& g)
{
    g.fillAll (Theme::background);
    auto area = getLocalBounds().reduced (margin, 0);

    g.setColour (Theme::text);
    g.setFont (Theme::font (20.0f));
    g.drawText ("Slots", area.withY (18).withHeight (28), juce::Justification::centredLeft, true);
    g.setColour (Theme::textMuted);
    g.setFont (Theme::font (13.0f));
    g.drawFittedText (inProject ? juce::String::fromUTF8 ("The project's slot table: what every note can hold beside its pitch, and what each engine reads in it. A roll file has one table for all its voices; "
                                                         "a voice shows the slots of its own engine (the open type: slots 1 to 4 and the ones added below). New snippets get this table; an imported roll keeps its own until \"Apply the project's slot table\".")
                                : juce::String::fromUTF8 ("The standard slot table. Open a project to add slots for the open type."),
                      area.withY (48).withHeight (40), juce::Justification::topLeft, 3);

    // The head of the table.
    static const char* const heads[] = { "nr", "kind", "key", "in the file" };
    const int engineWidth = juce::jmax (80, (area.getWidth() - fixedWidth - removeWidth - 6) / (int) std::size (columns));
    int y = top;
    g.setColour (Theme::panel);
    g.fillRect (area.withY (y).withHeight (headHeight));
    g.setColour (Theme::textMuted);
    g.setFont (Theme::font (12.0f));
    int x = area.getX() + 6;
    for (int i = 0; i < 4; ++i) { g.drawText (heads[i], x, y, fixedWidths[i], headHeight, juce::Justification::centredLeft, true); x += fixedWidths[i]; }
    for (auto engine : columns) { g.drawText (maket::slots::engineLabel (engine), x, y, engineWidth, headHeight, juce::Justification::centredLeft, true); x += engineWidth; }
    y += headHeight;

    g.setFont (Theme::font (13.0f));
    int row = 0;
    for (const auto& slot : plan.all())
    {
        if (row % 2 == 1) { g.setColour (Theme::panel.withAlpha (0.45f)); g.fillRect (area.withY (y).withHeight (rowHeight)); }
        x = area.getX() + 6;
        const juce::String fixed[] = { juce::String (slot.number), kindShown (slot.kind), slot.key.toUpperCase(), slot.name };
        for (int i = 0; i < 4; ++i)
        {
            g.setColour (i == 0 || i == 2 || (i == 3 && slot.added) ? Theme::text : Theme::textMuted);
            g.drawText (fixed[i], x, y, fixedWidths[i] - 4, rowHeight, juce::Justification::centredLeft, true);
            x += fixedWidths[i];
        }
        for (auto engine : columns)
        {
            const auto label = plan.labelFor (slot.number, engine);
            g.setColour (label.isEmpty() ? Theme::textMuted.withAlpha (0.5f) : Theme::text);
            g.drawText (label.isEmpty() ? juce::String::fromUTF8 ("\xc2\xb7") : label, x, y, engineWidth - 4, rowHeight, juce::Justification::centredLeft, true);
            x += engineWidth;
        }
        if (slot.added && inProject)
        {
            const auto r = removeBounds (row);
            g.setColour (Theme::line);
            g.drawRoundedRectangle (r.toFloat(), 4.0f, 1.0f);
            g.setColour (Theme::text);
            g.setFont (Theme::font (12.0f));
            g.drawText ("Take out", r, juce::Justification::centred, true);
            g.setFont (Theme::font (13.0f));
        }
        y += rowHeight;
        ++row;
    }

    if (inProject)
    {
        g.setColour (Theme::text);
        g.setFont (Theme::font (15.0f));
        g.drawText ("Add a slot for the open type", area.withY (tableBottom() + 18).withHeight (22), juce::Justification::centredLeft, true);
        g.setColour (Theme::textMuted);
        g.setFont (Theme::font (13.0f));
        g.drawText (juce::String::fromUTF8 ("It takes the number of one of the lanes 7 to 19 and 25 to 30. A roll file has 30 slots, no more."),
                    area.withY (tableBottom() + 40).withHeight (18), juce::Justification::centredLeft, true);
    }
    if (notice.isNotEmpty())
    {
        g.setColour (noticeIsProblem ? Theme::warning : Theme::textMuted);
        g.setFont (Theme::font (13.0f));
        g.drawFittedText (notice, area.withY (tableBottom() + 64 + 54).withHeight (36), juce::Justification::topLeft, 2);
    }
}
