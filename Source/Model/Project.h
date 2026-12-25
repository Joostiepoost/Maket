// Project.h — a Maket project on disk, and its library (stage 3b).
//
// A project is a folder:
//
//   project.json                  what the project is: its sample rate, its standard pitch, the order of the library
//   Snippets/<id>.json            one per snippet: its kind, ID, name, where it was imported from
//   Snippets/<id>.roll.txt        a note snippet's notes, as bach.roll text: the same text bach itself would save,
//                                 so every note snippet of a project opens in bach.roll as it is
//   Sounds/  Orchestra/           from stages 3c and 14
//   Trash/                        what was removed from the library; nothing is deleted by Maket
//
// The notes are kept as bach text and not as JSON of Maket's own: the reader and the writer of that text are proven
// byte for byte (stage 1b), and the library stays readable from Max. The JSON beside it holds what bach has no
// place for. No interface code.

#pragma once

#include <JuceHeader.h>
#include <map>
#include <vector>

#include "Roll.h"
#include "Surface.h"
#include "SnippetFolders.h"
#include "Render.h"
#include "SlotPlan.h"
#include "DynamicsApply.h"
#include "RollExport.h"
#include "RollImport.h"
#include "../Engine/MidiMapping.h"

namespace maket
{

struct SnippetInfo
{
    juce::String id;                // eight hex digits, never changed
    juce::String kind = "notes";    // notes; audio from 3c; container from 13e (a container kept in the library)
    juce::String name;
    juce::String sourcePath;        // the file it was imported from, for "update from file"; may be empty
    juce::String sourceItem;        // stage 10d: when that file is a bach shelf, the name it has on the shelf (stored)
    juce::int64 sourceModified = 0; // that file's time of change when it was read, ms
    juce::String added;             // ISO date and time
    bool edited = false;            // stage 4a: its notes were changed in Maket since they were read from its file (stored)
    juce::var importPlan;           // stage 4e.9: the choices it came in with (transfer::ImportPlan), applied again by "update from file" (stored)
    juce::StringArray instruments;  // stage 7b: the instrument of each voice where it is not the one of the voice's own name (stored)
    juce::StringArray omGrids;      // stage 10b: OpenMusic's scale of each voice that came from an instance (Voice::omGrid), in the order of the voices (stored)
    bool musical = false;           // stage 11e: it is in musical time: its notes stand on the beat grid of its bars and go with a bar's tempo (stored)
    juce::var proportions;          // stage 13a.2: the proportion strip of its roll (ProportionStrip::toVar); void: none kept yet (stored)
    juce::String quantizedFrom;     // stage 11e: the id of the snippet it was quantized from, its linear original (stored); may be gone from the library
    juce::StringArray engines;      // stage 4e.1: the engine of each voice, by its id, in the order of the voices (stored);
                                    // empty, or of another length than the voices: not chosen yet, Maket's guess counts

    // Read from the notes or the sound when the project is opened, not stored:
    int voices = 0, notes = 0;
    juce::StringArray voiceNames, voiceEngines;     // stage 7a: each voice's name and its engine's id, to know which instruments are in use
    double length = 0.0;            // ms
    int channels = 0;               // audio: one or two
    double sourceRate = 0.0;        // audio: the rate of the file it came from (stored)

    std::vector<float> overview;    // audio: pairs of lowest and highest value, for the small picture (stored)

    int blocks = 0, tracks = 0;     // container: the blocks and tracks of its inside (not stored)

    bool isAudio() const            { return kind == "audio"; }
    bool isNotes() const            { return kind == "notes"; }
    bool isContainer() const        { return kind == "container"; }     // stage 13e
};

class Project
{
public:
    /** Makes a new project in `folder` (made if it is not there; refused if it already holds a project). */
    static juce::Result create (const juce::File& folder, double sampleRate, double standardPitch, Project& result);
    /** Opens the project in `folder`. What is odd but readable is put in `remarks`. */
    static juce::Result open (const juce::File& folder, Project& result, juce::StringArray& remarks);
    static bool isProject (const juce::File& folder);

    // --- Stage 15b: a project where one wants it, and a copy of a project ---

    /** The folder a project called `name` gets in the folder `place`, or why it cannot be there: the name must be
        one a folder can carry; the place must not lie inside a project (the folder of a project is no place for
        another); and nothing may be there yet but an empty folder. */
    static juce::Result placeFor (const juce::File& place, const juce::String& name, juce::File& folder);
    /** The project whose folder holds `file` or is `file`, or no file: found by going up from it. */
    static juce::File projectAround (const juce::File& file);
    /** A name that is free in `place`: `wanted` itself, or with "2", "3" after it (a number at its end counts on). */
    static juce::String freeNameIn (const juce::File& place, const juce::String& wanted);

    struct CopyCount { int files = 0; juce::int64 bytes = 0; };
    /** What a copy of the project in `from` holds: every file of its folder but those of its Trash folder and
        the files the system leaves about (.DS_Store). */
    static CopyCount countForCopy (const juce::File& from);
    /** Copies the project in `from` to the folder `to` (see `placeFor`), which then is a project of its own under
        the name of that folder; the project in `from` is not touched. The Trash folder is left behind.
        `project.json` is copied last, so that a copy that was broken off is no project. `progress` hears how far
        it is, from 0 to 1, and breaks the copy off by returning false. When the copy fails or is broken off, what
        was copied is put in the system's trash if the folder was made here; if that fails too, the message names it. */
    static juce::Result copyProject (const juce::File& from, const juce::File& to, CopyCount* copied = nullptr,
                                     const std::function<bool (double)>& progress = nullptr);

    bool isOpen() const                 { return folder != juce::File(); }
    const juce::File& getFolder() const { return folder; }
    juce::String getName() const        { return folder.getFileName(); }

    double getSampleRate() const        { return sampleRate; }
    double getStandardPitch() const     { return standardPitch; }
    juce::Result setStandardPitch (double hz);

    const std::vector<SnippetInfo>& getSnippets() const     { return snippets; }
    /** Stage 13d.1: the folders of the list of snippets, and the ids of the snippets in the library's order. */
    const SnippetFolders& getFolders() const                { return folders; }
    juce::StringArray snippetIds() const;
    /** Changes the folders and writes the project's file. When the change is refused, nothing is written and
        what it said comes back. */
    juce::Result changeFolders (const std::function<juce::Result (SnippetFolders&)>& change);

    /** Stage 3e: the project's voices for the conTimbre ePlayer, a stopgap until the instruments of step 7.
        A voice's place in this list is its number for the ePlayer: the voice on line k plays on the voice that is
        NAMED "voice" + k in the ePlayer's orchestra (the ePlayer goes by that name, not by the order of the voices
        in the orchestra; found at stage 1f.3). An empty line is a number that is passed over. Every roll of the
        project, in the library and on the build surface, plays by this list ("one project, one orchestra",
        decided by Joost on 29 Nov 2026). The list grows by itself: every roll that comes into the project adds
        the names of its conTimbre voices that are not there yet at the end, so a project's first roll counts its
        conTimbre voices 1, 2, 3 (stage 7h; until then a first roll's voices were listed by their place among all
        its voices, and a project made before keeps the list it has). */
    const juce::StringArray& getVoices() const              { return voices; }
    juce::Result setVoices (const juce::StringArray& names);
    /** The ePlayer's number of the voice of that name (from 1), or 0 when the list does not have it. */
    int voiceNumber (const juce::String& name) const;
    /** What `learnVoices` does to a list, apart from any project (for the checks). */
    static void addVoicesOf (const Roll&, juce::StringArray& list);
    /** Stage 7a: the project's instruments, what its voices play on. One list of two kinds:
          - on conTimbre: the names of `getVoices`, each with its number for the ePlayer ("voice" + number);
          - sounding inside Maket (synth, soundfont) or not yet at all (VSTi/MIDI, open, silent): a name, the engine,
            and for the synth and the soundfonts a level in dB (`noLevel`: the Mac's preference).
        A voice finds its instrument by its name. The list makes itself: a voice with a name that has none yet gets
        one when its roll comes into the project or is kept. Kept in project.json as "voices" and "instruments".
        Stage 7b: a voice can name another instrument (`Voice::instrument`, kept with its snippet); an instrument is a
        name on an engine, so a voice's engine is its instrument's. An instrument that Maket made goes when no voice
        plays on it any more ("instrumentsByHand" marks the others); the number of a conTimbre instrument that went
        is remembered ("formerVoices") and given back when its name comes again. */
    struct Instrument
    {
        juce::String name;
        slots::VoiceEngine engine = slots::VoiceEngine::conTimbre;
        int number = 0;                     // conTimbre: the ePlayer's voice
        double level = noLevel;             // synth and soundfont: dB
        int usedBy = 0;                     // how many snippets have a voice that plays on it (told by `getInstruments`)
        int voices = 0;                     // stage 7b: how many voices, in all snippets together
        bool byHand = false;                // stage 7b: see `isByHand`
        bool byPitch = false;               // stage 7e, conTimbre: its notes are addressed by pitch, not by number
        juce::String port;                  // stage 8d, VSTi/MIDI: the MIDI port it goes to (empty: none yet)
        int channel = 1;                    //                      and the channel, 1 to 16
        juce::String plugin;                // stage 8a, VSTi/MIDI: the name of its plugin inside Maket (empty: none)
        juce::String pluginFormat;          //                      "AudioUnit", "VST3"
        juce::String pluginDescription;     //                      what the plugin's format needs to find it again (XML text)
        juce::String pluginOf;              // stage 8a.1, VSTi/MIDI: it plays through the plugin of this other instrument (empty: not)
        PlayPitch pitch;                    // stage 8b.1, VSTi/MIDI: how its notes get their exact pitch (`lead` as it is used)
        bool leadByHand = false;            //                        the lead was set here (else 10 ms on a port, 0 in a plugin)
        juce::String overlaps;              //                        another instrument whose channels on the same port or plugin it runs into
        std::vector<PlayRoute> routes;      // stage 8c.1, VSTi/MIDI: the curve slots that do not follow the rule (slot 2 to controller 1, slot 3 to 11)
        PlaySounds sounds;                  // stage 8c.2, VSTi/MIDI: what the names in slot 1 send, and how far ahead of the note
        PlayOpen open;                      // stage 15c, open engine: where its notes go over OSC, and what they carry (as it is used)
    };
    static constexpr double noLevel = Note::noPlayLevel;
    /** Those on conTimbre by their number, then the others by name. */
    std::vector<Instrument> getInstruments() const;
    /** A new one: on conTimbre with the first free number, or with `number` when it is given and free. */
    juce::Result addInstrument (const juce::String& name, slots::VoiceEngine engine, int number = 0);
    juce::Result removeInstrument (const juce::String& name, slots::VoiceEngine engine);
    juce::Result renameInstrument (const juce::String& name, slots::VoiceEngine engine, const juce::String& newName);
    /** Another ePlayer voice for an instrument on conTimbre; refused when another instrument has that number. */
    juce::Result setInstrumentNumber (const juce::String& name, int number);
    /** The level of an instrument on the synth or on a soundfont; `noLevel` gives it back to the preference. */
    juce::Result setInstrumentLevel (const juce::String& name, slots::VoiceEngine engine, double dB);
    /** For playing (SurfaceNotes.h): the levels that are set. */
    InstrumentLevels instrumentLevels() const;

    /** Stage 15c. Where the notes of an instrument on the open engine go over OSC: a computer and a UDP port, the
        address of the message (empty: "/maket/note"), the voice number and the channel a note's message carries, and
        the delay in ms after the note's moment. Kept in project.json with the instrument ("osc"). */
    juce::Result setInstrumentOpen (const juce::String& name, const PlayOpen& to);
    /** Takes the address away: the instrument is silent; what else was set stays. */
    juce::Result clearInstrumentOpen (const juce::String& name);
    /** For playing: the instruments on the open engine that have an address, by name. */
    std::map<juce::String, PlayOpen> openDestinations() const;

    /** Stage 8d. Where an instrument on VSTi/MIDI goes: a MIDI port by its name (one of Maket's own, "Maket 1" to
        "Maket 4", or a port of the Mac) and a channel from 1 to 16. An empty port: none, the instrument is silent.
        Kept in project.json with the instrument ("port", "channel"). */
    juce::Result setInstrumentPort (const juce::String& name, const juce::String& port, int channel);
    /** For playing: the instruments on VSTi/MIDI that have a port or (stage 8a) a plugin, by name. An instrument
        with a plugin has the plugin port of its name (`midi::pluginPort`) on channel 1. */
    midi::Destinations midiDestinations() const;

    /** Stage 8a. An instrument on VSTi/MIDI plays through a plugin that runs inside Maket, in place of a MIDI port
        (it has the one or the other). `plugin` is the plugin's name as it is shown, `format` its kind, `description`
        the text its format needs to find it again on this or another Mac. Kept in project.json with the instrument.
        The plugin's own settings are not in project.json: they are a file per instrument in the project's folder
        Plugins (`pluginStateFile`), written by the app. */
    juce::Result setInstrumentPlugin (const juce::String& name, const juce::String& plugin, const juce::String& format, const juce::String& description);
    /** Takes the plugin from the instrument, and its settings file with it. Instruments that played through it
        (`setInstrumentPluginOf`) are left without a plugin. Also ends an instrument's playing through another's plugin. */
    juce::Result clearInstrumentPlugin (const juce::String& name);

    /** Stage 8a.1. The MIDI channel (1 to 16) an instrument on VSTi/MIDI sends on: to its port, or into its plugin.
        A plugin such as the Sine Player carries a different instrument on every channel. */
    juce::Result setInstrumentChannel (const juce::String& name, int channel);
    /** Stage 8a.1. The instrument plays through the plugin that another instrument (`owner`) has, on a channel of its
        own, in place of a port or a plugin of its own: several of Maket's instruments then share one plugin, each on
        its channel. The plugin, its settings, its window and its level stay the owner's. */
    juce::Result setInstrumentPluginOf (const juce::String& name, const juce::String& owner, int channel);

    /** Stage 8b.1. How the notes of an instrument on VSTi/MIDI get their exact pitch: the way, the bend range, the
        fixed channels' deviations, the lane (see `PlayPitch`). With fixed channels the instrument uses a row of
        channels from its own channel on; the row must end by channel 16. `leadByHand`: `pitch.lead` is kept; else the
        lead is 10 ms on a port and 0 in a plugin (Joost, 14 Dec 2026). */
    juce::Result setInstrumentPitch (const juce::String& name, const PlayPitch& pitch, bool leadByHand);
    /** Stage 8c.1. Where a curve slot of an instrument on VSTi/MIDI goes: to nothing, to a controller, or to the
        channel's pressure, its bottom and top becoming `from` and `to` (0 to 127). The slot is 2, 3 or a lane. A route
        that says what the rule says anyway is not kept. */
    juce::Result setInstrumentRoute (const juce::String& name, const PlayRoute& route);

    /** Stage 8c.2. What a name in slot 1 sends on an instrument on VSTi/MIDI: "key 24", "program 12",
        "bank 0 3 program 12", "cc 32 5", several with commas (see midi::commandsFrom). An empty `sends` takes the
        name away; a name that exists (capitals do not matter) gets the new commands. Names are kept in order. */
    juce::Result setInstrumentSound (const juce::String& name, const juce::String& sound, const juce::String& sends);
    /** The whole list of `from` in place of that of `name`. */
    juce::Result copyInstrumentSounds (const juce::String& name, const juce::String& from);
    /** How many ms what slot 1 sends goes ahead of its note (0 to 200; 10 to begin with). */
    juce::Result setInstrumentSoundLead (const juce::String& name, double ms);

    /** The lead a bend has when none was set by hand. */
    static constexpr double bendLeadOnPort = 10.0, bendLeadInPlugin = 0.0;
    /** The first channel after which `channels` channels in a row are free on what `name` plays through (its port, its
        plugin, or the plugin of `owner` when that is given), not counting `name` itself; 0 when there is no such row. */
    int firstFreeChannel (const juce::String& name, int channels, const juce::String& owner = {}) const;
    juce::File pluginsFolder() const                        { return folder.getChildFile ("Plugins"); }
    juce::File pluginStateFile (const juce::String& instrumentName) const;
    /** For playing: the levels in dB that are set for instruments with a plugin, by name. */
    std::map<juce::String, double> pluginLevels() const;

    /** Stage 7b. A voice is renamed: what its `Voice::instrument` is to be afterwards. `playedOn` is its
        `Voice::playsOn()` before the change.
        - The new name is the name of an instrument on that engine: the voice plays on that one (empty is returned).
        - No instrument has the new name, and the voice's instrument is shared with another voice of the project or
          was set by hand: the voice keeps it (the instrument's name is returned).
        - No instrument has the new name, and the instrument is the voice's own and Maket made it: the instrument
          takes the new name when the snippet is kept, with its number on the ePlayer (empty is returned).
        Nothing of the project changes here, so undo and redo of the renaming need nothing more. */
    juce::String instrumentAfterRename (const juce::String& playedOn, slots::VoiceEngine engine, const juce::String& newName) const;
    /** Whether the project has that instrument. */
    bool hasInstrument (const juce::String& name, slots::VoiceEngine engine) const;

    /** Stage 7e. How the notes of a conTimbre instrument are addressed. By number is the standard (each note a
        number of its own: `ctnote`, `ctdynamic`, `ctglissando`, `ctnoteoff`); by pitch is the older way (`noteon`,
        `dynamic`, `glissando`, `noteoff` with the voice and the pitch), where two sounding notes of one pitch on
        one voice cannot be told apart. The voice of the ePlayer is the same either way: "voice" + number. */
    juce::Result setInstrumentByPitch (const juce::String& name, bool byPitch);
    /** For playing: the names of the conTimbre instruments that are addressed by pitch. */
    const juce::StringArray& voicesByPitch() const      { return byPitchNames; }

    /** Stage 7e. Where the conTimbre ePlayer of this project listens: the project's own, so that it goes with the
        project to another Mac. A project that has none yet (a new one, or one from before) is given the Mac's
        preference by the library when it is opened. */
    bool hasPlayerAddress() const                       { return playerHost.isNotEmpty() && playerPort > 0; }
    const juce::String& getPlayerHost() const           { return playerHost; }
    int getPlayerPort() const                           { return playerPort; }
    juce::Result setPlayerAddress (const juce::String& host, int port);
    /** Whether something of an instrument was set by hand: it was added, renamed or given a number or a level on the
        page. Such an instrument is never taken away by Maket; one that Maket made itself goes when no snippet uses it
        any more (a voice was renamed or put on another engine). */
    bool isByHand (const juce::String& name, slots::VoiceEngine engine) const;

    const SnippetInfo* find (const juce::String& id) const;

    /** Reads a bach.roll text file and puts it in the library as a note snippet; the file itself is not touched. */
    juce::Result importRoll (const juce::File& bachFile, juce::String& newId, juce::StringArray& remarks) { return importRoll (bachFile, newId, remarks, nullptr); }
    /** Stage 4e.9: the same with the choices of the import window; what they did is added to the remarks. The
        plan is kept with the snippet, and "update from file" applies it again. */
    juce::Result importRoll (const juce::File& bachFile, juce::String& newId, juce::StringArray& remarks, const transfer::ImportPlan* plan);
    /** Stage 10d: a bach shelf (the JSON file a bach.shelf writes): every roll on it becomes a note snippet of its name,
        by the same choices. Scores and what is no roll are passed over and named in `remarks`. */
    juce::Result importShelf (const juce::File& shelfFile, juce::StringArray& newIds, juce::StringArray& remarks, const transfer::ImportPlan* plan);
    /** Stage 10d: note snippets as a shelf for a bach.shelf in Max, each under its name (a name that comes twice gets a
        number). The curves are written by `curvePlan` (its preset worked out for each roll), as "Export" writes one roll.
        `written` gets the names as they stand on the shelf; snippets that are no notes are passed over into `remarks`. */
    juce::Result exportShelf (const juce::File& shelfFile, const juce::StringArray& ids, const transfer::ExportPlan& curvePlan,
                              juce::StringArray& written, juce::StringArray& remarks) const;

    // --- Stage 4e.9: the choices for rolls that come in ---

    const transfer::ImportPlan& getLastImportPlan() const               { return lastImportPlan; }
    const std::vector<transfer::ImportPlan>& getImportPresets() const   { return importPresets; }
    /** Keeps the choices as the last ones made; a plan with a name is also kept as the preset of that name. */
    juce::Result keepImportPlan (const transfer::ImportPlan&);
    juce::Result removeImportPreset (const juce::String& name);
    /** Stage 3c: reads a sound file and puts a copy without loss (FLAC, 24 bits, at the project's rate) in the library. */
    juce::Result importSound (const juce::File& soundFile, juce::String& newId, juce::StringArray& remarks);
    juce::File soundFile (const juce::String& id) const     { return folder.getChildFile ("Sounds").getChildFile (id + ".flac"); }

    /** Stage 4g.2: the project's soundfonts (.sf2), in its folder "Soundfonts". A file that is brought in is copied
        there under its own name, in place of one of that name; the voices on the soundfont engine name it in slot 1. */
    juce::File soundfontsFolder() const                     { return folder.getChildFile ("Soundfonts"); }
    juce::Result importSoundfont (const juce::File& file);
    static bool looksLikeSoundfont (const juce::File& file) { return file.hasFileExtension ("sf2"); }

    /** Reads the snippet's source file again and puts its notes, or its sound, in the snippet's place. */
    juce::Result updateFromFile (const juce::String& id, juce::StringArray& remarks);
    juce::Result rename (const juce::String& id, const juce::String& newName);
    /** Stage 13b. A copy of the snippet as a snippet of its own, right after it in the library: its notes or its
        sound, the engines and instruments of its voices, musical time, and its proportion strip with its marks. The
        copy is called "<name> copy" (then "copy 2" ...) and has no file it could be updated from. */
    juce::Result duplicate (const juce::String& id, juce::String& newId);
    /** Takes the snippet out of the library; its files go to the project's Trash folder. */
    juce::Result remove (const juce::String& id);
    /** Puts the snippet at another place in the library's order. */
    void move (const juce::String& id, int newIndex);

    // --- Stage 4e.1: the project's slot table, the engine of every voice, new snippets ---

    /** The project's slot table ("the master table"): the standard one and the slots added for the open type. */
    const slots::Plan& getPlan() const                      { return plan; }
    juce::Result addSlot (int number, const juce::String& name, const juce::String& kind);
    juce::Result removeSlot (int number);

    // --- Stage 4e.7: the velocity each dynamic mark stands for ---

    const dynamics::Levels& getLevels() const               { return levels; }
    /** Another velocity for a mark of the table (pppp to ffff, "sfz" for the accents); kept in project.json. */
    juce::Result setLevel (const juce::String& mark, int velocity);
    juce::Result resetLevels();

    // --- Stage 4e.8: how the curves of an exported roll are written, as chosen last ---

    const transfer::ExportPlan& getExportPlan() const       { return exportPlan; }
    juce::Result setExportPlan (const transfer::ExportPlan&);

    // The engine of every voice travels in the roll (`Voice::engine`): `loadRoll` puts the kept ones in, `saveRoll`
    // keeps them with the snippet, and adds the names of new conTimbre voices to the list for the ePlayer.

    /** One voice of a new snippet. */
    struct NewVoice { juce::String name, clef; };
    /** Makes an empty note snippet with the project's slot table and these voices, every one on `engine`. */
    juce::Result newRoll (const juce::String& name, const std::vector<NewVoice>& voices, playing::VoiceEngine engine, juce::String& newId);
    /** Stage 9a: a roll joins the library as a new snippet of that name, with everything it holds (the copy an
        Edition command makes when its result is asked "as a new snippet"). */
    juce::Result addRoll (const juce::String& name, const Roll&, juce::String& newId);
    /** The clefs offered for a new voice, as bach names them. */
    static juce::StringArray clefs()
    {
        return { "G", "F", "FG", "FFGG", "FFG", "FGG", "FF", "GG", "G8va", "G8vb", "G15ma", "G15mb", "F8va", "F8vb", "F15ma", "F15mb",
                 "Soprano", "Mezzo", "Alto", "Tenor", "Barytone", "Percussion", "None" };
    }
    /** Reads the lines of the "New snippet" window: on every line a voice's name and, after a comma, its clef
        (in any case of letters; left out or not known: G). Empty lines are passed over. */
    static std::vector<NewVoice> voicesFromLines (const juce::String& text);

    juce::Result loadRoll (const juce::String& id, Roll& roll, juce::StringArray& remarks) const;
    juce::Result saveRoll (const juce::String& id, const Roll& roll);
    /** Stage 11e: whether that snippet is in musical time (SnippetInfo::musical). */
    juce::Result setMusicalTime (const juce::String& id, bool on);
    /** Stage 13a.2: the proportion strip of that snippet's roll, as ProportionStrip::toVar gives it (SnippetInfo::proportions). */
    juce::Result setProportions (const juce::String& id, const juce::var& strip);
    /** Stage 11e: that snippet was quantized from the snippet `fromId`, its linear original. */
    juce::Result setQuantizedFrom (const juce::String& id, const juce::String& fromId);

    /** Stage 3d: the project's build surface (one for now), kept in Surfaces/main.json. A project without one gets an empty one.
        Stage 13e: its linked containers come with what their snippets hold. */
    juce::Result loadSurface (Surface& surface) const;
    juce::Result saveSurface (const Surface& surface) const;
    juce::File surfaceFile() const                          { return folder.getChildFile ("Surfaces").getChildFile ("main.json"); }

    // --- Stage 13e: containers kept in the library ---
    // A container of the build surface that is kept in the library is a snippet of the kind "container". What it
    // holds (tracks and blocks, a surface of its own) is kept in Snippets/<id>.surface.json. Every block of it on
    // the build surface, or inside another container, is linked to it: the block's file names the snippet, and
    // what the block holds is fetched from here (`resolveLinks`). A container snippet can hold blocks of other
    // container snippets, but never, through however many of them, a block of itself.

    /** The inside of a container joins the library as a container snippet of that name ("name", then "name 2" ...
        when the name is taken). */
    juce::Result keepContainer (const juce::String& name, const Surface& inside, juce::String& newId);
    /** What a container snippet holds now, its own links brought up to date; null when there is no such snippet. */
    const Surface* containerOf (const juce::String& id) const;
    /** Other content for a container snippet. Refused when it would then hold a block of itself. The container
        snippets that hold a block of it follow (a block that showed all of it still does), and what changed is
        written. Nothing is written when the content is what it was. */
    juce::Result setContainer (const juce::String& id, const Surface& inside);
    /** Whether a block of the container snippet `inner` lies in the container snippet `outer` on any level, or the
        two are one: then `outer` cannot be put into `inner`. */
    bool containerHolds (const juce::String& outer, const juce::String& inner) const;
    /** For `Surface::resolveLinks`: the container snippets of this project. */
    Surface::KeptLookup keptLookup() const;
    /** The linked containers of a surface take what their snippets hold now. */
    void resolveLinks (Surface& surface) const             { surface.resolveLinks (keptLookup()); }
    /** In how many container snippets a block of that snippet (of any kind) lies. */
    int containersUsing (const juce::String& snippetId) const;
    juce::File containerFile (const juce::String& id) const { return folder.getChildFile ("Snippets").getChildFile (id + ".surface.json"); }

    // --- Stage 14a: renders ---
    // A render of the build surface (Render.h) is a snippet of notes like any other. Its notes remember where they
    // came from (`Note::source`); bach's file has no place for that, so it is kept in Snippets/<id>.sources.json,
    // written with the roll and read with it. The file counts the roll's notes: a roll file that was changed outside
    // Maket no longer fits it, and its notes then have no source.

    /** A render joins the library as a snippet of notes, with its proportion strip (`ProportionStrip::toVar`; void:
        none), in the folder "Renders" at the top of the list, which is made when it is not there. A name that is
        taken gets a number ("name 2"). */
    juce::Result addRender (const juce::String& name, const Roll&, const juce::var& strip, juce::String& newId, const render::Order* madeOf = nullptr);
    /** Stage 14b. What a render was made of, kept in the same file as where its notes came from; not `known` for a
        snippet that is no render, or a render of before this stage. */
    render::Order renderOrder (const juce::String& id) const;
    juce::Result setRenderOrder (const juce::String& id, const render::Order&) const;
    /** What `render::render` needs of this project: its snippets' rolls (read from the project's folder, each once),
        their names, the order of its instruments and its slot table. Valid as long as the project is. */
    render::Sources renderSources() const;
    /** The name of the folder renders are put in. */
    static juce::String rendersFolderName()                 { return "Renders"; }
    /** What stands in slot 1 of the placeholder note of a sound in a render: the name the sound has in the library
        and its file in the project's folder, as "rain - Sounds/1a2b3c4d.flac". */
    juce::String soundReference (const juce::String& id) const;
    juce::File sourcesFile (const juce::String& id) const   { return folder.getChildFile ("Snippets").getChildFile (id + ".sources.json"); }

    juce::File rollFile (const juce::String& id) const      { return folder.getChildFile ("Snippets").getChildFile (id + ".roll.txt"); }
    juce::File infoFile (const juce::String& id) const      { return folder.getChildFile ("Snippets").getChildFile (id + ".json"); }

    static constexpr double defaultSampleRate = 48000.0;
    static bool sampleRateAllowed (double rate)             { return juce::approximatelyEqual (rate, 48000.0) || juce::approximatelyEqual (rate, 96000.0); }

private:
    juce::Result writeProjectFile() const;
    void learnVoices (const Roll&, bool conTimbreToo = true);
    juce::Result writeInfo (const SnippetInfo&) const;
    juce::Result writeSources (const juce::String& id, const Roll&) const;     // stage 14a
    void readSources (const juce::String& id, Roll&) const;
    SnippetInfo* findMutable (const juce::String& id);
    juce::String newId() const;
    void measure (SnippetInfo&, const Roll&) const;

    juce::File folder;
    double sampleRate = defaultSampleRate, standardPitch = 442.0;
    std::vector<SnippetInfo> snippets;
    SnippetFolders folders;             // stage 13d.1
    // Stage 13e: what the container snippets hold, their links brought up to date, and the text of each as it
    // stands in its file.
    std::map<juce::String, Surface> containers;
    std::map<juce::String, juce::String> containerTexts;
    /** Every container snippet takes what the ones it holds blocks of hold now; those that changed by it are
        written. A link that would make a container hold itself is cut. */
    void resolveContainers();
    void measureContainer (SnippetInfo&) const;
    /** A snippet became shorter: its blocks inside the container snippets keep within it. */
    void fitContainers (const juce::String& snippetId, double length);
    juce::StringArray voices;
    struct OwnInstrument
    {
        juce::String name;
        slots::VoiceEngine engine = slots::VoiceEngine::synth;
        double level = noLevel;
        juce::String port;      // stage 8d, VSTi/MIDI
        int channel = 1;
        juce::String plugin, pluginFormat, pluginDescription;       // stage 8a, VSTi/MIDI
        juce::String pluginOf;                                      // stage 8a.1: the instrument whose plugin it plays through
        PlayPitch pitch;                                            // stage 8b.1 (`lead` only when `leadByHand`)
        bool leadByHand = false;
        std::vector<PlayRoute> routes;                              // stage 8c.1
        PlaySounds sounds;                                          // stage 8c.2
        PlayOpen open = openNotSet();                               // stage 15c, open engine (`voice` 0: not given yet)
        static PlayOpen openNotSet()                                { PlayOpen o; o.voice = 0; return o; }
    };
    /** Stage 15c: the voice number an instrument on the open engine sends: its own, or until it has one the first
        number no other has. */
    int openVoiceOf (const OwnInstrument&) const;
    /** What an instrument on VSTi/MIDI plays through, as one name: its port, or the plugin port of the plugin's owner. Empty: nothing yet. */
    juce::String throughOf (const OwnInstrument&) const;
    /** The instruments that played through `owner`'s plugin have none any more (the owner's plugin went). */
    void dropSharersOf (const juce::String& owner);
    std::vector<OwnInstrument> ownInstruments;      // stage 7a: those that are not on conTimbre
    OwnInstrument* ownInstrument (const juce::String& name, slots::VoiceEngine engine);
    juce::StringArray byPitchNames;                 // stage 7e: the conTimbre instruments addressed by pitch
    juce::String playerHost;                        // stage 7e: the ePlayer's address (empty and 0: none yet)
    int playerPort = 0;
    juce::StringArray byHand;                       // stage 7b: `levelKey`-like marks of the instruments set by hand
    static juce::String handKey (const juce::String& name, slots::VoiceEngine engine)   { return slots::engineId (engine) + "|" + name.trim(); }
    void markByHand (const juce::String& name, slots::VoiceEngine engine)               { byHand.addIfNotAlreadyThere (handKey (name, engine)); }
    int usesOf (const juce::String& name, slots::VoiceEngine engine) const;             // voices in all snippets
    bool dropUnused();                              // takes away what Maket made itself and nothing uses; true when the list changed
    bool someUnread = false;                        // a snippet's notes could not be read: its instruments are not known, nothing is dropped
    void placeVoice (const juce::String& name);     // a conTimbre name that is new: at the end of the list, or on the number it had before
    std::map<juce::String, int> formerNumbers;      // stage 7b: the numbers of the conTimbre instruments that went (kept with the project)
    slots::Plan plan;
    dynamics::Levels levels;
    transfer::ExportPlan exportPlan;
    transfer::ImportPlan lastImportPlan;
    std::vector<transfer::ImportPlan> importPresets;
};

/** Stage 4e.1: writes the header's entry for a value per voice (clefs, voicenames, midichannels) from the voices
    themselves, in the place of the entry the file had, or as a new entry. */
void writeVoiceEntries (Roll&);

} // namespace maket
