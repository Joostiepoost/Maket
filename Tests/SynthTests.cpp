// SynthTests.cpp — stage 2e: Maket's own sound.
//
// The synth is rendered into memory and measured: pitch (microtones, the
// standard pitch, a glide), the moment a note begins and ends, its level.
// Also: which engine a voice gets, what the transport hands to the synth,
// and the clock of the audio stream on made-up calls. How it sounds, and
// whether it is in time with the ePlayer, is settled on Joost's Mac.

#include <JuceHeader.h>
#include <cmath>
#include <limits>
#include <vector>

#include "TestReport.h"
#include "../Source/Model/SlotPlan.h"
#include "../Source/Model/CurveEdit.h"
#include "../Source/Model/Project.h"
#include "../Source/Model/Settings.h"
#include "../Source/Model/Roll.h"
#include "../Source/Model/Settings.h"
#include "../Source/Formats/BachRoll.h"
#include "../Source/Formats/LlllText.h"
#include "../Source/Engine/OscScheduler.h"
#include "../Source/Engine/Playing.h"
#include "../Source/Engine/StreamClock.h"
#include "../Source/Engine/Synth.h"
#include "../Source/Engine/Transport.h"

using namespace testreport;
using maket::SynthNote;
using maket::playing::VoiceEngine;

namespace
{
    const double forever = std::numeric_limits<double>::max();
    const double rate = 48000.0;

    SynthNote tone (double start, double end, double cents, int velocity = 127)
    {
        SynthNote n;
        n.start = start; n.end = end; n.cents = cents; n.velocity = velocity;
        return n;
    }

    /** The synth's sound for these notes, from clock 0, in blocks of `block` samples. */
    std::vector<float> rendered (std::vector<SynthNote> notes, double seconds, int block = 512, double standardPitch = 442.0, double levelDb = -18.0,
                                 double offAt = -1.0)
    {
        maket::Synth synth;
        synth.prepare (rate);
        synth.setStandardPitch (standardPitch);
        synth.setLevel (levelDb);
        synth.addNotes (std::move (notes));

        const int total = (int) (seconds * rate);
        std::vector<float> out ((size_t) total, 0.0f);
        bool off = false;
        for (int done = 0; done < total; done += block)
        {
            const double clock = done * 1000.0 / rate;
            if (offAt >= 0.0 && ! off && clock >= offAt) { synth.allNotesOff(); off = true; }
            synth.render (out.data() + done, nullptr, std::min (block, total - done), clock);
        }
        return out;
    }

    /** The frequency between two moments (ms), from the upward crossings of zero. */
    double frequencyBetween (const std::vector<float>& x, double fromMs, double toMs)
    {
        const int a = (int) (fromMs * rate / 1000.0), b = std::min ((int) x.size() - 1, (int) (toMs * rate / 1000.0));
        double first = -1.0, last = -1.0;
        int crossings = 0;
        for (int i = std::max (1, a); i <= b; ++i)
            if (x[(size_t) i - 1] < 0.0f && x[(size_t) i] >= 0.0f)
            {
                const double t = (i - 1) + (double) -x[(size_t) i - 1] / ((double) x[(size_t) i] - (double) x[(size_t) i - 1]);
                if (first < 0.0) first = t;
                last = t;
                ++crossings;
            }
        return crossings >= 2 ? (crossings - 1) * rate / (last - first) : 0.0;
    }

    float peakBetween (const std::vector<float>& x, double fromMs, double toMs)
    {
        float peak = 0.0f;
        const int a = std::max (0, (int) (fromMs * rate / 1000.0)), b = std::min ((int) x.size(), (int) (toMs * rate / 1000.0));
        for (int i = a; i < b; ++i) peak = std::max (peak, std::abs (x[(size_t) i]));
        return peak;
    }

    // "Sound": more than a ten-millionth of full scale (-140 dB).
    int firstSound (const std::vector<float>& x)
    {
        for (size_t i = 0; i < x.size(); ++i) if (std::abs (x[i]) > 1.0e-7f) return (int) i;
        return -1;
    }

    int lastSound (const std::vector<float>& x)
    {
        for (size_t i = x.size(); i-- > 0;) if (std::abs (x[i]) > 1.0e-7f) return (int) i;
        return -1;
    }

    maket::Note& addNote (maket::Voice& voice, double onset, double cents, double duration, int velocity = 100)
    {
        maket::Chord chord;
        chord.onset = onset;
        maket::Note note;
        note.cents = cents; note.duration = duration; note.velocity = velocity;
        chord.notes.push_back (note);
        voice.chords.push_back (chord);
        return voice.chords.back().notes.back();
    }

    void setSlot (maket::Note& note, int number, const juce::String& content)
    {
        maket::SlotValue value;
        value.number = number;
        maket::readLlllText (content, value.content);
        note.slots.push_back (std::move (value));
    }

    maket::HeaderEntry entryOf (const juce::String& text)
    {
        maket::HeaderEntry entry;
        maket::Llll all;
        maket::readLlllText (text, all);
        entry.content = all.size() == 1 && all[0].isList() ? all[0] : all;
        entry.name = entry.content.head();
        return entry;
    }

    /** The roll for the ear and for a recording at stage 2e: a cello on conTimbre and the synth, together.
        `slotInfo`: Joost's slot definitions, from one of his rolls. */
    maket::Roll togetherRoll (const std::vector<maket::SlotInfo>& slotInfo)
    {
        maket::Roll roll;
        roll.header.push_back (entryOf ("[ clefs F G G ]"));
        roll.header.push_back (entryOf ("[ voicenames cello synth [ synth alone ] ]"));
        roll.header.push_back (entryOf ("[ midichannels 1 2 3 ]"));
        roll.slotInfo = slotInfo;
        roll.voices.resize (3);
        roll.voices[0].name = "cello";       roll.voices[0].clef = "F";
        roll.voices[1].name = "synth";       roll.voices[1].clef = "G";
        roll.voices[2].name = "synth alone"; roll.voices[2].clef = "G";
        auto& cello = roll.voices[0];
        auto& synth = roll.voices[1];
        auto& alone = roll.voices[2];

        // 1 to 8 s: eight short notes together, a plucked A on the cello and an E two octaves and a fifth higher on the synth.
        for (int i = 1; i <= 8; ++i)
        {
            setSlot (addNote (cello, 1000.0 * i, 5700.0, 300.0, 110), 1, "pizz");
            addNote (synth, 1000.0 * i, 8800.0, 150.0, 110);
        }
        // 10 to 16 s: the same A, bowed and on the synth, held: a difference in tuning is heard as beating.
        setSlot (addNote (cello, 10000.0, 5700.0, 6000.0, 90), 1, "ordinario");
        addNote (synth, 10000.0, 5700.0, 6000.0, 60);

        // 18 s: eighth tones up from the A, on the synth alone.
        for (int i = 0; i <= 8; ++i) addNote (alone, 18000.0 + 700.0 * i, 6900.0 + 25.0 * i, 600.0, 100);
        // 25 s: a glide up a fifth and back, with bach's curves.
        {
            auto& note = addNote (alone, 25000.0, 6900.0, 4000.0, 100);
            maket::Breakpoint head, top, back;
            top.position = 0.5; top.cents = 700.0; top.slope = 0.5;
            back.position = 1.0; back.cents = 0.0; back.slope = -0.5;
            note.breakpoints = { head, top, back };
        }
        // 30 s: a note that swells and fades by its modulation curve (slot 2, in ms).
        setSlot (addNote (alone, 30000.0, 6400.0, 4000.0, 127), 2, "[ 0. 0. 0. ] [ 2000. 127. 0. ] [ 4000. 0. 0. ]");
        // 35 s: eight notes at once.
        {
            maket::Chord chord;
            chord.onset = 35000.0;
            for (double c : { 4800.0, 5500.0, 6000.0, 6400.0, 6700.0, 7000.0, 7200.0, 7600.0 })
            {
                maket::Note note;
                note.cents = c; note.duration = 3000.0; note.velocity = 127;
                chord.notes.push_back (note);
            }
            alone.chords.push_back (chord);
        }
        return roll;
    }

    struct FakeSink : public maket::NoteSink
    {
        void addNotes (std::vector<SynthNote> notes) override   { for (auto& n : notes) got.push_back (n); }
        void allNotesOff() override                             { ++offs; }
        std::vector<SynthNote> got;
        int offs = 0;
    };
}

void testSynth (const juce::File& temp)
{
    line ("## 10. Maket's own sound: the first synth (stage 2e)");
    line();
    line ("A voice plays on conTimbre, on Maket's synth or not at all. The synth is one voice per note (a sine, and from stage 4g.1 the other waveshapes and a filter), timed on the clock of the ePlayer's commands. "
          "It is rendered into memory here and measured; how it sounds with the ePlayer is settled on the Mac.");
    line();
    line ("| Check | Passed |");
    line ("| --- | --- |");

    // --- The settings ---
    {
        using maket::Settings;
        juce::String tidied;
        const auto* level = Settings::find ("synthLevel");
        const auto* offset = Settings::find ("synthOffset");
        const auto* device = Settings::find ("audioOutput");
        bool ok = level != nullptr && offset != nullptr && device != nullptr;
        if (ok)
        {
            ok = Settings::validate (*level, "-12,5", tidied).wasOk() && tidied == "-12.5"
                 && Settings::validate (*level, "-18.0", tidied).wasOk() && tidied == "-18"
                 && Settings::validate (*level, "7", tidied).failed() && Settings::validate (*level, "loud", tidied).failed()
                 && Settings::validate (*offset, "15", tidied).wasOk() && tidied == "15"
                 && Settings::validate (*offset, "-7.5", tidied).wasOk() && tidied == "-7.5"
                 && Settings::validate (*offset, "250", tidied).failed() && Settings::validate (*offset, "1-2", tidied).failed()
                 && Settings::validate (*device, "", tidied).wasOk() && tidied.isEmpty()
                 && Settings::validate (*device, " MacBook Pro Speakers ", tidied).wasOk() && tidied == "MacBook Pro Speakers";
        }
        checkRow (ok, "The three new settings: the audio output (not set means the Mac's default output), the synth's level (-60 to 6 dB, default -18) "
                      "and the synth's timing against the ePlayer (-200 to 200 ms, default 0); a comma is read as a point, a wrong value is refused");
    }

    // --- Pitch ---
    {
        struct Pitch { double cents, standard, hz; };
        const Pitch pitches[] = { { 6900, 442, 442.0 }, { 6900, 440, 440.0 }, { 6950, 442, 442.0 * std::pow (2.0, 50.0 / 1200.0) },
                                  { 6925, 442, 442.0 * std::pow (2.0, 25.0 / 1200.0) }, { 6000, 442, 442.0 * std::pow (2.0, -900.0 / 1200.0) },
                                  { 8137, 442, 442.0 * std::pow (2.0, 1237.0 / 1200.0) }, { 3600, 442, 442.0 * std::pow (2.0, -3300.0 / 1200.0) } };
        bool ok = true;
        double worst = 0.0;
        for (const auto& p : pitches)
        {
            const auto x = rendered ({ tone (0.0, 1500.0, p.cents) }, 1.5, 512, p.standard);
            const double cents = 1200.0 * std::log2 (frequencyBetween (x, 100.0, 1400.0) / p.hz);
            worst = std::max (worst, std::abs (cents));
            ok = ok && std::abs (cents) < 0.05;
        }
        checkRow (ok, "Pitch: the A is 442 Hz, and 440 Hz when the standard pitch is 440; a quarter tone and an eighth tone above it, middle C, a pitch off the grid "
                      "and a low C are right within 0.05 cent (furthest off: " + juce::String (worst, 3) + " cent)");

        // A glide: two semitones up in a straight line over 2 s; and bach's curve.
        auto straight = tone (0.0, 2000.0, 6900.0);
        straight.glide = { { 0.0, 0.0, 0.0 }, { 1.0, 200.0, 0.0 } };
        const auto g = rendered ({ straight }, 2.0);
        const double atStart = 1200.0 * std::log2 (frequencyBetween (g, 80.0, 120.0) / 442.0);
        const double atHalf = 1200.0 * std::log2 (frequencyBetween (g, 980.0, 1020.0) / 442.0);
        const double atEnd = 1200.0 * std::log2 (frequencyBetween (g, 1880.0, 1920.0) / 442.0);
        auto curved = straight;
        curved.glide = { { 0.0, 0.0, 0.0 }, { 1.0, 200.0, 0.5 } };
        const auto c = rendered ({ curved }, 2.0);
        const double curvedHalf = 1200.0 * std::log2 (frequencyBetween (c, 980.0, 1020.0) / 442.0);
        const bool glideOk = std::abs (atStart - 10.0) < 0.5 && std::abs (atHalf - 100.0) < 0.5 && std::abs (atEnd - 190.0) < 0.5 && std::abs (curvedHalf - 25.0) < 1.0;
        checkRow (glideOk, "A glide of two semitones over 2 s: " + juce::String (atStart, 1) + ", " + juce::String (atHalf, 1) + " and " + juce::String (atEnd, 1)
                           + " cents above the A after 0.1, 1 and 1.9 s (10, 100, 190); with slope 0.5 the pitch is " + juce::String (curvedHalf, 1)
                           + " cents up at half time (25: an eighth of the way, bach's curve)");
    }

    // --- Time ---
    {
        bool ok = true;
        juce::String found;
        for (int block : { 512, 64, 37, 2048 })
        {
            const auto x = rendered ({ tone (10.0, 110.0, 6900.0) }, 0.3, block);
            const int first = firstSound (x), last = lastSound (x);
            // The note begins at 10 ms, which is sample 480: the first sample with sound is 481. It is over 50 ms after
            // its end at 110 ms, sample 7680; loudness is read every 16 samples, so the very end may come a third of a ms late.
            ok = ok && first == 481 && last <= 7680 + 16 && last >= 7600;
            found += juce::String (block) + ": " + juce::String (first) + " to " + juce::String (last) + "; ";
        }
        checkRow (ok, "Time: a note from 10 ms to 110 ms has its first sound at sample 481 of 48000 a second, exactly, and is silent 50 ms after its end (within a third of a ms), whatever the size of the blocks "
                      "(blocks of " + found.trimEnd().dropLastCharacters (1) + ")");

        const auto a = rendered ({ tone (5.0, 400.0, 6000.0), tone (100.0, 300.0, 6700.0, 80) }, 0.5, 512);
        const auto b = rendered ({ tone (5.0, 400.0, 6000.0), tone (100.0, 300.0, 6700.0, 80) }, 0.5, 96);
        float difference = 0.0f;
        for (size_t i = 0; i < a.size(); ++i) difference = std::max (difference, std::abs (a[i] - b[i]));
        checkRow (difference < 2.0e-3f, "The same notes in blocks of 512 and of 96 samples give the same sound (largest difference "
                                        + juce::String (20.0 * std::log10 (std::max (1.0e-9f, difference)), 0) + " dB)");
    }

    // --- Level ---
    {
        const float full = peakBetween (rendered ({ tone (0.0, 400.0, 6900.0, 127) }, 0.4), 100.0, 300.0);
        const float half = peakBetween (rendered ({ tone (0.0, 400.0, 6900.0, 64) }, 0.4), 100.0, 300.0);
        const float louder = peakBetween (rendered ({ tone (0.0, 400.0, 6900.0, 127) }, 0.4, 512, 442.0, -12.0), 100.0, 300.0);
        const auto attack = rendered ({ tone (0.0, 400.0, 6900.0, 127) }, 0.4);
        const float early = peakBetween (attack, 4.0, 6.0);

        auto shaped = tone (0.0, 1000.0, 6900.0, 127);
        shaped.levels = { { 0.0, 0.0, 0.0 }, { 500.0, 127.0, 0.0 }, { 1000.0, 63.5, 0.0 } };
        const auto s = rendered ({ shaped }, 1.1);
        const float quarter = peakBetween (s, 245.0, 255.0), top = peakBetween (s, 495.0, 505.0), late = peakBetween (s, 745.0, 755.0);

        const double expected = std::pow (10.0, -18.0 / 20.0);
        const bool ok = std::abs (full - expected) < 0.002 && std::abs (half / full - 64.0 / 127.0) < 0.01 && std::abs (louder / full - 2.0) < 0.02
                        && early > 0.35f * full && early < 0.65f * full
                        && std::abs (quarter / full - 0.5) < 0.03 && std::abs (top / full - 1.0) < 0.02 && std::abs (late / full - 0.75) < 0.03;
        checkRow (ok, "Level: a note at full velocity peaks at -18 dB under full scale (the setting), velocity 64 at half of that; half way up the attack of 10 ms after 5 ms; "
                      "a modulation curve from 0 to 127 and back to 63.5 gives half, all and three quarters of the level at its quarter, middle and three quarters");

        std::vector<SynthNote> many;
        for (int i = 0; i < 12; ++i) many.push_back (tone (0.0, 300.0, 6000.0 + 100.0 * i, 127));
        const float crowd = peakBetween (rendered (many, 0.3), 0.0, 300.0);
        const auto stopped = rendered ({ tone (0.0, 2000.0, 6900.0) }, 0.6, 512, 442.0, -18.0, 200.0);
        const int silentFrom = lastSound (stopped);
        checkRow (crowd < 1.0f && crowd > 0.8f && silentFrom > (int) (0.2 * rate) && silentFrom < (int) (0.27 * rate),
                  "Twelve full notes together stay under full scale (the top is rounded off, peak " + juce::String (crowd, 2)
                  + "); Stop ends a sounding note within its release (silent " + juce::String (silentFrom * 1000.0 / rate - 200.0, 0) + " ms after a stop at 200 ms)");
    }

    // --- The clock of the audio stream ---
    {
        maket::StreamClock clock;
        const double length = 512 * 1000.0 / rate;

        // With the device's own time: taken as it is, plus the device's delay.
        std::uint64_t device = 5'000'123'000'000ull;
        const double fromDevice = clock.blockTime (5000120.0, 512, rate, &device, 4.5);
        const bool deviceOk = std::abs (fromDevice - (5000123.0 + 4.5)) < 1.0e-6 && clock.usesDeviceTime();

        // Without it: calls that come up to 4 ms early or late; the blocks still follow each other evenly.
        clock.reset();
        juce::Random random (7);
        double previous = 0.0, worstStep = 0.0, worstOff = 0.0;
        for (int i = 0; i < 400; ++i)
        {
            const double ideal = 1000.0 + i * length;
            const double t = clock.blockTime (ideal + (random.nextDouble() * 8.0 - 4.0), 512, rate, nullptr, 3.0);
            if (i > 0) worstStep = std::max (worstStep, std::abs ((t - previous) - length));
            if (i > 50) worstOff = std::max (worstOff, std::abs (t - (ideal + 3.0)));
            previous = t;
        }
        // A break of half a second: the count starts anew.
        const double after = clock.blockTime (1000.0 + 400 * length + 500.0, 512, rate, nullptr, 3.0);
        const bool callsOk = worstStep < 0.2 && worstOff < 4.5 && std::abs (after - (1000.0 + 400 * length + 500.0 + 3.0)) < 1.0e-6 && ! clock.usesDeviceTime();
        checkRow (deviceOk && callsOk, "When a block is heard: the device's own time plus its delay where the device gives one (the Mac); otherwise counted on from block to block, "
                                       "even when the calls come up to 4 ms early or late (largest step off " + juce::String (worstStep, 2) + " ms), and anew after a break");
    }

    // --- Which engine a voice gets, and what each engine is handed ---
    {
        maket::Roll roll;
        juce::StringArray remarks;
        if (maket::readBachRollFile (material (temp, "doodsbed final v1c.txt"), roll, remarks).failed())
        {
            checkRow (false, "doodsbed final v1c is in Temp and can be read");
        }
        else
        {
            const auto engines = maket::playing::defaultEngines (roll);
            bool expected = engines.size() == 8 && engines[0] == VoiceEngine::silent && engines[1] == VoiceEngine::silent;
            for (size_t v = 2; expected && v < 8; ++v) expected = engines[v] == VoiceEngine::conTimbre;

            int numbers = 0;
            const auto all = maket::playing::messagesForPass (roll, 0.0, forever, 1, numbers);
            const auto split = maket::playing::messagesForPass (roll, engines, 0.0, forever, 1, numbers);
            int mezzo = 0, others = 0;
            for (const auto& m : all)   { if (m.voice == 0) ++mezzo; else ++others; }      // voices count from 0 here
            bool noMezzo = true;
            for (const auto& m : split) if (m.voice == 0) noMezzo = false;
            checkRow (expected && noMezzo && (int) split.size() == others && mezzo > 0
                      && maket::playing::synthNotesForPass (roll, engines, 0.0, forever).empty(),
                      "doodsbed: its six instruments name techniques and play on conTimbre, on the same ePlayer voices as before; the Mezzo (no technique, no clef) "
                      "and the voice without a name are silent (" + juce::String (mezzo) + " commands fewer than at 2d, which went to a voice the orchestra does not have)");

            auto withSynth = engines;
            withSynth[0] = VoiceEngine::synth;
            const auto notes = maket::playing::synthNotesForPass (roll, withSynth, 0.0, forever);
            const auto late = maket::playing::synthNotesForPass (roll, withSynth, 60000.0, 70000.0);
            bool inside = true;
            for (const auto& n : late) inside = inside && n.start >= 60000.0 - 1.0e-9 && n.end <= 70000.0 + 1.0e-9 && n.end > n.start;
            checkRow ((int) notes.size() == (int) roll.voices[0].numNotes() && inside,
                      "With the Mezzo set to the synth, its " + juce::String ((int) notes.size()) + " notes go to the synth; in a loop from 60 s to 70 s every synth note lies within the loop");
        }

        maket::Roll mixed;
        if (maket::readBachRollFile (material (temp, "mixed_roll_example_01h.txt"), mixed, remarks).wasOk())
        {
            const auto engines = maket::playing::defaultEngines (mixed);
            int conTimbre = 0, synthVoices = 0, silent = 0;
            for (auto e : engines) { if (e == VoiceEngine::conTimbre) ++conTimbre; else if (e == VoiceEngine::synth) ++synthVoices; else ++silent; }
            const auto notes = maket::playing::synthNotesForPass (mixed, engines, 0.0, forever);
            int gliding = 0, shaped = 0;
            for (const auto& n : notes) { if (! n.glide.empty()) ++gliding; if (! n.levels.empty()) ++shaped; }
            juce::StringArray onConTimbre;
            for (size_t v = 0; v < engines.size(); ++v) if (engines[v] == VoiceEngine::conTimbre) onConTimbre.add (mixed.voices[v].name);
            checkRow (onConTimbre.joinIntoString (" ") == "L1a L2a" && synthVoices == 13 && silent == 3 && ! notes.empty() && gliding > 0 && shaped > 0,
                      "The mixed example: " + juce::String (conTimbre) + " voices on conTimbre (" + onConTimbre.joinIntoString (", ")
                      + ": their notes name a technique in words; the numbers on the iac voices are not one), " + juce::String (synthVoices) + " on the synth, "
                      + juce::String (silent) + " silent (the percussion clefs); the synth gets " + juce::String ((int) notes.size()) + " notes, "
                      + juce::String (gliding) + " with a glide and " + juce::String (shaped) + " with a modulation curve");
        }
        else checkRow (false, "mixed_roll_example_01h is in Temp and can be read");
    }

    // --- The roll for the ear and for a recording ---
    {
        maket::Roll mixed;
        juce::StringArray remarks;
        std::vector<maket::SlotInfo> slotInfo;
        if (maket::readBachRollFile (material (temp, "mixed_roll_example_01h.txt"), mixed, remarks).wasOk()) slotInfo = mixed.slotInfo;

        const auto roll = togetherRoll (slotInfo);
        const auto folder = temp.getChildFile ("written by Maket");
        const auto file = folder.getChildFile ("Synth and conTimbre by Maket.txt");
        const bool written = temp.isDirectory() && folder.createDirectory().wasOk() && maket::writeBachRollFile (file, roll).wasOk();

        maket::Roll back;
        const bool same = written && maket::readBachRollFile (file, back, remarks).wasOk() && back.voices.size() == 3 && back.numNotes() == roll.numNotes()
                          && maket::writeBachRollText (back) == maket::writeBachRollText (roll) && back.voices[2].name == "synth alone";
        bool split = false;
        int forSynth = 0, commands = 0;
        if (same)
        {
            const auto engines = maket::playing::defaultEngines (back);
            split = engines.size() == 3 && engines[0] == VoiceEngine::conTimbre && engines[1] == VoiceEngine::synth && engines[2] == VoiceEngine::synth;
            int numbers = 0;
            const auto messages = maket::playing::messagesForPass (back, engines, 0.0, forever, 1, numbers);
            for (const auto& m : messages) if (m.message.address == "ctnote") ++commands;
            forSynth = (int) maket::playing::synthNotesForPass (back, engines, 0.0, forever).size();
        }
        checkRow (same && split && commands == 9 && forSynth == 28 && ! slotInfo.empty(),
                  "`Temp/written by Maket/Synth and conTimbre by Maket.txt` is written and, read back, holds the same: a cello on conTimbre (" + juce::String (commands)
                  + " notes: eight plucked, one bowed) with the synth on the same moments, then the synth alone (eighth tones, a glide, a swell, eight notes at once; "
                  + juce::String (forSynth) + " synth notes in all)");
    }

    // --- The transport hands both engines the same moments ---
    {
        maket::Roll roll;
        roll.voices.resize (2);
        roll.voices[0].name = "a"; roll.voices[0].clef = "G";
        roll.voices[1].name = "b"; roll.voices[1].clef = "G";
        for (int v = 0; v < 2; ++v)
        {
            maket::Chord chord;
            chord.onset = 3000.0;
            maket::Note note;
            note.cents = 6000.0 + 700.0 * v; note.duration = 500.0; note.velocity = 90;
            chord.notes.push_back (note);
            roll.voices[(size_t) v].chords.push_back (chord);
        }

        maket::OscScheduler scheduler;
        maket::Transport transport (scheduler, 9);
        FakeSink sink;
        transport.setRoll (roll);
        transport.setEngines ({ VoiceEngine::conTimbre, VoiceEngine::synth });
        transport.setSynth (&sink);
        const auto pass = transport.nextPass (nullptr, 2500.0, 100000.0);
        const auto onClock = maket::Transport::onClock (pass, 12.0);
        double noteOn = -1.0;
        for (const auto& m : pass.messages)
            if (m.message.address == "ctnote") noteOn = pass.clockStart + (m.time - pass.rollFrom);
        const bool together = onClock.size() == 1 && std::abs (noteOn - 100500.0) < 1.0e-9
                              && std::abs (onClock[0].start - (100500.0 + 12.0)) < 1.0e-9 && std::abs (onClock[0].end - (101000.0 + 12.0)) < 1.0e-9
                              && std::abs (onClock[0].cents - 6700.0) < 1.0e-9 && onClock[0].velocity == 90;
        checkRow (together, "Two notes that begin together, one on conTimbre and one on the synth: the command of the first is timed 500 ms after the start of play, "
                            "the synth's note at the same moment, moved by the timing setting (here 12 ms)");

        // A real play and stop, with a stand-in for the synth.
        juce::String problem;
        transport.setSynthOffset (0.0);
        const double before = maket::OscScheduler::now();
        const bool began = transport.play (2500.0, 442.0, problem);
        const bool handed = began && sink.got.size() == 1
                            && sink.got[0].start >= before + maket::Transport::leadTime + 500.0 - 1.0e-6
                            && sink.got[0].start <= maket::OscScheduler::now() + maket::Transport::leadTime + 500.0 + 1.0e-6
                            && std::abs ((sink.got[0].end - sink.got[0].start) - 500.0) < 1.0e-6;
        transport.stop();
        // Only synth voices: play still begins, and nothing is left for the ePlayer but the standard pitch.
        transport.setEngines ({ VoiceEngine::silent, VoiceEngine::synth });
        const auto synthOnly = transport.nextPass (nullptr, 0.0, 100000.0);
        const bool begins = transport.play (0.0, 442.0, problem);
        transport.stop();
        transport.setEngines ({ VoiceEngine::silent, VoiceEngine::silent });
        const bool refuses = ! transport.play (0.0, 442.0, problem) && problem.isNotEmpty();
        checkRow (handed && sink.offs == 2 && begins && synthOnly.messages.empty() && synthOnly.synthNotes.size() == 1 && refuses,
                  "Play hands the synth its note on the clock of the commands (120 ms ahead, as for the ePlayer) and Stop silences the synth; a roll with only synth voices "
                  "plays without a single note command to the ePlayer; with every voice silent, play says that nothing plays");
    }
    // --- Stage 4g.1: the synth's sounds ---
    {
        // How strong one frequency is between two moments (Goertzel), as a share of full scale.
        auto strength = [] (const std::vector<float>& x, double hz, double fromMs, double toMs)
        {
            const int a = (int) (fromMs * rate / 1000.0), b = std::min ((int) x.size(), (int) (toMs * rate / 1000.0));
            const double w = 2.0 * juce::MathConstants<double>::pi * hz / rate, coefficient = 2.0 * std::cos (w);
            double s1 = 0.0, s2 = 0.0;
            for (int i = a; i < b; ++i) { const double s0 = x[(size_t) i] + coefficient * s1 - s2; s2 = s1; s1 = s0; }
            return 2.0 * std::sqrt (std::max (0.0, s1 * s1 + s2 * s2 - coefficient * s1 * s2)) / std::max (1, b - a);
        };
        const double hz = maket::Synth::frequencyOf (5700.0, 442.0);       // the A under middle C: 221 Hz
        auto shaped = [&] (int shape)
        {
            auto n = tone (0.0, 1000.0, 5700.0, 127);
            n.shape = shape;
            return rendered ({ n }, 1.0, 512, 442.0, -6.0);
        };
        const auto sine = shaped (SynthNote::sine), triangle = shaped (SynthNote::triangle), saw = shaped (SynthNote::saw), square = shaped (SynthNote::square),
                   noise = shaped (SynthNote::noise);
        auto part = [&] (const std::vector<float>& x, int harmonic) { return strength (x, hz * harmonic, 200.0, 900.0) / std::max (1.0e-9, strength (x, hz, 200.0, 900.0)); };
        // A sine has no overtones; a saw has all of them (the n-th at 1/n); a square the odd ones at 1/n; a triangle the odd ones at 1/n².
        bool ok = part (sine, 2) < 0.01 && part (sine, 3) < 0.01
                  && std::abs (part (saw, 2) - 0.5) < 0.05 && std::abs (part (saw, 3) - 1.0 / 3.0) < 0.05 && std::abs (part (saw, 5) - 0.2) < 0.04
                  && part (square, 2) < 0.03 && std::abs (part (square, 3) - 1.0 / 3.0) < 0.05
                  && part (triangle, 2) < 0.02 && std::abs (part (triangle, 3) - 1.0 / 9.0) < 0.03;
        double noiseEnergy = 0.0;
        for (int i = 9600; i < 43200; ++i) noiseEnergy += noise[(size_t) i] * noise[(size_t) i];
        ok = ok && noiseEnergy > 100.0 && strength (noise, hz, 200.0, 900.0) < 0.05;
        ok = ok && SynthNote::shapeNamed ("Saw") == SynthNote::saw && SynthNote::shapeNamed ("sawtooth") == SynthNote::saw && SynthNote::shapeNamed ("tri") == SynthNote::triangle
                && SynthNote::shapeNamed ("square") == SynthNote::square && SynthNote::shapeNamed ("noise") == SynthNote::noise && SynthNote::shapeNamed ("flute") == SynthNote::sine
                && SynthNote::shapeNamed ("") == SynthNote::sine && SynthNote::shapeNames().size() == 10 && SynthNote::shapeNames()[4] == "noise";
        checkRow (ok, "Stage 4g.1: a note of the synth starts as a sine, a triangle, a saw, a square or noise; each has the overtones it should (a saw all of them, a square "
                      "and a triangle the odd ones), without the false tones a sharp edge would give");

        // Slot 3: from sine (0) to saw (1) along the note.
        auto n = tone (0.0, 1000.0, 5700.0, 127);
        n.shape = SynthNote::square;        // the curve wins over the starting shape
        n.morph = { { 0.0, 0.0, 0.0 }, { 1000.0, 1.0, 0.0 } };
        const auto morphing = rendered ({ n }, 1.0, 512, 442.0, -6.0);
        auto second = [&] (double from, double to) { return strength (morphing, 2.0 * hz, from, to) / std::max (1.0e-9, strength (morphing, hz, from, to)); };
        ok = second (20.0, 120.0) < 0.06 && second (450.0, 550.0) > 0.14 && second (450.0, 550.0) < 0.26 && second (880.0, 980.0) > 0.4;
        // The first partial never dips on the way (a rising saw would cancel the sine near the middle).
        for (double at = 50.0; at < 900.0; at += 50.0) ok = ok && strength (morphing, hz, at, at + 100.0) > 0.55 * strength (morphing, hz, 50.0, 150.0);
        checkRow (ok, "The waveshape curve leads the note from a sine (0) to a saw (1): its overtones come in along the note");

        // The filter: slot 4 names it, slot 5 is its cutoff (0 to 1 is 20 Hz to 20 kHz), slot 6 its resonance.
        auto filtered = [&] (int filter, double cutoff, double resonance)
        {
            auto f = tone (0.0, 1000.0, 5700.0, 127);
            f.shape = SynthNote::saw;
            f.filter = filter;
            f.cutoff = { { 0.0, cutoff, 0.0 } };
            if (resonance > 0.0) f.resonance = { { 0.0, resonance, 0.0 } };
            return rendered ({ f }, 1.0, 512, 442.0, -6.0);
        };
        const auto low = filtered (SynthNote::lowPass, 0.4, 0.0);         // 320 Hz
        const auto high = filtered (SynthNote::highPass, 0.7, 0.0);       // 2560 Hz
        const auto band = filtered (SynthNote::bandPass, std::log2 (3.0 * hz / 20.0) / 10.0, 0.9);     // at the third overtone, ringing
        auto abs = [&] (const std::vector<float>& x, int harmonic) { return strength (x, hz * harmonic, 200.0, 900.0); };
        ok = abs (low, 1) > 0.6 * abs (saw, 1) && abs (low, 8) < 0.1 * abs (saw, 8)
             && abs (high, 1) < 0.05 * abs (saw, 1) && abs (high, 20) > 0.5 * abs (saw, 20)
             && abs (band, 3) > 2.0 * abs (saw, 3) && abs (band, 1) < 0.6 * abs (saw, 1) && abs (band, 12) < 0.6 * abs (saw, 12)
             && std::abs (maket::Synth::cutoffHz (0.0) - 20.0) < 1.0e-9 && std::abs (maket::Synth::cutoffHz (0.5) - 640.0) < 1.0e-6 && std::abs (maket::Synth::cutoffHz (1.0) - 20480.0) < 1.0e-6
             && SynthNote::filterNamed ("lp") == SynthNote::lowPass && SynthNote::filterNamed ("HP") == SynthNote::highPass && SynthNote::filterNamed ("bandpass") == SynthNote::bandPass
             && SynthNote::filterNamed ("") == SynthNote::noFilter;
        // A cutoff that moves: the same note opens up.
        auto sweep = tone (0.0, 1000.0, 5700.0, 127);
        sweep.shape = SynthNote::saw;
        sweep.filter = SynthNote::lowPass;
        sweep.cutoff = { { 0.0, 0.3, 0.0 }, { 1000.0, 0.9, 0.0 } };
        const auto opening = rendered ({ sweep }, 1.0, 512, 442.0, -6.0);
        ok = ok && strength (opening, 8.0 * hz, 50.0, 250.0) < 0.3 * strength (opening, 8.0 * hz, 750.0, 950.0);
        checkRow (ok, "The filter: low pass takes the high overtones away, high pass the low ones, band pass keeps what lies around its cutoff, and resonance lifts it; "
                      "the cutoff runs from 20 Hz (0) to 20 kHz (1) in even steps per octave and can move along the note");

        // Attack and release, as the preferences set them.
        auto slow = [&] (double attack, double release)
        {
            maket::Synth synth;
            synth.prepare (rate);
            synth.setLevel (-6.0);
            synth.setEnvelope (attack, release);
            synth.addNotes ({ tone (0.0, 500.0, 5700.0, 127) });
            std::vector<float> out ((size_t) rate, 0.0f);
            for (int done = 0; done < (int) rate; done += 512) synth.render (out.data() + done, nullptr, std::min (512, (int) rate - done), done * 1000.0 / rate);
            return out;
        };
        const auto standard = slow (maket::Synth::attackMs, maket::Synth::releaseMs), swelling = slow (200.0, 400.0);
        auto peak = [] (const std::vector<float>& x, double fromMs, double toMs)
        {
            float most = 0.0f;
            for (int i = (int) (fromMs * rate / 1000.0); i < (int) (toMs * rate / 1000.0); ++i) most = std::max (most, std::abs (x[(size_t) i]));
            return (double) most;
        };
        ok = peak (standard, 30.0, 60.0) > 0.45 && peak (swelling, 30.0, 60.0) < 0.2 && peak (swelling, 300.0, 400.0) > 0.45
             && peak (standard, 600.0, 700.0) < 0.001 && peak (swelling, 600.0, 700.0) > 0.1 && peak (swelling, 950.0, 1000.0) < 0.001;
        checkRow (ok, "The fade at a note's start and at its end are preferences (10 and 50 ms as they were); longer ones make the note swell and die away");
    }

    // --- Stage 4g.1: from the roll's slots to the synth ---
    {
        maket::Roll roll;
        maket::HeaderEntry table;
        table.name = "slotinfo";
        roll.header.push_back (table);
        roll.slotInfo = maket::slots::Plan().slotInfo();
        maket::Voice voice;
        voice.name = "Lead";
        voice.engine = "synth";
        maket::Chord chord;
        chord.onset = 1000.0;
        maket::Note note;
        note.cents = 6000.0;
        note.duration = 2000.0;
        note.velocity = 100;
        auto word = [] (int number, const char* text)
        {
            maket::SlotValue slot;
            slot.number = number;
            slot.content.items.push_back (maket::Llll::makeSymbol (text));
            return slot;
        };
        note.slots.push_back (word (1, "saw"));
        maket::curves::setPoints (note, 2, { { 0.0, 0.5, 0.0 }, { 2000.0, 1.0, 0.0 } });
        maket::curves::setPoints (note, 3, { { 0.0, 0.0, 0.0 }, { 2000.0, 1.0, 0.0 } });
        note.slots.push_back (word (4, "lp"));
        maket::curves::setPoints (note, 5, { { 0.0, 0.2, 0.0 }, { 2000.0, 0.8, 0.0 } });
        maket::curves::setPoints (note, 6, { { 0.0, 0.25, 0.0 }, { 2000.0, 0.25, 0.0 } });
        std::stable_sort (note.slots.begin(), note.slots.end(), [] (const maket::SlotValue& a, const maket::SlotValue& b) { return a.number < b.number; });
        chord.notes.push_back (note);
        voice.chords.push_back (chord);
        roll.voices.push_back (voice);
        const std::vector<VoiceEngine> engines { VoiceEngine::synth };

        const auto direct = maket::playing::synthNotesForPass (roll, engines, 0.0, forever);
        const auto prepared = maket::playing::synthNotesForPass (maket::playing::prepare (roll, engines), 0.0, forever);
        auto right = [] (const std::vector<SynthNote>& notes)
        {
            if (notes.size() != 1) return false;
            const auto& n = notes[0];
            return n.shape == SynthNote::saw && n.filter == SynthNote::lowPass
                   && n.levels.size() == 2 && std::abs (n.levels[0].value - 63.5) < 0.01 && std::abs (n.levels[1].value - 127.0) < 0.01      // the level from 0 to 127
                   && n.morph.size() == 2 && std::abs (n.morph[1].value - 1.0) < 1.0e-9                                                       // the waveshape as kept, not in dB
                   && n.cutoff.size() == 2 && std::abs (n.cutoff[0].value - 0.2) < 1.0e-9 && n.resonance.size() == 2 && std::abs (n.resonance[0].value - 0.25) < 1.0e-9;
        };
        bool ok = right (direct) && right (prepared);
        // Entered in the middle of the note: cutoff and level go on from the value they have there.
        const auto late = maket::playing::synthNotesForPass (maket::playing::prepare (roll, engines), 2000.0, forever);
        ok = ok && late.size() == 1 && std::abs (late[0].start - 2000.0) < 1.0e-9 && std::abs (late[0].cutoff[0].value - 0.5) < 1.0e-9 && std::abs (late[0].cutoff[0].ms) < 1.0e-9
                && std::abs (late[0].cutoff.back().ms - 1000.0) < 1.0e-9 && std::abs (late[0].levels[0].value - 95.25) < 0.01;
        // A note without a filter named does not carry cutoff curves; one without slot 1 is a sine.
        maket::Roll bare = roll;
        bare.voices[0].chords[0].notes[0].slots.erase (std::remove_if (bare.voices[0].chords[0].notes[0].slots.begin(), bare.voices[0].chords[0].notes[0].slots.end(),
                                                                       [] (const maket::SlotValue& slot) { return slot.number == 1 || slot.number == 4; }),
                                                       bare.voices[0].chords[0].notes[0].slots.end());
        const auto plainNote = maket::playing::synthNotesForPass (bare, engines, 0.0, forever);
        maket::Settings settings (temp.getChildFile ("settings synth 4g1.json"));
        ok = ok && plainNote.size() == 1 && plainNote[0].shape == SynthNote::sine && plainNote[0].filter == SynthNote::noFilter && plainNote[0].cutoff.empty()
                && settings.getInt ("synthAttack") == 10 && settings.getInt ("synthRelease") == 50 && settings.set ("synthAttack", "0").failed() && settings.set ("synthRelease", "400").wasOk();
        checkRow (ok, "A synth voice's note carries its sound from its slots: slot 1 the starting waveshape, slot 3 the curve from sine to saw, slot 4 the filter, slot 5 its "
                      "cutoff, slot 6 its resonance; the level curve is read from 0 to 127 on both ways to the synth (on the way play takes it was read 127 times too "
                      "soft until this stage); playing from the middle of a note goes on from the values of that moment");
    }

    // --- Stage 7f: five sounds beside the five waves ---
    {
        auto strength = [] (const std::vector<float>& x, double hz, double fromMs, double toMs)
        {
            const int a = (int) (fromMs * rate / 1000.0), b = std::min ((int) x.size(), (int) (toMs * rate / 1000.0));
            const double w = 2.0 * juce::MathConstants<double>::pi * hz / rate, coefficient = 2.0 * std::cos (w);
            double s1 = 0.0, s2 = 0.0;
            for (int i = a; i < b; ++i) { const double s0 = x[(size_t) i] + coefficient * s1 - s2; s2 = s1; s1 = s0; }
            return 2.0 * std::sqrt (std::max (0.0, s1 * s1 + s2 * s2 - coefficient * s1 * s2)) / std::max (1, b - a);
        };
        auto loudness = [] (const std::vector<float>& x, double fromMs, double toMs)      // the root of the mean square
        {
            const int a = std::max (0, (int) (fromMs * rate / 1000.0)), b = std::min ((int) x.size(), (int) (toMs * rate / 1000.0));
            double sum = 0.0;
            for (int i = a; i < b; ++i) sum += (double) x[(size_t) i] * (double) x[(size_t) i];
            return std::sqrt (sum / std::max (1, b - a));
        };
        // A note of a sound: `colour` below 0 leaves slot 3 empty.
        auto sounding = [] (int shape, double cents, double ms, double colour = -1.0, int velocity = 100)
        {
            auto n = tone (0.0, ms, cents, velocity);
            n.shape = shape;
            if (colour >= 0.0) n.morph = { { 0.0, colour, 0.0 } };
            return n;
        };
        auto heard = [] (const SynthNote& n, double seconds) { return rendered ({ n }, seconds, 512, 442.0, -6.0); };
        const double hz = maket::Synth::frequencyOf (5700.0, 442.0);       // 221 Hz
        const int sounds[] = { SynthNote::bell, SynthNote::reed, SynthNote::pluck, SynthNote::organ, SynthNote::pad };

        // --- Their names ---
        {
            bool ok = SynthNote::shapeNamed ("bell") == SynthNote::bell && SynthNote::shapeNamed ("Bells") == SynthNote::bell && SynthNote::shapeNamed ("reed") == SynthNote::reed
                      && SynthNote::shapeNamed ("pluck") == SynthNote::pluck && SynthNote::shapeNamed ("plucked") == SynthNote::pluck && SynthNote::shapeNamed ("organ") == SynthNote::organ
                      && SynthNote::shapeNamed ("pad") == SynthNote::pad && SynthNote::shapeNamed ("paddle") == SynthNote::sine;
            const auto& names = SynthNote::shapeNames();
            ok = ok && names.size() == 10 && names[5] == "bell" && names[6] == "reed" && names[7] == "pluck" && names[8] == "organ" && names[9] == "pad";
            for (int shape = 0; shape < names.size(); ++shape) ok = ok && SynthNote::shapeNamed (names[shape]) == shape && SynthNote::isSound (shape) == (shape >= SynthNote::bell);
            checkRow (ok, "Stage 7f: beside the five waves the synth has five sounds, named in slot 1 like the waves: bell, reed, pluck, organ, pad");
        }

        // --- The bell: partials that are no harmonics; it rings out, a low one longer than a high one ---
        {
            const auto bell = heard (sounding (SynthNote::bell, 5700.0, 4000.0, 0.6), 4.0);
            // Its second sine stands at 1.4 times the pitch: partials at 2.4 and 0.4 times it (and further), none at twice or three times.
            const double first = strength (bell, hz, 20.0, 520.0);
            bool ok = strength (bell, 2.4 * hz, 20.0, 520.0) > 0.25 * first && strength (bell, 0.4 * hz, 20.0, 520.0) > 0.15 * first
                      && strength (bell, 2.0 * hz, 20.0, 520.0) < 0.05 * first && strength (bell, 3.0 * hz, 20.0, 520.0) < 0.05 * first;
            // The note's own pitch is there from the first moment, whatever the colour: a quarter of the sound is the plain pitch.
            for (double colour : { 0.0, 0.3, 0.6, 1.0 })
            {
                const auto x = heard (sounding (SynthNote::bell, 5700.0, 600.0, colour), 0.6);
                ok = ok && strength (x, hz, 10.0, 310.0) > 0.2 * loudness (x, 10.0, 310.0);
            }
            // It dies away by itself, and its upper partials faster than its pitch.
            ok = ok && loudness (bell, 3000.0, 3500.0) < 0.5 * loudness (bell, 100.0, 600.0) && loudness (bell, 3000.0, 3500.0) > 0.02 * loudness (bell, 100.0, 600.0)
                    && strength (bell, 2.4 * hz, 3000.0, 3500.0) / strength (bell, hz, 3000.0, 3500.0) < 0.6 * strength (bell, 2.4 * hz, 20.0, 520.0) / first;
            // Two octaves higher it rings shorter; two octaves lower, longer.
            const auto high = heard (sounding (SynthNote::bell, 8100.0, 3000.0, 0.6), 3.0), low = heard (sounding (SynthNote::bell, 3300.0, 3000.0, 0.6), 3.0);
            const double keptHigh = loudness (high, 2000.0, 2500.0) / loudness (high, 100.0, 600.0), keptLow = loudness (low, 2000.0, 2500.0) / loudness (low, 100.0, 600.0);
            ok = ok && keptHigh < 0.5 * keptLow && maket::Synth::ringTime (SynthNote::bell, 880.0) < maket::Synth::ringTime (SynthNote::bell, 110.0)
                    && maket::Synth::ringTime (SynthNote::sine, 220.0) < 1.0e-12 && maket::Synth::ringTime (SynthNote::reed, 220.0) < 1.0e-12;
            checkRow (ok, "The bell: its partials are not harmonics (at 0.4 and 2.4 times the pitch, none at 2 or 3 times), so it sounds struck metal, with the note's own pitch "
                          "always in it; it rings out by itself, the upper partials first, and a low bell rings longer than a high one");
        }

        // --- The pluck: harmonics, bright at the start and darker as it rings ---
        {
            const auto pluck = heard (sounding (SynthNote::pluck, 5700.0, 3000.0, 0.3), 3.0);
            auto share = [&] (int harmonic, double from, double to) { return strength (pluck, harmonic * hz, from, to) / std::max (1.0e-12, strength (pluck, hz, from, to)); };
            bool ok = share (2, 5.0, 105.0) > 0.25 && share (3, 5.0, 105.0) > 0.08          // all the harmonics at the start
                      && share (2, 1200.0, 1500.0) < 0.3 * share (2, 5.0, 105.0) && share (3, 1200.0, 1500.0) < 0.3 * share (3, 5.0, 105.0)     // and darker later
                      && loudness (pluck, 2000.0, 2500.0) < 0.4 * loudness (pluck, 20.0, 520.0);
            // No slow swell: it is there within a few ms.
            ok = ok && peakBetween (pluck, 0.0, 8.0) > 0.5 * peakBetween (pluck, 0.0, 200.0);
            // Round to metallic: the colour brings in a partial that is no harmonic, and keeps the sound bright for longer.
            const auto round = heard (sounding (SynthNote::pluck, 5700.0, 2000.0, 0.0), 2.0), metallic = heard (sounding (SynthNote::pluck, 5700.0, 2000.0, 1.0), 2.0);
            auto odd = [&] (const std::vector<float>& x) { return strength (x, (1.0 + 3.011) * hz, 5.0, 205.0) / std::max (1.0e-12, strength (x, hz, 5.0, 205.0)); };
            ok = ok && odd (metallic) > 0.1 && odd (round) < 0.02
                    && strength (metallic, 2.0 * hz, 500.0, 800.0) / strength (metallic, hz, 500.0, 800.0) > 2.0 * strength (round, 2.0 * hz, 500.0, 800.0) / strength (round, hz, 500.0, 800.0);
            checkRow (ok, "The pluck: there at once, with all its harmonics, and darker as it rings out; its colour goes from round (it darkens fast) to metallic "
                          "(a partial off the harmonics comes in, and it stays bright for longer)");
        }

        // --- The reed: it holds; hollow to buzzy ---
        {
            const auto hollow = heard (sounding (SynthNote::reed, 5700.0, 2000.0, 0.0), 2.0), buzzy = heard (sounding (SynthNote::reed, 5700.0, 2000.0, 1.0), 2.0);
            auto share = [&] (const std::vector<float>& x, int harmonic) { return strength (x, harmonic * hz, 300.0, 1300.0) / std::max (1.0e-12, strength (x, hz, 300.0, 1300.0)); };
            bool ok = std::abs (loudness (hollow, 300.0, 600.0) / loudness (hollow, 1500.0, 1800.0) - 1.0) < 0.03          // held: as loud late as early
                      && share (hollow, 3) > 0.25 && share (hollow, 2) < 0.03 && share (hollow, 4) < 0.03                       // the odd partials only
                      && share (buzzy, 2) > 0.3 && share (buzzy, 4) > 0.1 && share (buzzy, 5) > 2.0 * share (hollow, 5);        // every partial, and more of the high ones
            checkRow (ok, "The reed: it holds as long as the note. Hollow, it has the odd partials only, like a clarinet; buzzy, every partial, and more of the high ones");
        }

        // --- The organ and the pad ---
        {
            const auto soft = heard (sounding (SynthNote::organ, 5700.0, 2000.0, 0.0), 2.0), full = heard (sounding (SynthNote::organ, 5700.0, 2000.0, 1.0), 2.0);
            auto share = [&] (const std::vector<float>& x, double harmonic) { return strength (x, harmonic * hz, 300.0, 1300.0) / std::max (1.0e-12, strength (x, hz, 300.0, 1300.0)); };
            bool ok = std::abs (share (soft, 2) - 0.22) < 0.02 && share (soft, 3) < 0.01 && share (soft, 6) < 0.01
                      && std::abs (share (full, 2) - 0.72) < 0.03 && std::abs (share (full, 3) - 0.6) < 0.03 && std::abs (share (full, 6) - 0.35) < 0.03
                      && std::abs (share (full, 8) - 0.3) < 0.03 && share (full, 5) < 0.01 && share (full, 7) < 0.01
                      && std::abs (loudness (soft, 300.0, 600.0) / loudness (soft, 1500.0, 1800.0) - 1.0) < 0.03;
            // As loud as a sine of the same note, whatever the colour (the power of its harmonics is brought to one).
            const double sineLoud = loudness (heard (sounding (SynthNote::sine, 5700.0, 2000.0), 2.0), 300.0, 1300.0);
            ok = ok && std::abs (loudness (soft, 300.0, 1300.0) / sineLoud - 1.0) < 0.05 && std::abs (loudness (full, 300.0, 1300.0) / sineLoud - 1.0) < 0.05;

            // The pad: it swells in over 300 ms and dies away over 450 ms after the note; three voices a few cents apart, so it moves slowly.
            const auto padSound = heard (sounding (SynthNote::pad, 5700.0, 3000.0, 0.5), 4.0);
            ok = ok && loudness (padSound, 0.0, 60.0) < 0.25 * loudness (padSound, 400.0, 2900.0) && loudness (padSound, 3200.0, 3300.0) > 0.05 * loudness (padSound, 400.0, 2900.0)
                    && lastSound (padSound) > (int) (3.4 * rate) && lastSound (padSound) < (int) (3.46 * rate);
            // (A short note swells for less than half its length, so that it sounds at all.)
            ok = ok && std::abs (maket::Synth::attackFor (SynthNote::pad, 10.0, 200.0) - 80.0) < 1.0e-9 && std::abs (maket::Synth::attackFor (SynthNote::pad, 10.0, 5000.0) - 300.0) < 1.0e-9
                    && std::abs (maket::Synth::releaseFor (SynthNote::pad, 50.0) - 450.0) < 1.0e-9 && std::abs (maket::Synth::releaseFor (SynthNote::pad, 800.0) - 800.0) < 1.0e-9
                    && std::abs (maket::Synth::attackFor (SynthNote::saw, 10.0, 200.0) - 10.0) < 1.0e-9 && std::abs (maket::Synth::releaseFor (SynthNote::saw, 50.0) - 50.0) < 1.0e-9;
            // Its level rises and falls slowly as the three voices drift past each other; a still sine does not.
            double lowest = 1.0e9, highest = 0.0;
            for (double at = 500.0; at < 2800.0; at += 100.0) { const double l = loudness (padSound, at, at + 100.0); lowest = std::min (lowest, l); highest = std::max (highest, l); }
            ok = ok && highest > 1.25 * lowest;
            checkRow (ok, "The organ: the harmonics 1, 2, 3, 4, 6 and 8 and no others, from one soft stop to a fuller chorus, held, and as loud as a sine whatever its colour. "
                          "The pad: it swells in (300 ms, less for a short note) and dies away (450 ms), and its three voices a few cents apart make it move slowly");
        }

        // --- In tune, to the cent, with their glides ---
        {
            // An eighth tone above the A, on 442 Hz and on 440 Hz; then a glide of two semitones.
            bool ok = true;
            for (int shape : sounds)
            {
                const double wanted = maket::Synth::frequencyOf (5725.0, 442.0), beside = maket::Synth::frequencyOf (5700.0, 442.0);
                const auto x = heard (sounding (shape, 5725.0, 2000.0, 0.25), 2.0);
                // (Late in the note: a bell's and a pluck's bending has calmed down by then, and the pitch stands clear.)
                ok = ok && strength (x, wanted, 1000.0, 1900.0) > 3.0 * strength (x, beside, 1000.0, 1900.0);
                const auto other = rendered ({ sounding (shape, 5725.0, 2000.0, 0.25) }, 2.0, 512, 440.0, -6.0);
                ok = ok && strength (other, maket::Synth::frequencyOf (5725.0, 440.0), 1000.0, 1900.0) > 3.0 * strength (other, maket::Synth::frequencyOf (5700.0, 440.0), 1000.0, 1900.0)
                        && strength (other, maket::Synth::frequencyOf (5725.0, 440.0), 1000.0, 1900.0) > 1.5 * strength (other, wanted, 1000.0, 1900.0);
                auto gliding = sounding (shape, 5700.0, 2000.0, 0.25);
                gliding.glide = { { 0.0, 0.0, 0.0 }, { 0.5, 200.0, 0.0 }, { 1.0, 200.0, 0.0 } };
                const auto g = heard (gliding, 2.0);
                ok = ok && strength (g, maket::Synth::frequencyOf (5900.0, 442.0), 1200.0, 1900.0) > 5.0 * strength (g, hz, 1200.0, 1900.0);
            }
            checkRow (ok, "Each of the five sounds stands on the note's pitch to the cent (an eighth tone above the A, on a standard pitch of 442 and of 440 Hz) "
                          "and follows its glide: none of them is made with a delay line");
        }

        // --- The colour, and what the velocity does ---
        {
            bool ok = true;
            for (int shape : sounds)
            {
                // Without a curve in slot 3 the colour is a quarter: the same sound, sample for sample, as with a curve that says 0.25.
                const auto bare = heard (sounding (shape, 5700.0, 600.0), 0.8), quarter = heard (sounding (shape, 5700.0, 600.0, 0.25), 0.8),
                           more = heard (sounding (shape, 5700.0, 600.0, 0.9), 0.8);
                float apart = 0.0f, other = 0.0f;
                for (size_t i = 0; i < bare.size(); ++i) { apart = std::max (apart, std::abs (bare[i] - quarter[i])); other = std::max (other, std::abs (bare[i] - more[i])); }
                ok = ok && apart < 1.0e-12f && other > 0.01f;
            }
            // A curve in slot 3 moves the colour along the note: the reed goes from hollow to buzzy.
            auto opening = sounding (SynthNote::reed, 5700.0, 2000.0);
            opening.morph = { { 0.0, 0.0, 0.0 }, { 2000.0, 1.0, 0.0 } };
            const auto x = heard (opening, 2.0);
            ok = ok && strength (x, 2.0 * hz, 100.0, 400.0) / strength (x, hz, 100.0, 400.0) < 0.1 && strength (x, 2.0 * hz, 1600.0, 1900.0) / strength (x, hz, 1600.0, 1900.0) > 0.3;
            // Louder is brighter on bell, reed and pluck; on organ and pad the velocity is level alone.
            auto upper = [&] (int shape, int velocity, double harmonic)
            {
                const auto y = heard (sounding (shape, 5700.0, 600.0, 0.5, velocity), 0.6);
                return strength (y, harmonic * hz, 5.0, 305.0) / std::max (1.0e-12, strength (y, hz, 5.0, 305.0));
            };
            // (The bell's partials come and go with the depth of the bending, so its far ones are weighed against its near ones.)
            auto farBell = [&] (int velocity)
            {
                const auto y = heard (sounding (SynthNote::bell, 5700.0, 600.0, 0.5, velocity), 0.6);
                return (strength (y, 3.8 * hz, 5.0, 305.0) + strength (y, 5.2 * hz, 5.0, 305.0) + strength (y, 6.6 * hz, 5.0, 305.0))
                       / std::max (1.0e-12, strength (y, hz, 5.0, 305.0) + strength (y, 2.4 * hz, 5.0, 305.0));
            };
            ok = ok && farBell (120) > 1.3 * farBell (40) && upper (SynthNote::reed, 120, 2.0) > 1.3 * upper (SynthNote::reed, 40, 2.0)
                    && upper (SynthNote::pluck, 120, 3.0) > 1.3 * upper (SynthNote::pluck, 40, 3.0)
                    && std::abs (upper (SynthNote::organ, 120, 2.0) / upper (SynthNote::organ, 40, 2.0) - 1.0) < 0.02;
            checkRow (ok, "Slot 3 is the colour of a sound, from 0 to 1: without a curve it is 0.25 (the same sound, sample for sample), and a curve moves it along the note. "
                          "On bell, reed and pluck a louder note is also brighter; on organ and pad the velocity is the level alone, as on the waves");
        }

        // --- Level, the high notes, and a sound entered in the middle ---
        {
            // No sound is louder than the sine at its loudest, and none is much softer when it holds.
            const double sineLoud = loudness (heard (sounding (SynthNote::sine, 5700.0, 1000.0), 1.0), 400.0, 900.0);
            const float sinePeak = peakBetween (heard (sounding (SynthNote::sine, 5700.0, 1000.0), 1.0), 0.0, 1000.0);
            bool ok = true;
            for (int shape : sounds)
                for (double colour : { 0.0, 0.25, 1.0 })
                {
                    const auto x = heard (sounding (shape, 5700.0, 1000.0, colour), 1.0);
                    ok = ok && peakBetween (x, 0.0, 1000.0) < 2.2f * sinePeak && loudness (x, 0.0, 400.0) < 1.25 * sineLoud;
                    if (shape == SynthNote::reed || shape == SynthNote::organ) ok = ok && std::abs (loudness (x, 400.0, 900.0) / sineLoud - 1.0) < 0.06;
                }
            // A very high note: the bending is held back, so nothing lies between the partials (no false tones folded back).
            const double top = maket::Synth::frequencyOf (10500.0, 442.0);         // about 3.5 kHz
            for (int shape : { (int) SynthNote::reed, (int) SynthNote::organ, (int) SynthNote::pluck })
            {
                const auto x = heard (sounding (shape, 10500.0, 600.0, 1.0, 127), 0.6);
                ok = ok && strength (x, 1.37 * top, 100.0, 500.0) < 0.004 * strength (x, top, 100.0, 500.0) && strength (x, 0.61 * top, 100.0, 500.0) < 0.004 * strength (x, top, 100.0, 500.0);
            }
            // Entered one second into a bell: it rings on from there, softer than a bell that is struck, and is not struck again.
            auto late = sounding (SynthNote::bell, 5700.0, 1000.0, 0.6);
            late.elapsed = 1000.0;
            const auto struck = heard (sounding (SynthNote::bell, 5700.0, 2000.0, 0.6), 2.0), entered = heard (late, 1.0);
            ok = ok && std::abs (loudness (entered, 100.0, 600.0) / loudness (struck, 1100.0, 1600.0) - 1.0) < 0.05 && loudness (entered, 100.0, 600.0) < 0.8 * loudness (struck, 100.0, 600.0);
            checkRow (ok, "No sound peaks much over the sine or is louder than it, and reed and organ are as loud as the sine while they hold. A very high note keeps clean: "
                          "the bending is held back so that no partial folds back as a false tone. A bell entered in its middle (play from there) rings on from that moment "
                          "and is not struck again");
        }

        // --- From the roll: slot 1 names the sound and lasts, slot 3 is its colour; and a project to listen to ---
        {
            const auto folder = temp.getChildFile ("written by Maket");
            const auto projectFolder = folder.getChildFile ("Synth sounds by Maket");
            projectFolder.deleteRecursively();
            folder.createDirectory();
            maket::Project project;
            juce::String first, second;
            maket::Roll one, two;
            juce::StringArray remarks;
            const auto& names = SynthNote::shapeNames();
            bool ok = maket::Project::create (projectFolder, 48000.0, 442.0, project).wasOk()
                      && project.newRoll ("The ten sounds", { { "synth", "G" } }, VoiceEngine::synth, first).wasOk() && project.loadRoll (first, one, remarks).wasOk()
                      && project.newRoll ("Their colours", { { "synth", "G" } }, VoiceEngine::synth, second).wasOk() && project.loadRoll (second, two, remarks).wasOk();
            auto word = [] (maket::Note& note, const juce::String& text)
            {
                maket::SlotValue slot;
                slot.number = 1;
                slot.content.items.push_back (maket::Llll::makeSymbol (text));
                note.slots.insert (note.slots.begin(), slot);
            };
            if (ok)
            {
                // "The ten sounds": each sound twice, the name on the first note only (a sound lasts until another is named).
                for (int i = 0; i < names.size(); ++i)
                    for (int k = 0; k < 2; ++k)
                    {
                        maket::Chord chord;
                        chord.onset = i * 3000.0 + k * 1400.0;
                        maket::Note note;
                        note.cents = k == 0 ? 6000.0 : 6700.0;
                        note.duration = 1200.0;
                        note.velocity = 100;
                        if (k == 0) word (note, names[i]);
                        chord.notes.push_back (note);
                        one.voices[0].chords.push_back (chord);
                    }
                // "Their colours": each of the five sounds on one long note, its colour going from 0 to 1 (bell and pluck: three notes, at 0, 0.5 and 1).
                double onset = 0.0;
                for (int shape = SynthNote::bell; shape <= SynthNote::pad; ++shape)
                {
                    const bool rings = shape == SynthNote::bell || shape == SynthNote::pluck;
                    for (int k = 0; k < (rings ? 3 : 1); ++k)
                    {
                        maket::Chord chord;
                        chord.onset = onset;
                        maket::Note note;
                        note.cents = 5700.0;
                        note.duration = rings ? 2500.0 : 6000.0;
                        note.velocity = 100;
                        if (k == 0) word (note, names[shape]);
                        if (rings) maket::curves::setPoints (note, 3, { { 0.0, 0.5 * k, 0.0 } });
                        else maket::curves::setPoints (note, 3, { { 0.0, 0.0, 0.0 }, { 5500.0, 1.0, 0.0 } });
                        chord.notes.push_back (note);
                        two.voices[0].chords.push_back (chord);
                        onset += note.duration + 500.0;
                    }
                }
                ok = project.saveRoll (first, one).wasOk() && project.saveRoll (second, two).wasOk();
            }
            // Read again from the project and made into the synth's notes, as Play does.
            maket::Roll again, colours;
            ok = ok && project.loadRoll (first, again, remarks).wasOk() && project.loadRoll (second, colours, remarks).wasOk();
            const std::vector<VoiceEngine> engines { VoiceEngine::synth };
            const auto notes = ok ? maket::playing::synthNotesForPass (maket::playing::prepare (again, engines), 0.0, forever) : std::vector<SynthNote>();
            ok = ok && (int) notes.size() == 2 * names.size();
            for (int i = 0; ok && i < names.size(); ++i)
                ok = notes[(size_t) (2 * i)].shape == i && notes[(size_t) (2 * i + 1)].shape == i && notes[(size_t) (2 * i)].morph.empty();        // the second note has the sound of the first
            const auto coloured = ok ? maket::playing::synthNotesForPass (maket::playing::prepare (colours, engines), 0.0, forever) : std::vector<SynthNote>();
            ok = ok && coloured.size() == 9 && coloured[0].shape == SynthNote::bell && coloured[2].shape == SynthNote::bell && std::abs (coloured[2].morph[0].value - 1.0) < 1.0e-9
                    && coloured[3].shape == SynthNote::reed && coloured[3].morph.size() == 2 && std::abs (coloured[3].morph[1].value - 1.0) < 1.0e-9
                    && coloured[8].shape == SynthNote::pad;
            // A pass from the middle of a bell: the note says how much of it went before.
            const auto middle = ok ? maket::playing::synthNotesForPass (maket::playing::prepare (colours, engines), 1000.0, forever) : std::vector<SynthNote>();
            ok = ok && ! middle.empty() && middle[0].shape == SynthNote::bell && std::abs (middle[0].elapsed - 1000.0) < 1.0e-9 && std::abs (middle[0].start - 1000.0) < 1.0e-9
                    && std::abs (coloured[0].elapsed) < 1.0e-9;
            // The names a synth voice offers for slot 1 are these ten; and the whole project renders without passing full scale.
            const auto all = rendered (notes, 31.0, 512, 442.0, -18.0);
            ok = ok && peakBetween (all, 0.0, 31000.0) < 0.5f && peakBetween (all, 15000.0, 16000.0) > 0.01f && peakBetween (all, 27000.0, 28500.0) > 0.01f;
            checkRow (ok, "From the roll: slot 1 names a sound and it lasts until another is named, slot 3 is its colour, and a pass from the middle of a note tells the synth "
                          "how much of it went before. Two snippets to listen to are left in `Temp/written by Maket/Synth sounds by Maket`: \"The ten sounds\" "
                          "(each wave and sound on two notes) and \"Their colours\" (each sound with its colour from 0 to 1)");
        }
    }

    line();
}
