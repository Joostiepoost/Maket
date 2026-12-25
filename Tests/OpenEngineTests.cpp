// OpenEngineTests.cpp — stage 15c: a voice on the open engine sends every note as one OSC message.
//
// What is checked here is everything up to the network and one step into it: the list a note becomes, the
// message that list becomes, what a project keeps for an instrument, which notes a pass holds and when, and that
// the send thread hands each to its own place, where a listener inside the test program reads it. What Max and
// bach make of the messages is tried by hand, with the patch in the folder Max.

#include "TestReport.h"
#include "../Source/Engine/OpenEngine.h"
#include "../Source/Engine/Playing.h"
#include "../Source/Engine/SurfaceNotes.h"
#include "../Source/Engine/Transport.h"
#include "../Source/Formats/LlllText.h"
#include "../Source/Model/Project.h"
#include "../Source/Model/RollEdit.h"
#include "../Source/Model/SlotPlan.h"
#include "../Source/Model/Surface.h"

#include <cmath>
#include <limits>

using namespace testreport;
using maket::Llll;
using maket::OscMessage;
using maket::PlayOpen;
using maket::Roll;
using maket::playing::VoiceEngine;
namespace openEngine = maket::openEngine;

namespace
{
    const double forever = std::numeric_limits<double>::max();

    Llll listed (const juce::String& text)
    {
        Llll list;
        maket::readLlllText (text, list);
        return list;
    }

    void setSlot (maket::Note& note, int number, const juce::String& content)
    {
        for (auto& s : note.slots)
            if (s.number == number) { s.content = listed (content); return; }
        note.slots.push_back ({ number, listed (content) });
        std::stable_sort (note.slots.begin(), note.slots.end(), [] (const maket::SlotValue& a, const maket::SlotValue& b) { return a.number < b.number; });
    }

    /** A message's list on one line, or why there is none. */
    juce::String lineOf (const OscMessage& message)
    {
        Llll list;
        return openEngine::listOf (message, list) ? list.toLine() : juce::String ("(brackets do not close)");
    }

    /** Reads what arrives at a listener until nothing has come for `quiet` ms. */
    std::vector<OscMessage> heardAt (juce::DatagramSocket& listener, int quiet)
    {
        std::vector<OscMessage> heard;
        std::vector<juce::uint8> buffer (20000);
        while (listener.waitUntilReady (true, quiet) == 1)
        {
            const int size = listener.read (buffer.data(), (int) buffer.size(), false);
            OscMessage message;
            if (size > 0 && OscMessage::decode (buffer.data(), (size_t) size, message)) heard.push_back (std::move (message));
        }
        return heard;
    }

    /** The onset of the note a message holds (the first number inside its first bracket). */
    double onsetIn (const OscMessage& message)
    {
        Llll list;
        if (! openEngine::listOf (message, list) || list.size() < 4 || ! list[3].isList() || list[3].size() < 1) return -1.0;
        return list[3][0].value;
    }
}

void testOpenEngine (const juce::File& work, const juce::File& temp)
{
    line();
    line ("## 71. The open engine: every note as one OSC message (stage 15c)");
    line();
    line ("A voice on the open engine is played by a patch of one's own. Maket sends every note at its moment as one OSC message, to the address its instrument "
          "has in the project, in the form bach.roll gives a note when it plays: `note`, the voice number, the channel, then in brackets the onset, the note with "
          "all it has, and the chord's flags. These rows check the list, the message, what the project keeps, which notes a play holds, and that each reaches "
          "its own place on this computer. What Max makes of them is tried by hand.");
    line();
    line ("| Check | Passed |");
    line ("|---|---|");

    // --- The list and the message ---
    {
        maket::Chord chord;
        chord.onset = 1000.0;
        maket::Note note;
        note.cents = 6050.0;
        note.pitchName = "C5";          // (a name the file gave for another pitch is not what is sent)
        note.duration = 2000.0;
        note.velocity = 90;
        note.breakpoints = { { 0.0, 0.0, 0.0, false, 0 }, { 1.0, 200.0, 0.5, false, 0 } };
        setSlot (note, 1, "pizz");
        setSlot (note, 2, "[ 0. 0.2 0. ] [ 2000. 0.8 0. ]");
        setSlot (note, 4, "[ grain 12 1/4 ] C5");
        chord.notes.push_back (note);
        const auto list = openEngine::playoutList (chord, chord.notes[0], 3, 7, chord.onset);
        const auto expected = listed ("note 3 7 [ 1000. [ 6050. 2000. 90 [ breakpoints [ 0. 0. 0. ] [ 1. 200. 0.5 ] ] "
                                      "[ slots [ 1 pizz ] [ 2 [ 0. 0.2 0. ] [ 2000. 0.8 0. ] ] [ 4 [ grain 12 1/4 ] C5 ] ] 0 ] 0 ]");
        const bool same = Llll::sameContent (list, expected, 1.0e-9);
        checkRow (same && list.size() == 4 && list[0].isSymbol ("note") && list[3][1][0].kind == Llll::Kind::real,
                  "A note becomes the list bach.roll gives when it plays: note, the voice number, the channel, then the onset, the note (pitch in cents, duration, "
                  "velocity, the glide, every slot with its number, its flags) and the chord's flags");
        if (! same) line ("| (got: " + list.toLine() + ") | |");

        // The message: one argument per word, each bracket a text of its own.
        const auto message = openEngine::messageOf ("/maket/note", list);
        int brackets = 0, texts = 0, wholes = 0, reals = 0;
        for (const auto& a : message.arguments)
        {
            if (a.kind == maket::OscArgument::Kind::integer) ++wholes;
            else if (a.kind == maket::OscArgument::Kind::real) ++reals;
            else if (a.text == "[" || a.text == "]") ++brackets;
            else ++texts;
        }
        Llll back;
        const bool read = openEngine::listOf (message, back);
        OscMessage decoded;
        const auto bytes = message.encode();
        const bool travels = OscMessage::decode (bytes.getData(), bytes.getSize(), decoded) && decoded == message;
        // (55 arguments: 12 pairs of brackets; note, breakpoints, slots, pizz, grain and the fraction 1/4 as texts; the pitch name C5 in slot 4 is a
        // pitch to bach and travels as its cents; the numbers are 32-bit.)
        bool ok = message.address == "/maket/note" && message.arguments.size() == 55 && brackets == 24 && texts == 6 && wholes == 9 && reals == 16
                  && message.arguments[0].text == "note" && message.arguments[3].text == "["
                  && read && Llll::sameContent (back, expected, 1.0e-4) && travels;
        // Names bach would take for something else as an atom get a backtick; an empty name is two quotes; a text with spaces is one argument.
        Llll odd;
        odd.items.push_back (Llll::makeSymbol ("12"));
        odd.items.push_back (Llll::makeSymbol ("C5"));
        odd.items.push_back (Llll::makeSymbol ("[x]"));
        odd.items.push_back (Llll::makeSymbol ("nil"));
        odd.items.push_back (Llll::makeSymbol (""));
        odd.items.push_back (Llll::makeSymbol ("two words"));
        odd.items.push_back (Llll::makeSymbol ("`tick"));
        odd.items.push_back (Llll::makeInteger (5000000000LL));
        const auto oddMessage = openEngine::messageOf ("", odd);
        juce::StringArray sent;
        for (const auto& a : oddMessage.arguments) sent.add (a.kind == maket::OscArgument::Kind::text ? a.text : juce::String ("(number)"));
        Llll oddBack;
        ok = ok && oddMessage.address == "/maket/note"
                && sent == juce::StringArray { "`12", "`C5", "`[x]", "`nil", "\"\"", "two words", "``tick", "(number)" }
                && openEngine::listOf (oddMessage, oddBack) && oddBack.size() == 8 && oddBack[0].isSymbol ("12") && oddBack[1].isSymbol ("C5") && oddBack[2].isSymbol ("[x]")
                && oddBack[4].isSymbol ("") && oddBack[5].isSymbol ("two words") && oddBack[6].isSymbol ("`tick");
        Llll broken;
        ok = ok && ! openEngine::listOf (OscMessage ("/maket/note").addText ("[").addInteger (1), broken)
                && ! openEngine::listOf (OscMessage ("/maket/note").addInteger (1).addText ("]"), broken);
        checkRow (ok, "The list travels as one OSC message: every word an argument of its own (a number as a number, a name as a text), every bracket a text of its own, "
                      "so that Max hands bach's objects the list as they read it; a name bach would take for a number, a pitch or a bracket gets its backtick, a text "
                      "with spaces stays one argument, and the message read back gives the same list (" + juce::String ((int) bytes.getSize()) + " bytes for this note)");
        if (! ok) line ("| (got: " + juce::String ((int) message.arguments.size()) + " arguments, " + juce::String (brackets) + " brackets, " + juce::String (texts) + " texts, "
                        + juce::String (wholes) + " whole, " + juce::String (reals) + " real; back: " + lineOf (message) + "; odd: " + sent.joinIntoString (" | ") + ") | |");
    }

    // --- The project: an address per instrument ---
    const auto folder = work.getChildFile ("Project with open instruments");
    folder.deleteRecursively();
    maket::Project project;
    juce::String id;
    Roll roll;
    juce::StringArray remarks;
    const bool made = maket::Project::create (folder, 48000.0, 442.0, project).wasOk()
                      && project.addSlot (7, "spread", "function").wasOk()
                      && project.newRoll ("Patches", { { "grains", "G" }, { "filter", "G" }, { "flute", "G" }, { "later", "G" } }, VoiceEngine::open, id).wasOk()
                      && project.loadRoll (id, roll, remarks).wasOk();
    maket::slots::setEngine (roll, 2, VoiceEngine::conTimbre, true);
    PlayOpen grains, filter;
    {
        // grains: four notes, the second long with a glide and curves; filter: two notes; flute (conTimbre): one; later: one, no address.
        maket::edit::insertChord (roll, 0, 0.0, 6000.0, 500.0, 90);
        maket::edit::insertChord (roll, 0, 1000.0, 6200.0, 4000.0, 80);
        maket::edit::insertChord (roll, 0, 6000.0, 6400.0, 500.0, 70);
        maket::edit::insertChord (roll, 0, 7000.0, 6500.0, 500.0, 60);
        maket::edit::insertChord (roll, 1, 500.0, 4800.0, 500.0, 100);
        maket::edit::insertChord (roll, 1, 6500.0, 5000.0, 500.0, 100);
        maket::edit::insertChord (roll, 2, 0.0, 7200.0, 500.0, 80);
        maket::edit::insertChord (roll, 3, 0.0, 7900.0, 500.0, 80);
        auto& longNote = roll.voices[0].chords[1].notes[0];
        longNote.breakpoints = { { 0.0, 0.0, 0.0, false, 0 }, { 1.0, 400.0, 0.0, false, 0 } };
        setSlot (longNote, 1, "cloud");
        setSlot (longNote, 2, "[ 0. 0. 0. ] [ 4000. 1. 0. ]");
        setSlot (longNote, 4, "[ 100 0.5 ] [ 3000 0.25 ]");         // an llll that looks like a curve, and is none
        setSlot (longNote, 7, "[ 0. 0.5 0. ] [ 1000. 1. 0. ] [ 3000. 0. 0. ]");
        setSlot (roll.voices[2].chords[0].notes[0], 2, "[ 0. 0.5 0. ] [ 500. 0.5 0. ]");
        setSlot (roll.voices[0].chords[0].notes[0], 2, "[ 0. 0.5 0. ] [ 500. 0.5 0. ]");

        bool ok = made && project.saveRoll (id, roll).wasOk();
        int open = 0;
        for (const auto& i : project.getInstruments()) open += i.engine == VoiceEngine::open ? 1 : 0;
        // No address at first: nothing plays; each has the voice number no other has, in the order they came.
        const auto listedNow = project.getInstruments();
        const auto find = [&] (const juce::String& name) { for (const auto& i : project.getInstruments()) if (i.name == name && i.engine == VoiceEngine::open) return i.open; return PlayOpen(); };
        ok = ok && open == 3 && project.openDestinations().empty() && find ("grains").voice == 1 && find ("filter").voice == 2 && find ("later").voice == 3
                && ! find ("grains").isSet() && find ("grains").address == "/maket/note" && find ("grains").channel == 7;
        grains.host = "127.0.0.1"; grains.port = 46010; grains.address = "/maket/note"; grains.voice = 1; grains.channel = 7; grains.delay = 0.0;
        filter = grains; filter.port = 46011; filter.address = "/filter"; filter.voice = 5; filter.channel = 8; filter.delay = 150.0;
        auto bad = grains;
        const auto refused = [&] (PlayOpen to) { return project.setInstrumentOpen ("grains", to).failed(); };
        bad = grains; bad.host = "my mac";      ok = ok && refused (bad);
        bad = grains; bad.host = "";            ok = ok && refused (bad);
        bad = grains; bad.port = 0;             ok = ok && refused (bad);
        bad = grains; bad.port = 70000;         ok = ok && refused (bad);
        bad = grains; bad.address = "/a b";     ok = ok && refused (bad);
        bad = grains; bad.voice = 0;            ok = ok && refused (bad);
        bad = grains; bad.channel = 17;         ok = ok && refused (bad);
        bad = grains; bad.delay = 6000.0;       ok = ok && refused (bad);
        bad = grains; bad.delay = -150.0;       ok = ok && refused (bad);
        ok = ok && project.setInstrumentOpen ("flute", grains).failed() && project.setInstrumentOpen ("nobody", grains).failed()        // on conTimbre; not there
                && project.openDestinations().empty();
        auto plain = grains;
        plain.address = "";                     // (no address named: the standard one)
        ok = ok && project.setInstrumentOpen ("grains", plain).wasOk() && project.setInstrumentOpen ("filter", filter).wasOk();
        const auto destinations = project.openDestinations();
        ok = ok && destinations.size() == 2 && destinations.at ("grains") == grains && destinations.at ("filter") == filter
                && find ("later").voice == 2;           // (5 and 1 are taken; the first that no other has)
        // Kept in the project's file, read again; the address taken away and given back.
        maket::Project again;
        juce::StringArray said;
        ok = ok && maket::Project::open (folder, again, said).wasOk() && again.openDestinations() == destinations
                && again.clearInstrumentOpen ("filter").wasOk() && again.openDestinations().size() == 1;
        bool kept = false;
        for (const auto& i : again.getInstruments()) kept = kept || (i.name == "filter" && i.engine == VoiceEngine::open && ! i.open.isSet() && i.open.address == "/filter" && i.open.voice == 5 && juce::approximatelyEqual (i.open.delay, 150.0));
        ok = ok && kept && again.setInstrumentOpen ("filter", filter).wasOk() && again.openDestinations() == destinations;
        checkRow (ok, "An instrument on the open engine has an address of its own in the project: a computer, a port, the address of the message, the voice number and "
                      "the channel a note carries, and a delay; without one it is silent. What cannot be is refused (a host with a space, a port of 0 or 70000, an "
                      "address with a space, voice 0, channel 17, a delay of 6000 or -150 ms, an instrument on another engine); an instrument that has no voice number "
                      "yet shows the first one no other has; all of it is kept in the project's file, and taking the address away leaves the rest");
    }
    const auto destinations = project.openDestinations();

    // --- What a play holds ---
    maket::NoteBlock whole;
    whole.roll = std::make_shared<Roll> (roll);
    whole.length = 1.0e15;
    whole.engines = maket::slots::enginesOf (roll);
    {
        const auto surface = maket::rollOfNoteBlocks ({ whole }, project.getVoices(), {}, {}, {}, destinations);
        const auto prepared = maket::playing::prepare (surface.roll, surface.engines);
        const auto notes = openEngine::notesForPass (prepared.open, 0.0, forever);
        juce::StringArray places;
        for (const auto& n : notes) places.add (juce::String (juce::roundToInt (n.time)) + "+" + juce::String (juce::roundToInt (n.delay)) + " " + juce::String (n.port) + " " + n.message.address);
        // In the order they leave: the filter's notes 150 ms after their moment.
        bool ok = surface.openNotes == 6 && surface.withoutAddress == juce::StringArray { "later" } && surface.conTimbreNotes == 1
                  && places == juce::StringArray { "0+0 46010 /maket/note", "500+150 46011 /filter", "1000+0 46010 /maket/note", "6000+0 46010 /maket/note",
                                                   "6500+150 46011 /filter", "7000+0 46010 /maket/note" };
        // What the note holds is sent as the roll keeps it: the level from 0 to 1 (the conTimbre voice's goes to 0 to 127), the llll as it is.
        const auto first = notes.empty() ? juce::String() : lineOf (notes[0].message);
        const auto second = notes.size() > 2 ? lineOf (notes[2].message) : juce::String();
        Llll firstList, secondList, filterList;
        if (notes.size() > 2) { openEngine::listOf (notes[0].message, firstList); openEngine::listOf (notes[2].message, secondList); openEngine::listOf (notes[1].message, filterList); }
        ok = ok && notes.size() == 6
                && Llll::sameContent (firstList, listed ("note 1 7 [ 0. [ 6000. 500. 90 [ slots [ 2 [ 0. 0.5 0. ] [ 500. 0.5 0. ] ] ] 0 ] 0 ]"), 1.0e-4)
                && Llll::sameContent (secondList, listed ("note 1 7 [ 1000. [ 6200. 4000. 80 [ breakpoints [ 0. 0. 0. ] [ 1. 400. 0. ] ] [ slots [ 1 cloud ] [ 2 [ 0. 0. 0. ] [ 4000. 1. 0. ] ] "
                                                          "[ 4 [ 100 0.5 ] [ 3000 0.25 ] ] [ 7 [ 0. 0.5 0. ] [ 1000. 1. 0. ] [ 3000. 0. 0. ] ] ] 0 ] 0 ]"), 1.0e-4)
                && Llll::sameContent (filterList, listed ("note 5 8 [ 500. [ 4800. 500. 100 0 ] 0 ]"), 1.0e-4);
        double fluteLevel = 0.0;
        for (const auto& voice : prepared.conTimbre.voices)
            for (const auto& chord : voice.chords)
                if (const auto* slot = chord.notes[0].slot (2); slot != nullptr && slot->content.size() > 0) fluteLevel = slot->content[0][1].value;
        ok = ok && std::abs (fluteLevel - 63.5) < 1.0e-6;
        checkRow (ok, "A play holds one message for every note of a voice on the open engine whose instrument has an address, each for its instrument's own place, with "
                      "its voice number and channel, in the order they leave; a voice whose instrument has none is named and stays silent. A note is sent as its "
                      "snippet keeps it: its level from 0 to 1 where conTimbre's goes to 0 to 127, an llll as it stands");
        if (! ok) line ("| (got: " + places.joinIntoString ("; ") + " / " + first + " / " + second + " / flute " + juce::String (fluteLevel) + ", without: " + surface.withoutAddress.joinIntoString (", ") + ") | |");
    }

    // --- From the middle, and to the end of a loop ---
    {
        const auto surface = maket::rollOfNoteBlocks ({ whole }, project.getVoices(), {}, {}, {}, destinations);
        const auto prepared = maket::playing::prepare (surface.roll, surface.engines);
        const auto notes = openEngine::notesForPass (prepared.open, 2000.0, 4000.0);
        // The long note (1000 to 5000, a glide of 400 cents, a level from 0 to 1 over its length, a lane) entered a quarter in and ended three quarters in.
        Llll got;
        const bool one = notes.size() == 1 && openEngine::listOf (notes[0].message, got) && juce::approximatelyEqual (notes[0].time, 2000.0);
        const auto expected = listed ("note 1 7 [ 2000. [ 6300. 2000. 80 [ breakpoints [ 0. 0. 0. ] [ 1. 200. 0. ] ] [ slots [ 1 cloud ] [ 2 [ 0. 0.25 0. ] [ 2000. 0.75 0. ] ] "
                                      "[ 4 [ 100 0.5 ] [ 3000 0.25 ] ] [ 7 [ 0. 1. 0. ] [ 2000. 0. 0. ] ] ] 0 ] 0 ]");
        bool ok = one && Llll::sameContent (got, expected, 1.0e-4);
        // On the surface: a block that begins 1500 ms into its snippet and is 1000 long, at 10 seconds, and the same block twice as slow.
        maket::NoteBlock part = whole, slow = whole;
        part.start = 10000.0; part.offset = 1500.0; part.length = 1000.0;
        slow.start = 20000.0; slow.offset = 1500.0; slow.length = 2000.0; slow.scale = 2.0;
        const auto two = maket::rollOfNoteBlocks ({ part, slow }, project.getVoices(), {}, {}, {}, destinations);
        const auto twoNotes = openEngine::notesForPass (maket::playing::prepare (two.roll, two.engines).open, 0.0, forever);
        Llll partList, slowList;
        ok = ok && twoNotes.size() == 2 && openEngine::listOf (twoNotes[0].message, partList) && openEngine::listOf (twoNotes[1].message, slowList)
                && Llll::sameContent (partList, listed ("note 1 7 [ 10000. [ 6250. 1000. 80 [ breakpoints [ 0. 0. 0. ] [ 1. 100. 0. ] ] [ slots [ 1 cloud ] [ 2 [ 0. 0.125 0. ] [ 1000. 0.375 0. ] ] "
                                                        "[ 4 [ 100 0.5 ] [ 3000 0.25 ] ] [ 7 [ 0. 0.75 0. ] [ 500. 1. 0. ] [ 1000. 0.75 0. ] ] ] 0 ] 0 ]"), 1.0e-4)
                // Twice as slow: the same part of the note over twice the time, its curves stretched with it.
                && Llll::sameContent (slowList, listed ("note 1 7 [ 20000. [ 6250. 2000. 80 [ breakpoints [ 0. 0. 0. ] [ 1. 100. 0. ] ] [ slots [ 1 cloud ] [ 2 [ 0. 0.125 0. ] [ 2000. 0.375 0. ] ] "
                                                        "[ 4 [ 100 0.5 ] [ 3000 0.25 ] ] [ 7 [ 0. 0.75 0. ] [ 1000. 1. 0. ] [ 2000. 0.75 0. ] ] ] 0 ] 0 ]"), 1.0e-4);
        // Muted and solo are judged as for every engine.
        Roll muted = roll;
        muted.voices[0].chords[0].notes[0].flags |= maket::flagMuted;
        muted.voices[1].flags |= maket::flagMuted;
        maket::NoteBlock quiet = whole;
        quiet.roll = std::make_shared<Roll> (muted);
        const auto mutedRoll = maket::rollOfNoteBlocks ({ quiet }, project.getVoices(), {}, {}, {}, destinations);
        ok = ok && openEngine::notesForPass (maket::playing::prepare (mutedRoll.roll, mutedRoll.engines).open, 0.0, forever).size() == 3;
        checkRow (ok, "Play from the middle sends a note that sounds there at once, with what is left of it: its pitch where the glide has come, the rest of the glide, "
                      "and every curve going on from the value it has there; a note that sounds at the end of a loop or of a block ends there, its curves at the value "
                      "they have there. A text and an llll stay whole. A block that plays twice as slow sends the note twice as long, its curves with it; what is "
                      "muted is not sent");
        if (! ok) line ("| (got " + juce::String ((int) notes.size()) + ": " + (notes.empty() ? juce::String() : lineOf (notes[0].message)) + " / "
                        + (twoNotes.size() == 2 ? lineOf (twoNotes[0].message) + " / " + lineOf (twoNotes[1].message) : juce::String ((int) twoNotes.size())) + ") | |");
    }

    // --- The transport: the passes of a loop, a note too large, a roll outside a project ---
    {
        maket::OscScheduler osc;
        maket::Transport transport (osc, 31);
        transport.setRoll (roll);
        transport.setEngines (maket::slots::enginesOf (roll));
        transport.setVoiceTable (project.getVoices());
        transport.setOpenDestinations (destinations);
        transport.setLoop (900.0, 2000.0);
        transport.setLoopOn (true);
        const auto first = transport.nextPass (nullptr, 0.0, 0.0);
        const auto second = transport.nextPass (&first, 900.0, 2000.0);
        // The first pass: 0 to 2000 (three notes, the long one cut at 2000). Every later one 900 to 2000: the long note of 1000, and the filter's note
        // of 500 to 1000, which sounds at 900 and is sent there with its last 100 ms (it leaves after the other: 900 and its delay of 150).
        bool ok = first.open.size() == 3 && second.open.size() == 2 && juce::approximatelyEqual (second.open[0].time, 1000.0)
                  && lineOf (second.open[0].message).contains ("6200.") && juce::approximatelyEqual (second.open[1].time, 900.0)
                  && lineOf (second.open[1].message).startsWith ("[ note 5 8 [ 900.000000 [ 4800.000000 100.000000")
                  && transport.voicesWithoutAddress() == juce::StringArray { "later" };

        // A note that holds too much for one packet is left out and counted; the others go.
        Roll heavy = roll;
        juce::String curve;
        for (int i = 0; i < 2000; ++i) curve << "[ " << i << ". 0.5 0. ] ";
        setSlot (heavy.voices[0].chords[0].notes[0], 7, curve);
        maket::Transport other (osc, 32);
        other.setRoll (heavy);
        other.setEngines (maket::slots::enginesOf (heavy));
        other.setVoiceTable (project.getVoices());
        other.setOpenDestinations (destinations);
        const auto pass = other.nextPass (nullptr, 0.0, 0.0);
        ok = ok && pass.open.size() == 5 && pass.tooLarge == 1;

        // Outside a project a voice on the open engine has no address: it is named, and a roll of such voices alone does not play.
        Roll alone = roll;
        alone.voices.erase (alone.voices.begin() + 2);
        maket::Transport bare (osc, 33);
        bare.setRoll (alone);
        bare.setEngines (maket::slots::enginesOf (alone));
        juce::String problem;
        const bool played = bare.play (0.0, 442.0, problem);
        if (played) bare.stop();
        ok = ok && ! played && problem.startsWith ("Nothing plays") && bare.voicesWithoutAddress() == juce::StringArray { "grains", "filter", "later" };
        checkRow (ok, "Round a loop every pass holds the notes of the loop anew, and a note that sounds where the loop begins with what is left of it. A note that holds more than fits in one message (9000 bytes: here a curve of 2000 points) is "
                      "left out and counted, the others go. A roll outside a project has no addresses: its voices on the open engine are named, and when nothing else "
                      "plays the play is refused with the reason");
        if (! ok) line ("| (got: " + juce::String ((int) first.open.size()) + ", " + juce::String ((int) second.open.size()) + "; heavy " + juce::String ((int) pass.open.size()) + " and "
                        + juce::String (pass.tooLarge) + "; alone: " + problem + " / " + bare.voicesWithoutAddress().joinIntoString (", ") + ") | |");
    }

    // --- On the network of this computer: each to its own place, at its moment; Stop ---
    {
        juce::DatagramSocket atGrains (false), atFilter (false);
        const bool listening = atGrains.bindToPort (0, "127.0.0.1") && atFilter.bindToPort (0, "127.0.0.1");
        auto here = destinations;
        here["grains"].port = atGrains.getBoundPort();
        here["filter"].port = atFilter.getBoundPort();

        // A play from 400 ms to the end of a short roll: grains at 1000 (cut to 300 ms long), filter at 500 with its 150 ms.
        Roll shortRoll = roll;
        shortRoll.voices[0].chords.erase (shortRoll.voices[0].chords.begin() + 2, shortRoll.voices[0].chords.end());
        shortRoll.voices[0].chords[1].notes[0].duration = 300.0;
        shortRoll.voices[1].chords.erase (shortRoll.voices[1].chords.begin() + 1, shortRoll.voices[1].chords.end());
        shortRoll.voices[2].chords.clear();
        shortRoll.voices[3].chords.clear();
        std::vector<maket::OscScheduler::Sent> sent;
        std::vector<OscMessage> grainsHeard, filterHeard;
        bool began = false;
        int handed = 0;
        {
            maket::OscScheduler osc;
            maket::Transport transport (osc, 34);
            transport.setRoll (shortRoll);
            transport.setEngines (maket::slots::enginesOf (shortRoll));
            transport.setVoiceTable (project.getVoices());
            transport.setOpenDestinations (here);
            juce::String problem;
            began = listening && transport.play (400.0, 442.0, problem);
            handed = transport.numOpenNotes();
            for (int i = 0; i < 400 && transport.isPlaying(); ++i) { juce::Thread::sleep (10); transport.service(); }
            grainsHeard = heardAt (atGrains, 300);
            filterHeard = heardAt (atFilter, 100);
            sent = osc.takeSent (34);
        }
        std::vector<maket::OscScheduler::Sent> notes;
        for (const auto& s : sent) if (s.targets == maket::OscScheduler::toPlace) notes.push_back (s);
        bool ok = began && handed == 3 && notes.size() == 3 && grainsHeard.size() == 2 && filterHeard.size() == 1
                  && grainsHeard[0].address == "/maket/note" && filterHeard[0].address == "/filter"
                  // The first grain sounds at 400 already: it is sent there with its last 100 ms. Then the filter's note, 150 ms after its 500; then the grain of 1000.
                  && juce::approximatelyEqual (onsetIn (grainsHeard[0]), 400.0) && juce::approximatelyEqual (onsetIn (grainsHeard[1]), 1000.0) && juce::approximatelyEqual (onsetIn (filterHeard[0]), 500.0)
                  && lineOf (grainsHeard[0]).startsWith ("[ note 1 7 [ 400") && lineOf (filterHeard[0]).startsWith ("[ note 5 8 [ 500");
        bool onTime = notes.size() == 3;
        for (const auto& s : notes) onTime = onTime && s.ok && s.sent >= s.due - 0.5;
        // Due 0, 250 (100 + 150) and 600 ms after the play's first moment; each to its place.
        ok = ok && onTime && std::abs ((notes[1].due - notes[0].due) - 250.0) < 1.0e-6 && std::abs ((notes[2].due - notes[0].due) - 600.0) < 1.0e-6
                && notes[0].place == "127.0.0.1:" + juce::String (atGrains.getBoundPort()) && notes[1].place == "127.0.0.1:" + juce::String (atFilter.getBoundPort());
        checkRow (ok, "A play through the transport, heard by two listeners on this computer: each instrument's notes arrive at its own port under its own address, none before its "
                      "moment, the notes of the instrument with a delay of 150 ms that much after theirs; the note that sounds where play begins comes first, with what "
                      "is left of it");
        if (! ok) line ("| (began " + juce::String ((int) began) + ", handed " + juce::String (handed) + ", sent " + juce::String ((int) notes.size()) + ", heard "
                        + juce::String ((int) grainsHeard.size()) + " and " + juce::String ((int) filterHeard.size())
                        + (grainsHeard.empty() ? juce::String() : ": " + lineOf (grainsHeard[0])) + (filterHeard.empty() ? juce::String() : " / " + lineOf (filterHeard[0])) + ") | |");

        // Stop: the notes that wait are forgotten.
        juce::DatagramSocket atLong (false);
        const bool longListening = atLong.bindToPort (0, "127.0.0.1");
        auto there = destinations;
        there["grains"].port = atLong.getBoundPort();
        there.erase ("filter");
        std::vector<OscMessage> longHeard;
        int waitingWhilePlaying = 0, waitingAfter = -1;
        bool longBegan = false;
        {
            maket::OscScheduler osc;
            maket::Transport transport (osc, 35);
            Roll grainsOnly = roll;
            grainsOnly.voices[2].chords.clear();        // (without the flute, whose commands for the ePlayer would wait too)
            transport.setRoll (grainsOnly);
            transport.setEngines (maket::slots::enginesOf (grainsOnly));
            transport.setVoiceTable (project.getVoices());
            transport.setOpenDestinations (there);
            juce::String problem;
            longBegan = longListening && transport.play (0.0, 442.0, problem);
            longHeard = heardAt (atLong, 600);          // the first note, at once; the next is due at 1000
            waitingWhilePlaying = osc.numWaiting();
            transport.stop();
            waitingAfter = osc.numWaiting();
            const auto late = heardAt (atLong, 700);    // past the moment of the second note
            longHeard.insert (longHeard.end(), late.begin(), late.end());
        }
        checkRow (longBegan && longHeard.size() == 1 && waitingWhilePlaying == 3 && waitingAfter == 0,
                  "Stop forgets the notes that wait: of four notes a second apart the first has left, three wait, and after Stop none of them is sent");
        if (! (longBegan && longHeard.size() == 1 && waitingWhilePlaying == 3 && waitingAfter == 0))
            line ("| (began " + juce::String ((int) longBegan) + ", heard " + juce::String ((int) longHeard.size()) + ", waiting " + juce::String (waitingWhilePlaying) + " then " + juce::String (waitingAfter) + ") | |");
    }

    // --- A project to try the stage on ---
    {
        const auto trial = temp.getChildFile ("written by Maket").getChildFile ("Open engine of 15c by Maket");
        trial.deleteRecursively();
        maket::Project tried;
        juce::String snippet;
        Roll notes;
        juce::StringArray said;
        bool ok = maket::Project::create (trial, 48000.0, 442.0, tried).wasOk()
                  && tried.addSlot (7, "spread", "function").wasOk()
                  && tried.newRoll ("for a patch", { { "grains", "G" }, { "filter", "F" }, { "tone", "G" } }, VoiceEngine::open, snippet).wasOk()
                  && tried.loadRoll (snippet, notes, said).wasOk();
        maket::slots::setEngine (notes, 2, VoiceEngine::synth, true);
        // grains: a note every second, the third long with a glide, a name, a level and a curve of its own; filter: a low note under every two;
        // tone: Maket's own synth on every second, to hear what the notes of the patch are in step with.
        for (int i = 0; i < 8; ++i)
        {
            if (i != 3) maket::edit::insertChord (notes, 0, 1000.0 * i, 6000.0 + 100.0 * i, i == 2 ? 2000.0 : 500.0, 60 + 5 * i);
            if (i % 2 == 0) maket::edit::insertChord (notes, 1, 1000.0 * i, 3600.0 + 100.0 * i, 2000.0, 100);
            maket::edit::insertChord (notes, 2, 1000.0 * i, 7200.0, 100.0, 80);
        }
        if (notes.voices[0].chords.size() == 7)
        {
            auto& longNote = notes.voices[0].chords[2].notes[0];
            longNote.breakpoints = { { 0.0, 0.0, 0.0, false, 0 }, { 0.5, 300.0, 0.0, false, 0 }, { 1.0, -200.0, 0.0, false, 0 } };
            setSlot (longNote, 1, "cloud");
            setSlot (longNote, 2, "[ 0. 0. 0. ] [ 1000. 1. 0. ] [ 2000. 0. 0. ]");
            setSlot (longNote, 7, "[ 0. 0.2 0. ] [ 2000. 0.9 0.5 ]");
            setSlot (notes.voices[0].chords[0].notes[0], 1, "dust");
        }
        ok = ok && notes.voices[0].chords.size() == 7 && tried.saveRoll (snippet, notes).wasOk();
        PlayOpen to;
        to.host = "127.0.0.1"; to.port = openEngine::standardPort; to.voice = 1; to.channel = 7;
        ok = ok && tried.setInstrumentOpen ("grains", to).wasOk();      // (filter is left without an address, to be given one by hand)

        maket::Surface surface;
        const auto upper = surface.addTrack().id, lower = surface.addTrack().id;
        surface.tracks[0].name = "Whole"; surface.tracks[1].name = "Parts";
        const double length = ok ? tried.find (snippet)->length : 0.0;
        surface.addPlacement (snippet, upper, 0.0, length);
        // From the middle of the long note, and the same part twice as slow.
        const auto part = surface.addPlacement (snippet, lower, 10000.0, 3000.0).id;
        if (auto* p = surface.find (part)) p->offset = 2500.0;
        const auto slow = surface.addPlacement (snippet, lower, 15000.0, 3000.0).id;
        if (auto* p = surface.find (slow)) p->offset = 2500.0;
        ok = ok && surface.setStretch (slow, true) && surface.setScale (slow, 2.0).isEmpty() && tried.saveSurface (surface).wasOk();

        maket::Project opened;
        juce::StringArray remarksOnOpening;
        maket::Surface back;
        ok = ok && maket::Project::open (trial, opened, remarksOnOpening).wasOk() && opened.openDestinations().size() == 1 && opened.openDestinations().count ("grains") == 1
                && opened.loadSurface (back).wasOk() && back.placements.size() == 3;
        checkRow (ok, "A project to try the stage on is written to `Temp/written by Maket/Open engine of 15c by Maket`: the snippet \"for a patch\" with the voices "
                      "\"grains\" and \"filter\" on the open engine and \"tone\" on Maket's synth, a note every second, the third of grains long with a glide, a name, a level "
                      "and a curve in the added slot \"spread\". The instrument \"grains\" goes to this computer, port 46010, where the patch \"Maket open engine\" listens; "
                      "\"filter\" has no address yet. The build surface holds the snippet whole, a part of it that begins in the middle of the long note, and that part "
                      "twice as slow");
    }

    folder.deleteRecursively();
    line();
}
