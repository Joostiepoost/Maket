// Helper.cpp — see Helper.h.

#include "Helper.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>

namespace maket::helper
{

namespace
{
    juce::String utf8 (const char* text)        { return juce::String::fromUTF8 (text); }

    juce::String rounded (double x)
    {
        const double r = std::round (x * 100.0) / 100.0;
        if (std::abs (r - std::round (r)) < 1.0e-9) return juce::String ((juce::int64) std::llround (r));
        return juce::String (r, 2).trimCharactersAtEnd ("0");
    }

    juce::String numberText (const juce::var& v)     { return v.isDouble() || v.isInt() || v.isInt64() ? rounded ((double) v) : juce::JSON::toString (v, true); }

    juce::String shortened (const juce::String& text, int most)
    {
        const auto one = text.replaceCharacters ("\r\n\t", "   ").trim();
        return one.length() > most ? one.substring (0, most).trimEnd() + "..." : one;
    }
}

// --- The card ----------------------------------------------------------------------------------

namespace
{
    const char* rules = R"TXT(You write short scripts for Maket, a score editor for composers. A script is plain JavaScript that gets the selected notes and returns notes.

ANSWER in exactly this form:
PLAN: one sentence that says what the script does
```js
// one comment line on what the script does
...the script...
```
Nothing after the script. Write short comments in it that say what each part does.

RULES
- The text of the script is the body of a function: end with `return`, at the top level. No import, no export, no console, no async, no files. post(...) writes a line for the composer.
- A note is { id, voice, onset, mc, dur, vel, sound, glide, slots }. onset and dur are in milliseconds, vel is 1 to 127, voice counts from 0.
- mc is one number, the pitch in midicents: 100 is a semitone, 50 a quarter tone, 25 an eighth tone, 1200 an octave. 6000 is middle C, 6900 the A above it, 7200 the C an octave above middle C.
- notes() gives the selected notes in the order of time. mapNotes(f) calls f(note, index) on each: change the note inside f; return null to take it out, or a list to put several in its place. `return mapNotes(n => { n.mc += 50; });` is a whole script.
- What the script returns takes the place of the selected notes. Notes that should stay must be returned too: `return notes().concat(added)`.
- A new note needs { voice, onset, mc, dur, vel } and no id. To copy a note: `({ ...n, id: undefined, onset: n.onset + 500 })`.
- When notes are selected and the request speaks of "the notes", "every note", "the pitches" and so on, change those notes with mapNotes. Do not make new ones in their place unless asked: a changed note keeps its curves, its sound and its id.
- Values that go evenly from a to b over a number of notes: interpolation(a, b, count) gives the list, and count is notes().length. In arithmSer the third argument is the step, not the count.
- When nothing is selected notes() is empty: make new material and return it. melody(pitches, lengths) gives one note after the other. chordSeq({ mc: [[6000, 6400, 6700], [6200, 6500]], delta: 1000, dur: 900, vel: 80 }) gives a chord for each inner list. Both give a voice, not a list of notes: work out the pitches and lengths first, and return the voice as it is. For several voices return a list of them.
- Notes with the same onset in the same voice are a chord. To work chord by chord, collect the notes by voice and onset, as in example 3.
- Times are counted from the start of the snippet, not from the first selected note. To stretch or move a passage, work with n.onset - notes()[0].onset.
- To work in Hz, go there and back: fToMc(mcToF(n.mc) * 2).
- A curve is n.slots[number], a list of points [x, y, bend]: x from 0 to 1 along the note, y in the range the snippet tells for that slot, bend 0 for a straight line. A note without a curve has no such entry: write n.slots[number] = [...] to give it one. n.glide is a list of points [x, cents beside mc, bend].
- n.dyn = "mf" writes a dynamic marking; "p<ff" one with a hairpin.
- Chance comes from random(a, b), randInt(a, b), nthRandom(list), permutRandom(list).
- Call only functions named here, functions of the libraries named with the request, and JavaScript's own. Do not define a function that is already there, and do not give a variable its name: write `const list = notes()`, never `const notes = notes()`.
- Do what is asked and no more. Do not round, sort or limit what the request does not name.
)TXT";

    const char* examplesOfCard = R"TXT(
EXAMPLE 1. Request: every second note an octave lower and softer
PLAN: Every second selected note goes down 1200 midicents and gets a lower velocity.
```js
// Every second note an octave lower and softer.
return mapNotes((n, i) => {
  if (i % 2 === 1) {
    n.mc -= 1200;
    n.vel = Math.round(n.vel * 0.7);
  }
});
```

EXAMPLE 2. Request: a new line of 12 notes in quarter tones that slows down, with a crescendo
PLAN: Makes a new voice of 12 rising quarter tones whose lengths grow from 150 to 700 ms, from pp to ff.
```js
// A rising quarter-tone line that slows down, with a crescendo.
const pitches = arithmSer(6000, 6550, 50);                      // 12 pitches
const lengths = interpolation(150, 700, pitches.length);        // ms, longer and longer
const line = melody(pitches, lengths, { name: "line" });
return hairpin(line, "pp", "ff");
```

EXAMPLE 3. Request: in every chord the highest note an octave higher
PLAN: Finds the highest pitch of each chord and moves that note up 1200 midicents.
```js
// In every chord the highest note an octave higher.
const chordOf = n => n.voice + " " + n.onset;                   // notes of one chord share this
const highest = {};
for (const n of notes()) highest[chordOf(n)] = Math.max(highest[chordOf(n)] ?? 0, n.mc);
return mapNotes(n => {
  if (n.mc === highest[chordOf(n)]) n.mc += 1200;
});
```

EXAMPLE 4. Request: give each note the length of the next one
PLAN: Takes the lengths as a list and hands each note the one after its own; the last note gets the first.
```js
// Each note gets the length of the next one.
const lengths = notes().map(n => n.dur);                        // the values first, then the notes by index
return mapNotes((n, i) => { n.dur = lengths[(i + 1) % lengths.length]; });
```
)TXT";

    /** The list help() posts, asked of the script engine itself. */
    juce::String functionList()
    {
        script::Engine engine;
        script::Run run;
        run.source = "help();";
        engine.run (run);
        juce::String text;
        for (const auto& line : run.posted) text << "- " << line.replace ("    ", ": ") << "\n";
        return text;
    }

    juce::String settingInWords (const edition::Setting& s)
    {
        using Kind = edition::Setting::Kind;
        const juce::String id (s.id);
        if (s.kind == Kind::choice)
        {
            const auto choices = juce::StringArray::fromTokens (utf8 (s.choices), "|", "");
            return id + ": \"" + choices.joinIntoString ("\" | \"") + "\"";
        }
        if (edition::Setting::isWords (s.kind)) return id + ": \"...\" (" + utf8 (s.label) + ")";
        const char* unit = "";
        double standard = s.standard;
        if (s.kind == Kind::height) return id + ": in the slot's range (" + utf8 (s.label) + ")";
        if (s.kind == Kind::span)   return id + ": a distance in the slot's range (" + utf8 (s.label) + ")";
        if (s.kind == Kind::slot)   return id + ": the number of a slot (" + utf8 (s.label) + ")";
        if (s.kind == Kind::amount) { unit = " %"; standard *= 100.0; }
        else if (s.kind == Kind::percent) unit = " %";
        else if (s.kind == Kind::ms || s.kind == Kind::shift) unit = " ms";
        else if (s.kind == Kind::cents || s.kind == Kind::interval) unit = " cents";
        else if (s.kind == Kind::pitch) unit = " midicents";
        else if (s.kind == Kind::hertz) unit = " Hz";
        else if (s.kind == Kind::rate)  unit = " a second";
        return id + ": " + rounded (standard) + unit + " (" + utf8 (s.label) + ")";
    }

    juce::String commandList()
    {
        juce::String text;
        for (const auto& c : edition::commands())
        {
            if (juce::String (c.id) == edition::scriptCommand || c.needs == edition::Command::readsOnly) continue;
            juce::StringArray settings;
            if (c.acts != edition::Command::onNotes) settings.add ("slot: number");
            for (const auto& s : c.settings) if (s.kind != edition::Setting::seed) settings.add (settingInWords (s));
            const auto help = utf8 (c.help);
            text << "- edition(\"" << utf8 (c.label) << "\"" << (settings.isEmpty() ? juce::String() : ", { " + settings.joinIntoString (", ") + " }") << "): "
                 << (help.contains (". ") ? help.upToFirstOccurrenceOf (". ", false, false) + "." : help) << "\n";
        }
        return text;
    }
}

const juce::String& card()
{
    static const juce::String text = utf8 (rules)
        + "\nFUNCTIONS THAT ARE THERE\n" + functionList()
        + "\nEDITION COMMANDS a script can call: they work on the notes the script holds and give them back, as in `return edition(\"Transpose\", { by: 50 });`. "
          "The numbers shown are the standards; name only the settings you change. Use one only when it does just what is asked; otherwise write the notes yourself.\n" + commandList()
        + utf8 (examplesOfCard);
    return text;
}

// --- What is near to a request --------------------------------------------------------------------

namespace
{
    juce::String stem (juce::String w)
    {
        if (w.length() > 5 && w.endsWith ("ing")) w = w.dropLastCharacters (3);
        else if (w.length() > 4 && w.endsWith ("ies")) w = w.dropLastCharacters (3) + "y";
        else if (w.length() > 4 && w.endsWith ("ed")) w = w.dropLastCharacters (2);
        else if (w.length() > 3 && w.endsWith ("s") && ! w.endsWith ("ss")) w = w.dropLastCharacters (1);
        if (w.length() > 4 && w.endsWith ("e")) w = w.dropLastCharacters (1);
        return w;
    }

    /** The words of a text, by their stems; "ringModulate" gives ring, modulat and ringmodulat. */
    std::set<juce::String> wordsOf (const juce::String& text)
    {
        static const juce::StringArray empty { "the", "a", "an", "of", "and", "or", "to", "in", "on", "at", "by", "for", "from", "with", "is", "are", "be", "it", "its", "that", "this", "each",
                                               "every", "all", "as", "one", "my", "me", "i", "you", "make", "give", "get", "want", "please", "script", "note", "notes", "selected", "selection",
                                               "list", "number", "into", "then", "so", "do", "not", "no", "more", "same", "function", "return", "const", "let", "n", "mc", "write", "use", "using", "where", "when", "which" };
        std::set<juce::String> all;
        auto take = [&all] (const juce::String& word)
        {
            const auto small = word.toLowerCase();
            if (small.length() < 2 || empty.contains (small) || small.containsOnly ("0123456789")) return;
            all.insert (stem (small));
        };
        juce::String whole, part;
        bool wasSmall = false;
        for (auto p = text.getCharPointer();; ++p)
        {
            const auto c = *p;
            const bool letter = c != 0 && juce::CharacterFunctions::isLetterOrDigit (c);
            if (! letter || (juce::CharacterFunctions::isUpperCase (c) && wasSmall)) { take (part); part.clear(); }
            if (letter) { part << juce::String::charToString (c); whole << juce::String::charToString (c); }
            else { take (whole); whole.clear(); }
            wasSmall = letter && ! juce::CharacterFunctions::isUpperCase (c);
            if (c == 0) break;
        }
        return all;
    }

    /** Which entries share the rarest words with what is asked: their places, the nearest first. `names` count double. */
    std::vector<int> nearest (const std::vector<std::set<juce::String>>& names, const std::vector<std::set<juce::String>>& texts, const juce::String& asked, int most)
    {
        const auto words = wordsOf (asked);
        const int count = (int) texts.size();
        std::vector<double> score ((size_t) count, 0.0);
        for (const auto& word : words)
        {
            int holds = 0;
            for (int i = 0; i < count; ++i) if (names[(size_t) i].count (word) + texts[(size_t) i].count (word) > 0) ++holds;
            if (holds == 0) continue;
            const double weight = std::log (1.0 + (double) count / (double) holds);
            for (int i = 0; i < count; ++i) score[(size_t) i] += names[(size_t) i].count (word) > 0 ? 2.0 * weight : texts[(size_t) i].count (word) > 0 ? weight : 0.0;
        }
        std::vector<int> order;
        for (int i = 0; i < count; ++i) if (score[(size_t) i] > 0.0) order.push_back (i);
        std::stable_sort (order.begin(), order.end(), [&score] (int a, int b) { return score[(size_t) a] > score[(size_t) b]; });
        // (What shares much less than the nearest one does would only lead away.)
        const double least = order.empty() ? 0.0 : score[(size_t) order.front()] * 0.45;
        while (! order.empty() && ((int) order.size() > most || score[(size_t) order.back()] < least)) order.pop_back();
        return order;
    }

    juce::String headOf (const juce::String& script)
    {
        juce::StringArray lines;
        for (const auto& line : juce::StringArray::fromLines (script))
        {
            if (! line.trimStart().startsWith ("//")) break;
            lines.add (line.trimStart().substring (2).trim());
        }
        return lines.joinIntoString (" ");
    }
}

std::vector<Offered> functionsNear (const NamedTexts& libraries, const NamedTexts& scripts, const juce::String& words, int most)
{
    std::vector<Offered> all;
    std::vector<std::set<juce::String>> names, texts;
    for (const auto& library : libraries)
        for (const auto& one : script::helpIn (library.second))
        {
            all.push_back ({ one.first, one.second, {}, library.first });
            names.push_back (wordsOf (one.first.upToFirstOccurrenceOf ("(", false, false)));
            texts.push_back (wordsOf (one.second));
        }
    std::vector<Offered> near;
    for (int i : nearest (names, texts, words, most))
    {
        auto one = all[(size_t) i];
        // (The example scripts of the libraries hold one call of every function: "  gs: () => gs(100, 2),".)
        const auto mark = "\n  " + one.call.upToFirstOccurrenceOf ("(", false, false).trim() + ": () => ";
        for (const auto& s : scripts)
            if (s.first.startsWith ("Examples - ") && s.second.contains (mark))
            {
                const auto line = s.second.fromFirstOccurrenceOf (mark, false, false).upToFirstOccurrenceOf ("\n", false, false).trim();
                if (line.length() < 200) one.example = line.trimCharactersAtEnd (",");
                break;
            }
        near.push_back (std::move (one));
    }
    return near;
}

NamedTexts scriptsNear (const NamedTexts& scripts, const juce::String& words, int most)
{
    std::vector<int> places;
    std::vector<std::set<juce::String>> names, texts;
    for (int i = 0; i < (int) scripts.size(); ++i)
    {
        const auto& one = scripts[(size_t) i];
        if (one.second.length() > 1500 || one.second.trim().isEmpty()) continue;
        places.push_back (i);
        names.push_back (wordsOf (one.first.fromFirstOccurrenceOf ("Example - ", false, false).isNotEmpty() ? one.first.fromFirstOccurrenceOf ("Example - ", false, false) : one.first));
        texts.push_back (wordsOf (headOf (one.second)));
    }
    NamedTexts near;
    for (int i : nearest (names, texts, words, most)) near.push_back (scripts[(size_t) places[(size_t) i]]);
    return near;
}

// --- One request --------------------------------------------------------------------------------

juce::String situation (const Ground& ground)
{
    const auto& roll = ground.session.roll;
    const auto input = juce::JSON::parse (script::inputOf (roll, ground.session.notes, ground.session.reading));
    const auto about = input.getProperty ("roll", juce::var());
    const auto given = input.getProperty ("notes", juce::var());
    juce::String text;
    text << "The snippet is " << numberText (about.getProperty ("length", 0.0)) << " ms long; the playhead (roll.playhead) stands at " << numberText (about.getProperty ("playhead", 0.0)) << " ms.\n";

    std::map<int, int> perVoice;
    if (given.isArray()) for (const auto& note : *given.getArray()) ++perVoice[(int) note.getProperty ("voice", 0)];
    const auto voices = about.getProperty ("voices", juce::var());
    if (voices.isArray())
        for (int v = 0; v < juce::jmin (16, voices.size()); ++v)
        {
            const auto& voice = voices[v];
            juce::StringArray curves;
            if (const auto* slots = voice.getProperty ("slots", juce::var()).getDynamicObject())
                for (const auto& slot : slots->getProperties())
                    if (slot.value.hasProperty ("low"))
                        curves.add (slot.name.toString() + " " + slot.value.getProperty ("name", "").toString().quoted() + " (y from " + numberText (slot.value.getProperty ("low", 0)) + " to "
                                    + numberText (slot.value.getProperty ("high", 1)) + slot.value.getProperty ("unit", "").toString() + ")");
            text << "Voice " << v << ": " << voice.getProperty ("name", "").toString().quoted() << ", engine " << voice.getProperty ("engine", "").toString()
                 << (curves.isEmpty() ? juce::String() : ", curve slots " + curves.joinIntoString (", ")) << "; " << perVoice[v] << " notes selected\n";
        }

    const int count = given.isArray() ? given.size() : 0;
    if (count == 0) { text << "NOTHING IS SELECTED: notes() is empty. The script has to make new material and return it; it becomes a new snippet.\n"; return text; }
    const auto selection = about.getProperty ("selection", juce::var());
    text << count << (count == 1 ? " note is" : " notes are") << " selected, from " << numberText (selection.getProperty ("start", 0)) << " to " << numberText (selection.getProperty ("end", 0)) << " ms.\n";
    if (! ground.showNotes) return text;
    const int shown = juce::jmin (16, count);
    text << (shown < count ? "The first " + juce::String (shown) + " of them" : juce::String ("They are")) << ":\n";
    for (int i = 0; i < shown; ++i)
    {
        const auto& note = given[i];
        text << "{ id: " << i;
        for (const auto* key : { "voice", "onset", "mc", "dur", "vel" }) text << ", " << key << ": " << numberText (note.getProperty (key, 0));
        if (const auto sound = note.getProperty ("sound", "").toString(); sound.isNotEmpty()) text << ", sound: " << shortened (sound, 40).quoted();
        if (const auto glide = note.getProperty ("glide", juce::var()); glide.isArray() && glide.size() > 0) text << ", glide: a list of " << glide.size() << " points";
        juce::StringArray held;
        if (const auto* slots = note.getProperty ("slots", juce::var()).getDynamicObject())
            for (const auto& slot : slots->getProperties())
            {
                if (! slot.value.isArray()) { held.add (slot.name.toString() + ": " + shortened (slot.value.toString(), 40).quoted()); continue; }
                juce::StringArray points;
                for (int p = 0; p < juce::jmin (i < 2 ? 6 : 0, slot.value.size()); ++p)
                    points.add ("[" + numberText (slot.value[p][0]) + ", " + numberText (slot.value[p][1]) + ", " + numberText (slot.value[p][2]) + "]");
                held.add (slot.name.toString() + ": [" + points.joinIntoString (", ") + (points.size() < slot.value.size() ? "... " + juce::String (slot.value.size()) + " points" : juce::String()) + "]");
            }
        if (! held.isEmpty()) text << ", slots: { " << held.joinIntoString (", ") << " }";
        text << " }\n";
    }
    return text;
}

juce::String requestText (const Ground& ground, const Request& request)
{
    juce::String text;
    text << "THE OPEN SNIPPET\n" << situation (ground);

    if (const auto near = functionsNear (ground.libraries, ground.scripts, request.words); ! near.empty())
    {
        text << "\nLIBRARY FUNCTIONS that share words with the request. They can be called as they are; use one only if it does what is asked:\n";
        for (const auto& one : near)
            text << "- " << shortened (one.call, 200) << (one.help.isNotEmpty() ? ": " + shortened (one.help, 260) : juce::String())
                 << (one.example.isNotEmpty() ? " For example: " + one.example : juce::String()) << "\n";
    }

    // Maket's own examples can always be shown; his saved scripts are among them when he allows it.
    auto scripts = ground.scripts;
    for (const auto& name : script::Shelf::examples())
        if (! name.contains ("a fault to find")) scripts.push_back ({ name, script::Shelf::exampleSource (name) });
    if (const auto near = scriptsNear (scripts, request.words); ! near.empty())
    {
        text << "\nSCRIPTS that share words with the request, to see how they are written:\n";
        for (const auto& one : near) text << "```js\n" << one.second.trim() << "\n```\n";
    }

    if (request.script.trim().isNotEmpty())
        text << "\nTHE SCRIPT IN THE EDITOR. Change this one as the request says and give it back whole; keep what the request does not name. "
                "If the request only asks a question about it, answer in a few plain sentences, without a script:\n```js\n" << request.script.trim() << "\n```\n";

    text << "\nTHE REQUEST\n" << request.words.trim() << "\n";
    return text;
}

juce::String textForChat (const Ground* ground, const juce::String& script)
{
    juce::String text (card());
    if (ground != nullptr)
    {
        auto told = *ground;
        told.showNotes = false;
        text << "\nTHE OPEN SNIPPET\n" << situation (told);
    }
    if (script.trim().isNotEmpty()) text << "\nTHE SCRIPT IN THE EDITOR\n```js\n" << script.trim() << "\n```\n";
    text << "\nTHE REQUEST\n";
    return text;
}

// --- The answer --------------------------------------------------------------------------------

Taken takeScript (const juce::String& answer)
{
    Taken taken;
    auto text = answer.replace ("\r\n", "\n");
    // What a model thinks aloud stands between these marks; some servers leave the first one out.
    if (text.contains ("</think>")) text = text.fromLastOccurrenceOf ("</think>", false, false);
    else if (text.trimStart().startsWith ("<think>")) return taken;

    // The longest block between fences is the script (one that is not closed was cut off, or its mark forgotten).
    juce::String outside, block, longest;
    bool inside = false;
    for (const auto& line : juce::StringArray::fromLines (text))
    {
        if (line.trimStart().startsWith ("```"))
        {
            if (inside && block.trim().length() > longest.trim().length()) longest = block;
            block.clear();
            inside = ! inside;
            continue;
        }
        (inside ? block : outside) << line << "\n";
    }
    if (inside && block.trim().length() > longest.trim().length()) longest = block;

    juce::StringArray rest;
    for (const auto& line : juce::StringArray::fromLines (outside))
    {
        const auto bare = line.trim().trimCharactersAtStart ("*#> ");
        if (taken.plan.isEmpty() && bare.startsWithIgnoreCase ("plan")) taken.plan = shortened (bare.substring (4).trimCharactersAtStart (":* "), 300);
        else rest.add (line);
    }
    const auto others = rest.joinIntoString ("\n").trim();
    if (longest.trim().isNotEmpty()) taken.script = longest.trim() + "\n";
    else if (others.contains ("return") && (others.contains (";") || others.contains ("=>")) && (others.contains ("notes") || others.contains ("Notes") || others.contains ("chordSeq") || others.contains ("melody") || others.contains ("edition(")))
        taken.script = others + "\n";       // (a script without fences)
    else taken.words = others;
    if (taken.plan.isEmpty() && taken.script.isNotEmpty()) taken.plan = shortened (headOf (taken.script), 300);
    return taken;
}

Attempt tryOut (const Ground& ground, const juce::String& text, script::Engine& engine, script::Run* ran, script::Product* made)
{
    Attempt attempt;
    attempt.script = text;
    auto session = ground.session;
    script::Run run;
    run.source = text;
    run.seed = ground.seed;
    run.limitSeconds = ground.limitSeconds;
    run.libraries = ground.libraries;
    engine.run (run, &session);
    if (! run.ok)
    {
        attempt.outcome = run.error;
        attempt.line = run.errorLine;
    }
    else
    {
        auto product = script::productOf (session, run, ground.asNew);
        const auto& outcome = product.outcome;
        const auto words = outcome.inWords();
        if (outcome.problem.isNotEmpty()) attempt.outcome = outcome.problem;
        else if (outcome.leftOut > 0) attempt.outcome = words + ". Every note needs onset, mc, dur and vel as plain numbers, and a voice that is there";
        else if (outcome.given > 0 && outcome.gone == outcome.given && outcome.made == 0)
            attempt.outcome = "The script takes every selected note away and puts nothing in its place. Return the notes that should stand there: mapNotes gives them all back, changed";
        else if (product.what != script::Product::nothing) { attempt.passed = true; attempt.outcome = words; }
        else if (run.result.isEmpty() && session.commandsRun.isEmpty())
        {
            // A script that only tells something is a script too.
            attempt.passed = ! run.posted.isEmpty();
            attempt.outcome = attempt.passed ? "it changes nothing and writes " + juce::String (run.posted.size()) + (run.posted.size() == 1 ? " line" : " lines") + " in the console"
                                             : juce::String ("The script returned nothing, so nothing would change. End it with `return` and the notes");
        }
        else if (session.givenAtStart == 0) attempt.outcome = "Nothing is selected, so notes() is empty, and the script returned no notes. Make new material with chordSeq or melody";
        else attempt.outcome = "The script returned every note as it was, so nothing would change";
        if (made != nullptr) *made = std::move (product);
    }
    if (ran != nullptr) *ran = std::move (run);
    return attempt;
}

// --- The loop ------------------------------------------------------------------------------------

namespace
{
    /** What the model is told of a trial that failed. */
    juce::String correction (const Attempt& attempt, const NamedTexts& libraries, bool sameAgain)
    {
        juce::String text ("Maket tried this script on a copy and it failed.\n");
        if (attempt.line > 0)
        {
            const auto line = juce::StringArray::fromLines (attempt.script)[attempt.line - 1].trim();
            text << "Line " << attempt.line << (line.isNotEmpty() ? ", `" + line + "`" : juce::String()) << ": ";
        }
        text << attempt.outcome.trimCharactersAtEnd (". ") << ".\n";
        // A function that is not there: the one that is meant, when its name differs in its capitals only.
        const auto missing = attempt.outcome.upToFirstOccurrenceOf (" is not defined", false, false).removeCharacters ("'\"").fromLastOccurrenceOf (" ", false, false).trim();
        if (attempt.outcome.contains ("is not defined") && missing.isNotEmpty())
        {
            juce::String meant;
            for (const auto& library : libraries)
                for (const auto& name : script::functionsIn (library.second)) if (name.equalsIgnoreCase (missing)) meant = name;
            text << (meant.isNotEmpty() ? "The function is written " + meant + ".\n" : "There is no " + missing + " in Maket: write it yourself in the script, or do without it.\n");
        }
        // (`const notes = notes();`: the new name hides the function on its own line.)
        const auto hidden = attempt.outcome.upToFirstOccurrenceOf (" is not initialized", false, false).removeCharacters ("'\"").fromLastOccurrenceOf (" ", false, false).trim();
        if (attempt.outcome.contains ("is not initialized") && hidden.isNotEmpty())
            text << hidden << " is a name of Maket's, and the script declares a variable of the same name, which hides it. Give the variable another name.\n";
        if (attempt.outcome.contains ("invalid redefinition"))
            text << "That line declares a name that the script has declared already: take one of the two out, or give it another name.\n";
        if (attempt.outcome.contains ("not a function"))
            text << "Something on that line is called that is no function. Only lists have map, forEach, filter and so on: melody and chordSeq give a voice, not a list, and n.mc is a number.\n";
        if (sameAgain) text << "This is the same script as the one before. Write it in another way.\n";
        text << "Correct it and give the whole script again, in the same form: PLAN: and one block of js.";
        return text;
    }
}

Result Helper::run (const Ground& ground, const Request& request)
{
    Result result;
    const double from = juce::Time::getMillisecondCounterHiRes();
    const auto passed = [from] { return (juce::Time::getMillisecondCounterHiRes() - from) / 1000.0; };
    const auto finish = [&]() -> Result { result.seconds = passed(); return result; };
    const auto stoppedNow = [&]() -> Result { result.stopped = true; result.problem = "Stopped."; return finish(); };

    std::vector<Message> talk { { "system", card() }, { "user", requestText (ground, request) } };
    for (const auto& one : talk) result.requestSigns += one.content.length();

    const int tries = juce::jlimit (1, 10, request.tries);
    const auto timeUp = [&]() -> Result
    {
        result.problem = "The time for a request (" + juce::String (juce::roundToInt (request.seconds / 60.0)) + " min) was up"
                         + (result.attempts.empty() ? juce::String (" before the model had answered. The first request after a model is loaded takes longest: try again, take a smaller model, or allow more time in the preferences.")
                                                    : juce::String (" before a script passed its trial."));
        return finish();
    };
    for (int i = 0; i < tries; ++i)
    {
        if (stopAsked) return stoppedNow();
        const double left = request.seconds - passed();
        if (left <= 1.0) return timeUp();
        tell (i == 0 ? utf8 ("Reading the request\xe2\x80\xa6") : utf8 ("Correcting\xe2\x80\xa6"), Told::waiting);
        const auto answer = model.ask (talk, stopAsked, left, [this, i] (int answered, int thought)
        {
            tell (answered > 0 ? (i == 0 ? "Writing (" : "Writing the correction (") + juce::String (answered) + " signs)"
                  : thought > 0 ? "The model thinks first (" + juce::String (thought) + " signs)" : utf8 ("Reading the request\xe2\x80\xa6"), Told::waiting);
        });
        if (answer.stopped || stopAsked) return stoppedNow();
        if (answer.timeUp) return timeUp();
        if (! answer.ok) { result.problem = answer.error; return finish(); }
        // A server that keeps less than it is sent answers from the tail of the request, and says how much it read.
        if (i == 0 && answer.readTokens > 0 && answer.readTokens < result.requestSigns / 7)
            result.remark = "The model read only " + juce::String (answer.readTokens) + " tokens of a request of about " + juce::String (juce::roundToInt (result.requestSigns / 350.0) * 100)
                            + ": the model server cuts it short. Set its context length to 16000 or more.";

        const auto taken = takeScript (answer.text);
        if (taken.plan.isNotEmpty() && result.plan.isEmpty()) { result.plan = taken.plan; tell (taken.plan); }
        Attempt attempt;
        if (taken.script.isEmpty() && request.script.trim().isNotEmpty() && taken.words.isNotEmpty() && i == 0)
        {
            result.words = taken.words;
            return finish();
        }
        if (taken.script.isEmpty()) attempt.outcome = "There was no script in the answer";
        else if (answer.cut) { attempt.script = taken.script; attempt.outcome = "The script was cut off: it is too long. Write a much shorter one"; }
        else
        {
            tell (utf8 ("Trying it on a copy\xe2\x80\xa6"), Told::waiting);
            auto trial = ground;
            trial.limitSeconds = juce::jlimit (0.5, juce::jmax (0.5, ground.limitSeconds), request.seconds - passed());
            script::Run ran;
            attempt = tryOut (trial, taken.script, engine, &ran);
            if (stopAsked) return stoppedNow();
            if (ran.brokenLibrary.isNotEmpty())
            {
                // (A fault in a library of his is not the model's to repair.)
                result.problem = ran.error + " Repair the library first: no script can run beside it.";
                return finish();
            }
        }
        const bool sameAgain = ! result.attempts.empty() && result.attempts.back().script.trim() == attempt.script.trim();
        result.attempts.push_back (attempt);
        if (attempt.passed)
        {
            result.ok = true;
            result.script = attempt.script;
            result.outcome = attempt.outcome;
            return finish();
        }
        // (An error of the engine begins with its line by itself.)
        tell ("Try " + juce::String (i + 1) + (attempt.line > 0 && ! attempt.outcome.startsWith ("Line ") ? ", line " + juce::String (attempt.line) : juce::String()) + ": " + attempt.outcome.trimCharactersAtEnd (". ") + "."
              + (i + 1 < tries ? " Handing it back to be corrected." : ""));
        talk.push_back ({ "assistant", answer.text });
        talk.push_back ({ "user", correction (attempt, ground.libraries, sameAgain) });
    }
    result.problem = "None of " + juce::String (tries) + (tries == 1 ? " try" : " tries") + " gave a script that runs. Say it in other words, or in smaller steps.";
    return finish();
}

} // namespace maket::helper
