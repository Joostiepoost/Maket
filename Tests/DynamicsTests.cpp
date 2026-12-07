// DynamicsTests.cpp — stage 4e.6: the dynamics, the lyrics and the annotation
// of a chord.

#include <JuceHeader.h>

#include "TestReport.h"
#include "../Source/Model/Dynamics.h"
#include "../Source/Model/SlotEdit.h"
#include "../Source/Model/SlotPlan.h"
#include "../Source/Model/Bindings.h"
#include "../Source/Model/Settings.h"
#include "../Source/Formats/BachRoll.h"
#include "../Source/Formats/LlllText.h"

using namespace testreport;
using maket::Roll;
namespace dyn = maket::dynamics;
namespace slots = maket::slots;
namespace edit = maket::edit;

namespace
{
    bool about (double a, double b)    { return std::abs (a - b) <= 1.0e-6; }

    /** The project's table; one voice with three chords, the first of two notes. */
    Roll phrase()
    {
        Roll roll;
        maket::HeaderEntry table;
        table.name = "slotinfo";
        roll.header.push_back (table);
        roll.slotInfo = slots::Plan().slotInfo();
        maket::Voice voice;
        voice.name = "Voice 1";
        voice.clef = "G";
        voice.engine = slots::engineId (maket::playing::VoiceEngine::conTimbre);
        for (int c = 0; c < 3; ++c)
        {
            maket::Chord chord;
            chord.onset = 1000.0 * c;
            for (int n = 0; n < (c == 0 ? 2 : 1); ++n)
            {
                maket::Note note;
                note.cents = 6000.0 + 400.0 * n;
                note.duration = 800.0;
                chord.notes.push_back (note);
            }
            voice.chords.push_back (std::move (chord));
        }
        roll.voices.push_back (std::move (voice));
        return roll;
    }
}

void testDynamics (const juce::File& work)
{
    line ("## 27. Dynamics, lyrics and annotation (stage 4e.6)");
    line();
    line ("| Check | Passed |");
    line ("| --- | --- |");

    using H = dyn::Hairpin;

    // --- What is typed ---
    {
        const auto one = dyn::parse ("mp"), three = dyn::parse ("p< f> o"), tail = dyn::parse (" pp<< "), placed = dyn::parse ("0.3 mf> o"),
                   words = dyn::parse ("sub. p = cresc. _ ff"), open = dyn::parse ("<f"), atPoint = dyn::parse ("@2 f>> @ p"), dashes = dyn::parse ("p_<_f_>_o");
        bool ok = one.marks.size() == 1 && one.marks[0].words.size() == 1 && one.marks[0].words[0] == "mp" && one.marks[0].toNext == H::none && dyn::toText (one) == "mp"
                  && three.marks.size() == 3 && three.marks[0].toNext == H::crescendo && three.marks[1].toNext == H::diminuendo && three.marks[2].words[0] == "o"
                  && dyn::toText (three) == "p < f > o"
                  && tail.marks.size() == 1 && tail.marks[0].toNext == H::crescendoExp && dyn::toText (tail) == "pp <<"
                  && placed.marks.size() == 2 && placed.marks[0].at == dyn::Mark::At::manual && about (placed.marks[0].position, 0.3) && dyn::toText (placed) == "0.3 mf > o"
                  && words.marks.size() == 3 && words.marks[0].words.size() == 2 && words.marks[0].words[0] == "sub." && words.marks[1].toNext == H::dashed
                  && dyn::toText (words) == "sub. p = cresc. _ ff"
                  && open.marks.size() == 2 && open.marks[0].words.isEmpty() && open.marks[0].toNext == H::crescendo && dyn::toText (open) == "| < f"
                  && atPoint.marks.size() == 2 && atPoint.marks[0].at == dyn::Mark::At::breakpoint && atPoint.marks[0].breakpoint == 2 && atPoint.marks[1].breakpoint == 3
                  && atPoint.marks[0].toNext == H::diminuendoExp && dyn::toText (atPoint) == "@2 f >> @3 p"
                  && dashes.marks.size() == 3 && dashes.marks[0].toNext == H::crescendoDashed && dashes.marks[1].toNext == H::diminuendoDashed
                  && dyn::parse ("").isEmpty() && dyn::parse ("   ").isEmpty() && dyn::toText ({}).isEmpty()
                  && dyn::direction (H::crescendoExp) == 1 && dyn::direction (H::diminuendoDashed) == -1 && dyn::direction (H::dashed) == 0
                  && dyn::hairpinSign (H::none) == "=" && dyn::hairpinOf ("___") == H::dashed;
        checkRow (ok, "Typed dynamics are read as bach reads them: marks, with a hairpin from each to the next (<, <<, >, >>, _<_, _>_, _, or = for none), a place before a "
                      "mark (0.3, or @2 for a glide point), words beside the signs (sub. p), and | for the end of a hairpin without a mark");
    }

    // --- In the slot, as bach saves them ---
    {
        const auto typed = dyn::parse ("mp< 0.5 sub. p> @2 o");
        const auto content = dyn::toContent (typed);
        bool ok = content.size() == 3 && content[0].size() == 3 && content[0][0].isSymbol ("auto") && content[0][1].isSymbol ("mp") && content[0][2].isSymbol ("<")
                  && content[1][0].isNumber() && about (content[1][0].value, 0.5) && content[1][1].isList() && content[1][1].size() == 2 && content[1][2].isSymbol (">")
                  && content[2][0].isList() && content[2][0][0].isSymbol ("breakpoint") && content[2][2].isSymbol ("=")
                  && dyn::toText (dyn::fromContent (content)) == "mp < 0.5 sub. p > @2 o";
        // What a file may hold: bach's lists, or plain words.
        maket::Llll lists, plain;
        ok = ok && maket::readLlllText ("[auto mp <] [auto ff =]", lists).wasOk() && dyn::toText (dyn::fromContent (lists)) == "mp < ff"
                && maket::readLlllText ("p < f", plain).wasOk() && dyn::toText (dyn::fromContent (plain)) == "p < f"
                && dyn::fromContent ({}).isEmpty() && dyn::toContent ({}).size() == 0;
        // Through a roll file and back.
        Roll roll = phrase();
        bool changed = false;
        ok = ok && dyn::setText (roll, 0, 0, dyn::Kind::dynamics, "pp<< f> o", changed).wasOk() && changed
                && dyn::setText (roll, 0, 1, dyn::Kind::lyrics, "Glo-", changed).wasOk() && dyn::setText (roll, 0, 2, dyn::Kind::annotation, "sul pont.", changed).wasOk();
        const auto file = work.getChildFile ("dynamics.txt");
        Roll again;
        juce::StringArray remarks;
        ok = ok && maket::writeBachRollFile (file, roll).wasOk() && maket::readBachRollFile (file, again, remarks).wasOk()
                && dyn::textOf (again, 0, 0, dyn::Kind::dynamics) == "pp << f > o" && dyn::textOf (again, 0, 1, dyn::Kind::lyrics) == "Glo-"
                && dyn::textOf (again, 0, 2, dyn::Kind::annotation) == "sul pont.";
        checkRow (ok, "Dynamics are kept in the slot as bach saves them (a list per mark: its place, its words, its hairpin) and read from bach's lists or from plain words; "
                      "dynamics, lyrics and an annotation written to a roll file read back the same");
    }

    // --- Louder and softer ---
    {
        bool ok = dyn::energyOf ("o") == 0 && dyn::energyOf ("pppp") == 96 && dyn::energyOf ("p") == 99 && dyn::energyOf ("mp") == 100 && dyn::energyOf ("mf") == 101
                  && dyn::energyOf ("f") == 102 && dyn::energyOf ("ffff") == 105 && dyn::energyOf ("fz") == 200 && dyn::energyOf ("sf") == 201 && dyn::energyOf ("sffz") == 202
                  && dyn::isSign ("fp") && dyn::isSign ("sfpp") && dyn::isSign ("rfz") && ! dyn::isSign ("sub.") && ! dyn::isSign ("cresc.") && ! dyn::isSign ("f.") && ! dyn::isSign ("");
        auto marks = dyn::parse ("pp< mf> o");
        ok = ok && dyn::step (marks, 1) && dyn::toText (marks) == "p < f > o" && dyn::step (marks, -1) && dyn::step (marks, -1) && dyn::toText (marks) == "ppp < mp > o";
        auto edges = dyn::parse ("pppp< ffff");
        ok = ok && dyn::step (edges, -1) && dyn::toText (edges) == "pppp < fff" && dyn::step (edges, 1) && dyn::step (edges, 1) && dyn::toText (edges) == "pp < ffff";
        auto others = dyn::parse ("sub. sfz> fp");
        ok = ok && ! dyn::step (others, 1) && dyn::toText (others) == "sub. sfz > fp";
        auto word = dyn::parse ("sub. p");
        ok = ok && dyn::step (word, 1) && dyn::toText (word) == "sub. mp";
        checkRow (ok, "A step louder or softer moves every sign from pppp to ffff one place along p, mp, mf, f (K48, K49); o, the sforzati, fp and words stay as they are");
    }

    // --- Where the marks stand ---
    {
        const auto three = dyn::parse ("p< f> o"), one = dyn::parse ("mf"), placed = dyn::parse ("p< 0.25 f> o"), atPoints = dyn::parse ("@1 p< @2 f");
        bool ok = about (dyn::placeOf (three, 0), 0.0) && about (dyn::placeOf (three, 1), 0.5) && about (dyn::placeOf (three, 2), 1.0)
                  && about (dyn::placeOf (one, 0), 0.0) && about (dyn::placeOf (placed, 1), 0.25) && about (dyn::placeOf (placed, 2), 1.0)
                  && about (dyn::placeOf (atPoints, 0, { 0.4, 0.9 }), 0.4) && about (dyn::placeOf (atPoints, 1, { 0.4, 0.9 }), 0.9)
                  && about (dyn::placeOf (atPoints, 1), 1.0) && about (dyn::placeOf (three, 7), 0.0);
        checkRow (ok, "The marks stand along the note that bears them: the first at its start, the last at its end, the others evenly between; or at the place written "
                      "before the mark, or at a glide point");
    }

    // --- The chord's dynamics, lyrics and annotation ---
    {
        Roll roll = phrase();
        const auto linked = dyn::linkedSlots (roll);
        bool changed = false;
        bool ok = linked.dynamics == 20 && linked.lyrics == 21 && linked.annotation == 24 && linked.of (dyn::Kind::lyrics) == 21
                  && dyn::textOf (roll, 0, 0, dyn::Kind::dynamics).isEmpty() && dyn::bearerOf (roll.voices[0].chords[0], 20) == -1
                  && dyn::setText (roll, 0, 0, dyn::Kind::dynamics, "p<f", changed).wasOk() && changed && dyn::textOf (roll, 0, 0, dyn::Kind::dynamics) == "p < f"
                  && dyn::bearerOf (roll.voices[0].chords[0], 20) == 0 && ! slots::holds (roll.voices[0].chords[0].notes[1], 20)
                  && dyn::setText (roll, 0, 0, dyn::Kind::dynamics, " p < f ", changed).wasOk() && ! changed
                  && dyn::setText (roll, 0, 0, dyn::Kind::lyrics, "A-", changed).wasOk() && changed && dyn::setText (roll, 0, 1, dyn::Kind::lyrics, "men", changed).wasOk()
                  && dyn::textOf (roll, 0, 0, dyn::Kind::lyrics) == "A-" && dyn::textOf (roll, 0, 1, dyn::Kind::lyrics) == "men"
                  && dyn::setText (roll, 0, 2, dyn::Kind::annotation, "senza vibrato", changed).wasOk() && dyn::textOf (roll, 0, 2, dyn::Kind::annotation) == "senza vibrato"
                  && dyn::setText (roll, 0, 0, dyn::Kind::lyrics, "", changed).wasOk() && changed && dyn::textOf (roll, 0, 0, dyn::Kind::lyrics).isEmpty()
                  && dyn::setText (roll, 0, 9, dyn::Kind::lyrics, "x", changed).failed();
        // The note that already holds them keeps them.
        Roll upper = phrase();
        bool upperChanged = false;
        ok = ok && slots::setContent (upper, { { 0, 0, 1 } }, 20, "dynamics", "f", upperChanged).wasOk() && dyn::bearerOf (upper.voices[0].chords[0], 20) == 1
                && dyn::setText (upper, 0, 0, dyn::Kind::dynamics, "ff>", changed).wasOk() && dyn::bearerOf (upper.voices[0].chords[0], 20) == 1
                && slots::contentText (upper.voices[0].chords[0].notes[1], 20, "dynamics") == "ff >" && slots::isTyped ("dynamics");
        // Up and down for a chord; the chord beside; a locked chord; a roll without such slots.
        ok = ok && dyn::stepChord (roll, 0, 0, 1) && dyn::textOf (roll, 0, 0, dyn::Kind::dynamics) == "mp < ff" && ! dyn::stepChord (roll, 0, 1, 1)
                && dyn::neighbourChord (roll, 0, 0, 1) == 1 && dyn::neighbourChord (roll, 0, 2, 1) == -1 && dyn::neighbourChord (roll, 0, 0, -1) == -1 && dyn::neighbourChord (roll, 0, 2, -1) == 1;
        roll.voices[0].chords[0].notes[0].flags |= maket::flagLocked;
        ok = ok && dyn::setText (roll, 0, 0, dyn::Kind::dynamics, "pp", changed).failed() && ! dyn::stepChord (roll, 0, 0, 1) && dyn::textOf (roll, 0, 0, dyn::Kind::dynamics) == "mp < ff";
        Roll bare = phrase();
        bare.slotInfo.clear();
        const auto none = dyn::linkedSlots (bare);
        ok = ok && none.dynamics == 0 && none.lyrics == 0 && none.annotation == 0 && dyn::setText (bare, 0, 0, dyn::Kind::dynamics, "p", changed).failed();
        // A roll that names its own slots for them.
        Roll named = phrase();
        maket::HeaderEntry link;
        link.name = "linklyricstoslot";
        link.content.items.push_back (maket::Llll::makeSymbol ("linklyricstoslot"));
        link.content.items.push_back (maket::Llll::makeInteger (24));
        named.header.push_back (link);
        ok = ok && dyn::linkedSlots (named).lyrics == 24;
        link.content.items[1] = maket::Llll::makeInteger (5);          // a curve: no slot for lyrics
        named.header.back() = link;
        ok = ok && dyn::linkedSlots (named).lyrics == 0;
        checkRow (ok, "A chord's dynamics, lyrics and annotation live in slots 20, 21 and 24 of one of its notes (the one that holds them already, else its first); an empty "
                      "text takes them away; a locked chord refuses; a roll may name other slots for them, and one without such slots says so");
    }

    // --- Slicing, and the keys and settings ---
    {
        Roll roll = phrase();
        bool changed = false;
        bool ok = dyn::setText (roll, 0, 1, dyn::Kind::dynamics, "f>", changed).wasOk() && dyn::setText (roll, 0, 1, dyn::Kind::lyrics, "la", changed).wasOk()
                  && dyn::setText (roll, 0, 1, dyn::Kind::annotation, "arco", changed).wasOk()
                  && slots::setContent (roll, { { 0, 1, 0 } }, 1, "text", "violin.arco", changed).wasOk();
        maket::RollSelection selection;
        ok = ok && edit::slice (roll, selection, { 0, 1, 0 }, 1400.0) && roll.voices[0].chords.size() == 4;
        if (ok)
            ok = dyn::textOf (roll, 0, 1, dyn::Kind::dynamics) == "f >" && dyn::textOf (roll, 0, 1, dyn::Kind::lyrics) == "la" && dyn::textOf (roll, 0, 1, dyn::Kind::annotation) == "arco"
                 && dyn::textOf (roll, 0, 2, dyn::Kind::dynamics).isEmpty() && dyn::textOf (roll, 0, 2, dyn::Kind::lyrics).isEmpty() && dyn::textOf (roll, 0, 2, dyn::Kind::annotation).isEmpty()
                 && slots::contentText (roll.voices[0].chords[2].notes[0], 1, "text") == "violin.arco";

        maket::Bindings bindings (work.getChildFile ("keys of 4e6.json"));
        maket::Settings settings (work.getChildFile ("settings of 4e6.json"));
        ok = ok && bindings.get ("chord.editDynamics").toText() == "shift+cmd+D" && bindings.get ("chord.editLyrics").toText() == "shift+cmd+L" && bindings.allClashes().isEmpty()
                && settings.isOn ("showDynamics") && settings.isOn ("showLyrics") && settings.isOn ("showAnnotations");
        checkRow (ok, "The second half of a sliced note does not say the dynamics, the lyrics and the annotation again (its sound it keeps); typing dynamics and typing lyrics "
                      "have bach's keys under Keys and mouse; three settings show or hide them");
    }

    line();
}
