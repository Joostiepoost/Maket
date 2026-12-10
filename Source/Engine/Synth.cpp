// Synth.cpp — see Synth.h.

#include "Synth.h"
#include "Soundfont.h"
#include "../Notation/Glides.h"

#include <algorithm>
#include <cmath>

namespace maket
{

namespace
{
    constexpr int controlStep = 16;         // samples between two readings of pitch and loudness; in between, a straight line
    constexpr size_t mostWaiting = 16384, mostFinished = 4096;

    /** Rounds the jump of a saw or a square off over one sample each side, so that it does not ring back as
        false tones (PolyBLEP). `t`: the phase, 0 to 1; `dt`: how far it goes per sample. */
    double roundedJump (double t, double dt)
    {
        if (t < dt)         { t /= dt;              return t + t - t * t - 1.0; }
        if (t > 1.0 - dt)   { t = (t - 1.0) / dt;   return t * t + t + t + 1.0; }
        return 0.0;
    }
}

const juce::StringArray& SynthNote::shapeNames()
{
    static const juce::StringArray names { "sine", "triangle", "saw", "square", "noise" };
    return names;
}

int SynthNote::shapeNamed (const juce::String& word)
{
    const auto w = word.trim().toLowerCase();
    if (w.startsWith ("tri")) return triangle;
    if (w.startsWith ("saw")) return saw;
    if (w.startsWith ("squ") || w.startsWith ("pulse") || w == "rect") return square;
    if (w.startsWith ("noi")) return noise;
    return sine;
}

int SynthNote::filterNamed (const juce::String& word)
{
    const auto w = word.trim().toLowerCase();
    if (w == "lp" || w.startsWith ("low")) return lowPass;
    if (w == "hp" || w.startsWith ("high")) return highPass;
    if (w == "bp" || w.startsWith ("band")) return bandPass;
    return noFilter;
}

double Synth::curveAt (const std::vector<SynthNote::LevelPoint>& points, double ms)
{
    if (points.empty()) return 0.0;
    const auto* before = &points.front();
    if (ms <= before->ms) return before->value;
    for (size_t i = 1; i < points.size(); ++i)
    {
        const auto& p = points[i];
        if (ms <= p.ms)
        {
            const double length = p.ms - before->ms;
            const double t = length > 0.0 ? (ms - before->ms) / length : 1.0;
            return before->value + (p.value - before->value) * notation::slopeCurve (t, p.slope);
        }
        before = &p;
    }
    return points.back().value;
}

Synth::Synth()
{
    waiting.reserve (mostWaiting);
    voices.reserve ((size_t) maxVoices);
    finished.reserve (mostFinished);
}

void Synth::prepare (double sampleRateToUse)
{
    if (fonts != nullptr) fonts->prepare (sampleRateToUse);
    const juce::ScopedLock sl (lock);
    sampleRate = sampleRateToUse > 0.0 ? sampleRateToUse : 48000.0;
}

void Synth::setStandardPitch (double hz)
{
    standardPitch.store (hz);
    if (fonts != nullptr) fonts->setStandardPitch (hz);
}

void Synth::addNotes (std::vector<SynthNote> notes)
{
    // Stage 4g.2: the notes of soundfont voices go on to their player (without one they are silent).
    if (std::any_of (notes.begin(), notes.end(), [] (const SynthNote& n) { return n.soundfont; }))
    {
        std::vector<SynthNote> mine, theirs;
        for (auto& n : notes) (n.soundfont ? theirs : mine).push_back (std::move (n));
        if (fonts != nullptr) fonts->addNotes (std::move (theirs));
        notes = std::move (mine);
        if (notes.empty()) return;
    }

    // Memory is asked for and given back here, outside the lock: the audio thread never waits for that.
    // Only this thread adds notes, so between the two locks the list of waiting notes can only get shorter.
    std::vector<SynthNote> old, fresh, grown;
    fresh.reserve (mostFinished);
    bool roomNeeded = false;
    size_t have = 0;
    {
        const juce::ScopedLock sl (lock);
        have = waiting.size();
        roomNeeded = waiting.capacity() < have + notes.size();
    }
    if (roomNeeded) grown.reserve (2 * (have + notes.size()));
    {
        const juce::ScopedLock sl (lock);
        old.swap (finished);
        finished.swap (fresh);
        if (roomNeeded)
        {
            for (auto& n : waiting) grown.push_back (std::move (n));
            waiting.swap (grown);
        }
        for (auto& n : notes)
            if (n.end > n.start) waiting.push_back (std::move (n));
    }
}

void Synth::allNotesOff()
{
    if (fonts != nullptr) fonts->allNotesOff();
    std::vector<SynthNote> old, were;
    {
        const juce::ScopedLock sl (lock);
        old.swap (finished);
        finished.reserve (mostFinished);
        were.swap (waiting);
        waiting.reserve (mostWaiting);
        offWanted.store (true);             // what sounds is released by the audio thread at its next block
    }
}

int Synth::numNotes() const
{
    const int ofFonts = fonts != nullptr ? fonts->numNotes() : 0;
    const juce::ScopedLock sl (lock);
    return (int) (waiting.size() + voices.size()) + ofFonts;
}

double Synth::glideAt (const SynthNote& note, double position)
{
    if (note.glide.size() < 2) return 0.0;
    const auto* before = &note.glide.front();
    if (position <= before->position) return before->cents;
    for (size_t i = 1; i < note.glide.size(); ++i)
    {
        const auto& p = note.glide[i];
        if (position <= p.position)
        {
            const double length = p.position - before->position;
            const double t = length > 0.0 ? (position - before->position) / length : 1.0;
            return before->cents + (p.cents - before->cents) * notation::slopeCurve (t, p.slope);
        }
        before = &p;
    }
    return note.glide.back().cents;
}

double Synth::levelAt (const SynthNote& note, double ms)
{
    if (note.levels.empty()) return 127.0;
    const auto* before = &note.levels.front();
    if (ms <= before->ms) return before->value;
    for (size_t i = 1; i < note.levels.size(); ++i)
    {
        const auto& p = note.levels[i];
        if (ms <= p.ms)
        {
            const double length = p.ms - before->ms;
            const double t = length > 0.0 ? (ms - before->ms) / length : 1.0;
            return before->value + (p.value - before->value) * notation::slopeCurve (t, p.slope);
        }
        before = &p;
    }
    return note.levels.back().value;
}

void Synth::render (float* left, float* right, int numSamples, double clock)
{
    if (fonts != nullptr) fonts->render (left, right, numSamples, clock);       // stage 4g.2: the soundfont voices
    const juce::ScopedLock sl (lock);
    if (numSamples <= 0) return;

    const double msPerSample = 1000.0 / sampleRate;
    const double blockEnd = clock + numSamples * msPerSample;
    const double pitch = standardPitch.load(), level = gain.load();
    const double attackNow = attackTime.load(), releaseNow = releaseTime.load();      // (the preferences)

    // Stop: what sounds is released from now.
    if (offWanted.exchange (false))
        for (auto& v : voices)
            if (! v.cut) { v.cut = true; v.cutAt = clock; }

    // Notes that begin before this block ends get a voice.
    {
        size_t kept = 0;
        for (size_t i = 0; i < waiting.size(); ++i)
        {
            auto& n = waiting[i];
            if (n.start < blockEnd)
            {
                if (n.end + releaseNow > clock && (int) voices.size() < maxVoices)
                {
                    voices.emplace_back();
                    voices.back().note = std::move (n);
                }
                else if (finished.size() < mostFinished) finished.push_back (std::move (n));     // over already, or no voice free
            }
            else
            {
                if (kept != i) waiting[kept] = std::move (n);
                ++kept;
            }
        }
        waiting.resize (kept);
    }

    for (auto& v : voices)
    {
        const auto& n = v.note;
        const double end = v.cut ? std::min (n.end, std::max (v.cutAt, n.start)) : n.end;
        const double length = n.end - n.start;
        const double velocity = juce::jlimit (0, 127, n.velocity) / 127.0;

        auto readAt = [&] (double t, double& amplitude, double& increment)
        {
            const double into = t - n.start;
            if (into < 0.0 || t >= end + releaseNow) { amplitude = 0.0; }
            else
            {
                const double held = std::min (into, end - n.start);
                double envelope = std::min (1.0, into / attackNow);
                if (t > end) envelope *= std::max (0.0, 1.0 - (t - end) / releaseNow);
                amplitude = envelope * velocity * (levelAt (n, held) / 127.0) * (n.gain >= 0.0 ? n.gain : level);      // (stage 7a: the instrument's level, when it has one)
            }
            const double position = length > 0.0 ? juce::jlimit (0.0, 1.0, into / length) : 0.0;
            increment = frequencyOf (n.cents + glideAt (n, position), pitch) / sampleRate;
        };

        // Stage 4g.1: the sound. A plain sine without a filter takes the short way it always took.
        const bool plain = n.shape == SynthNote::sine && n.morph.empty() && n.filter == SynthNote::noFilter;
        double morph = -1.0, a1 = 0.0, a2 = 0.0, a3 = 0.0, damping = 2.0;
        auto readSound = [&] (double t)
        {
            const double held = juce::jlimit (0.0, std::max (0.0, end - n.start), t - n.start);
            morph = n.morph.empty() ? -1.0 : juce::jlimit (0.0, 1.0, curveAt (n.morph, held));
            if (n.filter == SynthNote::noFilter) return;
            const double hz = std::min (cutoffHz (n.cutoff.empty() ? 0.5 : curveAt (n.cutoff, held)), 0.45 * sampleRate);
            const double g = std::tan (juce::MathConstants<double>::pi * hz / sampleRate);
            damping = 2.0 - 1.96 * juce::jlimit (0.0, 1.0, n.resonance.empty() ? 0.0 : curveAt (n.resonance, held));
            a1 = 1.0 / (1.0 + g * (g + damping));
            a2 = g * a1;
            a3 = g * a2;
        };
        // One sample of the note's wave at its phase, through its filter.
        auto sound = [&] (double increment)
        {
            const double p = v.phase - std::floor (v.phase), dt = std::min (std::abs (increment), 0.25);
            const double sineNow = std::sin (juce::MathConstants<double>::twoPi * p);
            double x = sineNow;
            // (The saw falls, 1 down to -1: its first partial then moves with the sine, and the two blend without a dip.)
            if (morph >= 0.0) x = sineNow + ((1.0 - 2.0 * p + roundedJump (p, dt)) - sineNow) * morph;
            else switch (n.shape)
            {
                case SynthNote::triangle:   x = 1.0 - 4.0 * std::abs (p - 0.5); break;
                case SynthNote::saw:        x = 1.0 - 2.0 * p + roundedJump (p, dt); break;
                case SynthNote::square:     { const double q = p + 0.5 - std::floor (p + 0.5); x = (p < 0.5 ? 1.0 : -1.0) + roundedJump (p, dt) - roundedJump (q, dt); break; }
                case SynthNote::noise:      v.seed ^= v.seed << 13; v.seed ^= v.seed >> 17; v.seed ^= v.seed << 5; x = (double) v.seed / 2147483648.0 - 1.0; break;
                default: break;
            }
            if (n.filter == SynthNote::noFilter) return x;
            const double v3 = x - v.ic2, v1 = a1 * v.ic1 + a2 * v3, v2 = v.ic2 + a2 * v.ic1 + a3 * v3;
            v.ic1 = 2.0 * v1 - v.ic1;
            v.ic2 = 2.0 * v2 - v.ic2;
            return n.filter == SynthNote::lowPass ? v2 : n.filter == SynthNote::bandPass ? v1 : x - damping * v1 - v2;
        };

        int done = 0;
        if (! v.started)
        {
            readAt (clock, v.lastAmplitude, v.lastIncrement);
            v.started = true;
            v.seed ^= (juce::uint32) (n.cents * 131.0) + (juce::uint32) (n.start * 7.0);
            if (v.seed == 0) v.seed = 0x9e3779b9u;
        }
        while (done < numSamples)
        {
            const int count = std::min (controlStep, numSamples - done);
            double amplitude, increment;
            readAt (clock + (done + count) * msPerSample, amplitude, increment);
            if (! plain) readSound (clock + (done + count) * msPerSample);

            // The note begins inside this piece: no straight line from silence across its first sample.
            const double pieceStart = clock + done * msPerSample;
            const bool beginsHere = n.start >= pieceStart && n.start < pieceStart + count * msPerSample;

            // Sample i of the piece sounds at pieceStart + i samples and takes the values of that moment:
            // the piece's first values were read for pieceStart, its last are those of the next piece's start.
            const double amplitudeStep = (amplitude - v.lastAmplitude) / count, incrementStep = (increment - v.lastIncrement) / count;
            double a = v.lastAmplitude, inc = v.lastIncrement;
            for (int i = 0; i < count; ++i)
            {
                double out = 0.0;
                if (beginsHere)
                {
                    // Exact, sample by sample, for the few samples around the start.
                    double exactA, exactInc;
                    readAt (pieceStart + i * msPerSample, exactA, exactInc);
                    if (exactA > 0.0) { v.phase += exactInc; out = exactA * (plain ? std::sin (juce::MathConstants<double>::twoPi * v.phase) : sound (exactInc)); }
                }
                else if (a > 0.0 || amplitude > 0.0)
                {
                    v.phase += inc;
                    out = a * (plain ? std::sin (juce::MathConstants<double>::twoPi * v.phase) : sound (inc));
                }
                a += amplitudeStep;
                inc += incrementStep;
                if (v.phase >= 1.0) v.phase -= std::floor (v.phase);
                const auto sample = (float) out;
                if (left != nullptr)  left[done + i] += sample;
                if (right != nullptr) right[done + i] += sample;
            }
            v.lastAmplitude = amplitude;
            v.lastIncrement = increment;
            done += count;
        }
    }

    // Voices that are over leave; their notes are freed outside the audio thread.
    {
        size_t kept = 0;
        for (size_t i = 0; i < voices.size(); ++i)
        {
            auto& v = voices[i];
            const double end = v.cut ? std::min (v.note.end, std::max (v.cutAt, v.note.start)) : v.note.end;
            if (blockEnd >= end + releaseNow)        // (the preference read above)
            {
                if (finished.size() < mostFinished) finished.push_back (std::move (v.note));
            }
            else
            {
                if (kept != i) voices[kept] = std::move (v);
                ++kept;
            }
        }
        voices.resize (kept);
    }

    // Many notes together can pass full scale: the top is rounded off instead of cut.
    for (auto* channel : { left, right })
        if (channel != nullptr)
            for (int i = 0; i < numSamples; ++i)
            {
                const float x = channel[i];
                if (x > 0.8f)        channel[i] = 0.8f + 0.2f * std::tanh ((x - 0.8f) / 0.2f);
                else if (x < -0.8f)  channel[i] = -0.8f - 0.2f * std::tanh ((-x - 0.8f) / 0.2f);
            }
}

} // namespace maket
