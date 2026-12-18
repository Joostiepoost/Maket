// Spear.cpp — see Spear.h.

#include "Spear.h"

#include "../Engine/Playing.h"
#include "../Model/CurveEdit.h"
#include "../Model/VoiceEdit.h"
#include "../Notation/Glides.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>

namespace maket::spear
{

juce::String pattern()      { return "*.sdif"; }

juce::String nameOf (Way way)       { return way == Way::segments ? "segments" : way == Way::chords ? "chords" : "notes"; }
Way wayNamed (const juce::String& name)
{
    const auto n = name.trim().toLowerCase();
    return n == "segments" ? Way::segments : n == "chords" ? Way::chords : Way::notes;
}

bool looksLikeAnalysis (const juce::File& file)
{
    if (file.hasFileExtension ("sdif")) return true;
    if (! file.existsAsFile()) return false;
    juce::FileInputStream in (file);
    if (! in.openedOk()) return false;
    char head[64] = {};
    const int got = in.read (head, 63);
    if (got >= 4 && std::memcmp (head, "SDIF", 4) == 0) return true;
    const auto text = juce::String::fromUTF8 (head, juce::jmax (0, got)).trimStart();
    return text.startsWith ("par-text-partials-format") || text.startsWith ("par-text-frame-format");
}

namespace
{
    /** Reads the words of a text one by one, without copying it. */
    struct Words
    {
        const char* at;
        const char* end;

        void skipSpace()        { while (at < end && (*at == ' ' || *at == '\t' || *at == '\r' || *at == '\n')) ++at; }
        bool atEnd()            { skipSpace(); return at >= end; }
        juce::String word()
        {
            skipSpace();
            const char* from = at;
            while (at < end && ! (*at == ' ' || *at == '\t' || *at == '\r' || *at == '\n')) ++at;
            return juce::String::fromUTF8 (from, (int) (at - from));
        }
        bool number (double& value)
        {
            skipSpace();
            if (at >= end) return false;
            char buffer[64];
            size_t n = 0;
            const char* p = at;
            while (p < end && n < 63 && ! (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) buffer[n++] = *p++;
            buffer[n] = 0;
            char* stopped = nullptr;
            value = std::strtod (buffer, &stopped);
            if (stopped == buffer || *stopped != 0) return false;
            at = p;
            return true;
        }
        /** The rest of the line the reader stands on, as its words. */
        juce::StringArray restOfLine()
        {
            const char* from = at;
            while (at < end && *at != '\n' && *at != '\r') ++at;
            juce::StringArray words;
            words.addTokens (juce::String::fromUTF8 (from, (int) (at - from)), " \t", {});
            words.removeEmptyStrings();
            return words;
        }
    };

    /** After the partials are read: what the analysis says of itself. Empty partials go; times rise. */
    void finish (Analysis& analysis)
    {
        std::vector<Partial> kept;
        std::vector<double> steps;
        analysis.loudest = 0.0;
        analysis.lengthMs = 0.0;
        analysis.points = 0;
        for (auto& partial : analysis.partials)
        {
            if (partial.times.empty()) continue;
            for (size_t i = 0; i < partial.times.size(); ++i)
            {
                analysis.loudest = std::max (analysis.loudest, partial.amps[i]);
                analysis.lengthMs = std::max (analysis.lengthMs, partial.times[i]);
                if (i > 0 && partial.times[i] > partial.times[i - 1] && steps.size() < 20000) steps.push_back (partial.times[i] - partial.times[i - 1]);
            }
            analysis.points += (int) partial.times.size();
            kept.push_back (std::move (partial));
        }
        analysis.partials = std::move (kept);
        if (! steps.empty())
        {
            std::nth_element (steps.begin(), steps.begin() + (long) (steps.size() / 2), steps.end());
            analysis.frameMs = steps[steps.size() / 2];
        }
    }

    /** Points that came frame by frame, each with the index of its partial: the partials they make. A partial that
        is absent for more than two and a half frames and comes back is a new one. */
    struct ByIndex
    {
        struct Seen { double time, freq, amp; };
        std::map<int, std::vector<Seen>> points;
        std::vector<double> frameTimes;

        void add (int index, double timeMs, double freq, double amp)    { points[index].push_back ({ timeMs, freq, amp }); }

        void into (Analysis& analysis)
        {
            double step = 10.0;
            if (frameTimes.size() > 1)
            {
                std::vector<double> steps;
                for (size_t i = 1; i < frameTimes.size(); ++i)
                    if (frameTimes[i] > frameTimes[i - 1]) steps.push_back (frameTimes[i] - frameTimes[i - 1]);
                if (! steps.empty())
                {
                    std::nth_element (steps.begin(), steps.begin() + (long) (steps.size() / 2), steps.end());
                    step = steps[steps.size() / 2];
                }
            }
            for (auto& entry : points)
            {
                auto& seen = entry.second;
                std::stable_sort (seen.begin(), seen.end(), [] (const Seen& a, const Seen& b) { return a.time < b.time; });
                Partial partial;
                for (const auto& s : seen)
                {
                    if (! partial.times.empty() && s.time - partial.times.back() > 2.5 * step)
                    {
                        analysis.partials.push_back (std::move (partial));
                        partial = Partial();
                    }
                    if (! partial.times.empty() && s.time <= partial.times.back()) continue;
                    partial.times.push_back (s.time);
                    partial.freqs.push_back (s.freq);
                    partial.amps.push_back (s.amp);
                }
                if (! partial.times.empty()) analysis.partials.push_back (std::move (partial));
            }
        }
    };

    juce::int32 int32At (const juce::uint8* p)      { return (juce::int32) juce::ByteOrder::bigEndianInt (p); }
    double doubleAt (const juce::uint8* p)
    {
        const auto bits = juce::ByteOrder::bigEndianInt64 (p);
        double value;
        std::memcpy (&value, &bits, 8);
        return value;
    }
    float floatAt (const juce::uint8* p)
    {
        const auto bits = juce::ByteOrder::bigEndianInt (p);
        float value;
        std::memcpy (&value, &bits, 4);
        return value;
    }

    double dbOf (double amp, double reference)
    {
        return amp > 0.0 && reference > 0.0 ? 20.0 * std::log10 (amp / reference) : -200.0;
    }
    double centsOf (double hz, double standardPitch)
    {
        return hz > 0.0 ? 6900.0 + 1200.0 * std::log2 (hz / standardPitch) : 0.0;
    }

    /** Which points of a line stay when it may move by `tolerance` (the first and the last always). */
    void thin (const std::vector<double>& x, const std::vector<double>& y, size_t from, size_t to, double tolerance, std::vector<bool>& keep)
    {
        if (to <= from + 1) return;
        double worst = 0.0;
        size_t at = from;
        const double span = x[to] - x[from];
        for (size_t i = from + 1; i < to; ++i)
        {
            const double onLine = span > 0.0 ? y[from] + (y[to] - y[from]) * (x[i] - x[from]) / span : y[from];
            const double off = std::abs (y[i] - onLine);
            if (off > worst) { worst = off; at = i; }
        }
        if (worst <= tolerance) return;
        keep[at] = true;
        thin (x, y, from, at, tolerance, keep);
        thin (x, y, at, to, tolerance, keep);
    }
}

juce::Result readAnalysisText (const char* text, size_t bytes, Analysis& analysis)
{
    analysis = Analysis();
    Words words { text, text + bytes };
    const auto format = words.word();
    const bool byPartial = format == "par-text-partials-format";
    if (! byPartial && format != "par-text-frame-format")
        return juce::Result::fail ("It does not begin with \"par-text-partials-format\" or \"par-text-frame-format\", as SPEAR's text files do.");
    analysis.format = byPartial ? "text, partials" : "text, frames";

    // The header: which numbers a point has, and where the data begins.
    juce::StringArray fields;
    for (;;)
    {
        if (words.atEnd()) return juce::Result::fail ("The file ends before its data begin.");
        const auto key = words.word();
        if (key == "partials-data" || key == "frame-data") break;
        const auto rest = words.restOfLine();
        if (key == "point-type") fields = rest;
    }
    if (fields.isEmpty()) fields = byPartial ? juce::StringArray { "time", "frequency", "amplitude" } : juce::StringArray { "index", "frequency", "amplitude" };
    const int timeAt = fields.indexOf ("time"), freqAt = fields.indexOf ("frequency"), ampAt = fields.indexOf ("amplitude"), indexAt = fields.indexOf ("index");
    const int width = fields.size();
    if (freqAt < 0 || ampAt < 0) return juce::Result::fail ("Its points have no frequency or no amplitude (the line \"point-type\").");
    std::vector<double> row ((size_t) width);

    if (byPartial)
    {
        if (timeAt < 0) return juce::Result::fail ("Its points have no time (the line \"point-type\").");
        while (! words.atEnd())
        {
            double index = 0, count = 0, start = 0, end = 0;
            if (! (words.number (index) && words.number (count) && words.number (start) && words.number (end)))
                return juce::Result::fail ("A partial does not begin with its four numbers (index, points, start, end), near partial " + juce::String ((int) analysis.partials.size() + 1) + ".");
            if (count < 0 || count > 50000000.0) return juce::Result::fail ("A partial names an impossible number of points.");
            Partial partial;
            partial.times.reserve ((size_t) count);
            partial.freqs.reserve ((size_t) count);
            partial.amps.reserve ((size_t) count);
            for (int i = 0; i < (int) count; ++i)
            {
                for (int f = 0; f < width; ++f)
                    if (! words.number (row[(size_t) f])) return juce::Result::fail ("The points of partial " + juce::String ((int) index) + " end too early.");
                const double t = row[(size_t) timeAt] * 1000.0;
                if (! partial.times.empty() && t <= partial.times.back()) continue;
                partial.times.push_back (t);
                partial.freqs.push_back (row[(size_t) freqAt]);
                partial.amps.push_back (row[(size_t) ampAt]);
            }
            analysis.partials.push_back (std::move (partial));
        }
    }
    else
    {
        if (indexAt < 0) return juce::Result::fail ("Its points have no index (the line \"point-type\").");
        ByIndex found;
        while (! words.atEnd())
        {
            double time = 0, count = 0;
            if (! (words.number (time) && words.number (count))) return juce::Result::fail ("A frame does not begin with its time and its number of partials.");
            found.frameTimes.push_back (time * 1000.0);
            for (int i = 0; i < (int) count; ++i)
            {
                for (int f = 0; f < width; ++f)
                    if (! words.number (row[(size_t) f])) return juce::Result::fail ("The frame at " + juce::String (time, 3) + " s ends too early.");
                found.add ((int) row[(size_t) indexAt], time * 1000.0, row[(size_t) freqAt], row[(size_t) ampAt]);
            }
        }
        found.into (analysis);
    }
    finish (analysis);
    if (analysis.partials.empty()) return juce::Result::fail ("The analysis has no partials.");
    return juce::Result::ok();
}

juce::Result readAnalysisSdif (const void* data, size_t bytes, Analysis& analysis)
{
    analysis = Analysis();
    const auto* d = static_cast<const juce::uint8*> (data);
    if (bytes < 16 || std::memcmp (d, "SDIF", 4) != 0) return juce::Result::fail ("It does not begin as an SDIF file does.");
    ByIndex found;
    juce::String kind;
    size_t at = 0;
    while (at + 8 <= bytes)
    {
        const auto* frame = d + at;
        const auto size = (juce::int64) int32At (frame + 4);
        if (size < 0 || at + 8 + (size_t) size > bytes) break;            // (a file cut short: what was read so far stands)
        const bool isHeader = std::memcmp (frame, "SDIF", 4) == 0;
        if (! isHeader && size >= 16)
        {
            const auto* body = frame + 8;
            const double time = doubleAt (body);
            const int matrices = int32At (body + 12);
            size_t m = 16;
            bool counted = false;
            for (int i = 0; i < matrices && m + 16 <= (size_t) size; ++i)
            {
                const auto* matrix = body + m;
                const int type = int32At (matrix + 4), rows = int32At (matrix + 8), cols = int32At (matrix + 12);
                const size_t cell = (size_t) (type & 0xff);
                if (rows < 0 || cols < 0 || cell == 0) break;
                const size_t dataBytes = (size_t) rows * (size_t) cols * cell;
                if (m + 16 + dataBytes > (size_t) size) break;
                const bool tracks = std::memcmp (matrix, "1TRC", 4) == 0 || std::memcmp (matrix, "1HRM", 4) == 0;
                const bool envelopes = std::memcmp (matrix, "RBEP", 4) == 0;
                if ((tracks || envelopes) && cols >= 3 && (type == 0x4 || type == 0x8) && std::isfinite (time))
                {
                    if (kind.isEmpty()) kind = juce::String::fromUTF8 ((const char*) matrix, 4);
                    if (! counted) { found.frameTimes.push_back (time * 1000.0); counted = true; }
                    const auto* cells = matrix + 16;
                    const auto value = [&] (int row, int col)
                    {
                        const auto* p = cells + ((size_t) row * (size_t) cols + (size_t) col) * cell;
                        return type == 0x4 ? (double) floatAt (p) : doubleAt (p);
                    };
                    for (int r = 0; r < rows; ++r)
                    {
                        // RBEP (Loris): index, frequency, amplitude, phase, noise, and the point's own offset in time.
                        const double offset = envelopes && cols >= 6 ? value (r, 5) : 0.0;
                        found.add ((int) value (r, 0), (time + offset) * 1000.0, value (r, 1), value (r, 2));
                    }
                }
                m += 16 + dataBytes;
                m += (8 - (dataBytes % 8)) % 8;
            }
        }
        at += 8 + (size_t) size;
    }
    found.into (analysis);
    finish (analysis);
    analysis.format = "SDIF " + (kind.isNotEmpty() ? kind : juce::String ("file"));
    if (analysis.partials.empty()) return juce::Result::fail ("The SDIF file has no partials Maket can read (frames of the kinds 1TRC, RBEP or 1HRM).");
    return juce::Result::ok();
}

juce::Result readAnalysis (const juce::File& file, Analysis& analysis)
{
    if (! file.existsAsFile()) return juce::Result::fail ("There is no file " + file.getFullPathName() + ".");
    juce::MemoryBlock data;
    if (! file.loadFileAsData (data)) return juce::Result::fail (file.getFileName() + " could not be opened.");
    const bool sdif = data.getSize() >= 4 && std::memcmp (data.getData(), "SDIF", 4) == 0;
    const auto done = sdif ? readAnalysisSdif (data.getData(), data.getSize(), analysis)
                           : readAnalysisText (static_cast<const char*> (data.getData()), data.getSize(), analysis);
    return done.failed() ? juce::Result::fail (file.getFileName() + ": " + done.getErrorMessage()) : done;
}

// --- Partials to notes ---

juce::String Facts::remark() const
{
    juce::String text = "a SPEAR analysis (" + format + ") of " + juce::String (partials) + (partials == 1 ? " partial" : " partials") + ", ";
    if (way == Way::chords) text << "read as " << chords << (chords == 1 ? " chord" : " chords") << " with " << notes << (notes == 1 ? " note" : " notes") << " in all.";
    else text << "read as " << notes << (notes == 1 ? " note" : " notes") << (way == Way::segments ? " (partials cut where their pitch moves on)" : "") << ".";
    juce::StringArray more;
    if (glides > 0) more.add (juce::String (glides) + " with a glide");
    if (curves > 0) more.add (juce::String (curves) + " with a level curve in slot 2");
    if (! more.isEmpty()) text << " " << more.joinIntoString (", ") << ".";
    juce::StringArray left;
    if (tooShort > 0) left.add (juce::String (tooShort) + " too short");
    if (tooSoft > 0) left.add (juce::String (tooSoft) + " too soft");
    if (overTheMost > 0) left.add (juce::String (overTheMost) + " over the most notes asked for (the weakest)");
    if (! left.isEmpty()) text << " Left out: " << left.joinIntoString (", ") << ".";
    if (perVoice.size() > 1)
    {
        juce::StringArray counts;
        for (const int n : perVoice) counts.add (juce::String (n));
        text << " In " << (int) perVoice.size() << " voices by register, bands of " << juce::roundToInt (bandCents) << " cents, from the highest: "
             << counts.joinIntoString (", ") << (notes == 1 ? " note." : " notes.");
    }
    return text;
}

juce::Result toRoll (const Analysis& analysis, const Options& options, Roll& roll, Facts* factsOut)
{
    Facts facts;
    facts.format = analysis.format;
    facts.way = options.way;
    facts.partials = (int) analysis.partials.size();
    facts.points = analysis.points;
    if (analysis.partials.empty() || analysis.loudest <= 0.0) return juce::Result::fail ("The analysis has no partials that sound.");

    Roll made;
    HeaderEntry table;
    table.name = "slotinfo";
    made.header.push_back (std::move (table));
    made.slotInfo = (options.table != nullptr ? *options.table : slots::Plan()).slotInfo();

    const double range = std::max (1.0, -options.softestDb);
    const double pitch = options.standardPitch > 0.0 ? options.standardPitch : 440.0;
    const double frame = analysis.frameMs > 0.0 ? analysis.frameMs : 10.0;
    const auto heightOf = [range] (double db) { return juce::jlimit (0.0, 1.0, (db + range) / range); };
    const auto velocityOf = [&] (double db) { return juce::jlimit (1, 127, juce::roundToInt (1.0 + 126.0 * heightOf (db))); };
    const auto hundredth = [] (double cents) { return std::round (cents * 100.0) / 100.0; };

    struct Made { double onset; Note note; double energy; };
    std::vector<Made> notes;

    if (options.way == Way::chords)
    {
        const double step = std::max (5.0, options.chordStepMs);
        double first = 1.0e300, last = -1.0e300;
        for (const auto& p : analysis.partials) { first = std::min (first, p.times.front()); last = std::max (last, p.times.back()); }
        for (double t = std::floor (first / step) * step; t <= last; t += step)
        {
            struct Heard { double cents, db; };
            std::vector<Heard> heard;
            for (const auto& p : analysis.partials)
            {
                if (t < p.times.front() || t > p.times.back()) continue;
                const auto after = std::upper_bound (p.times.begin(), p.times.end(), t);
                const size_t hi = std::min ((size_t) (after - p.times.begin()), p.times.size() - 1);
                const size_t lo = hi > 0 ? hi - 1 : 0;
                const double u = p.times[hi] > p.times[lo] ? (t - p.times[lo]) / (p.times[hi] - p.times[lo]) : 0.0;
                const double hz = p.freqs[lo] + u * (p.freqs[hi] - p.freqs[lo]);
                const double amp = p.amps[lo] + u * (p.amps[hi] - p.amps[lo]);
                const double db = dbOf (amp, analysis.loudest);
                if (hz > 0.0 && db >= options.softestDb) heard.push_back ({ centsOf (hz, pitch), db });
            }
            std::stable_sort (heard.begin(), heard.end(), [] (const Heard& a, const Heard& b) { return a.db > b.db; });
            if ((int) heard.size() > std::max (1, options.mostPerChord)) heard.resize ((size_t) std::max (1, options.mostPerChord));
            if (! heard.empty()) ++facts.chords;
            for (const auto& h : heard)
            {
                Made m;
                m.onset = t;
                m.note.cents = hundredth (h.cents);
                m.note.duration = step;
                m.note.velocity = velocityOf (h.db);
                const double w = std::pow (10.0, h.db / 20.0);
                m.energy = w * w * step;
                notes.push_back (std::move (m));
            }
        }
    }
    else
    {
        for (const auto& p : analysis.partials)
        {
            const size_t n = p.times.size();
            std::vector<double> cents (n), weight (n), db (n);
            double top = -200.0;
            for (size_t i = 0; i < n; ++i)
            {
                cents[i] = centsOf (p.freqs[i], pitch);
                db[i] = dbOf (p.amps[i], analysis.loudest);
                weight[i] = std::pow (10.0, db[i] / 20.0);
                top = std::max (top, db[i]);
            }
            if (top < options.softestDb) { ++facts.tooSoft; continue; }

            // The pieces: the whole partial, or cut where the pitch leaves the mean it had so far.
            std::vector<std::pair<size_t, size_t>> pieces;
            if (options.way == Way::segments)
            {
                size_t a = 0;
                double sw = 0.0, sm = 0.0;
                for (size_t i = 0; i < n; ++i)
                {
                    if (i > a && sw > 0.0 && std::abs (cents[i] - sm / sw) > options.splitCents) { pieces.push_back ({ a, i - 1 }); a = i; sw = 0.0; sm = 0.0; }
                    sw += weight[i];
                    sm += weight[i] * cents[i];
                }
                pieces.push_back ({ a, n - 1 });
            }
            else pieces.push_back ({ 0, n - 1 });

            for (const auto& piece : pieces)
            {
                const size_t a = piece.first, b = piece.second;
                const double onset = p.times[a];
                const double duration = (b > a ? p.times[b] - onset : 0.0) + frame;
                if (duration < options.shortestMs) { ++facts.tooShort; continue; }
                double sw = 0.0, sm = 0.0, energy = 0.0, peak = -200.0, lowest = 1.0e300, highest = -1.0e300;
                for (size_t i = a; i <= b; ++i)
                {
                    sw += weight[i];
                    sm += weight[i] * cents[i];
                    energy += weight[i] * weight[i];
                    peak = std::max (peak, db[i]);
                    lowest = std::min (lowest, cents[i]);
                    highest = std::max (highest, cents[i]);
                }
                if (peak < options.softestDb) { ++facts.tooSoft; continue; }
                const double mean = sw > 0.0 ? sm / sw : cents[a];

                Made m;
                m.onset = std::round (onset * 1000.0) / 1000.0;
                m.note.duration = std::round (duration * 1000.0) / 1000.0;
                m.note.velocity = velocityOf (peak);
                m.energy = energy * frame;
                const bool moves = options.glides && b > a && (highest - mean > options.stillCents || mean - lowest > options.stillCents);
                if (moves)
                {
                    // A glide: the head stands on the partial's first pitch, the points say how far it is from there.
                    std::vector<double> x, y;
                    for (size_t i = a; i <= b; ++i) { x.push_back ((p.times[i] - onset) / duration); y.push_back (cents[i] - cents[a]); }
                    x.push_back (1.0);                  // the tail: the last pitch, held for the one frame that was added
                    y.push_back (y.back());
                    std::vector<bool> keep (x.size(), false);
                    keep.front() = keep.back() = true;
                    thin (x, y, 0, x.size() - 1, options.glideCents, keep);
                    m.note.cents = hundredth (cents[a]);
                    for (size_t i = 0; i < x.size(); ++i)
                        if (keep[i]) m.note.breakpoints.push_back ({ x[i], i == 0 ? 0.0 : hundredth (y[i]), 0.0, false, 0 });
                    ++facts.glides;
                }
                else m.note.cents = hundredth (mean);

                // The level: the amplitude's course under the piece's own loudest point, along the note in ms.
                {
                    std::vector<double> x, y;
                    double low = 1.0, high = 0.0;
                    for (size_t i = a; i <= b; ++i)
                    {
                        x.push_back (p.times[i] - onset);
                        y.push_back (heightOf (db[i] - peak));
                        low = std::min (low, y.back());
                        high = std::max (high, y.back());
                    }
                    if (x.size() > 1 && high - low >= 0.01)
                    {
                        x.push_back (m.note.duration);
                        y.push_back (y.back());
                        std::vector<bool> keep (x.size(), false);
                        keep.front() = keep.back() = true;
                        thin (x, y, 0, x.size() - 1, options.levelTolerance, keep);
                        const auto space = curves::frameOf (made, 2, m.note.duration);
                        if (space.isCurve)
                        {
                            std::vector<curves::Point> points;
                            for (size_t i = 0; i < x.size(); ++i)
                                if (keep[i]) points.push_back ({ space.fromMs (x[i], m.note.duration), space.yLow + y[i] * (space.yHigh - space.yLow), 0.0 });
                            curves::setPoints (m.note, 2, points);
                            ++facts.curves;
                        }
                    }
                }
                notes.push_back (std::move (m));
            }
        }
    }

    if (options.mostNotes > 0 && (int) notes.size() > options.mostNotes)
    {
        std::stable_sort (notes.begin(), notes.end(), [] (const Made& a, const Made& b) { return a.energy > b.energy; });
        for (size_t i = (size_t) options.mostNotes; i < notes.size(); ++i)
        {
            if (! notes[i].note.breakpoints.empty()) --facts.glides;
            if (! curves::pointsOf (notes[i].note, 2).empty()) --facts.curves;
        }
        facts.overTheMost = (int) notes.size() - options.mostNotes;
        notes.resize ((size_t) options.mostNotes);
    }
    if (notes.empty())
        return juce::Result::fail ("No note is left of its " + juce::String (facts.partials) + (facts.partials == 1 ? " partial" : " partials") + ": "
                                   + juce::String (facts.tooShort) + " too short, " + juce::String (facts.tooSoft) + " too soft. The limits can be widened in the import window.");
    std::stable_sort (notes.begin(), notes.end(), [] (const Made& a, const Made& b) { return a.onset < b.onset || (! (b.onset < a.onset) && a.note.cents < b.note.cents); });

    // Stage 10e: one voice, or so many by register (Joost, 18 Dec): bands of equal width in pitch between the lowest
    // and the highest note, the first voice the highest band. A voice whose band holds no note is there all the same.
    const int count = juce::jlimit (1, 16, options.voices);
    double lowest = notes.front().note.cents, highest = lowest;
    for (const auto& m : notes) { lowest = std::min (lowest, m.note.cents); highest = std::max (highest, m.note.cents); }
    const double band = count > 1 ? (highest - lowest) / count : 0.0;
    std::vector<Voice> spread ((size_t) count);
    for (int v = 0; v < count; ++v)
    {
        spread[(size_t) v].name = count == 1 ? juce::String ("Partials") : "Partials " + juce::String (v + 1);
        spread[(size_t) v].midiChannel = slots::channelOf (playing::VoiceEngine::synth);
    }
    int moments = 0;
    double momentBefore = 0.0;
    for (auto& m : notes)
    {
        if (moments == 0 || momentBefore < m.onset) { ++moments; momentBefore = m.onset; }
        int place = 0;
        if (count > 1 && band > 0.0) place = count - 1 - juce::jlimit (0, count - 1, (int) std::floor ((m.note.cents - lowest) / band));
        auto& voice = spread[(size_t) place];
        if (voice.chords.empty() || voice.chords.back().onset < m.onset || m.onset < voice.chords.back().onset)
        {
            Chord chord;
            chord.onset = m.onset;
            voice.chords.push_back (std::move (chord));
        }
        facts.lengthMs = std::max (facts.lengthMs, m.onset + m.note.duration);
        voice.chords.back().notes.push_back (std::move (m.note));
        ++facts.notes;
    }
    if (options.way == Way::chords) facts.chords = moments;
    facts.bandCents = band;
    for (auto& voice : spread)
    {
        int held = 0;
        for (const auto& chord : voice.chords) held += (int) chord.notes.size();
        if (count > 1) facts.perVoice.push_back (held);
        voice.clef = voice.chords.empty() ? juce::String ("G") : voices::autoClef (voice);
        made.voices.push_back (std::move (voice));
    }
    voices::syncHeader (made);
    roll = std::move (made);
    if (factsOut != nullptr) *factsOut = facts;
    return juce::Result::ok();
}

juce::Result readFile (const juce::File& file, Roll& roll, juce::StringArray& remarks, const Options& options, Facts* factsOut)
{
    Analysis analysis;
    const auto read = readAnalysis (file, analysis);
    if (read.failed()) return read;
    Facts facts;
    const auto made = toRoll (analysis, options, roll, &facts);
    if (made.failed()) return juce::Result::fail (file.getFileName() + ": " + made.getErrorMessage());
    remarks.add (file.getFileNameWithoutExtension() + ": " + facts.remark());
    if (factsOut != nullptr) *factsOut = facts;
    return juce::Result::ok();
}

// --- Writing ---

juce::String Written::summary() const
{
    juce::String text = juce::String (partials) + (partials == 1 ? " partial, " : " partials, ") + juce::String (points) + " points, " + juce::String (lengthMs / 1000.0, 1) + " s.";
    if (slotsLeftOut > 0)
        text << " The slots of " << slotsLeftOut << (slotsLeftOut == 1 ? " note are" : " notes are") << " not in the file, but for the level of slot 2: a partial has frequency and amplitude alone.";
    return text;
}

juce::Result write (const Roll& given, const WritePlan& plan, juce::String& text, Written* factsOut)
{
    const Roll roll = plan.whatPlays ? playing::audible (given) : given;
    const double step = std::max (1.0, plan.stepMs);
    const double pitch = plan.standardPitch > 0.0 ? plan.standardPitch : 440.0;
    Written facts;
    int index = 0;
    juce::MemoryOutputStream partials;
    for (const auto& voice : roll.voices)
        for (const auto& chord : voice.chords)
            for (const auto& note : chord.notes)
            {
                const double duration = std::max (1.0, note.duration);
                const auto level = curves::pointsOf (note, 2);
                const auto space = curves::frameOf (roll, 2, duration);
                for (const auto& slot : note.slots)
                    if (slot.number != 2) { ++facts.slotsLeftOut; break; }
                const double peakDb = (juce::jlimit (1, 127, note.velocity) - 127) / 126.0 * plan.rangeDb;

                const auto glideAt = [&] (double position)
                {
                    const auto& g = note.breakpoints;
                    if (g.size() < 2) return 0.0;
                    if (position <= g.front().position) return g.front().cents;
                    for (size_t i = 1; i < g.size(); ++i)
                        if (position <= g[i].position)
                        {
                            const double length = g[i].position - g[i - 1].position;
                            const double t = length > 0.0 ? (position - g[i - 1].position) / length : 1.0;
                            return g[i - 1].cents + (g[i].cents - g[i - 1].cents) * notation::slopeCurve (t, g[i].slope);
                        }
                    return g.back().cents;
                };

                std::vector<double> times;
                for (double t = 0.0; t < duration - 1.0e-9; t += step) times.push_back (t);
                times.push_back (duration);
                juce::String points;
                points.preallocateBytes (times.size() * 34);
                for (double t : times)
                {
                    const double hz = pitch * std::pow (2.0, (note.cents + glideAt (t / duration) - 6900.0) / 1200.0);
                    double height = 1.0;
                    if (! level.empty() && space.isCurve && space.yHigh > space.yLow)
                        height = juce::jlimit (0.0, 1.0, (curves::valueAt (level, space.fromMs (t, duration)) - space.yLow) / (space.yHigh - space.yLow));
                    const double amp = plan.loudest * std::pow (10.0, (peakDb + (height - 1.0) * plan.rangeDb) / 20.0);
                    points << juce::String ((chord.onset + t) / 1000.0, 6) << " " << juce::String (hz, 6) << " " << juce::String (amp, 6) << " ";
                }
                partials << index << " " << (int) times.size() << " " << juce::String (chord.onset / 1000.0, 6) << " " << juce::String ((chord.onset + duration) / 1000.0, 6) << "\n"
                         << points.trimEnd() << "\n";
                ++index;
                facts.points += (int) times.size();
                facts.lengthMs = std::max (facts.lengthMs, chord.onset + duration);
            }
    if (index == 0)
        return juce::Result::fail (plan.whatPlays ? "Nothing would be in the file: no note of the roll sounds (muted notes and voices are left out; \"Everything\" writes them too)."
                                                  : "Nothing would be in the file: the roll has no notes.");
    facts.partials = index;
    text = "par-text-partials-format\npoint-type time frequency amplitude\npartials-count " + juce::String (index) + "\npartials-data\n" + partials.toString();
    if (factsOut != nullptr) *factsOut = facts;
    return juce::Result::ok();
}

juce::Result writeFile (const Roll& roll, const WritePlan& plan, const juce::File& file, Written* facts)
{
    juce::String text;
    const auto made = write (roll, plan, text, facts);
    if (made.failed()) return made;
    if (! file.replaceWithText (text, false, false, "\n")) return juce::Result::fail ("The file " + file.getFullPathName() + " could not be written.");
    return juce::Result::ok();
}

} // namespace maket::spear
