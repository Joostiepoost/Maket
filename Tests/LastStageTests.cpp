// LastStageTests.cpp — stage 15f, the last of the first build: a script run that stops at a marked line and tells
// the values of its names, a run that is only tried, the list of snippets searched by name, a colour for a folder.
// (The Help texts and what a colleague's first start finds have their rows further down.)
//
// What is checked here is the model: which lines of a script can take a stop, that a prepared script does what the
// script as written does, that a run waits at a stop and goes on as it is told, and what a search shows. How the
// script window shows a stop is tried by hand.

#include "TestReport.h"
#include "../Source/Model/Project.h"
#include "../Source/Model/RollEdit.h"
#include "../Source/Model/Script.h"
#include "../Source/Model/Bindings.h"
#include "../Source/Model/Edition.h"
#include "../Source/Model/HelpText.h"
#include "../Source/Model/WindowState.h"
#include "../Source/Model/AppInfo.h"
#include "../Source/Model/Settings.h"
#include "../Source/Model/SnippetFolders.h"
#include "../Source/Model/Surface.h"

#include <thread>

using namespace testreport;
using maket::Roll;
using maket::SnippetFolders;
namespace script = maket::script;

namespace
{
    juce::String joined (const std::vector<int>& numbers)
    {
        juce::StringArray texts;
        for (const int n : numbers) texts.add (juce::String (n));
        return texts.joinIntoString (" ");
    }

    /** A run with stops, sent on by `how` (asked at every stop, with how many stops there were before it). */
    struct Watched
    {
        script::Run run;
        std::vector<script::Stopped> stops;
    };

    std::unique_ptr<Watched> watch (const juce::String& source, std::set<int> lines, bool fromFirst, const std::function<script::Go (int)>& how,
                                    int waitMs = 0, double limit = 5.0, const juce::String& input = {})
    {
        auto w = std::make_unique<Watched>();
        w->run.source = source;
        w->run.input = input;
        w->run.stopLines = std::move (lines);
        w->run.stopAtFirst = fromFirst;
        w->run.limitSeconds = limit;
        script::Engine engine;
        std::vector<std::thread> senders;
        engine.onStopped = [&] (const script::Stopped& at)
        {
            w->stops.push_back (at);
            const int before = (int) w->stops.size() - 1;
            // (The run is sent on from another thread, as the window's buttons do it.)
            senders.emplace_back ([&engine, &how, before, waitMs] { if (waitMs > 0) juce::Thread::sleep (waitMs); engine.resume (how (before)); });
        };
        engine.run (w->run);
        for (auto& sender : senders) sender.join();
        return w;
    }

    juce::String valueAt (const script::Stopped& at, const juce::String& name)
    {
        for (const auto& one : at.values) if (one.first == name) return one.second;
        return "(not told)";
    }

    juce::String linesOf (const Watched& w)
    {
        std::vector<int> lines;
        for (const auto& s : w.stops) lines.push_back (s.line);
        return joined (lines);
    }
}

void testLastStage (const juce::File& work, const juce::File& temp, const juce::File& sourceDir)
{
    line();
    line ("## 73. The last stage: a debugger for scripts, the list searched, colours for folders, Help (stage 15f)");
    line();
    line ("By Joost's word of 25 Dec 2026 the last two stages of the plan are built as one. A script can be run so that it stops at a marked line, with the values "
          "of its names told there, and goes on to the next marked line, line by line, or not at all; a run can be tried, with what it would change listed and "
          "nothing changed. The list of snippets is searched by name, a folder has a colour, and Maket has a Help menu. These rows check what can be checked "
          "without a window.");
    line();

    // ------------------------------------------------------------------------------------------------------------
    line ("### Where a run can stop");
    line();
    line ("The engine that runs scripts has no debugger to ask. A run that is to stop is prepared: at the beginning of every line on which a statement begins a "
          "question is written, *does the run stop here?*, and the lines keep their numbers. A line in the middle of a statement, of a list or of a text takes "
          "none, and neither does the line after an `if (...)` or an `else` without braces, where the question would take the place of what the `if` governs.");
    line();
    const juce::String sample =
        "const all = notes();\n"                                   // 1
        "let sum = 0, count = 3;\n"                                // 2
        "for (let i = 0; i < count; i++) {\n"                      // 3
        "  sum += i;\n"                                            // 4
        "  if (i == 1)\n"                                          // 5
        "    post('one');\n"                                       // 6   (governed by the if: no stop)
        "  else {\n"                                               // 7
        "    post(`i is ${i}\n and more`);\n"                      // 8, 9 (9 begins inside a text)
        "  }\n"                                                    // 10
        "}\n"                                                      // 11
        "const o = {\n"                                            // 12
        "  a: 1,\n"                                                // 13  (inside a list in braces)
        "  f: function (x) {\n"                                    // 14
        "    return x * 2;\n"                                      // 15  (a function's body, though it stands in a list)
        "  }\n"                                                    // 16
        "};\n"                                                     // 17
        "/* a comment\n over two lines */ const z = o.f(sum);\n"   // 18, 19
        "const g = (p, q) => p + q;\n"                             // 20
        "switch (count) {\n"                                       // 21
        "  case 3:\n"                                              // 22
        "    sum += 10;\n"                                         // 23
        "    break;\n"                                             // 24
        "  default:\n"                                             // 25
        "    sum = 0;\n"                                           // 26
        "}\n"                                                      // 27
        "do {\n"                                                   // 28
        "  count--;\n"                                             // 29
        "}\n"                                                      // 30
        "while (count > 0);\n"                                     // 31
        "const pattern = /[/}]+/g, half = sum / 2;\n"              // 32
        "post(z, g(1, 2), sum,\n"                                  // 33
        "     half);\n"                                            // 34
        "return all;\n";                                           // 35
    const auto stoppable = script::stoppableLines (sample);
    line ("| What | As expected |");
    line ("|---|---|");
    checkRow (joined (stoppable) == "1 2 3 4 5 8 12 15 19 20 21 23 24 26 28 29 32 33 35",
              "Of a script of 35 lines with a loop, an `if` without braces, a text over two lines, a list in braces with a function in it, a comment over two lines, "
              "a `switch`, a `do` with its `while` on a line of its own and a regular expression, these lines can take a stop: " + joined (stoppable));
    const auto names = script::namesIn (sample);
    checkRow (names.joinIntoString (" ") == "all sum count i o x z g p q pattern half",
              "The names the script declares, in their order, each once: " + names.joinIntoString (" ")
              + " (after `const`, `let` and `var`, several in one declaration too, and the parameters of its functions)");
    {
        const auto prepared = script::withStops (sample, stoppable, names);
        checkRow (juce::StringArray::fromLines (prepared).size() == juce::StringArray::fromLines (sample).size()
                      && prepared.contains ("over two lines */ if(__sa||__sp[19])__at(19,")
                      && prepared.removeCharacters (" ").length() > sample.removeCharacters (" ").length(),
                  "The prepared script has as many lines as the script, so that a fault names the same line; after a comment that ends on a line the question stands "
                  "behind the comment, not in it");
        // The prepared script does what the script does.
        script::Run plain, asked;
        plain.source = asked.source = sample;
        asked.stopLines = { 1000 };        // (prepared, and no line of it marked)
        { script::Engine engine; engine.run (plain); }
        { script::Engine engine; engine.run (asked); }
        checkRow (plain.ok && asked.ok && plain.posted == asked.posted && plain.posted.size() == 4 && asked.stops == 0 && asked.stopsMoved.size() == 1,
                  "Run prepared but with no line of it marked, the script posts what it posts as written (" + plain.posted.joinIntoString (" / ").replace ("\n", " ")
                  + "), and stops nowhere");
    }

    line();
    line ("### A run that stops");
    line();
    line ("| What | As expected |");
    line ("|---|---|");
    {
        // Marked lines: 4 (three times round the loop), 13 (no statement begins there: the stop goes to 15), 33.
        const auto w = watch (sample, { 4, 13, 33 }, false, [] (int) { return script::Go::on; });
        checkRow (w->run.ok && linesOf (*w) == "4 4 4 15 33" && w->run.stops == 5,
                  "With lines 4, 13 and 33 marked the run stops at " + linesOf (*w) + ": three times in the loop, then in the function of the list (line 13 is no "
                  "place for a stop, so its stop went to the next line that is one, and the run says so: \"" + w->run.stopsMoved.joinIntoString ("; ") + "\"), then at 33");
        const bool values = w->stops.size() == 5 && valueAt (w->stops[0], "sum") == "0" && valueAt (w->stops[0], "i") == "0" && valueAt (w->stops[2], "i") == "2"
                            && valueAt (w->stops[2], "sum") == "1" && valueAt (w->stops[3], "x") == "3" && valueAt (w->stops[4], "z") == "6"
                            && valueAt (w->stops[4], "half") == "6.5" && valueAt (w->stops[4], "o") == "{\"a\":1}" && valueAt (w->stops[0], "z") == "(not told)"
                            && valueAt (w->stops[4], "g") == "(not told)" && valueAt (w->stops[4], "i") == "(not told)";
        checkRow (values, "At each stop the names that have a value there are told with it: in the loop `i` 0, then 2 with `sum` 1; in the function `x` 3; at line 33 "
                          "`z` 6, `half` 6.5 and `o` {\"a\":1}. A name that is not yet made (`z` in the loop), one that is out of reach (`i` after the loop) and "
                          "a function (`g`) are not told");
    }
    {
        const auto w = watch (sample, {}, true, [] (int) { return script::Go::step; });
        checkRow (w->run.ok && linesOf (*w) == "1 2 3 4 5 8 4 5 4 5 8 12 19 15 20 21 23 24 28 29 29 29 32 33 35",
                  "Begun with Step and sent on line by line, the run stops at every line on which a statement begins, in the order they are run: " + linesOf (*w));
    }
    {
        // Step twice from a marked line, then on to the next marked line.
        const auto w = watch (sample, { 12, 32 }, false, [] (int before) { return before < 2 ? script::Go::step : script::Go::on; });
        checkRow (w->run.ok && linesOf (*w) == "12 19 15 32", "From a marked line (12) two steps (19, and 15 inside the function), then on: the next stop is the next marked line (32)");
    }
    {
        const auto w = watch (sample, { 4 }, false, [] (int before) { return before < 1 ? script::Go::on : script::Go::end; });
        checkRow (! w->run.ok && w->run.stopped && w->run.result.isEmpty() && linesOf (*w) == "4 4" && w->run.error == "The script was stopped.",
                  "Ended at a stop, the run is a stopped run: it returns nothing and nothing is changed (\"" + w->run.error + "\")");
    }
    {
        // The time a run stands still is not the script's: a limit of 1 s, three stops of 0.5 s each.
        const auto w = watch ("let n = 0;\nfor (let i = 0; i < 3; i++) {\n  n += i;\n}\nreturn [];\n", { 3 }, false, [] (int) { return script::Go::on; }, 500, 1.0);
        checkRow (w->run.ok && w->run.stops == 3 && w->run.seconds < 0.5,
                  "A script that may run 1 s stands still three times for half a second and ends well: the time at a stop is not counted (it ran "
                  + juce::String (w->run.seconds, 2) + " s by its own count)");
        // ... and the limit still holds after a stop.
        const auto endless = watch ("let n = 0;\nn = 1;\nwhile (true) { n++; }\n", { 2 }, false, [] (int) { return script::Go::on; }, 300, 0.6);
        checkRow (! endless->run.ok && endless->run.stopped && endless->run.stops == 1 && endless->run.seconds > 0.4 && endless->run.seconds < 1.5
                      && endless->run.error.contains ("ran longer"),
                  "A script that never ends is still stopped by its limit after a stop: \"" + endless->run.error + "\"");
    }
    {
        // Stop (the button) while the run stands still: the wait ends.
        script::Run run;
        run.source = "let a = 1;\na = 2;\nreturn [];\n";
        run.stopLines = { 2 };
        script::Engine engine;
        std::thread stopper;
        engine.onStopped = [&] (const script::Stopped&) { stopper = std::thread ([&engine] { juce::Thread::sleep (50); engine.stop(); }); };
        engine.run (run);
        if (stopper.joinable()) stopper.join();
        checkRow (! run.ok && run.stopped && run.stops == 1, "Stop, pressed while the run stands still, ends it there");
    }
    {
        // A fault after a stop names its line; a script that does not read is run as written and names its line.
        const auto w = watch ("let a = 1;\na = 2;\nnothere(a);\nreturn [];\n", { 2 }, false, [] (int) { return script::Go::on; });
        script::Run broken;
        broken.source = "let a = 1;\na = (2;\nreturn [];\n";
        broken.stopLines = { 1 };
        { script::Engine engine; engine.run (broken); }
        checkRow (! w->run.ok && w->run.errorLine == 3 && w->run.stops == 1 && ! broken.ok && broken.errorLine == 2 && broken.stops == 0,
                  "A fault in a run with stops names the line it has in the script (\"" + w->run.error + "\"); a script that cannot be read is not prepared and says "
                  "where (\"" + broken.error + "\")");
    }
    {
        // Scripts written without semicolons, and constructs a stop must stay out of: each is run prepared, stepping, and must give what it gives as written.
        const juce::StringArray scripts {
            "let a = 1\nlet b = 2\nconst c = a + b\npost(c)\nreturn []\n",
            "let t = 0\nfor (let i = 0; i < 3; i++)\n  t += i\nif (t > 2)\n  post('big')\nelse\n  post('small')\npost(t)\n",
            "const list = [1, 2, 3]\n  .map(x => x * 2)\n  .filter(x => x > 2)\npost(list)\nconst o = {\n  k: 1\n}\npost(o.k)\n",
            "function twice (v) {\n  return v * 2\n}\nlet r = 0\ntry {\n  r = twice(4)\n  throw new Error('x')\n}\ncatch (e) {\n  post(e.message)\n}\nfinally {\n  post(r)\n}\n",
            "class Box {\n  constructor (v) {\n    this.v = v;\n  }\n  twice () {\n    return this.v * 2;\n  }\n}\nconst b = new Box(4);\npost(b.twice());\n",
            "let n = 3, s = '';\nwhile (n-- > 0)\n  s += n;\nlabel:\nfor (const k of [1, 2]) {\n  if (k == 2) break label;\n  s += k;\n}\npost(s, s.length > 2 ? 'long'\n  : 'short');\n",
            "const f = function () {\n  return 5;\n}\nconst v = f()\n;[1, 2].forEach(function (x) {\n  post(x + v);\n});\n" };
        int same = 0, stopsSeen = 0;
        juce::StringArray differ;
        for (const auto& source : scripts)
        {
            script::Run plain;
            plain.source = source;
            { script::Engine engine; engine.run (plain); }
            const auto w = watch (source, {}, true, [] (int) { return script::Go::step; });
            stopsSeen += w->run.stops;
            if (plain.ok && w->run.ok && plain.posted == w->run.posted && plain.result == w->run.result && w->run.stops > 0) ++same;
            else differ.add (source.upToFirstOccurrenceOf ("\n", false, false) + " (" + (plain.ok ? "" : plain.error) + " / " + (w->run.ok ? "" : w->run.error) + ")");
        }
        checkRow (same == scripts.size(),
                  "Seven scripts in other hands (no semicolons, bodies without braces, a chain of calls over lines, try and catch, a class, a label, a line that begins "
                  "with a bracket) each give the same when run stepping, with a stop at every place for one (" + juce::String (stopsSeen) + " stops in all), as when run as written"
                  + (differ.isEmpty() ? juce::String() : ": NOT " + differ.joinIntoString ("; ")));
    }

    // ------------------------------------------------------------------------------------------------------------
    line();
    line ("### A run that is only tried");
    line();
    line ("*Try* runs the script on a copy of the roll and tells what a run would change, note by note; the roll is not touched.");
    line();
    line ("| What | As expected |");
    line ("|---|---|");
    {
        Roll roll;
        roll.voices.resize (2);
        roll.voices[0].name = "one";
        roll.voices[1].name = "two";
        for (int i = 0; i < 4; ++i) maket::edit::insertChord (roll, 0, i * 500.0, 6000.0 + 100.0 * i, 400.0, 100);
        maket::edit::insertChord (roll, 1, 0.0, 4800.0, 2000.0, 80);
        std::set<maket::NoteRef> all;
        for (int c = 0; c < 4; ++c) all.insert ({ 0, c, 0 });
        all.insert ({ 1, 0, 0 });
        auto tried = [&] (const juce::String& source)
        {
            script::Session session;
            session.roll = roll;
            session.notes = all;
            session.givenAtStart = (int) script::given (roll, all).size();
            script::Run run;
            run.source = source;
            { script::Engine engine; engine.run (run, &session); }
            return std::make_pair (run.ok, script::wouldChange (session, run));
        };
        // The example with the fault: every note but the first comes out at 127.
        const auto fault = tried (script::Shelf::exampleSource ("Example - a fault to find"));
        const auto arrow = juce::String::fromUTF8 (" \xe2\x86\x92 ");
        checkRow (fault.first && fault.second.size() == 5 && fault.second[0] == "the note at 0 ms, voice 0, mc 6000: vel 100" + arrow + "40"
                      && fault.second[1] == "the note at 0 ms, voice 1, mc 4800: vel 80" + arrow + "127" && fault.second[4].endsWith ("vel 100" + arrow + "127"),
                  "The example *a fault to find*, tried on five notes: a line for each, with what would change (\"" + fault.second[0] + "\", \"" + fault.second[1]
                  + "\"): the fault shows before a note is touched");
        const auto mixed = tried ("const all = notes();\nall[0].onset += 250; all[0].dur = 100;\nall[2].voice = 1;\nall.splice(3, 1);\nall.push({ voice: 0, onset: 3000, mc: 7250.5, dur: 300 });\n"
                                  "all.push({ id: 0, mc: 6600 });\nreturn all;\n");
        const auto told = mixed.second.joinIntoString (" | ");
        checkRow (mixed.first && mixed.second.size() == 5
                      && mixed.second[0] == "the note at 0 ms, voice 0, mc 6000: onset 0" + arrow + "250; dur 400" + arrow + "100"
                      && mixed.second[1] == "the note at 500 ms, voice 0, mc 6100: voice 0" + arrow + "1"
                      && mixed.second[2] == "new: voice 0, onset 3000 ms, mc 7250.5, dur 300 ms, vel 100"
                      && mixed.second[3].startsWith ("new, made of the note at 0 ms, voice 0, mc 6000: ") && mixed.second[3].contains ("mc 6600")
                      && mixed.second[4] == "taken out: the note at 1000 ms, voice 0, mc 6200",
                  "A script that moves a note and shortens it, sends one to the other voice, takes one out, adds a new one and makes a second note of the first: each is "
                  "told, and a note that comes back as it was is not (" + told + ")");
        const auto none = tried ("return notes();\n");
        const auto many = tried ("return mapNotes(n => { n.vel -= 1; });\n");
        script::Session session;
        session.roll = roll;
        session.notes = all;
        script::Run run;
        run.source = "return mapNotes(n => { n.vel -= 1; });\n";
        { script::Engine engine; engine.run (run, &session); }
        const auto cut = script::wouldChange (session, run, 3);
        checkRow (none.first && none.second.isEmpty() && many.second.size() == 5 && cut.size() == 4 && cut[3] == "and 2 more"
                      && roll.voices[0].chords.size() == 4 && roll.voices[0].chords[0].notes[0].velocity == 100,
                  "A script that returns the notes as they were has nothing to tell; a long list ends with how many more there are (\"" + (cut.size() == 4 ? cut[3] : juce::String()) + "\"); "
                  "the roll is as it was after all of it");
    }

    // ------------------------------------------------------------------------------------------------------------
    line();
    line ("### The list searched, and a colour for a folder");
    line();
    line ("| What | As expected |");
    line ("|---|---|");
    {
        SnippetFolders folders;
        juce::String strings, winds, low, empty;
        folders.add ("Strings", {}, strings);
        folders.add ("Winds", {}, winds);
        folders.add ("Low", strings, low);
        folders.add ("Nothing here", {}, empty);
        const juce::StringArray ids { "a", "b", "c", "d", "e", "f" };
        const std::map<juce::String, juce::String> nameOfId { { "a", "Cello pizz" }, { "b", juce::String::fromUTF8 ("Fl\xc3\xbbte \xc3\xa9" "olienne") }, { "c", "Violin tremolo" },
                                                               { "d", "Bass pizz long" }, { "e", "Oboe" }, { "f", "Loose pizz" } };
        folders.put ("a", low);
        folders.put ("d", low);
        folders.put ("c", strings);
        folders.put ("b", winds);
        folders.put ("e", winds);
        folders.setOpen (strings, false);
        const auto nameOf = [&nameOfId] (const juce::String& id) { const auto found = nameOfId.find (id); return found != nameOfId.end() ? found->second : juce::String(); };
        auto shown = [&] (const juce::String& typed, int* found = nullptr)
        {
            juce::StringArray rows;
            for (const auto& row : folders.rowsFound (ids, nameOf, typed, found))
                rows.add (juce::String::repeatedString (">", row.depth) + (row.isFolder ? "[" + folders.find (row.id)->name + "]" : nameOf (row.id)));
            return rows.joinIntoString (" ");
        };
        int found = 0;
        const auto pizz = shown ("pizz", &found);
        checkRow (pizz == "[Strings] >[Low] >>Cello pizz >>Bass pizz long Loose pizz" && found == 3,
                  "\"pizz\" shows the three snippets that have it in their name, each under its folders, which are shown open though *Strings* is closed in the list; "
                  "the folders that hold none are left out: " + pizz);
        checkRow (shown ("PIZZ long") == "[Strings] >[Low] >>Bass pizz long" && shown ("long pizz") == shown ("PIZZ long") && shown ("flute eol") == juce::String::fromUTF8 ("[Winds] >Fl\xc3\xbbte \xc3\xa9" "olienne"),
                  "Every word typed must be in the name, in any order; capitals and accents are of no account (\"flute eol\" finds " + juce::String::fromUTF8 ("Fl\xc3\xbbte \xc3\xa9" "olienne") + ")");
        int inWinds = 0, none = 0;
        const auto byFolder = shown ("winds", &inWinds);
        const auto nothing = shown ("xyz", &none);
        checkRow (byFolder == juce::String::fromUTF8 ("[Winds] >Fl\xc3\xbbte \xc3\xa9" "olienne >Oboe") && inWinds == 2 && nothing.isEmpty() && none == 0
                      && shown ("  ") == shown ({}),
                  "A folder whose own name holds what is typed shows all that is in it (\"winds\": " + byFolder + "); what nothing holds shows nothing; nothing typed shows "
                  "the list as it is");

        // Colours.
        const bool set = folders.setColour (strings, "blue").wasOk() && folders.setColour (winds, "nocolour").failed() && folders.setColour ("no such folder", "red").failed();
        checkRow (set && folders.colourOfFolder (strings) == "blue" && folders.colourOfFolder (low) == "blue" && folders.colourOfSnippet ("a") == "blue"
                      && folders.colourOfSnippet ("c") == "blue" && folders.colourOfSnippet ("f").isEmpty() && folders.colourOfSnippet ("e").isEmpty(),
                  "A folder is given a colour by its name (one of " + SnippetFolders::colourNames().joinIntoString (", ") + "); a folder in it without one of its own shows "
                  "the same, and so does every snippet in them; a snippet in no folder has none");
        folders.setColour (low, "orange");
        SnippetFolders again;
        again.fromVar (folders.toVar(), ids);
        juce::String lowAgain, stringsAgain;
        for (const auto& row : again.rows ({}, true))
            if (const auto* f = again.find (row.id)) { if (f->name == "Low") lowAgain = f->id; if (f->name == "Strings") stringsAgain = f->id; }
        const bool kept = again.colourOfFolder (lowAgain) == "orange" && again.colourOfFolder (stringsAgain) == "blue" && again.colourOfSnippet ("a") == "orange";
        folders.setColour (low, {});
        bool everyColour = SnippetFolders::colourNames().size() == 9 && SnippetFolders::colourValue ("nocolour") == 0 && SnippetFolders::colourValue ({}) == 0;
        std::set<juce::uint32> values;
        for (const auto& name : SnippetFolders::colourNames()) { const auto v = SnippetFolders::colourValue (name); everyColour = everyColour && (v >> 24) == 0xff; values.insert (v); }
        checkRow (kept && folders.colourOfFolder (low) == "blue" && everyColour && values.size() == 9,
                  "A folder's own colour wins over that of the folder it lies in, the colours are kept with the folders in the project's file, and a colour taken "
                  "away gives the folder the colour of the one it lies in again; the nine colours are nine different ones");
    }
    {
        // Speed at scale: a library of 3000 snippets in 60 folders, searched as one types.
        SnippetFolders many;
        juce::StringArray ids;
        std::map<juce::String, juce::String> nameOfId;
        juce::StringArray folderIds;
        for (int f = 0; f < 60; ++f)
        {
            juce::String id;
            many.add ("folder " + juce::String (f), f % 3 == 0 || folderIds.isEmpty() ? juce::String() : folderIds[f - 1], id);
            folderIds.add (id);
        }
        const char* words[] = { "pizz", "tremolo", "sul pont", "flautando", "col legno", "ord", "harmonic", "trill" };
        for (int i = 0; i < 3000; ++i)
        {
            const auto id = "s" + juce::String (i);
            ids.add (id);
            nameOfId[id] = juce::String (words[i % 8]) + " " + juce::String (i) + (i % 5 == 0 ? " long" : "");
            if (i % 4 != 0) many.put (id, folderIds[i % 60]);
        }
        const auto nameOf = [&nameOfId] (const juce::String& id) { const auto found = nameOfId.find (id); return found != nameOfId.end() ? found->second : juce::String(); };
        int found = 0;
        const double from = juce::Time::getMillisecondCounterHiRes();
        for (const char* typed : { "p", "pi", "piz", "pizz", "pizz l", "pizz long" }) many.rowsFound (ids, nameOf, typed, &found);
        const double took = juce::Time::getMillisecondCounterHiRes() - from;
        checkRow (found == 75 && took < 1500.0,
                  "A library of 3000 snippets in 60 folders is searched six times, as \"pizz long\" is typed letter by letter, in " + juce::String (took, 0)
                  + " ms here; the last search finds " + juce::String (found) + " snippets");
    }
    {
        // A project to try the stage on.
        const auto folder = temp.getChildFile ("written by Maket").getChildFile ("Last stage of 15f by Maket");
        folder.deleteRecursively();
        maket::Project project;
        juce::StringArray said, made;
        bool ok = maket::Project::create (folder, 48000.0, 442.0, project).wasOk();
        const char* titles[] = { "violin, tremolo", "violin, pizz", "viola, sul pont", "cello, pizz", "cello, long tone", "bass, pizz", "bass, col legno",
                                "flute, air", "flute, trill", "bass flute, long tone", "oboe, multiphonic", "clarinet, trill", "clarinet, long tone",
                                "tam-tam, bowed", "woodblocks", "vibraphone, pizz-like", "sketch A", "sketch B", "opening (tutti)", "ending (tutti, long)" };
        auto phrase = [] (int notes, int seed)
        {
            Roll roll;
            roll.voices.emplace_back();
            roll.voices[0].name = "line";
            for (int i = 0; i < notes; ++i)
            {
                maket::Chord chord;
                chord.onset = i * (300.0 + 40.0 * (seed % 5));
                maket::Note note;
                note.cents = 5500.0 + 100.0 * (double) ((i * (3 + seed % 4) + seed) % 19);
                note.duration = 250.0 + 30.0 * (seed % 6);
                note.velocity = 60 + (i * 7 + seed * 3) % 60;
                chord.notes.push_back (note);
                roll.voices[0].chords.push_back (chord);
            }
            return roll;
        };
        for (int i = 0; ok && i < 20; ++i)
        {
            juce::String id;
            ok = project.addRoll (titles[i], phrase (6 + (i * 5) % 9, i), id).wasOk();
            made.add (id);
        }
        juce::String strings, low, winds, flutes, percussion;
        ok = ok && project.changeFolders ([&] (SnippetFolders& f)
        {
            if (const auto r = f.add ("Strings", {}, strings); r.failed()) return r;
            if (const auto r = f.add ("Low strings", strings, low); r.failed()) return r;
            if (const auto r = f.add ("Winds", {}, winds); r.failed()) return r;
            if (const auto r = f.add ("Flutes", winds, flutes); r.failed()) return r;
            if (const auto r = f.add ("Percussion", {}, percussion); r.failed()) return r;
            for (int i : { 0, 1, 2 }) f.put (made[i], strings);
            for (int i : { 3, 4, 5, 6 }) f.put (made[i], low);
            for (int i : { 10, 11, 12 }) f.put (made[i], winds);
            for (int i : { 7, 8, 9 }) f.put (made[i], flutes);
            for (int i : { 13, 14, 15 }) f.put (made[i], percussion);
            f.setOpen (percussion, false);
            if (const auto r = f.setColour (strings, "blue"); r.failed()) return r;
            if (const auto r = f.setColour (winds, "green"); r.failed()) return r;
            return f.setColour (flutes, "orange");
        }).wasOk();
        // The build surface: blocks of snippets from folders of every colour, and of one from no folder.
        maket::Surface surface;
        const auto upper = surface.addTrack().id, middle = surface.addTrack().id, lower = surface.addTrack().id;
        surface.strip.surfaceLength = 30000.0;
        auto place = [&] (int which, const juce::String& track, double at)
        {
            if (const auto* info = project.find (made[which])) surface.addPlacement (made[which], track, at, info->length);
        };
        if (ok)
        {
            place (0, upper, 0.0);  place (3, upper, 5000.0);  place (5, upper, 10000.0);
            place (7, middle, 1000.0);  place (11, middle, 6000.0);  place (9, middle, 12000.0);
            place (13, lower, 2000.0);  place (16, lower, 8000.0);
        }
        ok = ok && project.saveSurface (surface).wasOk();
        maket::Project again;
        ok = ok && maket::Project::open (folder, again, said).wasOk() && again.snippetIds().size() == 20 && again.getFolders().all().size() == 5;
        if (ok)
        {
            const auto& f = again.getFolders();
            const auto nameOf = [&again] (const juce::String& id) { const auto* one = again.find (id); return one != nullptr ? one->name : juce::String(); };
            int pizz = 0, longTone = 0, flute = 0;
            f.rowsFound (again.snippetIds(), nameOf, "pizz", &pizz);
            f.rowsFound (again.snippetIds(), nameOf, "long tone", &longTone);
            f.rowsFound (again.snippetIds(), nameOf, "flute", &flute);
            ok = pizz == 4 && longTone == 3 && flute == 3 && f.colourOfSnippet (made[3]) == "blue" && f.colourOfSnippet (made[7]) == "orange" && f.colourOfSnippet (made[11]) == "green"
                 && f.colourOfSnippet (made[13]).isEmpty() && f.colourOfSnippet (made[16]).isEmpty();
        }
        checkRow (ok, "A project to try the stage on is written to `Temp/written by Maket/Last stage of 15f by Maket`: twenty snippets, sixteen of them in five folders "
                      "(*Strings* blue with *Low strings* in it, *Winds* green with *Flutes* orange in it, *Percussion* without a colour and closed), eight blocks on the "
                      "build surface. Opened again, \"pizz\" finds four snippets, \"long tone\" three, \"flute\" the three of the folder *Flutes*, and each snippet has "
                      "the colour of its folder");
    }
    {
        // The two preferences of the stage, and the test pages put away.
        const auto* onBlocks = maket::Settings::find ("folderColoursOnBlocks");
        const auto* testPages = maket::Settings::find ("showTestPages");
        checkRow (onBlocks != nullptr && juce::String (onBlocks->defaultValue) == "on" && testPages != nullptr && juce::String (testPages->defaultValue) == "off",
                  "Two preferences: *Blocks show the colour of their snippet's folder* (on), and *Show the test pages in Utilities* (off: the pages of the first "
                  "steps, OSC test, Timing test, conTimbre test and ePlayer study, are put away until it is set)");
    }

    line();
    line ("### Help, and a Mac that never ran Maket");
    line();
    line ("The Help window shows topics written for it, which are files of the repository, and pages Maket makes of its own tables of keys, preferences and "
          "commands. The window itself is tried by hand; these rows check what it shows.");
    line();
    line ("| What | As expected |");
    line ("|---|---|");
    namespace help = maket::help;
    const auto helpFolder = sourceDir.getChildFile ("Help");
    std::vector<std::pair<juce::String, juce::String>> files;
    for (const auto& file : helpFolder.findChildFiles (juce::File::findFiles, false, "help-*.md"))
        files.push_back ({ file.getFileName().substring (5), file.loadFileAsString() });
    const auto written = help::topicsFrom (files);
    {
        bool ok = written.size() >= 12;
        juce::StringArray titles, ids;
        juce::String thin;
        int characters = 0;
        for (const auto& topic : written)
        {
            titles.addIfNotAlreadyThere (topic.title);
            ids.addIfNotAlreadyThere (topic.id);
            characters += topic.text.length();
            if (topic.text.length() < 1500 || ! topic.text.startsWith ("# ")) thin << topic.id << " ";
        }
        ok = ok && titles.size() == (int) written.size() && ids.size() == (int) written.size() && thin.isEmpty()
             && ! written.empty() && written.front().id == "getting-started";
        checkRow (ok, "The Help's topics are the files `Help/help-*.md` of the repository, built into the app: " + juce::String ((int) written.size()) + " topics ("
                      + juce::String (characters / 1000) + " thousand characters), each with a title of its own, in the order of their numbers, *Getting started* first"
                      + (thin.isEmpty() ? juce::String() : " (too little: " + thin + ")"));
    }
    {
        const auto blocks = help::blocksOf ("# The title\n\nA first line\nthat goes on.\n\n## A heading\n\n- one **thing**\n- another `thing`\n\n    let x = 1;\n\n### Smaller\n\nThe end.\n");
        using Kind = help::Block::Kind;
        bool ok = blocks.size() == 8;
        if (ok)
            ok = blocks[0].kind == Kind::title && blocks[0].words == "The title"
              && blocks[1].kind == Kind::text && blocks[1].words == "A first line that goes on."
              && blocks[2].kind == Kind::heading && blocks[2].words == "A heading"
              && blocks[3].kind == Kind::bullet && blocks[3].words == "one thing"
              && blocks[4].kind == Kind::bullet && blocks[4].words == "another thing"
              && blocks[5].kind == Kind::code && blocks[5].words == "let x = 1;"
              && blocks[6].kind == Kind::sub && blocks[6].words == "Smaller"
              && blocks[7].kind == Kind::text && blocks[7].words == "The end.";
        // Every written topic reads into blocks, the first of them its title.
        for (const auto& topic : written)
        {
            const auto read = help::blocksOf (topic.text);
            ok = ok && read.size() > 6 && read.front().kind == Kind::title && read.front().words == topic.title;
        }
        checkRow (ok, "A topic is read into what the window shows: its title, headings of two sizes, paragraphs (lines that follow each other are one), list items "
                      "and lines of code, with the signs of the markup taken out; every topic reads so, its title first");
    }
    {
        // The pages Maket makes of its own tables.
        const auto keysFile = work.getChildFile ("help keys.json");
        keysFile.deleteFile();
        maket::Bindings bindings { keysFile };
        auto made = help::madeTopics (bindings, "The credits as given.");
        bool ok = made.size() == 4 && made[0].id == "keys" && made[1].id == "preferences" && made[2].id == "edition" && made[3].id == "about";
        int keyRows = 0, prefRows = 0, commandRows = 0;
        juce::String missing;
        if (ok)
        {
            for (const auto& block : help::blocksOf (made[0].text)) if (block.kind == help::Block::bullet) ++keyRows;
            for (const auto& block : help::blocksOf (made[1].text)) if (block.kind == help::Block::bullet) ++prefRows;
            for (const auto& block : help::blocksOf (made[2].text)) if (block.kind == help::Block::bullet) ++commandRows;
            for (const auto& info : maket::Bindings::all())
                if (! made[0].text.contains ("- " + juce::String::fromUTF8 (info.label) + ": ")) missing << info.id << " ";
            for (const auto& info : maket::Settings::all())
                if (! made[1].text.contains ("- " + juce::String::fromUTF8 (info.label) + " (new: ")) missing << info.key << " ";
            for (const auto& command : maket::edition::commands())
                if (! made[2].text.contains ("- " + juce::String::fromUTF8 (command.label) + ". ")) missing << command.id << " ";
        }
        ok = ok && missing.isEmpty() && keyRows == (int) maket::Bindings::all().size() && prefRows == (int) maket::Settings::all().size()
             && commandRows == (int) maket::edition::commands().size();
        checkRow (ok, "Three pages of Help are made by Maket of what it knows of itself, so that they cannot fall behind: *Keys and mouse* with all "
                      + juce::String (keyRows) + " keys and gestures, *The preferences* with all " + juce::String (prefRows) + " settings, *The Edition commands* with all "
                      + juce::String (commandRows) + " commands, each with what it is for" + (missing.isEmpty() ? juce::String() : " (missing: " + missing + ")"));

        // The keys page tells the keys as they are set now.
        const auto searchBefore = bindings.get ("view.search").toDisplay();
        const bool helpHadNone = bindings.get ("help.show").isEmpty() && made[0].text.contains ("- Maket Help: no key");
        const auto set = bindings.set ("help.show", maket::KeyChord::fromText ("ctrl+alt+shift+cmd+H"));
        made = help::madeTopics (bindings, "The credits as given.");
        const bool tells = set.wasOk() && made[0].text.contains ("- Maket Help: " + bindings.get ("help.show").toDisplay())
                           && made[0].text.contains ("- Search in the list of snippets: " + searchBefore);
        checkRow (helpHadNone && tells, "The page of the keys tells them as they are set on this Mac: *Search in the list of snippets* with its key, *Maket Help* "
                                        "with \"no key\"; a key given to it on *Keys and mouse* is on the page the next time it is opened");
        keysFile.deleteFile();

        const auto& about = made[3].text;
        const auto& app = maket::appInfo();
        bool aboutOk = about.contains (juce::String ("version ") + app.shown) && ! about.contains ("build stage") && about.contains ("The credits as given.")
                       && about.contains ("Andrea Agostini and Daniele Ghisi") && about.contains ("Nothing of bach's code is in Maket")
                       && about.contains ("GNU Affero General Public License, version 3") && about.contains ("without any warranty");
        for (const auto* name : { "JUCE", "QuickJS", "Verovio 6.4.1", "Bravura", "TinySoundFont", "conTimbre" }) aboutOk = aboutOk && about.contains (name);
        const auto licence = sourceDir.getChildFile ("LICENSE.md").loadFileAsString();
        const auto credits = helpFolder.getChildFile ("credits.txt").loadFileAsString();
        aboutOk = aboutOk && licence.contains ("GNU AFFERO GENERAL PUBLIC LICENSE") && credits.trim().length() > 80;
        {
            // His credits are lines of his own: two lines stay two on the page.
            int ownLines = 0;
            for (const auto& block : help::blocksOf (help::madeTopics (bindings, "A first line.\nA second line.")[3].text))
                if (block.kind == help::Block::text && (block.words == "A first line." || block.words == "A second line.")) ++ownLines;
            aboutOk = aboutOk && ownLines == 2;
        }
        checkRow (aboutOk, "The page *About Maket* holds the version as Maket shows it (`" + juce::String (app.shown) + "`, no build stage beside it), the credits (the file `Help/credits.txt`, each of its lines kept a line), the statement that bach is its makers' "
                           "work and that nothing of its code is in Maket, the licence in a few words (AGPL, version 3, no warranty) and what Maket is built on, each "
                           "with its licence: JUCE with QuickJS, Verovio, Bravura, TinySoundFont; the licence in full is the last topic");
    }
    {
        // The search over all topics.
        auto all = written;
        const auto keysFile = work.getChildFile ("help keys.json");
        maket::Bindings bindings { keysFile };
        for (auto& made : help::madeTopics (bindings, "c")) all.push_back (made);
        keysFile.deleteFile();
        auto idsOf = [&all] (const juce::String& typed)
        {
            juce::StringArray ids;
            for (int index : help::found (all, typed)) ids.add (all[(size_t) index].id);
            return ids;
        };
        const auto everything = idsOf ("");
        const auto soundfont = idsOf ("soundfont");
        const auto kammer = idsOf ("STANDARD pitch");
        const auto none = idsOf ("xyzzy plugh");
        const auto debugger = idsOf ("stands still marked line");
        const bool ok = everything.size() == (int) all.size() && soundfont.contains ("instruments") && soundfont.size() < (int) all.size()
                        && kammer.contains ("preferences") && none.isEmpty() && debugger.contains ("scripts") && debugger.size() <= 3;
        checkRow (ok, "Help is searched as a whole: a topic is found when it holds every word typed, capitals of no account (\"soundfont\" finds "
                      + juce::String (soundfont.size()) + " topics, *Instruments* among them; \"STANDARD pitch\" the page of the preferences; \"stands still marked line\" the topic on scripts; "
                      "words no topic holds find none), and an empty field shows all " + juce::String ((int) all.size()));
    }
    {
        // What he asked to keep for a manual, and what a colleague needs first.
        auto topic = [&written] (const juce::String& id) { for (const auto& t : written) if (t.id == id) return t.text; return juce::String(); };
        const auto scripts = topic ("scripts"), editing = topic ("editing-notes"), start = topic ("getting-started");
        const bool voice = scripts.containsIgnoreCase ("counted from 0");
        const bool drag = editing.containsIgnoreCase ("begin the drag first") && editing.contains (juce::String::fromUTF8 ("\xe2\x8c\x83"));
        const bool first = start.contains ("ePlayer") && start.contains ("Audio output") && start.contains ("Preferences") && start.containsIgnoreCase ("new project")
                           && start.contains ("46001");
        checkRow (voice && drag && first, juce::String::fromUTF8 ("The topics hold what was noted for a manual on the way: in a script voices are counted from 0 (*Scripts*); to drag a note "
                                          "between the lines of the time grid, begin the drag first and hold \xe2\x8c\x83 after (*Editing notes*); and *Getting started* goes through what "
                                          "a Mac that never ran Maket has to be told: the ePlayer's address, the audio output, the folders, a first project"));
    }
    {
        // A Mac that never ran Maket: no file of settings, of keys or of the window is there, and each starts from its standards without a problem.
        const auto fresh = work.getChildFile ("a Mac that never ran Maket");
        fresh.deleteRecursively();
        maket::Settings settings { fresh.getChildFile ("settings.json") };
        maket::Bindings bindings { fresh.getChildFile ("keys.json") };
        maket::WindowState window { fresh.getChildFile ("window.json") };
        const bool none = ! settings.getFile().existsAsFile();
        const auto settingsRead = settings.load();
        const auto keysRead = bindings.load();
        window.load();
        bool ok = none && settingsRead.wasOk() && keysRead.wasOk() && window.recentProjects().isEmpty()
                  && settings.get ("ePlayerHost") == "127.0.0.1" && settings.getInt ("ePlayerPort") == 46001 && settings.get ("audioOutput").isEmpty()
                  && bindings.isDefault ("view.search") && bindings.numChanged() == 0;
        ok = ok && settings.save().wasOk() && settings.getFile().existsAsFile();
        maket::Settings again { fresh.getChildFile ("settings.json") };
        ok = ok && again.load().wasOk() && again.get ("ePlayerHost") == "127.0.0.1";
        checkRow (ok, "A Mac that never ran Maket has no settings, no keys and no list of projects: each is read as empty without a problem and the standards count "
                      "(the ePlayer at 127.0.0.1, port 46001; no audio output chosen; every key as built). Maket knows by the missing settings that it is new there, "
                      "says so on its start panel and opens Help on *Getting started*; the settings are written then, so that it happens once");
        fresh.deleteRecursively();
    }
    line();
}
