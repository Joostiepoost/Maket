// OpenMusicTests.cpp — stage 10b: OpenMusic instances (.omi), read and written.
//
// The instances these checks read are written out here in the form OpenMusic's own save code gives them (the form
// of Joost's two examples of November 2026, with other notes). His own examples are not in the repository; when
// they lie in Temp/from Joost the last rows read them too. Whether OpenMusic opens what Maket writes is tried by
// hand: two files are left in Temp/written by Maket for that.

#include "TestReport.h"
#include "../Source/Formats/BachRoll.h"
#include "../Source/Formats/OpenMusic.h"
#include "../Source/Formats/RollFiles.h"
#include "../Source/Model/CurveEdit.h"
#include "../Source/Model/Project.h"
#include "../Source/Model/RollEdit.h"
#include "../Source/Model/SlotPlan.h"
#include "../Source/Model/VoiceEdit.h"

#include <cmath>

using namespace testreport;
using maket::Roll;
namespace om = maket::openmusic;

namespace
{
    Roll rollWith (const juce::StringArray& names)
    {
        Roll roll;
        maket::HeaderEntry table;
        table.name = "slotinfo";
        roll.header.push_back (std::move (table));
        roll.slotInfo = maket::slots::Plan().slotInfo();
        for (const auto& name : names)
        {
            maket::Voice voice;
            voice.name = name;
            voice.clef = "G";
            voice.midiChannel = maket::slots::channelOf (maket::playing::VoiceEngine::synth);
            roll.voices.push_back (std::move (voice));
        }
        maket::voices::syncHeader (roll);
        return roll;
    }

    void put (Roll& roll, int voice, double onset, double cents, double duration, int velocity = 100)
    {
        maket::edit::insertChord (roll, voice, onset, cents, duration, velocity);
    }

    bool near (double a, double b, double by = 1.0e-6)      { return std::abs (a - b) <= by; }

    const char* header = ";fileheader\n; (8.0 :inst 0 0 0 \"doc\" 183)\n;endfileheader\n";

    /** A chord-seq as OpenMusic saves it inside an instance (extras.lisp and chordseq.lisp). */
    juce::String chordSeqForm (const juce::String& lists, const juce::String& ports, const juce::String& name = "nil")
    {
        return "(let ((newobj (when (find-class (quote chord-seq) nil) (make-instance (quote chord-seq) " + lists + ")))) (load-port-info newobj (quote " + ports
               + ")) (init-mus-color newobj (quote nil)) (set-extra-pairs newobj (quote nil)) (set-patch-pairs newobj (quote ((nil (om-load-patch-abs1 \"patch\" (quote nil) (quote nil) 8.0 nil \"\""
                 " (om-make-point 200 200) (om-make-point 400 500)))))) (set-name newobj " + name + ") (set-tonalite newobj nil) newobj)";
    }

    juce::String instanceOf (const juce::String& object)
    {
        return juce::String (header) + "(in-package :om)(setf *instance-to-load* (omng-make-new-instance " + object + " \"instance\"))";
    }

    /** Three chords in free cents: (6000 6437 6712), (6050), (5925 6275). */
    juce::String threeChords (const juce::String& approx = "8", const juce::String& name = "nil")
    {
        return chordSeqForm (":lmidic (quote ((6000 6437 6712) (6050) (5925 6275))) :lonset (quote (500 1250 2000 2600)) :ldur (quote ((600 600 600) (700) (600 550)))"
                             " :lvel (quote ((100 90 80) (64) (100 100))) :loffset (quote ((0 0 0) (0) (0 0))) :lchan (quote ((1 1 1) (1) (1 1))) :legato 0 :approx " + approx,
                             "((0 0 0) (0) (0 0))", name);
    }

    juce::String multiOf (const juce::StringArray& chordSeqs)
    {
        return "(if (find-class (quote multi-seq) nil) (let ((newobj (make-instance (quote multi-seq) :chord-seqs (list " + chordSeqs.joinIntoString (" ")
               + ") :from-file t))) (load-port-info newobj (quote nil)) (init-mus-color newobj (quote nil)) (set-extra-pairs newobj (quote nil)) (set-patch-pairs newobj (quote nil))"
                 " (set-name newobj nil) (set-tonalite newobj nil) newobj))";
    }

    /** The notes of a roll in a line, to hold two rolls against each other: "v0 500: 6000/600/100 6437/600/90 | ...". */
    juce::String notesOf (const Roll& roll)
    {
        juce::StringArray voices;
        for (size_t v = 0; v < roll.voices.size(); ++v)
        {
            juce::StringArray chords;
            for (const auto& chord : roll.voices[v].chords)
            {
                juce::StringArray notes;
                for (const auto& note : chord.notes)
                    notes.add (juce::String (juce::roundToInt (note.cents)) + "/" + juce::String (juce::roundToInt (note.duration)) + "/" + juce::String (note.velocity));
                chords.add (juce::String (juce::roundToInt (chord.onset)) + ": " + notes.joinIntoString (" "));
            }
            voices.add ("v" + juce::String ((int) v) + " " + chords.joinIntoString (" | "));
        }
        return voices.joinIntoString (" || ");
    }

    int count (const juce::String& text, const juce::String& what)
    {
        int n = 0;
        for (int at = text.indexOf (what); at >= 0; at = text.indexOf (at + 1, what)) ++n;
        return n;
    }
}

void testOpenMusic (const juce::File& work, const juce::File& temp)
{
    line ("## 52. OpenMusic instances (stage 10b)");
    line();
    line ("An instance file (`.omi`) is what OpenMusic writes when the content of an editor is exported. Maket reads a chord-seq and a multi-seq and writes them, "
          "in the form OpenMusic's own save code gives (read in its sources on 18 Dec 2026). Reading understands the Lisp such a file uses and runs nothing. "
          "`:approx` is a key into OpenMusic's list of scales: 2, 4 and 8 are semitones, quarter tones and eighth tones, and 480.0 is \"48 EDO_#\", eighth tones again as "
          "48 equal steps. Maket keeps it with each voice and writes it back as found. Whether OpenMusic opens what Maket writes is tried by hand.");
    line();
    line ("| Check | Result |");
    line ("|---|---|");

    // --- Reading ---
    {
        Roll roll;
        om::ReadFacts facts;
        const bool ok = om::read (instanceOf (threeChords()), roll, {}, &facts).wasOk();
        checkRow (ok && roll.voices.size() == 1 && notesOf (roll) == "v0 500: 6000/600/100 6437/600/90 6712/600/80 | 1250: 6050/700/64 | 2000: 5925/600/100 6275/550/100",
                  "A chord-seq in OpenMusic's own form is read: three chords in free cents, each note with its duration and velocity (" + notesOf (roll) + ")");
        checkRow (ok && facts.kind == "chord-seq" && facts.voices == 1 && facts.chords == 3 && facts.notes == 6 && near (facts.lengthMs, 2600.0) && roll.voices[0].name == "voice 1"
                  && roll.voices[0].clef.isNotEmpty() && ! roll.slotInfo.empty(),
                  "It is told as a chord-seq of one voice, three chords and six notes; the voice has no name in the file and is \"voice 1\"; the roll has Maket's slot table");
        checkRow (ok && roll.voices[0].omGrid == "8" && facts.grids.size() == 1 && facts.grids[0] == "8" && facts.remark().contains ("48 EDO_om (8)"),
                  "Its `:approx 8` is kept with the voice and named as OpenMusic names it: \"" + facts.remark() + "\"");

        // The same file as another Lisp may print it: capitals, 'x for (quote x), line breaks, a comment in between.
        const auto shouted = juce::String (header) + "(IN-PACKAGE :OM)\n(SETF *INSTANCE-TO-LOAD*\n  (OMNG-MAKE-NEW-INSTANCE ; the object\n   (LET ((NEWOBJ (WHEN (FIND-CLASS 'CHORD-SEQ NIL) (MAKE-INSTANCE 'CHORD-SEQ"
                             " :LMIDIC '((6000 6437 6712) (6050) (5925 6275)) :LONSET '(500 1250 2000 2600) :LDUR '((600 600 600) (700) (600 550))\n"
                             " :LVEL '((100 90 80) (64) (100 100)) :LOFFSET '((0 0 0) (0) (0 0)) :LCHAN '((1 1 1) (1) (1 1)) :LEGATO 0 :APPROX 8))))\n"
                             " #| a comment\n over two lines |# (SET-NAME NEWOBJ \"S1 (harmony; first)\") NEWOBJ) \"instance\"))";
        Roll other;
        const bool okToo = om::read (shouted, other).wasOk();
        checkRow (okToo && notesOf (other) == notesOf (roll) && other.voices[0].name == "S1 (harmony; first)" && other.voices[0].omGrid == "8",
                  "The same in capitals, with 'x for (quote x), over several lines and with comments gives the same notes; a name with a parenthesis and a semicolon in it is read whole");
    }
    {
        // A multi-seq of two voices on two scales.
        const auto second = chordSeqForm (":lmidic (quote ((6000) (6200) (6700) (6400))) :lonset (quote (0 400 800 1200 2200)) :ldur (quote ((1000) (1000) (1000) (1000)))"
                                          " :lvel (quote ((100) (100) (100) (100))) :loffset (quote ((0) (0) (0) (0))) :lchan (quote ((1) (1) (1) (1))) :legato 0 :approx 2",
                                          "((0) (0) (0) (0))", "\"line\"");
        Roll roll;
        om::ReadFacts facts;
        const bool ok = om::read (instanceOf (multiOf ({ threeChords ("480.0"), second })), roll, {}, &facts).wasOk();
        checkRow (ok && facts.kind == "multi-seq" && roll.voices.size() == 2 && roll.voices[0].name == "voice 1" && roll.voices[1].name == "line" && facts.notes == 10
                  && notesOf (roll).contains ("|| v1 0: 6000/1000/100 | 400: 6200/1000/100 | 800: 6700/1000/100 | 1200: 6400/1000/100"),
                  "A multi-seq is read as a roll of two voices, the second named \"line\" after its `set-name`");
        checkRow (ok && roll.voices[0].omGrid == "480.0" && roll.voices[1].omGrid == "2" && facts.remark().contains ("voice 1 48 EDO_# (480.0)") && facts.remark().contains ("voice 2 12 EDO_# (2)"),
                  "Each voice keeps its own scale: `:approx 480.0` is OpenMusic's \"48 EDO_#\" and `:approx 2` its \"12 EDO_#\" (\"" + facts.remark() + "\")");
    }
    {
        // OpenMusic's rules for lists that are shorter than the chords.
        const auto lists = ":lmidic (quote (6000 6200 6400 6500)) :lonset (quote (0 500)) :ldur (quote (250)) :lvel (quote (100 60)) :legato 0 :approx 2";
        Roll roll;
        const bool ok = om::read (instanceOf (chordSeqForm (lists, "nil")), roll).wasOk();
        checkRow (ok && notesOf (roll) == "v0 0: 6000/250/100 | 500: 6200/250/60 | 1000: 6400/250/60 | 1500: 6500/250/60",
                  "OpenMusic's own rules for short lists hold: single pitches are chords of one note, the last distance between onsets goes on, the last duration and velocity go on ("
                  + notesOf (roll) + ")");
        Roll bare;
        const bool bareOk = om::read (instanceOf (chordSeqForm (":lmidic (quote ((6000 6400) (6200)))", "nil")), bare).wasOk();
        checkRow (bareOk && notesOf (bare) == "v0 0: 6000/1000/100 6400/1000/100 | 1000: 6200/1000/100" && bare.voices[0].omGrid.isEmpty(),
                  "With pitches alone the notes get OpenMusic's standard: a second apart, a second long, velocity 100");
        Roll listed;
        const auto asLists = ":lmidic (list (list 6000 6400) (list 6200)) :lonset (append (list 0) (list 300 900)) :ldur (list (list 200 250) (list 300)) :lvel (quote ((80 81) (82))) :legato 0 :approx 4";
        checkRow (om::read (instanceOf (chordSeqForm (asLists, "nil")), listed).wasOk() && notesOf (listed) == "v0 0: 6000/200/80 6400/250/81 | 300: 6200/300/82",
                  "Lists written with `(list ...)` and `(append ...)`, as OpenMusic writes very long ones, are read like quoted ones");
    }
    {
        // Offsets, legato and channels.
        const auto lists = ":lmidic (quote ((6000 6400 6700) (7200))) :lonset (quote (0 1000 2000)) :ldur (quote ((500 500 500) (500))) :lvel (quote ((100 100 100) (100)))"
                           " :loffset (quote ((0 250 250) (0))) :lchan (quote ((1 2 2) (3))) :legato 0 :approx 2";
        Roll roll;
        om::ReadFacts facts;
        const bool ok = om::read (instanceOf (chordSeqForm (lists, "nil")), roll, {}, &facts).wasOk();
        checkRow (ok && notesOf (roll) == "v0 0: 6000/500/100 | 250: 6400/500/100 6700/500/100 | 1000: 7200/500/100" && facts.notesWithOffset == 2 && facts.remark().contains ("after the onset of its chord"),
                  "A note with an offset stands that much after its chord's onset: the two notes with 250 ms are a chord of their own at 250 ms, and it is told");
        checkRow (ok && facts.channels.size() == 3 && facts.channels[0] == 1 && facts.channels[2] == 3 && facts.remark().contains ("channels 1, 2, 3"),
                  "The MIDI channels the notes name are told (1, 2, 3): a roll does not keep them");
        const auto legato = ":lmidic (quote ((6000 6400) (6200) (6500))) :lonset (quote (0 1000 1400 2400)) :ldur (quote ((100 100) (100) (100))) :loffset (quote ((0 50) (0) (0))) :legato 50 :approx 2";
        Roll tied;
        om::ReadFacts tiedFacts;
        checkRow (om::read (instanceOf (chordSeqForm (legato, "nil")), tied, {}, &tiedFacts).wasOk() && notesOf (tied) == "v0 0: 6000/500/100 6400/500/100 | 1000: 6200/200/100 | 1400: 6500/500/100"
                  && tiedFacts.voicesWithLegato == 1 && tiedFacts.notesWithOffset == 0,
                  "With a legato of 50 every chord lasts half the time to the next one (the last: to the end the file names), and durations and offsets of the lists do not count");
    }
    {
        // What is refused, with a sentence.
        Roll none;
        const auto open = om::read (juce::String (header) + "(setf *instance-to-load* (omng-make-new-instance (let ((newobj (make-instance (quote chord-seq) :lmidic (quote ((6000", none);
        const auto voiceOnly = om::read (instanceOf ("(if (find-class (quote voice) nil) (make-instance (quote voice) :tree (quote (1 (((4 4) (1 1 1 1))))) :chords (quote ((6000))) :tempo 60 :from-file t))"), none);
        const auto empty = om::read (instanceOf (chordSeqForm (":lmidic (quote nil) :lonset (quote (0 1000)) :legato 0 :approx 2", "nil")), none);
        const auto nothing = om::read ("just a text\nwith two lines", none);
        checkRow (open.failed() && open.getErrorMessage().contains ("never closed") && voiceOnly.failed() && voiceOnly.getErrorMessage().contains ("holds voice")
                  && empty.failed() && empty.getErrorMessage().contains ("no notes") && nothing.failed() && nothing.getErrorMessage().contains ("no chord-seq") && none.voices.empty(),
                  "Refused with a sentence: a file whose parentheses do not close, an instance that holds a voice (\"" + voiceOnly.getErrorMessage() + "\"), a chord-seq without notes, a text that is no instance");
    }

    // --- OpenMusic's scales ---
    {
        const auto* sharp = om::gridOf ("480.0");
        const auto* flat = om::gridOf ("480.1");
        const auto* own = om::gridOf ("8");
        checkRow (om::grids().size() == 68 && sharp != nullptr && sharp->name == "48 EDO_#" && sharp->steps == 48 && flat != nullptr && flat->name == "48 EDO_b"
                  && own != nullptr && own->name == "48 EDO_om" && own->steps == 48,
                  "The question of `:approx 480` is settled by OpenMusic's own list of 68 scales: 480.0 is \"48 EDO_#\", 480.1 \"48 EDO_b\" and 8 \"48 EDO_om\": all three are eighth tones, drawn with other signs");
        checkRow (om::gridOf ("2") != nullptr && om::gridOf ("2")->name == "12 EDO_#" && om::gridOf ("4")->name == "24 EDO_#" && om::gridOf ("16")->steps == 96 && om::gridOf ("8.") == own
                  && om::gridOf ("1") != om::gridOf ("1.0") && om::gridOf ("481") == nullptr && om::gridInWords ("481").contains ("no scale of OpenMusic"),
                  "2 is \"12 EDO_#\", 4 \"24 EDO_#\", 16 sixteenth tones; 1 and 1.0 are two scales, as in OpenMusic; a value it does not know is said to be shown in semitones");
        auto roll = rollWith ({ "a", "b", "c", "d" });
        put (roll, 0, 0.0, 6000.0, 500.0);
        put (roll, 0, 500.0, 6700.0, 500.0);
        put (roll, 1, 0.0, 6050.0, 500.0);
        put (roll, 2, 0.0, 6025.0, 500.0);
        put (roll, 3, 0.0, 6013.0, 500.0);
        checkRow (om::gridByPitches (roll.voices[0]) == "2" && om::gridByPitches (roll.voices[1]) == "4" && om::gridByPitches (roll.voices[2]) == "8" && om::gridByPitches (roll.voices[3]) == "8",
                  "A voice that did not come from OpenMusic gets its scale by its pitches: semitones 2, quarter tones 4, eighth tones 8, and 8 for free cents");
    }

    // --- Writing ---
    {
        auto roll = rollWith ({ "voice 1" });
        put (roll, 0, 0.0, 6000.0, 1000.0, 80);
        {
            maket::Note second;
            second.cents = 6400.0;
            second.duration = 900.0;
            second.velocity = 70;
            roll.voices[0].chords[0].notes.push_back (second);
        }
        put (roll, 0, 1000.0, 6250.0, 500.0, 100);
        juce::String text;
        om::Written facts;
        const bool ok = om::write (roll, {}, text, &facts).wasOk();
        const juce::String expected = juce::String (header) + "(in-package :om)(setf *instance-to-load* (omng-make-new-instance (let ((newobj (when (find-class (quote chord-seq) nil) (make-instance (quote chord-seq)"
                                      " :lmidic (quote ((6000 6400) (6250))) :lonset (quote (0 1000 1500)) :ldur (quote ((1000 900) (500))) :lvel (quote ((80 70) (100)))"
                                      " :loffset (quote ((0 0) (0))) :lchan (quote ((1 1) (1))) :legato 0 :approx 4)))) (load-port-info newobj (quote ((0 0) (0)))) (init-mus-color newobj (quote nil))"
                                      " (set-extra-pairs newobj (quote nil)) (set-patch-pairs newobj (quote nil)) (set-name newobj nil) (set-tonalite newobj nil) newobj) \"instance\"))\n";
        checkRow (ok && text == expected, "A roll of one voice is written as a chord-seq, letter for letter as OpenMusic's save code writes one: its header, `(in-package :om)`, the lists, the ports, the name");
        checkRow (ok && text.contains (":lonset (quote (0 1000 1500))") && facts.kind == "chord-seq" && facts.chords == 2 && facts.notes == 3 && near (facts.lengthMs, 1500.0)
                  && facts.grids.size() == 1 && facts.grids[0] == "4",
                  "The list of onsets has one value more than there are chords: the end of the sequence, as OpenMusic writes it; the scale is 4 because the voice has a quarter tone");
        checkRow (ok && count (text, "(") == count (text, ")") && facts.summary().startsWith ("a chord-seq of 1 voice, 3 notes, 1.5 s.") && facts.summary().contains ("24 EDO_# (4)"),
                  "The parentheses of the text close, and the bar tells: \"" + facts.summary() + "\"");
    }
    {
        // Two voices, there and back; names, scales, rounding, what is left out.
        auto roll = rollWith ({ "flute \"alto\"", "low\\line" });
        put (roll, 0, 0.0, 7200.0, 480.0, 80);
        put (roll, 0, 500.4, 7650.0, 250.0, 100);
        put (roll, 0, 1000.0, 6012.4, 999.6, 60);
        put (roll, 1, 125.0, 4800.0, 875.0, 90);
        put (roll, 1, 2000.0, 4325.0, 333.0, 127);
        roll.voices[1].omGrid = "480.1";
        roll.voices[0].chords[1].notes[0].breakpoints = { { 0.0, 0.0, 0.0, false, 0 }, { 1.0, 200.0, 0.0, false, 0 } };
        {
            auto content = maket::Llll::makeList();
            content.items.push_back (maket::Llll::makeSymbol ("pizz"));
            roll.voices[1].chords[0].notes[0].slots.push_back ({ 1, content });
        }
        maket::Marker mark;
        mark.position = 1000.0;
        mark.names.items.push_back (maket::Llll::makeSymbol ("here"));
        roll.markers = { mark };
        juce::String text;
        om::Written facts;
        const bool ok = om::write (roll, {}, text, &facts).wasOk();
        checkRow (ok && facts.kind == "multi-seq" && text.contains ("(if (find-class (quote multi-seq) nil) (let ((newobj (make-instance (quote multi-seq) :chord-seqs (list (let ((newobj (when")
                  && text.contains (":from-file t)))") && count (text, "(make-instance (quote chord-seq)") == 2 && count (text, "(") == count (text, ")")
                  && text.contains ("(load-port-info newobj (quote (((0) (0) (0)) ((0) (0)))))"),
                  "A roll of two voices is written as a multi-seq that holds two chord-seqs, in OpenMusic's form, with the ports of both");
        checkRow (ok && facts.grids.size() == 2 && facts.grids[0] == "8" && facts.grids[1] == "480.1" && text.contains (":approx 8))))") && text.contains (":approx 480.1))))"),
                  "Each voice gets its scale: the one that came from OpenMusic the value it came with (480.1), the other by its pitches (8, for free cents)");
        checkRow (ok && facts.pitchesRounded == 1 && facts.timesRounded == 2 && facts.glides == 1 && facts.slots == 1 && facts.markers == 1 && text.contains ("6012") && text.contains (" 500 ")
                  && facts.summary().contains ("1 glide") && facts.summary().contains ("1 marker") && facts.summary().contains ("rounded to a whole cent"),
                  "OpenMusic counts in whole cents and milliseconds: one pitch and two times are rounded, and a glide, the slots of one note and a marker are left out; all of it is told (\""
                  + facts.summary().fromFirstOccurrenceOf ("Left out", true, false) + "\")");
        Roll back;
        om::ReadFacts read;
        const bool readOk = ok && om::read (text, back, {}, &read).wasOk();
        checkRow (readOk && back.voices.size() == 2 && back.voices[0].name == "flute \"alto\"" && back.voices[1].name == "low\\line"
                  && notesOf (back) == "v0 0: 7200/480/80 | 500: 7650/250/100 | 1000: 6012/1000/60 || v1 125: 4800/875/90 | 2000: 4325/333/127"
                  && back.voices[0].omGrid == "8" && back.voices[1].omGrid == "480.1",
                  "Read again, the two voices are there with their notes, their scales and their names, a quotation mark and a backslash in a name included (" + notesOf (back) + ")");

        om::WritePlan forAll;
        forAll.grid = "480.0";
        juce::String same;
        om::Written sameFacts;
        om::WritePlan wrong;
        wrong.grid = "eighths";
        juce::String unused;
        const auto refused = om::write (roll, wrong, unused);
        checkRow (om::write (roll, forAll, same, &sameFacts).wasOk() && count (same, ":approx 480.0))))") == 2 && sameFacts.grids[1] == "480.0" && refused.failed()
                  && refused.getErrorMessage().contains ("no value for OpenMusic's scale"),
                  "One scale can be asked for all voices (480.0 for both); a scale that is no number is refused with a sentence");
    }
    {
        // What plays, or everything; nothing to write.
        auto roll = rollWith ({ "one", "two" });
        put (roll, 0, 0.0, 6000.0, 500.0);
        put (roll, 0, 500.0, 6200.0, 500.0);
        put (roll, 1, 0.0, 6400.0, 500.0);
        roll.voices[1].flags |= maket::flagMuted;
        roll.voices[0].chords[1].notes[0].flags |= maket::flagMuted;
        juce::String text;
        om::Written facts, all;
        om::WritePlan everything;
        everything.whatPlays = false;
        const bool playing = om::write (roll, {}, text, &facts).wasOk();
        juce::String whole;
        checkRow (playing && facts.kind == "chord-seq" && facts.notes == 1 && om::write (roll, everything, whole, &all).wasOk() && all.kind == "multi-seq" && all.notes == 3,
                  "\"What plays\" leaves the muted voice and the muted note out (a chord-seq of one note is left); \"Everything\" writes all three notes as a multi-seq");
        for (auto& voice : roll.voices) voice.flags = maket::flagMuted;
        const auto target = work.getChildFile ("OpenMusic").getChildFile ("kept.omi");
        target.getParentDirectory().createDirectory();
        target.replaceWithText ("as it was");
        const auto refused = om::writeFile (roll, {}, target);
        checkRow (refused.failed() && refused.getErrorMessage().contains ("Nothing would be in the file") && target.loadFileAsString() == "as it was",
                  "When no note would be in the file it is refused with a sentence, and a file of that name stays as it was");
    }

    // --- Files, and a project ---
    {
        const auto folder = work.getChildFile ("OpenMusic");
        folder.createDirectory();
        const auto file = folder.getChildFile ("two voices.omi");
        const auto second = chordSeqForm (":lmidic (quote ((4800) (4300))) :lonset (quote (0 1000 2000)) :ldur (quote ((1000) (1000))) :lvel (quote ((90) (91))) :loffset (quote ((0) (0)))"
                                          " :lchan (quote ((1) (1))) :legato 0 :approx 2", "((0) (0))");
        const auto original = instanceOf (multiOf ({ threeChords ("480.0"), second }));
        const bool wrote = file.replaceWithText (original, false, false, "\n");
        const auto bachText = folder.getChildFile ("a roll.txt");
        auto plain = rollWith ({ "x" });
        put (plain, 0, 0.0, 6000.0, 500.0);
        maket::writeBachRollFile (bachText, plain);
        const auto noEnding = folder.getChildFile ("an instance without its ending");
        file.copyFileTo (noEnding);
        checkRow (wrote && om::looksLikeInstance (file) && om::looksLikeInstance (noEnding) && ! om::looksLikeInstance (bachText) && om::pattern() == "*.omi"
                  && maket::kindOfRollFile (file) == maket::RollFileKind::openMusic && maket::kindOfRollFile (bachText) == maket::RollFileKind::bachText
                  && maket::rollFilePattern() == "*.txt;*.llll;*.mid;*.midi;*.smf;*.omi;*.sdif;*.musicxml;*.mxl;*.xml",
                  "An instance is known by its ending `.omi` or, without one, by what it says; a bach.roll text is not taken for one. The file windows offer: " + maket::rollFilePattern());
        Roll viaDoor;
        juce::StringArray remarks;
        checkRow (wrote && maket::readRollFile (file, viaDoor, remarks).wasOk() && viaDoor.voices.size() == 2 && viaDoor.numNotes() == 8 && remarks.size() == 1
                  && remarks[0].startsWith ("two voices: an OpenMusic multi-seq: 2 voices, 8 notes."),
                  "The one reader for every kind of file takes it: \"" + remarks.joinIntoString (" ") + "\"");

        // In a project: the scales stay with the snippet, through keeping and reopening, and go back into the export.
        const auto projectFolder = work.getChildFile ("Project with OpenMusic");
        projectFolder.deleteRecursively();
        maket::Project project;
        juce::String id;
        Roll loaded;
        const bool imported = wrote && maket::Project::create (projectFolder, 48000.0, 442.0, project).wasOk() && project.importRoll (file, id, remarks).wasOk()
                              && project.loadRoll (id, loaded, remarks).wasOk();
        checkRow (imported && project.find (id) != nullptr && project.find (id)->notes == 8 && project.find (id)->name == "two voices" && loaded.voices.size() == 2
                  && loaded.voices[0].omGrid == "480.0" && loaded.voices[1].omGrid == "2",
                  "An instance is imported into a project as a snippet of two voices, and each voice still knows its scale when the snippet is opened");
        put (loaded, 1, 2000.0, 4500.0, 1000.0, 92);
        maket::Project again;
        Roll reopened;
        juce::StringArray said;
        const bool kept = imported && project.saveRoll (id, loaded).wasOk() && maket::Project::open (projectFolder, again, said).wasOk() && again.loadRoll (id, reopened, said).wasOk();
        juce::String text;
        om::Written facts;
        checkRow (kept && reopened.numNotes() == 9 && reopened.voices[0].omGrid == "480.0" && reopened.voices[1].omGrid == "2" && om::write (reopened, {}, text, &facts).wasOk()
                  && text.contains (":approx 480.0))))") && text.contains (":approx 2))))") && text.contains ("(4800) (4300) (4500)"),
                  "After a note is added, the snippet kept and the project opened again, the scales are still there and the export writes them as they were found, with the new note");

        // There and back as text: what OpenMusic wrote, read and written by Maket, differs only where Maket sets nothing.
        Roll first;
        juce::String rewritten;
        const bool round = om::read (original, first).wasOk() && om::write (first, {}, rewritten).wasOk();
        const auto listsOf = [] (const juce::String& t) { juce::StringArray found; for (int at = t.indexOf (":lmidic"); at >= 0; at = t.indexOf (at + 1, ":lmidic")) found.add (t.substring (at, t.indexOf (at, "))))") + 4)); return found; };
        checkRow (round && listsOf (original).size() == 2 && listsOf (original) == listsOf (rewritten),
                  "What OpenMusic wrote, read and written again by Maket: the lists of both chord-seqs (pitches, onsets with the end, durations, velocities, offsets, channels, legato, scale) are the same, letter for letter");
    }

    // --- Joost's own examples, when they are there ---
    {
        const auto folder = temp.getChildFile ("from Joost");
        const auto single = folder.getChildFile ("S1_harmonie_chordseq.omi"), multi = folder.getChildFile ("multiseq-example.omi");
        bool ok = true;
        juce::String told = "not there on this machine (they are not in the repository): nothing to read";
        if (single.existsAsFile() && multi.existsAsFile())
        {
            Roll a, b, a2, b2;
            om::ReadFacts fa, fb;
            juce::StringArray remarks;
            juce::String ta, tb;
            ok = om::readFile (single, a, remarks, {}, &fa).wasOk() && om::readFile (multi, b, remarks, {}, &fb).wasOk()
                 && fa.kind == "chord-seq" && fa.chords == 8 && fa.notes == 56 && a.voices[0].omGrid == "8" && near (a.voices[0].chords[0].onset, 500.0) && near (a.voices[0].chords[0].notes[0].cents, 3006.0)
                 && fb.kind == "multi-seq" && fb.voices == 2 && fb.notes == 40 && b.voices[0].omGrid == "480.0" && b.voices[1].omGrid == "2"
                 && om::write (a, {}, ta).wasOk() && om::write (b, {}, tb).wasOk() && om::read (ta, a2).wasOk() && om::read (tb, b2).wasOk()
                 && notesOf (a) == notesOf (a2) && notesOf (b) == notesOf (b2) && ta.contains (":approx 8))))") && tb.contains (":approx 480.0))))") && tb.contains (":approx 2))))");
            // And the lists themselves, letter for letter, against the files.
            const auto listsOf = [] (const juce::String& t) { juce::StringArray found; for (int at = t.indexOf (":lmidic"); at >= 0; at = t.indexOf (at + 1, ":lmidic")) found.add (t.substring (at, t.indexOf (at, "))))") + 4)); return found; };
            ok = ok && listsOf (single.loadFileAsString()) == listsOf (ta) && listsOf (multi.loadFileAsString()) == listsOf (tb);
            told = "found: the chord-seq has 8 chords of 7 notes on scale 8, the multi-seq two voices of 32 and 8 notes on scales 480.0 and 2; written and read again they give the same notes, "
                   "and the lists Maket writes are those of his files, letter for letter";
        }
        checkRow (ok, "Joost's own two examples, when they lie in `Temp/from Joost` (`S1_harmonie_chordseq.omi`, `multiseq-example.omi`): " + told);
    }

    // --- Files to open in OpenMusic ---
    {
        const auto out = temp.getChildFile ("written by Maket");
        out.createDirectory();
        bool ok = true;
        juce::StringArray made;
        {
            auto roll = rollWith ({ "voice 1" });
            const double chords[4][4] = { { 4800, 5500, 6400, 7100 }, { 5000, 5700, 6550, 7250 }, { 4700, 5650, 6325, 7075 }, { 4800, 5500, 6400, 7200 } };
            for (int c = 0; c < 4; ++c)
            {
                put (roll, 0, 1000.0 * c, chords[c][0], 900.0, 80);
                for (int n = 1; n < 4; ++n)
                {
                    maket::Note note;
                    note.cents = chords[c][n];
                    note.duration = 900.0;
                    note.velocity = 80;
                    roll.voices[0].chords[(size_t) c].notes.push_back (note);
                }
            }
            om::Written facts;
            const auto file = out.getChildFile ("OpenMusic instance of 10b by Maket - 1 chord-seq.omi");
            ok = ok && om::writeFile (roll, {}, file, &facts).wasOk();
            made.add ("`" + file.getFileName() + "` (four chords of four notes, with quarter and eighth tones; scale 8)");
        }
        {
            auto roll = rollWith ({ "voice 1", "voice 2" });
            for (int i = 0; i < 8; ++i) put (roll, 0, 400.0 * i, 6000.0 + 25.0 * i, 400.0, 100);
            const double bass[] = { 4800, 4300, 4500, 4800 };
            for (int i = 0; i < 4; ++i) put (roll, 1, 800.0 * i, bass[i], 800.0, 70);
            roll.voices[0].omGrid = "480.0";
            roll.voices[1].clef = "F";
            om::Written facts;
            const auto file = out.getChildFile ("OpenMusic instance of 10b by Maket - 2 multi-seq.omi");
            ok = ok && om::writeFile (roll, {}, file, &facts).wasOk();
            made.add ("`" + file.getFileName() + "` (a rising line in eighth tones on scale 480.0 over four bass notes on scale 2)");
        }
        checkRow (ok, "Two files are left in `Temp/written by Maket` to open in OpenMusic: " + made.joinIntoString ("; "));
    }
    line();
}
