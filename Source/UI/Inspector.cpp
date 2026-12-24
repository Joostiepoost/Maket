// Inspector.cpp

#include "Inspector.h"
#include "Tabs.h"
#include "Theme.h"

namespace
{
    constexpr int fieldsTop = 14 + 22 + 18 + 12 + 1 + 12 + 18 + 24 + 10;      // under the heading, the kind and the name (see paint)
    constexpr int labelHeight = 16, valueHeight = 24, fieldGap = 7;
}

Inspector::Inspector()
{
    setOpaque (true);
    setWantsKeyboardFocus (true);

    editor.setFont (Theme::font (13.0f));
    editor.setSelectAllWhenFocused (true);
    editor.setEscapeAndReturnKeysConsumed (true);
    editor.onReturnKey = [this] { endEditing (true); if (problem.isEmpty() && isShowing()) grabKeyboardFocus(); };
    editor.onEscapeKey = [this] { endEditing (false); if (isShowing()) grabKeyboardFocus(); };
    // (The field tells of a lost focus a moment later: by then it may be open again on the next value, after Tab.)
    editor.onFocusLost = [this] { if (! editor.hasKeyboardFocus (true)) endEditing (true); };
    editor.addKeyListener (&tabCatcher);
    addChildComponent (editor);
}

// --- Fields (stage 4a) ------------------------------------------------------------

void Inspector::showFields (const void* newOwner, const juce::String& kind, const juce::String& name, std::vector<Field> newFields, const juce::String& note)
{
    // What is being typed belongs to the fields that go: it is dropped, not taken over into the new element.
    if (editing >= 0)
    {
        const bool hadKeys = editor.hasKeyboardFocus (true);
        editing = -1;
        editor.setVisible (false);
        if (hadKeys && isShowing()) grabKeyboardFocus();
    }
    owner = newOwner;
    hasDetail = false;
    hasFields = true;
    detailKind = kind;
    detailName = name;
    fields = std::move (newFields);
    fieldsNote = note;
    if (problemField >= (int) fields.size()) { problemField = -1; problem.clear(); }
    layoutFields();
    repaint();
}

void Inspector::release (const void* goingOwner)
{
    if (owner != goingOwner) return;
    owner = nullptr;
    onKey = nullptr;
    clearDetail();
}

void Inspector::layoutFields()
{
    // Stage 14b: the fields are laid out at their full height (not squeezed into the panel) and moved up by what the wheel asked.
    int height = 0;
    for (size_t i = 0; i < fields.size(); ++i) height += labelHeight + valueHeight + fieldGap + ((int) i == problemField ? 30 : 0);
    int noteHeight = 0;
    if (fieldsNote.isNotEmpty() && getWidth() > 40)
    {
        juce::AttributedString text;
        text.setLineSpacing (3.0f);
        text.append (fieldsNote, Theme::font (12.0f), Theme::textMuted);
        juce::TextLayout layout;
        layout.createLayout (text, (float) (getWidth() - 32));
        noteHeight = juce::roundToInt (layout.getHeight()) + 6;
    }
    fieldsBottom = fieldsTop + height + noteHeight + 14;
    scrolled = juce::jlimit (0, juce::jmax (0, fieldsBottom - getHeight()), scrolled);

    valueBounds.clear();
    int y = fieldsTop - scrolled;
    for (size_t i = 0; i < fields.size(); ++i)
    {
        y += labelHeight;
        valueBounds.push_back ({ 16, y, juce::jmax (0, getWidth() - 32), valueHeight });
        y += valueHeight + fieldGap + ((int) i == problemField ? 30 : 0);
    }
    if (editing >= 0 && editing < (int) valueBounds.size()) editor.setBounds (valueBounds[(size_t) editing]);
}

void Inspector::resized()
{
    layoutFields();
}

void Inspector::showField (int field)
{
    if (field < 0 || field >= (int) valueBounds.size()) return;
    const auto box = valueBounds[(size_t) field];
    if (box.getY() - labelHeight < fieldsTop)       scrolled -= fieldsTop - (box.getY() - labelHeight);
    else if (box.getBottom() + 8 > getHeight())     scrolled += box.getBottom() + 8 - getHeight();
    else return;
    layoutFields();
}

void Inspector::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (! hasFields || fieldsBottom <= getHeight()) { juce::Component::mouseWheelMove (e, wheel); return; }
    if (editing >= 0) endEditing (true);            // what is being typed is taken over first: its box would move away under it
    scrolled -= juce::roundToInt (wheel.deltaY * 240.0f);
    layoutFields();
    repaint();
}

void Inspector::takeKeys()
{
    if (isShowing()) grabKeyboardFocus();
    repaint();
}

void Inspector::beginEditing (int field)
{
    if (field < 0 || field >= (int) fields.size() || ! fields[(size_t) field].commit) return;
    if (editing >= 0) endEditing (true);
    if (field >= (int) fields.size() || ! fields[(size_t) field].commit) return;       // the fields may have been filled anew
    editing = field;
    problemField = -1;
    problem.clear();
    layoutFields();
    showField (field);
    editor.setText (fields[(size_t) field].value, juce::dontSendNotification);
    editor.setVisible (true);
    editor.grabKeyboardFocus();
    editor.selectAll();
    repaint();
}

void Inspector::endEditing (bool takeOver)
{
    if (editing < 0) return;
    const int field = editing;
    editing = -1;                       // first: taking the value over fills the fields anew
    editor.setVisible (false);
    const auto typed = editor.getText().trim();
    if (takeOver && field < (int) fields.size() && fields[(size_t) field].commit && typed != fields[(size_t) field].value)
    {
        const auto commit = fields[(size_t) field].commit;      // a copy: the call replaces `fields`
        const auto wrong = commit (typed);
        problem = wrong;
        problemField = wrong.isEmpty() ? -1 : field;
    }
    layoutFields();
    repaint();
}

void Inspector::editNextField()
{
    if (! hasFields) return;
    const int count = (int) fields.size();
    const int start = editing >= 0 ? editing : -1;
    for (int k = 1; k <= count; ++k)
    {
        const int i = (start + k + count) % count;
        if (fields[(size_t) i].commit) { beginEditing (i); return; }
    }
}

void Inspector::mouseDown (const juce::MouseEvent& e)
{
    if (hasFields)
        for (size_t i = 0; i < valueBounds.size(); ++i)
            if (valueBounds[i].contains (e.getPosition()) && e.y >= fieldsTop && fields[i].commit)
            {
                if (fields[i].choices.isEmpty()) { beginEditing ((int) i); return; }
                // Stage 4g.1: a list under the field.
                if (editing >= 0) endEditing (true);
                if (i >= fields.size()) return;
                juce::PopupMenu menu;
                for (int c = 0; c < fields[i].choices.size(); ++c) menu.addItem (c + 1, fields[i].choices[c], true, fields[i].choices[c] == fields[i].value
                                                                      || (fields[i].value.isNotEmpty() && fields[i].choices[c].startsWith (fields[i].value + " ")));
                const auto choices = fields[i].choices;
                const auto commit = fields[i].commit;
                juce::Component::SafePointer<Inspector> safe (this);
                const int index = (int) i;
                menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (valueBounds[i])),
                                    [safe, choices, commit, index] (int chosen)
                                    {
                                        if (chosen <= 0 || safe == nullptr) return;
                                        const auto wrong = commit (choices[chosen - 1]);        // (this fills the fields anew)
                                        if (safe == nullptr || wrong.isEmpty()) return;
                                        safe->problemField = index;
                                        safe->problem = wrong;
                                        safe->layoutFields();
                                        safe->repaint();
                                    });
                return;
            }
    takeKeys();
}

bool Inspector::keyPressed (const juce::KeyPress& key)
{
    return hasFields && editing < 0 && onKey && onKey (key);
}

// ----------------------------------------------------------------------------------

void Inspector::setTab (int tabIndex)
{
    if (tabIndex == tab) return;
    tab = tabIndex;
    hasDetail = false;
    hasFields = false;
    endEditing (false);
    repaint();
}

void Inspector::showDetail (const juce::String& kind, const juce::String& name,
                            const juce::StringPairArray& labelledLines)
{
    hasDetail = true;
    hasFields = false;
    endEditing (false);
    detailKind = kind;
    detailName = name;
    detailLines = labelledLines;
    repaint();
}

void Inspector::clearDetail()
{
    if (! hasDetail && ! hasFields) return;
    hasDetail = false;
    hasFields = false;
    endEditing (false);
    repaint();
}

void Inspector::paint (juce::Graphics& g)
{
    g.fillAll (Theme::panel);
    g.setColour (Theme::line);
    g.fillRect (0, 0, 1, getHeight());

    const auto& info = Tabs::info (tab);
    auto area = getLocalBounds().reduced (16, 14);

    // With the keys in the inspector (stage 4a) its heading says so, and its edge is marked.
    const bool keys = hasKeyboardFocus (true);
    if (keys)
    {
        g.setColour (Theme::accent);
        g.fillRect (0, 0, 2, getHeight());
    }
    g.setColour (Theme::text);
    g.setFont (Theme::font (14.0f, true));
    {
        auto heading = area.removeFromTop (22);
        g.drawText ("Inspector", heading, juce::Justification::centredLeft, true);
        if (keys && hasFields)
        {
            g.setColour (Theme::accent);
            g.setFont (Theme::font (11.5f));
            g.drawText ("has the keys", heading, juce::Justification::centredRight, true);
        }
    }

    g.setColour (Theme::textMuted);
    g.setFont (Theme::font (12.0f));
    g.drawText (info.name, area.removeFromTop (18), juce::Justification::centredLeft, true);

    area.removeFromTop (12);
    g.setColour (Theme::line);
    g.fillRect (area.removeFromTop (1));
    area.removeFromTop (12);

    juce::AttributedString body;
    body.setLineSpacing (3.0f);

    if (hasFields)
    {
        g.setColour (Theme::textMuted);
        g.setFont (Theme::font (12.0f));
        g.drawText (detailKind, area.removeFromTop (18), juce::Justification::centredLeft, true);
        g.setColour (Theme::text);
        g.setFont (Theme::font (15.0f, true));
        g.drawText (detailName, area.removeFromTop (24), juce::Justification::centredLeft, true);

        // Stage 14b: the fields may be moved up by the wheel; they stay under the heading.
        g.saveState();
        g.reduceClipRegion (0, fieldsTop, getWidth(), juce::jmax (0, getHeight() - fieldsTop));
        int bottom = fieldsTop - scrolled;
        for (size_t i = 0; i < fields.size() && i < valueBounds.size(); ++i)
        {
            const auto box = valueBounds[i];
            g.setColour (Theme::textMuted);
            g.setFont (Theme::font (12.0f));
            g.drawText (fields[i].label, box.withY (box.getY() - labelHeight).withHeight (labelHeight), juce::Justification::centredLeft, true);
            if (fields[i].commit)
            {
                // A value that can be typed stands in a box.
                g.setColour (Theme::background);
                g.fillRoundedRectangle (box.toFloat(), 3.0f);
                g.setColour (Theme::line);
                g.drawRoundedRectangle (box.toFloat().reduced (0.5f), 3.0f, 1.0f);
            }
            g.setColour (Theme::text);
            g.setFont (Theme::font (13.0f));
            if ((int) i != editing)
                g.drawText (fields[i].value, fields[i].commit ? box.reduced (6, 0) : box, juce::Justification::centredLeft, true);
            bottom = box.getBottom() + fieldGap;
            if ((int) i == problemField)
            {
                g.setColour (Theme::warning);
                g.setFont (Theme::font (11.5f));
                g.drawFittedText (problem, box.withY (box.getBottom() + 2).withHeight (28), juce::Justification::topLeft, 2);
                bottom += 30;
            }
        }
        if (fieldsNote.isNotEmpty())
        {
            body.append (fieldsNote, Theme::font (12.0f), Theme::textMuted);
            juce::TextLayout noteLayout;
            noteLayout.createLayout (body, (float) (getWidth() - 32));
            noteLayout.draw (g, juce::Rectangle<float> (16.0f, (float) (bottom + 6), (float) (getWidth() - 32), noteLayout.getHeight() + 4.0f));
        }
        g.restoreState();
        if (fieldsBottom > getHeight())
        {
            // Where one is among the fields.
            const float room = (float) (getHeight() - fieldsTop), all = (float) (fieldsBottom - fieldsTop);
            const float length = juce::jmax (24.0f, room * room / all);
            const float at = (float) fieldsTop + (room - length) * (float) scrolled / juce::jmax (1.0f, all - room);
            g.setColour (Theme::textMuted.withAlpha (0.45f));
            g.fillRoundedRectangle ((float) getWidth() - 6.0f, at, 3.0f, length, 1.5f);
        }
        return;
    }
    else if (hasDetail)
    {
        // What is selected: its kind, its name, then label and value pairs.
        g.setColour (Theme::textMuted);
        g.setFont (Theme::font (12.0f));
        g.drawText (detailKind, area.removeFromTop (18), juce::Justification::centredLeft, true);

        g.setColour (Theme::text);
        g.setFont (Theme::font (15.0f, true));
        g.drawText (detailName, area.removeFromTop (24), juce::Justification::centredLeft, true);

        area.removeFromTop (8);

        const auto& labels = detailLines.getAllKeys();
        const auto& texts  = detailLines.getAllValues();
        for (int i = 0; i < labels.size(); ++i)
        {
            if (labels[i].isNotEmpty())
                body.append (labels[i] + "\n", Theme::font (12.0f), Theme::textMuted);
            body.append (texts[i] + (i + 1 < labels.size() ? "\n\n" : ""), Theme::font (13.0f), Theme::text);
        }
    }
    else
    {
        g.setColour (Theme::textMuted);
        g.setFont (Theme::font (13.0f));
        g.drawText ("Nothing is selected.", area.removeFromTop (20), juce::Justification::centredLeft, true);

        area.removeFromTop (10);

        // What it will show in this tab; the text wraps to the panel.
        body.append ("What comes here in this tab\n", Theme::font (12.0f), Theme::textMuted);
        body.append (info.inspectorShows, Theme::font (13.0f), Theme::text);
    }

    juce::TextLayout layout;
    layout.createLayout (body, (float) area.getWidth());
    layout.draw (g, area.toFloat());
}
