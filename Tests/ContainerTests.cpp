// ContainerTests.cpp — stage 13d: containers, as in Projet. Blocks grouped into a block with tracks and a timeline of
// its own; what a container plays (its blocks where it puts them, notes stretched, sounds only moved); the window;
// mute; gain and fades for the sounds inside; a container in a container; ungroup; the surface's file.

#include <JuceHeader.h>
#include <map>

#include "TestReport.h"
#include "../Source/Engine/Playing.h"
#include "../Source/Engine/SurfaceNotes.h"
#include "../Source/Model/Bindings.h"
#include "../Source/Model/Project.h"
#include "../Source/Model/Surface.h"
#include "../Source/Sound/Sound.h"
#include "../Source/Sound/SurfaceEngine.h"

using namespace testreport;
using maket::Surface;

namespace
{
    const double rate = 48000.0;

    bool near (double a, double b, double within = 1.0e-9)      { return std::abs (a - b) < within; }

    /** In these checks a snippet whose id begins with "notes" is a roll; every other one a sound. */
    bool isNotes (const juce::String& snippetId)                { return snippetId.startsWith ("notes"); }

    using SoundOf = std::function<std::shared_ptr<const maket::Sound> (const juce::String&)>;

    /** The left channel of what the surface's sounds play; the surface without its containers. */
    std::vector<float> played (const Surface& surface, const SoundOf& soundOf, double seconds)
    {
        maket::SurfaceEngine engine;
        engine.setArrangement (maket::buildArrangement (surface.flattened (isNotes), rate, soundOf));
        engine.play (0.0);
        const size_t total = (size_t) std::llround (seconds * rate);
        std::vector<float> left (total, 0.0f), right (total, 0.0f);
        for (size_t done = 0; done < total; done += 512)
            engine.render (left.data() + done, right.data() + done, (int) std::min ((size_t) 512, total - done), rate);
        return left;
    }

    bool same (const std::vector<float>& a, const std::vector<float>& b, float within = 1.0e-6f)
    {
        if (a.size() != b.size()) return false;
        for (size_t i = 0; i < a.size(); ++i) if (std::abs (a[i] - b[i]) > within) return false;
        return true;
    }

    float loudest (const std::vector<float>& a, double fromMs, double toMs)
    {
        float most = 0.0f;
        for (size_t i = (size_t) (fromMs * rate / 1000.0); i < a.size() && i < (size_t) (toMs * rate / 1000.0); ++i) most = std::max (most, std::abs (a[i]));
        return most;
    }

    float at (const std::vector<float>& a, double ms)
    {
        const size_t i = (size_t) std::llround (ms * rate / 1000.0);
        return i < a.size() ? a[i] : 0.0f;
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

    /** What the blocks of notes of the surface play, containers and all, as plain notes in order of time. */
    std::vector<Heard> heard (const Surface& surface, const std::shared_ptr<const maket::Roll>& roll)
    {
        const auto flat = surface.flattened (isNotes);
        std::vector<maket::NoteBlock> blocks;
        for (const auto& p : flat.placements)
        {
            if (! isNotes (p.snippetId)) continue;
            maket::NoteBlock b;
            b.roll = roll;
            b.start = p.start; b.offset = p.offset; b.length = p.length; b.scale = p.scale;
            b.engines = { maket::playing::VoiceEngine::synth };
            blocks.push_back (b);
        }
        const auto made = maket::rollOfNoteBlocks (blocks, {});
        std::vector<Heard> notes;
        for (const auto& voice : made.roll.voices)
            for (const auto& chord : voice.chords)
                for (const auto& note : chord.notes) notes.push_back ({ chord.onset, note.duration, note.cents });
        std::stable_sort (notes.begin(), notes.end(), [] (const Heard& a, const Heard& b) { return a.onset < b.onset || (juce::exactlyEqual (a.onset, b.onset) && a.cents < b.cents); });
        return notes;
    }

    bool sameNotes (const std::vector<Heard>& a, const std::vector<Heard>& b)
    {
        if (a.size() != b.size()) return false;
        for (size_t i = 0; i < a.size(); ++i)
            if (! near (a[i].onset, b[i].onset, 1.0e-6) || ! near (a[i].duration, b[i].duration, 1.0e-6) || ! near (a[i].cents, b[i].cents, 1.0e-6)) return false;
        return true;
    }

    /** The block of the flattened surface that came from the block `id` (inside whichever containers). */
    const maket::Placement* leaf (const Surface& flat, const juce::String& id)
    {
        for (const auto& p : flat.placements) if (p.id == id || p.id.endsWith ("/" + id)) return &p;
        return nullptr;
    }
}

void testContainers (const juce::File& work, const juce::File& temp)
{
    line ("## 65. Containers (stage 13d)");
    line();
    line ("Selected blocks are grouped into a container: a block with tracks and a timeline of its own, which is moved, cut short, stretched, muted and faded as one. "
          "What plays is the surface without its containers: every block of an inside at the place where its container puts it. These rows are about that: the grouping, "
          "what a container plays as it stands, stretched and as a window, mute, gain and fades, a container in a container, and the way back with ungroup. "
          "The mouse, the keys and going inside are tried by hand.");
    line();
    line ("| Check | Passed |");
    line ("|---|---|");

    // Sounds and a roll for all rows: a steady level of 0.5 for two seconds, and four notes of 400 ms, one every 500 ms.
    std::map<juce::String, std::shared_ptr<const maket::Sound>> sounds;
    {
        auto steady = std::make_shared<maket::Sound>();
        steady->sampleRate = rate;
        steady->samples.setSize (1, 96000);
        for (int i = 0; i < 96000; ++i) steady->samples.setSample (0, i, 0.5f);
        sounds["steady"] = steady;
    }
    const SoundOf soundOf = [&sounds] (const juce::String& id) { const auto f = sounds.find (id); return f != sounds.end() ? f->second : std::shared_ptr<const maket::Sound>(); };
    const auto roll = std::make_shared<maket::Roll> (phrase (4, 500.0, 400.0));

    // --- Grouping ---
    Surface s;
    const auto a = s.addTrack().id, b = s.addTrack().id, c = s.addTrack().id;
    s.tracks[0].gainDb = -2.0; s.tracks[0].pan = -0.1;
    s.tracks[1].gainDb = -3.0; s.tracks[1].pan = 0.2;
    const auto n1 = s.addPlacement ("notes", a, 1000.0, 2000.0).id;
    const auto s1 = s.addPlacement ("steady", b, 2500.0, 1500.0, true).id;
    const auto n2 = s.addPlacement ("notes", c, 500.0, 1000.0).id;
    const auto s2 = s.addPlacement ("steady", b, 6000.0, 1000.0, true).id;
    const Surface before = s;
    const auto g = s.group ({ n1, s1, s2 });
    {
        const auto* k = s.find (g);
        bool ok = g.isNotEmpty() && k != nullptr && k->isContainer() && k->snippetId.isEmpty() && s.placements.size() == 2 && s.find (n1) == nullptr && s.find (s1) == nullptr
                  && s.find (n2) != nullptr;
        ok = ok && k->trackId == a && near (k->start, 1000.0) && near (k->length, 6000.0) && near (k->offset, 0.0) && near (k->scale, 1.0) && k->stretch && k->name == "group 1"
                && ! k->mute && near (k->gainDb, 0.0);
        if (ok)
        {
            const auto& in = *k->inside;
            ok = in.tracks.size() == 2 && in.tracks[0].id == a && near (in.tracks[0].gainDb, 0.0) && near (in.tracks[0].pan, 0.0)
                 && in.tracks[1].id == b && near (in.tracks[1].gainDb, -1.0) && near (in.tracks[1].pan, 0.3) && in.placements.size() == 3
                 && in.find (n1) != nullptr && near (in.find (n1)->start, 0.0) && in.find (n1)->trackId == a
                 && in.find (s1) != nullptr && near (in.find (s1)->start, 1500.0) && in.find (s1)->trackId == b
                 && in.find (s2) != nullptr && near (in.find (s2)->start, 5000.0) && near (in.length(), 6000.0);
        }
        checkRow (ok, "Three of four blocks, on two tracks, are grouped: in their place stands one container on the upper of the two tracks, from where the first began (1000 ms) to "
                      "where the last ended (7000 ms), named \"group 1\", a stretch container at x1 as in Projet. Its inside has the two tracks, the lower one with what it had "
                      "more than the upper (-1 dB, 0.3 to the right), and the three blocks at 0, 1500 and 5000 ms of its own time. The fourth block stays where it was");
    }
    const auto g2 = s.group ({ n2 });
    {
        const auto* k = s.find (g2);
        const bool ok = k != nullptr && k->isContainer() && k->name == "group 2" && k->trackId == c && near (k->start, 500.0) && near (k->length, 1000.0) && s.placements.size() == 2
                        && s.group ({ "not a block" }).isEmpty() && s.group ({}).isEmpty() && s.placements.size() == 2;
        checkRow (ok, "One block alone can be grouped too: the next container is \"group 2\". Grouping nothing, or a block that is not there, makes no container");
    }

    // --- What plays is what played before ---
    {
        const auto was = played (before, soundOf, 7.5), now = played (s, soundOf, 7.5);
        const auto notesWas = heard (before, roll), notesNow = heard (s, roll);
        const auto flat = s.flattened (isNotes);
        bool lanes = flat.placements.size() == 4 && flat.tracks.size() == 6;
        for (const auto& p : flat.placements) lanes = lanes && ! p.isContainer() && flat.trackIndex (p.trackId) >= 0;
        const bool ok = same (was, now) && loudest (now, 2600.0, 3900.0) > 0.2f && sameNotes (notesWas, notesNow) && notesNow.size() == 6 && lanes;
        checkRow (ok, "Grouping changes nothing that sounds: the surface with the two containers plays the same notes (six of them, at the same moments, as long) and the same sound, "
                      "sample for sample, as before. What plays is the surface without its containers: four blocks, each inner track a track of its own with the level and the place "
                      "left and right of its container's track added to its own");
    }

    // --- Ungroup ---
    {
        auto back = s;
        const auto ids = back.ungroup (g, isNotes);
        bool ok = ids.size() == 3 && back.find (g) == nullptr && back.placements.size() == 4 && back.tracks.size() == 3;
        for (const auto& id : { n1, s1, s2 })
        {
            const auto* was = before.find (id);
            bool found = false;
            for (const auto& p : back.placements)
                found = found || (! p.isContainer() && p.snippetId == was->snippetId && p.trackId == was->trackId && near (p.start, was->start) && near (p.length, was->length)
                                  && near (p.offset, was->offset) && near (p.gainDb, was->gainDb) && near (p.fadeOut, was->fadeOut) && near (p.scale, 1.0) && ids.contains (p.id));
            ok = ok && found;
        }
        ok = ok && same (played (back, soundOf, 7.5), played (before, soundOf, 7.5)) && sameNotes (heard (back, roll), heard (before, roll));
        // A container that was moved to another track lays its blocks out from that track down; a track is added where there is none.
        auto moved = s;
        moved.find (g)->trackId = c;
        moved.find (g)->start = 3000.0;
        const auto laid = moved.ungroup (g, isNotes);
        bool down = laid.size() == 3 && moved.tracks.size() == 4;
        for (const auto& id : laid)
        {
            const auto* p = moved.find (id);
            down = down && p != nullptr && (isNotes (p->snippetId) ? moved.trackIndex (p->trackId) == 2 && near (p->start, 3000.0)
                                                                   : moved.trackIndex (p->trackId) == 3 && (near (p->start, 4500.0) || near (p->start, 8000.0)));
        }
        ok = ok && down && back.ungroup (n2, isNotes).isEmpty() && back.ungroup ("not a block", isNotes).isEmpty();
        checkRow (ok, "Ungroup is the way back: the container goes and its three blocks stand on the tracks they came from, where they were, as long, at their level, with their "
                      "fades; all sounds as before. A container that was moved to another track first lays its blocks out from that track down, and a track is added below the last "
                      "one where there is none. A block that is no container is not ungrouped");
    }

    // --- Stretched ---
    {
        Surface t;
        const auto x = t.addTrack().id, y = t.addTrack().id;
        const auto notes = t.addPlacement ("notes", x, 1000.0, 2000.0).id;
        const auto sound = t.addPlacement ("steady", y, 2000.0, 1000.0, true).id;
        const auto k = t.group ({ notes, sound });
        bool ok = t.setScale (k, 2.0).isEmpty() && near (t.find (k)->length, 4000.0) && near (t.find (k)->scale, 2.0);
        auto flat = t.flattened (isNotes);
        const auto* fn = leaf (flat, notes);
        const auto* fs = leaf (flat, sound);
        ok = ok && fn != nullptr && fs != nullptr && near (fn->start, 1000.0) && near (fn->length, 4000.0) && near (fn->scale, 2.0) && near (fn->offset, 0.0)
                && near (fs->start, 3000.0) && near (fs->length, 1000.0) && near (fs->scale, 1.0) && near (fs->offset, 0.0);
        const auto notesSlow = heard (t, roll);
        ok = ok && notesSlow.size() == 4;
        for (size_t i = 0; ok && i < 4; ++i) ok = near (notesSlow[i].onset, 1000.0 + 1000.0 * (double) i, 1.0e-6) && near (notesSlow[i].duration, 800.0, 1.0e-6);
        const auto slow = played (t, soundOf, 5.0);
        ok = ok && loudest (slow, 0.0, 2999.0) < 1.0e-6f && near (at (slow, 3500.0), 0.5, 1.0e-6) && loudest (slow, 4001.0, 5000.0) < 1.0e-6f;
        // Ungrouped as it stands: the blocks at their stretched places, the notes with the scale.
        auto open = t;
        const auto ids = open.ungroup (k, isNotes);
        bool stays = ids.size() == 2;
        for (const auto& id : ids)
        {
            const auto* p = open.find (id);
            stays = stays && p != nullptr && (isNotes (p->snippetId) ? near (p->start, 1000.0) && near (p->length, 4000.0) && near (p->scale, 2.0)
                                                                     : near (p->start, 3000.0) && near (p->length, 1000.0) && near (p->scale, 1.0));
        }
        ok = ok && stays && sameNotes (heard (open, roll), notesSlow);
        // Twice as fast: the sound begins halfway and is cut where the container ends.
        ok = ok && t.setScale (k, 0.5).isEmpty() && near (t.find (k)->length, 1000.0);
        flat = t.flattened (isNotes);
        fn = leaf (flat, notes);
        fs = leaf (flat, sound);
        ok = ok && fn != nullptr && fs != nullptr && near (fn->start, 1000.0) && near (fn->length, 1000.0) && near (fn->scale, 0.5)
                && near (fs->start, 1500.0) && near (fs->length, 500.0) && near (fs->scale, 1.0);
        const auto notesFast = heard (t, roll);
        ok = ok && notesFast.size() == 4 && near (notesFast[3].onset, 1750.0, 1.0e-6) && near (notesFast[3].duration, 200.0, 1.0e-6);
        checkRow (ok, "A container stretched to x2: the notes inside play at half their tempo (four notes one second apart, 800 ms long) and the sound is not stretched: it "
                      "begins twice as far into the container (at 3000 ms instead of 2000) and plays as it is, one second. Ungrouped then, the blocks stand at those places, the "
                      "block of notes at x2. At x0.50 the notes are twice as fast, and the sound begins after 500 ms and is cut where the container ends");
    }

    // --- A window ---
    {
        Surface w;
        const auto x = w.addTrack().id, y = w.addTrack().id;
        const auto first = w.addPlacement ("notes", x, 0.0, 2000.0).id;
        const auto sound = w.addPlacement ("steady", y, 2000.0, 1000.0, true).id;
        const auto last = w.addPlacement ("notes", x, 4000.0, 2000.0).id;
        const auto out = w.addPlacement ("steady", y, 5500.0, 500.0, true).id;
        const auto k = w.group ({ first, sound, last, out });
        bool ok = near (w.find (k)->length, 6000.0) && w.setStretch (k, false);
        // It shows its inside from 750 to 4500 ms, and stands at ten seconds.
        w.find (k)->offset = 750.0; w.find (k)->length = 3750.0; w.find (k)->start = 10000.0;
        const auto flat = w.flattened (isNotes);
        const auto* f1 = leaf (flat, first);
        const auto* f2 = leaf (flat, sound);
        const auto* f3 = leaf (flat, last);
        ok = ok && flat.placements.size() == 3 && leaf (flat, out) == nullptr && f1 != nullptr && f2 != nullptr && f3 != nullptr
                && near (f1->start, 10000.0) && near (f1->offset, 750.0) && near (f1->length, 1250.0)
                && near (f2->start, 11250.0) && near (f2->offset, 0.0) && near (f2->length, 1000.0)
                && near (f3->start, 13250.0) && near (f3->offset, 0.0) && near (f3->length, 500.0);
        // The same as the three parts placed by hand.
        Surface hand;
        const auto hx = hand.addTrack().id, hy = hand.addTrack().id;
        auto& h1 = hand.addPlacement ("notes", hx, 10000.0, 1250.0);
        h1.offset = 750.0;
        hand.addPlacement ("steady", hy, 11250.0, 1000.0, true);
        hand.addPlacement ("notes", hx, 13250.0, 500.0);
        const auto notes = heard (w, roll);
        ok = ok && sameNotes (notes, heard (hand, roll)) && ! notes.empty() && same (played (w, soundOf, 14.0), played (hand, soundOf, 14.0));
        bool second = false, third = false, late = false;
        for (const auto& n : notes) { second = second || near (n.onset, 10250.0, 1.0e-6); third = third || near (n.onset, 13250.0, 1.0e-6); late = late || n.onset > 13749.0; }
        ok = ok && second && third && ! late;
        checkRow (ok, "A window container shows a part of its inside (here from 750 to 4500 ms of it, standing at ten seconds): the block of notes that lies across the beginning "
                      "plays from where the window opens, the sound in the middle plays whole, the block across the end is cut there, and the sound that lies beyond the window "
                      "is not played. Notes and sound are the same as with the three parts placed by hand");
    }

    // --- Mute ---
    {
        const auto whole = played (s, soundOf, 7.5);
        auto m = s;
        m.find (g)->mute = true;
        const auto flatMuted = m.flattened (isNotes);
        bool ok = flatMuted.placements.size() == 1 && leaf (flatMuted, n2) != nullptr && loudest (played (m, soundOf, 7.5), 0.0, 7500.0) < 1.0e-6f && heard (m, roll).size() == 2;
        // One block inside.
        m = s;
        m.find (g)->inside->find (s1)->mute = true;
        auto sound = played (m, soundOf, 7.5);
        ok = ok && loudest (sound, 2500.0, 4000.0) < 1.0e-6f && loudest (sound, 6100.0, 6900.0) > 0.2f && heard (m, roll).size() == 6;
        // An inner track muted; an inner track solo.
        m = s;
        m.find (g)->inside->tracks[1].mute = true;
        ok = ok && loudest (played (m, soundOf, 7.5), 0.0, 7500.0) < 1.0e-6f && heard (m, roll).size() == 6;
        m = s;
        m.find (g)->inside->tracks[1].solo = true;
        ok = ok && same (played (m, soundOf, 7.5), whole) && heard (m, roll).size() == 2;         // (only the notes of the other container are left)
        // The track the container stands on muted, and another track solo: the whole container is silent.
        m = s;
        m.tracks[0].mute = true;
        auto flat = m.flattened (isNotes);
        bool silent = loudest (played (m, soundOf, 7.5), 0.0, 7500.0) < 1.0e-6f;
        for (const auto& t : flat.tracks) if (t.id.startsWith (g + "/")) silent = silent && t.mute;
        m = s;
        m.tracks[2].solo = true;
        flat = m.flattened (isNotes);
        silent = silent && loudest (played (m, soundOf, 7.5), 0.0, 7500.0) < 1.0e-6f;
        for (const auto& t : flat.tracks) silent = silent && (t.solo == (t.id == c || t.id.startsWith (g2 + "/")));
        ok = ok && silent && loudest (whole, 2600.0, 3900.0) > 0.2f;
        checkRow (ok, "Mute: a muted container plays nothing of its inside, notes or sound, and the rest of the surface plays on. A muted block inside is left out alone. "
                      "Inside, a muted track is silent and a solo track silences the others of that inside only. The track a container stands on, muted, silences all of it, "
                      "and so does a solo on another track");
    }

    // --- Gain and fades act on the sounds inside ---
    {
        Surface f;
        const auto x = f.addTrack().id, y = f.addTrack().id;
        const auto sound = f.addPlacement ("steady", x, 1000.0, 1000.0, true).id;
        f.find (sound)->fadeOut = 0.0;
        const auto notes = f.addPlacement ("notes", y, 1000.0, 2000.0).id;
        const auto notesBefore = heard (f, roll);
        const auto k = f.group ({ sound, notes });
        auto* box = f.find (k);
        box->gainDb = -6.0; box->fadeIn = 400.0; box->fadeOut = 1600.0;
        const double level = 0.5 * maket::gainFromDb (-6.0);
        const auto out = played (f, soundOf, 3.5);
        bool ok = near (at (out, 1200.0), level * 0.5, 1.0e-3) && near (at (out, 1100.0), level * 0.25, 1.0e-3) && near (at (out, 1400.0), level, 1.0e-3)
                  && near (at (out, 1500.0), level * 0.9375, 1.0e-3) && near (at (out, 1800.0), level * 0.75, 1.0e-3) && near (at (out, 1999.0), level * 0.625, 2.0e-3)
                  && loudest (out, 2001.0, 3500.0) < 1.0e-6f;
        const auto flat = f.flattened (isNotes);
        const auto* fn = leaf (flat, notes);
        const auto* fs = leaf (flat, sound);
        ok = ok && fn != nullptr && fs != nullptr && near (fn->gainDb, 0.0) && fn->outerFades.empty() && near (fs->gainDb, -6.0) && fs->outerFades.size() == 2
                && sameNotes (heard (f, roll), notesBefore) && notesBefore.size() == 4;
        // Ungrouped, the gain goes to the sound; the fades are given up.
        auto open = f;
        bool passed = false;
        for (const auto& id : open.ungroup (k, isNotes))
            if (const auto* p = open.find (id); p != nullptr && ! isNotes (p->snippetId)) passed = near (p->gainDb, -6.0) && near (p->fadeIn, 0.0) && near (p->fadeOut, 0.0);
        ok = ok && passed;
        checkRow (ok, "A container's gain and fades act on the sounds inside and leave the notes as they are. A steady sound of one second at the beginning of a container of two "
                      "seconds, with -6 dB, a fade in of 400 ms and a fade out of 1600 ms: the sound is at half its level, rises over the first 400 ms (a quarter of the way at "
                      "100 ms, half at 200) and falls from there along the container's fade out, so that it stands at 5/8 where it ends, halfway the container. The notes play as "
                      "before. Ungrouped, the sound keeps the -6 dB; the container's fades are given up");
    }

    // --- A cut through a container ---
    {
        Surface q;
        const auto x = q.addTrack().id, y = q.addTrack().id;
        const auto sound = q.addPlacement ("steady", x, 1000.0, 2000.0, true).id;
        const auto notes = q.addPlacement ("notes", y, 1000.0, 2000.0).id;
        const auto k = q.group ({ sound, notes });
        const auto whole = played (q, soundOf, 3.5);
        // Cut at a moment between two samples.
        const auto second = q.cutAt (k, 1800.3);
        bool ok = second.isNotEmpty() && q.placements.size() == 2 && q.find (second) != nullptr && q.find (second)->isContainer()
                  && near (q.find (k)->length, 800.3, 1.0e-9) && near (q.find (second)->start, 1800.3, 1.0e-9) && near (q.find (second)->offset, 800.3, 1.0e-9)
                  && near (q.find (second)->length, 1199.7, 1.0e-9) && near (q.find (k)->fadeOut, 0.0) && near (q.find (second)->fadeIn, 0.0)
                  && q.find (second)->inside->placements.size() == 2;
        // The two parts lying together: the sound runs on, sample for sample.
        ok = ok && same (played (q, soundOf, 3.5), whole) && near (at (whole, 1800.0), 0.5, 1.0e-6);
        bool onsets = true;
        const auto notesCut = heard (q, roll);
        for (double onset : { 1000.0, 1500.0, 2000.0, 2500.0 })
        {
            bool found = false;
            for (const auto& n : notesCut) found = found || near (n.onset, onset, 1.0e-6);
            onsets = onsets && found;
        }
        ok = ok && onsets;
        // The second part a second further: the first ends with the short fade of a cut, the second begins with it.
        q.find (second)->start += 1000.0;
        const auto apart = played (q, soundOf, 4.5);
        ok = ok && near (at (apart, 1795.0), 0.5, 1.0e-6) && at (apart, 1800.0) < 0.05f && at (apart, 1800.0) > 0.0f && loudest (apart, 1801.0, 2800.0) < 1.0e-6f
                && at (apart, 2800.5) < 0.05f && near (at (apart, 2806.0), 0.5, 1.0e-6) && near (at (apart, 3990.0), 0.5, 1.0e-6) && loudest (apart, 4001.0, 4500.0) < 1.0e-6f;
        checkRow (ok, "A container cut in two (here between two samples, through a sound and a block of notes inside): two containers, each with the whole inside, the first "
                      "showing it up to the cut and the second from there. While the two lie together the sound runs on unbroken, sample for sample as before the cut, and the "
                      "notes begin where they did. With the second part moved a second further, the sound of the first ends with the short fade of a cut (5 ms) and the sound of "
                      "the second begins with it: no click");

        // A window that ends inside a sound's own long fade: the sound fades as it did, up to where the window ends.
        Surface v;
        const auto vx = v.addTrack().id;
        const auto fading = v.addPlacement ("steady", vx, 0.0, 2000.0, true).id;
        v.find (fading)->fadeOut = 1000.0;
        const auto box = v.group ({ fading });
        bool fades = v.setStretch (box, false);
        v.find (box)->length = 1500.0;
        const auto out = played (v, soundOf, 2.0);
        fades = fades && near (at (out, 500.0), 0.5, 1.0e-6) && near (at (out, 1250.0), 0.375, 1.0e-3) && near (at (out, 1490.0), 0.255, 1.0e-3) && at (out, 1499.9) < 0.01f
                && loudest (out, 1500.5, 2000.0) < 1.0e-6f;
        checkRow (fades, "A sound's own fade stays where it is in the sound: a sound of two seconds that fades out over its second half, in a window container that ends after "
                         "1500 ms, is at three quarters of its level at 1250 ms and at about half where the window ends, and closes there with the short fade of a cut");
    }

    // --- A container in a container ---
    Surface nest;
    juce::String outerId, innerId;
    {
        const auto x = nest.addTrack().id, y = nest.addTrack().id;
        const auto sound = nest.addPlacement ("steady", x, 0.0, 2000.0, true).id;
        nest.find (sound)->fadeOut = 0.0;
        const auto notes = nest.addPlacement ("notes", y, 0.0, 2000.0).id;
        innerId = nest.group ({ sound, notes });
        const auto later = nest.addPlacement ("notes", x, 4000.0, 2000.0).id;
        outerId = nest.group ({ innerId, later });
        bool ok = nest.placements.size() == 1 && near (nest.find (outerId)->length, 6000.0) && nest.find (outerId)->inside->find (innerId) != nullptr
                  && nest.find (outerId)->inside->find (innerId)->isContainer() && nest.find (outerId)->name == "group 2"
                  && nest.find (outerId)->inside->find (innerId)->name == "group 1";
        // The levels by their path.
        auto* inside = nest.levelAt ({ outerId });
        auto* deepest = nest.levelAt ({ outerId, innerId });
        ok = ok && nest.levelAt ({}) == &nest && inside != nullptr && inside->placements.size() == 2 && deepest != nullptr && deepest->placements.size() == 2
                && nest.levelAt ({ outerId, "not a block" }) == nullptr && nest.levelAt ({ innerId }) == nullptr;
        // The outer one at x2, the inner one at x0.50, each with a fade in.
        ok = ok && nest.setScale (outerId, 2.0).isEmpty() && inside->setScale (innerId, 0.5).isEmpty() && near (inside->find (innerId)->length, 1000.0);
        inside = nest.levelAt ({ outerId });
        inside->find (innerId)->fadeIn = 500.0;
        nest.find (outerId)->fadeIn = 2000.0;
        const auto flat = nest.flattened (isNotes);
        const auto* fn = leaf (flat, notes);
        const auto* fs = leaf (flat, sound);
        const auto* fl = leaf (flat, later);
        ok = ok && flat.placements.size() == 3 && fn != nullptr && fs != nullptr && fl != nullptr
                && near (fn->start, 0.0) && near (fn->scale, 1.0) && near (fn->length, 2000.0)
                && near (fs->start, 0.0) && near (fs->length, 2000.0) && near (fs->offset, 0.0) && fs->outerFades.size() == 2
                && near (fl->start, 8000.0) && near (fl->scale, 2.0) && near (fl->length, 4000.0)
                && fs->id == outerId + "/" + innerId + "/" + sound && flat.trackIndex (outerId + "/" + innerId + "/" + x) >= 0;
        const auto notesNow = heard (nest, roll);
        ok = ok && notesNow.size() == 8 && near (notesNow[1].onset, 500.0, 1.0e-6) && near (notesNow[1].duration, 400.0, 1.0e-6) && near (notesNow[5].onset, 9000.0, 1.0e-6);
        const auto out = played (nest, soundOf, 2.5);
        ok = ok && near (at (out, 500.0), 0.5 * 0.5 * 0.25, 1.0e-3) && near (at (out, 900.0), 0.5 * 0.9 * 0.45, 1.0e-3) && near (at (out, 1500.0), 0.5 * 0.75, 1.0e-3)
                && loudest (out, 2001.0, 2500.0) < 1.0e-6f;
        checkRow (ok, "A container can be grouped with other blocks into a container, and each level is reached by its path. The outer one at x2 and the inner one at x0.50: the "
                      "notes of the inner one play at their own tempo again (x1); the sound in it, two seconds long, is cut short by the inner container alone (one second "
                      "long) and plays whole now that the outer one makes that window two seconds again; the block of notes beside it plays at x2. The fades of both containers act on the sound, one times the other: with a fade in of 500 ms on the inner one (a second on the surface) and of two "
                      "seconds on the outer one, the sound stands at 1/2 times 1/4 of its level after half a second");
    }

    // --- A container follows its inside ---
    {
        Surface k;
        const auto x = k.addTrack().id;
        const auto notes = k.addPlacement ("notes", x, 1000.0, 2000.0).id;
        const auto box = k.group ({ notes });
        auto* p = k.find (box);
        // Something is added inside, three seconds further.
        double was = p->inside->length();
        const auto added = p->inside->addPlacement ("notes", p->inside->tracks[0].id, 3000.0, 2000.0).id;
        Surface::followInside (*p, was);
        bool ok = near (was, 2000.0) && near (p->length, 5000.0) && near (p->start, 1000.0);
        // At x2 it grows by twice as much.
        ok = ok && k.setScale (box, 2.0).isEmpty() && near (k.find (box)->length, 10000.0);
        p = k.find (box);
        was = p->inside->length();
        p->inside->find (added)->start = 4000.0;
        Surface::followInside (*p, was);
        ok = ok && near (p->length, 12000.0);
        // And it shrinks again when the block goes.
        was = p->inside->length();
        p->inside->removePlacement (added);
        Surface::followInside (*p, was);
        ok = ok && near (p->length, 4000.0);
        // A container that shows a part of its inside keeps its window.
        was = p->inside->length();
        p->offset = 250.0; p->length = 1000.0;
        p->inside->addPlacement ("notes", p->inside->tracks[0].id, 3000.0, 2000.0);
        Surface::followInside (*p, was);
        ok = ok && near (p->length, 1000.0) && near (p->offset, 250.0);
        checkRow (ok, "A container that shows all of its inside goes on doing so when the inside changes: a block added inside three seconds further makes it three seconds longer "
                      "(at x2 six seconds for three), and it becomes shorter again when the block is taken away. A container that shows only a part of its inside keeps its window");
    }

    // --- The file ---
    {
        nest.find (outerId)->mute = true;
        nest.find (outerId)->name = "the whole";
        const auto text = nest.toJson();
        Surface back;
        bool ok = Surface::fromJson (text, back).wasOk() && back.toJson() == text && back.find (outerId) != nullptr && back.find (outerId)->isContainer()
                  && back.find (outerId)->mute && back.find (outerId)->name == "the whole" && near (back.find (outerId)->scale, 2.0) && back.find (outerId)->stretch;
        if (ok)
        {
            auto* deepest = back.levelAt ({ outerId, innerId });
            const auto* inner = back.find (outerId)->inside->find (innerId);
            ok = deepest != nullptr && deepest->placements.size() == 2 && deepest->tracks.size() == 2 && inner != nullptr && near (inner->scale, 0.5) && near (inner->fadeIn, 500.0)
                 && sameNotes (heard (back, roll), heard (nest, roll));
        }
        // A copy of a surface is a copy of its insides too.
        auto copy = nest;
        copy.find (outerId)->inside->placements.clear();
        ok = ok && nest.find (outerId)->inside->placements.size() == 2 && copy.find (outerId)->inside->placements.empty();
        // A surface without containers is written as it was before this stage.
        const auto plain = before.toJson();
        Surface plainBack;
        ok = ok && ! plain.contains ("\"inside\"") && Surface::fromJson (plain, plainBack).wasOk() && plainBack.toJson() == plain && plainBack.placements.size() == 4;
        checkRow (ok, "The surface's file keeps the containers with all that is inside them, however deep: written and read again, the container in the container is there with its "
                      "name, scales, kind, fade and mute, and plays the same notes. A copy of a surface does not share its insides with the original. A surface without containers "
                      "is written as before");
    }

    // --- The keys ---
    {
        maket::Bindings bindings (work.getChildFile ("keys of 13d.json"));
        const bool ok = bindings.get ("surface.group").toText() == "cmd+G" && bindings.get ("surface.ungroup").toText() == "shift+cmd+G"
                        && bindings.get ("surface.inside").toText() == "cmd+down" && bindings.get ("surface.up").toText() == "cmd+up" && bindings.allClashes().isEmpty();
        checkRow (ok, "The keys, as in Projet: cmd+G groups, shift+cmd+G ungroups, cmd+down goes inside the selected container and cmd+up comes back up one level. "
                      "They are in the table of keys, under \"Build surface\", and clash with no other key there");
    }

    // --- A project to try the stage on ---
    {
        const auto folder = temp.getChildFile ("written by Maket").getChildFile ("Containers of 13d by Maket");
        folder.deleteRecursively();
        maket::Project project;
        juce::StringArray said;
        bool ok = maket::Project::create (folder, rate, 442.0, project).wasOk();
        juce::String figure, answer, tone;
        ok = ok && project.addRoll ("figure", phrase (8, 500.0, 400.0), figure).wasOk() && project.addRoll ("answer", phrase (6, 700.0, 500.0), answer).wasOk();
        const auto wav = work.getChildFile ("a tone for 13d.wav");
        wav.deleteFile();
        {
            juce::AudioBuffer<float> buffer (1, 96000);
            for (int i = 0; i < 96000; ++i) buffer.setSample (0, i, (float) (0.4 * std::sin (2.0 * 3.14159265358979323846 * 330.0 * i / rate) * std::exp (-i / 60000.0)));
            std::unique_ptr<juce::OutputStream> stream = wav.createOutputStream();
            juce::WavAudioFormat format;
            auto writer = stream != nullptr ? format.createWriterFor (stream, juce::AudioFormatWriterOptions().withSampleRate (rate).withNumChannels (1).withBitsPerSample (24)) : nullptr;
            ok = ok && writer != nullptr && writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
        }
        ok = ok && project.importSound (wav, tone, said).wasOk();
        const double figureLength = project.find (figure) != nullptr ? project.find (figure)->length : 0.0;
        const double answerLength = project.find (answer) != nullptr ? project.find (answer)->length : 0.0;
        ok = ok && figureLength > 0.0 && answerLength > 0.0;

        Surface surface;
        const auto upper = surface.addTrack().id, middle = surface.addTrack().id, lower = surface.addTrack().id;
        surface.addTrack();
        surface.tracks[0].name = "Notes"; surface.tracks[1].name = "More notes"; surface.tracks[2].name = "Sound"; surface.tracks[3].name = "Free";
        surface.strip.surfaceLength = 60000.0;
        const auto phraseAt = [&] (double at)
        {
            juce::StringArray ids;
            ids.add (surface.addPlacement (figure, upper, at, figureLength).id);
            ids.add (surface.addPlacement (answer, middle, at + 2000.0, answerLength).id);
            ids.add (surface.addPlacement (tone, lower, at + 1000.0, 2000.0, true).id);
            ids.add (surface.addPlacement (tone, lower, at + 4000.0, 2000.0, true).id);
            return ids;
        };
        // As it stands; stretched; with gain and fades; a container in a container; and loose blocks to group.
        const auto plain = surface.group (phraseAt (0.0), "phrase");
        const auto slow = surface.group (phraseAt (9000.0), "phrase, slow");
        ok = ok && surface.setScale (slow, 1.5).isEmpty();
        const auto soft = surface.group (phraseAt (22000.0), "phrase, soft");
        if (auto* p = surface.find (soft)) { p->gainDb = -6.0; p->fadeIn = 1500.0; p->fadeOut = 3000.0; }
        auto twice = phraseAt (31000.0);
        const auto innerOne = surface.group (twice, "phrase");
        juce::StringArray both { innerOne };
        both.add (surface.addPlacement (answer, upper, 38000.0, answerLength).id);
        const auto nested = surface.group (both, "two levels");
        const auto loose = phraseAt (46000.0);
        ok = ok && plain.isNotEmpty() && nested.isNotEmpty() && surface.placements.size() == 8 && project.saveSurface (surface).wasOk();
        maket::Project again;
        Surface back;
        ok = ok && maket::Project::open (folder, again, said).wasOk() && again.loadSurface (back).wasOk() && back.placements.size() == 8
             && back.find (plain) != nullptr && back.find (plain)->isContainer() && back.find (plain)->inside->placements.size() == 4 && back.find (plain)->inside->tracks.size() == 3
             && back.find (slow) != nullptr && near (back.find (slow)->scale, 1.5) && back.find (soft) != nullptr && near (back.find (soft)->fadeOut, 3000.0)
             && back.levelAt ({ nested, innerOne }) != nullptr && back.levelAt ({ nested, innerOne })->placements.size() == 4 && back.find (loose[0]) != nullptr
             && back.flattened ([&again] (const juce::String& id) { const auto* info = again.find (id); return info != nullptr && info->kind == "notes"; }).placements.size() == 21;
        checkRow (ok, "A project to try this stage on is written to `Temp/written by Maket/Containers of 13d by Maket`: two snippets of notes and a sound, and a surface of a minute "
                      "with a phrase of four blocks on three tracks five times: as a container, as a container at x1.50, as a container with -6 dB and fades, as a container "
                      "inside a container, and as loose blocks to group. Opened again it has all of it: eight blocks on the surface, twenty-one that play");
    }
    line();
}
