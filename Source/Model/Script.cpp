// Script.cpp — see Script.h.

#include "Script.h"
#include "VoiceEdit.h"
#include "../Formats/LlllText.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <regex>

namespace maket::script
{

// --- What the script is given ----------------------------------------------------------------

namespace
{
    constexpr int flagMark = 1 << 22;       // lives only inside apply()
    constexpr int flagRest = 1 << 25;       // lives only inside Engine::command(): the notes a script holds beside those it hands to a command (22 and 23 are the Edition commands' own marks)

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
        if (reading.frozen)
            if (const auto found = reading.keptUnits.find ({ voice, slot }); found != reading.keptUnits.end()) return found->second;
        return reading.unitOf ? reading.unitOf (voice, slot) : slots::unitOf (roll, voice, reading.plan, slot);
    }

    /** The slot the roll keeps its dynamics in (0: none). */
    int dynamicsSlot (const Roll& roll)
    {
        for (const auto& info : roll.slotInfo)
            if (info.type == "dynamics") return info.number;
        return 0;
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

void Reading::freeze (const Roll& roll)
{
    keptSounds.clear();
    keptSoundKinds.clear();
    keptUnits.clear();
    for (int v = 0; v < (int) roll.voices.size(); ++v)
    {
        keptSounds.push_back (soundsOf ? soundsOf (v) : juce::StringArray());
        keptSoundKinds.push_back (soundKindOf ? soundKindOf (v) : juce::String ("text"));
        for (int slot = 1; slot <= 30; ++slot)
            keptUnits[{ v, slot }] = unitOf ? unitOf (v, slot) : slots::unitOf (roll, v, plan, slot);
    }
    soundsOf = nullptr;
    soundKindOf = nullptr;
    unitOf = nullptr;
    frozen = true;
}

juce::StringArray Reading::sounds (int voice) const
{
    if (frozen) return voice >= 0 && voice < (int) keptSounds.size() ? keptSounds[(size_t) voice] : juce::StringArray();
    return soundsOf ? soundsOf (voice) : juce::StringArray();
}

juce::String Reading::soundKind (int voice) const
{
    if (frozen) return voice >= 0 && voice < (int) keptSoundKinds.size() ? keptSoundKinds[(size_t) voice] : juce::String ("text");
    return soundKindOf ? soundKindOf (voice) : juce::String ("text");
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
        for (const auto& name : reading.sounds (v)) sounds.add (name);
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

    // Stage 9f.2: what was copied last, for `clipboard()`.
    juce::Array<juce::var> copied;
    for (const auto& c : reading.clipboard)
    {
        auto* one = new juce::DynamicObject();
        one->setProperty ("voice", c.voice);
        one->setProperty ("onset", c.onset);
        one->setProperty ("mc", c.mc);
        one->setProperty ("dur", c.dur);
        one->setProperty ("vel", c.vel);
        copied.add (juce::var (one));
    }
    root->setProperty ("clipboard", juce::var (copied));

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
function __isVoice(x) { return !!x && typeof x === "object" && !Array.isArray(x) && Array.isArray(x.notes); }
// What a script may return, as Mikrolab reads it: notes, a voice (what chordSeq gives), voices, or midicents.
// Gives { notes, parts }: the notes in one list; those of a returned voice carry `part`, its number in `parts`.
function __normal(r) {
  if (r === undefined || r === null) return null;
  var voices = null, list = null, i;
  if (typeof r === "object" && !Array.isArray(r) && Array.isArray(r.voices)) voices = r.voices;
  else if (__isVoice(r)) voices = [r];
  else if (__isNote(r)) list = [r];
  else if (typeof r === "number") voices = [chordSeq({ mc: [r] })];
  else if (Array.isArray(r)) {
    if (r.length === 0) list = [];
    else if (r.every(__isVoice)) voices = r;
    else if (r.every(__isNote)) list = r;
    else if (r.every(function (x) { return typeof x === "number" || Array.isArray(x); })) voices = [chordSeq({ mc: r })];
    else {
      for (i = 0; i < r.length; i++)
        if (!__isNote(r[i]) && !__isVoice(r[i])) throw new Error("entry " + (i + 1) + " of what the script returned is not a note. A note is written { onset, mc, dur, vel }");
      throw new Error("the script returned notes and voices mixed. Return a list of notes, or a list of voices");
    }
  }
  else throw new Error("the script returned " + (typeof r === "object" ? "something that is no list of notes" : "a " + typeof r) + ". Return the notes (a list like the one notes() gives), a voice (what chordSeq gives), or nothing");
  var out = [], parts = [], used = false;
  function take(n, k) {
    if (!__isNote(n)) throw new Error("a voice the script returned holds something that is not a note. A note is written { onset, mc, dur, vel }");
    var c = Object.assign({}, n);
    if (k >= 0 && c.voice === undefined && c.id === undefined) { c.part = k; used = true; }
    if (c.dyn !== undefined) c.dyn = __dynOut(c.dyn);
    out.push(c);
  }
  if (voices) voices.forEach(function (v) {
    var k = parts.length;
    parts.push({ name: typeof v.name === "string" ? v.name : "", clef: typeof v.clef === "string" ? v.clef : "", instrument: typeof v.instrument === "string" ? v.instrument : "" });
    v.notes.forEach(function (n) { take(n, k); });
  });
  else list.forEach(function (n) { take(n, -1); });
  return { notes: out, parts: used ? parts : [] };
}

// Where an error says it happened: the lines of a script are counted from where its text begins. A script's own
// frames carry the file name the engine gives to text made into a function; what Maket adds carries none.
function __firstLine(stack, file) {
  var lines = String(stack || "").split("\n");
  for (var i = 0; i < lines.length; i++) {
    var m = /\(([^():]*):(\d+)(?::\d+)?\)\s*$/.exec(lines[i]);
    if (m && (file === null || m[1] === file)) return { file: m[1], line: parseInt(m[2], 10) };
  }
  return { file: "", line: 0 };
}
var __probeRun = (function () { try { new Function("throw new Error('probe')")(); } catch (e) { return __firstLine(e && e.stack, null); } return { file: "", line: 0 }; })();
var __probeRead = (function () { try { new Function("\n\n@"); } catch (e) { return (e && typeof e.lineNumber === "number") ? e.lineNumber : 0; } return 0; })();
function __failed(e, reading) {
  var line = 0, stack = String((e && e.stack) || "");
  if (reading) { var l = (e && typeof e.lineNumber === "number") ? e.lineNumber : 0; line = l > 0 && __probeRead > 0 ? l - (__probeRead - 3) : 0; }
  else { var p = __firstLine(stack, __probeRun.file); line = p.line > 0 && __probeRun.line > 0 ? p.line - (__probeRun.line - 1) : 0; }
  return JSON.stringify({ ok: false, error: String(e && e.message !== undefined ? e.message : e), name: String((e && e.name) || ""), line: line, reading: !!reading, stack: stack });
}
// Stage 15f: a run that stops. A prepared script asks at the beginning of a line whether it stops there; `get`
// reads a name where the line stands.
var __sa = false, __sp = {}, __names = [];
function __brief(v) {
  var t;
  if (typeof v === "string") return JSON.stringify(v.length > 200 ? v.slice(0, 200) + "..." : v);
  t = __fmt(v);
  if (t.length > 160) t = t.slice(0, 160) + " ...";
  return (Array.isArray(v) && v.length > 3 ? "(" + v.length + ") " : "") + t;
}
function __at(line, get) {
  var vals = [], i, v, a;
  // (The names declared last come first: they are the nearest to the line.)
  for (i = __names.length - 1; i >= 0; i--) {
    try { v = get(__names[i]); } catch (e) { continue; }
    if (typeof v === "function") continue;
    vals.push([__names[i], __brief(v)]);
  }
  a = __maket.stopped(line, JSON.stringify(vals));
  __sa = (a === 1);
  if (a === 2) throw new Error("The script was stopped.");
}
function __reads(source) { try { new Function(source); return ""; } catch (e) { return String(e && e.message !== undefined ? e.message : e); } }
function __run(source, isExpression) {
  var f, r, n;
  try { f = new Function(source); } catch (e) { return __failed(e, true); }
  try { r = f(); } catch (e) { return __failed(e, false); }
  try {
    if (isExpression) return JSON.stringify({ ok: true, value: __fmt(r) });
    if (r === undefined) r = __outValue;
    n = __normal(r);
    return JSON.stringify(n === null ? { ok: true, result: "", parts: "" } : { ok: true, result: JSON.stringify(n.notes), parts: n.parts.length ? JSON.stringify(n.parts) : "" });
  } catch (e) { return JSON.stringify({ ok: false, error: String(e && e.message !== undefined ? e.message : e), name: String((e && e.name) || ""), line: 0, reading: false, stack: "" }); }
}

// Stage 9f.2: Edition commands on the notes the script holds; a value the panel shows a field for.
function __held(list) { return list === undefined ? "" : JSON.stringify(__normal(list).notes); }
function __after(answer) {
  var o = JSON.parse(answer);
  if (o.error) throw new Error(o.error);
  __in.notes = o.input.notes;
  roll.length = o.input.roll.length;
  roll.selection = o.input.roll.selection;
  roll.markers = o.input.roll.markers;
  // (What comes back is what the command worked on; notes() gives everything the script holds.)
  var all = notes();
  return Array.isArray(o.worked) ? o.worked.map(function (i) { return all[i]; }) : all;
}
function edition(name, settings, list) {
  if (Array.isArray(settings) && list === undefined) { list = settings; settings = {}; }
  return __after(__maket.edition(String(name), JSON.stringify(settings || {}), __held(list)));
}
function preset(a, b, list) {
  if (typeof b !== "string") { list = b; b = a; a = ""; }
  return __after(__maket.preset(String(a), String(b), __held(list)));
}
function setting(name, standard) {
  var kept = __in.settings;
  if (kept && Object.prototype.hasOwnProperty.call(kept, name)) {
    if (typeof standard === "number") { var x = parseFloat(String(kept[name]).replace(",", ".")); return isFinite(x) ? x : standard; }
    return String(kept[name]);
  }
  return standard;
}
var __outValue;
function out(x) { __outValue = x; return x; }
)JS";

    /** Mikrolab's functions (see Script.h for where they come from and what differs). */
    const char* mikrolab = R"JS(
var __isArr = Array.isArray;
function __deep(x, f) { return __isArr(x) ? x.map(function (y) { return __deep(y, f); }) : f(x); }
function __flatNums(x) { return (__isArr(x) ? x.flat(Infinity) : [x]).filter(function (v) { return typeof v === "number" && isFinite(v); }); }
function __lastOr(list, i, def) {
  if (!__isArr(list)) return list === undefined || list === null ? def : list;
  if (!list.length) return def;
  return list[Math.min(i, list.length - 1)];
}
function __a4() { var p = (typeof roll === "object" && roll) ? roll.standardPitch : 0; return typeof p === "number" && p > 0 ? p : 440; }
function __mcToF1(m) { return __a4() * Math.pow(2, (m - 6900) / 1200); }
function __fToMc1(f) { return 6900 + 1200 * Math.log2(f / __a4()); }
var __PCN = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"];
function __r2(x) { return Math.round(x * 100) / 100; }
function __r3(x) { return Math.round(x * 1000) / 1000; }

// Dynamics: levels 0..11 = ppppp..fffff; an envelope is [[pos 0..1, level], ...].
var __DYN = ["ppppp", "pppp", "ppp", "pp", "p", "mp", "mf", "f", "ff", "fff", "ffff", "fffff"];
function __clampL(l) { return Math.max(0, Math.min(11, l)); }
function levelToVel(l) { return Math.round(4 + (__clampL(l) * 123) / 11); }
function velToLevel(v) { return __clampL(((Number(v) - 4) * 11) / 123); }
function dynLevel(x) {
  if (typeof x === "number" && isFinite(x)) return __clampL(x);
  var i = __DYN.indexOf(String(x).trim().toLowerCase());
  if (i < 0) throw new Error('unknown dynamic "' + x + '". Use ppppp, pppp, ppp, pp, p, mp, mf, f, ff, fff, ffff or fffff');
  return i;
}
function dynName(l) { return __DYN[Math.round(__clampL(l))]; }
function __parseDyn(x) {
  if (x === undefined || x === null || x === "") return undefined;
  if (typeof x === "number") return [[0, dynLevel(x)]];
  if (typeof x === "string") {
    var parts = x.split(/[<>\s,]+/).filter(Boolean).map(dynLevel);
    if (!parts.length) return undefined;
    return parts.length === 1 ? [[0, parts[0]]] : parts.map(function (l, i) { return [__r3(i / (parts.length - 1)), l]; });
  }
  if (__isArr(x)) {
    if (!x.length) return undefined;
    if (x.every(function (q) { return __isArr(q) && q.length >= 2; })) {
      var env = x.map(function (q) { return [Math.max(0, Math.min(1, Number(q[0]))), dynLevel(q[1])]; })
        .filter(function (q) { return isFinite(q[0]) && isFinite(q[1]); }).sort(function (a, b) { return a[0] - b[0]; });
      return env.length ? env : undefined;
    }
    var lv = x.map(dynLevel);
    return lv.length === 1 ? [[0, lv[0]]] : lv.map(function (l, i) { return [__r3(i / (lv.length - 1)), l]; });
  }
  return undefined;
}
// The marks of an envelope as Maket's dynamics slot writes them: "p< ff> p" (pppp to ffff).
function __dynText(env) {
  var text = "";
  for (var i = 0; i < env.length; i++) {
    text += __DYN[Math.max(1, Math.min(10, Math.round(__clampL(env[i][1]))))];
    if (i < env.length - 1) text += (env[i + 1][1] > env[i][1] ? "< " : env[i + 1][1] < env[i][1] ? "> " : " ");
  }
  return text;
}
function __envAt(env, pos) {
  if (!env || !env.length) return 6;
  if (pos <= env[0][0]) return env[0][1];
  for (var i = 1; i < env.length; i++) {
    if (pos <= env[i][0]) {
      var p0 = env[i - 1][0], l0 = env[i - 1][1], p1 = env[i][0], l1 = env[i][1];
      return p1 === p0 ? l1 : l0 + ((pos - p0) / (p1 - p0)) * (l1 - l0);
    }
  }
  return env[env.length - 1][1];
}
// What a note's dyn becomes in the roll. A text that ends on a hairpin ("pp<") keeps it: the hairpin then runs on
// to the next note of the voice that bears a mark.
function __dynOut(d) {
  if (d === "" || d === undefined || d === null) return "";
  var open = typeof d === "string" ? (/(<|>)\s*$/.exec(d) || [])[1] : undefined;
  var env = __parseDyn(d);
  return env ? __dynText(env) + (open ? open : "") : "";
}
function __markName(l) { return __DYN[Math.max(1, Math.min(10, Math.round(__clampL(l))))]; }
// Dynamics across a group of notes: from -> (peak at the middle) -> to. The velocities follow the line note by
// note. The marks (Joost, 18 Dec 2026) stand on the first and the last note of each voice only, with the hairpin
// between them, and with a peak on the note where it falls; the notes between bear none.
function __applyHairpin(list, from, peak, to) {
  if (!list || !list.length) return list;
  var a = dynLevel(from);
  var m = peak === undefined || peak === null || peak === "" ? undefined : dynLevel(peak);
  var b = to === undefined || to === null || to === "" ? undefined : dynLevel(to);
  if (m !== undefined && b === undefined) b = a;
  var keys = [[0, a]];
  if (m !== undefined) keys.push([0.5, m]);
  if (b !== undefined) keys.push([1, b]);
  var flat = keys.length === 1 || keys.every(function (k) { return k[1] === a; });
  var t0 = Infinity, t1 = -Infinity;
  list.forEach(function (n) { t0 = Math.min(t0, n.onset); t1 = Math.max(t1, n.onset + n.dur); });
  var span = t1 - t0 || 1;
  function L(t) { return flat ? a : __envAt(keys, (t - t0) / span); }
  // Voice by voice: a hairpin runs within a voice.
  var groups = {};
  list.forEach(function (n) {
    n.vel = levelToVel(L(n.onset));
    var key = n.voice !== undefined ? "v" + n.voice : n.part !== undefined ? "p" + n.part : "x";
    (groups[key] = groups[key] || []).push(n);
  });
  Object.keys(groups).forEach(function (key) {
    var g = groups[key], first = Infinity, last = -Infinity, end = -Infinity;
    g.forEach(function (n) { first = Math.min(first, n.onset); last = Math.max(last, n.onset); end = Math.max(end, n.onset + n.dur); });
    if (flat) { g.forEach(function (n) { n.dyn = n.onset === first ? __markName(a) : ""; }); return; }
    if (first === last) {
      // One note, or one chord: the whole line stands on it.
      g.forEach(function (n) {
        var s = (n.onset - t0) / span, e = (n.onset + n.dur - t0) / span, pts = [[0, L(n.onset)]];
        keys.forEach(function (k) { if (k[0] > s + 1e-6 && k[0] < e - 1e-6) pts.push([(k[0] - s) / (e - s || 1), k[1]]); });
        pts.push([1, L(n.onset + n.dur)]);
        var lo = Infinity, hi = -Infinity;
        pts.forEach(function (q) { lo = Math.min(lo, q[1]); hi = Math.max(hi, q[1]); });
        n.dyn = hi - lo < 0.01 ? [[0, __r2(lo)]] : pts.map(function (q) { return [__r3(q[0]), __r2(q[1])]; });
      });
      return;
    }
    var anchors = [{ t: first, level: L(first) }];
    if (m !== undefined) {
      var mid = t0 + span / 2, at = Infinity;
      g.forEach(function (n) { if (n.onset >= mid - 1e-6 && n.onset < at) at = n.onset; });
      if (at > first && at < last) anchors.push({ t: at, level: m });
    }
    anchors.push({ t: last, level: L(end) });
    var texts = {};
    anchors.forEach(function (x, i) {
      var next = anchors[i + 1];
      texts[x.t] = __markName(x.level) + (next ? (next.level > x.level ? "<" : next.level < x.level ? ">" : "") : "");
    });
    g.forEach(function (n) { n.dyn = texts[n.onset] !== undefined ? texts[n.onset] : ""; });
  });
  return list;
}

function chordSeq(o) {
  if (o === undefined) o = {};
  var mcs = o.mc !== undefined ? o.mc : o.lmidic;
  if (mcs === undefined || mcs === null) mcs = [];
  if (!__isArr(mcs)) mcs = [mcs];
  var n = mcs.length;
  var onsets = o.onset !== undefined ? o.onset : o.lonset;
  var delta = o.delta !== undefined ? o.delta : 1000;
  if (!__isArr(onsets)) {
    var start = typeof onsets === "number" ? onsets : o.start || 0;
    onsets = [start];
    for (var k = 1; k < n; k++) onsets.push(onsets[k - 1] + Number(__lastOr(delta, k - 1, 1000)));
  }
  var durs = o.dur !== undefined ? o.dur : o.ldur;
  if (durs === undefined) durs = o.delta !== undefined ? delta : 1000;
  var vels = o.vel !== undefined ? o.vel : o.lvel;
  var dyns = o.dyn;
  var list = [];
  for (var i = 0; i < n; i++) {
    var ch = __isArr(mcs[i]) ? mcs[i].flat(Infinity) : [mcs[i]];
    var t = Number(__lastOr(onsets, i, 0));
    var dch = __lastOr(durs, i, 1000);
    var vch = __lastOr(vels, i, 100);
    var ych = __isArr(dyns) ? __lastOr(dyns, i, undefined) : dyns;
    ch.forEach(function (m, j) {
      if (typeof m !== "number" || !isFinite(m)) return;
      var note = { onset: t, mc: m, dur: Number(__lastOr(dch, j, 1000)), vel: Number(__lastOr(vch, j, 100)) };
      var y = __isArr(ych) ? __lastOr(ych, j, undefined) : ych;
      var env = __parseDyn(y);
      if (env) { note.dyn = typeof y === "string" && /[<>]\s*$/.test(y) ? y : env; if (vels === undefined) note.vel = levelToVel(env[0][1]); }
      list.push(note);
    });
  }
  return { name: o.name, clef: o.clef, instrument: o.instrument, notes: list };
}
function melody(mcs, durs, opts) {
  if (durs === undefined) durs = 500;
  if (opts === undefined) opts = {};
  return chordSeq(Object.assign({}, opts, { mc: mcs, delta: durs, dur: opts.dur !== undefined ? opts.dur : durs }));
}
function hairpin(v, from, to, peak) { __applyHairpin(__isArr(v) ? v : v.notes, from, peak, to); return v; }
function clipboard() {
  if (!__in.clipboard || !__in.clipboard.length) throw new Error("the clipboard is empty: select notes and copy them first");
  return __copy(__in.clipboard);
}

function mcToF(mc) { return __deep(mc, __mcToF1); }
function fToMc(f) { return __deep(f, __fToMc1); }
function approxM(mc, d) { if (d === undefined) d = 8; var st = 200 / d; return __deep(mc, function (m) { return Math.round(m / st) * st; }); }
function mcName(mc) {
  return __deep(mc, function (m) {
    var k = Math.round(m / 100), dev = Math.round(m - k * 100);
    return __PCN[((k % 12) + 12) % 12] + Math.floor(k / 12) + (dev ? (dev > 0 ? "+" : "") + dev : "");
  });
}
function arithmSer(begin, end, step) {
  if (step === undefined) step = 1;
  if (!step) return [begin];
  var cnt = Math.floor((end - begin) / step + 1e-9) + 1, list = [];
  for (var i = 0; i < Math.min(cnt, 100000); i++) list.push(begin + i * step);
  return list;
}
function geomSer(begin, factor, n) { return Array.from({ length: n }, function (_, i) { return begin * Math.pow(factor, i); }); }
function xToDx(xs) { return xs.slice(1).map(function (x, i) { return x - xs[i]; }); }
function dxToX(start, dxs) { var list = [start]; dxs.forEach(function (d) { list.push(list[list.length - 1] + d); }); return list; }
function omScale(xs, min, max, srcMin, srcMax) {
  var f = __flatNums(xs);
  var a = srcMin !== undefined && srcMin !== null ? srcMin : Math.min.apply(null, f), b = srcMax !== undefined && srcMax !== null ? srcMax : Math.max.apply(null, f);
  return __deep(xs, function (v) { return b === a ? min : min + ((v - a) / (b - a)) * (max - min); });
}
function interpolation(a, b, n, curve) {
  if (curve === undefined) curve = 0;
  function sh(t) { return Math.abs(curve) < 1e-6 ? t : (Math.exp(curve * 4 * t) - 1) / (Math.exp(curve * 4) - 1); }
  var list = [];
  for (var i = 0; i < n; i++) {
    var t = sh(n === 1 ? 0 : i / (n - 1));
    list.push(__isArr(a) ? a.map(function (x, j) { return x + (Number(__lastOr(b, j, x)) - x) * t; }) : a + (b - a) * t);
  }
  return list;
}
function repeatN(f, n) { return Array.from({ length: n }, function (_, i) { return typeof f === "function" ? f(i) : f; }); }
function rotate(l, n) { if (n === undefined) n = 1; if (!l.length) return []; var k = ((n % l.length) + l.length) % l.length; return l.slice(k).concat(l.slice(0, k)); }
function permutRandom(l) { var a = l.slice(); for (var i = a.length - 1; i > 0; i--) { var j = Math.floor(__rnd() * (i + 1)); var t = a[i]; a[i] = a[j]; a[j] = t; } return a; }
function nthRandom(l) { return l[Math.floor(__rnd() * l.length)]; }
function flat(l, depth) { return l.flat(depth === undefined ? Infinity : depth); }
function matTrans(ls) { var n = Math.max.apply(null, [0].concat(ls.map(function (l) { return l.length; }))); return Array.from({ length: n }, function (_, i) { return ls.map(function (l) { return l[i]; }); }); }
function group(l, sizes) { var list = [], i = 0, k = 0; while (i < l.length) { var s = Math.max(1, Number(__lastOr(sizes, k++, 1))); list.push(l.slice(i, i + s)); i += s; } return list; }
function clip(x, lo, hi) { return __deep(x, function (v) { return Math.min(hi, Math.max(lo, v)); }); }
function harmSeries(fundMc, n, opts) {
  if (opts === undefined) opts = {};
  var from = opts.from !== undefined ? opts.from : 1, dist = opts.dist !== undefined ? opts.dist : 1, f0 = __mcToF1(fundMc);
  return Array.from({ length: n }, function (_, i) { return __fToMc1(f0 * Math.pow(from + i, dist)); });
}
function fmSpectrum(c, m, index) {
  if (index === undefined) index = 1;
  var k = Math.max(1, Math.round(index) + 1), s = new Set();
  for (var i = -k; i <= k; i++) { var f = Math.abs(c + i * m); if (f > 16) s.add(Math.round(f * 1000) / 1000); }
  return Array.from(s).sort(function (x, y) { return x - y; });
}
function rmSpectrum(a, b) {
  var A = __flatNums(a), B = __flatNums(b), s = new Set();
  A.forEach(function (x) { B.forEach(function (y) { s.add(Math.round((x + y) * 1000) / 1000); var d = Math.abs(x - y); if (d > 16) s.add(Math.round(d * 1000) / 1000); }); });
  return Array.from(s).sort(function (x, y) { return x - y; });
}
function freqShift(fs, df) { return __flatNums(fs).map(function (f) { return f + df; }).filter(function (f) { return f > 16; }); }
function bpf(points) {
  var p = points.slice().sort(function (u, v) { return u[0] - v[0]; });
  return function (x) {
    if (x <= p[0][0]) return p[0][1];
    for (var i = 1; i < p.length; i++) if (x <= p[i][0]) { var x0 = p[i - 1][0], y0 = p[i - 1][1], x1 = p[i][0], y1 = p[i][1]; return x1 === x0 ? y1 : y0 + ((x - x0) / (x1 - x0)) * (y1 - y0); }
    return p[p.length - 1][1];
  };
}
function bpfSample(points, n) {
  var f = bpf(points), xs = points.map(function (q) { return q[0]; }), x0 = Math.min.apply(null, xs), x1 = Math.max.apply(null, xs);
  return Array.from({ length: n }, function (_, i) { return f(n === 1 ? x0 : x0 + (i / (n - 1)) * (x1 - x0)); });
}
// The selected notes as Mikrolab's `score`: by voice.
Object.defineProperty(globalThis, "score", { get: function () {
  var all = notes();
  return { voices: (roll.voices || []).map(function (v, i) { return { name: v.name, instrument: v.instrument, notes: all.filter(function (n) { return n.voice === i; }) }; }) };
} });

var __HELP = [
  ["notes() · mapNotes(fn)", "The selected notes as a list, or changed note by note. A note is { voice, onset, mc, dur, vel, sound, glide, slots }."],
  ["roll", "To read: name, length, playhead, standardPitch, selection, voices, markers, curveB."],
  ["post(...) · help()", "Write a line in the console; this list."],
  ["seed(n) · random(a, b) · randInt(a, b)", "Chance from the seed the panel shows."],
  ["nthRandom(list) · permutRandom(list)", "Pick one element, or shuffle the list."],
  ["edition(name, {settings}, notes) · preset(name, notes)", "Run an Edition command, or a saved preset, on the notes the script holds (or on those handed to it; the others stay as they are); gives the notes it worked on back."],
  ["setting(name, standard)", "A value the Edition panel shows a field for."],
  ["mcToF(mc) · fToMc(hz)", "Midicents to Hertz and back, by the project's standard pitch. Work on numbers or nested lists."],
  ["approxM(mc, div)", "Round to the grid: div 2 = semitones, 4 = quarter tones, 8 = eighth tones."],
  ["mcName(mc)", "Readable name, for example \"E5+25\" (6000 is C5)."],
  ["arithmSer(begin, end, step)", "Arithmetic series, end inclusive."],
  ["geomSer(begin, factor, n)", "Geometric series of n values."],
  ["xToDx(list) · dxToX(start, list)", "Intervals from positions, positions from intervals."],
  ["interpolation(a, b, n, curve)", "n steps from a to b (numbers or chords). curve 0 is linear."],
  ["omScale(list, min, max)", "Rescale values into a new range."],
  ["repeatN(fn | value, n)", "Call fn(i) n times, or repeat a value."],
  ["rotate(list, n) · group(list, sizes) · flat(list) · matTrans(lists)", "Rotate a list, split it into groups, flatten it, transpose rows and columns."],
  ["clip(x, lo, hi)", "Limit values to a range."],
  ["harmSeries(fundMc, n, {from, dist})", "Partials of a harmonic spectrum in midicents; dist distorts (f0 · k^dist)."],
  ["fmSpectrum(carrierHz, modHz, index)", "Frequency-modulation sidebands in Hz, folded at 0 Hz."],
  ["rmSpectrum(hzA, hzB)", "Ring modulation: all sums and differences, in Hz."],
  ["freqShift(hzList, shiftHz)", "Add a constant in Hz to every component."],
  ["bpf([[x, y], ...]) · bpfSample(points, n)", "Break-point function, as a function of x or sampled n times."],
  ["chordSeq({mc, onset | delta, dur, vel, dyn, name, clef, instrument})", "One voice. mc is a list of chords (numbers or lists). Short lists repeat their last value."],
  ["melody(mcs, durs)", "One voice of consecutive notes."],
  ["hairpin(voice, from, to, peak)", "Crescendo or diminuendo across a whole voice; add peak for < >. The marks stand on the first and the last note, the hairpin between."],
  ["dynLevel(\"mp\") · dynName(5) · levelToVel · velToLevel", "Dynamic names, levels 0 to 11 and velocity."],
  ["clipboard()", "The notes copied last, with onsets from 0: { voice, onset, mc, dur, vel }."]
];
function help() { __HELP.forEach(function (h) { __maket.post(h[0] + "    " + h[1]); }); return __HELP.length + " lines above: what a script can call."; }
)JS";
}

void Engine::stop()
{
    stopAsked = true;
    {
        const std::lock_guard<std::mutex> lock (guard);
        if (running != nullptr) running->stop();
    }
    wake.notify_all();      // (stage 15f: a run that stands still at a stop ends there)
}

void Engine::say (Run& run, const juce::String& line)
{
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
}

namespace
{
    juce::String asError (const juce::String& why)
    {
        auto* o = new juce::DynamicObject();
        juce::var whole (o);
        o->setProperty ("error", why);
        return juce::JSON::toString (whole, true);
    }

    /** An Edition command by its name as the panel shows it, or by its id; capitals aside. */
    const edition::Command* commandNamed (const juce::String& name)
    {
        const auto wanted = name.trim();
        for (const auto& c : edition::commands())
            if (wanted.equalsIgnoreCase (c.id) || wanted.equalsIgnoreCase (c.label)) return &c;
        return nullptr;
    }

    bool numberOf (const juce::var& v, double& number)
    {
        if ((v.isDouble() || v.isInt() || v.isInt64()) && std::isfinite ((double) v)) { number = (double) v; return true; }
        if (v.isBool()) { number = (bool) v ? 1.0 : 0.0; return true; }
        if (v.isString())
        {
            const auto text = v.toString().trim().replaceCharacter (',', '.');
            if (text.isNotEmpty() && text.containsOnly ("0123456789.-+eE")) { number = text.getDoubleValue(); return std::isfinite (number); }
        }
        return false;
    }

    /** The settings a script wrote for a command, as the command takes them: by the names the panel shows or the
        command's own, in the numbers the panel shows (a height in the slot's numbers, an amount in percent). What is
        not named is at its standard. Gives "" or what is wrong. */
    juce::String settingsFor (const edition::Command& c, const juce::var& written, const slots::Unit* unit, edition::Values& values, edition::Texts& texts, int& slot)
    {
        const juce::String label (c.label);
        const auto* object = written.getDynamicObject();
        if (object == nullptr) return {};
        for (const auto& entry : object->getProperties())
        {
            const auto key = entry.name.toString();
            if (key.equalsIgnoreCase ("slot") && c.acts != edition::Command::onNotes)
            {
                double number = 0.0;
                if (! numberOf (entry.value, number) || number < 1.0 || number > 30.0) return "\"" + label + "\": the slot is a number from 1 to 30";
                slot = juce::roundToInt (number);
                continue;
            }
            const edition::Setting* setting = nullptr;
            juce::StringArray has;
            for (const auto& one : c.settings)
            {
                has.add (one.label);
                if (key.equalsIgnoreCase (one.id) || key.equalsIgnoreCase (one.label)) setting = &one;
            }
            if (setting == nullptr)
                return "\"" + label + "\" has no setting \"" + key + "\"" + (has.isEmpty() ? juce::String (" (it has none)") : ". It has: " + has.joinIntoString (", "));
            using Kind = edition::Setting::Kind;
            double number = 0.0;
            if (edition::Setting::isWords (setting->kind)) { texts[setting->id] = entry.value.toString().trim(); continue; }
            if (setting->kind == Kind::choice)
            {
                const auto choices = juce::StringArray::fromTokens (juce::String (setting->choices), "|", "");
                int index = -1;
                if (entry.value.isString())
                {
                    const auto wanted = entry.value.toString().trim();
                    for (int i = 0; i < choices.size() && index < 0; ++i)
                        if (choices[i].equalsIgnoreCase (wanted)) index = i;
                    int found = 0, at = -1;
                    for (int i = 0; i < choices.size() && index < 0; ++i)
                        if (wanted.isNotEmpty() && choices[i].containsIgnoreCase (wanted)) { ++found; at = i; }
                    if (index < 0 && found == 1) index = at;
                }
                else if (numberOf (entry.value, number) && number >= 0.0 && number < (double) choices.size()) index = juce::roundToInt (number);
                if (index < 0) return "\"" + label + "\", " + juce::String (setting->label) + ": one of \"" + choices.joinIntoString ("\", \"") + "\"";
                values[setting->id] = (double) index;
                continue;
            }
            if (! numberOf (entry.value, number)) return "\"" + label + "\", " + juce::String (setting->label) + ": a number is wanted";
            if (setting->kind == Kind::height && unit != nullptr && std::abs (unit->high - unit->low) > 1.0e-12) number = (number - unit->low) / (unit->high - unit->low);
            else if (setting->kind == Kind::span && unit != nullptr && std::abs (unit->high - unit->low) > 1.0e-12) number = std::abs (number) / std::abs (unit->high - unit->low);
            else if (setting->kind == Kind::amount) number /= 100.0;
            values[setting->id] = number;
        }
        return {};
    }
}

juce::String Engine::command (Session& s, Run& run, const juce::String& name, const juce::String& presetName, const juce::String& settingsJson, const juce::String& listJson)
{
    // Which command, and how it is set.
    const edition::Command* c = nullptr;
    edition::Values values;
    edition::Texts texts;
    int slot = 0;
    if (presetName.isNotEmpty())
    {
        const edition::Preset* preset = nullptr;
        if (name.trim().isNotEmpty())
        {
            c = commandNamed (name);
            if (c == nullptr) return asError ("there is no Edition command \"" + name.trim() + "\"");
            preset = s.presets.find (*c, presetName);
        }
        else
        {
            juce::StringArray owners;
            for (const auto& one : edition::commands())
                if (const auto* found = s.presets.find (one, presetName)) { owners.add (one.label); c = &one; preset = found; }
            if (owners.size() > 1)
                return asError ("several commands have a preset \"" + presetName.trim() + "\" (" + owners.joinIntoString (", ") + "): name the command too, as preset(\"" + owners[0] + "\", \"" + presetName.trim() + "\")");
        }
        if (c == nullptr || preset == nullptr) return asError ("there is no preset \"" + presetName.trim() + "\"" + (c != nullptr ? " of " + juce::String (c->label) : juce::String()));
        values = edition::complete (*c, preset->values);
        texts = preset->texts;
        slot = preset->slot;
    }
    else
    {
        c = commandNamed (name);
        if (c == nullptr) return asError ("there is no Edition command \"" + name.trim() + "\". The names are those of the Edition panel, as \"Transpose\"");
        values = edition::standardValues (*c);
        for (const auto& setting : c->settings)
            if (setting.kind == edition::Setting::seed) values[setting.id] = (double) run.seed;        // (chance from the script's own seed)
    }
    const juce::String label (c->label);
    if (label.isEmpty() || juce::String (c->id) == edition::scriptCommand) return asError ("a script cannot run a script");
    if (c->needs == edition::Command::readsOnly) return asError ("\"" + label + "\" keeps something for the panel and changes no notes: it is not for a script (roll.curveB is the curve that is kept)");

    // The notes the script hands over are the ones the command works on: they take their places first (changed, fewer
    // or more, as the script made them). The other notes the script holds stay as they are, out of the command's reach;
    // a mark keeps them findable while the roll changes around them.
    std::set<NoteRef> working = s.notes;
    const bool some = listJson.isNotEmpty();
    auto restOf = [&s] ()
    {
        std::set<NoteRef> rest;
        for (int v = 0; v < (int) s.roll.voices.size(); ++v)
            for (int ch = 0; ch < (int) s.roll.voices[(size_t) v].chords.size(); ++ch)
            {
                auto& chord = s.roll.voices[(size_t) v].chords[(size_t) ch];
                for (int n = 0; n < (int) chord.notes.size(); ++n)
                    if (chord.notes[(size_t) n].flags & flagRest)
                    {
                        chord.notes[(size_t) n].flags &= ~flagRest;
                        rest.insert ({ v, ch, n });
                    }
            }
        return rest;
    };
    if (some)
    {
        juce::var list;
        if (juce::JSON::parse (listJson, list).failed() || ! list.isArray()) return asError ("the notes handed to \"" + label + "\" could not be read");
        const auto all = given (s.roll, s.notes);          // (a note's id is its place in this list)
        std::set<int> ids;
        for (int i = 0; i < list.size(); ++i)
        {
            const auto id = list[i].getProperty ("id", juce::var());
            if ((id.isDouble() || id.isInt() || id.isInt64()) && (double) id >= 0.0 && juce::roundToInt ((double) id) < (int) all.size()) ids.insert (juce::roundToInt ((double) id));
        }
        std::map<int, int> rank;
        working.clear();
        for (int id : ids)
        {
            const int next = (int) rank.size();
            rank[id] = next;
            working.insert (all[(size_t) id]);
        }
        for (const auto& ref : s.notes)
            if (working.count (ref) == 0) s.roll.voices[(size_t) ref.voice].chords[(size_t) ref.chord].notes[(size_t) ref.note].flags |= flagRest;
        // (Among the notes handed over alone, the ids count anew.)
        juce::Array<juce::var> renumbered;
        for (int i = 0; i < list.size(); ++i)
        {
            const auto* written = list[i].getDynamicObject();
            if (written == nullptr) continue;
            auto* copy = new juce::DynamicObject();
            for (const auto& property : written->getProperties())
            {
                if (property.name.toString() != "id") { copy->setProperty (property.name, property.value); continue; }
                const auto& id = property.value;
                if ((id.isDouble() || id.isInt() || id.isInt64()) && rank.count (juce::roundToInt ((double) id)) > 0) copy->setProperty (property.name, rank[juce::roundToInt ((double) id)]);
            }
            renumbered.add (juce::var (copy));
        }
        const auto placed = apply (s.roll, working, juce::JSON::toString (juce::var (renumbered), true), s.reading);
        if (placed.problem.isNotEmpty()) return asError (placed.problem);
    }
    const auto held = given (s.roll, working);
    if (presetName.isEmpty())
    {
        juce::var written;
        if (settingsJson.trim().isNotEmpty() && juce::JSON::parse (settingsJson, written).failed()) return asError ("the settings of \"" + label + "\" could not be read");
        // (A height is written as the slot window shows it: by the unit of the slot in the voice of the first note.)
        if (const auto* object = written.getDynamicObject())
            for (const auto& entry : object->getProperties())
                if (entry.name.toString().equalsIgnoreCase ("slot")) { double number = 0.0; if (numberOf (entry.value, number)) slot = juce::roundToInt (number); }
        slots::Unit unit;
        const bool hasUnit = slot >= 1 && ! held.empty();
        if (hasUnit) unit = unitFor (s.roll, s.reading, held.front().voice, slot);
        const auto wrong = settingsFor (*c, written, hasUnit ? &unit : nullptr, values, texts, slot);
        if (wrong.isNotEmpty()) return asError (wrong);
        values = edition::complete (*c, values);
    }
    if (c->acts != edition::Command::onNotes && slot < 1) return asError ("\"" + label + "\" works on a slot: name it, as { slot: 2 }");

    edition::Outcome outcome;
    if (c->acts == edition::Command::onNotes)
    {
        edition::NotesContext context;
        context.texts = texts;
        context.soundsOf = [&s] (int voice) { return s.reading.sounds (voice); };
        context.soundKindOf = [&s] (int voice) { return s.reading.soundKind (voice); };
        context.standardPitch = s.reading.standardPitch;
        context.curveB = s.reading.curveB;
        context.playhead = s.reading.playhead;
        outcome = edition::applyToNotes (s.roll, working, *c, values, context);
    }
    else
    {
        if (c->needs == edition::Command::curveB && s.reading.curveB.empty())
            return asError ("\"" + label + "\" needs Curve B, and none is kept (\"Keep as Curve B\" in the panel keeps one)");
        edition::Extra extra;
        extra.curveB = s.reading.curveB;
        extra.texts = texts;
        outcome = edition::apply (s.roll, working, slot, *c, values, extra);
    }
    // What the script holds now: what the command worked on, and the notes that stood beside it.
    s.notes = working;
    if (some)
        for (const auto& ref : restOf()) s.notes.insert (ref);
    juce::String worked;
    {
        const auto now = given (s.roll, s.notes);
        for (int i = 0; i < (int) now.size(); ++i)
            if (working.count (now[(size_t) i]) > 0) worked << (worked.isEmpty() ? "" : ",") << i;
    }
    const auto setAs = edition::inWords (*c, values, nullptr, &texts);
    const auto words = outcome.inWords (c->acts == edition::Command::onNotes ? 0 : slot);
    say (run, label + (setAs.isNotEmpty() ? " (" + setAs + ")" : juce::String()) + ": " + (words.isNotEmpty() ? words : juce::String ("nothing changed")) + ".");
    if (outcome.changed > 0 || outcome.removed > 0) s.commandsRun.add (label);

    return "{\"worked\":[" + worked + "],\"input\":" + inputOf (s.roll, s.notes, s.reading) + "}";
}

void Engine::run (Run& run, Session* session)
{
    run.ok = false;
    run.stopped = false;
    run.error = {};
    run.errorLine = 0;
    run.result = {};
    run.parts = {};
    run.value = {};
    run.posted.clear();
    run.stops = 0;
    run.stopsMoved.clear();
    if (session != nullptr) run.input = inputOf (session->roll, session->notes, session->reading);
    const double started = juce::Time::getMillisecondCounterHiRes();
    const double limit = juce::jlimit (0.05, 3600.0, run.limitSeconds);
    double stoodStill = 0.0;        // stage 15f, ms: the time the run waited at its stops, which is not the script's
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
            say (run, args.numArguments > 0 ? args.arguments[0].toString() : juce::String());
            return juce::var();
        });
        // Stage 9f.2: Edition commands and presets, on the session's roll.
        auto text = [] (const juce::var::NativeFunctionArgs& args, int index) { return args.numArguments > index ? args.arguments[index].toString() : juce::String(); };
        native->setMethod ("edition", [this, &run, session, text] (const juce::var::NativeFunctionArgs& args) -> juce::var
        {
            if (session == nullptr) return juce::var (asError ("Edition commands can be called by a script that runs on a snippet only"));
            return juce::var (command (*session, run, text (args, 0), {}, text (args, 1), text (args, 2)));
        });
        native->setMethod ("preset", [this, &run, session, text] (const juce::var::NativeFunctionArgs& args) -> juce::var
        {
            if (session == nullptr) return juce::var (asError ("presets can be called by a script that runs on a snippet only"));
            if (text (args, 1).trim().isEmpty()) return juce::var (asError ("name the preset, as preset(\"Up a quarter tone\")"));
            return juce::var (command (*session, run, text (args, 0), text (args, 1), {}, text (args, 2)));
        });
        // Stage 15f: the run stands still at a stop until it is sent on.
        native->setMethod ("stopped", [this, &run, &engine, &stoodStill, started, limit] (const juce::var::NativeFunctionArgs& args) -> juce::var
        {
            Stopped at;
            at.line = args.numArguments > 0 ? (int) args.arguments[0] : 0;
            juce::var told;
            if (args.numArguments > 1 && juce::JSON::parse (args.arguments[1].toString(), told).wasOk() && told.isArray())
                for (int i = 0; i < told.size(); ++i)
                    if (told[i].isArray() && told[i].size() == 2) at.values.push_back ({ told[i][0].toString(), told[i][1].toString() });
            ++run.stops;
            const double from = juce::Time::getMillisecondCounterHiRes();
            Go how = Go::end;
            {
                std::unique_lock<std::mutex> lock (guard);
                answered = false;
                standing = true;
                lock.unlock();
                if (onStopped) onStopped (at);
                lock.lock();
                wake.wait (lock, [this] { return answered || stopAsked.load(); });
                standing = false;
                if (answered && ! stopAsked) how = sentOn;
            }
            stoodStill += juce::Time::getMillisecondCounterHiRes() - from;
            if (how == Go::end) { stopAsked = true; engine.stop(); return juce::var (2); }
            // What is left of the script's time counts from now: the engine takes its limit anew when it is asked something.
            const double left = limit - (juce::Time::getMillisecondCounterHiRes() - started - stoodStill) / 1000.0;
            engine.maximumExecutionTime = juce::RelativeTime::seconds (juce::jmax (0.05, left));
            engine.evaluate ("0");
            return juce::var (how == Go::step ? 1 : 0);
        });
        engine.registerNativeObject ("__maket", native.get());

        const auto input = run.input.trim().isNotEmpty() ? run.input : juce::String ("{\"notes\":[],\"roll\":{}}");
        // (The script's settings as the panel holds them: any name may stand there, so the object is written by hand.)
        juce::String settings ("{");
        for (const auto& one : run.settings)
            settings << (settings.length() > 1 ? "," : "") << juce::JSON::toString (juce::var (one.first), true) << ":" << juce::JSON::toString (juce::var (one.second), true);
        settings << "}";
        auto ready = engine.execute (juce::String::fromUTF8 (prelude));
        if (ready.wasOk()) ready = engine.execute (juce::String::fromUTF8 (mikrolab));
        if (ready.wasOk()) ready = engine.execute ("var __in = " + input + ";\n__in.settings = " + settings + ";\nvar roll = __in.roll || {};\nseed(" + juce::String (run.seed) + ");");
        juce::String libraryTrouble;
        if (ready.wasOk())
            for (const auto& library : run.libraries)
            {
                // (Everything at the left margin of a library is there for every script.)
                const auto loaded = engine.execute (library.second);
                if (loaded.wasOk())
                {
                    // (What it offers is named by help(), with the comment that stands above each function.)
                    juce::String more;
                    for (const auto& one : helpIn (library.second))
                        more << "__HELP.push([" << juce::JSON::toString (juce::var (one.first), true) << ", "
                             << juce::JSON::toString (juce::var ((one.second.isNotEmpty() ? one.second + " " : juce::String()) + "(library \"" + library.first + "\")"), true) << "]);\n";
                    if (more.isNotEmpty()) engine.execute (more);
                    continue;
                }
                // Where in it: the same text read once more as a script is, which tells the line.
                juce::Result again = juce::Result::ok();
                juce::var told;
                const auto answer = engine.evaluate ("__run(" + juce::JSON::toString (juce::var (library.second), true) + ", false)", &again);
                if (again.wasOk() && answer.isString() && juce::JSON::parse (answer.toString(), told).wasOk() && told.isObject() && ! (bool) told.getProperty ("ok", true))
                    run.libraryLine = juce::jlimit (0, juce::StringArray::fromLines (library.second).size(), (int) told.getProperty ("line", 0));
                run.brokenLibrary = library.first;
                libraryTrouble = "The library \"" + library.first + "\" could not be read" + (run.libraryLine > 0 ? " (line " + juce::String (run.libraryLine) + ")" : juce::String()) + ": "
                                 + loaded.getErrorMessage().upToFirstOccurrenceOf ("\n", false, false).trimCharactersAtEnd (".");
                break;
            }
        if (ready.failed())
        {
            run.error = "Maket could not make the script ready: " + ready.getErrorMessage();
        }
        else if (libraryTrouble.isNotEmpty())
        {
            run.error = libraryTrouble + ". The script was not run.";
        }
        else if (stopAsked)
        {
            sayStopped();
        }
        else
        {
            // (An expression is one value: "notes().length" is run as "return (notes().length);".)
            auto source = run.expression ? "return (" + run.source.trim().trimCharactersAtEnd (";") + "\n);" : run.source;
            // Stage 15f: a run that is to stop is prepared, when the script reads as it is (one that does not is run
            // as written and tells its fault and line).
            if (! run.expression && (run.stopAtFirst || ! run.stopLines.empty()))
            {
                auto reads = [&engine] (const juce::String& script)
                {
                    juce::Result asked = juce::Result::ok();
                    const auto said = engine.evaluate ("__reads(" + juce::JSON::toString (juce::var (script), true) + ")", &asked);
                    return asked.wasOk() && said.isString() && said.toString().isEmpty();
                };
                if (reads (run.source))
                {
                    auto lines = stoppableLines (run.source);
                    const auto names = namesIn (run.source);
                    if (! reads (withStops (run.source, lines, names)))
                    {
                        // A stop stands where the script does not take one: each line is tried by itself, and those that read stay.
                        std::vector<int> good;
                        for (const int line : lines)
                            if (reads (withStops (run.source, { line }, names))) good.push_back (line);
                        lines = reads (withStops (run.source, good, names)) ? good : std::vector<int>();
                    }
                    // A marked line on which no statement begins: its stop goes to the next line on which one does.
                    juce::String marked ("{");
                    for (const int wanted : run.stopLines)
                    {
                        const auto next = std::lower_bound (lines.begin(), lines.end(), wanted);
                        if (next == lines.end()) { run.stopsMoved.add ("line " + juce::String (wanted) + ": no statement begins there or after it, so the run does not stop for it"); continue; }
                        if (*next != wanted) run.stopsMoved.add ("line " + juce::String (wanted) + ": no statement begins there, so the run stops at line " + juce::String (*next));
                        marked << (marked.length() > 1 ? "," : "") << *next << ":true";
                    }
                    marked << "}";
                    juce::String named ("[");
                    for (const auto& name : names) named << (named.length() > 1 ? "," : "") << juce::JSON::toString (juce::var (name), true);
                    named << "]";
                    if (! lines.empty() && engine.execute ("__sp = " + marked + "; __sa = " + (run.stopAtFirst ? "true" : "false") + "; __names = " + named + ";").wasOk())
                        source = withStops (run.source, lines, names);
                }
            }
            const auto call = "__run(" + juce::JSON::toString (juce::var (source), true) + ", " + (run.expression ? "true" : "false") + ")";
            { const std::lock_guard<std::mutex> lock (guard); running = &engine; }
            if (stopAsked) engine.stop();
            juce::Result problem = juce::Result::ok();
            const auto answer = engine.evaluate (call, &problem);
            { const std::lock_guard<std::mutex> lock (guard); running = nullptr; }
            run.seconds = (juce::Time::getMillisecondCounterHiRes() - started - stoodStill) / 1000.0;

            juce::var parsed;
            if (run.stops > 0 && stopAsked)
            {
                // (Ended at a stop: whatever the few lines after it still came to is not used.)
                sayStopped();
            }
            else if (problem.failed() || ! answer.isString() || juce::JSON::parse (answer.toString(), parsed).failed() || ! parsed.isObject())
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
                run.parts = parsed.getProperty ("parts", "").toString();
                run.value = parsed.getProperty ("value", "").toString();
            }
        }
    }
    run.seconds = (juce::Time::getMillisecondCounterHiRes() - started - stoodStill) / 1000.0;
}

void Engine::resume (Go how)
{
    {
        const std::lock_guard<std::mutex> lock (guard);
        sentOn = how;
        answered = true;
    }
    wake.notify_all();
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

Outcome apply (Roll& roll, std::set<NoteRef>& notes, const juce::String& resultJson, const Reading& reading, const juce::String& partsJson)
{
    Outcome outcome;
    // (Stage 9f.2: the notes of a returned voice go to the voice of the roll that has its name, when one has.)
    juce::var parts;
    if (partsJson.trim().isNotEmpty()) juce::JSON::parse (partsJson, parts);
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
        if (voiceGiven.isVoid() || voiceGiven.isUndefined())
        {
            one.voice = homeVoice;
            const auto part = written.getProperty ("part", juce::var());
            if (isNumber (part) && parts.isArray() && (int) part >= 0 && (int) part < parts.size())
            {
                const auto named = parts[(int) part].getProperty ("name", "").toString().trim();
                for (int v = 0; v < (int) roll.voices.size() && named.isNotEmpty(); ++v)
                    if (roll.voices[(size_t) v].name.trim() == named) { one.voice = v; break; }
            }
        }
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

        // Stage 9f.2: dynamics, as Mikrolab's `dyn` (the script side has made the marks of it: "p< ff> p").
        if (has (written, "dyn"))
        {
            const auto marks = written.getProperty ("dyn", juce::var()).toString().trim();
            const int slot = dynamicsSlot (roll);
            if (slot < 1) slotTrouble.addIfNotAlreadyThere ("the roll has no slot for dynamics");
            else if (marks != slots::contentText (one.note, slot, "dynamics").trim())
            {
                juce::String problem;
                if (setText (roll, one.note, slot, "dynamics", marks, problem)) one.changed = true;
                else slotTrouble.addIfNotAlreadyThere ("dynamics: " + problem);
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

// --- Stage 9f.2: a script's settings, and what a run comes to --------------------------------------

std::vector<Asked> settingsIn (const juce::String& source)
{
    std::vector<Asked> all;
    // setting("name", 50)  or  setting('name', "words"). (Written without a look-ahead that refers back to a group:
    // the C++ library of the Mac refuses such a pattern, the one of Linux takes it. The two kinds of quotes are
    // spelled out instead.)
    static const std::regex pattern (R"RX(\bsetting\s*\(\s*(?:"([^"\\\n]+)"|'([^'\\\n]+)')\s*,\s*(?:(-?\d+(?:\.\d+)?)|"([^"\\\n]*)"|'([^'\\\n]*)')\s*\))RX");
    const std::string text = source.toStdString();
    for (std::sregex_iterator it (text.begin(), text.end(), pattern), end; it != end && all.size() < 6; ++it)
    {
        const auto& found = *it;
        Asked one;
        one.name = juce::String::fromUTF8 ((found[1].matched ? found[1].str() : found[2].str()).c_str()).trim();
        one.isNumber = found[3].matched;
        one.standard = juce::String::fromUTF8 ((one.isNumber ? found[3].str() : found[4].matched ? found[4].str() : found[5].str()).c_str());
        bool known = one.name.isEmpty();
        for (const auto& other : all) known = known || other.name == one.name;
        if (! known) all.push_back (one);
    }
    return all;
}

juce::StringArray functionsIn (const juce::String& source)
{
    juce::StringArray names;
    // function name(   |   const name = ...   |   let / var name = ...   — at the left margin only
    static const std::regex pattern (R"RX(^(?:async\s+)?(?:function\s*\*?\s*([A-Za-z_$][\w$]*)\s*\(|(?:const|let|var)\s+([A-Za-z_$][\w$]*)\s*=))RX");
    for (const auto& line : juce::StringArray::fromLines (source))
    {
        const std::string text = line.toStdString();
        std::smatch found;
        if (! std::regex_search (text, found, pattern)) continue;
        const auto name = juce::String::fromUTF8 ((found[1].matched ? found[1].str() : found[2].str()).c_str());
        if (! name.startsWithChar ('_')) names.addIfNotAlreadyThere (name);
    }
    return names;
}

std::vector<std::pair<juce::String, juce::String>> helpIn (const juce::String& source)
{
    std::vector<std::pair<juce::String, juce::String>> all;
    static const std::regex pattern (R"RX(^(?:async\s+)?function\s*\*?\s*([A-Za-z$][\w$]*\s*)\()RX");
    juce::StringArray above;
    const auto lines = juce::StringArray::fromLines (source);
    for (int i = 0; i < lines.size(); ++i)
    {
        const auto& line = lines[i];
        if (line.startsWith ("//")) { above.add (line.substring (2).trim()); continue; }
        const std::string text = line.toStdString();
        std::smatch found;
        if (std::regex_search (text, found, pattern))
        {
            // The arguments up to the bracket that closes them: one of them may hold a call itself, and a long row of
            // them may go on over the next lines.
            auto rest = juce::String::fromUTF8 (found.suffix().str().c_str());
            for (int k = i + 1; k < juce::jmin (i + 6, lines.size()); ++k) rest << " " << lines[k].trim();
            juce::String arguments;
            int depth = 1;
            juce::juce_wchar quote = 0;
            for (auto p = rest.getCharPointer(); *p != 0 && depth > 0; ++p)
            {
                const auto c = *p;
                if (quote != 0) { if (c == quote) quote = 0; }
                else if (c == '"' || c == '\'' || c == '`') quote = c;
                else if (c == '(' || c == '[' || c == '{') ++depth;
                else if (c == ')' || c == ']' || c == '}') --depth;
                if (depth > 0) arguments << juce::String::charToString (c);
            }
            if (depth == 0) all.push_back ({ juce::String::fromUTF8 (found[1].str().c_str()).trim() + "(" + arguments.trim() + ")", above.joinIntoString (" ").trim() });
        }
        above.clear();
    }
    return all;
}

namespace
{
    /** New material as a roll of its own: the voices the script returned (or, for plain notes, the voices they name),
        with the slot table of the snippet that is open. */
    Roll newRollOf (const Session& s, const Run& run, Outcome& outcome)
    {
        juce::var list, parts;
        Roll fresh = s.roll;
        fresh.voices.clear();
        fresh.markers.clear();
        if (juce::JSON::parse (run.result, list).failed() || ! list.isArray()) { outcome.problem = "what the script returned could not be read"; return fresh; }
        if (run.parts.trim().isNotEmpty()) juce::JSON::parse (run.parts, parts);

        const auto synthId = slots::engineId (slots::VoiceEngine::synth);
        std::vector<Voice> voices;
        std::vector<juce::String> firstSound;
        std::vector<bool> clefGiven;
        juce::StringArray remarks;
        auto onSynth = [&synthId] (Voice& v)
        {
            v.engine = synthId;
            v.instrument = {};
            v.midiChannel = juce::jmax (1, slots::channelOf (slots::VoiceEngine::synth));
        };
        // The voices the script returned.
        const int numParts = parts.isArray() ? parts.size() : 0;
        for (int k = 0; k < numParts; ++k)
        {
            Voice v;
            const auto name = parts[k].getProperty ("name", "").toString().trim();
            const auto clef = parts[k].getProperty ("clef", "").toString().trim();
            const auto instrument = parts[k].getProperty ("instrument", "").toString().trim();
            v.name = name.isNotEmpty() ? name : "voice " + juce::String (k + 1);
            v.clef = voices::clefNames().contains (clef) ? clef : juce::String();
            onSynth (v);
            juce::String sound;
            bool placed = instrument.isEmpty();
            for (const auto& known : s.reading.instruments)
                if (! placed && known.first.trim().equalsIgnoreCase (instrument))
                {
                    // It plays on that instrument of the project.
                    const auto engine = slots::engineFromId (known.second, slots::VoiceEngine::synth);
                    v.engine = slots::engineId (engine);
                    v.instrument = known.first.trim();
                    v.midiChannel = juce::jmax (1, slots::channelOf (engine));
                    placed = true;
                }
            for (const auto& known : s.reading.synthSounds)
                if (! placed && known.equalsIgnoreCase (instrument)) { sound = known; placed = true; }       // (a sound of the synth: named on its first note)
            if (! placed) remarks.addIfNotAlreadyThere ("\"" + instrument + "\" is no instrument of this project and no sound of the synth: that voice plays on the synth");
            voices.push_back (std::move (v));
            firstSound.push_back (sound);
            clefGiven.push_back (voices.back().clef.isNotEmpty());
        }
        // Notes that name a voice of the open snippet themselves get a voice like it.
        std::map<int, int> voiceLike;
        const int home = s.roll.voices.empty() ? -1 : (given (s.roll, s.notes).empty() ? 0 : given (s.roll, s.notes).front().voice);
        auto like = [&] (int index)
        {
            if (voiceLike.count (index) > 0) return voiceLike[index];
            Voice v;
            if (index >= 0 && index < (int) s.roll.voices.size())
            {
                const auto& from = s.roll.voices[(size_t) index];
                v.name = from.name;
                v.clef = from.clef;
                v.midiChannel = from.midiChannel;
                v.engine = from.engine;
                v.instrument = from.instrument;
            }
            else
            {
                v.name = "voice " + juce::String ((int) voices.size() + 1);
                onSynth (v);
            }
            voices.push_back (std::move (v));
            firstSound.push_back ({});
            clefGiven.push_back (voices.back().clef.isNotEmpty());
            return voiceLike[index] = (int) voices.size() - 1;
        };

        juce::Array<juce::var> rewritten;
        for (int i = 0; i < list.size(); ++i)
        {
            const auto* written = list[i].getDynamicObject();
            if (written == nullptr) continue;
            auto* copy = new juce::DynamicObject();
            int voice = -1;
            const auto part = written->getProperty ("part");
            const auto named = written->getProperty ("voice");
            if (isNumber (part) && (int) part >= 0 && (int) part < numParts) voice = (int) part;
            else if (isNumber (named)) voice = like (juce::roundToInt ((double) named));
            else voice = like (home);
            for (const auto& property : written->getProperties())
            {
                const auto key = property.name.toString();
                if (key != "id" && key != "chord" && key != "part" && key != "voice") copy->setProperty (property.name, property.value);
            }
            copy->setProperty ("voice", voice);
            rewritten.add (juce::var (copy));
        }
        if (voices.empty()) return fresh;

        fresh.voices = voices;
        std::set<NoteRef> none;
        Reading plain = s.reading;      // (the units of the new voices are worked out anew)
        plain.frozen = false;
        plain.keptUnits.clear();
        plain.unitOf = nullptr;
        outcome = apply (fresh, none, juce::JSON::toString (juce::var (rewritten), true), plain);
        for (size_t v = 0; v < fresh.voices.size(); ++v)
        {
            if (! clefGiven[v]) fresh.voices[v].clef = voices::autoClef (fresh.voices[v]);
            if (firstSound[v].isNotEmpty() && ! fresh.voices[v].chords.empty() && ! fresh.voices[v].chords[0].notes.empty()
                && slots::contentText (fresh.voices[v].chords[0].notes[0], 1, "text").isEmpty())
            {
                bool changed = false;
                slots::setContent (fresh, { NoteRef { (int) v, 0, 0 } }, 1, "text", firstSound[v], changed);
            }
        }
        voices::syncHeader (fresh);
        for (const auto& remark : remarks) outcome.remarks.add (remark);
        return fresh;
    }
}

Product productOf (Session& s, const Run& run, bool asNewSnippet)
{
    Product product;
    if (! run.ok || run.expression) return product;
    const bool nothingGiven = s.givenAtStart == 0;
    if (run.result.isEmpty())
    {
        // Nothing returned: what the Edition commands it called did stands.
        if (s.commandsRun.isEmpty()) return product;
        product.what = asNewSnippet ? Product::newSnippet : Product::inPlace;
        product.roll = s.roll;
        product.notes = s.notes;
        const int now = (int) s.notes.size();
        product.outcome.remarks.add ("changed by " + s.commandsRun.joinIntoString (", ") + "; " + juce::String (now) + (now == 1 ? " note stands" : " notes stand") + " there now");
        return product;
    }
    if ((run.parts.trim().isNotEmpty() && asNewSnippet) || nothingGiven)
    {
        // New material: a roll of its own.
        product.roll = newRollOf (s, run, product.outcome);
        product.isNewMaterial = true;
        if (product.outcome.made > 0) product.what = Product::newSnippet;
        return product;
    }
    product.outcome = apply (s.roll, s.notes, run.result, s.reading, run.parts);
    if (! s.commandsRun.isEmpty())
    {
        // The Edition commands it called did their work before: what stands there now is told, and what the script
        // itself changed after them.
        auto& o = product.outcome;
        juce::StringArray after;
        if (o.changed > 0) after.add (juce::String (o.changed) + " changed");
        if (o.made > 0) after.add (juce::String (o.made) + " new");
        if (o.gone > 0) after.add (juce::String (o.gone) + " taken out");
        const int now = (int) s.notes.size();
        o.remarks.insert (0, "changed by " + s.commandsRun.joinIntoString (", ") + "; " + juce::String (now) + (now == 1 ? " note stands" : " notes stand") + " there now"
                             + (after.isEmpty() ? juce::String() : " (after that, by the script itself: " + after.joinIntoString (", ") + ")"));
        o.changed = o.made = o.gone = o.same = 0;
        product.what = asNewSnippet ? Product::newSnippet : Product::inPlace;
        product.roll = s.roll;
        product.notes = s.notes;
        return product;
    }
    if (product.outcome.anything())
    {
        product.what = asNewSnippet ? Product::newSnippet : Product::inPlace;
        product.roll = s.roll;
        product.notes = s.notes;
    }
    return product;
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
)JS" },
            // Stage 9f.2. The first two are Mikrolab's own examples, letter for letter as they stand in
            // claude.ai/artifact/LshaVzuZ6vDWvJR1PkLsjN on 17 Dec 2026: they run here as they are.
            { "Example - Mikrolab: transform the current score",
R"JS(// Works on whatever is in the score editor right now.
// Mirror every pitch around an axis and stretch time by 1.5.
const axis = 6150;                // C4 + 150 cents
return mapNotes(n => ({
  ...n,
  mc: 2 * axis - n.mc,
  onset: n.onset * 1.5,
  dur: n.dur * 1.5,
}));
)JS" },
            { "Example - Mikrolab: Markov melody",
R"JS(// Uses markov() and accel() from "Library: rhythm and series tools".
// Open that library in this menu and tap "Use library" first.
seed(3);
const scale = arithmSer(6000, 7200, 50);           // quarter-tone scale
const training = scale.concat(permutRandom(scale), scale.slice().reverse());
const tune = markov(training, 28);
const durs = accel(28, 400, 90, 0.5);               // speeds up
const line = chordSeq({ mc: tune, onset: dxToX(0, durs), dur: durs, name: "Markov" });
return hairpin(line, "p", "pp", "ff");
)JS" },
            { "Example - Edition commands: up and cut",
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
)JS" },
            { "Example - a script with settings",
R"JS(// Stage 9f.2: a script with settings of its own. The Edition panel shows a field for each.
const cents = setting("cents", 50);          // a number
const mark = setting("dynamic", "mf");       // words
return mapNotes(n => { n.mc += cents; n.dyn = mark; });
)JS" },
            { "Example - new material: two voices",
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
)JS" },
            // Stage 15f: something to try the debugger on.
            { "Example - a fault to find",
R"JS(// Stage 15f: a script with a fault in it, to try the debugger on.
// It should make the selected notes louder step by step, from 40 to 120.
// It does not: every note after the first comes out as loud as can be.
//
// To find out why: click beside the number of the line that begins with
// "n.vel" (a dot marks it) and press Run. The run stands still there, once
// for every note, and the names are listed beside the console: look at
// `louder` and at `step`. Continue goes on to the next note, Step line by
// line, Stop ends the run. Try runs it without changing a note.
const all = notes();
const first = 40, last = 120;
const step = (last - first) / Math.max(1, all.length - 1);
return mapNotes((n, i) => {
  const louder = first + last * i;      // the fault: `step` was meant, not `last`
  n.vel = Math.min(127, louder);
});
)JS" },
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

// --- Stage 9f.2: files of own functions ---

namespace
{
    const char* rhythmLibraryName = "Rhythm and series tools";
    /** Mikrolab's example library, as it stood in claude.ai/artifact/LshaVzuZ6vDWvJR1PkLsjN on 17 Dec 2026; `walk`
        was a function inside one of its example scripts. */
    const char* rhythmLibrary = R"JS(// A library: every function at the left margin of this file is there for every script.
// (Mikrolab's example library "rhythm and series tools", and the random walk of its example.)
// Saved under this name it takes the place of the one Maket brings, and can be changed.

// Durations from the Fibonacci series, folded into 1..k units of unit ms.
function fibRhythm(n, unit = 125, k = 5) {
  const f = [1, 1];
  while (f.length < n) f.push(f[f.length - 1] + f[f.length - 2]);
  return f.slice(0, n).map(x => (x % k + 1) * unit);
}

// n durations that move from `from` ms to `to` ms; curve shapes the change.
function accel(n, from, to, curve = 0) {
  return interpolation(from, to, n, curve);
}

// First-order Markov chain: n values that follow the transitions found in training.
function markov(training, n, start) {
  const table = _transitions(training);
  const out = [start ?? training[0]];
  while (out.length < n) {
    const next = table.get(out[out.length - 1]);
    out.push(next && next.length ? nthRandom(next) : nthRandom(training));
  }
  return out;
}

function _transitions(seq) {
  const t = new Map();
  for (let i = 0; i < seq.length - 1; i++) {
    if (!t.has(seq[i])) t.set(seq[i], []);
    t.get(seq[i]).push(seq[i + 1]);
  }
  return t;
}

// A random walk of n pitches from start, in steps of at most maxStep times step cents, kept between lo and hi.
function walk(start, n, maxStep, step = 25, lo = 3600, hi = 9000) {
  const out = [start];
  for (let i = 1; i < n; i++) {
    out.push(clip(out[i - 1] + randInt(-maxStep, maxStep) * step, lo, hi));
  }
  return out;
}
)JS";
}

juce::StringArray Shelf::savedLibraries() const
{
    juce::StringArray names;
    if (librariesFolder().isDirectory())
        for (const auto& file : librariesFolder().findChildFiles (juce::File::findFiles | juce::File::ignoreHiddenFiles, false, "*.js"))
            names.add (file.getFileNameWithoutExtension());
    names.sortNatural();
    return names;
}

juce::StringArray Shelf::builtInLibraries()
{
    return { rhythmLibraryName };
}

juce::String Shelf::builtInLibrarySource (const juce::String& name)
{
    return name == rhythmLibraryName ? juce::String::fromUTF8 (rhythmLibrary) : juce::String();
}

juce::File Shelf::libraryFileOf (const juce::String& name) const
{
    return librariesFolder().getChildFile (legalName (name) + ".js");
}

juce::String Shelf::librarySourceOf (const juce::String& name) const
{
    if (name.trim().isNotEmpty() && libraryFileOf (name).existsAsFile()) return libraryFileOf (name).loadFileAsString();
    return builtInLibrarySource (name);
}

juce::Result Shelf::writeLibrary (const juce::String& name, const juce::String& source) const
{
    const auto legal = legalName (name);
    if (legal.isEmpty()) return juce::Result::fail ("A library needs a name.");
    if (! librariesFolder().createDirectory().wasOk()) return juce::Result::fail ("The folder " + librariesFolder().getFullPathName() + " could not be made.");
    if (! libraryFileOf (legal).replaceWithText (source, false, false, "\n")) return juce::Result::fail (libraryFileOf (legal).getFileName() + " could not be written.");
    return juce::Result::ok();
}

std::vector<std::pair<juce::String, juce::String>> Shelf::libraries() const
{
    std::vector<std::pair<juce::String, juce::String>> all;
    const auto saved = savedLibraries();
    for (const auto& name : builtInLibraries())
        if (! saved.contains (name)) all.push_back ({ name, builtInLibrarySource (name) });
    for (const auto& name : saved) all.push_back ({ name, libraryFileOf (name).loadFileAsString() });
    return all;
}

juce::Result Shelf::write (const juce::String& name, const juce::String& source) const
{
    const auto legal = legalName (name);
    if (legal.isEmpty()) return juce::Result::fail ("A script needs a name.");
    if (! folder.createDirectory().wasOk()) return juce::Result::fail ("The folder " + folder.getFullPathName() + " could not be made.");
    if (! fileOf (legal).replaceWithText (source, false, false, "\n")) return juce::Result::fail (fileOf (legal).getFileName() + " could not be written.");
    return juce::Result::ok();
}

// --- Stage 15f: the debugger ---------------------------------------------------------------------

namespace
{
    /** A script read once, sign by sign: where its statements begin, and its text with everything that is not
        code (comments, texts, regular expressions) blanked out, sign for sign. */
    struct Scanned
    {
        std::vector<juce::juce_wchar> blanked;
        std::vector<std::pair<int, int>> starts;        // line (from 1) and the place of its first sign, for a line on which a statement begins
    };

    bool isWordStart (juce::juce_wchar c)   { return juce::CharacterFunctions::isLetter (c) || c == '_' || c == '$'; }
    bool isWordPart (juce::juce_wchar c)    { return juce::CharacterFunctions::isLetterOrDigit (c) || c == '_' || c == '$'; }

    const juce::StringArray& languageWords()
    {
        static const juce::StringArray words { "break", "case", "catch", "class", "const", "continue", "debugger", "default", "delete", "do", "else", "export", "extends",
                                               "finally", "for", "function", "if", "import", "in", "instanceof", "let", "new", "of", "return", "super", "switch", "this",
                                               "throw", "try", "typeof", "var", "void", "while", "with", "yield", "await", "async", "static", "get", "set",
                                               "true", "false", "null", "undefined", "NaN", "Infinity", "arguments" };
        return words;
    }

    Scanned scan (const juce::String& source)
    {
        enum class Prev { none, semi, openBlock, closeBlock, closeLiteral, caseColon, word, keyword, number, text, closeRound, closeSquare, sign };
        Scanned out;
        std::vector<juce::juce_wchar> t;
        for (auto p = source.getCharPointer(); ! p.isEmpty(); ++p) t.push_back (*p);
        out.blanked = t;
        const int n = (int) t.size();
        auto blank = [&out] (int from, int to) { for (int k = from; k < to; ++k) if (out.blanked[(size_t) k] != '\n' && out.blanked[(size_t) k] != '\r') out.blanked[(size_t) k] = ' '; };

        std::vector<char> open;         // 'B' a block, 'D' the block of a do, 'L' a list in braces, '(' and '[', 'T' a ${ of a text in backticks
        Prev prev = Prev::none;
        juce::String prevWord;
        char lastClosed = 0;
        int line = 1, caseDepth = -1;
        bool lineHasSign = false;

        static const juce::StringArray never { "else", "catch", "finally", "case", "default", "in", "of", "instanceof" };
        static const juce::StringArray afterValue { "const", "let", "var", "if", "for", "return", "switch", "try", "throw", "break", "continue" };

        /** The first sign of a line: does a statement begin with it? */
        auto consider = [&] (int at, bool isWord, const juce::String& word, bool isNumber, const juce::String& sign)
        {
            if (lineHasSign) return;
            lineHasSign = true;
            if (! (open.empty() || open.back() == 'B' || open.back() == 'D')) return;
            if (isWord && never.contains (word)) return;
            if (isWord && word == "while" && prev == Prev::closeBlock && lastClosed == 'D') return;       // (the while of a do)
            const bool opener = sign == "(" || sign == "[", unary = sign == "++" || sign == "--" || sign == "!", brace = sign == "{";
            bool begins = false;
            switch (prev)
            {
                case Prev::none: case Prev::semi: case Prev::openBlock: case Prev::caseColon:   begins = isWord || isNumber || opener || unary || brace; break;
                case Prev::closeBlock:      begins = isWord || isNumber || unary || brace; break;
                case Prev::closeLiteral:    begins = isWord; break;
                case Prev::word: case Prev::number: case Prev::text: case Prev::closeSquare:    begins = isWord && afterValue.contains (word); break;
                case Prev::keyword: case Prev::closeRound: case Prev::sign:                     break;      // (after `if (...)`, `else`, an operator: no place for a call)
            }
            if (begins) out.starts.push_back ({ line, at });
        };

        /** A text in backticks from `i` (after the backtick, or after the } that ends a ${ }) to its end or to its next ${. */
        auto inBackticks = [&] (int& i)
        {
            const int from = i;
            while (i < n)
            {
                const auto c = t[(size_t) i];
                if (c == '\\') { i += 2; continue; }
                if (c == '\n') { ++line; lineHasSign = true; }      // (a line that begins inside a text is no place for a stop)
                if (c == '`') { blank (from, i); ++i; prev = Prev::text; return; }
                if (c == '$' && i + 1 < n && t[(size_t) i + 1] == '{') { blank (from, i); i += 2; open.push_back ('T'); prev = Prev::sign; return; }
                ++i;
            }
            blank (from, juce::jmin (i, n));
            i = n;
        };

        int i = 0;
        while (i < n)
        {
            const auto c = t[(size_t) i];
            if (c == '\n') { ++line; lineHasSign = false; ++i; continue; }
            if (c == ' ' || c == '\t' || c == '\r' || c == 0xfeff || juce::CharacterFunctions::isWhitespace (c)) { ++i; continue; }
            const auto next = i + 1 < n ? t[(size_t) i + 1] : (juce::juce_wchar) 0;
            if (c == '/' && next == '/') { const int from = i; while (i < n && t[(size_t) i] != '\n') ++i; blank (from, i); continue; }
            if (c == '/' && next == '*')
            {
                const int from = i;
                i += 2;
                while (i < n && ! (t[(size_t) i] == '*' && i + 1 < n && t[(size_t) i + 1] == '/')) { if (t[(size_t) i] == '\n') { ++line; lineHasSign = false; } ++i; }
                i = juce::jmin (n, i + 2);
                blank (from, i);
                continue;
            }
            if (c == '"' || c == '\'')
            {
                consider (i, false, {}, false, "text");
                const int from = i++;
                while (i < n && t[(size_t) i] != c && t[(size_t) i] != '\n') i += t[(size_t) i] == '\\' ? 2 : 1;
                i = juce::jmin (n, i);
                blank (from + 1, i);
                if (i < n && t[(size_t) i] == c) ++i;
                prev = Prev::text;
                continue;
            }
            if (c == '`') { consider (i, false, {}, false, "text"); ++i; inBackticks (i); continue; }
            const bool afterAValue = prev == Prev::word || prev == Prev::number || prev == Prev::text || prev == Prev::closeRound || prev == Prev::closeSquare
                                     || prev == Prev::closeLiteral || prev == Prev::closeBlock;
            if (c == '/' && ! afterAValue)
            {
                // A regular expression: to the / that ends it (one inside [ ] does not).
                consider (i, false, {}, false, "text");
                const int from = i++;
                bool inClass = false;
                while (i < n && t[(size_t) i] != '\n' && (inClass || t[(size_t) i] != '/'))
                {
                    if (t[(size_t) i] == '\\') { i += 2; continue; }
                    if (t[(size_t) i] == '[') inClass = true; else if (t[(size_t) i] == ']') inClass = false;
                    ++i;
                }
                i = juce::jmin (n, i);
                if (i < n && t[(size_t) i] == '/') ++i;
                while (i < n && isWordPart (t[(size_t) i])) ++i;
                blank (from, i);
                prev = Prev::text;
                continue;
            }
            if (isWordStart (c))
            {
                const int from = i;
                juce::String word;
                while (i < n && isWordPart (t[(size_t) i])) word << juce::String::charToString (t[(size_t) i++]);
                consider (from, true, word, false, {});
                static const juce::StringArray values { "this", "true", "false", "null", "undefined", "NaN", "Infinity", "arguments", "super", "of", "get", "set", "static", "async" };
                const bool isKeyword = languageWords().contains (word) && ! values.contains (word);
                if ((word == "case" || word == "default") && (open.empty() || open.back() == 'B' || open.back() == 'D')) caseDepth = (int) open.size();
                prev = isKeyword ? Prev::keyword : Prev::word;
                prevWord = word;
                continue;
            }
            if (juce::CharacterFunctions::isDigit (c) || (c == '.' && juce::CharacterFunctions::isDigit (next)))
            {
                consider (i, false, {}, true, {});
                while (i < n && (isWordPart (t[(size_t) i]) || t[(size_t) i] == '.')) ++i;
                prev = Prev::number;
                continue;
            }
            // A sign.
            if (c == '{')
            {
                consider (i, false, {}, false, "{");
                char kind = 'L';
                if (prev == Prev::none || prev == Prev::semi || prev == Prev::openBlock || prev == Prev::closeBlock || prev == Prev::caseColon || prev == Prev::closeRound) kind = 'B';
                else if (prev == Prev::sign && prevWord == "=>") kind = 'B';
                else if (prev == Prev::keyword && (prevWord == "else" || prevWord == "try" || prevWord == "finally" || prevWord == "catch")) kind = 'B';
                else if (prev == Prev::keyword && prevWord == "do") kind = 'D';
                open.push_back (kind);
                prev = kind == 'L' ? Prev::sign : Prev::openBlock;
                prevWord = {};
                ++i;
                continue;
            }
            if (c == '}')
            {
                consider (i, false, {}, false, "}");
                const char kind = open.empty() ? 'B' : open.back();
                if (! open.empty()) open.pop_back();
                ++i;
                if (kind == 'T') { inBackticks (i); continue; }
                lastClosed = kind;
                prev = kind == 'L' ? Prev::closeLiteral : Prev::closeBlock;
                prevWord = {};
                continue;
            }
            if (c == '(' || c == '[')
            {
                consider (i, false, {}, false, juce::String::charToString (c));
                open.push_back ((char) c);
                prev = Prev::sign;
                prevWord = {};
                ++i;
                continue;
            }
            if (c == ')' || c == ']')
            {
                consider (i, false, {}, false, juce::String::charToString (c));
                if (! open.empty()) open.pop_back();
                prev = c == ')' ? Prev::closeRound : Prev::closeSquare;
                prevWord = {};
                ++i;
                continue;
            }
            if (c == ';')
            {
                consider (i, false, {}, false, ";");
                prev = Prev::semi;
                prevWord = {};
                ++i;
                continue;
            }
            if (c == ':' && caseDepth == (int) open.size())
            {
                consider (i, false, {}, false, ":");
                caseDepth = -1;
                prev = Prev::caseColon;
                prevWord = {};
                ++i;
                continue;
            }
            // Anything else: an operator, a comma, a point.
            juce::String sign = juce::String::charToString (c);
            if ((c == '+' && next == '+') || (c == '-' && next == '-') || (c == '=' && next == '>')) sign << juce::String::charToString (next);
            consider (i, false, {}, false, sign);
            i += sign.length();
            // (After x++ a value stands; before it, an operator.)
            if ((sign == "++" || sign == "--") && afterAValue) { prev = Prev::word; prevWord = {}; }
            else { prev = Prev::sign; prevWord = sign; }
        }
        return out;
    }

    juce::String textOf (const std::vector<juce::juce_wchar>& signs, int from, int to)
    {
        juce::String text;
        text.preallocateBytes ((size_t) juce::jmax (0, to - from) * 2);
        for (int k = from; k < to; ++k) text << juce::String::charToString (signs[(size_t) k]);
        return text;
    }
}

std::vector<int> stoppableLines (const juce::String& source)
{
    std::vector<int> lines;
    for (const auto& one : scan (source).starts) lines.push_back (one.first);
    return lines;
}

juce::StringArray namesIn (const juce::String& source)
{
    const auto scanned = scan (source);
    const auto& t = scanned.blanked;
    const int n = (int) t.size();
    juce::StringArray names;
    auto add = [&names] (const juce::String& name)
    {
        if (name.isNotEmpty() && ! languageWords().contains (name) && ! name.startsWith ("__") && names.size() < 60) names.addIfNotAlreadyThere (name);
    };
    /** Every word between `from` and `to` (the names of a list of parameters, or of a pattern in braces or brackets). */
    auto addWords = [&] (int from, int to)
    {
        for (int k = from; k < to;)
        {
            if (! isWordStart (t[(size_t) k])) { ++k; continue; }
            const int start = k;
            while (k < to && isWordPart (t[(size_t) k])) ++k;
            if (start == 0 || t[(size_t) start - 1] != '.') add (textOf (t, start, k));
        }
    };
    auto skipSpace = [&] (int k) { while (k < n && juce::CharacterFunctions::isWhitespace (t[(size_t) k])) ++k; return k; };
    /** From an opening sign to the one that closes it. */
    auto closing = [&] (int k)
    {
        int depth = 0;
        for (; k < n; ++k)
        {
            const auto c = t[(size_t) k];
            if (c == '(' || c == '[' || c == '{') ++depth;
            else if (c == ')' || c == ']' || c == '}') { if (--depth == 0) return k; }
        }
        return n;
    };

    for (int i = 0; i < n;)
    {
        const auto c = t[(size_t) i];
        if (isWordStart (c) && (i == 0 || ! isWordPart (t[(size_t) i - 1])))
        {
            const int start = i;
            while (i < n && isWordPart (t[(size_t) i])) ++i;
            const auto word = textOf (t, start, i);
            if (start > 0 && t[(size_t) start - 1] == '.') continue;
            if (word == "const" || word == "let" || word == "var")
            {
                // The names of one declaration: `let a = 1, b = [2, 3], c;`, or a pattern in braces or brackets.
                int k = skipSpace (i);
                for (;;)
                {
                    if (k < n && (t[(size_t) k] == '{' || t[(size_t) k] == '['))    { const int end = closing (k); addWords (k, end); k = end + 1; }
                    else if (k < n && isWordStart (t[(size_t) k]))                   { const int from = k; while (k < n && isWordPart (t[(size_t) k])) ++k; add (textOf (t, from, k)); }
                    else break;
                    // On to the comma that begins the next name, over what this one is given.
                    int depth = 0;
                    bool more = false;
                    for (; k < n; ++k)
                    {
                        const auto d = t[(size_t) k];
                        if (d == '(' || d == '[' || d == '{') ++depth;
                        else if (d == ')' || d == ']' || d == '}') { if (--depth < 0) break; }
                        else if (depth == 0 && (d == ';' || d == '\n')) break;
                        else if (depth == 0 && d == ',') { more = true; ++k; break; }
                        else if (depth == 0 && isWordStart (d))
                        {
                            // (`for (const x of list)`, `for (const k in o)`: the declaration ends at the word)
                            int e = k; while (e < n && isWordPart (t[(size_t) e])) ++e;
                            const auto w = textOf (t, k, e);
                            if ((w == "of" || w == "in") && (k == 0 || ! isWordPart (t[(size_t) k - 1]))) break;
                            k = e - 1;
                        }
                    }
                    if (! more) break;
                    k = skipSpace (k);
                }
                continue;       // (what the names are given is read on from here: a function may stand in it)
            }
            if (word == "function")
            {
                int k = skipSpace (i);
                if (k < n && t[(size_t) k] == '*') k = skipSpace (k + 1);
                if (k < n && isWordStart (t[(size_t) k])) { while (k < n && isWordPart (t[(size_t) k])) ++k; k = skipSpace (k); }      // (its own name is a function: not shown)
                if (k < n && t[(size_t) k] == '(') { const int end = closing (k); addWords (k + 1, end); i = juce::jmin (n, end + 1); }
                continue;
            }
            if (word == "catch")
            {
                const int k = skipSpace (i);
                if (k < n && t[(size_t) k] == '(') { const int end = closing (k); addWords (k + 1, end); i = juce::jmin (n, end + 1); }
                continue;
            }
            // `x => ...`
            const int k = skipSpace (i);
            if (k + 1 < n && t[(size_t) k] == '=' && t[(size_t) k + 1] == '>') add (word);
            continue;
        }
        if (c == '=' && i + 1 < n && t[(size_t) i + 1] == '>')
        {
            // `(a, b) => ...`: back from the ) to its (.
            int k = i - 1;
            while (k >= 0 && juce::CharacterFunctions::isWhitespace (t[(size_t) k])) --k;
            if (k >= 0 && t[(size_t) k] == ')')
            {
                int depth = 0, from = k;
                for (; from >= 0; --from)
                {
                    if (t[(size_t) from] == ')') ++depth;
                    else if (t[(size_t) from] == '(' && --depth == 0) break;
                }
                if (from >= 0) addWords (from + 1, k);
            }
            i += 2;
            continue;
        }
        ++i;
    }
    return names;
}

juce::String withStops (const juce::String& source, const std::vector<int>& lines, const juce::StringArray&)
{
    const auto scanned = scan (source);
    std::vector<juce::juce_wchar> t;
    for (auto p = source.getCharPointer(); ! p.isEmpty(); ++p) t.push_back (*p);
    juce::String out;
    out.preallocateBytes (t.size() * 2 + lines.size() * 80);
    int from = 0;
    for (const auto& start : scanned.starts)
    {
        if (! std::binary_search (lines.begin(), lines.end(), start.first)) continue;
        out << textOf (t, from, start.second);
        // (The names are read where the line stands: `eval` in a function written there sees what the line sees.)
        // (It is written as an `if`, which cannot be read as going on from the line before, as a bracket could.)
        out << "if(__sa||__sp[" << start.first << "])__at(" << start.first << ",function(__n){return eval(__n)});";
        from = start.second;
    }
    out << textOf (t, from, (int) t.size());
    return out;
}

juce::StringArray wouldChange (const Session& s, const Run& run, int most)
{
    juce::StringArray lines;
    if (! run.ok || run.expression || run.result.trim().isEmpty() || run.parts.trim().isNotEmpty()) return lines;
    juce::var before, after;
    if (juce::JSON::parse (inputOf (s.roll, s.notes, s.reading), before).failed() || juce::JSON::parse (run.result, after).failed() || ! after.isArray()) return lines;
    const auto was = before.getProperty ("notes", juce::var());
    if (! was.isArray() || was.size() == 0) return lines;

    const auto arrow = juce::String::fromUTF8 (" \xe2\x86\x92 ");
    auto number = [] (const juce::var& v)
    {
        if (! isNumber (v)) return v.isVoid() || v.isUndefined() ? juce::String ("none") : v.toString();
        const double x = (double) v;
        return std::abs (x - std::round (x)) < 1.0e-6 ? juce::String ((juce::int64) std::llround (x)) : juce::String (x, 3).trimCharactersAtEnd ("0").trimCharactersAtEnd (".");
    };
    auto place = [&number] (const juce::var& note)
    {
        return "the note at " + number (note.getProperty ("onset", 0)) + " ms, voice " + number (note.getProperty ("voice", 0)) + ", mc " + number (note.getProperty ("mc", 0));
    };
    int more = 0;
    auto say = [&] (const juce::String& line) { if (lines.size() < most) lines.add (line); else ++more; };

    std::vector<int> timesBack ((size_t) was.size(), 0);
    for (int i = 0; i < after.size(); ++i)
    {
        const auto& now = after[i];
        if (now.getDynamicObject() == nullptr) continue;
        const auto idGiven = now.getProperty ("id", juce::var());
        const int id = isNumber (idGiven) && (int) idGiven >= 0 && (int) idGiven < was.size() ? (int) idGiven : -1;
        if (id < 0 || timesBack[(size_t) id]++ > 0)
        {
            say ((id < 0 ? juce::String ("new: ") : "new, made of " + place (was[id]) + ": ")
                 + "voice " + number (now.getProperty ("voice", id >= 0 ? was[id].getProperty ("voice", 0) : juce::var (0)))
                 + ", onset " + number (now.getProperty ("onset", id >= 0 ? was[id].getProperty ("onset", 0) : juce::var (0))) + " ms"
                 + ", mc " + number (now.getProperty ("mc", id >= 0 ? was[id].getProperty ("mc", 0) : juce::var()))
                 + ", dur " + number (now.getProperty ("dur", id >= 0 ? was[id].getProperty ("dur", 0) : juce::var (1000))) + " ms"
                 + ", vel " + number (now.getProperty ("vel", id >= 0 ? was[id].getProperty ("vel", 0) : juce::var (100))));
            continue;
        }
        const auto& old = was[id];
        juce::StringArray changes;
        for (const char* name : { "voice", "onset", "mc", "dur", "vel" })
            if (has (now, name) && ! near (now.getProperty (name, juce::var()), old.getProperty (name, juce::var())))
                changes.add (juce::String (name) + " " + number (old.getProperty (name, juce::var())) + arrow + number (now.getProperty (name, juce::var())));
        if (has (now, "sound") && now.getProperty ("sound", "").toString().trim() != old.getProperty ("sound", "").toString().trim())
            changes.add ("sound \"" + old.getProperty ("sound", "").toString() + "\"" + arrow + "\"" + now.getProperty ("sound", "").toString() + "\"");
        if (has (now, "glide") && ! near (now.getProperty ("glide", juce::var()), old.getProperty ("glide", juce::var()))) changes.add ("another glide");
        if (has (now, "dyn")) changes.add ("dynamics " + now.getProperty ("dyn", "").toString());
        if (has (now, "slots"))
        {
            const auto* held = now.getProperty ("slots", juce::var()).getDynamicObject();
            const auto* wasHeld = old.getProperty ("slots", juce::var()).getDynamicObject();
            juce::StringArray slotsNamed;
            if (held != nullptr)
                for (const auto& p : held->getProperties())
                    if (wasHeld == nullptr || ! wasHeld->hasProperty (p.name) || ! near (p.value, wasHeld->getProperty (p.name))) slotsNamed.add (p.name.toString());
            if (wasHeld != nullptr)
                for (const auto& p : wasHeld->getProperties())
                    if (held == nullptr || ! held->hasProperty (p.name)) slotsNamed.add (p.name.toString() + " (emptied)");
            if (! slotsNamed.isEmpty()) changes.add ((slotsNamed.size() == 1 ? "slot " : "slots ") + slotsNamed.joinIntoString (", ") + " changed");
        }
        if (! changes.isEmpty()) say (place (old) + ": " + changes.joinIntoString ("; "));
    }
    for (int id = 0; id < was.size(); ++id)
        if (timesBack[(size_t) id] == 0) say ("taken out: " + place (was[id]));
    if (more > 0) lines.add ("and " + juce::String (more) + " more");
    return lines;
}

} // namespace maket::script
