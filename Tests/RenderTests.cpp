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
                 && textOf (tape.chords[0].notes[0], 1) == "rain - Sounds/rain.flac" && textOf (tape.chords[1].notes[0], 1) == "wind - Sounds/wind.flac"
                 && textOf (room.chords[0].notes[0], 1) == "bell - Sounds/bell.flac"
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
                && textOf (back.voices[3].chords[0].notes[0], 1) == "a tone for 14a - Sounds/" + tone + ".flac"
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
        juce::StringArray said;
        juce::String fig, ans, tone, low, cell;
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

        Surface surface;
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
        ok = ok && surface.placements.size() == 9 && made.saveSurface (surface).wasOk();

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
