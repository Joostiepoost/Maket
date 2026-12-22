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
            if (p.id.isNotEmpty() && result.trackIndex (p.trackId) >= 0) result.placements.push_back (p);      // a block without its track is left out
        }
    // Stage 13a. A surface of before has no strip yet: it gets the one of a new surface.
    result.strip.readVar (object->getProperty ("proportions"), "surface", [&result] (const juce::String& key) { return result.find (key) != nullptr; });
    return juce::Result::ok();
}

} // namespace maket
