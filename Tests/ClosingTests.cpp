// ClosingTests.cpp — stage 4h: the closing test of step 4.
//
// "A passage is written from scratch, reopened and exported to bach." Joost does that by hand in the app; this is
// the same walk through the code under the gestures: every step calls the function the mouse or the key calls. The
// passage is on three engines (conTimbre, the synth, a soundfont), is kept in a project, read again, written for
// ScAst, read back from that file into a second project, and played. The project is left in
// Temp/written by Maket/Closing project by Maket, to open and listen to.

#include "TestReport.h"
#include "../Source/Engine/Playing.h"
#include "../Source/Engine/Soundfont.h"
#include "../Source/Formats/BachRoll.h"
#include "../Source/Model/CurveEdit.h"
#include "../Source/Model/DynamicsApply.h"
#include "../Source/Model/MarkerEdit.h"
#include "../Source/Model/Project.h"
#include "../Source/Model/RollEdit.h"
#include "../Source/Model/RollExport.h"
#include "../Source/Model/RollImport.h"
#include "../Source/Model/SlotEdit.h"
#include "../Source/Model/SlotPlan.h"
#include "../Source/Model/VoiceEdit.h"

#include <cmath>
#include <limits>

using namespace testreport;
using maket::NoteRef;
using maket::Roll;
using maket::RollSelection;
using maket::SynthNote;
using maket::playing::VoiceEngine;
namespace edit = maket::edit;
namespace slots = maket::slots;

namespace
{
    const double forever = std::numeric_limits<double>::max();
    const double rate = 48000.0;

    RollSelection selectionOf (std::initializer_list<NoteRef> refs)
    {
        RollSelection s;
        for (const auto& r : refs) s.notes.insert (r);
        return s;
    }

    /** The chord of a voice that begins at `ms`, or -1. */
    int chordAt (const Roll& roll, int voice, double ms)
    {
        const auto& chords = roll.voices[(size_t) voice].chords;
        for (size_t i = 0; i < chords.size(); ++i)
            if (std::abs (chords[i].onset - ms) < 0.5) return (int) i;
        return -1;
    }

    NoteRef noteAt (const Roll& roll, int voice, double ms, int note = 0)     { return { voice, chordAt (roll, voice, ms), note }; }

    /** Types `text` into a slot of some notes, as the slot window does. */
    bool type (Roll& roll, const maket::slots::Plan& plan, std::vector<NoteRef> notes, int number, const juce::String& text)
    {
        if (notes.empty() || notes[0].chord < 0) return false;
        const auto shown = slots::shownSlot (roll, notes[0].voice, plan, number);
        bool changed = false;
        return shown.number == number && slots::setContent (roll, notes, number, shown.kind, text, changed).wasOk() && changed;
    }

    maket::Note& noteOf (Roll& roll, const NoteRef& r)   { return roll.voices[(size_t) r.voice].chords[(size_t) r.chord].notes[(size_t) r.note]; }

    /** Every note as "voice onset cents duration velocity", by voice and time: what must survive a file. */
    juce::String notesOf (const Roll& roll)
    {
        juce::StringArray lines;
        for (size_t v = 0; v < roll.voices.size(); ++v)
            for (const auto& chord : roll.voices[v].chords)
                for (const auto& note : chord.notes)
                    lines.add (juce::String ((int) v) + " " + juce::String (chord.onset, 2) + " " + juce::String (note.cents, 2) + " " + juce::String (note.duration, 2)
                               + " " + juce::String (note.velocity) + " " + juce::String ((int) note.breakpoints.size()));
        return lines.joinIntoString ("\n");
    }

    double loudness (const std::vector<float>& x, double fromMs, double toMs)
    {
        const int a = std::max (0, (int) (fromMs * rate / 1000.0)), b = std::min ((int) x.size(), (int) (toMs * rate / 1000.0));
        double sum = 0.0;
        for (int i = a; i < b; ++i) sum += (double) x[(size_t) i] * x[(size_t) i];
        return std::sqrt (sum / std::max (1, b - a));
    }
}

void testClosing (const juce::File& temp, const juce::File& material)
{
    line ("## 34. The closing of step 4: a passage written from scratch (stage 4h)");
    line();
    line ("Step 4's closing test is a passage written from scratch, reopened and exported to bach. Joost does it by hand in the app. Here the same "
          "walk is made through the code under the gestures: each step calls the function the mouse or the key calls. The passage has a cello on "
          "conTimbre, a voice on Maket's synth and an organ from a soundfont. The project is left in `Temp/written by Maket/Closing project by Maket`.");
    line();
    line ("| Check | Result |");
    line ("|---|---|");

    const auto folder = temp.getChildFile ("written by Maket");
    const auto projectFolder = folder.getChildFile ("Closing project by Maket");
    const auto fontFile = material.getChildFile ("Soundfont 4g2").getChildFile ("GeneralUser-GS.sf2");
    projectFolder.deleteRecursively();
    folder.createDirectory();

    maket::Project project;
    juce::String id;
    Roll roll;
    juce::StringArray remarks;

    // --- A new project, a soundfont, a new snippet of three voices, each on its engine ---
    {
        bool ok = maket::Project::create (projectFolder, 48000.0, 442.0, project).wasOk()
                  && project.importSoundfont (fontFile).wasOk()
                  && project.setVoices ({ "cello" }).wasOk()
                  && project.newRoll ("Passage from scratch", { { "cello", "F" }, { "synth", "G" }, { "organ", "FG" } }, VoiceEngine::conTimbre, id).wasOk()
                  && project.loadRoll (id, roll, remarks).wasOk() && roll.voices.size() == 3 && roll.numNotes() == 0;
        if (ok)
        {
            slots::setEngine (roll, 1, VoiceEngine::synth, true);          // a click on the engine tag
            slots::setEngine (roll, 2, VoiceEngine::soundfont, true);
            const auto engines = slots::enginesOf (roll);
            ok = engines.size() == 3 && engines[0] == VoiceEngine::conTimbre && engines[1] == VoiceEngine::synth && engines[2] == VoiceEngine::soundfont;
        }
        checkRow (ok, "A new project with a soundfont in its folder Soundfonts, and a new snippet of three empty voices: a cello on conTimbre, one on the synth, an organ on the soundfont engine");
    }
    const auto& plan = project.getPlan();
    const std::vector<VoiceEngine> engines { VoiceEngine::conTimbre, VoiceEngine::synth, VoiceEngine::soundfont };

    // --- Notes: added, moved, copied, pasted, joined, grouped, bent ---
    {
        // The cello: six notes in eighth tones, added one by one (a double click each).
        const double cents[] = { 4800.0, 4825.0, 4850.0, 4900.0, 5000.0, 5150.0 };
        for (int i = 0; i < 6; ++i) edit::insertChord (roll, 0, 500.0 * i, cents[i], 400.0, 80);
        bool ok = roll.voices[0].chords.size() == 6;

        // The last one dragged a quarter of a second later and an eighth tone up; then made louder with the mouse.
        auto sel = selectionOf ({ noteAt (roll, 0, 2500.0) });
        edit::Move move;
        move.ms = 250.0;
        move.cents = 25.0;
        move.pitchGrid = 25.0;
        ok = ok && edit::move (roll, sel, move) && chordAt (roll, 0, 2750.0) >= 0 && std::abs (noteOf (roll, noteAt (roll, 0, 2750.0)).cents - 5175.0) < 0.01;
        sel = selectionOf ({ noteAt (roll, 0, 2750.0) });
        ok = ok && edit::changeVelocity (roll, sel, 20.0) && noteOf (roll, noteAt (roll, 0, 2750.0)).velocity == 100;

        // The first three copied and pasted at four seconds; the pasted ones spread evenly, then joined end to start (legato).
        sel = selectionOf ({ noteAt (roll, 0, 0.0), noteAt (roll, 0, 500.0), noteAt (roll, 0, 1000.0) });
        const auto clip = edit::copy (roll, sel);
        ok = ok && clip.numNotes() == 3 && edit::paste (roll, sel, clip, false, 4000.0, 0) && roll.voices[0].chords.size() == 9 && sel.notes.size() == 3
                && chordAt (roll, 0, 4000.0) >= 0 && chordAt (roll, 0, 5000.0) >= 0;
        ok = ok && edit::legato (roll, sel) && std::abs (noteOf (roll, noteAt (roll, 0, 4000.0)).duration - 500.0) < 0.01;

        // Two of them made a group; the last pasted note bent two semitones up by its tail, with a point half-way.
        sel = selectionOf ({ noteAt (roll, 0, 4000.0), noteAt (roll, 0, 4500.0) });
        bool made = false;
        ok = ok && edit::toggleGroup (roll, sel, made) && made && edit::groupOfAll (roll, sel) > 0;
        const auto bent = noteAt (roll, 0, 5000.0);
        sel = selectionOf ({ bent });
        ok = ok && edit::setDuration (roll, sel, 1500.0) && edit::moveTail (roll, sel, 200.0, 25.0) && edit::addPoint (roll, bent, 0.5) >= 0
                && noteOf (roll, bent).breakpoints.size() >= 2;

        // The synth: a line of five notes typed one after the other, then all five a fifth higher with the arrows.
        for (int i = 0; i < 5; ++i) edit::insertChord (roll, 1, 1000.0 * i, 6000.0 + 150.0 * i, 900.0, 90);
        sel = edit::everything (roll);
        for (auto it = sel.notes.begin(); it != sel.notes.end();) it = it->voice == 1 ? std::next (it) : sel.notes.erase (it);
        edit::Move fifth;
        fifth.cents = 700.0;
        fifth.mayChangeVoice = false;
        ok = ok && sel.notes.size() == 5 && edit::move (roll, sel, fifth) && std::abs (noteOf (roll, noteAt (roll, 1, 0.0)).cents - 6700.0) < 0.01;

        // The organ: two chords of three notes. Each note is added by itself, a little apart; then the three are selected
        // and brought onto one onset as one chord (Align And Merge Into One Chord).
        auto chordOf = [&roll, &ok] (double onset, std::initializer_list<double> pitches, double duration)
        {
            RollSelection three;
            double at = onset;
            for (double c : pitches) { three.notes.insert (edit::insertChord (roll, 2, at, c, duration, 70)); at += 40.0; }
            ok = ok && three.notes.size() == 3 && edit::alignAndMerge (roll, three);
        };
        chordOf (0.0, { 5500.0, 5900.0, 6250.0 }, 2800.0);
        chordOf (3000.0, { 5300.0, 5750.0, 6200.0 }, 3500.0);
        ok = ok && roll.voices[2].chords.size() == 2 && roll.voices[2].chords[0].notes.size() == 3 && roll.voices[2].chords[1].notes.size() == 3
                && chordAt (roll, 2, 0.0) == 0 && chordAt (roll, 2, 3000.0) == 1 && roll.numNotes() == 9 + 5 + 6;
        checkRow (ok, "Notes are written as the gestures write them: added one by one in eighth tones, dragged in time and pitch, made louder, copied and pasted, "
                      "joined end to start, grouped, bent by the tail with a point half-way, moved a fifth up together, and stacked into chords (" + juce::String (roll.numNotes()) + " notes)");
    }

    // --- Slots: sounds, dynamics, curves, a note in words ---
    {
        // The cello: plucked from the first note, bowed from the pasted ones; a crescendo typed as dynamics and turned into velocities and a level curve.
        bool ok = type (roll, plan, { noteAt (roll, 0, 0.0) }, 1, "pizz") && type (roll, plan, { noteAt (roll, 0, 4000.0) }, 1, "ordinario")
                  && type (roll, plan, { noteAt (roll, 0, 0.0) }, 20, "p<") && type (roll, plan, { noteAt (roll, 0, 2750.0) }, 20, "f")
                  && type (roll, plan, { noteAt (roll, 0, 4000.0) }, 20, "mp") && type (roll, plan, { noteAt (roll, 0, 0.0) }, 24, "from scratch");
        const auto applied = maket::dynamics::toVelocities (roll, nullptr, project.getLevels());
        const int first = noteOf (roll, noteAt (roll, 0, 0.0)).velocity, middle = noteOf (roll, noteAt (roll, 0, 1500.0)).velocity, top = noteOf (roll, noteAt (roll, 0, 2750.0)).velocity;
        ok = ok && applied.notes > 0 && first == project.getLevels().valueOf ("p") && top == project.getLevels().valueOf ("f") && first < middle && middle < top;
        // The bent note swells and fades: a level curve drawn in slot 2 (kept from 0 to 1).
        maket::curves::setPoints (noteOf (roll, noteAt (roll, 0, 5000.0)), 2, { { 0.0, 0.3, 0.0 }, { 750.0, 1.0, 0.0 }, { 1500.0, 0.2, 0.0 } });
        // And a gain curve on the long bowed note before it (slot 3: half-way is 0 dB).
        maket::curves::setPoints (noteOf (roll, noteAt (roll, 0, 4500.0)), 3, { { 0.0, 0.5, 0.0 }, { 500.0, 0.65, 0.0 } });

        // The synth: a saw from the first note on, a filter that opens on the third, a waveshape curve on the last.
        ok = ok && type (roll, plan, { noteAt (roll, 1, 0.0) }, 1, "saw") && type (roll, plan, { noteAt (roll, 1, 2000.0) }, 4, "lp");
        maket::curves::setPoints (noteOf (roll, noteAt (roll, 1, 2000.0)), 5, { { 0.0, 0.3, 0.0 }, { 900.0, 0.8, 0.0 } });
        maket::curves::setPoints (noteOf (roll, noteAt (roll, 1, 2000.0)), 6, { { 0.0, 0.4, 0.0 } });
        maket::curves::setPoints (noteOf (roll, noteAt (roll, 1, 4000.0)), 3, { { 0.0, 0.0, 0.0 }, { 900.0, 1.0, 0.0 } });

        // The organ: its preset named once, for every note of the first chord at once; the second chord softer by the voice's volume.
        ok = ok && type (roll, plan, { noteAt (roll, 2, 0.0, 0), noteAt (roll, 2, 0.0, 1), noteAt (roll, 2, 0.0, 2) }, 1, "GeneralUser-GS.sf2 Pipe Organ");
        for (int n = 0; n < 3; ++n) maket::curves::setPoints (noteOf (roll, noteAt (roll, 2, 3000.0, n)), 3, { { 0.0, 0.5, 0.0 }, { 3500.0, 0.25, 0.0 } });
        ok = ok && slots::contentText (noteOf (roll, noteAt (roll, 2, 0.0, 1)), 1, "text") == "GeneralUser-GS.sf2 Pipe Organ"
                && ! slots::holds (noteOf (roll, noteAt (roll, 2, 3000.0, 0)), 1);
        checkRow (ok, "Slots are filled as the slot windows fill them: a technique and typed dynamics on the cello (turned into velocities: p " + juce::String (first)
                      + ", then " + juce::String (middle) + " on the way, f " + juce::String (top) + "), a level and a gain curve, the synth's sound, filter and "
                        "waveshape curve, the soundfont's preset for a whole chord at once, the voice's volume, an annotation");
    }

    // --- Voices and markers ---
    {
        // A second staff for the organ, under it, with its own name and clef, joined with it into one ensemble; a low note on it.
        const int low = maket::voices::insertBeside (roll, 2, true);
        bool ok = low == 3 && roll.voices.size() == 4 && maket::voices::setName (roll, 3, "organ low").wasOk() && maket::voices::setClef (roll, 3, "F").wasOk()
                  && maket::voices::joinWithNext (roll, 2).wasOk() && slots::enginesOf (roll)[3] == VoiceEngine::soundfont;
        // (A sound lasts within its voice: the lower staff is a voice of its own and names its preset itself, here by the preset alone.)
        const auto lowNote = edit::insertChord (roll, 3, 3000.0, 3600.0, 3500.0, 70);
        ok = ok && type (roll, plan, { lowNote }, 1, "Pipe Organ");
        int first = 0, last = 0;
        maket::voices::ensembleOf (roll, 2, first, last);
        ok = ok && first == 2 && last == 3;

        // Markers: a time signature and a tempo at the start, a named place at four seconds.
        const int a = maket::markers::add (roll, 0.0);
        ok = ok && a >= 0 && maket::markers::setRole (roll, a, "timesig", "3 4").wasOk();
        const int b = maket::markers::add (roll, 0.0);
        ok = ok && b >= 0 && maket::markers::setRole (roll, b, "tempo", "60").wasOk();
        const int c = maket::markers::add (roll, 4000.0);
        ok = ok && c >= 0 && maket::markers::rename (roll, c, "bowed").wasOk() && roll.markers.size() == 3;
        int roles = 0;
        for (const auto& m : roll.markers) roles += m.role == "timesig" || m.role == "tempo" ? 1 : 0;
        checkRow (ok && roles == 2, "A voice is inserted, named, given a clef and joined into an ensemble with the one above; markers are added, one named, two given a role "
                                    "(a time signature of 3/4 and a tempo of 60)");
    }

    // --- Kept, and read again ---
    const auto asWritten = maket::writeBachRollText (roll);
    {
        bool ok = project.saveRoll (id, roll).wasOk();
        maket::Project again;
        Roll back;
        juce::StringArray said;
        ok = ok && maket::Project::open (projectFolder, again, said).wasOk() && again.getSnippets().size() == 1 && again.getSnippets()[0].name == "Passage from scratch"
                && again.loadRoll (again.getSnippets()[0].id, back, said).wasOk();
        const bool same = ok && maket::writeBachRollText (back) == asWritten && notesOf (back) == notesOf (roll) && back.markers.size() == 3
                          && slots::enginesOf (back) == slots::enginesOf (roll) && again.soundfontsFolder().getChildFile ("GeneralUser-GS.sf2").existsAsFile();
        maket::SoundfontPlayer fonts;
        const bool read = fonts.loadFolder (again.soundfontsFolder()).isEmpty() && fonts.find ("GeneralUser-GS.sf2 Pipe Organ").exact;
        checkRow (same && read, "The passage is kept in the project and, with the project opened anew, read back exactly as it was written: every note, glide, slot, group, voice, "
                                "ensemble, marker and engine, and the project's soundfont with it");
    }

    // --- Written for ScAst, and read back from that file ---
    {
        const auto exportPlan = maket::transfer::ExportPlan::of ("scast", roll);
        const auto out = maket::transfer::forExport (roll, exportPlan);
        const auto file = folder.getChildFile ("Closing passage by Maket (for ScAst).txt");
        Roll fromFile;
        juce::StringArray said;
        bool ok = maket::writeBachRollFile (file, out).wasOk() && maket::readBachRollFile (file, fromFile, said).wasOk()
                  && notesOf (fromFile) == notesOf (roll) && fromFile.voices.size() == 4 && fromFile.markers.size() == 3
                  && fromFile.voices[3].name == "organ low" && fromFile.voices[0].name == "cello";
        // In the file the level is written from 0 to 127, as ScAst reads it; inside Maket it is kept from 0 to 1.
        double high = 0.0;
        if (ok)
            for (const auto& p : maket::curves::pointsOf (noteOf (fromFile, noteAt (fromFile, 0, 5000.0)), 2)) high = std::max (high, p.y);
        ok = ok && std::abs (high - 127.0) < 0.01;

        // A second project takes the file in, with the project's own table and the engines by the MIDI channels the export wrote.
        const auto secondFolder = temp.getChildFile ("Closing project, read back");
        secondFolder.deleteRecursively();
        maket::Project second;
        juce::String newId;
        Roll returned;
        maket::transfer::ImportPlan importPlan;
        importPlan.engines = "channels";
        importPlan.applyTable = true;
        ok = ok && maket::Project::create (secondFolder, 48000.0, 442.0, second).wasOk() && second.importRoll (file, newId, said, &importPlan).wasOk()
                && second.loadRoll (newId, returned, said).wasOk();
        bool same = false;
        if (ok)
        {
            double top = 0.0;
            for (const auto& p : maket::curves::pointsOf (noteOf (returned, noteAt (returned, 0, 5000.0)), 2)) top = std::max (top, p.y);
            const auto e = slots::enginesOf (returned);
            int groups = 0;
            for (const auto& chord : returned.voices[0].chords) groups += edit::groupAt (returned, { 0, (int) (&chord - returned.voices[0].chords.data()), 0 }) > 0 ? 1 : 0;
            same = notesOf (returned) == notesOf (roll) && std::abs (top - 1.0) < 0.001
                   && e.size() == 4 && e[0] == VoiceEngine::conTimbre && e[1] == VoiceEngine::synth && e[2] == VoiceEngine::soundfont && e[3] == VoiceEngine::soundfont
                   && slots::contentText (noteOf (returned, noteAt (returned, 1, 0.0)), 1, "text") == "saw"
                   && slots::contentText (noteOf (returned, noteAt (returned, 2, 0.0, 0)), 1, "text") == "GeneralUser-GS.sf2 Pipe Organ"
                   && slots::contentText (noteOf (returned, noteAt (returned, 0, 0.0)), 24, "text") == "from scratch"
                   && groups == 2 && returned.markers.size() == 3 && maket::markers::valueText (returned.markers[0]).isNotEmpty();
            if (! same) std::cout << "closing, read back: top " << top << " groups " << groups << " engines " << (int) e.size() << std::endl;
        }
        checkRow (ok && same, "Exported for ScAst (`Temp/written by Maket/Closing passage by Maket (for ScAst).txt`: the level written from 0 to 127) and read back from that "
                              "file into a second project: the same notes and glides, the curves from 0 to 1 again, every voice on its engine by its MIDI channel, "
                              "sounds, annotation, group and markers as they were");
        secondFolder.deleteRecursively();
    }

    // --- Played ---
    {
        const auto playEngines = slots::enginesOf (roll);
        const auto prepared = maket::playing::prepare (roll, playEngines);
        int numbers = 0, notesOn = 0, programs = 0, dynamics = 0, gains = 0;
        for (const auto& m : maket::playing::messagesForPass (prepared, 0.0, forever, 1, numbers))
        {
            notesOn += m.message.address == "ctnote" ? 1 : 0;
            programs += m.message.address == "program" ? 1 : 0;
            dynamics += m.message.address == "ctdynamic" ? 1 : 0;
            gains += m.message.address == "gain" ? 1 : 0;
        }
        const auto own = maket::playing::synthNotesForPass (prepared, 0.0, forever);
        int saws = 0, filtered = 0, shaped = 0, organ = 0, softer = 0;
        for (const auto& n : own)
        {
            if (n.soundfont) { organ += n.sound.endsWith ("Pipe Organ") ? 1 : 0; softer += n.volume.size() == 2 ? 1 : 0; continue; }
            saws += n.shape == SynthNote::saw ? 1 : 0;
            filtered += n.filter == SynthNote::lowPass ? 1 : 0;
            shaped += n.morph.empty() ? 0 : 1;
        }
        bool ok = notesOn == 9 && programs >= 2 && dynamics > 0 && gains > 0
                  && own.size() == 12 && saws == 5 && filtered == 1 && shaped == 1 && organ == 7 && softer == 3;
        if (! ok) std::cout << "closing, played: " << notesOn << " " << programs << " " << dynamics << " " << gains << " | " << own.size() << " " << saws << " " << filtered
                            << " " << shaped << " " << organ << " " << softer << std::endl;

        // Maket's own sound of it, into memory: the synth and the organ sound where their notes are, and nothing is left after the end.
        maket::SoundfontPlayer fonts;
        fonts.loadFolder (project.soundfontsFolder());
        fonts.setLevel (-12.0);
        maket::Synth synth;
        synth.setSoundfontPlayer (&fonts);
        synth.setStandardPitch (442.0);
        synth.prepare (rate);
        synth.addNotes (own);
        const int total = (int) (9.0 * rate);
        std::vector<float> l ((size_t) total, 0.0f), r ((size_t) total, 0.0f);
        for (int done = 0; done < total; done += 512) synth.render (l.data() + done, r.data() + done, std::min (512, total - done), done * 1000.0 / rate);
        bool finite = true;
        float peak = 0.0f;
        for (float x : l) { finite = finite && std::isfinite (x); peak = std::max (peak, std::abs (x)); }
        ok = ok && finite && peak > 0.02f && peak < 1.0f && loudness (l, 200.0, 800.0) > 0.005 && loudness (l, 5200.0, 6200.0) > 0.001
                && loudness (l, 8500.0, 9000.0) < 1.0e-5 && synth.numNotes() == 0;
        if (! ok) std::cout << "closing, sound: " << peak << " " << loudness (l, 200.0, 800.0) << " " << loudness (l, 5200.0, 6200.0) << " " << loudness (l, 8500.0, 9000.0) << std::endl;
        checkRow (ok, "Played: the cello's nine notes go to the ePlayer with their techniques, dynamics and gain; the synth's five are saws from the first on, one filtered, "
                      "one changing shape; the organ's seven play the pipe organ (named on the first chord and, for the lower staff, on its own note), the second chord fading by the voice's volume. Maket's own sound of it "
                      "is there where the notes are and gone after the end");
    }

    line();
}
