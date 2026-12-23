// Render.cpp — see Render.h.

#include "Render.h"
#include "Edition.h"
#include "../Engine/Playing.h"

#include <algorithm>
#include <cmath>
#include <map>

namespace maket::render
{

juce::String NoteSource::toText() const
{
    if (! isSet()) return {};
    juce::String text = block + "|" + snippet;
    if (voice >= 0) text << "|" << voice << "." << chord << "." << note;
    return text;
}

NoteSource NoteSource::fromText (const juce::String& text)
{
    NoteSource s;
    const auto parts = juce::StringArray::fromTokens (text, "|", "");
    if (parts.size() < 2) return s;
    s.block = parts[0];
    s.snippet = parts[1];
    if (parts.size() >= 3)
    {
        const auto place = juce::StringArray::fromTokens (parts[2], ".", "");
        if (place.size() == 3) { s.voice = place[0].getIntValue(); s.chord = place[1].getIntValue(); s.note = place[2].getIntValue(); }
    }
    return s;
}

const std::vector<double>& placeholderPitches()
{
    // The middle line of the staff, then the lines and spaces around it, so that sounds that cross stay apart.
    static const std::vector<double> pitches { 7100.0, 6700.0, 7400.0, 6400.0, 7700.0, 6900.0, 7200.0, 6500.0, 7900.0 };
    return pitches;
}

namespace
{
    const double tiny = 1.0e-6;

    /** A snippet's roll made ready once: what is audible in it, on the project's slot table, every note knowing
        its place. */
    struct Ready
    {
        std::shared_ptr<const Roll> audible;
        std::vector<playing::VoiceEngine> engines;
        std::map<juce::String, std::shared_ptr<const Roll>> stretched;      // by the scale as text
    };

    juce::String scaleKey (double scale)    { return juce::String (scale, 9); }

    /** The id of the block of the rendered level that a block of the flattened level belongs to. */
    juce::String topOf (const juce::String& flatId)
    {
        return flatId.contains ("/") ? flatId.upToFirstOccurrenceOf ("/", false, false) : flatId;
    }

    struct Staff
    {
        Voice voice;
        juce::String key;           // name, engine and instrument
        int rank = -1;              // in the project's list of instruments
        int order = 0;              // of first appearance
        bool sound = false;
        int track = 0;              // a sound's staff: its track
        std::vector<std::pair<double, double>> busy;    // a sound's staff: until when each pitch is taken (pitch, end)
    };

    Marker namedMarker (double position, const juce::String& name)
    {
        Marker m;
        m.position = position;
        m.names.items.push_back (Llll::makeSymbol (name));
        m.role = "none";
        return m;
    }
}

Rendered render (const Surface& level, const Request& request, const Sources& sources)
{
    Rendered out;
    const auto isNotes = [&sources] (const juce::String& id) { return sources.isNotes && sources.isNotes (id); };
    const bool hasRange = request.hasRange && request.to - request.from > tiny;

    // The level with the chosen blocks only, and without its containers.
    Surface chosen = level;
    if (! request.blocks.isEmpty())
        chosen.placements.erase (std::remove_if (chosen.placements.begin(), chosen.placements.end(),
                                                 [&request] (const Placement& p) { return ! request.blocks.contains (p.id); }),
                                 chosen.placements.end());
    bool anySolo = false;
    for (const auto& t : level.tracks) anySolo = anySolo || t.solo;
    const auto silenced = [&] (const Surface& on, const juce::String& trackId)
    {
        const int at = on.trackIndex (trackId);
        if (at < 0) return true;
        const auto& t = on.tracks[(size_t) at];
        return t.mute || (anySolo && ! t.solo);
    };

    if (hasRange) out.origin = request.from;
    else if (! request.blocks.isEmpty())
    {
        double first = std::numeric_limits<double>::max();
        for (const auto& p : chosen.placements) first = std::min (first, p.start);
        out.origin = chosen.placements.empty() ? 0.0 : first;
    }
    const double origin = out.origin;
    const auto flat = chosen.flattened (isNotes);

    std::vector<Staff> staves;
    std::map<juce::String, Ready> ready;
    juce::StringArray unread, refitted;
    int lostSlots = 0;

    const auto readyFor = [&] (const juce::String& snippetId) -> Ready*
    {
        if (const auto found = ready.find (snippetId); found != ready.end()) return found->second.audible != nullptr ? &found->second : nullptr;
        auto& made = ready[snippetId];
        const auto roll = sources.rollOf ? sources.rollOf (snippetId) : nullptr;
        if (roll == nullptr) { unread.addIfNotAlreadyThere (sources.nameOf ? sources.nameOf (snippetId) : snippetId); return nullptr; }
        Roll tagged = *roll;
        slots::nameEngines (tagged);            // (the engine of every voice, said or guessed, before anything is taken out)
        for (size_t v = 0; v < tagged.voices.size(); ++v)
            for (size_t c = 0; c < tagged.voices[v].chords.size(); ++c)
            {
                auto& chord = tagged.voices[v].chords[c];
                for (size_t n = 0; n < chord.notes.size(); ++n)
                {
                    NoteSource s;
                    s.block = "-";
                    s.snippet = snippetId;
                    s.voice = (int) v; s.chord = (int) c; s.note = (int) n;
                    chord.notes[n].source = s.toText();
                }
            }
        if (sources.plan != nullptr && ! slots::follows (tagged, *sources.plan))
        {
            lostSlots += slots::examine (tagged, *sources.plan).notesLosing;
            slots::apply (tagged, *sources.plan);
            refitted.addIfNotAlreadyThere (sources.nameOf ? sources.nameOf (snippetId) : snippetId);
        }
        made.engines = slots::enginesOf (tagged);
        made.audible = std::make_shared<const Roll> (playing::audible (tagged));
        return &made;
    };

    const auto staffFor = [&] (const Voice& from, playing::VoiceEngine engine) -> Staff&
    {
        const auto engineId = slots::engineId (engine);
        const auto key = from.name.trim() + "|" + engineId + "|" + from.playsOn();
        for (auto& s : staves)
            if (! s.sound && s.key == key) return s;
        Staff s;
        s.key = key;
        s.order = (int) staves.size();
        s.rank = sources.rank ? sources.rank (from.playsOn(), engineId) : -1;
        s.voice = from.withoutChords();
        s.voice.flags = 0;
        s.voice.name = from.name.trim();
        s.voice.engine = engineId;
        s.voice.playByPitch = false;
        s.voice.playPort.clear();
        s.voice.playChannel = 0;
        // A staff of that name is there already, for another instrument or engine: this one says which it is.
        for (const auto& other : staves)
            if (! other.sound && other.voice.name == s.voice.name)
            {
                const bool otherInstrument = other.voice.playsOn() != from.playsOn();
                if (s.voice.instrument.trim().isEmpty()) s.voice.instrument = from.playsOn();      // (it still plays on what it played on)
                s.voice.name << " (" << (otherInstrument ? from.playsOn() : slots::engineLabel (engine)) << ")";
                out.remarks.addIfNotAlreadyThere ("Voices called \"" + from.name.trim() + "\" play on different instruments or engines: each has a staff of its own.");
                break;
            }
        staves.push_back (std::move (s));
        return staves.back();
    };

    const auto soundStaffFor = [&] (int track) -> Staff&
    {
        for (auto& s : staves)
            if (s.sound && s.track == track) return s;
        Staff s;
        s.sound = true;
        s.track = track;
        s.order = (int) staves.size();
        s.voice.name = level.tracks[(size_t) track].name.trim() + " (sound)";
        s.voice.clef = "Percussion";
        s.voice.midiChannel = soundChannel;
        s.voice.engine = slots::engineId (playing::VoiceEngine::silent);
        staves.push_back (std::move (s));
        return staves.back();
    };

    const int clearMask = ~(flagMuted | flagSolo);
    for (const auto& p : flat.placements)
    {
        const auto topId = topOf (p.id);
        const auto* top = chosen.find (topId);
        if (top == nullptr || silenced (level, top->trackId)) continue;
        // The stretch of the level this block gives: its own, within the asked one.
        const double a = hasRange ? std::max (p.start, request.from) : p.start;
        const double b = hasRange ? std::min (p.end(), request.to) : p.end();
        if (b - a < tiny) continue;

        if (! isNotes (p.snippetId))
        {
            // A sound: a placeholder as long as what is heard of it, in the voice of its track.
            auto& staff = soundStaffFor (level.trackIndex (top->trackId));
            Note note;
            note.duration = b - a;
            note.cents = placeholderPitches().front();
            for (const double pitch : placeholderPitches())
            {
                bool taken = false;
                for (const auto& held : staff.busy) taken = taken || (std::abs (held.first - pitch) < 0.5 && held.second > a + tiny);
                if (! taken) { note.cents = pitch; break; }
            }
            staff.busy.push_back ({ note.cents, b });
            SlotValue name;
            name.number = 1;
            name.content.items.push_back (Llll::makeSymbol (sources.soundText ? sources.soundText (p.snippetId) : p.snippetId));
            note.slots.push_back (std::move (name));
            NoteSource s;
            s.block = p.id;
            s.snippet = p.snippetId;
            note.source = s.toText();
            Chord chord;
            chord.onset = a - origin;
            chord.notes.push_back (std::move (note));
            staff.voice.chords.push_back (std::move (chord));
            ++out.sounds;
            ++out.soundBlocks;
            continue;
        }

        auto* made = readyFor (p.snippetId);
        if (made == nullptr) continue;
        const double scale = p.scale > 0.0 ? p.scale : 1.0;
        std::shared_ptr<const Roll> roll = made->audible;
        if (std::abs (scale - 1.0) > 1.0e-12)
        {
            auto& kept = made->stretched[scaleKey (scale)];
            if (kept == nullptr)
            {
                Roll slow = *made->audible;
                playing::stretchTime (slow, scale);
                kept = std::make_shared<const Roll> (std::move (slow));
            }
            roll = kept;
        }
        // In the roll's own (stretched) time the block shows from `r0` to `r1`; `shift` brings that to the render.
        const double blockFrom = p.offset * scale;
        const double r0 = blockFrom + (a - p.start), r1 = blockFrom + (b - p.start);
        const double shift = p.start - blockFrom - origin;
        int given = 0;
        for (size_t v = 0; v < roll->voices.size() && v < made->engines.size(); ++v)
        {
            const auto& voice = roll->voices[v];
            Staff* staff = nullptr;
            for (const auto& chord : voice.chords)
            {
                if (chord.onset >= r1 - tiny) continue;
                Chord copy;
                bool any = false;
                for (const auto& note : chord.notes)
                {
                    if (chord.onset < r0 - tiny && chord.onset + note.duration <= r0 + tiny) continue;
                    if (! any) { copy = chord.withoutNotes(); any = true; }
                    Note piece = note;
                    bool wasCut = false;
                    double onset = chord.onset;
                    if (onset < r0 - tiny)
                    {
                        piece = edition::splitNote (*roll, piece, r0 - onset).second;
                        onset = r0;
                        wasCut = true;
                    }
                    if (onset + piece.duration > r1 + tiny)
                    {
                        piece = edition::splitNote (*roll, piece, r1 - onset).first;
                        wasCut = true;
                    }
                    if (wasCut) ++out.cut;
                    piece.flags &= clearMask;
                    piece.playLevel = Note::noPlayLevel;
                    piece.playElapsed = 0.0;
                    auto s = NoteSource::fromText (piece.source);
                    s.block = p.id;
                    piece.source = s.toText();
                    copy.notes.push_back (std::move (piece));
                }
                if (! any) continue;
                copy.onset = std::max (chord.onset, r0) + shift;
                copy.flags &= clearMask;
                if (staff == nullptr) staff = &staffFor (voice, made->engines[v]);
                given += (int) copy.notes.size();
                staff->voice.chords.push_back (std::move (copy));
            }
        }
        // The markers of the part, without the bars and tempi of a snippet in musical time.
        for (const auto& m : roll->markers)
        {
            if (m.position < r0 - tiny || m.position >= r1 - tiny) continue;
            if (m.role.isNotEmpty() && m.role != "none") continue;
            auto moved = m;
            moved.position = m.position + shift;
            out.roll.markers.push_back (std::move (moved));
        }
        out.notes += given;
        if (given > 0) ++out.noteBlocks;
    }

    // A marker with the name of every block of the level, where it begins.
    if (request.blockMarkers)
        for (const auto& p : chosen.placements)
        {
            if (p.mute || silenced (level, p.trackId)) continue;
            if (hasRange && (p.start < request.from - tiny || p.start >= request.to - tiny)) continue;
            const auto name = p.isContainer() ? p.name.trim() : sources.nameOf ? sources.nameOf (p.snippetId).trim() : juce::String();
            if (name.isNotEmpty()) out.roll.markers.push_back (namedMarker (p.start - origin, name));
        }
    std::stable_sort (out.roll.markers.begin(), out.roll.markers.end(), [] (const Marker& x, const Marker& y) { return x.position < y.position; });

    // The staves: the notes in the order of the project's instruments, then what the list does not have, then the sounds by track.
    std::stable_sort (staves.begin(), staves.end(), [] (const Staff& x, const Staff& y)
    {
        if (x.sound != y.sound) return y.sound;
        if (x.sound) return x.track < y.track;
        if ((x.rank < 0) != (y.rank < 0)) return y.rank < 0;
        if (x.rank != y.rank) return x.rank < y.rank;
        return x.order < y.order;
    });
    for (auto& s : staves)
    {
        std::stable_sort (s.voice.chords.begin(), s.voice.chords.end(), [] (const Chord& x, const Chord& y) { return x.onset < y.onset; });
        out.roll.voices.push_back (std::move (s.voice));
    }
    if (sources.plan != nullptr)
    {
        HeaderEntry table;
        table.name = "slotinfo";
        out.roll.header.push_back (std::move (table));
        out.roll.slotInfo = sources.plan->slotInfo();
    }
    out.length = out.roll.length();

    // The proportion strip, in the render's time.
    {
        const bool whole = request.blocks.isEmpty() && ! hasRange;
        const auto frame = level.frame();
        out.strip = level.strip;
        out.strip.marks.clear();
        out.strip.notesStart = out.strip.notesEnd = 0.0;
        out.strip.notesName.clear();
        const auto take = [&] (const juce::String& from, const juce::String& as)
        {
            for (auto mark : level.strip.marks)
                if (mark.frame == from) { mark.frame = as; out.strip.marks.push_back (std::move (mark)); }
        };
        out.strip.frame = "snippet";
        out.strip.surfaceLength = 0.0;
        out.strip.spanStart = out.strip.spanEnd = 0.0;
        if (whole)
        {
            // The whole level: its length and its marks are the render's; a span stays a span.
            out.strip.surfaceLength = level.wholeLength();
            take ("surface", "snippet");
            if (level.strip.spanEnd - level.strip.spanStart >= ProportionStrip::shortest)
            {
                out.strip.spanStart = level.strip.spanStart;
                out.strip.spanEnd = level.strip.spanEnd;
                if (frame.key != "span" && frame.key != "surface") { /* the block that is measured takes the span's place, below */ }
                else take ("span", "span");
            }
            if (frame.key == "span") out.strip.frame = "span";
            else if (frame.key != "surface")
            {
                out.strip.spanStart = frame.start;
                out.strip.spanEnd = frame.end();
                out.strip.frame = "span";
                take (frame.key, "span");
            }
        }
        else if (frame.isValid() && frame.start >= origin - 0.5 && frame.end() <= origin + out.length + 0.5)
        {
            // A part of the level: the frame that is measured comes along when it lies in what was rendered.
            out.strip.spanStart = std::max (0.0, frame.start - origin);
            out.strip.spanEnd = frame.end() - origin;
            out.strip.frame = "span";
            take (frame.key, "span");
        }
        else if (! level.strip.marksOf (frame.key).empty())
            out.remarks.add ("The proportion strip measures the whole render: what it measured on the surface does not lie in what was rendered, so its marks stayed behind.");
    }

    if (! unread.isEmpty()) out.remarks.add ("The notes of these snippets could not be read and are not in the render: " + unread.joinIntoString (", ") + ".");
    if (! refitted.isEmpty())
        out.remarks.add ("These snippets had a slot table of their own and were brought to the project's" + (lostSlots > 0 ? " (" + juce::String (lostSlots) + " slot contents did not fit it and were left out)" : juce::String()) + ": " + refitted.joinIntoString (", ") + ".");
    return out;
}

} // namespace maket::render
