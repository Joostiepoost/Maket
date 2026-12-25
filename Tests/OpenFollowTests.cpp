// OpenFollowTests.cpp — stage 15d: the rest of the open engine. A patch hears of the transport (play, the loop,
// the place of the playhead, the markers, the end, Stop), a curve an instrument names goes as a stream of values,
// and Stop tells every open instrument to end what it was sent.
//
// As for 15c, what is checked here is everything up to the network and one step into it: the messages, what a
// pass holds and when, and that a listener inside the test program hears them in their order. What a patch in Max
// makes of them is tried by hand, with the patch in the folder Max.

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

    maket::Marker marker (double position, const juce::String& names, const juce::String& role = {}, const juce::String& content = {})
    {
        maket::Marker m;
        m.position = position;
        m.names = listed (names);
        m.role = role;
        if (content.isNotEmpty()) { m.hasContent = true; m.content = listed (content); }
        return m;
    }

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

    juce::StringArray textsOf (const std::vector<OscMessage>& messages, const juce::String& addressBegins = {})
    {
        juce::StringArray texts;
        for (const auto& m : messages)
            if (addressBegins.isEmpty() || m.address.startsWith (addressBegins)) texts.add (m.toText());
        return texts;
    }

    int count (const std::vector<OscMessage>& messages, const juce::String& address)
    {
        int n = 0;
        for (const auto& m : messages) n += m.address == address ? 1 : 0;
        return n;
    }

    juce::String listLine (const OscMessage& message)
    {
        Llll list;
        return openEngine::listOf (message, list) ? list.toLine() : juce::String ("(brackets do not close)");
    }
}

void testOpenFollow (const juce::File& work, const juce::File& temp)
{
    line();
    line ("## 72. The open engine: the transport, the markers, a curve as a stream (stage 15d)");
    line();
    line ("A patch can follow Maket: the place of an instrument on the open engine is told when play begins and where, when the loop goes round, where the "
          "playhead is, each marker at its moment, the end, and Stop. A curve in a slot the instrument names goes as a stream of values while its note sounds, "
          "in place of whole with the note. On Stop every open instrument is told to end what it was sent. These rows check the messages, what a play holds, "
          "and that a listener on this computer hears them in their order.");
    line();
    line ("| Check | Passed |");
    line ("|---|---|");

    // --- The messages ---
    {
        const auto one = openEngine::markerMessage (marker (1500.0, "intro"), 1500.0);
        const auto several = openEngine::markerMessage (marker (0.0, "A B"), 250.0);
        const auto none = openEngine::markerMessage (marker (0.0, ""), 0.0);
        const auto bar = openEngine::markerMessage (marker (2000.0, "bar", "timesig", "3 4"), 2000.0);
        const auto number = openEngine::markerMessage (marker (0.0, "`12"), 0.0);
        Llll oneList, severalList, noneList, barList;
        bool ok = openEngine::playMessage (2500.0).toText() == "/maket/play 2500." && openEngine::stopMessage (812.5).toText() == "/maket/stop 812.5"
                  && openEngine::endMessage (8000.0).toText() == "/maket/end 8000." && openEngine::loopMessage (500.0, 1000.0).toText() == "/maket/loop 500. 1000."
                  && openEngine::playheadMessage (100.0).toText() == "/maket/playhead 100." && openEngine::allOffMessage (5, 8).toText() == "/maket/alloff 5 8"
                  && one.address == "/maket/marker"
                  && openEngine::listOf (one, oneList) && Llll::sameContent (oneList, listed ("marker intro 1500. none"), 1.0e-6)
                  && openEngine::listOf (several, severalList) && Llll::sameContent (severalList, listed ("marker [ A B ] 250. none"), 1.0e-6)
                  && openEngine::listOf (none, noneList) && Llll::sameContent (noneList, listed ("marker none 0. none"), 1.0e-6)
                  && openEngine::listOf (bar, barList) && Llll::sameContent (barList, listed ("marker bar 2000. timesig [ 3 4 ]"), 1.0e-6)
                  && number.arguments.size() == 4 && number.arguments[1].text == "`12";        // (a name that looks like a number keeps bach's backtick)
        checkRow (ok, "The messages of the transport: `/maket/play`, `/maket/stop`, `/maket/end` and `/maket/playhead` with a place in ms, `/maket/loop` with its two "
                      "ends, `/maket/alloff` with a voice number and a channel; a marker as bach.roll gives it when it plays (the word marker, its name, its place, "
                      "its role and what belongs to the role; several names as a list, `none` without one)");
        if (! ok) line ("| (got: " + openEngine::playMessage (2500.0).toText() + " / " + openEngine::stopMessage (812.5).toText() + " / " + listLine (one) + " / " + listLine (several) + " / "
                        + listLine (none) + " / " + listLine (bar) + " / " + number.toText() + ") | |");
    }

    // --- Who follows ---
    PlayOpen grains, filter;
    grains.host = "127.0.0.1"; grains.port = 46010; grains.address = "/maket/note"; grains.voice = 1; grains.channel = 7;
    filter = grains; filter.address = "/filter"; filter.voice = 5; filter.channel = 8; filter.port = 46011; filter.playheadEvery = 50.0;
    {
        openEngine::Destinations all;
        all["grains"] = grains;
        all["filter"] = filter;
        auto bow = grains;      bow.voice = 2; bow.playheadEvery = 20.0;           // at the place of grains, the playhead more often
        auto deaf = grains;     deaf.port = 46012; deaf.transport = false;         // notes only
        auto nowhere = grains;  nowhere.host.clear(); nowhere.port = 0;            // no address
        all["bow"] = bow; all["deaf"] = deaf; all["nowhere"] = nowhere;
        const auto followers = openEngine::followersOf (all);
        bool ok = followers.size() == 2;
        for (const auto& f : followers)
            ok = ok && ((f.port == 46010 && juce::approximatelyEqual (f.playheadEvery, 20.0)) || (f.port == 46011 && juce::approximatelyEqual (f.playheadEvery, 50.0)));
        all["bow"].playheadEvery = 0.0; all["grains"].playheadEvery = 0.0;
        const auto quiet = openEngine::followersOf (all);
        for (const auto& f : quiet) ok = ok && (f.port != 46010 || juce::approximatelyEqual (f.playheadEvery, 0.0));
        checkRow (ok && quiet.size() == 2, "Who is told: the place of every instrument that follows the transport, each place once (two instruments at one place: the shorter "
                                           "time between two places of the playhead counts; 0 for both: none are sent); an instrument set to notes only and one without an address are not told");
    }

    // --- A project, a roll, and a curve as a stream ---
    const auto folder = work.getChildFile ("Project with followers");
    folder.deleteRecursively();
    maket::Project project;
    juce::String id;
    Roll roll;
    juce::StringArray remarks;
    const bool made = maket::Project::create (folder, 48000.0, 442.0, project).wasOk()
                      && project.addSlot (7, "spread", "function").wasOk()
                      && project.newRoll ("Followed", { { "grains", "G" }, { "filter", "G" }, { "flute", "G" } }, VoiceEngine::open, id).wasOk()
                      && project.loadRoll (id, roll, remarks).wasOk();
    maket::slots::setEngine (roll, 2, VoiceEngine::conTimbre, true);
    {
        // grains: a short note with a level that stays, a long note (1000 to 5000) with a glide, a name, a level, an llll and a lane; filter: one note.
        maket::edit::insertChord (roll, 0, 0.0, 6000.0, 500.0, 90);
        maket::edit::insertChord (roll, 0, 1000.0, 6200.0, 4000.0, 80);
        maket::edit::insertChord (roll, 1, 500.0, 4800.0, 500.0, 100);
        maket::edit::insertChord (roll, 2, 0.0, 7200.0, 500.0, 80);
        setSlot (roll.voices[0].chords[0].notes[0], 2, "[ 0. 0.5 0. ] [ 500. 0.5 0. ]");
        auto& longNote = roll.voices[0].chords[1].notes[0];
        longNote.breakpoints = { { 0.0, 0.0, 0.0, false, 0 }, { 1.0, 400.0, 0.0, false, 0 } };
        setSlot (longNote, 1, "cloud");
        setSlot (longNote, 2, "[ 0. 0. 0. ] [ 4000. 1. 0. ]");
        setSlot (longNote, 4, "[ 100 0.5 ] [ 3000 0.25 ]");         // an llll that looks like a curve, and is none
        setSlot (longNote, 7, "[ 0. 0.5 0. ] [ 1000. 1. 0. ] [ 3000. 0. 0. ]");
        roll.markers.push_back (marker (600.0, "A"));
        roll.markers.push_back (marker (100.0, "early"));
        roll.markers.push_back (marker (1200.0, "B C"));
    }
    const bool saved = made && project.saveRoll (id, roll).wasOk();

    maket::NoteBlock whole;
    whole.roll = std::make_shared<Roll> (roll);
    whole.length = 1.0e15;
    whole.engines = maket::slots::enginesOf (roll);

    auto streaming = grains;
    streaming.delay = 20.0;
    streaming.streamSlots = (1u << 2) | (1u << 4) | (1u << 7);     // (4 is an llll: named here, it stays with its note)
    streaming.streamEvery = 100.0;
    openEngine::Destinations withStreams;
    withStreams["grains"] = streaming;
    withStreams["filter"] = filter;
    {
        const auto surface = maket::rollOfNoteBlocks ({ whole }, project.getVoices(), {}, {}, {}, withStreams);
        const auto prepared = maket::playing::prepare (surface.roll, surface.engines);
        const auto pass = openEngine::passOfNotes (prepared.open, 0.0, forever);
        // The notes: the long one without its level and its lane; its name and its llll stay.
        Llll longList;
        bool ok = saved && pass.notes.size() == 3 && pass.tooLarge == 0 && juce::approximatelyEqual (pass.widenedBy, 1.0);
        // (The markers of a block's snippet are in the surface's roll, in order of time: they are sent from the build surface too.)
        ok = ok && prepared.markers.size() == 3 && juce::approximatelyEqual (prepared.markers[0].position, 100.0) && prepared.markers[2].nameAsText() == "B C";
        for (const auto& n : pass.notes)
            if (juce::approximatelyEqual (n.time, 1000.0))
                ok = ok && openEngine::listOf (n.message, longList) && juce::approximatelyEqual (n.end, 5000.0)
                        && Llll::sameContent (longList, listed ("note 1 7 [ 1000. [ 6200. 4000. 80 [ breakpoints [ 0. 0. 0. ] [ 1. 400. 0. ] ] [ slots [ 1 cloud ] [ 4 [ 100 0.5 ] [ 3000 0.25 ] ] ] 0 ] 0 ]"), 1.0e-4);
        ok = ok && longList.size() == 4;
        // The values. The level of the long note: 41, every 100 ms from its moment to its end. Its lane: 31 up to 3000, where it comes to rest, and the last
        // at the end. The short note's level stays at 0.5: its first value and its last.
        int level = 0, lane = 0, shortLevel = 0;
        bool formed = true, inOrder = true;
        double before = -1.0;
        for (const auto& v : pass.values)
        {
            const auto& a = v.message.arguments;
            formed = formed && v.message.address == "/maket/slot" && a.size() == 6 && a[0].integer == 1 && a[1].integer == 7 && juce::approximatelyEqual (v.delay, 20.0) && v.port == 46010;
            if (! formed) break;
            const bool ofLong = juce::approximatelyEqual (a[4].real, 1000.0);
            formed = formed && juce::approximatelyEqual (a[5].real, ofLong ? 6200.0 : 6000.0);
            if (ofLong && a[2].integer == 2)       { ++level; formed = formed && std::abs (a[3].real - (v.time - 1000.0) / 4000.0) < 1.0e-9; }
            else if (ofLong && a[2].integer == 7)  ++lane;
            else if (! ofLong && a[2].integer == 2) { ++shortLevel; formed = formed && juce::approximatelyEqual (a[3].real, 0.5); }
            else formed = false;
            inOrder = inOrder && v.time >= before;
            before = v.time;
        }
        const auto at = [&pass] (int slot, double time) { for (const auto& v : pass.values) if (v.message.arguments[2].integer == slot && juce::approximatelyEqual (v.time, time)) return v.message.arguments[3].real; return -1.0; };
        ok = ok && formed && inOrder && level == 41 && lane == 32 && shortLevel == 2 && pass.values.size() == 75
                && juce::approximatelyEqual (at (2, 3000.0), 0.5) && juce::approximatelyEqual (at (7, 2000.0), 1.0) && juce::approximatelyEqual (at (7, 3000.0), 0.5)
                && juce::approximatelyEqual (at (7, 5000.0), 0.0) && at (7, 4500.0) < 0.0;
        // Without streams asked for, as in 15c: every curve with its note.
        const auto plain = openEngine::notesForPass (prepared.open, 0.0, forever);
        bool wholeCurves = false;
        for (const auto& n : plain) wholeCurves = wholeCurves || n.message.toText().contains ("[ 2 [ 0. 0. 0. ] [ 4000. 1. 0. ] ]");
        checkRow (ok && wholeCurves, "A curve as a stream: of an instrument that names slots 2 and 7 the notes go without those two curves (the name and the llll stay with the note; an llll "
                                     "that is named too stays as well), and each curve goes as values to `/maket/slot`, with the voice number, the channel, the slot, the "
                                     "value, and the onset and pitch of its note: the first at the note's moment, one every 100 ms, the last at its end, a value that stays "
                                     "not said again; they carry the instrument's delay");
        if (! (ok && wholeCurves)) line ("| (got: " + juce::String ((int) pass.notes.size()) + " notes, " + juce::String ((int) pass.values.size()) + " values: " + juce::String (level) + ", "
                                         + juce::String (lane) + ", " + juce::String (shortLevel) + "; formed " + juce::String ((int) formed) + ", in order " + juce::String ((int) inOrder)
                                         + "; " + longList.toLine() + ") | |");

        // From the middle, at the end of a loop, and twice as slow: the stream begins and ends with the note that is sent.
        const auto middle = openEngine::passOfNotes (prepared.open, 3000.0, 4000.0);
        Llll middleList;
        bool ok2 = middle.notes.size() == 1 && openEngine::listOf (middle.notes[0].message, middleList) && middleList.size() == 4;
        const double centsThere = ok2 ? middleList[3][1][0].value : 0.0;
        int levels = 0;
        for (const auto& v : middle.values)
        {
            const auto& a = v.message.arguments;
            ok2 = ok2 && juce::approximatelyEqual (a[4].real, 3000.0) && std::abs (a[5].real - centsThere) < 1.0e-3 && v.time >= 3000.0 - 1.0e-9 && v.time <= 4000.0 + 1.0e-9;
            if (a[2].integer == 2) { ++levels; ok2 = ok2 && std::abs (a[3].real - (0.5 + (v.time - 3000.0) / 4000.0)) < 1.0e-9; }
        }
        ok2 = ok2 && std::abs (centsThere - 6400.0) < 1.0e-3 && levels == 11;
        maket::NoteBlock slow = whole;
        slow.start = 20000.0; slow.offset = 3000.0; slow.length = 2000.0; slow.scale = 2.0;        // the same second of the long note, over two
        const auto stretched = maket::rollOfNoteBlocks ({ slow }, project.getVoices(), {}, {}, {}, withStreams);
        const auto slowPass = openEngine::passOfNotes (maket::playing::prepare (stretched.roll, stretched.engines).open, 0.0, forever);
        int slowLevels = 0;
        for (const auto& v : slowPass.values)
            if (v.message.arguments[2].integer == 2) { ++slowLevels; ok2 = ok2 && std::abs (v.message.arguments[3].real - (0.5 + (v.time - 20000.0) / 8000.0)) < 1.0e-9; }
        ok2 = ok2 && slowPass.notes.size() == 1 && slowLevels == 21;
        // Too many for one play: the values lie further apart, and it is said by how much.
        const auto thin = openEngine::passOfNotes (prepared.open, 0.0, forever, 20);
        ok2 = ok2 && juce::approximatelyEqual (thin.widenedBy, 5.0) && thin.values.size() == 19 && thin.notes.size() == 3;
        checkRow (ok2, "A note entered in its middle has its stream from there: the first value is the curve's value at the place of entry, the last its value where the "
                       "pass ends, and the onset and pitch in each value are those of the note as it is sent. In a block twice as slow the same values lie over "
                       "twice the time. A play that would hold more values than a play may (here 20 for the trial; 400,000 in use) has them further apart, by a whole factor");
        if (! ok2) line ("| (got: " + juce::String ((int) middle.notes.size()) + " note, cents " + juce::String (centsThere, 2) + ", " + juce::String (levels) + " levels; slow "
                         + juce::String (slowLevels) + "; thin by " + juce::String (thin.widenedBy, 1) + ", " + juce::String ((int) thin.values.size()) + " values) | |");
    }

    // --- The project keeps it ---
    {
        auto set = grains;
        set.transport = false;
        set.playheadEvery = 50.0;
        set.streamSlots = (1u << 2) | (1u << 7);
        set.streamEvery = 20.0;
        set.streamAddress = "/grains/slot";
        const auto refused = [&] (PlayOpen to) { return project.setInstrumentOpen ("grains", to).failed(); };
        auto bad = set;
        bool ok = saved;
        bad = set; bad.streamSlots = 1u << 4;           ok = ok && refused (bad);      // an llll
        bad = set; bad.streamSlots = 1u << 1;           ok = ok && refused (bad);      // a text
        bad = set; bad.streamSlots = 1u << 31;          ok = ok && refused (bad);      // no such slot
        bad = set; bad.playheadEvery = 5.0;             ok = ok && refused (bad);
        bad = set; bad.playheadEvery = 20000.0;         ok = ok && refused (bad);
        bad = set; bad.streamEvery = 2.0;               ok = ok && refused (bad);
        bad = set; bad.streamEvery = 2000.0;            ok = ok && refused (bad);
        bad = set; bad.streamAddress = "/a b";          ok = ok && refused (bad);
        bad = set; bad.streamAddress = set.address;     ok = ok && refused (bad);
        ok = ok && project.openDestinations().empty() && project.setInstrumentOpen ("grains", set).wasOk() && project.setInstrumentOpen ("filter", filter).wasOk();
        const auto kept = project.openDestinations();
        maket::Project again;
        juce::StringArray said;
        ok = ok && kept.size() == 2 && kept.at ("grains") == set && maket::Project::open (folder, again, said).wasOk() && again.openDestinations() == kept;

        // A project of stage 15c says none of this: the transport, the playhead every 100 ms, no streams.
        const auto file = folder.getChildFile ("project.json");
        auto parsed = juce::JSON::parse (file.loadFileAsString());
        int stripped = 0;
        if (auto* instruments = parsed.getProperty ("instruments", juce::var()).getArray())
            for (auto& one : *instruments)
                if (auto* osc = one.getProperty ("osc", juce::var()).getDynamicObject())
                {
                    for (const char* key : { "transport", "playhead", "stream", "streamEvery", "streamAddress" }) osc->removeProperty (key);
                    ++stripped;
                }
        maket::Project older;
        ok = ok && stripped == 2 && file.replaceWithText (juce::JSON::toString (parsed)) && maket::Project::open (folder, older, said).wasOk();
        const auto old = older.openDestinations();
        ok = ok && old.size() == 2 && old.at ("grains").transport && juce::approximatelyEqual (old.at ("grains").playheadEvery, 100.0) && old.at ("grains").streamSlots == 0
                && juce::approximatelyEqual (old.at ("grains").streamEvery, 10.0) && old.at ("grains").streamAddress == "/maket/slot" && old.at ("grains").port == 46010
                && older.setInstrumentOpen ("grains", grains).wasOk();
        checkRow (ok, "The project keeps for each instrument whether its place is told of the transport, how often the playhead's place is sent, which slots go as "
                      "streams, how often a stream has a value, and the address of the values. What cannot be is refused (a slot that holds a text or an llll, a slot "
                      "that does not exist, the playhead every 5 or 20000 ms, a value every 2 or 2000 ms, an address with a space, the address of the notes). A "
                      "project of stage 15c, which says none of it, opens with the transport told, the playhead every 100 ms and no streams");
    }

    // --- A play, heard by a listener on this computer ---
    {
        juce::DatagramSocket listener (false);
        const bool listening = listener.bindToPort (0, "127.0.0.1");
        auto here = grains;
        here.port = listener.getBoundPort();
        here.streamSlots = 1u << 2;
        here.streamEvery = 100.0;
        auto there = here;
        there.address = "/filter"; there.voice = 5; there.channel = 8; there.streamSlots = 0;
        openEngine::Destinations both;
        both["grains"] = here;
        both["filter"] = there;

        // A short roll: grains at 0 (500 long) and at 1000 (400 long, a level from 0 to 1), filter at 500 (500 long); the markers at 100, 600 and 1200.
        Roll shortRoll = roll;
        shortRoll.voices[0].chords[0].notes[0].slots.clear();
        auto& second = shortRoll.voices[0].chords[1].notes[0];
        second.duration = 400.0;
        second.breakpoints.clear();
        second.slots.clear();
        setSlot (second, 2, "[ 0. 0. 0. ] [ 400. 1. 0. ]");
        shortRoll.voices[2].chords.clear();
        shortRoll.markers.push_back (marker (1400.0, "last"));         // on the very end of the play

        std::vector<maket::OscScheduler::Sent> sent;
        std::vector<OscMessage> heard;
        bool began = false;
        int told = 0, values = 0;
        {
            maket::OscScheduler osc;
            maket::Transport transport (osc, 36);
            transport.setRoll (shortRoll);
            transport.setEngines (maket::slots::enginesOf (shortRoll));
            transport.setVoiceTable (project.getVoices());
            transport.setOpenDestinations (both);
            transport.setOpenFollowers (both);
            juce::String problem;
            began = listening && transport.play (400.0, 442.0, problem);
            told = transport.numFollowMessages();
            values = transport.numStreamValues();
            for (int i = 0; i < 400 && transport.isPlaying(); ++i) { juce::Thread::sleep (10); transport.service(); }
            transport.stop();           // (after the end: no Stop is told)
            heard = heardAt (listener, 300);
            sent = osc.takeSent (36);
        }
        std::vector<maket::OscScheduler::Sent> toPlace;
        for (const auto& s : sent) if (s.targets == maket::OscScheduler::toPlace) toPlace.push_back (s);
        const auto all = textsOf (heard);
        // From 400: the play, then the playhead every 100 ms up to the end of the last note (1400), the two markers that lie ahead, the notes (the first with
        // the 100 ms it has left), the four steps and the end of the level, and the end.
        const juce::StringArray playheads = textsOf (heard, "/maket/playhead");
        juce::StringArray expectedPlayheads;
        for (int ms = 500; ms < 1400; ms += 100) expectedPlayheads.add ("/maket/playhead " + juce::String (ms) + ".");
        bool ok = began && told == 14 && values == 5 && heard.size() == 22
                  && all[0] == "/maket/play 400." && all[all.size() - 1] == "/maket/end 1400."
                  && playheads == expectedPlayheads
                  && textsOf (heard, "/maket/marker") == juce::StringArray { "/maket/marker marker A 600. none", "/maket/marker marker [ B C ] 1200. none", "/maket/marker marker last 1400. none" }
                  && textsOf (heard, "/maket/slot") == juce::StringArray { "/maket/slot 1 7 2 0. 1000. 6200.", "/maket/slot 1 7 2 0.25 1000. 6200.", "/maket/slot 1 7 2 0.5 1000. 6200.",
                                                                          "/maket/slot 1 7 2 0.75 1000. 6200.", "/maket/slot 1 7 2 1. 1000. 6200." }
                  && count (heard, "/maket/note") == 2 && count (heard, "/filter") == 1 && count (heard, "/maket/stop") == 0 && count (heard, "/maket/alloff") == 0;
        // In their order: the play before the first note; the note of 1000 before its first value; and each at its moment.
        int play = -1, firstNote = -1, noteOf1000 = -1, firstValue = -1;
        for (int i = 0; i < all.size(); ++i)
        {
            if (all[i].startsWith ("/maket/play ")) play = i;
            if (firstNote < 0 && all[i].startsWith ("/maket/note")) firstNote = i;
            if (all[i].startsWith ("/maket/note note 1 7 [ 1000.")) noteOf1000 = i;
            if (firstValue < 0 && all[i].startsWith ("/maket/slot")) firstValue = i;
        }
        ok = ok && play == 0 && firstNote == 1 && noteOf1000 > 0 && firstValue == noteOf1000 + 1 && ! heard[(size_t) noteOf1000].toText().contains ("slots");
        bool onTime = toPlace.size() == 22;
        for (const auto& s : toPlace) onTime = onTime && s.ok && s.sent >= s.due - 0.5;
        ok = ok && onTime && std::abs ((toPlace.back().due - toPlace.front().due) - 1000.0) < 1.0e-6;
        checkRow (ok, "A play from 400 ms, heard by a listener on this computer: `/maket/play 400` first, then the first note; the playhead's place every 100 ms; the "
                      "markers that lie ahead, each at its moment, the one on the very end too (the one before the place of entry is not sent); the note with a level in a streamed slot without "
                      "that curve, and right after it the first of the curve's five values; and `/maket/end` when the last note has ended, 1000 ms after the play "
                      "began. None leaves before its moment. (Until this stage a play of open voices alone ended where its last note began: that is repaired.)");
        if (! ok) line ("| (began " + juce::String ((int) began) + ", told " + juce::String (told) + ", values " + juce::String (values) + ", heard " + juce::String ((int) heard.size())
                        + ", to places " + juce::String ((int) toPlace.size()) + ": " + all.joinIntoString (" / ") + ") | |");

        // Round a loop, and Stop.
        std::vector<OscMessage> loopHeard, afterStop;
        std::vector<maket::OscScheduler::Sent> loopSent;
        bool loopBegan = false;
        int waitingAfter = -1;
        double stoppedAt = -1.0;
        {
            maket::OscScheduler osc;
            maket::Transport transport (osc, 37);
            transport.setRoll (shortRoll);
            transport.setEngines (maket::slots::enginesOf (shortRoll));
            transport.setVoiceTable (project.getVoices());
            transport.setOpenDestinations (both);
            transport.setOpenFollowers (both);
            transport.setLoop (500.0, 1000.0);
            transport.setLoopOn (true);
            juce::String problem;
            loopBegan = listening && transport.play (400.0, 442.0, problem);
            for (int i = 0; i < 90; ++i) { juce::Thread::sleep (10); transport.service(); }     // into the second round
            transport.stop();
            stoppedAt = transport.stoppedAt();
            waitingAfter = osc.numWaiting();
            loopHeard = heardAt (listener, 300);
            juce::Thread::sleep (300);
            afterStop = heardAt (listener, 100);
            loopSent = osc.takeSent (37);
        }
        const auto loopAll = textsOf (loopHeard);
        std::vector<double> loopDue;
        for (const auto& s : loopSent) if (s.targets == maket::OscScheduler::toPlace && s.text.startsWith ("/maket/loop")) loopDue.push_back (s.due);
        const int n = loopAll.size();
        bool ok3 = loopBegan && n > 6 && loopAll[0] == "/maket/loop 500. 1000." && loopAll[1] == "/maket/play 400."
                   && loopDue.size() == 2 && std::abs ((loopDue[1] - loopDue[0]) - 600.0) < 1.0e-6           // the loop goes round 600 ms after a play from 400
                   && count (loopHeard, "/maket/end") == 0 && count (loopHeard, "/maket/stop") == 1 && count (loopHeard, "/maket/alloff") == 2
                   && loopAll[n - 3].startsWith ("/maket/stop ") && loopAll[n - 2] == "/maket/alloff 5 8" && loopAll[n - 1] == "/maket/alloff 1 7"
                   && stoppedAt >= 500.0 && stoppedAt <= 1000.0 && std::abs (loopHeard[(size_t) (n - 3)].arguments[0].real - stoppedAt) < 0.01
                   && waitingAfter == 0 && afterStop.empty();
        // (The filter's note of 500 to 1000 is sent in each round; the playhead's place goes on inside the loop.)
        ok3 = ok3 && count (loopHeard, "/filter") == 2 && loopAll.contains ("/maket/playhead 600.");
        checkRow (ok3, "Round a loop: `/maket/loop` with its two ends before `/maket/play`, and again each time the loop goes round, at that moment. Stop: what waits is "
                       "forgotten, `/maket/stop` says where the playhead was, and every open instrument gets `/maket/alloff` with its voice number and channel; "
                       "nothing arrives after it, and no end is told");
        if (! ok3) line ("| (began " + juce::String ((int) loopBegan) + ", heard " + juce::String (n) + ", loops " + juce::String ((int) loopDue.size()) + ", stopped at " + juce::String (stoppedAt, 1)
                         + ", waiting " + juce::String (waitingAfter) + ", after " + juce::String ((int) afterStop.size()) + ": " + loopAll.joinIntoString (" / ") + ") | |");

        // Something else plays along (the sounds of the build surface): the transport runs for the patch without notes of its own.
        std::vector<OscMessage> alongHeard;
        bool alongBegan = false, refusedWithout = false;
        {
            maket::OscScheduler osc;
            maket::Transport transport (osc, 38);
            transport.setRoll (Roll());
            juce::String problem;
            transport.setRunsTo (450.0);
            refusedWithout = ! transport.play (0.0, 442.0, problem);        // nobody follows: as before
            transport.setOpenFollowers (both);
            alongBegan = listening && transport.play (0.0, 442.0, problem);
            for (int i = 0; i < 200 && transport.isPlaying(); ++i) { juce::Thread::sleep (10); transport.service(); }
            alongHeard = heardAt (listener, 300);
        }
        const bool ok4 = alongBegan && refusedWithout
                         && textsOf (alongHeard) == juce::StringArray { "/maket/play 0.", "/maket/playhead 100.", "/maket/playhead 200.", "/maket/playhead 300.", "/maket/playhead 400.", "/maket/end 450." };
        checkRow (ok4, "Where only something else plays (the sounds of the build surface) a patch that follows is told all the same: the play, the playhead's place up "
                       "to where that ends, and the end there. When nobody follows, such a play is refused as before");
        if (! ok4) line ("| (began " + juce::String ((int) alongBegan) + ", refused " + juce::String ((int) refusedWithout) + ": " + textsOf (alongHeard).joinIntoString (" / ") + ") | |");
    }

    // --- A project to try the stage on ---
    {
        const auto trial = temp.getChildFile ("written by Maket").getChildFile ("Open engine of 15d by Maket");
        trial.deleteRecursively();
        maket::Project tried;
        juce::String snippet;
        Roll notes;
        juce::StringArray said;
        bool ok = maket::Project::create (trial, 48000.0, 442.0, tried).wasOk()
                  && tried.addSlot (7, "spread", "function").wasOk()
                  && tried.newRoll ("followed", { { "grains", "G" }, { "filter", "F" }, { "tone", "G" } }, VoiceEngine::open, snippet).wasOk()
                  && tried.loadRoll (snippet, notes, said).wasOk();
        maket::slots::setEngine (notes, 2, VoiceEngine::synth, true);
        // As the project of 15c: grains, a note every second, the third long with a glide, a name, a level and a curve of its own; filter, a low note under
        // every two; tone, Maket's own synth on every second. And three markers.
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
        notes.markers.push_back (marker (0.0, "begin"));
        notes.markers.push_back (marker (2000.0, "long note"));
        notes.markers.push_back (marker (6000.0, "coda"));
        ok = ok && notes.voices[0].chords.size() == 7 && tried.saveRoll (snippet, notes).wasOk();
        // grains: its level (slot 2) as a stream, a value every 50 ms; its lane "spread" stays whole with the note. filter: at the same port under /filter.
        PlayOpen to;
        to.host = "127.0.0.1"; to.port = openEngine::standardPort; to.voice = 1; to.channel = 7;
        to.streamSlots = 1u << 2; to.streamEvery = 50.0;
        PlayOpen low = to;
        low.address = "/filter"; low.voice = 5; low.channel = 8; low.streamSlots = 0;
        ok = ok && tried.setInstrumentOpen ("grains", to).wasOk() && tried.setInstrumentOpen ("filter", low).wasOk();

        maket::Surface surface;
        const auto upper = surface.addTrack().id, lower = surface.addTrack().id;
        surface.tracks[0].name = "Whole"; surface.tracks[1].name = "Parts";
        const double length = ok ? tried.find (snippet)->length : 0.0;
        surface.addPlacement (snippet, upper, 0.0, length);
        const auto part = surface.addPlacement (snippet, lower, 10000.0, 3000.0).id;
        if (auto* p = surface.find (part)) p->offset = 2500.0;
        ok = ok && tried.saveSurface (surface).wasOk();

        maket::Project opened;
        juce::StringArray remarksOnOpening;
        ok = ok && maket::Project::open (trial, opened, remarksOnOpening).wasOk() && opened.openDestinations().size() == 2 && opened.openDestinations().at ("grains").streams (2)
                && openEngine::followersOf (opened.openDestinations()).size() == 1;
        checkRow (ok, "A project to try the stage on is written to `Temp/written by Maket/Open engine of 15d by Maket`: the snippet \"followed\" as the one of 15c, with the "
                      "markers \"begin\", \"long note\" and \"coda\". Both open instruments go to this computer, port 46010, where the patch \"Maket open engine\" listens: "
                      "\"grains\" under /maket/note with its level (slot 2) as a stream, a value every 50 ms, \"filter\" under /filter. The build surface holds the snippet "
                      "whole and a part that begins in the middle of the long note");
    }

    folder.deleteRecursively();
    line();
}
