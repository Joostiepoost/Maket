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
#include <vector>

#include "Roll.h"
#include "Surface.h"

namespace maket
{

struct SnippetInfo
{
    juce::String id;                // eight hex digits, never changed
    juce::String kind = "notes";    // notes; audio from 3c; curve from step 11
    juce::String name;
    juce::String sourcePath;        // the file it was imported from, for "update from file"; may be empty
    juce::int64 sourceModified = 0; // that file's time of change when it was read, ms
    juce::String added;             // ISO date and time
    bool edited = false;            // stage 4a: its notes were changed in Maket since they were read from its file (stored)

    // Read from the notes or the sound when the project is opened, not stored:
    int voices = 0, notes = 0;
    double length = 0.0;            // ms
    int channels = 0;               // audio: one or two
    double sourceRate = 0.0;        // audio: the rate of the file it came from (stored)

    std::vector<float> overview;    // audio: pairs of lowest and highest value, for the small picture (stored)

    bool isAudio() const            { return kind == "audio"; }
};

class Project
{
public:
    /** Makes a new project in `folder` (made if it is not there; refused if it already holds a project). */
    static juce::Result create (const juce::File& folder, double sampleRate, double standardPitch, Project& result);
    /** Opens the project in `folder`. What is odd but readable is put in `remarks`. */
    static juce::Result open (const juce::File& folder, Project& result, juce::StringArray& remarks);
    static bool isProject (const juce::File& folder);

    bool isOpen() const                 { return folder != juce::File(); }
    const juce::File& getFolder() const { return folder; }
    juce::String getName() const        { return folder.getFileName(); }

    double getSampleRate() const        { return sampleRate; }
    double getStandardPitch() const     { return standardPitch; }
    juce::Result setStandardPitch (double hz);

    const std::vector<SnippetInfo>& getSnippets() const     { return snippets; }

    /** Stage 3e: the project's voices for the conTimbre ePlayer, a stopgap until the instruments of step 7.
        A voice's place in this list is its number for the ePlayer: the voice on line k plays on the voice that is
        NAMED "voice" + k in the ePlayer's orchestra (the ePlayer goes by that name, not by the order of the voices
        in the orchestra; found at stage 1f.3). An empty line is a number that is passed over. Every roll of the
        project, in the library and on the build surface, plays by this list ("one project, one orchestra",
        decided by Joost on 29 Nov 2026). The list grows by itself: the first roll that comes into the project
        gives its voices in their order (so they keep the numbers they have in that roll), every later roll
        adds the names of its conTimbre voices that are not there yet at the end. */
    const juce::StringArray& getVoices() const              { return voices; }
    juce::Result setVoices (const juce::StringArray& names);
    /** The ePlayer's number of the voice of that name (from 1), or 0 when the list does not have it. */
    int voiceNumber (const juce::String& name) const;
    /** What `learnVoices` does to a list, apart from any project (for the checks). */
    static void addVoicesOf (const Roll&, juce::StringArray& list);
    const SnippetInfo* find (const juce::String& id) const;

    /** Reads a bach.roll text file and puts it in the library as a note snippet; the file itself is not touched. */
    juce::Result importRoll (const juce::File& bachFile, juce::String& newId, juce::StringArray& remarks);
    /** Stage 3c: reads a sound file and puts a copy without loss (FLAC, 24 bits, at the project's rate) in the library. */
    juce::Result importSound (const juce::File& soundFile, juce::String& newId, juce::StringArray& remarks);
    juce::File soundFile (const juce::String& id) const     { return folder.getChildFile ("Sounds").getChildFile (id + ".flac"); }

    /** Reads the snippet's source file again and puts its notes, or its sound, in the snippet's place. */
    juce::Result updateFromFile (const juce::String& id, juce::StringArray& remarks);
    juce::Result rename (const juce::String& id, const juce::String& newName);
    /** Takes the snippet out of the library; its files go to the project's Trash folder. */
    juce::Result remove (const juce::String& id);
    /** Puts the snippet at another place in the library's order. */
    void move (const juce::String& id, int newIndex);

    juce::Result loadRoll (const juce::String& id, Roll& roll, juce::StringArray& remarks) const;
    juce::Result saveRoll (const juce::String& id, const Roll& roll);

    /** Stage 3d: the project's build surface (one for now), kept in Surfaces/main.json. A project without one gets an empty one. */
    juce::Result loadSurface (Surface& surface) const;
    juce::Result saveSurface (const Surface& surface) const;
    juce::File surfaceFile() const                          { return folder.getChildFile ("Surfaces").getChildFile ("main.json"); }

    juce::File rollFile (const juce::String& id) const      { return folder.getChildFile ("Snippets").getChildFile (id + ".roll.txt"); }
    juce::File infoFile (const juce::String& id) const      { return folder.getChildFile ("Snippets").getChildFile (id + ".json"); }

    static constexpr double defaultSampleRate = 48000.0;
    static bool sampleRateAllowed (double rate)             { return juce::approximatelyEqual (rate, 48000.0) || juce::approximatelyEqual (rate, 96000.0); }

private:
    juce::Result writeProjectFile() const;
    void learnVoices (const Roll&);
    juce::Result writeInfo (const SnippetInfo&) const;
    SnippetInfo* findMutable (const juce::String& id);
    juce::String newId() const;
    void measure (SnippetInfo&, const Roll&) const;

    juce::File folder;
    double sampleRate = defaultSampleRate, standardPitch = 442.0;
    std::vector<SnippetInfo> snippets;
    juce::StringArray voices;
};

} // namespace maket
