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

const juce::StringArray& allRoles()
{
    static const juce::StringArray roles { "none", "barline", "division", "subdivision", "timesig", "tempo" };
    return roles;
}

juce::String roleTitle (const juce::String& role)
{
    return role == "barline" ? "Bar Line" : role == "division" ? "Measure Division" : role == "subdivision" ? "Measure Subdivision"
         : role == "timesig" ? "Time Signature" : role == "tempo" ? "Tempo" : "None (a plain marker)";
}

juce::String valueText (const Marker& marker)
{
    if (! marker.hasContent || (marker.role != "timesig" && marker.role != "tempo")) return {};
    juce::StringArray words;
    if (marker.content.isList()) for (const auto& item : marker.content.items) words.add (item.toLine());
    else words.add (marker.content.toLine());
    return words.joinIntoString (" ");
}

juce::Result setRole (Roll& roll, int index, const juce::String& role, const juce::String& value)
{
    if (! valid (roll, index)) return juce::Result::fail ("There is no such marker.");
    if (plainRoles().contains (role)) return setRole (roll, index, role);
    if (! allRoles().contains (role)) return juce::Result::fail ("\"" + role + "\" is no role of a marker.");

    auto whole = [] (juce::int64 n) { return Llll::makeInteger (n); };
    auto fraction = [] (juce::int64 num, juce::int64 den)
    {
        Llll item;
        item.kind = Llll::Kind::rational;
        item.num = num;
        item.den = den;
        item.value = (double) num / (double) den;
        return item;
    };
    juce::StringArray words;
    words.addTokens (value.replaceCharacter ('=', ' ').trim(), " \t", "");
    words.removeEmptyStrings();
    Llll content;

    if (role == "timesig")
    {
        // "3 4", "3/4", and "2+3 8" for a numerator in groups.
        if (words.size() == 1 && words[0].containsChar ('/')) { const auto both = words[0]; words.clear(); words.add (both.upToFirstOccurrenceOf ("/", false, false)); words.add (both.fromFirstOccurrenceOf ("/", false, false)); }
        if (words.size() != 2 || ! words[1].containsOnly ("0123456789") || words[1].getIntValue() < 1)
            return juce::Result::fail ("A time signature is two whole numbers, such as 3 4.");
        juce::StringArray groups;
        groups.addTokens (words[0], "+", "");
        Llll numerator;
        for (const auto& group : groups)
        {
            if (group.isEmpty() || ! group.containsOnly ("0123456789") || group.getIntValue() < 1) return juce::Result::fail ("A time signature is two whole numbers, such as 3 4 (or 2+3 8).");
            numerator.items.push_back (whole (group.getIntValue()));
        }
        const int lower = words[1].getIntValue();
        if ((lower & (lower - 1)) != 0) return juce::Result::fail ("The lower number of a time signature is 1, 2, 4, 8, 16 and so on.");
        content.items.push_back (numerator.items.size() == 1 ? numerator.items[0] : numerator);
        content.items.push_back (whole (lower));
    }
    else
    {
        // "60": a quarter note at 60 a minute; "1/8 72": an eighth at 72.
        juce::int64 num = 1, den = 4;
        if (words.size() == 2)
        {
            const auto figure = words[0];
            const auto upper = figure.upToFirstOccurrenceOf ("/", false, false), lower = figure.fromFirstOccurrenceOf ("/", false, false);
            if (! figure.containsChar ('/') || ! upper.containsOnly ("0123456789") || ! lower.containsOnly ("0123456789") || upper.getIntValue() < 1 || lower.getIntValue() < 1)
                return juce::Result::fail ("The note value of a tempo is a fraction of a whole note, such as 1/4 or 3/8.");
            num = upper.getIntValue();
            den = lower.getIntValue();
            words.remove (0);
        }
        const auto beats = words.size() == 1 ? words[0].replaceCharacter (',', '.') : juce::String();
        if (beats.isEmpty() || ! beats.containsOnly ("0123456789.") || beats.retainCharacters (".").length() > 1 || beats.getDoubleValue() <= 0.0)
            return juce::Result::fail ("A tempo is the beats a minute, such as 60, with a note value before it if it is not a quarter: 1/8 72.");
        content.items.push_back (fraction (num, den));
        content.items.push_back (beats.containsChar ('.') ? Llll::makeReal (beats.getDoubleValue()) : whole (beats.getIntValue()));
    }
    auto& marker = roll.markers[(size_t) index];
    marker.role = role;
    marker.content = content;
    marker.hasContent = true;
    return juce::Result::ok();
}

// --- Stage 11a ---------------------------------------------------------------------

juce::String Clip::describe() const
{
    const int count = (int) markers.size();
    auto text = count == 1 ? juce::String ("1 marker") : juce::String (count) + " markers";
    juce::StringArray kinds;
    auto tell = [this, &kinds] (const char* role, const char* one, const char* more)
    {
        int n = 0;
        for (const auto& marker : markers)
            if (marker.role == role) ++n;
        if (n == 1) kinds.add (one);
        else if (n > 1) kinds.add (juce::String (n) + " " + more);
    };
    tell ("barline", "a bar line", "bar lines");
    tell ("timesig", "a time signature", "time signatures");
    tell ("tempo", "a tempo", "tempi");
    tell ("division", "a division", "divisions");
    tell ("subdivision", "a subdivision", "subdivisions");
    if (! kinds.isEmpty()) text << " (" << kinds.joinIntoString (", ") << ")";
    return text;
}

Clip copy (const Roll& roll, const std::set<int>& chosen)
{
    Clip clip;
    for (int index : chosen)
        if (valid (roll, index)) clip.markers.push_back (roll.markers[(size_t) index]);
    std::stable_sort (clip.markers.begin(), clip.markers.end(), [] (const Marker& a, const Marker& b) { return a.position < b.position; });
    return clip;
}

std::set<int> paste (Roll& roll, const Clip& clip, bool keepTimes, double atMs)
{
    std::set<int> pasted;
    if (clip.isEmpty()) return pasted;
    const double shift = keepTimes ? 0.0 : std::max (0.0, atMs) - clip.markers.front().position;
    // The new ones are told apart from the old by their place in the list while it is sorted.
    const size_t before = roll.markers.size();
    for (const auto& source : clip.markers)
    {
        Marker marker = source;
        marker.position = std::max (0.0, source.position + shift);
        const auto name = marker.nameAsText();
        if (name.isNotEmpty()) setName (marker, uniqueName (roll, name));
        roll.markers.push_back (std::move (marker));
    }
    std::vector<int> order (roll.markers.size());
    for (size_t i = 0; i < order.size(); ++i) order[i] = (int) i;
    std::stable_sort (order.begin(), order.end(), [&roll] (int a, int b) { return roll.markers[(size_t) a].position < roll.markers[(size_t) b].position; });
    std::vector<Marker> next;
    for (size_t i = 0; i < order.size(); ++i)
    {
        if ((size_t) order[i] >= before) pasted.insert ((int) i);
        next.push_back (std::move (roll.markers[(size_t) order[i]]));
    }
    roll.markers = std::move (next);
    return pasted;
}

int removeAll (Roll& roll, const std::set<int>& chosen)
{
    int gone = 0;
    for (auto it = chosen.rbegin(); it != chosen.rend(); ++it)      // from the last one back
        if (remove (roll, *it)) ++gone;
    return gone;
}

std::set<int> withRole (const Roll& roll, const juce::String& role)
{
    std::set<int> found;
    for (int i = 0; i < (int) roll.markers.size(); ++i)
    {
        const auto& has = roll.markers[(size_t) i].role;
        if (role.isEmpty() || has == role || (role == "none" && has.isEmpty())) found.insert (i);
    }
    return found;
}

int addWithRole (Roll& roll, double ms, const juce::String& role)
{
    if (! plainRoles().contains (role)) return -1;
    const int at = add (roll, ms);
    if (at >= 0) roll.markers[(size_t) at].role = role;
    return at;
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
