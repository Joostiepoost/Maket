// InstrumentsPage.h — the page "Instruments" of the utilities tab (stage 7a).
//
// The project's list of instruments: what its voices play on. A row per instrument: its name, its engine, the
// ePlayer's voice of an instrument on conTimbre, the level of one on the synth or on a soundfont. A click on a
// name, a number or a level changes it; the cross at a row's end takes the instrument away. The list makes itself
// from the project's rolls (Project.h).
// Stage 7e: above the list the address of the project's ePlayer; per conTimbre instrument how its notes are
// addressed (by number, the standard, or by pitch).
// Stage 8d: an instrument on VSTi/MIDI goes to a MIDI port on a channel, chosen from a menu in "Plays on".
// Stage 8a: or it plays through a plugin inside Maket, chosen from the same menu; under the list the page looks
// for the plugins of this computer. The page knows nothing of plugins itself: it asks through the functions below.
// Stage 15c: an instrument on the open engine sends every note as an OSC message; "Plays on" asks for its address.

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../Model/Project.h"

class InstrumentsPage : public juce::Component,
                        private juce::Timer
{
public:
    InstrumentsPage();

    /** The project that is open, or null. */
    std::function<maket::Project*()> project;
    /** The list was changed: what plays reads it again. */
    std::function<void()> onChanged;
    /** Stage 7b: an instrument got another name (its voices follow: the open rolls and the surface are to be told). */
    std::function<void (const juce::String& was, maket::slots::VoiceEngine, const juce::String& now)> onRenamed;
    /** The levels the Mac's preferences hold for the synth and for the soundfonts, shown where an instrument has none. */
    std::function<double (maket::slots::VoiceEngine)> preferredLevel;
    /** Stage 8d: the MIDI outputs this computer has now (without Maket's own), and why a port is not open (empty: it is). */
    std::function<juce::StringArray()> midiPorts;
    std::function<juce::String (const juce::String& port)> midiPortProblem;

    // --- Stage 8a: plugins inside Maket ---
    struct PluginChoice { juce::String name, maker, format, description; };
    struct PluginStatus
    {
        juce::String words;         // what there is to say when the plugin is not simply loaded
        bool loaded = false;        // it sounds
        bool canTryAgain = false;   // switched off after a crash, or it failed
    };
    /** The instrument plugins found on this computer, in the order they are to be offered. */
    std::function<std::vector<PluginChoice>()> pluginChoices;
    std::function<PluginStatus (const juce::String& instrument)> pluginStatus;
    std::function<void (const juce::String& instrument)> showPluginWindow;
    std::function<void (const juce::String& instrument)> tryPluginAgain;
    /** Looks for plugins (`alsoLeftOut`: those left out before are tried again); and stops looking. */
    std::function<void (bool alsoLeftOut)> lookForPlugins;
    std::function<void()> stopLooking;
    /** In words while looking; empty when not. */
    std::function<juce::String()> lookingProgress;
    std::function<juce::StringArray()> pluginsLeftOut;
    /** The project was opened without its plugins; and "load them". */
    std::function<bool()> pluginsHeld;
    std::function<void()> loadHeldPlugins;
    /** A plugin is being loaded. */
    std::function<bool()> pluginsLoading;
    /** Stage 8c.3: the dials of the plugin an instrument plays through (its own, or its owner's), and the listening
        for one that is turned in the plugin's window. */
    std::function<std::vector<std::pair<juce::String, juce::String>> (const juce::String& instrument)> pluginDials;
    std::function<void (const juce::String& instrument, bool on)> listenForDial;
    std::function<std::pair<juce::String, juce::String> (const juce::String& instrument)> takeTurnedDial;
    /** Stage 8b.1: sends these messages at once, each to its port or plugin ("no bend" when an instrument's way of getting the pitch changes). */
    std::function<void (const std::vector<maket::midi::TimedMidi>&)> sendMidiNow;

    /** Reads the list again (the page was shown, a project was opened or closed, a roll was kept). */
    void refresh();

    int getHeightFor (int width) const;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;

private:
    enum Column { name = 0, engine, playsOn, level, pitch, usedBy, takeAway, numColumns };      // (level: for a conTimbre instrument, how its notes are addressed; pitch: stage 8b.1)
    juce::Rectangle<int> playerLine() const;        // stage 7e: the ePlayer's address, above the table
    void askPlayerAddress();
    void askMidiPort (int row);         // stage 8d; with the plugins of stage 8a
    void askPitch (int row);            // stage 8b.1: how an instrument on VSTi/MIDI gets its exact pitch
    void askOpenAddress (int row);      // stage 15c: where the notes of an instrument on the open engine go, and what they carry
    void askOpenRest (int row);         // stage 15d: what else its patch hears: the transport, curves as streams

    // Stage 8c.1: the routing table of the instrument that is chosen, in a panel under the list.
    juce::String shownInstrument;                               // its name; empty: none
    const maket::Project::Instrument* chosenRow() const;
    std::vector<maket::PlayRoute> routesShown() const;          // slots 2 and 3, and the lanes that have a say
    enum RouteColumn { routeSlot = 0, routeGoesTo, routeRange, routeTakeAway };
    int routesTop() const;
    juce::Rectangle<int> routeCell (int line, int column) const;
    void askRouteGoesTo (int line);
    void askRouteRange (int line);
    void askRouteLane();
    // Stage 8c.3: while a dial is waited for, turned in the plugin's window.
    juce::String learningFor;           // the instrument whose route waits; empty: none
    juce::String learningThrough;       // the instrument that owns the plugin
    maket::PlayRoute learningRoute;
    void startLearning (const maket::PlayRoute& route);
    void stopLearning();

    // Stage 8c.2: what the names in slot 1 send, for the same instrument, under its curves.
    enum SoundColumn { soundName = 0, soundSends, soundTakeAway };
    int soundsTop() const;
    juce::Rectangle<int> soundCell (int line, int column) const;
    juce::Rectangle<int> soundLeadLine() const;
    juce::Rectangle<int> soundCopyLine() const;
    void askSound (int line);           // line == the list's size: a new name
    void askSoundLead();
    void askSoundCopy();
    juce::Result applyPitch (const maket::Project::Instrument& was, const maket::PlayPitch& now, bool leadByHand);
    void setPitch (const maket::Project::Instrument& was, const maket::PlayPitch& now, bool leadByHand, const juce::String& said);
    void timerCallback() override;      // while plugins are looked for or loaded, the page shows how far it is
    juce::Rectangle<int> pluginsLine() const;
    void updatePluginButtons();
    juce::Rectangle<int> cell (int row, int column) const;
    int tableTop() const;
    bool canChange (int row, int column) const;
    void ask (const juce::String& title, const juce::String& text, const juce::String& value, std::function<juce::Result (const juce::String&)> take);
    void done (const juce::Result&, const juce::String& said);
    void addInstrument();

    std::vector<maket::Project::Instrument> rows;
    bool inProject = false;
    juce::String notice;
    juce::String saidAfterAsk;          // what the page says when the box that is open is answered well
    bool noticeIsProblem = false;
    juce::TextButton addButton;
    juce::TextButton lookButton, leftOutButton, loadButton;        // stage 8a
};
