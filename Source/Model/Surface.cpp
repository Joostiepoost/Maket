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

Placement& Surface::addPlacement (const juce::String& snippetId, const juce::String& trackId, double start, double soundLength, bool ofSound)
{
    Placement p;
    p.id = newId ("p");
    p.snippetId = snippetId;
    p.trackId = trackId;
    p.start = juce::jmax (0.0, start);
    p.length = juce::jmax (shortestBlock, soundLength);
    if (ofSound) p.fadeOut = juce::jmin (standardFade, p.length);
    placements.push_back (p);
    return placements.back();
}

void Surface::removePlacement (const juce::String& given)
{
    // (A copy: the caller may have given the id of the block itself, which is gone after the first line. Found by
    // the memory checker in stage 13b.1.)
    const juce::String placementId = given;
    placements.erase (std::remove_if (placements.begin(), placements.end(), [&] (const Placement& p) { return p.id == placementId; }), placements.end());
    // A block that was the strip's frame takes its marks with it, and the strip measures the whole again.
    strip.marks.erase (std::remove_if (strip.marks.begin(), strip.marks.end(), [&] (const ProportionMark& m) { return m.frame == placementId; }), strip.marks.end());
    if (strip.frame == placementId) strip.frame = "surface";
}

// --- Stage 13b: several blocks at once, a cut, a swap, typed values ----------------------

juce::StringArray Surface::duplicateAfter (const juce::StringArray& ids)
{
    std::vector<Placement> originals;
    for (const auto& one : ids) if (const auto* p = find (one)) originals.push_back (*p);
    juce::StringArray copies;
    if (originals.empty()) return copies;
    double first = originals.front().start, last = originals.front().end();
    for (const auto& p : originals) { first = juce::jmin (first, p.start); last = juce::jmax (last, p.end()); }
    for (const auto& original : originals)
    {
        auto copy = original;
        copy.id = newId ("p");
        copy.start = original.start + (last - first);
        placements.push_back (copy);
        copies.add (copy.id);
    }
    return copies;
}

juce::String Surface::cutAt (const juce::String& placementId, double atMs)
{
    const auto* found = find (placementId);
    if (found == nullptr) return {};
    if (atMs < found->start + shortestBlock || atMs > found->end() - shortestBlock) return {};
    const auto whole = *found;
    auto second = whole;
    second.id = newId ("p");
    second.start = atMs;
    second.offset = whole.offset + (atMs - whole.start) / whole.scale;        // (stage 13c: in the snippet's own time)
    second.length = whole.end() - atMs;
    // Stage 13b.1, as in Projet: each side of the cut gets a short fade, so that a part played without the other
    // does not click; the outer fades stay, within what is left of each part. (Where the two parts still lie
    // together, `buildArrangement` passes these two fades over: the sound runs on unbroken.)
    second.fadeIn = juce::jmin (standardFade, second.length);
    second.fadeOut = juce::jmin (whole.fadeOut, second.length - second.fadeIn);
    auto* first = find (placementId);
    first->length = atMs - whole.start;
    first->fadeOut = juce::jmin (standardFade, first->length);
    first->fadeIn = juce::jmin (whole.fadeIn, first->length - first->fadeOut);
    placements.push_back (second);          // (after this `first` may point nowhere)
    return second.id;
}

bool Surface::swap (const juce::String& a, const juce::String& b)
{
    auto* one = find (a);
    auto* other = find (b);
    if (one == nullptr || other == nullptr || one == other) return false;
    const bool oneFirst = std::abs (one->start - other->start) < 1.0e-9 ? trackIndex (one->trackId) <= trackIndex (other->trackId) : one->start < other->start;
    auto& early = oneFirst ? *one : *other;
    auto& late = oneFirst ? *other : *one;
    const auto earlyTrack = early.trackId, lateTrack = late.trackId;
    const double earlyStart = early.start, lateEnd = late.end();
    late.start = earlyStart;
    late.trackId = earlyTrack;
    early.start = juce::jmax (0.0, lateEnd - early.length);
    early.trackId = lateTrack;
    return true;
}

void Surface::limitMove (const juce::StringArray& ids, double& byMs, int& byTracks, int extraTracks) const
{
    double earliest = -1.0;
    int highest = -1, lowest = -1;
    for (const auto& one : ids)
        if (const auto* p = find (one))
        {
            const int track = trackIndex (p->trackId);
            earliest = earliest < 0.0 ? p->start : juce::jmin (earliest, p->start);
            highest = highest < 0 ? track : juce::jmin (highest, track);
            lowest = juce::jmax (lowest, track);
        }
    if (earliest < 0.0) { byMs = 0.0; byTracks = 0; return; }
    byMs = juce::jmax (byMs, -earliest);
    const int last = (int) tracks.size() - 1 + juce::jmax (0, extraTracks);
    byTracks = juce::jlimit (-highest, juce::jmax (-highest, last - lowest), byTracks);
}

double Surface::typedTime (const juce::String& text, bool asLength, const juce::String& forPlacement) const
{
    const double ms = timeFromText (text);
    if (ms >= 0.0) return ms;
    const auto f = frame();
    if (! strip.shown || ! f.isValid() || f.key == forPlacement) return -1.0;
    const auto part = strip.proportionTyped (f.key, text);
    if (! part.has_value() || *part < 0.0) return -1.0;
    return asLength ? *part * f.length : f.at (*part);
}

juce::String Surface::setStart (const juce::String& placementId, double ms)
{
    auto* p = find (placementId);
    if (p == nullptr) return "That block is no longer on the surface.";
    if (ms < 0.0) return "A block begins at 0 or later.";
    p->start = ms;
    return {};
}

namespace
{
    juce::String outOfReach()
    {
        return "A block of notes can be stretched from " + Surface::scaleText (Surface::smallestScale) + " to " + Surface::scaleText (Surface::largestScale) + ".";
    }
}

juce::String Surface::scaleText (double scale)
{
    return juce::String::fromUTF8 ("\xc3\x97") + juce::String (scale, scale < 0.1 ? 3 : 2);
}

double Surface::typedScale (const juce::String& typed)
{
    auto text = typed.trim().replaceCharacter (',', '.').replace (juce::String::fromUTF8 ("\xc3\x97"), "");
    if (text.startsWithIgnoreCase ("x") || text.startsWith ("*")) text = text.substring (1);
    text = text.trim();
    const bool percent = text.endsWith ("%");
    if (percent) text = text.dropLastCharacters (1).trim();
    const auto number = [] (const juce::String& t) -> double
    {
        if (t.isEmpty() || ! t.containsOnly ("0123456789.") || t.retainCharacters (".").length() > 1 || t == ".") return -1.0;
        return t.getDoubleValue();
    };
    double value = -1.0;
    if (text.containsChar ('/'))
    {
        const double a = number (text.upToFirstOccurrenceOf ("/", false, false).trim());
        const double b = number (text.fromFirstOccurrenceOf ("/", false, false).trim());
        if (a > 0.0 && b > 0.0) value = a / b;
    }
    else value = number (text);
    if (value <= 0.0) return -1.0;
    return percent ? value / 100.0 : value;
}

juce::String Surface::setScale (const juce::String& placementId, double scale)
{
    auto* p = find (placementId);
    if (p == nullptr) return "That block is no longer on the surface.";
    if (! (scale >= smallestScale && scale <= largestScale)) return outOfReach();
    const double length = p->inner() * scale;
    if (length < shortestBlock) return "A block is at least " + juce::String ((int) shortestBlock) + " ms long: at that scale this one would be " + juce::String (length, 1) + " ms.";
    p->scale = scale;
    p->length = length;
    return {};
}

bool Surface::setStretch (const juce::String& placementId, bool stretch)
{
    auto* p = find (placementId);
    if (p == nullptr || p->stretch == stretch) return false;
    p->stretch = stretch;
    return true;
}

void Surface::dragStart (Placement& block, const Placement& from, double byMs, double whole)
{
    juce::ignoreUnused (whole);
    if (from.stretch)
    {
        // The end stays; the same part of the roll fills what is left.
        const double inner = from.inner();
        const double length = juce::jlimit (juce::jmax (shortestBlock, inner * smallestScale), juce::jmax (shortestBlock, juce::jmin (from.end(), inner * largestScale)), from.length - byMs);
        block.start = from.end() - length;
        block.length = length;
        block.offset = from.offset;
        block.scale = length / inner;
        return;
    }
    // The notes (or the sound) stay where they sound; the block begins later or earlier in its snippet.
    const double by = juce::jlimit (-juce::jmin (from.offset * from.scale, from.start), from.length - shortestBlock, byMs);
    block.start = from.start + by;
    block.offset = juce::jmax (0.0, from.offset + by / from.scale);
    block.length = from.length - by;
    block.scale = from.scale;
}

void Surface::dragEnd (Placement& block, const Placement& from, double byMs, double whole)
{
    block.start = from.start;
    block.offset = from.offset;
    if (from.stretch)
    {
        const double inner = from.inner();
        block.length = juce::jlimit (juce::jmax (shortestBlock, inner * smallestScale), juce::jmax (shortestBlock, inner * largestScale), from.length + byMs);
        block.scale = block.length / inner;
        return;
    }
    const double most = whole > 0.0 ? (whole - from.offset) * from.scale : from.length;
    block.length = juce::jlimit (shortestBlock, juce::jmax (shortestBlock, most), from.length + byMs);
    block.scale = from.scale;
}

juce::String Surface::setLength (const juce::String& placementId, double ms, double most)
{
    auto* p = find (placementId);
    if (p == nullptr) return "That block is no longer on the surface.";
    if (ms < shortestBlock) return "A block is at least " + juce::String ((int) shortestBlock) + " ms long.";
    if (p->stretch)
    {
        // Stage 13c: the same part of the roll in another length.
        const double scale = ms / p->inner();
        if (scale < smallestScale || scale > largestScale) return outOfReach();
        p->scale = scale;
        p->length = ms;
        return {};
    }
    if (most > 0.0 && ms > most + 0.0005) return "too long";
    p->length = most > 0.0 ? juce::jmin (ms, most) : ms;
    // A block made shorter keeps its fades within it.
    p->fadeIn = juce::jmin (p->fadeIn, p->length);
    p->fadeOut = juce::jmin (p->fadeOut, p->length - p->fadeIn);
    return {};
}

juce::String Surface::setGain (const juce::String& placementId, double dB)
{
    auto* p = find (placementId);
    if (p == nullptr) return "That block is no longer on the surface.";
    if (dB < -60.0 || dB > 24.0) return "A block's gain lies between -60 and +24 dB.";
    p->gainDb = std::round (dB * 10.0) / 10.0;
    return {};
}

juce::String Surface::setFades (const juce::String& placementId, double fadeInMs, double fadeOutMs)
{
    auto* p = find (placementId);
    if (p == nullptr) return "That block is no longer on the surface.";
    if (fadeInMs < 0.0 || fadeOutMs < 0.0) return "A fade is 0 or longer.";
    if (fadeInMs + fadeOutMs > p->length + 0.0005) return "The two fades together are longer than the block.";
    p->fadeIn = fadeInMs;
    p->fadeOut = juce::jmin (fadeOutMs, p->length - fadeInMs);
    return {};
}

// --- Stage 13a: the proportion strip ----------------------------------------------------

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
void Surface::frameSpan (double fromMs, double toMs)        { strip.frameSpan (fromMs, toMs); }

// The marks and the lines are the strip's own (ProportionStrip.h); the surface says which frame is meant.
std::vector<const ProportionMark*> Surface::marksShown() const                     { return strip.marksOf (frame().key); }
std::vector<double> Surface::stripTimes (double pixelsPerMs) const                  { return strip.times (frame(), pixelsPerMs); }
ProportionMark* Surface::findMark (const juce::String& markId)                      { return strip.findMark (markId); }
juce::String Surface::freeMarkName (const juce::String& prefix) const               { return strip.freeMarkName (frame().key, prefix); }
ProportionMark* Surface::addMark (const juce::String& markName, double position)    { return strip.addMark (frame().key, markName, position); }
juce::Result Surface::setMark (const juce::String& markId, const juce::String& expression)   { return strip.setMark (markId, expression); }
void Surface::moveMark (const juce::String& markId, double position)                { strip.moveMark (markId, position); }
juce::Result Surface::renameMark (const juce::String& markId, const juce::String& newName)   { return strip.renameMark (markId, newName); }
void Surface::removeMark (const juce::String& markId)                               { strip.removeMark (markId); }
int Surface::splitIntoMarks (const juce::String& ratio, const juce::String& prefix) { return strip.splitIntoMarks (frame().key, ratio, prefix); }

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
        // Stage 13c: only written when they are not what a block of before has.
        if (! juce::approximatelyEqual (p.scale, 1.0)) o->setProperty ("scale", p.scale);
        if (p.stretch) o->setProperty ("stretch", true);
        blockList.add (juce::var (o));
    }
    object->setProperty ("tracks", trackList);
    object->setProperty ("placements", blockList);
    object->setProperty ("proportions", strip.toVar());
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
            // Stage 13c. A block of before has neither: it plays at its snippet's own tempo and is a window.
            if (v.hasProperty ("scale")) p.scale = juce::jlimit (smallestScale, largestScale, (double) v["scale"]);
            p.stretch = v.hasProperty ("stretch") && (bool) v["stretch"];
            if (p.id.isNotEmpty() && result.trackIndex (p.trackId) >= 0) result.placements.push_back (p);      // a block without its track is left out
        }
    // Stage 13a. A surface of before has no strip yet: it gets the one of a new surface.
    result.strip.readVar (object->getProperty ("proportions"), "surface", [&result] (const juce::String& key) { return result.find (key) != nullptr; });
    return juce::Result::ok();
}

} // namespace maket
