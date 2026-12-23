// SurfaceEngine.cpp — see SurfaceEngine.h.

#include <map>
#include "SurfaceEngine.h"
#include <algorithm>
#include <cmath>

namespace maket
{

namespace { const double halfPi = 1.57079632679489661923; }

double gainFromDb (double db)       { return db <= -60.0 ? 0.0 : std::pow (10.0, db / 20.0); }

double Clip::fadeAt (double into) const
{
    double level = 1.0;
    if (fadeIn > 0.0 && into < fadeIn)
    {
        const double t = juce::jlimit (0.0, 1.0, into / fadeIn);
        level *= fadeInEqualPower ? std::sin (t * halfPi) : t;
    }
    if (fadeOut > 0.0 && into > length - fadeOut)
    {
        const double t = juce::jlimit (0.0, 1.0, (length - into) / fadeOut);
        level *= fadeOutEqualPower ? std::sin (t * halfPi) : t;
    }
    for (const auto& ramp : outer)
    {
        if (ramp.length <= 0.0) continue;
        const double t = juce::jlimit (0.0, 1.0, (into - ramp.from) / ramp.length);
        level *= ramp.rising ? t : 1.0 - t;
    }
    return level;
}

std::shared_ptr<const Arrangement> buildArrangement (const Surface& surface, double projectRate,
                                                     const std::function<std::shared_ptr<const Sound> (const juce::String&)>& soundOf,
                                                     double lengthAtLeastMs)
{
    auto arrangement = std::make_shared<Arrangement>();
    arrangement->sampleRate = projectRate;
    const double perMs = projectRate / 1000.0;

    bool anySolo = false;
    for (const auto& t : surface.tracks) anySolo = anySolo || t.solo;

    for (const auto& track : surface.tracks)
    {
        if (track.mute || (anySolo && ! track.solo)) continue;

        // The track's blocks in order of time.
        std::vector<const Placement*> blocks;
        for (const auto& p : surface.placements) if (p.trackId == track.id) blocks.push_back (&p);
        std::stable_sort (blocks.begin(), blocks.end(), [] (const Placement* a, const Placement* b) { return a->start < b->start; });

        // Pan as a balance: in the middle both sides at full level; to one side the other falls away.
        const double trackGain = gainFromDb (track.gainDb);
        const double left = trackGain * juce::jmin (1.0, 1.0 - track.pan), right = trackGain * juce::jmin (1.0, 1.0 + track.pan);

        const size_t firstOfTrack = arrangement->clips.size();
        for (const auto* p : blocks)
        {
            auto sound = soundOf (p->snippetId);
            if (sound == nullptr || sound->numSamples() == 0) continue;
            Clip c;
            c.sound = sound;
            c.start = std::round (p->start * perMs);
            // Stage 13b: the place in the sound is counted from where the sound's own beginning lies on the surface, and
            // the length from where the block ends. So the two parts of a block cut in two meet on the same sample,
            // in time and in the sound: a cut is not heard. (Before, each of the three was rounded by itself.)
            const double origin = std::round ((p->start - p->offset) * perMs);
            c.offset = juce::jlimit (0.0, (double) sound->numSamples(), c.start - origin);
            c.length = juce::jlimit (0.0, (double) sound->numSamples() - c.offset, std::round ((p->start + p->length) * perMs) - c.start);
            if (c.length <= 0.0) continue;
            const double blockGain = gainFromDb (p->gainDb);
            c.gainLeft = (float) (blockGain * left);
            c.gainRight = (float) (blockGain * right);
            c.fadeIn = juce::jmin (c.length, p->fadeIn * perMs);
            c.fadeOut = juce::jmin (c.length, p->fadeOut * perMs);
            for (const auto& f : p->outerFades)         // stage 13d
                if (f.to > f.from) c.outer.push_back ({ f.from * perMs - c.start, (f.to - f.from) * perMs, f.rising });
            if (p->uncut.known)
            {
                // A sound that a container cuts into: what is left of its own fade on that side, where it was in the sound.
                const auto& u = p->uncut;
                const double end = u.start + u.length;
                if (p->start > u.start + 1.0e-6 && u.fadeIn > p->start - u.start) c.outer.push_back ({ u.start * perMs - c.start, u.fadeIn * perMs, true });
                if (p->end() < end - 1.0e-6 && u.fadeOut > end - p->end()) c.outer.push_back ({ (end - u.fadeOut) * perMs - c.start, u.fadeOut * perMs, false });
            }
            arrangement->clips.push_back (std::move (c));
        }

        // Stage 13b.1. Two parts of a cut block that still lie together as they were cut (the same sound, the second
        // beginning on the sample where the first ends, in time and in the sound, at the same level): the short
        // fades the cut gave them are passed over, and the sound runs on unbroken. A longer fade is one that was
        // made by hand: it stays.
        const double cutFade = Surface::standardFade * perMs + 0.5;
        for (size_t i = firstOfTrack + 1; i < arrangement->clips.size(); ++i)
        {
            auto& a = arrangement->clips[i - 1];
            auto& b = arrangement->clips[i];
            const bool together = a.sound == b.sound && juce::exactlyEqual (b.start, a.start + a.length) && juce::exactlyEqual (b.offset, a.offset + a.length)
                                  && juce::exactlyEqual (a.gainLeft, b.gainLeft) && juce::exactlyEqual (a.gainRight, b.gainRight);
            if (together && a.fadeOut <= cutFade && b.fadeIn <= cutFade) { a.fadeOut = 0.0; b.fadeIn = 0.0; }
        }

        // Where a block begins before the one before it has ended, the two cross over at equal power.
        for (size_t i = firstOfTrack + 1; i < arrangement->clips.size(); ++i)
        {
            auto& a = arrangement->clips[i - 1];
            auto& b = arrangement->clips[i];
            const double overlap = (a.start + a.length) - b.start;
            if (overlap <= 0.0 || b.start + b.length <= a.start + a.length) continue;       // apart, or one wholly inside the other
            const double over = juce::jmin (overlap, a.length, b.length);
            if (over > a.fadeOut) { a.fadeOut = over; a.fadeOutEqualPower = true; }
            if (over > b.fadeIn)  { b.fadeIn = over;  b.fadeInEqualPower = true; }
        }
    }
    // Stage 13d: the same for two parts that lie on different tracks of the arrangement, as the two parts of a cut
    // container do (each inner track of each part is a track here): where the second goes on in the sound on the
    // sample where the first ends, at the same level, the short fades of the cut are passed over.
    {
        const double cutFade = Surface::standardFade * perMs + 0.5;
        std::map<std::pair<const Sound*, double>, std::vector<size_t>> ends;
        for (size_t i = 0; i < arrangement->clips.size(); ++i)
        {
            const auto& a = arrangement->clips[i];
            if (a.fadeOut > 0.0 && a.fadeOut <= cutFade && ! a.fadeOutEqualPower) ends[{ a.sound.get(), a.start + a.length }].push_back (i);
        }
        if (! ends.empty())
            for (auto& b : arrangement->clips)
            {
                if (! (b.fadeIn > 0.0 && b.fadeIn <= cutFade) || b.fadeInEqualPower) continue;
                const auto found = ends.find ({ b.sound.get(), b.start });
                if (found == ends.end()) continue;
                for (size_t i : found->second)
                {
                    auto& a = arrangement->clips[i];
                    if (&a == &b || ! juce::exactlyEqual (b.offset, a.offset + a.length) || ! juce::exactlyEqual (a.gainLeft, b.gainLeft) || ! juce::exactlyEqual (a.gainRight, b.gainRight)
                        || a.fadeOut <= 0.0) continue;
                    a.fadeOut = 0.0;
                    b.fadeIn = 0.0;
                    break;
                }
            }
    }
    arrangement->length = lengthAtLeastMs * perMs;        // (the end of the notes: the play does not end before them)
    for (const auto& c : arrangement->clips) arrangement->length = juce::jmax (arrangement->length, c.start + c.length);
    return arrangement;
}

//==============================================================================

void SurfaceEngine::setArrangement (std::shared_ptr<const Arrangement> a)
{
    std::shared_ptr<const Arrangement> old;         // let go of outside the lock
    const juce::ScopedLock sl (lock);
    old = std::move (current);
    current = std::move (a);
}

void SurfaceEngine::play (double fromMs, bool loopOn, double loopStartMs, double loopEndMs)
{
    const juce::ScopedLock sl (lock);
    if (current == nullptr) return;
    const double perMs = current->sampleRate / 1000.0;
    place = std::round (juce::jmax (0.0, fromMs) * perMs);
    loopStart = std::round (juce::jmax (0.0, loopStartMs) * perMs);
    loopEnd = std::round (juce::jmax (0.0, loopEndMs) * perMs);
    looping = loopOn && loopEnd - loopStart >= current->sampleRate * 0.02;
    if (looping && place >= loopEnd) place = loopStart;
    stopping = false;
    waiting = false;
    gain = 0.0;
    gainTarget = 1.0;
    position.store (place / perMs);
    playing.store (true);
}

void SurfaceEngine::playAt (double fromMs, double clockMs, bool loopOn, double loopStartMs, double loopEndMs)
{
    const juce::ScopedLock sl (lock);       // (taken again inside `play`: the two belong together, no block may be rendered between them)
    play (fromMs, loopOn, loopStartMs, loopEndMs);
    if (! playing.load()) return;
    waiting = true;
    startClock = clockMs;
}

void SurfaceEngine::stop()
{
    const juce::ScopedLock sl (lock);
    if (playing.load()) { stopping = true; gainTarget = 0.0; }
}

void SurfaceEngine::halt()
{
    const juce::ScopedLock sl (lock);
    playing.store (false);
    stopping = false;
}

void SurfaceEngine::render (float* left, float* right, int numSamples, double deviceRate, double heardAtMs)
{
    const juce::ScopedTryLock sl (lock);
    if (! sl.isLocked() || ! playing.load() || current == nullptr || deviceRate <= 0.0) return;

    const auto& arrangement = *current;
    const double ratio = arrangement.sampleRate / deviceRate;
    const bool sameRate = std::abs (ratio - 1.0) < 1.0e-9;
    if (! sameRate && (reader == nullptr || std::abs (readerRatio - ratio) > 1.0e-12))
    {
        reader = std::make_unique<Resampler> (ratio);
        readerRatio = ratio;
    }
    const double gainStep = 1.0 / (fadeMs * deviceRate / 1000.0);
    const double seamFade = fadeMs * arrangement.sampleRate / 1000.0;
    const double endOfAll = arrangement.length + tailMs * arrangement.sampleRate / 1000.0;

    int done = 0;
    if (waiting)
    {
        // A start for a moment on the clock: the first sample goes where that moment falls in this block.
        if (stopping) { playing.store (false); waiting = false; return; }
        if (heardAtMs >= 0.0)
        {
            const double samplesUntil = (startClock - heardAtMs) * deviceRate / 1000.0;
            if (samplesUntil >= (double) numSamples - 0.5) return;                      // not yet
            if (samplesUntil > 0.0) done = (int) std::llround (samplesUntil);
            else place += std::round (-samplesUntil) * ratio;                           // the moment has passed: begin that much further on
        }
        waiting = false;
    }
    while (done < numSamples && playing.load())
    {
        // A stretch that does not cross the loop's end.
        int count = numSamples - done;
        if (looping) count = juce::jmin (count, juce::jmax (1, (int) std::ceil ((loopEnd - place) / ratio)));
        float master[4096];
        count = juce::jmin (count, 4096);
        const double stretchStart = place;

        // The level of the whole (the start, the stop, the loop's seam), per sample.
        bool ended = false;
        for (int i = 0; i < count; ++i)
        {
            if (gain < gainTarget) gain = std::min (gainTarget, gain + gainStep);
            else if (gain > gainTarget) gain = std::max (gainTarget, gain - gainStep);
            double g = gain;
            if (looping)
            {
                const double at = stretchStart + i * ratio;
                g *= juce::jlimit (0.0, 1.0, std::min ((loopEnd - at) / seamFade, at >= loopStart ? (at - loopStart) / seamFade : 1.0));
            }
            master[i] = (float) g;
            if (stopping && gain <= 0.0) { ended = true; count = i; break; }
        }

        const double stretchEnd = stretchStart + count * ratio;
        for (const auto& c : arrangement.clips)
        {
            if (c.start >= stretchEnd || c.start + c.length <= stretchStart) continue;
            const int first = juce::jmax (0, (int) std::ceil ((c.start - stretchStart) / ratio));
            const int last = juce::jmin (count, (int) std::ceil ((c.start + c.length - stretchStart) / ratio));
            const float* a = c.sound->samples.getReadPointer (0);
            const float* b = c.sound->numChannels() > 1 ? c.sound->samples.getReadPointer (1) : a;
            const int soundLength = c.sound->numSamples();
            const bool fades = c.fadeIn > 0.0 || c.fadeOut > 0.0 || ! c.outer.empty();
            for (int i = first; i < last; ++i)
            {
                const double into = stretchStart + i * ratio - c.start;
                if (into < 0.0 || into >= c.length) continue;
                const double src = c.offset + into;
                float l, r;
                if (sameRate)
                {
                    const int n = (int) (src + 0.5);
                    if (n >= soundLength) continue;
                    l = a[n]; r = b[n];
                }
                else
                {
                    l = reader->at (a, soundLength, src);
                    r = b == a ? l : reader->at (b, soundLength, src);
                }
                const float level = master[i] * (fades ? (float) c.fadeAt (into) : 1.0f);
                if (left != nullptr)  left[done + i]  += level * c.gainLeft * l;
                if (right != nullptr) right[done + i] += level * c.gainRight * r;
            }
        }

        done += count;
        place = stretchStart + count * ratio;
        if (ended) { playing.store (false); break; }
        if (looping && place >= loopEnd) place = loopStart + (place - loopEnd);
        else if (! looping && place >= endOfAll) { playing.store (false); break; }
        if (count == 0) break;
    }
    position.store (place * 1000.0 / arrangement.sampleRate);
}

} // namespace maket
