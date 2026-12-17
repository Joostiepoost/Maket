// ScriptTests.cpp — stage 9f.1: presets of the Edition commands, the fifth way of cutting notes (in proportions),
// and scripts on the selected notes.
//
// The scripts are run here as the app runs them, by the engine JUCE brings; what the two example scripts taken from
// the ScAst slot editor give is held against the commands that do the same.

#include "TestReport.h"
#include "../Source/Formats/BachRoll.h"
#include "../Source/Model/CurveEdit.h"
#include "../Source/Model/Edition.h"
#include "../Source/Model/Project.h"
#include "../Source/Model/RollEdit.h"
#include "../Source/Model/Script.h"

#include <chrono>
#include <cmath>
#include <set>
#include <thread>

using namespace testreport;
using maket::Roll;
using maket::curves::Point;
using maket::playing::VoiceEngine;
namespace edition = maket::edition;
namespace script = maket::script;

namespace
{
    using Row = std::vector<Point>;

    bool near (double a, double b, double within = 1.0e-9)      { return std::abs (a - b) <= within; }

    bool same (const Row& a, const Row& b, double within = 1.0e-6)
    {
        if (a.size() != b.size()) return false;
        for (size_t i = 0; i < a.size(); ++i)
            if (! near (a[i].x, b[i].x, within) || ! near (a[i].y, b[i].y, within) || ! near (a[i].slope, b[i].slope, within)) return false;
        return true;
    }

    maket::Note& noteOf (Roll& roll, const maket::NoteRef& ref)
    {
        return roll.voices[(size_t) ref.voice].chords[(size_t) ref.chord].notes[(size_t) ref.note];
    }

    const edition::Command& command (const char* id)        { return *edition::find (id); }

    /** The notes of a voice as "onset pitch length velocity", one after the other. */
    juce::String lineOf (const Roll& roll, int voice)
    {
        juce::StringArray parts;
        for (const auto& chord : roll.voices[(size_t) voice].chords)
            for (const auto& note : chord.notes)
                parts.add (juce::String (chord.onset, 1) + " " + juce::String (note.cents, 1) + " " + juce::String (note.duration, 1) + " " + juce::String (note.velocity));
        return parts.joinIntoString (" | ");
    }

    std::set<maket::NoteRef> allOf (const Roll& roll, int voice)
    {
        std::set<maket::NoteRef> refs;
        for (int c = 0; c < (int) roll.voices[(size_t) voice].chords.size(); ++c)
            for (int n = 0; n < (int) roll.voices[(size_t) voice].chords[(size_t) c].notes.size(); ++n) refs.insert ({ voice, c, n });
        return refs;
    }

    /** The curve of the Edition tests: five points in a note of one second, with bent lines. */
    Row testCurve()
    {
        return { { 0.0, 0.0, 0.0 }, { 100.0, 1.0, 0.5 }, { 300.0, 32.0 / 127.0, 0.0 }, { 700.0, 96.0 / 127.0, -0.4 }, { 1000.0, 64.0 / 127.0, 0.2 } };
    }

    /** Runs a script on those notes of a roll, as the page does: what it is given, the run, and the result into the roll. */
    struct Done
    {
        script::Run run;
        script::Outcome outcome;
    };

    Done runOn (Roll& roll, std::set<maket::NoteRef>& notes, const juce::String& source, const script::Reading& reading = {}, juce::int64 seed = 1)
    {
        Done done;
        done.run.source = source;
        done.run.input = script::inputOf (roll, notes, reading);
        done.run.seed = seed;
        script::Engine engine;
        engine.run (done.run);
        if (done.run.ok) done.outcome = script::apply (roll, notes, done.run.result, reading);
        return done;
    }

    /** The value of one expression, with no notes. */
    juce::String valueOf (const juce::String& expression, juce::int64 seed = 1, const juce::String& input = {})
    {
        script::Run run;
        run.source = expression;
        run.expression = true;
        run.seed = seed;
        run.input = input;
        script::Engine engine;
        engine.run (run);
        return run.ok ? run.value : "FAILED: " + run.error;
    }
}

void testEditionScripts (const juce::File& work, const juce::File& temp)
{
    line ("## 49. Edition: presets, notes cut in proportions, and scripts (stage 9f.1)");
    line();
    line ("By Joost's word of 17 Dec 2026 the saved commands are no stage of their own: a preset is a command's settings under a name, saved with one button, and it is built "
          "together with the scripts. A script is one more command, \"Run a Script\": JavaScript that gets the selected notes and gives them back changed, run shut in, with a limit "
          "of 20 s and a Stop. Also his: a fifth way of cutting notes, in proportions (3:5:2:1). Stage 9f.2 brings Mikrolab's functions, new material, commands called from a script "
          "and settings.");
    line();
    line ("| Check | Result |");
    line ("|---|---|");

    // --- The table ---
    {
        const auto& run = command (edition::scriptCommand);
        const edition::Texts named { { "script", "My script" } };
        const edition::Texts parts { { "proportions", " 3 : 5:2 :1 " } };
        int scripts = 0;
        for (const auto& one : edition::commands())
            if (juce::String (one.group) == "Scripts") ++scripts;
        const bool ok = edition::commands().size() == 40 && scripts == 1 && juce::String (edition::commands().back().id) == edition::scriptCommand
                        && run.acts == edition::Command::onNotes && edition::usesChance (run)
                        && edition::inWords (run, {}, nullptr, &named) == "\"My script\", seed 1" && edition::inWords (run, {}) == "no script chosen, seed 1"
                        && juce::String (command ("notes.slice").settings[0].choices).endsWith ("|in the proportions typed below")
                        && edition::inWords (command ("notes.slice"), { { "how", 4.0 } }, nullptr, &parts) == "in the proportions 3:5:2:1"
                        && edition::inWords (command ("notes.slice"), { { "how", 4.0 } }) == "in proportions (none typed yet)"
                        && edition::Setting::isWords (edition::Setting::words) && edition::Setting::isWords (edition::Setting::script) && ! edition::Setting::isWords (edition::Setting::ms);
        checkRow (ok, "Forty commands: \"Run a Script\" is the last, under its own heading \"Scripts\"; it names its script and has a seed, so that \"Apply with new seed\" serves it too. "
                      "\"Cut the Notes\" has a fifth way, \"in the proportions typed below\", and says them as they were understood (3:5:2:1)");
    }

    // --- Proportions as they are typed ---
    {
        auto is = [] (const juce::String& typed, const std::vector<double>& wanted)
        {
            const auto got = edition::proportionsIn (typed);
            if (got.size() != wanted.size()) return false;
            for (size_t i = 0; i < got.size(); ++i)
                if (! near (got[i], wanted[i])) return false;
            return true;
        };
        checkRow (is ("3:5:2:1", { 3.0, 5.0, 2.0, 1.0 }) && is (" 1 1 2 ", { 1.0, 1.0, 2.0 }) && is ("1,5 : 2", { 1.5, 2.0 }) && is ("2;1", { 2.0, 1.0 }) && is ("0.5:0.25", { 0.5, 0.25 })
                  && is ("3:0:1", {}) && is ("3:-1", {}) && is ("three:one", {}) && is ("4", {}) && is ("", {}) && is ("1.2.3:4", {}),
                  "Proportions are read as they are typed: `3:5:2:1`; spaces or semicolons serve as well as colons, and a comma is a decimal comma (`1,5 : 2`). "
                  "Anything but numbers above 0, or fewer than two of them, is not taken (`3:0:1`, `three:one`, `4`)");
    }

    // --- The roll of the test ---
    const auto folder = work.getChildFile ("Edition project of 9f.1");
    folder.deleteRecursively();
    maket::Project project;
    juce::String id;
    Roll roll;
    juce::StringArray remarks;
    const bool made = maket::Project::create (folder, 48000.0, 442.0, project).wasOk()
                      && project.newRoll ("notes", { { "eleven", "G" }, { "chords", "G" }, { "curve", "G" } }, VoiceEngine::synth, id).wasOk()
                      && project.loadRoll (id, roll, remarks).wasOk();
    // "eleven": A5 at 0 and at 2000 ms, each 1100 ms long. "chords": a chord of C5, E5, G5 at 0 (1000 ms) and a single C6 at 1500 (500 ms).
    // "curve": C5 at 0, 1000 ms, with the test curve in slot 2 and a sound; D5 at 1000, 1000 ms, without a curve.
    maket::NoteRef curved, plain;
    if (made)
    {
        maket::edit::insertChord (roll, 0, 0.0, 6900.0, 1100.0, 100);
        maket::edit::insertChord (roll, 0, 2000.0, 6900.0, 1100.0, 100);
        const auto low = maket::edit::insertChord (roll, 1, 0.0, 6000.0, 1000.0, 90);
        for (double cents : { 6400.0, 6700.0 })
        {
            maket::Note more = noteOf (roll, low);
            more.cents = cents;
            roll.voices[1].chords[0].notes.push_back (more);
        }
        maket::edit::insertChord (roll, 1, 1500.0, 7200.0, 500.0, 90);
        curved = maket::edit::insertChord (roll, 2, 0.0, 6000.0, 1000.0, 80);
        plain = maket::edit::insertChord (roll, 2, 1000.0, 6200.0, 1000.0, 70);
        maket::curves::setPoints (noteOf (roll, curved), 2, testCurve());
        bool changed = false;
        maket::slots::setContent (roll, { curved }, 1, "text", "bell", changed);
    }
    const auto original = made ? maket::writeBachRollText (roll) : juce::String();

    // --- Cut in proportions ---
    {
        bool ok = made;
        edition::NotesContext typed;
        typed.texts["proportions"] = "3:5:2:1";
        Roll cut = roll;
        auto chosen = allOf (cut, 0);
        const auto outcome = made ? edition::applyToNotes (cut, chosen, command ("notes.slice"), { { "how", 4.0 } }, typed) : edition::Outcome();
        ok = ok && outcome.changed == 2 && chosen.size() == 8 && outcome.inWords (0).contains ("cut in 8 pieces")
             && lineOf (cut, 0) == "0.0 6900.0 300.0 100 | 300.0 6900.0 500.0 100 | 800.0 6900.0 200.0 100 | 1000.0 6900.0 100.0 100 | "
                                   "2000.0 6900.0 300.0 100 | 2300.0 6900.0 500.0 100 | 2800.0 6900.0 200.0 100 | 3000.0 6900.0 100.0 100";
        // A chord: its notes are cut together, in the same proportions, and stay chords.
        typed.texts["proportions"] = "1:3";
        Roll chords = roll;
        chosen = { { 1, 0, 0 }, { 1, 0, 1 }, { 1, 0, 2 } };
        const auto inChord = made ? edition::applyToNotes (chords, chosen, command ("notes.slice"), { { "how", 4.0 } }, typed) : edition::Outcome();
        ok = ok && inChord.changed == 3 && chords.voices[1].chords.size() == 3 && chords.voices[1].chords[0].notes.size() == 3 && chords.voices[1].chords[1].notes.size() == 3
             && near (chords.voices[1].chords[1].onset, 250.0) && near (chords.voices[1].chords[1].notes[0].duration, 750.0);
        // A curve is cut with its note: the second piece of 1:1 begins where the curve stood at the middle.
        typed.texts["proportions"] = "1:1";
        Roll withCurve = roll;
        chosen = { curved };
        if (made) edition::applyToNotes (withCurve, chosen, command ("notes.slice"), { { "how", 4.0 } }, typed);
        if (ok)
        {
            const auto piece = maket::curves::pointsOf (withCurve.voices[2].chords[1].notes[0], 2);
            ok = withCurve.voices[2].chords.size() == 3 && near (withCurve.voices[2].chords[1].onset, 500.0) && ! piece.empty()
                 && near (piece.front().y, maket::curves::valueAt (testCurve(), 500.0), 1.0e-6)
                 && maket::slots::contentText (withCurve.voices[2].chords[1].notes[0], 1, "text") == "bell";
        }
        // Nothing typed, or something that is no proportion: nothing is cut, and the notice says what to type.
        typed.texts["proportions"] = "";
        Roll none = roll;
        chosen = allOf (none, 0);
        const auto empty = made ? edition::applyToNotes (none, chosen, command ("notes.slice"), { { "how", 4.0 } }, typed) : edition::Outcome();
        ok = ok && empty.changed == 0 && empty.inWords (0).contains ("type the proportions first, as 3:5:2:1") && maket::writeBachRollText (none) == original;
        checkRow (ok, "\"Cut the Notes\" in the proportions 3:5:2:1 (Joost, 17 Dec): each of two notes of 1100 ms becomes four, of 300, 500, 200 and 100 ms. The notes of a chord are cut "
                      "together and stay chords (1:3 of 1000 ms: 250 and 750 ms). A curve in a slot is cut with its note, and the sound of slot 1 goes with every piece. With no "
                      "proportions typed nothing is cut, and the notice says how they are typed");
    }

    // --- Presets ---
    {
        const auto file = work.getChildFile ("presets of the test.json");
        file.deleteFile();
        edition::Presets presets (file);
        const auto& transpose = command ("notes.transpose");
        const auto& wave = command ("curve.wave");
        const auto& formula = command ("curve.formula");
        bool ok = presets.load().wasOk() && presets.count() == 0 && presets.of (transpose).empty();

        edition::Preset up;
        up.name = "  Up a quarter tone ";
        up.values = { { "by", 50.0 } };
        up.slot = 2;                    // (a command on notes asks for no slot: it is not kept)
        edition::Preset down;
        down.name = "Down a quarter tone";
        down.values = { { "by", -50.0 } };
        edition::Preset far;
        far.name = "Far";
        far.values = { { "by", 99999.0 } };            // (lands on the edge of what the setting can be)
        ok = ok && presets.keep (transpose, up).wasOk() && presets.keep (transpose, down).wasOk() && presets.keep (transpose, far).wasOk()
             && presets.keep (transpose, edition::Preset()).failed();
        const auto list = presets.of (transpose);
        ok = ok && list.size() == 3 && list[0].name == "Down a quarter tone" && list[1].name == "Far" && list[2].name == "Up a quarter tone"
             && list[2].slot == 0 && near (list[1].values.at ("by"), 14400.0)
             && presets.find (transpose, "up a QUARTER tone") != nullptr && presets.find (wave, "Up a quarter tone") == nullptr;
        // The same name again takes the place of the first.
        up.values = { { "by", 55.0 } };
        ok = ok && presets.keep (transpose, up).wasOk() && presets.of (transpose).size() == 3 && near (presets.find (transpose, "Up a quarter tone")->values.at ("by"), 55.0);

        // A command on a slot keeps the slot; words are kept with the numbers.
        edition::Preset tremolo;
        tremolo.name = "Slow tremolo";
        tremolo.values = { { "shape", 0.0 }, { "rate", 4.0 } };
        tremolo.slot = 3;
        edition::Preset swell;
        swell.name = "My swell";
        swell.texts = { { "formula", " 0.5 + 0.5*sin(2*pi*4*t)*(1-t) " } };
        swell.slot = 2;
        ok = ok && presets.keep (wave, tremolo).wasOk() && presets.keep (formula, swell).wasOk() && presets.count() == 5 && presets.save().wasOk();

        edition::Presets again (file);
        ok = ok && again.load().wasOk() && again.count() == 5;
        if (ok)
        {
            const auto* kept = again.find (wave, "Slow tremolo");
            const auto* words = again.find (formula, "My swell");
            ok = kept != nullptr && kept->slot == 3 && near (kept->values.at ("rate"), 4.0) && near (kept->values.at ("high"), 1.0)      // (what it did not name is at its standard)
                 && words != nullptr && words->texts.at ("formula") == "0.5 + 0.5*sin(2*pi*4*t)*(1-t)" && words->slot == 2;
        }
        // Which preset the settings of now are: the one whose numbers, words and slot are exactly those.
        ok = ok && again.matching (transpose, { { "by", -50.0 } }, {}, 0) == "Down a quarter tone" && again.matching (transpose, { { "by", -51.0 } }, {}, 0).isEmpty()
             && again.matching (wave, { { "shape", 0.0 }, { "rate", 4.0 } }, {}, 3) == "Slow tremolo" && again.matching (wave, { { "shape", 0.0 }, { "rate", 4.0 } }, {}, 2).isEmpty();
        // Renamed, deleted.
        ok = ok && again.rename (transpose, "Far", "Up a quarter tone").failed() && again.rename (transpose, "Far", " ").failed() && again.rename (transpose, "Nothing", "x").failed()
             && again.rename (transpose, "far", "An octave and more").wasOk() && again.of (transpose).front().name == "An octave and more"
             && again.remove (transpose, "An octave and more") && ! again.remove (transpose, "An octave and more") && again.count() == 4;

        // A preset taken over: its settings are the command's own from then on.
        const auto memoryFile = work.getChildFile ("edition of the test, 9f.1.json");
        memoryFile.deleteFile();
        edition::Memory memory (memoryFile);
        memory.load();
        if (ok)
        {
            edition::takeOver (memory, wave, *again.find (wave, "Slow tremolo"));
            edition::takeOver (memory, formula, *again.find (formula, "My swell"));
            edition::takeOver (memory, transpose, *again.find (transpose, "Down a quarter tone"));
            ok = near (memory.valuesOf (wave).at ("rate"), 4.0) && memory.textsOf (formula).at ("formula") == "0.5 + 0.5*sin(2*pi*4*t)*(1-t)"
                 && near (memory.valuesOf (transpose).at ("by"), -50.0) && memory.slot == 2;       // (the slot of the last one taken over that names one)
        }
        memoryFile.deleteFile();

        // Passed to another Mac: exported as one file, taken in there; one of the same name is replaced.
        const auto passed = work.getChildFile ("presets passed on.json");
        passed.deleteFile();
        ok = ok && again.exportTo (passed).wasOk();
        const auto otherFile = work.getChildFile ("presets of another Mac.json");
        otherFile.deleteFile();
        edition::Presets other (otherFile);
        edition::Preset theirs;
        theirs.name = "slow tremolo";
        theirs.values = { { "rate", 1.0 } };
        int added = 0, replaced = 0;
        ok = ok && other.keep (wave, theirs).wasOk() && other.importFrom (passed, added, replaced).wasOk() && added == 3 && replaced == 1 && other.count() == 4
             && near (other.find (wave, "Slow tremolo")->values.at ("rate"), 4.0);
        // A file that is no file of presets is refused, and nothing is lost by it.
        const auto wrong = work.getChildFile ("not presets.json");
        wrong.replaceWithText ("{ \"something\": 1 }");
        ok = ok && other.importFrom (wrong, added, replaced).failed() && other.count() == 4;
        // A preset of a command this Maket does not know is passed over.
        wrong.replaceWithText ("{ \"presets\": { \"notes.nothing\": [ { \"name\": \"x\", \"settings\": {} } ], \"notes.transpose\": [ { \"name\": \"Fifth\", \"settings\": { \"by\": 700 } } ] } }");
        ok = ok && other.importFrom (wrong, added, replaced).wasOk() && added == 1 && replaced == 0 && other.find (transpose, "Fifth") != nullptr;
        for (const auto& f : { file, passed, otherFile, wrong }) f.deleteFile();
        checkRow (ok, "A preset is a command's settings under a name: its numbers, its words (a formula) and, for a command on a slot, the slot. Presets are kept in `presets.json` "
                      "beside the Edition memory, in the order of their names, and read back after a restart. The same name again (capitals aside) takes the place of the first; a "
                      "preset can be renamed (not to a name that is taken) and deleted. Taking one over makes its settings the command's own. All presets go into one file for "
                      "another Mac, where taking them in adds them and replaces those of the same name; a file that holds no presets is refused");
    }

    // --- The engine: nothing returned, posting, an expression, chance ---
    {
        script::Run nothing;
        nothing.source = "// nothing at all\nconst x = 1 + 1;\npost('x is', x, [1.23456, 'two'], { a: 1 });\n";
        script::Engine engine;
        juce::StringArray heard;
        engine.onPost = [&heard] (const juce::String& posted) { heard.add (posted); };
        engine.run (nothing);
        bool ok = nothing.ok && nothing.result.isEmpty() && nothing.error.isEmpty() && nothing.posted.size() == 1 && heard == nothing.posted
                  && nothing.posted[0] == "x is 2 [1.235,\"two\"] {\"a\":1}";
        ok = ok && valueOf ("1 + 1") == "2" && valueOf ("notes().length") == "0" && valueOf ("'a' + 'b';") == "ab" && valueOf ("[1, 2].map(x => x * 2)") == "[2,4]"
             && valueOf ("roll.name", 1, "{\"notes\":[],\"roll\":{\"name\":\"My snippet\"}}") == "My snippet";
        // Chance comes from the seed: the same seed the same numbers, another seed others; Math.random draws from it too.
        const auto first = valueOf ("[random(), random(10, 20), randInt(1, 6), Math.random()]", 7);
        ok = ok && first == valueOf ("[random(), random(10, 20), randInt(1, 6), Math.random()]", 7) && first != valueOf ("[random(), random(10, 20), randInt(1, 6), Math.random()]", 8)
             && valueOf ("(function () { for (var i = 0; i < 500; i++) { var r = random(10, 20), k = randInt(1, 6); if (r < 10 || r >= 20 || k < 1 || k > 6 || k !== Math.floor(k)) return false; } return true; })()") == "true"
             && valueOf ("(function () { seed(3); var a = random(); seed(3); return a === random(); })()") == "true";
        // A long post is cut off.
        script::Run many;
        many.source = "for (let i = 0; i < 5000; i++) post(i);";
        script::Engine second;
        second.run (many);
        ok = ok && many.ok && many.posted.size() == script::Engine::mostPosted + 1 && many.posted[many.posted.size() - 1].contains ("more lines were posted");
        checkRow (ok, "A script that returns nothing runs and changes nothing. `post` writes a line: words as they are, numbers rounded to three decimals, lists and objects as text; "
                      "of very many lines the first " + juce::String (script::Engine::mostPosted) + " are kept. One expression is answered with its value (`1 + 1`, `notes().length`, "
                      "`roll.name`). Chance comes from the seed: the same seed gives the same numbers again, another seed others, and JavaScript's own `Math.random` draws from it too");
    }

    // --- Errors, with their line ---
    {
        script::Engine engine;
        script::Run syntax;
        syntax.source = "const a = 1;\nconst b = ;\nreturn a;";
        engine.run (syntax);
        script::Run running;
        running.source = "const a = 1;\n\nconst b = nothingOfThatName(a);\nreturn b;";
        engine.run (running);
        script::Run thrown;
        thrown.source = "throw new Error('my own words');";
        engine.run (thrown);
        script::Run inside;
        inside.source = "// line 1\nreturn mapNotes(n => {\n  n.mc = n.nothing.here;\n});";
        inside.input = "{\"notes\":[{\"id\":0,\"chord\":0,\"voice\":0,\"onset\":0,\"mc\":6000,\"dur\":1000,\"vel\":100,\"sound\":\"\",\"glide\":[],\"slots\":{}}],\"roll\":{}}";
        engine.run (inside);
        script::Run number;
        number.source = "return 42;";
        engine.run (number);
        script::Run mixed;
        mixed.source = "return [ { mc: 6000 }, 'no note' ];";
        engine.run (mixed);
        const bool ok = ! syntax.ok && syntax.errorLine == 2 && syntax.error.startsWith ("Line 2: ") && syntax.result.isEmpty()
                        && ! running.ok && running.errorLine == 3 && running.error.contains ("nothingOfThatName")
                        && ! thrown.ok && thrown.errorLine == 1 && thrown.error == "Line 1: my own words."
                        && ! inside.ok && inside.errorLine == 3
                        && ! number.ok && number.error.contains ("the script returned a number") && number.error.contains ("Return the notes")
                        && ! mixed.ok && mixed.error.contains ("entry 2 of what the script returned is not a note");
        if (! ok)
            line ("| (what the engine said: " + syntax.error + " // " + running.error + " // " + thrown.error + " // " + inside.error + " // " + number.error + " // " + mixed.error + ") | |");
        checkRow (ok, "A script that cannot be read (a line that ends too early) is not run, and the error names its line. One that fails while it runs (a function that does not exist, "
                      "an error thrown, a mistake inside `mapNotes`) stops there, and the error names that line. One that returns something that is no list of notes (a number; a list "
                      "with a word in it) is told so. In every case nothing is given back to the roll");
    }

    // --- The limit, and Stop ---
    {
        script::Engine engine;
        script::Run endless;
        endless.source = "let n = 0;\nwhile (true) { n++; }";
        endless.limitSeconds = 0.3;
        const auto before = juce::Time::getMillisecondCounterHiRes();
        engine.run (endless);
        const double took = (juce::Time::getMillisecondCounterHiRes() - before) / 1000.0;
        bool ok = ! endless.ok && endless.stopped && took >= 0.25 && took < 3.0 && endless.error.contains ("ran longer than 0.3 s and was stopped") && endless.result.isEmpty();

        // Stop, from another thread, as the button does it.
        script::Engine second;
        script::Run long1;
        long1.source = "while (true) {}";
        long1.limitSeconds = 30.0;
        const auto start = juce::Time::getMillisecondCounterHiRes();
        std::thread stopper ([&second] { std::this_thread::sleep_for (std::chrono::milliseconds (150)); second.stop(); });
        second.run (long1);
        stopper.join();
        const double stoppedAfter = (juce::Time::getMillisecondCounterHiRes() - start) / 1000.0;
        ok = ok && ! long1.ok && long1.stopped && stoppedAfter < 5.0 && long1.error == "The script was stopped.";

        // A script that ends in time is not touched by the limit.
        script::Engine third;
        script::Run quick;
        quick.source = "let s = 0; for (let i = 0; i < 100000; i++) s += i; post(s);";
        quick.limitSeconds = 20.0;
        third.run (quick);
        ok = ok && quick.ok && ! quick.stopped && quick.posted.size() == 1 && quick.posted[0] == "4999950000";
        checkRow (ok, "A script that never ends is stopped when its limit is over (here 0.3 s; in the app 20 s, Joost, 17 Dec), and the notice says so; Stop ends one from outside "
                      "at once (\"The script was stopped.\"). Nothing is given back to the roll by a script that was stopped. A script that ends in time is not touched");
    }

    // --- Shut in ---
    {
        const auto outside = valueOf ("[typeof require, typeof fetch, typeof XMLHttpRequest, typeof process, typeof std, typeof os, typeof load, typeof read, typeof scriptArgs, typeof globalThis.window]");
        const auto inside = valueOf ("[typeof JSON, typeof Math, typeof Array.prototype.map, typeof Map, typeof notes, typeof mapNotes, typeof post, typeof random, typeof roll]");
        checkRow (outside == "[\"undefined\",\"undefined\",\"undefined\",\"undefined\",\"undefined\",\"undefined\",\"undefined\",\"undefined\",\"undefined\",\"undefined\"]"
                  && inside == "[\"object\",\"object\",\"function\",\"function\",\"function\",\"function\",\"function\",\"function\",\"object\"]",
                  "A script can compute and nothing else: nothing that reads or writes files, reaches the network or starts a program is there for it (`require`, `fetch`, "
                  "`XMLHttpRequest`, `process`, the engine's own `std` and `os`). JavaScript's own tools are (`JSON`, `Math`, lists, maps), with `notes`, `mapNotes`, `post`, `random` and `roll`"
                  + (outside.startsWith ("[\"undefined") && inside.startsWith ("[\"object") ? juce::String() : " (found: " + outside + " and " + inside + ")"));
    }

    script::Reading reading;
    reading.title = "notes";
    reading.playhead = 1250.0;
    reading.standardPitch = 442.0;
    reading.curveB = { { 0.0, 0.0, 0.0 }, { 1.0, 1.0, 0.0 } };
    reading.soundsOf = [] (int) { return juce::StringArray { "sine", "bell" }; };

    // --- What a script is given ---
    {
        bool ok = made;
        Roll with = roll;
        if (made)
        {
            noteOf (with, plain).breakpoints.resize (2);
            noteOf (with, plain).breakpoints[1].position = 1.0;
            noteOf (with, plain).breakpoints[1].cents = 300.0;
            noteOf (with, plain).breakpoints[1].slope = 0.25;
            bool changed = false;
            maket::slots::setContent (with, { plain }, 24, "text", "poco a poco", changed);
            maket::Marker marker;
            marker.position = 750.0;
            marker.names.items.push_back (maket::Llll::makeSymbol ("here"));
            with.markers.push_back (marker);
            with.voices[1].chords[0].notes[1].flags |= maket::flagLocked;           // the E5 of the chord
        }
        std::set<maket::NoteRef> all;
        for (int v = 0; v < 3 && made; ++v)
            for (const auto& ref : allOf (with, v)) all.insert (ref);
        int locked = 0;
        const auto handed = made ? script::given (with, all, &locked) : std::vector<maket::NoteRef>();
        juce::var input;
        ok = ok && juce::JSON::parse (script::inputOf (with, all, reading), input).wasOk() && handed.size() == 7 && locked == 1;
        if (ok)
        {
            const auto notes = input["notes"];
            const auto about = input["roll"];
            // In the order of time, then of the voices: A5 (0), C5 and G5 of the chord (the locked E5 is not handed over), the curve's C5, then D5 (1000), C6 (1500), A5 (2000).
            ok = notes.size() == 7 && (int) notes[0]["voice"] == 0 && (int) notes[1]["voice"] == 1 && near ((double) notes[1]["mc"], 6000.0) && near ((double) notes[2]["mc"], 6700.0)
                 && (int) notes[1]["chord"] == (int) notes[2]["chord"] && (int) notes[2]["chord"] != (int) notes[3]["chord"]
                 && (int) notes[3]["voice"] == 2 && near ((double) notes[4]["onset"], 1000.0) && near ((double) notes[5]["mc"], 7200.0) && near ((double) notes[6]["onset"], 2000.0);
            for (int i = 0; i < 7 && ok; ++i) ok = (int) notes[i]["id"] == i;
            // The note with the curve: its length, its velocity, its sound; the curve from 0 to 1 across, with its bends.
            const auto c = notes[3];
            const auto curve = c["slots"]["2"];
            ok = ok && near ((double) c["dur"], 1000.0) && (int) c["vel"] == 80 && c["sound"].toString() == "bell" && c["glide"].size() == 0 && ! c["slots"].hasProperty ("1")
                 && curve.size() == 5 && near ((double) curve[1][0], 0.1) && near ((double) curve[1][1], 1.0) && near ((double) curve[1][2], 0.5)
                 && near ((double) curve[3][0], 0.7) && near ((double) curve[3][1], 96.0 / 127.0) && near ((double) curve[3][2], -0.4);
            // The gliding note: its glide points, and a text slot as text.
            const auto d = notes[4];
            ok = ok && d["glide"].size() == 2 && near ((double) d["glide"][1][0], 1.0) && near ((double) d["glide"][1][1], 300.0) && near ((double) d["glide"][1][2], 0.25)
                 && d["slots"]["24"].toString() == "poco a poco" && d["sound"].toString().isEmpty();
            // What else can be read.
            ok = ok && about["name"].toString() == "notes" && near ((double) about["playhead"], 1250.0) && near ((double) about["standardPitch"], 442.0)
                 && near ((double) about["length"], 3100.0) && near ((double) about["selection"]["start"], 0.0) && near ((double) about["selection"]["end"], 3100.0)
                 && about["voices"].size() == 3 && about["voices"][0]["name"].toString() == "eleven" && about["voices"][2]["engine"].toString().containsIgnoreCase ("synth")
                 && about["voices"][1]["sounds"].size() == 2 && about["voices"][1]["sounds"][1].toString() == "bell"
                 && about["voices"][0]["slots"]["2"]["kind"].toString() == "function" && near ((double) about["voices"][0]["slots"]["2"]["low"], 0.0)
                 && near ((double) about["voices"][0]["slots"]["2"]["high"], 1.0) && about["voices"][0]["slots"]["1"]["kind"].toString() == "text"
                 && about["markers"].size() == 1 && near ((double) about["markers"][0]["onset"], 750.0) && about["markers"][0]["name"].toString() == "here"
                 && about["curveB"].size() == 2 && near ((double) about["curveB"][1][1], 1.0);
        }
        // The same from inside a script.
        if (ok)
        {
            script::Run run;
            run.source = "notes().length + ' ' + roll.voices[notes()[3].voice].name + ' ' + notes()[3].sound + ' ' + notes()[3].slots[2].length + ' ' + roll.markers[0].name";
            run.expression = true;
            run.input = script::inputOf (with, all, reading);
            script::Engine engine;
            engine.run (run);
            ok = run.ok && run.value == "7 curve bell 5 here";
        }
        checkRow (ok, "What a script is given: the selected notes that are not locked, in the order of time, each with its voice, onset, pitch in midicents, length, velocity, the sound "
                      "of slot 1, its glide points, and its other slots by number (a curve as points from 0 to 1 along the note, with their bends; a text as text). A locked note is not "
                      "handed over. Besides: the snippet's name and length, the playhead, the standard pitch, the span of the selection, the voices with their names, engines, sounds and "
                      "slots, the markers, and Curve B");
    }

    // --- Given back as they were, and changed ---
    {
        bool ok = made;
        // Nothing touched: nothing changes, the roll is byte for byte what it was.
        Roll untouched = roll;
        std::set<maket::NoteRef> all;
        for (int v = 0; v < 3 && made; ++v)
            for (const auto& ref : allOf (untouched, v)) all.insert (ref);
        auto chosen = all;
        const auto asGiven = runOn (untouched, chosen, "return notes();", reading);
        const auto mapped = runOn (untouched, chosen, "return mapNotes(n => {});", reading);
        const auto silent = runOn (untouched, chosen, "post(notes().length);", reading);
        ok = ok && asGiven.run.ok && asGiven.outcome.given == 8 && asGiven.outcome.same == 8 && ! asGiven.outcome.anything()
             && mapped.run.ok && mapped.outcome.same == 8 && ! mapped.outcome.anything() && silent.run.ok && silent.run.result.isEmpty() && ! silent.outcome.anything()
             && maket::writeBachRollText (untouched) == original && chosen == all;

        // Every second note an octave lower and softer (the third example).
        Roll lower = roll;
        chosen = allOf (lower, 0);
        for (const auto& ref : allOf (lower, 2)) chosen.insert (ref);
        const auto octave = runOn (lower, chosen, script::Shelf::exampleSource ("Example - every second note an octave lower"), reading);
        // (In the order of time: A5 at 0, the curve's C5 at 0, D5 at 1000, A5 at 2000: the second and the fourth go down.)
        ok = ok && octave.run.ok && octave.outcome.changed == 2 && octave.outcome.same == 2 && octave.outcome.made == 0 && octave.outcome.gone == 0
             && lineOf (lower, 0) == "0.0 6900.0 1100.0 100 | 2000.0 5700.0 1100.0 80" && lineOf (lower, 2) == "0.0 4800.0 1000.0 64 | 1000.0 6200.0 1000.0 70"
             && same (maket::curves::pointsOf (lower.voices[2].chords[0].notes[0], 2), testCurve())                     // (its curve and its sound are as they were)
             && maket::slots::contentText (lower.voices[2].chords[0].notes[0], 1, "text") == "bell" && chosen.size() == 4
             && lineOf (lower, 1) == lineOf (roll, 1);
        ok = ok && octave.outcome.inWords() == "2 notes changed; 2 came out as they were";

        // Time and length: later, and twice as long; a curve goes along with its note's length.
        Roll longer = roll;
        chosen = { curved };
        const auto stretched = runOn (longer, chosen, "return mapNotes(n => { n.onset += 250; n.dur *= 2; });", reading);
        Row twice = testCurve();
        for (auto& p : twice) p.x *= 2.0;
        ok = ok && stretched.outcome.changed == 1 && lineOf (longer, 2) == "250.0 6000.0 2000.0 80 | 1000.0 6200.0 1000.0 70"
             && same (maket::curves::pointsOf (longer.voices[2].chords[0].notes[0], 2), twice);
        checkRow (ok, "What the script returns stands in the place of the selected notes. Returned as they were given (`return notes();`, or `mapNotes` with nothing done), or nothing "
                      "returned at all: nothing changes, and the roll is byte for byte what it was. The example \"every second note an octave lower\": two of four notes go down an "
                      "octave and get softer (a velocity is a whole number), the other two and everything the script did not touch (a curve, a sound) stay. A note made twice as long "
                      "takes its curve along: a script sees a curve from 0 to 1 along the note");
    }

    // --- Fewer, more, elsewhere; what cannot be used ---
    {
        bool ok = made;
        // Taken out: the notes under C#5 go.
        Roll fewer = roll;
        auto chosen = allOf (fewer, 1);
        const auto out = runOn (fewer, chosen, "return mapNotes(n => n.mc < 6100 ? null : undefined);", reading);
        ok = ok && out.outcome.gone == 1 && out.outcome.same == 3 && out.outcome.changed == 0 && fewer.voices[1].chords[0].notes.size() == 2
             && lineOf (fewer, 1) == "0.0 6400.0 1000.0 90 | 0.0 6700.0 1000.0 90 | 1500.0 7200.0 500.0 90" && chosen.size() == 3;

        // More: every note with an echo half a second later, softer. The echoes of a chord are a chord.
        Roll more = roll;
        chosen = allOf (more, 1);
        const auto echo = runOn (more, chosen, "return mapNotes(n => [n, { ...n, onset: n.onset + 500, vel: n.vel / 2 }]);", reading);
        ok = ok && echo.outcome.same == 4 && echo.outcome.made == 4 && more.voices[1].chords.size() == 4
             && lineOf (more, 1) == "0.0 6000.0 1000.0 90 | 0.0 6400.0 1000.0 90 | 0.0 6700.0 1000.0 90 | 500.0 6000.0 1000.0 45 | 500.0 6400.0 1000.0 45 | 500.0 6700.0 1000.0 45 | "
                                    "1500.0 7200.0 500.0 90 | 2000.0 7200.0 500.0 45"
             && more.voices[1].chords[1].notes.size() == 3 && chosen.size() == 8;

        // One note of a chord moved: it leaves the chord; all three moved together: the chord goes as it is.
        Roll apart = roll;
        chosen = { { 1, 0, 0 }, { 1, 0, 1 }, { 1, 0, 2 } };
        runOn (apart, chosen, "return mapNotes(n => { if (n.mc === 6700) n.onset = 300; });", reading);
        Roll together = roll;
        chosen = { { 1, 0, 0 }, { 1, 0, 1 }, { 1, 0, 2 } };
        runOn (together, chosen, "return mapNotes(n => { n.onset = 300; });", reading);
        ok = ok && apart.voices[1].chords.size() == 3 && apart.voices[1].chords[0].notes.size() == 2 && apart.voices[1].chords[1].notes.size() == 1 && near (apart.voices[1].chords[1].onset, 300.0)
             && together.voices[1].chords.size() == 2 && together.voices[1].chords[0].notes.size() == 3 && near (together.voices[1].chords[0].onset, 300.0);

        // To another voice; and new notes written from nothing: one alone, two as a chord.
        Roll moved = roll;
        chosen = { { 1, 1, 0 } };                   // the C6
        const auto elsewhere = runOn (moved, chosen,
                                      "const n = notes()[0];\nn.voice = 0;\nreturn [n, { onset: 4000, mc: 6050, dur: 250, vel: 60, sound: 'sine' }, { onset: 5000, mc: 6000 }, { onset: 5000, mc: 6700 }];", reading);
        ok = ok && elsewhere.outcome.changed == 1 && elsewhere.outcome.made == 3
             && lineOf (moved, 0) == "0.0 6900.0 1100.0 100 | 1500.0 7200.0 500.0 90 | 2000.0 6900.0 1100.0 100"
             && lineOf (moved, 1) == "0.0 6000.0 1000.0 90 | 0.0 6400.0 1000.0 90 | 0.0 6700.0 1000.0 90 | 4000.0 6050.0 250.0 60 | 5000.0 6000.0 1000.0 100 | 5000.0 6700.0 1000.0 100"
             && moved.voices[1].chords.size() == 3 && moved.voices[1].chords[2].notes.size() == 2
             && maket::slots::contentText (moved.voices[1].chords[1].notes[0], 1, "text") == "sine";

        // What cannot be used is left out and counted: a pitch outside the range, a length of nothing, a voice that is not there, a number that is none.
        Roll bad = roll;
        chosen = allOf (bad, 0);
        const auto refused = runOn (bad, chosen,
                                    "const all = notes();\nall[0].mc = 20000;\nall[1].dur = 0;\nreturn all.concat([{ mc: 6000, voice: 9 }, { mc: 6000, onset: -5 }, { mc: 0 / 0 }, { mc: 6100, onset: 100 }]);", reading);
        ok = ok && refused.run.ok && refused.outcome.leftOut == 5 && refused.outcome.gone == 2 && refused.outcome.made == 1 && refused.outcome.inWords().contains ("5 returned notes were left out")
             && refused.outcome.inWords().contains ("a pitch outside 0 to 12700") && lineOf (bad, 0) == "100.0 6100.0 1000.0 100";
        checkRow (ok, "Fewer and more: a note for which `mapNotes` is given `null` is taken out; a list puts several notes in the place of one (an echo half a second later of every "
                      "note: the echoes of a chord are a chord). One note of a chord that is moved leaves the chord; all of them moved together stay the chord they were. A note can go "
                      "to another voice. Notes written from nothing are new notes, those at one time a chord. What cannot be used (a pitch outside 0 to 12700, a length under 1 ms, a "
                      "voice the roll does not have, an onset before 0, something that is no number) is left out and counted, with the reason");
    }

    // --- Curves, sounds and texts; the two scripts of the slot editor ---
    {
        bool ok = made;
        const std::set<maket::NoteRef> one { curved };
        // The bell script "y-axis retrograde" against "Reverse the Values"; "full retrograde" against "Play the Curve Backwards".
        Roll byScript = roll, byCommand = roll;
        auto chosen = one;
        const auto values = runOn (byScript, chosen, script::Shelf::exampleSource ("Example - the values of a curve backwards"), reading);
        if (made) edition::apply (byCommand, one, 2, command ("curve.reverseValues"), {});
        ok = ok && values.run.ok && values.outcome.changed == 1
             && same (maket::curves::pointsOf (noteOf (byScript, curved), 2), maket::curves::pointsOf (noteOf (byCommand, curved), 2))
             && ! same (maket::curves::pointsOf (noteOf (byScript, curved), 2), testCurve());
        Roll backScript = roll, backCommand = roll;
        chosen = one;
        const auto whole = runOn (backScript, chosen, script::Shelf::exampleSource ("Example - a curve backwards in time"), reading);
        if (made) edition::apply (backCommand, one, 2, command ("curve.retrograde"), {});
        ok = ok && whole.run.ok && whole.outcome.changed == 1
             && same (maket::curves::pointsOf (noteOf (backScript, curved), 2), maket::curves::pointsOf (noteOf (backCommand, curved), 2));
        // Twice backwards is the curve as it was.
        chosen = one;
        runOn (backScript, chosen, script::Shelf::exampleSource ("Example - a curve backwards in time"), reading);
        ok = ok && same (maket::curves::pointsOf (noteOf (backScript, curved), 2), testCurve());

        // A curve written from nothing, into a note that held none; a slot emptied; a sound and a text set.
        Roll written = roll;
        chosen = { curved, plain };
        const auto drawn = runOn (written, chosen,
                                  "return mapNotes(n => {\n  if (n.slots[2]) { delete n.slots[2]; n.sound = ''; }\n  else { n.slots[2] = [[1, 0.25], [0, 1, 0], [0.5, 0.5, -0.3]]; n.sound = 'bell'; n.slots[24] = 'dolce'; }\n});", reading);
        ok = ok && drawn.run.ok && drawn.outcome.changed == 2 && maket::curves::pointsOf (noteOf (written, curved), 2).empty()
             && maket::slots::contentText (noteOf (written, curved), 1, "text").isEmpty()
             && same (maket::curves::pointsOf (noteOf (written, plain), 2), { { 0.0, 1.0, 0.0 }, { 500.0, 0.5, -0.3 }, { 1000.0, 0.25, 0.0 } })      // (in the order of their times)
             && maket::slots::contentText (noteOf (written, plain), 1, "text") == "bell" && maket::slots::contentText (noteOf (written, plain), 24, "text") == "dolce";

        // A glide written: from the note's own pitch up a fourth; one that does not begin at the note's pitch moves the pitch.
        Roll gliding = roll;
        chosen = { plain };
        runOn (gliding, chosen, "return mapNotes(n => { n.glide = [[0, 100, 0], [1, 600, 0.5]]; });", reading);
        if (ok)
        {
            const auto& note = noteOf (gliding, plain);
            ok = near (note.cents, 6300.0) && note.breakpoints.size() == 2 && near (note.breakpoints[0].cents, 0.0) && near (note.breakpoints[1].cents, 500.0)
                 && near (note.breakpoints[1].position, 1.0) && near (note.breakpoints[1].slope, 0.5);
        }
        // What does not fit a slot is said, and that slot is left as it was.
        Roll wrong = roll;
        chosen = { curved };
        const auto trouble = runOn (wrong, chosen, "return mapNotes(n => { n.slots[2] = 'words'; n.slots[24] = [[0, 1]]; n.slots.nine = 1; });", reading);
        ok = ok && trouble.run.ok && trouble.outcome.changed == 0 && trouble.outcome.inWords().contains ("slot 2 holds a curve") && trouble.outcome.inWords().contains ("slot 24 holds no curve")
             && trouble.outcome.inWords().contains ("is no slot number") && same (maket::curves::pointsOf (noteOf (wrong, curved), 2), testCurve());
        checkRow (ok, "The two scripts of the ScAst slot editor, as examples in JavaScript: \"y-axis retrograde\" gives what the command \"Reverse the Values\" gives, \"full retrograde\" "
                      "what \"Play the Curve Backwards\" gives, point for point with the bends; twice backwards is the curve as it was. A script writes a curve into a note that held "
                      "none (the points come in the order of their times), empties a slot by taking it out of `slots`, sets the sound and a text. A glide is written as its points; "
                      "one that does not begin at the note's own pitch moves that pitch. What does not fit a slot (words where a curve belongs, points where a text belongs) is said, "
                      "and the slot is left as it was");
    }

    // --- The saved scripts ---
    {
        const auto scripts = work.getChildFile ("Scripts of the test");
        scripts.deleteRecursively();
        const script::Shelf shelf (scripts);
        bool ok = shelf.saved().isEmpty() && script::Shelf::examples().size() == 3 && script::Shelf::blank().contains ("mapNotes")
                  && script::Shelf::isExample ("Example - a curve backwards in time") && shelf.sourceOf ("Example - a curve backwards in time").contains ("return mapNotes")
                  && shelf.sourceOf ("Nothing of that name").isEmpty();
        ok = ok && shelf.write ("Lower", "return mapNotes(n => { n.mc -= 100; });\n").wasOk() && shelf.write ("  An echo.js ", "// echo\n").wasOk() && shelf.write (" ", "x").failed()
             && shelf.saved() == juce::StringArray { "An echo", "Lower" } && shelf.isSaved ("lower") == scripts.getChildFile ("lower.js").existsAsFile()
             && shelf.sourceOf ("Lower") == "return mapNotes(n => { n.mc -= 100; });\n" && scripts.getChildFile ("An echo.js").loadFileAsString() == "// echo\n"
             && script::Shelf::legalName ("a/b:c?.js") == juce::File::createLegalFileName ("a/b:c?") && script::Shelf::legalName (" .js ").isEmpty();
        // A saved script of the name of an example comes before the example.
        ok = ok && shelf.write ("Example - a curve backwards in time", "// mine\n").wasOk() && shelf.sourceOf ("Example - a curve backwards in time") == "// mine\n";
        // The examples run as they are, on nothing.
        for (const auto& name : script::Shelf::examples())
        {
            script::Run run;
            run.source = script::Shelf::exampleSource (name);
            script::Engine engine;
            engine.run (run);
            ok = ok && run.ok;
        }
        scripts.deleteRecursively();
        checkRow (ok, "A saved script is a plain text file `name.js` in the Scripts folder; the list is the folder's, in the order of the names. Maket brings three examples that need no "
                      "file (the two scripts of the slot editor, and \"every second note an octave lower\"); a saved script of the same name comes before the example");
    }

    // --- A project to try it in ---
    {
        const auto out = temp.getChildFile ("written by Maket").getChildFile ("Edition test of 9f.1 by Maket");
        out.deleteRecursively();
        bool ok = made && out.createDirectory().wasOk();
        const auto tryFolder = out.getChildFile ("Edition project of 9f.1 by Maket");
        maket::Project tryIn;
        juce::String tryId;
        Roll tryRoll;
        juce::StringArray said;
        ok = ok && maket::Project::create (tryFolder, 48000.0, 442.0, tryIn).wasOk()
             && tryIn.newRoll ("Edition test of 9f.1", { { "eleven", "G" }, { "chords", "G" }, { "curve", "G" } }, VoiceEngine::synth, tryId).wasOk()
             && tryIn.loadRoll (tryId, tryRoll, said).wasOk();
        if (ok)
        {
            for (int v = 0; v < 3; ++v) tryRoll.voices[(size_t) v].chords = roll.voices[(size_t) v].chords;
            ok = tryIn.saveRoll (tryId, tryRoll).wasOk();
            maket::Project reopened;
            Roll tryBack;
            ok = ok && maket::Project::open (tryFolder, reopened, said).wasOk() && reopened.loadRoll (tryId, tryBack, said).wasOk() && tryBack.numNotes() == 2 + 4 + 2
                 && maket::curves::pointsOf (tryBack.voices[2].chords[0].notes[0], 2).size() == 5;
        }
        checkRow (ok, "Left to try it in, in `Temp/written by Maket/Edition test of 9f.1 by Maket`: the project `Edition project of 9f.1 by Maket` with the snippet \"Edition test of 9f.1\". "
                      "Voice \"eleven\": A5 twice, each 1100 ms long (cut 3:5:2:1 it gives pieces of 300, 500, 200 and 100 ms). Voice \"chords\": a chord of C5, E5 and G5 and a single "
                      "C6. Voice \"curve\": a C5 with a curve of five points and bent lines in slot 2 and the sound \"bell\", and a D5 without a curve");
    }

    folder.deleteRecursively();
    line();
}
