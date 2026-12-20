// BachShelf.cpp — see BachShelf.h.

#include "BachShelf.h"

#include "BachRoll.h"
#include "LlllText.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>

namespace maket::shelf
{

namespace
{
    const char* const keysName = "_x_x_x_x_keys_x_x_x_x_";
    const char* const realMarker = "_x_x_x_x_bach_float64_x_x_x_x_";
    // Two older spellings of the same marker (bach 0.5, and that one as a wrong text encoding left it), read alike.
    const char* const realMarkerOld = "\xcb\x87\xcb\x87\xcb\x87\xcb\x87_float64_\xcb\x87\xcb\x87\xcb\x87\xcb\x87";
    const char* const realMarkerBroken = "\xc3\x80\xc3\xa1\xc3\x80\xc3\xa1\xc3\x80\xc3\xa1\xc3\x80\xc3\xa1_float64_\xc3\x80\xc3\xa1\xc3\x80\xc3\xa1\xc3\x80\xc3\xa1\xc3\x80\xc3\xa1";
    constexpr int chunkSize = 4096;

    bool isRealMarker (const juce::String& s)
    {
        return s == realMarker || s == juce::String::fromUTF8 (realMarkerOld) || s == juce::String::fromUTF8 (realMarkerBroken);
    }

    // --- A small JSON reader: an object whose values are numbers, texts or arrays of those. ---
    // (Maket's own reader, so that names with spaces and whole numbers above 2^31 are taken as they stand.)

    struct Value
    {
        bool isText = false, isWhole = true;
        juce::String text;
        juce::int64 whole = 0;
        double real = 0.0;
    };

    struct Reader
    {
        explicit Reader (const juce::String& json) : utf8 (json.toStdString()), at (0) {}
        std::string utf8;
        size_t at;
        juce::String problem;

        bool fail (const juce::String& why) { if (problem.isEmpty()) problem = why + " (at character " + juce::String ((juce::int64) at) + ")"; return false; }
        void space() { while (at < utf8.size() && (utf8[at] == ' ' || utf8[at] == '\t' || utf8[at] == '\n' || utf8[at] == '\r')) ++at; }
        bool take (char c) { space(); if (at < utf8.size() && utf8[at] == c) { ++at; return true; } return false; }

        static void addCodePoint (std::string& out, juce::uint32 c)
        {
            if (c < 0x80) out += (char) c;
            else if (c < 0x800) { out += (char) (0xc0 | (c >> 6)); out += (char) (0x80 | (c & 0x3f)); }
            else if (c < 0x10000) { out += (char) (0xe0 | (c >> 12)); out += (char) (0x80 | ((c >> 6) & 0x3f)); out += (char) (0x80 | (c & 0x3f)); }
            else { out += (char) (0xf0 | (c >> 18)); out += (char) (0x80 | ((c >> 12) & 0x3f)); out += (char) (0x80 | ((c >> 6) & 0x3f)); out += (char) (0x80 | (c & 0x3f)); }
        }

        bool hex4 (juce::uint32& value)
        {
            if (at + 4 > utf8.size()) return fail ("A \\u in a text is cut off");
            value = 0;
            for (int i = 0; i < 4; ++i)
            {
                const char c = utf8[at++];
                value <<= 4;
                if (c >= '0' && c <= '9') value |= (juce::uint32) (c - '0');
                else if (c >= 'a' && c <= 'f') value |= (juce::uint32) (c - 'a' + 10);
                else if (c >= 'A' && c <= 'F') value |= (juce::uint32) (c - 'A' + 10);
                else return fail ("A \\u in a text is not followed by four hex digits");
            }
            return true;
        }

        bool text (juce::String& out)
        {
            space();
            if (at >= utf8.size() || utf8[at] != '"') return fail ("A text in quotes was expected");
            ++at;
            std::string s;
            while (at < utf8.size() && utf8[at] != '"')
            {
                char c = utf8[at++];
                if (c != '\\') { s += c; continue; }
                if (at >= utf8.size()) break;
                c = utf8[at++];
                switch (c)
                {
                    case 'n': s += '\n'; break;
                    case 't': s += '\t'; break;
                    case 'r': s += '\r'; break;
                    case 'b': s += '\b'; break;
                    case 'f': s += '\f'; break;
                    case 'u':
                    {
                        juce::uint32 code = 0;
                        if (! hex4 (code)) return false;
                        if (code >= 0xd800 && code < 0xdc00 && at + 1 < utf8.size() && utf8[at] == '\\' && utf8[at + 1] == 'u')
                        {
                            at += 2;
                            juce::uint32 low = 0;
                            if (! hex4 (low)) return false;
                            code = 0x10000 + ((code - 0xd800) << 10) + (low - 0xdc00);
                        }
                        addCodePoint (s, code);
                        break;
                    }
                    default: s += c; break;         // \" \\ \/
                }
            }
            if (at >= utf8.size()) return fail ("A text in quotes never ends");
            ++at;
            out = juce::String::fromUTF8 (s.data(), (int) s.size());
            return true;
        }

        bool scalar (Value& v)
        {
            space();
            if (at >= utf8.size()) return fail ("The file ends where a value was expected");
            const char c = utf8[at];
            if (c == '"') { v.isText = true; return text (v.text); }
            if (utf8.compare (at, 4, "true") == 0)  { at += 4; v.whole = 1; return true; }
            if (utf8.compare (at, 5, "false") == 0) { at += 5; v.whole = 0; return true; }
            if (utf8.compare (at, 4, "null") == 0)  { at += 4; v.isText = true; v.text = "null"; return true; }
            const size_t from = at;
            while (at < utf8.size() && std::strchr ("+-0123456789.eE", utf8[at]) != nullptr) ++at;
            if (at == from) return fail ("A number or a text was expected");
            const std::string number = utf8.substr (from, at - from);
            v.isWhole = number.find_first_of (".eE") == std::string::npos;
            v.real = std::strtod (number.c_str(), nullptr);
            v.whole = v.isWhole ? (juce::int64) std::strtoll (number.c_str(), nullptr, 10) : (juce::int64) v.real;
            return true;
        }

        /** A value of the shelf's object: one number or text, or an array of them. */
        bool values (std::vector<Value>& out)
        {
            out.clear();
            space();
            if (! take ('['))
            {
                if (at < utf8.size() && utf8[at] == '{') return fail ("An object stands where a list of atoms was expected");
                Value v;
                if (! scalar (v)) return false;
                out.push_back (std::move (v));
                return true;
            }
            if (take (']')) return true;
            for (;;)
            {
                Value v;
                if (! scalar (v)) return false;
                out.push_back (std::move (v));
                if (take (',')) continue;
                if (take (']')) return true;
                return fail ("A comma or a closing bracket was expected");
            }
        }
    };

    using Entries = std::map<juce::String, std::vector<Value>>;

    juce::Result readEntries (const juce::String& json, Entries& entries)
    {
        Reader r (json);
        if (! r.take ('{')) return juce::Result::fail ("The file does not begin with a brace, so it is no JSON file of a shelf.");
        if (! r.take ('}'))
            for (;;)
            {
                juce::String name;
                if (! r.text (name)) return juce::Result::fail (r.problem + ".");
                if (! r.take (':')) return juce::Result::fail ("A colon is missing after the name \"" + name + "\".");
                std::vector<Value> held;
                if (! r.values (held)) return juce::Result::fail (r.problem + ", in \"" + name + "\".");
                entries[name] = std::move (held);
                if (r.take (',')) continue;
                if (r.take ('}')) break;
                return juce::Result::fail ("A comma or a closing brace was expected after \"" + name + "\".");
            }
        return juce::Result::ok();
    }

    double realOf (juce::int64 low, juce::int64 high)
    {
        const juce::uint64 bits = (((juce::uint64) high & 0xffffffffULL) << 32) | ((juce::uint64) low & 0xffffffffULL);
        double value = 0.0;
        std::memcpy (&value, &bits, sizeof (value));
        return value;
    }

    /** The atoms into a list, by the rules of bach's parser for Max atoms (llll_parse and its symparser). */
    juce::Result listOf (const std::vector<Value>& atoms, Llll& content)
    {
        content = Llll::makeList();
        std::vector<std::vector<int>> path { {} };      // (the open lists are found by their places: `content` grows while it is filled)
        auto innermost = [&content, &path]() -> Llll&
        {
            Llll* list = &content;
            for (const int place : path.back()) list = &list->items[(size_t) place];
            return *list;
        };
        auto push = [&innermost, &path]
        {
            auto& list = innermost();
            list.items.push_back (Llll::makeList());
            auto deeper = path.back();
            deeper.push_back ((int) list.items.size() - 1);
            path.push_back (std::move (deeper));
        };
        auto pop = [&path] { if (path.size() < 2) return false; path.pop_back(); return true; };

        for (size_t i = 0; i < atoms.size(); ++i)
        {
            const auto& a = atoms[i];
            if (! a.isText)
            {
                innermost().items.push_back (a.isWhole ? Llll::makeInteger (a.whole) : Llll::makeReal (a.real));
                continue;
            }
            if (isRealMarker (a.text) && i + 2 < atoms.size() && ! atoms[i + 1].isText && ! atoms[i + 2].isText)
            {
                innermost().items.push_back (Llll::makeReal (realOf (atoms[i + 1].whole, atoms[i + 2].whole)));
                i += 2;
                continue;
            }
            const auto& s = a.text;
            if (s.startsWithChar ('`')) { innermost().items.push_back (Llll::makeSymbol (s.substring (1))); continue; }
            if (s.isEmpty() || s == "\"\"") { innermost().items.push_back (Llll::makeSymbol ({})); continue; }
            if (s.containsAnyOf (" \t\n\r,;")) { innermost().items.push_back (Llll::makeSymbol (s)); continue; }

            // No space in it: brackets open and close lists, what stands between them is read as a word.
            int from = 0;
            const int length = s.length();
            for (int c = 0; c <= length; ++c)
            {
                const bool bracket = c < length && juce::String ("()[]").containsChar (s[c]);
                if (c < length && ! bracket) continue;
                if (c > from)
                {
                    const auto word = s.substring (from, c);
                    if (word == "nil") innermost().items.push_back (Llll::makeList());
                    else if (word != "null")
                    {
                        auto atom = readLlllWord (word);
                        if (atom.isList()) atom = Llll::makeSymbol (word);
                        innermost().items.push_back (std::move (atom));
                    }
                }
                if (bracket)
                {
                    if (s[c] == '(' || s[c] == '[') push();
                    else if (! pop()) return juce::Result::fail ("A list is closed that was never opened.");
                }
                from = c + 1;
            }
        }
        if (path.size() != 1) return juce::Result::fail ("A list is opened and never closed.");
        return juce::Result::ok();
    }

    void addAtoms (const Llll& item, juce::Array<juce::var>& out)
    {
        switch (item.kind)
        {
            case Llll::Kind::list:
                out.add (juce::var ("["));
                for (const auto& inner : item.items) addAtoms (inner, out);
                out.add (juce::var ("]"));
                break;
            case Llll::Kind::integer:
                out.add (juce::var ((juce::int64) item.num));
                break;
            case Llll::Kind::real:
            {
                juce::uint64 bits = 0;
                const double value = item.value;
                std::memcpy (&bits, &value, sizeof (bits));
                out.add (juce::var (realMarker));
                out.add (juce::var ((juce::int64) (bits & 0xffffffffULL)));
                out.add (juce::var ((juce::int64) (bits >> 32)));
                break;
            }
            case Llll::Kind::rational:
                out.add (juce::var (juce::String (item.num) + "/" + juce::String (item.den)));
                break;
            case Llll::Kind::pitch:
                // A pitch name as the file spelled it; one without a spelling (none is made by Maket) as its cents.
                if (item.spelling.isNotEmpty() && ! item.spelling.startsWithChar ('`')) out.add (juce::var (item.spelling));
                else addAtoms (Llll::makeReal (item.value), out);
                break;
            case Llll::Kind::symbol:
                out.add (juce::var (llllSymbolWantsBacktick (item.text) ? "`" + item.text : item.text));
                break;
        }
    }

    juce::String quoted (const juce::String& text)
    {
        std::string out = "\"";
        for (const char c : text.toStdString())
        {
            switch (c)
            {
                case '"':  out += "\\\""; break;
                case '\\': out += "\\\\"; break;
                case '\n': out += "\\n"; break;
                case '\r': out += "\\r"; break;
                case '\t': out += "\\t"; break;
                default:
                    if ((unsigned char) c < 0x20) { char code[8]; std::snprintf (code, sizeof (code), "\\u%04x", (unsigned) (unsigned char) c); out += code; }
                    else out += c;
            }
        }
        out += "\"";
        return juce::String::fromUTF8 (out.data(), (int) out.size());
    }
}

bool looksLikeShelf (const juce::File& file)
{
    if (! file.existsAsFile()) return false;
    juce::FileInputStream in (file);
    if (! in.openedOk()) return false;
    juce::MemoryBlock head;
    in.readIntoMemoryBlock (head, 4096);
    const auto text = juce::String::fromUTF8 ((const char*) head.getData(), (int) head.getSize()).trimStart();
    if (! text.startsWithChar ('{')) return false;
    if (text.contains (keysName)) return true;
    // (Max writes the names first; a file that has them further on is read whole, when it is a .json file.)
    return file.hasFileExtension ("json") && file.getSize() < 64 * 1024 * 1024 && file.loadFileAsString().contains (keysName);
}

juce::String pattern() { return "*.json"; }

juce::var atomsOf (const Llll& content)
{
    juce::Array<juce::var> atoms;
    if (content.items.empty()) atoms.add (juce::var ("null"));         // (bach's word for an empty list)
    for (const auto& item : content.items) addAtoms (item, atoms);
    return juce::var (atoms);
}

juce::Result contentOf (const juce::var& atoms, Llll& content)
{
    std::vector<Value> values;
    if (const auto* list = atoms.getArray())
        for (const auto& a : *list)
        {
            Value v;
            if (a.isString()) { v.isText = true; v.text = a.toString(); }
            else if (a.isDouble()) { v.isWhole = false; v.real = (double) a; v.whole = (juce::int64) v.real; }
            else { v.whole = (juce::int64) a; v.real = (double) v.whole; }
            values.push_back (std::move (v));
        }
    return listOf (values, content);
}

juce::Result readText (const juce::String& json, std::vector<Item>& items)
{
    items.clear();
    Entries entries;
    if (const auto read = readEntries (json, entries); read.failed()) return read;
    const auto keys = entries.find (keysName);
    if (keys == entries.end())
        return juce::Result::fail ("This JSON file holds no list of names (`_x_x_x_x_keys_x_x_x_x_`), so it was not written by a bach.shelf.");

    for (const auto& key : keys->second)
    {
        const auto name = key.isText ? key.text : juce::String (key.whole);
        const auto count = entries.find (name + "_count");
        if (count == entries.end() || count->second.empty() || count->second.front().isText) continue;      // (as bach: a name without its list is passed over)
        std::vector<Value> atoms;
        for (juce::int64 chunk = 0; chunk < count->second.front().whole; ++chunk)
        {
            const auto part = entries.find (name + "_" + juce::String (chunk).paddedLeft ('0', 10));
            if (part != entries.end()) atoms.insert (atoms.end(), part->second.begin(), part->second.end());
        }
        Item item;
        item.name = name;
        if (const auto made = listOf (atoms, item.content); made.failed())
            return juce::Result::fail ("\"" + name + "\" on the shelf cannot be read: " + made.getErrorMessage());
        items.push_back (std::move (item));
    }
    return juce::Result::ok();
}

juce::Result readFile (const juce::File& file, std::vector<Item>& items)
{
    if (! file.existsAsFile()) return juce::Result::fail (file.getFileName() + " is not there.");
    const auto read = readText (file.loadFileAsString(), items);
    return read.failed() ? juce::Result::fail (file.getFileName() + ": " + read.getErrorMessage()) : read;
}

juce::String writeText (const std::vector<Item>& items)
{
    // Laid out as Max writes a dictionary: a tab, the name, " : ", the atoms on one line.
    juce::StringArray lines;
    juce::StringArray names;
    for (const auto& item : items) names.add (quoted (item.name));
    lines.add ("\t" + quoted (keysName) + " : [ " + names.joinIntoString (", ") + " ]");

    for (const auto& item : items)
    {
        const auto atoms = atomsOf (item.content);
        const auto& all = *atoms.getArray();
        int chunks = 0;
        for (int from = 0; from < all.size(); from += chunkSize, ++chunks)
        {
            juce::StringArray written;
            written.ensureStorageAllocated (chunkSize);
            for (int i = from; i < juce::jmin (all.size(), from + chunkSize); ++i)
                written.add (all[i].isString() ? quoted (all[i].toString()) : juce::String ((juce::int64) all[i]));
            lines.add ("\t" + quoted (item.name + "_" + juce::String (chunks).paddedLeft ('0', 10)) + " : [ " + written.joinIntoString (", ") + " ]");
        }
        lines.add ("\t" + quoted (item.name + "_count") + " : [ " + juce::String (chunks) + " ]");
    }
    return "{\n" + lines.joinIntoString (",\n") + "\n}\n";
}

juce::Result writeFile (const juce::File& file, const std::vector<Item>& items)
{
    juce::TemporaryFile temp (file);
    if (! temp.getFile().replaceWithText (writeText (items), false, false, "\n")) return juce::Result::fail ("The shelf could not be written to " + file.getFullPathName());
    if (! temp.overwriteTargetFileWithTemporary()) return juce::Result::fail ("The shelf could not be put in place at " + file.getFullPathName());
    return juce::Result::ok();
}

// --- The rolls on a shelf ---

juce::String ReadFacts::remark() const
{
    juce::String text = "a bach shelf of " + juce::String (items) + (items == 1 ? " item: " : " items: ") + juce::String (rolls) + (rolls == 1 ? " roll." : " rolls.");
    if (! scores.isEmpty()) text << " Of them " << juce::String (scores.size()) << (scores.size() == 1 ? " is a bach.score, turned into a roll (" : " are bach.scores, turned into rolls (") << scores.joinIntoString (", ") << ").";
    juce::StringArray passed;
    if (! others.isEmpty()) passed.add (juce::String (others.size()) + (others.size() == 1 ? " item that is no roll (" : " items that are no rolls (") + others.joinIntoString ("; ") + ")");
    if (! passed.isEmpty()) text << " Passed over: " << passed.joinIntoString (", ") << ".";
    return text;
}

juce::Result readRolls (const juce::File& file, std::vector<RollItem>& rolls, ReadFacts* factsOut)
{
    rolls.clear();
    std::vector<Item> items;
    if (const auto read = readFile (file, items); read.failed()) return read;
    ReadFacts facts;
    facts.items = (int) items.size();
    for (auto& item : items)
    {
        const auto head = item.content.size() > 0 && item.content[0].isSymbol() ? item.content[0].text : juce::String();
        RollItem made;
        made.name = item.name;
        if (head == "score")
        {
            // Stage 11a.1: a bach.score on the shelf comes in as a roll (`readBachRoll` turns it into one).
            if (const auto read = readBachRoll (item.content, made.roll, made.remarks); read.failed()) { facts.others.add (item.name + ": " + read.getErrorMessage()); continue; }
            if (made.roll.numNotes() == 0) { facts.others.add (item.name + ": a bach.score without a note"); continue; }
            facts.scores.add (item.name);
            rolls.push_back (std::move (made));
            continue;
        }
        const bool startsAsRoll = head == "roll" || (item.content.size() > 0 && item.content[0].isList());
        if (! startsAsRoll) { facts.others.add (item.name + ": " + (item.content.size() == 0 ? juce::String ("an empty list") : "it begins with `" + item.content[0].toLine().substring (0, 24) + "`")); continue; }
        if (const auto read = readBachRoll (item.content, made.roll, made.remarks); read.failed()) { facts.others.add (item.name + ": " + read.getErrorMessage()); continue; }
        if (made.roll.voices.empty()) { facts.others.add (item.name + ": it holds no voice"); continue; }
        rolls.push_back (std::move (made));
    }
    facts.rolls = (int) rolls.size();
    if (factsOut != nullptr) *factsOut = facts;
    if (rolls.empty()) return juce::Result::fail (file.getFileName() + ": " + facts.remark().replace ("a bach shelf", "A bach shelf") + " Nothing on it is a bach.roll.");
    return juce::Result::ok();
}

juce::Result readRoll (const juce::File& file, const juce::String& name, Roll& roll, juce::StringArray& remarks)
{
    std::vector<Item> items;
    if (const auto read = readFile (file, items); read.failed()) return read;
    for (const auto& item : items)
        if (item.name == name)
        {
            const auto read = readBachRoll (item.content, roll, remarks);
            return read.failed() ? juce::Result::fail ("\"" + name + "\" on the shelf " + file.getFileName() + ": " + read.getErrorMessage()) : read;
        }
    return juce::Result::fail ("The shelf " + file.getFileName() + " no longer holds \"" + name + "\".");
}

Item itemOf (const juce::String& name, const Roll& roll)
{
    Item item;
    item.name = name;
    item.content = bachRollAsList (roll);
    return item;
}

juce::StringArray uniqueNames (const juce::StringArray& wanted)
{
    juce::StringArray names;
    for (const auto& name : wanted)
    {
        const auto base = name.trim().isEmpty() ? juce::String ("untitled") : name.trim();
        auto unique = base;
        for (int n = 2; names.contains (unique); ++n) unique = base + " " + juce::String (n);
        names.add (unique);
    }
    return names;
}

} // namespace maket::shelf
