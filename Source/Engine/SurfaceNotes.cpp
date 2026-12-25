// SurfaceNotes.cpp — see SurfaceNotes.h.

#include "SurfaceNotes.h"
#include "../Model/SlotPlan.h"
#include <algorithm>

namespace maket
{

juce::String levelKey (playing::VoiceEngine engine, const juce::String& voiceName)
{
    return juce::String (engine == playing::VoiceEngine::soundfont ? "soundfont" : "synth") + "|" + voiceName.trim();
}

SurfaceRoll rollOfNoteBlocks (const std::vector<NoteBlock>& blocks, const juce::StringArray& voiceTable, const InstrumentLevels& levels,
                              const juce::StringArray& byPitch, const midi::Destinations& midiOut, const openEngine::Destinations& openOut)
{
    SurfaceRoll result;
    const int tableSize = voiceTable.size();
    for (const auto& name : voiceTable)
    {
        Voice v;
        v.name = name;
        v.playByPitch = name.isNotEmpty() && byPitch.contains (name);      // stage 7e
        result.roll.voices.push_back (std::move (v));
        result.engines.push_back (playing::VoiceEngine::conTimbre);
    }
    Voice synthVoice;
    synthVoice.name = "synth";
    result.roll.voices.push_back (std::move (synthVoice));
    result.engines.push_back (playing::VoiceEngine::synth);
    Voice fontVoice;                                // stage 4g.2
    fontVoice.name = "soundfont";
    result.roll.voices.push_back (std::move (fontVoice));
    result.engines.push_back (playing::VoiceEngine::soundfont);

    // Stage 8d: a voice for every MIDI port and channel in use, made when the first note for it comes.
    // Stage 8b.1: and for every way of getting the exact pitch there (two instruments on one port and channel may differ).
    std::vector<std::pair<midi::Destination, int>> midiVoices;
    const auto midiVoiceFor = [&result, &midiVoices] (const midi::Destination& to)
    {
        for (const auto& made : midiVoices)
            if (made.first == to) return made.second;
        Voice v;
        v.name = to.port + " ch " + juce::String (to.channel);
        v.playPort = to.port;
        v.playChannel = to.channel;
        v.playPitch = to.pitch;
        v.playRoutes = to.routes;       // stage 8c.1
        v.playSounds = to.sounds;       // stage 8c.2
        result.roll.voices.push_back (std::move (v));
        result.engines.push_back (playing::VoiceEngine::midi);
        midiVoices.push_back ({ to, (int) result.roll.voices.size() - 1 });
        return midiVoices.back().second;
    };

    // Stage 15c: a voice for every address in use on the open engine (with its voice number, channel and delay).
    std::vector<std::pair<PlayOpen, int>> openVoices;
    const auto openVoiceFor = [&result, &openVoices] (const PlayOpen& to, const juce::String& instrument)
    {
        for (const auto& made : openVoices)
            if (made.first == to) return made.second;
        Voice v;
        v.name = instrument;
        v.playOpen = to;
        result.roll.voices.push_back (std::move (v));
        result.engines.push_back (playing::VoiceEngine::open);
        openVoices.push_back ({ to, (int) result.roll.voices.size() - 1 });
        return openVoices.back().second;
    };

    const int clearMask = ~(flagMuted | flagSolo);
    for (const auto& block : blocks)
    {
        if (block.roll == nullptr || block.length <= 0.0) continue;
        // Which engine each voice plays on is decided on the whole roll, not on the part.
        const auto engines = block.engines.size() == block.roll->voices.size() ? block.engines : playing::defaultEngines (*block.roll);
        // Mute and solo within the snippet; then its part.
        // Stage 4e.1: every snippet has its own slot table; the surface's roll has none. Stage 4g.2: voice by voice
        // (the synth's slot 3 is its waveshape, no gain), and every note of the synth and of a soundfont gets its
        // sound written out here, within its snippet: on the surface they share one voice with other snippets' notes.
        auto whole = playing::audible (*block.roll);
        // Stage 13c: the whole roll at the block's scale first, so that the part is cut in the time it plays in
        // (a note cut at the part's start catches up in its usual time, however slow the block).
        const double scale = block.scale > 0.0 ? block.scale : 1.0;
        playing::stretchTime (whole, scale);
        playing::markOpenCurves (whole, engines);       // stage 15c: while the snippet's table is still whole
        playing::toEngineUnits (whole, engines);
        playing::carrySounds (whole, engines, true);
        const double from = block.offset * scale;
        auto part = playing::excerpt (whole, from, from + block.length);
        const double shift = block.start - from;
        for (auto marker : part.markers)
        {
            marker.position += shift;
            result.roll.markers.push_back (std::move (marker));
        }

        for (size_t v = 0; v < part.voices.size() && v < engines.size(); ++v)
        {
            const auto& voice = part.voices[v];
            if (voice.chords.empty()) continue;
            if (engines[v] == playing::VoiceEngine::midi)
            {
                // Stage 8d: to the port and channel of its instrument.
                const auto to = midiOut.find (voice.playsOn());
                if (to == midiOut.end() || ! to->second.isSet()) { result.withoutPort.addIfNotAlreadyThere (voice.playsOn().isNotEmpty() ? voice.playsOn() : juce::String ("(a voice without a name)")); continue; }
                const int at = midiVoiceFor (to->second);
                for (auto chord : voice.chords)
                {
                    chord.onset += shift;
                    chord.flags &= clearMask;
                    for (auto& note : chord.notes) note.flags &= clearMask;
                    result.midiNotes += (int) chord.notes.size();
                    result.roll.voices[(size_t) at].chords.push_back (std::move (chord));
                }
                continue;
            }
            if (engines[v] == playing::VoiceEngine::open)
            {
                // Stage 15c: to the address of its instrument, as the snippet keeps the note.
                const auto to = openOut.find (voice.playsOn());
                if (to == openOut.end() || ! to->second.isSet()) { result.withoutAddress.addIfNotAlreadyThere (voice.playsOn().isNotEmpty() ? voice.playsOn() : juce::String ("(a voice without a name)")); continue; }
                const int at = openVoiceFor (to->second, to->first);
                for (auto chord : voice.chords)
                {
                    chord.onset += shift;
                    chord.flags &= clearMask;
                    for (auto& note : chord.notes) note.flags &= clearMask;
                    result.openNotes += (int) chord.notes.size();
                    result.roll.voices[(size_t) at].chords.push_back (std::move (chord));
                }
                continue;
            }
            if (! slots::sounds (engines[v])) continue;     // (silent)
            int target = engines[v] == playing::VoiceEngine::soundfont ? tableSize + 1 : tableSize;     // the soundfont's voice, the synth's voice
            if (engines[v] == playing::VoiceEngine::conTimbre)
            {
                target = voice.playsOn().isEmpty() ? -1 : voiceTable.indexOf (voice.playsOn());            // (stage 7b: by its instrument)    // (an empty line of the list is a number passed over, not a voice without a name)
                if (target < 0) { result.unknownVoices.addIfNotAlreadyThere (voice.name.trim()); continue; }
            }
            // Stage 7a: the level of the voice's instrument, for Maket's own sound.
            double level = Note::noPlayLevel;
            if (target >= tableSize && ! levels.empty())
                if (const auto found = levels.find (levelKey (engines[v], voice.playsOn())); found != levels.end()) level = found->second;
            auto& out = result.roll.voices[(size_t) target].chords;
            for (auto chord : voice.chords)
            {
                chord.onset += shift;
                chord.flags &= clearMask;       // what is left is what plays: no flag may silence another snippet's notes
                for (auto& note : chord.notes) { note.flags &= clearMask; note.playLevel = level; }
                (target >= tableSize ? result.synthNotes : result.conTimbreNotes) += (int) chord.notes.size();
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
