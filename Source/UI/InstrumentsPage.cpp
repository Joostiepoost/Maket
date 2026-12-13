// InstrumentsPage.cpp — see InstrumentsPage.h.

#include "InstrumentsPage.h"
#include "Theme.h"

namespace
{
    constexpr int margin = 28, rowHeight = 30, headHeight = 26, introHeight = 244, playerHeight = 30;
    const char* const heads[] = { "Name", "Engine", "Plays on", "Notes / level", "Used by", "" };      // (one column for both: an instrument has the one or the other)

    using maket::slots::VoiceEngine;
    bool hasLevel (VoiceEngine e)        { return e == VoiceEngine::synth || e == VoiceEngine::soundfont; }
}

InstrumentsPage::InstrumentsPage()
{
    setOpaque (true);
    addButton.setButtonText (juce::String::fromUTF8 ("Add an instrument\xe2\x80\xa6"));
    addButton.onClick = [this] { addInstrument(); };
    addAndMakeVisible (addButton);
}

void InstrumentsPage::refresh()
{
    auto* p = project ? project() : nullptr;
    inProject = p != nullptr && p->isOpen();
    rows = inProject ? p->getInstruments() : std::vector<maket::Project::Instrument>();
    addButton.setEnabled (inProject);
    resized();
    repaint();
}

int InstrumentsPage::tableTop() const                   { return margin + introHeight; }
int InstrumentsPage::getHeightFor (int) const           { return tableTop() + headHeight + rowHeight * (int) rows.size() + 120; }

juce::Rectangle<int> InstrumentsPage::cell (int row, int column) const
{
    const int width = juce::jmin (getWidth() - 2 * margin, 860);
    const int widths[] = { width * 20 / 100, width * 12 / 100, width * 21 / 100, width * 22 / 100, width * 21 / 100, width * 4 / 100 };
    int x = margin;
    for (int c = 0; c < column; ++c) x += widths[c];
    return { x, tableTop() + headHeight + row * rowHeight, widths[column], rowHeight };
}

bool InstrumentsPage::canChange (int row, int column) const
{
    if (row < 0 || row >= (int) rows.size()) return false;
    const auto& r = rows[(size_t) row];
    return column == name || column == takeAway || (column == playsOn && (r.engine == VoiceEngine::conTimbre || r.engine == VoiceEngine::midi))
           || (column == level && (hasLevel (r.engine) || r.engine == VoiceEngine::conTimbre));
}

juce::Rectangle<int> InstrumentsPage::playerLine() const
{
    return { margin, tableTop() - playerHeight - 6, juce::jmin (getWidth() - 2 * margin, 860), playerHeight };
}

void InstrumentsPage::resized()
{
    addButton.setBounds (margin, tableTop() + headHeight + rowHeight * (int) rows.size() + 14, 190, 28);
}

void InstrumentsPage::paint (juce::Graphics& g)
{
    g.fillAll (Theme::background);
    auto area = getLocalBounds().reduced (margin, 0);

    g.setColour (Theme::text);
    g.setFont (Theme::font (20.0f));
    g.drawText ("Instruments", area.withY (margin - 6).withHeight (28), juce::Justification::centredLeft);
    g.setColour (Theme::textMuted);
    g.setFont (Theme::font (13.0f));
    const juce::String intro = inProject
        ? juce::String::fromUTF8 ("What the voices of this project play on. A voice plays on the instrument that has its name, in every snippet and on the build surface, "
                                  "unless its menu (the right button on its name: Instrument) points it at another one. An instrument on conTimbre plays on the voice that is "
                                  "NAMED voice + its number in the ePlayer's orchestra; its notes go there by number (each note a number of its own, the standard) or by pitch "
                                  "(the older way, in which two sounding notes of one pitch on one voice are one note to the ePlayer). "
                                  "An instrument on the synth or on a soundfont can have a level of its own; without one "
                                  "it plays at the level of the preferences. An instrument on VSTi/MIDI goes to a MIDI port on a channel: one of Maket's own ports "
                                  "(Maket 1 to 4, which other programs find among their MIDI inputs) or a port of this computer; without a port it is silent. The list looks after itself: a voice with a new name gets an instrument when its snippet is kept, "
                                  "and an instrument that Maket made goes when no voice plays on it any more. What is added or changed here stays until it is taken away. "
                                  "Click a name, a number, \"by number\" or a level to change it (the voices follow a new name); the cross takes an instrument away.")
        : juce::String ("Open a project: its instruments are listed here.");
    g.drawFittedText (intro, area.withY (margin + 28).withHeight (introHeight - 36 - playerHeight - 6).withWidth (juce::jmin (area.getWidth(), 860)), juce::Justification::topLeft, 11, 1.0f);
    if (! inProject) return;

    // Stage 7e: the ePlayer of this project.
    if (auto* p = project ? project() : nullptr)
    {
        const auto line = playerLine();
        g.setColour (Theme::panel.withAlpha (0.45f));
        g.fillRect (line);
        g.setColour (Theme::textMuted);
        g.setFont (Theme::font (13.0f));
        const juce::String label ("The conTimbre ePlayer of this project listens at");
        g.drawText (label, line.reduced (8, 0), juce::Justification::centredLeft);
        const int labelWidth = juce::roundToInt (juce::GlyphArrangement::getStringWidth (Theme::font (13.0f), label)) + 8;
        g.setColour (Theme::accent);
        g.drawText (p->hasPlayerAddress() ? p->getPlayerHost() + ", port " + juce::String (p->getPlayerPort()) : juce::String ("the address of the preferences"),
                    line.reduced (8, 0).withTrimmedLeft (labelWidth), juce::Justification::centredLeft);
    }

    // The head of the table.
    g.setColour (Theme::panel);
    g.fillRect (juce::Rectangle<int> (margin, tableTop(), cell (0, takeAway).getRight() - margin, headHeight));
    g.setColour (Theme::textMuted);
    g.setFont (Theme::font (12.0f));
    for (int c = 0; c < numColumns; ++c)
        g.drawText (heads[c], cell (0, c).withY (tableTop()).withHeight (headHeight).reduced (8, 0), juce::Justification::centredLeft);

    g.setFont (Theme::font (13.0f));
    for (int row = 0; row < (int) rows.size(); ++row)
    {
        const auto& r = rows[(size_t) row];
        if (row % 2 == 1) { g.setColour (Theme::panel.withAlpha (0.45f)); g.fillRect (cell (row, name).withRight (cell (row, takeAway).getRight())); }
        auto text = [&] (int column, const juce::String& words, juce::Colour colour)
        {
            g.setColour (colour);
            g.drawText (words, cell (row, column).reduced (8, 0), juce::Justification::centredLeft);
        };
        text (name, r.name, Theme::text);
        text (engine, maket::slots::engineLabel (r.engine), Theme::textMuted);
        if (r.engine == VoiceEngine::conTimbre)             text (playsOn, "voice" + juce::String (r.number) + " of the ePlayer", Theme::text);
        else if (hasLevel (r.engine))                       text (playsOn, "inside Maket", Theme::textMuted);
        else if (r.engine == VoiceEngine::silent)           text (playsOn, "nothing: it is only shown", Theme::textMuted);
        else if (r.engine == VoiceEngine::midi)             // stage 8d
        {
            const auto problem = r.port.isNotEmpty() && midiPortProblem ? midiPortProblem (r.port) : juce::String();
            text (playsOn, r.port.isEmpty() ? juce::String ("no MIDI port yet") : r.port + ", channel " + juce::String (r.channel), r.port.isEmpty() ? Theme::textMuted : Theme::text);
            if (problem.isNotEmpty()) text (level, problem, Theme::textMuted);
        }
        else                                                text (playsOn, juce::String ("a later step"), Theme::textMuted);
        if (r.engine == VoiceEngine::conTimbre) text (level, r.byPitch ? "by pitch" : "by number", r.byPitch ? Theme::accent : Theme::textMuted);     // stage 7e
        if (hasLevel (r.engine))
        {
            if (r.level > maket::Project::noLevel + 1.0) text (level, juce::String (r.level, 1) + " dB", Theme::accent);
            else text (level, preferredLevel ? juce::String (preferredLevel (r.engine), 1) + " dB (preference)" : juce::String ("the preference"), Theme::textMuted);
        }
        // (Stage 7b: the voices too, when several of a snippet share it.)
        text (usedBy, (r.voices > r.usedBy ? juce::String (r.voices) + " voices in " : juce::String())
                      + (r.usedBy == 0 ? juce::String ("no snippet") : r.usedBy == 1 ? juce::String ("1 snippet") : juce::String (r.usedBy) + " snippets"),
              r.usedBy == 0 ? Theme::warning : Theme::textMuted);
        text (takeAway, juce::String::fromUTF8 ("\xc3\x97"), Theme::textMuted);
    }
    if (rows.empty())
    {
        g.setColour (Theme::textMuted);
        g.drawText ("No instruments yet: they come with the first voices that have a name.", cell (0, name).withWidth (600).reduced (8, 0), juce::Justification::centredLeft);
    }

    if (notice.isNotEmpty())
    {
        g.setColour (noticeIsProblem ? Theme::warning : Theme::textMuted);
        g.setFont (Theme::font (13.0f));
        g.drawFittedText (notice, juce::Rectangle<int> (margin + 204, addButton.getY(), juce::jmin (getWidth() - 2 * margin, 860) - 204, 28), juce::Justification::centredLeft, 2, 1.0f);
    }
}

void InstrumentsPage::mouseMove (const juce::MouseEvent& e)
{
    bool over = inProject && playerLine().contains (e.getPosition());
    for (int row = 0; row < (int) rows.size() && ! over; ++row)
        for (int c = 0; c < numColumns && ! over; ++c) over = canChange (row, c) && cell (row, c).contains (e.getPosition());
    setMouseCursor (over ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void InstrumentsPage::done (const juce::Result& result, const juce::String& said)
{
    notice = result.wasOk() ? said : result.getErrorMessage();
    noticeIsProblem = result.failed();
    refresh();
    if (result.wasOk() && onChanged) onChanged();
}

void InstrumentsPage::ask (const juce::String& title, const juce::String& text, const juce::String& value, std::function<juce::Result (const juce::String&)> take)
{
    auto* w = new juce::AlertWindow (title, text, juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("value", value);
    w->addButton ("Set", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<InstrumentsPage> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w, take] (int result)
    {
        if (result != 1 || safe == nullptr) return;
        const auto typed = w->getTextEditorContents ("value").trim();
        const auto taken = take (typed);
        safe->done (taken, {});
    }), true);
    if (auto* field = w->getTextEditor ("value")) { field->grabKeyboardFocus(); field->selectAll(); }
}

void InstrumentsPage::mouseDown (const juce::MouseEvent& e)
{
    auto* p = project ? project() : nullptr;
    if (p == nullptr || ! p->isOpen()) return;
    if (playerLine().contains (e.getPosition())) { askPlayerAddress(); return; }
    for (int row = 0; row < (int) rows.size(); ++row)
        for (int c = 0; c < numColumns; ++c)
        {
            if (! canChange (row, c) || ! cell (row, c).contains (e.getPosition())) continue;
            const auto r = rows[(size_t) row];
            if (c == name)
                ask ("The instrument's name", "The voices that play on it keep playing on it, in every snippet; their own names stay as they are.", r.name,
                     [this, p, r] (const juce::String& typed)
                     {
                         const auto renamed = p->renameInstrument (r.name, r.engine, typed);
                         if (renamed.wasOk() && typed.trim() != r.name && onRenamed) onRenamed (r.name, r.engine, typed.trim());
                         return renamed;
                     });
            else if (c == playsOn && r.engine == VoiceEngine::midi)
                askMidiPort (row);
            else if (c == playsOn)
                ask ("The ePlayer's voice of \"" + r.name + "\"", "The number in the name of the ePlayer's voice: 3 for the voice that is named voice3 in the orchestra.", juce::String (r.number),
                     [p, r] (const juce::String& typed)
                     {
                         const auto digits = typed.startsWithIgnoreCase ("voice") ? typed.substring (5).trim() : typed;
                         if (digits.isEmpty() || ! digits.containsOnly ("0123456789")) return juce::Result::fail ("The ePlayer's voice is a number from 1 to 999.");
                         return p->setInstrumentNumber (r.name, digits.getIntValue());
                     });
            else if (c == level && r.engine == VoiceEngine::conTimbre)
            {
                // Stage 7e: by number (the standard) or by pitch.
                juce::PopupMenu menu;
                menu.addSectionHeader ("The notes of \"" + r.name + "\" go to the ePlayer");
                menu.addItem (1, "By Number (each note a number of its own)", true, ! r.byPitch);
                menu.addItem (2, "By Pitch (the voice and the pitch)", true, r.byPitch);
                juce::Component::SafePointer<InstrumentsPage> safe (this);
                menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (cell (row, c))), [safe, p, r] (int chosen)
                {
                    if (safe == nullptr || chosen == 0 || (chosen == 2) == r.byPitch) return;
                    safe->done (p->setInstrumentByPitch (r.name, chosen == 2),
                                chosen == 2 ? "\"" + r.name + "\" is addressed by pitch from the next Play: two sounding notes of one pitch on it are one note to the ePlayer."
                                            : "\"" + r.name + "\" is addressed by number again from the next Play.");
                });
            }
            else if (c == level)
                ask ("The level of \"" + r.name + "\"", "In dB, from -60 to +12. Empty: the level of the preferences.", r.level > maket::Project::noLevel + 1.0 ? juce::String (r.level, 1) : juce::String(),
                     [p, r] (const juce::String& typed)
                     {
                         const auto number = typed.upToFirstOccurrenceOf ("dB", false, true).trim().replaceCharacter (',', '.');
                         if (number.isEmpty()) return p->setInstrumentLevel (r.name, r.engine, maket::Project::noLevel);
                         if (! number.containsOnly ("+-0123456789.") || number.retainCharacters ("0123456789").isEmpty()) return juce::Result::fail ("A level is a number in dB, such as -12.");
                         return p->setInstrumentLevel (r.name, r.engine, number.getDoubleValue());
                     });
            else if (c == takeAway)
                done (p->removeInstrument (r.name, r.engine), "\"" + r.name + "\" is taken from the list.");
            return;
        }
}

void InstrumentsPage::askMidiPort (int row)
{
    // Stage 8d: where an instrument on VSTi/MIDI goes.
    auto* p = project ? project() : nullptr;
    if (p == nullptr || row < 0 || row >= (int) rows.size()) return;
    const auto r = rows[(size_t) row];
    const auto existing = midiPorts ? midiPorts() : juce::StringArray();
    enum { ownBase = 1, existingBase = 100, channelBase = 200, noPort = 300 };

    juce::PopupMenu menu;
    menu.addSectionHeader ("\"" + r.name + "\" goes to");
    menu.addSectionHeader ("Maket's own ports (other programs find them among their MIDI inputs)");
    for (int i = 1; i <= maket::midi::numOwnPorts; ++i)
        menu.addItem (ownBase + i - 1, maket::midi::ownPortName (i), true, r.port == maket::midi::ownPortName (i));
    menu.addSectionHeader ("Ports of this computer");
    if (existing.isEmpty()) menu.addItem (99, "(none found now)", false, false);
    for (int i = 0; i < existing.size() && i < 90; ++i)
        menu.addItem (existingBase + i, existing[i], true, r.port == existing[i]);
    if (r.port.isNotEmpty() && ! maket::midi::isOwnPort (r.port) && ! existing.contains (r.port))
        menu.addItem (98, r.port + "  (not there now)", false, true);
    menu.addSeparator();
    juce::PopupMenu channels;
    for (int ch = 1; ch <= 16; ++ch) channels.addItem (channelBase + ch, "Channel " + juce::String (ch), true, r.channel == ch);
    menu.addSubMenu ("On channel " + juce::String (r.channel), channels, r.port.isNotEmpty());
    menu.addSeparator();
    menu.addItem (noPort, "No port (silent)", r.port.isNotEmpty(), false);

    juce::Component::SafePointer<InstrumentsPage> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (cell (row, playsOn))), [safe, p, r, existing] (int chosen)
    {
        if (safe == nullptr || chosen == 0) return;
        auto port = r.port;
        int channel = r.channel;
        if (chosen == noPort)                                           port.clear();
        else if (chosen > channelBase && chosen <= channelBase + 16)    channel = chosen - channelBase;
        else if (chosen >= existingBase && chosen < existingBase + existing.size()) port = existing[chosen - existingBase];
        else if (chosen >= ownBase && chosen < ownBase + maket::midi::numOwnPorts)  port = maket::midi::ownPortName (chosen - ownBase + 1);
        else return;
        if (port == r.port && channel == r.channel) return;
        safe->done (p->setInstrumentPort (r.name, port, channel),
                    port.isEmpty() ? "\"" + r.name + "\" has no port any more and is silent."
                                   : "\"" + r.name + "\" goes to " + port + " on channel " + juce::String (channel) + " from the next Play.");
    });
}

void InstrumentsPage::askPlayerAddress()
{
    auto* p = project ? project() : nullptr;
    if (p == nullptr || ! p->isOpen()) return;
    auto* w = new juce::AlertWindow ("The conTimbre ePlayer of this project",
                                     "Where Max listens with the ePlayer: the computer (127.0.0.1 is this Mac itself) and the port of the patch's udpreceive object. "
                                     "The address is kept in the project and goes with it to another Mac; the preferences hold the one a new project starts with.",
                                     juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("host", p->getPlayerHost(), "Host");
    w->addTextEditor ("port", p->getPlayerPort() > 0 ? juce::String (p->getPlayerPort()) : juce::String(), "Port");
    w->addButton ("Set", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<InstrumentsPage> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w, p] (int result)
    {
        if (result != 1 || safe == nullptr) return;
        const auto host = w->getTextEditorContents ("host").trim();
        const auto port = w->getTextEditorContents ("port").trim();
        if (port.isEmpty() || ! port.containsOnly ("0123456789")) { safe->done (juce::Result::fail ("The port is a number from 1 to 65535."), {}); return; }
        safe->done (p->setPlayerAddress (host, port.getIntValue()), "The ePlayer of this project: " + host + ", port " + port + ", from the next Play.");
    }), true);
    if (auto* field = w->getTextEditor ("port")) { field->grabKeyboardFocus(); field->selectAll(); }
}

void InstrumentsPage::addInstrument()
{
    auto* p = project ? project() : nullptr;
    if (p == nullptr || ! p->isOpen()) return;
    auto* w = new juce::AlertWindow ("A new instrument", "Its name is the name of the voices that play on it. On conTimbre it gets the first free voice of the ePlayer; the number can be changed in the list.",
                                     juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", {}, "Name");
    juce::StringArray engines;
    for (auto e : maket::slots::allEngines()) engines.add (maket::slots::engineLabel (e));
    w->addComboBox ("engine", engines, "Engine");
    w->addButton ("Add", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<InstrumentsPage> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w, p] (int result)
    {
        if (result != 1 || safe == nullptr) return;
        const auto typed = w->getTextEditorContents ("name").trim();
        const int chosen = w->getComboBoxComponent ("engine") != nullptr ? w->getComboBoxComponent ("engine")->getSelectedItemIndex() : 0;
        const auto& all = maket::slots::allEngines();
        safe->done (p->addInstrument (typed, all[(size_t) juce::jlimit (0, (int) all.size() - 1, chosen)]), "\"" + typed + "\" is in the list.");
    }), true);
    if (auto* field = w->getTextEditor ("name")) field->grabKeyboardFocus();
}
