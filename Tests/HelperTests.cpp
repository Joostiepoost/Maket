// HelperTests.cpp — stage 18a: the helper that writes scripts with a language model.
//
// testHelper: the ordinary checks. No model is needed: a stand-in gives fixed answers, and a small server inside
// the test program speaks as a model server does.
//
// runHelperBench: `MaketTests --bench <address> [model]` (./build.sh bench ...). Twenty-four requests, each with a test
// roll and a check of what came of it, are put to a real model on his machine, and the numbers are written beside the
// other measurements. It is no part of the ordinary checks: those stay free of any model.

#include "TestReport.h"
#include "../Source/Model/Helper.h"
#include "../Source/Model/RollEdit.h"
#include "../Source/Model/Settings.h"

#include <algorithm>
#include <cmath>
#include <thread>

using namespace testreport;
using maket::Roll;
namespace helper = maket::helper;
namespace script = maket::script;

namespace
{
    // --- A test roll -----------------------------------------------------------------------------------

    enum class Selected { all, upper, lower, nothing };

    /** Two voices on the synth: twelve notes one after the other, some of them off the semitones and each with a curve
        in slot 2; and four chords of three. */
    helper::Ground ground (Selected which)
    {
        helper::Ground g;
        maket::slots::Plan plan;
        auto& roll = g.session.roll;
        roll.voices.resize (2);
        roll.voices[0].name = "upper";
        roll.voices[1].name = "lower";
        const double pitches[] = { 6000, 6350, 6700, 6475, 7200, 7050, 6900, 6525, 6200, 7400, 7125, 6600 };
        for (int i = 0; i < 12; ++i)
        {
            maket::Chord chord;
            chord.onset = 1000.0 + 400.0 * i;
            maket::Note note;
            note.cents = pitches[i];
            note.duration = 300.0;
            note.velocity = 40 + (i * 29) % 70;
            chord.notes.push_back (note);
            roll.voices[0].chords.push_back (chord);
        }
        for (int i = 0; i < 4; ++i)
        {
            maket::Chord chord;
            chord.onset = 1000.0 + 1200.0 * i;
            for (int k = 0; k < 3; ++k)
            {
                maket::Note note;
                note.cents = 4800.0 + 200.0 * i + 400.0 * k;
                note.duration = 1000.0;
                note.velocity = 70;
                chord.notes.push_back (note);
            }
            roll.voices[1].chords.push_back (chord);
        }
        for (int v = 0; v < 2; ++v)
        {
            if (which == Selected::nothing || (which == Selected::upper && v == 1) || (which == Selected::lower && v == 0)) continue;
            for (int c = 0; c < (int) roll.voices[(size_t) v].chords.size(); ++c)
                for (int n = 0; n < (int) roll.voices[(size_t) v].chords[(size_t) c].notes.size(); ++n) g.session.notes.insert ({ v, c, n });
        }
        g.session.reading.title = "bench";
        g.session.reading.standardPitch = 442.0;
        maket::slots::apply (roll, plan);
        for (int v = 0; v < 2; ++v) maket::slots::setEngine (roll, v, maket::slots::VoiceEngine::synth, false);
        g.session.reading.freeze (roll);
        // The curves come in the way a script writes them.
        const auto all = g.session.notes;
        g.session.notes.clear();
        for (int c = 0; c < 12; ++c) g.session.notes.insert ({ 0, c, 0 });
        g.session.givenAtStart = 12;
        script::Engine engine;
        script::Run run;
        run.source = "return mapNotes((n, i) => { n.slots[2] = [[0, 0.1 + i / 50, 0], [0.4, 1, 0], [1, 0.5, 0]]; });";
        engine.run (run, &g.session);
        if (run.ok) { auto made = script::productOf (g.session, run, false); if (made.what == script::Product::inPlace) roll = made.roll; }
        g.session.notes = all;
        g.session.givenAtStart = (int) all.size();
        g.libraries = script::Shelf (juce::File()).libraries();
        g.limitSeconds = 5.0;
        return g;
    }

    struct N
    {
        int voice = 0;
        double onset = 0, mc = 0, dur = 0, vel = 0;
        std::vector<double> curve;      // the values of slot 2
    };

    std::vector<N> notesOf (const Roll& roll, const std::set<maket::NoteRef>& notes, const script::Reading& reading)
    {
        std::vector<N> list;
        const auto told = juce::JSON::parse (script::inputOf (roll, notes, reading)).getProperty ("notes", juce::var());
        if (told.isArray())
            for (const auto& one : *told.getArray())
            {
                N n;
                n.voice = (int) one["voice"];
                n.onset = (double) one["onset"];
                n.mc = (double) one["mc"];
                n.dur = (double) one["dur"];
                n.vel = (double) one["vel"];
                const auto curve = one["slots"].getProperty ("2", juce::var());
                if (curve.isArray()) for (const auto& p : *curve.getArray()) n.curve.push_back ((double) p[1]);
                list.push_back (n);
            }
        std::stable_sort (list.begin(), list.end(), [] (const N& a, const N& b)
        {
            if (std::abs (a.onset - b.onset) > 0.01) return a.onset < b.onset;
            if (a.voice != b.voice) return a.voice < b.voice;
            return a.mc < b.mc;
        });
        return list;
    }

    std::vector<N> everyNote (const Roll& roll)
    {
        std::set<maket::NoteRef> all;
        for (int v = 0; v < (int) roll.voices.size(); ++v)
            for (int c = 0; c < (int) roll.voices[(size_t) v].chords.size(); ++c)
                for (int n = 0; n < (int) roll.voices[(size_t) v].chords[(size_t) c].notes.size(); ++n) all.insert ({ v, c, n });
        script::Reading reading;
        reading.freeze (roll);
        return notesOf (roll, all, reading);
    }

    // --- The requests of the bench --------------------------------------------------------------------

    bool near (double a, double b, double within = 1.0)      { return std::abs (a - b) <= within; }

    using List = std::vector<N>;
    struct Case
    {
        const char* words;
        Selected selected;
        std::function<bool (const List& was, const List& now)> right;
    };

    /** Each note against the one that stood in its place. */
    std::function<bool (const List&, const List&)> eachNote (std::function<bool (const N& was, const N& now)> f)
    {
        return [f] (const List& was, const List& now)
        {
            if (was.size() != now.size()) return false;
            for (size_t i = 0; i < was.size(); ++i) if (! f (was[i], now[i])) return false;
            return true;
        };
    }

    bool sameTime (const N& a, const N& b)      { return a.voice == b.voice && near (a.onset, b.onset) && near (a.dur, b.dur); }

    std::vector<double> sortedPitches (const List& list)
    {
        std::vector<double> all;
        for (const auto& n : list) all.push_back (n.mc);
        std::sort (all.begin(), all.end());
        return all;
    }

    const std::vector<Case>& cases()
    {
        static const std::vector<Case> all
        {
            { "a quarter tone higher", Selected::all, eachNote ([] (const N& a, const N& b) { return sameTime (a, b) && near (b.mc, a.mc + 50); }) },
            { "make every note half as long, but keep the onsets", Selected::all, eachNote ([] (const N& a, const N& b) { return near (a.onset, b.onset) && near (b.dur, a.dur / 2) && near (a.mc, b.mc); }) },
            { "put the pitches in reverse order and keep the rhythm", Selected::upper, [] (const List& a, const List& b)
              {
                  bool ok = a.size() == b.size();
                  for (size_t i = 0; ok && i < a.size(); ++i) ok = near (a[i].onset, b[i].onset) && near (b[i].mc, a[a.size() - 1 - i].mc);
                  return ok;
              } },
            { "mirror the pitches around middle C", Selected::upper, eachNote ([] (const N& a, const N& b) { return near (b.mc, 12000 - a.mc) && near (a.onset, b.onset); }) },
            { "let the velocities rise evenly from 30 on the first note to 110 on the last", Selected::upper, [] (const List& a, const List& b)
              {
                  bool ok = a.size() == b.size() && ! b.empty() && near (b.front().vel, 30, 1.5) && near (b.back().vel, 110, 1.5);
                  for (size_t i = 0; ok && i < b.size(); ++i) ok = near (b[i].vel, 30.0 + 80.0 * (double) i / 11.0, 2.0) && near (a[i].mc, b[i].mc);
                  return ok;
              } },
            { "take out every third note", Selected::upper, [] (const List& a, const List& b)
              {
                  if (b.size() != 8) return false;
                  for (size_t i = 0; i < 8; ++i) if (! near (b[i].mc, a[i + i / 2].mc)) return false;
                  return true;
              } },
            { "double every note with the octave below it", Selected::upper, [] (const List& a, const List& b)
              {
                  bool ok = b.size() == 24;
                  for (size_t i = 0; ok && i < 12; ++i) ok = near (b[2 * i].mc, a[i].mc - 1200) && near (b[2 * i + 1].mc, a[i].mc) && near (b[2 * i].onset, a[i].onset) && near (b[2 * i].dur, a[i].dur);
                  return ok;
              } },
            { "round all pitches to the nearest semitone", Selected::all, eachNote ([] (const N& a, const N& b) { return near (std::fmod (b.mc, 100.0), 0.0, 0.01) && near (a.mc, b.mc, 50.01) && sameTime (a, b); }) },
            { "stretch the passage to twice its length, counted from the first note", Selected::upper, eachNote ([] (const N& a, const N& b) { return near (b.onset, 1000 + 2 * (a.onset - 1000)) && near (b.dur, 2 * a.dur) && near (a.mc, b.mc); }) },
            { "leave out all notes that are softer than velocity 60", Selected::upper, [] (const List& a, const List& b)
              {
                  size_t loud = 0;
                  for (const auto& n : a) if (n.vel >= 60) ++loud;
                  for (const auto& n : b) if (n.vel < 60) return false;
                  return b.size() == loud;
              } },
            { "give every note a random velocity between 40 and 100", Selected::all, [] (const List& a, const List& b)
              {
                  std::set<int> kinds;
                  for (const auto& n : b) { if (n.vel < 40 || n.vel > 100) return false; kinds.insert ((int) n.vel); }
                  return a.size() == b.size() && kinds.size() > 5;
              } },
            { "arpeggiate the chords upwards, 60 ms from note to note", Selected::lower, [] (const List& a, const List& b)
              {
                  if (a.size() != b.size()) return false;
                  for (size_t i = 0; i < b.size(); ++i) if (! near (b[i].mc, a[i].mc) || ! near (b[i].onset, a[i].onset + 60.0 * (double) (i % 3))) return false;
                  return true;
              } },
            { "replace every note by four equal repeated notes that fill its length", Selected::upper, [] (const List& a, const List& b)
              {
                  bool ok = b.size() == 48;
                  for (size_t i = 0; ok && i < 48; ++i) ok = near (b[i].mc, a[i / 4].mc) && near (b[i].onset, a[i / 4].onset + 75.0 * (double) (i % 4)) && b[i].dur <= 76.0;
                  return ok;
              } },
            { "shift all frequencies up by 30 Hz", Selected::upper, eachNote ([] (const N& a, const N& b)
              {
                  const double hz = 442.0 * std::pow (2.0, (a.mc - 6900) / 1200) + 30;
                  return near (b.mc, 6900 + 1200 * std::log2 (hz / 442.0), 2.0) && near (a.onset, b.onset);
              }) },
            { "reverse the values of the curve in slot 2 and leave the times of its points", Selected::upper, eachNote ([] (const N& a, const N& b)
              { return b.curve.size() == 3 && near (b.curve[0], a.curve[2], 0.01) && near (b.curve[1], a.curve[1], 0.01) && near (b.curve[2], a.curve[0], 0.01) && near (a.mc, b.mc); }) },
            { "draw a straight line in slot 2 of every note, from the bottom to the top of the slot's range", Selected::all, eachNote ([] (const N& a, const N& b)
              { return b.curve.size() >= 2 && b.curve.front() < 0.01 && b.curve.back() > 0.99 && near (a.mc, b.mc); }) },
            { "a chromatic scale of 13 notes up from middle C, each 200 ms long, one after the other", Selected::nothing, [] (const List&, const List& b)
              {
                  bool ok = b.size() == 13;
                  for (size_t i = 0; ok && i < 13; ++i) ok = near (b[i].mc, 6000 + 100.0 * (double) i) && near (b[i].onset - b[0].onset, 200.0 * (double) i) && near (b[i].dur, 200);
                  return ok;
              } },
            { "one chord of 4 seconds with the first 16 partials of a harmonic series on mc 2400", Selected::nothing, [] (const List&, const List& b)
              {
                  bool ok = b.size() == 16;
                  for (size_t i = 0; ok && i < 16; ++i) ok = near (b[i].mc, 2400 + 1200 * std::log2 ((double) i + 1), 2.0) && near (b[i].onset, b[0].onset) && near (b[i].dur, 4000);
                  return ok;
              } },
            { "a line of 20 random quarter-tone pitches between mc 4800 and 7200, with random lengths between 100 and 500 ms, each note starting where the last one ends", Selected::nothing, [] (const List&, const List& b)
              {
                  bool ok = b.size() == 20;
                  for (size_t i = 0; ok && i < 20; ++i)
                      ok = near (std::fmod (b[i].mc, 50.0), 0.0, 0.01) && b[i].mc >= 4800 && b[i].mc <= 7200 && b[i].dur >= 99 && b[i].dur <= 501
                           && (i == 0 || near (b[i].onset, b[i - 1].onset + b[i - 1].dur, 2.0));
                  return ok;
              } },
            { "two voices: four long notes of 2 seconds in the first, and in the second sixteen notes of 500 ms", Selected::nothing, [] (const List&, const List& b)
              {
                  int longOnes = 0, shortOnes = 0;
                  std::set<int> voices;
                  for (const auto& n : b) { voices.insert (n.voice); if (near (n.dur, 2000)) ++longOnes; else if (near (n.dur, 500)) ++shortOnes; }
                  return b.size() == 20 && longOnes == 4 && shortOnes == 16 && voices.size() == 2;
              } },
            { "move every pitch to the nearest partial of a harmonic series on mc 2400", Selected::upper, eachNote ([] (const N& a, const N& b)
              {
                  // (Nearest in pitch, or nearest in Hz: both are a fair reading.)
                  const double byHertz = 2400 + 1200 * std::log2 (std::max (1.0, std::round (std::pow (2.0, (a.mc - 2400) / 1200))));
                  if (near (b.mc, byHertz, 2.0)) return near (a.onset, b.onset);
                  double best = 1e9;
                  for (int k = 1; k <= 64; ++k) if (const double p = 2400 + 1200 * std::log2 ((double) k); std::abs (p - a.mc) < std::abs (best - a.mc)) best = p;
                  return near (b.mc, best, 2.0) && near (a.onset, b.onset);
              }) },
            { "keep the pitches, but let the time from one onset to the next go evenly from 600 ms down to 100 ms", Selected::upper, [] (const List& a, const List& b)
              {
                  bool ok = a.size() == b.size() && b.size() == 12;
                  // (Counted over the eleven distances, or over the twelve notes with the last one's distance not heard.)
                  const double step = ok ? 600.0 - (b[2].onset - b[1].onset) : 0.0;
                  ok = ok && (near (step, 50.0, 1.0) || near (step, 500.0 / 11.0, 1.0));
                  for (size_t i = 0; ok && i + 1 < 12; ++i) ok = near (b[i + 1].onset - b[i].onset, 600.0 - step * (double) i, 6.0) && near (a[i].mc, b[i].mc);
                  return ok;
              } },
            { "shuffle the pitches at random but keep the rhythm", Selected::upper, [] (const List& a, const List& b)
              {
                  bool ok = a.size() == b.size() && sortedPitches (a) == sortedPitches (b), other = false;
                  for (size_t i = 0; ok && i < a.size(); ++i) { ok = near (a[i].onset, b[i].onset); other = other || ! near (a[i].mc, b[i].mc); }
                  return ok && other;
              } },
            { "let the notes of the voice \"lower\" begin 250 ms later and leave the other voice as it is", Selected::all, [] (const List& a, const List& b)
              {
                  if (a.size() != b.size()) return false;
                  for (int v = 0; v < 2; ++v)
                  {
                      List x, y;
                      for (const auto& n : a) if (n.voice == v) x.push_back (n);
                      for (const auto& n : b) if (n.voice == v) y.push_back (n);
                      if (x.size() != y.size()) return false;
                      for (size_t i = 0; i < x.size(); ++i) if (! near (y[i].onset, x[i].onset + 250.0 * v) || ! near (x[i].mc, y[i].mc)) return false;
                  }
                  return true;
              } },
        };
        return all;
    }

    /** What a script makes of a ground: the notes before, and the notes that stand there after it. */
    bool isRight (const Case& one, const helper::Ground& g, const juce::String& source)
    {
        script::Engine engine;
        script::Run run;
        script::Product product;
        const auto attempt = helper::tryOut (g, source, engine, &run, &product);
        if (! attempt.passed) return false;
        const auto was = notesOf (g.session.roll, g.session.notes, g.session.reading);
        const auto now = product.what == script::Product::newSnippet ? everyNote (product.roll) : notesOf (product.roll, product.notes, g.session.reading);
        return one.right (was, now);
    }

    // --- Stand-ins -----------------------------------------------------------------------------------

    /** Gives fixed answers, one after the other, and keeps what it was told. */
    struct StandIn : public helper::Model
    {
        std::vector<juce::String> answers;
        std::vector<std::vector<helper::Message>> heard;
        std::function<void()> meanwhile;
        int waitMs = 0, readTokens = 0;
        helper::Answer ask (const std::vector<helper::Message>& talk, const std::atomic<bool>& stop, double seconds, const std::function<void (int, int)>& progress) override
        {
            heard.push_back (talk);
            helper::Answer answer;
            if (progress) progress (10, 0);
            if (meanwhile) meanwhile();
            for (int t = 0; t < waitMs; t += 10)
            {
                if (stop) { answer.stopped = true; return answer; }
                if (t > seconds * 1000.0) { answer.timeUp = true; return answer; }
                juce::Thread::sleep (10);
            }
            const auto at = juce::jmin (heard.size(), answers.size());
            answer.text = at > 0 ? answers[at - 1] : juce::String();
            answer.ok = answer.text.isNotEmpty();
            answer.readTokens = readTokens;
            return answer;
        }
    };

    /** A server of one talk after the other: hands each request to `answer`, which writes back what it likes. */
    struct SmallServer : public juce::Thread
    {
        SmallServer() : juce::Thread ("small server") { listener.createListener (0, "127.0.0.1"); port = listener.getBoundPort(); }
        ~SmallServer() override { signalThreadShouldExit(); listener.close(); stopThread (3000); }
        void run() override
        {
            while (! threadShouldExit())
            {
                std::unique_ptr<juce::StreamingSocket> socket (listener.waitForNextConnection());
                if (socket == nullptr) break;
                juce::MemoryBlock got;
                char buffer[4096];
                for (;;)
                {
                    if (socket->waitUntilReady (true, 2000) != 1) break;
                    const int n = socket->read (buffer, sizeof (buffer), false);
                    if (n <= 0) break;
                    got.append (buffer, (size_t) n);
                    const auto text = got.toString();
                    const int head = text.indexOf ("\r\n\r\n");
                    if (head >= 0 && (int) got.getSize() >= head + 4 + text.fromFirstOccurrenceOf ("Content-Length: ", false, true).getIntValue()) break;
                }
                const auto request = got.toString();
                { const juce::ScopedLock lock (guard); requests.add (request); }
                answer (*socket, request);
            }
        }
        static void write (juce::StreamingSocket& socket, const juce::String& text)     { socket.write (text.toRawUTF8(), (int) text.getNumBytesAsUTF8()); }
        static void chunk (juce::StreamingSocket& socket, const juce::String& text)
        {
            write (socket, juce::String::toHexString ((int) text.getNumBytesAsUTF8()) + "\r\n" + text + "\r\n");
        }
        juce::StringArray heard()       { const juce::ScopedLock lock (guard); return requests; }

        juce::StreamingSocket listener;
        int port = 0;
        juce::CriticalSection guard;
        juce::StringArray requests;
        std::function<void (juce::StreamingSocket&, const juce::String&)> answer;
    };

    juce::String event (const juce::String& words)
    {
        return "data: {\"choices\":[{\"index\":0,\"delta\":{\"content\":" + juce::JSON::toString (juce::var (words), true) + "}}]}\n\n";
    }
}

// --- The ordinary checks -------------------------------------------------------------------------------

void testHelper()
{
    line ("## 74. The helper that writes scripts (stage 18a)");
    line();
    line ("With the address of a model server in the preferences, the script window has a field in which a script is described in words. A language model on this computer or in the home "
          "network writes it; Maket tries it on a copy of the roll and hands an error back with its line; only a script that ran comes into the editor, and it is not applied. "
          "These checks use no model: a stand-in gives fixed answers, and a small server inside the test program speaks as a model server does. How good a real model is, is measured by "
          "`./build.sh bench` on the machine that has one.");
    line();
    line ("| Check | Result |");
    line ("|---|---|");

    // --- The address ---
    {
        helper::Address a;
        auto takes = [&a] (const char* text, const char* shown) { return helper::readAddress (text, a).wasOk() && a.shown() == shown; };
        const bool taken = takes ("127.0.0.1:11434", "127.0.0.1:11434") && takes (" http://localhost:1234/v1/ ", "127.0.0.1:1234") && takes ("192.168.1.20:8000", "192.168.1.20:8000")
                           && takes ("http://studio.local:8080/api/v1", "studio.local:8080/api") && takes ("10.0.0.4:1", "10.0.0.4:1") && takes ("gpu:8000/v1/chat/completions", "gpu:8000");
        bool refused = true;
        for (const auto* text : { "", "127.0.0.1", "https://api.example.com/v1", "api.example.com:80", "8.8.8.8:80", "172.32.0.1:80", "192.168.1:80", "localhost:0", "localhost:99999", "a b:80", "localhost:80\r\nX: y",
                                  "127.0.0.1@example.com:80", "127.0.0.1.example.com:80" })
            refused = refused && helper::readAddress (text, a).failed() && ! a.isSet();
        checkRow (taken && refused, "The address of a model server is read as it is typed (`127.0.0.1:11434`, `http://localhost:1234/v1`, a computer of the home network); one on the internet, one with "
                                    "https, one without a port and anything else is refused, with the reason in words");
        maket::Settings settings (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("maket-helper-settings.json"));
        const bool off = settings.get ("helperAddress").isEmpty() && settings.isOn ("helperSeesNotes") && settings.isOn ("helperUsesScripts") && settings.getInt ("helperTries") == 3;
        checkRow (off && settings.set ("helperAddress", "http://localhost:11434/v1").wasOk() && settings.get ("helperAddress") == "127.0.0.1:11434" && settings.set ("helperAddress", "example.com:80").failed()
                      && settings.set ("helperAddress", "").wasOk(),
                  "The preferences of the helper: no address when new, so there is no helper and nothing is sent; the selected notes are seen and saved scripts serve as examples (Joost's words on H4 and "
                  "H5); three tries");
    }

    // --- The card ---
    {
        const auto& card = helper::card();
        bool all = card.length() > 3000 && card.length() < 20000;
        juce::String missing;
        for (const auto* name : { "notes()", "mapNotes(", "chordSeq(", "hairpin(", "harmSeries(", "randInt(", "interpolation(" }) if (! card.contains (name)) missing << name << " ";
        for (const auto& c : maket::edition::commands())
            if (juce::String (c.id) != maket::edition::scriptCommand && c.needs != maket::edition::Command::readsOnly && ! card.contains ("edition(\"" + juce::String::fromUTF8 (c.label) + "\"")) missing << c.label << " ";
        checkRow (all && missing.isEmpty(), "What a model is told of Maket (\"the card\") is made of Maket's own tables: every function `help()` lists and every Edition command a script can call, with its "
                                            "settings; " + juce::String (card.length()) + " signs" + (missing.isEmpty() ? juce::String() : " (missing: " + missing + ")"));

        // Every example in it runs.
        int examples = 0, run = 0;
        for (auto rest = card.fromFirstOccurrenceOf ("EXAMPLE 1", true, false); rest.contains ("```js"); rest = rest.fromFirstOccurrenceOf ("```js", false, false).fromFirstOccurrenceOf ("```", false, false))
        {
            script::Engine engine;
            ++examples;
            if (helper::tryOut (ground (examples == 2 ? Selected::nothing : Selected::all), rest.fromFirstOccurrenceOf ("```js", false, false).upToFirstOccurrenceOf ("```", false, false), engine).passed) ++run;
        }
        checkRow (examples == 4 && run == 4, "The four examples in the card run as they stand");
    }

    // --- What goes with a request ---
    {
        auto g = ground (Selected::all);
        g.libraries.push_back ({ "Spectra", "// Ring modulates two chords: all sums and differences.\nfunction ringModulate(a, b, approx = 50) { return a; }\n// Sorts a list.\nfunction sorted(l) { return l; }\n"
                                            "// The nearest prime number.\nfunction nearPrime(x) { return x; }\n" });
        g.scripts.push_back ({ "Examples - Spectra", "const examples = {\n  // x\n  ringModulate: () => ringModulate([6000], [6400]),\n};\n" + juce::String::repeatedString ("// filler\n", 400) });
        g.scripts.push_back ({ "Ring with a drone", "// Ring modulation of the selection with a drone.\nreturn notes();\n" });
        g.scripts.push_back ({ "Something else", "// Waltz.\nreturn notes();\n" });
        helper::Request request;
        request.words = "ring modulation of the chords with middle C";
        const auto text = helper::requestText (g, request);
        checkRow (text.contains ("ringModulate(a, b, approx = 50): Ring modulates two chords") && text.contains ("For example: ringModulate([6000], [6400])") && text.contains ("Ring modulation of the selection with a drone")
                      && ! text.contains ("nearPrime") && ! text.contains ("Waltz") && ! text.contains ("filler"),
                  "Of the libraries and saved scripts only what is near to the request goes with it: a function that shares its words, with its help line and the call from the library's file of examples; "
                  "a short script on the same subject; not the rest");
        const auto told = helper::situation (g);
        g.showNotes = false;
        const auto less = helper::situation (g);
        checkRow (told.contains ("Voice 0: \"upper\"") && told.contains ("24 notes are selected") && told.contains ("The first 16 of them") && told.contains ("onset: 1000, mc: 6000, dur: 300")
                      && less.contains ("24 notes are selected") && ! less.contains ("mc: 6000") && helper::situation (ground (Selected::nothing)).contains ("NOTHING IS SELECTED"),
                  "The snippet in words: its voices with their curve slots, how many notes are selected and the first 16 of them; with that preference off no note is told; with nothing selected the model is told "
                  "to make new material");
        const auto chat = helper::textForChat (&g, "return notes();");
        g.showNotes = true;
        checkRow (chat.startsWith (helper::card()) && chat.contains ("return notes();") && chat.contains ("Voice 1: \"lower\"") && helper::textForChat (&g, {}) .contains ("24 notes are selected")
                      && ! helper::textForChat (&g, {}).contains ("mc: 6000"),
                  "*Copy for a chat* gives the card, the voices and the script in the editor as one text; the selected notes are not in it, whatever the preference says");
    }

    // --- The script out of an answer ---
    {
        const auto plain = helper::takeScript ("PLAN: Up a tone.\n```js\nreturn 1;\n```\n");
        const auto thinking = helper::takeScript ("<think>maybe ```js\nwrong();\n``` no</think>\n**Plan:** Up.\n```javascript\n// up\nreturn 2;\n```\nHope this helps!");
        const auto open = helper::takeScript ("PLAN: x\n```js\nreturn 3;");
        const auto bare = helper::takeScript ("PLAN: x\nreturn mapNotes(n => { n.mc += 1; });");
        const auto words = helper::takeScript ("Line 6 makes the notes softer.");
        checkRow (plain.plan == "Up a tone." && plain.script == "return 1;\n" && thinking.plan == "Up." && thinking.script == "// up\nreturn 2;\n" && open.script == "return 3;\n"
                      && bare.script.startsWith ("return mapNotes") && words.script.isEmpty() && words.words == "Line 6 makes the notes softer." && helper::takeScript ("<think>on and on").script.isEmpty(),
                  "The script is taken out of an answer in the forms models write: between fences, with thoughts before it or remarks behind it, with the last fence forgotten, without fences; an answer in words "
                  "is told as words");
    }

    // --- The loop ---
    {
        const auto g = ground (Selected::upper);
        StandIn model;
        model.answers = { "PLAN: A quarter tone up.\n```js\n// up\nreturn mapNotes(n => {\n  n.mc += quarter;\n});\n```", "PLAN: Again.\n```js\nreturn mapNotes(n => { n.mc += 50; });\n```" };
        helper::Helper h (model);
        juce::StringArray told;
        h.onTold = [&told] (const helper::Told& one) { if (one.kind == helper::Told::step) told.add (one.text); };
        helper::Request request;
        request.words = "a quarter tone up";
        const auto before = everyNote (g.session.roll);
        const auto result = h.run (g, request);
        const auto after = everyNote (g.session.roll);
        const auto back = model.heard.size() == 2 ? model.heard[1].back().content : juce::String();
        checkRow (result.ok && result.attempts.size() == 2 && ! result.attempts[0].passed && result.attempts[0].line == 3 && result.outcome == "12 notes changed" && result.plan == "A quarter tone up."
                      && back.contains ("Line 3, `n.mc += quarter;`") && back.contains ("quarter") && back.contains ("is not defined") && told.joinIntoString ("|").contains ("Try 1: Line 3"),
                  "A script that fails goes back to the model with the line and the error (\"" + result.attempts[0].outcome + "\"); the second one ran and is given on, with how it went: " + result.outcome);
        bool same = before.size() == after.size();
        for (size_t i = 0; same && i < before.size(); ++i) same = near (before[i].mc, after[i].mc, 0.0001);
        checkRow (same, "The trials are on copies: the roll the helper was handed is as it was");
    }
    {
        const auto g = ground (Selected::upper);
        auto outcomeOf = [&g] (const char* source) { script::Engine engine; return helper::tryOut (g, source, engine); };
        const auto nothing = outcomeOf ("const a = 1;"), same = outcomeOf ("return notes();"), wrong = outcomeOf ("return [{ onset: 'x', mc: 6000, dur: 1, vel: 1, voice: 0 }];"), syntax = outcomeOf ("return mapNotes(n => {"),
                   posts = outcomeOf ("post(notes().length);"),
                   away = outcomeOf ("return [];"), some = outcomeOf ("return notes().slice(3);");
        script::Engine engine;
        const auto empty = helper::tryOut (ground (Selected::nothing), "return mapNotes(n => { n.mc += 1; });", engine);
        checkRow (! nothing.passed && ! same.passed && ! wrong.passed && ! syntax.passed && ! empty.passed && empty.outcome.contains ("chordSeq") && posts.passed && ! away.passed && some.passed,
                  "A script that runs without doing anything does not pass: one that returns nothing, one that returns every note as it was, one with notes that cannot be used, one that changes a selection that "
                  "is empty, one that takes every note away; one that only writes in the console does");
    }
    {
        const auto g = ground (Selected::upper);
        StandIn model;
        model.answers = { "PLAN: x\n```js\nreturn nope();\n```" };
        helper::Helper h (model);
        helper::Request request;
        request.words = "x";
        const auto spent = h.run (g, request);
        const bool counted = ! spent.ok && spent.attempts.size() == 3 && model.heard.size() == 3 && spent.script.isEmpty() && spent.problem.contains ("3 tries") && model.heard[1].back().content.contains ("There is no nope in Maket");

        StandIn hides;
        hides.answers = { "```js\nconst notes = notes();\nreturn notes;\n```" };
        helper::Helper named (hides);
        named.run (g, request);
        const bool hinted = hides.heard.size() == 3 && hides.heard[1].back().content.contains ("notes is a name of Maket's")
                            && ! hides.heard[1].back().content.contains ("the same script") && hides.heard[2].back().content.contains ("the same script");

        StandIn slow;
        slow.answers = model.answers;
        slow.waitMs = 5000;
        helper::Helper late (slow);
        request.seconds = 1.2;
        const auto tooLate = late.run (g, request);
        request.seconds = 60;
        helper::Helper stopped (slow);
        std::thread other ([&stopped] { juce::Thread::sleep (150); stopped.stop(); });
        const auto ended = stopped.run (g, request);
        other.join();
        StandIn loops;
        loops.answers = { "```js\nwhile (true) {}\n```" };
        helper::Helper inTrial (loops);
        std::thread third ([&inTrial] { juce::Thread::sleep (300); inTrial.stop(); });
        const auto broken = inTrial.run (g, request);
        third.join();
        checkRow (counted && hinted && ! tooLate.ok && tooLate.problem.contains ("was up") && tooLate.seconds < 3.0 && ended.stopped && ended.seconds < 1.0 && broken.stopped && broken.seconds < 2.0,
                  "A script that calls what is not there, or hides a function behind a variable of the same name, is told so in words the model can use, and so is a script that comes back unchanged; the helper gives up after its three tries, and after its time; Stop ends it while the model writes, and while a script is on trial");
    }
    {
        // The script in the editor, and a question about it; a server that cuts the request; a library that does not read.
        auto g = ground (Selected::upper);
        StandIn model;
        model.answers = { "It raises every note by a quarter tone." };
        model.readTokens = 400;
        helper::Helper h (model);
        helper::Request request;
        request.words = "what does this do?";
        request.script = "return mapNotes(n => { n.mc += 50; });";
        const auto answer = h.run (g, request);
        const bool asked = ! answer.ok && answer.words == "It raises every note by a quarter tone." && answer.problem.isEmpty() && model.heard[0].back().content.contains (request.script);
        checkRow (asked && answer.remark.contains ("400 tokens"), "The script in the editor goes with a request to change it, and a question about it is answered in words; a server that read far less than it was sent "
                                                                  "(its context length is too small) is named as the cause");
        g.libraries.push_back ({ "Broken", "function a( {\n" });
        StandIn good;
        good.answers = { "```js\nreturn mapNotes(n => { n.mc += 50; });\n```" };
        helper::Helper beside (good);
        const auto blocked = beside.run (g, request);
        checkRow (! blocked.ok && good.heard.size() == 1 && blocked.problem.contains ("Broken"), "A library that cannot be read is told at once: no other try would help");
    }

    // --- The way to the server ---
    {
        SmallServer server;
        helper::Address address;
        helper::readAddress ("127.0.0.1:" + juce::String (server.port), address);
        std::atomic<bool> stop { false };
        server.answer = [] (juce::StreamingSocket& socket, const juce::String& request)
        {
            if (request.startsWith ("GET /v1/models")) { SmallServer::write (socket, "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: 61\r\n\r\n{\"data\":[{\"id\":\"nomic-embed-text\"},{\"id\":\"small:4b\"}], \"x\":10}"); return; }
            SmallServer::write (socket, "HTTP/1.1 200 OK\r\nContent-Type: text/event-stream\r\nTransfer-Encoding: chunked\r\n\r\n");
            // (Cut in the middle of an event, and in the middle of a sign of three bytes.)
            const auto text = "data: {\"choices\":[{\"delta\":{\"reasoning_content\":\"hm\"}}]}\n\n" + event ("PLAN: one\n") + event (juce::String::fromUTF8 ("two \xe2\x99\xaf")) ;
            const auto first = text.substring (0, 70), second = text.substring (70);
            SmallServer::chunk (socket, first);
            juce::Thread::sleep (20);
            SmallServer::chunk (socket, second);
            SmallServer::chunk (socket, "data: {\"choices\":[],\"usage\":{\"prompt_tokens\":1234}}\n\ndata: [DONE]\n\n");
            SmallServer::write (socket, "0\r\n\r\n");
        };
        server.startThread();
        helper::ServerModel model (address, {}, "secret");
        int most = 0, thought = 0;
        const auto answer = model.ask ({ { "system", "s" }, { "user", juce::String::fromUTF8 ("\"quoted\" \xc3\xa9\nline") } }, stop, 5.0, [&] (int a, int t) { most = juce::jmax (most, a); thought = juce::jmax (thought, t); });
        const auto heard = server.heard();
        const auto sent = heard.size() == 2 ? juce::JSON::parse (heard[1].fromFirstOccurrenceOf ("\r\n\r\n", false, false)) : juce::var();
        checkRow (answer.ok && answer.text == juce::String::fromUTF8 ("PLAN: one\ntwo \xe2\x99\xaf") && answer.readTokens == 1234 && model.modelName() == "small:4b" && most > 5 && thought == 2
                      && sent["model"].toString() == "small:4b" && sent["messages"][1]["content"].toString() == juce::String::fromUTF8 ("\"quoted\" \xc3\xa9\nline") && sent["reasoning_effort"].toString() == "none"
                      && heard[1].contains ("Authorization: Bearer secret") && heard[1].startsWith ("POST /v1/chat/completions HTTP/1.1"),
                  "A model server is spoken to in the form Ollama, LM Studio, oMLX and llama.cpp share: with no model named the first that can hold a talk is taken from its list, the answer is read while it comes in, "
                  "in whatever pieces it arrives, and the model is asked not to think at length first");
    }
    {
        SmallServer server;
        helper::Address address;
        helper::readAddress ("127.0.0.1:" + juce::String (server.port), address);
        std::atomic<bool> stop { false };
        server.answer = [] (juce::StreamingSocket& socket, const juce::String& request)
        {
            if (request.contains ("\"model\": \"gone\"") || request.contains ("\"model\":\"gone\""))
                SmallServer::write (socket, "HTTP/1.1 404 Not Found\r\nContent-Type: application/json\r\nContent-Length: 40\r\n\r\n{\"error\":{\"message\":\"model not found!!\"}}");
            else if (request.contains ("reasoning_effort"))
                SmallServer::write (socket, "HTTP/1.1 400 Bad Request\r\nConnection: close\r\n\r\n{\"error\":\"unknown field\"}");
            else if (request.contains ("silent")) juce::Thread::sleep (1500);
            else SmallServer::write (socket, "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nConnection: close\r\n\r\n{\"choices\":[{\"message\":{\"content\":\"plain\"}}]}");
        };
        server.startThread();
        helper::ServerModel gone (address, "gone"), other (address, "other");
        const auto missing = gone.ask ({ { "user", "x" } }, stop, 5.0, {});
        const auto plain = other.ask ({ { "user", "x" } }, stop, 5.0, {});
        std::thread ends ([&stop] { juce::Thread::sleep (150); stop = true; });
        const auto from = juce::Time::getMillisecondCounterHiRes();
        const auto broken = other.ask ({ { "user", "silent" } }, stop, 10.0, {});
        const auto took = juce::Time::getMillisecondCounterHiRes() - from;
        ends.join();
        helper::Address nobody;
        juce::StreamingSocket unused;
        unused.createListener (0, "127.0.0.1");
        helper::readAddress ("127.0.0.1:" + juce::String (unused.getBoundPort()), nobody);
        unused.close();
        std::atomic<bool> go { false };
        const auto none = helper::ServerModel (nobody, "x").ask ({ { "user", "x" } }, go, 5.0, {});
        checkRow (! missing.ok && missing.error.contains ("\"gone\"") && missing.error.contains ("model not found!!") && plain.ok && plain.text == "plain" && broken.stopped && took < 1000.0
                      && ! none.ok && none.error.contains ("No model server answers"),
                  "What goes wrong is said in words: a model the server does not have, no server at the address; a server that does not know the fields that turn thinking off is asked again without them; "
                  "Stop breaks the connection off at once");
    }

    // --- The requests of the bench ---
    {
        // For each request a script that does it, written by hand, and that script passes the request's own check.
        const char* const byHand[] =
        {
            "return mapNotes(n => { n.mc += 50; });",
            "return mapNotes(n => { n.dur /= 2; });",
            "const p = notes().map(n => n.mc).reverse(); return mapNotes((n, i) => { n.mc = p[i]; });",
            "return mapNotes(n => { n.mc = 12000 - n.mc; });",
            "return mapNotes((n, i) => { n.vel = Math.round(30 + 80 * i / 11); });",
            "return mapNotes((n, i) => i % 3 === 2 ? null : n);",
            "return mapNotes(n => [n, { ...n, id: undefined, mc: n.mc - 1200 }]);",
            "return mapNotes(n => { n.mc = approxM(n.mc, 2); });",
            "return mapNotes(n => { n.onset = 1000 + 2 * (n.onset - 1000); n.dur *= 2; });",
            "return mapNotes(n => n.vel < 60 ? null : n);",
            "return mapNotes(n => { n.vel = randInt(40, 100); });",
            "const at = {}; return mapNotes(n => { const k = n.onset; at[k] = (at[k] ?? -1) + 1; n.onset += 60 * at[k]; });",
            "return mapNotes(n => repeatN(i => ({ ...n, id: i ? undefined : n.id, onset: n.onset + i * n.dur / 4, dur: n.dur / 4 }), 4));",
            "return mapNotes(n => { n.mc = fToMc(mcToF(n.mc) + 30); });",
            "return mapNotes(n => { const v = n.slots[2].map(p => p[1]).reverse(); n.slots[2].forEach((p, i) => { p[1] = v[i]; }); });",
            "return mapNotes(n => { const s = roll.voices[n.voice].slots[2]; n.slots[2] = [[0, s.low, 0], [1, s.high, 0]]; });",
            "return melody(arithmSer(6000, 7200, 100), 200);",
            "return chordSeq({ mc: [harmSeries(2400, 16)], dur: 4000 });",
            "return melody(repeatN(() => 4800 + 50 * randInt(0, 48), 20), repeatN(() => randInt(100, 500), 20));",
            "return [melody([6000, 6200, 6400, 6500], 2000), melody(repeatN(i => 4800 + 100 * i, 16), 500)];",
            "const s = harmSeries(2400, 64); return mapNotes(n => { n.mc = s.reduce((a, b) => Math.abs(b - n.mc) < Math.abs(a - n.mc) ? b : a); });",
            "const t = dxToX(notes()[0].onset, interpolation(600, 100, 11)); return mapNotes((n, i) => { n.onset = t[i]; });",
            "const p = permutRandom(notes().map(n => n.mc)); return mapNotes((n, i) => { n.mc = p[i]; });",
            "return mapNotes(n => { if (n.voice === 1) n.onset += 250; });"
        };
        int right = 0, fooled = 0;
        juce::String not_;
        const auto& all = cases();
        for (size_t i = 0; i < all.size() && i < std::size (byHand); ++i)
        {
            const auto g = ground (all[i].selected);
            if (isRight (all[i], g, byHand[i])) ++right; else not_ << (int) i + 1 << " ";
            // (A script that does something else must not pass: everything a semitone up, or one lonely note.)
            if (isRight (all[i], g, all[i].selected == Selected::nothing ? "return melody([6000], 100);" : "return mapNotes(n => { n.mc += 100; });")) ++fooled;
        }
        checkRow (all.size() == std::size (byHand) && right == (int) all.size() && fooled == 0,
                  "The bench has " + juce::String ((int) all.size()) + " requests, each with a check of the result; a script written by hand passes each of them, and one that does something else passes none"
                      + (not_.isEmpty() ? juce::String() : " (not: " + not_ + ")"));
    }
    line();
}

// --- The bench ------------------------------------------------------------------------------------------

int runHelperBench (const juce::StringArray& args, const juce::File& outDir)
{
    juce::String where, modelName, key;
    juce::File folder = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Maket/Scripts");
    int first = 1, last = (int) cases().size();
    double seconds = 180.0;
    for (int i = 0; i < args.size(); ++i)
    {
        const auto next = [&] { return i + 1 < args.size() ? args[++i] : juce::String(); };
        if (args[i] == "--key") key = next();
        else if (args[i] == "--scripts") folder = juce::File::getCurrentWorkingDirectory().getChildFile (next());
        else if (args[i] == "--from") first = next().getIntValue();
        else if (args[i] == "--to") last = next().getIntValue();
        else if (args[i] == "--seconds") seconds = next().getDoubleValue();
        else if (where.isEmpty()) where = args[i];
        else modelName = args[i];
    }
    helper::Address address;
    if (const auto read = helper::readAddress (where, address); read.failed())
    {
        std::cout << read.getErrorMessage() << std::endl << "./build.sh bench 127.0.0.1:11434 name-of-the-model" << std::endl;
        return 1;
    }
    helper::ServerModel model (address, modelName, key);
    const script::Shelf shelf (folder);
    helper::NamedTexts scripts;
    for (const auto& name : shelf.saved()) scripts.push_back ({ name, shelf.sourceOf (name) });
    std::cout << "The bench of the helper: " << address.shown() << (modelName.isNotEmpty() ? ", " + modelName : juce::String()) << ", with " << scripts.size() << " saved scripts from "
              << folder.getFullPathName() << std::endl;

    int asked = 0, atOnce = 0, passed = 0, wrong = 0;
    std::vector<double> times;
    juce::String rows, scriptsWritten, remark;
    const auto percent = [&asked] (int n) { return juce::String (n) + " of " + juce::String (asked) + " (" + juce::String (juce::roundToInt (100.0 * n / juce::jmax (1, asked))) + " %)"; };
    juce::File file;
    // (Written after every request, so that a bench that is broken off leaves what it had.)
    const auto writeReport = [&]
    {
        std::sort (times.begin(), times.end());
        juce::String text;
        text << "# The helper's bench: " << model.modelName() << "\n\n"
             << "Machine: " << juce::SystemStats::getCpuModel() << ", " << juce::SystemStats::getOperatingSystemName() << ". Date: " << juce::Time::getCurrentTime().toString (true, true) << ". Stage " << MAKET_BUILD_STAGE << ".\n\n"
             << "| Number | Value | Aim |\n|---|---|---|\n"
             << "| Right at the first answer | " << percent (atOnce) << " | |\n"
             << "| Right within three tries | " << percent (passed) << " | 85 % |\n"
             << "| Ran, but did something else | " << percent (wrong) << " | at most 5 % |\n"
             << "| Seconds to a right script, the middle value | " << (times.empty() ? juce::String ("none") : juce::String (times[times.size() / 2], 1)) << " | 20 |\n"
             << "| Length of what every request holds | " << juce::roundToInt (helper::card().length() / 3.5) << " tokens, about | |\n\n"
             << (remark.isNotEmpty() ? remark + "\n\n" : juce::String())
             << "| | Request | Result | Tries | Seconds |\n|---|---|---|---|---|\n" << rows << "\n## The scripts\n\n" << scriptsWritten;
        file = outDir.getChildFile ("helper-bench-" + juce::File::createLegalFileName (model.modelName().fromLastOccurrenceOf ("/", false, false).replaceCharacter (':', '-')) + ".md");
        outDir.createDirectory();
        file.replaceWithText (text, false, false, "\n");
    };

    for (int i = juce::jmax (1, first); i <= juce::jmin (last, (int) cases().size()); ++i)
    {
        const auto& one = cases()[(size_t) i - 1];
        auto g = ground (one.selected);
        g.libraries = shelf.libraries();
        g.scripts = scripts;
        helper::Request request;
        request.words = juce::String::fromUTF8 (one.words);
        request.seconds = seconds;
        helper::Helper h (model);
        const auto result = h.run (g, request);
        if (result.remark.isNotEmpty()) remark = result.remark;
        if (result.attempts.empty() && ! result.problem.contains ("was up")) { std::cout << result.problem << std::endl; return 1; }
        ++asked;
        const bool right = result.ok && isRight (one, g, result.script);
        if (right) { ++passed; times.push_back (result.seconds); if (result.attempts.size() == 1) ++atOnce; }
        else if (result.ok) ++wrong;
        const juce::String verdict (right ? "right" : result.ok ? "**ran, but did something else**" : "**no script that runs**");
        std::cout << "  " << i << ". " << one.words << ": " << verdict.removeCharacters ("*") << ", " << (int) result.attempts.size() << (result.attempts.size() == 1 ? " try, " : " tries, ") << juce::roundToInt (result.seconds) << " s" << std::endl;
        for (const auto& attempt : result.attempts) if (! attempt.passed) std::cout << "       " << attempt.outcome << std::endl;
        rows << "| " << i << " | " << one.words << " | " << verdict << " | " << (int) result.attempts.size() << " | " << juce::String (result.seconds, 1) << " |\n";
        scriptsWritten << "### " << i << ". " << one.words << "\n\n";
        for (const auto& attempt : result.attempts) scriptsWritten << "```js\n" << attempt.script.trim() << "\n```\n\n" << attempt.outcome << (attempt.line > 0 ? " (line " + juce::String (attempt.line) + ")" : juce::String()) << "\n\n";
        writeReport();
    }
    if (asked == 0) return 1;
    std::cout << "Right at once " << percent (atOnce) << ", within three tries " << percent (passed) << ", ran but did something else " << percent (wrong) << std::endl;
    if (remark.isNotEmpty()) std::cout << remark << std::endl;
    std::cout << "Written to " << file.getFullPathName() << std::endl;
    return 0;
}
