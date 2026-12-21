// RollFiles.cpp — see RollFiles.h.

#include "RollFiles.h"

#include "BachRoll.h"

namespace maket
{

RollFileKind kindOfRollFile (const juce::File& file)
{
    if (midifile::looksLikeMidiFile (file)) return RollFileKind::midiFile;
    if (openmusic::looksLikeInstance (file)) return RollFileKind::openMusic;
    if (spear::looksLikeAnalysis (file)) return RollFileKind::spear;
    if (musicxml::looksLikeMusicXml (file)) return RollFileKind::musicXml;
    return RollFileKind::bachText;
}

juce::String inWords (RollFileKind kind)
{
    return kind == RollFileKind::midiFile ? "a MIDI file" : kind == RollFileKind::openMusic ? "an OpenMusic instance" : kind == RollFileKind::spear ? "a SPEAR analysis"
         : kind == RollFileKind::musicXml ? "a MusicXML file" : "a bach.roll text";
}

juce::String rollFilePattern()
{
    return "*.txt;*.llll;" + midifile::pattern() + ";" + openmusic::pattern() + ";" + spear::pattern() + ";" + musicxml::pattern();
}

RollFileOptions rollFileOptionsOf (const transfer::ImportPlan* plan, const slots::Plan* table, double standardPitch)
{
    RollFileOptions options;
    options.midi = midifile::optionsOf (plan, table);
    options.openMusic.table = table;
    options.spear.table = table;
    options.musicXml.table = table;
    if (standardPitch > 0.0) options.spear.standardPitch = standardPitch;
    if (plan != nullptr)
    {
        options.spear.way = spear::wayNamed (plan->spearWay);
        options.spear.glides = plan->spearGlides;
        options.spear.shortestMs = plan->spearShortest;
        options.spear.softestDb = plan->spearSoftest;
        options.spear.mostNotes = plan->spearMost;
        options.spear.chordStepMs = plan->spearStep;
        options.spear.voices = plan->spearVoices;
    }
    return options;
}

juce::Result readRollFile (const juce::File& file, Roll& roll, juce::StringArray& remarks, const RollFileOptions& options)
{
    switch (kindOfRollFile (file))
    {
        case RollFileKind::midiFile:    return midifile::readFile (file, roll, remarks, options.midi);
        case RollFileKind::openMusic:   return openmusic::readFile (file, roll, remarks, options.openMusic);
        case RollFileKind::spear:       return spear::readFile (file, roll, remarks, options.spear);
        case RollFileKind::musicXml:    return musicxml::readFile (file, roll, remarks, options.musicXml);
        case RollFileKind::bachText:    break;
    }
    return readBachRollFile (file, roll, remarks);
}

/** (Declared in MidiFile.h since stage 10a: the same door with the choices for MIDI files alone.) */
juce::Result readRollFile (const juce::File& file, Roll& roll, juce::StringArray& remarks, const midifile::ReadOptions& forMidi)
{
    RollFileOptions options;
    options.midi = forMidi;
    options.openMusic.table = forMidi.table;
    options.spear.table = forMidi.table;
    options.musicXml.table = forMidi.table;
    return readRollFile (file, roll, remarks, options);
}

} // namespace maket
