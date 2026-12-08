// VoiceEditTests.cpp — stage 4f.1: changing the voices of a roll.

#include <JuceHeader.h>

#include "TestReport.h"
#include "../Source/Model/VoiceEdit.h"
#include "../Source/Notation/Staves.h"
#include "../Source/Formats/BachRoll.h"

using namespace testreport;
using maket::Roll;
namespace voices = maket::voices;

namespace
{
    bool same (double a, double b)      { return std::abs (a - b) < 1.0e-9; }

    Roll fourVoices()
    {
        Roll roll;
        const char* const names[] = { "Fl", "Ob", "Vl", "Vc" };
        const char* const clefs[] = { "G", "G", "G", "F" };
        for (int v = 0; v < 4; ++v)
        {
            maket::Voice voice;
            voice.name = names[v];
            voice.clef = clefs[v];
            voice.midiChannel = v == 3 ? 5 : 1;
            voice.engine = v == 3 ? "synth" : "conTimbre";
            maket::Chord chord;
            chord.onset = 100.0 * v;
            maket::Note note;
            note.cents = v == 3 ? 4300.0 : 7200.0;
            note.duration = 500.0;
            chord.notes.push_back (note);
            voice.chords.push_back (chord);
            roll.voices.push_back (voice);
        }
        voices::syncHeader (roll);
        return roll;
    }

    juce::String namesOf (const Roll& roll)
    {
        juce::StringArray names;
        for (const auto& voice : roll.voices) names.add (voice.name);
        return names.joinIntoString (" ");
    }

    juce::String header (const Roll& roll, const char* name)
    {
        const auto* entry = roll.headerEntry (name);
        if (entry == nullptr) return "none";
        juce::StringArray words;
        for (size_t i = 1; i < entry->content.items.size(); ++i)
            words.add (entry->content.items[i].isNumber() ? juce::String (juce::roundToInt (entry->content.items[i].value)) : entry->content.items[i].text);
        return words.joinIntoString (" ");
    }

    juce::String partsOf (const Roll& roll)
    {
        juce::StringArray words;
        for (int count : voices::parts (roll)) words.add (juce::String (count));
        return words.joinIntoString (" ");
    }
}

void testVoiceEdit (const juce::File& work)
{
    line ("## 31. Voices: insert, delete, move, ensembles, clefs, names, spacing (stage 4f.1)");
    line();
    line ("| Check | Passed |");
    line ("| --- | --- |");

    {
        Roll roll = fourVoices();
        const int after = voices::insertBeside (roll, 3, true);
        const int before = voices::insertBeside (roll, 0, false);
        bool ok = after == 4 && before == 0 && namesOf (roll) == "voice 6 Fl Ob Vl Vc voice 5" && roll.voices[5].clef == "F" && roll.voices[5].engine == "synth"
                  && roll.voices[5].midiChannel == 5 && roll.voices[5].chords.empty() && roll.voices[0].clef == "G"
                  && header (roll, "clefs") == "G G G G F F" && header (roll, "voicenames") == namesOf (roll) && header (roll, "midichannels") == "1 1 1 1 5 5";
        int removed = 0;
        ok = ok && voices::deleteVoice (roll, 0, removed).wasOk() && removed == 1 && voices::deleteVoice (roll, 4, removed).wasOk() && namesOf (roll) == "Fl Ob Vl Vc"
                && header (roll, "voicenames") == "Fl Ob Vl Vc";
        roll.voices[1].flags |= maket::flagLocked;
        ok = ok && voices::deleteVoice (roll, 1, removed).failed() && removed == 0 && roll.voices.size() == 4;
        Roll one = fourVoices();
        one.voices.resize (1);
        voices::syncHeader (one);
        ok = ok && voices::deleteVoice (one, 0, removed).failed() && one.voices.size() == 1;
        checkRow (ok, "A voice is inserted before or after another, empty, with that one's clef and engine and a name of its own; a voice is deleted with its notes; "
                      "the header's lists of clefs, names and channels follow; a locked voice and the last voice of a roll stay");
    }

    {
        Roll roll = fourVoices();
        bool ok = voices::moveVoice (roll, 2, -1) == 1 && namesOf (roll) == "Fl Vl Ob Vc" && voices::moveVoice (roll, 1, -1) == 0 && voices::moveVoice (roll, 0, -1) == -1
                  && voices::moveVoice (roll, 0, 1) == 1 && voices::moveVoice (roll, 3, 1) == -1 && namesOf (roll) == "Fl Vl Ob Vc"
                  && roll.voices[1].chords.size() == 1 && roll.voices[1].engine == "conTimbre" && header (roll, "voicenames") == "Fl Vl Ob Vc";
        checkRow (ok, "Move Voice Up and Down change the order of the voices, with their notes and engines; the top voice cannot go up, the bottom one not down");
    }

    {
        Roll roll = fourVoices();
        bool ok = partsOf (roll) == "1 1 1 1" && header (roll, "numparts") == "none";
        ok = ok && voices::joinWithNext (roll, 0).wasOk() && partsOf (roll) == "2 1 1" && header (roll, "numparts") == "2 1 1";
        roll.voices[2].clef = "Alto";
        ok = ok && voices::joinWithNext (roll, 1).wasOk() && partsOf (roll) == "3 1" && roll.voices[2].clef == "G";     // one clef for an ensemble
        const auto layout = maket::notation::layoutVoices (roll);
        ok = ok && layout.voices[0].ownsStaves && ! layout.voices[1].ownsStaves && ! layout.voices[2].ownsStaves && layout.voices[3].ownsStaves
                && layout.voices[2].partIndex == 2 && same (layout.voices[2].offset, layout.voices[0].offset);
        // An ensemble moves, is inserted beside and is deleted as one.
        int first = 0, last = 0, removed = 0;
        voices::ensembleOf (roll, 1, first, last);
        ok = ok && first == 0 && last == 2 && voices::moveVoice (roll, 1, 1) == 2 && namesOf (roll) == "Vc Fl Ob Vl" && partsOf (roll) == "1 3"
                && voices::insertBeside (roll, 2, false) == 1 && partsOf (roll) == "1 1 3" && voices::insertBeside (roll, 3, true) == 5 && partsOf (roll) == "1 1 3 1"
                && voices::joinWithNext (roll, 5).failed();
        ok = ok && voices::breakEnsemble (roll, 3).wasOk() && partsOf (roll) == "1 1 1 1 1 1" && voices::breakEnsemble (roll, 3).failed();
        ok = ok && voices::joinWithNext (roll, 2).wasOk() && voices::deleteVoice (roll, 3, removed).wasOk() && removed == 2 && namesOf (roll) == "Vc voice 5 Vl voice 6";
        checkRow (ok, "Voices are joined to an ensemble on one set of staves (the header's numparts) and parted again; the parts take the clef of the first; an ensemble "
                      "moves and is deleted as one, and a new voice comes beside it, not between its parts");
    }

    {
        Roll roll = fourVoices();
        bool ok = voices::setClef (roll, 3, "Tenor").wasOk() && roll.voices[3].clef == "Tenor" && header (roll, "clefs") == "G G G Tenor" && voices::setClef (roll, 3, "H").failed()
                  && voices::setClef (roll, 3, "Auto").wasOk() && roll.voices[3].clef == "F" && voices::setClef (roll, 0, "Auto").wasOk() && roll.voices[0].clef == "G";
        roll.voices[0].chords[0].notes[0].cents = 3600.0;
        maket::Chord high = roll.voices[0].chords[0];
        high.notes[0].cents = 8400.0;
        roll.voices[0].chords.push_back (high);
        ok = ok && voices::setClef (roll, 0, "Auto").wasOk() && roll.voices[0].clef == "FG" && voices::clefNames().size() == 23 && voices::clefNames().contains ("FFGG");
        ok = ok && voices::setName (roll, 1, "  Oboe d'amore ").wasOk() && roll.voices[1].name == "Oboe d'amore" && header (roll, "voicenames").contains ("Oboe") && voices::setName (roll, 1, " ").failed();
        checkRow (ok, "A voice gets any of bach's 23 clefs; Auto works one out from its notes (G, F, or both when they go far both ways); a voice is renamed, an empty name refused");

        // The space before and after a voice, as the layout reads it.
        const auto before = maket::notation::layoutVoices (roll);
        voices::changeSpacing (roll, 2, false, 10.0);
        const auto wider = maket::notation::layoutVoices (roll);
        ok = same (wider.voices[1].offset, before.voices[1].offset) && same (wider.voices[2].offset, before.voices[2].offset + 10.0) && same (wider.voices[3].offset, before.voices[3].offset + 10.0);
        voices::changeSpacing (roll, 2, true, 6.0);
        const auto after = maket::notation::layoutVoices (roll);
        ok = ok && same (after.voices[2].offset, wider.voices[2].offset) && same (after.voices[3].offset, wider.voices[3].offset + 6.0);
        voices::changeSpacing (roll, 2, false, -1000.0);
        ok = ok && same (voices::spacing (roll)[2], 0.0) && voices::spacing (roll).size() == 5;
        // And it all comes back from a file.
        Roll back;
        juce::StringArray remarks;
        const auto file = work.getChildFile ("voices 4f1.txt");
        voices::joinWithNext (roll, 0);
        ok = ok && maket::writeBachRollFile (file, roll).wasOk() && maket::readBachRollFile (file, back, remarks).wasOk() && namesOf (back) == namesOf (roll)
                && voices::parts (back) == voices::parts (roll) && voices::spacing (back) == voices::spacing (roll) && back.voices[3].clef == roll.voices[3].clef;
        checkRow (ok, "The space before a voice moves it and all voices under it; the space after it moves the voices under it only; a space never goes under 0; "
                      "written to a bach roll file and read back, names, clefs, ensembles and spaces are as they were");
    }

    line();
}
