// Settings.cpp

#include "Settings.h"
#include "HelperServer.h"

namespace maket
{

namespace
{
    const char* const formatKey = "maket-settings";     // the file's own mark, with its format number
    const int formatNumber = 1;

    juce::File homeFolder()
    {
        return juce::File::getSpecialLocation (juce::File::userHomeDirectory);
    }
}

// --- The one declaration of every setting --------------------------------------

const std::vector<SettingInfo>& Settings::all()
{
    static const std::vector<SettingInfo> table =
    {
        { "projectsFolder", "Folders", "Projects", SettingKind::folder, "~/Documents/Maket", false,
          "Where new projects are made and where the dialog for opening a project starts." },

        { "importsFolder", "Folders", "Imports", SettingKind::folder, "~/Documents/Maket/Imports", false,
          "Where the file dialog starts when something is imported: a bach roll, an OpenMusic instance, "
          "a SPEAR file, a MIDI file, a sound." },

        { "exportsFolder", "Folders", "Exports", SettingKind::folder, "~/Documents/Maket/Exports", false,
          "Where the file dialog starts when something is exported: a bach roll, a shelf, MusicXML, "
          "a MIDI file, a captured sound file." },

        { "scriptsFolder", "Folders", "Scripts", SettingKind::folder, "~/Documents/Maket/Scripts", false,
          "Where the scripts of the Edition command \"Run a Script\" are kept, each a plain text file `name.js`. "
          "The script window saves them there; they can be edited and passed on outside Maket too." },

        { "contimbreDataFolder", "Folders", "conTimbre search data", SettingKind::folder, "", true,
          "The search_data folder inside conTimbre's \"algorithmic orchestration\" folder. The orchestra "
          "generator reads names, pitches and key maps from it; the samples are never opened. "
          "Needed from step 16." },

        { "ePlayerHost", "conTimbre ePlayer (OSC)", "Host", SettingKind::host, "127.0.0.1", false,
          "The computer on which Max runs with the conTimbre ePlayer. 127.0.0.1 is this Mac itself. "
          "From stage 7e a project keeps its own address (Utilities > Instruments): this one is what a new project starts with, "
          "and what a roll outside a project and the test pages use." },

        { "ePlayerPort", "conTimbre ePlayer (OSC)", "Port", SettingKind::port, "46001", false,
          "The port on which the Max patch listens for the ePlayer's messages (its udpreceive object). "
          "As the host: the start for a new project; a project keeps its own." },
        { "importAsk", "Import and export", "Ask at every import", SettingKind::onOff, "on", false,
          "On: Import shows a window with the choices for the rolls you bring in (the engine of every voice, conTimbre voice names, the slot table). "
          "Off: rolls come in at once with the choices made last. The window itself has a tick that switches this off; here you switch it on again." },
        { "gainStep", "conTimbre ePlayer (OSC)", "Gain curve: a value every (ms)", SettingKind::step, "100", false,
          "The ePlayer takes a gain (slot 3 of a conTimbre voice) at once and does not lead it to the next value, as it does for a "
          "dynamic. So along a rising or falling piece of a gain curve Maket sends the values in between itself, this many "
          "milliseconds apart at most: 50 is very smooth, 100 is the standard, 0 sends the points alone "
          "(rough: the gain jumps from point to point, as ScAst sends it). A level piece needs no values in between and gets none." },

        { "standardPitch", "Tuning", "Standard pitch (Hz)", SettingKind::frequency, "442", false,
          "The frequency of the A above middle C. Maket sends it to the ePlayer (as kammerton) at the start of every play; "
          "442 is the ePlayer's own default. For now one value for all of Maket; it moves into the project when projects come." },

        { "audioOutput", "Sound from Maket", "Audio output", SettingKind::audioDevice, "", true,
          "The audio device Maket's own sound (the synth) goes to. Not set: the Mac's default output. "
          "Choose lists the outputs this Mac has now. A change takes effect at the next play. The output is opened by the "
          "Audio switch in the tab row, or by a play that needs Maket's own sound, and closed by the switch." },

        { "synthLevel", "Sound from Maket", "Synth level (dB)", SettingKind::level, "-18", false,
          "How loud one note of the synth is at full velocity, in dB under full scale. Eight such notes together reach full scale at -18." },

        { "synthOffset", "Sound from Maket", "Synth timing (ms)", SettingKind::milliseconds, "0", false,
          "Moves the synth in time against the ePlayer: a positive number makes the synth later, a negative one earlier. "
          "At 0 a synth note sounds at the very moment its command would leave for the ePlayer, which then still needs a moment of its own." },
        { "synthAttack", "Sound from Maket", "Synth fade in (ms)", SettingKind::duration, "10", false,
          "How long a note of Maket's synth takes to come up to its level. 10 is a soft start without a click; 1 is as hard as it gets; long values make swells." },
        { "synthRelease", "Sound from Maket", "Synth fade out (ms)", SettingKind::duration, "50", false,
          "How long a note of Maket's synth takes to die away after its end." },

        { "soundfontLevel", "Sound from Maket", "Soundfont level (dB)", SettingKind::level, "-12", false,
          "How loud the soundfonts play: 0 is as the file has it, where a few loud notes together already reach full scale." },

        { "newNoteLength", "Editing a roll", "Length of a new note (ms)", SettingKind::duration, "", true,
          "How long a note is that you add with a double click on empty paper. Not set: a twentieth of the time the paper shows "
          "at that moment, so that it reads well at any zoom (bach takes a tenth). Set, such as 500: always that long." },

        // --- Stage 4c.2: what the roll's "View settings" hold (the button in a roll's bar changes them too) ---
        { "snapPitch", "Editing a roll", "Snap pitch to the grid when editing", SettingKind::onOff, "on", false,
          "A note that is dragged, added or moved with the arrows lands on the pitch grid chosen above the roll." },
        { "snapOnsets", "Editing a roll", "Snap onsets to the time grid", SettingKind::onOff, "off", false,
          "A chord that is dragged or added starts on a line of the time grid, and the arrows move it from line to line. Hold the control key while dragging to go between the lines." },
        { "snapTails", "Editing a roll", "Snap ends to the time grid", SettingKind::onOff, "off", false,
          "The end of a note that is dragged or added lands on a line of the time grid, and the arrows move it from line to line." },
        { "gridFixed", "Editing a roll", "Time grid of a fixed size", SettingKind::onOff, "off", false,
          "Off: the lines of the paper follow the zoom, as the ruler does. On: a line at every period below, divided in parts, whatever the zoom (parts that would lie closer than five pixels are left out)." },
        { "gridPeriod", "Editing a roll", "Time grid: period (ms)", SettingKind::duration, "1000", false,
          "The distance between two main lines of the fixed time grid (bach: gridperiodms)." },
        { "gridParts", "Editing a roll", "Time grid: parts of a period", SettingKind::count, "10", false,
          "In how many parts a period of the fixed time grid is divided (bach: numgridsubdivisions)." },
        { "linearSnap", "Editing a roll", "Entry note by note follows the time grid", SettingKind::onOff, "on", false,
          "On: in linear editing the cursor goes from line to line of the time grid and a digit gives that many grid steps, when the grid has a fixed size. Off, or with the grid that follows the zoom: by the time step below (bach: snaplinearedit)." },
        { "linearStep", "Editing a roll", "Entry note by note: time step (ms)", SettingKind::duration, "100", false,
          "How far the cursor of linear editing goes with an arrow, and what the digits count in: 1 gives a note of one step, 4 of four (bach: linearedittimestep)." },
        { "linearJump", "Editing a roll", "Entry note by note: go on to the end of the note", SettingKind::onOff, "on", false,
          "After a note is entered the cursor goes to its end, ready for the next (bach: autojump)." },
        { "linearSound", "Editing a roll", "Entry note by note: let the chord sound", SettingKind::onOff, "on", false,
          "A chord that is entered or changed in linear editing sounds at once (bach: playwhenlinearediting)." },
        { "showStems", "Editing a roll", "Show stems", SettingKind::onOff, "on", false,
          "Off: chords are drawn without their stems." },
        { "showDurationLines", "Editing a roll", "Show duration lines", SettingKind::onOff, "on", false,
          "Off: notes are drawn as heads only, without the line of their duration. Glides stay." },
        { "showGroups", "Editing a roll", "Show groups as beams", SettingKind::onOff, "on", false,
          "bach's groups (made with their key, command G by default): the stems of a group's chords end on one beam, as bach.roll shows them by default. Off: nothing shows which chords are grouped; they are still selected together." },
        { "showBars", "Editing a roll", "Show the bars the markers draw", SettingKind::onOff, "on", false,
          "Stage 11a. When a roll has markers that are bar lines or time signatures: a line at every bar, and along the top of the paper its number and its metre where that changes. Bars no marker begins (before the first, after the last) are drawn dashed." },
        { "showBeats", "Editing a roll", "Show the beats of those bars", SettingKind::onOff, "on", false,
          "A faint line at every beat of a bar: at its division markers when it has them, else at equal parts by its metre. Left out where they would stand closer than a few points." },
        { "showBarTempi", "Editing a roll", "Show the tempo of each bar", SettingKind::onOff, "on", false,
          "The tempo worked out from the length of each bar and its metre, beside the bar's number, with one decimal." },
        { "beatUnits", "Editing a roll", "Musical time: the note values of the beat grid", SettingKind::noteValues, "1/16 1/12", false,
          "Stage 11e. A snippet in musical time shows these note values as lines inside every beat of its bars, and its notes begin and end on them: 1/16 for sixteenths, 1/16 1/12 for sixteenths and triplet eighths at once. "
          "A value that does not go into a beat a whole number of times cuts it into the nearest number of equal parts, as the quantizer does." },
        { "showSlotText", "Editing a roll", "Show the text of slot 1 beside the notes", SettingKind::onOff, "on", false,
          "The text a note holds in slot 1 (the program of a conTimbre voice, the sound of another), written small beside its head, as bach.roll shows a slot in the background. Only in a roll whose slot 1 is a text." },
        { "slotTextSize", "Editing a roll", "Size of that text", SettingKind::count, "11", false,
          "The size of the letters of the slot text beside the notes, in points at 100 % of the staves' zoom." },
        { "showDynamics", "Editing a roll", "Show dynamics", SettingKind::onOff, "on", false,
          "The dynamics of the chords with their hairpins, under the staff." },
        { "showLyrics", "Editing a roll", "Show lyrics", SettingKind::onOff, "on", false,
          "The lyrics of the chords, under the staff (under the dynamics)." },
        { "showAnnotations", "Editing a roll", "Show annotations", SettingKind::onOff, "on", false,
          "The annotation of a chord, over the staff." },
        { "showCurves", "Editing a roll", "Show curves behind the notes", SettingKind::onOff, "on", false,
          "The curves a note holds in its slots, drawn thin along its duration line, each in its slot's colour: the top of the slot's range two staff spaces above the line, the bottom two below it." },
        { "curveSlots", "Editing a roll", "The slots whose curves are shown", SettingKind::slotList, "2 3", true,
          "The numbers of the slots that are drawn behind the notes, with spaces between them. View settings in a roll ticks them one by one." },
        { "curveStrength", "Editing a roll", "How strongly those curves are drawn", SettingKind::count, "55", false,
          "In percent: 100 draws them in the slot's full colour, a low number lets them fade into the paper." },

        { "scriptSeconds", "Scripts", "How long a script may run", SettingKind::count, "20", false,
          "In seconds, from 1 to 100. A script that runs longer is stopped, and nothing is changed by it. Stop in the script window ends one sooner." },

        // Stage 18a: the helper that writes scripts, with a language model on this Mac or in the home network.
        { "helperAddress", "Script helper", "Model server", SettingKind::server, "", true,
          "The address of a program that runs a language model on this Mac or in the home network, such as 127.0.0.1:11434 (Ollama), 127.0.0.1:1234 (LM Studio) or 127.0.0.1:8000 (oMLX). "
          "Not set: there is no helper, and Maket sends nothing anywhere. An address on the internet is refused." },
        { "helperModel", "Script helper", "Model", SettingKind::words, "", true,
          "The name of the model as the server lists it; the button at the right of the helper's field in the script window lists them. Not set: the first model the server has." },
        { "helperKey", "Script helper", "Key", SettingKind::words, "", true,
          "Only for a model server that asks for one. It is kept in Maket's settings file as plain text and sent to the model server alone." },
        { "helperTries", "Script helper", "Tries for a request", SettingKind::count, "3", false,
          "How often the helper may write a script for one request. Each is tried on a copy of the roll, and what went wrong is handed back with its line. At most 10." },
        { "helperMinutes", "Script helper", "Time for a request (minutes)", SettingKind::count, "3", false,
          "After so many minutes the helper gives up. Stop in the script window ends it sooner." },
        { "helperSeesNotes", "Script helper", "The helper sees the selected notes", SettingKind::onOff, "on", false,
          "On: the first 16 selected notes go with a request, so that the helper can follow what is there. Off: it is told only how many are selected, and in which voices." },
        { "helperUsesScripts", "Script helper", "Your saved scripts serve as examples", SettingKind::onOff, "on", false,
          "On: saved scripts that share words with a request go with it, so that the helper writes as you do. Off: only Maket's own examples do." },

        // Stage 15f.
        { "folderColoursOnBlocks", "Build surface", "Blocks show the colour of their snippet's folder", SettingKind::onOff, "on", false,
          "A folder of the list of snippets can have a colour (the right button on the folder). With this on, a block on the build surface "
          "carries the colour of the folder its snippet lies in, as a band along its upper edge." },

        { "showTestPages", "Tests", "Show the test pages in Utilities", SettingKind::onOff, "off", false,
          "The pages the first steps of the build were tested with: OSC test, Timing test, conTimbre test and ePlayer study. They measure the "
          "way to the ePlayer on this computer and are of use when Maket is set up on another Mac or the timing is in doubt." },

        { "logPatchPort", "Tests", "Logging patch port", SettingKind::port, "46002", false,
          "The port of Maket's logging patch in Max (Max/Maket OSC log.maxpat), which notes when each message "
          "arrives. Used by the OSC test page. It must differ from the ePlayer's port." },

        { "timingFolder", "Tests", "Test results", SettingKind::folder, "~/Documents/Maket/Exports/Timing", false,
          "Where the test pages of step 1 keep their files: the logs the Max patch writes, Maket's own send logs and "
          "commands, the passages of the timing test as bach.roll files, and the results." }
    };
    return table;
}

const SettingInfo* Settings::find (const juce::String& key)
{
    for (const auto& s : all())
        if (key == s.key) return &s;
    return nullptr;
}

juce::File Settings::defaultFile()
{
    auto folder = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    folder = folder.getChildFile ("Application Support");
   #endif
    return folder.getChildFile ("Maket").getChildFile ("settings.json");
}

// --- Home folder ----------------------------------------------------------------

juce::File Settings::expandHome (const juce::String& path)
{
    if (path == "~") return homeFolder();
    if (path.startsWith ("~/")) return homeFolder().getChildFile (path.substring (2));
    if (path.startsWithChar ('/')) return juce::File (path);
    return {};      // not a whole path (this includes ~name/..., another user's home)
}

juce::String Settings::withHome (const juce::File& folder)
{
    const auto home = homeFolder();
    if (folder == home) return "~";
    if (folder.isAChildOf (home))
        return "~/" + folder.getRelativePathFrom (home).replaceCharacter ('\\', '/');
    return folder.getFullPathName();
}

// --- Checking a value -----------------------------------------------------------

juce::Result Settings::validate (const SettingInfo& info, const juce::String& value, juce::String& tidied)
{
    const auto text = value.trim();

    if (text.isEmpty())
    {
        if (! info.mayBeEmpty)
            return juce::Result::fail (juce::String (info.label) + " cannot be left empty.");
        tidied.clear();
        return juce::Result::ok();
    }

    switch (info.kind)
    {
        case SettingKind::folder:
        {
            const auto folder = expandHome (text);
            if (folder == juce::File())
                return juce::Result::fail ("A folder is written as its whole path, starting with / or with ~ for the home folder.");
            tidied = withHome (folder);
            return juce::Result::ok();
        }

        case SettingKind::host:
        {
            if (text.length() > 253
                || ! text.containsOnly ("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-:"))
                return juce::Result::fail ("A host is a name or an address without spaces, such as 127.0.0.1 or localhost.");
            tidied = text;
            return juce::Result::ok();
        }

        case SettingKind::port:
        {
            if (! text.containsOnly ("0123456789") || text.length() > 5
                || text.getIntValue() < 1 || text.getIntValue() > 65535)
                return juce::Result::fail ("A port is a whole number from 1 to 65535.");
            tidied = juce::String (text.getIntValue());
            return juce::Result::ok();
        }

        case SettingKind::frequency:
        {
            const auto number = text.replaceCharacter (',', '.');
            const double hz = number.getDoubleValue();
            if (! number.containsOnly ("0123456789.") || number.indexOfChar ('.') != number.lastIndexOfChar ('.')
                || ! number.containsAnyOf ("0123456789") || hz < 380.0 || hz > 480.0)
                return juce::Result::fail ("A standard pitch is a number of Hz from 380 to 480, such as 442 or 440.5.");
            // At most three decimals, and no zeros at the end: 442, 440.5.
            tidied = juce::String (hz, 3);
            while (tidied.endsWithChar ('0')) tidied = tidied.dropLastCharacters (1);
            if (tidied.endsWithChar ('.')) tidied = tidied.dropLastCharacters (1);
            return juce::Result::ok();
        }

        case SettingKind::duration:
        {
            if (! text.containsOnly ("0123456789") || text.length() > 5
                || text.getIntValue() < 1 || text.getIntValue() > 60000)
                return juce::Result::fail ("A length is a whole number of milliseconds from 1 to 60000, such as 500.");
            tidied = juce::String (text.getIntValue());
            return juce::Result::ok();
        }

        case SettingKind::onOff:
        {
            const auto word = text.toLowerCase();
            if (word == "on" || word == "yes" || word == "1")        tidied = "on";
            else if (word == "off" || word == "no" || word == "0")   tidied = "off";
            else return juce::Result::fail ("This one is either on or off.");
            return juce::Result::ok();
        }

        case SettingKind::noteValues:
        {
            juce::StringArray words, kept;
            words.addTokens (text.replaceCharacter (',', ' '), " ", "");
            words.removeEmptyStrings();
            for (const auto& word : words)
            {
                const auto upper = word.upToFirstOccurrenceOf ("/", false, false), lower = word.fromFirstOccurrenceOf ("/", false, false);
                if (! word.containsChar ('/') || upper.isEmpty() || lower.isEmpty() || ! upper.containsOnly ("0123456789") || ! lower.containsOnly ("0123456789")
                    || upper.length() > 3 || lower.length() > 3 || upper.getIntValue() < 1 || lower.getIntValue() < 1 || upper.getIntValue() > lower.getIntValue())
                    return juce::Result::fail ("Note values as parts of a whole note with spaces between them, such as 1/16 or 1/16 1/12.");
                kept.addIfNotAlreadyThere (upper + "/" + lower);
            }
            if (kept.isEmpty() || kept.size() > 6) return juce::Result::fail ("One to six note values, such as 1/16 or 1/16 1/12.");
            tidied = kept.joinIntoString (" ");
            return juce::Result::ok();
        }

        case SettingKind::step:
        {
            if (! text.containsOnly ("0123456789") || text.length() > 4
                || (text.getIntValue() != 0 && (text.getIntValue() < 10 || text.getIntValue() > 2000)))
                return juce::Result::fail ("A whole number of milliseconds from 10 to 2000, or 0 for no steps in between.");
            tidied = juce::String (text.getIntValue());
            return juce::Result::ok();
        }

        case SettingKind::count:
        {
            if (! text.containsOnly ("0123456789") || text.length() > 3 || text.getIntValue() < 1 || text.getIntValue() > 100)
                return juce::Result::fail ("A whole number from 1 to 100.");
            tidied = juce::String (text.getIntValue());
            return juce::Result::ok();
        }

        case SettingKind::slotList:
        {
            juce::StringArray words;
            words.addTokens (text.replaceCharacter (',', ' '), " ", "");
            words.removeEmptyStrings();
            juce::Array<int> numbers;
            for (const auto& word : words)
            {
                if (! word.containsOnly ("0123456789") || word.length() > 2 || word.getIntValue() < 1 || word.getIntValue() > 30)
                    return juce::Result::fail ("Slot numbers from 1 to 30 with spaces between them, such as 2 3 5; or nothing.");
                numbers.addIfNotAlreadyThere (word.getIntValue());
            }
            numbers.sort();
            juce::StringArray tidy;
            for (int n : numbers) tidy.add (juce::String (n));
            tidied = tidy.joinIntoString (" ");
            return juce::Result::ok();
        }

        case SettingKind::server:
        {
            helper::Address address;
            const auto read = helper::readAddress (text, address);
            if (read.wasOk()) tidied = address.shown();
            return read;
        }

        case SettingKind::words:
        {
            if (text.length() > 300) return juce::Result::fail ("That is too long.");
            tidied = text;
            return juce::Result::ok();
        }

        case SettingKind::audioDevice:
        case SettingKind::level:
        case SettingKind::milliseconds:
            break;
    }

    if (info.kind == SettingKind::audioDevice)
    {
        if (text.length() > 200) return juce::Result::fail ("The name of an audio device is shorter than that.");
        tidied = text;
        return juce::Result::ok();
    }

    if (info.kind == SettingKind::level || info.kind == SettingKind::milliseconds)
    {
        const bool isLevel = info.kind == SettingKind::level;
        const auto number = text.replaceCharacter (',', '.').replace (juce::String::fromUTF8 ("\xe2\x88\x92"), "-");
        const double amount = number.getDoubleValue();
        const double low = isLevel ? -60.0 : -200.0, high = isLevel ? 6.0 : 200.0;
        const auto digits = number.startsWithChar ('-') ? number.substring (1) : number;
        if (! digits.containsOnly ("0123456789.") || digits.indexOfChar ('.') != digits.lastIndexOfChar ('.')
            || ! digits.containsAnyOf ("0123456789") || amount < low || amount > high)
            return juce::Result::fail (isLevel ? "A level is a number of dB from -60 to 6, such as -18 or -12.5."
                                               : "A shift in time is a number of milliseconds from -200 to 200, such as 0, 15 or -7.5.");
        tidied = juce::String (amount, 1);
        if (tidied.endsWith (".0")) tidied = tidied.dropLastCharacters (2);
        if (tidied == "-0") tidied = "0";
        return juce::Result::ok();
    }

    return juce::Result::fail ("Unknown kind of setting.");
}

// --- Values -----------------------------------------------------------------------

Settings::Settings (const juce::File& fileToUse) : file (fileToUse)
{
    for (const auto& s : all())
        values.set (s.key, s.defaultValue);
}

juce::String Settings::get (const juce::String& key) const
{
    return values[key];
}

int Settings::getInt (const juce::String& key) const
{
    return values[key].getIntValue();
}

double Settings::getDouble (const juce::String& key) const
{
    return values[key].getDoubleValue();
}

juce::File Settings::getFolder (const juce::String& key) const
{
    return expandHome (values[key]);
}

juce::Result Settings::set (const juce::String& key, const juce::String& value)
{
    const auto* info = find (key);
    if (info == nullptr)
        return juce::Result::fail ("There is no setting named " + key + ".");

    juce::String tidied;
    const auto result = validate (*info, value, tidied);
    if (result.wasOk() && values[key] != tidied)
    {
        values.set (key, tidied);
        listeners.call ([] (Listener& l) { l.settingsChanged(); });
    }
    return result;
}

void Settings::reset (const juce::String& key)
{
    const auto* info = find (key);
    if (info == nullptr || values[key] == info->defaultValue) return;
    values.set (key, info->defaultValue);
    listeners.call ([] (Listener& l) { l.settingsChanged(); });
}

bool Settings::isDefault (const juce::String& key) const
{
    const auto* info = find (key);
    return info != nullptr && values[key] == info->defaultValue;
}

// --- The file ---------------------------------------------------------------------

juce::Result Settings::load()
{
    if (! file.existsAsFile())
        return juce::Result::ok();

    juce::var root;
    const auto parsed = juce::JSON::parse (file.loadFileAsString(), root);

    if (parsed.failed() || root.getDynamicObject() == nullptr)
    {
        // Not readable as settings: keep it for inspection, start from the defaults.
        const auto aside = file.getSiblingFile ("settings (unreadable).json").getNonexistentSibling();
        file.moveFileTo (aside);
        return juce::Result::fail ("The settings file could not be read. It was set aside as "
                                   + aside.getFileName() + ", and the defaults are used.");
    }

    juce::StringArray problems;
    auto* unknown = new juce::DynamicObject();
    others = juce::var (unknown);

    for (const auto& property : root.getDynamicObject()->getProperties())
    {
        const auto key = property.name.toString();
        if (key == formatKey) continue;

        if (find (key) == nullptr)
        {
            unknown->setProperty (property.name, property.value);       // from a newer Maket, perhaps: keep it
            continue;
        }

        const auto result = set (key, property.value.toString());
        if (result.failed())
            problems.add (key + ": " + result.getErrorMessage() + " The default is used.");
    }

    return problems.isEmpty() ? juce::Result::ok()
                              : juce::Result::fail (problems.joinIntoString (" "));
}

juce::Result Settings::save() const
{
    auto* object = new juce::DynamicObject();
    const juce::var root (object);

    object->setProperty (formatKey, formatNumber);
    for (const auto& s : all())
    {
        if (s.kind == SettingKind::port)            object->setProperty (s.key, getInt (s.key));
        else if (s.kind == SettingKind::frequency || s.kind == SettingKind::level || s.kind == SettingKind::milliseconds)
                                                    object->setProperty (s.key, getDouble (s.key));
        else                             object->setProperty (s.key, get (s.key));
    }
    if (auto* unknown = others.getDynamicObject())
        for (const auto& property : unknown->getProperties())
            object->setProperty (property.name, property.value);

    const auto text = juce::JSON::toString (root) + "\n";

    if (! file.getParentDirectory().createDirectory().wasOk())
        return juce::Result::fail ("The folder " + file.getParentDirectory().getFullPathName() + " could not be made.");

    // Written beside the file first and then put in its place, so that a
    // crash in between never leaves half a settings file.
    juce::TemporaryFile temp (file);
    if (! temp.getFile().replaceWithText (text, false, false, "\n") || ! temp.overwriteTargetFileWithTemporary())
        return juce::Result::fail ("The settings file " + file.getFullPathName() + " could not be written.");

    return juce::Result::ok();
}

} // namespace maket
