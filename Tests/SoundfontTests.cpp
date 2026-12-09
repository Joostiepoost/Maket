// SoundfontTests.cpp — stage 4g.2: the soundfont engine, and a sound that lasts from note to note.
//
// The soundfont is the repository's test file, Temp/Soundfont 4g2/GeneralUser-GS.sf2 (GeneralUser GS by
// S. Christian Collins, under its own licence beside it). The player renders into memory, as the synth's checks do.

#include "TestReport.h"
#include "../Source/Engine/Soundfont.h"
#include "../Source/Engine/Playing.h"
#include "../Source/Engine/SurfaceNotes.h"
#include "../Source/Model/SlotPlan.h"
#include "../Source/Model/CurveEdit.h"
#include "../Source/Model/Project.h"
#include "../Source/Model/Settings.h"

#include <cmath>
#include <limits>

using namespace testreport;
using maket::SynthNote;
using maket::playing::VoiceEngine;

namespace
{
    const double forever = std::numeric_limits<double>::max();
    const double rate = 48000.0;

    SynthNote fontNote (const juce::String& sound, double start, double end, double cents, int velocity = 100)
    {
        SynthNote n;
        n.soundfont = true;
        n.sound = sound;
        n.start = start; n.end = end; n.cents = cents; n.velocity = velocity;
        return n;
    }

    struct Stereo { std::vector<float> left, right; };

    /** `seconds` of the player's sound from the clock's zero, in blocks as an audio device asks for them. */
    Stereo rendered (maket::SoundfontPlayer& player, std::vector<SynthNote> notes, double seconds, int block = 512)
    {
        player.prepare (rate);
        // What an earlier check left dying away is ended first: every check starts from silence.
        player.allNotesOff();
        {
            std::vector<float> rest (512, 0.0f);
            for (int i = 0; i < 12; ++i) player.render (rest.data(), nullptr, 512, -1000.0 + i * 10.0);
        }
        player.addNotes (std::move (notes));
        const int total = (int) (seconds * rate);
        Stereo out;
        out.left.assign ((size_t) total, 0.0f);
        out.right.assign ((size_t) total, 0.0f);
        for (int done = 0; done < total; done += block)
            player.render (out.left.data() + done, out.right.data() + done, std::min (block, total - done), done * 1000.0 / rate);
        return out;
    }

    double strength (const std::vector<float>& x, double hz, double fromMs, double toMs)
    {
        const int a = std::max (0, (int) (fromMs * rate / 1000.0)), b = std::min ((int) x.size(), (int) (toMs * rate / 1000.0));
        const double w = 2.0 * juce::MathConstants<double>::pi * hz / rate, coefficient = 2.0 * std::cos (w);
        double s1 = 0.0, s2 = 0.0;
        for (int i = a; i < b; ++i) { const double s0 = x[(size_t) i] + coefficient * s1 - s2; s2 = s1; s1 = s0; }
        return 2.0 * std::sqrt (std::max (0.0, s1 * s1 + s2 * s2 - coefficient * s1 * s2)) / std::max (1, b - a);
    }

    /** How far, in cents, the strongest tone near `expectedHz` lies from it (looked for 70 cents to either side). */
    double centsOff (const std::vector<float>& x, double expectedHz, double fromMs, double toMs)
    {
        double best = 0.0, bestCents = 0.0;
        for (double cents = -70.0; cents <= 70.0; cents += 1.0)
        {
            const double s = strength (x, expectedHz * std::pow (2.0, cents / 1200.0), fromMs, toMs);
            if (s > best) { best = s; bestCents = cents; }
        }
        return bestCents;
    }

    double loudness (const std::vector<float>& x, double fromMs, double toMs)
    {
        const int a = std::max (0, (int) (fromMs * rate / 1000.0)), b = std::min ((int) x.size(), (int) (toMs * rate / 1000.0));
        double sum = 0.0;
        for (int i = a; i < b; ++i) sum += (double) x[(size_t) i] * x[(size_t) i];
        return std::sqrt (sum / std::max (1, b - a));
    }

    maket::SlotValue word (int number, const juce::String& text)
    {
        maket::SlotValue slot;
        slot.number = number;
        slot.content.items.push_back (maket::Llll::makeSymbol (text));
        return slot;
    }

    /** A roll of one voice on `engine` with notes of one second at the given onsets (in seconds). */
    maket::Roll rollOf (VoiceEngine engine, const std::vector<double>& onsets)
    {
        maket::Roll roll;
        maket::HeaderEntry table;
        table.name = "slotinfo";
        roll.header.push_back (table);
        roll.slotInfo = maket::slots::Plan().slotInfo();
        maket::Voice voice;
        voice.name = "Lead";
        voice.engine = maket::slots::engineId (engine);
        for (double at : onsets)
        {
            maket::Chord chord;
            chord.onset = at * 1000.0;
            maket::Note note;
            note.cents = 6000.0;
            note.duration = 1000.0;
            note.velocity = 100;
            chord.notes.push_back (note);
            voice.chords.push_back (chord);
        }
        roll.voices.push_back (voice);
        return roll;
    }

    void give (maket::Roll& roll, size_t chord, maket::SlotValue slot)
    {
        auto& slots = roll.voices[0].chords[chord].notes[0].slots;
        slots.push_back (std::move (slot));
        std::stable_sort (slots.begin(), slots.end(), [] (const maket::SlotValue& a, const maket::SlotValue& b) { return a.number < b.number; });
    }
}

void testSoundfont (const juce::File& temp, const juce::File& material)
{
    line ("## 33. The soundfont engine, and a sound that lasts (stage 4g.2)");
    line();
    line ("A voice on the soundfont engine plays presets of SoundFont 2 files (.sf2) inside Maket, with TinySoundFont. Every sounding note has "
          "a small player of its own, all of them sharing the samples of the file, so each note has its exact pitch, its glide, its level curve "
          "and its filter. The checks play the repository's test soundfont, GeneralUser GS, into memory and measure the result.");
    line();
    line ("| Check | Result |");
    line ("|---|---|");

    // --- A sound lasts from note to note (the synth and the soundfonts) ---
    {
        // Synth: saw on the first note, nothing on the second and third, square on the fourth, nothing on the fifth.
        auto roll = rollOf (VoiceEngine::synth, { 0.0, 1.0, 2.0, 3.0, 4.0 });
        give (roll, 0, word (1, "saw"));
        give (roll, 3, word (1, "square"));
        const std::vector<VoiceEngine> engines { VoiceEngine::synth };
        auto shapes = [] (const std::vector<SynthNote>& notes) { juce::String text; for (const auto& n : notes) text << n.shape; return text; };
        const auto direct = maket::playing::synthNotesForPass (roll, engines, 0.0, forever);
        const auto prepared = maket::playing::prepare (roll, engines);
        // sine 0, saw 2, square 3
        bool ok = shapes (direct) == "22233" && shapes (maket::playing::synthNotesForPass (prepared, 0.0, forever)) == "22233"
                  // Played from after the note that names the sound: what came before still counts.
                  && shapes (maket::playing::synthNotesForPass (prepared, 1500.0, forever)) == "2233"
                  && shapes (maket::playing::synthNotesForPass (roll, engines, 4000.0, forever)) == "3";
        // Before any sound is named a note is a sine; the roll itself is not changed by playing.
        auto late = rollOf (VoiceEngine::synth, { 0.0, 1.0, 2.0 });
        give (late, 1, word (1, "triangle"));
        ok = ok && shapes (maket::playing::synthNotesForPass (late, engines, 0.0, forever)) == "011" && late.voices[0].chords[2].notes[0].slot (1) == nullptr;
        // By time, not by the order kept: a chord stored last but sounding first names the sound for those after it.
        auto unordered = rollOf (VoiceEngine::synth, { 2.0, 3.0, 0.0 });
        give (unordered, 2, word (1, "noise"));
        ok = ok && shapes (maket::playing::synthNotesForPass (unordered, engines, 0.0, forever)) == "444";
        // A muted note names nothing, as a muted note sends no program to the ePlayer.
        auto muted = rollOf (VoiceEngine::synth, { 0.0, 1.0 });
        give (muted, 0, word (1, "saw"));
        muted.voices[0].chords[0].notes[0].flags |= maket::flagMuted;
        ok = ok && shapes (maket::playing::synthNotesForPass (muted, engines, 0.0, forever)) == "0";
        checkRow (ok, "A sound named in slot 1 lasts, as a program does on the ePlayer: on a synth voice the notes after a \"saw\" are saws too, until a note names "
                      "another sound; before any is named a note is a sine. It goes by time, counts what came before the place play starts from, and leaves the roll as it is");

        // Soundfont: the same for its program, and the voice's volume (slot 3) stays where the last curve ended.
        auto fonts = rollOf (VoiceEngine::soundfont, { 0.0, 1.0, 2.0 });
        give (fonts, 0, word (1, "GeneralUser-GS.sf2 Flute"));
        maket::curves::setPoints (fonts.voices[0].chords[0].notes[0], 3, { { 0.0, 0.5, 0.0 }, { 1000.0, 0.25, 0.0 } });       // 0 dB down to -10 dB
        give (fonts, 2, word (1, "GeneralUser-GS.sf2 Pipe Organ"));
        give (fonts, 2, word (4, "lp"));
        maket::curves::setPoints (fonts.voices[0].chords[2].notes[0], 5, { { 0.0, 0.25, 0.0 } });
        const std::vector<VoiceEngine> onFont { VoiceEngine::soundfont };
        auto right = [] (const std::vector<SynthNote>& notes)
        {
            return notes.size() == 3 && notes[0].soundfont && notes[1].soundfont && notes[2].soundfont
                   && notes[0].sound == "GeneralUser-GS.sf2 Flute" && notes[1].sound == notes[0].sound && notes[2].sound == "GeneralUser-GS.sf2 Pipe Organ"
                   && notes[0].volume.size() == 2 && std::abs (notes[0].volume[0].value) < 1.0e-9 && std::abs (notes[0].volume[1].value + 10.0) < 1.0e-9     // in dB
                   && notes[1].volume.size() == 1 && std::abs (notes[1].volume[0].value + 10.0) < 1.0e-9 && notes[2].volume.size() == 1
                   && notes[1].filter == SynthNote::noFilter && notes[2].filter == SynthNote::lowPass && notes[2].cutoff.size() == 1
                   && std::abs (notes[2].cutoff[0].value - 0.25) < 1.0e-9 && notes[0].morph.empty();
        };
        ok = right (maket::playing::synthNotesForPass (fonts, onFont, 0.0, forever))
             && right (maket::playing::synthNotesForPass (maket::playing::prepare (fonts, onFont), 0.0, forever));
        // A roll of both: each voice's notes go their own way, in one list by time.
        auto both = rollOf (VoiceEngine::synth, { 0.5 });
        both.voices.push_back (fonts.voices[0]);
        const std::vector<VoiceEngine> two { VoiceEngine::synth, VoiceEngine::soundfont };
        const auto mixed = maket::playing::synthNotesForPass (maket::playing::prepare (both, two), 0.0, forever);
        ok = ok && mixed.size() == 4 && mixed[0].soundfont && ! mixed[1].soundfont && mixed[2].soundfont && mixed[1].sound.isEmpty();
        checkRow (ok, "A soundfont voice's note carries the soundfont and preset of slot 1, which last from note to note as well; slot 2 is its level, slot 3 the voice's "
                      "volume in dB (it stays where the last curve ended), slots 4 to 6 the filter. The notes of synth and soundfont voices come in one list, by time");

        // On the build surface the notes of many snippets share a voice: a snippet's sound must not last into another's.
        auto sawSnippet = rollOf (VoiceEngine::synth, { 0.0, 1.0 });
        give (sawSnippet, 0, word (1, "saw"));
        const auto plainSnippet = rollOf (VoiceEngine::synth, { 0.0 });
        auto fluteSnippet = rollOf (VoiceEngine::soundfont, { 0.0 });
        give (fluteSnippet, 0, word (1, "Flute"));
        const auto bareFont = rollOf (VoiceEngine::soundfont, { 0.0 });
        auto blockOf = [] (const maket::Roll& r, double start)
        {
            maket::NoteBlock block;
            block.roll = std::make_shared<const maket::Roll> (r);
            block.engines = maket::slots::enginesOf (r);
            block.start = start;
            block.length = 3000.0;
            return block;
        };
        const auto surface = maket::rollOfNoteBlocks ({ blockOf (sawSnippet, 0.0), blockOf (plainSnippet, 5000.0), blockOf (fluteSnippet, 0.0), blockOf (bareFont, 5000.0) }, {});
        const auto played = maket::playing::synthNotesForPass (maket::playing::prepare (surface.roll, surface.engines), 0.0, forever);
        juce::String told;
        for (const auto& n : played) told << (n.soundfont ? "f:" + n.sound : "s:" + juce::String (n.shape)) << " ";
        ok = told.trim() == "s:2 f:Flute s:2 s:0 f:default";
        if (! ok) std::cout << "surface: [" << told << "]" << std::endl;
        checkRow (ok, "On the build surface a snippet's sound stays inside it: a later snippet that names none starts as a sine, or with the soundfont's first preset, "
                      "whatever sounded before it; and a synth voice's waveshape curve is not taken for a gain there");
    }

    // --- The files ---
    const auto fontFile = material.getChildFile ("Soundfont 4g2").getChildFile ("GeneralUser-GS.sf2");
    maket::SoundfontPlayer player;
    player.setStandardPitch (442.0);
    player.setLevel (0.0);
    {
        const auto before = juce::Time::getMillisecondCounterHiRes();
        const auto loaded = player.load (fontFile);
        const double took = juce::Time::getMillisecondCounterHiRes() - before;
        const auto presets = player.presetNames ("GeneralUser-GS.sf2");
        bool ok = loaded.wasOk() && player.fileNames() == juce::StringArray ({ "GeneralUser-GS.sf2" }) && presets.size() > 250
                  && presets.contains ("Grand Piano") && presets.contains ("Flute") && player.soundNames().contains ("GeneralUser-GS.sf2 Pipe Organ")
                  && player.soundNames().size() == presets.size();
        if (! loaded.wasOk()) std::cout << "soundfont: " << loaded.getErrorMessage() << std::endl;
        // What a slot 1 text stands for.
        auto is = [&player] (const juce::String& text, const juce::String& name, bool exact)
        {
            const auto found = player.find (text);
            return found.name == "GeneralUser-GS.sf2 " + name && found.exact == exact && found.font == 0 && found.preset >= 0;
        };
        ok = ok && is ("GeneralUser-GS.sf2 Pipe Organ", "Pipe Organ", true) && is ("generaluser-gs.SF2   pipe organ", "Pipe Organ", true)
                && is ("Pipe Organ", "Pipe Organ", true) && is ("GeneralUser-GS.sf2", "Grand Piano", true)
                && is ("GeneralUser-GS.sf2 Pipe Org", "Pipe Organ", false) && is ("other.sf2 Flute", "Flute", false)
                && is ("GeneralUser-GS.sf2 No Such Sound", "Grand Piano", false) && is ("", "Grand Piano", false) && is ("default", "Grand Piano", false);
        // A file that is no soundfont is refused in words; a folder is read by name, and read again only when it changed.
        const auto folder = temp.getChildFile ("soundfonts 4g2");
        folder.deleteRecursively();
        folder.createDirectory();
        folder.getChildFile ("not one.sf2").replaceWithText ("This is no soundfont.");
        maket::SoundfontPlayer other;
        const auto refused = other.load (folder.getChildFile ("not one.sf2"));
        const auto problems = other.loadFolder (folder);
        ok = ok && refused.failed() && refused.getErrorMessage().contains ("not one.sf2") && problems.size() == 1 && other.fileNames().isEmpty()
                && other.find ("Flute").font == -1 && maket::SoundfontPlayer().loadFolder (temp.getChildFile ("no such folder")).isEmpty();
        // Notes for a player without a soundfont are silent and do not wait for ever.
        other.addNotes ({ fontNote ("Flute", 0.0, 500.0, 6000.0) });
        ok = ok && other.numNotes() == 0;
        checkRow (ok, "A soundfont is read with its presets by name (GeneralUser GS: " + juce::String (presets.size()) + "). Slot 1 finds file and preset whatever the "
                      "capitals; a preset alone is looked for in every file; a preset that is not found gives the file's first; a file that is no soundfont is refused in words");
        line ("| Reading GeneralUser GS (32 MB) from the disk and making it ready took " + juce::String (took, 0) + " ms | (measured) |");

        // The project keeps its soundfonts in its folder Soundfonts.
        maket::Project project;
        const auto projectFolder = temp.getChildFile ("Project with soundfonts");
        projectFolder.deleteRecursively();
        bool kept = maket::Project::create (projectFolder, 48000, 442.0, project).wasOk() && project.soundfontsFolder().isDirectory()
                    && maket::Project::looksLikeSoundfont (fontFile) && ! maket::Project::looksLikeSoundfont (temp.getChildFile ("a.txt"))
                    && project.importSoundfont (fontFile).wasOk() && project.soundfontsFolder().getChildFile ("GeneralUser-GS.sf2").getSize() == fontFile.getSize()
                    && project.importSoundfont (project.soundfontsFolder().getChildFile ("GeneralUser-GS.sf2")).wasOk()
                    && project.importSoundfont (temp.getChildFile ("no such file.sf2")).failed();
        maket::SoundfontPlayer ofProject;
        kept = kept && ofProject.loadFolder (project.soundfontsFolder()).isEmpty() && ofProject.fileNames().size() == 1
                    && ofProject.loadFolder (project.soundfontsFolder()).isEmpty();       // (unchanged: kept as loaded)
        maket::Settings settings (temp.getChildFile ("settings soundfont.json"));
        kept = kept && settings.getInt ("soundfontLevel") == -12;
        checkRow (kept, "A project has a folder Soundfonts; a .sf2 file that is brought in is copied there under its own name, and the project's soundfonts are read "
                        "from it when the project opens. Their level is a preference (-12 dB)");
        projectFolder.deleteRecursively();
    }

    // --- Pitch ---
    {
        // An organ pipe is steady. Middle C, a quarter tone above it, and a sixth tone under the D above: all between a piano's keys.
        auto pitchOf = [&player] (double cents)
        {
            const auto out = rendered (player, { fontNote ("Pipe Organ", 0.0, 1500.0, cents) }, 1.6);
            return centsOff (out.left, maket::Synth::frequencyOf (cents, 442.0), 500.0, 1400.0);
        };
        const double c = pitchOf (6000.0), quarter = pitchOf (6050.0), sixth = pitchOf (6167.0), low = pitchOf (4825.0);
        bool ok = std::abs (c) <= 6.0 && std::abs (quarter - c) <= 3.0 && std::abs (sixth - c) <= 3.0 && std::abs (low) <= 8.0;
        if (! ok) std::cout << "pitch: " << c << " " << quarter << " " << sixth << " " << low << std::endl;
        // The standard pitch: at 415 the same note sounds a good semitone lower.
        player.setStandardPitch (415.0);
        const auto baroque = rendered (player, { fontNote ("Pipe Organ", 0.0, 1500.0, 6000.0) }, 1.6);
        player.setStandardPitch (442.0);
        ok = ok && std::abs (centsOff (baroque.left, maket::Synth::frequencyOf (6000.0, 415.0), 500.0, 1400.0) - c) <= 3.0;
        checkRow (ok, "Every note sounds at its exact pitch: middle C, a quarter tone above it and a sixth tone under the D are each within a few cents of where they "
                      "belong (the soundfont's own tuning allowed for), on the standard pitch of the project");

        // A glide: two semitones up along the note.
        auto gliding = fontNote ("Pipe Organ", 0.0, 2000.0, 6000.0);
        gliding.glide = { { 0.0, 0.0, 0.0 }, { 1.0, 200.0, 0.0 } };
        const auto out = rendered (player, { gliding }, 2.1);
        const double early = centsOff (out.left, maket::Synth::frequencyOf (6000.0 + 200.0 * 0.15, 442.0), 200.0, 400.0);
        const double middle = centsOff (out.left, maket::Synth::frequencyOf (6100.0, 442.0), 900.0, 1100.0);
        const double lateOn = centsOff (out.left, maket::Synth::frequencyOf (6000.0 + 200.0 * 0.9, 442.0), 1700.0, 1900.0);
        ok = std::abs (early - c) <= 8.0 && std::abs (middle - c) <= 8.0 && std::abs (lateOn - c) <= 8.0;
        if (! ok) std::cout << "glide: " << early << " " << middle << " " << lateOn << std::endl;
        checkRow (ok, "A glide is followed: a note that rises two semitones is at a fifth of the way, halfway and nearly there when it should be");
    }

    // --- Level, volume, velocity ---
    {
        auto steady = [&player] (std::function<void (SynthNote&)> change)
        {
            auto n = fontNote ("Pipe Organ", 0.0, 1500.0, 6000.0, 100);
            change (n);
            const auto out = rendered (player, { n }, 1.6);
            return loudness (out.left, 600.0, 1400.0);
        };
        const double plain = steady ([] (SynthNote&) {});
        const double half = steady ([] (SynthNote& n) { n.levels = { { 0.0, 63.5, 0.0 } }; });
        const double quieter = steady ([] (SynthNote& n) { n.volume = { { 0.0, -12.0, 0.0 } }; });
        const double soft = steady ([] (SynthNote& n) { n.velocity = 40; });
        player.setLevel (-6.0);
        const double turnedDown = steady ([] (SynthNote&) {});
        player.setLevel (0.0);
        bool ok = plain > 0.003 && std::abs (half / plain - 0.5) < 0.03 && std::abs (quieter / plain - 0.251) < 0.02 && soft < 0.7 * plain
                  && std::abs (turnedDown / plain - 0.501) < 0.02;
        // A level curve along the note: from nothing up to full.
        auto swell = fontNote ("Pipe Organ", 0.0, 2000.0, 6000.0);
        swell.levels = { { 0.0, 0.0, 0.0 }, { 2000.0, 127.0, 0.0 } };
        const auto out = rendered (player, { swell }, 2.1);
        const double first = loudness (out.left, 400.0, 600.0), last = loudness (out.left, 1700.0, 1900.0);
        ok = ok && first > 0.0 && std::abs ((last / first) / (1800.0 / 500.0) - 1.0) < 0.12;
        if (! ok) std::cout << "level: " << plain << " " << half / plain << " " << quieter / plain << " " << soft / plain << " " << turnedDown / plain << " " << last / first << std::endl;
        checkRow (ok, "Loudness: the level curve of slot 2 scales the note along its length (half is half), slot 3 is the voice's volume in dB, the velocity is given to "
                      "the soundfont, and the preference sets the level of all soundfonts");
    }

    // --- The filter ---
    {
        const double hz = maket::Synth::frequencyOf (4800.0, 442.0);         // the C below middle C: many overtones under the top
        auto with = [&player] (int filter, double cutoff, double resonance)
        {
            auto n = fontNote ("Saw Lead", 0.0, 1500.0, 4800.0, 110);
            n.filter = filter;
            if (filter != SynthNote::noFilter) n.cutoff = { { 0.0, cutoff, 0.0 } };
            if (resonance > 0.0) n.resonance = { { 0.0, resonance, 0.0 } };
            return rendered (player, { n }, 1.6);
        };
        const auto open = with (SynthNote::noFilter, 0.0, 0.0);
        const auto low = with (SynthNote::lowPass, 0.4, 0.0);               // 320 Hz
        const auto high = with (SynthNote::highPass, 0.7, 0.0);             // 2560 Hz
        auto partial = [hz] (const Stereo& s, int number) { return strength (s.left, hz * number, 500.0, 1400.0) + strength (s.right, hz * number, 500.0, 1400.0); };
        auto band = [&partial] (const Stereo& s, int from, int to) { double sum = 0.0; for (int k = from; k <= to; ++k) sum += partial (s, k); return sum; };
        bool ok = band (open, 1, 2) > 0.0 && band (open, 16, 24) > 0.0
                  && band (low, 1, 2) > 0.6 * band (open, 1, 2) && band (low, 16, 24) < 0.1 * band (open, 16, 24)
                  && band (high, 1, 2) < 0.05 * band (open, 1, 2) && band (high, 30, 40) > 0.5 * band (open, 30, 40);
        // Both sides are filtered, each by itself.
        auto side = [hz] (const std::vector<float>& x, int from, int to) { double sum = 0.0; for (int k = from; k <= to; ++k) sum += strength (x, hz * k, 500.0, 1400.0); return sum; };
        ok = ok && side (open.left, 16, 24) > 0.0 && side (open.right, 16, 24) > 0.0
                && side (low.left, 16, 24) < 0.1 * side (open.left, 16, 24) && side (low.right, 16, 24) < 0.1 * side (open.right, 16, 24);
        if (! ok) std::cout << "filter: " << band (low, 1, 2) / band (open, 1, 2) << " " << band (low, 16, 24) / band (open, 16, 24) << " " << band (high, 1, 2) / band (open, 1, 2)
                            << " " << band (high, 30, 40) / band (open, 30, 40) << std::endl;
        checkRow (ok, "The filter of slots 4 to 6 works on a soundfont's note as on the synth's: low pass takes the high overtones away, high pass the low ones, on both sides of the stereo sound");
    }

    // --- Beginning, ending, stopping, many notes ---
    {
        // A note begins at its own sample, not at a block's edge: 1003.5 ms into the sound, whatever the block's length.
        auto firstSound = [&player] (int block)
        {
            const auto out = rendered (player, { fontNote ("Saw Lead", 1003.5, 1500.0, 6000.0, 120) }, 1.2, block);
            for (size_t i = 0; i < out.left.size(); ++i)
                if (std::abs (out.left[i]) > 1.0e-5f || std::abs (out.right[i]) > 1.0e-5f) return (double) i * 1000.0 / rate;
            return -1.0;
        };
        const double at512 = firstSound (512), at100 = firstSound (100);
        bool ok = at512 >= 1003.5 - 0.05 && at512 < 1003.5 + 3.0 && std::abs (at512 - at100) < 0.05;
        // After its end the soundfont's own release sounds, then the note is gone and its player is free.
        const auto organ = rendered (player, { fontNote ("Pipe Organ", 0.0, 500.0, 6000.0) }, 3.0);
        ok = ok && loudness (organ.left, 200.0, 450.0) > 0.003 && loudness (organ.left, 2500.0, 3000.0) < 1.0e-5 && player.numNotes() == 0;
        // Stop: silence within a few hundredths of a second, also for notes that had not begun.
        player.prepare (rate);
        player.addNotes ({ fontNote ("Pipe Organ", 0.0, 60000.0, 6000.0), fontNote ("Pipe Organ", 0.0, 60000.0, 6700.0), fontNote ("Flute", 30000.0, 31000.0, 7200.0) });
        std::vector<float> l ((size_t) rate, 0.0f), r ((size_t) rate, 0.0f);
        const int half = (int) (rate / 2);
        for (int done = 0; done < half; done += 480) player.render (l.data() + done, r.data() + done, 480, done * 1000.0 / rate);
        player.allNotesOff();
        for (int done = half; done < (int) rate; done += 480) player.render (l.data() + done, r.data() + done, 480, done * 1000.0 / rate);
        float jump = 0.0f;
        for (int i = half - 100; i < half + 2400; ++i) jump = std::max (jump, std::abs (l[(size_t) i] - l[(size_t) (i - 1)]));
        ok = ok && loudness (l, 300.0, 480.0) > 0.003 && loudness (l, 560.0, 1000.0) < 1.0e-6 && player.numNotes() == 0 && jump < 0.1f;
        // More notes at once than a soundfont has players: the oldest that are dying away give way; nothing breaks, and afterwards all is free again.
        std::vector<SynthNote> many;
        for (int i = 0; i < 80; ++i) many.push_back (fontNote ("Grand Piano", i * 20.0, i * 20.0 + 150.0, 4800.0 + 30.0 * i, 90));
        const auto crowd = rendered (player, many, 8.0);
        float peak = 0.0f;
        bool finite = true;
        for (float x : crowd.left) { peak = std::max (peak, std::abs (x)); finite = finite && std::isfinite (x); }
        const auto after = rendered (player, { fontNote ("Pipe Organ", 0.0, 400.0, 6000.0) }, 0.5);
        ok = ok && finite && peak > 0.01f && loudness (after.left, 200.0, 380.0) > 0.003;
        if (! ok) std::cout << "ends: " << at512 << " " << at100 << " " << loudness (organ.left, 2500.0, 3000.0) << " " << loudness (l, 560.0, 1000.0) << " " << jump << " " << peak
                            << " " << player.numNotes() << std::endl;
        checkRow (ok, "A note begins at its own moment whatever the audio block's length; after its end the soundfont's own release sounds and the note is gone; Stop "
                      "silences all within a few hundredths of a second without a click; eighty notes in quick succession do not break anything");

        // What one second of thirty-two sounding notes costs.
        std::vector<SynthNote> chord;
        for (int i = 0; i < 32; ++i) chord.push_back (fontNote ("Pipe Organ", 0.0, 5000.0, 4800.0 + 50.0 * i, 80));
        player.prepare (rate);
        player.addNotes (chord);
        std::vector<float> a (512, 0.0f), b (512, 0.0f);
        for (int done = 0; done < (int) rate / 2; done += 512) player.render (a.data(), b.data(), 512, done * 1000.0 / rate);       // (past the attack)
        const auto before = juce::Time::getMillisecondCounterHiRes();
        for (int done = 0; done < (int) rate; done += 512) player.render (a.data(), b.data(), 512, 500.0 + done * 1000.0 / rate);
        const double took = juce::Time::getMillisecondCounterHiRes() - before;
        player.allNotesOff();
        for (int i = 0; i < 20; ++i) player.render (a.data(), b.data(), 512, 2000.0 + i * 10.0);
        line ("| One second of 32 organ notes sounding together took " + juce::String (took, 1) + " ms to make (" + juce::String (took / 10.0, 1) + " % of the time it lasts) | (measured) |");
    }

    // --- Through the synth, as the app hands the notes over ---
    {
        maket::Synth synth;
        synth.setSoundfontPlayer (&player);
        synth.setStandardPitch (442.0);
        synth.prepare (rate);
        SynthNote sine;
        sine.start = 0.0; sine.end = 500.0; sine.cents = 6900.0; sine.velocity = 127;
        synth.addNotes ({ sine, fontNote ("Pipe Organ", 0.0, 500.0, 5700.0) });
        bool ok = synth.numNotes() == 2 && player.numNotes() == 1;
        std::vector<float> l ((size_t) rate, 0.0f), r ((size_t) rate, 0.0f);
        for (int done = 0; done < (int) rate / 4; done += 512) synth.render (l.data() + done, r.data() + done, 512, done * 1000.0 / rate);
        ok = ok && strength (l, 442.0, 100.0, 240.0) > 0.01 && strength (l, 221.0, 100.0, 240.0) > 0.001;
        synth.allNotesOff();
        for (int done = (int) rate / 4; done + 512 < (int) rate; done += 512) synth.render (l.data() + done, r.data() + done, 512, done * 1000.0 / rate);
        ok = ok && loudness (l, 400.0, 900.0) < 1.0e-6 && synth.numNotes() == 0;
        // Without a player the soundfont notes are silent, and the synth's own still sound.
        maket::Synth alone;
        alone.prepare (rate);
        alone.addNotes ({ sine, fontNote ("Pipe Organ", 0.0, 500.0, 5700.0) });
        ok = ok && alone.numNotes() == 1;
        checkRow (ok, "The notes of soundfont voices travel with the synth's and are passed on to the soundfont player: both sound in the same output, on the same clock, and Stop ends both");
    }

    line();
}
