// Synth.cpp — see Synth.h.

#include "Synth.h"
#include "Soundfont.h"
#include "../Notation/Glides.h"

#include <algorithm>
#include <array>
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

    // Stage 7f: the sounds take several sines a sample, so the sine is read from a table (a straight line between
    // two of its 4096 places: wrong by less than a millionth).
    constexpr int tableSize = 4096;
    const std::array<double, tableSize + 1>& sineTable()
    {
        static const auto table = []
        {
            std::array<double, tableSize + 1> t {};
            for (int i = 0; i <= tableSize; ++i) t[(size_t) i] = std::sin (juce::MathConstants<double>::twoPi * i / tableSize);
            return t;
        }();
        return table;
    }
    /** The sine of a phase counted in turns (1 = a whole period); any value, also negative. */
    inline double turnSine (const std::array<double, tableSize + 1>& table, double turns)
    {
        const double at = (turns - std::floor (turns)) * tableSize;
        const int i = (int) at;
        return table[(size_t) i] + (at - i) * (table[(size_t) i + 1] - table[(size_t) i]);
    }
    constexpr double perTurn = 1.0 / juce::MathConstants<double>::twoPi;       // a bending in radians, as turns
    constexpr double bellRatio = 1.4, pluckRatio = 3.011;                      // the second sine of a bell; the one that makes a pluck metallic
    constexpr double padSide = 0.4;                                            // a pad's two side voices beside its middle one
}

const juce::StringArray& SynthNote::shapeNames()
{
    static const juce::StringArray names { "sine", "triangle", "saw", "square", "noise", "bell", "reed", "pluck", "organ", "pad" };
    return names;
}

int SynthNote::shapeNamed (const juce::String& word)
{
    const auto w = word.trim().toLowerCase();
    if (w.startsWith ("tri")) return triangle;
    if (w.startsWith ("saw")) return saw;
    if (w.startsWith ("squ") || w.startsWith ("pulse") || w == "rect") return square;
    if (w.startsWith ("noi")) return noise;
    if (w.startsWith ("bel")) return bell;              // stage 7f
    if (w.startsWith ("ree")) return reed;
    if (w.startsWith ("plu")) return pluck;
    if (w.startsWith ("org")) return organ;
    if (w == "pad") return pad;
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

double Synth::ringTime (int shape, double hz)
{
    const double low = 261.63 / std::max (20.0, hz);        // 1 at middle C; more for lower notes
    if (shape == SynthNote::bell)  return juce::jlimit (0.5, 7.0, 2.8 * std::pow (low, 0.5));
    if (shape == SynthNote::pluck) return juce::jlimit (0.25, 5.0, 1.5 * std::pow (low, 0.6));
    return 0.0;
}

double Synth::attackFor (int shape, double preferred, double length)
{
    switch (shape)
    {
        case SynthNote::bell:
        case SynthNote::pluck:  return std::min (preferred, 3.0);
        case SynthNote::organ:  return std::max (preferred, 20.0);
        case SynthNote::pad:    return std::max (preferred, std::min (300.0, 0.4 * std::max (0.0, length)));
        default:                return preferred;
    }
}

double Synth::releaseFor (int shape, double preferred)
{
    switch (shape)
    {
        case SynthNote::bell:   return std::max (preferred, 150.0);
        case SynthNote::pluck:
        case SynthNote::organ:  return std::max (preferred, 80.0);
        case SynthNote::pad:    return std::max (preferred, 450.0);
        default:                return preferred;
    }
}

Synth::Synth()
{
    sineTable();                            // (made here, never in the audio thread)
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
                if (n.end + releaseFor (n.shape, releaseNow) > clock && (int) voices.size() < maxVoices)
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
        // Stage 7f: a sound has its own fades, and a bell or a pluck rings out by itself.
        const bool isSound = SynthNote::isSound (n.shape);
        const double attackOfNote = attackFor (n.shape, attackNow, length), releaseOfNote = releaseFor (n.shape, releaseNow);
        const double ring = isSound ? ringTime (n.shape, frequencyOf (n.cents, pitch)) : 0.0;

        auto readAt = [&] (double t, double& amplitude, double& increment)
        {
            const double into = t - n.start;
            if (into < 0.0 || t >= end + releaseOfNote) { amplitude = 0.0; }
            else
            {
                const double held = std::min (into, end - n.start);
                double envelope = std::min (1.0, into / attackOfNote);
                if (t > end) envelope *= std::max (0.0, 1.0 - (t - end) / releaseOfNote);
                if (ring > 0.0) envelope *= std::exp (-(into + n.elapsed) / (1000.0 * ring));
                amplitude = envelope * velocity * (levelAt (n, held) / 127.0) * (n.gain >= 0.0 ? n.gain : level);      // (stage 7a: the instrument's level, when it has one)
            }
            const double position = length > 0.0 ? juce::jlimit (0.0, 1.0, into / length) : 0.0;
            increment = frequencyOf (n.cents + glideAt (n, position), pitch) / sampleRate;
        };

        // Stage 4g.1: the sound. A plain sine without a filter takes the short way it always took.
        const bool plain = n.shape == SynthNote::sine && n.morph.empty() && n.filter == SynthNote::noFilter;
        double morph = -1.0, a1 = 0.0, a2 = 0.0, a3 = 0.0, damping = 2.0;
        const auto& sines = sineTable();
        auto readSound = [&] (double t)
        {
            const double held = juce::jlimit (0.0, std::max (0.0, end - n.start), t - n.start);
            morph = n.morph.empty() ? -1.0 : juce::jlimit (0.0, 1.0, curveAt (n.morph, held));
            if (isSound)
            {
                // The colour (slot 3; a quarter without a curve). On bell, reed and pluck a louder note is also brighter.
                const double colour = morph < 0.0 ? SynthNote::defaultColour : morph;
                const double bright = juce::jlimit (0.0, 1.0, colour * (0.55 + 0.9 * velocity));
                const double seconds = std::max (0.0, t - n.start + n.elapsed) / 1000.0;
                // How many partials fit under half the sample rate at the pitch of this moment: the bending is held
                // back for high notes, so that nothing folds back as false tones.
                const double room = 0.45 / std::max (1.0e-6, std::abs (v.lastIncrement));
                morph = -1.0;
                switch (n.shape)
                {
                    case SynthNote::bell:
                        v.depthA = (0.3 + 1.5 * bright + 4.2 * bright * bright) * std::exp (-seconds / (0.55 * ring));
                        v.depthA = std::min (v.depthA, std::max (0.0, (room - 1.0) / bellRatio - 1.0));
                        break;
                    case SynthNote::pluck:
                        v.depthA = (0.7 + 2.8 * bright) * std::exp (-seconds / (ring * (0.10 + 0.30 * bright)));
                        v.depthB = 2.0 * bright * bright * std::exp (-seconds / (ring * (0.06 + 0.20 * bright)));
                        v.depthA = std::min (v.depthA, std::max (0.0, room - 2.0));
                        v.depthB = std::min (v.depthB, std::max (0.0, (room - 1.0) / pluckRatio - 1.0));
                        break;
                    case SynthNote::reed:
                    {
                        const double fits = std::min (1.0, room / 12.0);
                        v.depthA = 2.6 * std::pow (bright, 1.3) * fits;         // the same sine bending itself: every partial (buzzy)
                        v.depthB = (0.95 - 0.35 * bright) * fits;               // a sine an octave up: the odd partials (hollow)
                        // A bent sine is not as loud as a plain one (hollow it is louder, buzzy softer): brought level, as measured.
                        v.scale = 1.0 / (1.0 + (0.257 - 0.391 * bright) * fits);
                        break;
                    }
                    case SynthNote::organ:
                    {
                        // The harmonics 1, 2, 3, 4, 6 and 8: from one soft stop to a fuller chorus.
                        const double c = colour;
                        const double wanted[6] = { 1.0, 0.22 + 0.5 * c, 0.6 * c, 0.08 + 0.4 * c, 0.35 * c * c, 0.3 * c * c };
                        const int number[6] = { 1, 2, 3, 4, 6, 8 };
                        double power = 0.0;
                        for (int k = 0; k < 6; ++k)
                        {
                            v.harmonic[k] = number[k] < room ? wanted[k] : 0.0;
                            power += v.harmonic[k] * v.harmonic[k];
                        }
                        v.scale = power > 0.0 ? 1.0 / std::sqrt (power) : 0.0;         // as loud as a sine of the same level
                        break;
                    }
                    case SynthNote::pad:
                    {
                        const double c = colour;
                        v.ratio = std::pow (2.0, (3.0 + 11.0 * c) / 1200.0);           // the second voice: 3 to 14 cents up; the third goes down by less (see below)
                        v.harmonic[0] = 1.0;
                        v.harmonic[1] = 2.0 < room ? 0.15 + 0.45 * c : 0.0;
                        v.harmonic[2] = 3.0 < room ? 0.35 * c : 0.0;
                        v.harmonic[3] = 4.0 < room ? 0.25 * c * c : 0.0;
                        double power = 0.0;
                        for (int k = 0; k < 4; ++k) power += v.harmonic[k] * v.harmonic[k];
                        v.scale = 1.0 / std::sqrt ((1.0 + 2.0 * padSide * padSide) * power);       // on the long run as loud as a sine
                        break;
                    }
                    default: break;
                }
            }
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
            if (isSound)
            {
                // Stage 7f. A sine whose phase is bent by another sine (FM) for bell, pluck and reed; sums of harmonics for organ and pad.
                switch (n.shape)
                {
                    case SynthNote::bell:
                        v.phaseB += bellRatio * increment;
                        v.phaseB -= std::floor (v.phaseB);
                        // (A quarter of it is the plain pitch, so that the note is heard for what it is while the partials clang:
                        // a quarter turn ahead of the bent sine, so that the two never cancel whatever the depth.)
                        x = 0.75 * turnSine (sines, p + v.depthA * perTurn * turnSine (sines, v.phaseB)) + 0.25 * turnSine (sines, p + 0.25);
                        break;
                    case SynthNote::pluck:
                        v.phaseB += pluckRatio * increment;
                        v.phaseB -= std::floor (v.phaseB);
                        x = turnSine (sines, p + perTurn * (v.depthA * sineNow + v.depthB * turnSine (sines, v.phaseB)));
                        break;
                    case SynthNote::reed:
                        x = v.scale * turnSine (sines, p + perTurn * (v.depthA * sineNow + v.depthB * turnSine (sines, 2.0 * p)));
                        break;
                    case SynthNote::organ:
                        x = v.scale * (v.harmonic[0] * sineNow + v.harmonic[1] * turnSine (sines, 2.0 * p) + v.harmonic[2] * turnSine (sines, 3.0 * p)
                                       + v.harmonic[3] * turnSine (sines, 4.0 * p) + v.harmonic[4] * turnSine (sines, 6.0 * p) + v.harmonic[5] * turnSine (sines, 8.0 * p));
                        break;
                    case SynthNote::pad:
                    {
                        v.phaseB += increment * v.ratio;
                        v.phaseB -= std::floor (v.phaseB);
                        // The two side voices are softer than the middle one and do not go apart at the same rate, so that
                        // the three never cancel for long and the level only breathes.
                        v.phaseC += increment * (1.0 - 0.63 * (v.ratio - 1.0));
                        v.phaseC -= std::floor (v.phaseC);
                        auto voiceAt = [&] (double q)
                        {
                            return v.harmonic[0] * turnSine (sines, q) + v.harmonic[1] * turnSine (sines, 2.0 * q)
                                 + v.harmonic[2] * turnSine (sines, 3.0 * q) + v.harmonic[3] * turnSine (sines, 4.0 * q);
                        };
                        x = v.scale * (voiceAt (p) + padSide * (voiceAt (v.phaseB) + voiceAt (v.phaseC)));
                        break;
                    }
                    default: break;
                }
            }
            // (The saw falls, 1 down to -1: its first partial then moves with the sine, and the two blend without a dip.)
            else if (morph >= 0.0) x = sineNow + ((1.0 - 2.0 * p + roundedJump (p, dt)) - sineNow) * morph;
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
            v.phaseB = 0.10;                // (a pad's three voices do not begin as one, nor against each other)
            v.phaseC = 0.93;
            if (n.shape != SynthNote::pad) v.phaseB = v.phaseC = 0.0;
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
            if (blockEnd >= end + releaseFor (v.note.shape, releaseNow))        // (the preference read above, or the sound's own)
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
