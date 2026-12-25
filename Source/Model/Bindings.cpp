// Bindings.cpp

#include "Bindings.h"
#include "Edition.h"

#include <string>

namespace maket
{

// --- A key with its added keys -------------------------------------------------------

const juce::StringArray& KeyChord::namedKeys()
{
    static const juce::StringArray names { "space", "return", "escape", "tab", "delete", "backspace", "left", "right", "up", "down" };
    return names;
}

juce::String KeyChord::toText() const
{
    juce::StringArray parts;
    if (mods & modControl)  parts.add ("ctrl");
    if (mods & modOption)   parts.add ("alt");
    if (mods & modShift)    parts.add ("shift");
    if (mods & modCommand)  parts.add ("cmd");
    if (key.isNotEmpty())   parts.add (key);
    return parts.joinIntoString ("+");
}

KeyChord KeyChord::fromText (const juce::String& text)
{
    KeyChord chord;
    auto rest = text.trim();
    // The key itself may be "+": it is then the last sign of the text.
    for (;;)
    {
        const int plus = rest.indexOfChar ('+');
        if (plus <= 0 || plus == rest.length() - 1) break;
        const auto word = rest.substring (0, plus).trim().toLowerCase();
        if (word == "ctrl")         chord.mods |= modControl;
        else if (word == "alt")     chord.mods |= modOption;
        else if (word == "shift")   chord.mods |= modShift;
        else if (word == "cmd")     chord.mods |= modCommand;
        else break;
        rest = rest.substring (plus + 1).trim();
    }
    const auto lower = rest.toLowerCase();
    if (lower == "ctrl")        chord.mods |= modControl;
    else if (lower == "alt")    chord.mods |= modOption;
    else if (lower == "shift")  chord.mods |= modShift;
    else if (lower == "cmd")    chord.mods |= modCommand;
    else if (namedKeys().contains (lower)) chord.key = lower;
    else chord.key = rest.toUpperCase();
    return chord;
}

juce::String KeyChord::toDisplay() const
{
    juce::String s;
    if (mods & modControl)  s << juce::String::fromUTF8 ("\xe2\x8c\x83");
    if (mods & modOption)   s << juce::String::fromUTF8 ("\xe2\x8c\xa5");
    if (mods & modShift)    s << juce::String::fromUTF8 ("\xe2\x87\xa7");
    if (mods & modCommand)  s << juce::String::fromUTF8 ("\xe2\x8c\x98");
    if (key == "space")             s << "Space";
    else if (key == "return")       s << juce::String::fromUTF8 ("\xe2\x86\xa9");
    else if (key == "escape")       s << "Esc";
    else if (key == "tab")          s << juce::String::fromUTF8 ("\xe2\x87\xa5");
    else if (key == "delete")       s << juce::String::fromUTF8 ("\xe2\x8c\xa6");
    else if (key == "backspace")    s << juce::String::fromUTF8 ("\xe2\x8c\xab");
    else if (key == "left")         s << juce::String::fromUTF8 ("\xe2\x86\x90");
    else if (key == "right")        s << juce::String::fromUTF8 ("\xe2\x86\x92");
    else if (key == "up")           s << juce::String::fromUTF8 ("\xe2\x86\x91");
    else if (key == "down")         s << juce::String::fromUTF8 ("\xe2\x86\x93");
    else                            s << key;
    return s;
}

// --- The table ------------------------------------------------------------------------

const std::vector<BindingInfo>& Bindings::all()
{
    using K = BindingKind;
    using P = BindingPlace;
    static const std::vector<BindingInfo> fixed
    {
        // --- File ---
        { "file.openRoll",      "File", "Open a bach roll",                 K::key, P::everywhere, "", "cmd+O",        "",    "Opens a single bach.roll text file or MIDI file, outside any project." },
        { "file.newProject",    "File", "New project",                      K::key, P::everywhere, "", "shift+cmd+N",  "",    "Makes a new project: a folder with a library." },
        { "file.openProject",   "File", "Open project",                     K::key, P::everywhere, "", "shift+cmd+O",  "",    "Opens a project by its folder." },
        { "file.saveAs",        "File", "Save the project as",              K::key, P::everywhere, "", "shift+cmd+S",  "",    "Stage 15b: copies the whole project folder under a new name, in a place of your choice, and goes on in the copy." },
        { "file.saveCopy",      "File", "Save a copy of the project",       K::key, P::everywhere, "", "",             "",    "Stage 15b: copies the whole project folder under a new name and stays in the project in front. No key until you give it one." },
        { "file.newSnippet",    "File", "New snippet",                      K::key, P::everywhere, "", "cmd+N",        "",    "Stage 4e.1: makes an empty note snippet in the project: its name, its type (the engine its voices start on) and its voices." },
        { "file.import",        "File", "Import",                           K::key, P::everywhere, "", "shift+cmd+I",  "K31", "Brings bach.roll text files, bach shelves, MIDI files, OpenMusic instances, SPEAR analyses, MusicXML files and sound files into the project's library. It was on \xe2\x8c\x98I until stage 4a; that key is bach's for the inspector." },
        { "file.export",        "File", "Export as a bach roll",            K::key, P::roll,       "", "shift+cmd+E",  "",    "Writes the roll in front as a bach.roll text file of your choice." },
        { "file.exportMidi",    "File", "Export as a MIDI file",            K::key, P::roll,       "", "alt+shift+cmd+E", "", "Stage 10a: writes the roll in front as a MIDI file, with the messages its instruments send to a port: a track for each voice, exact pitch by bends, the curves as controllers." },
        { "file.exportOpenMusic", "File", "Export as an OpenMusic instance", K::key, P::roll,      "", "", "", "Stage 10b: writes the roll in front as an instance OpenMusic opens (.omi): a chord-seq, or a multi-seq of its voices. No key until you give it one." },
        { "file.exportSpear",   "File", "Export as SPEAR partials",         K::key, P::roll,       "", "", "", "Stage 10c: writes the roll in front as a text of partials SPEAR opens: a partial for each note. No key until you give it one." },
        { "edition.quantize",   "Edition", "Quantize",                    K::key, P::roll,       "", "alt+cmd+U", "", "Stages 11b and 11c: fits the notes of the roll in front into the bars its markers draw, with smallest units as in bach.quantize; the result is a new snippet, a bach.score file or (stage 11d) a MusicXML file." },
        { "edition.preview",    "Edition", "Engraved preview",            K::key, P::roll,       "", "alt+cmd+P", "", "Stage 11d: shows or hides the strip under the roll that draws the quantized roll as engraved music, with the quantize settings as they stand. Read only; it follows the roll." },
        { "edition.musicalTime", "Edition", "Musical time",               K::key, P::roll,       "", "", "", "Stage 11e: puts the roll in front in musical time, or back in linear time. In musical time the paper shows note values inside the beats of the bars, notes begin and end on them, and a bar's tempo takes its notes along. No key until you give it one." },
        { "edition.rebar",      "Edition", "Re-bar",                      K::key, P::roll,       "", "", "", "Stage 11e: the same music under other time signatures, and another tempo if wanted; also lays bars over a roll that has none. No key until you give it one." },
        { "edition.snapToBeats", "Edition", "Snap to the beat grid",      K::key, P::roll,       "", "", "", "Stage 11e: the selected notes (all of them when none is selected) begin and end on the nearest note value inside the beats of the bars. No key until you give it one." },
        { "edition.linearOriginal", "Edition", "Open the linear original", K::key, P::roll,      "", "", "", "Stage 11e: opens the snippet the one in front was quantized from. No key until you give it one." },
        { "file.exportShelf",   "File", "Export the library as a bach shelf", K::key, P::everywhere, "", "", "", "Stage 10d: writes ticked note snippets of the library as a shelf that a bach.shelf object in Max reads. No key until you give it one." },
        { "file.closeTab",      "File", "Close the snippet's tab",          K::key, P::everywhere, "", "cmd+W",        "",    "Closes the tab in front; the snippet stays in the library." },

        // --- Edit ---
        { "edit.undo",          "Edit", "Undo",                             K::key, P::everywhere, "", "cmd+Z",        "K10", "Takes back the last change, in the roll or on the build surface, whichever is in front." },
        { "edit.redo",          "Edit", "Redo",                             K::key, P::everywhere, "", "shift+cmd+Z",  "K11", "Does again what was taken back." },

        // --- View ---
        { "view.tab1",          "View", "Tab: Library and edition",         K::key, P::everywhere, "", "cmd+1",        "",    "Brings the first tab in front." },
        { "view.tab2",          "View", "Tab: Build surface",               K::key, P::everywhere, "", "cmd+2",        "",    "Brings the second tab in front." },
        { "view.tab3",          "View", "Tab: Utilities",                   K::key, P::everywhere, "", "cmd+3",        "",    "Brings the third tab in front. (Stage 14a: there are three tabs; a render is a snippet of the library.)" },
        { "view.list",          "View", "Hide or show the list",            K::key, P::everywhere, "", "alt+cmd+L",    "",    "The list on the left of the tab." },
        { "view.inspector",     "View", "Hide or show the inspector",       K::key, P::everywhere, "", "alt+cmd+I",    "",    "The panel on the right." },
        { "view.search",        "View", "Search in the list of snippets",   K::key, P::everywhere, "", "alt+cmd+F",    "",    "Stage 15f: puts the keys in the search field of the list of snippets, in the Library and beside the build surface; the list is shown when it was hidden." },
        { "help.show",          "View", "Maket Help",                       K::key, P::everywhere, "", "",             "",    "Stage 15f: opens the Help window (also Help > Maket Help). It has no key until one is set here." },
        { "view.zoomIn",        "View", "More time detail",                 K::key, P::everywhere, "", "cmd+=",        "",    "Zooms in along the time axis. With this key at its default, \xe2\x8c\x98+ does the same." },
        { "view.zoomOut",       "View", "Less time detail",                 K::key, P::everywhere, "", "cmd+-",        "",    "Zooms out along the time axis." },
        { "view.stavesLarger",  "View", "Larger staves",                    K::key, P::roll,       "", "alt+cmd+=",    "",    "Zooms in on the staves of a roll." },
        { "view.stavesSmaller", "View", "Smaller staves",                   K::key, P::roll,       "", "alt+cmd+-",    "",    "Zooms out on the staves of a roll." },
        { "view.fit",           "View", "The whole roll in the window",     K::key, P::everywhere, "", "cmd+0",        "",    "Zooms so that everything shows." },
        { "view.drawingTimes",  "View", "Show drawing times",               K::key, P::roll,       "", "alt+cmd+T",    "",    "Writes in the corner of the roll how long its last drawing took." },
        { "view.backToSurface", "View", "Back to the build surface",        K::key, P::roll,       "", "escape",       "",    "After a double click on a block has opened its snippet: back to the build surface." },

        // --- Transport ---
        { "transport.play",         "Transport", "Play or stop",                    K::key, P::everywhere, "", "space",           "",    "Plays what is in front from its playhead, or stops." },
        { "transport.playPs",       "Transport", "Play prescheduled",               K::key, P::everywhere, "", "shift+space",     "K19", "Plays from the playhead without anything on screen following the sound. In bach this key is pause; Maket keeps it for Play ps (Joost, 30 Nov 2026)." },
        { "transport.playOn",       "Transport", "Play on from where it stopped",   K::key, P::roll,       "", "alt+space",       "",    "Plays from where the last play was stopped." },
        { "transport.playSelection","Transport", "Play the selection",              K::key, P::roll,       "", "alt+shift+space", "K20", "Plays only the selected notes, in time, from the first of them. In bach this is \xe2\x87\xa7Space." },
        { "transport.loop",         "Transport", "Go round the loop",               K::key, P::everywhere, "", "",               "K29", "Play goes round the loop region marked in the ruler. No key by default since 7 Dec 2026 (L is the lyrics' slot; the loop is set in the ruler and with its button); one can be given here." },
        { "transport.toStart",      "Transport", "Playhead to the start",           K::key, P::everywhere, "", "return",          "K28", "Puts the playhead at the start." },
        { "transport.audio",        "Transport", "Audio on or off",                 K::key, P::everywhere, "", "shift+cmd+A",     "",    "Opens or closes Maket's audio output." },

        // --- The roll: selecting and marking (stage 4a) ---
        { "roll.selectAll",     "Roll: selecting and marking", "Select everything",                     K::key, P::roll, "", "cmd+A",     "K34", "Selects every note of the roll." },
        { "roll.selectRight",   "Roll: selecting and marking", "Select the element to the right",       K::key, P::roll, "", "cmd+right", "K33", "Selects the chord after the selected one; with nothing selected the roll scrolls to the right." },
        { "roll.selectLeft",    "Roll: selecting and marking", "Select the element to the left",        K::key, P::roll, "", "cmd+left",  "K33", "Selects the chord before the selected one; with nothing selected the roll scrolls to the left." },
        { "roll.selectUp",      "Roll: selecting and marking", "Select the element above",              K::key, P::roll, "", "cmd+up",    "K33", "Selects the note above in the chord, or the nearest chord of the voice above." },
        { "roll.selectDown",    "Roll: selecting and marking", "Select the element below",              K::key, P::roll, "", "cmd+down",  "K33", "Selects the note below in the chord, or the nearest chord of the voice below." },
        { "roll.lock",          "Roll: selecting and marking", "Lock or unlock the selection",          K::key, P::roll, "", "cmd+L",     "K12", "As bach: each selected chord or note changes to the other state." },
        { "roll.mute",          "Roll: selecting and marking", "Mute or unmute the selection",          K::key, P::roll, "", "cmd+U",     "K27", "As bach: each selected chord or note changes to the other state." },
        { "roll.solo",          "Roll: selecting and marking", "Solo or unsolo the selection",          K::key, P::roll, "", "cmd+J",     "K26", "As bach: each selected chord or note changes to the other state." },
        { "roll.sound",         "Roll: selecting and marking", "Let the selection sound at once",       K::key, P::roll, "", "alt+V",     "K21", "bach's off-line play: every selected note sounds now, all together, to hear the pitches. In bach the key is V; Maket keeps the letters without an added key free for the slots (Joost, 1 Dec 2026)." },
        { "roll.delete",        "Roll: selecting and marking", "Delete the selection",                  K::key, P::roll, "", "backspace", "K1",  "Deletes the selected notes; what is locked stays. The other delete key does the same." },
        { "roll.snapPitch",     "Roll: selecting and marking", "Snap pitch to the grid when editing, on or off", K::key, P::roll, "", "",  "",    "bach's \"snappitch\": dragged and added notes land on the roll's pitch grid. It has no key until you give it one; it is in the Edit menu." },
        // Stage 13a.2: the proportion strip of a roll. No keys until you give them: the commands are in the Edit menu.
        { "roll.strip",         "Roll: selecting and marking", "Show or hide the proportion strip",     K::key, P::roll, "", "",          "",    "The strip under the roll's time ruler that cuts a frame (the whole snippet, the notes that were selected, a span) into fractions. No key until you give it one; it is in the Edit menu." },
        { "roll.mark",          "Roll: selecting and marking", "New mark at the playhead",              K::key, P::roll, "", "",          "",    "A named mark on the roll's proportion strip, where the playhead stands. No key until you give it one; it is in the Edit menu." },
        { "roll.renderAgain",   "Roll: selecting and marking", "Render again",          K::key, P::roll,       "", "",        "",    "Stage 14b: in a render, a stretch of time or some voices in it are replaced by a fresh copy from the build surface as it is now. No key until you give it one; it is in the Edit menu and in the menu of the paper." },
        { "roll.stripNotes",    "Roll: selecting and marking", "The selected notes as the strip's frame", K::key, P::roll, "", "",        "",    "The proportion strip measures the selected notes: from where the first of them begins to where the last one ends. No key until you give it one; it is in the Edit menu." },
        { "roll.inspect",       "Roll: selecting and marking", "Keys into the inspector",               K::key, P::roll, "", "cmd+I",     "K31", "Shows the inspector if it is hidden and gives it the keyboard: the arrows then go from element to element." },

        // --- The roll: moving notes with the keys (stage 4c.1) ---
        { "roll.later",             "Roll: notes with the keys", "Later",                                   K::key, P::roll, "", "right",                "K2", "The selected chords start later: by 20 ms at 100 % of zoom across, more when zoomed out, as bach." },
        { "roll.earlier",           "Roll: notes with the keys", "Earlier",                                 K::key, P::roll, "", "left",                 "K3", "The selected chords start earlier; the earliest stops at 0 and the others with it." },
        { "roll.laterFast",         "Roll: notes with the keys", "Later, five times as far",                K::key, P::roll, "", "shift+right",          "K2", "As Later, by five steps at once." },
        { "roll.earlierFast",       "Roll: notes with the keys", "Earlier, five times as far",              K::key, P::roll, "", "shift+left",           "K3", "As Earlier, by five steps at once." },
        { "roll.longer",            "Roll: notes with the keys", "Longer",                                  K::key, P::roll, "", "alt+right",            "K4", "The selected notes get longer; a glide stretches with its note." },
        { "roll.shorter",           "Roll: notes with the keys", "Shorter",                                 K::key, P::roll, "", "alt+left",             "K5", "The selected notes get shorter; a glide shrinks with its note." },
        { "roll.longerFast",        "Roll: notes with the keys", "Longer, five times as far",               K::key, P::roll, "", "alt+shift+right",      "K4", "As Longer, by five steps at once." },
        { "roll.shorterFast",       "Roll: notes with the keys", "Shorter, five times as far",              K::key, P::roll, "", "alt+shift+left",       "K5", "As Shorter, by five steps at once." },
        { "roll.trimLonger",        "Roll: notes with the keys", "Longer, a glide's points keep their times",   K::key, P::roll, "", "ctrl+alt+right",       "K6", "The end of the selected notes moves later; the points of a glide stay where they are in time." },
        { "roll.trimShorter",       "Roll: notes with the keys", "Shorter, a glide's points keep their times",  K::key, P::roll, "", "ctrl+alt+left",        "K7", "The end of the selected notes moves earlier; the points of a glide stay where they are in time, and those the note no longer reaches go." },
        { "roll.trimLongerFast",    "Roll: notes with the keys", "Longer, points kept, five times as far",  K::key, P::roll, "", "ctrl+alt+shift+right", "K6", "As the one above, by five steps at once." },
        { "roll.trimShorterFast",   "Roll: notes with the keys", "Shorter, points kept, five times as far", K::key, P::roll, "", "ctrl+alt+shift+left",  "K7", "As the one above, by five steps at once." },
        { "roll.up",                "Roll: notes with the keys", "Up by a step of the pitch grid",          K::key, P::roll, "", "up",                   "K8", "A semitone, a quarter tone or an eighth tone, as the grid chosen above the roll. The notes stay in their voice." },
        { "roll.down",              "Roll: notes with the keys", "Down by a step of the pitch grid",        K::key, P::roll, "", "down",                 "K9", "A semitone, a quarter tone or an eighth tone, as the grid chosen above the roll. The notes stay in their voice." },
        { "roll.octaveUp",          "Roll: notes with the keys", "Up by an octave",                         K::key, P::roll, "", "shift+up",             "K8", "A note keeps the spelling it has." },
        { "roll.octaveDown",        "Roll: notes with the keys", "Down by an octave",                       K::key, P::roll, "", "shift+down",           "K9", "A note keeps the spelling it has." },
        { "roll.octaveUpVoices",    "Roll: notes with the keys", "Up by an octave, into the voice above where it lands there",   K::key, P::roll, "", "ctrl+shift+up",   "K8", "As bach's source has it: with these keys a note that lands in the room of another voice goes over to that voice." },
        { "roll.octaveDownVoices",  "Roll: notes with the keys", "Down by an octave, into the voice below where it lands there", K::key, P::roll, "", "ctrl+shift+down", "K9", "As bach's source has it: with these keys a note that lands in the room of another voice goes over to that voice." },
        { "roll.pitchC",            "Roll: notes with the keys", "To the nearest C",                        K::key, P::roll, "", "ctrl+C",               "K14", "The selected notes become the C nearest to where they are." },
        { "roll.pitchD",            "Roll: notes with the keys", "To the nearest D",                        K::key, P::roll, "", "ctrl+D",               "K14", "The selected notes become the D nearest to where they are." },
        { "roll.pitchE",            "Roll: notes with the keys", "To the nearest E",                        K::key, P::roll, "", "ctrl+E",               "K14", "The selected notes become the E nearest to where they are." },
        { "roll.pitchF",            "Roll: notes with the keys", "To the nearest F",                        K::key, P::roll, "", "ctrl+F",               "K14", "The selected notes become the F nearest to where they are." },
        { "roll.pitchG",            "Roll: notes with the keys", "To the nearest G",                        K::key, P::roll, "", "ctrl+G",               "K14", "The selected notes become the G nearest to where they are." },
        { "roll.pitchA",            "Roll: notes with the keys", "To the nearest A",                        K::key, P::roll, "", "ctrl+A",               "K14", "The selected notes become the A nearest to where they are." },
        { "roll.pitchB",            "Roll: notes with the keys", "To the nearest B",                        K::key, P::roll, "", "ctrl+B",               "K14", "The selected notes become the B nearest to where they are." },
        { "roll.respell",           "Roll: notes with the keys", "The next spelling of the same pitch",     K::key, P::roll, "", "alt+E",                "P10", "Goes through the ways a pitch can be written: C sharp, D flat, and back. Joost's wish of 30 Nov 2026; bach has only the menu." },
        { "roll.snapToGrid",        "Roll: notes with the keys", "Snap Pitch To Grid",                      K::key, P::roll, "", "",                     "P17", "Moves the selected notes onto the roll's pitch grid. No key until you give it one; it is in the menus." },
        { "roll.retranscribe",      "Roll: notes with the keys", "Retranscribe Pitches",                    K::key, P::roll, "", "",                     "P18", "The selected notes are spelled anew, the automatic way. No key until you give it one; it is in the menus." },

        // --- Entry note by note (stage 4c.2) ---
        { "roll.linearEdit",        "Roll: notes with the keys", "Entry note by note (linear editing): begin or end", K::key, P::roll, "", "shift+N", "M34", "bach begins it with the control key and a click on a staff, which works here too. The cursor comes at the first selected note, or else at the playhead. Inside it the keys are bach's: A to G, the digits, N, + and -, backspace, the arrows, Esc." },

        // --- Stage 4d.1: copy and paste, align, distribute, legato, ripple delete ---
        { "roll.cut",           "Roll: copy, paste, align", "Cut",                                      K::key, P::roll, "", "cmd+X",       "K37", "Copies the selected notes and deletes them; what is locked stays." },
        { "roll.copy",          "Roll: copy, paste, align", "Copy",                                     K::key, P::roll, "", "cmd+C",       "K35", "Copies the selected notes, to paste them in this roll or in another snippet." },
        { "roll.paste",         "Roll: copy, paste, align", "Paste where the mouse is",                 K::key, P::roll, "", "cmd+V",       "K38", "As bach: the first copied chord comes at the mouse's time, in the voice the mouse is over. With the mouse away from the paper: at the playhead, in the voices they came from." },
        { "roll.pasteInPlace",  "Roll: copy, paste, align", "Paste at the original times",              K::key, P::roll, "", "shift+cmd+V", "K39", "As bach: at the times they were copied from, in the voice the mouse is over (away from the paper: in the voices they came from)." },
        { "roll.pasteReplace",  "Roll: copy, paste, align", "Paste in place of the selection",          K::key, P::roll, "", "alt+cmd+V",   "K40", "As bach: the selection is deleted and the copied chords come at its first onset, from its first voice down." },
        { "roll.align",         "Roll: copy, paste, align", "Align in time",                            K::key, P::roll, "", "cmd+Y",       "K15", "Every selected chord starts when the first of them starts." },
        { "roll.distribute",    "Roll: copy, paste, align", "Distribute evenly in time",                K::key, P::roll, "", "cmd+F",       "K16", "The selected chords start at equal distances between the first and the last of them." },
        { "roll.legato",        "Roll: copy, paste, align", "Legato",                                   K::key, P::roll, "", "alt+L",       "P21", "Every selected note lasts until the next chord of its voice begins. bach has it in the menu only; the key is Maket's." },
        { "roll.rippleDelete",  "Roll: copy, paste, align", "Ripple delete",                            K::key, P::roll, "", "",            "P3",  "bach's \"Ripple Delete Selection\": deletes the selection, and what began at or after its last onset moves earlier by the distance between its first and last onset. No key until you give it one; it is in the Edit menu." },
        // --- Stage 4d.2 ---
        { "roll.alignMerge",    "Roll: copy, paste, align", "Align in time and merge into one chord",   K::key, P::roll, "", "alt+cmd+Y",   "",    "Maket's own, beside Align in time: the selected chords start when the first of them starts, and those of one voice become one chord." },
        { "roll.group",         "Roll: copy, paste, align", "Group or ungroup",                         K::key, P::roll, "", "cmd+G",       "K13", "As bach: the selected chords become a group, which is then selected as a whole by a click on one of them; when they are all in one group, that group is dissolved." },

        // --- The inspector (stage 4a) ---
        { "inspector.next",     "Inspector (while it has the keys)", "Next element",                K::key, P::inspector, "", "right",  "K32", "The chord after this one." },
        { "inspector.previous", "Inspector (while it has the keys)", "Previous element",            K::key, P::inspector, "", "left",   "K32", "The chord before this one." },
        { "inspector.above",    "Inspector (while it has the keys)", "Element above",               K::key, P::inspector, "", "up",     "K32", "The note above in the chord, or the voice above." },
        { "inspector.below",    "Inspector (while it has the keys)", "Element below",               K::key, P::inspector, "", "down",   "K32", "The note below in the chord, or the voice below." },
        { "inspector.son",      "Inspector (while it has the keys)", "Into the first son",          K::key, P::inspector, "", "return", "K32", "From a voice to its first chord, from a chord to its lowest note." },
        { "inspector.father",   "Inspector (while it has the keys)", "Out to the father",           K::key, P::inspector, "", "escape", "K32", "From a note to its chord, from a chord to its voice; from a voice the keys go back to the roll." },
        { "inspector.field",    "Inspector (while it has the keys)", "Type in the next field",      K::key, P::inspector, "", "tab",    "",    "Opens the next value of the element for typing; Return takes the typed value over." },

        // --- The build surface ---
        { "surface.duplicate",  "Build surface", "Duplicate the block",     K::key, P::surface, "", "cmd+D",        "", "Puts a copy of the selected block right after it. Of several selected blocks: copies as a group, right after the last of them." },
        { "surface.cut",        "Build surface", "Cut at the playhead",     K::key, P::surface, "", "cmd+T",        "", "Cuts the selected blocks in two where the playhead stands; with no block selected, every block under the playhead. As in Projet." },
        { "surface.swap",       "Build surface", "Swap the two blocks",     K::key, P::surface, "", "",             "", "The two selected blocks change places, each keeping its length. As in Projet." },
        { "surface.group",      "Build surface", "Group into a container",  K::key, P::surface, "", "cmd+G",        "", "Stage 13d: the selected blocks become one container, a block with tracks and a timeline of its own. As in Projet." },
        { "surface.ungroup",    "Build surface", "Ungroup the container",   K::key, P::surface, "", "shift+cmd+G",  "", "The blocks of the selected container go back onto the tracks, where they sounded; the container goes. As in Projet." },
        { "surface.inside",     "Build surface", "Go inside the container", K::key, P::surface, "", "cmd+down",     "", "Shows the inside of the selected container: its own tracks and its own time. A double click on it does the same." },
        { "surface.up",         "Build surface", "Up one level",            K::key, P::surface, "", "cmd+up",       "", "From the inside of a container back to where it stands. The row of names at the top goes to any level above." },
        { "surface.keep",       "Build surface", "Keep in the library",     K::key, P::surface, "", "",             "", "Stage 13e: the selected container becomes a snippet of the library. Every block of it is linked: a change inside one is a change in all." },
        { "surface.unique",     "Build surface", "Make unique",             K::key, P::surface, "", "",             "", "The selected block of a container from the library becomes a container of its own, a variant: changes inside it stay there." },
        { "surface.render",     "Build surface", "Render",                  K::key, P::surface, "", "",             "", "Stage 14a: writes the surface, the selected blocks, the loop's stretch of time or the container that is shown out as one snippet of notes, in the folder Renders of the library. Sounds become placeholder notes." },
        { "surface.selectAll",  "Build surface", "Select every block",      K::key, P::surface, "", "cmd+A",        "", "Selects all blocks of the build surface." },
        { "surface.addTrack",   "Build surface", "Add a track",             K::key, P::surface, "", "shift+cmd+T",  "", "Adds a track at the bottom." },
        { "surface.remove",     "Build surface", "Remove the block",        K::key, P::surface, "", "backspace",    "", "Takes the selected blocks off the build surface; their snippets stay in the library. The other delete key does the same." },
        { "surface.deselect",   "Build surface", "Select nothing",          K::key, P::surface, "", "escape",       "", "No block is selected any more." },
        { "surface.strip",      "Build surface", "Show or hide the proportion strip", K::key, P::surface, "", "",         "", "The strip under the time ruler that cuts a frame (the whole surface, a span, a block) into fractions." },
        { "surface.mark",       "Build surface", "New mark at the playhead",          K::key, P::surface, "", "",         "", "A named mark on the proportion strip, where the playhead stands." },

        // --- Slots (stage 4e.3): bach's slot windows. Every slot can have a key of its own (Joost, S1: "a freely chosen
        //     hotkey to a slot number"); the defaults are those agreed for the project's slot table on 3 Dec 2026. ---
        { "slot.next",      "Slots", "The next slot",                           K::key, P::roll, "", "shift+tab",       "S3",  "With a slot window open: the window of the next slot the voice has. What was typed is taken over first." },
        { "slot.previous",  "Slots", "The previous slot",                       K::key, P::roll, "", "alt+shift+tab",   "S3",  "With a slot window open: the window of the slot before." },
        { "slot.copyAll",       "Slots", "Copy all slots of the note",              K::key, P::roll, "", "shift+cmd+C", "S7, K36", "With a slot window open: copies everything the note of that window holds in its slots, to give it to other notes with Paste. Without a slot window: as Copy." },
        { "slot.pasteKeeping",  "Slots", "Paste points, keeping those between",     K::key, P::roll, "", "ctrl+cmd+V",  "S8", "As Paste; when copied points of a curve go into a curve, the points that stand between the first and the last of them are kept." },

        // --- Dynamics and lyrics, typed under the staff (stage 4e.6) ---
        { "chord.editDynamics", "Dynamics and lyrics", "Type the dynamics of a chord",      K::key, P::roll, "", "shift+cmd+D", "K43", "A field opens under the staff, at the leftmost selected chord or at the selected dynamics. Type marks and hairpins: p< f> o. Enter takes them over, Tab goes on to the next chord, Shift-Tab to the one before, Esc leaves without taking over." },
        { "chord.editLyrics",   "Dynamics and lyrics", "Type the lyrics of a chord",        K::key, P::roll, "", "shift+cmd+L", "K42", "A field opens under the staff, at the leftmost selected chord or at the selected lyrics. A syllable that ends with - gets a dashed line to the next piece of lyrics. Enter, Tab, Shift-Tab and Esc as for dynamics." },
        { "dynamics.toVelocities", "Dynamics and lyrics", "Dynamics to velocities",       K::key, P::roll, "", "", "K43", "bach's dynamics2velocities: the selected chords (nothing selected: the whole roll) get the velocity of the dynamics in force at their onset. A mark holds until the next one; between a mark with a hairpin and the next mark the velocities lie in between. The velocity of each mark: Utilities > Slots." },
        { "dynamics.toLevelCurve", "Dynamics and lyrics", "Dynamics to the level curve",  K::key, P::roll, "", "", "K43", "Every note of the selected chords (nothing selected: the whole roll) gets a curve in slot 2 that follows the dynamics in time, hairpins inside a long note too. The curve the note had there is replaced. Velocities stay as they are." },
        { "slot.open.1", "Slots", "Open slot 1 (sound)",                K::key, P::roll, "", "T",                  "S2",  "Opens the window of slot 1 for the selected note, beside it. A text or a message can be typed at once; Enter takes it over." },
        { "slot.open.2", "Slots", "Open slot 2 (level)",                K::key, P::roll, "", "M",                  "S2",  "Opens the window of slot 2 for the selected note, beside it. A text or a message can be typed at once; Enter takes it over." },
        { "slot.open.3", "Slots", "Open slot 3 (depth)",                K::key, P::roll, "", "V",                  "S2",  "Opens the window of slot 3 for the selected note, beside it. A text or a message can be typed at once; Enter takes it over." },
        { "slot.open.4", "Slots", "Open slot 4 (message)",              K::key, P::roll, "", "O",                  "S2",  "Opens the window of slot 4 for the selected note, beside it. A text or a message can be typed at once; Enter takes it over." },
        { "slot.open.5", "Slots", "Open slot 5 (lane 5)",               K::key, P::roll, "", "P",                  "S2",  "Opens the window of slot 5 for the selected note, beside it. A text or a message can be typed at once; Enter takes it over." },
        { "slot.open.6", "Slots", "Open slot 6 (lane 6)",               K::key, P::roll, "", "I",                  "S2",  "Opens the window of slot 6 for the selected note, beside it. A text or a message can be typed at once; Enter takes it over." },
        { "slot.open.7", "Slots", "Open slot 7 (lane 7)",               K::key, P::roll, "", "W",                  "S2",  "Opens the window of slot 7 for the selected note, beside it. A text or a message can be typed at once; Enter takes it over." },
        { "slot.open.8", "Slots", "Open slot 8 (lane 8)",               K::key, P::roll, "", "X",                  "S2",  "Opens the window of slot 8 for the selected note, beside it. A text or a message can be typed at once; Enter takes it over." },
        { "slot.open.9", "Slots", "Open slot 9 (lane 9)",               K::key, P::roll, "", "C",                  "S2",  "Opens the window of slot 9 for the selected note, beside it. A text or a message can be typed at once; Enter takes it over." },
        { "slot.open.10", "Slots", "Open slot 10 (lane 10)",             K::key, P::roll, "", "B",                  "S2",  "Opens the window of slot 10 for the selected note, beside it. A text or a message can be typed at once; Enter takes it over." },
        { "slot.open.11", "Slots", "Open slot 11 (lane 11)",             K::key, P::roll, "", "N",                  "S2",  "Opens the window of slot 11 for the selected note, beside it. A text or a message can be typed at once; Enter takes it over." },
        { "slot.open.12", "Slots", "Open slot 12 (lane 12)",             K::key, P::roll, "", "Y",                  "S2",  "Opens the window of slot 12 for the selected note, beside it. A text or a message can be typed at once; Enter takes it over." },
        { "slot.open.13", "Slots", "Open slot 13 (lane 13)",             K::key, P::roll, "", "U",                  "S2",  "Opens the window of slot 13 for the selected note, beside it. A text or a message can be typed at once; Enter takes it over." },
        { "slot.open.14", "Slots", "Open slot 14 (lane 14)",             K::key, P::roll, "", "J",                  "S2",  "Opens the window of slot 14 for the selected note, beside it. A text or a message can be typed at once; Enter takes it over." },
        { "slot.open.15", "Slots", "Open slot 15 (lane 15)",             K::key, P::roll, "", "K",                  "S2",  "Opens the window of slot 15 for the selected note, beside it. A text or a message can be typed at once; Enter takes it over." },
        { "slot.open.16", "Slots", "Open slot 16 (lane 16)",             K::key, P::roll, "", "",                   "S2",  "Opens the window of slot 16 for the selected note, beside it. A text or a message can be typed at once; Enter takes it over." },
        { "slot.open.17", "Slots", "Open slot 17 (lane 17)",             K::key, P::roll, "", "",                   "S2",  "Opens the window of slot 17 for the selected note, beside it. A text or a message can be typed at once; Enter takes it over." },
        { "slot.open.18", "Slots", "Open slot 18 (lane 18)",             K::key, P::roll, "", "",                   "S2",  "Opens the window of slot 18 for the selected note, beside it. A text or a message can be typed at once; Enter takes it over." },
        { "slot.open.19", "Slots", "Open slot 19 (lane 19)",             K::key, P::roll, "", "",                   "S2",  "Opens the window of slot 19 for the selected note, beside it. A text or a message can be typed at once; Enter takes it over." },
        { "slot.open.20", "Slots", "Open slot 20 (dynamics)",            K::key, P::roll, "", "D",                  "S2",  "Opens the window of slot 20 for the selected note, beside it. A text or a message can be typed at once; Enter takes it over." },
        { "slot.open.21", "Slots", "Open slot 21 (lyrics)",              K::key, P::roll, "", "L",                  "S2",  "Opens the window of slot 21 for the selected note, beside it. A text or a message can be typed at once; Enter takes it over." },
        { "slot.open.22", "Slots", "Open slot 22 (articulations)",       K::key, P::roll, "", "R",                  "S2",  "Opens the window of slot 22 for the selected note, beside it. A text or a message can be typed at once; Enter takes it over." },
        { "slot.open.23", "Slots", "Open slot 23 (notehead)",            K::key, P::roll, "", "H",                  "S2",  "Opens the window of slot 23 for the selected note, beside it. A text or a message can be typed at once; Enter takes it over." },
        { "slot.open.24", "Slots", "Open slot 24 (annotation)",          K::key, P::roll, "", "A",                  "S2",  "Opens the window of slot 24 for the selected note, beside it. A text or a message can be typed at once; Enter takes it over." },
        { "slot.open.25", "Slots", "Open slot 25 (lane 25)",             K::key, P::roll, "", "",                   "S2",  "Opens the window of slot 25 for the selected note, beside it. A text or a message can be typed at once; Enter takes it over." },
        { "slot.open.26", "Slots", "Open slot 26 (lane 26)",             K::key, P::roll, "", "",                   "S2",  "Opens the window of slot 26 for the selected note, beside it. A text or a message can be typed at once; Enter takes it over." },
        { "slot.open.27", "Slots", "Open slot 27 (lane 27)",             K::key, P::roll, "", "",                   "S2",  "Opens the window of slot 27 for the selected note, beside it. A text or a message can be typed at once; Enter takes it over." },
        { "slot.open.28", "Slots", "Open slot 28 (lane 28)",             K::key, P::roll, "", "",                   "S2",  "Opens the window of slot 28 for the selected note, beside it. A text or a message can be typed at once; Enter takes it over." },
        { "slot.open.29", "Slots", "Open slot 29 (lane 29)",             K::key, P::roll, "", "",                   "S2",  "Opens the window of slot 29 for the selected note, beside it. A text or a message can be typed at once; Enter takes it over." },
        { "slot.open.30", "Slots", "Open slot 30 (lane 30)",             K::key, P::roll, "", "",                   "S2",  "Opens the window of slot 30 for the selected note, beside it. A text or a message can be typed at once; Enter takes it over." },

        // --- Mouse: the roll (stage 4a) ---
        { "mouse.roll.add",         "Mouse: the roll", "Add to the selection, or take out of it",   K::mouse, P::rollPaper, "click on a note, or drag a rectangle",  "shift",              "M12", "A click changes that note's state; a rectangle adds what lies in it." },
        { "mouse.roll.zoomIn",      "Mouse: the roll", "Zoom into the dragged region",              K::mouse, P::rollPaper, "drag anywhere on the paper",            "alt+cmd",            "M15", "The dragged stretch of time fills the width of the roll." },
        { "mouse.roll.zoomOut",     "Mouse: the roll", "Zoom out by the dragged region",            K::mouse, P::rollPaper, "drag anywhere on the paper",            "alt+shift+cmd",      "M15", "What fills the width now shrinks into the dragged stretch." },
        { "mouse.roll.hand",        "Mouse: the roll", "Scroll with a dragging hand",               K::mouse, P::rollPaper, "drag anywhere on the paper",            "ctrl+alt",           "M18", "The paper follows the mouse." },
        { "mouse.roll.handFine",    "Mouse: the roll", "Scroll with a dragging hand, more finely",  K::mouse, P::rollPaper, "drag anywhere on the paper",            "ctrl+alt+shift+cmd", "M18", "The paper follows the mouse at a quarter of its speed." },

        // --- Mouse: notes (stage 4b) ---
        { "mouse.roll.delete",      "Mouse: the roll", "Delete a note",                             K::mouse, P::rollNote,  "click on a notehead",                   "cmd",                "M1",  "The clicked note goes; a chord left without notes goes with it. What is locked stays." },
        { "mouse.roll.linearEdit",  "Mouse: the roll", "Entry note by note: put the cursor here",  K::mouse, P::rollEmpty, "click on a staff, not on a note",       "ctrl",               "M34", "Begins bach's linear editing with its cursor at the clicked time, on the clicked line or space; inside it, moves the cursor there." },
        { "mouse.roll.sound",       "Mouse: the roll", "Let the selection sound at once",           K::mouse, P::rollEmpty, "click on empty paper",                  "cmd",                "M2",  "The selected notes sound now, all together, and stay selected. In bach this click adds a chord; in Maket a double click on empty paper does that (Joost, 1 Dec 2026)." },
        { "mouse.roll.copy",        "Mouse: the roll", "Copy the dragged notes",                    K::mouse, P::rollNote , "drag a notehead",                       "alt",                "M3",  "The selected notes are copied into new chords, and the copies are what you drag." },
        { "mouse.roll.copyInto",    "Mouse: the roll", "Copy into the same chord",                  K::mouse, P::rollNote , "drag a notehead up or down",            "alt+shift",          "M3",  "The copies stay in the chords of their originals and are dragged in pitch only." },
        { "mouse.roll.velocity",    "Mouse: the roll", "Change the velocity",                       K::mouse, P::rollNote , "drag a notehead up or down",            "ctrl",               "M6",  "Up is louder: one step of velocity per pixel at 100 % of vertical zoom." },
        // --- Mouse: glide points (stage 4e.2) ---
        { "mouse.roll.addPoint",    "Mouse: the roll", "Add a glide point",                         K::mouse, P::rollLine,  "click on a duration line",              "alt",                "M24", "A point on the line where you click; the glide keeps its shape until the point is dragged, which can be done in the same press." },
        { "mouse.roll.deletePoint", "Mouse: the roll", "Delete a glide point",                      K::mouse, P::rollLine,  "click on a glide point",                "cmd",                "M25", "The clicked point goes; the line runs straight on between its neighbours." },
        { "mouse.roll.slope",       "Mouse: the roll", "Bend a segment of a glide",                 K::mouse, P::rollLine,  "drag a duration line up or down",       "ctrl",               "M28", "Changes the slope of the segment under the mouse: up bends it upward. Esc with its end point selected makes it straight again." },
        { "mouse.drag.constrain",   "Mouse: the roll", "Only the pitch, or only the time",          K::mouse, P::rollDrag,  "held while a note, a tail or the dilation rectangle is dragged", "shift",      "M4, M5", "The drag keeps to the direction it began in." },
        { "mouse.drag.fine",        "Mouse: the roll", "Fine steps, and notes stay in their voice", K::mouse, P::rollDrag,  "held while a note, a tail or the dilation rectangle is dragged", "shift+cmd",  "M4, M5", "The mouse counts for a twenty-fifth (bach's 0.04), along the direction the drag began in; a note dragged up or down does not change voice." },
        { "mouse.drag.trim",        "Mouse: the roll", "Trim: a glide's points keep their times",   K::mouse, P::rollDrag,  "held while a note or a tail is dragged left or right",          "ctrl+shift", "M4, M5", "On a note: its start moves and its end stays. On a tail: its end moves. Either way the points of a glide stay where they are in time." },
        { "mouse.roll.dilation",    "Mouse: the roll", "Dilation rectangle",                        K::mouse, P::rollRelease, "held when a selection rectangle is let go",        "cmd",        "M13", "The rectangle stays, with handles: its corners and edges stretch the selection in time and in pitch, a drag inside it moves the selection." },
        { "mouse.voice.spaceBefore", "Mouse: the roll", "Space before a voice",                     K::mouse, P::voiceClef, "drag up or down on a voice's clef",            "shift",     "M9",  "The voice goes up or down, and every voice under it goes along: the space above it changes." },
        { "mouse.voice.spaceAfter", "Mouse: the roll", "Space after a voice",                       K::mouse, P::voiceClef, "drag up or down on a voice's clef",            "alt+shift", "M10", "The voices under it go up or down, the voice itself stays: the space under it changes." },
        { "mouse.marker.add",       "Mouse: markers", "Add a marker",                              K::mouse, P::rollEmpty, "click on empty paper",                          "alt+shift", "M29", "A marker at the clicked time, under a name of its own. Also \"Add Marker\" in the menu of the right button." },
        { "mouse.marker.delete",    "Mouse: markers", "Delete a marker",                           K::mouse, P::marker, "click on a marker's line or name",                  "cmd",       "M30", "The marker goes; the notes stay." },
        { "mouse.marker.duplicate", "Mouse: markers", "Duplicate a marker",                        K::mouse, P::marker, "drag a marker",                                    "alt",       "M32", "The marker stays and a copy goes with the mouse, under a new name (\"reprise\" gives \"reprise 2\")." },
        { "mouse.marker.snap",      "Mouse: markers", "Onto the nearest onset or tail",            K::mouse, P::markerDrag, "held while a marker is dragged",               "shift",     "M31", "The marker lands on a chord's onset, a note's tail or a glide point when one is near." },
        { "mouse.marker.fine",      "Mouse: markers", "Fine steps",                                K::mouse, P::markerDrag, "held while a marker is dragged",               "shift+cmd", "M31", "The marker goes a twenty-fifth of what the mouse goes." },
        { "mouse.marker.after",     "Mouse: markers", "Everything after it moves along",           K::mouse, P::markerDrag, "held while a marker is dragged",               "ctrl",      "M31", "Every chord and marker from the marker's place on goes along with it; locked chords stay." },
        { "mouse.marker.stretch",   "Mouse: markers", "Stretch the region before it",              K::mouse, P::markerDrag, "held while a marker is dragged",               "ctrl+cmd",  "M31", "What lies between the marker before it and this one is stretched or squeezed; what comes after goes along." },

        // --- Mouse: a curve in a slot window (stage 4e.4) ---
        { "mouse.curve.select",     "Mouse: a curve in a slot window", "Select points with a rectangle",        K::mouse, P::curveBack,    "drag in the window, not from a point",   "shift",      "S12", "The points in the rectangle join the selection; those that were selected leave it." },
        { "mouse.curve.dilation",   "Mouse: a curve in a slot window", "Dilation rectangle for the points",     K::mouse, P::curveRelease, "held when a selection rectangle is let go", "cmd",       "new", "As in the roll: the rectangle stays, with handles. Its corners and edges stretch the selected points across and in height, away from the edge that stays; a drag inside it moves them. Draw the rectangle down to the bottom of the window to scale the heights from the lowest value on." },
        { "mouse.curve.delete",     "Mouse: a curve in a slot window", "Delete a point",                        K::mouse, P::curvePoint,   "click on a point",                       "cmd",        "S14", "The clicked point goes; when it was selected, all selected points go." },
        { "mouse.curve.axis",       "Mouse: a curve in a slot window", "Only across, or only up and down",      K::mouse, P::curvePoint,   "held while a point is dragged",          "shift",      "S15", "The drag keeps to the direction it began in." },
        { "mouse.curve.snap",       "Mouse: a curve in a slot window", "Snap the height to round values",       K::mouse, P::curvePoint,   "held while a point is dragged up or down", "alt+shift", "S15", "The point's height goes to the nearest of the slot's own values (bach's ysnap); when the slot table names none, to round values of what the voice shows: whole decibels, whole controller values, twentieths. The point does not move across." },
        { "mouse.curve.following",  "Mouse: a curve in a slot window", "The points after it move along",        K::mouse, P::curvePoint,   "held while a point is dragged",          "ctrl+shift", "S15", "Every point after the dragged one moves across by the same amount; their heights stay." },
        { "mouse.curve.passing",    "Mouse: a curve in a slot window", "Delete the points it passes",           K::mouse, P::curvePoint,   "held while a point is dragged",          "alt",        "S15", "Without this key a dragged point stops at its neighbours; with it, it goes on and the neighbours it passes are deleted." },
        { "mouse.curve.slope",      "Mouse: a curve in a slot window", "Bend a segment",                        K::mouse, P::curveSegment, "drag a segment up or down",              "ctrl",       "S17", "Changes the slope of the segment under the mouse: up bends it upward." },
        { "mouse.curve.before",     "Mouse: a curve in a slot window", "To the height of the point before",     K::mouse, P::curveDouble,  "double click on a point",                "shift",      "S18", "Without a key the double click puts the point midway between its neighbours." },
        { "mouse.curve.after",      "Mouse: a curve in a slot window", "To the height of the point after",      K::mouse, P::curveDouble,  "double click on a point",                "alt",        "S18", "Without a key the double click puts the point midway between its neighbours." },

        // --- Mouse: rulers and the wheel ---
        { "mouse.ruler.loop",       "Mouse: rulers and the wheel", "Mark the loop region",          K::mouse, P::ruler, "drag in a ruler (a click takes the loop away)",     "alt", "M19", "In the ruler of a roll, of a sound and of the build surface. In bach: \xe2\x8c\x83-drag on the background." },
        { "mouse.wheel.zoom",       "Mouse: rulers and the wheel", "Zoom in time",                  K::mouse, P::wheel, "wheel, or two fingers on the trackpad",             "cmd", "M14", "In a roll, a sound and on the build surface." },
        { "mouse.wheel.staves",     "Mouse: rulers and the wheel", "Zoom the staves",               K::mouse, P::wheel, "wheel, or two fingers on the trackpad",             "alt", "",    "In a roll." },

        // --- Mouse: the build surface ---
        { "mouse.surface.snap",     "Mouse: the build surface", "Snapping the other way round",     K::mouse, P::surfaceBlocks, "while dragging a block, an edge or the playhead", "cmd",   "", "With snapping on, the drag is free while the key is held; with snapping off, it snaps." },
        { "mouse.surface.fine",     "Mouse: the build surface", "Fine change of a block's level",   K::mouse, P::surfaceBlocks, "while dragging a block's level",                  "shift", "", "A tenth of the usual change per pixel." },
        { "mouse.surface.add",      "Mouse: the build surface", "Add to the selection, or take out of it", K::mouse, P::surfaceClick, "click on a block, or drag a frame over the tracks", "shift", "", "A click adds that block to the selected ones or takes it out; a frame drawn over the tracks adds what it touches to them." },
    };

    // Step 9: the Edition panel, "again", and one key for every Edition command (none at first; set in the
    // preferences). They stand before the mouse gestures.
    static const std::vector<BindingInfo> table = []
    {
        static std::vector<std::string> words;      // what the entries point at: filled once, never changed after
        const auto& commands = edition::commands();
        words.reserve (commands.size() * 2);
        std::vector<BindingInfo> edition
        {
            { "edition.panel", "Edition", "Hide or show the Edition panel", K::key, P::roll, "", "cmd+E", "",
              "The panel beside the roll that lists the Edition commands, with the settings of the chosen one and Apply." },
            { "edition.again", "Edition", "Apply the last Edition command again", K::key, P::roll, "", "cmd+R", "",
              "The Edition command used last, with the settings it has now, on what is selected now." },
            { "edition.againNewSeed", "Edition", "Apply the last Edition command again with a new seed", K::key, P::roll, "", "shift+cmd+R", "",
              "For a command that uses chance: it takes a new seed and is applied at once, another throw of the dice each time." },
            { "edition.scriptWindow", "Edition", "Show the script window", K::key, P::everywhere, "", "alt+cmd+E", "",
              "The window in which the scripts of \"Run a Script\" are written, tried and saved, with its console." }
        };
        for (const auto& c : commands)
        {
            words.push_back (std::string ("edition.") + c.id);
            const char* id = words.back().c_str();
            words.push_back (std::string (c.help) + " Applied at once to the selected notes, with the settings the Edition panel shows for it.");
            const char* help = words.back().c_str();
            edition.push_back ({ id, "Edition", c.label, K::key, P::roll, "", "", "", help });
        }

        std::vector<BindingInfo> whole;
        bool placed = false;
        for (const auto& b : fixed)
        {
            if (! placed && b.kind == K::mouse) { whole.insert (whole.end(), edition.begin(), edition.end()); placed = true; }
            whole.push_back (b);
        }
        if (! placed) whole.insert (whole.end(), edition.begin(), edition.end());
        return whole;
    }();
    return table;
}

const BindingInfo* Bindings::find (const juce::String& id)
{
    for (const auto& b : all())
        if (id == b.id) return &b;
    return nullptr;
}

juce::File Bindings::defaultFile()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
#if JUCE_MAC
               .getChildFile ("Application Support")
#endif
               .getChildFile ("Maket").getChildFile ("keys.json");
}

Bindings::Bindings (const juce::File& fileToUse) : file (fileToUse) {}

// --- Reading and changing -------------------------------------------------------------

KeyChord Bindings::get (const juce::String& id) const
{
    const auto found = changed.find (id);
    if (found != changed.end()) return found->second;
    const auto* info = find (id);
    return info != nullptr ? KeyChord::fromText (info->defaultValue) : KeyChord();
}

bool Bindings::isDefault (const juce::String& id) const     { return changed.find (id) == changed.end(); }
void Bindings::reset (const juce::String& id)               { changed.erase (id); }
void Bindings::resetAll()                                   { changed.clear(); }

bool Bindings::overlap (BindingPlace a, BindingPlace b)
{
    if (a == b) return true;
    const auto isKeyOfATab = [] (BindingPlace p) { return p == BindingPlace::roll || p == BindingPlace::surface; };
    // A gesture made anywhere on the paper can be meant on a note and on empty paper; those two never at once.
    const auto isPartOfThePaper = [] (BindingPlace p) { return p == BindingPlace::rollNote || p == BindingPlace::rollEmpty || p == BindingPlace::rollLine; };
    if ((a == BindingPlace::rollPaper && isPartOfThePaper (b)) || (b == BindingPlace::rollPaper && isPartOfThePaper (a))) return true;
    // In the window of a curve a segment is part of what is not a point.
    if ((a == BindingPlace::curveBack && b == BindingPlace::curveSegment) || (b == BindingPlace::curveBack && a == BindingPlace::curveSegment)) return true;
    return (a == BindingPlace::everywhere && isKeyOfATab (b)) || (b == BindingPlace::everywhere && isKeyOfATab (a));
}

juce::Result Bindings::usable (const BindingInfo& info, const KeyChord& chord)
{
    if (info.kind == BindingKind::mouse)
    {
        if (chord.key.isNotEmpty()) return juce::Result::fail (juce::String::fromUTF8 ("A mouse gesture takes added keys only (\xe2\x8c\x98, \xe2\x8c\xa5, \xe2\x8c\x83, \xe2\x87\xa7), no other key."));
        if (chord.mods == 0)        return juce::Result::fail ("A mouse gesture needs at least one added key: the gesture without any is taken already.");
        return juce::Result::ok();
    }

    if (chord.isEmpty()) return juce::Result::ok();                 // no key at all: the command stays in the menu
    if (chord.key.isEmpty()) return juce::Result::fail ("Added keys alone are not a key: press a letter, a digit, a sign or a named key with them.");
    if (! KeyChord::namedKeys().contains (chord.key) && chord.key.length() != 1)
        return juce::Result::fail ("`" + chord.key + "` is not a key Maket knows.");

    // What macOS keeps for itself.
    if (chord.mods == modCommand && (chord.key == "Q" || chord.key == "H" || chord.key == "M"))
        return juce::Result::fail (chord.toDisplay() + " belongs to macOS (quit, hide, minimise).");
    if (chord.mods == (modCommand | modOption) && chord.key == "H")
        return juce::Result::fail (chord.toDisplay() + " belongs to macOS (hide the others).");
    if (chord.key == "tab" && (chord.mods & modCommand) != 0)
        return juce::Result::fail (chord.toDisplay() + " belongs to macOS (the next application).");
    return juce::Result::ok();
}

juce::StringArray Bindings::clashes (const juce::String& id, const KeyChord& chord) const
{
    juce::StringArray found;
    const auto* info = find (id);
    if (info == nullptr || chord.isEmpty()) return found;
    for (const auto& other : all())
    {
        if (id == other.id || other.kind != info->kind || ! overlap (info->place, other.place)) continue;
        if (get (other.id) == chord) found.add (juce::String::fromUTF8 (other.label));
    }
    return found;
}

juce::StringArray Bindings::allClashes() const
{
    juce::StringArray lines;
    const auto& table = all();
    for (size_t i = 0; i < table.size(); ++i)
        for (size_t k = i + 1; k < table.size(); ++k)
        {
            const auto& a = table[i];
            const auto& b = table[k];
            if (a.kind != b.kind || ! overlap (a.place, b.place)) continue;
            const auto chord = get (a.id);
            if (! chord.isEmpty() && chord == get (b.id))
                lines.add (chord.toDisplay() + ": " + juce::String::fromUTF8 (a.label) + " / " + juce::String::fromUTF8 (b.label));
        }
    return lines;
}

juce::Result Bindings::set (const juce::String& id, const KeyChord& chord)
{
    const auto* info = find (id);
    if (info == nullptr) return juce::Result::fail ("There is no command `" + id + "`.");
    const auto can = usable (*info, chord);
    if (can.failed()) return can;
    const auto taken = clashes (id, chord);
    if (! taken.isEmpty())
        return juce::Result::fail (chord.toDisplay() + " is taken by: " + taken.joinIntoString ("; ") + ".");

    if (chord == KeyChord::fromText (info->defaultValue))   changed.erase (id);
    else                                                    changed[id] = chord;
    return juce::Result::ok();
}

// --- The file -------------------------------------------------------------------------

juce::Result Bindings::load()
{
    changed.clear();
    if (! file.existsAsFile()) return juce::Result::ok();

    const auto parsed = juce::JSON::parse (file.loadFileAsString());
    const auto* root = parsed.getDynamicObject();
    if (root == nullptr || ! root->hasProperty ("maket-keys"))
        return juce::Result::fail (file.getFileName() + " is not a file of Maket's keys; the defaults are used.");

    // First every entry that can be used at all, then the clashes of the whole: in this way the order of the
    // entries in the file does not matter (two commands may have changed keys with each other).
    juce::StringArray problems;
    if (const auto* entries = root->getProperty ("changed").getDynamicObject())
        for (const auto& entry : entries->getProperties())
        {
            auto id = entry.name.toString();
            if (id == "mouse.roll.addDelete") id = "mouse.roll.delete";     // its name until stage 4c.1, when adding by a click was given up
            const auto* info = find (id);
            if (info == nullptr) { problems.add (id + ": there is no such command."); continue; }
            const auto chord = KeyChord::fromText (entry.value.toString());
            const auto can = usable (*info, chord);
            if (can.failed()) { problems.add (id + ": " + can.getErrorMessage()); continue; }
            if (chord != KeyChord::fromText (info->defaultValue)) changed[id] = chord;
        }

    const auto& table = all();
    for (bool again = true; again;)
    {
        again = false;
        for (size_t i = 0; i < table.size() && ! again; ++i)
            for (size_t k = i + 1; k < table.size() && ! again; ++k)
            {
                const auto& first = table[i];
                const auto& second = table[k];
                if (first.kind != second.kind || ! overlap (first.place, second.place)) continue;
                const auto chord = get (first.id);
                if (chord.isEmpty() || chord != get (second.id)) continue;
                // Of the two, the one that was changed gives way; when both were, the later of the table.
                const auto* loser = ! isDefault (second.id) ? &second : &first;
                problems.add (juce::String (loser->id) + ": " + chord.toDisplay() + " is taken.");
                changed.erase (loser->id);
                again = true;
            }
    }
    return problems.isEmpty() ? juce::Result::ok()
                              : juce::Result::fail ("Left at their defaults: " + problems.joinIntoString (" "));
}

juce::Result Bindings::save() const
{
    auto* entries = new juce::DynamicObject();
    for (const auto& b : all())         // in the table's order, so that the file reads as the page does
    {
        const auto found = changed.find (b.id);
        if (found != changed.end()) entries->setProperty (b.id, found->second.toText());
    }
    auto* root = new juce::DynamicObject();
    root->setProperty ("maket-keys", 1);
    root->setProperty ("changed", juce::var (entries));

    if (! file.getParentDirectory().createDirectory())
        return juce::Result::fail ("The folder " + file.getParentDirectory().getFullPathName() + " could not be made.");
    if (! file.replaceWithText (juce::JSON::toString (juce::var (root)) + "\n"))
        return juce::Result::fail ("The file " + file.getFullPathName() + " could not be written.");
    return juce::Result::ok();
}

} // namespace maket
