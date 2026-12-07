// SlotEditTests.cpp — stage 4e.3: what a voice shows of its slots, typed slots
// (a text, a message), the program names, the keys of the slots.

#include <JuceHeader.h>

#include "TestReport.h"
#include "../Source/Model/SlotEdit.h"
#include "../Source/Model/Bindings.h"
#include "../Source/Model/Settings.h"
#include "../Source/Formats/BachRoll.h"

using namespace testreport;
using maket::Roll;
using maket::NoteRef;
using maket::playing::VoiceEngine;
namespace slots = maket::slots;

namespace
{
    /** Three voices with the project's table: "Flute" on conTimbre, "Pad" on the synth, "Keys" on VSTi/MIDI; two notes each. */
    Roll threeEngines()
    {
        Roll roll;
        maket::HeaderEntry table;
        table.name = "slotinfo";
        roll.header.push_back (table);
        roll.slotInfo = slots::Plan().slotInfo();
        const VoiceEngine engines[] = { VoiceEngine::conTimbre, VoiceEngine::synth, VoiceEngine::midi };
        const char* const names[] = { "Flute", "Pad", "Keys" };
        for (int v = 0; v < 3; ++v)
        {
            maket::Voice voice;
            voice.name = names[v];
            voice.clef = "G";
            voice.engine = slots::engineId (engines[v]);
            for (int c = 0; c < 2; ++c)
            {
                maket::Chord chord;
                chord.onset = 1000.0 * c;
                maket::Note note;
                note.cents = 6000.0 + 100.0 * v;
                note.duration = 500.0;
                chord.notes.push_back (note);
                voice.chords.push_back (std::move (chord));
            }
            roll.voices.push_back (std::move (voice));
        }
        return roll;
    }

    juce::String numbersOf (const std::vector<slots::Shown>& shown)
    {
        juce::StringArray all;
        for (const auto& s : shown) all.add (juce::String (s.number));
        return all.joinIntoString (" ");
    }

    const maket::Note& noteOf (const Roll& roll, int voice, int chord)  { return roll.voices[(size_t) voice].chords[(size_t) chord].notes[0]; }

    juce::String slotNumbersOf (const maket::Note& n)
    {
        juce::StringArray all;
        for (const auto& s : n.slots) all.add (juce::String (s.number));
        return all.joinIntoString (" ");
    }
}

void testSlotEdit (const juce::File& work, const juce::File& temp)
{
    line ("## 24. Slots: what a voice shows, texts and messages (stage 4e.3)");
    line();
    line ("| Check | Passed |");
    line ("| --- | --- |");

    const slots::Plan plan;

    // --- What a voice shows ---
    {
        const Roll roll = threeEngines();
        const auto flute = slots::shownSlots (roll, 0, plan), pad = slots::shownSlots (roll, 1, plan), keysVoice = slots::shownSlots (roll, 2, plan);
        bool ok = numbersOf (flute) == "1 2 3 4 20 21 22 23 24" && numbersOf (pad) == "1 2 3 4 5 6 20 21 22 23 24"
                  && numbersOf (keysVoice) == "1 2 3 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20 21 22 23 24 25 26 27 28 29 30";
        ok = ok && flute[0].label == "program" && flute[0].kind == "text" && flute[3].label == "messages" && flute[3].kind == "llll"
                && pad[2].label == "waveshape" && keysVoice[1].label == "CC1" && keysVoice[2].label == "CC11"
                && slots::shownSlot (roll, 0, plan, 21).label == "lyrics" && slots::shownSlot (roll, 0, plan, 7).number == 0
                && slots::shownSlots (roll, 9, plan).empty();
        // A roll with its own table: every slot it defines, under its own name.
        Roll own;
        juce::StringArray remarks;
        const auto file = temp.getChildFile ("Roll view 2").getChildFile ("roll txt").getChildFile ("Mixed_roll_example_01h.txt");
        ok = ok && maket::readBachRollFile (file, own, remarks).wasOk() && ! slots::follows (own, plan);
        if (ok)
        {
            const auto first = slots::shownSlot (own, 11, plan, 1), fixed = slots::shownSlot (own, 11, plan, 29);
            ok = first.number == 1 && first.kind == "text" && first.label == own.slot (1)->name && first.label != "program"
                 && fixed.number == 29 && fixed.label == own.slot (29)->name
                 && slots::shownSlots (own, 0, plan).size() == slots::shownSlots (own, 11, plan).size();
        }
        checkRow (ok, "With the project's table a voice shows the slots of its engine under that engine's names (conTimbre 1 to 4, the synth 1 to 6, VSTi/MIDI its CCs and lanes, "
                      "all of them 20 to 24); a roll that still has its own table shows every slot of that table under its own name");
    }
    {
        const Roll roll = threeEngines();
        bool ok = slots::neighbourSlot (roll, 0, plan, 4, 1) == 20 && slots::neighbourSlot (roll, 0, plan, 24, 1) == 1
                  && slots::neighbourSlot (roll, 0, plan, 1, -1) == 24 && slots::neighbourSlot (roll, 0, plan, 20, -1) == 4
                  && slots::neighbourSlot (roll, 0, plan, 7, 1) == 20 && slots::neighbourSlot (roll, 0, plan, 7, -1) == 4
                  && slots::neighbourSlot (roll, 1, plan, 4, 1) == 5 && slots::neighbourSlot (roll, 9, plan, 1, 1) == 0;
        checkRow (ok, "The next and the previous slot go through the slots the voice shows, and round at the ends");
    }

    // --- A text ---
    {
        Roll roll = threeEngines();
        roll.voices[0].chords[1].notes[0].flags = maket::flagLocked;
        bool changed = false;
        bool ok = slots::setContent (roll, { { 0, 0, 0 }, { 0, 1, 0 } }, 1, "text", "  sul ponticello  ", changed).wasOk() && changed
                  && slots::contentText (noteOf (roll, 0, 0), 1, "text") == "sul ponticello" && noteOf (roll, 0, 0).slots[0].content.size() == 1
                  && noteOf (roll, 0, 1).slots.empty();                                           // the locked note
        ok = ok && slots::setContent (roll, { { 0, 0, 0 } }, 1, "text", "sul ponticello", changed).wasOk() && ! changed;
        // In the order of the numbers, whatever the order of typing.
        ok = ok && slots::setContent (roll, { { 0, 0, 0 } }, 24, "text", "ask the player", changed).wasOk() && changed
                && slots::setContent (roll, { { 0, 0, 0 } }, 4, "llll", "detune 12", changed).wasOk() && slotNumbersOf (noteOf (roll, 0, 0)) == "1 4 24"
                && slots::holds (noteOf (roll, 0, 0), 4) && ! slots::holds (noteOf (roll, 0, 0), 2);
        // Written to a bach roll and read back: the text is one word to bach, in quotes.
        const auto file = work.getChildFile ("typed slots 4e3.txt");
        Roll back;
        juce::StringArray remarks;
        ok = ok && maket::writeBachRollFile (file, roll).wasOk() && file.loadFileAsString().contains ("\"sul ponticello\"")
                && maket::readBachRollFile (file, back, remarks).wasOk() && slots::contentText (noteOf (back, 0, 0), 1, "text") == "sul ponticello"
                && slots::contentText (noteOf (back, 0, 0), 24, "text") == "ask the player" && maket::writeBachRollText (back) == maket::writeBachRollText (roll);
        // An empty text takes the slot away.
        ok = ok && slots::setContent (roll, { { 0, 0, 0 } }, 1, "text", "   ", changed).wasOk() && changed && slotNumbersOf (noteOf (roll, 0, 0)) == "4 24"
                && slots::contentText (noteOf (roll, 0, 0), 1, "text").isEmpty()
                && slots::setContent (roll, { { 0, 0, 0 } }, 1, "text", "", changed).wasOk() && ! changed
                && slots::setContent (roll, { { 0, 0, 0 } }, 31, "text", "x", changed).failed();
        checkRow (ok, "A typed text goes into the slot of the notes given, as one text (bach writes it in quotes), in the order of the slot numbers; "
                      "a locked note is passed over; an empty text empties the slot; written to a bach roll and read back it is the same");
    }

    // --- A message ---
    {
        Roll roll = threeEngines();
        bool changed = false;
        bool ok = slots::setContent (roll, { { 0, 0, 0 } }, 4, "llll", "[ detune 12 ] loud 0.5", changed).wasOk() && changed
                  && noteOf (roll, 0, 0).slots[0].content.size() == 3 && noteOf (roll, 0, 0).slots[0].content[0].isList()
                  && slots::contentText (noteOf (roll, 0, 0), 4, "llll") == "[ detune 12 ] loud 0.5";
        const auto before = maket::writeBachRollText (roll);
        const auto wrong = slots::setContent (roll, { { 0, 0, 0 } }, 4, "llll", "[ detune 12", changed);
        ok = ok && wrong.failed() && wrong.getErrorMessage().isNotEmpty() && ! changed && maket::writeBachRollText (roll) == before;
        ok = ok && slots::isTyped ("text") && slots::isTyped ("llll") && ! slots::isTyped ("function") && slots::isTyped ("dynamics") && ! slots::isTyped ("articulations");      // (dynamics are typed from stage 4e.6 on)
        checkRow (ok, "A typed message is read as bach's llll (words, numbers, lists in square brackets) and shown again as bach writes it; "
                      "text that cannot be read is refused with the reason and changes nothing");
    }

    // --- Program names ---
    {
        Roll roll = threeEngines();
        bool changed = false;
        slots::setContent (roll, { { 0, 0, 0 } }, 1, "text", "ordinario", changed);
        slots::setContent (roll, { { 0, 1, 0 } }, 1, "text", "flutter-tongue", changed);
        slots::setContent (roll, { { 1, 0, 0 } }, 1, "text", "saw", changed);              // a synth voice: not a program
        roll.voices[2].engine = slots::engineId (VoiceEngine::conTimbre);
        slots::setContent (roll, { { 2, 0, 0 }, { 2, 1, 0 } }, 1, "text", "ordinario", changed);
        juce::StringArray flute, all, none;
        slots::gatherPrograms (roll, "Flute", flute);
        slots::gatherPrograms (roll, "", all);
        slots::gatherPrograms (roll, "Pad", none);
        const bool ok = flute.joinIntoString ("|") == "ordinario|flutter-tongue" && all.size() == 2 && none.isEmpty();
        checkRow (ok, "The program names offered in slot 1 of a conTimbre voice are the texts of that slot in the notes of the voice of that name, each once; "
                      "the texts of a synth voice are not among them");
    }

    // --- The keys ---
    {
        const maket::Bindings bindings (work.getChildFile ("keys of 4e3.json"));
        juce::String keysOfSlots;
        for (int n = 1; n <= 30; ++n)
        {
            const auto key = bindings.get ("slot.open." + juce::String (n)).toText();
            keysOfSlots << (key.isEmpty() ? juce::String ("-") : key);
        }
        bool ok = keysOfSlots == "TMVOPIWXCBNYUJK----DLRHA------"
                  && bindings.get ("slot.next").toText() == "shift+tab" && bindings.get ("slot.previous").toText() == "alt+shift+tab"
                  && bindings.get ("transport.loop").isEmpty();
        // No key of a slot is another command's; a key that is taken is refused for a slot, a free one is accepted.
        for (int n = 1; ok && n <= 30; ++n)
        {
            const auto id = "slot.open." + juce::String (n);
            if (! bindings.get (id).isEmpty()) ok = bindings.clashes (id, bindings.get (id)).isEmpty();
        }
        maket::Bindings changedKeys (work.getChildFile ("keys of 4e3 changed.json"));
        ok = ok && changedKeys.set ("slot.open.16", maket::KeyChord::fromText ("T")).failed()
                && changedKeys.set ("slot.open.16", maket::KeyChord::fromText ("Q")).wasOk() && changedKeys.get ("slot.open.16").toText() == "Q"
                && changedKeys.set ("slot.open.17", maket::KeyChord::fromText ("Q")).failed();
        checkRow (ok, "Every slot has a key of its own under Keys and mouse: by default T M V O for the slots 1 to 4, P I for 5 and 6, W X C B N Y U J K for the lanes 7 to 15, "
                      "D L R H A for 20 to 24; a key that is taken is refused. The loop has no key any more (L is the lyrics'): it is set in the ruler and with its button");
    }

    // --- The settings ---
    {
        maket::Settings settings (work.getChildFile ("settings of 4e3.json"));
        bool ok = settings.isOn ("showSlotText") && settings.getInt ("slotTextSize") == 11
                  && settings.set ("slotTextSize", "14").wasOk() && settings.getInt ("slotTextSize") == 14 && settings.set ("slotTextSize", "big").failed();
        checkRow (ok, "Two settings for the text of slot 1 beside the notes: shown or not (on), and the size of its letters (11 points)");
    }

    line();
}
