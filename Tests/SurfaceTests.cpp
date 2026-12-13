// SurfaceTests.cpp — stage 3d: the build surface and its engine.
//
// Surfaces are made here with sounds whose every sample is known (a steady
// level, a count, a tone), turned into arrangements and played into memory.

#include <JuceHeader.h>
#include <cmath>
#include <map>
#include <vector>

#include "TestReport.h"
#include "../Source/Model/Project.h"
#include "../Source/Model/Surface.h"
#include "../Source/Sound/SurfaceEngine.h"
#include "../Source/Engine/SurfaceNotes.h"
#include "../Source/Engine/Playing.h"
#include "../Source/Engine/Transport.h"
#include "../Source/Engine/OscScheduler.h"
#include "../Source/Formats/BachRoll.h"
#include "../Source/Formats/LlllText.h"
#include <limits>

using namespace testreport;
using maket::Surface;

namespace
{
    const double rate = 48000.0;

    std::shared_ptr<const maket::Sound> made (int channels, int length, const std::function<float (int channel, int index)>& value)
    {
        auto s = std::make_shared<maket::Sound>();
        s->sampleRate = rate;
        s->samples.setSize (channels, length);
        for (int c = 0; c < channels; ++c)
            for (int i = 0; i < length; ++i) s->samples.setSample (c, i, value (c, i));
        return s;
    }

    struct Played { std::vector<float> left, right; };

    Played play (maket::SurfaceEngine& engine, double seconds, double deviceRate = rate, int block = 512)
    {
        Played p;
        const size_t total = (size_t) std::llround (seconds * deviceRate);
        p.left.assign (total, 0.0f);
        p.right.assign (total, 0.0f);
        for (size_t done = 0; done < total; done += (size_t) block)
            engine.render (p.left.data() + done, p.right.data() + done, (int) std::min ((size_t) block, total - done), deviceRate);
        return p;
    }
}

void testSurface (const juce::File& work, const juce::File& temp)
{
    line ("## 15. The build surface and its engine (stage 3d)");
    line();
    line ("Blocks of sound on tracks, played many at once. The sounds here are made by the test program, so that every sample that should come out is known.");
    line();
    line ("| Check | Passed |");
    line ("| --- | --- |");

    // Three sounds: one that counts (sample i holds i / 100000), a steady level, a tone.
    std::map<juce::String, std::shared_ptr<const maket::Sound>> sounds;
    sounds["count"] = made (2, 48000, [] (int c, int i) { return (c == 0 ? 1.0f : -1.0f) * (float) i / 100000.0f; });
    sounds["steady"] = made (1, 96000, [] (int, int) { return 0.5f; });
    sounds["tone"] = made (1, 96000, [] (int, int i) { return (float) (0.5 * std::sin (2.0 * 3.14159265358979323846 * 1000.0 * i / rate)); });
    const auto soundOf = [&sounds] (const juce::String& id) { const auto f = sounds.find (id); return f != sounds.end() ? f->second : std::shared_ptr<const maket::Sound>(); };

    // --- The surface as a file ---
    {
        Surface s;
        const auto id1 = s.addTrack().id;       // (the id is taken at once: the next addTrack may move the list)
        const auto id2 = s.addTrack().id;
        s.tracks[0].name = "Strings"; s.tracks[0].gainDb = -3.5; s.tracks[0].pan = -0.25; s.tracks[1].solo = true;
        auto& p = s.addPlacement ("count", id1, 1500.0, 1000.0);
        p.offset = 100.0; p.length = 300.0; p.gainDb = -6.0; p.fadeIn = 20.0; p.fadeOut = 50.0;
        s.addPlacement ("tone", id2, 0.0, 2000.0);

        Surface back;
        bool ok = Surface::fromJson (s.toJson(), back).wasOk() && back.toJson() == s.toJson() && back.tracks.size() == 2 && back.placements.size() == 2
                  && back.tracks[0].name == "Strings" && back.tracks[1].solo && std::abs (back.placements[0].offset - 100.0) < 1.0e-9
                  && std::abs (back.length() - 2000.0) < 1.0e-9 && id1 != id2 && back.placements[0].id != back.placements[1].id;

        // In a project: kept in Surfaces/main.json; a project that has none gives an empty one.
        const auto folder = work.getChildFile ("surface test project");
        folder.deleteRecursively();
        maket::Project project;
        Surface none, loaded;
        ok = ok && maket::Project::create (folder, rate, 442.0, project).wasOk() && project.loadSurface (none).wasOk() && none.tracks.empty()
             && project.saveSurface (s).wasOk() && project.loadSurface (loaded).wasOk() && loaded.toJson() == s.toJson();
        folder.deleteRecursively();

        // A track taken away takes its blocks with it; a file that is no surface is refused.
        back.removeTrack (id1);
        Surface wrong;
        // A track added after one was taken away gets a number that no track has ("Track 2" is there: it becomes "Track 3").
        Surface named;
        named.addTrack(); named.addTrack();
        named.removeTrack (named.tracks[0].id);
        ok = ok && named.addTrack().name == "Track 3";
        // Snapping: to the nearest target within reach, else it stays.
        double caught = 0.0;
        ok = ok && juce::exactlyEqual (maket::snapTime (1004.0, { 0.0, 1000.0, 1010.0 }, 8.0, &caught), 1000.0) && juce::exactlyEqual (caught, 1000.0)
                && juce::exactlyEqual (maket::snapTime (1006.0, { 0.0, 1000.0, 1010.0 }, 8.0), 1010.0)
                && juce::exactlyEqual (maket::snapTime (1030.0, { 0.0, 1000.0, 1010.0 }, 8.0, &caught), 1030.0) && caught < 0.0;
        ok = ok && back.tracks.size() == 1 && back.placements.size() == 1 && back.placements[0].snippetId == "tone" && Surface::fromJson ("{ \"x\": 1 }", wrong).failed();
        checkRow (ok, "A surface with two tracks and two blocks is written and read back the same (names, gain, pan, solo; each block's place, part, gain and fades), "
                      "also through a project; a track taken away takes its blocks with it; a new track never gets a name that is in use; a time snaps to the nearest target within reach and stays where none is near");
    }

    // --- One block, sample for sample ---
    {
        Surface s;
        const auto track = s.addTrack().id;
        auto& p = s.addPlacement ("count", track, 1000.0, 1000.0);
        p.offset = 100.0; p.length = 300.0;
        maket::SurfaceEngine engine;
        engine.setArrangement (maket::buildArrangement (s, rate, soundOf));
        engine.play (0.0);
        bool exact = true;
        for (int block : { 512, 37 })
        {
            engine.play (0.0);
            const auto out = play (engine, 1.6, rate, block);
            for (size_t i = 0; exact && i < out.left.size(); ++i)
            {
                const bool inside = i >= 48000 && i < 48000 + 14400;
                const float want = inside ? (float) (4800 + (i - 48000)) / 100000.0f : 0.0f;
                exact = juce::exactlyEqual (out.left[i], want) && juce::exactlyEqual (out.right[i], -want);
            }
        }
        // It plays on a quarter of a second past the last block, then stops by itself.
        const bool stops = ! engine.isPlaying();
        checkRow (exact && stops, "A block at 1 s that uses 300 ms of a sound from 100 ms in: every sample out is that sample of the sound, left and right, in blocks of 512 and of 37; "
                                  "silence before and after; the play ends by itself a quarter of a second after the last block");
    }

    // --- Levels: the block's gain, the track's gain, pan, mute and solo ---
    {
        auto levelOf = [&] (const std::function<void (Surface&)>& change, float& l, float& r)
        {
            Surface s;
            const auto a = s.addTrack().id;
            const auto b = s.addTrack().id;
            s.addPlacement ("steady", a, 0.0, 2000.0);
            s.addPlacement ("steady", b, 0.0, 2000.0).gainDb = -60.0;          // the second track is silent unless the change says otherwise
            change (s);
            maket::SurfaceEngine engine;
            engine.setArrangement (maket::buildArrangement (s, rate, soundOf));
            engine.play (0.0);
            const auto out = play (engine, 0.5);
            l = out.left[12000]; r = out.right[12000];
        };
        float l = 0, r = 0;
        bool ok = true;
        levelOf ([] (Surface&) {}, l, r);                                                   ok = ok && std::abs (l - 0.5f) < 1.0e-6f && std::abs (r - 0.5f) < 1.0e-6f;
        levelOf ([] (Surface& s) { s.placements[0].gainDb = -6.0206; }, l, r);              ok = ok && std::abs (l - 0.25f) < 1.0e-5f;
        levelOf ([] (Surface& s) { s.tracks[0].gainDb = 6.0206; }, l, r);                   ok = ok && std::abs (l - 1.0f) < 1.0e-4f;
        levelOf ([] (Surface& s) { s.tracks[0].pan = -1.0; }, l, r);                        ok = ok && std::abs (l - 0.5f) < 1.0e-6f && std::abs (r) < 1.0e-9f;
        levelOf ([] (Surface& s) { s.tracks[0].pan = 0.5; }, l, r);                         ok = ok && std::abs (l - 0.25f) < 1.0e-6f && std::abs (r - 0.5f) < 1.0e-6f;
        levelOf ([] (Surface& s) { s.tracks[0].mute = true; }, l, r);                       ok = ok && std::abs (l) < 1.0e-9f;
        levelOf ([] (Surface& s) { s.tracks[1].solo = true; }, l, r);                       ok = ok && std::abs (l) < 1.0e-9f;
        levelOf ([] (Surface& s) { s.tracks[0].solo = true; s.placements[1].gainDb = 0.0; }, l, r);   ok = ok && std::abs (l - 0.5f) < 1.0e-6f;
        levelOf ([] (Surface& s) { s.placements[1].gainDb = 0.0; }, l, r);                  ok = ok && std::abs (l - 1.0f) < 1.0e-6f;      // two tracks add up
        checkRow (ok, "Levels: a sound of one channel goes to both sides at its own level; a block at -6 dB is half; a track at +6 dB is double; pan hard left silences the right, "
                      "pan half right halves the left; a muted track is silent; with a track on solo only that one sounds; two tracks add up");
    }

    // --- Fades, and the crossing over of two blocks on one track ---
    {
        Surface s;
        const auto a = s.addTrack().id;
        auto& p = s.addPlacement ("steady", a, 0.0, 1000.0);
        p.fadeIn = 100.0; p.fadeOut = 200.0;
        maket::SurfaceEngine engine;
        engine.setArrangement (maket::buildArrangement (s, rate, soundOf));
        engine.play (0.0);
        auto out = play (engine, 1.1);
        const bool own = std::abs (out.left[2400] - 0.25f) < 2.0e-4f && std::abs (out.left[24000] - 0.5f) < 1.0e-6f
                         && std::abs (out.left[48000 - 4800] - 0.25f) < 2.0e-4f && std::abs (out.left[48000 - 1]) < 1.0e-4f;

        // Two blocks on one track, the second beginning 200 ms before the first ends.
        Surface x;
        const auto t = x.addTrack().id;
        x.addPlacement ("steady", t, 0.0, 1000.0);
        x.addPlacement ("steady", t, 800.0, 1000.0);
        const auto crossing = maket::buildArrangement (x, rate, soundOf);
        engine.setArrangement (crossing);
        engine.play (0.0);
        out = play (engine, 1.9);
        // At equal power: in the middle each is at 0.7071, and the squares of the two levels always add up to one.
        bool power = crossing->clips.size() == 2;
        for (int i = 0; power && i <= 9600; i += 480)
        {
            const double first = crossing->clips[0].fadeAt (38400.0 + i), second = crossing->clips[1].fadeAt ((double) i);
            power = std::abs (first * first + second * second - 1.0) < 1.0e-9;
        }
        const bool crossed = power && std::abs (out.left[24000] - 0.5f) < 1.0e-6f && std::abs (out.left[38400 + 4800] - 0.5f * 1.41421356f) < 1.0e-4f
                             && std::abs (out.left[72000] - 0.5f) < 1.0e-6f;

        // On two tracks they do not cross over: they add up.
        Surface y;
        const auto t1 = y.addTrack().id;
        const auto t2 = y.addTrack().id;
        y.addPlacement ("steady", t1, 0.0, 1000.0);
        y.addPlacement ("steady", t2, 800.0, 1000.0);
        engine.setArrangement (maket::buildArrangement (y, rate, soundOf));
        engine.play (0.0);
        out = play (engine, 1.0);
        checkRow (own && crossed && std::abs (out.left[38400 + 4800] - 1.0f) < 1.0e-6f,
                  "A block's own fades run in a straight line (half way up at half the fade). Two blocks on one track that overlap by 200 ms cross over at equal power: "
                  "the earlier goes out as the later comes in, each at 0.707 in the middle; on two tracks they simply add up");
    }

    // --- Loop, stop, a change while it plays, another device rate ---
    {
        Surface s;
        const auto a = s.addTrack().id;
        s.addPlacement ("tone", a, 0.0, 2000.0);
        maket::SurfaceEngine engine;
        engine.setArrangement (maket::buildArrangement (s, rate, soundOf));

        engine.play (0.0, true, 500.0, 700.0);
        auto out = play (engine, 1.5);
        float jump = 0.0f;
        for (size_t i = 1; i < out.left.size(); ++i) jump = std::max (jump, std::abs (out.left[i] - out.left[i - 1]));
        const bool looped = engine.isPlaying() && engine.positionMs() >= 500.0 && engine.positionMs() < 700.0 && jump < 0.08f;

        engine.stop();
        out = play (engine, 0.1);
        float after = 0.0f;
        for (size_t i = 400; i < out.left.size(); ++i) after = std::max (after, std::abs (out.left[i]));
        const bool stopped = ! engine.isPlaying() && juce::exactlyEqual (after, 0.0f);

        // The track is muted while it plays: heard at once.
        engine.play (0.0);
        play (engine, 0.2);
        s.tracks[0].mute = true;
        engine.setArrangement (maket::buildArrangement (s, rate, soundOf));
        out = play (engine, 0.1);
        float muted = 0.0f;
        for (float v : out.left) muted = std::max (muted, std::abs (v));
        s.tracks[0].mute = false;

        // Through a device at 96 kHz the tone is the tone.
        engine.setArrangement (maket::buildArrangement (s, rate, soundOf));
        engine.play (0.0);
        out = play (engine, 1.0, 96000.0);
        double signal = 0.0, error = 0.0;
        for (size_t i = 4000; i + 4000 < out.left.size(); ++i)
        {
            const double want = 0.5 * std::sin (2.0 * 3.14159265358979323846 * 1000.0 * (double) i / 96000.0);
            signal += want * want;
            error += (out.left[i] - want) * (out.left[i] - want);
        }
        const double clean = 10.0 * std::log10 (signal / std::max (error, 1.0e-30));
        checkRow (looped && stopped && juce::exactlyEqual (muted, 0.0f) && clean > 85.0,
                  "A loop of 200 ms goes round without a click; Stop ends in silence; a track muted while it plays falls silent at once; through a device at 96 kHz a tone "
                  "comes out as it is (" + juce::String (juce::roundToInt (clean)) + " dB clean)");
    }

    // --- Stage 3e: a start for a moment on the clock ---
    {
        Surface s;
        const auto track = s.addTrack().id;
        s.addPlacement ("count", track, 0.0, 1000.0);
        maket::SurfaceEngine engine;
        engine.setArrangement (maket::buildArrangement (s, rate, soundOf));
        // The device says for every block of 512 when it is heard; the first at 5000 ms on the clock.
        auto playClocked = [&engine] (double seconds)
        {
            Played p;
            const size_t total = (size_t) std::llround (seconds * rate);
            p.left.assign (total, 0.0f); p.right.assign (total, 0.0f);
            for (size_t done = 0; done < total; done += 512)
                engine.render (p.left.data() + done, p.right.data() + done, (int) std::min ((size_t) 512, total - done), rate, 5000.0 + (double) done * 1000.0 / rate);
            return p;
        };
        // The place 100 ms is to be heard at 5100 ms: that is sample 4800 of what comes out.
        engine.playAt (100.0, 5100.0);
        auto out = playClocked (0.5);
        bool silentBefore = true;
        for (size_t i = 0; i < 4800; ++i) silentBefore = silentBefore && juce::exactlyEqual (out.left[i], 0.0f);
        bool onTime = silentBefore && ! juce::exactlyEqual (out.left[4802], 0.0f);
        for (size_t i = 4800 + 480; onTime && i < 4800 + 4800; ++i) onTime = juce::exactlyEqual (out.left[i], (float) (4800 + (i - 4800)) / 100000.0f);
        // A moment that has already passed (10 ms before the first block): it begins that much further on.
        engine.playAt (100.0, 4990.0);
        out = playClocked (0.2);
        bool late = true;
        for (size_t i = 480; late && i < 4800; ++i) late = juce::exactlyEqual (out.left[i], (float) (4800 + 480 + i) / 100000.0f);
        // A stop before the moment has come: nothing sounds.
        engine.playAt (100.0, 9000.0);
        const bool waits = engine.isPlaying();
        out = playClocked (0.1);
        engine.stop();
        out = playClocked (0.1);
        float any = 0.0f;
        for (float v : out.left) any = std::max (any, std::abs (v));
        // The play does not end before the notes do: the length given for them counts.
        const auto longer = maket::buildArrangement (s, rate, soundOf, 5000.0);
        checkRow (onTime && late && waits && ! engine.isPlaying() && juce::exactlyEqual (any, 0.0f) && std::abs (longer->length - 240000.0) < 0.5,
                  "A start for a moment on the clock: the sound's first sample comes out at the very sample that is heard at that moment, silence before it; "
                  "when the moment has passed it begins that much further on; a stop before the moment leaves silence");
    }

    // --- Stage 3e: the project's voices for the ePlayer ---
    {
        auto technique = [] (maket::Note n) { maket::SlotValue slot; slot.number = 1; maket::readLlllText ("ordinario", slot.content); n.slots.push_back (slot); return n; };
        auto noteAt = [] (maket::Voice& v, double onset, maket::Note n, int chordFlags = 0) { maket::Chord c; c.onset = onset; c.flags = chordFlags; c.notes.push_back (n); v.chords.push_back (c); };
        auto plain = [] (double cents, double duration) { maket::Note n; n.cents = cents; n.duration = duration; n.velocity = 80; return n; };

        // Roll A: Flute (conTimbre), a voice without a name (synth). Roll B: Cello (conTimbre, its note solo), Flute.
        auto a = std::make_shared<maket::Roll>();
        a->voices.resize (2);
        a->voices[0].name = "Flute";
        noteAt (a->voices[0], 0.0, technique (plain (7200.0, 1000.0)));
        noteAt (a->voices[0], 2000.0, technique (plain (7400.0, 500.0)));
        noteAt (a->voices[1], 500.0, plain (6000.0, 300.0));
        auto b = std::make_shared<maket::Roll>();
        b->voices.resize (2);
        b->voices[0].name = "Cello";
        b->voices[1].name = "Flute";
        noteAt (b->voices[0], 0.0, technique (plain (4800.0, 400.0)), maket::flagSolo);
        noteAt (b->voices[1], 100.0, technique (plain (7900.0, 200.0)));

        // (A roll's file carries the voices' names in its header.)
        auto header = [] (maket::Roll& roll, const char* clefs, const char* names)
        {
            for (const char* text : { clefs, names })
            {
                maket::HeaderEntry entry;
                maket::Llll all;
                maket::readLlllText (text, all);
                entry.content = all.size() == 1 && all[0].isList() ? all[0] : all;
                entry.name = entry.content.head();
                roll.header.push_back (entry);
            }
        };
        header (*a, "[ clefs G G ]", "[ voicenames Flute [ ] ]");
        header (*b, "[ clefs F G ]", "[ voicenames Cello Flute ]");

        // The list of voices: a roll's conTimbre voices in their order, counted 1, 2, 3; a later roll adds new names at the end.
        // (Stage 7h: a project's first roll counts its conTimbre voices only. Before, its voices were listed by their place,
        // so a nameless voice in front left an empty line and the flute played on voice 2.)
        juce::StringArray list;
        maket::Project::addVoicesOf (*a, list);
        bool ok = list.size() == 1 && list[0] == "Flute";
        list.clear();
        maket::Roll c = *a;
        std::swap (c.voices[0], c.voices[1]);
        maket::Project::addVoicesOf (c, list);
        ok = ok && list.size() == 1 && list[0] == "Flute";      // (the nameless voice in front takes no number)
        list.clear();
        list.add ({});                                          // a list from before with an empty first line stays as it is
        list.add ("Flute");
        maket::Project::addVoicesOf (*b, list);
        ok = ok && list.size() == 3 && list[0].isEmpty() && list[1] == "Flute" && list[2] == "Cello";
        // A later roll's voice that plays on the synth (a name, but no technique) gets no number.
        maket::Roll d;
        d.voices.resize (2);
        d.voices[0].name = "Sines";
        d.voices[1].name = "Harp";
        noteAt (d.voices[0], 0.0, plain (6000.0, 100.0));
        noteAt (d.voices[1], 0.0, technique (plain (6000.0, 100.0)));
        maket::Project::addVoicesOf (d, list);
        ok = ok && list.size() == 4 && list[3] == "Harp";

        // In a project: learnt at import, kept in project.json, changed by hand, made again for a project that has none.
        const auto folder = work.getChildFile ("voices test project");
        folder.deleteRecursively();
        const auto fileA = work.getChildFile ("voices roll a.txt"), fileB = work.getChildFile ("voices roll b.txt");
        maket::Project project, again, old;
        juce::String idA, idB;
        juce::StringArray remarks;
        ok = ok && maket::writeBachRollFile (fileA, *a).wasOk() && maket::writeBachRollFile (fileB, *b).wasOk()
                && maket::Project::create (folder, rate, 442.0, project).wasOk() && project.getVoices().isEmpty()
                && project.importRoll (fileA, idA, remarks).wasOk() && project.importRoll (fileB, idB, remarks).wasOk()
                && project.getVoices() == juce::StringArray ({ "Flute", "Cello" }) && project.voiceNumber ("Cello") == 2 && project.voiceNumber ("Harp") == 0 && project.voiceNumber ("") == 0
                && project.setVoices ({ "Flute", "", "Cello", "" }).wasOk()
                && maket::Project::open (folder, again, remarks).wasOk() && again.getVoices() == juce::StringArray ({ "Flute", "", "Cello" }) && again.voiceNumber ("Cello") == 3;
        {
            auto parsed = juce::JSON::parse (folder.getChildFile ("project.json").loadFileAsString());
            if (auto* object = parsed.getDynamicObject()) object->removeProperty ("voices");
            folder.getChildFile ("project.json").replaceWithText (juce::JSON::toString (parsed));
            ok = ok && maket::Project::open (folder, old, remarks).wasOk() && old.getVoices() == juce::StringArray ({ "Flute", "Cello" })
                    && folder.getChildFile ("project.json").loadFileAsString().contains ("\"voices\"");
        }
        folder.deleteRecursively();
        fileA.deleteFile(); fileB.deleteFile();
        checkRow (ok, "The project's voices for the ePlayer: every roll adds the names of its conTimbre voices that are new, so the first roll's conTimbre voices count 1, 2, 3 "
                      "(stage 7h; a list from before, with its numbers by place, stays as it is); "
                      "learnt at import, kept in project.json, changed by hand, and made from its rolls for a project that has no list yet");

        // --- Stage 3e: note blocks as one roll ---
        // A whole at 10 s; B's first second at 11 s; A from 500 ms for one second at 20 s.
        const juce::StringArray table { "Flute", "", "Cello" };
        const auto made = maket::rollOfNoteBlocks ({ { a, 10000.0, 0.0, 3000.0, {} }, { b, 11000.0, 0.0, 1000.0, {} }, { a, 20000.0, 500.0, 1000.0, {} } }, table);
        auto onsets = [&made] (size_t voice) { juce::String text; for (const auto& ch : made.roll.voices[voice].chords) text << juce::String (ch.onset, 0) << " "; return text.trim(); };
        bool notes = made.roll.voices.size() == 5 && made.engines.size() == 5 && made.engines[3] == maket::playing::VoiceEngine::synth
                     && made.engines[4] == maket::playing::VoiceEngine::soundfont && made.roll.voices[4].chords.empty()      // (stage 4g.2: the soundfonts' voice)
                     && onsets (0) == "10000 12000 20000" && onsets (1).isEmpty() && onsets (2) == "11000" && onsets (3) == "10500 20000"
                     && made.conTimbreNotes == 4 && made.synthNotes == 2 && made.unknownVoices.isEmpty();
        // The note cut at the block's start plays its remainder (500 of its 1000 ms); B's flute note is not solo and does not play;
        // B's solo did not silence A.
        notes = notes && std::abs (made.roll.voices[0].chords[2].notes[0].duration - 500.0) < 1.0e-6;
        // As commands: the flute on the ePlayer's voice 1, the cello on voice 3, at the surface's times.
        int used = 0;
        const auto prepared = maket::playing::prepare (made.roll, made.engines);
        const auto messages = maket::playing::messagesForPass (prepared, 0.0, std::numeric_limits<double>::max(), 1, used);
        juce::String sent;
        for (const auto& m : messages)
            if (m.message.address == "ctnote") sent << juce::String (m.time, 0) << ":v" << m.message.arguments[0].integer << " ";
        notes = notes && sent.trim() == "10000:v1 11000:v3 12000:v1 20000:v1" && used == 4
                && maket::playing::synthNotesForPass (prepared, 0.0, std::numeric_limits<double>::max()).size() == 2;
        // A voice the list does not have does not play, and is named.
        const auto without = maket::rollOfNoteBlocks ({ { b, 0.0, 0.0, 1000.0, {} } }, { "Flute" });
        notes = notes && without.unknownVoices == juce::StringArray ({ "Cello" }) && without.conTimbreNotes == 0;
        checkRow (notes, "Note blocks as one roll: a voice plays on the ePlayer voice that carries its name in the project's list, whichever snippet it comes from "
                         "(flute on voice 1, cello on voice 3); notes of the synth go to one voice of their own; times are the surface's; a block that uses a part of its roll "
                         "plays the remainder of a note sounding at its start; a solo inside one snippet does not silence another; a voice the list lacks is named and does not play");

        // --- Stage 3f: one project, one orchestra: a roll in the library plays by the list too ---
        {
            // Roll B by itself: Cello at place 1, Flute at place 2 (the Flute's note is not solo: for this check the solo is taken off).
            maket::Roll alone = *b;
            alone.voices[0].chords[0].flags = 0;
            maket::Marker command;
            command.position = 300.0;
            maket::readLlllText ("cpe test", command.names);
            alone.markers.push_back (command);

            auto voicesOf = [] (maket::Transport& t)
            {
                const auto pass = t.nextPass (nullptr, 0.0, 100000.0);
                juce::String text;
                for (const auto& m : pass.messages)
                    if (m.message.address == "ctnote") text << "v" << m.message.arguments[0].integer << " ";
                    else if (m.message.address == "test") text << "cpe@" << juce::String (m.time, 0) << " ";
                return text.trim();
            };
            maket::OscScheduler scheduler;
            maket::Transport byPlace (scheduler, 9), byName (scheduler, 9), tagged (scheduler, 9), lacking (scheduler, 9);
            byPlace.setRoll (alone);
            byName.setRoll (alone);
            byName.setVoiceTable ({ "Flute", "", "Cello" });
            // The choice made by a voice's tag holds by name as well: the Flute set to the synth sends no command.
            tagged.setRoll (alone);
            tagged.setEngines ({ maket::playing::VoiceEngine::conTimbre, maket::playing::VoiceEngine::synth });
            tagged.setVoiceTable ({ "Flute", "", "Cello" });
            lacking.setRoll (alone);
            lacking.setVoiceTable ({ "Flute" });
            const auto placeText = voicesOf (byPlace), nameText = voicesOf (byName), taggedText = voicesOf (tagged), lackingText = voicesOf (lacking);
            const bool one = placeText == "v1 v2 cpe@300" && nameText == "v3 v1 cpe@300" && byName.unknownVoices().isEmpty()
                             && taggedText == "v3 cpe@300" && lackingText == "v1 cpe@300" && lacking.unknownVoices() == juce::StringArray ({ "Cello" });
            if (! one) std::cout << "[" << placeText << "] [" << nameText << "] [" << taggedText << "] [" << lackingText << "] " << lacking.unknownVoices().joinIntoString (",") << std::endl;
            checkRow (one, "One project, one orchestra: without a list a roll's cello and flute play on the ePlayer's voices 1 and 2 (their places in the roll); with the list "
                           "Flute, (none), Cello they play on voices 3 and 1 (the places of their names); a voice set to the synth by its tag sends no command; "
                           "a voice the list lacks is named; a `cpe` marker is sent either way");
        }
    }

    // --- Stage 3f: material for the closing tests, written as two projects ---
    {
        const auto folder = temp.getChildFile ("written by Maket");
        const auto rollFile = folder.getChildFile ("Synth and conTimbre by Maket.txt");        // written in section 10: a plucked cello and the synth at 1 to 8 s, held from 10 s
        juce::StringArray remarks;

        auto writeWav = [] (const juce::File& file, const juce::AudioBuffer<float>& samples)
        {
            file.deleteFile();
            std::unique_ptr<juce::OutputStream> stream = file.createOutputStream();
            if (stream == nullptr) return false;
            juce::WavAudioFormat wav;
            auto writer = wav.createWriterFor (stream, juce::AudioFormatWriterOptions().withSampleRate (rate).withNumChannels (samples.getNumChannels()).withBitsPerSample (24));
            return writer != nullptr && writer->writeFromAudioSampleBuffer (samples, 0, samples.getNumSamples());
        };

        // 1. The timing project: clicks in a sound file on the very moments of the roll's notes.
        juce::AudioBuffer<float> clicks (1, 12 * 48000);
        clicks.clear();
        for (double at : { 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 10.0 })
            for (int i = 0; i < 144; ++i)       // 3 ms of 4 kHz, dying away; its first sample on the moment
                clicks.setSample (0, (int) (at * rate) + i, (float) (0.8 * std::exp (-i / 30.0) * std::cos (2.0 * 3.14159265358979323846 * 4000.0 * i / rate)));
        const auto clickFile = folder.getChildFile ("Clicks for Synth and conTimbre by Maket.wav");
        const auto timing = folder.getChildFile ("Timing project by Maket");
        timing.deleteRecursively();
        maket::Project project;
        juce::String rollId, clickId;
        bool ok = folder.isDirectory() && rollFile.existsAsFile() && writeWav (clickFile, clicks)
                  && maket::Project::create (timing, rate, 442.0, project).wasOk()
                  && project.importRoll (rollFile, rollId, remarks).wasOk() && project.importSound (clickFile, clickId, remarks).wasOk();
        if (ok)
        {
            Surface s;
            const auto t1 = s.addTrack().id;
            const auto t2 = s.addTrack().id;
            s.tracks[0].name = "Clicks";
            s.tracks[1].name = "Notes";
            s.addPlacement (clickId, t1, 0.0, project.find (clickId)->length);
            s.addPlacement (rollId, t2, 0.0, project.find (rollId)->length);
            // (Stage 7g: of the roll's three voices only the cello plays on conTimbre, so only it has a line in the ePlayer's list.)
            ok = project.saveSurface (s).wasOk() && project.getVoices().size() == 1 && project.voiceNumber ("cello") == 1;
        }

        // 2. A large surface: 24 tracks, ten minutes, a thousand blocks of six sounds, and the roll ten times.
        const auto large = folder.getChildFile ("Large surface by Maket");
        large.deleteRecursively();
        maket::Project big;
        juce::StringArray soundIds;
        std::vector<double> lengths;
        bool bigOk = ok && maket::Project::create (large, rate, 442.0, big).wasOk();
        for (int n = 0; bigOk && n < 6; ++n)
        {
            // A tone that swells and dies, each sound at its own pitch and length (3 to 13 s); stereo, the two sides a little apart.
            const double seconds = 3.0 + 2.0 * n, pitch = 110.0 * std::pow (2.0, n * 5.0 / 12.0);
            juce::AudioBuffer<float> tone (2, (int) (seconds * rate));
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < tone.getNumSamples(); ++i)
                {
                    const double t = i / rate, shape = std::sin (3.14159265358979323846 * t / seconds);
                    tone.setSample (c, i, (float) (0.12 * shape * shape * std::sin (2.0 * 3.14159265358979323846 * pitch * (1.0 + 0.002 * c) * t)));
                }
            const auto file = folder.getChildFile ("Tone " + juce::String (n + 1) + " by Maket.wav");
            juce::String id;
            bigOk = writeWav (file, tone) && big.importSound (file, id, remarks).wasOk();
            file.deleteFile();          // (the project holds its own copy)
            soundIds.add (id);
            lengths.push_back (seconds * 1000.0);
        }
        Surface bigSurface;
        int blocks = 0;
        double buildMs = 0.0, share = 0.0;
        if (bigOk)
        {
            juce::String bigRoll;
            bigOk = big.importRoll (rollFile, bigRoll, remarks).wasOk();
            juce::Random random (20261129);
            for (int t = 0; t < 24; ++t)
            {
                const auto id = bigSurface.addTrack().id;
                bigSurface.tracks.back().pan = (t % 7 - 3) / 3.0;
                bigSurface.tracks.back().gainDb = -6.0;
                double at = random.nextDouble() * 4000.0;
                while (at < 600000.0)
                {
                    const int which = random.nextInt (6);
                    auto& p = bigSurface.addPlacement (soundIds[which], id, at, lengths[(size_t) which]);
                    p.offset = std::floor (random.nextDouble() * lengths[(size_t) which] * 0.3);
                    p.length = std::floor ((lengths[(size_t) which] - p.offset) * (0.5 + 0.5 * random.nextDouble()));
                    p.fadeIn = 50.0; p.fadeOut = 200.0;
                    p.gainDb = -std::floor (random.nextDouble() * 6.0);
                    at = p.end() + (random.nextDouble() - 0.25) * 6000.0;      // a gap, or an overlap that crosses over
                }
            }
            const auto notesTrack = bigSurface.addTrack().id;
            bigSurface.tracks.back().name = "Notes";
            for (int i = 0; i < 10; ++i) bigSurface.addPlacement (bigRoll, notesTrack, 60000.0 * i, big.find (bigRoll)->length);
            blocks = (int) bigSurface.placements.size();
            bigOk = bigOk && big.saveSurface (bigSurface).wasOk();

            // How long it takes to make it ready, and to play it.
            std::map<juce::String, std::shared_ptr<const maket::Sound>> held;
            for (const auto& id : soundIds)
            {
                auto sound = std::make_shared<maket::Sound>();
                bigOk = bigOk && maket::readSoundFile (big.soundFile (id), *sound).wasOk();
                held[id] = sound;
            }
            const auto bigSoundOf = [&held] (const juce::String& id) { const auto f = held.find (id); return f != held.end() ? f->second : std::shared_ptr<const maket::Sound>(); };
            const double before = juce::Time::getMillisecondCounterHiRes();
            const auto arrangement = maket::buildArrangement (bigSurface, rate, bigSoundOf);
            buildMs = juce::Time::getMillisecondCounterHiRes() - before;
            maket::SurfaceEngine engine;
            engine.setArrangement (arrangement);
            engine.play (120000.0);
            const double started = juce::Time::getMillisecondCounterHiRes();
            play (engine, 10.0);
            share = (juce::Time::getMillisecondCounterHiRes() - started) / 10000.0 * 100.0;
            bigOk = bigOk && blocks > 900 && arrangement->clips.size() + 10 == (size_t) blocks;
        }
        checkRow (ok && bigOk && buildMs < 200.0 && share < 50.0,
                  "Two projects are written into `Temp/written by Maket`: **Timing project by Maket** (a sound with clicks on the very moments of the roll's notes, "
                  "sound and roll both at the start of the surface) and **Large surface by Maket** (25 tracks, ten minutes, " + juce::String (blocks)
                  + " blocks). The large one is made ready to play in " + juce::String (buildMs, 1) + " ms, and ten seconds of it play in "
                  + juce::String (share, 1) + " % of real time");
    }

    // --- What it costs ---
    {
        // 24 tracks, each with ten seconds of a stereo sound, all sounding at once.
        auto stereo = made (2, 480000, [] (int c, int i) { return (float) (0.02 * std::sin (2.0 * 3.14159265358979323846 * (200.0 + 50.0 * c) * i / rate)); });
        Surface s;
        for (int t = 0; t < 24; ++t)
        {
            const auto id = s.addTrack().id;
            s.tracks.back().pan = (t % 5 - 2) / 2.0;
            s.addPlacement ("stereo", id, 0.0, 10000.0);
        }
        maket::SurfaceEngine engine;
        engine.setArrangement (maket::buildArrangement (s, rate, [&stereo] (const juce::String&) { return stereo; }));
        double share[2] = { 0.0, 0.0 };
        const double deviceRates[2] = { 48000.0, 96000.0 };
        for (int r = 0; r < 2; ++r)
        {
            engine.play (0.0);
            const double before = juce::Time::getMillisecondCounterHiRes();
            const auto out = play (engine, 9.5, deviceRates[r]);
            share[r] = (juce::Time::getMillisecondCounterHiRes() - before) / 9500.0 * 100.0;
            engine.stop();
            play (engine, 0.1, deviceRates[r]);
        }
        checkRow (share[0] < 25.0 && share[1] < 80.0,
                  "24 tracks of stereo sound at once take " + juce::String (share[0], 1) + " % of real time through a device at the project's rate, and "
                  + juce::String (share[1], 1) + " % through a device at 96 kHz (where every sample is worked out anew)");
    }
    line();
}
