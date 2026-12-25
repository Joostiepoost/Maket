// InstrumentsPage.cpp — see InstrumentsPage.h.

#include "InstrumentsPage.h"
#include <utility>
#include "Theme.h"
#include "../Engine/OpenEngine.h"

namespace
{
    constexpr int margin = 28, rowHeight = 30, headHeight = 26, introHeight = 276, playerHeight = 30;
    const char* const heads[] = { "Name", "Engine", "Plays on", "Notes / level", "Exact pitch", "Used by", "" };      // (one column for both: an instrument has the one or the other)

    using maket::slots::VoiceEngine;
    bool hasLevel (VoiceEngine e)        { return e == VoiceEngine::synth || e == VoiceEngine::soundfont; }
}

InstrumentsPage::InstrumentsPage()
{
    setOpaque (true);
    addButton.setButtonText (juce::String::fromUTF8 ("Add an instrument\xe2\x80\xa6"));
    addButton.onClick = [this] { addInstrument(); };
    addAndMakeVisible (addButton);

    // Stage 8a: the plugins of this computer.
    lookButton.onClick = [this]
    {
        const bool looking = lookingProgress && lookingProgress().isNotEmpty();
        if (looking)                { if (stopLooking) stopLooking(); }
        else if (lookForPlugins)    lookForPlugins (false);
        startTimer (250);
        updatePluginButtons();
    };
    leftOutButton.onClick = [this] { if (lookForPlugins) lookForPlugins (true); startTimer (250); updatePluginButtons(); };
    loadButton.setButtonText ("Load this project's plugins");
    loadButton.onClick = [this] { if (loadHeldPlugins) loadHeldPlugins(); startTimer (250); refresh(); };
    for (auto* b : { &lookButton, &leftOutButton, &loadButton }) addAndMakeVisible (b);
}

void InstrumentsPage::timerCallback()
{
    const bool busy = (lookingProgress && lookingProgress().isNotEmpty()) || (pluginsLoading && pluginsLoading());
    updatePluginButtons();
    // Stage 8c.3: a dial that was turned in the plugin's window becomes the place the waiting curve goes to.
    if (learningFor.isNotEmpty() && takeTurnedDial)
        if (const auto turned = takeTurnedDial (learningThrough); turned.first.isNotEmpty())
        {
            auto route = learningRoute;
            const auto instrument = learningFor;
            const bool wasDial = route.kind == maket::PlayRoute::dial;
            route.kind = maket::PlayRoute::dial;
            route.dialId = turned.first;
            route.dialName = turned.second;
            if (! wasDial) { route.from = 0.0; route.to = 100.0; }
            stopLearning();
            if (auto* p = project ? project() : nullptr)
                done (p->setInstrumentRoute (instrument, route), "Slot " + juce::String (route.slot) + " of \"" + instrument + "\" turns the plugin's dial \"" + route.dialName + "\". From the next Play.");
        }
    repaint();
    if (! busy && learningFor.isEmpty()) stopTimer();
}

void InstrumentsPage::startLearning (const maket::PlayRoute& route)
{
    const auto* r = chosenRow();
    if (r == nullptr) return;
    stopLearning();
    learningFor = r->name;
    learningThrough = r->plugin.isNotEmpty() ? r->name : r->pluginOf;
    learningRoute = route;
    if (listenForDial) listenForDial (learningThrough, true);
    if (showPluginWindow) showPluginWindow (learningThrough);
    notice = "Turn the dial you mean in the plugin's window: slot " + juce::String (route.slot) + " of \"" + learningFor + "\" will go to it.";
    noticeIsProblem = false;
    startTimer (150);
    repaint();
}

void InstrumentsPage::stopLearning()
{
    if (learningFor.isNotEmpty() && listenForDial) listenForDial (learningThrough, false);
    learningFor.clear();
    learningThrough.clear();
}

juce::Rectangle<int> InstrumentsPage::pluginsLine() const
{
    return { margin, addButton.getBottom() + 22, juce::jmin (getWidth() - 2 * margin, 860), 28 };
}

void InstrumentsPage::updatePluginButtons()
{
    const bool looking = lookingProgress && lookingProgress().isNotEmpty();
    const int leftOut = pluginsLeftOut ? pluginsLeftOut().size() : 0;
    lookButton.setButtonText (looking ? "Stop looking" : "Look for plugins");
    lookButton.setEnabled (inProject || looking);
    leftOutButton.setButtonText ("Look again at the " + juce::String (leftOut) + " left out");
    leftOutButton.setVisible (leftOut > 0 && ! looking);
    loadButton.setVisible (pluginsHeld && pluginsHeld());
    const auto line = pluginsLine();
    lookButton.setBounds (line.getX(), line.getY(), 150, 28);
    leftOutButton.setBounds (line.getX() + 160, line.getY(), 220, 28);
    loadButton.setBounds (line.getX(), line.getBottom() + 34, 220, 28);
}

void InstrumentsPage::refresh()
{
    auto* p = project ? project() : nullptr;
    inProject = p != nullptr && p->isOpen();
    rows = inProject ? p->getInstruments() : std::vector<maket::Project::Instrument>();
    // Stage 8c.1: the panel shows the instrument on VSTi/MIDI that was clicked last; the first one until then.
    if (chosenRow() == nullptr)
    {
        shownInstrument.clear();
        for (const auto& r : rows)
            if (r.engine == VoiceEngine::midi) { shownInstrument = r.name; break; }
    }
    addButton.setEnabled (inProject);
    if (getWidth() > 0 && getHeight() < getHeightFor (getWidth())) setSize (getWidth(), getHeightFor (getWidth()));       // (the panel of the curves grows with its lines)
    resized();
    if ((lookingProgress && lookingProgress().isNotEmpty()) || (pluginsLoading && pluginsLoading())) startTimer (250);
    repaint();
}

namespace
{
    /** "ch 3", or "ch 2-5" for an instrument that uses a row of channels (stage 8b.1). */
    juce::String channelsOf (const maket::Project::Instrument& r)
    {
        const int count = r.pitch.numChannels();
        return count > 1 ? "ch " + juce::String (r.channel) + juce::String::fromUTF8 ("\xe2\x80\x93") + juce::String (r.channel + count - 1) : "ch " + juce::String (r.channel);
    }

    juce::String semitones (double range)
    {
        return juce::String::fromUTF8 ("\xc2\xb1") + (std::abs (range - std::round (range)) < 1.0e-6 ? juce::String (juce::roundToInt (range)) : juce::String (range, 1));
    }

    /** What a controller usually is, for the few that have a use everyone knows. */
    juce::String controllerName (int number)
    {
        switch (number)
        {
            case 1:     return " (modulation)";
            case 2:     return " (breath)";
            case 7:     return " (volume)";
            case 10:    return " (pan)";
            case 11:    return " (expression)";
            case 64:    return " (sustain pedal)";
            case 74:    return " (brightness; MPE's third dimension)";
            default:    return {};
        }
    }

    /** An instrument's way of getting its exact pitch, in a few words for its row. */
    juce::String pitchInWords (const maket::PlayPitch& pitch)
    {
        switch (pitch.way)
        {
            case maket::PlayPitch::oneChannel:      return "bend, " + semitones (pitch.bendRange);
            case maket::PlayPitch::fixedChannels:   return "fixed: " + maket::midi::deviationsText (pitch.deviations) + (pitch.sendFixedBends ? juce::String() : juce::String (", no bends"));
            case maket::PlayPitch::fromLane:        return "by hand, slot " + juce::String (pitch.lane) + ", " + semitones (pitch.bendRange);
            case maket::PlayPitch::perDeviation:    return (pitch.mpe ? juce::String ("MPE, ") : juce::String ("a row, ")) + semitones (pitch.bendRange);     // stage 8b.2
            default:                                return "nearest key";
        }
    }
}

int InstrumentsPage::tableTop() const                   { return margin + introHeight; }
int InstrumentsPage::getHeightFor (int) const           { return soundLeadLine().getBottom() + 40; }

int InstrumentsPage::soundsTop() const                  { return routesTop() + 56 + 26 * ((int) routesShown().size() + 1) + 34; }

juce::Rectangle<int> InstrumentsPage::soundCell (int line, int column) const
{
    const int widths[] = { 150, 480, 40 };
    int x = margin;
    for (int c = 0; c < column; ++c) x += widths[c];
    return { x, soundsTop() + 56 + 26 * line, widths[column], 26 };
}

juce::Rectangle<int> InstrumentsPage::soundLeadLine() const
{
    const auto* r = chosenRow();
    return { margin, soundsTop() + 56 + 26 * ((r != nullptr ? (int) r->sounds.list.size() : 0) + 1) + 8, 330, 26 };
}

juce::Rectangle<int> InstrumentsPage::soundCopyLine() const     { return soundLeadLine().translated (340, 0); }

const maket::Project::Instrument* InstrumentsPage::chosenRow() const
{
    for (const auto& r : rows)
        if (r.engine == VoiceEngine::midi && r.name == shownInstrument && shownInstrument.isNotEmpty()) return &r;
    return nullptr;
}

std::vector<maket::PlayRoute> InstrumentsPage::routesShown() const
{
    const auto* r = chosenRow();
    return r != nullptr ? maket::midi::routesWith (r->routes) : std::vector<maket::PlayRoute>();
}

int InstrumentsPage::routesTop() const                  { return tableTop() + headHeight + rowHeight * (int) rows.size() + 190; }

juce::Rectangle<int> InstrumentsPage::routeCell (int line, int column) const
{
    const int widths[] = { 150, 330, 150, 40 };
    int x = margin;
    for (int c = 0; c < column; ++c) x += widths[c];
    return { x, routesTop() + 56 + 26 * line, widths[column], 26 };
}

juce::Rectangle<int> InstrumentsPage::cell (int row, int column) const
{
    const int width = juce::jmin (getWidth() - 2 * margin, 1000);
    const int widths[] = { width * 17 / 100, width * 10 / 100, width * 21 / 100, width * 19 / 100, width * 17 / 100, width * 12 / 100, width * 4 / 100 };
    int x = margin;
    for (int c = 0; c < column; ++c) x += widths[c];
    return { x, tableTop() + headHeight + row * rowHeight, widths[column], rowHeight };
}

bool InstrumentsPage::canChange (int row, int column) const
{
    if (row < 0 || row >= (int) rows.size()) return false;
    const auto& r = rows[(size_t) row];
    return column == name || column == takeAway || (column == playsOn && (r.engine == VoiceEngine::conTimbre || r.engine == VoiceEngine::midi))
           || (r.engine == VoiceEngine::open && (column == playsOn || column == level || column == pitch))       // stage 15c: one box for all of it
           || (column == level && (hasLevel (r.engine) || r.engine == VoiceEngine::conTimbre || (r.engine == VoiceEngine::midi && r.plugin.isNotEmpty())))
           || (column == pitch && r.engine == VoiceEngine::midi);
}

juce::Rectangle<int> InstrumentsPage::playerLine() const
{
    return { margin, tableTop() - playerHeight - 6, juce::jmin (getWidth() - 2 * margin, 860), playerHeight };
}

void InstrumentsPage::resized()
{
    addButton.setBounds (margin, tableTop() + headHeight + rowHeight * (int) rows.size() + 14, 190, 28);
    updatePluginButtons();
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
                                  "(Maket 1 to 4, which other programs find among their MIDI inputs) or a port of this computer; or it plays through a plugin that runs inside Maket, with a level of its own, on a channel you choose; several instruments can play through one plugin, each on its channel. \"Exact pitch\" says how its quarter tones and glides are made: click it. Without a port or a plugin it is silent. An instrument on the open engine sends every note as one OSC message to a patch of your own: click its \"Plays on\" for the computer and the port the patch listens on, for what the message carries, and for what else the patch hears (the transport, a curve as a stream of values); without an address it is silent. The list looks after itself: a voice with a new name gets an instrument when its snippet is kept, "
                                  "and an instrument that Maket made goes when no voice plays on it any more. What is added or changed here stays until it is taken away. "
                                  "Click a name, a number, \"by number\" or a level to change it (the voices follow a new name); the cross takes an instrument away.")
        : juce::String ("Open a project: its instruments are listed here.");
    g.drawFittedText (intro, area.withY (margin + 28).withHeight (introHeight - 36 - playerHeight - 6).withWidth (juce::jmin (area.getWidth(), 860)), juce::Justification::topLeft, 13, 1.0f);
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
        if (rows[(size_t) row].engine == VoiceEngine::midi && rows[(size_t) row].name == shownInstrument)       // stage 8c.1: the one whose curves are shown below
        {
            g.setColour (Theme::accent);
            g.fillRect (cell (row, name).withWidth (3));
        }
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
        else if (r.engine == VoiceEngine::midi && r.plugin.isNotEmpty())       // stage 8a: a plugin inside Maket
        {
            const auto status = pluginStatus ? pluginStatus (r.name) : PluginStatus();
            text (playsOn, r.plugin + ", " + channelsOf (r), status.loaded ? Theme::text : Theme::textMuted);       // (its channel: stage 8a.1; its row: 8b.1)
            if (status.words.isNotEmpty())                      text (level, status.words, status.canTryAgain ? Theme::warning : Theme::textMuted);
            else if (r.level > maket::Project::noLevel + 1.0)   text (level, juce::String (r.level, 1) + " dB", Theme::accent);
            else                                                text (level, "0.0 dB", Theme::textMuted);
        }
        else if (r.engine == VoiceEngine::midi && r.pluginOf.isNotEmpty())     // stage 8a.1: through another instrument's plugin
        {
            const auto status = pluginStatus ? pluginStatus (r.pluginOf) : PluginStatus();
            text (playsOn, "plugin of " + r.pluginOf + ", " + channelsOf (r), status.loaded ? Theme::text : Theme::textMuted);
            text (level, status.words.isNotEmpty() ? status.words : "level: with " + r.pluginOf, Theme::textMuted);
        }
        else if (r.engine == VoiceEngine::midi)             // stage 8d
        {
            const auto problem = r.port.isNotEmpty() && midiPortProblem ? midiPortProblem (r.port) : juce::String();
            text (playsOn, r.port.isEmpty() ? juce::String ("no port or plugin yet") : r.port + ", " + channelsOf (r), r.port.isEmpty() ? Theme::textMuted : Theme::text);
            if (problem.isNotEmpty()) text (level, problem, Theme::textMuted);
        }
        else if (r.engine == VoiceEngine::open)             // stage 15c
        {
            text (playsOn, maket::openEngine::placeInWords (r.open), r.open.isSet() ? Theme::text : Theme::textMuted);
            // What its messages carry, over the two columns to the right of it.
            const auto delay = std::abs (r.open.delay) < 0.05 ? juce::String()
                             : ", " + juce::String (std::abs (r.open.delay), std::abs (r.open.delay - std::round (r.open.delay)) < 0.05 ? 0 : 1) + (r.open.delay > 0.0 ? " ms later" : " ms earlier");
            // Stage 15d: what else its patch hears, said only where it is not the usual (the transport, no streams).
            juce::StringArray streamed;
            for (int n = 1; n <= maket::slots::Plan::lastSlot; ++n) if (r.open.streams (n)) streamed.add (juce::String (n));
            const auto more = juce::String (r.open.transport ? "" : ", notes only")
                            + (streamed.isEmpty() ? juce::String() : juce::String (streamed.size() == 1 ? ", slot " : ", slots ") + streamed.joinIntoString (" ") + " as a stream");
            g.setColour (r.open.isSet() ? Theme::text : Theme::textMuted);
            g.drawText (r.open.address + ", voice " + juce::String (r.open.voice) + ", channel " + juce::String (r.open.channel) + delay + more,
                        cell (row, level).withRight (cell (row, pitch).getRight()).reduced (8, 0), juce::Justification::centredLeft, true);
        }
        else                                                text (playsOn, juce::String ("a later step"), Theme::textMuted);
        if (r.engine == VoiceEngine::midi)                  // stage 8b.1
        {
            if (r.overlaps.isNotEmpty())    text (pitch, "overlaps: " + r.overlaps, Theme::warning);
            else                            text (pitch, pitchInWords (r.pitch), r.pitch.way == maket::PlayPitch::nearestKey ? Theme::textMuted : Theme::text);
        }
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

    // Stage 8a: the plugins of this computer.
    {
        const auto line = pluginsLine();
        const auto progress = lookingProgress ? lookingProgress() : juce::String();
        const int found = pluginChoices ? (int) pluginChoices().size() : 0;
        const auto leftOut = pluginsLeftOut ? pluginsLeftOut() : juce::StringArray();
        g.setColour (Theme::textMuted);
        g.setFont (Theme::font (13.0f));
        const int textX = line.getX() + (leftOutButton.isVisible() ? 392 : 162);
        g.drawFittedText (progress.isNotEmpty() ? "Plugins: " + progress
                                                : "Instrument plugins found on this computer: " + juce::String (found)
                                                  + (found == 0 ? ". Looking takes a while the first time; each plugin is looked at in a helper, so one that crashes does not touch Maket." : "."),
                          juce::Rectangle<int> (textX, line.getY(), line.getRight() - textX, line.getHeight()), juce::Justification::centredLeft, 2, 1.0f);
        if (! leftOut.isEmpty() && progress.isEmpty())
            g.drawFittedText ("Left out: " + leftOut.joinIntoString ("; "), juce::Rectangle<int> (line.getX(), line.getBottom() + 2, line.getWidth(), 30), juce::Justification::topLeft, 2, 1.0f);
        if (loadButton.isVisible())
            g.drawText ("This project was opened without its plugins.", loadButton.getBounds().translated (232, 0).withWidth (400), juce::Justification::centredLeft);
    }

    // Stage 8c.1: the routing table of the instrument that is chosen.
    if (const auto* r = chosenRow())
    {
        const int top = routesTop();
        g.setColour (Theme::text);
        g.setFont (Theme::font (15.0f));
        g.drawText ("The curves of \"" + r->name + "\"", juce::Rectangle<int> (margin, top, 420, 22), juce::Justification::centredLeft);
        g.setColour (Theme::textMuted);
        g.setFont (Theme::font (13.0f));
        g.drawText ("Where each curve slot goes while a note sounds. Click another instrument on VSTi/MIDI in the list for its own; click a cell here to change it.",
                    juce::Rectangle<int> (margin, top + 24, juce::jmax (100, juce::jmin (getWidth() - 2 * margin, 1000)), 20), juce::Justification::centredLeft);
        const auto shown = routesShown();
        for (int line = 0; line <= (int) shown.size(); ++line)
        {
            if (line % 2 == 0) { g.setColour (Theme::panel.withAlpha (0.45f)); g.fillRect (routeCell (line, routeSlot).withRight (routeCell (line, routeTakeAway).getRight())); }
            const auto put = [&] (int column, const juce::String& words, juce::Colour colour)
            {
                g.setColour (colour);
                g.drawText (words, routeCell (line, column).reduced (8, 0), juce::Justification::centredLeft);
            };
            if (line == (int) shown.size()) { put (routeSlot, juce::String::fromUTF8 ("Add a lane\xe2\x80\xa6"), Theme::accent); continue; }
            const auto& route = shown[(size_t) line];
            const bool isBend = r->pitch.way == maket::PlayPitch::fromLane && r->pitch.lane == route.slot;
            put (routeSlot, "Slot " + juce::String (route.slot) + (route.slot > 3 ? " (lane)" : ""), Theme::text);
            if (learningFor == r->name && learningRoute.slot == route.slot)
                put (routeGoesTo, juce::String::fromUTF8 ("turn a dial in the plugin's window\xe2\x80\xa6 (click here to give up)"), Theme::accent);
            else if (isBend)                                            put (routeGoesTo, "the bend (see \"Exact pitch\")", Theme::textMuted);
            else if (route.kind == maket::PlayRoute::controller)        put (routeGoesTo, "controller " + juce::String (route.number) + controllerName (route.number), Theme::text);
            else if (route.kind == maket::PlayRoute::pressure)          put (routeGoesTo, "the channel's pressure", Theme::text);
            else if (route.kind == maket::PlayRoute::dial)              put (routeGoesTo, "the plugin's dial \"" + route.dialName + "\"", Theme::text);       // stage 8c.3
            else                                                        put (routeGoesTo, "nothing", Theme::textMuted);
            if (! isBend && route.kind != maket::PlayRoute::nothing)
                put (routeRange, juce::String (juce::roundToInt (route.from)) + " to " + juce::String (juce::roundToInt (route.to)) + (route.kind == maket::PlayRoute::dial ? " %" : ""), Theme::text);
            if (route.slot > 3) put (routeTakeAway, juce::String::fromUTF8 ("\xc3\x97"), Theme::textMuted);
        }
    }

    // Stage 8c.2: what the names in slot 1 send.
    if (const auto* r = chosenRow())
    {
        const int top = soundsTop();
        g.setColour (Theme::text);
        g.setFont (Theme::font (15.0f));
        g.drawText ("What slot 1 sends for \"" + r->name + "\"", juce::Rectangle<int> (margin, top, 520, 22), juce::Justification::centredLeft);
        g.setColour (Theme::textMuted);
        g.setFont (Theme::font (13.0f));
        g.drawText ("A name you write in slot 1 of a note (key T), and what it sends just before that note. It lasts until a note says another name.",
                    juce::Rectangle<int> (margin, top + 24, juce::jmax (100, juce::jmin (getWidth() - 2 * margin, 1000)), 20), juce::Justification::centredLeft);
        const int count = (int) r->sounds.list.size();
        for (int line = 0; line <= count; ++line)
        {
            if (line % 2 == 0) { g.setColour (Theme::panel.withAlpha (0.45f)); g.fillRect (soundCell (line, soundName).withRight (soundCell (line, soundTakeAway).getRight())); }
            const auto put = [&] (int column, const juce::String& words, juce::Colour colour)
            {
                g.setColour (colour);
                g.drawText (words, soundCell (line, column).reduced (8, 0), juce::Justification::centredLeft);
            };
            if (line == count) { put (soundName, juce::String::fromUTF8 ("Add a name\xe2\x80\xa6"), Theme::accent); continue; }
            put (soundName, r->sounds.list[(size_t) line].first, Theme::text);
            put (soundSends, r->sounds.list[(size_t) line].second, Theme::text);
            put (soundTakeAway, juce::String::fromUTF8 ("\xc3\x97"), Theme::textMuted);
        }
        g.setColour (Theme::textMuted);
        g.drawText ("It goes ahead of its note by", soundLeadLine().withWidth (180), juce::Justification::centredLeft);
        g.setColour (Theme::accent);
        g.drawText (juce::String (juce::roundToInt (r->sounds.lead)) + " ms", soundLeadLine().withTrimmedLeft (184), juce::Justification::centredLeft);
        g.drawText (juce::String::fromUTF8 ("Take the list of another instrument\xe2\x80\xa6"), soundCopyLine(), juce::Justification::centredLeft);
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
    // Stage 8b.1: rows of channels that run into each other are said, and nothing is moved (Joost, 14 Dec 2026).
    if (result.wasOk())
        for (const auto& r : rows)
            if (r.overlaps.isNotEmpty())
            {
                notice = (notice.isNotEmpty() ? notice + "  " : juce::String()) + "The channels of \"" + r.name + "\" and \"" + r.overlaps + "\" overlap on what they play through: give one of them another first channel (\"On channel\").";
                noticeIsProblem = true;
                break;
            }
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
        safe->done (taken, std::exchange (safe->saidAfterAsk, {}));
    }), true);
    if (auto* field = w->getTextEditor ("value")) { field->grabKeyboardFocus(); field->selectAll(); }
}

void InstrumentsPage::mouseDown (const juce::MouseEvent& e)
{
    auto* p = project ? project() : nullptr;
    if (p == nullptr || ! p->isOpen()) return;
    if (playerLine().contains (e.getPosition())) { askPlayerAddress(); return; }
    // Stage 8c.1: a click on an instrument on VSTi/MIDI chooses it for the panel of the curves; then the panel's own cells.
    for (int row = 0; row < (int) rows.size(); ++row)
        if (rows[(size_t) row].engine == VoiceEngine::midi && cell (row, name).withRight (cell (row, takeAway).getX()).contains (e.getPosition()) && shownInstrument != rows[(size_t) row].name)
        {
            shownInstrument = rows[(size_t) row].name;
            if (getHeight() < getHeightFor (getWidth())) setSize (getWidth(), getHeightFor (getWidth()));
            repaint();
        }
    if (const auto* r = chosenRow())
    {
        const auto shown = routesShown();
        for (int line = 0; line <= (int) shown.size(); ++line)
        {
            if (line == (int) shown.size())
            {
                if (routeCell (line, routeSlot).contains (e.getPosition())) { askRouteLane(); return; }
                continue;
            }
            const auto& route = shown[(size_t) line];
            if (r->pitch.way == maket::PlayPitch::fromLane && r->pitch.lane == route.slot) continue;
            if (routeCell (line, routeGoesTo).contains (e.getPosition()) && learningFor == r->name && learningRoute.slot == route.slot)
            {
                stopLearning();
                notice = "No dial was taken: slot " + juce::String (route.slot) + " goes where it went.";
                repaint();
                return;
            }
            if (routeCell (line, routeGoesTo).contains (e.getPosition())) { askRouteGoesTo (line); return; }
            if (routeCell (line, routeRange).contains (e.getPosition()) && route.kind != maket::PlayRoute::nothing) { askRouteRange (line); return; }
            if (routeCell (line, routeTakeAway).contains (e.getPosition()) && route.slot > 3)
            {
                done (p->setInstrumentRoute (r->name, maket::midi::ruleFor (route.slot)), "Slot " + juce::String (route.slot) + " of \"" + r->name + "\" goes to nothing again.");
                return;
            }
        }
    }
    if (const auto* r = chosenRow())        // stage 8c.2
    {
        const int count = (int) r->sounds.list.size();
        for (int line = 0; line <= count; ++line)
        {
            if (line == count)
            {
                if (soundCell (line, soundName).contains (e.getPosition())) { askSound (line); return; }
                continue;
            }
            if (soundCell (line, soundName).contains (e.getPosition()) || soundCell (line, soundSends).contains (e.getPosition())) { askSound (line); return; }
            if (soundCell (line, soundTakeAway).contains (e.getPosition()))
            {
                const auto gone = r->sounds.list[(size_t) line].first;
                done (p->setInstrumentSound (r->name, gone, {}), "\"" + gone + "\" is taken from the list of \"" + r->name + "\". Notes that say it in slot 1 get a mark.");
                return;
            }
        }
        if (soundLeadLine().contains (e.getPosition())) { askSoundLead(); return; }
        if (soundCopyLine().contains (e.getPosition())) { askSoundCopy(); return; }
    }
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
            else if (r.engine == VoiceEngine::open)
                askOpenAddress (row);
            else if (c == playsOn && r.engine == VoiceEngine::midi)
                askMidiPort (row);
            else if (c == pitch)
                askPitch (row);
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
            else if (c == level && r.engine == VoiceEngine::midi)
            {
                // Stage 8a: the level of an instrument with a plugin; or, where the plugin is not loaded, another try.
                const auto status = pluginStatus ? pluginStatus (r.name) : PluginStatus();
                if (status.canTryAgain)     { if (tryPluginAgain) tryPluginAgain (r.name); startTimer (250); refresh(); }
                else if (status.loaded)
                    ask ("The level of \"" + r.name + "\"", "In dB, from -60 to +12. Empty: 0 dB, the plugin's own level.", r.level > maket::Project::noLevel + 1.0 ? juce::String (r.level, 1) : juce::String(),
                         [p, r] (const juce::String& typed)
                         {
                             const auto number = typed.upToFirstOccurrenceOf ("dB", false, true).trim().replaceCharacter (',', '.');
                             if (number.isEmpty()) return p->setInstrumentLevel (r.name, r.engine, maket::Project::noLevel);
                             if (! number.containsOnly ("+-0123456789.") || number.retainCharacters ("0123456789").isEmpty()) return juce::Result::fail ("A level is a number in dB, such as -12.");
                             return p->setInstrumentLevel (r.name, r.engine, number.getDoubleValue());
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
    enum { ownBase = 1, existingBase = 100, channelBase = 200, noPort = 300, openWindow = 400, tryAgain = 401, noPlugin = 402, ownerBase = 500, pluginBase = 1000 };
    const auto choices = pluginChoices ? pluginChoices() : std::vector<PluginChoice>();
    // Stage 8a.1: its plugin is its own, or another instrument's that it plays through on a channel of its own.
    const bool shares = r.pluginOf.isNotEmpty();
    const auto pluginHolder = shares ? r.pluginOf : r.name;
    const auto status = (r.plugin.isNotEmpty() || shares) && pluginStatus ? pluginStatus (pluginHolder) : PluginStatus();
    juce::StringArray owners, ownersShown;          // the other instruments that have a plugin of their own
    for (const auto& other : rows)
        if (other.engine == VoiceEngine::midi && other.plugin.isNotEmpty() && other.name != r.name)
        {
            owners.add (other.name);
            ownersShown.add (other.name + "  (" + other.plugin + ")");
        }

    juce::PopupMenu menu;
    // Stage 8a: a plugin inside Maket.
    menu.addSectionHeader ("\"" + r.name + "\" plays through");
    if (r.plugin.isNotEmpty() || shares)
    {
        menu.addItem (openWindow, shares ? "Open the Window of the Plugin of \"" + r.pluginOf + "\"" : "Open the Window of " + r.plugin, status.loaded, false);
        if (status.canTryAgain) menu.addItem (tryAgain, "Try the Plugin Again", true, false);
    }
    juce::PopupMenu plugins;
    {
        // By maker, each maker's plugins in a menu of their own.
        juce::StringArray makers;
        for (const auto& choice : choices) makers.addIfNotAlreadyThere (choice.maker.isNotEmpty() ? choice.maker : juce::String ("(no maker named)"));
        for (const auto& maker : makers)
        {
            juce::PopupMenu ofMaker;
            for (size_t i = 0; i < choices.size(); ++i)
                if ((choices[i].maker.isNotEmpty() ? choices[i].maker : juce::String ("(no maker named)")) == maker)
                    ofMaker.addItem (pluginBase + (int) i, choices[i].name + "  (" + choices[i].format + ")", true, r.pluginDescription == choices[i].description);
            plugins.addSubMenu (maker, ofMaker);
        }
    }
    menu.addSubMenu (r.plugin.isNotEmpty() ? "Another Plugin inside Maket" : "A Plugin inside Maket", plugins, ! choices.empty());
    if (choices.empty()) menu.addItem (97, "(no plugins found yet: \"Look for plugins\", under the list)", false, false);
    {
        // Stage 8a.1: one plugin for several instruments, each on its channel (a player such as Sine holds an instrument per channel).
        juce::PopupMenu ofOthers;
        for (int i = 0; i < owners.size() && i < 400; ++i)
            ofOthers.addItem (ownerBase + i, ownersShown[i], true, r.pluginOf == owners[i]);
        menu.addSubMenu ("The Plugin of Another Instrument", ofOthers, ! owners.isEmpty());
    }
    if (r.plugin.isNotEmpty() || shares) menu.addItem (noPlugin, "No Plugin", true, false);
    menu.addSeparator();
    menu.addSectionHeader ("or goes to a MIDI port");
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
    menu.addSubMenu ("On channel " + juce::String (r.channel), channels, r.port.isNotEmpty() || r.plugin.isNotEmpty() || shares);     // (for a plugin too: stage 8a.1)
    menu.addSeparator();
    menu.addItem (noPort, "No port (silent)", r.port.isNotEmpty(), false);

    juce::Component::SafePointer<InstrumentsPage> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (cell (row, playsOn))), [safe, p, r, existing, choices, owners, pluginHolder] (int chosen)
    {
        if (safe == nullptr || chosen == 0) return;
        // Stage 8a.
        if (chosen == openWindow)   { if (safe->showPluginWindow) safe->showPluginWindow (pluginHolder); return; }
        if (chosen == tryAgain)     { if (safe->tryPluginAgain) safe->tryPluginAgain (pluginHolder); safe->startTimer (250); safe->refresh(); return; }
        if (chosen == noPlugin)     { safe->done (p->clearInstrumentPlugin (r.name), "\"" + r.name + "\" has no plugin any more and is silent."); return; }
        // Stage 8a.1: the channel, for a port and for a plugin alike; and another instrument's plugin.
        if (chosen > channelBase && chosen <= channelBase + 16)
        {
            const int channel = chosen - channelBase;
            if (channel != r.channel)
                safe->done (p->setInstrumentChannel (r.name, channel), "\"" + r.name + "\" sends on channel " + juce::String (channel) + " from the next Play.");
            return;
        }
        if (chosen >= ownerBase && chosen < ownerBase + owners.size())
        {
            const auto owner = owners[chosen - ownerBase];
            if (owner == r.pluginOf) return;
            // It gets the first channel after which its whole row is free on that plugin (Joost, 14 Dec 2026).
            int channel = p->firstFreeChannel (r.name, r.pitch.numChannels(), owner);
            if (channel == 0) channel = juce::jmin (r.channel, 17 - r.pitch.numChannels());
            safe->done (p->setInstrumentPluginOf (r.name, owner, channel),
                        "\"" + r.name + "\" plays through the plugin of \"" + owner + "\" on channel " + juce::String (channel) + ". Another channel: \"On channel\" in the same menu.");
            return;
        }
        if (chosen >= pluginBase && chosen < pluginBase + (int) choices.size())
        {
            const auto& choice = choices[(size_t) (chosen - pluginBase)];
            if (choice.description == r.pluginDescription) return;
            safe->done (p->setInstrumentPlugin (r.name, choice.name, choice.format, choice.description),
                        "\"" + r.name + "\" plays through " + choice.name + ". Its window: click its \"Plays on\" again.");
            safe->startTimer (250);
            return;
        }
        auto port = r.port;
        const int channel = r.channel;
        if (chosen == noPort)                                           port.clear();
        else if (chosen >= existingBase && chosen < existingBase + existing.size()) port = existing[chosen - existingBase];
        else if (chosen >= ownBase && chosen < ownBase + maket::midi::numOwnPorts)  port = maket::midi::ownPortName (chosen - ownBase + 1);
        else return;
        if (port == r.port && channel == r.channel) return;
        safe->done (p->setInstrumentPort (r.name, port, channel),
                    port.isEmpty() ? "\"" + r.name + "\" has no port any more and is silent."
                                   : "\"" + r.name + "\" goes to " + port + " on channel " + juce::String (channel) + " from the next Play.");
    });
}

void InstrumentsPage::setPitch (const maket::Project::Instrument& was, const maket::PlayPitch& now, bool leadByHand, const juce::String& said)
{
    done (applyPitch (was, now, leadByHand), said);
}

juce::Result InstrumentsPage::applyPitch (const maket::Project::Instrument& was, const maket::PlayPitch& now, bool leadByHand)
{
    auto* p = project ? project() : nullptr;
    if (p == nullptr) return juce::Result::fail ("No project is open.");
    // The channels it used, and those it uses now, are left without a bend: the new way begins from there.
    const auto before = p->midiDestinations();
    const auto result = p->setInstrumentPitch (was.name, now, leadByHand);
    if (result.wasOk() && sendMidiNow)
    {
        const auto after = p->midiDestinations();
        std::vector<maket::midi::TimedMidi> messages;
        for (const auto* all : { &before, &after })
            if (const auto found = all->find (was.name); found != all->end())
                for (const auto& m : maket::midi::noBendOn (found->second)) messages.push_back (m);
        sendMidiNow (messages);
    }
    return result;
}

void InstrumentsPage::askPitch (int row)
{
    // Stage 8b.1: how the notes of an instrument on VSTi/MIDI get their exact pitch (Joost, 14 Dec 2026).
    auto* p = project ? project() : nullptr;
    if (p == nullptr || row < 0 || row >= (int) rows.size()) return;
    const auto r = rows[(size_t) row];
    using maket::PlayPitch;
    enum { nearest = 1, oneChannel, fixed, sendRange, sendFixed, leadDefault, rowOfChannels, mpeSwitch, laneBase = 100, rangeBase = 200, leadBase = 300 };
    const std::vector<double> ranges { 1.0, 2.0, 3.0, 4.0, 5.0, 7.0, 12.0, 24.0, 48.0 };
    const std::vector<double> leads { 0.0, 2.0, 5.0, 10.0, 15.0, 20.0, 30.0, 50.0 };
    const auto lanes = p->getPlan().freeNumbers();
    const bool bends = r.pitch.way != PlayPitch::nearestKey;
    const bool inRow = r.pitch.way == PlayPitch::perDeviation;
    const bool perNote = r.pitch.way == PlayPitch::oneChannel || r.pitch.way == PlayPitch::fromLane || inRow;

    juce::PopupMenu menu;
    menu.addSectionHeader ("The exact pitch of \"" + r.name + "\"");
    menu.addItem (nearest, "Nearest key: no bend (tempered, or tuned inside the instrument)", true, r.pitch.way == PlayPitch::nearestKey);
    menu.addItem (oneChannel, "One channel: a bend before each note, a glide as a moving bend", true, r.pitch.way == PlayPitch::oneChannel);
    menu.addItem (fixed, r.pitch.way == PlayPitch::fixedChannels ? "Fixed channels: " + maket::midi::deviationsText (r.pitch.deviations) + juce::String::fromUTF8 (" cents\xe2\x80\xa6")
                                                                  : juce::String::fromUTF8 ("Fixed channels: a row of channels, each with its own deviation\xe2\x80\xa6"),
                  true, r.pitch.way == PlayPitch::fixedChannels);
    // Stage 8b.2: a channel per deviation, and MPE.
    menu.addItem (rowOfChannels, inRow ? "A row of " + juce::String (r.pitch.channels) + juce::String::fromUTF8 (" channels: each note finds a channel with its deviation, a glide one to itself\xe2\x80\xa6")
                                       : juce::String::fromUTF8 ("A row of channels: each note finds a channel with its deviation, a glide one to itself\xe2\x80\xa6"),
                  true, inRow);
    menu.addItem (mpeSwitch, "The row by the rules of MPE: every note alone on its channel, the row's first channel without notes", inRow, inRow && r.pitch.mpe);
    juce::PopupMenu ofLanes;
    for (int number : lanes)
        ofLanes.addItem (laneBase + number, "Slot " + juce::String (number), true, r.pitch.way == PlayPitch::fromLane && r.pitch.lane == number);
    menu.addSubMenu ("By hand: the bend as it is written in a lane", ofLanes, ! lanes.empty(), nullptr, r.pitch.way == PlayPitch::fromLane);
    menu.addSeparator();
    juce::PopupMenu ofRanges;
    for (size_t i = 0; i < ranges.size(); ++i)
        ofRanges.addItem (rangeBase + (int) i, juce::String (juce::roundToInt (ranges[i])) + (ranges[i] < 1.5 ? " semitone each way" : " semitones each way"), true, std::abs (r.pitch.bendRange - ranges[i]) < 1.0e-6);
    menu.addSubMenu ("The instrument's bend range: " + semitones (r.pitch.bendRange) + " semitones", ofRanges, bends);
    menu.addItem (sendRange, "Send the bend range to the instrument at the start of a play", bends, bends && r.pitch.sendBendRange);
    menu.addItem (sendFixed, "Send each fixed channel's bend at the start of a play (off: tuned inside the instrument)", r.pitch.way == PlayPitch::fixedChannels,
                  r.pitch.way == PlayPitch::fixedChannels && r.pitch.sendFixedBends);
    juce::PopupMenu ofLeads;
    ofLeads.addItem (leadDefault, "As a rule: 10 ms on a port, none in a plugin", true, ! r.leadByHand);
    for (size_t i = 0; i < leads.size(); ++i)
        ofLeads.addItem (leadBase + (int) i, leads[i] < 0.5 ? juce::String ("None: just before the note") : juce::String (juce::roundToInt (leads[i])) + " ms", true, r.leadByHand && std::abs (r.pitch.lead - leads[i]) < 1.0e-6);
    menu.addSubMenu ("A bend goes ahead of its note by " + juce::String (juce::roundToInt (r.pitch.lead)) + " ms", ofLeads, perNote);

    juce::Component::SafePointer<InstrumentsPage> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (cell (row, pitch))), [safe, r, ranges, leads] (int chosen)
    {
        if (safe == nullptr || chosen == 0) return;
        auto now = r.pitch;
        bool leadByHand = r.leadByHand;
        if (! leadByHand) now.lead = 0.0;
        const auto from = "\"" + r.name + "\" ";
        const juce::String next = " From the next Play.";
        if (chosen == nearest)
        {
            now.way = PlayPitch::nearestKey;
            safe->setPitch (r, now, leadByHand, from + "plays the nearest key, without any bend." + next);
        }
        else if (chosen == oneChannel)
        {
            now.way = PlayPitch::oneChannel;
            safe->setPitch (r, now, leadByHand, from + "gets a bend before each note, on its one channel. Its bend range here must be the instrument's own: " + semitones (now.bendRange) + " semitones." + next);
        }
        else if (chosen == fixed)
        {
            const auto shown = now.deviations.empty() ? juce::String ("0 50") : maket::midi::deviationsText (now.deviations);
            safe->saidAfterAsk = from + "uses a row of channels from channel " + juce::String (r.channel) + " on, one for each deviation." + next;
            safe->ask ("The fixed channels of \"" + r.name + "\"",
                       "One deviation in cents for each channel, from channel " + juce::String (r.channel) + " on, with spaces between: \"0 50\" is two channels for quarter tones, \"0 25 50 75\" four for eighth tones. "
                       "A note goes to the channel whose deviation fits it. Load the same sound on each of these channels in the instrument.",
                       shown, [safe, r, now, leadByHand] (const juce::String& typed)
                       {
                           auto wanted = now;
                           wanted.way = PlayPitch::fixedChannels;
                           wanted.deviations = maket::midi::deviationsFromText (typed);
                           if (wanted.deviations.empty()) return juce::Result::fail ("Deviations are 1 to 16 numbers in cents with spaces between, such as 0 50.");
                           return safe != nullptr ? safe->applyPitch (r, wanted, leadByHand) : juce::Result::ok();
                       });
        }
        else if (chosen == rowOfChannels)
        {
            safe->saidAfterAsk = from + "uses a row of channels from channel " + juce::String (r.channel) + " on: a note goes to one that is bent to its deviation, or to a silent one, which is bent first; a glide has one to itself." + next;
            safe->ask ("The row of channels of \"" + r.name + "\"",
                       "How many channels, from channel " + juce::String (r.channel) + " on (2 to 16)? Load the same sound on each of them in the instrument. "
                       "More channels: more different deviations and glides at once, and tails that ring out are left alone longer.",
                       juce::String (now.way == PlayPitch::perDeviation ? now.channels : 4), [safe, r, now, leadByHand] (const juce::String& typed)
                       {
                           auto wanted = now;
                           wanted.way = PlayPitch::perDeviation;
                           wanted.channels = typed.trim().getIntValue();
                           if (! typed.trim().containsOnly ("0123456789") || wanted.channels < 2 || wanted.channels > 16) return juce::Result::fail ("A row has 2 to 16 channels.");
                           return safe != nullptr ? safe->applyPitch (r, wanted, leadByHand) : juce::Result::ok();
                       });
        }
        else if (chosen == mpeSwitch)
        {
            // MPE's bend range is 48 semitones each way; without it, back to 2 when it was still 48.
            now.mpe = ! now.mpe;
            if (now.mpe) now.bendRange = 48.0;
            else if (std::abs (now.bendRange - 48.0) < 1.0e-6) now.bendRange = 2.0;
            safe->setPitch (r, now, leadByHand, now.mpe ? from + "plays by the rules of MPE: channel " + juce::String (r.channel) + " carries no notes, channels " + juce::String (r.channel + 1) + " to " + juce::String (r.channel + now.channels - 1)
                                                               + " one note each, with a bend range of " + semitones (now.bendRange) + " semitones. Switch MPE on in the instrument too."
                                                               + (r.channel != 1 ? juce::String (" MPE's own rule has the row begin on channel 1.") : juce::String()) + next
                                                        : from + "plays without the rules of MPE; its bend range is " + semitones (now.bendRange) + " semitones." + next);
        }
        else if (chosen >= laneBase && chosen <= laneBase + maket::slots::Plan::lastSlot)
        {
            now.way = PlayPitch::fromLane;
            now.lane = chosen - laneBase;
            safe->setPitch (r, now, leadByHand, from + "plays the nearest key and sends what is written in slot " + juce::String (now.lane) + " as its bend: the middle is none, the top "
                                                     + juce::String (juce::roundToInt (now.bendRange * 100.0)) + " cents up." + next);
        }
        else if (chosen >= rangeBase && chosen < rangeBase + (int) ranges.size())
        {
            now.bendRange = ranges[(size_t) (chosen - rangeBase)];
            safe->setPitch (r, now, leadByHand, "The bend range of " + from + "is " + semitones (now.bendRange) + " semitones. The instrument itself must have the same." + next);
        }
        else if (chosen == sendRange)
        {
            now.sendBendRange = ! now.sendBendRange;
            safe->setPitch (r, now, leadByHand, now.sendBendRange ? "Maket sends the bend range to " + from + "at the start of a play." : "Maket does not send the bend range to " + from + "any more.");
        }
        else if (chosen == sendFixed)
        {
            now.sendFixedBends = ! now.sendFixedBends;
            safe->setPitch (r, now, leadByHand, now.sendFixedBends ? "Maket sends each fixed channel's bend to " + from + "at the start of a play."
                                                                    : "Maket sends no bends to " + from + ": its channels are tuned inside the instrument.");
        }
        else if (chosen == leadDefault)
        {
            safe->setPitch (r, now, false, "A bend of " + from + "goes ahead of its note as a rule: 10 ms on a port, none in a plugin.");
        }
        else if (chosen >= leadBase && chosen < leadBase + (int) leads.size())
        {
            now.lead = leads[(size_t) (chosen - leadBase)];
            safe->setPitch (r, now, true, "A bend of " + from + "goes " + juce::String (juce::roundToInt (now.lead)) + " ms ahead of its note." + next);
        }
    });
}

void InstrumentsPage::askRouteGoesTo (int line)
{
    auto* p = project ? project() : nullptr;
    const auto* r = chosenRow();
    const auto shown = routesShown();
    if (p == nullptr || r == nullptr || line < 0 || line >= (int) shown.size()) return;
    const auto route = shown[(size_t) line];
    const auto instrument = r->name;
    enum { toNothing = 1, toPressure, toAnother, toRule, toLearn, controllerBase = 1000, dialBase = 2000 };
    // Stage 8c.3: the dials of the plugin it plays through (its own, or its owner's), when that plugin is loaded.
    const auto through = r->plugin.isNotEmpty() ? r->name : r->pluginOf;
    const auto dials = through.isNotEmpty() && pluginDials ? pluginDials (through) : std::vector<std::pair<juce::String, juce::String>>();
    juce::PopupMenu menu;
    menu.addSectionHeader ("Slot " + juce::String (route.slot) + " of \"" + instrument + "\" goes to");
    for (int number : { 1, 2, 7, 11, 74 })
        menu.addItem (controllerBase + number, "Controller " + juce::String (number) + controllerName (number), true, route.kind == maket::PlayRoute::controller && route.number == number);
    const bool other = route.kind == maket::PlayRoute::controller && route.number != 1 && route.number != 2 && route.number != 7 && route.number != 11 && route.number != 74;
    menu.addItem (toAnother, other ? "Controller " + juce::String (route.number) + juce::String::fromUTF8 (": another\xe2\x80\xa6") : juce::String::fromUTF8 ("Another controller\xe2\x80\xa6"), true, other);
    menu.addItem (toPressure, "The channel's pressure (aftertouch; MPE's pressure)", true, route.kind == maket::PlayRoute::pressure);
    if (through.isNotEmpty())
    {
        menu.addSeparator();
        juce::PopupMenu ofDials;
        const int perPage = 40;
        for (int from = 0; from < (int) dials.size(); from += perPage)
        {
            juce::PopupMenu page;
            auto& into = (int) dials.size() > perPage ? page : ofDials;
            for (int i = from; i < juce::jmin ((int) dials.size(), from + perPage); ++i)
                into.addItem (dialBase + i, dials[(size_t) i].second.isNotEmpty() ? dials[(size_t) i].second : dials[(size_t) i].first, true,
                              route.kind == maket::PlayRoute::dial && route.dialId == dials[(size_t) i].first);
            if ((int) dials.size() > perPage)
                ofDials.addSubMenu (juce::String (from + 1) + " to " + juce::String (juce::jmin ((int) dials.size(), from + perPage)) + ": " + dials[(size_t) from].second + juce::String::fromUTF8 ("\xe2\x80\xa6"), page);
        }
        menu.addSubMenu (route.kind == maket::PlayRoute::dial ? "A dial of the plugin: \"" + route.dialName + "\"" : juce::String ("A dial of the plugin"), ofDials, ! dials.empty(), nullptr, route.kind == maket::PlayRoute::dial);
        menu.addItem (toLearn, juce::String::fromUTF8 ("A dial of the plugin: turn it in the plugin's window\xe2\x80\xa6"), ! dials.empty());
        if (dials.empty()) menu.addItem (9999, "(the plugin is not loaded, or shows no dials)", false);
        menu.addSeparator();
    }
    menu.addItem (toNothing, "Nothing: the curve is not sent", true, route.kind == maket::PlayRoute::nothing);
    if (route.slot <= 3)
    {
        menu.addSeparator();
        menu.addItem (toRule, "As a rule: controller " + juce::String (maket::midi::ruleFor (route.slot).number) + ", 0 to 127", true, route == maket::midi::ruleFor (route.slot));
    }
    juce::Component::SafePointer<InstrumentsPage> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (routeCell (line, routeGoesTo))), [safe, p, route, instrument, dials] (int picked)
    {
        if (safe == nullptr || picked == 0) return;
        auto now = route;
        // From a dial to anything else, and back, the range starts whole again: a dial is counted in per cent, the rest to 127.
        if (route.kind == maket::PlayRoute::dial && picked != toLearn && picked < dialBase) { now.from = 0.0; now.to = 127.0; now.dialId.clear(); now.dialName.clear(); }
        if (picked == toLearn) { safe->startLearning (route); return; }
        if (picked >= dialBase && picked < dialBase + (int) dials.size())
        {
            if (route.kind != maket::PlayRoute::dial) { now.from = 0.0; now.to = 100.0; }
            now.kind = maket::PlayRoute::dial;
            now.dialId = dials[(size_t) (picked - dialBase)].first;
            now.dialName = dials[(size_t) (picked - dialBase)].second;
            safe->done (p->setInstrumentRoute (instrument, now), "Slot " + juce::String (route.slot) + " of \"" + instrument + "\" turns the plugin's dial \"" + now.dialName + "\". From the next Play.");
            return;
        }
        const auto slot = "Slot " + juce::String (route.slot) + " of \"" + instrument + "\" ";
        const juce::String next = " From the next Play.";
        if (picked == toRule)
        {
            safe->done (p->setInstrumentRoute (instrument, maket::midi::ruleFor (route.slot)), slot + "follows the rule again." + next);
        }
        else if (picked == toNothing)
        {
            now.kind = maket::PlayRoute::nothing;
            safe->done (p->setInstrumentRoute (instrument, now), slot + "is not sent." + next);
        }
        else if (picked == toPressure)
        {
            now.kind = maket::PlayRoute::pressure;
            safe->done (p->setInstrumentRoute (instrument, now), slot + "goes to the channel's pressure." + next);
        }
        else if (picked >= controllerBase && picked < dialBase)
        {
            now.kind = maket::PlayRoute::controller;
            now.number = picked - controllerBase;
            safe->done (p->setInstrumentRoute (instrument, now), slot + "goes to controller " + juce::String (now.number) + "." + next);
        }
        else if (picked == toAnother)
        {
            safe->saidAfterAsk = slot + "goes to the controller you typed." + next;
            safe->ask ("A controller for slot " + juce::String (route.slot), "The controller's number, 0 to 127. (6, 38, 96 to 101 and 120 to 127 are not for curves.)",
                       route.kind == maket::PlayRoute::controller ? juce::String (route.number) : juce::String(), [p, route, instrument] (const juce::String& typed)
                       {
                           if (! typed.trim().containsOnly ("0123456789") || typed.trim().isEmpty()) return juce::Result::fail ("A controller's number is from 0 to 127.");
                           auto wanted = route;
                           wanted.kind = maket::PlayRoute::controller;
                           wanted.number = typed.trim().getIntValue();
                           return p->setInstrumentRoute (instrument, wanted);
                       });
        }
    });
}

void InstrumentsPage::askRouteRange (int line)
{
    auto* p = project ? project() : nullptr;
    const auto* r = chosenRow();
    const auto shown = routesShown();
    if (p == nullptr || r == nullptr || line < 0 || line >= (int) shown.size()) return;
    const auto route = shown[(size_t) line];
    const auto instrument = r->name;
    saidAfterAsk = "The curve of slot " + juce::String (route.slot) + " of \"" + instrument + "\" has its new range. From the next Play.";
    ask ("From and to, for slot " + juce::String (route.slot),
         route.kind == maket::PlayRoute::dial
             ? juce::String ("What the bottom and the top of the curve become, in per cent of the dial's travel, with a space between: \"0 100\" is the whole travel, \"20 60\" a part of it, \"100 0\" upside down.")
             : juce::String ("What the bottom and the top of the curve become, each 0 to 127, with a space between: \"0 127\" is the whole range, \"40 100\" a part of it, \"127 0\" upside down."),
         juce::String (juce::roundToInt (route.from)) + " " + juce::String (juce::roundToInt (route.to)), [p, route, instrument] (const juce::String& typed)
         {
             juce::StringArray words;
             words.addTokens (typed, " ,;-", "");
             words.removeEmptyStrings();
             if (words.size() != 2 || ! words[0].containsOnly ("0123456789") || ! words[1].containsOnly ("0123456789")) return juce::Result::fail ("Two numbers from 0 to 127 with a space between.");
             auto wanted = route;
             wanted.from = words[0].getDoubleValue();
             wanted.to = words[1].getDoubleValue();
             return p->setInstrumentRoute (instrument, wanted);
         });
}

void InstrumentsPage::askRouteLane()
{
    // A lane that has no say yet gets one: it starts on controller 74, to change in its row.
    auto* p = project ? project() : nullptr;
    const auto* r = chosenRow();
    if (p == nullptr || r == nullptr) return;
    const auto instrument = r->name;
    const auto shown = routesShown();
    juce::PopupMenu menu;
    menu.addSectionHeader ("A lane of \"" + instrument + "\" that is to go somewhere");
    for (int number : p->getPlan().freeNumbers())
    {
        bool has = false;
        for (const auto& route : shown) has = has || route.slot == number;
        if (! has && ! (r->pitch.way == maket::PlayPitch::fromLane && r->pitch.lane == number)) menu.addItem (number, "Slot " + juce::String (number));
    }
    juce::Component::SafePointer<InstrumentsPage> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (routeCell ((int) shown.size(), routeSlot))), [safe, p, instrument] (int picked)
    {
        if (safe == nullptr || picked == 0) return;
        maket::PlayRoute route;
        route.slot = picked;
        route.kind = maket::PlayRoute::controller;
        route.number = 74;
        safe->done (p->setInstrumentRoute (instrument, route), "Slot " + juce::String (picked) + " of \"" + instrument + "\" goes to controller 74: click \"controller 74\" in its row for another. From the next Play.");
    });
}

void InstrumentsPage::askSound (int line)
{
    auto* p = project ? project() : nullptr;
    const auto* r = chosenRow();
    if (p == nullptr || r == nullptr || line < 0 || line > (int) r->sounds.list.size()) return;
    const auto instrument = r->name;
    if (line == (int) r->sounds.list.size())
    {
        saidAfterAsk = "The name is in the list of \"" + instrument + "\": write it in slot 1 of a note (key T). From the next Play.";
        ask ("A name for slot 1 of \"" + instrument + "\"",
             "The name, a colon, and what it sends. For example  pizz: key 25  or  flute: bank 0 3 program 12  or  con sord: key 26, cc 20 127. "
             "A key is its MIDI note number (0 to 127); every number goes out as it is written.",
             {}, [p, instrument] (const juce::String& typed)
             {
                 if (! typed.containsChar (':')) return juce::Result::fail ("The name, a colon, and what it sends: pizz: key 25");
                 return p->setInstrumentSound (instrument, typed.upToFirstOccurrenceOf (":", false, false), typed.fromFirstOccurrenceOf (":", false, false));
             });
        return;
    }
    const auto entry = r->sounds.list[(size_t) line];
    saidAfterAsk = "\"" + entry.first + "\" of \"" + instrument + "\" sends what you typed. From the next Play.";
    ask ("What \"" + entry.first + "\" sends", "key 24 (a keyswitch, by its MIDI note number; a velocity may follow), program 12, bank 0 3 program 12, cc 32 5; several with commas between.",
         entry.second, [p, instrument, entry] (const juce::String& typed)
         {
             if (typed.trim().isEmpty()) return juce::Result::fail ("Something to send is needed; the cross at the right takes the name away.");
             return p->setInstrumentSound (instrument, entry.first, typed);
         });
}

void InstrumentsPage::askSoundLead()
{
    auto* p = project ? project() : nullptr;
    const auto* r = chosenRow();
    if (p == nullptr || r == nullptr) return;
    const auto instrument = r->name;
    const std::vector<int> leads { 0, 5, 10, 15, 20, 30, 50, 80 };
    juce::PopupMenu menu;
    menu.addSectionHeader ("What slot 1 sends goes ahead of its note by");
    for (int ms : leads) menu.addItem (1 + ms, ms == 0 ? juce::String ("Nothing: just before the note") : juce::String (ms) + " ms", true, juce::roundToInt (r->sounds.lead) == ms);
    juce::Component::SafePointer<InstrumentsPage> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (soundLeadLine())), [safe, p, instrument] (int picked)
    {
        if (safe == nullptr || picked == 0) return;
        safe->done (p->setInstrumentSoundLead (instrument, (double) (picked - 1)), "What slot 1 sends for \"" + instrument + "\" goes " + juce::String (picked - 1) + " ms ahead of its note. From the next Play.");
    });
}

void InstrumentsPage::askSoundCopy()
{
    auto* p = project ? project() : nullptr;
    const auto* r = chosenRow();
    if (p == nullptr || r == nullptr) return;
    const auto instrument = r->name;
    juce::StringArray others;
    for (const auto& other : rows)
        if (other.engine == VoiceEngine::midi && other.name != instrument && ! other.sounds.list.empty()) others.add (other.name);
    juce::PopupMenu menu;
    menu.addSectionHeader ("The list of \"" + instrument + "\" becomes that of");
    for (int i = 0; i < others.size(); ++i) menu.addItem (1 + i, others[i]);
    if (others.isEmpty()) menu.addItem (1000, "(no other instrument on VSTi/MIDI has a list yet)", false);
    juce::Component::SafePointer<InstrumentsPage> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (soundCopyLine())), [safe, p, instrument, others] (int picked)
    {
        if (safe == nullptr || picked <= 0 || picked > others.size()) return;
        safe->done (p->copyInstrumentSounds (instrument, others[picked - 1]), "\"" + instrument + "\" has the list of \"" + others[picked - 1] + "\" now; change it here without changing the other.");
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

void InstrumentsPage::askOpenAddress (int row)
{
    // Stage 15c: where the notes of an instrument on the open engine go, and what each message carries.
    auto* p = project ? project() : nullptr;
    if (p == nullptr || row < 0 || row >= (int) rows.size()) return;
    const auto r = rows[(size_t) row];
    auto* w = new juce::AlertWindow ("Where the notes of \"" + r.name + "\" go",
                                     "Every note is sent at its moment as one OSC message in the form bach.roll gives a note when it plays. "
                                     "Host and port: the computer (127.0.0.1 is this one) and the port your patch listens on "
                                     "(the patch \"Maket open engine\" in the folder Max: " + juce::String (maket::openEngine::standardPort) + "). "
                                     "The delay, in ms after the note's moment, brings your patch in step with the other engines (-100 to 5000). "
                                     "What else the patch hears (the transport, a curve as a stream of values): the button Transport and Streams.",
                                     juce::MessageBoxIconType::NoIcon);
    const auto number = [] (double x) { return std::abs (x - std::round (x)) < 0.0005 ? juce::String (juce::roundToInt (x)) : juce::String (x, 3).trimCharactersAtEnd ("0"); };
    w->addTextEditor ("host", r.open.host.isNotEmpty() ? r.open.host : juce::String ("127.0.0.1"), "Host");
    w->addTextEditor ("port", r.open.port > 0 ? juce::String (r.open.port) : juce::String (maket::openEngine::standardPort), "Port");
    w->addTextEditor ("address", r.open.address, "Address of the message");
    w->addTextEditor ("voice", juce::String (r.open.voice), "Voice number it carries");
    w->addTextEditor ("channel", juce::String (r.open.channel), "Channel it carries");
    w->addTextEditor ("delay", number (r.open.delay), "Delay (ms)");
    w->addButton ("Set", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton (juce::String::fromUTF8 ("Transport and Streams\xe2\x80\xa6"), 3);       // stage 15d: sets what stands here, then asks the rest
    if (r.open.isSet()) w->addButton ("No Address (silent)", 2);
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<InstrumentsPage> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w, p, r] (int result)
    {
        if (result == 0 || safe == nullptr) return;
        if (result == 2) { safe->done (p->clearInstrumentOpen (r.name), "\"" + r.name + "\" has no address any more and is silent."); return; }
        const auto whole = [] (const juce::String& typed) { return typed.isNotEmpty() && typed.containsOnly ("0123456789"); };
        const auto port = w->getTextEditorContents ("port").trim(), voice = w->getTextEditorContents ("voice").trim(), channel = w->getTextEditorContents ("channel").trim();
        const auto delay = w->getTextEditorContents ("delay").upToFirstOccurrenceOf ("ms", false, true).trim().replaceCharacter (',', '.');
        if (! whole (port) || port.length() > 5)        { safe->done (juce::Result::fail ("The port is a number from 1 to 65535."), {}); return; }
        if (! whole (voice) || voice.length() > 3)      { safe->done (juce::Result::fail ("The voice number is a number from 1 to 999."), {}); return; }
        if (! whole (channel) || channel.length() > 2)  { safe->done (juce::Result::fail ("The channel is a number from 1 to 16."), {}); return; }
        if (delay.isNotEmpty() && (! delay.containsOnly ("+-0123456789.") || delay.retainCharacters ("0123456789").isEmpty()))
            { safe->done (juce::Result::fail ("The delay is a number of milliseconds from -100 to 5000."), {}); return; }
        auto to = r.open;       // (what the other window holds stays as it is)
        to.host = w->getTextEditorContents ("host").trim();
        to.port = port.getIntValue();
        to.address = w->getTextEditorContents ("address").trim();
        to.voice = voice.getIntValue();
        to.channel = channel.getIntValue();
        to.delay = delay.getDoubleValue();
        const auto set = p->setInstrumentOpen (r.name, to);
        safe->done (set, "The notes of \"" + r.name + "\" go to " + to.host + ", port " + port + ", from the next Play.");
        if (result == 3 && set.wasOk())
        {
            const auto instrument = r.name;
            juce::MessageManager::callAsync ([safe, instrument]
            {
                if (safe == nullptr) return;
                for (int i = 0; i < (int) safe->rows.size(); ++i)
                    if (safe->rows[(size_t) i].name == instrument && safe->rows[(size_t) i].engine == VoiceEngine::open) { safe->askOpenRest (i); return; }
            });
        }
    }), true);
    if (auto* field = w->getTextEditor ("port")) { field->grabKeyboardFocus(); field->selectAll(); }
}

void InstrumentsPage::askOpenRest (int row)
{
    // Stage 15d: what else the patch of an instrument on the open engine hears: the transport, and curves as streams.
    auto* p = project ? project() : nullptr;
    if (p == nullptr || row < 0 || row >= (int) rows.size()) return;
    const auto r = rows[(size_t) row];
    auto* w = new juce::AlertWindow ("What else the patch of \"" + r.name + "\" hears",
                                     "The transport: when play begins and where, the loop, the place of the playhead, each marker at its moment, the end, Stop, "
                                     "and all notes off after Stop; they go to the instrument's computer and port. "
                                     "A stream: a curve in a slot named here is not sent whole with its note; its values are sent one by one while the note sounds.",
                                     juce::MessageBoxIconType::NoIcon);
    const auto number = [] (double x) { return std::abs (x - std::round (x)) < 0.0005 ? juce::String (juce::roundToInt (x)) : juce::String (x, 3).trimCharactersAtEnd ("0"); };
    juce::StringArray streamedNow;
    for (int n = 1; n <= maket::slots::Plan::lastSlot; ++n) if (r.open.streams (n)) streamedNow.add (juce::String (n));
    w->addComboBox ("transport", { "Play, Stop, the loop, the playhead and the markers are sent to this place too", "Only the notes" }, "The transport");
    if (auto* box = w->getComboBoxComponent ("transport")) box->setSelectedItemIndex (r.open.transport ? 0 : 1, juce::dontSendNotification);
    w->addTextEditor ("playhead", number (r.open.playheadEvery), "The playhead's place every (ms; 0: not sent)");
    w->addTextEditor ("stream", streamedNow.joinIntoString (" "), "Curve slots sent as a stream (their numbers; empty: none)");
    w->addTextEditor ("streamEvery", number (r.open.streamEvery), "A value of a stream every (ms)");
    w->addTextEditor ("streamAddress", r.open.streamAddress, "Address of a stream's values");
    w->addButton ("Set", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<InstrumentsPage> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w, p, r] (int result)
    {
        if (result == 0 || safe == nullptr) return;
        const auto ms = [w] (const char* field) { return w->getTextEditorContents (field).upToFirstOccurrenceOf ("ms", false, true).trim().replaceCharacter (',', '.'); };
        const auto isNumber = [] (const juce::String& typed) { return typed.isNotEmpty() && typed.containsOnly ("0123456789.") && typed.retainCharacters ("0123456789").isNotEmpty(); };
        const auto playhead = ms ("playhead"), streamEvery = ms ("streamEvery");
        if (! isNumber (playhead))      { safe->done (juce::Result::fail ("The playhead's place is sent every 10 to 10000 ms, or not at all (0)."), {}); return; }
        if (! isNumber (streamEvery))   { safe->done (juce::Result::fail ("A stream has a value every 5 to 1000 ms."), {}); return; }
        // The instrument as the project has it now (the other window may have set its address a moment ago).
        auto to = r.open;
        for (const auto& i : p->getInstruments()) if (i.name == r.name && i.engine == VoiceEngine::open) to = i.open;
        if (auto* box = w->getComboBoxComponent ("transport")) to.transport = box->getSelectedItemIndex() != 1;
        to.playheadEvery = playhead.getDoubleValue();
        to.streamEvery = streamEvery.getDoubleValue();
        to.streamAddress = w->getTextEditorContents ("streamAddress").trim();
        to.streamSlots = 0;
        juce::StringArray numbers;
        numbers.addTokens (w->getTextEditorContents ("stream").replaceCharacters (",;", "  "), " \t", {});
        numbers.removeEmptyStrings();
        for (const auto& typed : numbers)
        {
            if (! typed.containsOnly ("0123456789") || typed.length() > 2 || typed.getIntValue() < 1 || typed.getIntValue() > maket::slots::Plan::lastSlot)
                { safe->done (juce::Result::fail ("\"" + typed + "\" is no slot: the slots sent as a stream are given by their numbers, such as 2 7."), {}); return; }
            to.streamSlots |= 1u << typed.getIntValue();
        }
        juce::String said = to.transport ? "The patch of \"" + r.name + "\" hears of the transport" : "The patch of \"" + r.name + "\" gets only the notes";
        if (to.streamSlots != 0) said << ", and " << (numbers.size() == 1 ? "slot " : "slots ") << numbers.joinIntoString (", ") << " as a stream";
        safe->done (p->setInstrumentOpen (r.name, to), said + ", from the next Play.");
    }), true);
    if (auto* field = w->getTextEditor ("playhead")) { field->grabKeyboardFocus(); field->selectAll(); }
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
