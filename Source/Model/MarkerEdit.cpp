// MarkerEdit.cpp — see MarkerEdit.h.

#include "MarkerEdit.h"

#include <algorithm>
#include <cmath>

namespace maket::markers
{

namespace
{
    bool valid (const Roll& roll, int index)    { return index >= 0 && index < (int) roll.markers.size(); }

    /** Sorts by time and tells where the marker that stood at `index` is now. */
    int sorted (Roll& roll, int index)
    {
        std::vector<int> order (roll.markers.size());
        for (size_t i = 0; i < order.size(); ++i) order[i] = (int) i;
        std::stable_sort (order.begin(), order.end(), [&roll] (int a, int b) { return roll.markers[(size_t) a].position < roll.markers[(size_t) b].position; });
        std::vector<Marker> next;
        int now = -1;
        for (size_t i = 0; i < order.size(); ++i)
        {
            if (order[i] == index) now = (int) i;
            next.push_back (std::move (roll.markers[(size_t) order[i]]));
        }
        roll.markers = std::move (next);
        return now;
    }

    void setName (Marker& marker, const juce::String& name)
    {
        marker.names = Llll();
        marker.names.items.push_back (Llll::makeSymbol (name));
    }

    /** Chords in the order of time again (a locked chord that stayed, or one stopped at 0, may stand out of it). */
    void sortChords (Roll& roll)
    {
        for (auto& voice : roll.voices)
            std::stable_sort (voice.chords.begin(), voice.chords.end(), [] (const Chord& a, const Chord& b) { return a.onset < b.onset; });
    }

    void shiftAfter (Roll& roll, double from, double delta, int except)
    {
        for (auto& voice : roll.voices)
            for (auto& chord : voice.chords)
                if (chord.onset >= from && ! ((voice.flags | chord.flags) & flagLocked))
                    chord.onset = std::max (0.0, chord.onset + delta);
        for (int i = 0; i < (int) roll.markers.size(); ++i)
            if (i != except && roll.markers[(size_t) i].position >= from)
                roll.markers[(size_t) i].position = std::max (0.0, roll.markers[(size_t) i].position + delta);
    }
}

juce::String uniqueName (const Roll& roll, const juce::String& base)
{
    auto taken = [&roll] (const juce::String& name)
    {
        for (const auto& marker : roll.markers)
            if (marker.nameAsText() == name) return true;
        return false;
    };
    // "intro" -> "intro 2"; "intro 2" -> "intro 3".
    auto stem = base.trim();
    int number = 2;
    const int space = stem.lastIndexOfChar (' ');
    if (space > 0 && stem.substring (space + 1).containsOnly ("0123456789") && stem.substring (space + 1).isNotEmpty())
    {
        number = stem.substring (space + 1).getIntValue() + 1;
        stem = stem.substring (0, space);
    }
    if (stem.isEmpty()) stem = "marker";
    if (! taken (base.trim()) && base.trim().isNotEmpty()) return base.trim();
    for (;; ++number)
        if (! taken (stem + " " + juce::String (number))) return stem + " " + juce::String (number);
}

int add (Roll& roll, double ms)
{
    Marker marker;
    marker.position = std::max (0.0, ms);
    marker.role = "none";
    setName (marker, uniqueName (roll, "marker 1"));
    roll.markers.push_back (std::move (marker));
    return sorted (roll, (int) roll.markers.size() - 1);
}

bool remove (Roll& roll, int index)
{
    if (! valid (roll, index)) return false;
    roll.markers.erase (roll.markers.begin() + index);
    return true;
}

int move (Roll& roll, int index, double toMs)
{
    if (! valid (roll, index)) return -1;
    roll.markers[(size_t) index].position = std::max (0.0, toMs);
    return sorted (roll, index);
}

int moveWithAfter (Roll& roll, int index, double toMs)
{
    if (! valid (roll, index)) return -1;
    const double from = roll.markers[(size_t) index].position, to = std::max (0.0, toMs);
    shiftAfter (roll, from, to - from, index);
    roll.markers[(size_t) index].position = to;
    sortChords (roll);
    return sorted (roll, index);
}

int stretchBefore (Roll& roll, int index, double toMs)
{
    if (! valid (roll, index)) return -1;
    const double old = roll.markers[(size_t) index].position;
    // The marker before it: the last one that stands earlier.
    double before = 0.0;
    for (const auto& marker : roll.markers)
        if (marker.position < old) before = std::max (before, marker.position);
    const double to = std::max (before + 1.0, toMs);
    if (old - before < 1.0) return moveWithAfter (roll, index, to);      // nothing between them to stretch
    const double factor = (to - before) / (old - before);

    // What lies in the region, before anything moves (their places in the voices stay the same).
    RollSelection region;
    for (int v = 0; v < (int) roll.voices.size(); ++v)
    {
        const auto& voice = roll.voices[(size_t) v];
        for (int c = 0; c < (int) voice.chords.size(); ++c)
            if (voice.chords[(size_t) c].onset >= before && voice.chords[(size_t) c].onset < old)
                for (int n = 0; n < (int) voice.chords[(size_t) c].notes.size(); ++n) region.notes.insert ({ v, c, n });
    }
    shiftAfter (roll, old, to - old, index);
    roll.markers[(size_t) index].position = to;
    if (! region.notes.empty()) edit::dilateTime (roll, region, factor, before, old);
    sortChords (roll);
    return sorted (roll, index);
}

int duplicate (Roll& roll, int index, double atMs)
{
    if (! valid (roll, index)) return -1;
    Marker copy = roll.markers[(size_t) index];
    copy.position = std::max (0.0, atMs);
    const auto name = copy.nameAsText();
    setName (copy, uniqueName (roll, name.isEmpty() ? juce::String ("marker 1") : name));
    roll.markers.push_back (std::move (copy));
    return sorted (roll, (int) roll.markers.size() - 1);
}

juce::Result rename (Roll& roll, int index, const juce::String& name)
{
    if (! valid (roll, index)) return juce::Result::fail ("There is no such marker.");
    if (name.trim().isEmpty()) return juce::Result::fail ("A marker needs a name.");
    setName (roll.markers[(size_t) index], name.trim());
    return juce::Result::ok();
}

const juce::StringArray& plainRoles()
{
    static const juce::StringArray roles { "none", "barline", "division", "subdivision" };
    return roles;
}

juce::Result setRole (Roll& roll, int index, const juce::String& role)
{
    if (! valid (roll, index)) return juce::Result::fail ("There is no such marker.");
    if (! plainRoles().contains (role)) return juce::Result::fail ("\"" + role + "\" is no role Maket can give a marker.");
    auto& marker = roll.markers[(size_t) index];
    marker.role = role;
    marker.hasContent = false;
    marker.content = Llll();
    return juce::Result::ok();
}

double snapTarget (const Roll& roll, double ms, double within)
{
    double best = ms, distance = within;
    auto offer = [&] (double candidate)
    {
        const double d = std::abs (candidate - ms);
        if (d <= distance) { distance = d; best = candidate; }
    };
    for (const auto& voice : roll.voices)
        for (const auto& chord : voice.chords)
        {
            offer (chord.onset);
            for (const auto& note : chord.notes)
            {
                offer (chord.onset + note.duration);
                for (size_t b = 1; b + 1 < note.breakpoints.size(); ++b) offer (chord.onset + note.breakpoints[b].position * note.duration);
            }
        }
    return best;
}

} // namespace maket::markers
