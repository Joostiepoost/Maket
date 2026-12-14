// PluginRack.h — the instrument plugins that sound inside Maket (stage 8a).
//
// The rack is the part of the hosting that has no interface code and knows
// no plugin format. It holds one instrument per project instrument that has
// a plugin, each behind one narrow doorway (HostedInstrument): get ready,
// take the MIDI of a block and give its sound, nothing more. The app puts a
// real plugin behind the doorway (Source/Plugins); the checks put a made-up
// one there. A plugin that runs apart from Maket, in a helper program, can
// later stand behind the same doorway without the rack or the transport
// knowing (Joost, 13 Dec 2026: the doorway is kept open for that).
//
// MIDI comes in with clock times, as the synth's notes do: the transport
// hands over a pass ahead of time, and with every block of sound the rack
// puts the messages that fall into it at their sample. So a plugin's notes
// are exact to the sample and in time with the synth and the sounds of the
// build surface.
//
// The messages are those of MidiMapping, addressed to a "plugin port": the
// port's name stands for the instrument (`midi::pluginPort`).

#pragma once

#include <JuceHeader.h>
#include <map>
#include <memory>
#include <vector>

#include "MidiMapping.h"

namespace maket
{

/** The doorway: what Maket asks of an instrument plugin. `process` is called on the audio thread. */
class HostedInstrument
{
public:
    virtual ~HostedInstrument() = default;
    /** Before the first block, and again when the audio output changes its rate or its block. */
    virtual void prepare (double sampleRate, int largestBlock) = 0;
    /** One block: `midi` holds the messages of the block at their samples; the sound goes into `stereo` (two
        channels, as many samples as the block has), which arrives silent. */
    virtual void process (juce::AudioBuffer<float>& stereo, juce::MidiBuffer& midi) = 0;
    /** Stage 8c.3: one of its dials is set, to a part of its travel (0 to 1), before the block that comes next. On the
        audio thread. An instrument without such a dial lets it pass. */
    virtual void setDial (const juce::String& /*id*/, float /*value*/) {}
};

class PluginRack
{
public:
    PluginRack();

    /** The audio output's rate and largest block. Tells every instrument. */
    void prepare (double sampleRate, int largestBlock);
    double getSampleRate() const                { return sampleRate; }
    int getLargestBlock() const                 { return largestBlock; }

    /** Puts an instrument in the rack under the project instrument's name (it is prepared first), or with null takes
        it out. What was there before is given back, to be let go of outside the audio thread's way. */
    std::shared_ptr<HostedInstrument> set (const juce::String& name, std::shared_ptr<HostedInstrument> instrument);
    bool has (const juce::String& name) const;
    juce::StringArray names() const;
    /** Takes every instrument out. */
    std::vector<std::shared_ptr<HostedInstrument>> clear();

    /** The level of an instrument in dB (0 when never set). */
    void setLevel (const juce::String& name, double dB);

    /** Messages for the rack's instruments, each with the clock time at which it is to be heard and a plugin port
        (`midi::pluginPort`). Messages of one moment keep the order they were given. `tag` marks whose they are. */
    void addMidi (const std::vector<midi::TimedMidi>& messages, int tag = 0);
    /** A message for the very next block (a stop: note-offs, "all notes off"). */
    void sendNow (const midi::TimedMidi& message);
    /** Forgets what still waits with this tag. */
    void clearWaiting (int tag);
    int numWaiting() const;
    /** Messages that came for an instrument the rack does not hold, since the last call. */
    int takeDropped();

    /** One block of sound, added to `left` and `right` (either may be null). `clockOfFirstSample`: the moment (ms, on
        OscScheduler's clock) at which the block's first sample is heard. Audio thread. */
    void render (float* left, float* right, int numSamples, double clockOfFirstSample);

private:
    struct Event
    {
        juce::String instrument;
        juce::MidiMessage message;
        int tag = 0;
        juce::String dial;      // stage 8c.3: not empty: no MIDI, but this dial set to `value`
        float value = 0.0f;
    };
    struct Slot
    {
        juce::String name;
        std::shared_ptr<HostedInstrument> instrument;
        float gain = 1.0f;
        juce::MidiBuffer midi;
    };
    using Waiting = std::multimap<double, Event>;

    Slot* slot (const juce::String& name);
    void renderPart (float* left, float* right, int numSamples, double clockOfFirstSample);
    void freeSpent();

    mutable juce::CriticalSection lock;
    std::vector<Slot> slots;
    Waiting waiting;
    std::vector<Waiting::node_type> spent;      // taken in the audio thread, freed outside it
    juce::AudioBuffer<float> scratch;
    double sampleRate = 48000.0;
    int largestBlock = 512;
    int dropped = 0;

    JUCE_DECLARE_NON_COPYABLE (PluginRack)
};

} // namespace maket
