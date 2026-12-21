// MusicXmlTests.cpp — stage 11d: a quantized roll as MusicXML, a MusicXML file as a roll, and the engraving
// library that draws the preview.

#include <JuceHeader.h>

#include "TestReport.h"
#include "../Source/Engraving/EngravedText.h"
#include "../Source/Engraving/Engraver.h"
#include "../Source/Formats/BachRoll.h"
#include "../Source/Formats/BachScore.h"
#include "../Source/Formats/LlllText.h"
#include "../Source/Formats/MusicXml.h"
#include "../Source/Formats/RollFiles.h"
#include "../Source/Model/Dynamics.h"
#include "../Source/Model/Quantize.h"
#include "../Source/Model/SlotPlan.h"

using namespace testreport;
using maket::Llll;
using maket::Roll;
namespace quantize = maket::quantize;
namespace musicxml = maket::musicxml;
namespace dynamics = maket::dynamics;

namespace
{
    bool readRoll (const juce::String& text, Roll& roll)
    {
        Llll list;
        if (maket::readLlllText (text, list).failed()) return false;
        juce::StringArray remarks;
        return maket::readBachRoll (list, roll, remarks).wasOk();
    }

    /** A roll with bars of 4/4 that last 2000 ms (a quarter = 120), and Maket's own slot table. `voices`: the chords of
        each voice as bach writes them. */
    Roll rollOf (const juce::StringArray& voices, const juce::String& clefs = "G", const juce::String& signature = "4 4", int bars = 2, double barMs = 2000.0)
    {
        juce::String text = "roll [ markers [ 0. [ ] timesig [ " + signature + " ] ]";
        for (int b = 1; b <= bars; ++b) text << " [ " << juce::String (b * barMs, 1) << " [ ] barline ]";
        text << " ] [ clefs " << clefs << " ]";
        for (const auto& voice : voices) text << " [ " << voice << " 0 ]";
        Roll roll;
        readRoll (text, roll);
        maket::HeaderEntry table;
        table.name = "slotinfo";
        roll.header.push_back (std::move (table));
        roll.slotInfo = maket::slots::Plan().slotInfo();
        return roll;
    }

    /** A measure of the quantizer made by hand: "1/4 3/16 1/16~ r1/4 g": lengths as parts of a whole note, a rest as r,
        a tie to the next piece as ~, a grace chord as g. Every piece that is not tied from the one before is a new note. */
    quantize::Measure measureOf (const std::vector<int>& groups, int lower, const juce::String& pieces)
    {
        quantize::Measure measure;
        measure.metre.groups = groups;
        measure.metre.lower = lower;
        juce::StringArray words;
        words.addTokens (pieces, " ", {});
        words.removeEmptyStrings();
        int chord = 0;
        bool tiedBefore = false;
        for (auto word : words)
        {
            quantize::Piece piece;
            if (word == "g") { piece.grace = true; piece.notes.push_back ({ chord++, 0, false }); measure.pieces.push_back (piece); continue; }
            const bool rest = word.startsWithChar ('r');
            const bool tied = word.endsWithChar ('~');
            if (rest) word = word.substring (1);
            if (tied) word = word.dropLastCharacters (1);
            quantize::Rational::parse (word, piece.length);
            if (! rest)
            {
                if (! tiedBefore) ++chord;
                piece.notes.push_back ({ chord - 1, 0, tied });
            }
            tiedBefore = tied && ! rest;
            measure.pieces.push_back (piece);
        }
        return measure;
    }

    juce::String rhythm (const std::vector<int>& groups, int lower, const juce::String& pieces)
    {
        return musicxml::rhythmText (measureOf (groups, lower, pieces));
    }

    /** The MusicXML of a roll, quantized with the standard settings (no day of writing in it). */
    juce::String written (const Roll& roll, musicxml::Written* facts = nullptr, musicxml::WriteOptions options = {}, quantize::Result* resultOut = nullptr)
    {
        quantize::Result r;
        if (quantize::quantize (roll, {}, r).failed()) return "not quantized";
        options.date = false;
        if (resultOut != nullptr) *resultOut = r;
        return musicxml::write (roll, r, options, facts);
    }

    int countOf (const juce::String& text, const juce::String& part)
    {
        int n = 0;
        for (int at = text.indexOf (part); at >= 0; at = text.indexOf (at + part.length(), part)) ++n;
        return n;
    }

    /** What stands between `<note>` and `</note>` for the n-th note of the text (from 0). */
    juce::String noteXml (const juce::String& text, int index)
    {
        int at = -1;
        for (int i = 0; i <= index; ++i)
        {
            at = text.indexOf (at + 1, "<note>");
            if (at < 0) return {};
        }
        return text.substring (at, text.indexOf (at, "</note>"));
    }

    bool near (double a, double b, double within = 0.01)    { return std::abs (a - b) <= within; }

    /** "0/667/6700 667/1000/6900": every note's start, length and pitch, rounded. */
    juce::String notesOf (const Roll& roll, int voice = 0)
    {
        juce::StringArray words;
        if (voice >= (int) roll.voices.size()) return "no such voice";
        for (const auto& chord : roll.voices[(size_t) voice].chords)
            for (const auto& note : chord.notes)
                words.add (juce::String (juce::roundToInt (chord.onset)) + "/" + juce::String (juce::roundToInt (note.duration)) + "/" + juce::String (juce::roundToInt (note.cents)));
        return words.joinIntoString (" ");
    }

    juce::String markersOf (const Roll& roll)
    {
        juce::StringArray words;
        for (const auto& marker : roll.markers)
            words.add (juce::String (juce::roundToInt (marker.position)) + " " + marker.role + (marker.hasContent ? " " + maket::writeLlllText (marker.content).trim() : juce::String()));
        return words.joinIntoString (", ");
    }

    // A file as MuseScore 4 writes it: an upbeat, a tempo, dynamics and a hairpin as directions, lyrics, a quarter-tone
    // flat, a tie over a bar line, a grace note, a glissando, two voices in a measure (with a backup), a repeat sign.
    const char* fromMuseScore = R"xml(<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE score-partwise PUBLIC "-//Recordare//DTD MusicXML 4.0 Partwise//EN" "http://www.musicxml.org/dtds/partwise.dtd">
<score-partwise version="4.0">
  <work><work-title>Untitled score</work-title></work>
  <identification>
    <encoding><software>MuseScore 4.4.2</software><encoding-date>2026-12-20</encoding-date><supports element="accidental" type="yes"/></encoding>
  </identification>
  <part-list>
    <score-part id="P1"><part-name>Flute</part-name><part-abbreviation>Fl.</part-abbreviation></score-part>
  </part-list>
  <part id="P1">
    <measure number="0" implicit="yes" width="140.5">
      <attributes><divisions>4</divisions><key><fifths>0</fifths></key><time><beats>3</beats><beat-type>4</beat-type></time><clef><sign>G</sign><line>2</line></clef></attributes>
      <direction placement="above"><direction-type><metronome parentheses="no" default-x="-37.68" relative-y="20.00"><beat-unit>quarter</beat-unit><per-minute>90</per-minute></metronome></direction-type><sound tempo="90"/></direction>
      <direction placement="below"><direction-type><dynamics default-x="3.25" relative-y="-40.00"><p/></dynamics></direction-type><sound dynamics="54.44"/></direction>
      <note default-x="80.72" default-y="-30.00"><pitch><step>G</step><octave>4</octave></pitch><duration>4</duration><voice>1</voice><type>quarter</type><stem>up</stem>
        <lyric number="1" default-x="6.50" default-y="-45.00" relative-y="-30.00"><syllabic>begin</syllabic><text>la</text></lyric></note>
    </measure>
    <measure number="1" width="230.0">
      <note><pitch><step>A</step><octave>4</octave></pitch><duration>6</duration><voice>1</voice><type>quarter</type><dot/><stem>up</stem>
        <lyric number="1"><syllabic>end</syllabic><text>la</text></lyric></note>
      <note><pitch><step>B</step><alter>-0.5</alter><octave>4</octave></pitch><duration>2</duration><tie type="start"/><voice>1</voice><type>eighth</type><accidental>quarter-flat</accidental><stem>down</stem>
        <notations><tied type="start"/></notations></note>
      <note><pitch><step>B</step><alter>-0.5</alter><octave>4</octave></pitch><duration>4</duration><tie type="stop"/><voice>1</voice><type>quarter</type><stem>down</stem>
        <notations><tied type="stop"/></notations></note>
    </measure>
    <measure number="2" width="260.0">
      <direction placement="below"><direction-type><wedge type="crescendo" number="1" default-y="-65.00"/></direction-type></direction>
      <note><grace slash="yes"/><pitch><step>D</step><octave>5</octave></pitch><voice>1</voice><type>eighth</type><stem>up</stem></note>
      <note><pitch><step>C</step><octave>5</octave></pitch><duration>8</duration><voice>1</voice><type>half</type><stem>down</stem>
        <notations><glissando line-type="wavy" number="1" type="start">gliss.</glissando><slur type="start" number="1"/></notations></note>
      <direction placement="below"><direction-type><wedge type="stop" number="1"/></direction-type></direction>
      <direction placement="below"><direction-type><dynamics><f/></dynamics></direction-type><sound dynamics="106.67"/></direction>
      <note><pitch><step>E</step><octave>5</octave></pitch><duration>4</duration><voice>1</voice><type>quarter</type><stem>down</stem>
        <notations><glissando line-type="wavy" number="1" type="stop"/><slur type="stop" number="1"/></notations></note>
    </measure>
    <measure number="3" width="200.0">
      <note><pitch><step>C</step><octave>4</octave></pitch><duration>12</duration><voice>1</voice><type>half</type><dot/><stem>up</stem></note>
      <note><chord/><pitch><step>E</step><octave>4</octave></pitch><duration>12</duration><voice>1</voice><type>half</type><dot/><stem>up</stem></note>
      <backup><duration>12</duration></backup>
      <note><rest/><duration>4</duration><voice>2</voice><type>quarter</type></note>
      <note><pitch><step>G</step><octave>3</octave></pitch><duration>8</duration><voice>2</voice><type>half</type><stem>down</stem></note>
      <barline location="right"><bar-style>light-heavy</bar-style><repeat direction="backward"/></barline>
    </measure>
  </part>
</score-partwise>
)xml";

    // A file as Dorico writes it: a clarinet in B flat written a tone above what sounds, a piano on two staves (the left
    // hand after a backup), a tempo counted in dotted quarters, a tempo for all parts that stands in the second part,
    // a slur and a staccato dot.
    const char* fromDorico = R"xml(<?xml version="1.0" encoding="UTF-8"?>
<score-partwise version="4.0">
  <identification><encoding><software>Dorico 5.1.51.2153</software><encoding-date>2026-12-20</encoding-date></encoding></identification>
  <part-list>
    <score-part id="P1"><part-name>Clarinet (B Flat)</part-name></score-part>
    <score-part id="P2"><part-name>Piano</part-name></score-part>
  </part-list>
  <part id="P1">
    <measure number="1">
      <attributes><divisions>2</divisions><key><fifths>2</fifths></key><time><beats>6</beats><beat-type>8</beat-type></time><clef><sign>G</sign><line>2</line></clef>
        <transpose><diatonic>-1</diatonic><chromatic>-2</chromatic></transpose></attributes>
      <direction placement="above"><direction-type><metronome><beat-unit>quarter</beat-unit><beat-unit-dot/><per-minute>60</per-minute></metronome></direction-type></direction>
      <note><pitch><step>D</step><octave>5</octave></pitch><duration>3</duration><voice>1</voice><type>quarter</type><dot/><staff>1</staff></note>
      <note><pitch><step>E</step><alter>1</alter><octave>5</octave></pitch><duration>3</duration><voice>1</voice><type>quarter</type><dot/><accidental>sharp</accidental><staff>1</staff></note>
    </measure>
    <measure number="2">
      <note><rest measure="yes"/><duration>6</duration><voice>1</voice><staff>1</staff></note>
    </measure>
  </part>
  <part id="P2">
    <measure number="1">
      <attributes><divisions>2</divisions><key><fifths>0</fifths></key><time><beats>6</beats><beat-type>8</beat-type></time><staves>2</staves>
        <clef number="1"><sign>G</sign><line>2</line></clef><clef number="2"><sign>F</sign><line>4</line></clef></attributes>
      <note><pitch><step>E</step><octave>4</octave></pitch><duration>6</duration><voice>1</voice><type>half</type><dot/><staff>1</staff></note>
      <note><chord/><pitch><step>G</step><octave>4</octave></pitch><duration>6</duration><voice>1</voice><type>half</type><dot/><staff>1</staff></note>
      <backup><duration>6</duration></backup>
      <note><pitch><step>C</step><octave>3</octave></pitch><duration>6</duration><voice>2</voice><type>half</type><dot/><staff>2</staff></note>
    </measure>
    <measure number="2">
      <direction><direction-type><words>poco più mosso</words></direction-type><sound tempo="120"/></direction>
      <note><pitch><step>F</step><octave>4</octave></pitch><duration>6</duration><voice>1</voice><type>half</type><dot/><staff>1</staff>
        <notations><slur type="start" number="1"/><articulations><staccato/></articulations></notations></note>
    </measure>
  </part>
</score-partwise>
)xml";
}

void testMusicXml (const juce::File& work, const juce::File& temp)
{
    line ("## 59. MusicXML out and in, and the engraved preview (stage 11d)");
    line();
    line ("A quantized roll is written as MusicXML for MuseScore, Dorico and Sibelius, and a MusicXML file comes in as a roll. The quantizer gives lengths as parts of a whole note; "
          "the note values, dots, ties, tuplets and beams are worked out when the file is written. In the rows about rhythm a measure is shown as its note values: `4` a quarter, "
          "`8.` a dotted eighth, `r4` a quarter rest, `~` a tie to the next, `(3:2 8 8 8)` three eighths in the time of two. The rolls of the other rows have bars of 4/4 that last "
          "2000 ms, so a quarter is 500 ms.");
    line();
    line ("| Check | Passed |");
    line ("|---|---|");

    // --- Note values ---
    {
        const auto plain = rhythm ({ 4 }, 4, "1/4 1/8 1/8 1/2");
        const auto beats = rhythm ({ 4 }, 4, "3/8 1/8 r1/4 1/4");
        const auto whole = rhythm ({ 4 }, 4, "1/1");
        const auto silent = rhythm ({ 3 }, 4, "r3/4");
        checkRow (plain == "4 8 8 2" && beats == "4~ 8 8 r4 4" && whole == "1" && silent == "rmeasure",
                  "Plain values: a quarter, two eighths and a half note are written as such (`" + plain + "`); a note that lasts two whole beats is one half note, a whole bar one whole note (`"
                  + whole + "`); a note that ends inside the next beat is cut at the beat and tied, so that every beat can be read (`" + beats + "`); a silent bar is a whole-measure rest");
    }
    {
        const auto dotted = rhythm ({ 4 }, 4, "3/16 1/16 1/8 1/16 1/16 1/2");
        const auto five = rhythm ({ 4 }, 4, "5/16 3/16 1/2");
        const auto seven = rhythm ({ 2 }, 4, "7/32 1/32 1/4");
        checkRow (dotted == "8. 16 8 16 16 2" && five == "4~ 16 8. 2" && seven == "8~ 16. 32 4",
                  "Inside a beat: a dotted eighth and a sixteenth (`" + dotted + "`); five sixteenths are no single value, so they are a quarter tied to a sixteenth (`" + five
                  + "`), seven thirty-seconds an eighth tied to a dotted sixteenth (`" + seven + "`): a value has one dot at most");
        if (! (dotted == "8. 16 8 16 16 2" && five == "4~ 16 8. 2" && seven == "8~ 16. 32 4")) line ("| (got: " + dotted + " / " + five + " / " + seven + ") | |");
    }
    {
        const auto triplet = rhythm ({ 4 }, 4, "1/12 1/12 1/12 1/4 1/6 1/12 1/4");
        const auto quintuplet = rhythm ({ 2 }, 4, "1/20 1/20 1/20 1/20 1/20 1/4");
        const auto sextuplet = rhythm ({ 2 }, 4, "1/24 1/24 1/24 1/24 1/24 1/24 r1/4");
        const auto septuplet = rhythm ({ 1 }, 4, "1/28 1/28 1/28 1/28 1/28 1/28 1/28");
        const bool ok = triplet == "(3:2 8 8 8) 4 (3:2 4 8) 4" && quintuplet == "(5:4 16 16 16 16 16) 4" && sextuplet == "(6:4 16 16 16 16 16 16) r4" && septuplet == "(7:4 16 16 16 16 16 16 16)";
        checkRow (ok, "Tuplets, each within its beat: three triplet eighths, and a triplet quarter with an eighth (`" + triplet + "`); five in the time of four (`" + quintuplet
                      + "`), six (`" + sextuplet + "`) and seven (`" + septuplet + "`)");
    }
    {
        const auto compound = rhythm ({ 6 }, 8, "1/8 1/8 1/8 3/8");
        const auto duplet = rhythm ({ 6 }, 8, "3/16 3/16 1/4 1/8");
        const auto fiveEight = rhythm ({ 5 }, 8, "3/8 1/4");
        const auto grouped = rhythm ({ 2, 3 }, 8, "1/4 3/8");
        const auto across = rhythm ({ 6 }, 8, "3/4");
        const bool ok = compound == "8 8 8 4." && duplet == "8. 8. 4 8" && fiveEight == "4. 4" && grouped == "4 4." && across == "2.";
        checkRow (ok, "Dotted beats: in 6/8 three eighths and a dotted quarter (`" + compound + "`), two dotted eighths in a beat without a tuplet (`" + duplet
                      + "`), a note over both beats as one dotted half (`" + across + "`); 5/8 counts 3+2 (`" + fiveEight + "`) and a 2+3/8 bar 2+3 (`" + grouped + "`)");
        if (! ok) line ("| (got: " + compound + " / " + duplet + " / " + fiveEight + " / " + grouped + " / " + across + ") | |");
    }

    // --- A small roll, written ---
    {
        // C, D a quarter tone high, D again, E an eighth tone low; then a note tied over the bar line, and a chord.
        const auto roll = rollOf ({ "[ 0. [ 6000. 500. 100 0 ] 0 ] [ 500. [ 6250. 250. 100 0 ] 0 ] [ 750. [ 6250. 250. 100 0 ] 0 ] [ 1000. [ 6375. 500. 100 0 ] 0 ] "
                                    "[ 1500. [ 6200. 1000. 100 0 ] 0 ] [ 2500. [ 6000. 1500. 100 0 ] [ 6400. 1500. 100 0 ] [ 6700. 1500. 100 0 ] 0 ]" });
        musicxml::Written facts;
        const auto xml = written (roll, &facts);
        const auto second = noteXml (xml, 1), third = noteXml (xml, 2), fourth = noteXml (xml, 3), fifth = noteXml (xml, 4), sixth = noteXml (xml, 5);
        const bool head = xml.startsWith ("<?xml version=\"1.0\" encoding=\"UTF-8\"") && xml.contains ("<score-partwise version=\"4.0\">") && xml.contains ("<software>Maket ")
                          && xml.contains ("<divisions>2</divisions>") && xml.contains ("<time><beats>4</beats><beat-type>4</beat-type></time>") && xml.contains ("<clef><sign>G</sign><line>2</line></clef>")
                          && countOf (xml, "<measure ") == 2 && countOf (xml, "<part ") == 1;
        const bool pitches = noteXml (xml, 0).contains ("<pitch><step>C</step><octave>4</octave></pitch><duration>2</duration>")
                             && second.contains ("<step>D</step><alter>0.5</alter><octave>4</octave>") && second.contains ("<accidental>quarter-sharp</accidental>")
                             && third.contains ("<alter>0.5</alter>") && ! third.contains ("<accidental>")
                             && fourth.contains ("<step>E</step><alter>-0.25</alter>") && fourth.contains ("<accidental>natural-down</accidental>");
        const bool ties = fifth.contains ("<tie type=\"start\"/>") && fifth.contains ("<tied type=\"start\"/>") && sixth.contains ("<tie type=\"stop\"/>") && sixth.contains ("<type>quarter</type>")
                          && ! sixth.contains ("<accidental>");
        const bool chord = noteXml (xml, 6).contains ("<step>C</step>") && noteXml (xml, 7).startsWith ("<note><chord/>") && noteXml (xml, 8).contains ("<step>G</step>") && noteXml (xml, 8).contains ("<type>half</type><dot/>");
        checkRow (head && pitches && ties && chord && facts.notes == 8 && facts.heads == 9 && facts.ties == 1 && facts.measures == 2 && facts.divisions == 2,
                  "A small roll is written as a score-partwise of version 4.0 with one part and two measures. Middle C is C in octave 4. A note a quarter tone high has the alteration 0.5 "
                  "and the accidental `quarter-sharp`, one an eighth tone low -0.25 and `natural-down`; the same altered note again in the measure gets no second accidental; "
                  "a note over the bar line is two tied notes, the second without an accidental; the notes of a chord follow each other with `chord`. Told: " + facts.summary());
        if (! (head && pitches && ties && chord)) line ("| (got: head " + juce::String ((int) head) + " pitches " + juce::String ((int) pitches) + " ties " + juce::String ((int) ties) + " chord " + juce::String ((int) chord) + ") | |");
    }
    {
        // The accidental names by eighths of a tone, from a double flat to a double sharp, on the note G.
        const char* names[] = { "flat-flat", "flat-flat-up", "three-quarters-flat", "flat-down", "flat", "flat-up", "quarter-flat", "natural-down", "",
                                "natural-up", "quarter-sharp", "sharp-down", "sharp", "sharp-up", "three-quarters-sharp", "double-sharp-down", "double-sharp" };
        bool ok = true;
        juce::StringArray got;
        for (int eighths = -8; eighths <= 8; ++eighths)
        {
            // (a name with the note, so that the letter stays G whatever the alteration)
            juce::String name = "G";
            int left = std::abs (eighths);
            const bool up = eighths > 0;
            while (left >= 4) { name << (up ? "#" : "b"); left -= 4; }
            if (left >= 2) { name << (up ? "q" : "d"); left -= 2; }
            if (left >= 1) name << (up ? "^" : "v");
            name << "5";
            auto roll = rollOf ({ "[ 0. [ " + juce::String (6700 + eighths * 25) + ". 2000. 100 0 ] 0 ]" }, "G", "4 4", 1);
            roll.voices[0].chords[0].notes[0].pitchName = name;
            const auto note = noteXml (written (roll), 0);
            const juce::String wanted = names[eighths + 8];
            const auto found = note.fromFirstOccurrenceOf ("<accidental>", false, false).upToFirstOccurrenceOf ("</accidental>", false, false);
            got.add (found.isEmpty() ? juce::String ("none") : found);
            ok = ok && note.contains ("<step>G</step>") && (eighths == 0 ? ! note.contains ("<alter>") && ! note.contains ("<accidental>")
                                                                         : found == wanted && near (note.fromFirstOccurrenceOf ("<alter>", false, false).getDoubleValue(), eighths * 0.25, 1.0e-9));
        }
        checkRow (ok, "The accidentals by eighths of a tone have MusicXML's names, on a G from a double flat to a double sharp: " + got.joinIntoString (", ")
                      + "; the alteration is written as a real number of semitones (-2, -1.75 ... 2), so that a program that plays the file has the exact pitch");
    }
    {
        // Dynamics with a hairpin, lyrics over a hyphen, an annotation, the name in slot 1.
        auto roll = rollOf ({ "[ 0. [ 6000. 1000. 100 [ slots [ 1 ord ] ] 0 ] 0 ] [ 1000. [ 6200. 1000. 100 [ slots [ 1 ord ] ] 0 ] 0 ] [ 2000. [ 6400. 2000. 100 [ slots [ 1 flz ] ] 0 ] 0 ]" });
        bool changed = false;
        dynamics::setText (roll, 0, 0, dynamics::Kind::dynamics, "p<", changed);
        dynamics::setText (roll, 0, 1, dynamics::Kind::dynamics, "f>", changed);
        dynamics::setText (roll, 0, 2, dynamics::Kind::dynamics, "o", changed);
        dynamics::setText (roll, 0, 0, dynamics::Kind::lyrics, "glo-", changed);
        dynamics::setText (roll, 0, 1, dynamics::Kind::lyrics, "ri-", changed);
        dynamics::setText (roll, 0, 2, dynamics::Kind::lyrics, "a", changed);
        dynamics::setText (roll, 0, 2, dynamics::Kind::annotation, "sul pont.", changed);
        musicxml::Written facts, withNames;
        const auto xml = written (roll, &facts);
        musicxml::WriteOptions options;
        options.technique = true;
        const auto named = written (roll, &withNames, options);
        const bool marks = xml.contains ("<dynamics><p/></dynamics>") && xml.contains ("<dynamics><f/></dynamics>") && xml.contains ("<wedge type=\"crescendo\"") && xml.contains ("<wedge type=\"diminuendo\"")
                           && countOf (xml, "<wedge type=\"stop\"") == 2 && xml.contains ("<dynamics><n/></dynamics>")
                           && xml.indexOf ("<dynamics><p/>") < xml.indexOf ("<wedge type=\"crescendo\"") && xml.indexOf ("<wedge type=\"crescendo\"") < xml.indexOf ("<dynamics><f/>");
        const bool words = xml.contains ("<lyric number=\"1\"><syllabic>begin</syllabic><text>glo</text></lyric>") && xml.contains ("<syllabic>middle</syllabic><text>ri</text>")
                           && xml.contains ("<syllabic>end</syllabic><text>a</text>") && xml.contains ("<direction placement=\"above\"><direction-type><words>sul pont.</words>");
        const bool names = ! xml.contains ("<words>ord</words>") && countOf (named, "<words>ord</words>") == 1 && countOf (named, "<words>flz</words>") == 1;
        checkRow (marks && words && names && facts.marks == 3 && facts.hairpins == 2 && facts.texts == 4 && withNames.texts == 6,
                  "The dynamics slot is written as marks and hairpins: p, a crescendo to f, a diminuendo that ends in nothing (the mark `n`). Lyrics are syllables (`glo-`, `ri-`, `a`: begin, middle, end), "
                  "the annotation is text over the staff. The name in slot 1 is written as text only when asked for, and then where it changes (`ord` once for two notes, then `flz`)");
        if (! (marks && words && names)) line ("| (got: marks " + juce::String ((int) marks) + " words " + juce::String ((int) words) + " names " + juce::String ((int) names) + " facts " + juce::String (facts.marks) + " " + juce::String (facts.hairpins) + " " + juce::String (facts.texts) + " " + juce::String (withNames.texts) + ") | |");
    }
    {
        // A glide over three beats, from C up a whole tone; and a short one inside a beat.
        const auto roll = rollOf ({ "[ 250. [ 6000. 1000. 100 [ breakpoints [ 0 0 0 ] [ 1 200 0 ] ] 0 ] 0 ] [ 2000. [ 7200. 500. 100 [ breakpoints [ 0 0 0 ] [ 1 -100 0 ] ] 0 ] 0 ]" });
        musicxml::Written facts;
        const auto xml = written (roll, &facts);
        // (note 0 is the rest before it)
        const auto first = noteXml (xml, 1), second = noteXml (xml, 2), third = noteXml (xml, 3), end = noteXml (xml, 4), short1 = noteXml (xml, 7), end2 = noteXml (xml, 8);
        const bool lines = first.contains ("<step>C</step><octave>4</octave>") && first.contains ("<type>eighth</type>") && first.contains ("<glissando type=\"start\" number=\"1\"") && ! first.contains ("<tie")
                           && second.contains ("<step>C</step><alter>0.5</alter>") && second.contains ("<type>quarter</type>") && second.contains ("<glissando type=\"stop\" number=\"1\"/><glissando type=\"start\" number=\"1\"")
                           && third.contains ("<step>D</step><alter>-0.5</alter>") && third.contains ("<accidental>quarter-flat</accidental>") && third.contains ("<glissando type=\"stop\" number=\"1\"/><glissando type=\"start\"")
                           && end.contains ("<grace/>") && end.contains ("<step>D</step><octave>4</octave>") && end.contains ("<accidental>natural</accidental>") && end.contains ("<stem>none</stem>")
                           && end.contains ("<glissando type=\"stop\" number=\"1\"/>") && ! end.contains ("<duration>")
                           && short1.contains ("<step>C</step><octave>5</octave>") && short1.contains ("<glissando type=\"start\"") && end2.contains ("<step>B</step><octave>4</octave>") && end2.contains ("<grace/>");
        musicxml::WriteOptions options;
        options.glides = false;
        const auto plainXml = written (roll, nullptr, options);
        checkRow (lines && facts.glides == 2 && facts.glidesBent == 0 && ! plainXml.contains ("<glissando") && plainXml.contains ("<tied type=\"start\"/>"),
                  "A glide is written as glissando lines. A note that glides up a whole tone over two beats, begun on the second eighth, is an eighth on C, a quarter and an eighth, each "
                  "at the pitch the glide has reached where it begins (a quarter of the way: C a quarter tone high; three quarters: D a quarter tone low), with a line from each to the next "
                  "in place of a tie, and a last line to a small note without a stem on D, where the glide ends. A glide inside one beat is one note with a line to its end note. "
                  "Without the choice for glides the same note is plain tied notes");
    }
    {
        // A voice on two staves; the notes of one chord go to the staff they lie on.
        const auto roll = rollOf ({ "[ 0. [ 4300. 1000. 100 0 ] [ 6700. 1000. 100 0 ] 0 ] [ 1000. [ 6000. 1000. 100 0 ] 0 ]" }, "FG", "4 4", 1);
        const auto xml = written (roll);
        const bool ok = xml.contains ("<staves>2</staves>") && xml.contains ("<clef number=\"1\"><sign>G</sign><line>2</line></clef><clef number=\"2\"><sign>F</sign><line>4</line></clef>")
                        && noteXml (xml, 0).contains ("<step>G</step><octave>2</octave>") && noteXml (xml, 0).contains ("<staff>2</staff>")
                        && noteXml (xml, 1).contains ("<step>G</step><octave>4</octave>") && noteXml (xml, 1).contains ("<staff>1</staff>")
                        && noteXml (xml, 2).contains ("<step>C</step><octave>4</octave>") && noteXml (xml, 2).contains ("<staff>1</staff>");
        checkRow (ok, "A voice with the clef FG is one part with two staves. Every note goes to the staff it lies on, also inside a chord (a low G on the lower staff and a G two octaves "
                      "higher on the upper one, as bach's own MusicXML has them); middle C, just between the two, goes to the upper staff");
    }
    {
        // Two notes of the roll on one pitch that overlap: the second is struck while the first still sounds.
        const auto roll = rollOf ({ "[ 0. [ 6000. 1250. 100 0 ] 0 ] [ 1000. [ 6000. 1000. 100 0 ] 0 ]" }, "G", "4 4", 1);
        musicxml::Written facts;
        quantize::Result r;
        const auto xml = written (roll, &facts, {}, &r);
        Roll back;
        const bool read = musicxml::read (xml, back).wasOk();
        bool twice = false;
        for (int i = 0; i < 12; ++i)
        {
            const auto note = noteXml (xml, i);
            if (note.isEmpty()) break;
            const auto next = noteXml (xml, i + 1);
            twice = twice || (next.startsWith ("<note><chord/>") && next.contains ("<step>C</step><octave>4</octave>") && note.contains ("<step>C</step><octave>4</octave>"));
        }
        checkRow (read && ! twice && facts.notes == 2 && notesOf (back) == "0/1000/6000 1000/1000/6000",
                  "Two notes of the roll on the same pitch, the second struck while the first still sounds: the score has that pitch once at a time, a chord never holds the same note twice. "
                  "The first note ends where the second is struck, and no tie leads into it. Read back: " + notesOf (back));
    }
    {
        // Tempi: a tempo marker in the roll, and what the quantizer makes of the bars.
        const auto roll = rollOf ({ "[ 0. [ 6000. 1500. 100 0 ] 0 ] [ 1500. [ 6200. 1500. 100 0 ] 0 ]" }, "G", "3 4", 2, 1500.0);
        musicxml::Written facts;
        const auto xml = written (roll, &facts);
        const bool ok = xml.contains ("<metronome><beat-unit>quarter</beat-unit><per-minute>120</per-minute></metronome>") && xml.contains ("<sound tempo=\"120\"/>")
                        && xml.contains ("<time><beats>3</beats><beat-type>4</beat-type></time>") && facts.tempi >= 1 && xml.contains ("<type>half</type><dot/>");
        checkRow (ok, "The tempi of the quantizer are written as metronome marks with the tempo a program plays (bars of 3/4 that last 1500 ms: a quarter = 120), in the first part");
    }

    // --- Joost's five examples: written, read back, engraved ---
    const auto fonts = juce::File (juce::String (MAKET_VEROVIO_DATA));
    {
        const auto folder = temp.getChildFile ("quantise examples");
        auto files = folder.isDirectory() ? folder.findChildFiles (juce::File::findFiles, false, "*.txt") : juce::Array<juce::File>();
        files.sort();
        const auto out = temp.getChildFile ("written by Maket").getChildFile ("MusicXML of 11d by Maket");
        out.createDirectory();
        int examples = 0;
        for (const auto& file : files)
        {
            const auto name = file.getFileNameWithoutExtension();
            if (name.length() < 3 || name[1] != 'r') continue;
            Roll roll;
            if (! readRoll (file.loadFileAsString(), roll)) continue;
            quantize::Result r;
            if (quantize::quantize (roll, {}, r).failed()) continue;
            ++examples;
            musicxml::Written facts;
            musicxml::WriteOptions options;
            options.title = name;
            const auto target = out.getChildFile (name + ".musicxml");
            const bool wrote = musicxml::writeFile (roll, r, target, options, &facts).wasOk();

            // Read back: the notes of the quantized roll, at their times.
            Roll grid, back;
            juce::StringArray remarks;
            musicxml::ReadFacts readFacts;
            quantize::asRoll (roll, r, grid, remarks);
            const bool read = musicxml::readFile (target, back, remarks, {}, &readFacts).wasOk();
            int compared = 0, chordsGrid = 0, chordsBack = 0;
            for (size_t v = 0; v < grid.voices.size() && v < back.voices.size(); ++v)
            {
                chordsGrid += (int) grid.voices[v].chords.size();
                chordsBack += (int) back.voices[v].chords.size();
                // Every note of the quantized roll is looked for in the roll that was read: a note in the chord at the same
                // moment, with the same pitch and the same length (a tie over a grace note is joined in the file and not
                // in the quantized roll, so a few notes have no such partner).
                size_t b = 0;
                for (const auto& chord : grid.voices[v].chords)
                {
                    while (b < back.voices[v].chords.size() && back.voices[v].chords[b].onset < chord.onset - 0.001) ++b;
                    if (b >= back.voices[v].chords.size()) break;
                    const auto& other = back.voices[v].chords[b];
                    if (std::abs (other.onset - chord.onset) > 0.001) continue;
                    std::vector<bool> used (other.notes.size(), false);
                    for (const auto& note : chord.notes)
                        for (size_t n = 0; n < other.notes.size(); ++n)
                            if (! used[n] && std::abs (other.notes[n].cents - note.cents) < 0.001 && std::abs (other.notes[n].duration - note.duration) < 0.001)
                            {
                                used[n] = true;
                                ++compared;
                                break;
                            }
                }
            }
            const int inScore = facts.notes;
            const bool sameNotes = wrote && read && back.numNotes() == inScore && back.voices.size() == roll.voices.size() && readFacts.measures == facts.measures
                                   && compared >= (inScore * 3) / 4 && back.numNotesWithBreakpoints() == facts.glides;

            // Engraved: Verovio reads the file and draws every note head of it.
            const auto text = target.loadFileAsString();
            const auto engraved = maket::engraver::engrave (text.toStdString(), fonts.getFullPathName().toStdString());
            const auto svg = juce::String::fromUTF8 (engraved.svg.c_str());
            const int headsInFile = countOf (text, "<note>") - countOf (text, "<rest");
            const int headsDrawn = countOf (svg, "class=\"note\"");
            const bool drawn = engraved.ok && headsDrawn == headsInFile && svg.contains ("<svg") && countOf (svg, "class=\"measure\"") == facts.measures;

            checkRow (sameNotes && drawn,
                      "Joost's example `" + name + "`, quantized with the standard settings, is written as " + facts.summary() + " Read back from the file it is a roll of "
                      + juce::String (back.numNotes()) + " notes" + (facts.glides > 0 ? " (" + juce::String (back.numNotesWithBreakpoints()) + " of them glide)" : juce::String())
                      + "; " + juce::String (compared) + " of them stand at the very time, with the very length and pitch, of a note of the quantized roll"
                      + (compared < back.numNotes() ? juce::String (" (the others are in a chord whose ties pass over a grace note: the file joins them into one note, the quantized roll keeps the pieces)") : juce::String()) + ". "
                      "The engraving library draws all " + juce::String (headsDrawn) + " note heads of the file in " + juce::String (facts.measures) + " measures"
                      + (engraved.log.empty() ? juce::String() : " (it remarks: " + juce::String (engraved.log).trim().replace ("\n", "; ").replace ("|", "/").substring (0, 300) + ")"));
            if (! (sameNotes && drawn))
                line ("| (got: wrote " + juce::String ((int) wrote) + " read " + juce::String ((int) read) + " notes " + juce::String (back.numNotes()) + "/" + juce::String (inScore) + " compared " + juce::String (compared)
                      + " glides " + juce::String (back.numNotesWithBreakpoints()) + "/" + juce::String (facts.glides)
                      + " chords " + juce::String (chordsGrid) + "/" + juce::String (chordsBack) + " heads " + juce::String (headsDrawn) + "/" + juce::String (headsInFile) + " ok " + juce::String ((int) engraved.ok) + " " + juce::String (engraved.trouble) + ") | |");
        }
        checkRow (examples == 5, "All five of Joost's examples in `Temp/quantise examples` were there for these rows; their MusicXML files are in `Temp/written by Maket/MusicXML of 11d by Maket`, "
                                 "to open in Dorico and MuseScore");
    }

    // --- bach's own MusicXML of the same five examples, beside bach's own score of them ---
    {
        const auto folder = temp.getChildFile ("quantise examples");
        auto files = folder.isDirectory() ? folder.findChildFiles (juce::File::findFiles, false, "*.musicxml") : juce::Array<juce::File>();
        files.sort();
        int read = 0;
        bool same = true;
        juce::StringArray told;
        for (const auto& file : files)
        {
            const auto scoreFile = file.withFileExtension ("txt");
            Llll list;
            Roll fromScore, fromXml;
            juce::StringArray remarks;
            if (! scoreFile.existsAsFile() || maket::readLlllText (scoreFile.loadFileAsString(), list).failed()) continue;
            if (maket::score::read (list, fromScore, remarks).failed()) continue;
            musicxml::ReadFacts facts;
            if (musicxml::readFile (file, fromXml, remarks, {}, &facts).failed()) { same = false; told.add (file.getFileName() + ": not read"); continue; }
            ++read;
            // bach writes a tempo with two decimals, so times drift by a few parts in ten thousand: that much is allowed.
            int matched = 0;
            const auto close = [] (double a, double b) { return std::abs (a - b) <= 1.0 + 5.0e-4 * std::max (std::abs (a), std::abs (b)); };
            for (size_t v = 0; v < fromScore.voices.size() && v < fromXml.voices.size(); ++v)
            {
                std::vector<std::vector<bool>> used;
                for (const auto& chord : fromXml.voices[v].chords) used.push_back (std::vector<bool> (chord.notes.size(), false));
                for (const auto& chord : fromScore.voices[v].chords)
                    for (const auto& note : chord.notes)
                    {
                        bool found = false;
                        for (size_t c = 0; c < fromXml.voices[v].chords.size() && ! found; ++c)
                        {
                            const auto& other = fromXml.voices[v].chords[c];
                            if (! close (other.onset, chord.onset)) continue;
                            for (size_t n = 0; n < other.notes.size() && ! found; ++n)
                                if (! used[c][n] && std::abs (other.notes[n].cents - note.cents) < 50.5 && close (other.onset + other.notes[n].duration, chord.onset + note.duration))
                                {
                                    used[c][n] = true;
                                    found = true;
                                }
                        }
                        if (found) ++matched;
                    }
            }
            const bool timed = facts.tempi > 0;
            told.add ("`" + file.getFileNameWithoutExtension().substring (0, 2) + "` " + juce::String ((int) fromXml.voices.size()) + (fromXml.voices.size() == 1 ? " voice, " : " voices, ")
                      + juce::String (fromXml.numNotes()) + " notes (the score: " + juce::String (fromScore.numNotes()) + "), "
                      + (timed ? juce::String (matched) + " of them at the time and with the length the score gives them" : juce::String ("no tempo in the file, so it comes in at a quarter = 120")));
            same = same && fromXml.voices.size() == fromScore.voices.size() && fromXml.numNotes() == fromScore.numNotes() && (! timed || matched == fromScore.numNotes());
        }
        checkRow (read == 5 && same, "bach's own MusicXML of the five examples (the `.musicxml` files beside Joost's scores) comes in with the bars, the tempi and every note where bach's score has them: "
                                     + told.joinIntoString ("; ") + ". bach writes its tempi with two decimals and, in these files, its pitches to the semitone and no glides, so times are held to a "
                                     "few parts in ten thousand and pitches to the semitone. A tie that passes through a grace note is one note, and a grace note tied to the note it leads to is one note that begins before the beat, as in bach");

        // The grace chord of example 3 showed a fault of stage 11a.1: bach writes a level of grace chords with the level's
        // type before the g, and such a chord was read as a chord with a length.
        Llll list;
        Roll roll;
        juce::StringArray remarks;
        maket::score::Facts scoreFacts;
        const bool readScore = maket::readLlllText ("score [ [ [ [ 2 4 ] [ 60 ] ] [ leveltype 1 ] [ 1/4 [ 6000. 100 0 0 ] 0 ] [ [ leveltype 32 ] g [ 1/8 [ 7000. 90 0 0 ] 0 ] ] [ 1/4 [ 7200. 100 0 0 ] 0 ] 0 ] 0 ]", list).wasOk()
                               && maket::score::read (list, roll, remarks, &scoreFacts).wasOk();
        const bool placed = readScore && roll.voices.size() == 1 && roll.voices[0].chords.size() == 3 && near (roll.voices[0].chords[1].onset, 937.5) && near (roll.voices[0].chords[1].notes[0].duration, 62.5)
                            && near (roll.voices[0].chords[2].onset, 1000.0) && near (roll.voices[0].chords[2].notes[0].duration, 1000.0) && scoreFacts.graceChords == 1;
        checkRow (placed, "Repaired on the way (a fault of stage 11a.1 that example 3 showed): bach writes a level of grace chords as `[ [ leveltype 32 ] g [ 1/8 ... ] ]`, the `g` after the level's type, "
                          "and such a chord was read as a chord with a length of its own. It is a grace chord now: an eighth at a quarter = 60 stands 62.5 ms before the note it leads to, and that note is on its beat");
    }

    // --- The engraving library ---
    {
        const auto version = juce::String (maket::engraver::version());
        const auto roll = rollOf ({ "[ 0. [ 6000. 500. 100 0 ] 0 ] [ 500. [ 6250. 500. 100 0 ] 0 ] [ 1000. [ 6400. 1000. 100 0 ] 0 ]" }, "G", "4 4", 1);
        const auto xml = written (roll);
        const auto good = maket::engraver::engrave (xml.toStdString(), fonts.getFullPathName().toStdString());
        const auto svg = juce::String::fromUTF8 (good.svg.c_str());
        const auto noFonts = maket::engraver::engrave (xml.toStdString(), work.getChildFile ("no fonts here").getFullPathName().toStdString());
        const auto noScore = maket::engraver::engrave ("this is no MusicXML", fonts.getFullPathName().toStdString());
        const auto again = maket::engraver::engrave (xml.toStdString(), fonts.getFullPathName().toStdString());
        const std::unique_ptr<juce::XmlElement> parsed (juce::parseXML (svg));
        checkRow (version.startsWith ("6.4.1") && good.ok && parsed != nullptr && parsed->hasTagName ("svg") && countOf (svg, "class=\"note\"") == 3 && countOf (svg, "class=\"accid\"") >= 1
                  && ! noFonts.ok && noFonts.trouble.find ("fonts") != std::string::npos && ! noScore.ok && ! noScore.trouble.empty() && again.ok && countOf (juce::String::fromUTF8 (again.svg.c_str()), "class=\"note\"") == 3,
                  "The engraving library built into Maket is Verovio " + version + ". It turns the MusicXML of a small roll into a picture (SVG, " + juce::String ((int) svg.length())
                  + " characters) with its three notes and the quarter-tone sign; it says so plainly when its music fonts are not found (\"" + juce::String (noFonts.trouble).substring (0, 60)
                  + juce::String::fromUTF8 ("\xe2\x80\xa6\") or when a text is no MusicXML score; asked again after that, it draws the picture again"));
    }

    {
        // The texts of the picture: Maket writes them itself, at the place the picture gives them.
        auto roll = rollOf ({ "[ 0. [ 6000. 1000. 100 0 ] 0 ] [ 1000. [ 6200. 1000. 100 0 ] 0 ]" }, "G", "4 4", 1);
        roll.voices[0].name = "flute";
        bool changed = false;
        dynamics::setText (roll, 0, 0, dynamics::Kind::lyrics, "la", changed);
        dynamics::setText (roll, 0, 1, dynamics::Kind::annotation, "sul tasto", changed);
        const auto engraved = maket::engraver::engrave (written (roll).toStdString(), fonts.getFullPathName().toStdString());
        auto svg = juce::String::fromUTF8 (engraved.svg.c_str());
        const int before = countOf (svg, "<text");
        const auto lines = maket::engravedtext::takeOut (svg);
        juce::StringArray words;
        bool placed = ! lines.empty();
        for (const auto& l : lines)
        {
            words.add (l.words().trim());
            placed = placed && l.x > 0.0f && l.y > 0.0f && ! l.runs.empty() && l.runs[0].size > 4.0f && l.runs[0].size < 60.0f;
        }
        const std::unique_ptr<juce::XmlElement> left (juce::parseXML (svg));
        bool tempoMark = false;     // (the spaces around the = sign are not plain ones)
        for (const auto& word : words) tempoMark = tempoMark || (word.startsWithChar ('*') && word.containsChar ('=') && word.endsWith ("120"));
        checkRow (engraved.ok && before == 4 && lines.size() == 4 && placed && words.contains ("flute") && tempoMark && words.contains ("la") && words.contains ("sul tasto")
                  && ! svg.contains ("<text") && left != nullptr && countOf (svg, "class=\"note\"") == 2,
                  "The texts of the engraved picture (a tempo mark, a voice name, a syllable, words over the staff) are nested pieces of SVG text that the drawing of shapes does not lay out. "
                  "They are taken out of the picture and written by Maket itself, each with its place and size; a sign of the music font, such as the little note of a tempo mark, is "
                  "drawn from the shapes that come with the engraving library's fonts. Of a small roll: " + words.joinIntoString (", ") + " (the star is the note of the tempo mark)");
    }

    // --- Reading ---
    {
        Roll roll;
        musicxml::ReadFacts facts;
        const auto result = musicxml::read (fromMuseScore, roll, {}, &facts);
        const double q = 60000.0 / 90.0;
        const auto notes = notesOf (roll);
        const juce::String wanted = "0/667/6700 667/1000/6900 1667/1000/7050 2625/42/7400 2667/1333/7200 4000/667/7600 4667/2000/6000 4667/2000/6400 5333/1333/5500";
        bool exact = result.wasOk() && roll.voices.size() == 1 && roll.voices[0].chords.size() == 8;
        if (exact)
        {
            const auto& chords = roll.voices[0].chords;
            exact = near (chords[1].onset, q) && near (chords[2].onset, 2.5 * q) && near (chords[2].notes[0].duration, 1.5 * q) && near (chords[3].onset, 4.0 * q - 240000.0 / 90.0 / 64.0)
                    && near (chords[4].onset, 4.0 * q) && near (chords[7].onset, 8.0 * q) && chords[6].notes.size() == 2;
        }
        const bool counted = facts.software == "MuseScore 4.4.2" && facts.parts == 1 && facts.measures == 4 && facts.notes == 9 && facts.tiesJoined == 1 && facts.graceNotes == 1
                             && facts.microtones == 1 && facts.glides == 1 && facts.tempi == 1 && facts.repeats == 1 && facts.lyrics == 2 && facts.leftBehind.contains ("slurs") && near (facts.lengthMs, 10.0 * q);
        checkRow (exact && notes == wanted && counted && roll.voices[0].name == "Flute" && roll.voices[0].clef == "G",
                  "A file as MuseScore writes it (an upbeat, a tempo of 90, two voices in one measure) comes in as a roll of one voice, every note at the time its measure, its place and the "
                  "tempo give it (start/length/pitch): " + notes + ". The upbeat is as long as what stands in it; the two tied notes are one; the grace note takes a 64th before the note it "
                  "leads to; the second voice of the last measure is in the same voice of the roll. Told: " + facts.remark());
        if (! (exact && notes == wanted && counted)) line ("| (got: " + (result.wasOk() ? notes : result.getErrorMessage()) + " / exact " + juce::String ((int) exact) + " counted " + juce::String ((int) counted) + " / " + facts.remark() + ") | |");

        // What else came with the notes.
        const bool glide = result.wasOk() && roll.voices[0].chords.size() == 8 && roll.voices[0].chords[4].notes[0].breakpoints.size() == 2
                           && near (roll.voices[0].chords[4].notes[0].breakpoints[1].cents, 400.0) && near (roll.voices[0].chords[4].notes[0].breakpoints[1].position, 1.0)
                           && roll.numNotesWithBreakpoints() == 1;
        const auto dyn0 = dynamics::textOf (roll, 0, 0, dynamics::Kind::dynamics), dyn4 = dynamics::textOf (roll, 0, 4, dynamics::Kind::dynamics), dyn5 = dynamics::textOf (roll, 0, 5, dynamics::Kind::dynamics);
        const auto lyrics = dynamics::textOf (roll, 0, 0, dynamics::Kind::lyrics) + " " + dynamics::textOf (roll, 0, 1, dynamics::Kind::lyrics);
        const int soft = result.wasOk() ? roll.voices[0].chords[0].notes[0].velocity : 0, loud = result.wasOk() && roll.voices[0].chords.size() == 8 ? roll.voices[0].chords[5].notes[0].velocity : 0;
        const auto spelled = result.wasOk() && roll.voices[0].chords.size() == 8 ? roll.voices[0].chords[2].notes[0].pitchName : juce::String();
        const auto markers = markersOf (roll);
        checkRow (glide && dyn0 == "p" && dyn4 == "| <" && dyn5 == "f" && lyrics == "la- la" && soft < loud && facts.marks == 3
                  && markers == "0 timesig 3 4, 0 tempo 1/4 90, 667 barline, 2667 barline, 4667 barline, 6667 barline",
                  "With the notes: the glissando is a glide to the pitch of the note it leads to (400 cents up); the dynamics are in the dynamics slot (`" + dyn0 + "`, a crescendo from the "
                  "note where the hairpin begins `" + dyn4 + "`, `" + dyn5 + "`) and set the velocities (" + juce::String (soft) + " under p, " + juce::String (loud) + " under f); the lyrics are in the lyrics slot (`"
                  + lyrics + "`); the bars and the tempo are markers, so that the roll shows them and a later quantize finds them: " + markers);
        if (! (glide && dyn0 == "p" && dyn4 == "| <" && dyn5 == "f" && lyrics == "la- la" && soft < loud && facts.marks == 3))
            line ("| (got: glide " + juce::String ((int) glide) + " dynamics `" + dyn0 + "` `" + dyn4 + "` `" + dyn5 + "` lyrics `" + lyrics + "` velocities " + juce::String (soft) + " " + juce::String (loud) + " marks " + juce::String (facts.marks) + " name " + spelled + ") | |");
    }
    {
        Roll roll;
        musicxml::ReadFacts facts;
        const auto result = musicxml::read (juce::String::fromUTF8 (fromDorico), roll, {}, &facts);
        const auto clarinet = notesOf (roll, 0), piano = notesOf (roll, 1);
        const auto markers = markersOf (roll);
        const bool ok = result.wasOk() && roll.voices.size() == 2 && clarinet == "0/1000/7200 1000/1000/7500" && piano == "0/2000/4800 0/2000/6400 0/2000/6700 2000/1500/6500"
                        && roll.voices[0].name == "Clarinet (B Flat)" && roll.voices[0].clef == "G" && roll.voices[1].clef == "FG" && roll.voices[1].chords.size() == 2
                        && facts.software.startsWith ("Dorico") && facts.transposed == 1 && facts.tempi == 2 && facts.leftBehind.contains ("slurs") && facts.leftBehind.contains ("articulations")
                        && markers == "0 timesig 6 8, 0 tempo 3/8 60, 2000 barline, 2000 tempo 1/4 120, 3500 barline"
                        && dynamics::textOf (roll, 1, 1, dynamics::Kind::annotation) == juce::String::fromUTF8 ("poco pi\xc3\xb9 mosso");
        checkRow (ok, "A file as Dorico writes it comes in with a voice for each part. The clarinet in B flat, written a tone above what sounds, is brought to sounding pitch: " + clarinet
                      + ". The piano's two staves are one voice with the clef FG, the left hand (written after a `backup`) in the chord of the right: " + piano
                      + ". A tempo counted in dotted quarters (60) lasts 2000 ms a bar of 6/8; the second tempo, which stands in the piano part, counts for both. Words over the staff are kept "
                      "as the annotation. Markers: " + markers + ". Told: " + facts.remark());
        if (! ok) line ("| (got: " + (result.wasOk() ? clarinet + " // " + piano + " // " + markers + " // " + roll.voices[(size_t) juce::jmin (1, (int) roll.voices.size() - 1)].clef : result.getErrorMessage()) + ") | |");
    }
    {
        // A written pitch keeps its letter: C sharp and D flat are the same key, and both are told apart after reading.
        const juce::String text = "<score-partwise version=\"4.0\"><part-list><score-part id=\"P1\"><part-name>x</part-name></score-part></part-list><part id=\"P1\"><measure number=\"1\">"
                                  "<attributes><divisions>1</divisions><time><beats>4</beats><beat-type>4</beat-type></time></attributes>"
                                  "<note><pitch><step>C</step><alter>1</alter><octave>4</octave></pitch><duration>1</duration></note>"
                                  "<note><pitch><step>D</step><alter>-1</alter><octave>4</octave></pitch><duration>1</duration></note>"
                                  "<note><pitch><step>F</step><alter>0.5</alter><octave>4</octave></pitch><duration>1</duration></note>"
                                  "<note><pitch><step>B</step><alter>-1.5</alter><octave>3</octave></pitch><duration>1</duration></note>"
                                  "</measure></part></score-partwise>";
        Roll roll;
        musicxml::ReadFacts facts;
        const bool read = musicxml::read (text, roll, {}, &facts).wasOk();
        juce::StringArray names;
        if (read) for (const auto& chord : roll.voices[0].chords) names.add (chord.notes[0].pitchName.isEmpty() ? juce::String ("-") : chord.notes[0].pitchName);
        // Written again, the letters are the file's.
        quantize::Result r;
        const bool quantized = read && quantize::quantize (roll, {}, r).wasOk();
        musicxml::WriteOptions options;
        options.date = false;
        const auto xml = quantized ? musicxml::write (roll, r, options) : juce::String();
        const bool letters = noteXml (xml, 0).contains ("<step>C</step><alter>1</alter>") && noteXml (xml, 1).contains ("<step>D</step><alter>-1</alter>") && noteXml (xml, 1).contains ("<accidental>flat</accidental>")
                             && noteXml (xml, 3).contains ("<step>B</step><alter>-1.5</alter>") && noteXml (xml, 3).contains ("<accidental>three-quarters-flat</accidental>");
        checkRow (read && notesOf (roll) == "0/500/6100 500/500/6100 1000/500/6550 1500/500/5750" && facts.microtones == 2 && facts.tempi == 0 && letters
                  && markersOf (roll) == "0 timesig 4 4, 2000 barline",
                  "A note keeps the letter the file wrote it with: C sharp and D flat are the same pitch (6100) and stay C sharp and D flat (kept names: " + names.joinIntoString (" ")
                  + "; written again as MusicXML they have the file's letters, B three quarter tones flat among them). A file without a tempo plays at a quarter = 120, as notation programs do");
    }
    {
        // Compressed, through the door every file of Maket comes in by; and what is refused.
        const auto plain = work.getChildFile ("from MuseScore.musicxml");
        plain.replaceWithText (fromMuseScore);
        const auto compressed = work.getChildFile ("from MuseScore.mxl");
        compressed.deleteFile();
        {
            const juce::String container = "<?xml version=\"1.0\" encoding=\"UTF-8\"?><container><rootfiles><rootfile full-path=\"score.xml\" media-type=\"application/vnd.recordare.musicxml+xml\"/></rootfiles></container>";
            juce::ZipFile::Builder builder;
            builder.addEntry (std::make_unique<juce::MemoryInputStream> (container.toRawUTF8(), container.getNumBytesAsUTF8(), true), 9, "META-INF/container.xml", juce::Time::getCurrentTime());
            const juce::String score (fromMuseScore);
            builder.addEntry (std::make_unique<juce::MemoryInputStream> (score.toRawUTF8(), score.getNumBytesAsUTF8(), true), 9, "score.xml", juce::Time::getCurrentTime());
            juce::FileOutputStream out (compressed);
            if (out.openedOk()) builder.writeToStream (out, nullptr);
        }
        const auto asXml = work.getChildFile ("a score.xml");
        asXml.replaceWithText (fromMuseScore);
        const auto otherXml = work.getChildFile ("something else.xml");
        otherXml.replaceWithText ("<?xml version=\"1.0\"?><plist><dict/></plist>");
        Roll a, b, c;
        juce::StringArray ra, rb, rc;
        const bool readA = maket::readRollFile (plain, a, ra, maket::RollFileOptions()).wasOk();
        const bool readB = maket::readRollFile (compressed, b, rb, maket::RollFileOptions()).wasOk();
        const bool readC = maket::readRollFile (asXml, c, rc, maket::RollFileOptions()).wasOk();
        Roll none;
        const auto timewise = musicxml::read ("<score-timewise version=\"4.0\"><measure number=\"1\"/></score-timewise>", none);
        const auto broken = musicxml::read ("<score-partwise><part-list>", none);
        const auto empty = musicxml::read ("<score-partwise version=\"4.0\"><part-list><score-part id=\"P1\"><part-name>x</part-name></score-part></part-list><part id=\"P1\"><measure number=\"1\">"
                                           "<note><rest/><duration>4</duration></note></measure></part></score-partwise>", none);
        checkRow (readA && readB && readC && notesOf (a) == notesOf (b) && notesOf (a) == notesOf (c) && a.numNotes() == 9 && ra.size() == 1 && ra[0].startsWith ("A MusicXML file from MuseScore 4.4.2")
                  && maket::kindOfRollFile (plain) == maket::RollFileKind::musicXml && maket::kindOfRollFile (compressed) == maket::RollFileKind::musicXml
                  && maket::kindOfRollFile (asXml) == maket::RollFileKind::musicXml && maket::kindOfRollFile (otherXml) == maket::RollFileKind::bachText
                  && maket::inWords (maket::RollFileKind::musicXml) == "a MusicXML file" && maket::rollFilePattern().endsWith ("*.musicxml;*.mxl;*.xml")
                  && timewise.failed() && timewise.getErrorMessage().contains ("score-timewise") && broken.failed() && empty.failed() && empty.getErrorMessage().contains ("no notes"),
                  "MusicXML files come in by the door of every other kind of file (the library's Import, File > Open, a project's update from file): a plain file (`.musicxml`), a compressed one "
                  "(`.mxl`) and one with the ending `.xml` that holds a score give the same roll; another `.xml` file is not taken for one. A score written measure by measure "
                  "(score-timewise), a broken file and a file without notes are refused with a sentence that says why");
        plain.deleteFile();
        compressed.deleteFile();
        asXml.deleteFile();
        otherXml.deleteFile();
    }
    line();
}
