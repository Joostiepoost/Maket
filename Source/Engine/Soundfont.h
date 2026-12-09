// Soundfont.h — Maket's soundfont player (stage 4g.2): the notes of the voices whose engine is "soundfont".
//
// It plays SoundFont 2 files (.sf2) with TinySoundFont (ThirdParty/TinySoundFont). A soundfont player is made for
// MIDI: twelve keys to the octave and one sound setting per channel. Maket's notes have an exact pitch, a glide,
// a level curve and a filter each. So every sounding note gets a small player of its own, all of them sharing the
// samples of the file that was loaded once:
//
//   sound       slot 1, "piano.sf2 Grand Piano": the file and its preset (looked up when the note is handed over)
//   pitch       the nearest key is struck, and tuned to the note's cents on the standard pitch; a glide is
//               followed by tuning on
//   velocity    given to the soundfont: it chooses the layer and the loudness as the file defines
//   level       slot 2, 0 to 127 along the note, as on the synth
//   volume      slot 3, in dB along the note
//   filter      slots 4, 5 and 6, the same filter as the synth's (Synth.cpp), after the soundfont's own sound
//   ending      at the note's end the key is released: the soundfont's own release sounds
//
// Notes come the same way as the synth's (`NoteSink`), on the same clock; `render` runs in the audio thread and
// never waits for memory or for the disk: every player is made when its file is loaded.

#pragma once

#include "Synth.h"

#include <memory>

struct tsf;

namespace maket
{

class SoundfontPlayer : public NoteSink
{
public:
    SoundfontPlayer();
    ~SoundfontPlayer() override;

    /** How many notes of one soundfont file sound together; one more takes the place of the oldest that is dying away. */
    static constexpr int notesPerFont = 48;

    // --- The files (message thread) ---

    /** Loads the .sf2 files of a folder, by name, in place of all that was loaded. Files that are loaded already
        and have not changed are kept. Returns a line for every file that could not be read. */
    juce::StringArray loadFolder (const juce::File& folder);
    /** Loads one file, in place of a loaded one of the same name. */
    juce::Result load (const juce::File& file);
    void clear();

    juce::StringArray fileNames() const;
    /** Every preset of every file as slot 1 takes it: "piano.sf2 Grand Piano". */
    juce::StringArray soundNames() const;
    juce::StringArray presetNames (const juce::String& fileName) const;

    /** What a slot 1 text stands for. A text without a file ("Grand Piano") is looked for in every file; a preset
        that is not found gives the file's first; a file that is not loaded gives the first file. */
    struct Found
    {
        int font = -1, preset = -1;         // -1: nothing is loaded
        bool exact = false;                 // the file and the preset were both found as named
        juce::String name;                  // what plays: "piano.sf2 Grand Piano"
    };
    Found find (const juce::String& sound) const;

    // --- Sound ---

    void prepare (double sampleRateToUse);
    void setStandardPitch (double hz)               { standardPitch.store (hz); }
    /** The level of the soundfont's own full scale, in dB. */
    void setLevel (double dB)                       { gain.store (std::pow (10.0, dB / 20.0)); }

    void addNotes (std::vector<SynthNote> notes) override;
    void allNotesOff() override;

    /** Adds the sound to `left` and `right` (either may be null), as `Synth::render`. */
    void render (float* left, float* right, int numSamples, double clockOfFirstSample);

    /** How many notes sound or wait. */
    int numNotes() const;

private:
    struct Font;
    struct Waiting { SynthNote note; int font = -1, preset = -1; };
    struct Voice
    {
        SynthNote note;
        int font = -1, preset = -1, player = -1, key = 60;
        bool started = false, released = false, cut = false, over = false;
        double lastGain = 0.0, cutGain = 1.0;
        double ic[4] = { 0.0, 0.0, 0.0, 0.0 };          // the filter's memory, left and right
    };

    Found findIn (const juce::String& sound) const;    // (with `fontsLock` held)
    void setOutput (Font&) const;

    juce::CriticalSection fontsLock;                    // the list of files; never taken by the audio thread
    juce::CriticalSection lock;                         // what waits and what sounds
    std::vector<std::unique_ptr<Font>> fonts;
    std::vector<Waiting> waiting;
    std::vector<Voice> voices;
    std::vector<SynthNote> finished;                    // set aside in the audio thread, freed outside it
    std::vector<float> scratch;
    double sampleRate = 48000.0;
    std::atomic<double> standardPitch { 442.0 }, gain { 0.25 };
    std::atomic<bool> offWanted { false };

    JUCE_DECLARE_NON_COPYABLE (SoundfontPlayer)
};

} // namespace maket
