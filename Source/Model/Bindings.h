// Bindings.h — Maket's keys and mouse gestures: what they are, their
// defaults, and the file the changed ones are kept in (stage 4a).
//
// Every command that has a key, and every mouse gesture that needs a key
// held, is declared once, in Bindings::all(). The menus, the roll, the
// inspector and the page "Keys and mouse" of the preferences all read that
// one table, so a key can be changed in one place and nothing else has to
// know. A new command is one more entry there.
//
// For a key command the binding is a key with its added keys (⌘, ⌥, ⌃, ⇧).
// For a mouse gesture it is the added keys alone: what the gesture acts on
// (a note, the paper, the ruler) stays fixed, as Joost decided on
// 30 Nov 2026.
//
// Only what differs from the defaults is written to the file
//
//     ~/Library/Application Support/Maket/keys.json
//
// so that a default that changes in a later version of Maket arrives by
// itself wherever it was not changed by hand.
//
// No interface code: a key is kept by its name, not as a key of the toolkit.

#pragma once

#include <JuceHeader.h>
#include <map>
#include <vector>

namespace maket
{

/** The added keys, summed. */
enum KeyModifier { modCommand = 1, modOption = 2, modControl = 4, modShift = 8 };

/** A key with its added keys. For a mouse gesture `key` is empty. */
struct KeyChord
{
    int mods = 0;
    juce::String key;       // "A" to "Z", "0" to "9", a sign such as "=" or "-", or one of the names in `namedKeys`

    bool isEmpty() const                        { return mods == 0 && key.isEmpty(); }
    bool operator== (const KeyChord& o) const   { return mods == o.mods && key == o.key; }
    bool operator!= (const KeyChord& o) const   { return ! (*this == o); }

    /** As kept in the file: "cmd+shift+Z", "space", "alt+cmd" (a mouse gesture), "" (none). */
    juce::String toText() const;
    static KeyChord fromText (const juce::String&);

    /** As shown: the Mac's signs in the Mac's order (⌃⌥⇧⌘), then the key: "⇧⌘Z", "Space", "⌘←". */
    juce::String toDisplay() const;

    /** The keys that have a name: space, return, escape, tab, delete, backspace, left, right, up, down. */
    static const juce::StringArray& namedKeys();
};

enum class BindingKind { key, mouse };

/** Where a binding counts. Two bindings clash only when both can be meant at the same moment. */
enum class BindingPlace
{
    everywhere,     // a key of the whole window
    roll,           // a key that counts while a roll is in front
    surface,        // a key that counts on the build surface
    inspector,      // a key that counts while the keys are in the inspector (⌘I)
    rollPaper,      // a mouse gesture on the paper of a roll (notes and empty paper)
    rollNote,       // a mouse gesture made on a note (stage 4c.1; clashes with rollPaper, not with rollEmpty)
    rollEmpty,      // a mouse gesture made on empty paper (stage 4c.1; clashes with rollPaper, not with rollNote)
    rollLine,       // a mouse gesture made on a duration line, a glide point or a tail (stage 4e.2; clashes with rollPaper only)
    rollDrag,       // an added key held while a note or a tail is being dragged (stage 4b)
    rollRelease,    // an added key held when a selection rectangle is let go (stage 4b)
    voiceClef,      // a drag on the clefs of a voice, left of the paper (stage 4f.1)
    marker,         // a mouse gesture made on a marker (stage 4f.2)
    markerDrag,     // an added key held while a marker is being dragged (stage 4f.2)
    curvePoint,     // a mouse gesture made on a point of a curve in a slot window (stage 4e.4)
    curveSegment,   // a mouse gesture made on a segment of such a curve (clashes with curveBack)
    curveBack,      // a mouse gesture made anywhere in the window of a curve but on a point
    curveDouble,    // an added key held at a double click on a point of a curve
    curveRelease,   // an added key held when a selection rectangle in the window of a curve is let go (stage 4e.5)
    ruler,          // a mouse gesture in a ruler (of a roll, a sound, the build surface)
    wheel,          // an added key for the wheel or two fingers on the trackpad
    surfaceBlocks,  // a mouse gesture on the build surface: an added key held while something is dragged
    surfaceClick    // an added key held at a click on the build surface, or when a selection frame is begun (stage 13b)
};

struct BindingInfo
{
    const char* id;             // its name in the file, never changed: "roll.lock"
    const char* group;          // the heading it stands under on the preferences page
    const char* label;          // what it does, in a few words (label, target and help are UTF-8: read them with String::fromUTF8)
    BindingKind kind;
    BindingPlace place;
    const char* target;         // a mouse gesture: what it is made on, in words; a key: ""
    const char* defaultValue;   // as KeyChord::toText
    const char* row;            // its row in the list of bach's commands (M12, K10 ...), or ""
    const char* help;           // one sentence
};

class Bindings
{
public:
    /** Every binding Maket has, in the order of the preferences page. */
    static const std::vector<BindingInfo>& all();
    static const BindingInfo* find (const juce::String& id);
    static juce::File defaultFile();

    /** Starts with every binding at its default; nothing is read yet. */
    explicit Bindings (const juce::File& fileToUse);
    const juce::File& getFile() const               { return file; }

    /** Reads the file. A missing file is not an error. An entry that cannot be used (an unknown name, a key
        that is not one, a clash) is left at its default and named in the result. */
    juce::Result load();
    juce::Result save() const;

    /** The binding as it stands now. An unknown id gives an empty chord. */
    KeyChord get (const juce::String& id) const;
    /** A mouse gesture's added keys. */
    int mouseMods (const juce::String& id) const    { return get (id).mods; }
    /** True when exactly these added keys are held for that mouse gesture. */
    bool mouseMatches (const juce::String& id, int modsHeld) const      { return mouseMods (id) == modsHeld; }

    /** Changes a binding when the chord can be used for it and clashes with nothing; otherwise nothing changes
        and the result says why. An empty chord takes a key command's key away. */
    juce::Result set (const juce::String& id, const KeyChord&);
    void reset (const juce::String& id);
    void resetAll();
    bool isDefault (const juce::String& id) const;
    int numChanged() const                          { return (int) changed.size(); }

    /** Whether a chord can be used for a binding at all (apart from clashes); the reason when not. */
    static juce::Result usable (const BindingInfo&, const KeyChord&);

    /** The labels of the other bindings that the chord would clash with, if `id` got it. */
    juce::StringArray clashes (const juce::String& id, const KeyChord&) const;
    /** Every clash among the bindings as they stand now, one line each; empty when there is none. */
    juce::StringArray allClashes() const;

    /** Whether two places can be meant at the same moment. */
    static bool overlap (BindingPlace, BindingPlace);

private:
    juce::File file;
    std::map<juce::String, KeyChord> changed;       // id -> chord, only where it differs from the default
};

} // namespace maket
