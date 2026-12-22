// MusicalTime.cpp — see MusicalTime.h.

#include "MusicalTime.h"

#include <algorithm>
#include <cmath>
#include <numeric>

#include "MarkerEdit.h"

namespace maket::musical
{

namespace
{
    const double sameMs = 0.5;          // two moments closer than this are one

    /** A part of a whole note, always in lowest terms. */
    struct Frac
    {
        juce::int64 n = 0, d = 1;
        Frac() = default;
        Frac (juce::int64 num, juce::int64 den)
        {
            if (den < 0) { num = -num; den = -den; }
            if (den == 0) den = 1;
            const auto g = std::gcd (num < 0 ? -num : num, den);
            n = g > 1 ? num / g : num;
            d = g > 1 ? den / g : den;
        }
        double value() const                    { return (double) n / (double) d; }
        Frac operator+ (const Frac& o) const    { return { n * o.d + o.n * d, d * o.d }; }
        Frac operator- (const Frac& o) const    { return { n * o.d - o.n * d, d * o.d }; }
        bool operator< (const Frac& o) const    { return n * o.d < o.n * d; }
        bool isZero() const                     { return n == 0; }
    };

    Frac wholeOf (const bars::Metre& metre)     { return { metre.upper(), metre.lower }; }
    Frac wholeOf (const bars::Figure& figure)   { return { figure.num, figure.den }; }

    bool isPowerOfTwo (juce::int64 n)           { return n > 0 && (n & (n - 1)) == 0; }

    /** Every role that draws the bars or says their tempo: what a re-barring takes out and puts back. */
    bool isBarsRole (const juce::String& role)
    {
        return role == "barline" || role == "timesig" || role == "division" || role == "subdivision" || role == "tempo";
    }

    juce::String trimmedNumber (double value, int decimals)
    {
        auto text = juce::String (value, decimals);
        if (text.containsChar ('.'))
        {
            while (text.endsWithChar ('0')) text = text.dropLastCharacters (1);
            if (text.endsWithChar ('.')) text = text.dropLastCharacters (1);
        }
        return text == "-0" ? juce::String ("0") : text;
    }

    /** A metre for a stretch of music that is no whole bar of the row: 2/4 for a half note after bars of 3/4, 3/8 for
        a dotted quarter. A length that is no count of 64ths is taken as the nearest count of 16ths. */
    bars::Metre metreFor (Frac length, int rowLower)
    {
        if (! isPowerOfTwo (length.d) || length.d > 64)
            length = Frac (juce::jmax ((juce::int64) 1, (juce::int64) std::llround (length.value() * 16.0)), 16);
        const auto lower = std::max<juce::int64> (length.d, isPowerOfTwo (rowLower) ? rowLower : 4);
        bars::Metre metre;
        metre.lower = (int) lower;
        metre.groups = { (int) (length.n * (lower / length.d)) };
        return metre;
    }

    /** Where a moment goes when the bars between `from` and `to` are drawn anew: before them it stays, inside them it
        keeps its count of whole notes from `from`, after them it moves by `delta`. */
    struct Retime
    {
        double from = 0.0, to = 0.0, delta = 0.0;
        const TimeMap* before = nullptr;
        const TimeMap* after = nullptr;

        double at (double t) const
        {
            if (t < from) return t;
            if (t >= to) return t + delta;
            const double wholes = before->wholesAt (t) - before->wholesAt (from);
            return std::min (to + delta, std::max (from, after->msAt (after->wholesAt (from) + wholes)));
        }
    };

    void moveNotes (Roll& roll, const Retime& how, Moved& moved)
    {
        for (auto& voice : roll.voices)
        {
            for (auto& chord : voice.chords)
            {
                const double onset = how.at (chord.onset);
                bool changes = std::abs (onset - chord.onset) > 1.0e-6;
                std::vector<double> lengths;
                for (const auto& note : chord.notes)
                {
                    const double length = std::max (1.0, how.at (chord.onset + note.duration) - onset);
                    lengths.push_back (length);
                    changes = changes || std::abs (length - note.duration) > 1.0e-6;
                }
                if (! changes) continue;
                if (((voice.flags | chord.flags) & flagLocked) != 0) { ++moved.lockedChords; continue; }
                if (chord.onset >= how.from && chord.onset < how.to)
                    moved.largestMs = std::max (moved.largestMs, std::abs (onset - chord.onset));
                chord.onset = onset;
                for (size_t n = 0; n < chord.notes.size(); ++n) chord.notes[n].duration = lengths[n];
                moved.notes += (int) chord.notes.size();
            }
            std::stable_sort (voice.chords.begin(), voice.chords.end(), [] (const Chord& a, const Chord& b) { return a.onset < b.onset; });
        }
    }

    void sortMarkers (Roll& roll)
    {
        std::stable_sort (roll.markers.begin(), roll.markers.end(), [] (const Marker& a, const Marker& b) { return a.position < b.position; });
    }

    /** The markers that are no part of the bars and stand between from and to: taken out, with where each stands on the old
        clock, to be put back when the new bars are drawn. */
    struct Waiting { Marker marker; double ms = 0.0; };
    std::vector<Waiting> takeOutPlainMarkers (Roll& roll, double from, double to)
    {
        std::vector<Waiting> out;
        for (int i = (int) roll.markers.size() - 1; i >= 0; --i)
        {
            const auto& marker = roll.markers[(size_t) i];
            if (isBarsRole (marker.role) || marker.position <= from || marker.position >= to) continue;       // (one at the very start does not move)
            out.insert (out.begin(), Waiting { marker, marker.position });
            roll.markers.erase (roll.markers.begin() + i);
        }
        return out;
    }

    void putBack (Roll& roll, std::vector<Waiting>& waiting, const Retime& how)
    {
        for (auto& w : waiting)
        {
            w.marker.position = std::max (0.0, how.at (w.ms));
            roll.markers.push_back (std::move (w.marker));
        }
        sortMarkers (roll);
    }

    int addMarker (Roll& roll, double ms, const juce::String& role, const juce::String& value = {})
    {
        if (markers::plainRoles().contains (role)) return markers::addWithRole (roll, ms, role);
        const int at = markers::add (roll, ms);
        if (at >= 0) markers::setRole (roll, at, role, value);
        return at;
    }

    /** bach gives the bar of the last bar marker the tempo of the bar before it. When that bar was changed, the last
        one would change with it: a tempo marker at its bar line keeps it as it was. `old` is the bar as it was,
        `nowAt` where it begins now. */
    void keepOpenBar (Roll& roll, const bars::Bar& old, double nowAt)
    {
        if (old.kind != bars::Bar::Kind::open) return;
        const auto layout = bars::layout (roll);
        const auto* now = layout.at (nowAt + 0.25);
        if (now == nullptr || std::abs (now->length() - old.length()) < sameMs) return;
        addMarker (roll, nowAt, "tempo", old.figure.text() + " " + trimmedNumber (old.tempo, 6));
    }

    juce::String cleaned (const juce::String& typed)
    {
        return typed.replace (juce::String::fromUTF8 ("\xe2\x80\x93"), "-").replaceCharacter (',', ' ').replaceCharacter (';', ' ').trim();
    }
}

// --- The clock of the bars ------------------------------------------------------------

double TimeMap::wholesAt (double t) const
{
    if (isEmpty()) return 0.0;
    size_t i = (size_t) (std::upper_bound (ms.begin(), ms.end(), t) - ms.begin());
    i = std::min (std::max<size_t> (i, 1), ms.size() - 1);
    const double span = ms[i] - ms[i - 1];
    if (span <= 0.0) return wholes[i - 1];
    return wholes[i - 1] + (t - ms[i - 1]) * (wholes[i] - wholes[i - 1]) / span;
}

double TimeMap::msAt (double w) const
{
    if (isEmpty()) return 0.0;
    size_t i = (size_t) (std::upper_bound (wholes.begin(), wholes.end(), w) - wholes.begin());
    i = std::min (std::max<size_t> (i, 1), wholes.size() - 1);
    const double span = wholes[i] - wholes[i - 1];
    if (span <= 0.0) return ms[i - 1];
    return ms[i - 1] + (w - wholes[i - 1]) * (ms[i] - ms[i - 1]) / span;
}

TimeMap mapOf (const bars::Layout& layout)
{
    TimeMap map;
    double count = 0.0;
    for (const auto& bar : layout.bars)
    {
        for (size_t b = 0; b < bar.beats.size(); ++b)
        {
            const double end = b + 1 < bar.beats.size() ? bar.beats[b + 1].ms : bar.end;
            if (end - bar.beats[b].ms <= 0.0) continue;         // (a beat without time cannot be told from its neighbour)
            map.ms.push_back (bar.beats[b].ms);
            map.wholes.push_back (count);
            count += bar.beats[b].length.whole();
        }
    }
    if (! map.ms.empty())
    {
        map.ms.push_back (layout.bars.back().end);
        map.wholes.push_back (count);
    }
    return map;
}

// --- The beat grid --------------------------------------------------------------------

juce::Result parseUnits (const juce::String& typed, std::vector<Rational>& units)
{
    juce::StringArray words;
    words.addTokens (cleaned (typed), " \t", "");
    words.removeEmptyStrings();
    if (words.isEmpty()) return juce::Result::fail ("The grid needs a note value, such as 1/16, or a few: 1/16 1/12.");
    std::vector<Rational> read;
    for (const auto& word : words)
    {
        Rational unit;
        if (! Rational::parse (word, unit) || unit.value() > 1.0)
            return juce::Result::fail ("\"" + word + "\" is no note value. A note value is a part of a whole note, such as 1/16, or 1/12 for an eighth of a triplet.");
        bool there = false;
        for (const auto& other : read) there = there || other == unit;
        if (! there) read.push_back (unit);
    }
    units = read;
    return juce::Result::ok();
}

juce::String unitsText (const std::vector<Rational>& units)
{
    juce::StringArray words;
    for (const auto& unit : units) words.add (unit.text());
    return words.joinIntoString (" ");
}

std::vector<double> gridLines (const bars::Layout& layout, const std::vector<Rational>& units)
{
    std::vector<double> lines;
    for (const auto& bar : layout.bars)
        for (size_t b = 0; b < bar.beats.size(); ++b)
        {
            const double from = bar.beats[b].ms;
            const double to = b + 1 < bar.beats.size() ? bar.beats[b + 1].ms : bar.end;
            lines.push_back (from);
            if (to - from <= 0.0) continue;
            for (const auto& unit : units)
            {
                if (unit.value() <= 0.0) continue;
                const int parts = juce::jlimit (1, 512, juce::roundToInt (bar.beats[b].length.whole() / unit.value()));
                for (int k = 1; k < parts; ++k) lines.push_back (from + (to - from) * k / parts);
            }
        }
    if (! layout.bars.empty()) lines.push_back (layout.bars.back().end);
    std::sort (lines.begin(), lines.end());
    std::vector<double> out;
    for (double line : lines)
        if (out.empty() || line - out.back() > 1.0e-6) out.push_back (line);
    return out;
}

// --- A moment as a place in its bar ---------------------------------------------------

juce::String placeText (const bars::Layout& layout, double ms)
{
    const auto* bar = layout.at (ms);
    if (bar == nullptr || bar->beats.empty()) return {};
    size_t b = 0;
    while (b + 1 < bar->beats.size() && bar->beats[b + 1].ms <= ms + 1.0e-9) ++b;
    const double from = bar->beats[b].ms;
    const double to = b + 1 < bar->beats.size() ? bar->beats[b + 1].ms : bar->end;
    auto text = "bar " + juce::String (bar->number) + ", beat " + juce::String ((int) b + 1);
    if (to - from <= 0.0 || ms - from < sameMs) return text;
    const double part = (ms - from) / (to - from);                      // of the beat
    const double wholes = part * bar->beats[b].length.whole();
    const double tolerance = sameMs / (to - from) * bar->beats[b].length.whole();
    for (int den : { 1, 2, 3, 4, 5, 6, 7, 8, 10, 12, 14, 16, 20, 24, 28, 32, 40, 48, 56, 64, 96 })
    {
        const double count = wholes * den;
        const auto nearest = (juce::int64) std::llround (count);
        if (nearest >= 1 && std::abs (count - (double) nearest) <= tolerance * den)
        {
            const Frac value (nearest, den);
            return text + " + " + juce::String (value.n) + "/" + juce::String (value.d);
        }
    }
    return text + " + " + juce::String (juce::roundToInt (part * 100.0)) + " %";
}

juce::Result parsePlace (const bars::Layout& layout, const juce::String& typed, double& ms)
{
    if (layout.isEmpty()) return juce::Result::fail ("The roll has no bars.");
    auto text = typed.toLowerCase().replace ("bar", " ").replace ("beat", " ").replaceCharacter (',', ' ').replaceCharacter ('+', ' ').replaceCharacter ('.', ' ');
    juce::StringArray words;
    words.addTokens (text, " \t", "");
    words.removeEmptyStrings();
    const auto bad = [] { return juce::Result::fail ("A place is typed as the bar, the beat, and a note value after the beat if wanted: 3, or 3 2, or 3 2 1/16."); };
    if (words.isEmpty() || words.size() > 3) return bad();
    if (! words[0].containsOnly ("0123456789")) return bad();
    const int number = words[0].getIntValue();
    const bars::Bar* bar = nullptr;
    for (const auto& other : layout.bars)
        if (other.number == number) bar = &other;
    if (bar == nullptr || bar->beats.empty())
        return juce::Result::fail ("There is no bar " + juce::String (number) + ": the bars go from " + juce::String (layout.bars.front().number) + " to " + juce::String (layout.bars.back().number) + ".");
    int beat = 1;
    if (words.size() >= 2)
    {
        if (! words[1].containsOnly ("0123456789")) return bad();
        beat = words[1].getIntValue();
        if (beat < 1 || beat > (int) bar->beats.size())
            return juce::Result::fail ("Bar " + juce::String (number) + " has " + juce::String ((int) bar->beats.size()) + (bar->beats.size() == 1 ? " beat." : " beats."));
    }
    const size_t b = (size_t) beat - 1;
    const double from = bar->beats[b].ms;
    const double to = b + 1 < bar->beats.size() ? bar->beats[b + 1].ms : bar->end;
    double part = 0.0;
    if (words.size() == 3)
    {
        Rational after;
        if (! Rational::parse (words[2], after)) return bad();
        const double length = bar->beats[b].length.whole();
        if (length <= 0.0 || after.value() >= length - 1.0e-12)
            return juce::Result::fail ("That beat is " + bar->beats[b].length.text() + " long: the note value after it must be shorter.");
        part = after.value() / length;
    }
    ms = std::max (0.0, from + (to - from) * part);
    return juce::Result::ok();
}

// --- The tempo of a bar, with its notes -----------------------------------------------

juce::Result setTempo (Roll& roll, int marker, const juce::String& typed, Moved& moved)
{
    moved = Moved();
    const auto layout = bars::layout (roll);
    const auto* bar = layout.ofMarker (marker);
    if (bar == nullptr) return juce::Result::fail ("No bar begins at this marker.");
    if (bar->kind != bars::Bar::Kind::drawn)
        return juce::Result::fail ("No bar line follows this one, so the bar has no end to move: add the next bar line first.");

    bars::Figure figure = bar->figure;
    double perMinute = 0.0;
    if (const auto r = bars::parseTempo (typed, bar->figure, figure, perMinute); r.failed()) return r;
    const double length = 60000.0 * (bar->metre.whole() / figure.whole()) / perMinute;
    if (length < 1.0) return juce::Result::fail ("At that tempo the bar would be shorter than a millisecond.");

    const double from = bar->start, to = bar->end;
    const double factor = length / (to - from);
    const double delta = length - (to - from);
    const auto before = mapOf (layout);

    auto waiting = takeOutPlainMarkers (roll, from, to);
    for (auto& other : roll.markers)
    {
        if (other.position >= to - sameMs)       other.position += delta;                                    // all that follows
        else if (other.position > from + sameMs) other.position = from + (other.position - from) * factor;  // its divisions
    }
    sortMarkers (roll);
    // A tempo marker at the bar's own bar line (the quantizer writes one for every bar) says the new tempo.
    for (int i = 0; i < (int) roll.markers.size(); ++i)
        if (roll.markers[(size_t) i].role == "tempo" && std::abs (roll.markers[(size_t) i].position - from) <= sameMs)
            markers::setRole (roll, i, "tempo", figure.text() + " " + trimmedNumber (perMinute, 4));
    for (size_t i = 0; i + 1 < layout.bars.size(); ++i)
        if (&layout.bars[i] == bar) keepOpenBar (roll, layout.bars[i + 1], to + delta);

    const auto after = mapOf (bars::layout (roll));
    const Retime how { from, to, delta, &before, &after };
    moveNotes (roll, how, moved);
    putBack (roll, waiting, how);
    moved.afterMs = delta;
    return juce::Result::ok();
}

// --- Re-barring -----------------------------------------------------------------------

juce::Result parseMetres (const juce::String& typed, std::vector<bars::Metre>& metres)
{
    juce::StringArray words;
    words.addTokens (cleaned (typed), " \t", "");
    words.removeEmptyStrings();
    if (words.isEmpty()) return juce::Result::fail ("Type the time signature of the new bars, such as 3/4, or a row of them: 3/4 2/4.");
    std::vector<bars::Metre> read;
    for (const auto& word : words)
    {
        const auto upper = word.upToFirstOccurrenceOf ("/", false, false), lower = word.fromFirstOccurrenceOf ("/", false, false);
        const auto bad = juce::Result::fail ("\"" + word + "\" is no time signature. One is typed as 3/4, or as 2+3/8 for a bar in groups.");
        if (! word.containsChar ('/') || ! lower.containsOnly ("0123456789") || lower.getIntValue() < 1) return bad;
        bars::Metre metre;
        metre.lower = lower.getIntValue();
        if (! isPowerOfTwo (metre.lower) || metre.lower > 64) return juce::Result::fail ("The lower number of a time signature is 1, 2, 4, 8, 16, 32 or 64 (in \"" + word + "\").");
        metre.groups.clear();
        juce::StringArray groups;
        groups.addTokens (upper, "+", "");
        for (const auto& group : groups)
        {
            if (group.isEmpty() || ! group.containsOnly ("0123456789") || group.getIntValue() < 1 || group.getIntValue() > 999) return bad;
            metre.groups.push_back (group.getIntValue());
        }
        if (metre.groups.empty()) return bad;
        read.push_back (metre);
    }
    metres = read;
    return juce::Result::ok();
}

juce::Result parseBarRange (const juce::String& typed, int& from, int& to)
{
    auto text = cleaned (typed).toLowerCase().replace ("bars", " ").replace ("bar", " ").replace ("to", "-").removeCharacters (" \t");
    if (text.isEmpty() || text == "all") { from = 1; to = 0; return juce::Result::ok(); }
    const auto bad = juce::Result::fail ("The bars are typed as \"all\", as 5-12, as 5- (from bar 5 to the end) or as one number.");
    if (! text.containsOnly ("0123456789-") || text.retainCharacters ("-").length() > 1) return bad;
    const auto first = text.upToFirstOccurrenceOf ("-", false, false), last = text.fromFirstOccurrenceOf ("-", false, false);
    if (first.isEmpty() || first.getIntValue() < 1) return bad;
    const int a = first.getIntValue();
    int b = text.containsChar ('-') ? (last.isEmpty() ? 0 : last.getIntValue()) : a;
    if (b != 0 && b < a) return juce::Result::fail ("The last bar comes before the first one.");
    from = a;
    to = b;
    return juce::Result::ok();
}

juce::String RebarFacts::remark() const
{
    juce::String text;
    const auto count = [] (int n) { return juce::String (n) + (n == 1 ? " bar" : " bars"); };
    if (! hadBars)
        text << "Drawn: " << count (barsAfter) << " of " << metres;
    else
    {
        text << (toEnd && firstBar <= 1 ? juce::String ("Re-barred: the ") + count (barsBefore) : "Re-barred: bars " + juce::String (firstBar) + " to " + juce::String (lastBar))
             << (barsBefore == 1 && ! (toEnd && firstBar <= 1) ? " is now " : " are now ") << count (barsAfter) << " of " << metres;
    }
    if (lastMetre.isNotEmpty()) text << " (the last one " << lastMetre << ", what was left)";
    if (tempoText.isNotEmpty()) text << ", at " << tempoText;
    text << ". ";
    switch (tempo)
    {
        case Rebar::Tempo::asItSounds:
            text << "The notes keep their note values";
            if (moved.largestMs < 0.05) text << " and their times.";
            else text << "; where the old tempo changed inside a beat they moved, by " << trimmedNumber (moved.largestMs, 1) << " ms at most.";
            if (barsWithDivisions > 0)
                text << " " << count (barsWithDivisions) << (barsWithDivisions == 1 ? " has" : " have") << " division markers at the beats, so that each beat keeps its own time.";
            break;
        case Rebar::Tempo::notesMove:
            text << "The notes keep their note values and moved in time";
            if (! toEnd && std::abs (moved.afterMs) >= 0.05)
                text << "; what follows went " << trimmedNumber (std::abs (moved.afterMs), 0) << " ms " << (moved.afterMs > 0.0 ? "later" : "earlier");
            text << ".";
            break;
        case Rebar::Tempo::notesStay:
            text << "The notes stayed where they sound, so they have other note values now: quantize to see them.";
            break;
    }
    if (moved.lockedChords > 0)
        text << " " << juce::String (moved.lockedChords) << (moved.lockedChords == 1 ? " locked chord" : " locked chords") << " stayed where " << (moved.lockedChords == 1 ? "it was." : "they were.");
    return text;
}

juce::Result rebar (Roll& roll, const Rebar& how, RebarFacts& facts)
{
    facts = RebarFacts();
    facts.tempo = how.tempo;
    if (how.metres.empty()) return juce::Result::fail ("No time signature is given.");
    for (const auto& metre : how.metres)
        if (metre.upper() < 1 || metre.lower < 1) return juce::Result::fail ("A time signature needs two numbers above zero.");
    {
        juce::StringArray words;
        for (const auto& metre : how.metres) words.add (metre.text());
        facts.metres = words.joinIntoString (how.repeat ? ", " : ", then ");
        if (how.metres.size() > 1 && how.repeat) facts.metres << " in turn";
    }
    const bool withTempo = how.tempo != Rebar::Tempo::asItSounds;
    double wholeMs = 0.0;       // what a whole note lasts at the typed tempo
    if (withTempo)
    {
        if (how.perMinute <= 0.0 || how.figure.whole() <= 0.0) return juce::Result::fail ("The tempo needs a number above zero.");
        wholeMs = 60000.0 / (how.perMinute * how.figure.whole());
        facts.tempoText = how.figure.text() + " = " + trimmedNumber (how.perMinute, 2);
    }
    const auto metreAt = [&how] (int k) -> const bars::Metre&
    {
        const int n = (int) how.metres.size();
        return how.metres[(size_t) (k < n ? k : how.repeat ? k % n : n - 1)];
    };

    const auto before = bars::layout (roll);
    const double musicEnds = roll.length();
    facts.hadBars = ! before.isEmpty();

    // The passage: from `from` to `to` in ms.
    double from = 0.0, to = musicEnds;
    int lo = 0, hi = -1;
    bool toEnd = true;
    Frac passage;               // its length in whole notes, by the bars it has now
    if (before.isEmpty())
    {
        if (how.tempo != Rebar::Tempo::notesStay)
            return juce::Result::fail ("The roll has no bars yet, so its notes have no note values to keep. Take a tempo with \"the notes stay where they sound\": that draws the bars.");
        if (musicEnds <= 0.0) return juce::Result::fail ("The roll has no notes to draw bars over.");
        if (how.fromBar > 1 || how.toBar > 0) return juce::Result::fail ("The roll has no bars yet: leave the bars at \"all\".");
    }
    else
    {
        const int n = (int) before.bars.size();
        lo = -1;
        for (int i = 0; i < n; ++i)
            if (before.bars[(size_t) i].number == std::max (1, how.fromBar)) lo = i;
        if (lo < 0) return juce::Result::fail ("There is no bar " + juce::String (how.fromBar) + ": the roll has " + juce::String (n) + (n == 1 ? " bar." : " bars."));
        hi = n - 1;
        if (how.toBar > 0)
            for (int i = 0; i < n; ++i)
                if (before.bars[(size_t) i].number == how.toBar) hi = i;
        if (hi < lo) return juce::Result::fail ("The last bar comes before the first one.");
        while (lo < hi && before.bars[(size_t) lo].start < -1.0e-6) ++lo;      // a bar that begins before the start of the roll stays implied
        if (before.bars[(size_t) lo].start < -1.0e-6) return juce::Result::fail ("That bar begins before the start of the roll, where no marker can stand.");

        // Does music follow the passage, in bars that are drawn? Else the passage runs to the end of the music.
        bool musicAfter = false;
        for (int i = hi + 1; i < n; ++i) musicAfter = musicAfter || before.bars[(size_t) i].start < musicEnds - 1.0e-6;
        toEnd = ! musicAfter || hi + 1 >= n || before.bars[(size_t) hi + 1].marker < 0;
        if (toEnd)
        {
            hi = n - 1;
            while (hi > lo && before.bars[(size_t) hi].start >= musicEnds - 1.0e-6) --hi;        // (the empty bar after a closing bar line)
        }
        from = before.bars[(size_t) lo].start;
        to = before.bars[(size_t) hi].end;
        for (int i = lo; i <= hi; ++i) passage = passage + wholeOf (before.bars[(size_t) i].metre);
        facts.firstBar = before.bars[(size_t) lo].number;
        facts.lastBar = before.bars[(size_t) hi].number;
        facts.barsBefore = hi - lo + 1;
    }
    facts.toEnd = toEnd;
    const auto beforeMap = mapOf (before);

    // The new bars.
    struct NewBar { double ms = 0.0; bars::Metre metre; std::vector<double> divisions, subdivisions; };
    std::vector<NewBar> made;
    double endMs = to;          // where the last new bar ends
    const int mostBars = 20000;

    if (how.tempo == Rebar::Tempo::notesStay)
    {
        double t = from;
        const double until = toEnd ? std::max (musicEnds, from + 1.0) : to;
        for (int k = 0; t < until - 1.0 && k < mostBars; ++k)
        {
            auto metre = metreAt (k);
            double length = metre.whole() * wholeMs;
            if (length < 1.0) return juce::Result::fail ("At that tempo a bar would be shorter than a millisecond.");
            if (! toEnd && t + length > to + 1.0)
            {
                // The passage ends at a bar line that stays: the last bar takes the metre nearest to the time that is left.
                const int grain = std::max (16, metre.lower);
                const auto units = std::max<juce::int64> (1, std::llround ((to - t) / wholeMs * grain));
                const auto row = metre;
                metre = metreFor (Frac (units, grain), row.lower);
                if (metre != row) facts.lastMetre = metre.text();
                length = to - t;
            }
            made.push_back ({ t, metre, {}, {} });
            t += length;
        }
        endMs = toEnd ? t : to;
    }
    else
    {
        const double first = beforeMap.wholesAt (from);
        Frac done;
        for (int k = 0; done < passage && k < mostBars; ++k)
        {
            auto metre = metreAt (k);
            auto length = wholeOf (metre);
            if (passage < done + length)
            {
                const auto row = metre;
                length = passage - done;
                metre = metreFor (length, row.lower);
                if (metre != row) facts.lastMetre = metre.text();
            }
            NewBar bar;
            bar.metre = metre;
            bar.ms = how.tempo == Rebar::Tempo::asItSounds ? beforeMap.msAt (first + done.value()) : from + done.value() * wholeMs;
            made.push_back (bar);
            done = done + length;
        }
        endMs = how.tempo == Rebar::Tempo::asItSounds ? to : from + passage.value() * wholeMs;
        if (how.tempo == Rebar::Tempo::notesMove && endMs - from < 1.0) return juce::Result::fail ("At that tempo the passage would be shorter than a millisecond.");

        if (how.tempo == Rebar::Tempo::asItSounds)
        {
            // Where the old tempo changes inside a new bar, its beats get markers: each beat keeps its own time.
            Frac at;
            for (size_t j = 0; j < made.size(); ++j)
            {
                auto& bar = made[j];
                const double ends = j + 1 < made.size() ? made[j + 1].ms : endMs;
                const auto beats = bar.metre.beats();
                const double whole = bar.metre.whole();
                std::vector<double> starts;
                std::vector<int> units;         // each beat in parts of the metre's lower number
                bool even = true, countable = true;
                Frac inBar;
                for (const auto& beat : beats)
                {
                    const double ms = beforeMap.msAt (first + at.value() + inBar.value());
                    starts.push_back (ms);
                    even = even && std::abs (ms - (bar.ms + (ends - bar.ms) * (whole > 0.0 ? inBar.value() / whole : 0.0))) < sameMs;
                    const Frac count (beat.num * (juce::int64) bar.metre.lower, beat.den);
                    countable = countable && count.d == 1 && count.n >= 1;
                    units.push_back ((int) count.n);
                    inBar = inBar + wholeOf (beat);
                }
                at = at + wholeOf (bar.metre);
                if (even || beats.size() < 2 || ! countable) continue;
                bool equal = true;
                for (int u : units) equal = equal && u == units[0];
                Frac passed;
                for (size_t b = 0; b < beats.size(); ++b)
                {
                    if (b > 0) bar.divisions.push_back (starts[b]);
                    if (! equal)
                        for (int u = 1; u < units[b]; ++u)      // a beat of three eighths beside one of two: every eighth is marked, as bach reads groups
                            bar.subdivisions.push_back (beforeMap.msAt (first + (at - wholeOf (bar.metre)).value() + passed.value() + (double) u / (double) bar.metre.lower));
                    passed = passed + wholeOf (beats[b]);
                }
                ++facts.barsWithDivisions;
            }
        }
    }
    if (made.empty()) return juce::Result::fail ("There is nothing to re-bar there.");
    const double delta = how.tempo == Rebar::Tempo::notesMove ? endMs - to : 0.0;

    // The metre the music has after the passage, to be kept.
    bars::Metre metreAfter;
    const bool keepMetreAfter = ! toEnd && hi + 1 < (int) before.bars.size();
    if (keepMetreAfter) metreAfter = before.bars[(size_t) hi + 1].metre;

    // The markers: the old bars of the passage go, what follows moves along, the new bars come.
    auto waiting = how.tempo == Rebar::Tempo::notesStay ? std::vector<Waiting>() : takeOutPlainMarkers (roll, from, to);
    for (int i = (int) roll.markers.size() - 1; i >= 0; --i)
    {
        auto& marker = roll.markers[(size_t) i];
        if (isBarsRole (marker.role) && marker.position >= from - sameMs && (toEnd || marker.position < to - sameMs))
            roll.markers.erase (roll.markers.begin() + i);
        else if (marker.position >= to - sameMs && (how.tempo == Rebar::Tempo::notesMove))
            marker.position = std::max (0.0, marker.position + delta);
    }
    sortMarkers (roll);

    if (keepMetreAfter && metreAfter != made.back().metre)
    {
        // The bar after the passage keeps its metre: its marker says so when it did not.
        int barLine = -1;
        bool said = false;
        for (int i = 0; i < (int) roll.markers.size(); ++i)
        {
            const auto& marker = roll.markers[(size_t) i];
            if (std::abs (marker.position - (to + delta)) > 1.0) continue;
            if (marker.role == "timesig") said = true;
            else if (marker.role == "barline") barLine = i;
        }
        if (! said && barLine >= 0) markers::setRole (roll, barLine, "timesig", metreAfter.text());
    }

    bool markerBefore = false;      // a bar line stands before the passage, so the metre in force is known there
    for (int i = 0; i < lo && facts.hadBars; ++i) markerBefore = markerBefore || before.bars[(size_t) i].marker >= 0;
    for (size_t j = 0; j < made.size(); ++j)
    {
        const auto& bar = made[j];
        const bool says = j == 0 ? (! markerBefore || bar.metre != before.bars[(size_t) lo - 1].metre) : bar.metre != made[j - 1].metre;
        if (says) addMarker (roll, bar.ms, "timesig", bar.metre.text());
        else      addMarker (roll, bar.ms, "barline");
        for (double ms : bar.divisions)    addMarker (roll, ms, "division");
        for (double ms : bar.subdivisions) addMarker (roll, ms, "subdivision");
    }
    if (withTempo)
        addMarker (roll, made.front().ms, "tempo", how.figure.text() + " " + trimmedNumber (how.perMinute, 4));
    if (toEnd) addMarker (roll, endMs, "barline");
    else if (keepMetreAfter) keepOpenBar (roll, before.bars[(size_t) hi + 1], to + delta);

    // The notes and the other markers.
    if (how.tempo != Rebar::Tempo::notesStay)
    {
        const auto afterMap = mapOf (bars::layout (roll));
        const Retime retime { from, to, delta, &beforeMap, &afterMap };
        moveNotes (roll, retime, facts.moved);
        putBack (roll, waiting, retime);
    }
    facts.moved.afterMs = delta;
    facts.barsAfter = (int) made.size();
    return juce::Result::ok();
}

} // namespace maket::musical
