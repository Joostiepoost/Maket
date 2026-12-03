// SurfaceNotes.cpp — see SurfaceNotes.h.

#include "SurfaceNotes.h"
#include "../Model/SlotPlan.h"
#include <algorithm>

namespace maket
{

SurfaceRoll rollOfNoteBlocks (const std::vector<NoteBlock>& blocks, const juce::StringArray& voiceTable)
{
    SurfaceRoll result;
    const int tableSize = voiceTable.size();
    for (const auto& name : voiceTable)
    {
        Voice v;
        v.name = name;
        result.roll.voices.push_back (std::move (v));
        result.engines.push_back (playing::VoiceEngine::conTimbre);
    }
    Voice synthVoice;
    synthVoice.name = "synth";
    result.roll.voices.push_back (std::move (synthVoice));
    result.engines.push_back (playing::VoiceEngine::synth);

    const int clearMask = ~(flagMuted | flagSolo);
    for (const auto& block : blocks)
    {
        if (block.roll == nullptr || block.length <= 0.0) continue;
        // Which engine each voice plays on is decided on the whole roll, not on the part.
        const auto engines = block.engines.size() == block.roll->voices.size() ? block.engines : playing::defaultEngines (*block.roll);
        // Mute and solo within the snippet; then its part.
        auto part = playing::excerpt (playing::audible (*block.roll), block.offset, block.offset + block.length);
        playing::toEngineUnits (part);      // stage 4e.1: every snippet has its own slot table; the surface's roll has none
        const double shift = block.start - block.offset;
        for (auto marker : part.markers)
        {
            marker.position += shift;
            result.roll.markers.push_back (std::move (marker));
        }

        for (size_t v = 0; v < part.voices.size() && v < engines.size(); ++v)
        {
            const auto& voice = part.voices[v];
            if (voice.chords.empty() || ! slots::sounds (engines[v])) continue;     // (soundfont, VSTi/MIDI, open: no engine yet)
            int target = tableSize;                                 // the synth's voice
            if (engines[v] == playing::VoiceEngine::conTimbre)
            {
                target = voiceTable.indexOf (voice.name.trim());
                if (target < 0) { result.unknownVoices.addIfNotAlreadyThere (voice.name.trim()); continue; }
            }
            auto& out = result.roll.voices[(size_t) target].chords;
            for (auto chord : voice.chords)
            {
                chord.onset += shift;
                chord.flags &= clearMask;       // what is left is what plays: no flag may silence another snippet's notes
                for (auto& note : chord.notes) note.flags &= clearMask;
                (target == tableSize ? result.synthNotes : result.conTimbreNotes) += (int) chord.notes.size();
                out.push_back (std::move (chord));
            }
        }
    }
    std::stable_sort (result.roll.markers.begin(), result.roll.markers.end(), [] (const Marker& a, const Marker& b) { return a.position < b.position; });
    for (auto& voice : result.roll.voices)
        std::stable_sort (voice.chords.begin(), voice.chords.end(), [] (const Chord& a, const Chord& b) { return a.onset < b.onset; });
    return result;
}

} // namespace maket
