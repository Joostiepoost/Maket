// InstrumentsPage.h — the page "Instruments" of the utilities tab (stage 7a).
//
// The project's list of instruments: what its voices play on. A row per instrument: its name, its engine, the
// ePlayer's voice of an instrument on conTimbre, the level of one on the synth or on a soundfont. A click on a
// name, a number or a level changes it; the cross at a row's end takes the instrument away. The list makes itself
// from the project's rolls (Project.h).
// Stage 7e: above the list the address of the project's ePlayer; per conTimbre instrument how its notes are
// addressed (by number, the standard, or by pitch).
// Stage 8d: an instrument on VSTi/MIDI goes to a MIDI port on a channel, chosen from a menu in "Plays on".

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../Model/Project.h"

class InstrumentsPage : public juce::Component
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

    /** Reads the list again (the page was shown, a project was opened or closed, a roll was kept). */
    void refresh();

    int getHeightFor (int width) const;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;

private:
    enum Column { name = 0, engine, playsOn, level, usedBy, takeAway, numColumns };     // (level: for a conTimbre instrument, how its notes are addressed)
    juce::Rectangle<int> playerLine() const;        // stage 7e: the ePlayer's address, above the table
    void askPlayerAddress();
    void askMidiPort (int row);         // stage 8d
    juce::Rectangle<int> cell (int row, int column) const;
    int tableTop() const;
    bool canChange (int row, int column) const;
    void ask (const juce::String& title, const juce::String& text, const juce::String& value, std::function<juce::Result (const juce::String&)> take);
    void done (const juce::Result&, const juce::String& said);
    void addInstrument();

    std::vector<maket::Project::Instrument> rows;
    bool inProject = false;
    juce::String notice;
    bool noticeIsProblem = false;
    juce::TextButton addButton;
};
