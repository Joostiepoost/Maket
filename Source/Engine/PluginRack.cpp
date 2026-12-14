// PluginRack.cpp — see PluginRack.h.

#include "PluginRack.h"

#include <algorithm>
#include <cmath>

namespace maket
{

namespace
{
    constexpr size_t spentRoom = 8192;
}

PluginRack::PluginRack()
{
    spent.reserve (spentRoom);
    scratch.setSize (2, largestBlock);
}

void PluginRack::prepare (double rate, int block)
{
    std::vector<std::shared_ptr<HostedInstrument>> all;
    {
        const juce::ScopedLock sl (lock);
        sampleRate = rate > 0.0 ? rate : 48000.0;
        largestBlock = std::max (16, block);
        scratch.setSize (2, largestBlock, false, false, true);
        for (auto& s : slots)
        {
            s.midi.ensureSize (4096);
            all.push_back (s.instrument);
        }
    }
    // Outside the lock: a plugin may take its time, and the audio thread must not wait for it. (It is called before
    // the output's first block, or while the output is being set up again.)
    for (auto& instrument : all)
        if (instrument != nullptr) instrument->prepare (sampleRate, largestBlock);
}

PluginRack::Slot* PluginRack::slot (const juce::String& name)
{
    for (auto& s : slots)
        if (s.name == name) return &s;
    return nullptr;
}

std::shared_ptr<HostedInstrument> PluginRack::set (const juce::String& name, std::shared_ptr<HostedInstrument> instrument)
{
    if (instrument != nullptr) instrument->prepare (sampleRate, largestBlock);
    freeSpent();
    std::shared_ptr<HostedInstrument> before;
    const juce::ScopedLock sl (lock);
    if (auto* s = slot (name))
    {
        before = std::move (s->instrument);
        if (instrument != nullptr) { s->instrument = std::move (instrument); s->midi.clear(); }
        else slots.erase (slots.begin() + (s - slots.data()));
    }
    else if (instrument != nullptr)
    {
        Slot made;
        made.name = name;
        made.instrument = std::move (instrument);
        made.midi.ensureSize (4096);
        slots.push_back (std::move (made));
    }
    return before;
}

bool PluginRack::has (const juce::String& name) const
{
    const juce::ScopedLock sl (lock);
    for (const auto& s : slots)
        if (s.name == name) return true;
    return false;
}

juce::StringArray PluginRack::names() const
{
    juce::StringArray all;
    const juce::ScopedLock sl (lock);
    for (const auto& s : slots) all.add (s.name);
    return all;
}

std::vector<std::shared_ptr<HostedInstrument>> PluginRack::clear()
{
    std::vector<std::shared_ptr<HostedInstrument>> all;
    Waiting forgotten;
    {
        const juce::ScopedLock sl (lock);
        for (auto& s : slots) all.push_back (std::move (s.instrument));
        slots.clear();
        forgotten.swap (waiting);
    }
    freeSpent();
    return all;
}

void PluginRack::setLevel (const juce::String& name, double dB)
{
    const juce::ScopedLock sl (lock);
    if (auto* s = slot (name)) s->gain = (float) std::pow (10.0, juce::jlimit (-100.0, 24.0, dB) / 20.0);
}

void PluginRack::addMidi (const std::vector<midi::TimedMidi>& messages, int tag)
{
    freeSpent();
    if (messages.empty()) return;
    // The nodes are made before the lock is taken: the audio thread waits for the linking in only.
    Waiting fresh;
    for (const auto& m : messages)
        fresh.insert (fresh.end(), { m.time, Event { midi::instrumentOfPluginPort (m.port), m.message, tag, m.dial, (float) m.value } });
    const juce::ScopedLock sl (lock);
    while (! fresh.empty())
    {
        auto node = fresh.extract (fresh.begin());
        waiting.insert (waiting.upper_bound (node.key()), std::move (node));       // after those of the same moment
    }
}

void PluginRack::sendNow (const midi::TimedMidi& message)
{
    auto now = message;
    now.time = 0.0;         // before anything that waits: the next block's first sample
    Waiting fresh;
    fresh.insert ({ now.time, Event { midi::instrumentOfPluginPort (now.port), now.message, -1, now.dial, (float) now.value } });
    const juce::ScopedLock sl (lock);
    auto node = fresh.extract (fresh.begin());
    waiting.insert (waiting.upper_bound (node.key()), std::move (node));
}

void PluginRack::clearWaiting (int tag)
{
    Waiting forgotten;
    {
        const juce::ScopedLock sl (lock);
        for (auto it = waiting.begin(); it != waiting.end();)
        {
            if (it->second.tag != tag) { ++it; continue; }
            const auto next = std::next (it);
            forgotten.insert (waiting.extract (it));
            it = next;
        }
    }
    freeSpent();
}

int PluginRack::numWaiting() const
{
    const juce::ScopedLock sl (lock);
    return (int) waiting.size();
}

int PluginRack::takeDropped()
{
    const juce::ScopedLock sl (lock);
    const int n = dropped;
    dropped = 0;
    return n;
}

void PluginRack::freeSpent()
{
    std::vector<Waiting::node_type> gone;
    gone.reserve (spentRoom);
    {
        const juce::ScopedLock sl (lock);
        gone.swap (spent);      // the audio thread gets the fresh, roomy one
    }
}

void PluginRack::render (float* left, float* right, int numSamples, double clockOfFirstSample)
{
    const juce::ScopedLock sl (lock);
    if (slots.empty() && waiting.empty()) return;
    // A block larger than the one the instruments were prepared for goes in parts.
    for (int done = 0; done < numSamples;)
    {
        const int part = std::min (largestBlock, numSamples - done);
        renderPart (left != nullptr ? left + done : nullptr, right != nullptr ? right + done : nullptr, part, clockOfFirstSample + done * 1000.0 / sampleRate);
        done += part;
    }
}

void PluginRack::renderPart (float* left, float* right, int numSamples, double clockOfFirstSample)
{
    // The messages that fall into this block, each at its sample.
    const double blockEnd = clockOfFirstSample + numSamples * 1000.0 / sampleRate;
    while (! waiting.empty() && waiting.begin()->first < blockEnd)
    {
        auto node = waiting.extract (waiting.begin());
        // Its place is limited to the block before it is made a whole number. A message "for now" has the time 0, and
        // the clock counts the ms since the computer started: turned into a whole number first, that distance did
        // not fit, and for half of every 25 hours such a message landed on the block's last sample in place of its
        // first (found on Joost's Mac, 14 Dec 2026).
        const double place = (node.key() - clockOfFirstSample) * sampleRate / 1000.0;
        const int sample = place <= 0.0 ? 0 : place >= (double) (numSamples - 1) ? numSamples - 1 : (int) std::lround (place);
        if (auto* s = slot (node.mapped().instrument))
        {
            // Stage 8c.3: a dial is set before the block is worked out (in the block where its moment lies).
            if (node.mapped().dial.isNotEmpty()) { if (s->instrument != nullptr) s->instrument->setDial (node.mapped().dial, node.mapped().value); }
            else                                 s->midi.addEvent (node.mapped().message, sample);
        }
        else ++dropped;
        if (spent.size() < spent.capacity()) spent.push_back (std::move (node));     // freed outside the audio thread
    }

    for (auto& s : slots)
    {
        if (s.instrument == nullptr) { s.midi.clear(); continue; }
        juce::AudioBuffer<float> block (scratch.getArrayOfWritePointers(), 2, numSamples);
        block.clear();
        s.instrument->process (block, s.midi);
        s.midi.clear();
        if (left != nullptr)  juce::FloatVectorOperations::addWithMultiply (left, block.getReadPointer (0), s.gain, numSamples);
        if (right != nullptr) juce::FloatVectorOperations::addWithMultiply (right, block.getReadPointer (1), s.gain, numSamples);
    }
}

} // namespace maket
