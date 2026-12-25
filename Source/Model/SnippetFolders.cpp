// SnippetFolders.cpp — stage 13d.1: see SnippetFolders.h.

#include "SnippetFolders.h"

namespace maket
{

const SnippetFolder* SnippetFolders::find (const juce::String& folderId) const
{
    for (const auto& f : folders) if (f.id == folderId) return &f;
    return nullptr;
}

SnippetFolder* SnippetFolders::findMutable (const juce::String& folderId)
{
    for (auto& f : folders) if (f.id == folderId) return &f;
    return nullptr;
}

juce::String SnippetFolders::folderOf (const juce::String& snippetId) const
{
    const auto found = where.find (snippetId);
    return found != where.end() ? found->second : juce::String();
}

juce::Result SnippetFolders::add (const juce::String& name, const juce::String& parent, juce::String& idOut)
{
    if (name.trim().isEmpty()) return juce::Result::fail ("A folder needs a name.");
    if (parent.isNotEmpty() && find (parent) == nullptr) return juce::Result::fail ("That folder is no longer in the list.");
    SnippetFolder f;
    juce::Random random;
    do f.id = "f" + juce::String::toHexString (random.nextInt()).paddedLeft ('0', 8).substring (0, 6);
    while (find (f.id) != nullptr);
    f.name = name.trim();
    f.parent = parent;
    folders.push_back (f);
    if (auto* p = findMutable (parent)) p->open = true;        // (so that the new folder is seen)
    idOut = f.id;
    return juce::Result::ok();
}

juce::Result SnippetFolders::rename (const juce::String& folderId, const juce::String& name)
{
    auto* f = findMutable (folderId);
    if (f == nullptr) return juce::Result::fail ("That folder is no longer in the list.");
    if (name.trim().isEmpty()) return juce::Result::fail ("A folder needs a name.");
    f->name = name.trim();
    return juce::Result::ok();
}

juce::Result SnippetFolders::remove (const juce::String& folderId)
{
    const auto* f = find (folderId);
    if (f == nullptr) return juce::Result::fail ("That folder is no longer in the list.");
    const auto parent = f->parent;
    for (auto& other : folders) if (other.parent == folderId) other.parent = parent;
    for (auto at = where.begin(); at != where.end();)
    {
        if (at->second != folderId) { ++at; continue; }
        if (parent.isEmpty()) at = where.erase (at);
        else { at->second = parent; ++at; }
    }
    folders.erase (std::remove_if (folders.begin(), folders.end(), [&folderId] (const SnippetFolder& x) { return x.id == folderId; }), folders.end());
    return juce::Result::ok();
}

juce::Result SnippetFolders::put (const juce::String& snippetId, const juce::String& folderId)
{
    if (snippetId.isEmpty()) return juce::Result::fail ("That snippet is not in the library.");
    if (folderId.isEmpty()) { where.erase (snippetId); return juce::Result::ok(); }
    auto* f = findMutable (folderId);
    if (f == nullptr) return juce::Result::fail ("That folder is no longer in the list.");
    where[snippetId] = folderId;
    return juce::Result::ok();
}

juce::Result SnippetFolders::moveFolder (const juce::String& folderId, const juce::String& newParent)
{
    auto* f = findMutable (folderId);
    if (f == nullptr) return juce::Result::fail ("That folder is no longer in the list.");
    if (newParent.isNotEmpty() && find (newParent) == nullptr) return juce::Result::fail ("That folder is no longer in the list.");
    if (newParent == folderId) return juce::Result::fail ("A folder cannot lie in itself.");
    if (newParent.isNotEmpty() && isInside (newParent, folderId)) return juce::Result::fail ("\"" + f->name + "\" cannot go into a folder that lies in it.");
    if (f->parent == newParent) return juce::Result::ok();
    // It comes after the folders that are there already.
    auto moved = *f;
    moved.parent = newParent;
    folders.erase (std::remove_if (folders.begin(), folders.end(), [&folderId] (const SnippetFolder& x) { return x.id == folderId; }), folders.end());
    folders.push_back (moved);
    return juce::Result::ok();
}

bool SnippetFolders::setOpen (const juce::String& folderId, bool open)
{
    auto* f = findMutable (folderId);
    if (f == nullptr || f->open == open) return false;
    f->open = open;
    return true;
}

void SnippetFolders::forget (const juce::String& snippetId)      { where.erase (snippetId); }

int SnippetFolders::depthOf (const juce::String& folderId) const
{
    int depth = 0;
    const auto* f = find (folderId);
    while (f != nullptr && f->parent.isNotEmpty() && depth < 64) { f = find (f->parent); ++depth; }
    return depth;
}

bool SnippetFolders::isInside (const juce::String& folderId, const juce::String& ancestorId) const
{
    int steps = 0;
    for (const auto* f = find (folderId); f != nullptr && steps < 64; f = find (f->parent), ++steps)
        if (f->id == ancestorId) return true;
    return false;
}

juce::String SnippetFolders::path (const juce::String& folderId) const
{
    juce::StringArray names;
    int steps = 0;
    for (const auto* f = find (folderId); f != nullptr && steps < 64; f = find (f->parent), ++steps) names.insert (0, f->name);
    return names.joinIntoString (" / ");
}

int SnippetFolders::count (const juce::String& folderId, const juce::StringArray& snippetIds) const
{
    int n = 0;
    for (const auto& [snippet, folder] : where)
        if (snippetIds.contains (snippet) && isInside (folder, folderId)) ++n;
    return n;
}

void SnippetFolders::collect (const juce::String& parent, int depth, const juce::StringArray& snippetIds, bool closedToo, std::vector<Row>& rows) const
{
    if (depth > 64) return;
    for (const auto& f : folders)
    {
        if (f.parent != parent) continue;
        rows.push_back ({ true, f.id, depth });
        if (f.open || closedToo) collect (f.id, depth + 1, snippetIds, closedToo, rows);
    }
    for (const auto& id : snippetIds)
        if (folderOf (id) == parent) rows.push_back ({ false, id, depth });
}

std::vector<SnippetFolders::Row> SnippetFolders::rows (const juce::StringArray& snippetIds, bool closedToo) const
{
    std::vector<Row> rows;
    collect ({}, 0, snippetIds, closedToo, rows);
    return rows;
}

// --- Stage 15f ---

const juce::StringArray& SnippetFolders::colourNames()
{
    static const juce::StringArray names { "red", "orange", "yellow", "green", "teal", "blue", "purple", "pink", "grey" };
    return names;
}

juce::uint32 SnippetFolders::colourValue (const juce::String& name)
{
    // Of one lightness, so that each reads on the dark panel and behind dark text on a block.
    static const juce::uint32 values[] = { 0xffd9534f, 0xffe08a3c, 0xffd4b83e, 0xff6cae5a, 0xff3fa8a0, 0xff4f8fd6, 0xff8f6fd0, 0xffd06fa8, 0xff8a8d93 };
    const int index = colourNames().indexOf (name);
    return index >= 0 ? values[index] : 0u;
}

juce::Result SnippetFolders::setColour (const juce::String& folderId, const juce::String& colourName)
{
    auto* folder = findMutable (folderId);
    if (folder == nullptr) return juce::Result::fail ("That folder is not in the list.");
    if (colourName.isNotEmpty() && ! colourNames().contains (colourName))
        return juce::Result::fail ("\"" + colourName + "\" is no colour of a folder: " + colourNames().joinIntoString (", ") + ".");
    folder->colour = colourName;
    return juce::Result::ok();
}

juce::String SnippetFolders::colourOfFolder (const juce::String& folderId) const
{
    int steps = 0;
    for (const auto* f = find (folderId); f != nullptr && ++steps <= 64; f = find (f->parent))
        if (f->colour.isNotEmpty()) return f->colour;
    return {};
}

namespace
{
    /** Small letters without their accents, for the search. */
    juce::String plain (const juce::String& text)
    {
        static const juce::String accented = juce::String::fromUTF8 ("\xc3\xa0\xc3\xa1\xc3\xa2\xc3\xa3\xc3\xa4\xc3\xa5\xc3\xa7\xc3\xa8\xc3\xa9\xc3\xaa\xc3\xab\xc3\xac\xc3\xad\xc3\xae\xc3\xaf\xc3\xb1\xc3\xb2\xc3\xb3\xc3\xb4\xc3\xb5\xc3\xb6\xc3\xb8\xc3\xb9\xc3\xba\xc3\xbb\xc3\xbc\xc3\xbd\xc3\xbf");
        static const juce::String bare = "aaaaaaceeeeiiiinoooooouuuuyy";
        return text.toLowerCase().replaceCharacters (accented, bare);
    }
}

bool SnippetFolders::nameHolds (const juce::String& name, const juce::String& typed)
{
    juce::StringArray words;
    words.addTokens (plain (typed), " \t", {});
    words.removeEmptyStrings();
    const auto in = plain (name);
    for (const auto& word : words)
        if (! in.contains (word)) return false;
    return true;
}

int SnippetFolders::collectFound (const juce::String& parent, int depth, const juce::StringArray& snippetIds, const std::function<juce::String (const juce::String&)>& nameOf,
                                  const juce::String& typed, bool allHere, std::vector<Row>& rows) const
{
    if (depth > 64) return 0;
    int found = 0;
    for (const auto& f : folders)
    {
        if (f.parent != parent) continue;
        // The folder's row first; taken away again when nothing in it is shown.
        const size_t before = rows.size();
        rows.push_back ({ true, f.id, depth });
        const int inIt = collectFound (f.id, depth + 1, snippetIds, nameOf, typed, allHere || nameHolds (f.name, typed), rows);
        if (inIt == 0) rows.resize (before);
        found += inIt;
    }
    for (const auto& id : snippetIds)
        if (folderOf (id) == parent && (allHere || nameHolds (nameOf ? nameOf (id) : id, typed)))
        {
            rows.push_back ({ false, id, depth });
            ++found;
        }
    return found;
}

std::vector<SnippetFolders::Row> SnippetFolders::rowsFound (const juce::StringArray& snippetIds, const std::function<juce::String (const juce::String&)>& nameOf,
                                                            const juce::String& typed, int* found) const
{
    std::vector<Row> rows;
    const int count = collectFound ({}, 0, snippetIds, nameOf, typed, false, rows);
    if (found != nullptr) *found = count;
    return rows;
}

juce::var SnippetFolders::toVar() const
{
    juce::Array<juce::var> list;
    for (const auto& f : folders)
    {
        auto* one = new juce::DynamicObject();
        one->setProperty ("id", f.id);
        one->setProperty ("name", f.name);
        if (f.parent.isNotEmpty()) one->setProperty ("in", f.parent);
        if (! f.open) one->setProperty ("closed", true);
        if (f.colour.isNotEmpty()) one->setProperty ("colour", f.colour);
        juce::Array<juce::var> inIt;
        for (const auto& [snippet, folder] : where) if (folder == f.id) inIt.add (snippet);
        if (! inIt.isEmpty()) one->setProperty ("snippets", inIt);
        list.add (juce::var (one));
    }
    return juce::var (list);
}

void SnippetFolders::fromVar (const juce::var& stored, const juce::StringArray& snippetIds)
{
    folders.clear();
    where.clear();
    const auto* list = stored.getArray();
    if (list == nullptr) return;
    for (const auto& one : *list)
    {
        SnippetFolder f;
        f.id = one["id"].toString();
        f.name = one["name"].toString().trim();
        f.parent = one["in"].toString();
        f.open = ! (bool) one["closed"];
        f.colour = one["colour"].toString();
        if (! colourNames().contains (f.colour)) f.colour.clear();
        if (f.id.isEmpty() || find (f.id) != nullptr) continue;
        if (f.name.isEmpty()) f.name = "folder";
        folders.push_back (f);
        if (const auto* inIt = one["snippets"].getArray())
            for (const auto& snippet : *inIt)
                if (snippetIds.contains (snippet.toString()) && where.find (snippet.toString()) == where.end()) where[snippet.toString()] = f.id;
    }
    // A folder whose parent is not there, or that lies in itself by a ring of parents, comes to the top.
    for (auto& f : folders)
    {
        if (f.parent.isEmpty()) continue;
        bool sound = find (f.parent) != nullptr;
        int steps = 0;
        for (const auto* up = find (f.parent); sound && up != nullptr; up = find (up->parent))
            if (up->id == f.id || ++steps > 64) sound = false;
        if (! sound) f.parent.clear();
    }
}

juce::StringArray SnippetFolders::snippetsBetween (const std::vector<Row>& shown, const juce::String& from, const juce::String& to)
{
    juce::StringArray snippets;
    for (const auto& row : shown) if (! row.isFolder) snippets.add (row.id);
    const int a = snippets.indexOf (from), b = snippets.indexOf (to);
    juce::StringArray between;
    if (a < 0 || b < 0) return between;
    for (int i = juce::jmin (a, b); i <= juce::jmax (a, b); ++i) between.add (snippets[i]);
    return between;
}

juce::Result SnippetFolders::putAll (const juce::StringArray& snippetIds, const juce::String& folderId, int* moved)
{
    if (moved != nullptr) *moved = 0;
    if (folderId.isNotEmpty() && find (folderId) == nullptr) return juce::Result::fail ("That folder is not in the list.");
    for (const auto& id : snippetIds)
    {
        if (id.isEmpty() || folderOf (id) == folderId) continue;
        if (const auto said = put (id, folderId); said.failed()) return said;
        if (moved != nullptr) ++*moved;
    }
    return juce::Result::ok();
}

} // namespace maket
