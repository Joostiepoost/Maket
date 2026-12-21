// EditTests.cpp — stage 4a: the keys and mouse table, and the first editing
// of a roll: selecting, marking (locked, muted, solo), typed values, going
// from element to element, and the way back.
//
// The roll used here is made by the test program, so that every place and
// every value is known. One of Joost's rolls serves for the check through
// the file.

#include <JuceHeader.h>
#include <cmath>

#include "TestReport.h"
#include "../Source/Model/Bindings.h"
#include "../Source/Model/RollEdit.h"
#include "../Source/Formats/BachRoll.h"

using namespace testreport;
using maket::Bindings;
using maket::KeyChord;
using maket::NoteRef;
using maket::Roll;
using maket::RollSelection;
namespace edit = maket::edit;

namespace
{
    maket::Note note (double cents, double duration, int velocity = 100)
    {
        maket::Note n;
        n.cents = cents;
        n.duration = duration;
        n.velocity = velocity;
        return n;
    }

    maket::Chord chord (double onset, std::initializer_list<maket::Note> notes)
    {
        maket::Chord c;
        c.onset = onset;
        c.notes = notes;
        return c;
    }

    /** Two voices. Flute: C E G at 0, D at 1000, F with a glide at 2000, A and C at 3000. Cello: C at 500, F and C at 2500. */
    Roll testRoll()
    {
        Roll roll;
        maket::Voice flute, cello;
        flute.name = "Flute";
        cello.name = "Cello";
        flute.chords.push_back (chord (0.0,    { note (6000.0, 800.0), note (6400.0, 800.0, 60), note (6700.0, 800.0, 30) }));
        flute.chords.push_back (chord (1000.0, { note (6200.0, 500.0) }));
        auto gliding = note (6500.0, 900.0);
        gliding.breakpoints = { { 0.0, 0.0, 0.0, false, 0 }, { 0.5, 200.0, 0.0, false, 0 }, { 1.0, -100.0, 0.0, false, 0 } };
        flute.chords.push_back (chord (2000.0, { gliding }));
        flute.chords.push_back (chord (3000.0, { note (6900.0, 400.0), note (7200.0, 400.0) }));
        cello.chords.push_back (chord (500.0,  { note (3600.0, 1500.0) }));
        cello.chords.push_back (chord (2500.0, { note (4100.0, 700.0), note (4800.0, 700.0) }));
        roll.voices = { flute, cello };
        return roll;
    }

    juce::String text (const Roll& roll)    { return maket::writeBachRollText (roll); }

    RollSelection selectionOf (std::initializer_list<NoteRef> refs)
    {
        RollSelection s;
        for (const auto& r : refs) s.notes.insert (r);
        return s;
    }
}

void testEditing (const juce::File& work, const juce::File& temp)
{
    line ("## 16. Editing a roll: keys and mouse, selecting, changes and the way back (stage 4a)");
    line();
    line ("The table of keys and mouse gestures that the menus, the roll and the preferences page all read; and what the editor does to a roll, "
          "apart from the window: selecting, marking as bach does, typed values, going from element to element, undo.");
    line();
    line ("| Check | Passed |");
    line ("| --- | --- |");

    // --- The keys and mouse table ---
    {
        bool ok = true;
        std::set<juce::String> ids;
        for (const auto& b : Bindings::all())
        {
            const auto chord = KeyChord::fromText (b.defaultValue);
            ok = ok && ids.insert (b.id).second                                             // no name twice
                    && chord.toText() == juce::String (b.defaultValue)                      // the text of a default reads back as itself
                    && Bindings::usable (b, chord).wasOk()                                  // every default is a chord that may be used
                    && juce::String (b.label).isNotEmpty() && juce::String::fromUTF8 (b.help).isNotEmpty();
        }
        Bindings fresh (work.getChildFile ("keys none.json"));
        ok = ok && fresh.load().wasOk() && fresh.allClashes().isEmpty() && fresh.numChanged() == 0;
        if (! fresh.allClashes().isEmpty()) std::cout << "  clashes: " << fresh.allClashes().joinIntoString (" | ") << std::endl;

        ok = ok && KeyChord::fromText ("shift+cmd+Z").toDisplay() == juce::String::fromUTF8 ("\xe2\x87\xa7\xe2\x8c\x98Z")
                && KeyChord::fromText ("alt+shift+space").toDisplay() == juce::String::fromUTF8 ("\xe2\x8c\xa5\xe2\x87\xa7Space")
                && KeyChord::fromText ("cmd+left").toDisplay() == juce::String::fromUTF8 ("\xe2\x8c\x98\xe2\x86\x90")
                && KeyChord::fromText ("ctrl+alt+shift+cmd").toDisplay() == juce::String::fromUTF8 ("\xe2\x8c\x83\xe2\x8c\xa5\xe2\x87\xa7\xe2\x8c\x98")
                && KeyChord::fromText ("cmd+=").key == "=" && KeyChord::fromText ("cmd++").key == "+" && KeyChord::fromText ("cmd+z").key == "Z"
                && KeyChord::fromText ("").isEmpty();
        checkRow (ok, "Every key and mouse gesture is declared once, with a name of its own, a label and a line of help (" + juce::String ((int) Bindings::all().size())
                      + " in all); no two defaults clash; a chord's text reads back as itself and is shown with the Mac's signs in the Mac's order");

        // The decisions of 30 Nov 2026.
        ok = fresh.get ("file.import").toText() == "shift+cmd+I" && fresh.get ("roll.inspect").toText() == "cmd+I"
             && fresh.get ("transport.playPs").toText() == "shift+space" && fresh.get ("transport.playSelection").toText() == "alt+shift+space"
             && fresh.get ("transport.loop").isEmpty() && fresh.get ("roll.lock").toText() == "cmd+L"
             && fresh.get ("roll.mute").toText() == "cmd+U" && fresh.get ("roll.solo").toText() == "cmd+J" && fresh.get ("roll.sound").toText() == "alt+V"
             && fresh.mouseMatches ("mouse.roll.add", maket::modShift) && fresh.mouseMatches ("mouse.roll.zoomIn", maket::modOption | maket::modCommand)
             && fresh.mouseMatches ("mouse.ruler.loop", maket::modOption) && ! fresh.mouseMatches ("mouse.ruler.loop", maket::modOption | maket::modShift);
        checkRow (ok, juce::String::fromUTF8 ("The defaults are what was settled on 30 Nov: Import on \xe2\x87\xa7\xe2\x8c\x98I and the inspector on \xe2\x8c\x98I; \xe2\x87\xa7Space stays Play ps and the selection plays on \xe2\x8c\xa5\xe2\x87\xa7Space; "
                      "no key for the loop (since 7 Dec); \xe2\x8c\x98L, \xe2\x8c\x98U, \xe2\x8c\x98J as in bach (the selection sounds on \xe2\x8c\xa5V since 1 Dec); the loop is marked in a ruler with \xe2\x8c\xa5"));

        // Changing: what cannot be used, what clashes, what does not.
        Bindings b (work.getChildFile ("keys.json"));
        ok = b.set ("roll.lock", KeyChord::fromText ("L")).failed()                             // the key of the lyrics' slot
             && b.set ("roll.lock", KeyChord::fromText ("cmd+Q")).failed()                      // macOS
             && b.set ("roll.lock", KeyChord::fromText ("cmd")).failed()                        // no key
             && b.set ("mouse.roll.add", KeyChord()).failed()                                   // a mouse gesture needs an added key
             && b.set ("mouse.roll.add", KeyChord::fromText ("alt+cmd")).failed()               // the zoom region's
             && b.set ("mouse.roll.add", KeyChord::fromText ("shift+A")).failed()               // a key in a mouse gesture
             && b.set ("no.such", KeyChord::fromText ("cmd+Y")).failed()
             && b.numChanged() == 0
             && b.set ("roll.lock", KeyChord::fromText ("cmd+D")).wasOk()                       // the build surface's duplicate: another place
             && b.set ("mouse.roll.add", KeyChord::fromText ("ctrl")).failed()                 // the velocity drag's (stage 4b)
             && b.set ("mouse.roll.add", KeyChord::fromText ("ctrl+cmd")).wasOk()
             && b.set ("mouse.drag.fine", KeyChord::fromText ("cmd")).wasOk()                   // held during a drag: no clash with the click that deletes a note
             && b.set ("mouse.drag.fine", KeyChord::fromText ("shift")).failed()                // but with the other keys of a drag
             && b.set ("mouse.wheel.zoom", KeyChord::fromText ("shift")).wasOk()                // the wheel is not a drag: no clash with a drag's key
             && b.set ("roll.sound", KeyChord()).wasOk()                                        // a command may be left without a key
             && b.set ("view.fit", KeyChord::fromText ("cmd+L")).wasOk()                        // free now that lock moved
             && b.set ("edit.undo", KeyChord::fromText ("cmd+D")).failed()                      // everywhere against the roll and the surface
             && b.set ("inspector.next", KeyChord::fromText ("return")).failed()                // within the inspector
             && b.set ("inspector.next", KeyChord::fromText ("space")).wasOk()                  // the window's Space does not count there
             && b.numChanged() == 7 && b.allClashes().isEmpty() && ! b.isDefault ("roll.lock") && b.isDefault ("roll.mute");
        checkRow (ok, "A key is refused when macOS keeps it, when it is no key, or when another command that can be meant at the same moment has it; "
                      "the same key may serve in the roll and on the build surface, or in the inspector and in the window; a mouse gesture takes added keys only and at least one");

        // The file holds what was changed and nothing else; it reads back the same; a bad entry is left out and named.
        Bindings again (b.getFile());
        ok = b.save().wasOk() && again.load().wasOk() && again.numChanged() == 7;
        for (const auto& info : Bindings::all()) ok = ok && again.get (info.id) == b.get (info.id);
        const auto written = b.getFile().loadFileAsString();
        ok = ok && written.contains ("\"roll.lock\": \"cmd+D\"") && written.contains ("\"roll.sound\": \"\"") && ! written.contains ("roll.mute");

        b.getFile().replaceWithText ("{ \"maket-keys\": 1, \"changed\": { \"roll.mute\": \"cmd+K\", \"roll.solo\": \"cmd+K\", \"gone.command\": \"cmd+G\" } }");
        const auto loaded = again.load();
        ok = ok && loaded.failed() && loaded.getErrorMessage().contains ("roll.solo") && loaded.getErrorMessage().contains ("gone.command")
                && again.get ("roll.mute").toText() == "cmd+K" && again.get ("roll.solo").toText() == "cmd+J" && again.numChanged() == 1;
        again.reset ("roll.mute");
        b.resetAll();
        ok = ok && again.numChanged() == 0 && b.numChanged() == 0 && b.get ("roll.lock").toText() == "cmd+L";
        b.getFile().replaceWithText ("not json at all");
        ok = ok && again.load().failed() && again.numChanged() == 0;
        checkRow (ok, "The keys file holds only what differs from the defaults and reads back the same; an entry that clashes or names no command is left at its default and named; "
                      "one command, or all, can go back to the defaults");
    }

    // --- Selecting ---
    const Roll roll = testRoll();
    {
        auto s = selectionOf ({ { 0, 0, 0 }, { 0, 0, 2 } });
        bool ok = ! edit::wholeChord (roll, s, 0, 0);
        edit::toggle (s, { 0, 0, 1 });
        ok = ok && edit::wholeChord (roll, s, 0, 0) && s.notes.size() == 3;
        edit::toggle (s, { 0, 0, 1 });
        ok = ok && ! edit::wholeChord (roll, s, 0, 0) && s.notes.size() == 2;
        edit::addChord (roll, s, 1, 1);
        const auto sum = edit::summary (roll, s);
        ok = ok && sum.notes == 4 && sum.chords == 2 && sum.wholeChords == 1 && sum.voices == 2
                && juce::exactlyEqual (sum.firstOnset, 0.0) && juce::exactlyEqual (sum.lastEnd, 3200.0);

        const auto all = edit::everything (roll);
        const auto before = edit::until (roll, 2000.0), after = edit::from (roll, 2000.0);
        ok = ok && (int) all.notes.size() == roll.numNotes() && before.notes.size() == 5 && after.notes.size() == 5
                && before.has ({ 1, 0, 0 }) && ! before.has ({ 0, 2, 0 }) && after.has ({ 0, 2, 0 }) && after.has ({ 1, 1, 1 });

        s.notes.insert ({ 0, 9, 0 });
        s.notes.insert ({ 5, 0, 0 });
        edit::fit (roll, s);
        ok = ok && s.notes.size() == 4;
        checkRow (ok, "A chord whose notes are all selected counts as the selected chord; a click with \"add\" puts a note in or takes it out; "
                      "\"select everything\", \"till here\" and \"from here\" take the chords by their onsets; what a roll does not have falls out of a selection");
    }

    // --- Locked, muted, solo: as bach ---
    {
        Roll r = roll;
        // One note of a chord of three: the note's own flag.
        bool ok = edit::toggleFlag (r, selectionOf ({ { 0, 0, 1 } }), maket::flagLocked)
                  && r.voices[0].chords[0].notes[1].flags == maket::flagLocked && r.voices[0].chords[0].flags == 0;
        // The whole chord: the chord's flag, its notes untouched. A chord of one note is always the chord.
        ok = ok && edit::toggleFlag (r, selectionOf ({ { 0, 0, 0 }, { 0, 0, 1 }, { 0, 0, 2 }, { 0, 1, 0 } }), maket::flagMuted)
                && r.voices[0].chords[0].flags == maket::flagMuted && r.voices[0].chords[0].notes[0].flags == 0
                && r.voices[0].chords[0].notes[1].flags == maket::flagLocked
                && r.voices[0].chords[1].flags == maket::flagMuted && r.voices[0].chords[1].notes[0].flags == 0;
        // A voice as such: the voice's flag.
        RollSelection voice;
        voice.voice = 1;
        ok = ok && edit::toggleFlag (r, voice, maket::flagSolo) && r.voices[1].flags == maket::flagSolo && r.voices[1].chords[0].flags == 0;

        // Each item goes to its other state: one muted chord and one that is not change places.
        const auto two = selectionOf ({ { 0, 1, 0 }, { 0, 2, 0 } });
        ok = ok && edit::flagState (r, two, maket::flagMuted) == 2
                && edit::toggleFlag (r, two, maket::flagMuted) && r.voices[0].chords[1].flags == 0 && r.voices[0].chords[2].flags == maket::flagMuted
                && edit::setFlag (r, two, maket::flagMuted, true) && edit::flagState (r, two, maket::flagMuted) == 1
                && ! edit::setFlag (r, two, maket::flagMuted, true)
                && edit::setFlag (r, two, maket::flagMuted, false) && edit::flagState (r, two, maket::flagMuted) == 0;

        // "No Mutes" and "No Solos": off on every level; the lock stays.
        ok = ok && edit::clearFlag (r, maket::flagMuted) && edit::clearFlag (r, maket::flagSolo) && ! edit::clearFlag (r, maket::flagSolo)
                && r.numMutedNotes() == 0 && r.voices[1].flags == 0 && r.voices[0].chords[0].notes[1].flags == maket::flagLocked;

        // The marks arrive in the file where bach puts them, and twice the same key gives the first roll back.
        Roll twice = roll;
        const auto chordOfThree = selectionOf ({ { 0, 0, 0 }, { 0, 0, 1 }, { 0, 0, 2 } });
        edit::toggleFlag (twice, chordOfThree, maket::flagLocked);
        Roll back;
        juce::StringArray remarks;
        const auto file = work.getChildFile ("locked.txt");
        ok = ok && maket::writeBachRollFile (file, twice).wasOk() && maket::readBachRollFile (file, back, remarks).wasOk()
                && back.voices[0].chords[0].flags == maket::flagLocked && text (back) == text (twice) && text (twice) != text (roll);
        edit::toggleFlag (twice, chordOfThree, maket::flagLocked);
        ok = ok && text (twice) == text (roll);
        checkRow (ok, "Lock, mute and solo as in bach: one note of a chord gets the mark itself, a chord whose notes are all selected gets it as a chord, a selected voice as a voice; "
                      "every selected item goes to its other state; \"No Mutes\" and \"No Solos\" clear the whole roll; the marks are written where bach writes them and read back");
    }

    // --- Typed values ---
    {
        Roll r = roll;
        auto s = selectionOf ({ { 0, 0, 0 }, { 0, 0, 1 }, { 0, 0, 2 }, { 1, 0, 0 } });
        // The chord at 0 goes to 2500: it becomes the third chord of its voice and the selection follows it.
        bool ok = edit::setOnset (r, s, 0, 0, 2500.0)
                  && juce::exactlyEqual (r.voices[0].chords[0].onset, 1000.0) && juce::exactlyEqual (r.voices[0].chords[1].onset, 2000.0)
                  && juce::exactlyEqual (r.voices[0].chords[2].onset, 2500.0) && r.voices[0].chords[2].notes.size() == 3
                  && s == selectionOf ({ { 0, 2, 0 }, { 0, 2, 1 }, { 0, 2, 2 }, { 1, 0, 0 } })
                  && ! edit::setOnset (r, s, 0, 2, 2500.0)                                      // no change
                  && edit::setOnset (r, s, 0, 2, -40.0) && juce::exactlyEqual (r.voices[0].chords[0].onset, 0.0) && text (r) == text (roll)
                  && s.has ({ 0, 0, 2 });

        // Duration and velocity of everything selected; a glide keeps its points.
        r = roll;
        const auto some = selectionOf ({ { 0, 2, 0 }, { 0, 3, 1 } });
        ok = ok && edit::setDuration (r, some, 1234.5) && juce::exactlyEqual (r.voices[0].chords[2].notes[0].duration, 1234.5)
                && juce::exactlyEqual (r.voices[0].chords[3].notes[1].duration, 1234.5) && juce::exactlyEqual (r.voices[0].chords[3].notes[0].duration, 400.0)
                && r.voices[0].chords[2].notes[0].breakpoints.size() == 3 && juce::exactlyEqual (r.voices[0].chords[2].notes[0].breakpoints[1].position, 0.5)
                && edit::setDuration (r, some, -5.0) && juce::exactlyEqual (r.voices[0].chords[2].notes[0].duration, 1.0)
                && edit::setVelocity (r, some, 300) && r.voices[0].chords[2].notes[0].velocity == 127
                && edit::setVelocity (r, some, 0) && r.voices[0].chords[3].notes[1].velocity == 1 && ! edit::setVelocity (r, some, 1);

        // A pitch: cents, or a note name as bach writes it; the name is kept while it stands for the pitch.
        double cents = 0.0;
        juce::String name;
        ok = ok && edit::readPitch ("6050", cents, name) && juce::exactlyEqual (cents, 6050.0) && name.isEmpty()
                && edit::readPitch (" C#5 ", cents, name) && juce::exactlyEqual (cents, 6100.0) && name == "C#5"
                && edit::readPitch ("Eb4", cents, name) && juce::exactlyEqual (cents, 5100.0)
                && ! edit::readPitch ("hello", cents, name) && ! edit::readPitch ("", cents, name) && ! edit::readPitch ("+", cents, name)
                && edit::setPitch (r, { 1, 0, 0 }, 6100.0, "C#5") && edit::pitchText (r.voices[1].chords[0].notes[0]) == "C#5"
                && text (r).contains ("C#5")
                && edit::setPitch (r, { 1, 0, 0 }, 6150.0, "") && edit::pitchText (r.voices[1].chords[0].notes[0]) == "6150"
                && ! edit::setPitch (r, { 1, 0, 0 }, 6150.0, "") && ! edit::setPitch (r, { 1, 7, 0 }, 6000.0, "")
                && edit::numberText (1500.0) == "1500" && edit::numberText (1500.5) == "1500.5" && edit::numberText (0.125) == "0.125";
        checkRow (ok, "A typed onset moves the chord, keeps the voice's chords in the order of their onsets and takes the selection along; a typed duration or velocity goes to every selected note "
                      "(a glide keeps its points, the values stay within bach's limits); a pitch is read as cents or as a note name, and the name is written to the file");
    }

    // --- From element to element ---
    {
        auto at = [&roll] (RollSelection s, std::initializer_list<edit::Step> steps)
        {
            for (auto step : steps) edit::step (roll, s, step);
            return s;
        };
        using S = edit::Step;
        const auto chord0 = selectionOf ({ { 0, 0, 0 }, { 0, 0, 1 }, { 0, 0, 2 } });
        RollSelection fluteVoice, celloVoice;
        fluteVoice.voice = 0;
        celloVoice.voice = 1;

        bool ok = at (chord0, { S::right }) == selectionOf ({ { 0, 1, 0 } })
                  && at (chord0, { S::right, S::right, S::right }) == selectionOf ({ { 0, 3, 0 }, { 0, 3, 1 } })
                  && at (chord0, { S::right, S::right, S::right, S::right }) == selectionOf ({ { 0, 3, 0 }, { 0, 3, 1 } })       // the last: it stays
                  && at (chord0, { S::right, S::left }) == chord0 && at (chord0, { S::left }) == chord0
                  // Into the chord: its lowest note; up through its notes; from the highest note to ... nothing above the first voice.
                  && at (chord0, { S::son }) == selectionOf ({ { 0, 0, 0 } })
                  && at (chord0, { S::son, S::up }) == selectionOf ({ { 0, 0, 1 } })
                  && at (chord0, { S::son, S::up, S::up }) == selectionOf ({ { 0, 0, 2 } })
                  && at (chord0, { S::son, S::up, S::up, S::up }) == selectionOf ({ { 0, 0, 2 } })
                  && at (chord0, { S::son, S::up, S::down }) == selectionOf ({ { 0, 0, 0 } })
                  // From the lowest note down: the chord nearest in time in the voice below.
                  && at (chord0, { S::son, S::down }) == selectionOf ({ { 1, 0, 0 } })
                  && at (chord0, { S::down }) == selectionOf ({ { 1, 0, 0 } })
                  && at (selectionOf ({ { 0, 3, 0 }, { 0, 3, 1 } }), { S::down }) == selectionOf ({ { 1, 1, 0 }, { 1, 1, 1 } })
                  && at (selectionOf ({ { 1, 1, 0 }, { 1, 1, 1 } }), { S::up }) == selectionOf ({ { 0, 2, 0 } })                // 2000 and 3000 are equally near to 2500: the earlier
                  // From a note sideways: the nearest in pitch of the neighbouring chord.
                  && at (selectionOf ({ { 1, 1, 1 } }), { S::left }) == selectionOf ({ { 1, 0, 0 } })
                  && at (selectionOf ({ { 0, 2, 0 } }), { S::right }) == selectionOf ({ { 0, 3, 0 }, { 0, 3, 1 } })              // a chord of one note is the chord
                  && at (selectionOf ({ { 0, 0, 2 } }), { S::right, S::right, S::right }) == selectionOf ({ { 0, 3, 0 }, { 0, 3, 1 } })
                  // Out: note, chord, voice; a voice has no father. In again: the voice's first chord.
                  && at (selectionOf ({ { 0, 0, 1 } }), { S::father }) == chord0
                  && at (selectionOf ({ { 0, 0, 1 } }), { S::father, S::father }) == fluteVoice
                  && at (fluteVoice, { S::father }) == fluteVoice && at (fluteVoice, { S::down }) == celloVoice && at (celloVoice, { S::down }) == celloVoice
                  && at (celloVoice, { S::up, S::son }) == chord0
                  // With several selected: right from the last, left from the first.
                  && at (selectionOf ({ { 0, 1, 0 }, { 0, 2, 0 } }), { S::right }) == selectionOf ({ { 0, 3, 0 }, { 0, 3, 1 } })
                  && at (selectionOf ({ { 0, 1, 0 }, { 0, 2, 0 } }), { S::left }) == chord0;
        RollSelection none;
        ok = ok && ! edit::step (roll, none, S::right) && none.isEmpty();
        checkRow (ok, "From element to element: right and left to the chord after and before; up and down through the notes of a chord and on to the chord nearest in time of the next voice; "
                      "into a chord's lowest note and out to the chord and to the voice; at an edge the selection stays");
    }

    // --- Only the selection, for playing ---
    {
        const auto s = selectionOf ({ { 0, 0, 1 }, { 0, 3, 0 }, { 0, 3, 1 }, { 1, 1, 0 } });
        const auto inTime = edit::onlySelected (roll, s, false), atOnce = edit::onlySelected (roll, s, true);
        bool ok = inTime.voices.size() == 2 && inTime.numNotes() == 4 && inTime.voices[0].chords.size() == 2 && inTime.voices[0].name == "Flute"
                  && juce::exactlyEqual (inTime.voices[0].chords[0].onset, 0.0) && juce::exactlyEqual (inTime.voices[0].chords[1].onset, 3000.0)
                  && juce::exactlyEqual (inTime.voices[0].chords[0].notes[0].cents, 6400.0) && juce::exactlyEqual (inTime.voices[1].chords[0].onset, 2500.0)
                  && atOnce.numNotes() == 4 && juce::exactlyEqual (atOnce.voices[0].chords[1].onset, 0.0) && juce::exactlyEqual (atOnce.voices[1].chords[0].onset, 0.0)
                  && juce::exactlyEqual (atOnce.length(), 800.0);
        RollSelection voice;
        voice.voice = 1;
        ok = ok && edit::onlySelected (roll, voice, false).numNotes() == 3 && edit::onlySelected (roll, RollSelection(), false).numNotes() == 0;
        checkRow (ok, "For \"play the selection\" the roll is cut down to the selected notes at their own times, every voice keeping its place and name; for bach's off-line play (V) they all begin at once");
    }

    // --- The way back and forth ---
    {
        maket::RollHistory history;
        auto current = std::make_shared<const Roll> (roll);
        RollSelection selection = selectionOf ({ { 0, 1, 0 } });
        std::vector<juce::String> texts { text (*current) };

        auto change = [&] (const juce::String& what, const std::function<void (Roll&, RollSelection&)>& how)
        {
            Roll next = *current;
            auto chosen = selection;
            how (next, chosen);
            auto after = std::make_shared<const Roll> (std::move (next));
            history.record ({ current, after, selection, chosen, what });
            current = after;
            selection = chosen;
            texts.push_back (text (*current));
        };
        change ("Mute", [] (Roll& r, RollSelection& s) { edit::toggleFlag (r, s, maket::flagMuted); });
        change ("Onset", [] (Roll& r, RollSelection& s) { edit::setOnset (r, s, 0, 1, 3500.0); });
        change ("Velocity", [] (Roll& r, RollSelection& s) { edit::setVelocity (r, s, 12); });

        bool ok = history.numUndos() == 3 && history.undoName() == "Velocity" && ! history.canRedo() && selection.has ({ 0, 3, 0 });
        auto go = [&] (bool back)
        {
            if (const auto* step = back ? history.undo() : history.redo())
            {
                current = back ? step->before : step->after;
                selection = back ? step->selectedBefore : step->selectedAfter;
            }
            selection.notes.insert ({ 1, 0, 0 });       // whatever is selected meanwhile does not count
            return text (*current);
        };
        ok = ok && go (true) == texts[2] && history.redoName() == "Velocity" && history.undoName() == "Onset"
                && go (true) == texts[1] && selection.has ({ 0, 1, 0 }) && ! selection.has ({ 0, 3, 0 })    // the selection as it was before the chord moved
                && go (true) == texts[0] && ! history.canUndo() && go (true) == texts[0]
                && go (false) == texts[1] && go (false) == texts[2] && selection.has ({ 0, 3, 0 }) && ! selection.has ({ 0, 1, 0 })   // and as the change left it
                && go (false) == texts[3] && ! history.canRedo() && go (false) == texts[3]
                && go (true) == texts[2];
        // A new change after going back: what was undone is forgotten.
        selection = selectionOf ({ { 0, 3, 0 } });
        change ("Lock", [] (Roll& r, RollSelection& s) { edit::toggleFlag (r, s, maket::flagLocked); });
        ok = ok && ! history.canRedo() && history.numUndos() == 3 && history.undoName() == "Lock";

        // How far back: 200 steps for an ordinary roll, fewer for a very large one, never fewer than 20.
        ok = ok && maket::RollHistory::stepsFor (10) == 200 && maket::RollHistory::stepsFor (2000) == 200 && maket::RollHistory::stepsFor (8000) == 50
                && maket::RollHistory::stepsFor (1000000) == 20;
        for (int i = 0; i < 230; ++i) history.record ({ current, current, selection, selection, "again" });
        ok = ok && history.numUndos() == 200;
        checkRow (ok, "Undo and redo give back the roll of every earlier and later state, to the letter of the bach text, with the selection as it was before the change and as the change left it; "
                      "a new change forgets what was undone; 200 steps are kept (fewer for a roll of more than 2000 notes, never fewer than 20)");
    }

    // --- Through the file, with one of Joost's rolls ---
    {
        const auto source = material (temp, "mixed_roll_example_01h.txt");
        Roll original;
        juce::StringArray remarks;
        bool ok = maket::readBachRollFile (source, original, remarks).wasOk() && original.numNotes() > 0;
        if (ok)
        {
            // A change made and taken back leaves the file as bach saved it, byte for byte.
            Roll r = original;
            auto s = edit::everything (r);
            const auto before = text (original);
            ok = edit::toggleFlag (r, s, maket::flagMuted) && text (r) != before && edit::toggleFlag (r, s, maket::flagMuted) && text (r) == before
                 && before == source.loadFileAsString();

            // A changed roll, written and read again, is the changed roll; everything it holds besides is still there.
            RollSelection first;
            for (int v = 0; v < (int) r.voices.size() && first.isEmpty(); ++v)
                for (int c = 0; c < (int) r.voices[(size_t) v].chords.size() && first.isEmpty(); ++c)
                    if (! r.voices[(size_t) v].chords[(size_t) c].notes.empty()) first.notes.insert ({ v, c, 0 });
            const auto ref = *first.notes.begin();
            edit::setVelocity (r, first, 77);
            edit::setDuration (r, first, 4321.0);
            edit::setPitch (r, ref, 6350.0, "");
            const auto file = work.getChildFile ("changed.txt");
            Roll back;
            ok = ok && maket::writeBachRollFile (file, r).wasOk() && maket::readBachRollFile (file, back, remarks).wasOk() && text (back) == text (r)
                    && edit::noteAt (back, ref)->velocity == 77 && juce::exactlyEqual (edit::noteAt (back, ref)->duration, 4321.0)
                    && juce::exactlyEqual (edit::noteAt (back, ref)->cents, 6350.0)
                    && back.numNotes() == original.numNotes() && back.numFilledSlots() == original.numFilledSlots()
                    && back.numBreakpoints() == original.numBreakpoints() && back.markers.size() == original.markers.size()
                    && back.header.size() == original.header.size();
        }
        checkRow (ok, "One of Joost's rolls: a change made and taken back leaves the text as bach saved it, byte for byte; a changed note is written and read back with its new values, "
                      "and the slots, glides, markers and header around it are all still there");
    }

    line();
}
