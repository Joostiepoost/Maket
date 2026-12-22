// Surface.cpp — see Surface.h.

#include "Surface.h"
#include "Proportion.h"
#include <cmath>

namespace maket
{

double Surface::length() const
{
    double end = 0.0;
    for (const auto& p : placements) end = juce::jmax (end, p.end());
    return end;
}

int Surface::trackIndex (const juce::String& trackId) const
{
    for (size_t i = 0; i < tracks.size(); ++i) if (tracks[i].id == trackId) return (int) i;
    return -1;
}

Placement* Surface::find (const juce::String& placementId)
{
    for (auto& p : placements) if (p.id == placementId) return &p;
    return nullptr;
}

juce::String Surface::newId (const char* prefix) const
{
    juce::Random random;
    for (;;)
    {
        const auto candidate = juce::String (prefix) + juce::String::toHexString (random.nextInt()).paddedLeft ('0', 8).substring (0, 6);
        bool taken = false;
        for (const auto& t : tracks) taken = taken || t.id == candidate;
        for (const auto& p : placements) taken = taken || p.id == candidate;
        if (! taken) return candidate;
    }
}

const Placement* Surface::find (const juce::String& placementId) const
{
    for (const auto& p : placements) if (p.id == placementId) return &p;
    return nullptr;
}

SurfaceTrack& Surface::addTrack()
{
    SurfaceTrack t;
    t.id = newId ("t");
    // "Track" and the next number that no track has yet.
    for (int number = (int) tracks.size() + 1;; ++number)
    {
        t.name = "Track " + juce::String (number);
        bool taken = false;
        for (const auto& other : tracks) taken = taken || other.name == t.name;
        if (! taken) break;
    }
    tracks.push_back (t);
    return tracks.back();
}

void Surface::removeTrack (const juce::String& trackId)
{
    placements.erase (std::remove_if (placements.begin(), placements.end(), [&] (const Placement& p) { return p.trackId == trackId; }), placements.end());
    tracks.erase (std::remove_if (tracks.begin(), tracks.end(), [&] (const SurfaceTrack& t) { return t.id == trackId; }), tracks.end());
}

Placement& Surface::addPlacement (const juce::String& snippetId, const juce::String& trackId, double start, double soundLength)
{
    Placement p;
    p.id = newId ("p");
    p.snippetId = snippetId;
    p.trackId = trackId;
    p.start = juce::jmax (0.0, start);
    p.length = juce::jmax (shortestBlock, soundLength);
    placements.push_back (p);
    return placements.back();
}

void Surface::removePlacement (const juce::String& placementId)
{
    placements.erase (std::remove_if (placements.begin(), placements.end(), [&] (const Placement& p) { return p.id == placementId; }), placements.end());
    // A block that was the strip's frame takes its marks with it, and the strip measures the whole again.
    strip.marks.erase (std::remove_if (strip.marks.begin(), strip.marks.end(), [&] (const ProportionMark& m) { return m.frame == placementId; }), strip.marks.end());
    if (strip.frame == placementId) strip.frame = "surface";
}

// --- Stage 13a: the proportion strip ----------------------------------------------------

ProportionStrip::ProportionStrip() : denominators (proportion::denominatorsUpTo (20)) {}

double Surface::wholeLength() const
{
    return strip.surfaceLength > 0.0 ? strip.surfaceLength : length();
}

ProportionFrame Surface::frame() const
{
    ProportionFrame f;
    if (strip.frame == "span" && strip.spanEnd - strip.spanStart > 1.0e-6)
    {
        f.key = "span"; f.start = strip.spanStart; f.length = strip.spanEnd - strip.spanStart;
        return f;
    }
    if (strip.frame != "surface" && strip.frame != "span")
        if (const auto* block = find (strip.frame))
        {
            f.key = block->id; f.start = block->start; f.length = block->length;
            return f;
        }
    f.key = "surface"; f.start = 0.0; f.length = wholeLength();
    return f;
}

void Surface::frameBlock (const juce::String& placementId)  { if (find (placementId) != nullptr) strip.frame = placementId; }
void Surface::frameSurface()                                { strip.frame = "surface"; }

void Surface::frameSpan (double fromMs, double toMs)
{
    strip.spanStart = juce::jmax (0.0, juce::jmin (fromMs, toMs));
    strip.spanEnd = juce::jmax (fromMs, toMs);
    strip.frame = "span";
}

std::vector<const ProportionMark*> Surface::marksShown() const
{
    std::vector<const ProportionMark*> out;
    const auto key = frame().key;
    for (const auto& m : strip.marks) if (m.frame == key) out.push_back (&m);
    return out;
}

std::vector<double> Surface::stripTimes (double pixelsPerMs) const
{
    std::vector<double> out;
    const auto f = frame();
    if (! f.isValid()) return out;
    out.push_back (f.start);
    out.push_back (f.end());
    for (const auto& k : proportion::ticks (strip.denominators, strip.series, f.length * pixelsPerMs, strip.finer))
        out.push_back (f.at (k.position));
    for (const auto* m : marksShown()) out.push_back (f.at (m->position));
    return out;
}

void Surface::settleMarks (const juce::String& frameKey)
{
    for (int pass = 0; pass < 16; ++pass)
    {
        bool moved = false;
        for (auto& mark : strip.marks)
        {
            if (mark.frame != frameKey) continue;
            bool names = false;
            for (const auto& other : strip.marks)
                names = names || (other.frame == frameKey && other.id != mark.id && proportion::refersTo (mark.expression, other.name));
            if (! names) continue;
            const auto parsed = proportion::parse (mark.expression, [&] (const juce::String& called) -> std::optional<double>
            {
                for (const auto& other : strip.marks)
                    if (other.frame == frameKey && other.id != mark.id && other.name == called) return other.position;
                return std::nullopt;
            });
            if (! parsed.ok) continue;
            const double at = juce::jlimit (0.0, 1.0, parsed.value);
            if (std::abs (at - mark.position) > 1.0e-12) { mark.position = at; moved = true; }
        }
        if (! moved) break;
    }
}

ProportionMark* Surface::findMark (const juce::String& markId)
{
    for (auto& m : strip.marks) if (m.id == markId) return &m;
    return nullptr;
}

juce::String Surface::freeMarkName (const juce::String& prefix) const
{
    const auto key = frame().key;
    for (int number = 1;; ++number)
    {
        const auto candidate = prefix + juce::String (number);
        bool taken = false;
        for (const auto& m : strip.marks) taken = taken || (m.frame == key && m.name == candidate);
        if (! taken) return candidate;
    }
}

ProportionMark* Surface::addMark (const juce::String& markName, double position)
{
    const auto key = frame().key;
    const auto wanted = markName.trim().isEmpty() ? freeMarkName ("m") : markName.trim();
    if (! proportion::isValidName (wanted)) return nullptr;
    for (const auto& m : strip.marks) if (m.frame == key && m.name == wanted) return nullptr;

    ProportionMark mark;
    juce::Random random;
    for (;;)
    {
        mark.id = "k" + juce::String::toHexString (random.nextInt()).paddedLeft ('0', 8).substring (0, 6);
        bool taken = false;
        for (const auto& m : strip.marks) taken = taken || m.id == mark.id;
        if (! taken) break;
    }
    mark.name = wanted;
    mark.frame = key;
    mark.position = juce::jlimit (0.0, 1.0, position);
    mark.expression = proportion::expressionFor (mark.position, strip.denominators);
    strip.marks.push_back (mark);
    return &strip.marks.back();
}

juce::Result Surface::setMark (const juce::String& markId, const juce::String& expression)
{
    auto* mark = findMark (markId);
    if (mark == nullptr) return juce::Result::fail ("That mark is gone.");
    // Other marks of the same frame can be named, never the mark itself or one that names it.
    const auto own = mark->name, frameKey = mark->frame;
    std::function<std::optional<double> (const juce::String&, int)> valueOf = [&] (const juce::String& called, int depth) -> std::optional<double>
    {
        if (called == own || depth > 16) return std::nullopt;
        for (const auto& m : strip.marks)
            if (m.frame == frameKey && m.name == called)
            {
                if (proportion::refersTo (m.expression, own)) return std::nullopt;
                return m.position;
            }
        return std::nullopt;
    };
    const auto parsed = proportion::parse (expression, [&] (const juce::String& called) { return valueOf (called, 0); });
    if (! parsed.ok) return juce::Result::fail (parsed.error);
    if (parsed.value < 0.0 || parsed.value > 1.0) return juce::Result::fail ("A mark lies inside its frame: between 0 and 1.");
    mark->expression = expression.trim();
    mark->position = parsed.value;
    settleMarks (frameKey);
    return juce::Result::ok();
}

void Surface::moveMark (const juce::String& markId, double position)
{
    if (auto* mark = findMark (markId))
    {
        mark->position = juce::jlimit (0.0, 1.0, position);
        mark->expression = proportion::expressionFor (mark->position, strip.denominators);
        settleMarks (mark->frame);
    }
}

juce::Result Surface::renameMark (const juce::String& markId, const juce::String& newName)
{
    auto* mark = findMark (markId);
    if (mark == nullptr) return juce::Result::fail ("That mark is gone.");
    const auto wanted = newName.trim();
    if (wanted == mark->name) return juce::Result::ok();
    if (! proportion::isValidName (wanted))
        return juce::Result::fail ("A mark's name begins with a letter and has letters, digits and _ only; phi, golden, pi, sqrt and of are taken.");
    for (const auto& m : strip.marks)
        if (m.frame == mark->frame && m.name == wanted) return juce::Result::fail ("This frame has a mark called " + wanted + " already.");
    const auto old = mark->name, frameKey = mark->frame;
    mark->name = wanted;
    for (auto& m : strip.marks)
        if (m.frame == frameKey) m.expression = proportion::replaceName (m.expression, old, wanted);
    return juce::Result::ok();
}

void Surface::removeMark (const juce::String& markId)
{
    // What named it keeps its place, written as a number.
    if (const auto* mark = findMark (markId))
    {
        const auto gone = mark->name, frameKey = mark->frame;
        for (auto& m : strip.marks)
            if (m.frame == frameKey && m.id != markId && proportion::refersTo (m.expression, gone))
                m.expression = proportion::expressionFor (m.position, strip.denominators);
    }
    strip.marks.erase (std::remove_if (strip.marks.begin(), strip.marks.end(), [&] (const ProportionMark& m) { return m.id == markId; }), strip.marks.end());
}

int Surface::splitIntoMarks (const juce::String& ratio, const juce::String& prefix)
{
    const auto parts = proportion::parseParts (ratio);
    if (parts.isEmpty()) return 0;
    const auto lead = proportion::isValidName (prefix.trim() + "1") ? prefix.trim() : juce::String ("r");
    int made = 0;
    for (const auto& boundary : proportion::partBoundaries (parts))
    {
        const auto value = proportion::parse (boundary);
        if (! value.ok) continue;
        if (auto* mark = addMark (freeMarkName (lead), value.value))
        {
            mark->expression = boundary;
            ++made;
        }
    }
    return made;
}

double timeFromText (const juce::String& typed)
{
    auto text = typed.trim().removeCharacters ("\"").replaceCharacter (',', '.');
    if (text.endsWithIgnoreCase ("s")) text = text.dropLastCharacters (1).trim();
    if (text.isEmpty()) return -1.0;
    const auto isNumber = [] (const juce::String& t) { return t.isNotEmpty() && t.containsOnly ("0123456789.") && t.retainCharacters (".").length() <= 1 && t != "."; };
    const int cut = text.indexOfAnyOf ("':");
    if (cut < 0) return isNumber (text) ? text.getDoubleValue() * 1000.0 : -1.0;
    const auto minutes = text.substring (0, cut).trim(), seconds = text.substring (cut + 1).trim();
    if (! minutes.containsOnly ("0123456789") || minutes.isEmpty()) return -1.0;
    if (seconds.isNotEmpty() && ! isNumber (seconds)) return -1.0;
    const double s = seconds.getDoubleValue();
    if (s >= 60.0) return -1.0;
    return (minutes.getIntValue() * 60.0 + s) * 1000.0;
}

double snapTime (double ms, const std::vector<double>& targets, double reach, double* caught)
{
    double best = reach, result = ms, target = -1.0;
    for (double t : targets)
        if (std::abs (t - ms) <= best) { best = std::abs (t - ms); result = t; target = t; }
    if (caught != nullptr) *caught = target;
    return result;
}

juce::String Surface::toJson() const
{
    auto* object = new juce::DynamicObject();
    const juce::var root (object);
    object->setProperty ("maket-surface", 1);
    object->setProperty ("id", id);
    object->setProperty ("name", name);
    juce::Array<juce::var> trackList, blockList;
    for (const auto& t : tracks)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("id", t.id); o->setProperty ("name", t.name); o->setProperty ("gainDb", t.gainDb);
        o->setProperty ("pan", t.pan); o->setProperty ("mute", t.mute); o->setProperty ("solo", t.solo);
        trackList.add (juce::var (o));
    }
    for (const auto& p : placements)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("id", p.id); o->setProperty ("snippet", p.snippetId); o->setProperty ("track", p.trackId);
        o->setProperty ("start", p.start); o->setProperty ("offset", p.offset); o->setProperty ("length", p.length);
        o->setProperty ("gainDb", p.gainDb); o->setProperty ("fadeIn", p.fadeIn); o->setProperty ("fadeOut", p.fadeOut);
        blockList.add (juce::var (o));
    }
    object->setProperty ("tracks", trackList);
    object->setProperty ("placements", blockList);
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("shown", strip.shown); o->setProperty ("frame", strip.frame);
        o->setProperty ("surfaceLength", strip.surfaceLength);
        o->setProperty ("spanStart", strip.spanStart); o->setProperty ("spanEnd", strip.spanEnd);
        o->setProperty ("denominators", proportion::formatList (strip.denominators));
        o->setProperty ("finer", strip.finer); o->setProperty ("series", strip.series); o->setProperty ("snap", strip.snap);
        juce::Array<juce::var> markList;
        for (const auto& m : strip.marks)
        {
            auto* k = new juce::DynamicObject();
            k->setProperty ("id", m.id); k->setProperty ("name", m.name); k->setProperty ("frame", m.frame);
            k->setProperty ("proportion", m.expression); k->setProperty ("at", m.position);
            markList.add (juce::var (k));
        }
        o->setProperty ("marks", markList);
        object->setProperty ("proportions", juce::var (o));
    }
    return juce::JSON::toString (root) + "\n";
}

juce::Result Surface::fromJson (const juce::String& text, Surface& result)
{
    const auto parsed = juce::JSON::parse (text);
    auto* object = parsed.getDynamicObject();
    if (object == nullptr || ! object->hasProperty ("maket-surface")) return juce::Result::fail ("This is not a Maket surface file.");

    result = Surface();
    result.id = object->getProperty ("id").toString();
    result.name = object->getProperty ("name").toString();
    if (result.id.isEmpty()) result.id = "main";
    if (auto* list = object->getProperty ("tracks").getArray())
        for (const auto& v : *list)
        {
            SurfaceTrack t;
            t.id = v["id"].toString(); t.name = v["name"].toString();
            t.gainDb = juce::jlimit (-60.0, 12.0, (double) v["gainDb"]); t.pan = juce::jlimit (-1.0, 1.0, (double) v["pan"]);
            t.mute = (bool) v["mute"]; t.solo = (bool) v["solo"];
            if (t.id.isNotEmpty()) result.tracks.push_back (t);
        }
    if (auto* list = object->getProperty ("placements").getArray())
        for (const auto& v : *list)
        {
            Placement p;
            p.id = v["id"].toString(); p.snippetId = v["snippet"].toString(); p.trackId = v["track"].toString();
            p.start = juce::jmax (0.0, (double) v["start"]); p.offset = juce::jmax (0.0, (double) v["offset"]);
            p.length = juce::jmax (shortestBlock, (double) v["length"]);
            p.gainDb = juce::jlimit (-60.0, 24.0, (double) v["gainDb"]);
            p.fadeIn = juce::jmax (0.0, (double) v["fadeIn"]); p.fadeOut = juce::jmax (0.0, (double) v["fadeOut"]);
            if (p.id.isNotEmpty() && result.trackIndex (p.trackId) >= 0) result.placements.push_back (p);      // a block without its track is left out
        }
    // Stage 13a. A surface of before has no strip yet: it gets the one of a new surface.
    if (auto* o = object->getProperty ("proportions").getDynamicObject())
    {
        auto& strip = result.strip;
        strip.shown = ! o->hasProperty ("shown") || (bool) o->getProperty ("shown");
        strip.surfaceLength = juce::jmax (0.0, (double) o->getProperty ("surfaceLength"));
        strip.spanStart = juce::jmax (0.0, (double) o->getProperty ("spanStart"));
        strip.spanEnd = juce::jmax (strip.spanStart, (double) o->getProperty ("spanEnd"));
        if (o->hasProperty ("denominators")) strip.denominators = proportion::parseList (o->getProperty ("denominators").toString());
        strip.finer = ! o->hasProperty ("finer") || (bool) o->getProperty ("finer");
        strip.series = o->getProperty ("series").toString();
        strip.snap = ! o->hasProperty ("snap") || (bool) o->getProperty ("snap");
        const auto frame = o->getProperty ("frame").toString();
        strip.frame = (frame == "span" || result.find (frame) != nullptr) ? frame : juce::String ("surface");
        if (auto* list = o->getProperty ("marks").getArray())
            for (const auto& v : *list)
            {
                ProportionMark m;
                m.id = v["id"].toString(); m.name = v["name"].toString(); m.frame = v["frame"].toString();
                m.expression = v["proportion"].toString();
                m.position = juce::jlimit (0.0, 1.0, (double) v["at"]);
                const bool frameIsThere = m.frame == "surface" || m.frame == "span" || result.find (m.frame) != nullptr;
                if (m.id.isNotEmpty() && proportion::isValidName (m.name) && frameIsThere) result.strip.marks.push_back (m);
            }
    }
    return juce::Result::ok();
}

} // namespace maket
