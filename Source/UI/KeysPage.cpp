// KeysPage.cpp

#include "KeysPage.h"
#include "KeyLog.h"
#include "Keys.h"
#include "Theme.h"
#include "../Model/Settings.h"

namespace
{
    constexpr int margin = 28, rowHeight = 30, headingHeight = 34, boxWidth = 170, defaultWidth = 70, top = 176;
}

KeysPage::KeysPage (maket::Bindings& b) : bindings (b)
{
    setOpaque (true);
    setWantsKeyboardFocus (true);

    const char* group = "";
    for (const auto& info : maket::Bindings::all())
    {
        Row row;
        row.info = &info;
        row.firstOfGroup = juce::String (info.group) != group;
        group = info.group;
        row.toDefault = std::make_unique<juce::TextButton> ("Default");
        row.toDefault->setTooltip ("Back to " + maket::KeyChord::fromText (info.defaultValue).toDisplay());
        row.toDefault->setWantsKeyboardFocus (false);
        const int index = (int) rows.size();
        row.toDefault->onClick = [this, index]
        {
            // The default may be taken by another command that was changed: then it is refused like any other key.
            const auto& which = *rows[(size_t) index].info;
            changed (index, bindings.set (which.id, maket::KeyChord::fromText (which.defaultValue)));
        };
        addChildComponent (*row.toDefault);
        rows.push_back (std::move (row));
    }

    allToDefault.setButtonText ("All back to the defaults");
    allToDefault.setWantsKeyboardFocus (false);
    allToDefault.onClick = [this]
    {
        bindings.resetAll();
        changed (-1, juce::Result::ok());
    };
    addAndMakeVisible (allToDefault);

    showFileButton.setButtonText ("Show in Finder");
    showFileButton.setWantsKeyboardFocus (false);
    showFileButton.onClick = [this]
    {
        if (bindings.getFile().existsAsFile())  bindings.getFile().revealToUser();
        else                                    bindings.getFile().getParentDirectory().revealToUser();
    };
    addAndMakeVisible (showFileButton);

    // Stage 4c.2: when a key does something else than its row says, this list shows what came in and which way.
    copyLogButton.setButtonText ("Copy the key log");
    copyLogButton.setTooltip ("The last 200 key presses Maket got and the commands that ran, with the way they came (taken by Maket, or from the menu bar). To paste where a key that misbehaves is reported.");
    copyLogButton.setWantsKeyboardFocus (false);
    copyLogButton.onClick = [this]
    {
        juce::SystemClipboard::copyTextToClipboard (keylog::text());
        setNotice ("The key log is on the clipboard (" + juce::String (keylog::lines().size()) + " lines).");
    };
    addAndMakeVisible (copyLogButton);
}

void KeysPage::setNotice (const juce::String& text)
{
    notice = text;
    repaint();
}

int KeysPage::getHeightFor (int) const
{
    int height = top;
    for (const auto& row : rows)
        height += rowHeight + (row.firstOfGroup ? headingHeight : 0);
    return height + 60;
}

void KeysPage::layout()
{
    const int right = juce::jmin (getWidth() - margin, margin + 980);
    int y = top;
    for (size_t i = 0; i < rows.size(); ++i)
    {
        auto& row = rows[i];
        if (row.firstOfGroup) y += headingHeight;
        row.bounds = { margin, y, right - margin, rowHeight };
        row.box = juce::Rectangle<int> (right - defaultWidth - 10 - boxWidth, y + 3, boxWidth, rowHeight - 6);
        row.toDefault->setBounds (right - defaultWidth, y + 3, defaultWidth, rowHeight - 6);
        row.toDefault->setVisible (! bindings.isDefault (row.info->id));
        y += rowHeight;
    }
    neededHeight = y;
    allToDefault.setBounds (right - 190, 30, 190, 26);
    fileArea = { margin, 138, right - margin - 130, 22 };
    showFileButton.setBounds (right - 120, 136, 120, 24);
    copyLogButton.setBounds (right - 120 - 8 - 140, 136, 140, 24);
    noticeArea = { margin, 112, right - margin, 22 };
    allToDefault.setEnabled (bindings.numChanged() > 0);
}

void KeysPage::resized()
{
    layout();
}

void KeysPage::changed (int row, const juce::Result& result)
{
    stopWaiting();
    problemRow = result.failed() ? row : -1;
    problem = result.getErrorMessage();
    if (result.wasOk())
    {
        const auto saved = bindings.save();
        if (saved.failed()) notice = saved.getErrorMessage();
        if (onChanged) onChanged();
    }
    layout();
    repaint();
}

void KeysPage::stopWaiting()
{
    if (waiting < 0) return;
    waiting = -1;
    repaint();
}

void KeysPage::focusLost (FocusChangeType)
{
    stopWaiting();
}

void KeysPage::mouseDown (const juce::MouseEvent& e)
{
    for (size_t i = 0; i < rows.size(); ++i)
    {
        const auto& row = rows[i];
        if (row.bounds.contains (e.getPosition()) && onRowSelected) onRowSelected (*row.info);
        if (! row.box.contains (e.getPosition())) continue;

        if (row.info->kind == maket::BindingKind::mouse)
        {
            // A mouse gesture: the added keys held at this click are its new keys.
            stopWaiting();
            maket::KeyChord chord;
            chord.mods = keys::addedKeys (e.mods);
            if (chord.mods == 0)
            {
                problemRow = (int) i;
                problem = juce::String::fromUTF8 ("Hold the added keys you want for this gesture (\xe2\x8c\x98, \xe2\x8c\xa5, \xe2\x8c\x83, \xe2\x87\xa7) and click here.");
                repaint();
                return;
            }
            changed ((int) i, bindings.set (row.info->id, chord));
            return;
        }

        if (waiting == (int) i)
        {
            // A second click while it waits: the command is left without a key.
            changed ((int) i, bindings.set (row.info->id, maket::KeyChord()));
            return;
        }
        waiting = (int) i;
        problemRow = -1;
        problem.clear();
        grabKeyboardFocus();
        repaint();
        return;
    }
    stopWaiting();
}

bool KeysPage::keyPressed (const juce::KeyPress& key)
{
    if (waiting < 0) return false;
    const auto chord = keys::chordOf (key);
    if (chord.key.isEmpty()) return true;           // not a key of its own: go on waiting
    const int row = waiting;
    changed (row, bindings.set (rows[(size_t) row].info->id, chord));
    return true;
}

void KeysPage::paint (juce::Graphics& g)
{
    g.fillAll (Theme::background);

    const int right = juce::jmin (getWidth() - margin, margin + 980);
    g.setColour (Theme::text);
    g.setFont (Theme::font (22.0f, true));
    g.drawText ("Keys and mouse", margin, 26, 400, 30, juce::Justification::centredLeft, true);
    g.setColour (Theme::textMuted);
    g.setFont (Theme::font (13.0f));
    {
        juce::AttributedString intro;
        intro.setLineSpacing (3.0f);
        intro.append (juce::String::fromUTF8 ("A key: click it, then press the new key; a second click instead leaves the command without a key. "
                                              "A mouse gesture: hold the added keys you want (\xe2\x8c\x98, \xe2\x8c\xa5, \xe2\x8c\x83, \xe2\x87\xa7) and click its keys. "
                                              "A click on a row shows the whole of its description in the inspector. "
                                              "The small names (K12, M15) are the rows of the list of bach's commands."),
                      Theme::font (13.0f), Theme::textMuted);
        juce::TextLayout layout;
        layout.createLayout (intro, (float) juce::jmax (200, right - margin - 220));
        layout.draw (g, juce::Rectangle<float> ((float) margin, 60.0f, (float) juce::jmax (200, right - margin - 220), 50.0f));
    }
    if (notice.isNotEmpty())
    {
        g.setColour (Theme::warning);
        g.drawText (notice, noticeArea, juce::Justification::centredLeft, true);
    }
    g.setColour (Theme::textMuted);
    g.setFont (Theme::font (12.0f));
    g.drawText ("Kept in  " + maket::Settings::withHome (bindings.getFile().getParentDirectory()) + "/" + bindings.getFile().getFileName() + (bindings.numChanged() == 0 ? "   (nothing changed: the file holds no keys)" : "   (" + juce::String (bindings.numChanged()) + " changed)"),
                fileArea, juce::Justification::centredLeft, true);

    const auto clip = g.getClipBounds();
    for (size_t i = 0; i < rows.size(); ++i)
    {
        const auto& row = rows[i];
        const auto& info = *row.info;
        if (row.firstOfGroup)
        {
            const juce::Rectangle<int> heading (margin, row.bounds.getY() - headingHeight, right - margin, headingHeight);
            if (heading.intersects (clip))
            {
                g.setColour (Theme::text);
                g.setFont (Theme::font (14.0f, true));
                g.drawText (juce::String::fromUTF8 (info.group), heading.withTrimmedTop (10), juce::Justification::centredLeft, true);
                g.setColour (Theme::line);
                g.fillRect (heading.getX(), heading.getBottom() - 1, heading.getWidth(), 1);
            }
        }
        if (! row.bounds.expanded (0, 20).intersects (clip)) continue;

        const bool isMouse = info.kind == maket::BindingKind::mouse;
        const bool isChanged = ! bindings.isDefault (info.id);
        auto text = row.bounds.withRight (row.box.getX() - 12);

        // The row of bach's list, small, at the right of the text.
        g.setFont (Theme::font (11.0f));
        g.setColour (Theme::textMuted.withAlpha (0.7f));
        g.drawText (info.row, text.removeFromRight (40), juce::Justification::centredRight, true);

        g.setFont (Theme::font (13.5f));
        g.setColour (Theme::text);
        const auto label = juce::String::fromUTF8 (info.label);
        const int labelWidth = juce::jmin (text.getWidth(), juce::roundToInt (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), label)) + 12);
        g.drawText (label, text.removeFromLeft (labelWidth), juce::Justification::centredLeft, true);
        g.setFont (Theme::font (12.0f));
        g.setColour (Theme::textMuted);
        g.drawText (isMouse ? juce::String::fromUTF8 (info.target) : juce::String::fromUTF8 (info.help), text, juce::Justification::centredLeft, true);

        // The key itself, in a box that can be clicked.
        const bool waits = waiting == (int) i;
        g.setColour (waits ? Theme::accent.withAlpha (0.18f) : Theme::panel2);
        g.fillRoundedRectangle (row.box.toFloat(), 4.0f);
        g.setColour (waits ? Theme::accent : Theme::lineStrong);
        g.drawRoundedRectangle (row.box.toFloat().reduced (0.5f), 4.0f, 1.0f);
        const auto chord = bindings.get (info.id);
        g.setFont (waits ? Theme::font (11.5f) : Theme::font (14.0f, isChanged));
        g.setColour (waits ? Theme::accent : chord.isEmpty() ? Theme::textMuted : isChanged ? Theme::accent : Theme::text);
        g.drawText (waits ? juce::String::fromUTF8 ("press the key \xc2\xb7 click: none") : chord.isEmpty() ? juce::String ("no key") : chord.toDisplay() + (isMouse ? "  + mouse" : ""),
                    row.box, juce::Justification::centred, true);

        if ((int) i == problemRow && problem.isNotEmpty())
        {
            // What was refused, over the help text of the row.
            auto where = row.bounds.withRight (row.box.getX() - 12).withTrimmedLeft (labelWidth);
            g.setColour (Theme::background);
            g.fillRect (where);
            g.setColour (Theme::warning);
            g.setFont (Theme::font (12.0f));
            g.drawText (problem, where, juce::Justification::centredLeft, true);
        }
    }
}
