// Script.cpp — see Script.h.

#include "Script.h"
#include "../Formats/LlllText.h"

#include <algorithm>
#include <cmath>
#include <map>

namespace maket::script
{

// --- What the script is given ----------------------------------------------------------------

namespace
{
    constexpr int flagMark = 1 << 22;       // lives only inside apply()

    bool isFree (const Voice& voice, const Chord& chord, const Note& note)
    {
        return ((voice.flags | chord.flags | note.flags) & flagLocked) == 0;
    }

    juce::var triple (double a, double b, double c)
    {
        juce::Array<juce::var> one;
        one.add (a);
        one.add (b);
        one.add (c);
        return juce::var (one);
    }

    slots::Unit unitFor (const Roll& roll, const Reading& reading, int voice, int slot)
    {
        return reading.unitOf ? reading.unitOf (voice, slot) : slots::unitOf (roll, voice, reading.plan, slot);
    }

    juce::String kindOf (const Roll& roll, int slot)
    {
        const auto* info = roll.slot (slot);
        return info != nullptr && info->type.isNotEmpty() ? info->type : juce::String ("llll");
    }

    /** The slot holds a curve that lies along the note: a script sees it as points from 0 to 1 across. */
    bool isCurveSlot (const Roll& roll, int slot, double noteLength, curves::Frame* frame = nullptr)
    {
        const auto f = curves::frameOf (roll, slot, noteLength);
        if (frame != nullptr) *frame = f;
        return f.isCurve && f.alongTheNote();
    }

    /** Slot 1 as a name (the sound), unless the roll's own table makes a curve of it. */
    bool isSound (const Roll& roll, int slot, double noteLength)
    {
        return slot == 1 && ! isCurveSlot (roll, slot, noteLength);
    }

    juce::var curveGiven (const Roll& roll, const Reading& reading, int voice, const Note& note, int slot, const curves::Frame& frame)
    {
        juce::Array<juce::var> points;
        const auto unit = unitFor (roll, reading, voice, slot);
        for (const auto& p : curves::pointsOf (note, slot))
        {
            const double ms = frame.toMs (p.x, note.duration);
            points.add (triple (note.duration > 0.0 ? juce::jlimit (0.0, 1.0, ms / note.duration) : 0.0, slots::shownValue (frame, unit, p.y), p.slope));
        }
        return juce::var (points);
    }

    /** One note as the script sees it. */
    juce::var noteGiven (const Roll& roll, const Reading& reading, int id, int chordKey, int voice, double onset, const Note& note)
    {
        auto* one = new juce::DynamicObject();
        juce::var whole (one);
        one->setProperty ("id", id);
        one->setProperty ("chord", chordKey);
        one->setProperty ("voice", voice);
        one->setProperty ("onset", onset);
        one->setProperty ("mc", note.cents);
        one->setProperty ("dur", note.duration);
        one->setProperty ("vel", note.velocity);
        one->setProperty ("sound", isSound (roll, 1, note.duration) ? slots::contentText (note, 1, "text") : juce::String());
        juce::Array<juce::var> glide;
        for (const auto& b : note.breakpoints) glide.add (triple (b.position, b.cents, b.slope));
        one->setProperty ("glide", juce::var (glide));
        auto* held = new juce::DynamicObject();
        for (const auto& s : note.slots)
        {
            if (s.content.size() == 0 || isSound (roll, s.number, note.duration)) continue;
            curves::Frame frame;
            if (isCurveSlot (roll, s.number, note.duration, &frame)) held->setProperty (juce::String (s.number), curveGiven (roll, reading, voice, note, s.number, frame));
            else held->setProperty (juce::String (s.number), slots::contentText (note, s.number, kindOf (roll, s.number)));
        }
        one->setProperty ("slots", juce::var (held));
        return whole;
    }

    /** The given notes with the chord each stands in, numbered in the order the chords come. */
    struct Handed
    {
        NoteRef ref;
        int chordKey = 0;
        double onset = 0.0;
    };

    std::vector<Handed> handed (const Roll& roll, const std::set<NoteRef>& notes, int* locked)
    {
        std::vector<Handed> all;
        std::map<std::pair<int, int>, int> keys;
        for (const auto& ref : given (roll, notes, locked))
        {
            const auto place = std::make_pair (ref.voice, ref.chord);
            if (keys.count (place) == 0) { const int next = (int) keys.size(); keys[place] = next; }
            all.push_back ({ ref, keys[place], roll.voices[(size_t) ref.voice].chords[(size_t) ref.chord].onset });
        }
        return all;
    }
}

std::vector<NoteRef> given (const Roll& roll, const std::set<NoteRef>& notes, int* locked)
{
    std::vector<NoteRef> all;
    if (locked != nullptr) *locked = 0;
    for (const auto& ref : notes)
    {
        if (ref.voice < 0 || ref.voice >= (int) roll.voices.size()) continue;
        const auto& voice = roll.voices[(size_t) ref.voice];
        if (ref.chord < 0 || ref.chord >= (int) voice.chords.size()) continue;
        const auto& chord = voice.chords[(size_t) ref.chord];
        if (ref.note < 0 || ref.note >= (int) chord.notes.size()) continue;
        if (! isFree (voice, chord, chord.notes[(size_t) ref.note])) { if (locked != nullptr) ++*locked; continue; }
        all.push_back (ref);
    }
    std::stable_sort (all.begin(), all.end(), [&roll] (const NoteRef& a, const NoteRef& b)
    {
        const double ta = roll.voices[(size_t) a.voice].chords[(size_t) a.chord].onset, tb = roll.voices[(size_t) b.voice].chords[(size_t) b.chord].onset;
        if (ta < tb || tb < ta) return ta < tb;
        if (a.voice != b.voice) return a.voice < b.voice;
        if (a.chord != b.chord) return a.chord < b.chord;
        return a.note < b.note;
    });
    return all;
}

juce::String inputOf (const Roll& roll, const std::set<NoteRef>& notes, const Reading& reading)
{
    auto* root = new juce::DynamicObject();
    juce::var whole (root);

    juce::Array<juce::var> list;
    double start = 0.0, end = 0.0;
    const auto all = handed (roll, notes, nullptr);
    for (size_t i = 0; i < all.size(); ++i)
    {
        const auto& one = all[i];
        const auto& note = roll.voices[(size_t) one.ref.voice].chords[(size_t) one.ref.chord].notes[(size_t) one.ref.note];
        list.add (noteGiven (roll, reading, (int) i, one.chordKey, one.ref.voice, one.onset, note));
        start = i == 0 ? one.onset : std::min (start, one.onset);
        end = i == 0 ? one.onset + note.duration : std::max (end, one.onset + note.duration);
    }
    root->setProperty ("notes", juce::var (list));

    auto* about = new juce::DynamicObject();
    about->setProperty ("name", reading.title);
    about->setProperty ("length", roll.length());
    about->setProperty ("playhead", reading.playhead);
    about->setProperty ("standardPitch", reading.standardPitch);
    auto* selection = new juce::DynamicObject();
    selection->setProperty ("start", start);
    selection->setProperty ("end", end);
    about->setProperty ("selection", juce::var (selection));

    juce::Array<juce::var> voices;
    const auto engines = slots::enginesOf (roll);
    for (int v = 0; v < (int) roll.voices.size(); ++v)
    {
        const auto& voice = roll.voices[(size_t) v];
        auto* one = new juce::DynamicObject();
        one->setProperty ("name", voice.name.trim());
        one->setProperty ("instrument", voice.playsOn());
        one->setProperty ("engine", v < (int) engines.size() ? slots::engineLabel (engines[(size_t) v]) : juce::String());
        juce::Array<juce::var> sounds;
        if (reading.soundsOf)
            for (const auto& name : reading.soundsOf (v)) sounds.add (name);
        one->setProperty ("sounds", juce::var (sounds));
        auto* shown = new juce::DynamicObject();
        for (const auto& slot : slots::shownSlots (roll, v, reading.plan))
        {
            auto* info = new juce::DynamicObject();
            info->setProperty ("name", slot.label);
            info->setProperty ("kind", slot.kind);
            if (isCurveSlot (roll, slot.number, 1000.0))
            {
                const auto unit = unitFor (roll, reading, v, slot.number);
                info->setProperty ("low", unit.low);
                info->setProperty ("high", unit.high);
                info->setProperty ("unit", unit.suffix);
            }
            shown->setProperty (juce::String (slot.number), juce::var (info));
        }
        one->setProperty ("slots", juce::var (shown));
        voices.add (juce::var (one));
    }
    about->setProperty ("voices", juce::var (voices));

    juce::Array<juce::var> markers;
    for (const auto& marker : roll.markers)
    {
        auto* one = new juce::DynamicObject();
        one->setProperty ("onset", marker.position);
        one->setProperty ("name", marker.nameAsText());
        one->setProperty ("role", marker.role);
        markers.add (juce::var (one));
    }
    about->setProperty ("markers", juce::var (markers));

    juce::Array<juce::var> curveB;
    for (const auto& p : reading.curveB) curveB.add (triple (p.x, p.y, p.slope));
    about->setProperty ("curveB", juce::var (curveB));
    root->setProperty ("roll", juce::var (about));

    return juce::JSON::toString (whole, true);
}

// --- The engine --------------------------------------------------------------------------------

namespace
{
    /** What every script finds there, itself JavaScript. */
    const char* prelude = R"JS(
var __posted = 0;
function __fmt(x) {
  if (typeof x === "string") return x;
  if (x === undefined) return "undefined";
  if (typeof x === "function") return "[function]";
  try { var t = JSON.stringify(x, function (k, v) { return typeof v === "number" ? Math.round(v * 1000) / 1000 : v; }); return t === undefined ? String(x) : t; }
  catch (e) { return String(x); }
}
function post() { var a = Array.prototype.slice.call(arguments); __maket.post(a.map(__fmt).join(" ")); return a[0]; }

var __rs = 1;
function seed(n) { __rs = (Math.imul(n | 0, 2654435761) ^ 0x9e3779b9) >>> 0; }
function __rnd() {
  __rs = (__rs + 0x6D2B79F5) >>> 0;
  var t = __rs;
  t = Math.imul(t ^ (t >>> 15), t | 1);
  t ^= t + Math.imul(t ^ (t >>> 7), t | 61);
  return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
}
Math.random = __rnd;
function random(a, b) { if (a === undefined) a = 0; if (b === undefined) b = 1; return a + __rnd() * (b - a); }
function randInt(a, b) { return a + Math.floor(__rnd() * (b - a + 1)); }

function __copy(x) { return JSON.parse(JSON.stringify(x)); }
function notes() { return __copy(__in.notes); }
function mapNotes(f) {
  var out = [];
  notes().forEach(function (n, i) {
    var r = f(n, i, n.voice);
    if (r === null || r === false) return;
    if (r === undefined || r === true) out.push(n);
    else if (Array.isArray(r)) r.forEach(function (x) { out.push(x); });
    else out.push(r);
  });
  return out;
}

function __isNote(x) { return !!x && typeof x === "object" && !Array.isArray(x) && (("mc" in x) || ("id" in x)); }
function __result(r) {
  if (r === undefined || r === null) return "";
  var list;
  if (__isNote(r)) list = [r];
  else if (Array.isArray(r)) list = r;
  else if (typeof r === "object" && Array.isArray(r.notes)) list = r.notes;
  else throw new Error("the script returned " + (typeof r === "object" ? "something that is no list of notes" : "a " + typeof r) + ". Return the notes (a list like the one notes() gives), or nothing");
  for (var i = 0; i < list.length; i++)
    if (!__isNote(list[i])) throw new Error("entry " + (i + 1) + " of what the script returned is not a note. A note is written { onset, mc, dur, vel }");
  return JSON.stringify(list);
}

// Where an error says it happened: the lines of a script are counted from where its text begins.
function __place(e) {
  var stack = String((e && e.stack) || ""), m = /:(\d+)(?::\d+)?\)?\s*$/m.exec(stack);
  return { line: (e && typeof e.lineNumber === "number") ? e.lineNumber : 0, stackLine: m ? parseInt(m[1], 10) : 0, stack: stack };
}
var __probeRun = (function () { try { new Function("throw new Error('probe')")(); } catch (e) { return __place(e); } return { line: 0, stackLine: 0, stack: "" }; })();
var __probeRead = (function () { try { new Function("\n\n@"); } catch (e) { return __place(e); } return { line: 0, stackLine: 0, stack: "" }; })();
function __failed(e, reading) {
  var p = __place(e), line = 0;
  if (reading) line = p.line > 0 && __probeRead.line > 0 ? p.line - (__probeRead.line - 3) : 0;
  else line = p.stackLine > 0 && __probeRun.stackLine > 0 ? p.stackLine - (__probeRun.stackLine - 1) : 0;
  return JSON.stringify({ ok: false, error: String(e && e.message !== undefined ? e.message : e), name: String((e && e.name) || ""), line: line, reading: !!reading, stack: p.stack });
}
function __run(source, isExpression) {
  var f, r;
  try { f = new Function(source); } catch (e) { return __failed(e, true); }
  try { r = f(); return JSON.stringify(isExpression ? { ok: true, value: __fmt(r) } : { ok: true, result: __result(r) }); }
  catch (e) { return __failed(e, false); }
}
)JS";
}

void Engine::stop()
{
    stopAsked = true;
    const std::lock_guard<std::mutex> lock (guard);
    if (running != nullptr) running->stop();
}

void Engine::run (Run& run)
{
    run.ok = false;
    run.stopped = false;
    run.error = {};
    run.errorLine = 0;
    run.result = {};
    run.value = {};
    run.posted.clear();
    const double started = juce::Time::getMillisecondCounterHiRes();
    const double limit = juce::jlimit (0.05, 3600.0, run.limitSeconds);
    auto sayStopped = [&]
    {
        run.stopped = true;
        run.error = stopAsked ? juce::String ("The script was stopped.")
                              : "The script ran longer than " + juce::String (limit, limit < 10.0 ? 1 : 0) + " s and was stopped. Nothing was changed.";
    };

    {
        juce::JavascriptEngine engine;
        engine.maximumExecutionTime = juce::RelativeTime::seconds (limit);
        juce::DynamicObject::Ptr native = new juce::DynamicObject();
        native->setMethod ("post", [this, &run] (const juce::var::NativeFunctionArgs& args) -> juce::var
        {
            const auto line = args.numArguments > 0 ? args.arguments[0].toString() : juce::String();
            if (run.posted.size() < mostPosted)
            {
                run.posted.add (line);
                if (onPost) onPost (line);
            }
            else if (run.posted.size() == mostPosted)
            {
                run.posted.add ("(more lines were posted; these are the first " + juce::String (mostPosted) + ")");
                if (onPost) onPost (run.posted[run.posted.size() - 1]);
            }
            return juce::var();
        });
        engine.registerNativeObject ("__maket", native.get());

        const auto input = run.input.trim().isNotEmpty() ? run.input : juce::String ("{\"notes\":[],\"roll\":{}}");
        auto ready = engine.execute (prelude);
        if (ready.wasOk()) ready = engine.execute ("var __in = " + input + ";\nvar roll = __in.roll;\nseed(" + juce::String (run.seed) + ");");
        if (ready.failed())
        {
            run.error = "Maket could not make the script ready: " + ready.getErrorMessage();
        }
        else if (stopAsked)
        {
            sayStopped();
        }
        else
        {
            // (An expression is one value: "notes().length" is run as "return (notes().length);".)
            const auto source = run.expression ? "return (" + run.source.trim().trimCharactersAtEnd (";") + "\n);" : run.source;
            const auto call = "__run(" + juce::JSON::toString (juce::var (source), true) + ", " + (run.expression ? "true" : "false") + ")";
            { const std::lock_guard<std::mutex> lock (guard); running = &engine; }
            if (stopAsked) engine.stop();
            juce::Result problem = juce::Result::ok();
            const auto answer = engine.evaluate (call, &problem);
            { const std::lock_guard<std::mutex> lock (guard); running = nullptr; }
            run.seconds = (juce::Time::getMillisecondCounterHiRes() - started) / 1000.0;

            juce::var parsed;
            if (problem.failed() || ! answer.isString() || juce::JSON::parse (answer.toString(), parsed).failed() || ! parsed.isObject())
            {
                // The engine itself gave up: stopped by hand, or by the limit; or something it could not say otherwise.
                if (stopAsked || run.seconds >= limit - 0.02 || problem.getErrorMessage().containsIgnoreCase ("interrupt")) sayStopped();
                else run.error = problem.failed() ? problem.getErrorMessage() : juce::String ("The script gave no answer.");
            }
            else if (! (bool) parsed.getProperty ("ok", false))
            {
                const auto name = parsed.getProperty ("name", "").toString();
                auto message = parsed.getProperty ("error", "").toString();
                run.errorLine = juce::jmax (0, (int) parsed.getProperty ("line", 0));
                if (run.expression) run.errorLine = 0;
                const int lines = juce::StringArray::fromLines (run.source).size();
                if (run.errorLine > juce::jmax (1, lines)) run.errorLine = 0;        // (not a line of the script itself)
                if (name.isNotEmpty() && name != "Error") message = name + ": " + message;
                run.error = (run.errorLine > 0 ? "Line " + juce::String (run.errorLine) + ": " : juce::String()) + message + (message.endsWithChar ('.') ? "" : ".");
            }
            else
            {
                run.ok = true;
                run.result = parsed.getProperty ("result", "").toString();
                run.value = parsed.getProperty ("value", "").toString();
            }
        }
    }
    run.seconds = (juce::Time::getMillisecondCounterHiRes() - started) / 1000.0;
}

// --- What the script gave back -------------------------------------------------------------------

namespace
{
    bool isNumber (const juce::var& v)      { return (v.isDouble() || v.isInt() || v.isInt64()) && std::isfinite ((double) v); }

    /** The same, with the little a number loses on its way through the script's text and back. */
    bool near (const juce::var& a, const juce::var& b)
    {
        if (isNumber (a) && isNumber (b))
        {
            const double x = (double) a, y = (double) b;
            return std::abs (x - y) <= 1.0e-9 * (1.0 + std::abs (x) + std::abs (y));
        }
        if (a.isArray() && b.isArray())
        {
            if (a.size() != b.size()) return false;
            for (int i = 0; i < a.size(); ++i)
                if (! near (a[i], b[i])) return false;
            return true;
        }
        if (a.getDynamicObject() != nullptr && b.getDynamicObject() != nullptr)
        {
            const auto& pa = a.getDynamicObject()->getProperties();
            const auto& pb = b.getDynamicObject()->getProperties();
            if (pa.size() != pb.size()) return false;
            for (const auto& p : pa)
                if (! pb.contains (p.name) || ! near (p.value, pb[p.name])) return false;
            return true;
        }
        if (a.isString() && b.isString()) return a.toString() == b.toString();
        if (a.isBool() && b.isBool()) return (bool) a == (bool) b;
        return (a.isVoid() || a.isUndefined()) && (b.isVoid() || b.isUndefined());
    }

    bool has (const juce::var& object, const char* name)
    {
        return object.getDynamicObject() != nullptr && object.getDynamicObject()->hasProperty (name);
    }

    /** Text into a slot of a note that stands in no roll: the roll's own way of reading it, on a roll of one note. */
    bool setText (const Roll& roll, Note& note, int slot, const juce::String& kind, const juce::String& text, juce::String& problem)
    {
        Roll one;
        one.slotInfo = roll.slotInfo;
        one.voices.resize (1);
        one.voices[0].chords.resize (1);
        one.voices[0].chords[0].notes.push_back (note);
        one.voices[0].chords[0].notes[0].flags &= ~flagLocked;
        bool changed = false;
        const auto result = slots::setContent (one, { NoteRef { 0, 0, 0 } }, slot, kind, text, changed);
        if (result.failed()) { problem = result.getErrorMessage(); return false; }
        const int flags = note.flags;
        note = one.voices[0].chords[0].notes[0];
        note.flags = flags;
        return true;
    }

    /** The points of a glide as a script wrote them: none, or at least two, the first at the head and the last at
        the tail. A glide that does not begin at the note's own pitch moves that pitch (`lift`, in cents). */
    bool glideFrom (const juce::var& written, std::vector<Breakpoint>& points, double& lift)
    {
        points.clear();
        lift = 0.0;
        if (! written.isArray()) return written.isVoid() || written.isUndefined();
        for (int i = 0; i < written.size(); ++i)
        {
            const auto& one = written[i];
            if (! one.isArray() || one.size() < 2 || ! isNumber (one[0]) || ! isNumber (one[1])) return false;
            Breakpoint b;
            b.position = juce::jlimit (0.0, 1.0, (double) one[0]);
            b.cents = (double) one[1];
            b.slope = one.size() > 2 && isNumber (one[2]) ? juce::jlimit (-1.0, 1.0, (double) one[2]) : 0.0;
            points.push_back (b);
        }
        if (points.size() == 1) points.clear();        // (one point is no glide)
        if (points.empty()) return true;
        std::stable_sort (points.begin(), points.end(), [] (const Breakpoint& a, const Breakpoint& b) { return a.position < b.position; });
        points.front().position = 0.0;
        points.front().slope = 0.0;
        points.back().position = 1.0;
        lift = points.front().cents;
        for (auto& b : points) b.cents -= lift;
        return true;
    }

    /** One returned note, read. */
    struct Back
    {
        int id = -1;                // the given note it comes from; -1: a new note
        int voice = 0;
        double onset = 0.0;
        int chordKey = -1;
        Note note;
        bool changed = false;       // (for one with an id) it is not the note it was
    };

    bool sameGlide (const std::vector<Breakpoint>& a, const std::vector<Breakpoint>& b)
    {
        if (a.size() != b.size()) return false;
        for (size_t i = 0; i < a.size(); ++i)
            if (std::abs (a[i].position - b[i].position) > 1.0e-9 || std::abs (a[i].cents - b[i].cents) > 1.0e-9 || std::abs (a[i].slope - b[i].slope) > 1.0e-9) return false;
        return true;
    }
}

juce::String Outcome::inWords() const
{
    juce::StringArray parts;
    auto notesWord = [] (int n) { return juce::String (n) + (n == 1 ? " note" : " notes"); };
    if (problem.isNotEmpty()) parts.add (problem);
    if (changed > 0) parts.add (notesWord (changed) + " changed");
    if (made > 0) parts.add (juce::String (made) + " new");
    if (gone > 0) parts.add (juce::String (gone) + " taken out");
    if (same > 0) parts.add (juce::String (same) + (same == 1 ? " came out as it was" : " came out as they were"));
    if (leftOut > 0) parts.add (juce::String (leftOut) + (leftOut == 1 ? " returned note was left out" : " returned notes were left out"));
    if (locked > 0) parts.add (juce::String (locked) + (locked == 1 ? " is locked and was not handed over" : " are locked and were not handed over"));
    for (const auto& remark : remarks) parts.add (remark);
    return parts.joinIntoString ("; ");
}

Outcome apply (Roll& roll, std::set<NoteRef>& notes, const juce::String& resultJson, const Reading& reading)
{
    Outcome outcome;
    const auto all = handed (roll, notes, &outcome.locked);
    outcome.given = (int) all.size();

    juce::var parsed;
    if (resultJson.trim().isEmpty()) { outcome.same = outcome.given; return outcome; }
    if (juce::JSON::parse (resultJson, parsed).failed() || ! parsed.isArray())
    {
        outcome.problem = "what the script returned could not be read";
        return outcome;
    }

    // The given notes as they are, and as the script was shown them.
    std::vector<Note> originals;
    std::vector<juce::var> shown;
    for (size_t i = 0; i < all.size(); ++i)
    {
        const auto& note = roll.voices[(size_t) all[i].ref.voice].chords[(size_t) all[i].ref.chord].notes[(size_t) all[i].ref.note];
        originals.push_back (note);
        shown.push_back (noteGiven (roll, reading, (int) i, all[i].chordKey, all[i].ref.voice, all[i].onset, note));
    }

    juce::StringArray why;      // why notes were left out, each reason once
    auto leaveOut = [&] (const juce::String& reason) { ++outcome.leftOut; why.addIfNotAlreadyThere (reason); };
    juce::StringArray slotTrouble;

    std::vector<Back> back;
    std::vector<int> timesBack (all.size(), 0);
    for (int i = 0; i < parsed.size(); ++i)
    {
        const auto& written = parsed[i];
        if (written.getDynamicObject() == nullptr) { leaveOut ("not a note"); continue; }
        Back one;
        const auto idGiven = written.getProperty ("id", juce::var());
        if (isNumber (idGiven) && (int) idGiven >= 0 && (int) idGiven < (int) all.size() && std::abs ((double) idGiven - std::round ((double) idGiven)) < 1.0e-9) one.id = (int) idGiven;
        const juce::var was = one.id >= 0 ? shown[(size_t) one.id] : juce::var();
        const Note* original = one.id >= 0 ? &originals[(size_t) one.id] : nullptr;
        if (original != nullptr) one.note = *original;

        // Where it stands.
        const int homeVoice = one.id >= 0 ? all[(size_t) one.id].ref.voice : (all.empty() ? 0 : all.front().ref.voice);
        const auto voiceGiven = written.getProperty ("voice", juce::var());
        if (voiceGiven.isVoid() || voiceGiven.isUndefined()) one.voice = homeVoice;
        else if (isNumber (voiceGiven) && (int) std::round ((double) voiceGiven) >= 0 && (int) std::round ((double) voiceGiven) < (int) roll.voices.size()) one.voice = (int) std::round ((double) voiceGiven);
        else { leaveOut ("a voice the roll does not have"); continue; }
        if (roll.voices[(size_t) one.voice].flags & flagLocked) { leaveOut ("its voice is locked"); continue; }

        const auto onsetGiven = written.getProperty ("onset", juce::var());
        if (onsetGiven.isVoid() || onsetGiven.isUndefined()) one.onset = one.id >= 0 ? all[(size_t) one.id].onset : 0.0;
        else if (isNumber (onsetGiven) && (double) onsetGiven >= 0.0) one.onset = (double) onsetGiven;
        else { leaveOut ("an onset before 0 or no number"); continue; }

        const auto chordGiven = written.getProperty ("chord", juce::var());
        if (isNumber (chordGiven)) one.chordKey = (int) std::round ((double) chordGiven);
        else if (one.id >= 0 && ! has (written, "chord")) one.chordKey = all[(size_t) one.id].chordKey;

        // What it is.
        const auto mc = written.getProperty ("mc", juce::var());
        if (has (written, "mc") || original == nullptr)
        {
            if (! isNumber (mc) || (double) mc < 0.0 || (double) mc > 12700.0) { leaveOut ("a pitch outside 0 to 12700 or no number"); continue; }
            if (original == nullptr || ! near (mc, was.getProperty ("mc", juce::var())))
            {
                one.note.cents = (double) mc;
                one.note.pitchName.clear();
                one.changed = true;
            }
        }
        const auto dur = written.getProperty ("dur", juce::var());
        if (has (written, "dur"))
        {
            if (! isNumber (dur) || (double) dur < 1.0) { leaveOut ("a length under 1 ms or no number"); continue; }
            if (original == nullptr || ! near (dur, was.getProperty ("dur", juce::var()))) { one.note.duration = (double) dur; one.changed = true; }
        }
        else if (original == nullptr) one.note.duration = 1000.0;
        const auto vel = written.getProperty ("vel", juce::var());
        if (has (written, "vel"))
        {
            if (! isNumber (vel)) { leaveOut ("a velocity that is no number"); continue; }
            const int velocity = juce::jlimit (0, 127, juce::roundToInt ((double) vel));
            if (original == nullptr || velocity != original->velocity) { one.note.velocity = velocity; one.changed = true; }
        }
        else if (original == nullptr) one.note.velocity = 100;

        // Its glide.
        if (has (written, "glide") && (original == nullptr || ! near (written.getProperty ("glide", juce::var()), was.getProperty ("glide", juce::var()))))
        {
            std::vector<Breakpoint> points;
            double lift = 0.0;
            if (! glideFrom (written.getProperty ("glide", juce::var()), points, lift)) { leaveOut ("a glide that is no list of points [position, cents, bend]"); continue; }
            if (! sameGlide (points, one.note.breakpoints) || std::abs (lift) > 1.0e-9)
            {
                one.note.breakpoints = points;
                if (std::abs (lift) > 1.0e-9) { one.note.cents = juce::jlimit (0.0, 12700.0, one.note.cents + lift); one.note.pitchName.clear(); }
                one.changed = true;
            }
        }

        // Its sound and its other slots. (The curves are read for the length the note has now.)
        if (has (written, "sound") && isSound (roll, 1, one.note.duration))
        {
            const auto sound = written.getProperty ("sound", juce::var());
            const auto name = sound.isVoid() || sound.isUndefined() ? juce::String() : sound.toString().trim();
            if (name != slots::contentText (one.note, 1, "text"))
            {
                juce::String problem;
                if (setText (roll, one.note, 1, "text", name, problem)) one.changed = true;
                else slotTrouble.addIfNotAlreadyThere ("slot 1: " + problem);
            }
        }
        // A script sees a curve from 0 to 1 along the note: when it changes the note's length, the curves go along,
        // also those it did not touch (Maket keeps their times in ms).
        const bool lengthChanged = original != nullptr && std::abs (one.note.duration - original->duration) > 1.0e-9;
        const auto slotsWritten = has (written, "slots") ? written.getProperty ("slots", juce::var())
                                                         : (lengthChanged ? was.getProperty ("slots", juce::var()) : juce::var());
        if (const auto* held = slotsWritten.getDynamicObject())
        {
            const auto before = was.getProperty ("slots", juce::var());
            // What the script took out of `slots` is emptied.
            if (const auto* wasHeld = before.getDynamicObject())
                for (const auto& p : wasHeld->getProperties())
                    if (! held->hasProperty (p.name))
                    {
                        const int number = p.name.toString().getIntValue();
                        one.note.slots.erase (std::remove_if (one.note.slots.begin(), one.note.slots.end(), [number] (const SlotValue& s) { return s.number == number; }), one.note.slots.end());
                        one.changed = true;
                    }
            for (const auto& p : held->getProperties())
            {
                const int number = p.name.toString().getIntValue();
                if (number < 1 || number > 30 || ! p.name.toString().containsOnly ("0123456789")) { slotTrouble.addIfNotAlreadyThere ("\"" + p.name.toString() + "\" is no slot number"); continue; }
                if (isSound (roll, number, one.note.duration)) { slotTrouble.addIfNotAlreadyThere ("slot 1 is the note's `sound`"); continue; }
                curves::Frame frame;
                const bool isCurve = isCurveSlot (roll, number, one.note.duration, &frame);
                if (original != nullptr && near (p.value, before.getProperty (p.name, juce::var())) && ! (lengthChanged && isCurve)) continue;      // as it was
                if (isCurve)
                {
                    if (! p.value.isArray()) { slotTrouble.addIfNotAlreadyThere ("slot " + juce::String (number) + " holds a curve: a list of points [x, y, bend]"); continue; }
                    const auto unit = unitFor (roll, reading, one.voice, number);
                    std::vector<curves::Point> points;
                    bool readable = true;
                    for (int k = 0; k < p.value.size(); ++k)
                    {
                        const auto& point = p.value[k];
                        if (! point.isArray() || point.size() < 2 || ! isNumber (point[0]) || ! isNumber (point[1])) { readable = false; break; }
                        const double x = juce::jlimit (0.0, 1.0, (double) point[0]);
                        points.push_back ({ frame.fromMs (x * one.note.duration, one.note.duration), slots::keptValue (frame, unit, (double) point[1]),
                                            point.size() > 2 && isNumber (point[2]) ? juce::jlimit (-1.0, 1.0, (double) point[2]) : 0.0 });
                    }
                    if (! readable) { slotTrouble.addIfNotAlreadyThere ("slot " + juce::String (number) + ": a point is written [x, y, bend]"); continue; }
                    std::stable_sort (points.begin(), points.end(), [] (const curves::Point& a, const curves::Point& b) { return a.x < b.x; });
                    curves::setPoints (one.note, number, points);
                    one.changed = true;
                }
                else
                {
                    if (p.value.isArray() || p.value.getDynamicObject() != nullptr) { slotTrouble.addIfNotAlreadyThere ("slot " + juce::String (number) + " holds no curve: its content is text"); continue; }
                    const auto text = p.value.isVoid() || p.value.isUndefined() ? juce::String() : p.value.toString();
                    juce::String problem;
                    if (setText (roll, one.note, number, kindOf (roll, number), text, problem)) one.changed = true;
                    else slotTrouble.addIfNotAlreadyThere ("slot " + juce::String (number) + ": " + problem);
                }
            }
        }

        if (one.id >= 0)
        {
            // The first that comes back with an id is that note going on; a second one is a new note made from it.
            const bool first = timesBack[(size_t) one.id]++ == 0;
            const bool moved = one.voice != all[(size_t) one.id].ref.voice || std::abs (one.onset - all[(size_t) one.id].onset) > 1.0e-9
                               || one.chordKey != all[(size_t) one.id].chordKey;
            if (! first) { ++outcome.made; one.changed = true; }
            else if (one.changed || moved) { ++outcome.changed; one.changed = true; }
            else ++outcome.same;
        }
        else { ++outcome.made; one.changed = true; }
        back.push_back (std::move (one));
    }
    for (const int times : timesBack)
        if (times == 0) ++outcome.gone;
    if (! why.isEmpty()) outcome.remarks.add ("left out for: " + why.joinIntoString (", "));
    for (const auto& trouble : slotTrouble) outcome.remarks.add (trouble);
    if (! outcome.anything()) return outcome;

    // Into the roll. A chord keeps the notes that were not handed over, in their places; a returned note that keeps
    // its chord and that chord's onset stands where the note it comes from stood; every other one goes to a chord of
    // its own onset, those with the same chord number together.
    std::vector<bool> placed (back.size(), false);
    std::map<int, Chord> emptyChords;
    for (const auto& one : all)
        if (emptyChords.count (one.chordKey) == 0)
            emptyChords[one.chordKey] = roll.voices[(size_t) one.ref.voice].chords[(size_t) one.ref.chord].withoutNotes();
    for (int v = 0; v < (int) roll.voices.size(); ++v)
    {
        auto& voice = roll.voices[(size_t) v];
        std::vector<Chord> chords;
        for (int c = 0; c < (int) voice.chords.size(); ++c)
        {
            auto& chord = voice.chords[(size_t) c];
            int key = -1;
            std::vector<int> idOfNote (chord.notes.size(), -1);
            for (size_t i = 0; i < all.size(); ++i)
                if (all[i].ref.voice == v && all[i].ref.chord == c) { key = all[i].chordKey; idOfNote[(size_t) all[i].ref.note] = (int) i; }
            if (key < 0) { chords.push_back (std::move (chord)); continue; }

            auto atHome = [&] (const Back& b) { return b.voice == v && b.chordKey == key && std::abs (b.onset - chord.onset) < 1.0e-9; };
            std::vector<Note> now;
            for (size_t n = 0; n < chord.notes.size(); ++n)
            {
                if (idOfNote[n] < 0) { now.push_back (chord.notes[n]); continue; }       // (not handed over: it stays)
                for (size_t b = 0; b < back.size(); ++b)
                    if (! placed[b] && back[b].id == idOfNote[n] && atHome (back[b]))
                    {
                        placed[b] = true;
                        now.push_back (back[b].note);
                        now.back().flags |= flagMark;
                    }
            }
            for (size_t b = 0; b < back.size(); ++b)
                if (! placed[b] && atHome (back[b]))
                {
                    placed[b] = true;
                    now.push_back (back[b].note);
                    now.back().flags |= flagMark;
                }
            if (now.empty()) continue;      // (every note of it went elsewhere, or was taken out)
            chord.notes = std::move (now);
            chords.push_back (std::move (chord));
        }
        voice.chords = std::move (chords);
    }
    // The chords the others make: by voice, onset and chord number, in the order they were returned. One that
    // keeps the number of a chord it was given takes along what belongs to that chord (its name).
    for (size_t b = 0; b < back.size(); ++b)
    {
        if (placed[b]) continue;
        Chord chord;
        if (const auto found = emptyChords.find (back[b].chordKey); found != emptyChords.end()) chord = found->second;
        chord.onset = back[b].onset;
        for (size_t other = b; other < back.size(); ++other)
            if (! placed[other] && back[other].voice == back[b].voice && back[other].chordKey == back[b].chordKey && std::abs (back[other].onset - back[b].onset) < 1.0e-9)
            {
                placed[other] = true;
                chord.notes.push_back (back[other].note);
                chord.notes.back().flags |= flagMark;
            }
        roll.voices[(size_t) back[b].voice].chords.push_back (std::move (chord));
    }
    for (auto& voice : roll.voices)
        std::stable_sort (voice.chords.begin(), voice.chords.end(), [] (const Chord& a, const Chord& b) { return a.onset < b.onset; });

    notes.clear();
    for (int v = 0; v < (int) roll.voices.size(); ++v)
        for (int c = 0; c < (int) roll.voices[(size_t) v].chords.size(); ++c)
        {
            auto& chord = roll.voices[(size_t) v].chords[(size_t) c];
            for (int n = 0; n < (int) chord.notes.size(); ++n)
                if (chord.notes[(size_t) n].flags & flagMark)
                {
                    chord.notes[(size_t) n].flags &= ~flagMark;
                    notes.insert ({ v, c, n });
                }
        }
    return outcome;
}

// --- The saved scripts ---------------------------------------------------------------------------

namespace
{
    struct Example { const char* name; const char* source; };

    const std::vector<Example>& allExamples()
    {
        static const std::vector<Example> all =
        {
            { "Example - the values of a curve backwards",
R"JS(// The values of the curve in a slot in reverse order; every point stays at its time.
// (The bell script "y-axis retrograde" of the ScAst slot editor; the same as the command
// "Reverse the Values".)
const slot = 2;         // which slot

return mapNotes(n => {
  const curve = n.slots[slot];
  if (!curve) return;                         // a note without a curve there stays as it is
  const values = curve.map(p => p[1]).reverse();
  curve.forEach((p, i) => { p[1] = values[i]; });
});
)JS" },
            { "Example - a curve backwards in time",
R"JS(// The whole curve of a slot backwards in time: values, spacing and the bend of every line.
// (The bell script "full retrograde" of the ScAst slot editor; the same as the command
// "Play the Curve Backwards".)
const slot = 2;         // which slot

return mapNotes(n => {
  const curve = n.slots[slot];
  if (!curve) return;
  // A point is [x, y, bend]: x from 0 to 1 along the note, and the bend belongs to the line
  // that leads to the point. Backwards, that line leads to the point before it, bent the other way.
  const last = curve.length - 1;
  n.slots[slot] = curve.map((p, i) => {
    const from = curve[last - i];
    const bend = i === 0 ? 0 : -curve[last - i + 1][2];
    return [1 - from[0], from[1], bend];
  });
});
)JS" },
            { "Example - every second note an octave lower",
R"JS(// Every second of the selected notes an octave lower and a little softer.
// A note is { voice, onset, mc, dur, vel, sound, glide, slots }: times in ms, mc in midicents.
return mapNotes((n, i) => {
  if (i % 2 === 1) {
    n.mc -= 1200;
    n.vel = n.vel * 0.8;
  }
});
)JS" }
        };
        return all;
    }
}

juce::StringArray Shelf::examples()
{
    juce::StringArray names;
    for (const auto& example : allExamples()) names.add (example.name);
    return names;
}

juce::String Shelf::exampleSource (const juce::String& name)
{
    for (const auto& example : allExamples())
        if (name == example.name) return juce::String::fromUTF8 (example.source);
    return {};
}

juce::String Shelf::blank()
{
    return juce::String::fromUTF8 (
R"JS(// notes()        the selected notes, each { voice, onset, mc, dur, vel, sound, glide, slots }
// mapNotes(f)    calls f(note, index) on each of them; what f changes is what comes back
// roll           name, length, playhead, standardPitch, selection, voices, markers, curveB
// post(...)      writes a line in the console
// random(a, b), randInt(a, b)    chance, from the seed
//
// What the script returns stands in the place of the selected notes.

return mapNotes(n => {

});
)JS");
}

juce::String Shelf::legalName (const juce::String& typed)
{
    auto name = juce::File::createLegalFileName (typed.trim());
    while (name.endsWithIgnoreCase (".js")) name = name.dropLastCharacters (3).trim();
    return name.trimCharactersAtStart (".").trim();
}

juce::File Shelf::fileOf (const juce::String& name) const
{
    return folder.getChildFile (legalName (name) + ".js");
}

juce::StringArray Shelf::saved() const
{
    juce::StringArray names;
    if (folder.isDirectory())
        for (const auto& file : folder.findChildFiles (juce::File::findFiles | juce::File::ignoreHiddenFiles, false, "*.js"))
            names.add (file.getFileNameWithoutExtension());
    names.sortNatural();
    return names;
}

juce::String Shelf::sourceOf (const juce::String& name) const
{
    if (isSaved (name)) return fileOf (name).loadFileAsString();
    return exampleSource (name);
}

juce::Result Shelf::write (const juce::String& name, const juce::String& source) const
{
    const auto legal = legalName (name);
    if (legal.isEmpty()) return juce::Result::fail ("A script needs a name.");
    if (! folder.createDirectory().wasOk()) return juce::Result::fail ("The folder " + folder.getFullPathName() + " could not be made.");
    if (! fileOf (legal).replaceWithText (source, false, false, "\n")) return juce::Result::fail (fileOf (legal).getFileName() + " could not be written.");
    return juce::Result::ok();
}

} // namespace maket::script
