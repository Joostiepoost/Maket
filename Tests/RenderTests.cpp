// RenderTests.cpp — stage 14a: the render. A level of the build surface written out as one roll: the notes of its
// blocks where they sound, one voice for every voice name, windows and stretch as they play, through containers,
// without what is muted; every sound as a placeholder note in a silent voice; markers, the proportion strip, and
// where each note came from; the render kept as a snippet of the library.

#include <JuceHeader.h>
#include <map>

#include "TestReport.h"
#include "../Source/Formats/BachRoll.h"
#include "../Source/Model/CurveEdit.h"
#include "../Source/Model/Project.h"
#include "../Source/Model/Render.h"
#include "../Source/Model/SlotPlan.h"
#include "../Source/Model/Surface.h"

using namespace testreport;
using maket::Surface;
namespace render = maket::render;

namespace
{
    const double rate = 48000.0;

    bool near (double a, double b, double within = 1.0e-6)      { return std::abs (a - b) < within; }

    /** What a library would hold, without a project: rolls by id (every other id is a sound), names, the standard slot table. */
    struct Shelf
    {
        maket::slots::Plan plan;
        std::map<juce::String, std::shared_ptr<const maket::Roll>> rolls;
        std::map<juce::String, juce::String> names;
        juce::StringArray instruments;      // the order of the project's list; empty: none known

        render::Sources sources() const
        {
            render::Sources s;
            s.isNotes = [this] (const juce::String& id) { return rolls.count (id) > 0; };
            s.rollOf = [this] (const juce::String& id) { const auto f = rolls.find (id); return f != rolls.end() ? f->second : nullptr; };
            s.nameOf = [this] (const juce::String& id) { const auto f = names.find (id); return f != names.end() ? f->second : id; };
            s.soundText = [] (const juce::String& id) { return id + " - Sounds/" + id + ".flac"; };
            s.rank = [this] (const juce::String& instrument, const juce::String&) { return instruments.indexOf (instrument); };
            s.plan = &plan;
            return s;
        }

        /** An empty roll on the standard table, with these voices on that engine. */
        maket::Roll empty (const juce::StringArray& voices, const juce::String& engine = "conTimbre") const
        {
            maket::Roll roll;
            maket::HeaderEntry table;
            table.name = "slotinfo";
            roll.header.push_back (table);
            roll.slotInfo = plan.slotInfo();
            for (const auto& name : voices)
            {
                maket::Voice v;
                v.name = name;
                v.clef = "G";
                v.engine = engine;
                roll.voices.push_back (v);
            }
            return roll;
        }
        void put (const juce::String& id, const maket::Roll& roll, const juce::String& name = {})
        {
            rolls[id] = std::make_shared<const maket::Roll> (roll);
            names[id] = name.isNotEmpty() ? name : id;
        }
    };

    maket::Note& add (maket::Roll& roll, int voice, double onset, double cents, double duration, int velocity = 90)
    {
        maket::Chord chord;
        chord.onset = onset;
        maket::Note note;
        note.cents = cents;
        note.duration = duration;
        note.velocity = velocity;
        chord.notes.push_back (note);
        auto& chords = roll.voices[(size_t) voice].chords;
        chords.push_back (chord);
        return chords.back().notes.back();
    }

    void setText (maket::Note& note, int slot, const juce::String& text)
    {
        maket::SlotValue value;
        value.number = slot;
        value.content.items.push_back (maket::Llll::makeSymbol (text));
        note.slots.push_back (value);
    }

    juce::String textOf (const maket::Note& note, int slot)
    {
        const auto* value = note.slot (slot);
        return value != nullptr && value->content.size() == 1 && value->content[0].isSymbol() ? value->content[0].text : juce::String();
    }

    maket::Marker marker (double position, const juce::String& name, const juce::String& role = "none")
    {
        maket::Marker m;
        m.position = position;
        m.names.items.push_back (maket::Llll::makeSymbol (name));
        m.role = role;
        return m;
    }

    const maket::Voice* voiceNamed (const maket::Roll& roll, const juce::String& name)
    {
        for (const auto& v : roll.voices) if (v.name == name) return &v;
        return nullptr;
    }

    juce::StringArray voiceNames (const maket::Roll& roll)
    {
        juce::StringArray names;
        for (const auto& v : roll.voices) names.add (v.name);
        return names;
    }

    juce::StringArray markerNames (const maket::Roll& roll)
    {
        juce::StringArray names;
        for (const auto& m : roll.markers) names.add (m.nameAsText() + "@" + juce::String (juce::roundToInt (m.position)));
        return names;
    }

    /** The onsets of a voice's chords, rounded to ms. */
    juce::String onsets (const maket::Voice* voice)
    {
        juce::StringArray times;
        if (voice != nullptr) for (const auto& c : voice->chords) times.add (juce::String (juce::roundToInt (c.onset)));
        return times.joinIntoString (" ");
    }

    bool anyFlag (const maket::Roll& roll, int flag)
    {
        for (const auto& v : roll.voices)
        {
            if ((v.flags & flag) != 0) return true;
            for (const auto& c : v.chords)
            {
                if ((c.flags & flag) != 0) return true;
                for (const auto& n : c.notes) if ((n.flags & flag) != 0) return true;
            }
        }
        return false;
    }

    /** Every note's source, voice by voice, as one text. */
    juce::String allSources (const maket::Roll& roll)
    {
        juce::String text;
        for (const auto& v : roll.voices)
            for (const auto& c : v.chords)
                for (const auto& n : c.notes) text << n.source << ";";
        return text;
    }

    bool writeTone (const juce::File& wav, double hertz, int samples = 96000)
    {
        wav.deleteFile();
        juce::AudioBuffer<float> buffer (1, samples);
        for (int i = 0; i < samples; ++i) buffer.setSample (0, i, (float) (0.4 * std::sin (2.0 * 3.14159265358979323846 * hertz * i / rate) * std::exp (-i / 60000.0)));
        std::unique_ptr<juce::OutputStream> stream = wav.createOutputStream();
        juce::WavAudioFormat format;
        auto writer = stream != nullptr ? format.createWriterFor (stream, juce::AudioFormatWriterOptions().withSampleRate (rate).withNumChannels (1).withBitsPerSample (24)) : nullptr;
        return writer != nullptr && writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
    }

    /** Three notes of 400 ms, one every 500 ms, in voice 0. */
    void threeNotes (maket::Roll& roll, int voice = 0, double cents = 6000.0)
    {
        for (int i = 0; i < 3; ++i) add (roll, voice, i * 500.0, cents + 200.0 * i, 400.0);
    }

    /** The trial project of step 14: what it holds is told in the row that writes it. */
    struct Trial
    {
        juce::String fig, ans, tone, low, cell;
        double figLength = 0.0, ansLength = 0.0;
        Surface surface;
    };

    bool makeTrial (const juce::File& trial, const juce::File& work, maket::Project& made, Trial& t)
    {
        juce::StringArray said;
        auto& fig = t.fig; auto& ans = t.ans; auto& tone = t.tone; auto& low = t.low; auto& cell = t.cell;
        bool ok = maket::Project::create (trial, rate, 442.0, made).wasOk()
                  && made.newRoll ("figure", { { "flute", "G" }, { "cello", "F" } }, maket::playing::VoiceEngine::synth, fig).wasOk()
                  && made.newRoll ("answer", { { "flute", "G" }, { "viola", "Alto" } }, maket::playing::VoiceEngine::synth, ans).wasOk();
        maket::Roll figure, answer;
        ok = ok && made.loadRoll (fig, figure, said).wasOk() && made.loadRoll (ans, answer, said).wasOk();
        if (ok)
        {
            // The figure: a rising line in the flute with a glide on its last note, a long cello note with a swell under it.
            for (int i = 0; i < 6; ++i) add (figure, 0, i * 500.0, 7200.0 + 200.0 * ((i * 2) % 5), 400.0, 70 + 5 * i);
            auto& last = add (figure, 0, 3000.0, 7900.0, 1500.0);
            last.breakpoints = { maket::Breakpoint(), maket::Breakpoint() };
            last.breakpoints[1].position = 1.0;
            last.breakpoints[1].cents = -300.0;
            auto& pedal = add (figure, 1, 0.0, 4800.0, 4500.0, 60);
            maket::curves::setPoints (pedal, 2, { { 0.0, 0.2, 0.0 }, { 2500.0, 0.9, 0.0 }, { 4500.0, 0.1, 0.0 } });
            figure.markers = { marker (1500.0, "peak") };
            // The answer: the flute comes down, the viola holds two notes.
            for (int i = 0; i < 5; ++i) add (answer, 0, i * 600.0, 8000.0 - 150.0 * i, 500.0, 85 - 5 * i);
            add (answer, 1, 0.0, 6000.0, 1400.0, 64);
            add (answer, 1, 1500.0, 5800.0, 1500.0, 64);
            ok = made.saveRoll (fig, figure).wasOk() && made.saveRoll (ans, answer).wasOk();
        }
        const auto wav = work.getChildFile ("tone.wav"), wav2 = work.getChildFile ("low tone.wav");
        ok = ok && writeTone (wav, 330.0, 144000) && made.importSound (wav, tone, said).wasOk() && writeTone (wav2, 110.0, 192000) && made.importSound (wav2, low, said).wasOk();
        const double figLength = ok ? made.find (fig)->length : 0.0, ansLength = ok ? made.find (ans)->length : 0.0;

        // "cell": the figure with the tone under it, kept in the library.
        Surface inCell;
        { const auto a = inCell.addTrack().id, b = inCell.addTrack().id; inCell.tracks[0].name = "Notes"; inCell.tracks[1].name = "Sound";
          inCell.addPlacement (fig, a, 0.0, figLength); inCell.addPlacement (tone, b, 500.0, 3000.0, true); }
        ok = ok && made.keepContainer ("cell", inCell, cell).wasOk();

        auto& surface = t.surface;
        surface = {};
        const auto winds = surface.addTrack().id, strings = surface.addTrack().id, tape = surface.addTrack().id, room = surface.addTrack().id;
        surface.tracks[0].name = "Lines"; surface.tracks[1].name = "Answers"; surface.tracks[2].name = "Tape"; surface.tracks[3].name = "Room";
        surface.strip.surfaceLength = 40000.0;
        surface.strip.shown = true;
        if (auto* mark = surface.addMark ("turn", 0.5)) ok = ok && surface.setMark (mark->id, "golden").wasOk();
        // The figure, and the answer over its end; two sounds that cross on one track and one on another; the cell at x1.50;
        // the answer as a window; a muted block; the figure once more at the end.
        surface.addPlacement (fig, winds, 0.0, figLength);
        surface.addPlacement (ans, strings, 3000.0, ansLength);
        surface.addPlacement (low, tape, 1000.0, 4000.0, true);
        surface.addPlacement (tone, tape, 4000.0, 3000.0, true);
        surface.addPlacement (tone, room, 8000.0, 2000.0, true);
        const auto slowCell = surface.addLinked (cell, made.keptLookup() (cell), winds, 12000.0).id;
        ok = ok && surface.setScale (slowCell, 1.5).isEmpty();
        auto& window = surface.addPlacement (ans, strings, 22000.0, 1500.0);
        window.offset = 800.0;
        surface.addPlacement (fig, strings, 26000.0, figLength).mute = true;
        surface.addPlacement (fig, winds, 32000.0, figLength);
        t.figLength = figLength;
        t.ansLength = ansLength;
        return ok && surface.placements.size() == 9 && made.saveSurface (surface).wasOk();
    }
}

void testRender (const juce::File& work, const juce::File& temp)
{
    line ("## 68. The render (stage 14a)");
    line();
    line ("A render writes a level of the build surface out as one roll: a new starting point for work in Maket or elsewhere, not something made for playing. "
          "The blocks of notes become notes, at the time, the length and the scale their blocks give them, through every container; there is one voice for every "
          "voice name; a block of sound becomes a placeholder note in a silent voice, as long as the block, with the sound's name and file in slot 1. What is muted "
          "is left out. The markers and the proportion strip come along, and every note remembers the block and the note it came from. A render is kept as a snippet "
          "of notes in the folder \"Renders\" of the library. These rows are about that; the Render window is tried by hand.");
    line();
    line ("| Check | Passed |");
    line ("|---|---|");

    // --- A block of notes, as it is ---
    {
        Shelf shelf;
        auto roll = shelf.empty ({ "flute" });
        auto& first = add (roll, 0, 0.0, 6000.0, 400.0, 80);
        setText (first, 1, "fl.ord");
        maket::curves::setPoints (first, 2, { { 0.0, 0.2, 0.0 }, { 400.0, 0.9, 0.0 } });
        auto& second = add (roll, 0, 500.0, 6250.0, 400.0, 64);
        second.breakpoints = { maket::Breakpoint(), maket::Breakpoint() };
        second.breakpoints[1].position = 1.0;
        second.breakpoints[1].cents = 200.0;
        shelf.put ("notesA", roll, "figure");

        Surface surface;
        const auto track = surface.addTrack().id;
        const auto block = surface.addPlacement ("notesA", track, 2000.0, 1000.0).id;
        const auto out = render::render (surface, {}, shelf.sources());
        const auto* flute = voiceNamed (out.roll, "flute");
        bool ok = out.roll.voices.size() == 1 && flute != nullptr && flute->chords.size() == 2 && out.notes == 2 && out.noteBlocks == 1 && out.sounds == 0
                  && near (out.origin, 0.0) && near (out.length, 2900.0) && out.remarks.isEmpty() && maket::slots::follows (out.roll, shelf.plan);
        if (ok)
        {
            const auto& a = flute->chords[0].notes[0];
            const auto& b = flute->chords[1].notes[0];
            const auto from = render::NoteSource::fromText (b.source);
            ok = near (flute->chords[0].onset, 2000.0) && near (flute->chords[1].onset, 2500.0)
                 && near (a.cents, 6000.0) && near (a.duration, 400.0) && a.velocity == 80 && textOf (a, 1) == "fl.ord"
                 && maket::Llll::sameContent (a.slot (2)->content, first.slot (2)->content)
                 && near (b.cents, 6250.0) && b.velocity == 64 && b.breakpoints.size() == 2 && near (b.breakpoints[1].cents, 200.0)
                 && flute->engine == "conTimbre" && flute->clef == "G"
                 && from.block == block && from.snippet == "notesA" && from.voice == 0 && from.chord == 1 && from.note == 0
                 && render::NoteSource::fromText (a.source).chord == 0;
        }
        checkRow (ok, "A block of notes that begins at 2 s gives its notes 2 s later than they stand in the snippet, each with its pitch, length, velocity, glide and "
                      "the content of its slots as they are, in a voice with the name, the clef and the engine of the snippet's voice. The render has the project's "
                      "slot table. Every note says which block it came from and which note of the snippet it was");
    }

    // --- One voice for every name ---
    {
        Shelf shelf;
        auto a = shelf.empty ({ "flute", "cello" });
        add (a, 0, 500.0, 7200.0, 400.0);
        add (a, 1, 0.0, 4800.0, 900.0);
        shelf.put ("notesA", a);
        auto b = shelf.empty ({ "flute", "viola" });
        add (b, 0, 0.0, 7400.0, 300.0);
        add (b, 0, 300.0, 7500.0, 400.0);
        add (b, 1, 100.0, 6000.0, 400.0);
        shelf.put ("notesB", b);

        Surface surface;
        const auto t1 = surface.addTrack().id, t2 = surface.addTrack().id;
        surface.addPlacement ("notesA", t1, 0.0, 1000.0);
        surface.addPlacement ("notesB", t2, 300.0, 1000.0);
        const auto out = render::render (surface, {}, shelf.sources());
        const auto* flute = voiceNamed (out.roll, "flute");
        // The flute: 300 and 600 from the second snippet, 500 from the first; 500 to 900 and 600 to 1000 sound together.
        bool ok = voiceNames (out.roll) == juce::StringArray ({ "flute", "cello", "viola" }) && onsets (flute) == "300 500 600" && out.notes == 5
                  && flute->chords[1].notes.size() == 1 && flute->chords[2].notes.size() == 1 && near (flute->chords[1].notes[0].duration, 400.0);

        // In the order of the project's instruments.
        shelf.instruments = { "viola", "flute", "cello" };
        ok = ok && voiceNames (render::render (surface, {}, shelf.sources()).roll) == juce::StringArray ({ "viola", "flute", "cello" });

        // A voice of the same name on another engine: a staff of its own.
        auto c = shelf.empty ({ "flute" }, "synth");
        add (c, 0, 0.0, 6000.0, 200.0);
        shelf.put ("notesC", c);
        surface.addPlacement ("notesC", t2, 2000.0, 500.0);
        const auto mixed = render::render (surface, {}, shelf.sources());
        const auto* other = voiceNamed (mixed.roll, "flute (synth)");
        ok = ok && mixed.roll.voices.size() == 4 && other != nullptr && other->engine == "synth" && other->chords.size() == 1 && other->playsOn() == "flute"
                && onsets (voiceNamed (mixed.roll, "flute")) == "300 500 600" && mixed.remarks.size() == 1;
        checkRow (ok, "Two snippets that both have a voice \"flute\" lie over each other: the render has one flute staff with the notes of both, in the order of their "
                      "times, and two notes that sound together stay two notes. With the cello of the one and the viola of the other that makes three voices, in the "
                      "order of the project's list of instruments. A voice \"flute\" that plays on another engine gets a staff of its own, \"flute (synth)\", and a "
                      "remark says so, because the slots of two engines mean different things");
    }

    // --- A window, and a stretch ---
    {
        Shelf shelf;
        auto roll = shelf.empty ({ "flute" });
        auto& x = add (roll, 0, 0.0, 6000.0, 1000.0);
        x.breakpoints = { maket::Breakpoint(), maket::Breakpoint() };
        x.breakpoints[1].position = 1.0;
        x.breakpoints[1].cents = 400.0;
        maket::curves::setPoints (x, 2, { { 0.0, 0.2, 0.0 }, { 1000.0, 0.8, 0.0 } });
        add (roll, 0, 1200.0, 6500.0, 300.0);
        add (roll, 0, 1800.0, 6700.0, 1000.0);
        add (roll, 0, 3500.0, 6900.0, 500.0);
        shelf.put ("notesA", roll);

        Surface surface;
        const auto track = surface.addTrack().id;
        auto& window = surface.addPlacement ("notesA", track, 5000.0, 2000.0);
        window.offset = 400.0;
        const auto out = render::render (surface, {}, shelf.sources());
        const auto* flute = voiceNamed (out.roll, "flute");
        bool ok = flute != nullptr && onsets (flute) == "5000 5800 6400" && out.cut == 2 && out.notes == 3;
        if (ok)
        {
            const auto& head = flute->chords[0].notes[0];
            const auto level = maket::curves::pointsOf (head, 2);
            ok = near (head.duration, 600.0) && near (head.cents, 6160.0) && head.breakpoints.size() == 2 && near (head.breakpoints.back().cents, 240.0)
                 && level.size() == 2 && near (level[0].x, 0.0) && near (level[0].y, 0.44) && near (level[1].x, 600.0) && near (level[1].y, 0.8)
                 && near (flute->chords[1].notes[0].duration, 300.0) && near (flute->chords[2].notes[0].duration, 600.0)
                 && render::NoteSource::fromText (head.source).chord == 0 && render::NoteSource::fromText (flute->chords[2].notes[0].source).chord == 2;
        }

        Surface slow;
        const auto slowTrack = slow.addTrack().id;
        const auto id = slow.addPlacement ("notesA", slowTrack, 1000.0, 4000.0).id;
        ok = ok && slow.setStretch (id, true) && slow.setScale (id, 1.5).isEmpty();
        const auto stretched = render::render (slow, {}, shelf.sources());
        const auto* slowFlute = voiceNamed (stretched.roll, "flute");
        ok = ok && slowFlute != nullptr && onsets (slowFlute) == "1000 2800 3700 6250" && stretched.cut == 0;
        if (ok)
        {
            const auto& head = slowFlute->chords[0].notes[0];
            const auto level = maket::curves::pointsOf (head, 2);
            ok = near (head.duration, 1500.0) && near (head.cents, 6000.0) && near (head.breakpoints.back().cents, 400.0)
                 && level.size() == 2 && near (level[1].x, 1500.0) && near (level[1].y, 0.8) && near (slowFlute->chords[3].notes[0].duration, 750.0);
        }
        checkRow (ok, "A block that shows its snippet from 0.4 s for 2 s gives the notes of that part. A note of 1 s that began before it comes along with the 0.6 s that "
                      "are left: it begins where the block begins, on the pitch its glide had reached (160 of 400 cents), and its level curve goes on from the height "
                      "it had there (0.44) to its end. A note that still sounds where the part ends is cut there, and a note after the part is not in the render. A "
                      "block stretched to x1.50 gives every onset and length one and a half times as long, and the curves with them");
    }

    // --- Through containers ---
    {
        Shelf shelf;
        auto roll = shelf.empty ({ "flute" });
        threeNotes (roll);
        shelf.put ("notesA", roll, "figure");
        shelf.names["tone"] = "tone";

        Surface surface;
        const auto t1 = surface.addTrack().id, t2 = surface.addTrack().id;
        const juce::String n = surface.addPlacement ("notesA", t1, 1000.0, 1400.0).id, s = surface.addPlacement ("tone", t2, 500.0, 2000.0, true).id;
        const auto c = surface.group (juce::StringArray { n, s }, "pair");
        bool ok = c.isNotEmpty() && surface.setScale (c, 2.0).isEmpty();
        const auto isNotes = [&shelf] (const juce::String& id) { return shelf.rolls.count (id) > 0; };
        const auto flat = surface.flattened (isNotes);
        const maket::Placement* leaf = nullptr;
        for (const auto& p : flat.placements) if (isNotes (p.snippetId)) leaf = &p;
        const auto out = render::render (surface, {}, shelf.sources());
        const auto* flute = voiceNamed (out.roll, "flute");
        const auto* sound = out.roll.voices.size() == 2 ? &out.roll.voices[1] : nullptr;
        ok = ok && leaf != nullptr && near (leaf->start, 1500.0) && near (leaf->scale, 2.0) && flute != nullptr && onsets (flute) == "1500 2500 3500"
                && near (flute->chords[0].notes[0].duration, 800.0) && render::NoteSource::fromText (flute->chords[2].notes[0].source).block == c + "/" + n
                && sound != nullptr && sound->name == surface.tracks[0].name + " (sound)" && sound->chords.size() == 1
                && near (sound->chords[0].onset, 500.0) && near (sound->chords[0].notes[0].duration, 2000.0)
                && render::NoteSource::fromText (sound->chords[0].notes[0].source).block == c + "/" + s;

        // The level inside the container, in its own time.
        const auto inside = render::render (*surface.find (c)->inside, {}, shelf.sources());
        ok = ok && onsets (voiceNamed (inside.roll, "flute")) == "500 1000 1500" && inside.roll.voices.size() == 2 && near (inside.roll.voices[1].chords[0].onset, 0.0)
                && render::NoteSource::fromText (inside.roll.voices[0].chords[0].notes[0].source).block == n;
        checkRow (ok, "A container at x2.00 that holds a block of notes and a sound: the notes stand where they sound on the surface, twice as far apart and twice as "
                      "long as in the snippet, and say that they came from the block inside that container. The sound is not stretched: its placeholder is as long as "
                      "the sound, in the voice of the track the container lies on. Rendering the level inside the container gives the same blocks in the container's "
                      "own time, unstretched");
    }

    // --- What is muted is left out ---
    {
        Shelf shelf;
        for (const auto& id : { "notesA", "notesB", "notesC", "notesD" })
        {
            auto roll = shelf.empty ({ juce::String (id).getLastCharacters (1) });
            threeNotes (roll);
            shelf.put (id, roll);
        }
        Surface surface;
        const auto t1 = surface.addTrack().id, t2 = surface.addTrack().id, t3 = surface.addTrack().id;
        surface.addPlacement ("notesA", t1, 0.0, 1400.0);
        surface.addPlacement ("notesB", t2, 0.0, 1400.0).mute = true;
        const auto inC = surface.addPlacement ("notesC", t1, 5000.0, 1400.0).id;
        const auto c = surface.group (juce::StringArray { inC }, "held");
        surface.find (c)->mute = true;
        surface.addPlacement ("notesD", t3, 0.0, 1400.0);
        surface.addPlacement ("tone", t3, 2000.0, 1000.0, true);
        surface.tracks[2].mute = true;
        const auto muted = render::render (surface, {}, shelf.sources());
        bool ok = voiceNames (muted.roll) == juce::StringArray { juce::String ("A") } && muted.notes == 3 && muted.sounds == 0 && muted.roll.markers.size() == 1;

        // A solo on the third track: only what lies there.
        surface.tracks[2].mute = false;
        surface.tracks[2].solo = true;
        const auto solo = render::render (surface, {}, shelf.sources());
        ok = ok && voiceNames (solo.roll) == juce::StringArray { juce::String ("D"), surface.tracks[2].name + " (sound)" } && solo.notes == 3 && solo.sounds == 1;

        // Inside a snippet: its muted notes, chords and voices, and what a solo there silences.
        auto inner = shelf.empty ({ "one", "two" });
        threeNotes (inner, 0);
        threeNotes (inner, 1);
        inner.voices[0].chords[0].notes[0].flags = maket::flagMuted;
        inner.voices[0].chords[1].flags = maket::flagMuted;
        inner.voices[1].flags = maket::flagMuted;
        shelf.put ("notesE", inner);
        Surface one;
        const auto only = one.addTrack().id;
        one.addPlacement ("notesE", only, 0.0, 1400.0);
        const auto within = render::render (one, {}, shelf.sources());
        ok = ok && voiceNames (within.roll) == juce::StringArray { juce::String ("one") } && onsets (voiceNamed (within.roll, "one")) == "1000";
        inner.voices[0].chords[0].notes[0].flags = 0;
        inner.voices[0].chords[1].flags = 0;
        inner.voices[1].flags = 0;
        inner.voices[1].chords[2].notes[0].flags = maket::flagSolo | maket::flagLocked;
        shelf.put ("notesE", inner);
        const auto soloed = render::render (one, {}, shelf.sources());
        ok = ok && voiceNames (soloed.roll) == juce::StringArray { juce::String ("two") } && onsets (voiceNamed (soloed.roll, "two")) == "1000"
                && ! anyFlag (soloed.roll, maket::flagSolo) && ! anyFlag (within.roll, maket::flagMuted) && anyFlag (soloed.roll, maket::flagLocked);
        checkRow (ok, "Left out of a render: a muted block, a muted container with all that is in it, the blocks of a muted track (notes and sound), and with a solo on "
                      "one track everything on the others, with their markers. Inside a snippet its muted notes, chords and voices are left out, and with a solo there "
                      "everything that is not solo. No note of a render is muted or solo; a locked note stays locked");
    }

    // --- Sounds as placeholder notes ---
    {
        Shelf shelf;
        auto roll = shelf.empty ({ "flute" });
        threeNotes (roll);
        shelf.put ("notesA", roll);
        Surface surface;
        const auto t1 = surface.addTrack().id, t2 = surface.addTrack().id, t3 = surface.addTrack().id;
        surface.tracks[0].name = "Tape";
        surface.tracks[1].name = "Room";
        const juce::String s1 = surface.addPlacement ("rain", t1, 0.0, 3000.0, true).id, s2 = surface.addPlacement ("wind", t1, 2000.0, 3000.0, true).id;
        surface.addPlacement ("rain", t1, 6000.0, 1000.0, true).offset = 500.0;
        surface.addPlacement ("bell", t2, 1000.0, 500.0, true);
        surface.addPlacement ("notesA", t3, 0.0, 1400.0);
        const auto out = render::render (surface, {}, shelf.sources());
        bool ok = voiceNames (out.roll) == juce::StringArray ({ "flute", "Tape (sound)", "Room (sound)" }) && out.sounds == 4 && out.soundBlocks == 4 && out.notes == 3;
        if (ok)
        {
            const auto& tape = out.roll.voices[1];
            const auto& room = out.roll.voices[2];
            const auto& pitches = render::placeholderPitches();
            const auto from = render::NoteSource::fromText (tape.chords[1].notes[0].source);
            ok = tape.engine == "silent" && tape.midiChannel == 4 && tape.clef == "Percussion" && onsets (&tape) == "0 2000 6000" && onsets (&room) == "1000"
                 && near (tape.chords[0].notes[0].duration, 3000.0) && near (tape.chords[1].notes[0].duration, 3000.0) && near (tape.chords[2].notes[0].duration, 1000.0)
                 && near (room.chords[0].notes[0].duration, 500.0)
                 && textOf (tape.chords[0].notes[0], 1).startsWith ("rain - Sounds/rain.flac - from 0 s") && textOf (tape.chords[1].notes[0], 1).startsWith ("wind - Sounds/wind.flac - ")
                 && textOf (room.chords[0].notes[0], 1).startsWith ("bell - Sounds/bell.flac - ")
                 && near (tape.chords[0].notes[0].cents, pitches[0]) && near (tape.chords[1].notes[0].cents, pitches[1]) && near (tape.chords[2].notes[0].cents, pitches[0])
                 && from.block == s2 && from.snippet == "wind" && from.voice < 0 && render::NoteSource::fromText (tape.chords[0].notes[0].source).block == s1;
        }
        checkRow (ok, "Every block of sound becomes a placeholder note that begins where the block begins and is as long as the block, with the sound's name and its "
                      "file in the project as text in slot 1. The placeholders of one track stand in one voice, named after the track (\"Tape (sound)\"), on the engine "
                      "\"silent\", so nothing of it plays; these voices come after the voices of notes, in the order of the tracks. Two sounds of one track that cross "
                      "get two different pitches, so that both stay readable. Each placeholder says which block it came from");
    }

    // --- Markers ---
    {
        Shelf shelf;
        auto roll = shelf.empty ({ "flute" });
        threeNotes (roll);
        roll.markers = { marker (100.0, "cpe1"), marker (300.0, "bar", "barline"), marker (600.0, "turn"), marker (5000.0, "late") };
        shelf.put ("notesA", roll, "figure");
        Surface surface;
        const auto t1 = surface.addTrack().id, t2 = surface.addTrack().id;
        surface.addPlacement ("notesA", t1, 2000.0, 1400.0);
        const auto inner = surface.addPlacement ("notesA", t2, 4000.0, 1400.0).id;
        surface.group (juce::StringArray { inner }, "pair");
        const auto out = render::render (surface, {}, shelf.sources());
        render::Request bare;
        bare.blockMarkers = false;
        const auto without = render::render (surface, bare, shelf.sources());
        const bool ok = markerNames (out.roll) == juce::StringArray ({ "figure@2000", "cpe1@2100", "turn@2600", "pair@4000", "cpe1@4100", "turn@4600" })
                        && markerNames (without.roll) == juce::StringArray ({ "cpe1@2100", "turn@2600", "cpe1@4100", "turn@4600" });
        checkRow (ok, "The markers of a snippet come along at their moments, through a container as well, a command to the ePlayer among them; a marker outside the "
                      "part a block shows does not, and neither do the bars of a snippet in musical time. A marker with the name of every block of the rendered level "
                      "stands where the block begins (the container's name for a container); without that option only the snippets' own markers are there");
    }

    // --- What is rendered ---
    {
        Shelf shelf;
        auto a = shelf.empty ({ "flute" });
        threeNotes (a);
        shelf.put ("notesA", a);
        auto b = shelf.empty ({ "cello" });
        threeNotes (b, 0, 4800.0);
        shelf.put ("notesB", b);
        Surface surface;
        const auto t1 = surface.addTrack().id, t2 = surface.addTrack().id, t3 = surface.addTrack().id;
        surface.addPlacement ("notesA", t1, 1000.0, 1400.0);
        const juce::String second = surface.addPlacement ("notesB", t2, 4000.0, 1400.0).id, sound = surface.addPlacement ("rain", t3, 3000.0, 3000.0, true).id;

        render::Request some;
        some.blocks = { second, sound };
        some.blockMarkers = false;
        const auto chosen = render::render (surface, some, shelf.sources());
        bool ok = near (chosen.origin, 3000.0) && voiceNames (chosen.roll) == juce::StringArray { juce::String ("cello"), surface.tracks[2].name + " (sound)" }
                  && onsets (voiceNamed (chosen.roll, "cello")) == "1000 1500 2000" && near (chosen.roll.voices[1].chords[0].onset, 0.0) && near (chosen.length, 3000.0);

        render::Request stretch;
        stretch.hasRange = true;
        stretch.from = 1200.0;
        stretch.to = 4300.0;
        const auto part = render::render (surface, stretch, shelf.sources());
        const auto* flute = voiceNamed (part.roll, "flute");
        const auto* cello = voiceNamed (part.roll, "cello");
        ok = ok && near (part.origin, 1200.0) && flute != nullptr && cello != nullptr && part.roll.voices.size() == 3 && onsets (flute) == "0 300 800" && onsets (cello) == "2800"
                && near (flute->chords[0].notes[0].duration, 200.0) && near (flute->chords[1].notes[0].duration, 400.0) && near (cello->chords[0].notes[0].duration, 300.0)
                && near (part.roll.voices[2].chords[0].onset, 1800.0) && near (part.roll.voices[2].chords[0].notes[0].duration, 1300.0) && part.cut == 2
                && near (part.length, 3100.0) && markerNames (part.roll) == juce::StringArray ({ "rain@1800", "notesB@2800" });
        checkRow (ok, "Rendering some of the blocks gives those blocks alone, and the render begins where the first of them begins. Rendering a stretch of time gives "
                      "what sounds in it, and the render begins where the stretch begins: a note that began before it comes along with what is left of it, a note "
                      "and a sound that go on after it end with it, and only the blocks that begin in the stretch get a marker with their name");
    }

    // --- The proportion strip ---
    {
        Shelf shelf;
        auto a = shelf.empty ({ "flute" });
        threeNotes (a);
        shelf.put ("notesA", a);
        Surface surface;
        const auto t1 = surface.addTrack().id;
        const juce::String first = surface.addPlacement ("notesA", t1, 2000.0, 1400.0).id, second = surface.addPlacement ("notesA", t1, 8000.0, 1400.0).id;
        surface.strip.surfaceLength = 20000.0;
        bool ok = true;
        if (auto* mark = surface.addMark ("turn", 0.5)) ok = surface.setMark (mark->id, "golden").wasOk(); else ok = false;
        const double golden = ok ? surface.marksShown()[0]->position : 0.0;

        const auto whole = render::render (surface, {}, shelf.sources());
        ok = ok && whole.strip.frame == "snippet" && near (whole.strip.surfaceLength, 20000.0) && whole.strip.marks.size() == 1 && whole.strip.marks[0].frame == "snippet"
                && whole.strip.marks[0].name == "turn" && near (whole.strip.marks[0].position, golden) && near (whole.strip.frameInRoll (whole.length).length, 20000.0)
                && whole.strip.denominators == surface.strip.denominators;

        // The strip measures a block, with a mark of its own in it.
        surface.frameBlock (first);
        ok = ok && surface.addMark ("half", 0.5) != nullptr;
        const auto onBlock = render::render (surface, {}, shelf.sources());
        const auto frame = onBlock.strip.frameInRoll (onBlock.length);
        ok = ok && onBlock.strip.frame == "span" && near (frame.start, 2000.0) && near (frame.length, 1400.0) && onBlock.strip.marks.size() == 2
                && onBlock.strip.marksOf ("span").size() == 1 && onBlock.strip.marksOf ("span")[0]->name == "half" && onBlock.strip.marksOf ("snippet").size() == 1;

        // That block alone: the frame moves with it. The other block alone: the frame stays behind.
        render::Request one;
        one.blocks = { first };
        const auto alone = render::render (surface, one, shelf.sources());
        const auto moved = alone.strip.frameInRoll (alone.length);
        one.blocks = { second };
        const auto other = render::render (surface, one, shelf.sources());
        ok = ok && alone.strip.frame == "span" && near (moved.start, 0.0) && near (moved.length, 1400.0) && alone.strip.marks.size() == 1 && alone.strip.marks[0].name == "half"
                && other.strip.frame == "snippet" && other.strip.marks.empty() && near (other.strip.frameInRoll (other.length).length, other.length) && other.remarks.size() == 1;
        checkRow (ok, "The render takes the proportion strip of what was rendered. Of a whole surface of 20 s it measures 20 s again, with the surface's mark at the "
                      "golden section and its divisions. Where the strip measured a block, the render's strip measures that stretch as a span, with the block's marks. A "
                      "render of that block alone has the span at its start; a render of another block does not hold what was measured, so its strip measures the whole "
                      "render and a remark says that the marks stayed behind");
    }

    // --- Kept in the library ---
    {
        const auto folder = work.getChildFile ("render project");
        folder.deleteRecursively();
        maket::Project project;
        juce::StringArray said;
        juce::String figure, tone, plain;
        bool ok = maket::Project::create (folder, rate, 442.0, project).wasOk()
                  && project.newRoll ("figure", { { "cello", "F" }, { "flute", "G" } }, maket::playing::VoiceEngine::conTimbre, figure).wasOk();
        maket::Roll roll;
        ok = ok && project.loadRoll (figure, roll, said).wasOk();
        if (ok)
        {
            threeNotes (roll, 1, 7200.0);
            add (roll, 0, 200.0, 4800.0, 900.0);
            ok = project.saveRoll (figure, roll).wasOk();
        }
        const auto wav = work.getChildFile ("a tone for 14a.wav");
        ok = ok && writeTone (wav, 330.0) && project.importSound (wav, tone, said).wasOk();
        // A roll with a slot table of its own.
        maket::Roll own;
        own.voices.emplace_back();
        own.voices[0].name = "line";
        threeNotes (own);
        maket::writeVoiceEntries (own);
        ok = ok && project.addRoll ("plain", own, plain).wasOk();

        Surface surface;
        const auto t1 = surface.addTrack().id, t2 = surface.addTrack().id;
        surface.addPlacement (figure, t1, 1000.0, 1400.0);
        surface.addPlacement (figure, t1, 3000.0, 1400.0);
        surface.addPlacement (tone, t2, 500.0, 2000.0, true);
        surface.addPlacement (plain, t2, 6000.0, 1400.0);
        ok = ok && project.saveSurface (surface).wasOk();

        const auto out = render::render (surface, {}, project.renderSources());
        // The instruments of the project: the cello before the flute, as the snippet's voices came in; "line" is no conTimbre voice by name.
        juce::String id, second;
        ok = ok && out.roll.voices.size() == 4 && out.roll.voices[0].name == "cello" && out.roll.voices[1].name == "flute" && out.notes == 11 && out.sounds == 1
                && out.remarks.size() == 1 && out.remarks[0].contains ("plain")
                && project.addRender ("whole surface", out.roll, out.strip.toVar(), id).wasOk() && project.addRender ("whole surface", out.roll, out.strip.toVar(), second).wasOk();
        const auto* info = project.find (id);
        juce::String rendersFolder;
        int foldersNamedSo = 0;
        for (const auto& f : project.getFolders().all()) if (f.name == maket::Project::rendersFolderName()) { rendersFolder = f.id; ++foldersNamedSo; }
        ok = ok && info != nullptr && info->isNotes() && info->name == "whole surface" && project.find (second) != nullptr && project.find (second)->name == "whole surface 2"
                && foldersNamedSo == 1 && project.getFolders().folderOf (id) == rendersFolder && project.getFolders().folderOf (second) == rendersFolder
                && ! info->proportions.isVoid() && info->notes == 12 && info->voices == 4;

        // Read back: the notes, the text of the placeholder, and where every note came from.
        maket::Roll back;
        ok = ok && project.loadRoll (id, back, said).wasOk() && back.numNotes() == 12 && allSources (back) == allSources (out.roll) && allSources (back).contains (figure)
                && back.voices.size() == 4 && back.voices[3].engine == "silent" && back.voices[3].clef == "Percussion" && back.voices[3].midiChannel == render::soundChannel
                && back.voices[3].name == surface.tracks[1].name + " (sound)" && back.voices[0].name == "cello" && back.voices[0].clef == "F" && back.voices[1].name == "flute"
                && back.voices[2].name == "line"
                && textOf (back.voices[3].chords[0].notes[0], 1).startsWith ("a tone for 14a - Sounds/" + tone + ".flac - from 0 s")
                && project.soundReference (tone) == "a tone for 14a - Sounds/" + tone + ".flac" && project.sourcesFile (id).existsAsFile();

        // An edit: the first flute note goes; the others keep what they said.
        const auto secondNote = ok ? back.voices[1].chords[1].notes[0].source : juce::String();
        if (ok)
        {
            back.voices[1].chords.erase (back.voices[1].chords.begin());
            ok = project.saveRoll (id, back).wasOk();
        }
        maket::Roll edited;
        ok = ok && project.loadRoll (id, edited, said).wasOk() && edited.numNotes() == 11 && edited.voices[1].chords[0].notes[0].source == secondNote && secondNote.isNotEmpty();

        // A copy keeps it; a roll file changed outside Maket no longer fits, and says nothing.
        juce::String copy;
        maket::Roll copied;
        ok = ok && project.duplicate (id, copy).wasOk() && project.loadRoll (copy, copied, said).wasOk() && allSources (copied) == allSources (edited);
        if (ok)
        {
            auto outside = edited;
            outside.voices[0].chords.pop_back();
            ok = maket::writeBachRollFile (project.rollFile (copy), outside).wasOk();
        }
        maket::Roll changed;
        ok = ok && project.loadRoll (copy, changed, said).wasOk() && allSources (changed).removeCharacters (";").isEmpty();

        // A snippet that is no render has no such file; the project opens without a remark; a removed render takes its file along.
        maket::Project again;
        juce::StringArray remarks;
        ok = ok && ! project.sourcesFile (figure).existsAsFile() && maket::Project::open (folder, again, remarks).wasOk() && remarks.isEmpty()
                && again.getSnippets().size() == project.getSnippets().size() && again.getFolders().folderOf (id).isNotEmpty();
        ok = ok && project.remove (second).wasOk() && ! project.sourcesFile (second).existsAsFile()
                && folder.getChildFile ("Trash").findChildFiles (juce::File::findFiles, false, second + ".sources*").size() == 1;
        checkRow (ok, "A render is kept in the project as a snippet of notes with its proportion strip, in the folder \"Renders\" at the top of the list, which is made "
                      "for the first one; a second render of the same name is called \"whole surface 2\". Its voices stand in the order of the project's instruments. "
                      "Read back from its bach.roll file it has every note and every voice with its name and clef, and the placeholder of the sound names it as \"a tone for 14a - Sounds/<its file>\". Where "
                      "each note came from is kept in a file beside the roll's: it comes back with the notes, stays with the other notes when one is taken out, and goes "
                      "along with a copy of the snippet and into the Trash with a removed one. A roll file that was changed outside Maket no longer fits that file, and "
                      "its notes then say nothing. A snippet with a slot table of its own is brought to the project's table on the way, and a remark names it. The "
                      "project opens again without a remark");
    }

    // --- A project to try the render on ---
    {
        const auto trial = temp.getChildFile ("written by Maket").getChildFile ("Step 14 by Maket");
        trial.deleteRecursively();
        maket::Project made;
        Trial t;
        bool ok = makeTrial (trial, work, made, t);

        maket::Project opened;
        Surface back;
        juce::StringArray remarksOnOpening;
        ok = ok && maket::Project::open (trial, opened, remarksOnOpening).wasOk() && remarksOnOpening.isEmpty() && opened.loadSurface (back).wasOk() && back.placements.size() == 9;
        const auto out = ok ? render::render (back, {}, opened.renderSources()) : render::Rendered();
        // Notes: the figure three times (8 each: at the start, in the cell, at the end), the answer whole (7) and as a window
        // (the flute's notes at 1200 and 1800 and the one that sounds at 800, the viola's two: 5). Sounds: three blocks and the one in the cell.
        ok = ok && voiceNames (out.roll) == juce::StringArray ({ "cello", "flute", "viola", "Lines (sound)", "Tape (sound)", "Room (sound)" })
                && out.notes == 3 * 8 + 7 + 5 && out.sounds == 4 && out.cut == 3 && out.remarks.isEmpty() && out.roll.markers.size() == 8 + 3
                && out.strip.marks.size() == 1 && near (out.strip.surfaceLength, 40000.0);
        checkRow (ok, "A project to try the render on is written to `Temp/written by Maket/Step 14 by Maket`: a surface of 40 s with its proportion strip and a mark at "
                      "the golden section, on it a figure for flute and cello, an answer for flute and viola that begins over the figure's end, two sounds that cross "
                      "on the track \"Tape\" and one on \"Room\", the container \"cell\" of the library (the figure with a sound under it) at x1.50, the answer as a "
                      "window, a muted block, and the figure once more. Rendered whole it gives " + juce::String (out.notes) + " notes in the voices cello, flute and viola, " + juce::String (out.sounds)
                      + " placeholders in three voices of sound, " + juce::String ((int) out.roll.markers.size()) + " markers, and the strip of 40 s with its mark");
    }
}

//==============================================================================
// Stage 14b: where a note comes from, Render Again, and a render put in the place of its blocks.

namespace
{
    /** The notes of a voice as "onset:cents:duration" in the order of their times, rounded to a hundredth. */
    juce::String notesOfVoice (const maket::Roll& roll, const juce::String& name)
    {
        juce::StringArray all;
        for (const auto& v : roll.voices)
        {
            if (v.name != name) continue;
            for (const auto& c : v.chords)
                for (const auto& n : c.notes)
                    all.add (juce::String (c.onset, 2).paddedLeft ('0', 12) + ":" + juce::String (n.cents, 2) + ":" + juce::String (n.duration, 2));
        }
        all.sort (false);
        return all.joinIntoString (" ");
    }

    bool sameNotes (const maket::Roll& a, const maket::Roll& b, const juce::StringArray& voices)
    {
        for (const auto& name : voices)
            if (notesOfVoice (a, name) != notesOfVoice (b, name)) return false;
        return true;
    }

    bool everyNoteMarked (const maket::Roll& roll)
    {
        for (const auto& v : roll.voices)
            for (const auto& c : v.chords)
                for (const auto& n : c.notes)
                    if (render::NoteSource::fromText (n.source).mark.isEmpty()) return false;
        return roll.numNotes() > 0;
    }

    /** As `phrase` in the checks of 13e: a line of that many notes. */
    maket::Roll line14 (int notes, double every, double lasting)
    {
        maket::Roll roll;
        roll.voices.emplace_back();
        roll.voices[0].name = "line";
        for (int i = 0; i < notes; ++i) add (roll, 0, i * every, 6000.0 + 200.0 * (double) ((i * 3) % 7), lasting);
        maket::writeVoiceEntries (roll);
        return roll;
    }
}

void testRenderAgain (const juce::File& work, const juce::File& temp)
{
    line();
    line ("## 69. Where a note comes from, and Render Again (stage 14b)");
    line();
    line ("A render remembers what it was made of, and each of its notes what it was when it was rendered. So Maket can tell which notes a hand has changed since, "
          "render a stretch of the render or some of its voices again from the build surface as it is now, and put one block of a render in the place of the blocks "
          "of notes it was made from. The placeholder of a sound now also says where in the sound the block begins, its gain and its fades (Joost, 24 Dec 2026). "
          "These rows are about that; the windows and the menus are tried by hand.");
    line();
    line ("| Check | Passed |");
    line ("|---|---|");

    // --- The placeholder of a sound says how the block plays it ---
    {
        Shelf shelf;
        Surface surface;
        const auto t1 = surface.addTrack().id;
        surface.tracks[0].name = "Tape";
        auto& block = surface.addPlacement ("rain", t1, 1000.0, 4000.0, true);
        block.offset = 500.0;
        block.gainDb = -3.0;
        block.fadeIn = 20.0;
        block.fadeOut = 250.5;
        surface.addPlacement ("bell", t1, 6000.0, 1000.0, true);
        const auto out = render::render (surface, {}, shelf.sources());
        bool ok = out.sounds == 2 && out.roll.voices.size() == 1
                  && textOf (out.roll.voices[0].chords[0].notes[0], 1) == "rain - Sounds/rain.flac - from 0.5 s - gain -3 dB - fade in 20 ms - fade out 250.5 ms"
                  && textOf (out.roll.voices[0].chords[1].notes[0], 1) == "bell - Sounds/bell.flac - from 0 s - gain 0 dB - fade in 0 ms - fade out 5 ms";
        // A stretch that begins inside the block: the placeholder begins there, and says where in the sound that is.
        render::Request part;
        part.hasRange = true;
        part.from = 2000.0;
        part.to = 3000.0;
        const auto cut = render::render (surface, part, shelf.sources());
        ok = ok && cut.sounds == 1 && near (cut.roll.voices[0].chords[0].notes[0].duration, 1000.0)
                && textOf (cut.roll.voices[0].chords[0].notes[0], 1).startsWith ("rain - Sounds/rain.flac - from 1.5 s - gain -3 dB");
        // The text survives a roll file as one word of slot 1.
        const auto file = work.getChildFile ("placeholder text.txt");
        maket::Roll back;
        juce::StringArray said;
        auto withHeader = out.roll;
        maket::writeVoiceEntries (withHeader);
        ok = ok && maket::writeBachRollFile (file, withHeader).wasOk() && maket::readBachRollFile (file, back, said).wasOk()
                && textOf (back.voices[0].chords[0].notes[0], 1) == textOf (out.roll.voices[0].chords[0].notes[0], 1);
        checkRow (ok, "The placeholder of a sound says in slot 1, after the sound's name and file, how the block plays it: \"rain - Sounds/rain.flac - from 0.5 s - gain -3 dB - "
                      "fade in 20 ms - fade out 250.5 ms\" for a block that begins half a second into the sound. A new block of sound reads \"from 0 s - gain 0 dB - fade in 0 ms - "
                      "fade out 5 ms\". In a render of a stretch that begins inside the block, the placeholder says where in the sound the stretch begins (1.5 s). The text comes "
                      "back from a bach.roll file as it was written");
    }

    // --- A note as it was rendered, and what a hand changed since ---
    {
        Shelf shelf;
        auto roll = shelf.empty ({ "flute", "cello" });
        threeNotes (roll);
        auto& held = add (roll, 1, 0.0, 4800.0, 1400.0, 60);
        maket::curves::setPoints (held, 2, { { 0.0, 0.2, 0.0 }, { 700.0, 0.9, 0.3 }, { 1400.0, 0.1, 0.0 } });
        auto& glide = add (roll, 0, 1500.0, 7000.0, 777.7);
        glide.breakpoints = { maket::Breakpoint(), maket::Breakpoint() };
        glide.breakpoints[1].position = 1.0;
        glide.breakpoints[1].cents = 133.3;
        setText (roll.voices[0].chords[0].notes[0], 1, "fl.ord");
        shelf.put ("A", roll);
        Surface surface;
        const auto t1 = surface.addTrack().id, t2 = surface.addTrack().id;
        surface.addPlacement ("A", t1, 1000.0, 2400.0);
        // (Numbers that are not round: a block at x1.37 that shows its roll from 0.3 s, so that notes are cut and stretched.)
        auto& slow = surface.addPlacement ("A", t1, 5000.0, 2000.0);
        slow.offset = 300.0;
        slow.scale = 1.37;
        surface.addPlacement ("rain", t2, 333.3, 2222.2, true);
        const auto out = render::render (surface, {}, shelf.sources());
        const auto all = render::byHand (out.roll, {});
        bool ok = out.cut > 0 && everyNoteMarked (out.roll) && all.notes == out.roll.numNotes() && all.total() == 0;

        // Through a roll file and back: every number as the file's six decimals give it, and still no note counts as changed.
        const auto file = work.getChildFile ("marks of 14b.txt");
        maket::Roll back;
        juce::StringArray said;
        auto withHeader = out.roll;
        maket::writeVoiceEntries (withHeader);
        ok = ok && maket::writeBachRollFile (file, withHeader).wasOk() && maket::readBachRollFile (file, back, said).wasOk() && back.numNotes() == out.roll.numNotes();
        if (ok)
            for (size_t v = 0; v < back.voices.size(); ++v)
                for (size_t c = 0; c < back.voices[v].chords.size(); ++c)
                    for (size_t n = 0; n < back.voices[v].chords[c].notes.size(); ++n)
                        back.voices[v].chords[c].notes[n].source = out.roll.voices[v].chords[c].notes[n].source;
        ok = ok && render::byHand (back, {}).total() == 0;
        // ... and once more, as a roll is kept again and again while it is worked on.
        maket::Roll twice;
        ok = ok && maket::writeBachRollFile (file, back).wasOk() && maket::readBachRollFile (file, twice, said).wasOk();
        if (ok)
            for (size_t v = 0; v < twice.voices.size(); ++v)
                for (size_t c = 0; c < twice.voices[v].chords.size(); ++c)
                    for (size_t n = 0; n < twice.voices[v].chords[c].notes.size(); ++n)
                        twice.voices[v].chords[c].notes[n].source = back.voices[v].chords[c].notes[n].source;
        ok = ok && render::byHand (twice, {}).total() == 0;

        // The work of a hand, one change at a time; each is seen, and only it.
        const auto changedAfter = [&] (const std::function<void (maket::Roll&)>& change)
        {
            auto edited = back;
            change (edited);
            return render::byHand (edited, {});
        };
        // (No instruments are known here, so the voices stand as they first appeared: flute, cello, the sound.)
        const size_t fl = 0, vc = 1, snd = 2;
        const auto fluteAt = [] (maket::Roll& r, size_t chord) -> maket::Note& { return r.voices[fl].chords[chord].notes[0]; };
        ok = ok && back.voices.size() == 3 && back.voices[fl].name == "flute" && back.voices[vc].name == "cello" && back.voices[fl].chords.size() >= 4
                && ! back.voices[fl].chords[3].notes[0].breakpoints.empty()
                && changedAfter ([&] (maket::Roll& r) { fluteAt (r, 0).cents += 50.0; }).changed == 1
                && changedAfter ([&] (maket::Roll& r) { fluteAt (r, 1).duration += 1.0; }).changed == 1
                && changedAfter ([&] (maket::Roll& r) { fluteAt (r, 1).velocity = 33; }).changed == 1
                && changedAfter ([&] (maket::Roll& r) { r.voices[fl].chords[2].onset += 0.01; }).changed == 1
                && changedAfter ([&] (maket::Roll& r) { fluteAt (r, 0).slots.clear(); }).changed == 1
                && changedAfter ([&] (maket::Roll& r) { fluteAt (r, 3).breakpoints[1].cents = 0.0; }).changed == 1
                && changedAfter ([&] (maket::Roll& r) { maket::curves::setPoints (r.voices[vc].chords[0].notes[0], 2, { { 0.0, 0.5, 0.0 }, { 1400.0, 0.5, 0.0 } }); }).changed == 1
                && changedAfter ([&] (maket::Roll& r) { fluteAt (r, 0).flags |= maket::flagMuted; }).changed == 1
                && changedAfter ([&] (maket::Roll& r) { r.voices[snd].chords[0].notes[0].duration = 500.0; }).changed == 1;      // a placeholder
        const auto added = changedAfter ([&] (maket::Roll& r) { add (r, (int) fl, 9000.0, 7200.0, 300.0); });
        ok = ok && added.added == 1 && added.changed == 0 && added.notes == back.numNotes() + 1;
        // A copy of a note at another time is the same note no longer; a note whose mark is not known says nothing.
        const auto copied = changedAfter ([&] (maket::Roll& r) { auto chord = r.voices[fl].chords[0]; chord.onset = 8000.0; r.voices[fl].chords.push_back (chord); });
        const auto unknown = changedAfter ([&] (maket::Roll& r)
        {
            auto s = render::NoteSource::fromText (fluteAt (r, 0).source);
            s.mark.clear();
            fluteAt (r, 0).source = s.toText();
            fluteAt (r, 0).cents += 100.0;
        });
        ok = ok && copied.changed == 1 && copied.added == 0 && unknown.total() == 0;
        // A part of the render: a stretch of time, some of the voices.
        auto edited = back;
        if (ok)
        {
            fluteAt (edited, 0).cents += 50.0;                      // begins at 1000
            edited.voices[vc].chords[0].notes[0].velocity = 12;     // the cello, at 1000
            fluteAt (edited, 3).cents += 50.0;                      // begins at 2500
        }
        render::Part early, flutes;
        early.hasRange = true;
        early.from = 0.0;
        early.to = 2000.0;
        flutes.voices.add ("flute");
        auto both = early;
        both.voices.add ("flute");
        ok = ok && render::byHand (edited, {}).changed == 3 && render::byHand (edited, early).changed == 2 && render::byHand (edited, flutes).changed == 2
                && render::byHand (edited, both).changed == 1;
        checkRow (ok, "Every rendered note carries a mark of what it was when it was rendered: its onset, pitch, length, velocity, glide, the content of its slots and its "
                      "flags, as a roll file holds them. In a fresh render no note counts as changed, and none does after the roll went through its file twice, with notes "
                      "cut at an edge and stretched at x1.37 among them. Then one change at a time is seen, and only it: a pitch, a length, a velocity, an onset moved by "
                      "a hundredth of a millisecond, a slot emptied, a glide flattened, a curve redrawn, a note muted, a placeholder shortened. A note that was not "
                      "rendered counts as added; a copy of a rendered note at another time counts as changed. Counted in a stretch of time or in some voices, only the "
                      "notes that begin there count");
    }

    // --- Render Again: all of it, a stretch, some voices ---
    {
        Shelf shelf;
        auto a = shelf.empty ({ "flute", "cello" });
        threeNotes (a);                                     // flute at 0, 500, 1000
        add (a, 1, 0.0, 4800.0, 1400.0);
        a.markers = { marker (500.0, "peak") };
        shelf.put ("A", a, "figure");
        auto b = shelf.empty ({ "flute" });
        threeNotes (b, 0, 7000.0);
        shelf.put ("B", b, "answer");
        auto c = shelf.empty ({ "viola" });
        threeNotes (c, 0, 5500.0);
        shelf.put ("C", c, "third");

        Surface surface;
        const auto t1 = surface.addTrack().id, t2 = surface.addTrack().id;
        surface.tracks[1].name = "Tape";
        surface.addPlacement ("A", t1, 0.0, 1400.0);
        const juce::String bId = surface.addPlacement ("B", t1, 4000.0, 1400.0).id;
        surface.addPlacement ("rain", t2, 1000.0, 2000.0, true);
        const auto first = render::render (surface, {}, shelf.sources());
        bool ok = voiceNames (first.roll) == juce::StringArray ({ "flute", "cello", "Tape (sound)" }) && first.notes == 7 && first.sounds == 1
                  && markerNames (first.roll) == juce::StringArray ({ "figure@0", "peak@500", "rain@1000", "answer@4000" });

        // The work of a hand in the render; then the surface moves on.
        auto kept = first.roll;
        kept.voices[0].chords[1].notes[0].cents += 100.0;       // the flute's note at 500
        kept.voices[0].chords[4].notes[0].cents += 100.0;       // the answer's note at 4500
        add (kept, 0, 2500.0, 7700.0, 200.0);                   // a note of the hand's own
        std::stable_sort (kept.voices[0].chords.begin(), kept.voices[0].chords.end(), [] (const maket::Chord& x, const maket::Chord& y) { return x.onset < y.onset; });
        kept.markers.push_back (marker (300.0, "mine"));
        const auto asKept = kept;

        auto later = surface;
        later.find (bId)->start = 6000.0;                       // the answer two seconds later
        auto a2 = a;
        a2.voices[0].chords[2].notes[0].cents = 6600.0;         // the figure's third flute note
        a2.voices[1].chords[0].notes[0].cents = 4700.0;         // and its cello note
        shelf.put ("A", a2, "figure");
        later.addPlacement ("C", t1, 8000.0, 1400.0);           // a new block, with a voice the render does not have
        const auto fresh = render::render (later, {}, shelf.sources());

        // All of it: the render is the surface again.
        const auto hand = render::byHand (kept, {});
        const auto done = render::renderAgain (kept, fresh, first.origin, {});
        ok = ok && hand.changed == 2 && hand.added == 1 && hand.notes == 9
                && done.removed == 9 && done.added == fresh.notes + fresh.sounds && done.newVoices == juce::StringArray { juce::String ("viola") } && done.early == 0
                && voiceNames (kept) == juce::StringArray ({ "flute", "cello", "viola", "Tape (sound)" })
                && sameNotes (kept, fresh.roll, { "flute", "cello", "viola", "Tape (sound)" }) && markerNames (kept) == markerNames (fresh.roll)
                && render::byHand (kept, {}).total() == 0 && everyNoteMarked (kept) && onsets (voiceNamed (kept, "flute")) == "0 500 1000 6000 6500 7000";
        {
            // (The new voice is in the header as well: its name and clef are written with the roll.)
            const auto file = work.getChildFile ("render again of 14b.txt");
            maket::Roll back;
            juce::StringArray said;
            ok = ok && maket::writeBachRollFile (file, kept).wasOk() && maket::readBachRollFile (file, back, said).wasOk() && voiceNames (back) == voiceNames (kept);
        }

        // A stretch, 4 to 5.5 s: the answer's notes there go (the answer lies at 6 s now, outside it), the rest stays as the hand left it.
        auto stretch = asKept;
        render::Part part;
        part.hasRange = true;
        part.from = 4000.0;
        part.to = 5500.0;
        const auto handThere = render::byHand (stretch, part);
        const auto there = render::renderAgain (stretch, fresh, first.origin, part);
        ok = ok && handThere.notes == 3 && handThere.changed == 1 && handThere.added == 0 && there.removed == 3 && there.added == 0
                && onsets (voiceNamed (stretch, "flute")) == "0 500 1000 2500" && near (stretch.voices[0].chords[1].notes[0].cents, asKept.voices[0].chords[1].notes[0].cents)
                && markerNames (stretch) == juce::StringArray ({ "figure@0", "mine@300", "peak@500", "rain@1000" }) && voiceNames (stretch) == voiceNames (asKept);
        // The stretch where the answer lies now, 6 to 7.5 s: it comes in there.
        render::Part where;
        where.hasRange = true;
        where.from = 6000.0;
        where.to = 7500.0;
        const auto came = render::renderAgain (stretch, fresh, first.origin, where);
        ok = ok && came.removed == 0 && came.added == 3 && onsets (voiceNamed (stretch, "flute")) == "0 500 1000 2500 6000 6500 7000"
                && markerNames (stretch) == juce::StringArray ({ "figure@0", "mine@300", "peak@500", "rain@1000", "answer@6000" });

        // Some voices: the cello alone. The flute keeps the hand's work, and no marker is touched.
        auto voices = asKept;
        render::Part cellos;
        cellos.voices.add ("cello");
        const auto celloOnly = render::renderAgain (voices, fresh, first.origin, cellos);
        ok = ok && celloOnly.removed == 1 && celloOnly.added == 1 && near (voiceNamed (voices, "cello")->chords[0].notes[0].cents, 4700.0)
                && notesOfVoice (voices, "flute") == notesOfVoice (asKept, "flute") && markerNames (voices) == markerNames (asKept) && celloOnly.newVoices.isEmpty();
        checkRow (ok, "Render Again. A render of a figure, an answer and a sound is worked on by hand (two notes changed, one added, a marker added); then the surface moves on: "
                      "the answer lies two seconds later, two notes of the figure have other pitches, and a new block with a viola is there. Counted first: 2 notes changed "
                      "and 1 added by hand among the 9 that give way. Rendered again as a whole, the render holds what the surface holds now, note for note, with the viola "
                      "as a new voice before the voice of the sound and the markers of the surface; no note counts as changed then. Rendered again from 4 to 5.5 s only, the "
                      "three notes of the answer that began there go and nothing comes (the answer lies outside the stretch now), while the notes before it stay as the "
                      "hand left them, with the hand's marker; from 6 to 7.5 s the answer comes in. Rendered again for the cello alone, the cello takes its new pitch, the "
                      "flute keeps the hand's work and no marker is touched");
    }

    // --- A render of some blocks, when they have moved ---
    {
        Shelf shelf;
        auto a = shelf.empty ({ "flute" });
        threeNotes (a);
        shelf.put ("A", a, "figure");
        auto b = shelf.empty ({ "flute" });
        threeNotes (b, 0, 7000.0);
        shelf.put ("B", b, "answer");
        Surface surface;
        const auto t1 = surface.addTrack().id;
        surface.addPlacement ("A", t1, 0.0, 1400.0);            // (not rendered)
        const juce::String aId = surface.addPlacement ("A", t1, 2000.0, 1400.0).id, bId = surface.addPlacement ("B", t1, 4000.0, 1400.0).id;
        render::Order order;
        order.known = true;
        order.request.blocks = juce::StringArray { juce::String (aId), juce::String (bId) };
        const auto first = render::render (surface, order.request, shelf.sources());
        order.origin = first.origin;
        bool ok = near (first.origin, 2000.0) && first.notes == 6 && onsets (voiceNamed (first.roll, "flute")) == "0 500 1000 2000 2500 3000";

        // The first block a second later: the render keeps its own time, so the figure's notes stand a second later in it.
        auto later = surface;
        later.find (aId)->start = 3000.0;
        auto kept = first.roll;
        auto fresh = render::render (later, order.request, shelf.sources());
        auto done = render::renderAgain (kept, fresh, order.origin, {});
        ok = ok && near (fresh.origin, 3000.0) && done.early == 0 && onsets (voiceNamed (kept, "flute")) == "1000 1500 2000 2000 2500 3000" && render::byHand (kept, {}).total() == 0;
        // The first block a second earlier: two of its notes begin before the render does, and are left out with a line that says so.
        auto earlier = surface;
        earlier.find (aId)->start = 1000.0;
        kept = first.roll;
        fresh = render::render (earlier, order.request, shelf.sources());
        done = render::renderAgain (kept, fresh, order.origin, {});
        ok = ok && near (fresh.origin, 1000.0) && done.early == 2 && done.remarks.size() == 1 && done.remarks[0].contains ("2 notes begin before the render does")
                && onsets (voiceNamed (kept, "flute")) == "0 2000 2500 3000";
        // A block that is gone gives nothing any more; the other stays where it was.
        auto without = surface;
        without.removePlacement (aId);
        kept = first.roll;
        fresh = render::render (without, order.request, shelf.sources());
        done = render::renderAgain (kept, fresh, order.origin, {});
        ok = ok && near (fresh.origin, 4000.0) && onsets (voiceNamed (kept, "flute")) == "2000 2500 3000" && done.removed == 6 && done.added == 3;
        // What a render was made of, as it is kept and read.
        order.level = juce::StringArray { juce::String ("c1"), juce::String ("c2") };
        order.request.hasRange = true;
        order.request.from = 2300.5;
        order.request.to = 12000.0;
        order.request.blockMarkers = false;
        const auto read = render::Order::fromVar (juce::JSON::parse (juce::JSON::toString (order.toVar())));
        ok = ok && read.known && read.level == order.level && read.request.blocks == order.request.blocks && read.request.hasRange && near (read.request.from, 2300.5)
                && near (read.request.to, 12000.0) && ! read.request.blockMarkers && near (read.origin, order.origin) && ! render::Order::fromVar ({}).known;
        checkRow (ok, "A render of two blocks begins where the first of them begins, and keeps that time when it is rendered again. The first block moved a second later: its "
                      "notes stand a second later in the render. Moved a second earlier: two of its notes would begin before the render does and are left out, with a line "
                      "that says so. Taken from the surface: its notes go, and the other block's notes stay where they were. What a render was made of (the containers "
                      "gone into, the blocks, the stretch, the markers, the time it begins at) is the same after it was written and read");
    }

    // --- "and put it in their place" ---
    {
        Shelf shelf;
        auto a = shelf.empty ({ "flute", "cello" });
        threeNotes (a);
        add (a, 1, 0.0, 4800.0, 1400.0);
        shelf.put ("A", a, "figure");
        auto b = shelf.empty ({ "flute" });
        threeNotes (b, 0, 7000.0);
        shelf.put ("B", b, "answer");
        Surface surface;
        const auto t1 = surface.addTrack().id, t2 = surface.addTrack().id, t3 = surface.addTrack().id;
        surface.tracks[2].name = "Tape";
        const juce::String n1 = surface.addPlacement ("A", t2, 500.0, 1400.0).id, n2 = surface.addPlacement ("B", t1, 2000.0, 1400.0).id;
        const juce::String snd = surface.addPlacement ("rain", t3, 500.0, 3000.0, true).id;
        const juce::String p1 = surface.addPlacement ("A", t2, 5000.0, 1400.0).id, p2 = surface.addPlacement ("B", t2, 5700.0, 1400.0).id;
        const juce::String pair = surface.group (juce::StringArray { juce::String (p1), juce::String (p2) }, "pair");
        const juce::String m1 = surface.addPlacement ("A", t1, 9000.0, 1400.0).id, m2 = surface.addPlacement ("rain", t3, 9200.0, 1000.0, true).id;
        const juce::String mixed = surface.group (juce::StringArray { juce::String (m1), juce::String (m2) }, "mixed");
        const juce::String silent = surface.addPlacement ("A", t1, 12000.0, 1400.0).id;
        surface.find (silent)->mute = true;
        const auto isNotes = shelf.sources().isNotes;

        juce::StringArray replaced, leftOut;
        const auto request = render::forPlacing (surface, {}, isNotes, replaced, leftOut);
        bool ok = pair.isNotEmpty() && mixed.isNotEmpty() && replaced == juce::StringArray { juce::String (n1), juce::String (n2), juce::String (pair) } && leftOut == juce::StringArray { juce::String ("mixed") }
                  && request.blocks == replaced;
        const auto before = render::render (surface, {}, shelf.sources());
        const auto out = render::render (surface, request, shelf.sources());
        // The render holds the notes of those blocks alone: no placeholder, nothing of the container that stayed.
        ok = ok && near (out.origin, 500.0) && out.sounds == 0 && out.notes == 4 + 3 + 7 && voiceNames (out.roll) == juce::StringArray ({ "flute", "cello" });
        shelf.put ("R", out.roll, "render");
        auto after = surface;
        const auto made = render::putInPlace (after, replaced, "R", out.origin, out.length);
        const auto* block = after.find (made);
        ok = ok && block != nullptr && block->trackId == t1 && near (block->start, 500.0) && near (block->length, out.length) && block->snippetId == "R"
                && after.placements.size() == 4 && after.find (n1) == nullptr && after.find (n2) == nullptr && after.find (pair) == nullptr
                && after.find (snd) != nullptr && after.find (mixed) != nullptr && after.find (silent) != nullptr && after.find (silent)->mute;
        // Of the blocks the render was made of none is left: there is nothing to render it again from.
        ok = ok && render::blocksGone (surface, request).isEmpty() && render::blocksGone (after, request) == replaced && render::blocksGone (after, {}).isEmpty();
        // The surface holds the same notes as before, and the same sounds.
        const auto again = render::render (after, {}, shelf.sources());
        ok = ok && sameNotes (again.roll, before.roll, { "flute", "cello", "Track 1 (sound)", "Tape (sound)" }) && again.notes == before.notes && again.sounds == before.sounds
                && voiceNames (again.roll) == voiceNames (before.roll);
        // Some blocks asked for; a solo; and nothing that can give way.
        juce::StringArray some, none, soloed, left;
        render::Request asked;
        asked.blocks = juce::StringArray { juce::String (n1), juce::String (snd), juce::String (mixed) };
        ok = ok && render::forPlacing (surface, asked, isNotes, some, left).blocks == juce::StringArray { juce::String (n1) } && some == juce::StringArray { juce::String (n1) } && left.size() == 1;
        asked.blocks = juce::StringArray { juce::String (snd), juce::String (mixed), juce::String (silent) };
        left.clear();
        ok = ok && render::forPlacing (surface, asked, isNotes, none, left).blocks.isEmpty() && none.isEmpty() && render::putInPlace (after, none, "R", 0.0, 1000.0).isEmpty();
        auto solo = surface;
        solo.tracks[0].solo = true;
        left.clear();
        render::forPlacing (solo, {}, isNotes, soloed, left);
        ok = ok && soloed == juce::StringArray { juce::String (n2) };
        checkRow (ok, "A render put in the place of its blocks. On a surface with two blocks of notes, a sound, a container of two blocks of notes, a container that holds notes "
                      "and a sound, and a muted block, three can give way: the two blocks and the container without sound. The container with the sound is named as left "
                      "out, the sound and the muted block stay. The render made for it holds the notes of those three alone, without placeholders, and begins where the "
                      "first of them begins. One block of it then lies on the uppermost of their tracks, from that moment, as long as the render; the three are gone and "
                      "everything else is where it was; of the blocks the render was made of none is left, which is how Render Again knows that it has nothing to "
                      "render that one from. Rendered as a whole, the surface gives the same notes and the same sounds as before. Asked for some blocks, only "
                      "the blocks of notes among them give way; with a solo on a track only that track's; and where none can, nothing is changed");
    }

    // --- Through the project ---
    juce::String trialRemarks;
    {
        const auto folder = work.getChildFile ("render again of 14b");
        folder.deleteRecursively();
        maket::Project project;
        Trial t;
        juce::StringArray said;
        bool ok = makeTrial (folder, work, project, t);
        Surface surface;
        ok = ok && project.loadSurface (surface).wasOk();
        render::Order order;
        order.known = true;
        const auto first = ok ? render::render (surface, order.request, project.renderSources()) : render::Rendered();
        order.origin = first.origin;
        juce::String id, plainId;
        ok = ok && project.addRender ("first render", first.roll, first.strip.toVar(), id, &order).wasOk()
                && project.addRender ("as in 14a", first.roll, first.strip.toVar(), plainId).wasOk();
        const auto kept = project.renderOrder (id);
        ok = ok && kept.known && kept.level.isEmpty() && kept.request.blocks.isEmpty() && ! kept.request.hasRange && kept.request.blockMarkers && near (kept.origin, 0.0)
                && ! project.renderOrder (plainId).known && ! project.renderOrder (t.fig).known;

        // Read from the project's folder: no note counts as changed, with the glide, the swell, the stretch and the cut notes of the trial project.
        maket::Roll roll;
        ok = ok && project.loadRoll (id, roll, said).wasOk() && roll.numNotes() == first.notes + first.sounds && everyNoteMarked (roll) && render::byHand (roll, {}).total() == 0;
        // Kept again, read again, in a project opened again: the same.
        ok = ok && project.saveRoll (id, roll).wasOk() && project.renderOrder (id).known;
        maket::Project opened;
        juce::StringArray remarks;
        maket::Roll reread;
        ok = ok && maket::Project::open (folder, opened, remarks).wasOk() && remarks.isEmpty() && opened.loadRoll (id, reread, said).wasOk()
                && render::byHand (reread, {}).total() == 0 && everyNoteMarked (reread) && opened.renderOrder (id).known;
        // A copy of the render knows what it was made of as well.
        juce::String copy;
        ok = ok && project.duplicate (id, copy).wasOk() && project.renderOrder (copy).known;

        // The hand: the flute's first note a tone higher, kept. Then the surface: the answer two seconds later.
        const auto* flute = voiceNamed (roll, "flute");
        const int fluteAt = flute != nullptr ? (int) (flute - &roll.voices[0]) : -1;
        if (ok && fluteAt >= 0)
        {
            roll.voices[(size_t) fluteAt].chords[0].notes[0].cents += 200.0;
            ok = project.saveRoll (id, roll).wasOk();
        }
        maket::Roll edited;
        ok = ok && fluteAt >= 0 && project.loadRoll (id, edited, said).wasOk() && render::byHand (edited, {}).changed == 1 && render::byHand (edited, {}).added == 0;
        Surface later = surface;
        if (ok) later.placements[1].start = 5000.0;
        ok = ok && project.saveSurface (later).wasOk();
        Surface now;
        ok = ok && project.loadSurface (now).wasOk();
        const auto fresh = ok ? render::render (*now.levelAt (kept.level), kept.request, project.renderSources()) : render::Rendered();
        // Rendered again from 2.9 to 12 s: the answer's notes move, the hand's note at the start stays.
        render::Part part;
        part.hasRange = true;
        part.from = 2900.0;
        part.to = 12000.0;
        const auto done = ok ? render::renderAgain (edited, fresh, kept.origin, part) : render::Again();
        maket::Roll after;
        ok = ok && done.removed > 0 && done.added == done.removed && project.saveRoll (id, edited).wasOk() && project.loadRoll (id, after, said).wasOk()
                && render::byHand (after, part).total() == 0 && render::byHand (after, {}).changed == 1 && everyNoteMarked (after)
                && sameNotes (after, fresh.roll, { "viola", "cello" }) && project.renderOrder (id).known;

        // The inside of a container as what is rendered: the order names the container, and the level is found again by it.
        const juce::String cellBlock = ok ? surface.placements[5].id : juce::String();
        render::Order inside;
        inside.known = true;
        inside.level = juce::StringArray { juce::String (cellBlock) };
        Surface forLevel = now;
        const auto* level = ok ? forLevel.levelAt (inside.level) : nullptr;
        const auto cellRender = level != nullptr ? render::render (*level, inside.request, project.renderSources()) : render::Rendered();
        juce::String cellId;
        ok = ok && level != nullptr && cellRender.notes == 8 && cellRender.sounds == 1 && project.addRender ("cell render", cellRender.roll, cellRender.strip.toVar(), cellId, &inside).wasOk()
                && project.renderOrder (cellId).level == inside.level;
        Surface gone = now;
        gone.removePlacement (cellBlock);
        ok = ok && gone.levelAt (inside.level) == nullptr;

        // Put in their place, in the project: the four blocks of notes that are heard give way; the cell holds a sound and stays.
        const auto isNotes = project.renderSources().isNotes;
        juce::StringArray replaced, leftOut;
        const auto request = render::forPlacing (now, {}, isNotes, replaced, leftOut);
        const auto before = ok ? render::render (now, {}, project.renderSources()) : render::Rendered();
        const auto placed = ok ? render::render (now, request, project.renderSources()) : render::Rendered();
        juce::String placedId;
        render::Order placedOrder;
        placedOrder.known = true;
        placedOrder.request = request;
        placedOrder.origin = placed.origin;
        ok = ok && replaced.size() == 4 && leftOut == juce::StringArray { juce::String ("cell") } && placed.sounds == 0
                && project.addRender ("lines", placed.roll, placed.strip.toVar(), placedId, &placedOrder).wasOk();
        Surface withBlock = now;
        const auto blockId = ok ? render::putInPlace (withBlock, replaced, placedId, placed.origin, project.find (placedId)->length) : juce::String();
        ok = ok && blockId.isNotEmpty() && withBlock.placements.size() == 9 - 4 + 1 && project.saveSurface (withBlock).wasOk();
        maket::Project last;
        Surface read;
        ok = ok && maket::Project::open (folder, last, remarks).wasOk() && remarks.isEmpty() && last.loadSurface (read).wasOk() && read.find (blockId) != nullptr;
        const auto again = ok ? render::render (read, {}, last.renderSources()) : render::Rendered();
        ok = ok && sameNotes (again.roll, before.roll, { "cello", "flute", "viola", "Lines (sound)", "Tape (sound)", "Room (sound)" })
                && voiceNames (again.roll) == voiceNames (before.roll) && again.notes == before.notes && again.sounds == before.sounds;
        if (! ok) trialRemarks = again.remarks.joinIntoString (" | ") + " voices: " + voiceNames (again.roll).joinIntoString (", ");
        checkRow (ok, "In a project (the surface of step 14's trial project). A render is kept with what it was made of, in the file beside its roll that says where its notes "
                      "came from; a render kept without it, as stage 14a did, and a snippet that is no render say that they do not know. Read from the project's folder, "
                      "kept again and read in the project opened again, no note of the render counts as changed, with its glide, its swell, its stretched and its cut notes. "
                      "A copy of the render knows what it was made of too. One note changed by hand and kept: one note counts. The answer moved two seconds later on the "
                      "surface and the render rendered again from 2.9 to 12 s: as many notes come as go, the viola and the cello are the surface's again, the hand's note "
                      "at the start is still the hand's, and all of it is so after keeping and reading. The inside of the container \"cell\" rendered: the render names "
                      "the container, the level is found by it, and it is no longer found once the container is taken away. Put in their place: the four blocks of notes "
                      "that are heard give way to one block of the render \"lines\", the cell (which holds a sound) stays; the project opens without a remark, and its "
                      "surface rendered as a whole gives the same notes and sounds as before" + (trialRemarks.isNotEmpty() ? " [" + trialRemarks + "]" : juce::String()));
    }

    // --- The speed, on the large nested surface of 13e ---
    {
        const auto speedFolder = work.getChildFile ("speed of 14b");
        speedFolder.deleteRecursively();
        maket::Project large;
        juce::String roll, cell, group, section;
        bool ok = maket::Project::create (speedFolder, rate, 442.0, large).wasOk() && large.addRoll ("figure", line14 (8, 500.0, 400.0), roll).wasOk();
        const double rollLength = ok ? large.find (roll)->length : 0.0;
        Surface inCell;
        { const auto a = inCell.addTrack().id, b = inCell.addTrack().id; for (int i = 0; i < 8; ++i) inCell.addPlacement (roll, i % 2 == 0 ? a : b, (i / 2) * rollLength, rollLength); }
        ok = ok && large.keepContainer ("cell", inCell, cell).wasOk();
        Surface inGroup;
        {
            const auto a = inGroup.addTrack().id, b = inGroup.addTrack().id;
            const double each = inCell.length();
            for (int i = 0; i < 6; ++i) inGroup.addLinked (cell, large.keptLookup() (cell), i % 2 == 0 ? a : b, (i / 2) * each);
            inGroup.addPlacement (roll, a, 3.0 * each, rollLength);
            inGroup.addPlacement (roll, b, 3.0 * each, rollLength);
        }
        ok = ok && large.keepContainer ("group", inGroup, group).wasOk();
        Surface inSection;
        {
            const auto a = inSection.addTrack().id, b = inSection.addTrack().id, c = inSection.addTrack().id;
            const double each = inGroup.length();
            for (int i = 0; i < 6; ++i) inSection.addLinked (group, large.keptLookup() (group), i % 3 == 0 ? a : i % 3 == 1 ? b : c, (i / 3) * each);
        }
        ok = ok && large.keepContainer ("section", inSection, section).wasOk();
        Surface big;
        for (int i = 0; i < 8; ++i)
        {
            const auto track = big.addTrack().id;
            const auto id = big.addLinked (section, large.keptLookup() (section), track, i * 5000.0).id;
            if (i % 3 == 1) big.setScale (id, 1.25);
        }
        ok = ok && large.saveSurface (big).wasOk();

        const double t0 = juce::Time::getMillisecondCounterHiRes();
        const auto out = render::render (big, {}, large.renderSources());
        const double t1 = juce::Time::getMillisecondCounterHiRes();
        render::Order order;
        order.known = true;
        juce::String id;
        ok = ok && large.addRender ("large", out.roll, out.strip.toVar(), id, &order).wasOk();
        const double t2 = juce::Time::getMillisecondCounterHiRes();
        maket::Roll read;
        juce::StringArray said;
        ok = ok && large.loadRoll (id, read, said).wasOk();
        const double t3 = juce::Time::getMillisecondCounterHiRes();
        const auto hand = render::byHand (read, {});
        const double t4 = juce::Time::getMillisecondCounterHiRes();
        const auto fresh = render::render (big, {}, large.renderSources());
        const auto done = render::renderAgain (read, fresh, 0.0, {});
        const double t5 = juce::Time::getMillisecondCounterHiRes();

        const int blocks = 8 * 6 * (6 * 8 + 2), notes = blocks * 8;
        const double renderMs = t1 - t0, keepMs = t2 - t1, readMs = t3 - t2, countMs = t4 - t3, againMs = t5 - t4;
        const auto bytes = large.sourcesFile (id).getSize();
        ok = ok && out.notes == notes && out.noteBlocks == blocks && out.roll.voices.size() == 1 && hand.notes == notes && hand.total() == 0
                && done.removed == notes && done.added == notes && render::byHand (read, {}).total() == 0
                && renderMs < 3000.0 && keepMs < 6000.0 && readMs < 3000.0 && countMs < 2000.0 && againMs < 6000.0;
        checkRow (ok, "The speed, on the large nested surface of stage 13e (eight sections three containers deep, " + juce::String (blocks) + " blocks that play): rendering it gives "
                      + juce::String (out.notes) + " notes in one voice and takes " + juce::String (juce::roundToInt (renderMs)) + " ms. Keeping the render in the project (its roll, and the file of "
                      + juce::String ((double) bytes / 1.0e6, 1) + " MB that says where every note came from and what it was) takes " + juce::String (juce::roundToInt (keepMs)) + " ms, reading it back "
                      + juce::String (juce::roundToInt (readMs)) + " ms. Counting what a hand changed in all of it takes " + juce::String (juce::roundToInt (countMs)) + " ms (nothing was), and rendering all of it "
                      "again, with the fresh render that needs, " + juce::String (juce::roundToInt (againMs)) + " ms (the render has to stay under 3 s, keeping and rendering again under 6 s each)");
    }

    // --- A project to try the whole step on ---
    {
        const auto trial = temp.getChildFile ("written by Maket").getChildFile ("Step 14b by Maket");
        trial.deleteRecursively();
        maket::Project made;
        Trial t;
        juce::StringArray said;
        bool ok = makeTrial (trial, work, made, t);
        Surface surface;
        ok = ok && made.loadSurface (surface).wasOk();
        // "first render": the whole surface, as it was. "two blocks": the figure and the answer at the start.
        render::Order whole, two;
        whole.known = two.known = true;
        const auto first = ok ? render::render (surface, whole.request, made.renderSources()) : render::Rendered();
        if (ok) two.request.blocks = juce::StringArray { juce::String (surface.placements[0].id), juce::String (surface.placements[1].id) };
        const auto pair = ok ? render::render (surface, two.request, made.renderSources()) : render::Rendered();
        two.origin = pair.origin;
        juce::String firstId, pairId;
        ok = ok && made.addRender ("first render", first.roll, first.strip.toVar(), firstId, &whole).wasOk()
                && made.addRender ("two blocks", pair.roll, pair.strip.toVar(), pairId, &two).wasOk();
        // The hand in "first render": the flute's first note a tone higher, and a note of its own at 10 s.
        maket::Roll roll;
        ok = ok && made.loadRoll (firstId, roll, said).wasOk();
        const auto* flute = voiceNamed (roll, "flute");
        if (ok && flute != nullptr)
        {
            auto& voice = roll.voices[(size_t) (flute - &roll.voices[0])];
            voice.chords[0].notes[0].cents += 200.0;
            maket::Chord own;
            own.onset = 10000.0;
            maket::Note note;
            note.cents = 8400.0;
            note.duration = 1000.0;
            note.velocity = 100;
            own.notes.push_back (note);
            voice.chords.push_back (own);
            std::stable_sort (voice.chords.begin(), voice.chords.end(), [] (const maket::Chord& x, const maket::Chord& y) { return x.onset < y.onset; });
            ok = made.saveRoll (firstId, roll).wasOk();
        }
        // Then the surface moved on: the answer lies two seconds later, and the figure at the end is an answer now.
        if (ok)
        {
            surface.placements[1].start = 5000.0;
            surface.placements[8].snippetId = t.ans;
            surface.placements[8].length = t.ansLength;
            ok = made.saveSurface (surface).wasOk();
        }
        maket::Project opened;
        juce::StringArray remarks;
        maket::Roll back;
        Surface now;
        ok = ok && flute != nullptr && maket::Project::open (trial, opened, remarks).wasOk() && remarks.isEmpty() && opened.loadRoll (firstId, back, said).wasOk()
                && opened.loadSurface (now).wasOk() && opened.renderOrder (firstId).known && opened.renderOrder (pairId).request.blocks.size() == 2;
        const auto hand = render::byHand (back, {});
        const auto fresh = ok ? render::render (now, opened.renderOrder (firstId).request, opened.renderSources()) : render::Rendered();
        ok = ok && hand.changed == 1 && hand.added == 1 && ! sameNotes (back, fresh.roll, { "flute", "viola" }) && fresh.notes == first.notes - 8 + 7;
        checkRow (ok, "A project to try the whole step on is written to `Temp/written by Maket/Step 14b by Maket`: the surface of step 14's trial project, with two renders in "
                      "the folder \"Renders\" that were made before the surface moved on. \"first render\" is the whole surface, with one flute note changed by hand and one "
                      "added at 10 s (" + juce::String (hand.changed) + " changed and " + juce::String (hand.added) + " added are counted); \"two blocks\" is the figure and the answer at the start. Since "
                      "then the answer lies two seconds later and the figure at the end has become an answer, so that Render Again has something to bring: rendered now, the "
                      "surface gives " + juce::String (fresh.notes) + " notes where it gave " + juce::String (first.notes) + ". The project opens without a remark");
    }
}

// ================================================================================================
// Stage 15b: a project where one wants it, and a copy of a project (Save As, Save a Copy).

namespace
{
    /** Every file under a folder as "relative path:size:hash", sorted; what `skip` names is left out. */
    juce::StringArray listing (const juce::File& folder, const std::function<bool (const juce::String& relative)>& skip = nullptr)
    {
        juce::StringArray lines;
        for (const auto& entry : juce::RangedDirectoryIterator (folder, true, "*", juce::File::findFiles))
        {
            const auto file = entry.getFile();
            const auto relative = file.getRelativePathFrom (folder).replaceCharacter ('\\', '/');
            if (skip && skip (relative)) continue;
            juce::MemoryBlock bytes;
            file.loadFileAsData (bytes);
            juce::uint64 hash = 1469598103934665603ULL;        // FNV-1a over the bytes
            for (size_t i = 0; i < bytes.getSize(); ++i) { hash ^= (juce::uint8) bytes[i]; hash *= 1099511628211ULL; }
            lines.add (relative + ":" + juce::String (file.getSize()) + ":" + juce::String::toHexString ((juce::int64) hash));
        }
        lines.sort (false);
        return lines;
    }

    bool leftBehind (const juce::String& relative)
    {
        return relative.startsWith ("Trash/") || relative.endsWith (".DS_Store");
    }
}

void testProjectCopy (const juce::File& work, const juce::File&)
{
    line();
    line ("## 70. A project where one wants it, and a copy of a project (stage 15b)");
    line();
    line ("A project is a folder that carries the project's name. Until this stage a new one was always made in the projects folder of the preferences. Now it "
          "is made where one chooses, and Save As and Save a Copy copy the whole folder under a new name, in a place of choice: everything in it but its Trash "
          "folder. These rows are about where a project may be made, the name that is offered, and the copy; the windows are tried by hand.");
    line();
    line ("| Check | Passed |");
    line ("|---|---|");

    const auto root = work.getChildFile ("projects of 15b");
    root.deleteRecursively();
    const auto elsewhere = root.getChildFile ("somewhere else").getChildFile ("pieces");
    using maket::Project;

    // --- Where a project may be made ---
    Project made;
    Trial t;
    const auto source = root.getChildFile ("standard place").getChildFile ("piece");
    bool built = makeTrial (source, work, made, t);
    {
        juce::File folder;
        bool ok = built && elsewhere.createDirectory().wasOk();
        // A name a folder can carry, in a place that is there or not yet.
        ok = ok && Project::placeFor (elsewhere, "second piece", folder).wasOk() && folder == elsewhere.getChildFile ("second piece")
                && Project::placeFor (root.getChildFile ("not there yet"), "x", folder).wasOk()
                && Project::placeFor (elsewhere, "  spaced  ", folder).wasOk() && folder.getFileName() == "spaced"
                && Project::placeFor (elsewhere, "piece, 2nd version (b) & more", folder).wasOk();
        // Names no folder can carry.
        for (const char* bad : { "", "   ", "a/b", "a:b", ".hidden", "ends with a dot.", "what?" })
            ok = ok && Project::placeFor (elsewhere, bad, folder).failed();
        // Inside a project: its folder, and a folder in it.
        ok = ok && Project::placeFor (source, "inner", folder).failed() && Project::placeFor (source.getChildFile ("Snippets"), "inner", folder).failed()
                && Project::projectAround (source.getChildFile ("Snippets").getChildFile ("x.json")) == source && Project::projectAround (elsewhere) == juce::File();
        // What is there already: a project, a folder that holds something, a file; an empty folder is taken.
        const auto full = elsewhere.getChildFile ("full"), empty = elsewhere.getChildFile ("empty"), file = elsewhere.getChildFile ("a file");
        ok = ok && full.createDirectory().wasOk() && full.getChildFile ("notes.txt").replaceWithText ("x") && empty.createDirectory().wasOk()
                && empty.getChildFile (".DS_Store").replaceWithText ("x") && file.replaceWithText ("x");
        ok = ok && Project::placeFor (source.getParentDirectory(), "piece", folder).failed() && Project::placeFor (elsewhere, "full", folder).failed()
                && Project::placeFor (elsewhere, "a file", folder).failed() && Project::placeFor (elsewhere, "empty", folder).wasOk();
        // A project made there is a project, under the name of its folder.
        Project second, opened;
        juce::StringArray remarks;
        ok = ok && Project::placeFor (elsewhere, "second piece", folder).wasOk() && Project::create (folder, 96000.0, 440.0, second).wasOk()
                && Project::open (folder, opened, remarks).wasOk() && remarks.isEmpty() && opened.getName() == "second piece" && near (opened.getSampleRate(), 96000.0)
                && Project::placeFor (elsewhere, "second piece", folder).failed();
        checkRow (ok, "Where a project may be made. A name that a folder can carry is taken, in a place that is there or that is yet to be made, with the spaces around it "
                      "left off, and commas, brackets and the like are fine; an empty name, a name with / or : or ? in it, and a name with a dot at either end are refused. A place inside a project is refused, its "
                      "own folder and a folder within it alike: a project is not made inside another. Where a project, a folder that holds something or a file of that "
                      "name is already there, it is refused; an empty folder is taken. A project made in a place of choice opens under the name of its folder");
    }

    // --- The name that is offered ---
    {
        const auto place = root.getChildFile ("names");
        bool ok = place.createDirectory().wasOk();
        ok = ok && Project::freeNameIn (place, "piece") == "piece";
        ok = ok && place.getChildFile ("piece").createDirectory().wasOk() && Project::freeNameIn (place, "piece") == "piece 2";
        ok = ok && place.getChildFile ("piece 2").createDirectory().wasOk() && Project::freeNameIn (place, "piece") == "piece 3" && Project::freeNameIn (place, "piece 2") == "piece 3";
        ok = ok && place.getChildFile ("piece 7").createDirectory().wasOk() && Project::freeNameIn (place, "piece 7") == "piece 8";
        ok = ok && Project::freeNameIn (place, "piece copy") == "piece copy" && place.getChildFile ("piece copy").createDirectory().wasOk()
                && Project::freeNameIn (place, "piece copy") == "piece copy 2" && Project::freeNameIn (place, "") == "untitled";
        checkRow (ok, "The name that is offered for a copy is free in the place it is offered for: \"piece\" where nothing of that name is, \"piece 2\" beside a \"piece\", "
                      "\"piece 3\" beside those two; a number at the end counts on (\"piece 7\" gives \"piece 8\"); \"piece copy\" and then \"piece copy 2\" for Save a Copy");
    }

    // --- The copy ---
    const auto copy = elsewhere.getChildFile ("piece, second version");
    juce::StringArray before;
    {
        juce::StringArray said;
        // The source gets a render, something in its Trash, a file the system leaves about, and an empty folder.
        render::Order whole;
        whole.known = true;
        juce::String renderId, gone;
        const auto rendered = built ? render::render (t.surface, whole.request, made.renderSources()) : render::Rendered();
        bool ok = built && made.addRender ("first render", rendered.roll, rendered.strip.toVar(), renderId, &whole).wasOk()
                  && made.newRoll ("thrown away", { { "flute", "G" } }, maket::playing::VoiceEngine::synth, gone).wasOk() && made.remove (gone).wasOk()
                  && source.getChildFile (".DS_Store").replaceWithText ("x") && source.getChildFile ("Sounds").getChildFile (".DS_Store").replaceWithText ("x")
                  && source.getChildFile ("Orchestra").getChildFile ("empty inside").createDirectory().wasOk();
        before = listing (source);
        const auto kept = listing (source, leftBehind);
        const auto count = Project::countForCopy (source);
        ok = ok && source.getChildFile ("Trash").getNumberOfChildFiles (juce::File::findFiles) > 0 && before.size() > kept.size() && count.files == kept.size() && count.bytes > 100000;

        // The copy, listened to as it goes: project.json comes last.
        std::vector<double> heard;
        bool projectFileEarly = false;
        Project::CopyCount copied;
        const auto result = ok ? Project::copyProject (source, copy, &copied, [&] (double done)
                                 {
                                     heard.push_back (done);
                                     if (done < 1.0 && copy.getChildFile ("project.json").existsAsFile()) projectFileEarly = true;
                                     return true;
                                 })
                               : juce::Result::fail ("not tried");
        ok = ok && result.wasOk() && copied.files == count.files && copied.bytes == count.bytes && ! projectFileEarly
                && heard.size() == (size_t) count.files + 1 && near (heard.front(), 0.0) && near (heard.back(), 1.0) && std::is_sorted (heard.begin(), heard.end());
        // File for file what the source holds, without its Trash and the system's files; the empty folder is there too. The source is as it was.
        ok = ok && listing (copy) == kept && ! copy.getChildFile ("Trash").exists() && copy.getChildFile ("Orchestra").getChildFile ("empty inside").isDirectory()
                && listing (source) == before;
        // It opens as a project of its own, under its own name, with the same library, surface and render.
        Project opened;
        juce::StringArray remarks;
        Surface there;
        maket::Roll a, b;
        ok = ok && Project::open (copy, opened, remarks).wasOk() && remarks.isEmpty() && opened.getName() == "piece, second version" && opened.snippetIds() == made.snippetIds()
                && near (opened.getSampleRate(), made.getSampleRate()) && opened.loadSurface (there).wasOk() && there.placements.size() == t.surface.placements.size()
                && opened.renderOrder (renderId).known && opened.find (gone) == nullptr
                && opened.loadRoll (renderId, a, said).wasOk() && made.loadRoll (renderId, b, said).wasOk() && allSources (a) == allSources (b) && allSources (a).isNotEmpty();
        checkRow (ok, "The copy of a project. A project with two rolls, two sounds, a container, a build surface and a render, with a removed snippet in its Trash folder, "
                      "files of the system's (.DS_Store) and an empty folder, is copied to another place under another name: " + juce::String (copied.files) + " files, "
                      + juce::File::descriptionOfSizeInBytes (copied.bytes) + ", which is what was counted beforehand. The copy holds every file of the project byte for "
                      "byte, the empty folder too, but not the Trash folder and not the system's files. project.json is copied last, and the progress that is told "
                      "rises from 0 to 1. The project it was copied from is untouched. The copy opens without a remark, under the name of its folder, with the same "
                      "library, surface and render, each rendered note still knowing its block");
    }

    // --- Two projects from then on ---
    {
        juce::StringArray said, remarks;
        Project there;
        maket::Roll roll;
        bool ok = built && Project::open (copy, there, remarks).wasOk() && there.loadRoll (t.fig, roll, said).wasOk();
        const auto sourceBefore = listing (source), copyBefore = listing (copy);
        // A change in the copy: a note, and a snippet removed there.
        if (ok) { add (roll, 0, 9000.0, 6000.0, 500.0); ok = there.saveRoll (t.fig, roll).wasOk() && there.remove (t.ans).wasOk(); }
        ok = ok && listing (source) == sourceBefore && listing (copy) != copyBefore && copy.getChildFile ("Trash").getNumberOfChildFiles (juce::File::findFiles) > 0
                && made.find (t.ans) != nullptr;
        // A change in the first one leaves the copy alone.
        const auto copyNow = listing (copy);
        maket::Roll first;
        ok = ok && made.loadRoll (t.fig, first, said).wasOk();
        if (ok) { add (first, 1, 9500.0, 4000.0, 500.0); ok = made.saveRoll (t.fig, first).wasOk(); }
        ok = ok && listing (copy) == copyNow && listing (source) != sourceBefore;
        // A copy of the copy, beside it.
        Project::CopyCount again;
        const auto third = copy.getSiblingFile (Project::freeNameIn (copy.getParentDirectory(), copy.getFileName()));
        ok = ok && third.getFileName() == "piece, second version 2" && Project::copyProject (copy, third, &again).wasOk() && Project::isProject (third)
                && ! third.getChildFile ("Trash").exists();
        checkRow (ok, "Two projects from then on. A note added and a snippet removed in the copy change nothing in the project it came from, and the removed snippet "
                      "lies in the copy's own Trash folder; a note added in the first project changes nothing in the copy. The copy is copied again, beside itself, "
                      "under the name that is offered (\"piece, second version 2\"), again without the Trash");
    }

    // --- What is refused, and a copy that is broken off ---
    {
        const auto sourceBefore = listing (source);
        juce::File none;
        bool ok = built;
        // Into itself, onto a project, onto a folder that holds something, from a folder that is no project.
        ok = ok && Project::copyProject (source, source.getChildFile ("inside"), nullptr).failed() && ! source.getChildFile ("inside").exists()
                && Project::copyProject (source, source, nullptr).failed()
                && Project::copyProject (source, copy, nullptr).failed()
                && Project::copyProject (source, elsewhere.getChildFile ("full"), nullptr).failed() && elsewhere.getChildFile ("full").getNumberOfChildFiles (juce::File::findFiles) == 1
                && Project::copyProject (elsewhere.getChildFile ("full"), elsewhere.getChildFile ("from nothing"), nullptr).failed() && ! elsewhere.getChildFile ("from nothing").exists();
        // Broken off after three files, into a folder that was there (empty): what was copied is no project, the folder is left
        // alone, and the words say where it is. (A folder made by the copy itself goes to the system's trash; that is tried by hand,
        // so that these checks put nothing there.)
        const auto halfway = elsewhere.getChildFile ("broken off");
        int calls = 0;
        const auto broken = halfway.createDirectory().wasOk() ? Project::copyProject (source, halfway, nullptr, [&calls] (double) { return ++calls <= 3; })
                                                              : juce::Result::fail ("not tried");
        ok = ok && broken.failed() && broken.getErrorMessage().contains ("broken off") && broken.getErrorMessage().contains (halfway.getFullPathName())
                && halfway.isDirectory() && ! Project::isProject (halfway) && ! halfway.getChildFile ("project.json").exists()
                && halfway.getNumberOfChildFiles (juce::File::findFiles) + halfway.getChildFile ("Snippets").getNumberOfChildFiles (juce::File::findFiles) >= 1;
        ok = ok && listing (source) == sourceBefore;
        checkRow (ok, "What is refused, and a copy that is broken off. A project is not copied into itself or onto itself, not onto another project, not onto a folder "
                      "that holds something, and a folder that is no project is not copied; in each case nothing is made. A copy that is broken off after three files, "
                      "into an empty folder that was there before, leaves that folder without a project.json, so that it is no project, and says where it is. The "
                      "project it was copied from is untouched every time");
    }
}
