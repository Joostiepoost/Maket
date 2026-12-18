// OpenMusic.cpp — see OpenMusic.h.

#include "OpenMusic.h"

#include "../Engine/Playing.h"
#include "../Model/VoiceEdit.h"

#include <algorithm>
#include <cmath>

namespace maket::openmusic
{

juce::String pattern()      { return "*.omi"; }

bool looksLikeInstance (const juce::File& file)
{
    if (file.hasFileExtension ("omi")) return true;
    if (! file.existsAsFile() || file.getFileExtension().isNotEmpty()) return false;
    juce::FileInputStream in (file);
    if (! in.openedOk()) return false;
    char head[400] = {};
    const int got = in.read (head, 399);
    return juce::String::fromUTF8 (head, juce::jmax (0, got)).containsIgnoreCase ("*instance-to-load*");
}

// --- OpenMusic's scales (scales.lisp, *scales-list*: the value, the name, read on 18 Dec 2026) ---

const std::vector<Grid>& grids()
{
    static const std::vector<Grid> all {
        { "50.0", "5 EDO(i)", 5 },      { "50.1", "5 EDO(ii)", 5 },     { "1", "6 EDO_#", 6 },          { "60.1", "6 EDO_b", 6 },
        { "1.0", "6 EDO_om(t)", 6 },    { "70", "7 EDO", 7 },           { "80.0", "8 EDO_#", 8 },       { "80.1", "8 EDO_b", 8 },
        { "90.0", "9 EDO(i)", 9 },      { "90.1", "9 EDO(ii)", 9 },     { "100.0", "10 EDO(i)", 10 },   { "100.1", "10 EDO(ii)", 10 },
        { "2", "12 EDO_#", 12 },        { "120.1", "12 EDO_b", 12 },    { "140.0", "14 EDO(i)", 14 },   { "140.1", "14 EDO(ii)", 14 },
        { "150.0", "15 EDO(i)", 15 },   { "150.1", "15 EDO(ii)", 15 },  { "160.0", "16 EDO(i)", 16 },   { "160.1", "16 EDO(ii)", 16 },
        { "170", "17 EDO", 17 },        { "170.0", "17 EDO_#", 17 },    { "170.1", "17 EDO_b", 17 },    { "180.0", "18 EDO(i)", 18 },
        { "180.1", "18 EDO(ii)", 18 },  { "3", "18 EDO_om", 18 },       { "3.0", "18 EDO_om(t)", 18 },  { "190", "19 EDO", 19 },
        { "220", "22 EDO", 22 },        { "220.0", "22 EDO_#", 22 },    { "220.1", "22 EDO_b", 22 },    { "4", "24 EDO_#", 24 },
        { "240.1", "24 EDO_b", 24 },    { "300.0", "30 EDO_#", 30 },    { "300.1", "30 EDO_b", 30 },    { "5", "30 EDO_om", 30 },
        { "5.0", "30 EDO_om(t)", 30 },  { "310", "31 EDO", 31 },        { "360.0", "36 EDO_#", 36 },    { "360.1", "36 EDO_b", 36 },
        { "6", "36 EDO_om", 36 },       { "410.0", "41 EDO", 41 },      { "410.1", "41 EDO_#(a)", 41 }, { "410.2", "41 EDO_#(b)", 41 },
        { "410.3", "41 EDO_b(a)", 41 }, { "410.4", "42 EDO_b(b)", 41 }, { "420.0", "42 EDO_#", 42 },    { "420.1", "42 EDO_b", 42 },
        { "7", "42 EDO_om", 42 },       { "7.0", "42 EDO_om(t)", 42 },  { "480.0", "48 EDO_#", 48 },    { "480.1", "48 EDO_b", 48 },
        { "8", "48 EDO_om", 48 },       { "530.0", "53 EDO", 53 },      { "530.1", "53 EDO_#", 53 },    { "530.2", "53 EDO_b", 53 },
        { "600.0", "60 EDO_#", 60 },    { "600.1", "60 EDO_b", 60 },    { "10", "60 EDO_om", 60 },      { "720.0", "72 EDO_#", 72 },
        { "720.1", "72 EDO_b", 72 },    { "12", "72 EDO_om", 72 },      { "840.0", "84 EDO_#", 84 },    { "840.1", "84 EDO_b", 84 },
        { "14", "84 EDO_om", 84 },      { "960.0", "96 EDO_#", 96 },    { "960.1", "96 EDO_b", 96 },    { "16", "96 EDO_om", 96 } };
    return all;
}

namespace
{
    /** A number as Lisp reads it: digits, a sign, a point, an exponent (e, d, f, s, l), or a ratio (3/2). */
    bool numberOf (const juce::String& token, double& value)
    {
        const auto t = token.trim();
        if (t.isEmpty()) return false;
        if (t.containsChar ('/'))
        {
            const auto above = t.upToFirstOccurrenceOf ("/", false, false), below = t.fromFirstOccurrenceOf ("/", false, false);
            if (above.isEmpty() || below.isEmpty() || ! above.containsOnly ("+-0123456789") || ! below.containsOnly ("0123456789") || std::abs (below.getDoubleValue()) < 1.0e-300) return false;
            value = above.getDoubleValue() / below.getDoubleValue();
            return true;
        }
        if (! t.containsAnyOf ("0123456789")) return false;
        bool digits = false;
        for (int i = 0; i < t.length(); ++i)
        {
            const auto c = t[i];
            if (c >= '0' && c <= '9') { digits = true; continue; }
            if (c == '+' || c == '-' || c == '.') continue;
            if (digits && juce::String ("edfslEDFSL").containsChar (c) && i + 1 < t.length()) continue;
            return false;
        }
        value = t.toLowerCase().replaceCharacters ("dfsl", "eeee").getDoubleValue();
        return true;
    }

    /** The text of an approx as it is kept: as the file wrote it, a whole number without point ("8"), others as they stand ("480.0"). */
    juce::String gridText (const juce::String& token)
    {
        double value = 0.0;
        if (! numberOf (token, value)) return {};
        auto text = token.trim().toLowerCase();
        if (text.endsWithChar ('.')) text = text.dropLastCharacters (1);        // (Lisp's "8." is the whole number 8)
        if (text.startsWithChar ('+')) text = text.substring (1);
        return text;
    }
}

const Grid* gridOf (const juce::String& value)
{
    const auto wanted = gridText (value);
    for (const auto& grid : grids())
        if (grid.value == wanted) return &grid;
    return nullptr;
}

juce::String gridInWords (const juce::String& value)
{
    if (const auto* grid = gridOf (value)) return grid->name + " (" + grid->value + ")";
    const auto text = gridText (value);
    return (text.isNotEmpty() ? text : value.trim()) + " (no scale of OpenMusic: shown in semitones)";
}

juce::String gridByPitches (const Voice& voice)
{
    const auto holds = [&] (double step)
    {
        for (const auto& chord : voice.chords)
            for (const auto& note : chord.notes)
                if (std::abs (note.cents - step * std::round (note.cents / step)) > 1.0) return false;
        return true;
    };
    return holds (100.0) ? "2" : holds (50.0) ? "4" : "8";
}

// --- The small part of Lisp an instance file uses ---

namespace
{
    struct Node
    {
        enum Kind { list, atom, string };
        Kind kind = atom;
        juce::String text;              // an atom in small letters, or the words of a string
        std::vector<Node> items;

        bool isList() const                             { return kind == list; }
        bool isAtom (const char* word) const            { return kind == atom && text == word; }
        bool headIs (const char* word) const            { return kind == list && ! items.empty() && items.front().isAtom (word); }
    };

    /** The text as a list of its forms. Comments are passed over. Fails on a parenthesis or a string that does not close. */
    juce::Result parse (const juce::String& text, Node& top)
    {
        top = Node();
        top.kind = Node::list;
        std::vector<int> quotes;            // for every open list: how many quotes stood before it
        const int length = text.length();
        // (Nodes are filled in place: a vector that grows moves its items, so the open list is found again by path.)
        std::vector<size_t> path;
        const auto current = [&] () -> Node&
        {
            Node* at = &top;
            for (size_t step : path) at = &at->items[step];
            return *at;
        };
        std::vector<int> pendingQuotes { 0 };
        const auto add = [&] (Node made)
        {
            // A form after quotes is wrapped: 'x is (quote x).
            for (int q = 0; q < pendingQuotes.back(); ++q)
            {
                Node wrap;
                wrap.kind = Node::list;
                Node word;
                word.text = "quote";
                wrap.items.push_back (std::move (word));
                wrap.items.push_back (std::move (made));
                made = std::move (wrap);
            }
            pendingQuotes.back() = 0;
            current().items.push_back (std::move (made));
        };

        int i = 0;
        while (i < length)
        {
            const auto c = text[i];
            if (juce::CharacterFunctions::isWhitespace (c)) { ++i; continue; }
            if (c == ';') { while (i < length && text[i] != '\n' && text[i] != '\r') ++i; continue; }
            if (c == '#' && i + 1 < length && text[i + 1] == '|')
            {
                const int end = text.indexOf (i + 2, "|#");
                if (end < 0) return juce::Result::fail ("a comment that begins with #| does not end");
                i = end + 2;
                continue;
            }
            if (c == '#' && i + 1 < length && text[i + 1] == '\'') { i += 1; continue; }      // #'name: read as 'name
            if (c == '\'' || c == '`') { ++pendingQuotes.back(); ++i; continue; }
            if (c == ',') { ++i; continue; }
            if (c == '(')
            {
                // The list is put in place now (with the quotes that wait for it kept until it closes).
                const int quotesForIt = pendingQuotes.back();
                pendingQuotes.back() = 0;
                Node made;
                made.kind = Node::list;
                current().items.push_back (std::move (made));
                path.push_back (current().items.size() - 1);
                pendingQuotes.push_back (0);
                quotes.push_back (quotesForIt);
                ++i;
                continue;
            }
            if (c == ')')
            {
                if (path.empty()) return juce::Result::fail ("a parenthesis closes that was never opened");
                const int quotesForIt = quotes.back();
                quotes.pop_back();
                pendingQuotes.pop_back();
                const size_t place = path.back();
                path.pop_back();
                if (quotesForIt > 0)
                {
                    auto& holder = current();
                    Node made = std::move (holder.items[place]);
                    for (int q = 0; q < quotesForIt; ++q)
                    {
                        Node wrap;
                        wrap.kind = Node::list;
                        Node word;
                        word.text = "quote";
                        wrap.items.push_back (std::move (word));
                        wrap.items.push_back (std::move (made));
                        made = std::move (wrap);
                    }
                    holder.items[place] = std::move (made);
                }
                ++i;
                continue;
            }
            if (c == '"')
            {
                juce::String words;
                ++i;
                bool closed = false;
                while (i < length)
                {
                    const auto s = text[i];
                    if (s == '\\' && i + 1 < length) { words << juce::String::charToString (text[i + 1]); i += 2; continue; }
                    if (s == '"') { closed = true; ++i; break; }
                    words << juce::String::charToString (s);
                    ++i;
                }
                if (! closed) return juce::Result::fail ("a text in quotation marks does not end");
                Node made;
                made.kind = Node::string;
                made.text = words;
                add (std::move (made));
                continue;
            }
            // An atom: up to white space or a parenthesis. |a name with spaces| is one atom.
            juce::String word;
            while (i < length)
            {
                const auto a = text[i];
                if (a == '|')
                {
                    const int end = text.indexOfChar (i + 1, '|');
                    if (end < 0) return juce::Result::fail ("a name that begins with | does not end");
                    word << text.substring (i + 1, end);
                    i = end + 1;
                    continue;
                }
                if (juce::CharacterFunctions::isWhitespace (a) || a == '(' || a == ')' || a == '"' || a == ';') break;
                word << juce::String::charToString (a);
                ++i;
            }
            Node made;
            made.text = word.toLowerCase();
            add (std::move (made));
        }
        if (! path.empty()) return juce::Result::fail ("a parenthesis is opened and never closed");
        return juce::Result::ok();
    }

    /** What a form stands for, as far as an instance needs: a number, or a list of such. Nothing is run. */
    struct Data
    {
        bool isNumber = false, isList = false;
        double number = 0.0;
        std::vector<Data> items;
    };

    Data literal (const Node& node)
    {
        Data data;
        if (node.kind == Node::list)
        {
            data.isList = true;
            for (const auto& item : node.items) data.items.push_back (literal (item));
        }
        else if (node.kind == Node::atom)
        {
            if (node.text == "nil") data.isList = true;
            else data.isNumber = numberOf (node.text, data.number);
        }
        return data;
    }

    Data valueOf (const Node& node)
    {
        if (node.kind != Node::list) return literal (node);
        if (node.headIs ("quote")) return node.items.size() > 1 ? literal (node.items[1]) : Data();
        if (node.headIs ("list"))
        {
            Data data;
            data.isList = true;
            for (size_t i = 1; i < node.items.size(); ++i) data.items.push_back (valueOf (node.items[i]));
            return data;
        }
        if (node.headIs ("append"))         // (OpenMusic cuts a list of more than 2047 items into parts)
        {
            Data data;
            data.isList = true;
            for (size_t i = 1; i < node.items.size(); ++i)
            {
                auto part = valueOf (node.items[i]);
                for (auto& item : part.items) data.items.push_back (std::move (item));
            }
            return data;
        }
        Data unknown;
        unknown.isList = node.items.empty();
        return unknown;
    }

    const Node* unquoted (const Node& node)
    {
        return node.headIs ("quote") && node.items.size() > 1 ? &node.items[1] : &node;
    }

    /** One chord-seq as its file gives it. */
    struct Found
    {
        juce::String name;
        Data midics, onsets, durs, vels, offsets, chans;
        double legato = 0.0;
        juce::String approx;
    };

    struct Search
    {
        std::vector<Found> voices;
        bool multi = false;
        juce::StringArray others;       // classes of other objects the file makes
    };

    void walk (const Node& node, const juce::String& nameHere, Search& found)
    {
        if (! node.isList() || node.items.empty()) return;
        if (node.headIs ("let") || node.headIs ("let*"))
        {
            // (let ((newobj <the object>)) ... (set-name newobj "its name") ... newobj)
            juce::String name;
            for (size_t i = 2; i < node.items.size(); ++i)
                if (node.items[i].headIs ("set-name") && node.items[i].items.size() > 2 && node.items[i].items[2].kind == Node::string)
                    name = node.items[i].items[2].text;
            if (node.items.size() > 1) walk (node.items[1], name, found);
            for (size_t i = 2; i < node.items.size(); ++i) walk (node.items[i], {}, found);
            return;
        }
        if (node.headIs ("make-instance") && node.items.size() > 1)
        {
            const auto* named = unquoted (node.items[1]);
            const auto type = named->kind == Node::atom ? named->text.fromLastOccurrenceOf ("::", false, false).fromLastOccurrenceOf (":", false, false) : juce::String();
            if (type == "chord-seq")
            {
                Found voice;
                voice.name = nameHere;
                for (size_t i = 2; i + 1 < node.items.size(); i += 2)
                {
                    if (node.items[i].kind != Node::atom) continue;
                    const auto key = node.items[i].text;
                    const auto& given = node.items[i + 1];
                    if (key == ":lmidic")        voice.midics = valueOf (given);
                    else if (key == ":lonset")   voice.onsets = valueOf (given);
                    else if (key == ":ldur")     voice.durs = valueOf (given);
                    else if (key == ":lvel")     voice.vels = valueOf (given);
                    else if (key == ":loffset")  voice.offsets = valueOf (given);
                    else if (key == ":lchan")    voice.chans = valueOf (given);
                    else if (key == ":legato")   { const auto v = valueOf (given); if (v.isNumber) voice.legato = v.number; }
                    else if (key == ":approx")   { if (unquoted (given)->kind == Node::atom) voice.approx = gridText (unquoted (given)->text); }
                }
                found.voices.push_back (std::move (voice));
                return;
            }
            if (type == "multi-seq") found.multi = true;
            else if (type.isNotEmpty()) found.others.addIfNotAlreadyThere (type);
            for (size_t i = 2; i < node.items.size(); ++i) walk (node.items[i], {}, found);
            return;
        }
        for (const auto& item : node.items) walk (item, nameHere, found);
    }

    /** OpenMusic's way with a list that is shorter than the chords: the last value goes on. */
    struct Runner
    {
        explicit Runner (const Data& d) : data (d) {}
        const Data& data;
        size_t at = 0;
        const Data* last = nullptr;
        bool more() const           { return data.isList ? at < data.items.size() : (data.isNumber && at == 0); }
        const Data* next()
        {
            if (data.isList) { if (at < data.items.size()) last = &data.items[at++]; }
            else if (data.isNumber && at == 0) { last = &data; ++at; }
            return last;
        }
    };

    /** The value for note `n` of a chord: from a list by its place (the last goes on), or the one number. */
    double forNote (const Data* given, size_t n, double otherwise)
    {
        if (given == nullptr) return otherwise;
        if (given->isNumber) return given->number;
        if (! given->isList || given->items.empty()) return otherwise;
        const auto& item = given->items[std::min (n, given->items.size() - 1)];
        return item.isNumber ? item.number : otherwise;
    }
}

juce::String ReadFacts::remark() const
{
    juce::String text = "an OpenMusic " + kind + ": " + juce::String (voices) + (voices == 1 ? " voice, " : " voices, ") + juce::String (notes) + (notes == 1 ? " note" : " notes") + ".";
    if (! grids.isEmpty())
    {
        juce::StringArray named;
        bool same = true;
        for (const auto& g : grids) same = same && g == grids[0];
        if (same) named.add (gridInWords (grids[0]));
        else for (int v = 0; v < grids.size(); ++v) named.add ("voice " + juce::String (v + 1) + " " + gridInWords (grids[v]));
        text << " OpenMusic's scale: " << named.joinIntoString ("; ") << ".";
    }
    if (notesWithOffset > 0)
        text << " " << notesWithOffset << (notesWithOffset == 1 ? " note stood" : " notes stood") << " after the onset of its chord (an offset) and is now a chord of its own.";
    if (voicesWithLegato > 0) text << " The durations follow the file's legato.";
    if (channels.size() > 1 || (channels.size() == 1 && channels[0] != 1))
    {
        juce::StringArray list;
        for (int c : channels) list.add (juce::String (c));
        text << " The notes named MIDI " << (channels.size() == 1 ? "channel " : "channels ") << list.joinIntoString (", ") << ": a roll does not keep them.";
    }
    return text;
}

juce::Result read (const juce::String& text, Roll& roll, const ReadOptions& options, ReadFacts* factsOut)
{
    Node top;
    const auto parsed = parse (text, top);
    if (parsed.failed()) return juce::Result::fail ("It is not an OpenMusic instance Maket can read: " + parsed.getErrorMessage() + ".");
    Search found;
    walk (top, {}, found);
    if (found.voices.empty())
    {
        if (! found.others.isEmpty())
            return juce::Result::fail ("The instance holds " + found.others.joinIntoString (", ") + " and no chord-seq. Maket reads a chord-seq and a multi-seq.");
        return juce::Result::fail ("There is no chord-seq in it. Maket reads an OpenMusic instance that holds a chord-seq or a multi-seq.");
    }

    Roll made;
    HeaderEntry table;
    table.name = "slotinfo";
    made.header.push_back (std::move (table));
    made.slotInfo = (options.table != nullptr ? *options.table : slots::Plan()).slotInfo();

    ReadFacts facts;
    facts.kind = found.multi || found.voices.size() > 1 ? "multi-seq" : "chord-seq";
    juce::StringArray namesUsed;
    for (size_t v = 0; v < found.voices.size(); ++v)
    {
        const auto& from = found.voices[v];
        // The chords, by OpenMusic's own rule (chordseq.lisp, do-initialize): as many as the longest of the lists of
        // pitches, velocities, durations and offsets; a list that ends goes on with its last value.
        Runner midics (from.midics), vels (from.vels), durs (from.durs), offsets (from.offsets), chans (from.chans);
        std::vector<double> given;
        if (from.onsets.isList) { for (const auto& o : from.onsets.items) if (o.isNumber) given.push_back (o.number); }
        else if (from.onsets.isNumber) given.push_back (from.onsets.number);
        const double step = given.size() >= 2 ? given[given.size() - 1] - given[given.size() - 2] : 1000.0;
        size_t nextOnset = 0;
        double onset = 0.0;

        struct Placed { double time, cents, duration; int velocity; };
        std::vector<Placed> placed;
        int chordsHere = 0;
        while (midics.more() || vels.more() || durs.more() || offsets.more())
        {
            const auto* midic = midics.next();
            const auto* vel = vels.next();
            const auto* dur = durs.next();
            const auto* offset = offsets.next();
            const auto* chan = chans.next();
            onset = chordsHere == 0 ? (nextOnset < given.size() ? given[nextOnset++] : 0.0)
                                    : (nextOnset < given.size() ? given[nextOnset++] : onset + step);
            onset = std::round (onset);
            const double until = nextOnset < given.size() ? given[nextOnset] : onset + step;       // where the next chord begins, or the end
            ++chordsHere;
            if (midic == nullptr) continue;
            std::vector<double> pitches;
            if (midic->isNumber) pitches.push_back (midic->number);
            else for (const auto& p : midic->items) if (p.isNumber) pitches.push_back (p.number);
            for (size_t n = 0; n < pitches.size(); ++n)
            {
                Placed note;
                double after = forNote (offset, n, 0.0);
                note.duration = forNote (dur, n, 1000.0);
                if (from.legato > 0.0)
                {
                    // With a legato the durations are that percentage of the time to the next chord, and offsets do not count.
                    note.duration = std::round ((until - onset) * from.legato / 100.0);
                    after = 0.0;
                }
                if (std::abs (after) > 1.0e-9) ++facts.notesWithOffset;
                note.time = onset + after;
                note.cents = pitches[n];
                note.duration = std::max (1.0, note.duration);
                note.velocity = juce::jlimit (0, 127, juce::roundToInt (forNote (vel, n, 100.0)));
                const int channel = juce::roundToInt (forNote (chan, n, 1.0));
                facts.channels.addIfNotAlreadyThere (channel);
                placed.push_back (note);
                facts.lengthMs = std::max (facts.lengthMs, note.time + note.duration);
            }
        }
        if (from.legato > 0.0) ++facts.voicesWithLegato;
        facts.chords += chordsHere;
        facts.notes += (int) placed.size();
        facts.grids.add (from.approx);

        std::stable_sort (placed.begin(), placed.end(), [] (const Placed& a, const Placed& b) { return a.time < b.time || (! (b.time < a.time) && a.cents < b.cents); });
        Voice voice;
        auto name = from.name.trim().isNotEmpty() ? from.name.trim() : "voice " + juce::String ((int) v + 1);
        if (namesUsed.contains (name))
        {
            int n = 2;
            while (namesUsed.contains (name + " (" + juce::String (n) + ")")) ++n;
            name << " (" << n << ")";
        }
        namesUsed.add (name);
        voice.name = name;
        voice.midiChannel = slots::channelOf (playing::VoiceEngine::synth);       // (ScAst's code for the engine, not a MIDI channel)
        voice.omGrid = from.approx;
        for (const auto& p : placed)
        {
            Note note;
            note.cents = p.cents;
            note.duration = p.duration;
            note.velocity = p.velocity;
            if (voice.chords.empty() || voice.chords.back().onset < p.time || p.time < voice.chords.back().onset)
            {
                Chord chord;
                chord.onset = p.time;
                voice.chords.push_back (std::move (chord));
            }
            voice.chords.back().notes.push_back (std::move (note));
        }
        voice.clef = voices::autoClef (voice);
        made.voices.push_back (std::move (voice));
    }
    facts.voices = (int) made.voices.size();
    facts.channels.sort();
    if (facts.notes == 0) return juce::Result::fail ("The " + facts.kind + " in it has no notes.");
    voices::syncHeader (made);
    roll = std::move (made);
    if (factsOut != nullptr) *factsOut = facts;
    return juce::Result::ok();
}

juce::Result readFile (const juce::File& file, Roll& roll, juce::StringArray& remarks, const ReadOptions& options, ReadFacts* factsOut)
{
    if (! file.existsAsFile()) return juce::Result::fail ("There is no file " + file.getFullPathName() + ".");
    ReadFacts facts;
    const auto done = read (file.loadFileAsString(), roll, options, &facts);
    if (done.failed()) return juce::Result::fail (file.getFileName() + ": " + done.getErrorMessage());
    remarks.add (file.getFileNameWithoutExtension() + ": " + facts.remark());
    if (factsOut != nullptr) *factsOut = facts;
    return juce::Result::ok();
}

// --- Writing ---

juce::String Written::summary() const
{
    juce::String text = "a " + kind + " of " + juce::String (voices) + (voices == 1 ? " voice, " : " voices, ") + juce::String (notes) + (notes == 1 ? " note, " : " notes, ")
                        + juce::String (lengthMs / 1000.0, 1) + " s.";
    if (! grids.isEmpty())
    {
        bool same = true;
        for (const auto& g : grids) same = same && g == grids[0];
        juce::StringArray named;
        if (same) named.add (gridInWords (grids[0]));
        else for (int v = 0; v < grids.size(); ++v) named.add ("voice " + juce::String (v + 1) + " " + gridInWords (grids[v]));
        text << " OpenMusic's scale: " << named.joinIntoString ("; ") << ".";
    }
    juce::StringArray left;
    if (glides > 0) left.add (juce::String (glides) + (glides == 1 ? " glide" : " glides"));
    if (slots > 0) left.add ("the slots of " + juce::String (slots) + (slots == 1 ? " note" : " notes"));
    if (markers > 0) left.add (juce::String (markers) + (markers == 1 ? " marker" : " markers"));
    if (! left.isEmpty()) text << " Left out, a chord-seq has no place for them: " << left.joinIntoString (", ") << ".";
    if (pitchesRounded > 0) text << " " << pitchesRounded << (pitchesRounded == 1 ? " pitch was" : " pitches were") << " rounded to a whole cent.";
    if (timesRounded > 0) text << " " << timesRounded << (timesRounded == 1 ? " time was" : " times were") << " rounded to a whole millisecond.";
    return text;
}

namespace
{
    juce::String whole (double value)       { return juce::String ((juce::int64) std::llround (value)); }

    /** The name a voice is written with: none for the names Maket gives a voice that had none ("voice 2"). */
    juce::String nameToWrite (const juce::String& name)
    {
        const auto n = name.trim();
        return n.startsWith ("voice ") && n.substring (6).containsOnly ("0123456789") ? juce::String() : n;
    }

    juce::String lispText (const juce::String& words)
    {
        return "\"" + words.replace ("\\", "\\\\").replace ("\"", "\\\"") + "\"";
    }

    /** What OpenMusic puts after an object it has made again (extras.lisp): the MIDI port of every note (0, as
        OpenMusic writes it), no colours, no extras, no patch, the name, no tonality. */
    juce::String afterObject (const juce::String& ports, const juce::String& name)
    {
        return " (load-port-info newobj (quote " + ports + ")) (init-mus-color newobj (quote nil)) (set-extra-pairs newobj (quote nil)) (set-patch-pairs newobj (quote nil))"
               " (set-name newobj " + (name.isNotEmpty() ? lispText (name) : juce::String ("nil")) + ") (set-tonalite newobj nil) newobj)";
    }
}

juce::Result write (const Roll& given, const WritePlan& plan, juce::String& text, Written* factsOut)
{
    if (plan.grid.trim().isNotEmpty() && gridText (plan.grid).isEmpty())
        return juce::Result::fail ("\"" + plan.grid.trim() + "\" is no value for OpenMusic's scale: it is a number, such as 2, 4, 8 or 480.0.");
    const Roll roll = plan.whatPlays ? playing::audible (given) : given;

    Written facts;
    facts.markers = (int) roll.markers.size();
    juce::StringArray forms, portsOfVoices;
    for (const auto& voice : roll.voices)
    {
        if (voice.numNotes() == 0) continue;
        juce::StringArray midics, onsets, durs, vels, offsets, chans, ports;
        double end = 0.0, lastOnset = 0.0;
        for (const auto& chord : voice.chords)
        {
            if (chord.notes.empty()) continue;
            juce::StringArray m, d, ve, o, c;
            if (std::abs (chord.onset - std::round (chord.onset)) > 1.0e-6) ++facts.timesRounded;
            const double onset = std::max (0.0, std::round (chord.onset));
            for (const auto& note : chord.notes)
            {
                if (std::abs (note.cents - std::round (note.cents)) > 1.0e-6) ++facts.pitchesRounded;
                if (std::abs (note.duration - std::round (note.duration)) > 1.0e-6) ++facts.timesRounded;
                if (! note.breakpoints.empty()) ++facts.glides;
                if (! note.slots.empty()) ++facts.slots;
                const double duration = std::max (1.0, std::round (note.duration));
                m.add (whole (note.cents));
                d.add (whole (duration));
                ve.add (juce::String (juce::jlimit (0, 127, note.velocity)));
                o.add ("0");
                c.add ("1");
                end = std::max (end, onset + duration);
                ++facts.notes;
            }
            midics.add ("(" + m.joinIntoString (" ") + ")");
            durs.add ("(" + d.joinIntoString (" ") + ")");
            vels.add ("(" + ve.joinIntoString (" ") + ")");
            offsets.add ("(" + o.joinIntoString (" ") + ")");
            chans.add ("(" + c.joinIntoString (" ") + ")");
            ports.add ("(" + o.joinIntoString (" ") + ")");         // (a 0 for every note, as the offsets are)
            onsets.add (whole (onset));
            lastOnset = onset;
            ++facts.chords;
        }
        // One more onset is the end of the sequence, as OpenMusic writes it.
        onsets.add (whole (std::max (end, lastOnset + 1.0)));
        facts.lengthMs = std::max (facts.lengthMs, end);
        const auto grid = plan.grid.trim().isNotEmpty() ? gridText (plan.grid) : (gridText (voice.omGrid).isNotEmpty() ? gridText (voice.omGrid) : gridByPitches (voice));
        facts.grids.add (grid);
        ++facts.voices;
        forms.add ("(let ((newobj (when (find-class (quote chord-seq) nil) (make-instance (quote chord-seq)"
                   " :lmidic (quote (" + midics.joinIntoString (" ") + "))"
                   " :lonset (quote (" + onsets.joinIntoString (" ") + "))"
                   " :ldur (quote (" + durs.joinIntoString (" ") + "))"
                   " :lvel (quote (" + vels.joinIntoString (" ") + "))"
                   " :loffset (quote (" + offsets.joinIntoString (" ") + "))"
                   " :lchan (quote (" + chans.joinIntoString (" ") + "))"
                   " :legato 0 :approx " + grid + "))))" + afterObject ("(" + ports.joinIntoString (" ") + ")", nameToWrite (voice.name)));
        portsOfVoices.add ("(" + ports.joinIntoString (" ") + ")");
    }
    if (forms.isEmpty())
        return juce::Result::fail (plan.whatPlays ? "Nothing would be in the file: no note of the roll sounds (muted notes and voices are left out; \"Everything\" writes them too)."
                                                  : "Nothing would be in the file: the roll has no notes.");
    facts.kind = forms.size() == 1 ? "chord-seq" : "multi-seq";
    const auto object = forms.size() == 1 ? forms[0]
                                          : "(if (find-class (quote multi-seq) nil) (let ((newobj (make-instance (quote multi-seq) :chord-seqs (list " + forms.joinIntoString (" ")
                                            + ") :from-file t)))" + afterObject ("(" + portsOfVoices.joinIntoString (" ") + ")", {}) + ")";
    // The header and the two forms, as OpenMusic's "save-instance" writes them.
    text = ";fileheader\n; (" + plan.version + " :inst 0 0 0 \"doc\" 183)\n;endfileheader\n"
           "(in-package :om)(setf *instance-to-load* (omng-make-new-instance " + object + " \"instance\"))\n";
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

} // namespace maket::openmusic
