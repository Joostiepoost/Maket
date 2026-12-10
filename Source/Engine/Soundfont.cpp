// Soundfont.cpp — see Soundfont.h.

#include "Soundfont.h"
#include "../../ThirdParty/TinySoundFont/tsf.h"

#include <algorithm>
#include <map>

namespace maket
{

namespace
{
    const int controlStep = 64;                 // samples between two readings of pitch, level and filter
    const int layersPerNote = 24;               // a preset may sound several layers for one key
    const size_t mostWaiting = 4096, mostFinished = 4096;
    const double cutMs = 20.0;                  // the fade when everything is stopped

    /** A preset's name as the file holds it: up to twenty letters of an old one-byte set. */
    juce::String presetName (const char* text)
    {
        juce::String name;
        if (text != nullptr)
            for (const auto* c = reinterpret_cast<const unsigned char*> (text); *c != 0; ++c) name += (juce::juce_wchar) *c;
        return name.trim();
    }
}

struct SoundfontPlayer::Font
{
    juce::String name;                          // the file's name: "piano.sf2"
    juce::File file;
    juce::Time modified;
    juce::int64 size = 0;
    tsf* master = nullptr;                      // holds the samples; never plays
    juce::StringArray presets;
    std::vector<tsf*> players;                  // one per sounding note
    std::vector<char> busy;

    ~Font()
    {
        for (auto* p : players) tsf_close (p);
        if (master != nullptr) tsf_close (master);
    }
};

SoundfontPlayer::SoundfontPlayer()
{
    waiting.reserve (mostWaiting);
    voices.reserve (256);
    finished.reserve (mostFinished);
    scratch.assign ((size_t) (2 * controlStep), 0.0f);
}

SoundfontPlayer::~SoundfontPlayer() = default;

// --- The files ---

void SoundfontPlayer::setOutput (Font& font) const
{
    for (auto* p : font.players) tsf_set_output (p, TSF_STEREO_INTERLEAVED, juce::roundToInt (sampleRate), 0.0f);
}

juce::Result SoundfontPlayer::load (const juce::File& file)
{
    if (! file.existsAsFile()) return juce::Result::fail (file.getFileName() + " is not there.");

    // Read and made ready here, with nothing held: this is the slow part.
    auto font = std::make_unique<Font>();
    font->name = file.getFileName();
    font->file = file;
    font->modified = file.getLastModificationTime();
    font->size = file.getSize();
    font->master = tsf_load_filename (file.getFullPathName().toRawUTF8());
    if (font->master == nullptr)
        return juce::Result::fail (file.getFileName() + " could not be read as a soundfont. Maket reads SoundFont 2 files (.sf2), not the compressed kind (.sf3).");
    const int count = tsf_get_presetcount (font->master);
    if (count <= 0) return juce::Result::fail (file.getFileName() + " holds no presets.");
    for (int i = 0; i < count; ++i)
    {
        auto name = presetName (tsf_get_presetname (font->master, i));
        if (name.isEmpty()) name = "preset " + juce::String (i + 1);
        auto unique = name;
        for (int n = 2; font->presets.contains (unique, true); ++n) unique = name + " " + juce::String (n);
        font->presets.add (unique);
    }
    for (int i = 0; i < notesPerFont; ++i)
    {
        auto* p = tsf_copy (font->master);
        if (p == nullptr) break;
        font->players.push_back (p);
        tsf_set_max_voices (p, layersPerNote);          // all memory a note will ever need, now
        tsf_channel_set_presetindex (p, 0, 0);
    }
    if (font->players.empty()) return juce::Result::fail (file.getFileName() + ": not enough memory.");
    font->busy.assign (font->players.size(), 0);

    std::unique_ptr<Font> old;
    std::vector<Waiting> were;
    std::vector<Voice> sounded;
    {
        const juce::ScopedLock files (fontsLock);
        const juce::ScopedLock sl (lock);
        setOutput (*font);
        size_t at = fonts.size();
        for (size_t i = 0; i < fonts.size(); ++i)
            if (fonts[i]->name.equalsIgnoreCase (font->name)) at = i;
        if (at < fonts.size())
        {
            // The file's players go: what sounds on them and what waits for them goes with them.
            were.reserve (waiting.capacity());
            were.swap (waiting);
            for (auto& w : were)
                if (w.font != (int) at) waiting.push_back (std::move (w));
            sounded.reserve (voices.capacity());
            sounded.swap (voices);
            for (auto& v : sounded)
                if (v.font != (int) at) voices.push_back (std::move (v));
            old = std::move (fonts[at]);
            fonts[at] = std::move (font);
        }
        else
            fonts.push_back (std::move (font));
    }
    return juce::Result::ok();
}

void SoundfontPlayer::clear()
{
    std::vector<std::unique_ptr<Font>> old;
    std::vector<Waiting> were;
    std::vector<Voice> sounded;
    {
        const juce::ScopedLock files (fontsLock);
        const juce::ScopedLock sl (lock);
        were.reserve (waiting.capacity());
        were.swap (waiting);
        sounded.reserve (voices.capacity());
        sounded.swap (voices);
        old.swap (fonts);
    }
}

juce::StringArray SoundfontPlayer::loadFolder (const juce::File& folder)
{
    juce::Array<juce::File> files;
    if (folder.isDirectory())
        for (const auto& f : folder.findChildFiles (juce::File::findFiles, false, "*"))
            if (f.hasFileExtension ("sf2") && ! f.getFileName().startsWithChar ('.')) files.add (f);
    std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b) { return a.getFileName().compareNatural (b.getFileName()) < 0; });

    // The same files as before, unchanged: nothing to do. (A project is opened and its page shown more than once.)
    {
        const juce::ScopedLock files_ (fontsLock);
        bool same = (int) fonts.size() == files.size();
        for (int i = 0; same && i < files.size(); ++i)
            same = fonts[(size_t) i]->file == files[i] && fonts[(size_t) i]->modified == files[i].getLastModificationTime() && fonts[(size_t) i]->size == files[i].getSize();
        if (same) return {};
    }

    clear();
    juce::StringArray problems;
    for (const auto& f : files)
        if (const auto loaded = load (f); loaded.failed()) problems.add (loaded.getErrorMessage());
    return problems;
}

juce::StringArray SoundfontPlayer::fileNames() const
{
    const juce::ScopedLock files (fontsLock);
    juce::StringArray names;
    for (const auto& f : fonts) names.add (f->name);
    return names;
}

juce::StringArray SoundfontPlayer::soundNames() const
{
    const juce::ScopedLock files (fontsLock);
    juce::StringArray names;
    for (const auto& f : fonts)
        for (const auto& preset : f->presets) names.add (f->name + " " + preset);
    return names;
}

juce::StringArray SoundfontPlayer::presetNames (const juce::String& fileName) const
{
    const juce::ScopedLock files (fontsLock);
    for (const auto& f : fonts)
        if (f->name.equalsIgnoreCase (fileName.trim())) return f->presets;
    return {};
}

SoundfontPlayer::Found SoundfontPlayer::find (const juce::String& sound) const
{
    const juce::ScopedLock files (fontsLock);
    return findIn (sound);
}

SoundfontPlayer::Found SoundfontPlayer::findIn (const juce::String& sound) const
{
    Found found;
    if (fonts.empty()) return found;

    // "piano.sf2 Grand Piano": the file's name ends where ".sf2" ends (a name may hold spaces).
    const auto text = sound.trim();
    juce::String fileName, preset = text;
    if (const int dot = text.toLowerCase().indexOf (".sf2"); dot >= 0)
    {
        fileName = text.substring (0, dot + 4).trim();
        preset = text.substring (dot + 4).trim();
    }
    auto presetIn = [&preset] (const Font& font, bool loosely)
    {
        if (preset.isEmpty()) return -1;
        for (int i = 0; i < font.presets.size(); ++i)
            if (font.presets[i].equalsIgnoreCase (preset)) return i;
        if (loosely)
        {
            for (int i = 0; i < font.presets.size(); ++i)
                if (font.presets[i].startsWithIgnoreCase (preset)) return i;
            for (int i = 0; i < font.presets.size(); ++i)
                if (font.presets[i].containsIgnoreCase (preset)) return i;
        }
        return -1;
    };

    bool fileFound = false;
    if (fileName.isNotEmpty())
        for (size_t i = 0; i < fonts.size() && ! fileFound; ++i)
            if (fonts[i]->name.equalsIgnoreCase (fileName)) { found.font = (int) i; fileFound = true; }

    if (fileFound)
    {
        found.preset = presetIn (*fonts[(size_t) found.font], false);
        found.exact = found.preset >= 0 || preset.isEmpty();
        if (found.preset < 0) found.preset = presetIn (*fonts[(size_t) found.font], true);
    }
    else
    {
        // No file named, or one that is not loaded: the preset is looked for in every file.
        for (int pass = 0; pass < 2 && found.preset < 0; ++pass)
            for (size_t i = 0; i < fonts.size() && found.preset < 0; ++i)
                if (const int p = presetIn (*fonts[i], pass == 1); p >= 0)
                {
                    found.font = (int) i;
                    found.preset = p;
                    found.exact = pass == 0 && fileName.isEmpty();
                }
        if (found.font < 0) found.font = 0;
    }
    if (found.preset < 0) found.preset = 0;
    const auto& font = *fonts[(size_t) found.font];
    found.name = font.name + " " + font.presets[found.preset];
    return found;
}

// --- Sound ---

void SoundfontPlayer::prepare (double sampleRateToUse)
{
    const juce::ScopedLock files (fontsLock);
    const juce::ScopedLock sl (lock);
    sampleRate = sampleRateToUse > 0.0 ? sampleRateToUse : 48000.0;
    for (auto& f : fonts) setOutput (*f);
}

void SoundfontPlayer::addNotes (std::vector<SynthNote> notes)
{
    if (notes.empty()) return;

    // Which file and preset each note means: looked up here, outside the audio thread's lock.
    std::vector<Waiting> fresh;
    fresh.reserve (notes.size());
    {
        const juce::ScopedLock files (fontsLock);
        std::map<juce::String, Found> known;
        for (auto& n : notes)
        {
            if (! (n.end > n.start)) continue;
            auto it = known.find (n.sound);
            if (it == known.end()) it = known.emplace (n.sound, findIn (n.sound)).first;
            if (it->second.font < 0) continue;          // nothing is loaded: the note is silent
            Waiting w;
            w.font = it->second.font;
            w.preset = it->second.preset;
            w.note = std::move (n);
            fresh.push_back (std::move (w));
        }
    }
    if (fresh.empty()) return;

    // Only this thread adds notes, so between the two locks the list of waiting notes can only get shorter.
    size_t have = 0;
    bool roomNeeded = false;
    {
        const juce::ScopedLock sl (lock);
        have = waiting.size();
        roomNeeded = waiting.capacity() < have + fresh.size();
    }
    std::vector<Waiting> grown;
    if (roomNeeded) grown.reserve (std::max (2 * (have + fresh.size()), mostWaiting));
    std::vector<SynthNote> old, empty;
    empty.reserve (mostFinished);
    {
        const juce::ScopedLock sl (lock);
        old.swap (finished);
        finished.swap (empty);
        if (roomNeeded)
        {
            for (auto& w : waiting) grown.push_back (std::move (w));
            waiting.swap (grown);
        }
        for (auto& w : fresh) waiting.push_back (std::move (w));
    }
}

void SoundfontPlayer::allNotesOff()
{
    std::vector<Waiting> were;
    std::vector<SynthNote> old, empty;
    were.reserve (mostWaiting);
    empty.reserve (mostFinished);
    {
        const juce::ScopedLock sl (lock);
        were.swap (waiting);
        old.swap (finished);
        finished.swap (empty);
    }
    offWanted.store (true);
}

int SoundfontPlayer::numNotes() const
{
    const juce::ScopedLock sl (lock);
    return (int) (waiting.size() + voices.size());
}

void SoundfontPlayer::render (float* left, float* right, int numSamples, double clock)
{
    const juce::ScopedLock sl (lock);
    if (numSamples <= 0) return;

    const double msPerSample = 1000.0 / sampleRate;
    const double blockEnd = clock + numSamples * msPerSample;
    const double level = gain.load();
    const double pitchOffset = 1200.0 * std::log2 (standardPitch.load() / 440.0);       // a soundfont's A is 440 Hz
    auto setAside = [this] (SynthNote& note) { if (finished.size() < mostFinished) finished.push_back (std::move (note)); };

    // Stop: what sounds fades away quickly.
    if (offWanted.exchange (false))
        for (auto& v : voices) v.cut = true;

    // Notes that begin before this block ends get a player of their file.
    {
        size_t kept = 0;
        for (size_t i = 0; i < waiting.size(); ++i)
        {
            auto& w = waiting[i];
            if (w.note.start < blockEnd)
            {
                int player = -1;
                if (w.note.end > clock && w.font >= 0 && w.font < (int) fonts.size() && voices.size() < voices.capacity())
                {
                    auto& font = *fonts[(size_t) w.font];
                    for (size_t p = 0; p < font.busy.size() && player < 0; ++p)
                        if (! font.busy[p]) player = (int) p;
                    if (player < 0)
                    {
                        // None free: the note that has been dying away the longest gives its player up.
                        Voice* oldest = nullptr;
                        for (auto& v : voices)
                            if (v.font == w.font && v.released && ! v.over && (oldest == nullptr || v.note.end < oldest->note.end)) oldest = &v;
                        if (oldest != nullptr)
                        {
                            tsf_channel_sounds_off_all (font.players[(size_t) oldest->player], 0);
                            oldest->over = true;                    // (its player's last sound is the quick end, under the new note)
                            player = oldest->player;
                        }
                    }
                    if (player >= 0)
                    {
                        font.busy[(size_t) player] = 1;
                        voices.emplace_back();
                        auto& v = voices.back();
                        v.font = w.font;
                        v.preset = juce::jlimit (0, juce::jmax (0, font.presets.size() - 1), w.preset);
                        v.player = player;
                        v.note = std::move (w.note);
                    }
                }
                if (player < 0) setAside (w.note);                  // over already, or no player free
            }
            else
            {
                if (kept != i) waiting[kept] = std::move (w);
                ++kept;
            }
        }
        waiting.resize (kept);
    }

    for (auto& v : voices)
    {
        if (v.over) continue;
        const auto& n = v.note;
        auto& font = *fonts[(size_t) v.font];
        auto* player = font.players[(size_t) v.player];
        const double length = n.end - n.start;

        auto centsAt = [&] (double t)
        {
            const double position = length > 0.0 ? juce::jlimit (0.0, 1.0, (t - n.start) / length) : 0.0;
            return n.cents + Synth::glideAt (n, position) + pitchOffset;
        };
        auto tune = [&] (double t) { tsf_channel_set_tuning (player, 0, (float) ((centsAt (t) - 100.0 * v.key) / 100.0)); };
        auto gainAt = [&] (double t)
        {
            const double held = juce::jlimit (0.0, length, t - n.start);
            const double volume = n.volume.empty() ? 1.0 : std::pow (10.0, Synth::curveAt (n.volume, held) / 20.0);
            return (n.gain >= 0.0 ? n.gain : level) * (Synth::levelAt (n, held) / 127.0) * volume * v.cutGain;
        };

        if (v.cut && ! v.started) { v.over = true; continue; }      // stopped before it began

        int done = 0;
        while (done < numSamples && ! v.over)
        {
            const int count = std::min (controlStep, numSamples - done);
            const double pieceStart = clock + done * msPerSample, pieceEnd = pieceStart + count * msPerSample;
            if (! v.started && n.start >= pieceEnd) { done += count; continue; }       // not yet

            int pos = 0;
            auto renderTo = [&] (int until)
            {
                if (until > pos) tsf_render_float (player, scratch.data() + 2 * pos, until - pos, 0);
                pos = std::max (pos, until);
            };
            if (! v.started)
            {
                // The key nearest to where the note begins is struck at its own sample, tuned to the exact pitch.
                renderTo (juce::jlimit (0, count, juce::roundToInt ((n.start - pieceStart) / msPerSample)));
                v.key = juce::jlimit (0, 127, juce::roundToInt ((n.cents + Synth::glideAt (n, 0.0)) / 100.0));
                tsf_channel_set_presetindex (player, 0, v.preset);
                tune (n.start);
                tsf_channel_note_on (player, 0, v.key, (float) juce::jlimit (1, 127, n.velocity) / 127.0f);
                v.started = true;
                v.lastGain = gainAt (std::max (n.start, pieceStart));
            }
            else if (! v.released)
                tune (pieceStart);
            if (! v.released && n.end < pieceEnd)
            {
                renderTo (juce::jlimit (pos, count, juce::roundToInt ((n.end - pieceStart) / msPerSample)));
                tsf_channel_note_off (player, 0, v.key);            // the soundfont's own release sounds from here
                v.released = true;
            }
            renderTo (count);

            if (v.cut) v.cutGain = std::max (0.0, v.cutGain - count * msPerSample / cutMs);
            const double target = gainAt (pieceEnd);
            const double gainStep = (target - v.lastGain) / count;
            double g = v.lastGain;

            if (n.filter != SynthNote::noFilter)
            {
                // The synth's filter (Synth.cpp), one for each side.
                const double held = juce::jlimit (0.0, length, pieceEnd - n.start);
                const double hz = std::min (Synth::cutoffHz (n.cutoff.empty() ? 0.5 : Synth::curveAt (n.cutoff, held)), 0.45 * sampleRate);
                const double k = std::tan (juce::MathConstants<double>::pi * hz / sampleRate);
                const double damping = 2.0 - 1.96 * juce::jlimit (0.0, 1.0, n.resonance.empty() ? 0.0 : Synth::curveAt (n.resonance, held));
                const double a1 = 1.0 / (1.0 + k * (k + damping)), a2 = k * a1, a3 = k * a2;
                for (int i = 0; i < count; ++i)
                    for (int side = 0; side < 2; ++side)
                    {
                        auto& sample = scratch[(size_t) (2 * i + side)];
                        double& ic1 = v.ic[2 * side];
                        double& ic2 = v.ic[2 * side + 1];
                        const double x = sample;
                        const double v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
                        ic1 = 2.0 * v1 - ic1;
                        ic2 = 2.0 * v2 - ic2;
                        sample = (float) (n.filter == SynthNote::lowPass ? v2 : n.filter == SynthNote::bandPass ? v1 : x - damping * v1 - v2);
                    }
            }

            for (int i = 0; i < count; ++i)
            {
                const double l = scratch[(size_t) (2 * i)] * g, r = scratch[(size_t) (2 * i + 1)] * g;
                g += gainStep;
                if (left != nullptr && right != nullptr)    { left[done + i] += (float) l; right[done + i] += (float) r; }
                else if (left != nullptr)                   left[done + i] += (float) (0.5 * (l + r));
                else if (right != nullptr)                  right[done + i] += (float) (0.5 * (l + r));
            }
            v.lastGain = target;
            done += count;

            if (v.cut && v.cutGain <= 0.0)
            {
                tsf_channel_sounds_off_all (player, 0);
                v.over = true;
            }
            else if (v.released && tsf_active_voice_count (player) == 0)
                v.over = true;                                      // the release has died away
        }
        // A player that was ended quickly still holds a few milliseconds of sound: they are let out unheard.
        if (v.over)
            for (int guard = 0; guard < 64 && tsf_active_voice_count (player) > 0; ++guard)
                tsf_render_float (player, scratch.data(), controlStep, 0);
    }

    // Notes that are over leave; they are freed outside the audio thread, and their players are free again.
    {
        size_t kept = 0;
        for (size_t i = 0; i < voices.size(); ++i)
        {
            auto& v = voices[i];
            if (v.over)
            {
                bool taken = false;                                 // (a newer note may have taken the player over)
                for (const auto& other : voices)
                    taken = taken || (&other != &v && ! other.over && other.font == v.font && other.player == v.player);
                if (! taken && v.font >= 0 && v.font < (int) fonts.size()) fonts[(size_t) v.font]->busy[(size_t) v.player] = 0;
                setAside (v.note);
            }
            else
            {
                if (kept != i) voices[kept] = std::move (v);
                ++kept;
            }
        }
        voices.resize (kept);
    }
}

} // namespace maket
