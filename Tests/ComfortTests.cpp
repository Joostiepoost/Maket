// ComfortTests.cpp — stage 13b: the build surface made comfortable. Several blocks duplicated and moved together, a
// block cut in two (and how a cut block sounds), two blocks swapped, start, length, gain and fades as typed values,
// the new keys, and a snippet duplicated in the library with its proportion strip.

#include <JuceHeader.h>

#include "TestReport.h"
#include "../Source/Engine/Playing.h"
#include "../Source/Engine/SurfaceNotes.h"
#include "../Source/Model/Bindings.h"
#include "../Source/Model/Project.h"
#include "../Source/Model/ProportionStrip.h"
#include "../Source/Model/Surface.h"
#include "../Source/Sound/Sound.h"
#include "../Source/Sound/SurfaceEngine.h"

using namespace testreport;
using maket::Surface;

namespace
{
    const double rate = 48000.0;
    const double phi = 1.6180339887498949;

    bool near (double a, double b, double within = 1.0e-9)      { return std::abs (a - b) < within; }

    std::vector<float> played (const Surface& surface, const std::function<std::shared_ptr<const maket::Sound> (const juce::String&)>& soundOf, double seconds,
                               double deviceRate = rate)
    {
        maket::SurfaceEngine engine;
        engine.setArrangement (maket::buildArrangement (surface, rate, soundOf));
        engine.play (0.0);
        const size_t total = (size_t) std::llround (seconds * deviceRate);
        std::vector<float> left (total, 0.0f), right (total, 0.0f);
        for (size_t done = 0; done < total; done += 512)
            engine.render (left.data() + done, right.data() + done, (int) std::min ((size_t) 512, total - done), deviceRate);
        return left;
    }

    /** One voice on the synth with notes of `lasting` ms, one every `every` ms. */
    maket::Roll phrase (int notes, double every, double lasting)
    {
        maket::Roll roll;
        roll.voices.emplace_back();
        roll.voices[0].name = "line";
        for (int i = 0; i < notes; ++i)
        {
            maket::Chord chord;
            chord.onset = i * every;
            maket::Note note;
            note.cents = 6000.0 + 200.0 * i;
            note.duration = lasting;
            note.velocity = 90;
            chord.notes.push_back (note);
            roll.voices[0].chords.push_back (chord);
        }
        return roll;
    }

    struct Heard { double onset, duration, cents; };

    /** What the note blocks of the surface play, as plain notes in order of time. */
    std::vector<Heard> heard (const Surface& surface, const std::shared_ptr<const maket::Roll>& roll)
    {
        std::vector<maket::NoteBlock> blocks;
        for (const auto& p : surface.placements)
        {
            maket::NoteBlock b;
            b.roll = roll;
            b.start = p.start; b.offset = p.offset; b.length = p.length;
            b.engines = { maket::playing::VoiceEngine::synth };
            blocks.push_back (b);
        }
        const auto made = maket::rollOfNoteBlocks (blocks, {});
        std::vector<Heard> notes;
        for (const auto& voice : made.roll.voices)
            for (const auto& chord : voice.chords)
                for (const auto& note : chord.notes) notes.push_back ({ chord.onset, note.duration, note.cents });
        std::stable_sort (notes.begin(), notes.end(), [] (const Heard& a, const Heard& b) { return a.onset < b.onset; });
        return notes;
    }
}

void testComfort (const juce::File& work, const juce::File& temp)
{
    line ("## 63. The build surface made comfortable (stage 13b)");
    line();
    line ("Several blocks at once, a block cut in two where the playhead stands, two blocks swapped, and start, length, gain and fades as typed values. "
          "These rows are about what each of them does to the blocks, and about how a cut block sounds; the mouse and the keys are tried by hand. "
          "The last rows are about a snippet duplicated in the library.");
    line();
    line ("| Check | Passed |");
    line ("|---|---|");

    // --- Duplicated ---
    {
        Surface s;
        const auto upper = s.addTrack().id, lower = s.addTrack().id;
        auto& made = s.addPlacement ("a", upper, 1000.0, 2000.0);
        made.offset = 250.0; made.length = 1500.0; made.gainDb = -4.5; made.fadeIn = 30.0; made.fadeOut = 60.0;
        const auto a = made.id;
        const auto one = s.duplicateAfter ({ a });
        const auto* copy = one.size() == 1 ? s.find (one[0]) : nullptr;
        bool ok = copy != nullptr && s.placements.size() == 2 && copy->id != a && copy->snippetId == "a" && copy->trackId == upper
                  && near (copy->start, 2500.0) && near (copy->offset, 250.0) && near (copy->length, 1500.0) && near (copy->gainDb, -4.5) && near (copy->fadeIn, 30.0) && near (copy->fadeOut, 60.0)
                  && near (s.find (a)->start, 1000.0);
        checkRow (ok, "A block duplicated: the copy begins where the block ends, on the same track, with the same part of its snippet, gain and fades; the block itself stays as it was");

        // A group: three blocks on two tracks, from 1000 to 6000 ms.
        Surface g;
        const auto t1 = g.addTrack().id, t2 = g.addTrack().id;
        const auto b1 = g.addPlacement ("a", t1, 1000.0, 1000.0).id, b2 = g.addPlacement ("b", t2, 1700.0, 2000.0).id, b3 = g.addPlacement ("c", t1, 5000.0, 1000.0).id;
        const auto outside = g.addPlacement ("d", t2, 9000.0, 500.0).id;
        const auto copies = g.duplicateAfter ({ b1, b2, b3, "not a block" });
        ok = copies.size() == 3 && g.placements.size() == 7;
        if (ok)
        {
            const auto* c1 = g.find (copies[0]); const auto* c2 = g.find (copies[1]); const auto* c3 = g.find (copies[2]);
            ok = c1 != nullptr && c2 != nullptr && c3 != nullptr && near (c1->start, 6000.0) && near (c2->start, 6700.0) && near (c3->start, 10000.0)
                 && c1->trackId == t1 && c2->trackId == t2 && c3->trackId == t1 && c1->snippetId == "a" && c2->snippetId == "b" && c3->snippetId == "c"
                 && near (g.find (outside)->start, 9000.0);
        }
        ok = ok && g.duplicateAfter ({}).isEmpty() && g.duplicateAfter ({ "not a block" }).isEmpty() && g.placements.size() == 7;
        juce::ignoreUnused (lower);
        checkRow (ok, "Three blocks on two tracks duplicated together: the copies are a group that begins where the last of the three ends, each on its own track and "
                      "as far from the others as the three were; a block that was not among them does not move; with nothing given nothing is made");
    }

    // --- Cut in two ---
    {
        Surface s;
        const auto track = s.addTrack().id;
        auto& made = s.addPlacement ("a", track, 2000.0, 9000.0);
        made.offset = 500.0; made.length = 4000.0; made.gainDb = -3.0; made.fadeIn = 100.0; made.fadeOut = 200.0;
        const auto a = made.id;
        // The block is the strip's frame, with a mark at its half.
        s.frameBlock (a);
        s.addMark ("half", 0.5);
        const bool refused = s.cutAt (a, 2000.0).isEmpty() && s.cutAt (a, 2005.0).isEmpty() && s.cutAt (a, 5996.0).isEmpty() && s.cutAt (a, 6000.0).isEmpty()
                             && s.cutAt (a, 1000.0).isEmpty() && s.cutAt (a, 7000.0).isEmpty() && s.cutAt ("not a block", 3000.0).isEmpty() && s.placements.size() == 1;
        const auto b = s.cutAt (a, 3500.0);
        const auto* first = s.find (a);
        const auto* second = s.find (b);
        bool ok = refused && b.isNotEmpty() && b != a && first != nullptr && second != nullptr && s.placements.size() == 2
                  && near (first->start, 2000.0) && near (first->offset, 500.0) && near (first->length, 1500.0) && near (first->fadeIn, 100.0) && near (first->fadeOut, 5.0)
                  && near (second->start, 3500.0) && near (second->offset, 2000.0) && near (second->length, 2500.0) && near (second->fadeIn, 5.0) && near (second->fadeOut, 200.0)
                  && near (second->gainDb, -3.0) && near (first->gainDb, -3.0) && second->trackId == track && second->snippetId == "a";
        // The strip stays with the first part: it measures that part now, and its mark is at the half of it.
        const auto f = s.frame();
        ok = ok && f.key == a && near (f.start, 2000.0) && near (f.length, 1500.0) && s.marksShown().size() == 1 && near (f.at (s.marksShown()[0]->position), 2750.0);
        // A fade longer than its part is held within it.
        Surface t;
        const auto tt = t.addTrack().id;
        auto& longFades = t.addPlacement ("a", tt, 0.0, 1000.0);
        longFades.fadeIn = 600.0; longFades.fadeOut = 400.0;
        const auto la = longFades.id;
        const auto lb = t.cutAt (la, 300.0);
        ok = ok && lb.isNotEmpty() && near (t.find (la)->fadeIn, 295.0) && near (t.find (la)->fadeOut, 5.0) && near (t.find (lb)->fadeIn, 5.0) && near (t.find (lb)->fadeOut, 400.0);
        checkRow (ok, "A block cut in two: the first part ends at the cut, the second begins there and goes on in its snippet where the first stopped; together they are as long as the block was. "
                      "The fade at the beginning stays with the first part and the fade at the end with the second, within what is left beside the cut's own fade; each side of the cut gets 5 ms, as in Projet (stage 13b.1). Gain, track and snippet are those of the block. "
                      "A cut within 10 ms of an end, outside the block or of a block that is not there is refused. A block that was the frame of the proportion strip: the strip stays with the first part");
    }
    {
        // How it sounds. A sound that counts (sample i holds i / 100000) and a tone; cut at moments that fall between two samples.
        std::map<juce::String, std::shared_ptr<const maket::Sound>> sounds;
        auto count = std::make_shared<maket::Sound>();
        count->sampleRate = rate;
        count->samples.setSize (1, 96000);
        for (int i = 0; i < 96000; ++i) count->samples.setSample (0, i, (float) i / 100000.0f);
        sounds["count"] = count;
        const auto soundOf = [&sounds] (const juce::String& id) { const auto f = sounds.find (id); return f != sounds.end() ? f->second : std::shared_ptr<const maket::Sound>(); };

        bool same = true;
        int cuts = 0;
        size_t differing = 0;
        double furthest = 0.0;
        const double starts[] = { 0.0, 100.0, 333.3371, 12.3456 }, offsets[] = { 0.0, 250.0, 77.7713, 401.0101 };
        for (int n = 0; n < 4; ++n)
        {
            Surface whole;
            const auto track = whole.addTrack().id;
            auto& p = whole.addPlacement ("count", track, starts[n], 2000.0);
            p.offset = offsets[n]; p.length = 1200.0 + 13.37 * n; p.fadeIn = 20.0; p.fadeOut = 40.0; p.gainDb = -2.0;
            const auto id = p.id;
            const auto uncut = played (whole, soundOf, 2.0);
            // Cut three times, each at a time that is no whole number of samples.
            Surface cut = whole;
            juce::String at = id;
            for (double where : { starts[n] + 211.1117, starts[n] + 500.0049, starts[n] + 903.7391 })
            {
                const auto next = cut.cutAt (at, where);
                if (next.isEmpty()) { same = false; break; }
                at = next;
                ++cuts;
            }
            const auto parts = played (cut, soundOf, 2.0);
            for (size_t i = 0; i < uncut.size(); ++i) if (! juce::exactlyEqual (uncut[i], parts[i])) ++differing;
            same = same && cut.placements.size() == 4;
            // Through a device at another rate, where every sample is worked out anew: the same again.
            for (double deviceRate : { 44100.0, 96000.0 })
            {
                const auto a = played (whole, soundOf, 2.0, deviceRate), b = played (cut, soundOf, 2.0, deviceRate);
                for (size_t i = 0; i < a.size(); ++i) furthest = std::max (furthest, (double) std::abs (a[i] - b[i]));
            }
        }
        checkRow (same && cuts == 12 && differing == 0 && furthest < 1.0e-6,
                  "A block of sound cut in two sounds as it did uncut while its parts lie where they were cut: with twelve cuts at moments that fall between two samples, "
                  "in four blocks with a gain and fades, every sample that comes out is the same as before the cut (" + juce::String ((int) differing) + " differ); "
                  "through a device at 44.1 and at 96 kHz as well (the furthest apart: " + juce::String (furthest, 9) + "). The 5 ms the cut gave each side are passed over there");
        // Stage 13b.1. A part played without the other ends, or begins, with its 5 ms: no click. A steady level of 0.5,
        // a block from 100 to 1100 ms, cut at 600 ms.
        auto steady = std::make_shared<maket::Sound>();
        steady->sampleRate = rate;
        steady->samples.setSize (1, 96000);
        for (int i = 0; i < 96000; ++i) steady->samples.setSample (0, i, 0.5f);
        sounds["steady"] = steady;
        Surface s;
        const auto track = s.addTrack().id;
        const auto id = s.addPlacement ("steady", track, 100.0, 1000.0, true).id;
        // A new block of sound: no fade in, the standard fade out. Its last sample but one is all but silent, and 5 ms before its end it is at its level.
        bool standard = near (s.find (id)->fadeIn, 0.0) && near (s.find (id)->fadeOut, 5.0);
        auto out = played (s, soundOf, 1.5);
        const size_t ends = 52800;              // 1100 ms
        standard = standard && juce::exactlyEqual (out[4800], 0.5f) && juce::exactlyEqual (out[ends - 240], 0.5f) && std::abs (out[ends - 120] - 0.25f) < 0.003f
                   && std::abs (out[ends - 1]) < 0.003f && juce::exactlyEqual (out[ends], 0.0f);
        // A block of notes has none.
        standard = standard && near (s.addPlacement ("notes", track, 5000.0, 1000.0).fadeOut, 0.0);
        s.removePlacement (s.placements.back().id);
        // Cut at 600 ms, the parts together: unbroken. The second part moved away by 200 ms: the first ends in 5 ms, the second begins in 5 ms.
        const auto second = s.cutAt (id, 600.0);
        out = played (s, soundOf, 1.5);
        const size_t cutAt = 28800;             // 600 ms
        bool unbroken = second.isNotEmpty();
        for (size_t i = cutAt - 480; unbroken && i < cutAt + 480; ++i) unbroken = juce::exactlyEqual (out[i], 0.5f);
        bool apart = second.isNotEmpty() && s.setStart (second, 800.0).isEmpty();
        out = played (s, soundOf, 1.5);
        const size_t begins = 38400;            // 800 ms
        apart = apart && juce::exactlyEqual (out[cutAt - 240], 0.5f) && std::abs (out[cutAt - 120] - 0.25f) < 0.003f && std::abs (out[cutAt - 1]) < 0.003f && juce::exactlyEqual (out[cutAt], 0.0f)
                && juce::exactlyEqual (out[begins - 1], 0.0f) && std::abs (out[begins]) < 0.003f && std::abs (out[begins + 120] - 0.25f) < 0.003f && juce::exactlyEqual (out[begins + 240], 0.5f);
        // Parts that lie together but at another level each, or with a fade made by hand: the fades count.
        bool byHand = s.setStart (second, 600.0).isEmpty() && s.setGain (second, -6.0).isEmpty();
        out = played (s, soundOf, 1.5);
        byHand = byHand && std::abs (out[cutAt - 1]) < 0.003f && std::abs (out[cutAt]) < 0.003f;
        byHand = byHand && s.setGain (second, 0.0).isEmpty() && s.setFades (id, 0.0, 100.0).isEmpty();
        out = played (s, soundOf, 1.5);
        byHand = byHand && std::abs (out[cutAt - 2400] - 0.25f) < 0.003f && std::abs (out[cutAt - 1]) < 0.003f && std::abs (out[cutAt]) < 0.003f && juce::exactlyEqual (out[cutAt + 240], 0.5f);
        checkRow (standard && unbroken && apart && byHand,
                  "Stage 13b.1, no click where a block of sound stops inside its sound: a new block of sound begins with a fade-out of 5 ms and no fade-in (a block of notes has neither), "
                  "and its last 5 ms fall to silence. A cut gives each side 5 ms: with the second part moved away the first ends in 5 ms and the second begins in 5 ms; "
                  "with the parts together the level runs on unbroken. Parts that lie together at different gains, or with a longer fade made by hand, keep their fades");
    }
    {
        // Notes. Four notes of 800 ms, one every 1000 ms; the block shows them from the beginning.
        const auto roll = std::make_shared<const maket::Roll> (phrase (4, 1000.0, 800.0));
        Surface s;
        const auto track = s.addTrack().id;
        const auto a = s.addPlacement ("notes", track, 5000.0, 4000.0).id;
        const auto before = heard (s, roll);
        // Between two notes (at 900 ms into the block): every note as before.
        Surface between = s;
        const bool cutBetween = between.cutAt (a, 5900.0).isNotEmpty();
        const auto quiet = heard (between, roll);
        bool ok = cutBetween && before.size() == 4 && quiet.size() == 4;
        for (size_t i = 0; ok && i < 4; ++i) ok = near (quiet[i].onset, before[i].onset, 1.0e-6) && near (quiet[i].duration, before[i].duration, 1.0e-6) && near (quiet[i].cents, before[i].cents);
        // Through the second note (at 1300 ms into the block): it ends at the cut and is struck again there for the rest.
        Surface through = s;
        const bool cutThrough = through.cutAt (a, 6300.0).isNotEmpty();
        const auto struck = heard (through, roll);
        ok = ok && cutThrough && struck.size() == 5
             && near (struck[1].onset, 6000.0, 1.0e-6) && near (struck[1].duration, 300.0, 1.0e-6) && near (struck[2].onset, 6300.0, 1.0e-6) && near (struck[2].duration, 500.0, 1.0e-6)
             && near (struck[1].cents, struck[2].cents) && near (struck[3].onset, 7000.0, 1.0e-6) && near (struck[4].onset, 8000.0, 1.0e-6) && near (struck[0].duration, 800.0, 1.0e-6);
        checkRow (ok, "A block of notes cut between two notes plays every note as before. Cut through a sounding note, that note ends at the cut and is struck again there "
                      "for the rest of its length (the second part plays its notes as a play from the middle does); the other notes are untouched");
    }

    // --- Swapped ---
    {
        Surface s;
        const auto upper = s.addTrack().id, lower = s.addTrack().id;
        const auto a = s.addPlacement ("a", upper, 0.0, 1000.0).id, b = s.addPlacement ("b", upper, 1500.0, 500.0).id;
        bool ok = s.swap (a, b) && near (s.find (b)->start, 0.0) && near (s.find (b)->length, 500.0) && near (s.find (a)->start, 1000.0) && near (s.find (a)->length, 1000.0)
                  && near (s.find (a)->end(), 2000.0);
        // Once more: back where they were (the pair keeps its beginning and its end).
        ok = ok && s.swap (b, a) && near (s.find (a)->start, 0.0) && near (s.find (b)->start, 1500.0);
        // On two tracks: the tracks change as well.
        const auto c = s.addPlacement ("c", lower, 4000.0, 2000.0).id;
        ok = ok && s.swap (c, a) && near (s.find (c)->start, 0.0) && s.find (c)->trackId == upper && near (s.find (a)->start, 5000.0) && s.find (a)->trackId == lower;
        // Two blocks that begin together: the upper one counts as the earlier.
        Surface e;
        const auto e1 = e.addTrack().id, e2 = e.addTrack().id;
        const auto x = e.addPlacement ("x", e2, 1000.0, 3000.0).id, y = e.addPlacement ("y", e1, 1000.0, 1000.0).id;
        ok = ok && e.swap (x, y) && e.find (x)->trackId == e1 && near (e.find (x)->start, 1000.0) && e.find (y)->trackId == e2 && near (e.find (y)->start, 3000.0);
        ok = ok && ! e.swap (x, x) && ! e.swap (x, "not a block") && ! e.swap ("not a block", y);
        checkRow (ok, "Two blocks swapped: the later one goes to where the earlier began, the earlier one ends where the later ended, each keeps its length, and on two tracks "
                      "they change tracks as well; swapped once more they are back. Of two that begin together the upper counts as the earlier. A block is not swapped with itself");
    }

    // --- Moved together ---
    {
        Surface s;
        const auto t1 = s.addTrack().id, t2 = s.addTrack().id, t3 = s.addTrack().id;
        const auto a = s.addPlacement ("a", t1, 300.0, 1000.0).id, b = s.addPlacement ("b", t2, 2000.0, 1000.0).id;
        juce::ignoreUnused (t3);
        double byMs = -1000.0; int byTracks = 5;
        s.limitMove ({ a, b }, byMs, byTracks);
        bool ok = near (byMs, -300.0) && byTracks == 1;
        byMs = 750.0; byTracks = -3;
        s.limitMove ({ a, b }, byMs, byTracks);
        ok = ok && near (byMs, 750.0) && byTracks == 0;
        byMs = 0.0; byTracks = 4;
        s.limitMove ({ b }, byMs, byTracks, 1);          // (one block may make a new track below)
        ok = ok && byTracks == 2;
        byMs = 500.0; byTracks = 1;
        s.limitMove ({ "not a block" }, byMs, byTracks);
        ok = ok && near (byMs, 0.0) && byTracks == 0;
        checkRow (ok, "Blocks moved together keep their distances: the group goes no further to the left than its first block can (to 0), and no further up or down than "
                      "the tracks there are; one block alone may go one track further down, where a new track is made for it");
    }

    // --- Typed ---
    {
        Surface s;
        const auto track = s.addTrack().id;
        const auto a = s.addPlacement ("a", track, 1000.0, 3000.0).id;
        s.strip.surfaceLength = 8000.0;
        s.addMark ("turn", 0.3);
        bool ok = near (s.typedTime ("1.5", false, a), 1500.0) && near (s.typedTime ("0'02.250\"", false, a), 2250.0) && near (s.typedTime ("1:05", true, a), 65000.0)
                  && near (s.typedTime ("1/4", false, a), 2000.0) && near (s.typedTime ("1/4", true, a), 2000.0) && near (s.typedTime ("golden", false, a), 8000.0 / phi, 1.0e-6)
                  && near (s.typedTime ("turn", false, a), 2400.0, 1.0e-6) && near (s.typedTime ("turn+1/8", false, a), 3400.0, 1.0e-6)
                  && s.typedTime ("somewhere", false, a) < 0.0 && s.typedTime ("", false, a) < 0.0 && s.typedTime ("-1/4", false, a) < 0.0;
        // In a span from 2000 to 6000 ms a proportion as a time counts from the span's beginning, as a length it is a part of the span.
        s.frameSpan (2000.0, 6000.0);
        ok = ok && near (s.typedTime ("1/2", false, a), 4000.0) && near (s.typedTime ("1/2", true, a), 2000.0) && near (s.typedTime ("3", false, a), 3000.0);
        // The block that is the frame cannot be measured by itself; with the strip hidden only times are read.
        s.frameBlock (a);
        ok = ok && s.typedTime ("1/2", false, a) < 0.0 && near (s.typedTime ("1/2", false, "another block"), 2500.0) && near (s.typedTime ("2", false, a), 2000.0);
        s.frameSurface();
        s.strip.shown = false;
        ok = ok && s.typedTime ("1/2", false, a) < 0.0 && near (s.typedTime ("2", false, a), 2000.0);
        checkRow (ok, "A typed start or length is read as a time (`1.5`, `0'02.250\"`, `1:05`) or, while the proportion strip shows, as a proportion of its frame (`1/4`, `golden`, "
                      "the name of a mark, `turn+1/8`): as a start it is that point of the frame, as a length that part of it. The block that is itself the frame takes times only, "
                      "and so does every block while the strip is hidden; what is neither is refused");

        // The values themselves.
        Surface v;
        const auto vt = v.addTrack().id;
        auto& made = v.addPlacement ("a", vt, 1000.0, 3000.0);
        made.fadeIn = 500.0; made.fadeOut = 800.0;
        const auto id = made.id;
        ok = v.setStart (id, 2500.0).isEmpty() && near (v.find (id)->start, 2500.0) && v.setStart (id, -1.0).isNotEmpty() && near (v.find (id)->start, 2500.0)
             && v.setStart (id, 0.0).isEmpty() && v.setStart ("not a block", 100.0).isNotEmpty();
        ok = ok && v.setLength (id, 2000.0, 3000.0).isEmpty() && near (v.find (id)->length, 2000.0) && near (v.find (id)->fadeIn, 500.0) && near (v.find (id)->fadeOut, 800.0)
                && v.setLength (id, 3500.0, 3000.0).isNotEmpty() && near (v.find (id)->length, 2000.0)          // longer than its sound
                && v.setLength (id, 5.0, 3000.0).isNotEmpty() && near (v.find (id)->length, 2000.0)             // shorter than a block can be
                && v.setLength (id, 1000.0, 3000.0).isEmpty() && near (v.find (id)->fadeIn, 500.0) && near (v.find (id)->fadeOut, 500.0)       // the fades held within it
                && v.setLength (id, 60000.0, 0.0).isEmpty() && near (v.find (id)->length, 60000.0);             // notes: no longest length
        ok = ok && v.setGain (id, -7.26).isEmpty() && near (v.find (id)->gainDb, -7.3) && v.setGain (id, 24.0).isEmpty() && v.setGain (id, -60.0).isEmpty()
                && v.setGain (id, 24.1).isNotEmpty() && v.setGain (id, -61.0).isNotEmpty() && near (v.find (id)->gainDb, -60.0);
        ok = ok && v.setLength (id, 1000.0, 3000.0).isEmpty() && v.setFades (id, 300.0, 200.0).isEmpty() && near (v.find (id)->fadeIn, 300.0) && near (v.find (id)->fadeOut, 200.0)
                && v.setFades (id, 700.0, 400.0).isNotEmpty() && v.setFades (id, -1.0, 0.0).isNotEmpty() && near (v.find (id)->fadeIn, 300.0) && near (v.find (id)->fadeOut, 200.0)
                && v.setFades (id, 1000.0, 0.0).isEmpty() && v.setFades (id, 0.0, 0.0).isEmpty();
        checkRow (ok, "Typed values are taken or refused with a reason: a start before 0; a length under 10 ms or longer than the block's sound has left (a block of notes may be made "
                      "as long as wanted); a gain outside -60 to +24 dB (it is kept to a tenth of a dB); two fades that are longer together than the block. "
                      "A block made shorter keeps its fades within it. What is refused changes nothing");
    }

    // --- The keys ---
    {
        maket::Bindings bindings (work.getChildFile ("keys of 13b.json"));
        bool ok = bindings.get ("surface.cut").toText() == "cmd+T" && bindings.get ("surface.swap").isEmpty() && bindings.get ("surface.selectAll").toText() == "cmd+A"
                  && bindings.get ("mouse.surface.add").toText() == "shift" && bindings.get ("surface.duplicate").toText() == "cmd+D" && bindings.allClashes().isEmpty();
        ok = ok && bindings.set ("surface.swap", maket::KeyChord::fromText ("cmd+T")).failed()             // taken by the cut
                && bindings.set ("surface.swap", maket::KeyChord::fromText ("alt+cmd+W")).wasOk() && bindings.get ("surface.swap").toText() == "alt+cmd+W"
                && bindings.allClashes().isEmpty();
        checkRow (ok, "The new commands stand under Keys and mouse: Cut at the playhead on cmd+T (as in Projet), Select every block on cmd+A, Swap the two blocks without a key, "
                      "and shift to add a block to the selected ones; no two of all the keys clash, and a key that is taken is refused");
    }

    // --- A snippet duplicated ---
    {
        const auto folder = temp.getChildFile ("written by Maket").getChildFile ("Comfort of 13b by Maket");
        folder.deleteRecursively();
        maket::Project project;
        juce::StringArray said;
        bool ok = maket::Project::create (folder, rate, 442.0, project).wasOk();
        juce::String first, second, sound;
        ok = ok && project.addRoll ("opening", phrase (8, 500.0, 400.0), first).wasOk() && project.addRoll ("ending", phrase (6, 700.0, 500.0), second).wasOk();
        // The first has a proportion strip with the golden section, a mark and a span.
        maket::ProportionStrip strip;
        strip.frame = "snippet";
        strip.series = "golden:1";
        strip.addMark ("snippet", "turn", 1.0 / phi);
        strip.frameSpan (1000.0, 3000.0);
        strip.frame = "snippet";
        ok = ok && project.setProportions (first, strip.toVar()).wasOk();
        // A sound of two seconds.
        const auto wav = work.getChildFile ("a tone for 13b.wav");
        wav.deleteFile();
        {
            juce::AudioBuffer<float> tone (1, 96000);
            for (int i = 0; i < 96000; ++i) tone.setSample (0, i, (float) (0.4 * std::sin (2.0 * 3.14159265358979323846 * 330.0 * i / rate) * std::exp (-i / 60000.0)));
            std::unique_ptr<juce::OutputStream> stream = wav.createOutputStream();
            juce::WavAudioFormat format;
            auto writer = stream != nullptr ? format.createWriterFor (stream, juce::AudioFormatWriterOptions().withSampleRate (rate).withNumChannels (1).withBitsPerSample (24)) : nullptr;
            ok = ok && writer != nullptr && writer->writeFromAudioSampleBuffer (tone, 0, tone.getNumSamples());
        }
        ok = ok && project.importSound (wav, sound, said).wasOk();

        juce::String copyId, copy2Id, soundCopyId, none;
        ok = ok && project.duplicate (first, copyId).wasOk() && project.duplicate (first, copy2Id).wasOk() && project.duplicate (sound, soundCopyId).wasOk();
        const bool refused = project.duplicate ("not a snippet", none).failed() && none.isEmpty();
        const auto& all = project.getSnippets();
        // In the library each copy stands right after the one it was made from (the second copy before the first).
        ok = ok && all.size() == 6 && all[0].id == first && all[1].id == copy2Id && all[2].id == copyId && all[3].id == second && all[4].id == sound && all[5].id == soundCopyId;
        const auto* original = project.find (first);
        const auto* copy = project.find (copyId);
        const auto* copy2 = project.find (copy2Id);
        ok = ok && original != nullptr && copy != nullptr && copy2 != nullptr && copy->name == "opening copy" && copy2->name == "opening copy 2" && copyId != first && copy2Id != copyId
                && copy->sourcePath.isEmpty() && ! copy->isAudio() && near (copy->length, original->length) && copy->notes == original->notes && copy->voices == original->voices
                && project.rollFile (copyId).existsAsFile() && project.rollFile (copyId).loadFileAsString() == project.rollFile (first).loadFileAsString();
        checkRow (ok && refused, "A snippet duplicated in the library is a snippet of its own, right after the one it was made from, called \"opening copy\" (a second one \"opening copy 2\"), "
                                 "with the same notes in a file of its own and no file it could be updated from; a snippet that is not there is refused");

        // The strip went along, and from here on each has its own.
        maket::ProportionStrip copied;
        const auto rollFrame = [] (const juce::String& key) { return key == "snippet" || key == "span" || key == "notes"; };
        if (ok) copied.readVar (project.find (copyId)->proportions, "snippet", rollFrame);
        bool strips = ok && copied == strip && copied.marks.size() == 1 && copied.series == "golden:1";
        if (strips)
        {
            auto changed = copied;
            changed.addMark ("snippet", "other", 0.25);
            changed.series.clear();
            strips = project.setProportions (copyId, changed.toVar()).wasOk();
            maket::ProportionStrip originalNow, copyNow;
            originalNow.readVar (project.find (first)->proportions, "snippet", rollFrame);
            copyNow.readVar (project.find (copyId)->proportions, "snippet", rollFrame);
            strips = strips && originalNow == strip && copyNow == changed && copyNow.marks.size() == 2;
        }
        // The notes too: a change in the copy leaves the original alone.
        if (strips)
        {
            maket::Roll roll, originalRoll;
            strips = project.loadRoll (copyId, roll, said).wasOk();
            if (strips)
            {
                roll.voices[0].chords.pop_back();
                strips = project.saveRoll (copyId, roll).wasOk() && project.loadRoll (first, originalRoll, said).wasOk()
                         && originalRoll.voices[0].chords.size() == 8 && project.find (copyId)->notes == 7 && project.find (first)->notes == 8;
            }
        }
        checkRow (strips, "The copy has the proportion strip of the snippet it was made from: its series, its marks and its span. From then on each has its own: "
                          "a mark added in the copy and a note taken out of it leave the original as it was");

        // The sound, and all of it opened again.
        const auto* soundCopy = project.find (soundCopyId);
        bool sounds = ok && soundCopy != nullptr && soundCopy->isAudio() && soundCopy->name == project.find (sound)->name + " copy" && near (soundCopy->length, project.find (sound)->length)
                      && project.soundFile (soundCopyId).existsAsFile() && project.soundFile (soundCopyId) != project.soundFile (sound);
        if (sounds)
        {
            maket::Sound a, b;
            sounds = maket::readSoundFile (project.soundFile (sound), a).wasOk() && maket::readSoundFile (project.soundFile (soundCopyId), b).wasOk()
                     && a.numSamples() == b.numSamples() && a.numSamples() > 0;
            for (int i = 0; sounds && i < a.numSamples(); i += 97) sounds = juce::exactlyEqual (a.samples.getSample (0, i), b.samples.getSample (0, i));
        }
        // A surface to try the stage on: blocks of notes and of sound on three tracks.
        Surface surface;
        if (sounds)
        {
            const auto upper = surface.addTrack().id, middle = surface.addTrack().id, lower = surface.addTrack().id;
            surface.tracks[0].name = "Notes"; surface.tracks[1].name = "More notes"; surface.tracks[2].name = "Sound";
            surface.strip.surfaceLength = 30000.0;
            surface.addPlacement (first, upper, 0.0, 4000.0);
            surface.addPlacement (second, upper, 6000.0, 4200.0);
            surface.addPlacement (copyId, middle, 3000.0, 4000.0);
            surface.addPlacement (second, middle, 12000.0, 4200.0);
            surface.addPlacement (sound, lower, 1000.0, 2000.0, true);
            auto& faded = surface.addPlacement (sound, lower, 5000.0, 2000.0, true);
            faded.fadeIn = 200.0; faded.fadeOut = 600.0; faded.gainDb = -6.0;
            surface.addPlacement (soundCopyId, lower, 9000.0, 2000.0, true);
            sounds = project.saveSurface (surface).wasOk();
        }
        maket::Project again;
        Surface back;
        sounds = sounds && maket::Project::open (folder, again, said).wasOk() && again.getSnippets().size() == 6 && again.find (copyId) != nullptr
                 && again.find (copyId)->name == "opening copy" && again.find (soundCopyId) != nullptr && again.loadSurface (back).wasOk() && back.placements.size() == 7;
        checkRow (sounds, "A snippet of sound is duplicated with its sound in a file of its own, sample for sample the same. A project to try this stage on is written to "
                          "`Temp/written by Maket/Comfort of 13b by Maket`: two snippets of notes, a copy of each kind, a sound, and a surface of half a minute with seven blocks on three tracks "
                          "(one block of sound with a gain of -6 dB and fades); opened again it has all of it");
    }
    line();
}
