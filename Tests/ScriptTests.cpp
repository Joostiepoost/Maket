// ScriptTests.cpp — stage 9f.1: presets of the Edition commands, the fifth way of cutting notes (in proportions),
// and scripts on the selected notes. Stage 9f.2 (the second function, below): Mikrolab's functions, new material into
// a new snippet, Edition commands and presets called from a script, a script's own settings, and libraries.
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
        number.source = "return 'forty-two';";
        engine.run (number);
        script::Run mixed;
        mixed.source = "return [ { mc: 6000 }, 'no note' ];";
        engine.run (mixed);
        const bool ok = ! syntax.ok && syntax.errorLine == 2 && syntax.error.startsWith ("Line 2: ") && syntax.result.isEmpty()
                        && ! running.ok && running.errorLine == 3 && running.error.contains ("nothingOfThatName")
                        && ! thrown.ok && thrown.errorLine == 1 && thrown.error == "Line 1: my own words."
                        && ! inside.ok && inside.errorLine == 3
                        && ! number.ok && number.error.contains ("the script returned a string") && number.error.contains ("Return the notes")
                        && ! mixed.ok && mixed.error.contains ("entry 2 of what the script returned is not a note");
        if (! ok)
            line ("| (what the engine said: " + syntax.error + " // " + running.error + " // " + thrown.error + " // " + inside.error + " // " + number.error + " // " + mixed.error + ") | |");
        checkRow (ok, "A script that cannot be read (a line that ends too early) is not run, and the error names its line. One that fails while it runs (a function that does not exist, "
                      "an error thrown, a mistake inside `mapNotes`) stops there, and the error names that line. One that returns something that is no list of notes (a word; a list "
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
        bool ok = shelf.saved().isEmpty() && script::Shelf::examples().size() == 9 && script::Shelf::blank().contains ("mapNotes")
                  && script::Shelf::isExample ("Example - a curve backwards in time") && shelf.sourceOf ("Example - a curve backwards in time").contains ("return mapNotes")
                  && shelf.sourceOf ("Nothing of that name").isEmpty();
        ok = ok && shelf.write ("Lower", "return mapNotes(n => { n.mc -= 100; });\n").wasOk() && shelf.write ("  An echo.js ", "// echo\n").wasOk() && shelf.write (" ", "x").failed()
             && shelf.saved() == juce::StringArray { "An echo", "Lower" } && shelf.isSaved ("lower") == scripts.getChildFile ("lower.js").existsAsFile()
             && shelf.sourceOf ("Lower") == "return mapNotes(n => { n.mc -= 100; });\n" && scripts.getChildFile ("An echo.js").loadFileAsString() == "// echo\n"
             && script::Shelf::legalName ("a/b:c?.js") == juce::File::createLegalFileName ("a/b:c?") && script::Shelf::legalName (" .js ").isEmpty();
        // A saved script of the name of an example comes before the example.
        ok = ok && shelf.write ("Example - a curve backwards in time", "// mine\n").wasOk() && shelf.sourceOf ("Example - a curve backwards in time") == "// mine\n";
        // The examples of 9f.1 run as they are, on nothing (those of 9f.2 are run in section 50, on a snippet).
        for (int e = 0; e < 3; ++e)
        {
            const auto name = script::Shelf::examples()[e];
            script::Run run;
            run.source = script::Shelf::exampleSource (name);
            script::Engine engine;
            engine.run (run);
            ok = ok && run.ok;
        }
        scripts.deleteRecursively();
        checkRow (ok, "A saved script is a plain text file `name.js` in the Scripts folder; the list is the folder's, in the order of the names. Maket brings examples that need no "
                      "file (three with 9f.1: the two scripts of the slot editor, and \"every second note an octave lower\"; five more with 9f.2; one with a fault in it, for the debugger, with 15f); a saved script of the same name "
                      "comes before the example");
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

// ================================================================================================
// Stage 9f.2
// ================================================================================================

namespace
{
    /** A run as the page does it: the script on its own copy of the roll, and what came of it. */
    struct Tried
    {
        script::Run run;
        script::Session session;
        script::Product product;
    };

    script::Reading readingOfTest()
    {
        script::Reading reading;
        reading.title = "test";
        reading.standardPitch = 442.0;
        reading.synthSounds = { "sine", "saw", "bell" };
        reading.instruments = { { "Flute", maket::slots::engineId (maket::slots::VoiceEngine::conTimbre) } };
        return reading;
    }

    std::unique_ptr<Tried> tryOn (const Roll& roll, const std::set<maket::NoteRef>& notes, const juce::String& source, bool asNew = false, juce::int64 seed = 1,
                                  const std::map<juce::String, juce::String>& settings = {}, const edition::Presets* presets = nullptr,
                                  const std::vector<std::pair<juce::String, juce::String>>* libraries = nullptr, const script::Reading* readingToUse = nullptr)
    {
        auto t = std::make_unique<Tried>();
        t->session.roll = roll;
        t->session.notes = notes;
        t->session.reading = readingToUse != nullptr ? *readingToUse : readingOfTest();
        t->session.reading.freeze (roll);
        if (presets != nullptr) t->session.presets = *presets;
        t->session.givenAtStart = (int) script::given (roll, notes).size();
        t->run.source = source;
        t->run.seed = seed;
        t->run.settings = settings;
        t->run.libraries = libraries != nullptr ? *libraries : script::Shelf (juce::File()).libraries();
        script::Engine engine;
        engine.run (t->run, &t->session);
        if (t->run.ok) t->product = script::productOf (t->session, t->run, asNew);
        return t;
    }

    /** A value with the roll's facts of the test (standard pitch 442). */
    juce::String valueAt442 (const juce::String& expression, juce::int64 seed = 1)
    {
        return valueOf (expression, seed, "{\"notes\":[],\"roll\":{\"standardPitch\":442}}");
    }

    /** Says on the terminal what a failed check found, so that it can be looked into; the report holds the verdict only. */
    void rowOf (bool ok, const juce::String& text, const juce::String& found = {})
    {
        if (! ok && found.isNotEmpty()) std::cout << "  (found: " << found << ")" << std::endl;
        checkRow (ok, text);
    }

    // Two of Mikrolab's own examples, letter for letter as they stand in claude.ai/artifact/LshaVzuZ6vDWvJR1PkLsjN on 17 Dec 2026.
    const char* mikrolabMirror =
R"JS(// Works on whatever is in the score editor right now.
// Mirror every pitch around an axis and stretch time by 1.5.
const axis = 6150;                // C4 + 150 cents
return mapNotes(n => ({
  ...n,
  mc: 2 * axis - n.mc,
  onset: n.onset * 1.5,
  dur: n.dur * 1.5,
}));
)JS";

    const char* mikrolabMarkov =
R"JS(// Uses markov() and accel() from "Library: rhythm and series tools".
// Open that library in this menu and tap "Use library" first.
seed(3);
const scale = arithmSer(6000, 7200, 50);           // quarter-tone scale
const training = scale.concat(permutRandom(scale), scale.slice().reverse());
const tune = markov(training, 28);
const durs = accel(28, 400, 90, 0.5);               // speeds up
const line = chordSeq({ mc: tune, onset: dxToX(0, durs), dur: durs, name: "Markov" });
return hairpin(line, "p", "pp", "ff");
)JS";

    // The scripts left for the test on the Mac (and run here first).
    const char* tryUpAndCut =
R"JS(// Stage 9f.2: Edition commands called from a script, one after the other,
// on the selected notes. A quarter tone up, then every note cut in two pieces
// of 3 to 1, then every second piece softer.
edition("Transpose", { by: 50 });
const pieces = edition("Cut the Notes", {
  how: "in the proportions typed below",
  proportions: "3:1"
});
post(pieces.length + " pieces");
return pieces.map((n, i) => { if (i % 2 === 1) n.vel = 40; return n; });
)JS";

    const char* trySetting =
R"JS(// Stage 9f.2: a script with settings of its own. The Edition panel shows a field for each.
const cents = setting("cents", 50);          // a number
const mark = setting("dynamic", "mf");       // words
return mapNotes(n => { n.mc += cents; n.dyn = mark; });
)JS";

    const char* tryTwoVoices =
R"JS(// Stage 9f.2: new material. It needs no selection: what it returns becomes a new snippet.
// Two voices: a rising line on the synth's "saw" with a crescendo, and a held bass.
const line = chordSeq({
  mc: arithmSer(6000, 7100, 100), delta: 250, dur: 220,
  name: "line", instrument: "saw"
});
hairpin(line, "pp", "ff");
const bass = chordSeq({
  mc: [3600, 4300], onset: [0, 1500], dur: 1500, vel: 70,
  name: "bass", clef: "F"
});
return [line, bass];
)JS";

    const char* tryLibraryUse =
R"JS(// Stage 9f.2: uses lowFifth() and echo() from the library "9f2 own functions"
// (copy that file into Scripts/Libraries first).
return mapNotes(n => [n, ...echo(n, 3, 200).map(e => { e.mc = lowFifth(e.mc); return e; })]);
)JS";

    const char* tryLibrary =
R"JS(// A library for the test of stage 9f.2: every function at the left margin is there for every script.

// A fifth above, a quarter tone flat.
function lowFifth(mc) {
  return mc + 650;
}

// times copies of a note, each `gap` ms later and softer than the one before.
function echo(note, times = 2, gap = 250) {
  return repeatN(i => _softer(note, (i + 1) * gap, i + 1), times);
}

function _softer(note, later, k) {
  return { voice: note.voice, onset: note.onset + later, mc: note.mc, dur: note.dur, vel: Math.max(1, Math.round(note.vel * Math.pow(0.6, k))) };
}
)JS";
}

void testScriptMaterial (const juce::File& work, const juce::File& temp)
{
    line ("## 50. Scripts: Mikrolab's functions, new material, Edition commands from a script, settings and libraries (stage 9f.2)");
    line();
    line ("The second sitting of 9f, by Joost's words on the points F8, F10, F11 and F12 of the layout (17 Dec 2026): Mikrolab's functions under their own names, so that a Mikrolab "
          "script runs in Maket as it is; a script that makes new material, which goes into a new snippet; `edition(...)` and `preset(...)`, which run an Edition command or a saved "
          "preset from inside a script; `setting(...)`, for which the Edition panel shows a field; and files of own functions (libraries) that every script can call. The functions' "
          "code is Mikrolab's own (claude.ai/artifact/LshaVzuZ6vDWvJR1PkLsjN, as it was on 17 Dec 2026), with two differences: Hertz go by the project's standard pitch, and middle C "
          "is named C5, as in Maket and bach.");
    line();
    line ("| Check | Result |");
    line ("|---|---|");

    // --- Lists and series ---
    {
        const juce::String got = valueOf ("[arithmSer(0, 10, 2), geomSer(1, 2, 5), xToDx([0, 100, 300, 600]), dxToX(0, [100, 200, 300]), omScale([0, 5, 10], 0, 100), "
                                          "interpolation([0, 10], [100, 20], 5), repeatN(i => i * i, 3), repeatN(7, 2), rotate([1, 2, 3, 4], 1), rotate([1, 2, 3, 4], -1), flat([1, [2, [3]]]), "
                                          "matTrans([[1, 2], [3, 4]]), group([1, 2, 3, 4, 5], 2), group([1, 2, 3, 4, 5], [1, 3]), clip(150, 0, 127), clip([-5, 50], 0, 127)]");
        rowOf (got == "[[0,2,4,6,8,10],[1,2,4,8,16],[100,200,300],[0,100,300,600],[0,50,100],[[0,10],[25,12.5],[50,15],[75,17.5],[100,20]],[0,1,4],[7,7],[2,3,4,1],[4,1,2,3],[1,2,3],"
                      "[[1,3],[2,4]],[[1,2],[3,4],[5]],[[1],[2,3,4],[5]],127,[0,50]]",
               "Mikrolab's lists and series, under their names and with their arguments: `arithmSer` (the end included), `geomSer`, `xToDx` and `dxToX`, `omScale`, `interpolation` "
               "(of numbers and of chords), `repeatN` (a function or a value), `rotate` (both ways), `flat`, `matTrans`, `group` (one size, or a list of sizes), `clip`", got);
    }

    // --- Pitch and spectra ---
    {
        const juce::String got = valueAt442 ("[mcToF(6900), fToMc(442), fToMc(884), mcToF([6900, [8100]]), approxM(6030, 4), approxM(6030), approxM(6030, 2), mcName(6000), mcName(6900), mcName(6425), "
                                             "harmSeries(4500, 5), harmSeries(4500, 3, { from: 2 }), fmSpectrum(440, 100, 2), rmSpectrum(440, 100), freqShift([440, 880], 100), "
                                             "bpf([[0, 0], [1, 10]])(0.5), bpfSample([[0, 0], [1, 10]], 5)]");
        const juce::String at440 = valueOf ("[mcToF(6900), fToMc(440)]");
        rowOf (got == "[442,6900,8100,[442,[884]],6050,6025,6000,\"C5\",\"A5\",\"E5+25\",[4500,5700,6401.955,6900,7286.314],[5700,6401.955,6900],[140,240,340,440,540,640,740],[340,540],[540,980],"
                      "5,[0,2.5,5,7.5,10]]" && at440 == "[440,6900]",
               "Mikrolab's pitches and spectra: `mcToF` and `fToMc` go by the project's standard pitch (A5 is 442 Hz in a project at 442, and 440 where nothing is said), on numbers and on "
               "nested lists; `approxM` rounds to eighth tones unless told otherwise; `mcName` names 6000 \"C5\" and 6425 \"E5+25\"; `harmSeries`, `fmSpectrum`, `rmSpectrum`, `freqShift`; "
               "`bpf` and `bpfSample`", got + " / " + at440);
    }

    // --- Voices and dynamics ---
    {
        const juce::String voice = valueOf ("chordSeq({ mc: [6000, [6400, 6700]], onset: [0, 500], dur: 400, vel: 90 })");
        const juce::String tune = valueOf ("melody([6000, 6200, 6400], 250)");
        const juce::String delta = valueOf ("chordSeq({ mc: [6000, 6200, 6400], delta: [250, 500], dur: [200], dyn: [\"p\", \"f\"] }).notes.map(n => [n.onset, n.dur, n.vel])");
        const juce::String swell = valueOf ("hairpin(chordSeq({ mc: [6000, 6200, 6400, 6500], onset: [0, 250, 500, 750], dur: 250 }), \"p\", \"f\").notes.map(n => n.vel)");
        const juce::String names = valueOf ("[dynLevel(\"mf\"), dynName(3), levelToVel(5), velToLevel(127), levelToVel(dynLevel(\"p\"))]");
        rowOf (voice == "{\"notes\":[{\"onset\":0,\"mc\":6000,\"dur\":400,\"vel\":90},{\"onset\":500,\"mc\":6400,\"dur\":400,\"vel\":90},{\"onset\":500,\"mc\":6700,\"dur\":400,\"vel\":90}]}"
               && tune == "{\"notes\":[{\"onset\":0,\"mc\":6000,\"dur\":250,\"vel\":100},{\"onset\":250,\"mc\":6200,\"dur\":250,\"vel\":100},{\"onset\":500,\"mc\":6400,\"dur\":250,\"vel\":100}]}"
               && delta == "[[0,200,49],[250,200,82],[750,200,82]]" && swell == "[49,57,66,74]" && names == "[6,\"pp\",60,11,49]",
               "Mikrolab's voices: `chordSeq` makes one voice of chords (numbers or lists) with onsets or the distances between them (`delta`), a short list repeating its last value; "
               "`melody` one voice of notes in a row; `hairpin` a crescendo over a whole voice, in the velocities too (p to f over four notes: 49, 57, 66, 74); `dynLevel`, `dynName`, "
               "`levelToVel` and `velToLevel` between the names, the levels 0 to 11 and velocity", voice + " / " + tune + " / " + delta + " / " + swell + " / " + names);
    }

    // --- Chance ---
    {
        const juce::String a = valueOf ("[permutRandom([1, 2, 3, 4, 5]), nthRandom([10, 20, 30])]", 1), again = valueOf ("[permutRandom([1, 2, 3, 4, 5]), nthRandom([10, 20, 30])]", 1);
        const juce::String other = valueOf ("[permutRandom([1, 2, 3, 4, 5]), nthRandom([10, 20, 30])]", 7);
        const juce::String own = valueOf ("(function () { seed(3); var x = permutRandom([1, 2, 3, 4, 5]); seed(3); return [x, permutRandom([1, 2, 3, 4, 5])]; })()", 99);
        juce::var parsed;
        const bool pair = juce::JSON::parse (own, parsed).wasOk() && parsed.isArray() && parsed.size() == 2 && juce::JSON::toString (parsed[0], true) == juce::JSON::toString (parsed[1], true);
        rowOf (a == again && a != other && a.startsWith ("[[") && pair,
               "`permutRandom` and `nthRandom` draw from the seed the command shows: the same seed gives the same shuffle again, another seed another; a script that calls `seed(3)` "
               "itself, as Mikrolab's examples do, gets its own row of chance from there", a + " / " + other + " / " + own);
    }

    // --- The roll of the test: the three voices of 9f.1 ---
    const auto folder = work.getChildFile ("Edition project of 9f.2");
    folder.deleteRecursively();
    maket::Project project;
    juce::String id;
    Roll roll;
    juce::StringArray remarks;
    const bool made = maket::Project::create (folder, 48000.0, 442.0, project).wasOk()
                      && project.newRoll ("notes", { { "eleven", "G" }, { "chords", "G" }, { "curve", "G" } }, VoiceEngine::synth, id).wasOk()
                      && project.loadRoll (id, roll, remarks).wasOk();
    maket::NoteRef curved;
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
        maket::edit::insertChord (roll, 2, 1000.0, 6200.0, 1000.0, 70);
        maket::curves::setPoints (noteOf (roll, curved), 2, testCurve());
        bool changed = false;
        maket::slots::setContent (roll, { curved }, 1, "text", "bell", changed);
    }
    const auto original = made ? maket::writeBachRollText (roll) : juce::String();
    int dynamics = 0;
    for (const auto& info : roll.slotInfo)
        if (info.type == "dynamics") dynamics = info.number;
    auto markOf = [&dynamics] (const Roll& r, int voice, int chord, int note)
    {
        return dynamics > 0 ? maket::slots::contentText (r.voices[(size_t) voice].chords[(size_t) chord].notes[(size_t) note], dynamics, "dynamics").trim() : juce::String ("no dynamics slot");
    };

    // --- A Mikrolab script on the selection, as it is ---
    {
        auto t = tryOn (roll, allOf (roll, 1), juce::String::fromUTF8 (mikrolabMirror));
        const bool ok = made && t->run.ok && t->product.what == script::Product::inPlace && t->product.outcome.changed == 4
                        && lineOf (t->product.roll, 1) == "0.0 6300.0 1500.0 90 | 0.0 5900.0 1500.0 90 | 0.0 5600.0 1500.0 90 | 2250.0 5100.0 750.0 90"
                        && lineOf (t->product.roll, 0) == lineOf (roll, 0) && t->product.notes.size() == 4 && maket::writeBachRollText (roll) == original;
        rowOf (ok, "Mikrolab's example \"Transform the current score\" runs letter for letter as it stands there, on the selected notes: every pitch mirrored around 6150 and the times "
                   "stretched by 1.5 (the chord C5 E5 G5 becomes 6300, 5900, 5600 and lasts 1500 ms; the C6 at 1500 ms comes at 2250 ms as 5100). The script works on a copy of the roll "
                   "that is its own: the roll itself is untouched until the page takes the result",
               t->run.error + " / " + lineOf (t->product.roll, 1) + " / " + t->product.outcome.inWords());
    }

    // --- A Mikrolab script that makes new material, as it is ---
    {
        auto t = tryOn (roll, {}, juce::String::fromUTF8 (mikrolabMarkov));
        auto again = tryOn (roll, {}, juce::String::fromUTF8 (mikrolabMarkov), false, 77);       // (it sets its own seed: the command's seed changes nothing)
        const auto& made28 = t->product.roll;
        bool ok = made && t->run.ok && t->product.what == script::Product::newSnippet && t->product.isNewMaterial && made28.voices.size() == 1 && made28.numNotes() == 28
                  && made28.voices[0].name == "Markov" && made28.voices[0].chords.size() == 28 && near (made28.voices[0].chords[0].onset, 0.0)
                  && near (made28.voices[0].chords[0].notes[0].duration, 400.0) && near (made28.voices[0].chords[27].notes[0].duration, 90.0)
                  && made28.voices[0].engine == maket::slots::engineId (maket::slots::VoiceEngine::synth)
                  && maket::writeBachRollText (made28) == maket::writeBachRollText (again->product.roll);
        int loudest = 0, softest = 127;
        double low = 1.0e9, high = 0.0;
        if (ok)
            for (const auto& chord : made28.voices[0].chords)
            {
                loudest = juce::jmax (loudest, chord.notes[0].velocity);
                softest = juce::jmin (softest, chord.notes[0].velocity);
                low = juce::jmin (low, chord.notes[0].cents);
                high = juce::jmax (high, chord.notes[0].cents);
            }
        // p to ff at the peak and down to pp; the pitches stay in the quarter-tone scale from C5 to C6; the marking stands in the dynamics slot.
        ok = ok && loudest == 93 && softest == 39 && made28.voices[0].chords[0].notes[0].velocity == 49 && low >= 6000.0 && high <= 7200.0
             && dynamics > 0 && markOf (made28, 0, 0, 0) == "p <" && markOf (made28, 0, 27, 0) == "pp";
        // (Joost, 18 Dec: the marks stand on the first note, on the note of the peak and on the last one; none between.)
        int marked = 0, peaks = 0;
        if (ok)
            for (int c = 0; c < 28; ++c)
            {
                const auto mark = markOf (made28, 0, c, 0);
                if (mark.isNotEmpty()) ++marked;
                if (mark == "ff >") ++peaks;
            }
        ok = ok && marked == 3 && peaks == 1;
        // The roll's own table of slots, standard pitch and all come with it: it is a snippet of the same project.
        ok = ok && made28.slotInfo.size() == roll.slotInfo.size() && made28.markers.empty();
        rowOf (ok, "Mikrolab's example \"Markov melody\" runs letter for letter too, with the library it needs (`markov` and `accel`, which Maket brings as the library \"Rhythm and series "
                   "tools\"). It selects nothing and returns a voice: that is new material, and becomes a new snippet of one voice \"Markov\" with 28 notes that speed up from 400 to 90 ms, "
                   "in the quarter tones between C5 and C6, with the hairpin p to ff to pp in the velocities (49, up to 93, down to 39) and as three marks in the dynamics slot: p with a crescendo on the "
                   "first note, ff with a diminuendo on the note of the peak, pp on the last, and none on the notes between (Joost, 18 Dec 2026)",
               t->run.error + " / notes " + juce::String (made28.numNotes()) + " loudest " + juce::String (loudest) + " softest " + juce::String (softest) + " first "
                   + (made28.numNotes() > 0 ? juce::String (made28.voices[0].chords[0].notes[0].velocity) + " mark '" + markOf (made28, 0, 0, 0) + "' last '" + markOf (made28, 0, made28.voices[0].chords.size() > 27 ? 27 : 0, 0) + "'" : juce::String())
                   + " dyn slot " + juce::String (dynamics) + " / " + t->product.outcome.inWords());
    }

    // --- New material: voices, clefs, instruments ---
    {
        bool ok = made;
        juce::String found;
        // Two voices; the first names a sound of the synth, the second a clef; nothing selected.
        auto two = tryOn (roll, {}, juce::String::fromUTF8 (tryTwoVoices));
        const auto& r2 = two->product.roll;
        ok = ok && two->run.ok && two->product.what == script::Product::newSnippet && two->product.isNewMaterial && r2.voices.size() == 2 && r2.voices[0].name == "line" && r2.voices[1].name == "bass"
             && r2.voices[0].chords.size() == 12 && r2.voices[1].chords.size() == 2 && r2.voices[1].clef == "F" && r2.voices[0].clef == "G"
             && maket::slots::contentText (r2.voices[0].chords[0].notes[0], 1, "text") == "saw" && maket::slots::contentText (r2.voices[0].chords[1].notes[0], 1, "text").isEmpty()
             && r2.voices[0].engine == maket::slots::engineId (maket::slots::VoiceEngine::synth) && near (r2.voices[0].chords[11].onset, 2750.0)
             && near (r2.voices[0].chords[11].notes[0].cents, 7100.0) && r2.voices[1].chords[0].notes[0].velocity == 70 && two->product.outcome.made == 14
             && r2.voices[0].chords[0].notes[0].velocity < r2.voices[0].chords[11].notes[0].velocity;
        found << two->run.error << " | " << two->product.outcome.inWords() << " | voices " << (int) r2.voices.size();
        // An instrument of the project, by its name; and one that is neither that nor a sound of the synth.
        auto flute = tryOn (roll, {}, "return [chordSeq({ mc: [7200], dur: 500, instrument: \"flute\" }), chordSeq({ mc: [4800], dur: 500, instrument: \"tuba\" })];");
        const auto& r3 = flute->product.roll;
        ok = ok && flute->run.ok && r3.voices.size() == 2 && r3.voices[0].instrument == "Flute" && r3.voices[0].engine == maket::slots::engineId (maket::slots::VoiceEngine::conTimbre)
             && r3.voices[0].name == "voice 1" && r3.voices[1].engine == maket::slots::engineId (maket::slots::VoiceEngine::synth) && r3.voices[1].clef == "F"
             && flute->product.outcome.inWords().contains ("\"tuba\" is no instrument of this project and no sound of the synth");
        found << " | " << flute->run.error << " | " << flute->product.outcome.inWords();
        // Midicents alone, as in Mikrolab: a number is one note, a list a row of chords of one second each.
        auto one = tryOn (roll, {}, "return 6000;");
        auto row = tryOn (roll, {}, "return [6000, [6400, 6700], 7200];");
        ok = ok && one->run.ok && one->product.what == script::Product::newSnippet && one->product.roll.numNotes() == 1 && lineOf (one->product.roll, 0) == "0.0 6000.0 1000.0 100"
             && row->run.ok && lineOf (row->product.roll, 0) == "0.0 6000.0 1000.0 100 | 1000.0 6400.0 1000.0 100 | 1000.0 6700.0 1000.0 100 | 2000.0 7200.0 1000.0 100";
        found << " | " << one->run.error << " | " << row->run.error;
        // Plain notes with nothing selected: a voice like the one they name (the second of the open snippet here).
        auto plainNotes = tryOn (roll, {}, "return [{ onset: 0, mc: 6000, dur: 500, vel: 100, voice: 1 }, { onset: 500, mc: 6100, dur: 500, vel: 100, voice: 1 }];");
        ok = ok && plainNotes->run.ok && plainNotes->product.what == script::Product::newSnippet && plainNotes->product.roll.voices.size() == 1 && plainNotes->product.roll.voices[0].name == "chords"
             && plainNotes->product.roll.numNotes() == 2;
        found << " | " << plainNotes->run.error << " | " << plainNotes->product.outcome.inWords();
        // Nothing selected and nothing returned, or an empty list: no snippet.
        auto none = tryOn (roll, {}, "post('nothing');");
        auto empty = tryOn (roll, {}, "return [];");
        ok = ok && none->run.ok && none->product.what == script::Product::nothing && empty->run.ok && empty->product.what == script::Product::nothing;
        rowOf (ok, "New material becomes a new snippet. A script may return a voice (what `chordSeq` gives), a list of voices, or midicents alone (a number is one note, a list a row of "
                   "chords of a second each), as in Mikrolab. A voice takes its name and clef from the script (without a clef, the one that fits its notes); its `instrument` is an "
                   "instrument of the project (by its name, capitals aside), or a sound of the synth, which is then named on its first note; anything else plays on the synth and is "
                   "told. Plain notes with nothing selected get a voice like the one they name. With nothing selected and nothing returned, no snippet is made", found);
    }

    // --- New material and the selection ---
    {
        bool ok = made;
        const juce::String source = "return chordSeq({ mc: [6000, 6400], onset: [0, 500], dur: 400, vel: 90, name: \"chords\" });";
        // With notes selected and "As a new snippet" not ticked: it stands in the place of the selection, in the voice of its name.
        auto inPlace = tryOn (roll, allOf (roll, 0), source);
        ok = ok && inPlace->run.ok && inPlace->product.what == script::Product::inPlace && inPlace->product.roll.voices[0].chords.empty()
             && lineOf (inPlace->product.roll, 1) == "0.0 6000.0 1000.0 90 | 0.0 6400.0 1000.0 90 | 0.0 6700.0 1000.0 90 | 0.0 6000.0 400.0 90 | 500.0 6400.0 400.0 90 | 1500.0 7200.0 500.0 90"
             && inPlace->product.outcome.made == 2 && inPlace->product.outcome.gone == 2 && inPlace->product.notes.size() == 2;
        const juce::String foundInPlace = inPlace->run.error + " / " + lineOf (inPlace->product.roll, 1) + " / " + inPlace->product.outcome.inWords();
        // A voice without a name: in the voice of the selection.
        auto unnamed = tryOn (roll, allOf (roll, 0), "return melody([6000, 6100], 300);");
        ok = ok && unnamed->run.ok && unnamed->product.what == script::Product::inPlace && lineOf (unnamed->product.roll, 0) == "0.0 6000.0 300.0 100 | 300.0 6100.0 300.0 100";
        // With "As a new snippet" ticked: the voices alone, as a snippet of their own; the open one is not in it.
        auto asNew = tryOn (roll, allOf (roll, 0), source, true);
        ok = ok && asNew->run.ok && asNew->product.what == script::Product::newSnippet && asNew->product.isNewMaterial && asNew->product.roll.voices.size() == 1
             && asNew->product.roll.numNotes() == 2 && asNew->product.roll.voices[0].name == "chords";
        // Changed notes with "As a new snippet" ticked: a copy of the open snippet with the change, as in 9f.1.
        auto copy = tryOn (roll, allOf (roll, 0), "return mapNotes(n => { n.mc += 100; });", true);
        ok = ok && copy->run.ok && copy->product.what == script::Product::newSnippet && ! copy->product.isNewMaterial && copy->product.roll.voices.size() == 3
             && lineOf (copy->product.roll, 0) == "0.0 7000.0 1100.0 100 | 2000.0 7000.0 1100.0 100";
        rowOf (ok, "With notes selected and \"As a new snippet\" not ticked, a returned voice stands in the place of the selection: in the voice of the roll that has its name, or else in "
                   "the voice of the selection. With \"As a new snippet\" ticked, returned voices become a snippet of their own; notes that were only changed become a copy of the open "
                   "snippet with the change, as before", foundInPlace + " / " + unnamed->run.error + " / " + lineOf (unnamed->product.roll, 0) + " / " + asNew->run.error + " / " + copy->run.error);
    }

    // --- `dyn` to the dynamics slot ---
    {
        bool ok = made && dynamics > 0;
        auto marked = tryOn (roll, allOf (roll, 0), "return mapNotes(n => { n.dyn = \"ff\"; });");
        ok = ok && marked->run.ok && marked->product.what == script::Product::inPlace && markOf (marked->product.roll, 0, 0, 0) == "ff" && markOf (marked->product.roll, 0, 1, 0) == "ff"
             && marked->product.roll.voices[0].chords[0].notes[0].velocity == 100 && marked->product.outcome.changed == 2;
        auto swell = tryOn (roll, allOf (roll, 0), "return hairpin(notes(), \"pp\", \"ff\");");
        const auto first = markOf (swell->product.roll, 0, 0, 0), second = markOf (swell->product.roll, 0, 1, 0);
        ok = ok && swell->run.ok && first == "pp <" && second == "ff" && swell->product.roll.voices[0].chords[0].notes[0].velocity == 38
             && swell->product.roll.voices[0].chords[1].notes[0].velocity > 38;
        // Over more notes, and over two voices at once: the first and the last note of each voice bear a mark, the notes
        // between none; a mark that stood between is taken away, since it would end the hairpin there.
        Roll longer = roll;
        maket::edit::insertChord (longer, 0, 1200.0, 7000.0, 300.0, 100);
        maket::edit::insertChord (longer, 0, 1600.0, 7100.0, 300.0, 100);
        {
            auto between = tryOn (longer, allOf (longer, 0), "return mapNotes(n => { if (n.onset === 1200) n.dyn = \"mf\"; });");
            longer = between->product.roll;
        }
        auto both = allOf (longer, 0);
        for (const auto& ref : allOf (longer, 2)) both.insert (ref);
        auto over = tryOn (longer, both, "return hairpin(notes(), \"p\", \"f\");");
        const auto& o = over->product.roll;
        ok = ok && markOf (longer, 0, 1, 0) == "mf" && over->run.ok && o.voices[0].chords.size() == 4
             && markOf (o, 0, 0, 0) == "p <" && markOf (o, 0, 1, 0).isEmpty() && markOf (o, 0, 2, 0).isEmpty() && markOf (o, 0, 3, 0) == "f"
             && markOf (o, 2, 0, 0) == "p <" && markOf (o, 2, 1, 0).startsWith ("m")
             && o.voices[0].chords[1].notes[0].velocity > o.voices[0].chords[0].notes[0].velocity && o.voices[0].chords[3].notes[0].velocity > o.voices[0].chords[2].notes[0].velocity;
        // A dyn that ends on a hairpin, written by hand, is kept as it is.
        auto open = tryOn (roll, allOf (roll, 0), "return mapNotes((n, i) => { n.dyn = i === 0 ? \"mp>\" : \"pp\"; });");
        ok = ok && open->run.ok && markOf (open->product.roll, 0, 0, 0) == "mp >" && markOf (open->product.roll, 0, 1, 0) == "pp";
        // A marking that is no dynamic is told, with the line.
        auto wrong = tryOn (roll, allOf (roll, 0), "const all = notes();\nreturn hairpin(all, \"loud\", \"ff\");");
        ok = ok && ! wrong->run.ok && wrong->run.errorLine == 2 && wrong->run.error.contains ("unknown dynamic \"loud\"");
        // The same text read back is the same (so that a second run changes nothing).
        auto twice = tryOn (marked->product.roll, allOf (marked->product.roll, 0), "return mapNotes(n => { n.dyn = \"ff\"; });");
        ok = ok && twice->run.ok && twice->product.what == script::Product::nothing;
        rowOf (ok, "A `dyn` of a note becomes the marking of the roll's dynamics slot: `n.dyn = \"ff\"` writes ff and leaves the velocity alone; `hairpin(notes(), \"pp\", \"ff\")` writes "
                   "the crescendo over the selected notes: in the velocities note by note, and as marks on the first note (pp with the hairpin) and on the last (ff) of each voice, "
                   "with none on the notes between (Joost, 18 Dec 2026; a mark that stood between is taken away). A `dyn` that ends on a hairpin (\"mp>\") keeps it. A word that is "
                   "no dynamic stops the script with its line. A marking that stands there already changes nothing",
               marked->run.error + " / '" + markOf (marked->product.roll, 0, 0, 0) + "' / " + swell->run.error + " '" + first + "' '" + second + "' / " + wrong->run.error + " line " + juce::String (wrong->run.errorLine)
                   + " / " + juce::String ((int) twice->product.what) + " " + twice->product.outcome.inWords()
                   + " / over: " + over->run.error + " '" + markOf (o, 0, 0, 0) + "' '" + markOf (o, 0, 1, 0) + "' '" + markOf (o, 0, 2, 0) + "' '" + markOf (o, 0, 3, 0) + "' v2 '" + markOf (o, 2, 0, 0) + "' '" + markOf (o, 2, 1, 0)
                   + "' / open: " + open->run.error + " '" + markOf (open->product.roll, 0, 0, 0) + "'");
    }

    // --- edition() ---
    {
        bool ok = made;
        juce::String found;
        // One command: the same as the command itself.
        auto up = tryOn (roll, allOf (roll, 0), "edition(\"Transpose\", { by: 200 });");
        Roll direct = roll;
        auto chosen = allOf (direct, 0);
        edition::applyToNotes (direct, chosen, command ("notes.transpose"), { { "by", 200.0 } }, {});
        ok = ok && up->run.ok && up->product.what == script::Product::inPlace && maket::writeBachRollText (up->product.roll) == maket::writeBachRollText (direct)
             && up->run.posted.size() == 1 && up->run.posted[0] == "Transpose (by 200 cents): 2 notes changed." && up->product.outcome.inWords() == "changed by Transpose; 2 notes stand there now";
        found << up->run.error << " | " << up->run.posted.joinIntoString (" ; ") << " | " << up->product.outcome.inWords();
        // Several, one after the other, and the script's own change after them (the script left for the test).
        auto chain = tryOn (roll, allOf (roll, 0), juce::String::fromUTF8 (tryUpAndCut));
        ok = ok && chain->run.ok && chain->product.what == script::Product::inPlace
             && lineOf (chain->product.roll, 0) == "0.0 6950.0 825.0 100 | 825.0 6950.0 275.0 40 | 2000.0 6950.0 825.0 100 | 2825.0 6950.0 275.0 40"
             && chain->run.posted.size() == 3 && chain->run.posted[2] == "4 pieces" && chain->product.notes.size() == 4
             && chain->product.outcome.inWords() == "changed by Transpose, Cut the Notes; 4 notes stand there now (after that, by the script itself: 2 changed)";
        found << " | " << chain->run.error << " | " << lineOf (chain->product.roll, 0) << " | " << chain->product.outcome.inWords();
        // By its id, with a setting by its id and a choice by its number; a setting that is not named is at its standard.
        auto byId = tryOn (roll, allOf (roll, 0), "return edition(\"notes.slice\", { how: 4, proportions: \"1:1\" });");
        auto standard = tryOn (roll, allOf (roll, 0), "return edition(\"Transpose\", {});");
        ok = ok && byId->run.ok && lineOf (byId->product.roll, 0) == "0.0 6900.0 550.0 100 | 550.0 6900.0 550.0 100 | 2000.0 6900.0 550.0 100 | 2550.0 6900.0 550.0 100"
             && standard->run.ok && standard->run.posted.size() == 1;
        found << " | " << byId->run.error << " | " << standard->run.error << " " << standard->run.posted.joinIntoString (";");
        // The notes handed over: the command works on those (here: on the first of the two only).
        // Notes handed over: the command works on those, and gives those back; the others the script holds stay as they are.
        auto some = tryOn (roll, allOf (roll, 1), "const high = notes().filter(n => n.mc > 6500);\nconst cut = edition(\"Cut the Notes\", { how: \"in the proportions typed below\", proportions: \"1:1\" }, high);\n"
                                                  "post(cut.length, notes().length);");
        ok = ok && some->run.ok && some->run.posted.size() == 2 && some->run.posted[1] == "4 6" && some->product.what == script::Product::inPlace && some->product.notes.size() == 6
             && lineOf (some->product.roll, 1) == "0.0 6000.0 1000.0 90 | 0.0 6400.0 1000.0 90 | 0.0 6700.0 500.0 90 | 500.0 6700.0 500.0 90 | 1500.0 7200.0 250.0 90 | 1750.0 7200.0 250.0 90";
        found << " | " << some->run.error << " | " << some->run.posted.joinIntoString (";") << " | " << lineOf (some->product.roll, 1);
        // Handed over changed: the change is taken, then the command works on them.
        auto changedFirst = tryOn (roll, allOf (roll, 0), "const first = notes().slice(0, 1);\nfirst[0].vel = 30;\nreturn edition(\"Transpose\", { by: -100 }, first).concat(notes().slice(1));");
        ok = ok && changedFirst->run.ok && lineOf (changedFirst->product.roll, 0) == "0.0 6800.0 1100.0 30 | 2000.0 6900.0 1100.0 100" && changedFirst->product.notes.size() == 2;
        found << " | " << changedFirst->run.error << " | " << lineOf (changedFirst->product.roll, 0);
        // A command on a curve: the slot is named; heights are written as the slot window shows them.
        auto curve = tryOn (roll, allOf (roll, 2), "edition(\"Reverse the Values\", { slot: 2 });");
        Roll reversed = roll;
        auto curveNotes = allOf (reversed, 2);
        edition::apply (reversed, curveNotes, 2, command ("curve.reverseValues"), {}, {});
        ok = ok && curve->run.ok && same (maket::curves::pointsOf (noteOf (curve->product.roll, curved), 2), maket::curves::pointsOf (noteOf (reversed, curved), 2))
             && ! same (maket::curves::pointsOf (noteOf (curve->product.roll, curved), 2), testCurve());
        const auto unit = maket::slots::unitOf (roll, 2, script::Reading().plan, 2);
        const double lowShown = unit.low + 0.25 * (unit.high - unit.low), highShown = unit.low + 0.75 * (unit.high - unit.low);
        auto scaled = tryOn (roll, allOf (roll, 2), "edition(\"Scale the Values\", { slot: 2, Lowest: " + juce::String (lowShown, 6) + ", Highest: " + juce::String (highShown, 6) + " });");
        Roll scaledDirect = roll;
        auto scaledNotes = allOf (scaledDirect, 2);
        edition::apply (scaledDirect, scaledNotes, 2, command ("curve.scale"), { { "from", 0.0 }, { "low", 0.25 }, { "high", 0.75 } }, {});
        ok = ok && scaled->run.ok && same (maket::curves::pointsOf (noteOf (scaled->product.roll, curved), 2), maket::curves::pointsOf (noteOf (scaledDirect, curved), 2), 1.0e-4);
        found << " | " << curve->run.error << " | " << scaled->run.error;
        rowOf (ok, "`edition(name, settings)` runs an Edition command from inside a script, on the notes the script holds, and gives them back: one command gives exactly what the command "
                   "gives from the panel, and says so in the console (\"Transpose (by 200 cents): 2 notes changed.\"). Several run one after the other, and the script may change the "
                   "notes itself afterwards (a quarter tone up, cut 3:1, every second piece softer). A command is named as in the panel or by its id, a setting by its label or its id, "
                   "a choice by its words or its number; what is not named is at its standard. Handed a list of notes as third argument, the command works on those alone (changed first, "
                   "if the script changed them) and gives those back, and the other notes the script holds stay as they are. A command on a curve "
                   "names its slot, and heights are written as the slot window shows them", found);
    }

    // --- edition(): what is wrong is told ---
    {
        auto errorOf = [&] (const juce::String& source, int* lineOut = nullptr)
        {
            auto t = tryOn (roll, allOf (roll, 0), source);
            if (lineOut != nullptr) *lineOut = t->run.errorLine;
            return t->run.ok ? juce::String ("ran") : t->run.error;
        };
        int lineInside = 0, lineKeeps = 0;
        const auto noCommand = errorOf ("edition(\"No such command\", {});");
        const auto noSetting = errorOf ("const x = 1;\nreturn [1, 2].map(k => {\n  return edition(\"Transpose\", { nonsense: 3 });\n});", &lineInside);
        const auto noSlot = errorOf ("edition(\"Reverse the Values\", {});");
        const auto itself = errorOf ("edition(\"Run a Script\", {});");
        const auto keeps = errorOf ("\n\nedition(\"Keep as Curve B\", { slot: 2 });", &lineKeeps);
        const auto noWords = errorOf ("edition(\"Cut the Notes\", { how: \"in thirds\" });");
        // After an error nothing of what the commands before it did is taken.
        auto half = tryOn (roll, allOf (roll, 0), "edition(\"Transpose\", { by: 200 });\nedition(\"No such command\", {});");
        const bool ok = made && noCommand.contains ("there is no Edition command \"No such command\"") && noSetting.contains ("\"Transpose\" has no setting \"nonsense\". It has: By") && lineInside == 3
                        && noSlot.contains ("works on a slot: name it, as { slot: 2 }") && itself.contains ("a script cannot run a script") && keeps.contains ("is not for a script") && lineKeeps == 3
                        && noWords != "ran" && ! half->run.ok && half->run.errorLine == 2 && half->product.what == script::Product::nothing;
        rowOf (ok, "What is wrong with a call is told in words, with the line of the script it stands on (inside a function of the script too): a command that does not exist, a setting "
                   "the command does not have (with the ones it has), a curve command without its slot, a choice that is none of the command's. A script cannot run \"Run a Script\", "
                   "nor \"Keep as Curve B\", which keeps something for the panel. A script that stops on an error changes nothing, whatever its commands did before",
               noCommand + " | " + noSetting + " line " + juce::String (lineInside) + " | " + noSlot + " | " + itself + " | " + keeps + " line " + juce::String (lineKeeps) + " | " + noWords
                   + " | " + half->run.error);
    }

    // --- preset() ---
    {
        const auto file = work.getChildFile ("presets of the test, 9f.2.json");
        file.deleteFile();
        edition::Presets presets (file);
        edition::Preset fourth;
        fourth.name = "Up a fourth";
        fourth.values = { { "by", 500.0 } };
        edition::Preset cut;
        cut.name = "Three to one";
        cut.values = { { "how", 4.0 } };
        cut.texts = { { "proportions", "3:1" } };
        edition::Preset twin = fourth;
        twin.name = "Mine";
        edition::Preset twinCut = cut;
        twinCut.name = "Mine";
        bool ok = made && presets.keep (command ("notes.transpose"), fourth).wasOk() && presets.keep (command ("notes.slice"), cut).wasOk()
                  && presets.keep (command ("notes.transpose"), twin).wasOk() && presets.keep (command ("notes.slice"), twinCut).wasOk();
        auto byName = tryOn (roll, allOf (roll, 0), "preset(\"Up a fourth\");\nreturn preset(\"three to one\");", false, 1, {}, &presets);
        ok = ok && byName->run.ok && lineOf (byName->product.roll, 0) == "0.0 7400.0 825.0 100 | 825.0 7400.0 275.0 100 | 2000.0 7400.0 825.0 100 | 2825.0 7400.0 275.0 100";
        auto withCommand = tryOn (roll, allOf (roll, 0), "return preset(\"Transpose\", \"Mine\");", false, 1, {}, &presets);
        ok = ok && withCommand->run.ok && lineOf (withCommand->product.roll, 0) == "0.0 7400.0 1100.0 100 | 2000.0 7400.0 1100.0 100";
        auto two = tryOn (roll, allOf (roll, 0), "return preset(\"Mine\");", false, 1, {}, &presets);
        auto unknown = tryOn (roll, allOf (roll, 0), "\nreturn preset(\"Never saved\");", false, 1, {}, &presets);
        ok = ok && ! two->run.ok && two->run.error.contains ("several commands have a preset \"Mine\" (Cut the Notes, Transpose)") && two->run.error.contains ("preset(\"Cut the Notes\", \"Mine\")")
             && ! unknown->run.ok && unknown->run.errorLine == 2 && unknown->run.error.contains ("there is no preset \"Never saved\"");
        file.deleteFile();
        rowOf (ok, "`preset(name)` runs a saved preset from inside a script, with the command and the settings it was saved with (capitals aside): \"Up a fourth\" and then \"Three to "
                   "one\" give the notes a fourth higher, cut 3:1. When several commands have a preset of that name the script is told to name the command too, as "
                   "`preset(\"Transpose\", \"Mine\")`; a preset that does not exist is told with its line",
               byName->run.error + " | " + lineOf (byName->product.roll, 0) + " | " + withCommand->run.error + " | " + two->run.error + " | " + unknown->run.error);
    }

    // --- setting() ---
    {
        const juce::String source = juce::String::fromUTF8 (trySetting);
        const auto asked = script::settingsIn (source);
        bool ok = made && asked.size() == 2 && asked[0].name == "cents" && asked[0].isNumber && asked[0].standard == "50" && asked[1].name == "dynamic" && ! asked[1].isNumber && asked[1].standard == "mf";
        const auto many = script::settingsIn ("setting('a', 1); setting(\"b\", -2.5); setting('a', 3); setting(\"c\", ''); setting('d', 4); setting('e', 5); setting('f', 6); setting('g', 7);\n"
                                              "// setting(name, standard) with a name that is not written out is not found: setting(which, 3)");
        ok = ok && many.size() == 6 && many[1].standard == "-2.5" && many[2].name == "c" && ! many[2].isNumber && many[2].standard.isEmpty() && many[5].name == "f"
             && script::settingsIn ("return notes();").empty();
        // Without anything typed: the script's own values. With something typed: those. A decimal comma is read; what is no number is the standard.
        auto plainRun = tryOn (roll, allOf (roll, 0), source);
        auto typed = tryOn (roll, allOf (roll, 0), source, false, 1, { { "cents", "-25" }, { "dynamic", "pp" } });
        auto comma = tryOn (roll, allOf (roll, 0), source, false, 1, { { "cents", "12,5" } });
        auto words = tryOn (roll, allOf (roll, 0), source, false, 1, { { "cents", "a lot" } });
        ok = ok && plainRun->run.ok && lineOf (plainRun->product.roll, 0) == "0.0 6950.0 1100.0 100 | 2000.0 6950.0 1100.0 100" && markOf (plainRun->product.roll, 0, 0, 0) == "mf"
             && typed->run.ok && lineOf (typed->product.roll, 0) == "0.0 6875.0 1100.0 100 | 2000.0 6875.0 1100.0 100" && markOf (typed->product.roll, 0, 0, 0) == "pp"
             && comma->run.ok && lineOf (comma->product.roll, 0) == "0.0 6912.5 1100.0 100 | 2000.0 6912.5 1100.0 100"
             && words->run.ok && lineOf (words->product.roll, 0) == "0.0 6950.0 1100.0 100 | 2000.0 6950.0 1100.0 100";
        rowOf (ok, "`setting(\"cents\", 50)` in a script is a value the Edition panel shows a field for: the panel finds the settings in the script's text, in their order, each name "
                   "once, six at most, a number or words by what the script names as standard. Run with nothing typed, the script gets its own standard; with something typed, that "
                   "(a decimal comma is read; what is no number where a number is wanted leaves the standard)",
               juce::String ((int) asked.size()) + " " + juce::String ((int) many.size()) + " | " + plainRun->run.error + " " + lineOf (plainRun->product.roll, 0) + " '" + markOf (plainRun->product.roll, 0, 0, 0)
                   + "' | " + typed->run.error + " " + lineOf (typed->product.roll, 0) + " | " + lineOf (comma->product.roll, 0) + " | " + lineOf (words->product.roll, 0));
    }

    // --- A preset of "Run a Script" keeps the script's settings ---
    {
        const auto file = work.getChildFile ("presets of the test, 9f.2 b.json");
        const auto memoryFile = work.getChildFile ("edition of the test, 9f.2.json");
        file.deleteFile();
        memoryFile.deleteFile();
        const auto& run = command (edition::scriptCommand);
        edition::Presets presets (file);
        edition::Preset quarter;
        quarter.name = "A quarter tone down, soft";
        quarter.values = { { "seed", 4.0 } };
        quarter.texts = { { "script", "Transpose by setting" }, { "@cents", " -50 " }, { "@dynamic", "pp" }, { "stray", "x" } };
        bool ok = presets.keep (run, quarter).wasOk() && presets.save().wasOk();
        edition::Presets again (file);
        ok = ok && again.load().wasOk() && again.find (run, "a quarter tone down, soft") != nullptr;
        if (ok)
        {
            const auto& kept = *again.find (run, "A quarter tone down, soft");
            ok = kept.texts.count ("@cents") == 1 && kept.texts.at ("@cents") == "-50" && kept.texts.at ("@dynamic") == "pp" && kept.texts.count ("stray") == 0 && kept.texts.at ("script") == "Transpose by setting";
            // The same key on another command is not kept.
            edition::Preset other;
            other.name = "x";
            other.texts = { { "@cents", "1" } };
            ok = ok && again.keep (command ("notes.transpose"), other).wasOk() && again.find (command ("notes.transpose"), "x")->texts.count ("@cents") == 0;
            edition::Memory memory (memoryFile);
            memory.load();
            memory.setText (run, "@Another script@cents", "7");
            edition::takeOver (memory, run, kept);
            ok = ok && memory.textsOf (run).at ("script") == "Transpose by setting" && memory.extraOf (run, "@Transpose by setting@cents") == "-50"
                 && memory.extraOf (run, "@Transpose by setting@dynamic") == "pp" && memory.extraOf (run, "@Another script@cents") == "7" && memory.extraOf (run, "@cents").isEmpty()
                 && near (memory.valuesOf (run).at ("seed"), 4.0) && memory.save().wasOk();
            // The memory file keeps them over a restart.
            edition::Memory later (memoryFile);
            ok = ok && later.load().wasOk() && later.extraOf (run, "@Transpose by setting@cents") == "-50" && later.extraOf (run, "@Another script@cents") == "7";
        }
        file.deleteFile();
        memoryFile.deleteFile();
        rowOf (ok, "What is typed for a script's settings is kept with the script's name, so that every script has its own, over a restart too; and a preset of \"Run a Script\" keeps "
                   "them with the script and the seed: taken over, the preset fills them in for its script and leaves those of other scripts alone");
    }

    // --- Libraries ---
    {
        const auto scripts = work.getChildFile ("Scripts of the test, 9f.2");
        scripts.deleteRecursively();
        const script::Shelf shelf (scripts);
        bool ok = shelf.savedLibraries().isEmpty() && script::Shelf::builtInLibraries().size() == 1 && shelf.libraries().size() == 1 && shelf.libraries()[0].first == "Rhythm and series tools"
                  && shelf.librarySourceOf ("Rhythm and series tools").contains ("function markov(") && shelf.librarySourceOf ("None of that name").isEmpty();
        // What Maket brings: Mikrolab's example library.
        const auto builtIn = shelf.libraries();
        auto brought = tryOn (roll, {}, "post(fibRhythm(5), accel(4, 1000, 400), walk(6000, 5, 2).length);", false, 1, {}, nullptr, &builtIn);
        ok = ok && brought->run.ok && brought->run.posted.size() == 1 && brought->run.posted[0] == "[250,250,375,500,125] [1000,800,600,400] 5";
        // An own library: a file in Scripts/Libraries; its functions are there, its helpers too, and Maket's functions inside it.
        ok = ok && shelf.writeLibrary (" 9f2 own functions.js ", juce::String::fromUTF8 (tryLibrary)).wasOk() && shelf.writeLibrary (" ", "x").failed()
             && scripts.getChildFile ("Libraries").getChildFile ("9f2 own functions.js").existsAsFile() && shelf.savedLibraries() == juce::StringArray { "9f2 own functions" }
             && shelf.libraries().size() == 2 && shelf.saved().isEmpty();
        const auto own = shelf.libraries();
        auto used = tryOn (roll, allOf (roll, 0), juce::String::fromUTF8 (tryLibraryUse), false, 1, {}, nullptr, &own);
        ok = ok && used->run.ok && used->product.what == script::Product::inPlace && used->product.roll.voices[0].chords.size() == 8
             && lineOf (used->product.roll, 0).startsWith ("0.0 6900.0 1100.0 100 | 200.0 7550.0 1100.0 60 | 400.0 7550.0 1100.0 36 | 600.0 7550.0 1100.0 22 | 2000.0 6900.0 1100.0 100");
        const juce::String foundUsed = used->run.error + " / " + lineOf (used->product.roll, 0);
        ok = ok && script::functionsIn (juce::String::fromUTF8 (tryLibrary)) == juce::StringArray { "lowFifth", "echo" }
             && script::functionsIn ("const twice = x => 2 * x;\n  function inner() {}\nlet count = 0;\nfunction* gen() {}\n// function no() {}\n") == juce::StringArray { "twice", "count", "gen" };
        const auto helps = script::helpIn (juce::String::fromUTF8 (tryLibrary));
        ok = ok && helps.size() == 2 && helps[0].first == "lowFifth(mc)" && helps[0].second == "A fifth above, a quarter tone flat." && helps[1].first == "echo(note, times = 2, gap = 250)"
             && helps[1].second.startsWith ("times copies of a note");
        // help() names them with Maket's own.
        auto helped = tryOn (roll, {}, "help();", false, 1, {}, nullptr, &own);
        const auto all = helped->run.posted.joinIntoString ("\n");
        ok = ok && helped->run.ok && all.contains ("chordSeq({mc, onset | delta, dur, vel, dyn, name, clef, instrument})") && all.contains ("edition(name, {settings}, notes)")
             && all.contains ("echo(note, times = 2, gap = 250)    times copies of a note") && all.contains ("(library \"9f2 own functions\")") && all.contains ("fibRhythm(n, unit = 125, k = 5)");
        // A saved library of the name of the one Maket brings takes its place.
        ok = ok && shelf.writeLibrary ("Rhythm and series tools", "function fibRhythm() { return 'mine'; }\n").wasOk() && shelf.libraries().size() == 2;
        const auto replaced = shelf.libraries();
        auto mine = tryOn (roll, {}, "post(fibRhythm(5), typeof markov);", false, 1, {}, nullptr, &replaced);
        ok = ok && mine->run.ok && mine->run.posted.size() == 1 && mine->run.posted[0] == "mine undefined";
        // A library with a mistake: no script runs, and the library and its line are told.
        ok = ok && shelf.writeLibrary ("Broken", "function fine() {\n  return 1;\n}\nfunction b( {\n").wasOk();
        const auto broken = shelf.libraries();
        auto stopped = tryOn (roll, allOf (roll, 0), "return mapNotes(n => { n.mc += 100; });", false, 1, {}, nullptr, &broken);
        ok = ok && ! stopped->run.ok && stopped->run.brokenLibrary == "Broken" && stopped->run.libraryLine >= 4 && stopped->run.errorLine == 0
             && stopped->run.error.startsWith ("The library \"Broken\" could not be read (line ") && stopped->run.error.endsWith ("The script was not run.");
        const std::vector<std::pair<juce::String, juce::String>> thrower { { "Thrower", "function fine() { return 1; }\n\nnothingOfThatName.call();\n" } };
        auto threw = tryOn (roll, {}, "return 6000;", false, 1, {}, nullptr, &thrower);
        ok = ok && ! threw->run.ok && threw->run.libraryLine == 3 && threw->run.error.contains ("(line 3)");
        scripts.deleteRecursively();
        rowOf (ok, "A library is a file of own functions in the folder `Libraries` inside the Scripts folder: every function at its left margin is there for every script, and Maket's "
                   "own functions can be used inside it. Maket brings one, Mikrolab's example library \"Rhythm and series tools\" (`fibRhythm`, `accel`, `markov`, and `walk`); a saved "
                   "library of the same name takes its place. `help()` lists Maket's functions and those of the libraries, each with the comment that stands above it; names that begin "
                   "with an underscore are a library's own helpers and are not listed. A library with a mistake stops every script before it runs, and is named with the line of the mistake",
               brought->run.error + " " + brought->run.posted.joinIntoString (";") + " | " + foundUsed + " | " + mine->run.error + " " + mine->run.posted.joinIntoString (";") + " | " + stopped->run.error
                   + " | " + threw->run.error + " | helps " + juce::String ((int) helps.size()) + " | " + script::functionsIn (juce::String::fromUTF8 (tryLibrary)).joinIntoString (","));
    }

    // --- Where an error is: in the script's own lines, also when it happens inside one of Maket's functions ---
    {
        auto inside = tryOn (roll, allOf (roll, 0), "const a = 1;\n\nconst v = clipboard();\nreturn v;");
        auto deep = tryOn (roll, allOf (roll, 0), "const a = [1, 2];\nconst b = a.map(x => {\n  return hairpin(notes(), \"nothing\", \"ff\");\n});\nreturn [];");
        auto own = tryOn (roll, allOf (roll, 0), "const y = chordSeq({ mc: [6000] });\nconst z = y.notes.map(n => n.nothing.here);\nreturn y;");
        auto returned = tryOn (roll, allOf (roll, 0), "return [{ onset: 0, mc: 6000 }, 'x'];");
        const std::vector<std::pair<juce::String, juce::String>> lib { { "Lib", "function failing(x) {\n  return x.nothing.here;\n}\n" } };
        auto inLibrary = tryOn (roll, allOf (roll, 0), "const one = 1;\nreturn failing(undefined);", false, 1, {}, nullptr, &lib);
        const bool ok = made && ! inside->run.ok && inside->run.errorLine == 3 && inside->run.error.startsWith ("Line 3: the clipboard is empty")
                        && ! deep->run.ok && deep->run.errorLine == 3 && ! own->run.ok && own->run.errorLine == 2
                        && ! returned->run.ok && returned->run.errorLine == 0 && returned->run.error.contains ("entry 2 of what the script returned is not a note")
                        && ! inLibrary->run.ok && inLibrary->run.errorLine == 2;
        rowOf (ok, "An error is told with the line of the script it comes from, also when it happens inside one of Maket's functions or of a library's (the line is the one of the "
                   "script that called it), and inside a function of the script itself. What is wrong with the returned notes is told without a line",
               inside->run.error + " | " + deep->run.error + " | " + own->run.error + " | " + returned->run.error + " [" + juce::String (returned->run.errorLine) + "] | " + inLibrary->run.error);
    }

    // --- clipboard() and what a script may read ---
    {
        auto reading = readingOfTest();
        reading.clipboard = { { 0, 0.0, 6000.0, 500.0, 90 }, { 1, 250.0, 6700.0, 250.0, 60 } };
        auto pasted = tryOn (roll, {}, "return clipboard().map(n => { n.mc += 1200; return n; });", false, 1, {}, nullptr, nullptr, &reading);
        const auto& r = pasted->product.roll;
        bool ok = made && pasted->run.ok && pasted->product.what == script::Product::newSnippet && r.voices.size() == 2 && r.voices[0].name == "eleven" && r.voices[1].name == "chords"
                  && lineOf (r, 0) == "0.0 7200.0 500.0 90" && lineOf (r, 1) == "250.0 7900.0 250.0 60";
        auto empty = tryOn (roll, {}, "return clipboard();");
        ok = ok && ! empty->run.ok && empty->run.error.contains ("the clipboard is empty: select notes and copy them first");
        // score, as Mikrolab has it: the notes the script was given; and the standard pitch for the script to read.
        auto read = tryOn (roll, allOf (roll, 1), "post(score.voices[1].notes.length, score.voices[0].notes.length, roll.standardPitch, typeof help, roll.voices.length);");
        ok = ok && read->run.ok && read->run.posted.size() == 1 && read->run.posted[0] == "4 0 442 function 3";
        rowOf (ok, "`clipboard()` gives the notes that were copied last, with onsets from 0, each in the voice it was copied from; a script that returns them with nothing selected makes "
                   "a snippet of them with voices like those. With nothing copied the script is told so. `score` is Mikrolab's: the notes the script was given, by voice (`score.voices[1].notes`)",
               pasted->run.error + " | " + juce::String ((int) r.voices.size()) + " " + (r.voices.size() == 2 ? lineOf (r, 0) + " / " + lineOf (r, 1) : juce::String()) + " | " + empty->run.error
                   + " | " + read->run.error + " " + read->run.posted.joinIntoString (";"));
    }

    // --- The scripts left for the test, and the project to try them in ---
    {
        const auto out = temp.getChildFile ("written by Maket").getChildFile ("Edition test of 9f.2 by Maket");
        out.deleteRecursively();
        bool ok = made && out.createDirectory().wasOk();
        const auto tryFolder = out.getChildFile ("Edition project of 9f.2 by Maket");
        maket::Project tryIn;
        juce::String tryId;
        Roll tryRoll;
        juce::StringArray said;
        ok = ok && maket::Project::create (tryFolder, 48000.0, 442.0, tryIn).wasOk()
             && tryIn.newRoll ("Edition test of 9f.2", { { "eleven", "G" }, { "chords", "G" }, { "curve", "G" } }, VoiceEngine::synth, tryId).wasOk()
             && tryIn.loadRoll (tryId, tryRoll, said).wasOk();
        if (ok)
        {
            for (int v = 0; v < 3; ++v) tryRoll.voices[(size_t) v].chords = roll.voices[(size_t) v].chords;
            ok = tryIn.saveRoll (tryId, tryRoll).wasOk();
        }
        // The five scripts of this stage are examples in the script window; they are what was run above, letter for letter.
        const auto examples = script::Shelf::examples();
        ok = ok && examples.size() == 9 && script::Shelf::exampleSource ("Example - Mikrolab: transform the current score") == juce::String::fromUTF8 (mikrolabMirror)
             && script::Shelf::exampleSource ("Example - Mikrolab: Markov melody") == juce::String::fromUTF8 (mikrolabMarkov)
             && script::Shelf::exampleSource ("Example - Edition commands: up and cut") == juce::String::fromUTF8 (tryUpAndCut)
             && script::Shelf::exampleSource ("Example - a script with settings") == juce::String::fromUTF8 (trySetting)
             && script::Shelf::exampleSource ("Example - new material: two voices") == juce::String::fromUTF8 (tryTwoVoices);
        for (int e = 3; e < examples.size(); ++e)
        {
            const bool makes = examples[e].contains ("two voices") || examples[e].contains ("Markov");
            auto t = tryOn (roll, makes ? std::set<maket::NoteRef>() : allOf (roll, 0), script::Shelf::exampleSource (examples[e]));
            ok = ok && t->run.ok && t->product.what == (makes ? script::Product::newSnippet : script::Product::inPlace);
        }
        // A library and a script that needs it, as files to copy into the Scripts folder.
        const script::Shelf shelf (out.getChildFile ("Scripts to copy"));
        ok = ok && shelf.write ("9f2 - Echo with own functions", juce::String::fromUTF8 (tryLibraryUse)).wasOk()
             && shelf.writeLibrary ("9f2 own functions", juce::String::fromUTF8 (tryLibrary)).wasOk() && shelf.saved().size() == 1 && shelf.savedLibraries().size() == 1;
        {
            const auto libraries = shelf.libraries();
            auto t = tryOn (roll, allOf (roll, 0), shelf.sourceOf ("9f2 - Echo with own functions"), false, 1, {}, nullptr, &libraries);
            ok = ok && t->run.ok && t->product.what == script::Product::inPlace;
        }
        rowOf (ok, "Left to try it with, in `Temp/written by Maket/Edition test of 9f.2 by Maket`: the project `Edition project of 9f.2 by Maket` with the snippet \"Edition test of "
                   "9f.2\" (the three voices of 9f.1), and the folder `Scripts to copy` with the script \"9f2 - Echo with own functions\" and, in its `Libraries`, the library it "
                   "needs. The five scripts of this stage stand in the script window as examples: Mikrolab's two (\"transform the current score\" and \"Markov melody\"), "
                   "\"Edition commands: up and cut\", \"a script with settings\" and \"new material: two voices\". Each of them runs here and gives something");
    }

    folder.deleteRecursively();
    line();
}
