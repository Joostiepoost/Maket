// RollFiles.h — every kind of file a roll can be read from, behind one door.
//
// Stage 10a brought MIDI files beside bach.roll texts, stages 10b and 10c
// OpenMusic instances and SPEAR analyses. The library, the import window, a
// project's "update from file" and File > Open all read through here, so
// that each of them takes every kind. Stage 11d: MusicXML files, plain and
// compressed, as MuseScore and Dorico write them.

#pragma once

#include <juce_core/juce_core.h>

#include "MidiFile.h"
#include "MusicXml.h"
#include "OpenMusic.h"
#include "Spear.h"
#include "../Model/Roll.h"
#include "../Model/RollImport.h"
#include "../Model/SlotPlan.h"

namespace maket
{

enum class RollFileKind { bachText, midiFile, openMusic, spear, musicXml };

/** What kind of file it is, by its ending and by how it begins. Anything else counts as a bach.roll text. */
RollFileKind kindOfRollFile (const juce::File&);
/** "a MIDI file", "an OpenMusic instance", "a SPEAR analysis", "a MusicXML file", "a bach.roll text". */
juce::String inWords (RollFileKind);
/** The endings of all of them, for a file window: "*.txt;*.llll;*.mid;*.midi;*.smf;*.omi;*.sdif;*.musicxml;*.mxl;*.xml". */
juce::String rollFilePattern();

struct RollFileOptions
{
    midifile::ReadOptions midi;
    openmusic::ReadOptions openMusic;
    spear::Options spear;
    musicxml::ReadOptions musicXml;
};

/** What the choices of an import say about each kind (null: nothing), with the project's slot table and standard pitch. */
RollFileOptions rollFileOptionsOf (const transfer::ImportPlan*, const slots::Plan* table, double standardPitch);

juce::Result readRollFile (const juce::File&, Roll&, juce::StringArray& remarks, const RollFileOptions&);

} // namespace maket
