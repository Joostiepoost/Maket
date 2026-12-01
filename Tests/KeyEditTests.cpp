// KeyEditTests.cpp — stage 4c.1: what the keys do to notes, apart from the
// window: how far an arrow moves, the steps of the pitch grid and the
// octaves (which keep a note's spelling), bach's control key with a letter,
// the other spellings of a pitch and the names they are kept as, snapping
// to the grid, and a run of the same key as one step for undo. Also the
// changes to the keys table of 1 Dec 2026.

#include <JuceHeader.h>
#include <cmath>

#include "TestReport.h"
#include "../Source/Model/Bindings.h"
#include "../Source/Model/RollEdit.h"
#include "../Source/Notation/Spelling.h"
#include "../Source/Notation/Staves.h"
#include "../Source/Formats/BachRoll.h"
#include "../Source/Formats/LlllText.h"

using namespace testreport;
using maket::Bindings;
using maket::KeyChord;
using maket::NoteRef;
using maket::Roll;
using maket::RollSelection;
namespace edit = maket::edit;
namespace notation = maket::notation;

namespace
{
    maket::Note note (double cents, double duration, const char* name = "")
    {
        maket::Note n;
        n.cents = cents;
        n.duration = duration;
        n.pitchName = name;
        return n;
    }

    maket::Chord chord (double onset, std::initializer_list<maket::Note> notes)
    {
        maket::Chord c;
        c.onset = onset;
        c.notes = notes;
        return c;
    }

    /** Flute (G clef): C, C sharp and E flat at 0; a D flat that the file named so at 1000; an F a little high,
        off every grid, at 2000; a gliding G at 3000. Cello (F clef): a C at 500. */
    Roll testRoll()
    {
        Roll roll;
        maket::Voice flute, cello;
        flute.name = "Flute";
        flute.clef = "G";
        cello.name = "Cello";
        cello.clef = "F";
        flute.chords.push_back (chord (0.0,    { note (6000.0, 800.0), note (6100.0, 800.0), note (6300.0, 800.0) }));
        flute.chords.push_back (chord (1000.0, { note (6100.0, 500.0, "Db5") }));
        flute.chords.push_back (chord (2000.0, { note (6510.0, 500.0) }));
        auto gliding = note (6700.0, 900.0);
        gliding.breakpoints = { { 0.0, 0.0, 0.0, false, 0 }, { 0.5, 200.0, 0.0, false, 0 }, { 1.0, -100.0, 0.0, false, 0 } };
        flute.chords.push_back (chord (3000.0, { gliding }));
        cello.chords.push_back (chord (500.0,  { note (3600.0, 1500.0) }));
        roll.voices = { flute, cello };
        return roll;
    }

    RollSelection selectionOf (std::initializer_list<NoteRef> refs)
    {
        RollSelection s;
        for (const auto& r : refs) s.notes.insert (r);
        return s;
    }

    bool near (double a, double b)      { return std::abs (a - b) < 1.0e-6; }

    /** A pitch name reads back, by the reader of bach's text, as exactly that pitch. */
    bool standsFor (const juce::String& name, double cents)
    {
        const auto word = maket::readLlllWord (name);
        return word.kind == maket::Llll::Kind::pitch && near (word.value, cents);
    }

    const maket::Note& noteOf (const Roll& roll, int voice, int chordIndex, int noteIndex)
    {
        return roll.voices[(size_t) voice].chords[(size_t) chordIndex].notes[(size_t) noteIndex];
    }
}

void testKeyEditing (const juce::File& work)
{
    line ("## 18. The keys on notes (stage 4c.1)");
    line();
    line ("What bach.roll's arrows, its control key with a letter and its entries for the spelling of a pitch do to a roll; and the keys table after Joost's decisions of 1 Dec 2026.");
    line();
    line ("| Check | Passed |");
    line ("| --- | --- |");

    const Roll roll = testRoll();
    const auto layout = notation::layoutVoices (roll);

    // --- The keys table ---
    {
        Bindings fresh (work.getChildFile ("keys none 4c.json"));
        bool ok = fresh.load().wasOk() && fresh.allClashes().isEmpty()
                  && fresh.get ("roll.sound").toText() == "alt+V"
                  && fresh.mouseMatches ("mouse.roll.delete", maket::modCommand) && fresh.mouseMatches ("mouse.roll.sound", maket::modCommand)
                  && Bindings::find ("mouse.roll.addDelete") == nullptr
                  && fresh.get ("roll.later").toText() == "right" && fresh.get ("roll.earlierFast").toText() == "shift+left"
                  && fresh.get ("roll.longer").toText() == "alt+right" && fresh.get ("roll.trimShorterFast").toText() == "ctrl+alt+shift+left"
                  && fresh.get ("roll.up").toText() == "up" && fresh.get ("roll.octaveDown").toText() == "shift+down"
                  && fresh.get ("roll.octaveUpVoices").toText() == "ctrl+shift+up"
                  && fresh.get ("roll.pitchC").toText() == "ctrl+C" && fresh.get ("roll.pitchB").toText() == "ctrl+B"
                  && fresh.get ("roll.respell").toText() == "alt+E"
                  && fresh.get ("roll.snapToGrid").isEmpty() && fresh.get ("roll.retranscribe").isEmpty();
        checkRow (ok, juce::String::fromUTF8 ("The defaults after 1 Dec: the selection sounds on \xe2\x8c\xa5V (V stays free for the slots); \xe2\x8c\x98 and a click deletes on a notehead and lets the selection sound on empty paper; "
                      "the arrows, \xe2\x8c\x83""A to \xe2\x8c\x83G and the next spelling (\xe2\x8c\xa5""E) have their keys, and no two defaults clash"));

        // A gesture on a note and one on empty paper may share their added key; one made anywhere on the paper may share with neither.
        Bindings b (work.getChildFile ("keys 4c.json"));
        ok = Bindings::overlap (maket::BindingPlace::rollPaper, maket::BindingPlace::rollNote) && Bindings::overlap (maket::BindingPlace::rollEmpty, maket::BindingPlace::rollPaper)
             && ! Bindings::overlap (maket::BindingPlace::rollNote, maket::BindingPlace::rollEmpty)
             && b.set ("mouse.roll.sound", KeyChord::fromText ("shift")).failed()               // adding to the selection: anywhere on the paper
             && b.set ("mouse.roll.sound", KeyChord::fromText ("alt")).wasOk()                  // the copy's key, but that one is made on a note
             && b.set ("mouse.roll.delete", KeyChord::fromText ("alt")).failed()                // on a note as well: taken by the copy
             && b.set ("mouse.roll.delete", KeyChord::fromText ("alt+cmd")).failed()            // the zoom region's: anywhere
             && b.set ("roll.up", KeyChord::fromText ("cmd+up")).failed()                       // "select the element above"
             && b.set ("roll.respell", KeyChord::fromText ("E")).wasOk()
             && b.numChanged() == 2;
        // A keys file from before 4c.1 names the click that deleted and added by its old name: it is read as the click that deletes.
        b.getFile().replaceWithText ("{ \"maket-keys\": 1, \"changed\": { \"mouse.roll.addDelete\": \"ctrl+cmd\" } }");
        ok = ok && b.load().wasOk() && b.mouseMatches ("mouse.roll.delete", maket::modControl | maket::modCommand) && b.numChanged() == 1
                && b.mouseMatches ("mouse.roll.sound", maket::modCommand);
        checkRow (ok, "A mouse gesture made on a note and one made on empty paper may have the same added key; a gesture made anywhere on the paper clashes with both; "
                      "a keys file of before this stage is still read");
    }

    // --- How far an arrow moves ---
    {
        bool ok = near (edit::keyStepMs (1.0, false), 20.0) && near (edit::keyStepMs (1.0, true), 100.0)
                  && near (edit::keyStepMs (0.22, false), 91.0) && near (edit::keyStepMs (0.5, true), 200.0)
                  && near (edit::keyStepMs (4.0, false), 5.0) && near (edit::keyStepMs (40.0, false), 1.0) && near (edit::keyStepMs (100.0, false), 1.0);

        // Later and earlier by the same step: the roll as it was. Earlier at the start of the roll: nothing moves.
        Roll r = roll;
        auto s = selectionOf ({ { 0, 1, 0 }, { 0, 2, 0 } });
        edit::Move later, earlier;
        later.ms = 91.0;
        earlier.ms = -91.0;
        ok = ok && edit::move (r, s, later) && near (r.voices[0].chords[1].onset, 1091.0) && near (r.voices[0].chords[2].onset, 2091.0)
                && edit::move (r, s, earlier) && maket::writeBachRollText (r) == maket::writeBachRollText (roll);
        auto first = selectionOf ({ { 0, 0, 0 } });
        ok = ok && ! edit::move (r, first, earlier);
        // Longer and shorter; with "trim" the middle point of the glide keeps its time (450 ms after the start).
        auto glide = selectionOf ({ { 0, 3, 0 } });
        ok = ok && edit::changeDuration (r, glide, 100.0) && near (noteOf (r, 0, 3, 0).duration, 1000.0) && near (noteOf (r, 0, 3, 0).breakpoints[1].position, 0.5)
                && edit::changeDuration (r, glide, -100.0) && edit::trimEnd (r, glide, 100.0)
                && near (noteOf (r, 0, 3, 0).duration, 1000.0) && near (noteOf (r, 0, 3, 0).breakpoints[1].position, 0.45);
        checkRow (ok, "An arrow moves by bach's 20 ms at a zoom across of 100 %, by 91 ms at 22 %, five times that with the shift key, never less than 1 ms; "
                      "later and earlier by the same step give the roll back; the earliest chord stops at 0; a glide stretches with its note, or keeps its points in time (trim)");
    }

    // --- Steps of the pitch grid, and octaves ---
    {
        Roll r = roll;
        auto s = selectionOf ({ { 0, 0, 0 }, { 0, 1, 0 }, { 0, 2, 0 } });
        edit::Move up;
        up.cents = 25.0;
        up.pitchGrid = 25.0;
        up.mayChangeVoice = false;
        up.octavesKeepNames = true;
        // An eighth tone up, snapping: C to C an eighth high; the named D flat loses its name; the F at 6510 lands on the grid.
        bool ok = edit::move (r, s, up, &layout) && near (noteOf (r, 0, 0, 0).cents, 6025.0) && near (noteOf (r, 0, 1, 0).cents, 6125.0)
                  && noteOf (r, 0, 1, 0).pitchName.isEmpty() && near (noteOf (r, 0, 2, 0).cents, 6525.0);
        // Without the snap the F keeps its 10 cents.
        r = roll;
        up.pitchGrid = 0.0;
        ok = ok && edit::move (r, s, up, &layout) && near (noteOf (r, 0, 2, 0).cents, 6535.0);

        // An octave up and two down: the D flat stays a D flat, in its new octave.
        r = roll;
        edit::Move octave = up;
        octave.cents = 1200.0;
        octave.pitchGrid = 25.0;
        auto named = selectionOf ({ { 0, 1, 0 } });
        ok = ok && edit::move (r, named, octave, &layout) && near (noteOf (r, 0, 1, 0).cents, 7300.0) && noteOf (r, 0, 1, 0).pitchName == "Db6"
                && standsFor ("Db6", 7300.0);
        octave.cents = -2400.0;
        ok = ok && edit::move (r, named, octave, &layout) && near (noteOf (r, 0, 1, 0).cents, 4900.0) && noteOf (r, 0, 1, 0).pitchName == "Db4"
                && notation::spellAs (noteOf (r, 0, 1, 0).pitchName, 4900.0, 8) == notation::Spelling { -6, -4 };

        // Octaves down until the flute's C would be drawn in the cello's room: it stays in the flute, unless the
        // keys say that it may change voice; then it goes over, at the same height.
        int octaves = 0;
        double units = 0.0;
        for (octaves = 1; octaves <= 4; ++octaves)
        {
            units = notation::unitsOfCents (layout.voices[0], 6000.0 - 1200.0 * octaves);
            if (notation::voiceAtUnits (layout, units) == 1) break;
        }
        r = roll;
        auto middleC = selectionOf ({ { 0, 0, 0 } });
        octave.cents = -1200.0 * octaves;
        octave.mayChangeVoice = false;
        ok = ok && octaves <= 4 && edit::move (r, middleC, octave, &layout) && r.voices[1].numNotes() == 1 && near (noteOf (r, 0, 0, 0).cents, 6000.0 - 1200.0 * octaves);
        r = roll;
        middleC = selectionOf ({ { 0, 0, 0 } });
        octave.mayChangeVoice = true;
        ok = ok && edit::move (r, middleC, octave, &layout) && r.voices[1].numNotes() == 2 && r.voices[0].numNotes() == roll.voices[0].numNotes() - 1
                && near (r.voices[1].chords[0].onset, 0.0)
                && near (r.voices[1].chords[0].notes[0].cents, edit::snapCents (notation::centsAtUnits (layout.voices[1], units), 25.0));
        checkRow (ok, "Up and down go by a step of the pitch grid and land on it when the snap is on; a jump by octaves keeps the spelling a note has (D flat stays D flat), any other step spells it anew; "
                      "notes stay in their voice unless the keys allow the change (" + juce::String (octaves) + " octaves down bring the flute's middle C into the cello's room)");
    }

    // --- bach's control key with a letter ---
    {
        Roll r = roll;
        auto s = selectionOf ({ { 0, 0, 1 }, { 0, 1, 0 }, { 0, 3, 0 } });       // C sharp, the named D flat, the gliding G
        bool ok = edit::setPitchClass (r, s, 1)                                  // D: the D right above the first two, the D a fourth below the G
                  && near (noteOf (r, 0, 0, 1).cents, 6200.0) && near (noteOf (r, 0, 1, 0).cents, 6200.0) && noteOf (r, 0, 1, 0).pitchName.isEmpty()
                  && near (noteOf (r, 0, 3, 0).cents, 6200.0) && noteOf (r, 0, 3, 0).breakpoints.size() == 3 && near (noteOf (r, 0, 3, 0).breakpoints[1].cents, 200.0);
        // B from middle C is the B right below it; C from F sharp (as far from both Cs) is the C below, as bach has it.
        r = roll;
        auto c = selectionOf ({ { 0, 0, 0 } });
        ok = ok && edit::setPitchClass (r, c, 6) && near (noteOf (r, 0, 0, 0).cents, 5900.0);
        r.voices[0].chords[0].notes[0].cents = 6600.0;
        ok = ok && edit::setPitchClass (r, c, 0) && near (noteOf (r, 0, 0, 0).cents, 6000.0);
        // A from the G: up; a note that is that pitch already: nothing; a locked note: nothing; a letter that is none: nothing.
        r = roll;
        auto g = selectionOf ({ { 0, 3, 0 } });
        ok = ok && edit::setPitchClass (r, g, 5) && near (noteOf (r, 0, 3, 0).cents, 6900.0) && ! edit::setPitchClass (r, g, 5) && ! edit::setPitchClass (r, g, 7);
        r.voices[0].chords[3].notes[0].flags = maket::flagLocked;
        ok = ok && ! edit::setPitchClass (r, g, 0);
        checkRow (ok, juce::String::fromUTF8 ("\xe2\x8c\x83""A to \xe2\x8c\x83G: every selected note becomes the natural note of that letter nearest to where it is (the lower one when two are as near); "
                      "a glide keeps its shape; what is locked stays"));
    }

    // --- The spellings of a pitch, and the names they are kept as ---
    {
        using notation::Spelling;
        using List = std::vector<Spelling>;
        bool ok = notation::spellings (6100.0) == List { { 0, 4 }, { 1, -4 }, { -1, 8 } }    // C sharp, D flat, B double sharp
                  && notation::spellings (6300.0) == List { { 2, -4 }, { 1, 4 }, { 3, -8 } } // E flat, D sharp, F double flat
                  && notation::spellings (6200.0) == List { { 1, 0 }, { 0, 8 }, { 2, -8 } }  // D, C double sharp, E double flat
                  && notation::spellings (6000.0) == List { { 0, 0 }, { -1, 4 }, { 1, -8 } } // C, B sharp, D double flat
                  && notation::spellings (6400.0) == List { { 2, 0 }, { 3, -4 }, { 1, 8 } }  // E, F flat, D double sharp
                  && notation::spellings (6425.0) == List { { 2, 1 }, { 3, -3 } }            // E an eighth high, F three eighths low (D would need nine eighths)
                  && notation::spellings (7150.0) == List { { 6, 2 }, { 7, -2 } }            // B a quarter high, C a quarter low
                  && notation::spellings (6075.0) == List { { 0, 3 }, { 1, -5 }, { -1, 7 } } // C three eighths high, D five eighths low, B seven eighths high
                  && notation::spellings (5975.0) == List { { 0, -1 }, { -1, 3 } }           // C an eighth low, B three eighths high
                  && notation::spellings (6050.0, 2) == List { { 0, 4 }, { 1, -4 }, { -1, 8 } }     // a quarter tone shown on semitones
                  && notation::accidentalOf (8) == notation::Accidental::doubleSharp && notation::accidentalOf (-6) == notation::Accidental::sesquiFlat
                  && notation::accidentalOf (5) == notation::Accidental::sharpUp && notation::accidentalOf (9) == notation::Accidental::none
                  && notation::shortName ({ -1, 8 }) == "B##4" && notation::shortName ({ 2, -8 }) == "Ebb5" && notation::shortName ({ 1, -5 }) == "D5 -5/8"
                  && notation::shortName ({ 0, 6 }) == "C5 +3/4";

        ok = ok && notation::pitchNameFor ({ 1, -4 }, 6100.0) == "Db5" && notation::pitchNameFor ({ 1, 4 }, 6300.0) == "D#5"
                && notation::pitchNameFor ({ 3, -3 }, 6425.0) == "Fdv5" && notation::pitchNameFor ({ 7, -2 }, 7150.0) == "Cd6"
                && notation::pitchNameFor ({ -1, 3 }, 5975.0) == "Bq^4" && notation::pitchNameFor ({ 0, 0 }, 6000.0) == "C5"
                && notation::pitchNameFor ({ 1, -4 }, 6050.0) == "Dbd5"                       // exactly the quarter tone, drawn as D flat on semitones
                && notation::pitchNameFor ({ 3, 0 }, 6510.0).isEmpty();                       // off the eighth tones: no name
        // Every name reads back as its pitch, and is drawn as the spelling it was made for.
        const struct { Spelling drawn; double cents; int division; } cases[] =
        {
            { { 1, -4 }, 6100.0, 8 }, { { 1, 4 }, 6300.0, 8 }, { { 3, -3 }, 6425.0, 8 }, { { 7, -2 }, 7150.0, 8 }, { { -1, 3 }, 5975.0, 8 },
            { { 1, -4 }, 6050.0, 2 }, { { 8, -4 }, 7300.0, 4 }, { { -13, -2 }, 3750.0, 4 }, { { -1, 4 }, 6000.0, 8 },
            { { -1, 8 }, 6100.0, 8 }, { { 2, -8 }, 6200.0, 8 }, { { 1, -5 }, 6075.0, 8 }, { { -1, 7 }, 6075.0, 8 }, { { 0, 6 }, 6150.0, 8 }
        };
        for (const auto& each : cases)
        {
            const auto name = notation::pitchNameFor (each.drawn, each.cents);
            ok = ok && name.isNotEmpty() && standsFor (name, each.cents) && notation::spellAs (name, each.cents, each.division) == each.drawn;
        }
        checkRow (ok, "A pitch has bach's three spellings, the automatic one and the natural notes next to it, the smaller sign first: C sharp, D flat, B double sharp; D, C double sharp, E double flat; "
                      "E an eighth tone high or F three eighths low (no sign reaches further than a whole tone); "
                      "each is kept as a pitch name of bach's (Db5, Fdv5, Bq^4) that reads back as exactly that pitch and is drawn as that spelling");
    }

    // --- The next spelling, one spelling, the automatic one, the grid ---
    {
        Roll r = roll;
        auto s = selectionOf ({ { 0, 0, 0 }, { 0, 0, 1 }, { 0, 0, 2 }, { 0, 1, 0 }, { 0, 2, 0 } });    // C, C sharp, E flat, the named D flat, the F off the grid
        // Next: C becomes B sharp, C sharp D flat, E flat D sharp; the D flat, second of its three, becomes B double sharp; the F off the grid has no other.
        bool ok = edit::respellNext (r, s, 8)
                  && noteOf (r, 0, 0, 0).pitchName == "B#4" && noteOf (r, 0, 0, 1).pitchName == "Db5" && noteOf (r, 0, 0, 2).pitchName == "D#5"
                  && noteOf (r, 0, 1, 0).pitchName == "B##4" && noteOf (r, 0, 2, 0).pitchName.isEmpty();
        // No pitch changed.
        for (int c = 0; c < 3 && ok; ++c)
            for (size_t n = 0; n < roll.voices[0].chords[(size_t) c].notes.size(); ++n)
                ok = ok && near (noteOf (r, 0, c, (int) n).cents, noteOf (roll, 0, c, (int) n).cents);
        // Twice more: round the three, back where it began. A selection of notes with one spelling only: nothing.
        ok = ok && edit::respellNext (r, s, 8) && noteOf (r, 0, 0, 1).pitchName == "B##4" && noteOf (r, 0, 1, 0).pitchName.isEmpty()
                && edit::respellNext (r, s, 8) && maket::writeBachRollText (r) == maket::writeBachRollText (roll);
        auto plain = selectionOf ({ { 0, 2, 0 } });
        ok = ok && ! edit::respellNext (r, plain, 8);

        // One note to one spelling (the menu); the one it has already, one that is not its own, a locked note: nothing.
        const NoteRef cSharp { 0, 0, 1 };
        ok = ok && edit::respell (r, cSharp, { 1, -4 }, 8) && noteOf (r, 0, 0, 1).pitchName == "Db5" && ! edit::respell (r, cSharp, { 1, -4 }, 8)
                && ! edit::respell (r, cSharp, { 2, 0 }, 8)
                && edit::respell (r, cSharp, { 0, 4 }, 8) && noteOf (r, 0, 0, 1).pitchName.isEmpty();
        r.voices[0].chords[0].notes[1].flags = maket::flagLocked;
        ok = ok && ! edit::respell (r, cSharp, { 1, -4 }, 8);

        // "Retranscribe Pitches": the names go; a second time there is nothing to do.
        r = roll;
        ok = ok && edit::retranscribe (r, s) && noteOf (r, 0, 1, 0).pitchName.isEmpty() && near (noteOf (r, 0, 1, 0).cents, 6100.0) && ! edit::retranscribe (r, s);

        // "Snap Pitch To Grid": the F at 6510 to 6500; what lies on the grid stays. A named note keeps its letter:
        // a D five eighths low (6075), snapped to semitones, is a D flat.
        r = roll;
        r.voices[0].chords[1].notes[0] = note (6075.0, 500.0, "Dbv5");
        ok = ok && standsFor ("Dbv5", 6075.0)
                && edit::snapPitches (r, s, 100.0) && near (noteOf (r, 0, 2, 0).cents, 6500.0) && near (noteOf (r, 0, 0, 1).cents, 6100.0)
                && near (noteOf (r, 0, 1, 0).cents, 6100.0) && noteOf (r, 0, 1, 0).pitchName == "Db5"
                && ! edit::snapPitches (r, s, 100.0) && ! edit::snapPitches (r, s, 0.0);

        // Through the file: the spellings are written as names and read back.
        r = roll;
        edit::respellNext (r, s, 8);
        Roll back;
        juce::StringArray remarks;
        const auto file = work.getChildFile ("key edits.txt");
        ok = ok && maket::writeBachRollFile (file, r).wasOk() && maket::readBachRollFile (file, back, remarks).wasOk()
                && noteOf (back, 0, 0, 1).pitchName == "Db5" && near (noteOf (back, 0, 0, 1).cents, 6100.0) && noteOf (back, 0, 0, 2).pitchName == "D#5"
                && maket::writeBachRollText (back) == maket::writeBachRollText (r) && file.loadFileAsString().contains ("Db5");
        checkRow (ok, "The next spelling goes round (C sharp, D flat, B double sharp, C sharp) without changing a pitch; the menu gives one note one spelling; \"Retranscribe Pitches\" brings the automatic spelling back; "
                      "\"Snap Pitch To Grid\" moves notes onto the grid and keeps a named note's letter; a spelling is written to the file as a name and read back");
    }

    // --- A run of one key is one step for undo ---
    {
        const auto a = std::make_shared<const Roll> (roll);
        Roll changed = roll;
        changed.voices[0].chords[0].onset = 20.0;
        const auto b = std::make_shared<const Roll> (changed);
        changed.voices[0].chords[0].onset = 40.0;
        const auto c = std::make_shared<const Roll> (changed);
        const auto s = selectionOf ({ { 0, 0, 0 } });

        maket::RollHistory history;
        bool ok = ! history.extendLast (b, s);                      // nothing to go on from
        history.record ({ a, b, s, s, "Move in time" });
        ok = ok && history.extendLast (c, s) && history.numUndos() == 1;
        const auto* back = history.undo();
        ok = ok && back != nullptr && back->before == a && back->after == c && ! history.canUndo()
                && ! history.extendLast (b, s);                     // after an undo: a new step is due, not a longer one
        const auto* forth = history.redo();
        ok = ok && forth != nullptr && forth->after == c && ! history.canRedo();
        checkRow (ok, "A key held down, or pressed again at once, goes on with the step of the first press: one undo takes the whole run back and one redo does it again");
    }

    line();
}
