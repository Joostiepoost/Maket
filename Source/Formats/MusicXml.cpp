// MusicXml.cpp — see MusicXml.h.

#include "MusicXml.h"

#include <cmath>
#include <map>
#include <numeric>
#include <set>

#include "../Model/AppInfo.h"
#include "../Model/Dynamics.h"
#include "../Model/DynamicsApply.h"
#include "../Model/VoiceEdit.h"
#include "../Notation/Glides.h"
#include "../Notation/Spelling.h"
#include "../Notation/Staves.h"

namespace maket::musicxml
{

namespace
{
    using R = quantize::Rational;

    R rdiv (const R& a, const R& b)         { return R (a.num * b.den, a.den * b.num); }
    R rmul (const R& a, const R& b)         { return R (a.num * b.num, a.den * b.den); }
    bool isPow2 (juce::int64 x)             { return x > 0 && (x & (x - 1)) == 0; }
    int log2of (juce::int64 x)              { int n = 0; while (x > 1) { x >>= 1; ++n; } return n; }
    int twosIn (juce::int64 x)              { int n = 0; while (x > 0 && x % 2 == 0) { x /= 2; ++n; } return n; }
    /** A number of grid steps that one note value writes: 1, 2, 4 … or 3, 6, 12 … (with a dot). */
    bool plainCount (juce::int64 k)         { if (k <= 0) return false; while (k % 2 == 0) k /= 2; return k == 1 || k == 3; }
    bool plainValue (const R& v)            { return (v.num == 1 || v.num == 3) && isPow2 (v.den); }

    juce::String esc (const juce::String& text)
    {
        return text.replace ("&", "&amp;").replace ("<", "&lt;").replace (">", "&gt;").replace ("\"", "&quot;");
    }

    /** A number without needless zeros: 72, 72.5, 0.125. */
    juce::String number (double value, int decimals = 4)
    {
        auto text = juce::String (value, decimals);
        if (text.containsChar ('.'))
        {
            while (text.endsWithChar ('0')) text = text.dropLastCharacters (1);
            if (text.endsWithChar ('.')) text = text.dropLastCharacters (1);
        }
        return text == "-0" ? juce::String ("0") : text;
    }

    /** The name of a note value: 0 a whole note, 2 a quarter, 3 an eighth; -1 a breve. */
    const char* typeName (int type)
    {
        static const char* const names[] = { "long", "breve", "whole", "half", "quarter", "eighth", "16th", "32nd", "64th", "128th", "256th", "512th", "1024th" };
        return names[juce::jlimit (0, 12, type + 2)];
    }

    // --- The note values of a measure ---

    /** One written rest or chord. */
    struct Chunk
    {
        R start, length;                // in its measure, as it sounds
        int piece = -1, lastPiece = -1; // the pieces of the measure it writes (several whole beats can be one value)
        bool rest = false;
        bool firstOfPiece = true, lastOfPiece = true;
        bool wholeMeasure = false;      // a rest for the whole measure
        int type = 2, dots = 0;
        int actual = 0, normal = 0, normalType = 3;     // a tuplet: so many in the time of so many of that value; 0: none
        bool tupletStart = false, tupletStop = false;
        int box = 0;
        juce::StringArray beams;        // for each level from the first: begin, continue, end, forward hook, backward hook, or empty
        double startMs = 0.0, endMs = 0.0;
    };

    void setValue (Chunk& chunk, const R& written)
    {
        // 1/8: an eighth; 3/16: a dotted eighth. Anything else (it does not arise) is written as the nearest value.
        const bool dotted = written.num == 3;
        const int level = log2of (written.den) - (dotted ? 1 : 0);
        chunk.type = level;
        chunk.dots = dotted ? 1 : 0;
    }

    std::vector<R> boxesOf (const quantize::Measure& measure)
    {
        const R whole (measure.metre.upper(), measure.metre.lower);
        const auto sums = [&whole] (const std::vector<R>& boxes)
        {
            R sum;
            for (const auto& b : boxes) { if (b.num <= 0) return false; sum = sum + b; }
            return ! boxes.empty() && sum == whole;
        };
        if (sums (measure.boxes)) return measure.boxes;
        std::vector<R> beats;
        for (const auto& f : measure.metre.beats()) beats.push_back (R (f.num, f.den));
        if (sums (beats)) return beats;
        return { whole };
    }

    /** True when piece `b` goes on with what piece `a` holds: two rests, or the same notes, all tied. */
    bool continues (const quantize::Measure& measure, int a, int b)
    {
        if (b != a + 1) return false;       // (a grace chord between them: no)
        const auto& one = measure.pieces[(size_t) a];
        const auto& two = measure.pieces[(size_t) b];
        if (one.grace || two.grace) return false;
        if (one.isRest() || two.isRest()) return one.isRest() && two.isRest();
        if (one.notes.size() != two.notes.size()) return false;
        for (size_t i = 0; i < one.notes.size(); ++i)
            if (! one.notes[i].tiedOn || one.notes[i].chord != two.notes[i].chord || one.notes[i].note != two.notes[i].note) return false;
        return true;
    }

    /** A length of `k` grid steps that begins at step `o`, as one value or cut at the strongest places between. */
    void splitSteps (juce::int64 o, juce::int64 k, std::vector<std::pair<juce::int64, juce::int64>>& out)
    {
        if (k <= 0) return;
        if (plainCount (k)) { out.push_back ({ o, k }); return; }
        juce::int64 best = o + 1;
        int weight = -1;
        for (juce::int64 p = o + 1; p < o + k; ++p)
            if (const int w = twosIn (p); w > weight) { weight = w; best = p; }
        splitSteps (o, best - o, out);
        splitSteps (best, o + k - best, out);
    }

    void beamRun (std::vector<Chunk>& chunks, size_t from, size_t to, const R& boxStart)
    {
        if (to - from < 2) return;
        int most = 0;
        for (size_t i = from; i < to; ++i) most = juce::jmax (most, chunks[i].type - 2);
        for (size_t i = from; i < to; ++i)
            for (int level = 0; level < most; ++level) chunks[i].beams.add ({});
        for (int level = 1; level <= most; ++level)
        {
            size_t i = from;
            while (i < to)
            {
                if (chunks[i].type - 2 < level) { ++i; continue; }
                size_t j = i;
                while (j + 1 < to && chunks[j + 1].type - 2 >= level) ++j;
                if (j > i)
                {
                    chunks[i].beams.set (level - 1, "begin");
                    for (size_t k = i + 1; k < j; ++k) chunks[k].beams.set (level - 1, "continue");
                    chunks[j].beams.set (level - 1, "end");
                }
                else
                {
                    // A hook: forward when the note begins a part of the beat as long as two of itself, else backward.
                    bool forward = i == from;
                    if (i != from && i != to - 1)
                    {
                        const auto steps = rdiv (chunks[i].start - boxStart, chunks[i].length);
                        forward = steps.den == 1 && steps.num % 2 == 0;
                    }
                    chunks[i].beams.set (level - 1, forward ? "forward hook" : "backward hook");
                }
                i = j + 1;
            }
        }
    }

    std::vector<Chunk> notate (const quantize::Measure& measure)
    {
        std::vector<Chunk> chunks;
        const R whole (measure.metre.upper(), measure.metre.lower);
        const auto boxes = boxesOf (measure);
        std::vector<R> edge { R() };
        for (const auto& b : boxes) edge.push_back (edge.back() + b);

        // The pieces that have a length, cut at the edges of the beats.
        struct Seg { int piece = 0; int box = 0; R start, length; bool first = true, last = false; };
        std::vector<Seg> segs;
        int timed = 0, onlyPiece = -1;
        {
            R at;
            size_t b = 0;
            for (size_t i = 0; i < measure.pieces.size(); ++i)
            {
                const auto& piece = measure.pieces[i];
                if (piece.grace || piece.length.num <= 0) continue;
                ++timed;
                onlyPiece = (int) i;
                const R end = at + piece.length;
                R from = at;
                bool first = true;
                while (from < end)
                {
                    while (b + 1 < boxes.size() && ! (from < edge[b + 1])) ++b;
                    const R to = (b + 1 < boxes.size() && edge[b + 1] < end) ? edge[b + 1] : end;
                    Seg seg;
                    seg.piece = (int) i;
                    seg.box = (int) b;
                    seg.start = from;
                    seg.length = to - from;
                    seg.first = first;
                    segs.push_back (seg);
                    first = false;
                    from = to;
                }
                if (! segs.empty()) segs.back().last = true;
                at = end;
            }
        }
        if (segs.empty()) return chunks;

        // A measure of silence is one rest.
        if (timed == 1 && measure.pieces[(size_t) onlyPiece].isRest() && measure.pieces[(size_t) onlyPiece].length == whole)
        {
            Chunk chunk;
            chunk.length = whole;
            chunk.piece = chunk.lastPiece = onlyPiece;
            chunk.rest = true;
            chunk.wholeMeasure = true;
            chunk.type = 0;
            chunks.push_back (chunk);
            return chunks;
        }

        const auto full = [&] (const Seg& s) { return s.start == edge[(size_t) s.box] && s.length == boxes[(size_t) s.box]; };

        size_t i = 0;
        while (i < segs.size())
        {
            const int b = segs[i].box;
            const R boxStart = edge[(size_t) b], boxWidth = boxes[(size_t) b];

            // Whole beats in a row that hold the same: one value, when their sum is one.
            if (full (segs[i]))
            {
                size_t best = i;
                R run = segs[i].length, total = run;
                const auto goesOn = [&] (size_t j)
                {
                    if (segs[j].piece == segs[j - 1].piece) return true;       // one piece over several beats
                    return segs[j].first && segs[j - 1].last && continues (measure, segs[j - 1].piece, segs[j].piece);
                };
                for (size_t j = i + 1; j < segs.size() && full (segs[j]) && goesOn (j); ++j)
                {
                    run = run + segs[j].length;
                    if (plainValue (run)) { best = j; total = run; }
                }
                if (best > i)
                {
                    Chunk chunk;
                    chunk.start = segs[i].start;
                    chunk.length = total;
                    chunk.piece = segs[i].piece;
                    chunk.lastPiece = segs[best].piece;
                    chunk.rest = measure.pieces[(size_t) chunk.piece].isRest();
                    chunk.firstOfPiece = segs[i].first;
                    chunk.lastOfPiece = segs[best].last;
                    chunk.box = b;
                    setValue (chunk, total);
                    chunks.push_back (chunk);
                    i = best + 1;
                    continue;
                }
            }

            // One beat: its grid, a tuplet when the grid is no plain division of it.
            size_t end = i;
            while (end < segs.size() && segs[end].box == b) ++end;
            juce::int64 n = 1;
            for (size_t s = i; s < end; ++s)
            {
                n = std::lcm (n, rdiv (segs[s].start - boxStart, boxWidth).den);
                n = std::lcm (n, rdiv (segs[s].start + segs[s].length - boxStart, boxWidth).den);
            }
            const juce::int64 c = boxWidth.num;
            const bool tuplet = ! isPow2 (n / std::gcd (n, c));
            R written;                  // the note value one grid step is written as
            juce::int64 scale = 1;      // grid steps of the writing for one step of the beat's own grid
            juce::int64 normal = 0;
            if (! tuplet)
            {
                const R step = rdiv (boxWidth, R (n));
                written = R (1, step.den);
                scale = step.num;
            }
            else
            {
                normal = c;
                while (normal * 2 <= n) normal *= 2;
                written = rdiv (boxWidth, R (normal));
            }
            const size_t firstChunk = chunks.size();
            for (size_t s = i; s < end; ++s)
            {
                const auto& seg = segs[s];
                const juce::int64 o = rmul (rdiv (seg.start - boxStart, boxWidth), R (n)).num * scale;
                const juce::int64 k = rmul (rdiv (seg.length, boxWidth), R (n)).num * scale;
                std::vector<std::pair<juce::int64, juce::int64>> parts;
                splitSteps (o, k, parts);
                for (size_t p = 0; p < parts.size(); ++p)
                {
                    Chunk chunk;
                    chunk.start = boxStart + rmul (boxWidth, R (parts[p].first, n * scale));
                    chunk.length = rmul (boxWidth, R (parts[p].second, n * scale));
                    chunk.piece = chunk.lastPiece = seg.piece;
                    chunk.rest = measure.pieces[(size_t) seg.piece].isRest();
                    chunk.firstOfPiece = seg.first && p == 0;
                    chunk.lastOfPiece = seg.last && p + 1 == parts.size();
                    chunk.box = b;
                    setValue (chunk, rmul (written, R (parts[p].second)));
                    if (tuplet)
                    {
                        chunk.actual = (int) n;
                        chunk.normal = (int) normal;
                        chunk.normalType = log2of (written.den);
                    }
                    chunks.push_back (chunk);
                }
            }
            if (tuplet && chunks.size() > firstChunk)
            {
                chunks[firstChunk].tupletStart = true;
                chunks.back().tupletStop = true;
            }
            // Beams: the notes shorter than a quarter that follow each other in this beat.
            size_t from = firstChunk;
            while (from < chunks.size())
            {
                if (chunks[from].rest || chunks[from].type < 3) { ++from; continue; }
                size_t to = from;
                while (to < chunks.size() && ! chunks[to].rest && chunks[to].type >= 3) ++to;
                beamRun (chunks, from, to, boxStart);
                from = to;
            }
            i = end;
        }
        return chunks;
    }

    /** Where a place of a measure lies in the roll, in ms. */
    double msOf (const quantize::Measure& measure, const R& place)
    {
        const double whole = measure.metre.whole();
        if (measure.boxes.size() == measure.boxMs.size() && ! measure.boxes.empty())
        {
            R start;
            for (size_t b = 0; b < measure.boxes.size(); ++b)
            {
                const R end = start + measure.boxes[b];
                if (place < end || b + 1 == measure.boxes.size())
                {
                    const double from = measure.boxMs[b];
                    const double to = b + 1 < measure.boxMs.size() ? measure.boxMs[b + 1] : measure.endMs;
                    const double width = measure.boxes[b].value();
                    return width > 0.0 ? from + (place.value() - start.value()) / width * (to - from) : from;
                }
                start = end;
            }
        }
        return whole > 0.0 ? measure.startMs + place.value() / whole * (measure.endMs - measure.startMs) : measure.startMs;
    }

    // --- Pitch ---

    struct Pitch
    {
        int steps = 0, alteration = 0;      // as notation::Spelling
        double alter = 0.0;                 // semitones from the natural note, exact
        double cents = 6000.0;
    };

    Pitch pitchOf (double cents, const juce::String& name, int division)
    {
        const auto spelling = name.isNotEmpty() ? notation::spellAs (name, cents, division) : notation::spell (cents, division);
        Pitch pitch;
        pitch.steps = spelling.steps;
        pitch.alteration = spelling.alteration;
        pitch.alter = (cents - notation::centsOf ({ spelling.steps, 0 })) / 100.0;
        pitch.cents = cents;
        return pitch;
    }

    juce::String pitchXml (const Pitch& pitch)
    {
        const int letter = ((pitch.steps % 7) + 7) % 7;
        const int octave = 4 + (pitch.steps - letter) / 7;
        juce::String xml;
        xml << "<pitch><step>" << juce::String::charToString ((juce::juce_wchar) "CDEFGAB"[letter]) << "</step>";
        if (std::abs (pitch.alter) > 1.0e-6) xml << "<alter>" << number (pitch.alter) << "</alter>";
        xml << "<octave>" << octave << "</octave></pitch>";
        return xml;
    }

    /** MusicXML's name for bach's sign, by eighths of a tone from the natural note. */
    const char* accidentalName (int alteration)
    {
        switch (alteration)
        {
            case 0:  return "natural";
            case 1:  return "natural-up";
            case 2:  return "quarter-sharp";
            case 3:  return "sharp-down";
            case 4:  return "sharp";
            case 5:  return "sharp-up";
            case 6:  return "three-quarters-sharp";
            case 7:  return "double-sharp-down";
            case 8:  return "double-sharp";
            case -1: return "natural-down";
            case -2: return "quarter-flat";
            case -3: return "flat-up";
            case -4: return "flat";
            case -5: return "flat-down";
            case -6: return "three-quarters-flat";
            case -7: return "flat-flat-up";
            case -8: return "flat-flat";
            default: return alteration > 0 ? "double-sharp" : "flat-flat";
        }
    }

    bool glides (const Note& note)
    {
        for (const auto& point : note.breakpoints)
            if (std::abs (point.cents) > 0.5) return true;
        return false;
    }

    /** The pitch of a gliding note at a place along it (0 to 1), in cents from its own pitch. */
    double glideCents (const Note& note, double position)
    {
        const auto& points = note.breakpoints;
        if (points.empty()) return 0.0;
        if (position <= points.front().position) return points.front().cents;
        for (size_t i = 1; i < points.size(); ++i)
        {
            if (position > points[i].position) continue;
            const double span = points[i].position - points[i - 1].position;
            const double t = span > 1.0e-12 ? (position - points[i - 1].position) / span : 1.0;
            return points[i - 1].cents + (points[i].cents - points[i - 1].cents) * notation::slopeCurve (t, points[i].slope);
        }
        return points.back().cents;
    }

    juce::String wordsOf (const Llll& content)
    {
        if (content.isSymbol()) return content.text.trim();
        if (content.isList())
        {
            juce::StringArray words;
            for (const auto& item : content.items)
                if (const auto word = wordsOf (item); word.isNotEmpty()) words.add (word);
            return words.joinIntoString (" ");
        }
        if (content.kind == Llll::Kind::integer) return juce::String (content.num);
        return content.spelling.isNotEmpty() ? content.spelling.trim() : number (content.value);
    }

    int slotOfType (const Roll& roll, const char* type)
    {
        for (const auto& info : roll.slotInfo)
            if (info.type == type) return info.number;
        return 0;
    }

    /** What an articulation of bach's is in MusicXML: the group ("articulations", "ornaments", "technical", or
        "fermata" for the element of its own) and the elements. */
    struct Sign { const char* group; const char* xml; };
    std::vector<Sign> signsOf (const juce::String& bachName)
    {
        const auto n = bachName.toLowerCase();
        if (n == "staccato" || n == "stacc")                    return { { "articulations", "<staccato/>" } };
        if (n == "staccatissimo" || n == "staccmo")             return { { "articulations", "<staccatissimo/>" } };
        if (n == "accent" || n == "acc")                        return { { "articulations", "<accent/>" } };
        if (n == "portato" || n == "port")                      return { { "articulations", "<tenuto/>" } };
        if (n == "martellato" || n == "mart")                   return { { "articulations", "<strong-accent/>" } };
        if (n == "accentstaccato" || n == "accstacc")           return { { "articulations", "<accent/><staccato/>" } };
        if (n == "accentportato" || n == "accport")             return { { "articulations", "<accent/><tenuto/>" } };
        if (n == "portatostaccato" || n == "portstacc")         return { { "articulations", "<detached-legato/>" } };
        if (n == "martellatostaccato" || n == "martstacc")      return { { "articulations", "<strong-accent/><staccato/>" } };
        if (n == "martellatoportato" || n == "martport")        return { { "articulations", "<strong-accent/><tenuto/>" } };
        if (n == "fermata" || n == "ferm")                      return { { "fermata", "<fermata/>" } };
        if (n == "trill" || n == "tr")                          return { { "ornaments", "<trill-mark/>" } };
        if (n == "gruppetto" || n == "grupp")                   return { { "ornaments", "<turn/>" } };
        if (n == "upmordent" || n == "umord")                   return { { "ornaments", "<inverted-mordent/>" } };
        if (n == "downmordent" || n == "dmord")                 return { { "ornaments", "<mordent/>" } };
        if (n == "doublemordent" || n == "mmord")               return { { "ornaments", "<inverted-mordent long=\"yes\"/>" } };
        if (n == "tremolo1" || n == "trem1")                    return { { "ornaments", "<tremolo type=\"single\">1</tremolo>" } };
        if (n == "tremolo2" || n == "trem2")                    return { { "ornaments", "<tremolo type=\"single\">2</tremolo>" } };
        if (n == "tremolo3" || n == "trem3")                    return { { "ornaments", "<tremolo type=\"single\">3</tremolo>" } };
        if (n == "upbowing" || n == "ubow")                     return { { "technical", "<up-bow/>" } };
        if (n == "downbowing" || n == "dbow")                   return { { "technical", "<down-bow/>" } };
        if (n == "harmonic" || n == "harm")                     return { { "technical", "<harmonic/>" } };
        if (n == "lefthandpizzicato" || n == "lhpizz")          return { { "technical", "<stopped/>" } };
        if (n == "bartokpizzicato" || n == "bpizz")             return { { "technical", "<snap-pizzicato/>" } };
        return {};
    }

    /** bach's note head as MusicXML's element; empty for the usual head and for one MusicXML has no name for. */
    juce::String noteheadXml (const juce::String& bachName)
    {
        const auto n = bachName.toLowerCase();
        if (n.isEmpty() || n == "default" || n == "doublewhole" || n == "whole") return {};
        if (n == "none")                                    return "<notehead>none</notehead>";
        if (n == "white")                                   return "<notehead filled=\"no\">normal</notehead>";
        if (n == "black")                                   return "<notehead filled=\"yes\">normal</notehead>";
        if (n == "cross" || n == "x")                       return "<notehead>x</notehead>";
        if (n == "plus")                                    return "<notehead>cross</notehead>";
        if (n.contains ("diamond") || n.contains ("rhombus"))
            return juce::String ("<notehead") + (n.startsWith ("white") ? " filled=\"no\"" : n.startsWith ("black") ? " filled=\"yes\"" : "") + ">diamond</notehead>";
        if (n.contains ("square"))
            return juce::String ("<notehead") + (n.startsWith ("white") ? " filled=\"no\"" : n.startsWith ("black") ? " filled=\"yes\"" : "") + ">square</notehead>";
        if (n.contains ("triangle"))
            return juce::String ("<notehead") + (n.startsWith ("white") ? " filled=\"no\"" : n.startsWith ("black") ? " filled=\"yes\"" : "") + ">triangle</notehead>";
        return {};
    }

    bool isMusicXmlDynamic (const juce::String& word)
    {
        static const char* const known[] = { "p", "pp", "ppp", "pppp", "ppppp", "pppppp", "f", "ff", "fff", "ffff", "fffff", "ffffff", "mp", "mf",
                                             "sf", "sfp", "sfpp", "fp", "rf", "rfz", "sfz", "sffz", "fz", "n", "pf", "sfzp" };
        for (const auto* k : known) if (word == k) return true;
        return false;
    }

    // --- One part ---

    struct PartWriter
    {
        const Roll& roll;
        const int v;
        const Voice& voice;
        const std::vector<quantize::Measure>& measures;
        const WriteOptions& options;
        Written& facts;
        juce::int64 divisions = 1;
        notation::ClefLayout clef;

        using Key = std::pair<int, int>;        // a note of the voice: chord, note
        using Place = std::pair<int, int>;      // a chunk: measure, chunk

        std::vector<std::vector<Chunk>> chunks;
        std::map<Key, std::vector<Place>> placesOf;         // the chunks a note is written in, in order
        std::map<Key, Place> graceBefore;                   // a note that is a grace note only: the chunk it stands before
        std::map<Place, std::vector<std::pair<int, int>>> gracePieces;     // (measure, piece) of them

        struct Direction { Place at; double offset = 0.0; juce::String types; bool above = false; juce::String sound; };
        std::vector<Direction> directions;
        std::map<Place, juce::String> lyricAt;
        std::set<Key> written;

        PartWriter (const Roll& r, int index, const std::vector<quantize::Measure>& m, const WriteOptions& o, Written& f)
            : roll (r), v (index), voice (r.voices[(size_t) index]), measures (m), options (o), facts (f)
        {
            clef = notation::clefLayout (voice.clef.isEmpty() ? juce::String ("G") : voice.clef);
        }

        const Note* noteOf (const Key& key) const
        {
            if (key.first < 0 || key.first >= (int) voice.chords.size()) return nullptr;
            const auto& chord = voice.chords[(size_t) key.first];
            return key.second >= 0 && key.second < (int) chord.notes.size() ? &chord.notes[(size_t) key.second] : nullptr;
        }

        void prepare()
        {
            chunks.resize (measures.size());
            for (size_t m = 0; m < measures.size(); ++m)
            {
                chunks[m] = notate (measures[m]);
                for (auto& chunk : chunks[m])
                {
                    chunk.startMs = msOf (measures[m], chunk.start);
                    chunk.endMs = msOf (measures[m], chunk.start + chunk.length);
                }
            }
            for (size_t m = 0; m < measures.size(); ++m)
                for (size_t ci = 0; ci < chunks[m].size(); ++ci)
                {
                    const auto& chunk = chunks[m][ci];
                    for (const auto& sounding : measures[m].pieces[(size_t) chunk.piece].notes)
                        placesOf[{ sounding.chord, sounding.note }].push_back ({ (int) m, (int) ci });
                }
            // Grace chords: before the first chunk that comes after them.
            for (size_t m = 0; m < measures.size(); ++m)
                for (size_t p = 0; p < measures[m].pieces.size(); ++p)
                {
                    const auto& piece = measures[m].pieces[p];
                    if (! piece.grace || piece.notes.empty()) continue;
                    Place at { -1, -1 };
                    for (size_t ci = 0; ci < chunks[m].size() && at.first < 0; ++ci)
                        if (chunks[m][ci].piece > (int) p) at = { (int) m, (int) ci };
                    for (size_t later = m + 1; later < measures.size() && at.first < 0; ++later)
                        if (! chunks[later].empty()) at = { (int) later, 0 };
                    if (at.first < 0) continue;     // (after the last note of all: left out)
                    gracePieces[at].push_back ({ (int) m, (int) p });
                    for (const auto& sounding : piece.notes)
                        if (placesOf.find ({ sounding.chord, sounding.note }) == placesOf.end())
                            graceBefore[{ sounding.chord, sounding.note }] = at;
                }
        }

        /** The chunk after a chunk, in the voice; the same chunk with its own length as the offset when it is the last. */
        std::pair<Place, double> after (const Place& place) const
        {
            if (place.second + 1 < (int) chunks[(size_t) place.first].size()) return { { place.first, place.second + 1 }, 0.0 };
            for (size_t m = (size_t) place.first + 1; m < chunks.size(); ++m)
                if (! chunks[m].empty()) return { { (int) m, 0 }, 0.0 };
            return { place, chunks[(size_t) place.first][(size_t) place.second].length.value() };
        }

        /** Where a place along a note (0 to 1) lies in the score. False when the note is not in the score. */
        bool anchorOf (const Key& key, double along, Place& place, double& offset) const
        {
            offset = 0.0;
            const auto found = placesOf.find (key);
            if (found == placesOf.end() || found->second.empty())
            {
                const auto grace = graceBefore.find (key);
                if (grace == graceBefore.end()) return false;
                place = grace->second;
                return true;
            }
            const auto& places = found->second;
            if (along <= 1.0e-9) { place = places.front(); return true; }
            if (along < 1.0 - 1.0e-9)
            {
                const auto* note = noteOf (key);
                const double ms = voice.chords[(size_t) key.first].onset + along * (note != nullptr ? note->duration : 0.0);
                for (const auto& p : places)
                {
                    const auto& chunk = chunks[(size_t) p.first][(size_t) p.second];
                    if (ms < chunk.endMs - 1.0e-6)
                    {
                        place = p;
                        const double part = chunk.endMs > chunk.startMs ? juce::jlimit (0.0, 1.0, (ms - chunk.startMs) / (chunk.endMs - chunk.startMs)) : 0.0;
                        offset = part * chunk.length.value();
                        return true;
                    }
                }
            }
            const auto next = after (places.back());
            place = next.first;
            offset = next.second;
            return true;
        }

        /** A note of the chord that is in the score: the wanted one, else the first that is. -1: none. */
        int writtenNoteOf (int chord, int wanted) const
        {
            const auto in = [this, chord] (int n) { return placesOf.count ({ chord, n }) > 0 || graceBefore.count ({ chord, n }) > 0; };
            if (wanted >= 0 && in (wanted)) return wanted;
            for (int n = 0; n < (int) voice.chords[(size_t) chord].notes.size(); ++n)
                if (in (n)) return n;
            return -1;
        }

        void addDirection (const Place& at, double offset, const juce::String& types, bool above)
        {
            Direction d;
            d.at = at;
            d.offset = offset;
            d.types = types;
            d.above = above;
            directions.push_back (d);
        }

        void gatherDynamics()
        {
            const int slot = dynamics::linkedSlots (roll).dynamics;
            if (slot <= 0 || ! options.dynamics) return;
            const auto wrap = [] (const juce::String& inner) { return "<direction-type>" + inner + "</direction-type>"; };

            struct Bearer { int chord = 0, note = 0; dynamics::Dynamics marks; };
            std::vector<Bearer> bearers;
            for (int c = 0; c < (int) voice.chords.size(); ++c)
            {
                const auto& chord = voice.chords[(size_t) c];
                const int holder = dynamics::bearerOf (chord, slot);
                if (holder < 0) continue;
                const auto* value = chord.notes[(size_t) holder].slot (slot);
                if (value == nullptr) continue;
                Bearer bearer;
                bearer.chord = c;
                bearer.note = writtenNoteOf (c, holder);
                bearer.marks = dynamics::fromContent (value->content);
                if (bearer.note >= 0 && ! bearer.marks.isEmpty()) bearers.push_back (std::move (bearer));
            }

            for (size_t b = 0; b < bearers.size(); ++b)
            {
                const auto& bearer = bearers[b];
                const Key key { bearer.chord, bearer.note };
                const auto* note = noteOf (key);
                std::vector<double> points;
                if (note != nullptr)
                    for (size_t i = 1; i < note->breakpoints.size(); ++i) points.push_back (note->breakpoints[i].position);

                bool open = false, openDashes = false;
                int openDirection = 0;
                const auto close = [&] (const Place& at, double offset, bool niente)
                {
                    if (! open) return;
                    addDirection (at, offset, wrap (openDashes ? juce::String ("<dashes type=\"stop\" number=\"1\"/>")
                                                               : juce::String ("<wedge type=\"stop\" number=\"1\"") + (niente ? " niente=\"yes\"" : "") + "/>"), false);
                    open = false;
                };

                const int count = (int) bearer.marks.marks.size();
                for (int i = 0; i < count; ++i)
                {
                    const auto& mark = bearer.marks.marks[(size_t) i];
                    Place at;
                    double offset = 0.0;
                    if (! anchorOf (key, dynamics::placeOf (bearer.marks, i, points), at, offset)) continue;

                    const bool nothing = mark.words.size() == 1 && (mark.words[0] == "o" || mark.words[0] == "0");
                    const int next = dynamics::direction (mark.toNext);
                    const bool nienteEnd = nothing && open && openDirection < 0;        // a diminuendo to nothing
                    const bool nienteStart = nothing && next > 0;                       // a crescendo from nothing
                    close (at, offset, nienteEnd);

                    juce::String types;
                    for (const auto& word : mark.words)
                    {
                        if (word.isEmpty()) continue;
                        if (nothing) { if (! nienteEnd && ! nienteStart) types << wrap ("<dynamics><n/></dynamics>"); continue; }
                        if (isMusicXmlDynamic (word))           types << wrap ("<dynamics><" + word + "/></dynamics>");
                        else if (dynamics::isSign (word))       types << wrap ("<dynamics><other-dynamics>" + esc (word) + "</other-dynamics></dynamics>");
                        else                                    types << wrap ("<words font-style=\"italic\">" + esc (word) + "</words>");
                    }
                    if (types.isNotEmpty()) { addDirection (at, offset, types, false); ++facts.marks; }

                    if (mark.toNext == dynamics::Hairpin::dashed)
                    {
                        addDirection (at, offset, wrap ("<dashes type=\"start\" number=\"1\"/>"), false);
                        open = true;
                        openDashes = true;
                        openDirection = 0;
                    }
                    else if (next != 0)
                    {
                        const bool dashed = mark.toNext == dynamics::Hairpin::crescendoDashed || mark.toNext == dynamics::Hairpin::diminuendoDashed;
                        addDirection (at, offset, wrap (juce::String ("<wedge type=\"") + (next > 0 ? "crescendo" : "diminuendo") + "\" number=\"1\""
                                                        + (dashed ? " line-type=\"dashed\"" : "") + (nienteStart ? " niente=\"yes\"" : "") + "/>"), false);
                        open = true;
                        openDashes = false;
                        openDirection = next;
                        ++facts.hairpins;
                    }
                }
                // A hairpin after the last mark runs on to the next chord that has dynamics, else to the end of its note.
                if (open)
                {
                    Place at;
                    double offset = 0.0;
                    bool found = false;
                    if (b + 1 < bearers.size())
                        found = anchorOf ({ bearers[b + 1].chord, bearers[b + 1].note }, 0.0, at, offset);
                    if (! found) found = anchorOf (key, 1.0, at, offset);
                    if (found) close (at, offset, false);
                }
            }
        }

        void gatherTexts()
        {
            juce::String technique;
            bool hyphenBefore = false;
            for (int c = 0; c < (int) voice.chords.size(); ++c)
            {
                const int n = writtenNoteOf (c, -1);
                if (n < 0) continue;
                Place at;
                double offset = 0.0;
                if (! anchorOf ({ c, n }, 0.0, at, offset)) continue;
                if (options.texts)
                {
                    if (auto lyric = dynamics::textOf (roll, v, c, dynamics::Kind::lyrics).trim(); lyric.isNotEmpty() && placesOf.count ({ c, n }) > 0)
                    {
                        const bool hyphen = lyric.endsWithChar ('-') && lyric.length() > 1;
                        if (hyphen) lyric = lyric.dropLastCharacters (1).trim();
                        const char* syllabic = hyphen ? (hyphenBefore ? "middle" : "begin") : (hyphenBefore ? "end" : "single");
                        hyphenBefore = hyphen;
                        lyricAt[at] = juce::String ("<lyric number=\"1\"><syllabic>") + syllabic + "</syllabic><text>" + esc (lyric) + "</text></lyric>";
                        ++facts.texts;
                    }
                    if (const auto words = dynamics::textOf (roll, v, c, dynamics::Kind::annotation).trim(); words.isNotEmpty())
                    {
                        addDirection (at, 0.0, "<direction-type><words>" + esc (words) + "</words></direction-type>", true);
                        ++facts.texts;
                    }
                }
                if (options.technique)
                {
                    juce::String name;
                    for (const auto& note : voice.chords[(size_t) c].notes)
                        if (const auto* value = note.slot (1); value != nullptr && name.isEmpty()) name = wordsOf (value->content);
                    if (name.isNotEmpty() && name != technique)
                    {
                        addDirection (at, 0.0, "<direction-type><words>" + esc (name) + "</words></direction-type>", true);
                        technique = name;
                        ++facts.texts;
                    }
                }
            }
        }

        /** The staff a note head is written on, where the clef has several (from 1, the upper one): the staff it lies on,
            else the nearest; a note just as far from two staves (middle C between G and F) goes to the upper one. As bach
            draws them, and as its own MusicXML has them: the notes of one chord may stand on different staves. */
        int staffOf (int step) const
        {
            if (clef.numStaves() < 2) return 1;
            int best = 1, nearest = 1 << 30;
            for (int s = 0; s < clef.numStaves(); ++s)
            {
                const auto& staff = clef.staves[(size_t) s];
                const int away = step > staff.topLineStep ? step - staff.topLineStep : step < staff.bottomLineStep() ? staff.bottomLineStep() - step : 0;
                if (away < nearest) { nearest = away; best = s + 1; }
            }
            return best;
        }
        juce::String staffXml (int staff) const
        {
            return clef.numStaves() > 1 ? "<staff>" + juce::String (staff) + "</staff>" : juce::String();
        }

        juce::String clefXml() const
        {
            juce::String xml;
            for (int s = 0; s < clef.numStaves(); ++s)
            {
                const auto& staff = clef.staves[(size_t) s];
                xml << "<clef" << (clef.numStaves() > 1 ? " number=\"" + juce::String (s + 1) + "\"" : juce::String()) << ">";
                if (staff.sign == notation::ClefSign::percussion)       xml << "<sign>percussion</sign>";
                else if (staff.sign == notation::ClefSign::none)        xml << "<sign>none</sign>";
                else
                {
                    xml << "<sign>" << (staff.sign == notation::ClefSign::g ? "G" : staff.sign == notation::ClefSign::f ? "F" : "C") << "</sign>"
                        << "<line>" << ((staff.clefLineStep - staff.bottomLineStep()) / 2 + 1) << "</line>";
                    if (staff.octaves != 0) xml << "<clef-octave-change>" << staff.octaves << "</clef-octave-change>";
                }
                xml << "</clef>";
            }
            return xml;
        }

        juce::int64 durationOf (const R& length) const   { return rmul (length, R (4 * divisions)).num; }

        static juce::String metronomeXml (const quantize::TempoMark& mark)
        {
            const R figure (mark.figure.num, mark.figure.den);
            juce::String unit;
            double value = mark.value;
            if ((figure.num == 1 || figure.num == 3 || figure.num == 7) && isPow2 (figure.den))
            {
                const int dots = figure.num == 1 ? 0 : figure.num == 3 ? 1 : 2;
                unit << "<beat-unit>" << typeName (log2of (figure.den) - dots) << "</beat-unit>";
                for (int d = 0; d < dots; ++d) unit << "<beat-unit-dot/>";
            }
            else
            {
                unit << "<beat-unit>quarter</beat-unit>";
                value = mark.value * figure.value() * 4.0;
            }
            return "<direction placement=\"above\"><direction-type><metronome>" + unit + "<per-minute>" + number (value) + "</per-minute></metronome></direction-type>";
        }

        /** A note head of a chunk. */
        struct Head
        {
            Key key;                        // the note of the roll it stands for (the first, when it stands for several)
            std::vector<Key> keys;          // all of them
            const Note* note = nullptr;
            Pitch pitch;
            bool from = false, on = false;  // tied from the chunk before, tied on to the next
            bool gliding = false;
            int staff = 1;
        };
        std::vector<std::vector<std::vector<Head>>> allHeads;      // by measure and chunk

        /** The heads of every chunk. Two notes of the roll that sound at the same written pitch (one still sounds
            while the next is struck) are one head: a chord cannot hold the same note twice. Where a note is struck
            on a pitch that still sounds, the head is a new one: the tie from the chunk before stops there. */
        void layHeads()
        {
            allHeads.assign (measures.size(), {});
            std::set<Key> tiedIn;                   // the notes that go on into the chunk at hand
            std::vector<std::vector<Head>*> inOrder;
            for (size_t m = 0; m < measures.size(); ++m)
            {
                const auto& measure = measures[m];
                allHeads[m].resize (chunks[m].size());
                for (size_t ci = 0; ci < chunks[m].size(); ++ci)
                {
                    const auto& chunk = chunks[m][ci];
                    const auto& piece = measure.pieces[(size_t) chunk.piece];
                    const auto& lastPiece = measure.pieces[(size_t) chunk.lastPiece];
                    std::vector<Head> heads;
                    std::set<Key> goingOn;
                    for (size_t k = 0; k < piece.notes.size(); ++k)
                    {
                        Head head;
                        head.key = { piece.notes[k].chord, piece.notes[k].note };
                        head.keys.push_back (head.key);
                        head.note = noteOf (head.key);
                        if (head.note == nullptr) continue;
                        head.from = tiedIn.count (head.key) > 0;
                        head.on = ! chunk.lastOfPiece;
                        if (chunk.lastOfPiece)
                            for (const auto& s : lastPiece.notes)
                                if (s.chord == head.key.first && s.note == head.key.second) head.on = s.tiedOn;
                        head.gliding = options.glides && glides (*head.note);
                        double cents = head.note->cents;
                        if (head.gliding && head.from && head.note->duration > 0.0)
                            cents += glideCents (*head.note, juce::jlimit (0.0, 1.0, (chunk.startMs - voice.chords[(size_t) head.key.first].onset) / head.note->duration));
                        head.pitch = pitchOf (cents, head.from ? juce::String() : head.note->pitchName, options.toneDivision);
                        head.staff = staffOf (head.pitch.steps);
                        if (head.on) goingOn.insert (head.key);
                        heads.push_back (head);
                    }
                    tiedIn = std::move (goingOn);
                    std::stable_sort (heads.begin(), heads.end(), [] (const Head& a, const Head& b) { return a.pitch.cents < b.pitch.cents; });
                    auto& kept = allHeads[m][ci];
                    for (const auto& head : heads)
                    {
                        // (a gliding note stays by itself: its pieces are held together by lines, not by ties)
                        Head* same = nullptr;
                        for (auto& other : kept)
                            if (! head.gliding && ! other.gliding && other.pitch.steps == head.pitch.steps && other.pitch.alteration == head.pitch.alteration) same = &other;
                        if (same == nullptr) { kept.push_back (head); continue; }
                        same->keys.push_back (head.key);
                        same->from = same->from && head.from;
                        same->on = same->on || head.on;
                    }
                    inOrder.push_back (&kept);
                }
            }
            // A tie needs both its ends: where the next chunk strikes the pitch anew, or does not hold it, none leaves.
            for (size_t i = 0; i < inOrder.size(); ++i)
                for (auto& head : *inOrder[i])
                {
                    if (! head.on) continue;
                    const Head* next = nullptr;
                    if (i + 1 < inOrder.size())
                        for (const auto& other : *inOrder[i + 1])
                            for (const auto& key : other.keys)
                                if (std::find (head.keys.begin(), head.keys.end(), key) != head.keys.end()) next = &other;
                    if (next == nullptr || ! next->from) head.on = false;
                }
            for (size_t i = 1; i < inOrder.size(); ++i)
                for (auto& head : *inOrder[i])
                {
                    if (! head.from) continue;
                    bool held = false;
                    for (const auto& other : *inOrder[i - 1])
                        if (other.on)
                            for (const auto& key : other.keys)
                                held = held || std::find (head.keys.begin(), head.keys.end(), key) != head.keys.end();
                    if (! held) head.from = false;
                }
        }

        juce::String write()
        {
            prepare();
            layHeads();
            gatherDynamics();
            gatherTexts();

            const int articulationSlot = options.signs ? slotOfType (roll, "articulations") : 0;
            const int noteheadSlot = options.signs ? slotOfType (roll, "notehead") : 0;

            juce::String xml;
            std::map<Key, int> glideLines;          // the gliding notes that sound, each with the number of its line
            int lastStaff = 1;
            const bars::Metre* metreBefore = nullptr;

            for (size_t m = 0; m < measures.size(); ++m)
            {
                const auto& measure = measures[m];
                xml << "<measure number=\"" << (int) (m + 1) << "\">\n";
                {
                    juce::String attributes;
                    if (m == 0) attributes << "<divisions>" << divisions << "</divisions><key><fifths>0</fifths></key>";
                    if (metreBefore == nullptr || *metreBefore != measure.metre)
                    {
                        juce::StringArray groups;
                        for (const int g : measure.metre.groups) groups.add (juce::String (g));
                        attributes << "<time><beats>" << groups.joinIntoString ("+") << "</beats><beat-type>" << measure.metre.lower << "</beat-type></time>";
                    }
                    if (m == 0)
                    {
                        if (clef.numStaves() > 1) attributes << "<staves>" << clef.numStaves() << "</staves>";
                        attributes << clefXml();
                    }
                    if (attributes.isNotEmpty()) xml << "<attributes>" << attributes << "</attributes>\n";
                    metreBefore = &measure.metre;
                }

                std::map<int, int> accidentals;     // step → the alteration that holds in this measure
                const auto accidentalFor = [&accidentals] (const Pitch& pitch, bool tiedFromBefore) -> juce::String
                {
                    if (tiedFromBefore) return {};
                    const auto found = accidentals.find (pitch.steps);
                    const int holds = found != accidentals.end() ? found->second : 0;
                    if (holds == pitch.alteration) return {};
                    accidentals[pitch.steps] = pitch.alteration;
                    return juce::String ("<accidental>") + accidentalName (pitch.alteration) + "</accidental>";
                };

                std::vector<bool> tempoDone (measure.tempi.size(), false);
                for (size_t ci = 0; ci < chunks[m].size(); ++ci)
                {
                    const auto& chunk = chunks[m][ci];
                    const Place here { (int) m, (int) ci };

                    // The notes of this chunk, from the lowest up, each at the pitch it has here (worked out before, in `layHeads`).
                    const auto& heads = allHeads[m][ci];

                    // A rest stands on the staff of the note before it; what is written under a chord goes with its lowest
                    // note, what is written over it with its highest.
                    if (! heads.empty()) lastStaff = heads.front().staff;
                    const int staffBelow = lastStaff, staffAbove = heads.empty() ? lastStaff : heads.back().staff;

                    // The tempi that stand in this chunk (written with the first part only).
                    if (v == 0)
                        for (size_t t = 0; t < measure.tempi.size(); ++t)
                        {
                            const auto& mark = measure.tempi[t];
                            const bool lastChunk = ci + 1 == chunks[m].size();
                            if (tempoDone[t] || (! (mark.place < chunk.start + chunk.length) && ! lastChunk)) continue;
                            tempoDone[t] = true;
                            xml << metronomeXml (mark);
                            if (chunk.start < mark.place) xml << "<offset>" << durationOf (mark.place - chunk.start) << "</offset>";
                            if (clef.numStaves() > 1) xml << "<staff>1</staff>";
                            xml << "<sound tempo=\"" << number (mark.value * mark.figure.whole() * 4.0) << "\"/></direction>\n";
                            ++facts.tempi;
                        }

                    // Grace chords before it.
                    if (const auto graces = gracePieces.find (here); graces != gracePieces.end())
                        for (const auto& where : graces->second)
                        {
                            const auto& grace = measures[(size_t) where.first].pieces[(size_t) where.second];
                            std::vector<std::pair<Pitch, Key>> small;
                            for (const auto& s : grace.notes)
                                if (const auto* note = noteOf ({ s.chord, s.note }))
                                    small.push_back ({ pitchOf (note->cents, note->pitchName, options.toneDivision), { s.chord, s.note } });
                            std::stable_sort (small.begin(), small.end(), [] (const auto& a, const auto& b) { return a.first.cents < b.first.cents; });
                            for (size_t k = 0; k < small.size(); ++k)
                            {
                                xml << "<note><grace slash=\"yes\"/>" << (k > 0 ? "<chord/>" : "") << pitchXml (small[k].first)
                                    << "<voice>1</voice><type>eighth</type>" << accidentalFor (small[k].first, false) << staffXml (staffOf (small[k].first.steps)) << "</note>\n";
                                ++facts.graceNotes;
                                ++facts.heads;
                                written.insert (small[k].second);
                            }
                        }

                    // What is written at it: dynamics and words.
                    for (const auto& d : directions)
                    {
                        if (d.at != here) continue;
                        xml << "<direction placement=\"" << (d.above ? "above" : "below") << "\">" << d.types;
                        if (const auto offset = (juce::int64) std::llround (d.offset * 4.0 * (double) divisions); offset != 0) xml << "<offset>" << offset << "</offset>";
                        xml << staffXml (d.above ? staffAbove : staffBelow) << "</direction>\n";
                    }

                    juce::String timing;        // what every note of the chunk says about its value
                    if (! chunk.wholeMeasure)
                    {
                        timing << "<type>" << typeName (chunk.type) << "</type>";
                        for (int d = 0; d < chunk.dots; ++d) timing << "<dot/>";
                    }
                    juce::String modification;
                    if (chunk.actual > 0)
                        modification << "<time-modification><actual-notes>" << chunk.actual << "</actual-notes><normal-notes>" << chunk.normal
                                     << "</normal-notes><normal-type>" << typeName (chunk.normalType) << "</normal-type></time-modification>";
                    juce::String tupletXml;
                    if (chunk.tupletStart) { tupletXml << "<tuplet type=\"start\" number=\"1\" bracket=\"yes\"/>"; ++facts.tuplets; }
                    if (chunk.tupletStop) tupletXml << "<tuplet type=\"stop\" number=\"1\"/>";
                    const auto duration = durationOf (chunk.length);

                    if (heads.empty())
                    {
                        xml << "<note><rest" << (chunk.wholeMeasure ? " measure=\"yes\"" : "") << "/><duration>" << duration << "</duration><voice>1</voice>"
                            << timing << modification << staffXml (lastStaff);
                        if (tupletXml.isNotEmpty()) xml << "<notations>" << tupletXml << "</notations>";
                        xml << "</note>\n";
                        ++facts.rests;
                        continue;
                    }

                    // Articulations and the note head, from the chord's slots.
                    juce::String articulations, ornaments, technical, fermata, notehead;
                    if (chunk.firstOfPiece && articulationSlot > 0)
                        for (const auto& head : heads)
                            if (const auto* value = head.note->slot (articulationSlot); value != nullptr && ! head.from)
                                for (const auto& item : value->content.items)
                                    for (const auto& sign : signsOf (wordsOf (item)))
                                    {
                                        const juce::String group (sign.group);
                                        auto& into = group == "articulations" ? articulations : group == "ornaments" ? ornaments : group == "technical" ? technical : fermata;
                                        if (! into.contains (sign.xml)) { into << sign.xml; ++facts.signs; }
                                    }

                    std::vector<std::pair<Pitch, int>> ends;     // where glides end here: the pitch, and the line's number
                    std::vector<Key> linesEnded;
                    for (size_t k = 0; k < heads.size(); ++k)
                    {
                        const auto& head = heads[k];
                        const bool tie = ! head.gliding;
                        // A gliding note keeps the number of its line from its first piece to where the glide ends.
                        int line = 0;
                        if (head.gliding)
                        {
                            if (const auto found = glideLines.find (head.key); found != glideLines.end()) line = found->second;
                            else
                            {
                                std::set<int> taken;
                                for (const auto& [key, number] : glideLines) taken.insert (number);
                                line = 1;
                                while (taken.count (line) > 0) ++line;
                                glideLines[head.key] = line;
                            }
                            if (! head.on) linesEnded.push_back (head.key);     // (free again once this chunk is written)
                        }
                        juce::String notations;
                        if (tie)
                        {
                            if (head.from) notations << "<tied type=\"stop\"/>";
                            if (head.on) { notations << "<tied type=\"start\"/>"; ++facts.ties; }
                        }
                        if (k == 0) notations << tupletXml;
                        if (head.gliding)
                        {
                            if (head.from) notations << "<glissando type=\"stop\" number=\"" << line << "\"/>";
                            bool starts = head.on;
                            if (! head.on)
                            {
                                // The note ends here: a line to where the glide ends, when that is another pitch than this one.
                                const double endCents = head.note->cents + head.note->breakpoints.back().cents;
                                if (std::abs (endCents - head.pitch.cents) > 0.5)
                                {
                                    starts = true;
                                    ends.push_back ({ pitchOf (endCents, {}, options.toneDivision), line });
                                }
                            }
                            if (starts) notations << "<glissando type=\"start\" number=\"" << line << "\" line-type=\"solid\"/>";
                            if (! head.from)
                            {
                                ++facts.glides;
                                if (head.note->breakpoints.size() > 2) ++facts.glidesBent;
                            }
                        }
                        if (k == 0)
                        {
                            if (ornaments.isNotEmpty()) notations << "<ornaments>" << ornaments << "</ornaments>";
                            if (technical.isNotEmpty()) notations << "<technical>" << technical << "</technical>";
                            if (articulations.isNotEmpty()) notations << "<articulations>" << articulations << "</articulations>";
                            notations << fermata;
                        }
                        notehead.clear();
                        if (noteheadSlot > 0)
                            if (const auto* value = head.note->slot (noteheadSlot))
                            {
                                notehead = noteheadXml (wordsOf (value->content));
                                if (notehead.isNotEmpty() && ! head.from) ++facts.signs;
                            }

                        xml << "<note>" << (k > 0 ? "<chord/>" : "") << pitchXml (head.pitch) << "<duration>" << duration << "</duration>";
                        if (tie && head.from) xml << "<tie type=\"stop\"/>";
                        if (tie && head.on) xml << "<tie type=\"start\"/>";
                        xml << "<voice>1</voice>" << timing << accidentalFor (head.pitch, head.from && tie) << modification << notehead << staffXml (head.staff);
                        if (k == 0)
                            for (int level = 0; level < chunk.beams.size(); ++level)
                                if (chunk.beams[level].isNotEmpty())
                                    xml << "<beam number=\"" << (level + 1) << "\">" << chunk.beams[level] << "</beam>";
                        if (notations.isNotEmpty()) xml << "<notations>" << notations << "</notations>";
                        if (k == 0)
                            if (const auto lyric = lyricAt.find (here); lyric != lyricAt.end()) xml << lyric->second;
                        xml << "</note>\n";
                        ++facts.heads;
                        for (const auto& key : head.keys) written.insert (key);
                    }

                    // Where glides end: small notes without a stem.
                    for (size_t k = 0; k < ends.size(); ++k)
                        xml << "<note><grace/>" << (k > 0 ? "<chord/>" : "") << pitchXml (ends[k].first) << "<voice>1</voice><type>quarter</type>"
                            << accidentalFor (ends[k].first, false) << "<stem>none</stem>" << staffXml (staffOf (ends[k].first.steps))
                            << "<notations><glissando type=\"stop\" number=\"" << ends[k].second << "\"/></notations></note>\n";
                    for (const auto& key : linesEnded) glideLines.erase (key);
                }
                if (m + 1 == measures.size()) xml << "<barline location=\"right\"><bar-style>light-heavy</bar-style></barline>\n";
                xml << "</measure>\n";
            }
            facts.notes += (int) written.size();
            return xml;
        }
    };
}

// --- Writing ---

juce::String Written::summary() const
{
    const auto count = [] (int n, const char* one, const char* many) { return juce::String (n) + " " + (n == 1 ? one : many); };
    juce::String text = "MusicXML of " + count (parts, "part", "parts") + " and " + count (measures, "measure", "measures") + ": "
                        + count (notes, "note", "notes") + " as " + count (heads, "note head", "note heads");
    juce::StringArray more;
    if (ties > 0) more.add (count (ties, "tie", "ties"));
    if (tuplets > 0) more.add (count (tuplets, "tuplet", "tuplets"));
    if (graceNotes > 0) more.add (count (graceNotes, "grace note", "grace notes"));
    if (tempi > 0) more.add (count (tempi, "tempo", "tempi"));
    if (marks > 0) more.add (count (marks, "dynamic mark", "dynamic marks"));
    if (hairpins > 0) more.add (count (hairpins, "hairpin", "hairpins"));
    if (texts > 0) more.add (count (texts, "text", "texts"));
    if (signs > 0) more.add (count (signs, "articulation or note head", "articulations and note heads"));
    if (glides > 0) more.add (count (glides, "glide as glissando lines", "glides as glissando lines"));
    if (! more.isEmpty()) text << ", " << more.joinIntoString (", ");
    text << ".";
    if (glidesBent > 0)
        text << " " << (glidesBent == 1 ? "One glide has" : juce::String (glidesBent) + " glides have")
             << " points between " << (glidesBent == 1 ? "its start and its end" : "their starts and their ends") << ": the score shows the pitch where a tied piece begins, not every point.";
    return text;
}

juce::String write (const Roll& roll, const quantize::Result& result, const WriteOptions& options, Written* factsOut)
{
    Written facts;
    const int numParts = juce::jmin ((int) roll.voices.size(), (int) result.voices.size());
    facts.parts = numParts;
    facts.measures = numParts > 0 ? (int) result.voices.front().size() : 0;

    // The parts of a quarter note that every length is a whole number of.
    juce::int64 divisions = 1;
    for (int v = 0; v < numParts; ++v)
        for (const auto& measure : result.voices[(size_t) v])
        {
            for (const auto& chunk : notate (measure))
                divisions = std::lcm (divisions, rmul (chunk.length, R (4)).den);
            for (const auto& mark : measure.tempi)
                divisions = std::lcm (divisions, rmul (mark.place, R (4)).den);
        }
    facts.divisions = (int) divisions;

    juce::String xml;
    xml << "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"no\"?>\n"
        << "<!DOCTYPE score-partwise PUBLIC \"-//Recordare//DTD MusicXML 4.0 Partwise//EN\" \"http://www.musicxml.org/dtds/partwise.dtd\">\n"
        << "<score-partwise version=\"4.0\">\n";
    if (options.title.isNotEmpty()) xml << "<work><work-title>" << esc (options.title) << "</work-title></work>\n";
    xml << "<identification><encoding><software>Maket " << esc (maket::appInfo().version) << " (stage " << esc (maket::appInfo().stage) << ")</software>";
    if (options.date) xml << "<encoding-date>" << juce::Time::getCurrentTime().formatted ("%Y-%m-%d") << "</encoding-date>";
    xml << "</encoding></identification>\n<part-list>\n";
    for (int v = 0; v < numParts; ++v)
        xml << "<score-part id=\"P" << (v + 1) << "\"><part-name>" << esc (roll.voices[(size_t) v].name) << "</part-name></score-part>\n";
    xml << "</part-list>\n";
    for (int v = 0; v < numParts; ++v)
    {
        PartWriter part (roll, v, result.voices[(size_t) v], options, facts);
        part.divisions = divisions;
        xml << "<part id=\"P" << (v + 1) << "\">\n" << part.write() << "</part>\n";
    }
    xml << "</score-partwise>\n";
    if (factsOut != nullptr) *factsOut = facts;
    return xml;
}

juce::Result writeFile (const Roll& roll, const quantize::Result& result, const juce::File& file, const WriteOptions& options, Written* facts)
{
    const auto text = write (roll, result, options, facts);
    if (! file.replaceWithText (text, false, false, "\n")) return juce::Result::fail ("The file " + file.getFullPathName() + " could not be written.");
    return juce::Result::ok();
}

juce::String rhythmText (const quantize::Measure& measure)
{
    juce::StringArray words;
    const auto chunks = notate (measure);
    for (const auto& chunk : chunks)
    {
        juce::String word;
        if (chunk.tupletStart) word << "(" << chunk.actual << ":" << chunk.normal << " ";
        if (chunk.rest) word << "r";
        if (chunk.wholeMeasure)             word << "measure";
        else if (chunk.type >= 0)           word << (1 << juce::jmin (chunk.type, 12));
        else                                word << typeName (chunk.type);
        for (int d = 0; d < chunk.dots; ++d) word << ".";
        if (! chunk.rest)
        {
            bool on = ! chunk.lastOfPiece;
            if (chunk.lastOfPiece)
            {
                const auto& notes = measure.pieces[(size_t) chunk.lastPiece].notes;
                on = ! notes.empty();
                for (const auto& n : notes) on = on && n.tiedOn;
            }
            if (on) word << "~";
        }
        if (chunk.tupletStop) word << ")";
        words.add (word);
    }
    return words.joinIntoString (" ");
}

// --- Reading ---

namespace
{
    Llll rationalItem (juce::int64 num, juce::int64 den)
    {
        Llll a;
        a.kind = den == 1 ? Llll::Kind::integer : Llll::Kind::rational;
        a.num = num;
        a.den = den;
        a.value = (double) num / (double) den;
        return a;
    }

    /** A place counted in quarter notes is "the same" within this. */
    constexpr double sameQuarter = 1.0e-6;

    /** A note of the file. Its place and length are counted in quarter notes from the start of its part. */
    struct ReadNote
    {
        double at = 0.0, length = 0.0;
        double cents = 6000.0;
        int steps = 0;                      // diatonic steps above middle C, as the file writes the note
        double alter = 0.0;                 // in semitones
        bool named = false;                 // the file's spelling stands for the pitch that sounds
        bool grace = false, withBefore = false;     // withBefore: a note of the chord the note before it began
        double written = 0.125;             // a grace note: the value it is written as, as a part of a whole note
        bool tieStart = false, tieStop = false;
        double held = 0.0;                  // a grace note tied to the note it leads to: that note's length, in quarters
        std::vector<int> glideStart, glideStop;     // the numbers of the lines that begin and end at it
        juce::String lyric;
        bool gone = false;                  // went into the note before it, or only shows where a glide ends
        std::vector<std::pair<double, double>> bend;    // a glide: places (in quarters) and the pitch reached there
        double onsetMs = 0.0, lengthMs = 0.0;
    };

    /** Dynamics met along a part: a mark, the start of a hairpin or its end. */
    struct ReadDynamic
    {
        double at = 0.0;
        juce::StringArray words;
        dynamics::Hairpin hairpin = dynamics::Hairpin::none;    // begins here
        bool closes = false;                                    // a hairpin ends here
    };

    struct ReadText { double at = 0.0; juce::String words; };

    struct ReadTempo
    {
        double at = 0.0;
        double quarters = 120.0;            // quarter notes a minute
        juce::int64 figureNum = 1, figureDen = 4;   // the note value the file counts in
        double value = 120.0;               // how many of them a minute
    };

    struct ReadMeasure
    {
        double start = 0.0, length = 4.0;   // in quarter notes
        Llll signature;                     // [ 3 4 ] or [ [ 3 2 ] 8 ]
    };

    struct ReadPart
    {
        juce::String name;
        std::vector<ReadNote> notes;        // in the order of the file
        std::vector<ReadDynamic> dynamics;
        std::vector<ReadText> texts;
        std::vector<ReadMeasure> measures;
        juce::StringArray clefs;            // of its staves, the upper one first
        double transposed = 0.0;            // cents the part sounds away from what is written
        double end = 0.0;
    };

    double numberIn (const juce::XmlElement* element, double otherwise)
    {
        if (element == nullptr) return otherwise;
        const auto text = element->getAllSubText().trim().replaceCharacter (',', '.');
        return text.containsAnyOf ("0123456789") ? text.getDoubleValue() : otherwise;
    }

    /** The first number in a text: "c. 72" is 72. */
    double firstNumber (const juce::String& text, double otherwise)
    {
        const int from = text.indexOfAnyOf ("0123456789");
        return from < 0 ? otherwise : text.substring (from).replaceCharacter (',', '.').getDoubleValue();
    }

    /** A note value by MusicXML's name, as a part of a whole note. */
    bool valueNamed (const juce::String& name, juce::int64& num, juce::int64& den)
    {
        static const char* names[] = { "maxima", "long", "breve", "whole", "half", "quarter", "eighth", "16th", "32nd", "64th", "128th", "256th" };
        for (int i = 0; i < 12; ++i)
            if (name == names[i])
            {
                if (i < 3) { num = (juce::int64) 1 << (3 - i); den = 1; }
                else       { num = 1; den = (juce::int64) 1 << (i - 3); }
                return true;
            }
        return false;
    }

    /** bach's name for a clef of MusicXML; empty when bach has none like it. */
    juce::String clefNamed (const juce::XmlElement& clef)
    {
        const auto sign = clef.getChildElementAllSubText ("sign", {}).trim().toUpperCase();
        const int line = juce::roundToInt (numberIn (clef.getChildByName ("line"), 0.0));
        const int octaves = juce::roundToInt (numberIn (clef.getChildByName ("clef-octave-change"), 0.0));
        const auto shifted = [octaves] (const char* plain) -> juce::String
        {
            return juce::String (plain) + (octaves == 1 ? "8va" : octaves == 2 ? "15ma" : octaves == -1 ? "8vb" : octaves == -2 ? "15mb" : "");
        };
        if (sign == "G") return shifted ("G");
        if (sign == "F") return line == 3 ? juce::String ("Barytone") : shifted ("F");
        if (sign == "C") return line == 1 ? "Soprano" : line == 2 ? "Mezzo" : line == 4 ? "Tenor" : "Alto";
        if (sign == "PERCUSSION") return "Percussion";
        return {};
    }

    /** The clef of a voice from those of its staves: one of bach's, or empty (then the notes decide). */
    juce::String clefOfStaves (const juce::StringArray& staves)
    {
        if (staves.size() == 1) return staves[0];
        juce::String joined;                        // bach names the staves from the lowest: FG, FFGG
        for (int i = staves.size(); i-- > 0;)
        {
            if (staves[i] != "G" && staves[i] != "F") return {};
            joined << staves[i];
        }
        return voices::clefNames().contains (joined) ? joined : juce::String();
    }

    struct Reader
    {
        const ReadOptions& options;
        ReadFacts facts;
        std::vector<ReadPart> parts;
        std::vector<ReadTempo> tempi;
        std::set<juce::String> left;
        bool ownFile = false;               // written by Maket: a glide over tied pieces is one note

        explicit Reader (const ReadOptions& o) : options (o) {}

        // --- the file ---

        void readTempoOf (const juce::XmlElement& direction, double at)
        {
            ReadTempo tempo;
            tempo.at = at;
            bool any = false;
            for (const auto* type : direction.getChildWithTagNameIterator ("direction-type"))
                if (const auto* metronome = type->getChildByName ("metronome"))
                {
                    juce::int64 num = 1, den = 4;
                    const auto* perMinute = metronome->getChildByName ("per-minute");
                    if (perMinute == nullptr || ! valueNamed (metronome->getChildElementAllSubText ("beat-unit", "quarter").trim(), num, den)) continue;
                    const double value = firstNumber (perMinute->getAllSubText(), 0.0);
                    if (value <= 0.0) continue;
                    int dots = 0;
                    for (const auto* child : metronome->getChildIterator())
                    {
                        if (child->hasTagName ("per-minute") || child->hasTagName ("beat-unit-tied")) break;
                        if (child->hasTagName ("beat-unit-dot")) ++dots;
                    }
                    for (int d = 0; d < dots; ++d) { num = num * 2 + 1; den *= 2; }
                    tempo.figureNum = num;
                    tempo.figureDen = den;
                    tempo.value = value;
                    tempo.quarters = value * 4.0 * (double) num / (double) den;
                    any = true;
                }
            if (const auto* sound = direction.getChildByName ("sound"); sound != nullptr && sound->hasAttribute ("tempo"))
            {
                const double quarters = sound->getDoubleAttribute ("tempo");
                if (quarters > 0.0)
                {
                    tempo.quarters = quarters;
                    if (! any) { tempo.figureNum = 1; tempo.figureDen = 4; tempo.value = quarters; }
                    any = true;
                }
            }
            if (any) tempi.push_back (tempo);
        }

        void readDirection (const juce::XmlElement& direction, double at, ReadPart& part)
        {
            const bool below = direction.getStringAttribute ("placement") == "below";
            ReadDynamic mark;
            mark.at = at;
            for (const auto* type : direction.getChildWithTagNameIterator ("direction-type"))
                for (const auto* child : type->getChildIterator())
                {
                    if (child->hasTagName ("dynamics"))
                    {
                        for (const auto* sign : child->getChildIterator())
                        {
                            const auto word = sign->hasTagName ("other-dynamics") ? sign->getAllSubText().trim() : sign->getTagName();
                            if (word.isNotEmpty()) mark.words.add (word == "n" ? juce::String ("o") : word);
                        }
                    }
                    else if (child->hasTagName ("wedge"))
                    {
                        const auto kind = child->getStringAttribute ("type");
                        const bool niente = child->getStringAttribute ("niente") == "yes";
                        if (kind == "crescendo")
                        {
                            mark.hairpin = dynamics::Hairpin::crescendo;
                            if (niente && mark.words.isEmpty()) mark.words.add ("o");
                        }
                        else if (kind == "diminuendo")
                            mark.hairpin = dynamics::Hairpin::diminuendo;
                        else if (kind == "stop")
                        {
                            mark.closes = true;
                            if (niente && mark.words.isEmpty()) mark.words.add ("o");
                        }
                    }
                    else if (child->hasTagName ("dashes"))
                    {
                        const auto kind = child->getStringAttribute ("type");
                        if (kind == "start") mark.hairpin = dynamics::Hairpin::dashed;
                        else if (kind == "stop") mark.closes = true;
                    }
                    else if (child->hasTagName ("words"))
                    {
                        const auto words = child->getAllSubText().trim();
                        if (words.isEmpty()) continue;
                        // A single word under the staff ("sub.", "cresc.") belongs to the dynamics; other words are kept as the annotation.
                        if (below && ! words.containsAnyOf (" \t\n") && words.length() <= 12) mark.words.add (words);
                        else part.texts.push_back ({ at, words.replaceCharacters ("\r\n\t", "   ") });
                    }
                    else if (child->hasTagName ("pedal") || child->hasTagName ("octave-shift") || child->hasTagName ("rehearsal")
                             || child->hasTagName ("segno") || child->hasTagName ("coda") || child->hasTagName ("harp-pedals"))
                        left.insert (child->hasTagName ("pedal") ? "pedal marks" : child->hasTagName ("octave-shift") ? "octave lines" : child->hasTagName ("rehearsal") ? "rehearsal marks" : "signs over the staff");
                }
            if (! mark.words.isEmpty() || mark.hairpin != dynamics::Hairpin::none || mark.closes) part.dynamics.push_back (std::move (mark));
        }

        void readNote (const juce::XmlElement& element, double& cursor, double& reach, double& lastAt, double start, double divisions, ReadPart& part)
        {
            const bool chord = element.getChildByName ("chord") != nullptr;
            const bool grace = element.getChildByName ("grace") != nullptr;
            const double length = grace ? 0.0 : juce::jmax (0.0, numberIn (element.getChildByName ("duration"), 0.0)) / divisions;
            double at = cursor;
            if (chord)
            {
                // A note of the chord the note before it began: it sounds from there.
                at = lastAt;
            }
            else
            {
                lastAt = cursor;
                if (! grace)
                {
                    cursor += length;
                    reach = juce::jmax (reach, cursor);
                }
            }
            if (element.getChildByName ("cue") != nullptr) { left.insert ("cue notes"); return; }
            const auto* pitch = element.getChildByName ("pitch");
            const auto* unpitched = element.getChildByName ("unpitched");
            if (pitch == nullptr && unpitched == nullptr) return;      // a rest

            ReadNote note;
            note.at = start + at;
            note.length = length;
            note.grace = grace;
            note.withBefore = chord;
            if (grace)
            {
                juce::int64 num = 1, den = 8;
                if (valueNamed (element.getChildElementAllSubText ("type", "eighth").trim(), num, den)) note.written = (double) num / (double) den;
            }
            const auto letter = (pitch != nullptr ? pitch->getChildElementAllSubText ("step", "C") : unpitched->getChildElementAllSubText ("display-step", "B")).trim().toUpperCase();
            const int octave = juce::roundToInt (numberIn (pitch != nullptr ? pitch->getChildByName ("octave") : unpitched->getChildByName ("display-octave"), 4.0));
            const int index = juce::jmax (0, juce::String ("CDEFGAB").indexOfChar (letter.isEmpty() ? juce::juce_wchar ('C') : letter[0]));
            static const int semitones[] = { 0, 2, 4, 5, 7, 9, 11 };
            note.alter = pitch != nullptr ? numberIn (pitch->getChildByName ("alter"), 0.0) : 0.0;
            note.steps = (octave - 4) * 7 + index;
            note.cents = 6000.0 + (octave - 4) * 1200.0 + semitones[index] * 100.0 + note.alter * 100.0 + part.transposed;
            note.named = pitch != nullptr && std::abs (part.transposed) < 1.0e-9;

            for (const auto* tie : element.getChildWithTagNameIterator ("tie"))
            {
                if (tie->getStringAttribute ("type") == "start") note.tieStart = true;
                if (tie->getStringAttribute ("type") == "stop") note.tieStop = true;
            }
            for (const auto* notations : element.getChildWithTagNameIterator ("notations"))
                for (const auto* child : notations->getChildIterator())
                {
                    if (child->hasTagName ("tied"))
                    {
                        if (child->getStringAttribute ("type") == "start") note.tieStart = true;
                        if (child->getStringAttribute ("type") == "stop") note.tieStop = true;
                    }
                    else if (child->hasTagName ("glissando") || child->hasTagName ("slide"))
                    {
                        // (the two kinds of line count their numbers apart)
                        const int number = child->getIntAttribute ("number", 1) + (child->hasTagName ("slide") ? 1000 : 0);
                        if (child->getStringAttribute ("type") == "start") note.glideStart.push_back (number);
                        if (child->getStringAttribute ("type") == "stop") note.glideStop.push_back (number);
                    }
                    else if (child->hasTagName ("slur"))            left.insert ("slurs");
                    else if (child->hasTagName ("articulations") && child->getNumChildElements() > 0)   left.insert ("articulations");
                    else if (child->hasTagName ("ornaments") && child->getNumChildElements() > 0)       left.insert ("ornaments");
                    else if (child->hasTagName ("technical") && child->getNumChildElements() > 0)       left.insert ("playing signs");
                    else if (child->hasTagName ("fermata"))         left.insert ("fermatas");
                    else if (child->hasTagName ("arpeggiate"))      left.insert ("arpeggio signs");
                }
            if (const auto* lyric = element.getChildByName ("lyric"))
            {
                auto text = lyric->getChildElementAllSubText ("text", {}).trim();
                const auto syllabic = lyric->getChildElementAllSubText ("syllabic", {}).trim();
                if (text.isNotEmpty() && (syllabic == "begin" || syllabic == "middle")) text << "-";
                note.lyric = text;
            }
            part.notes.push_back (std::move (note));
        }

        juce::Result readPart (const juce::XmlElement& element, ReadPart& part, bool first)
        {
            double divisions = 1.0, start = 0.0, signatureLength = 4.0;
            Llll signature = Llll::makeList();
            signature.items.push_back (Llll::makeInteger (4));
            signature.items.push_back (Llll::makeInteger (4));
            int staves = 1;
            std::map<int, juce::String> clefs;

            for (const auto* measure : element.getChildWithTagNameIterator ("measure"))
            {
                double cursor = 0.0, reach = 0.0, lastAt = 0.0;      // lastAt: where the note before began (a chord goes on from there)
                for (const auto* child : measure->getChildIterator())
                {
                    if (child->hasTagName ("attributes"))
                    {
                        if (const double d = numberIn (child->getChildByName ("divisions"), 0.0); d > 0.0) divisions = d;
                        if (const double n = numberIn (child->getChildByName ("staves"), 0.0); n >= 1.0) staves = juce::roundToInt (n);
                        if (const auto* time = child->getChildByName ("time"))
                        {
                            // One or more pairs of beats and beat type; the beats may be a sum: 3+2.
                            Llll counts = Llll::makeList();
                            double length = 0.0;
                            int unit = 0;
                            bool mixed = false;
                            const juce::XmlElement* beats = nullptr;
                            for (const auto* item : time->getChildIterator())
                            {
                                if (item->hasTagName ("beats")) beats = item;
                                else if (item->hasTagName ("beat-type") && beats != nullptr)
                                {
                                    const int type = juce::jmax (1, juce::roundToInt (numberIn (item, 4.0)));
                                    mixed = mixed || (unit != 0 && unit != type);
                                    unit = type;
                                    juce::StringArray sum;
                                    sum.addTokens (beats->getAllSubText(), "+", {});
                                    for (const auto& one : sum)
                                        if (const int n = one.trim().getIntValue(); n > 0)
                                        {
                                            counts.items.push_back (Llll::makeInteger (n));
                                            length += 4.0 * n / type;
                                        }
                                    beats = nullptr;
                                }
                            }
                            if (length > 0.0 && ! mixed)
                            {
                                signature = Llll::makeList();
                                if (counts.items.size() == 1) signature.items.push_back (counts.items.front());
                                else                          signature.items.push_back (counts);
                                signature.items.push_back (Llll::makeInteger (unit));
                                signatureLength = length;
                            }
                            else if (length > 0.0)
                            {
                                // Beats of different kinds (2/4 + 3/8): as so many of the smallest kind.
                                int smallest = 1;
                                for (const auto* item : time->getChildWithTagNameIterator ("beat-type")) smallest = juce::jmax (smallest, juce::roundToInt (numberIn (item, 4.0)));
                                signature = Llll::makeList();
                                signature.items.push_back (Llll::makeInteger (juce::roundToInt (length * smallest / 4.0)));
                                signature.items.push_back (Llll::makeInteger (smallest));
                                signatureLength = length;
                            }
                        }
                        for (const auto* clef : child->getChildWithTagNameIterator ("clef"))
                            if (const int number = clef->getIntAttribute ("number", 1); clefs.count (number) == 0)
                                clefs[number] = clefNamed (*clef);
                        if (const auto* transpose = child->getChildByName ("transpose"))
                        {
                            const double cents = numberIn (transpose->getChildByName ("chromatic"), 0.0) * 100.0 + numberIn (transpose->getChildByName ("octave-change"), 0.0) * 1200.0;
                            if (std::abs (cents) > 1.0e-9 && std::abs (part.transposed) < 1.0e-9) ++facts.transposed;
                            part.transposed = cents;
                        }
                    }
                    else if (child->hasTagName ("note"))
                        readNote (*child, cursor, reach, lastAt, start, divisions, part);
                    else if (child->hasTagName ("backup"))
                        cursor = juce::jmax (0.0, cursor - numberIn (child->getChildByName ("duration"), 0.0) / divisions);
                    else if (child->hasTagName ("forward"))
                    {
                        cursor += numberIn (child->getChildByName ("duration"), 0.0) / divisions;
                        reach = juce::jmax (reach, cursor);
                    }
                    else if (child->hasTagName ("direction"))
                    {
                        const double at = juce::jmax (0.0, start + cursor + numberIn (child->getChildByName ("offset"), 0.0) / divisions);
                        readTempoOf (*child, at);
                        readDirection (*child, at, part);
                    }
                    else if (child->hasTagName ("sound") && child->hasAttribute ("tempo"))
                    {
                        if (const double quarters = child->getDoubleAttribute ("tempo"); quarters > 0.0)
                        {
                            ReadTempo tempo;
                            tempo.at = start + cursor;
                            tempo.quarters = tempo.value = quarters;
                            tempi.push_back (tempo);
                        }
                    }
                    else if (child->hasTagName ("barline") && first)
                    {
                        if (child->getChildByName ("repeat") != nullptr) ++facts.repeats;
                        for (const auto* ending : child->getChildWithTagNameIterator ("ending"))
                            if (ending->getStringAttribute ("type") == "start") ++facts.repeats;
                    }
                    else if (child->hasTagName ("harmony") || child->hasTagName ("figured-bass"))
                        left.insert ("chord symbols");
                }
                // A measure is as long as what stands in it (an upbeat is shorter than its time signature says); an
                // empty one as long as its signature.
                const double length = reach > sameQuarter ? reach : signatureLength;
                part.measures.push_back ({ start, length, signature });
                start += length;
            }
            part.end = start;
            for (int s = 1; s <= staves; ++s) part.clefs.add (clefs.count (s) > 0 ? clefs[s] : juce::String());
            if (part.measures.empty()) return juce::Result::fail ("A part of the file has no measures.");
            return juce::Result::ok();
        }

        // --- time ---

        /** The milliseconds from the start to a place counted in quarter notes. Before the first tempo the first one
            counts; a file without any plays at 120 quarter notes a minute, as notation programs do. */
        double msAt (double place) const
        {
            if (place <= 0.0) return 0.0;
            double ms = 0.0, from = 0.0;
            double quarters = tempi.empty() ? 120.0 : tempi.front().quarters;
            for (const auto& tempo : tempi)
            {
                if (tempo.at >= place) break;
                if (tempo.at > from) { ms += (tempo.at - from) * 60000.0 / quarters; from = tempo.at; }
                quarters = tempo.quarters;
            }
            return ms + (place - from) * 60000.0 / quarters;
        }

        /** The tempo in force at a place, in quarter notes a minute (a tempo that begins there counts). */
        double quartersAt (double place) const
        {
            double quarters = tempi.empty() ? 120.0 : tempi.front().quarters;
            for (const auto& tempo : tempi)
            {
                if (tempo.at > place + sameQuarter) break;
                quarters = tempo.quarters;
            }
            return quarters;
        }

        // --- ties, glides, grace notes ---

        void joinTies (ReadPart& part)
        {
            auto& notes = part.notes;
            for (size_t i = 0; i < notes.size(); ++i)
            {
                auto& note = notes[i];
                if (note.gone || note.grace) continue;
                while (note.tieStart)
                {
                    ReadNote* next = nullptr;
                    for (size_t k = i + 1; k < notes.size(); ++k)
                    {
                        auto& other = notes[k];
                        if (other.at > note.at + note.length + sameQuarter) break;
                        if (other.gone || ! other.tieStop) continue;
                        if (std::abs (other.at - (note.at + note.length)) > sameQuarter || std::abs (other.cents - note.cents) > 0.5) continue;
                        next = &other;
                        break;
                    }
                    if (next == nullptr) break;
                    // (a grace note in the middle of a tie adds nothing: the note sounds on through it, as bach has it)
                    if (! next->grace) note.length += next->length;
                    note.tieStart = next->tieStart;
                    note.glideStart.insert (note.glideStart.end(), next->glideStart.begin(), next->glideStart.end());
                    if (note.lyric.isEmpty()) note.lyric = next->lyric;
                    next->gone = true;
                    ++facts.tiesJoined;
                }
            }
            // A grace note tied to the note it leads to is one note that begins before the beat.
            for (size_t i = 0; i < notes.size(); ++i)
            {
                auto& note = notes[i];
                if (note.gone || ! note.grace || ! note.tieStart) continue;
                for (size_t k = i + 1; k < notes.size(); ++k)
                {
                    auto& other = notes[k];
                    if (other.at > note.at + sameQuarter) break;
                    if (other.gone || other.grace || ! other.tieStop || std::abs (other.cents - note.cents) > 0.5) continue;
                    note.held = other.length;
                    note.tieStart = false;
                    note.glideStart.insert (note.glideStart.end(), other.glideStart.begin(), other.glideStart.end());
                    if (note.lyric.isEmpty()) note.lyric = other.lyric;
                    other.gone = true;
                    ++facts.tiesJoined;
                    break;
                }
            }
        }

        void followGlides (ReadPart& part)
        {
            auto& notes = part.notes;
            for (size_t i = 0; i < notes.size(); ++i)
            {
                auto& note = notes[i];
                if (note.gone || note.glideStart.empty()) continue;
                auto lines = note.glideStart;
                size_t from = i;
                bool any = false;
                while (! lines.empty())
                {
                    // The note the first of these lines ends at.
                    ReadNote* target = nullptr;
                    size_t where = 0;
                    // The note the first of these lines ends at: one that begins where this one ends, or later.
                    const double end = note.at + note.length;
                    for (size_t k = from + 1; k < notes.size() && target == nullptr; ++k)
                    {
                        if (notes[k].gone || notes[k].at < end - sameQuarter) continue;
                        for (const int number : notes[k].glideStop)
                            if (std::find (lines.begin(), lines.end(), number) != lines.end()) { target = &notes[k]; where = k; break; }
                    }
                    if (target == nullptr) break;
                    lines.clear();
                    any = true;
                    if (target->grace && target->glideStart.empty() && ! target->tieStart)
                    {
                        // A small note that only shows where the glide ends.
                        note.bend.push_back ({ end, target->cents });
                        target->gone = true;
                    }
                    else if (ownFile && ! target->grace && ! target->gone && std::abs (target->at - end) <= sameQuarter)
                    {
                        // Maket writes a gliding note that is cut by a beat or a bar as pieces with a line between
                        // them: together they are the one note they came from.
                        note.bend.push_back ({ target->at, target->cents });
                        note.length += target->length;
                        lines = target->glideStart;
                        if (note.lyric.isEmpty()) note.lyric = target->lyric;
                        target->gone = true;
                        from = where;
                    }
                    else
                        note.bend.push_back ({ end, target->cents });
                }
                if (any) ++facts.glides;
            }
        }

        void placeInTime (ReadPart& part)
        {
            auto& notes = part.notes;
            for (auto& note : notes)
            {
                if (note.grace) continue;
                note.onsetMs = msAt (note.at);
                note.lengthMs = msAt (note.at + note.length) - note.onsetMs;
            }
            // Grace notes take their time before the note they lead to, as bach gives it to them (and as the reader of
            // a bach.score does): each an eighth of its written value times the grace note equivalent, at the tempo of
            // that place; all of them together no more than nine tenths of what the note before them lasts.
            for (size_t i = 0; i < notes.size();)
            {
                if (! notes[i].grace || notes[i].gone) { ++i; continue; }
                size_t last = i;
                while (last + 1 < notes.size() && notes[last + 1].grace && std::abs (notes[last + 1].at - notes[i].at) <= sameQuarter) ++last;
                const double target = msAt (notes[i].at);
                const double msForWhole = options.graceEquivalent * 8.0 * 240000.0 / quartersAt (notes[i].at);
                // The steps: a note that is no part of the chord before it begins a new one (a note that went into a tie
                // is passed over).
                std::vector<double> lengths;
                std::vector<int> stepOf (last - i + 1, -1);
                bool open = false;
                for (size_t k = i; k <= last; ++k)
                {
                    if (! notes[k].withBefore) open = false;
                    if (notes[k].gone) continue;
                    if (! open) { lengths.push_back (notes[k].written * msForWhole); open = true; }
                    stepOf[k - i] = (int) lengths.size() - 1;
                }
                double total = 0.0;
                for (const double length : lengths) total += length;
                double room = target;
                for (size_t k = i; k-- > 0;)
                    if (! notes[k].grace && ! notes[k].gone && notes[k].at < notes[i].at - sameQuarter) { room = juce::jmin (room, 0.9 * notes[k].lengthMs); break; }
                const double scale = total > room && total > 0.0 ? room / total : 1.0;
                for (size_t k = i; k <= last; ++k)
                {
                    const int step = stepOf[k - i];
                    if (step < 0) continue;
                    double before = 0.0;
                    for (size_t later = (size_t) step; later < lengths.size(); ++later) before += lengths[later] * scale;
                    notes[k].onsetMs = juce::jmax (0.0, target - before);
                    notes[k].lengthMs = juce::jmax (1.0, lengths[(size_t) step] * scale);
                    if (notes[k].held > 0.0) notes[k].lengthMs = msAt (notes[k].at + notes[k].held) - notes[k].onsetMs;
                    ++facts.graceNotes;
                }
                i = last + 1;
            }
        }

        // --- the roll ---

        Marker marker (double ms, const char* role, const Llll* content) const
        {
            Marker made;
            made.position = ms;
            made.names = Llll::makeList();
            made.role = role;
            made.hasContent = content != nullptr;
            if (content != nullptr) made.content = *content;
            return made;
        }

        /** The chord of a voice that an event at `ms` belongs to, and where along it (0 to 1): the chord that begins
            there, else the one that sounds there, else the next one, else the last. */
        static int chordAt (const Voice& voice, double ms, double& place)
        {
            place = 0.0;
            const double near = 0.5;
            int sounding = -1, next = -1;
            for (int c = 0; c < (int) voice.chords.size(); ++c)
            {
                const auto& chord = voice.chords[(size_t) c];
                if (std::abs (chord.onset - ms) <= near) return c;
                double length = 0.0;
                for (const auto& note : chord.notes) length = juce::jmax (length, note.duration);
                if (chord.onset < ms && ms < chord.onset + length - near) sounding = c;
                if (chord.onset > ms && next < 0) next = c;
            }
            if (sounding >= 0)
            {
                const auto& chord = voice.chords[(size_t) sounding];
                double length = 0.0;
                for (const auto& note : chord.notes) length = juce::jmax (length, note.duration);
                place = juce::jlimit (0.0, 1.0, (ms - chord.onset) / juce::jmax (1.0, length));
                return sounding;
            }
            if (next >= 0) return next;
            place = 1.0;
            return (int) voice.chords.size() - 1;
        }

        void giveDynamics (Roll& roll, int v, const ReadPart& part)
        {
            auto& voice = roll.voices[(size_t) v];
            if (voice.chords.empty() || part.dynamics.empty()) return;
            // Per chord: the places along it, each with its words and the hairpin that leaves from there.
            std::map<int, std::map<int, dynamics::Mark>> perChord;      // the place in thousandths
            for (const auto& event : part.dynamics)
            {
                double place = 0.0;
                const int c = chordAt (voice, msAt (event.at), place);
                if (c < 0) continue;
                auto& mark = perChord[c][juce::roundToInt (place * 1000.0)];
                mark.position = place;
                for (const auto& word : event.words)
                    if (! mark.words.contains (word)) mark.words.add (word);
                if (event.hairpin != dynamics::Hairpin::none) mark.toNext = event.hairpin;
            }
            for (auto& [c, places] : perChord)
            {
                dynamics::Dynamics made;
                for (auto& [thousandths, mark] : places)
                {
                    // (the end of a hairpin where no mark stands and none leaves: nothing to keep, the next mark ends it)
                    if (mark.words.isEmpty() && mark.toNext == dynamics::Hairpin::none) continue;
                    mark.at = places.size() == 1 && thousandths == 0 ? dynamics::Mark::At::automatic : dynamics::Mark::At::manual;
                    made.marks.push_back (mark);
                }
                if (made.isEmpty()) continue;
                bool changed = false;
                if (dynamics::setText (roll, v, c, dynamics::Kind::dynamics, dynamics::toText (made), changed).wasOk() && changed)
                    facts.marks += (int) made.marks.size();
            }
        }

        juce::Result build (Roll& roll)
        {
            std::stable_sort (tempi.begin(), tempi.end(), [] (const ReadTempo& a, const ReadTempo& b) { return a.at < b.at; });
            // (the same tempo said again in every part, as Dorico and MuseScore do: once)
            tempi.erase (std::unique (tempi.begin(), tempi.end(), [] (const ReadTempo& a, const ReadTempo& b)
                                      { return std::abs (a.at - b.at) <= sameQuarter && std::abs (a.quarters - b.quarters) < 1.0e-6; }), tempi.end());

            Roll made;
            HeaderEntry table;
            table.name = "slotinfo";
            made.header.push_back (std::move (table));
            made.slotInfo = (options.table != nullptr ? *options.table : slots::Plan()).slotInfo();

            for (auto& part : parts)
            {
                joinTies (part);
                followGlides (part);
                placeInTime (part);

                Voice voice;
                voice.name = part.name;
                std::vector<const ReadNote*> order;
                for (const auto& note : part.notes)
                    if (! note.gone) order.push_back (&note);
                std::stable_sort (order.begin(), order.end(), [] (const ReadNote* a, const ReadNote* b) { return a->onsetMs < b->onsetMs; });
                std::vector<juce::String> lyrics;
                for (const auto* from : order)
                {
                    Note note;
                    note.cents = from->cents;
                    note.duration = juce::jmax (1.0, from->lengthMs);
                    if (from->named && std::abs (from->alter * 4.0 - std::round (from->alter * 4.0)) < 1.0e-6)
                    {
                        const notation::Spelling written { from->steps, juce::roundToInt (from->alter * 4.0) };
                        if (! (written == notation::spell (note.cents, 8))) note.pitchName = notation::pitchNameFor (written, note.cents);
                    }
                    if (! from->bend.empty() && ! from->grace)
                    {
                        note.breakpoints.push_back ({});
                        for (const auto& [place, cents] : from->bend)
                        {
                            Breakpoint point;
                            point.position = juce::jlimit (0.0, 1.0, (msAt (place) - from->onsetMs) / note.duration);
                            point.cents = cents - note.cents;
                            if (point.position <= note.breakpoints.back().position + 1.0e-9 && note.breakpoints.size() > 1) continue;
                            note.breakpoints.push_back (point);
                        }
                        if (note.breakpoints.back().position < 1.0)
                        {
                            Breakpoint end = note.breakpoints.back();
                            end.position = 1.0;
                            if (note.breakpoints.size() == 1) note.breakpoints.clear(); else note.breakpoints.push_back (end);
                        }
                    }
                    if (voice.chords.empty() || std::abs (voice.chords.back().onset - from->onsetMs) > 1.0e-6)
                    {
                        Chord chord;
                        chord.onset = from->onsetMs;
                        voice.chords.push_back (std::move (chord));
                        lyrics.push_back ({});
                    }
                    voice.chords.back().notes.push_back (std::move (note));
                    if (lyrics.back().isEmpty()) lyrics.back() = from->lyric;
                    ++facts.notes;
                    if (std::abs (from->cents / 100.0 - std::round (from->cents / 100.0)) > 1.0e-6) ++facts.microtones;
                }
                // The notes of a chord from low to high, as bach keeps them (a second voice or staff of the file comes after).
                for (auto& chord : voice.chords)
                    std::stable_sort (chord.notes.begin(), chord.notes.end(), [] (const Note& a, const Note& b) { return a.cents < b.cents; });
                voice.clef = clefOfStaves (part.clefs);
                if (voice.clef.isEmpty() || ! voices::clefNames().contains (voice.clef)) voice.clef = voices::autoClef (voice);
                made.voices.push_back (std::move (voice));
                const int v = (int) made.voices.size() - 1;

                for (int c = 0; c < (int) lyrics.size(); ++c)
                {
                    if (lyrics[(size_t) c].isEmpty()) continue;
                    bool changed = false;
                    if (dynamics::setText (made, v, c, dynamics::Kind::lyrics, lyrics[(size_t) c], changed).wasOk() && changed) ++facts.lyrics;
                }
                std::map<int, juce::String> words;
                for (const auto& text : part.texts)
                {
                    double place = 0.0;
                    const int c = chordAt (made.voices[(size_t) v], msAt (text.at), place);
                    if (c < 0) continue;
                    auto& of = words[c];
                    if (of.isNotEmpty()) of << " ";
                    of << text.words;
                }
                for (const auto& [c, text] : words)
                {
                    bool changed = false;
                    dynamics::setText (made, v, c, dynamics::Kind::annotation, text, changed);
                }
                giveDynamics (made, v, part);
                facts.lengthMs = juce::jmax (facts.lengthMs, msAt (part.end));
            }
            if (facts.notes == 0) return juce::Result::fail ("The MusicXML file has no notes.");

            // The dynamics also set how loud the notes are.
            if (facts.marks > 0) dynamics::toVelocities (made, nullptr, dynamics::Levels());

            if (options.barMarkers)
            {
                const auto& first = parts.front();
                const Llll* before = nullptr;
                for (const auto& measure : first.measures)
                {
                    const bool changed = before == nullptr || ! Llll::sameContent (*before, measure.signature);
                    made.markers.push_back (marker (msAt (measure.start), changed ? "timesig" : "barline", changed ? &measure.signature : nullptr));
                    before = &measure.signature;
                }
                made.markers.push_back (marker (msAt (first.end), "barline", nullptr));
                for (const auto& tempo : tempi)
                {
                    Llll value = Llll::makeList();
                    value.items.push_back (rationalItem (tempo.figureNum, tempo.figureDen));
                    if (std::abs (tempo.value - std::round (tempo.value)) < 1.0e-9) value.items.push_back (Llll::makeInteger ((juce::int64) std::llround (tempo.value)));
                    else
                    {
                        // (written as short as it is: 49.9 and not 49.900000)
                        auto real = Llll::makeReal (tempo.value);
                        real.spelling = juce::String (tempo.value, 4);
                        while (real.spelling.endsWithChar ('0')) real.spelling = real.spelling.dropLastCharacters (1);
                        value.items.push_back (std::move (real));
                    }
                    made.markers.push_back (marker (msAt (tempo.at), "tempo", &value));
                }
                std::stable_sort (made.markers.begin(), made.markers.end(), [] (const Marker& a, const Marker& b) { return a.position < b.position; });
            }
            facts.tempi = (int) tempi.size();
            for (const auto& word : left) facts.leftBehind.add (word);
            voices::syncHeader (made);
            roll = std::move (made);
            return juce::Result::ok();
        }
    };

    /** The text of the score inside a compressed MusicXML file. */
    juce::Result textOfCompressed (const juce::File& file, juce::String& text)
    {
        juce::ZipFile zip (file);
        if (zip.getNumEntries() == 0) return juce::Result::fail ("The file " + file.getFileName() + " is not a compressed MusicXML file Maket can open.");
        const auto textOf = [&zip] (int index) -> juce::String
        {
            std::unique_ptr<juce::InputStream> stream (zip.createStreamForEntry (index));
            return stream != nullptr ? stream->readEntireStreamAsString() : juce::String();
        };
        juce::String wanted;
        if (const int index = zip.getIndexOfFileName ("META-INF/container.xml"); index >= 0)
            if (const auto container = juce::parseXML (textOf (index)))
                if (const auto* rootfiles = container->getChildByName ("rootfiles"))
                    if (const auto* rootfile = rootfiles->getChildByName ("rootfile"))
                        wanted = rootfile->getStringAttribute ("full-path");
        int index = wanted.isNotEmpty() ? zip.getIndexOfFileName (wanted) : -1;
        for (int i = 0; i < zip.getNumEntries() && index < 0; ++i)
        {
            const auto name = zip.getEntry (i)->filename;
            if (! name.startsWithIgnoreCase ("META-INF") && (name.endsWithIgnoreCase (".musicxml") || name.endsWithIgnoreCase (".xml"))) index = i;
        }
        if (index < 0) return juce::Result::fail ("The compressed file " + file.getFileName() + " holds no score.");
        text = textOf (index);
        return juce::Result::ok();
    }
}

juce::String ReadFacts::remark() const
{
    const auto count = [] (int n, const char* one, const char* many) { return juce::String (n) + " " + (n == 1 ? one : many); };
    juce::String text = "A MusicXML file";
    if (software.isNotEmpty()) text << " from " << software;
    text << " of " << count (parts, "part", "parts") << " and " << count (measures, "measure", "measures") << ", turned into a roll: " << count (notes, "note", "notes");
    if (tiesJoined > 0) text << ", " << count (tiesJoined, "tie", "ties") << " joined";
    if (graceNotes > 0) text << ", " << count (graceNotes, "grace note", "grace notes") << " placed before the beat";
    if (microtones > 0) text << ", " << count (microtones, "note", "notes") << " off the semitones";
    if (glides > 0)     text << ", " << count (glides, "glide", "glides");
    if (marks > 0)      text << ", " << count (marks, "dynamic mark", "dynamic marks") << " (they also set the velocities)";
    if (lyrics > 0)     text << ", " << count (lyrics, "syllable", "syllables") << " of lyrics";
    text << "; " << (tempi == 0 ? juce::String ("no tempo, so a quarter = 120") : count (tempi, "tempo", "tempi"));
    text << ". The bars are kept as markers.";
    if (transposed > 0) text << " " << count (transposed, "part is", "parts are") << " written at another pitch than " << (transposed == 1 ? "it sounds" : "they sound") << ": the roll has the sounding pitch.";
    if (repeats > 0)    text << " The file has repeats: they are not played out, every measure comes once.";
    if (! leftBehind.isEmpty()) text << " Left behind: " << leftBehind.joinIntoString (", ") << ".";
    return text;
}

bool looksLikeMusicXml (const juce::File& file)
{
    if (file.hasFileExtension ("musicxml;mxl")) return true;
    if (! file.hasFileExtension ("xml") || ! file.existsAsFile()) return false;
    juce::FileInputStream in (file);
    if (! in.openedOk()) return false;
    juce::MemoryBlock start;
    in.readIntoMemoryBlock (start, 4096);
    const auto text = start.toString();
    return text.contains ("<score-partwise") || text.contains ("<score-timewise");
}

juce::String pattern()      { return "*.musicxml;*.mxl;*.xml"; }

juce::Result read (const juce::String& xmlText, Roll& roll, const ReadOptions& options, ReadFacts* factsOut)
{
    juce::XmlDocument document (xmlText);
    const auto root = document.getDocumentElement();
    if (root == nullptr) return juce::Result::fail ("The file is not MusicXML Maket can read: " + document.getLastParseError() + ".");
    if (root->hasTagName ("score-timewise"))
        return juce::Result::fail ("This MusicXML file is written measure by measure (score-timewise). Maket reads the usual form, part by part (score-partwise), which MuseScore and Dorico write.");
    if (! root->hasTagName ("score-partwise")) return juce::Result::fail ("The file is not MusicXML: it holds no score-partwise.");

    Reader reader (options);
    if (const auto* identification = root->getChildByName ("identification"))
        if (const auto* encoding = identification->getChildByName ("encoding"))
            reader.facts.software = encoding->getChildElementAllSubText ("software", {}).trim();
    reader.ownFile = reader.facts.software.startsWith ("Maket");

    std::map<juce::String, juce::String> names;
    if (const auto* list = root->getChildByName ("part-list"))
        for (const auto* part : list->getChildWithTagNameIterator ("score-part"))
            names[part->getStringAttribute ("id")] = part->getChildElementAllSubText ("part-name", {}).trim().replaceCharacters ("\r\n\t", "   ");

    for (const auto* element : root->getChildWithTagNameIterator ("part"))
    {
        ReadPart part;
        part.name = names[element->getStringAttribute ("id")];
        if (const auto r = reader.readPart (*element, part, reader.parts.empty()); r.failed()) return r;
        reader.parts.push_back (std::move (part));
    }
    if (reader.parts.empty()) return juce::Result::fail ("The MusicXML file holds no part.");
    reader.facts.parts = (int) reader.parts.size();
    reader.facts.measures = (int) reader.parts.front().measures.size();
    if (const auto r = reader.build (roll); r.failed()) return r;
    if (factsOut != nullptr) *factsOut = reader.facts;
    return juce::Result::ok();
}

juce::Result readFile (const juce::File& file, Roll& roll, juce::StringArray& remarks, const ReadOptions& options, ReadFacts* factsOut)
{
    if (! file.existsAsFile()) return juce::Result::fail ("The file " + file.getFullPathName() + " is not there.");
    juce::String text;
    if (file.hasFileExtension ("mxl"))
    {
        if (const auto r = textOfCompressed (file, text); r.failed()) return r;
    }
    else
        text = file.loadFileAsString();
    ReadFacts facts;
    if (const auto r = read (text, roll, options, &facts); r.failed()) return r;
    remarks.add (facts.remark());
    if (factsOut != nullptr) *factsOut = facts;
    return juce::Result::ok();
}

} // namespace maket::musicxml
