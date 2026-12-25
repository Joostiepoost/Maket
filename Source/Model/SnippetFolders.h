// SnippetFolders.h — stage 13d.1 (15a of the plan, pulled forward): folders in the list of snippets.
// A tree of named folders, and for every snippet that lies in one, its folder. The snippets themselves stay what
// and where they are in the project's folder: a folder here is a place in the list, nothing on the disk.

#pragma once

#include <JuceHeader.h>
#include <functional>
#include <map>
#include <vector>

namespace maket
{

struct SnippetFolder
{
    juce::String id;            // "f" and six hex digits, never changed
    juce::String name;
    juce::String parent;        // the folder it lies in; empty: at the top of the list
    bool open = true;           // shown with what is in it
    juce::String colour;        // stage 15f: one of `SnippetFolders::colourNames`; empty: none of its own
};

class SnippetFolders
{
public:
    const std::vector<SnippetFolder>& all() const       { return folders; }
    bool isEmpty() const                                { return folders.empty(); }
    const SnippetFolder* find (const juce::String& folderId) const;

    /** The folder a snippet lies in; empty: at the top of the list. */
    juce::String folderOf (const juce::String& snippetId) const;

    /** A new folder, in `parent` (empty: at the top), after the folders that are there. */
    juce::Result add (const juce::String& name, const juce::String& parent, juce::String& idOut);
    juce::Result rename (const juce::String& folderId, const juce::String& name);
    /** Takes the folder away. What was in it, snippets and folders, goes to the folder it lay in. */
    juce::Result remove (const juce::String& folderId);
    /** Puts a snippet in a folder; an empty folder id: at the top of the list. */
    juce::Result put (const juce::String& snippetId, const juce::String& folderId);
    /** Moves a folder, with all that is in it, into another one (empty: to the top). Refused into itself or
        into a folder that lies in it. */
    juce::Result moveFolder (const juce::String& folderId, const juce::String& newParent);
    bool setOpen (const juce::String& folderId, bool open);
    /** A snippet that left the library. */
    void forget (const juce::String& snippetId);

    /** How deep a folder lies: 0 at the top. */
    int depthOf (const juce::String& folderId) const;
    /** Whether `folderId` is `ancestorId` or lies in it, however deep. */
    bool isInside (const juce::String& folderId, const juce::String& ancestorId) const;
    /** The names from the top down: "strings / high". */
    juce::String path (const juce::String& folderId) const;
    /** How many of these snippets lie in the folder, the folders in it counted too. */
    int count (const juce::String& folderId, const juce::StringArray& snippetIds) const;

    struct Row
    {
        bool isFolder = false;
        juce::String id;
        int depth = 0;
    };
    /** The list as it is shown: of every level first its folders, in their order, then its snippets, in the
        order given (the library's). What lies in a closed folder is left out, unless `closedToo`. */
    std::vector<Row> rows (const juce::StringArray& snippetIds, bool closedToo = false) const;

    // --- Stage 13e: several snippets at once ---
    /** The snippets of a shown list from one to another, both counted, whichever comes first; the folders
        between them are passed over. Empty when one of the two is not in the list. */
    static juce::StringArray snippetsBetween (const std::vector<Row>& shown, const juce::String& from, const juce::String& to);
    /** Puts these snippets in a folder together (an empty folder id: at the top of the list). A folder that is
        not there is refused, and then none is moved. `moved`: how many did not lie there already. */
    juce::Result putAll (const juce::StringArray& snippetIds, const juce::String& folderId, int* moved = nullptr);

    // --- Stage 15f: a colour for a folder, and the list searched by name ---

    /** The colours a folder can have, by their names (what the project's file keeps). */
    static const juce::StringArray& colourNames();
    /** A colour by its name, as 0xAARRGGBB; 0 for a name that is none. (A number, so that no interface code is needed here.) */
    static juce::uint32 colourValue (const juce::String& name);
    /** Gives a folder a colour (one of `colourNames`), or takes it away (empty). */
    juce::Result setColour (const juce::String& folderId, const juce::String& colourName);
    /** The colour a folder shows: its own, or else that of the nearest folder it lies in that has one; empty: none. */
    juce::String colourOfFolder (const juce::String& folderId) const;
    /** The colour a snippet shows: that of its folder; empty: none. */
    juce::String colourOfSnippet (const juce::String& snippetId) const    { return colourOfFolder (folderOf (snippetId)); }

    /** Whether a name holds what was typed: every word typed is somewhere in the name, capitals and accents of
        no account. Nothing typed matches everything. */
    static bool nameHolds (const juce::String& name, const juce::String& typed);
    /** The list as it is shown while something is typed in the search field: the snippets whose name holds it
        (`nameOf` gives a snippet's name), and every snippet of a folder whose own name holds it; each under the
        folders it lies in, which are all shown open, whatever they are in the list. Folders that hold no match
        are left out. `found` gets how many snippets are shown. */
    std::vector<Row> rowsFound (const juce::StringArray& snippetIds, const std::function<juce::String (const juce::String&)>& nameOf,
                                const juce::String& typed, int* found = nullptr) const;

    /** The folders as a list, for the project's file. */
    juce::var toVar() const;
    /** Reads what `toVar` wrote. What does not fit is put right: a folder without its parent comes to the top, a
        snippet that is not in `snippetIds`, or whose folder is not there, is left out. */
    void fromVar (const juce::var& stored, const juce::StringArray& snippetIds);

private:
    SnippetFolder* findMutable (const juce::String& folderId);
    void collect (const juce::String& parent, int depth, const juce::StringArray& snippetIds, bool closedToo, std::vector<Row>& rows) const;
    int collectFound (const juce::String& parent, int depth, const juce::StringArray& snippetIds, const std::function<juce::String (const juce::String&)>& nameOf,
                      const juce::String& typed, bool allHere, std::vector<Row>& rows) const;

    std::vector<SnippetFolder> folders;
    std::map<juce::String, juce::String> where;         // snippet id -> folder id (only snippets that lie in a folder)
};

} // namespace maket
