// MidiFile.cpp — see MidiFile.h.

#include "MidiFile.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>

#include "BachRoll.h"
#include "../Model/CurveEdit.h"
#include "../Model/VoiceEdit.h"

namespace maket::midifile
{

namespace
{
    juce::String plain (double x)
    {
        const double whole = std::round (x);
        return std::abs (x - whole) < 1.0e-9 ? juce::String ((juce::int64) whole) : juce::String (x, 3).trimCharactersAtEnd ("0").trimCharactersAtEnd (".");
    }

    juce::String channelsInWords (int first, int count)
    {
        const int last = juce::jmin (16, first + count - 1);
        return count <= 1 || last == first ? "channel " + juce::String (first) : "channels " + juce::String (first) + " to " + juce::String (last);
    }

    double thousandth (double ms)       { return std::round (ms * 1000.0) / 1000.0; }

    /** Leaves out the points that lie on the line between their neighbours, by `tolerance` in height. */
    void thin (const std::vector<curves::Point>& all, size_t from, size_t to, double tolerance, std::vector<bool>& keep)
    {
        if (to <= from + 1) return;
        const auto& a = all[from];
        const auto& b = all[to];
        double worst = 0.0;
        size_t at = from;
        for (size_t i = from + 1; i < to; ++i)
        {
            const double span = b.x - a.x;
            const double onLine = span > 0.0 ? a.y + (b.y - a.y) * (all[i].x - a.x) / span : a.y;
            const double off = std::abs (all[i].y - onLine);
            if (off > worst) { worst = off; at = i; }
        }
        if (worst <= tolerance) return;
        keep[at] = true;
        thin (all, from, at, tolerance, keep);
        thin (all, at, to, tolerance, keep);
    }
}

bool looksLikeMidiFile (const juce::File& file)
{
    if (file.hasFileExtension ("mid;midi;smf")) return true;
    if (! file.existsAsFile() || file.hasFileExtension ("txt;llll")) return false;
    juce::FileInputStream in (file);
    char head[4] = { 0, 0, 0, 0 };
    return in.openedOk() && in.read (head, 4) == 4 && head[0] == 'M' && head[1] == 'T' && head[2] == 'h' && head[3] == 'd';
}

juce::String pattern()      { return "*.mid;*.midi;*.smf"; }

// --- Writing ----------------------------------------------------------------------------

juce::String VoiceWay::inWords() const
{
    if (! written) return "not written" + (reason.isNotEmpty() ? " (" + reason + ")" : juce::String());
    const auto& p = as.pitch;
    juce::String how;
    switch (p.way)
    {
        case PlayPitch::oneChannel:     how = channelsInWords (as.channel, 1) + ", a bend before each note (range " + plain (p.bendRange) + ")"; break;
        case PlayPitch::fixedChannels:  how = channelsInWords (as.channel, p.numChannels()) + ", fixed at " + midi::deviationsText (p.deviations) + " cents"; break;
        case PlayPitch::fromLane:       how = channelsInWords (as.channel, 1) + ", the bend written in slot " + juce::String (p.lane); break;
        case PlayPitch::perDeviation:   how = channelsInWords (as.channel, p.numChannels()) + (p.mpe ? ", by MPE" : ", a bend for each deviation") + " (range " + plain (p.bendRange) + ")"; break;
        default:                        how = channelsInWords (as.channel, 1) + ", every note on its key"; break;
    }
    return (ofInstrument ? juce::String ("as its instrument does: ") : juce::String()) + how;
}

bool needsBend (const Voice& voice)
{
    for (const auto& chord : voice.chords)
        for (const auto& note : chord.notes)
        {
            if (! note.breakpoints.empty()) return true;
            const double off = note.cents - 100.0 * std::round (note.cents / 100.0);
            if (std::abs (off) >= 0.5) return true;
        }
    return false;
}

WritePlan planFor (const Roll& roll, const std::vector<playing::VoiceEngine>& engines, const midi::Destinations& byInstrument)
{
    using playing::VoiceEngine;
    WritePlan plan;
    plan.voices.resize (roll.voices.size());
    std::vector<bool> taken (18, false);
    taken[10] = true;       // the drums of General MIDI: no row of the rule goes over it

    // The voices on VSTi/MIDI first: their channels are their instruments'.
    std::vector<size_t> byRule;
    for (size_t v = 0; v < roll.voices.size(); ++v)
    {
        const auto& voice = roll.voices[v];
        auto& way = plan.voices[v];
        const auto engine = v < engines.size() ? engines[v] : VoiceEngine::synth;
        if (voice.numNotes() == 0)              { way.written = false; way.reason = "it has no notes"; continue; }
        if (engine == VoiceEngine::silent)      { way.written = false; way.reason = "a silent voice"; continue; }
        const auto found = engine == VoiceEngine::midi ? byInstrument.find (voice.playsOn()) : byInstrument.end();
        if (found == byInstrument.end()) { byRule.push_back (v); continue; }
        way.ofInstrument = true;
        way.as = found->second;
        way.as.channel = juce::jlimit (1, 16, way.as.channel);
        for (int c = way.firstChannel(); c < way.firstChannel() + way.numChannels() && c <= 16; ++c) taken[(size_t) c] = true;
    }

    // The others: a row of four channels with a bend for each deviation, or one channel when no note needs a bend.
    bool shared = false;
    int around = 1;
    for (size_t v : byRule)
    {
        auto& way = plan.voices[v];
        const bool bends = needsBend (roll.voices[v]);
        const int need = bends ? 4 : 1;
        int start = 0;
        for (int s = 1; s + need - 1 <= 16 && start == 0; ++s)
        {
            bool free = true;
            for (int c = s; c < s + need; ++c) free = free && ! taken[(size_t) c];
            if (free) start = s;
        }
        if (start == 0)
        {
            // No row is free any more: the rows begin again from the first channel.
            shared = true;
            if (around + need - 1 > 16) around = 1;
            if (around <= 10 && around + need - 1 >= 10) around = 11;
            start = around;
            around += need;
        }
        else
            for (int c = start; c < start + need; ++c) taken[(size_t) c] = true;
        way.as = midi::Destination();
        way.as.channel = start;
        way.as.pitch.way = bends ? PlayPitch::perDeviation : PlayPitch::nearestKey;
        way.as.pitch.channels = 4;
        way.as.pitch.bendRange = 2.0;
        way.as.pitch.sendBendRange = true;
        way.as.pitch.mpe = false;
        way.as.pitch.lead = 0.0;
    }
    if (shared)
        plan.remarks.add ("There are more voices than free channels, so some voices share channels. A program that gives every track an instrument of its own plays the file right; "
                          "one that reads all tracks into a single instrument lets the bends of such voices disturb each other.");
    return plan;
}

juce::String Written::summary() const
{
    juce::String text = juce::String (tracks) + (tracks == 1 ? " track, " : " tracks, ") + juce::String (notes) + (notes == 1 ? " note, " : " notes, ")
                        + juce::String (lengthMs / 1000.0, 1) + " s";
    if (markers > 0) text << ", " << markers << (markers == 1 ? " marker" : " markers");
    text << ".";
    if (dialsLeftOut > 0)
        text << " " << dialsLeftOut << (dialsLeftOut == 1 ? " curve that goes" : " curves that go") << " to a dial of a plugin " << (dialsLeftOut == 1 ? "is" : "are")
             << " not in the file: a MIDI file has no place for them.";
    if (notesWithRemark > 0)
        text << " " << notesWithRemark << (notesWithRemark == 1 ? " note" : " notes") << " could not be written with the exact pitch (the same notes bear a mark in the roll).";
    if (namesUnknown > 0)
        text << " " << namesUnknown << (namesUnknown == 1 ? " note has" : " notes have") << " a name in slot 1 that is not in the instrument's list: nothing is sent for it.";
    return text;
}

juce::Result write (const Roll& roll, const std::vector<playing::VoiceEngine>& engines, const WritePlan& plan, juce::OutputStream& out, Written* factsOut)
{
    using playing::VoiceEngine;
    juce::ignoreUnused (engines);
    if (plan.voices.size() != roll.voices.size()) return juce::Result::fail ("The plan of the MIDI file does not fit the roll's voices.");
    if (plan.tempo < 10.0 || plan.tempo > 1000.0) return juce::Result::fail ("The tempo of a MIDI file lies between 10 and 1000 quarter notes a minute.");
    if (plan.ticksPerQuarter < 24 || plan.ticksPerQuarter > 32767) return juce::Result::fail ("The ticks of a quarter note lie between 24 and 32767.");

    // The roll as its instruments play it: every voice that is written becomes a voice on MIDI whose "port" is its track.
    Roll playing = roll;
    std::vector<VoiceEngine> as (roll.voices.size(), VoiceEngine::silent);
    const auto portOf = [] (size_t v) { return "track " + juce::String ((int) v); };
    for (size_t v = 0; v < playing.voices.size(); ++v)
    {
        auto& voice = playing.voices[v];
        if (! plan.whatPlays)
        {
            const int clear = ~(flagMuted | flagSolo);
            voice.flags &= clear;
            for (auto& chord : voice.chords)
            {
                chord.flags &= clear;
                for (auto& note : chord.notes) note.flags &= clear;
            }
        }
        const auto& way = plan.voices[v];
        if (! way.written) continue;
        voice.playPort = portOf (v);
        voice.playChannel = way.as.channel;
        voice.playPitch = way.as.pitch;
        voice.playRoutes = way.as.routes;
        voice.playSounds = way.as.sounds;
        as[v] = VoiceEngine::midi;
    }
    const auto prepared = playing::prepare (playing, as);
    const auto notes = midi::notesOf (prepared.midi);
    if (notes.empty())
        return juce::Result::fail (plan.whatPlays ? "Nothing would be in the file: no note of the roll plays (muted, or outside a solo), or no voice is written."
                                                  : "Nothing would be in the file: the roll has no notes in a voice that is written.");
    const auto setup = midi::setupOf (prepared.midi);
    const auto messages = midi::messagesForPass (notes, 0.0, std::numeric_limits<double>::max(), plan.controllerStep);

    // A MIDI file keeps its tempo as whole microseconds to the quarter note: the ticks are counted by that number, so
    // that the file's own tempo gives back the roll's milliseconds (90 is 666667 microseconds, not quite 90).
    const int microsecondsPerQuarter = juce::roundToInt (60000000.0 / plan.tempo);
    const double ticksPerMs = (double) plan.ticksPerQuarter * 1000.0 / (double) microsecondsPerQuarter;
    const auto tickOf = [ticksPerMs] (double ms) { return std::round (std::max (0.0, ms) * ticksPerMs); };

    // Notes that cannot be written as the roll has them. A name in slot 1 that sends nothing is told only for a voice
    // with an instrument's list: the other voices have none, and their names (a technique of conTimbre, a sound of
    // the synth) are no part of a MIDI file.
    Written facts;
    for (const auto& note : notes)
    {
        if (note.remark.isEmpty()) continue;
        if (! note.remark.startsWith ("slot 1:")) { ++facts.notesWithRemark; continue; }
        for (size_t v = 0; v < roll.voices.size(); ++v)
            if (note.port == portOf (v) && plan.voices[v].ofInstrument && ! plan.voices[v].as.sounds.list.empty()) ++facts.namesUnknown;
    }
    // Curves that go to a dial of a plugin: a MIDI file has no place for them (a track is no plugin, so none is made).
    for (size_t v = 0; v < roll.voices.size(); ++v)
        if (plan.voices[v].written)
            for (const auto& route : plan.voices[v].as.routes)
                if (route.kind == PlayRoute::dial)
                    for (const auto& chord : roll.voices[v].chords)
                        for (const auto& note : chord.notes)
                            if (! curves::pointsOf (note, route.slot).empty()) ++facts.dialsLeftOut;

    juce::MidiFile file;
    file.setTicksPerQuarterNote (plan.ticksPerQuarter);

    // The first track: the name, the tempo, the bar (4/4, so that a notation program has one), the markers.
    {
        juce::MidiMessageSequence first;
        if (plan.title.isNotEmpty()) first.addEvent (juce::MidiMessage::textMetaEvent (3, plan.title), 0.0);
        first.addEvent (juce::MidiMessage::tempoMetaEvent (microsecondsPerQuarter), 0.0);
        first.addEvent (juce::MidiMessage::timeSignatureMetaEvent (4, 4), 0.0);
        double last = 0.0;
        if (plan.markers)
            for (const auto& marker : roll.markers)
            {
                const auto name = marker.nameAsText().trim();
                const double tick = tickOf (marker.position);
                first.addEvent (juce::MidiMessage::textMetaEvent (6, name.isNotEmpty() ? name : juce::String ("marker")), tick);
                last = std::max (last, tick);
                ++facts.markers;
            }
        first.addEvent (juce::MidiMessage::endOfTrack(), last);
        file.addTrack (first);
    }

    for (size_t v = 0; v < roll.voices.size(); ++v)
    {
        if (! plan.voices[v].written) continue;
        const auto port = portOf (v);
        juce::MidiMessageSequence track;
        const auto name = roll.voices[v].name.trim();
        track.addEvent (juce::MidiMessage::textMetaEvent (3, name.isNotEmpty() ? name : "voice " + juce::String ((int) v + 1)), 0.0);
        int inTrack = 0, notesInTrack = 0;
        double last = 0.0;
        const auto take = [&] (const midi::TimedMidi& m)
        {
            if (m.port != port) return;
            if (m.isDial()) return;
            const double tick = tickOf (m.time);
            auto message = m.message;
            message.setTimeStamp (tick);
            track.addEvent (message);
            last = std::max (last, tick);
            facts.lengthMs = std::max (facts.lengthMs, m.time);
            ++inTrack;
        };
        for (const auto& m : setup) take (m);
        for (const auto& m : messages) take (m);
        for (const auto& note : notes)              // (the roll's notes: a key that slot 1 sends is a note-on too, but no note)
            if (note.port == port) ++notesInTrack;
        if (notesInTrack == 0) continue;            // (all its notes are muted: no track for it)
        track.addEvent (juce::MidiMessage::endOfTrack(), last);
        file.addTrack (track);
        ++facts.tracks;
        facts.notes += notesInTrack;
        facts.messages += inTrack;
    }
    if (facts.tracks == 0) return juce::Result::fail ("Nothing would be in the file: no note of a written voice plays.");
    if (! file.writeTo (out, 1)) return juce::Result::fail ("The MIDI file could not be written.");
    out.flush();
    if (factsOut != nullptr) *factsOut = facts;
    return juce::Result::ok();
}

juce::Result writeFile (const Roll& roll, const std::vector<playing::VoiceEngine>& engines, const WritePlan& plan, const juce::File& target, Written* facts)
{
    // Into memory first: a roll that cannot be written leaves a file that is there as it was.
    juce::MemoryOutputStream memory;
    const auto made = write (roll, engines, plan, memory, facts);
    if (made.failed()) return made;
    if (! target.getParentDirectory().createDirectory().wasOk()) return juce::Result::fail ("The folder " + target.getParentDirectory().getFullPathName() + " could not be made.");
    if (! target.replaceWithData (memory.getData(), memory.getDataSize())) return juce::Result::fail (target.getFullPathName() + " could not be written.");
    return juce::Result::ok();
}

// --- Reading ----------------------------------------------------------------------------

juce::String ReadFacts::remark (bool curvesAsked) const
{
    juce::StringArray lines;
    if (bends > 0)
        lines.add (juce::String (bends) + (bends == 1 ? " bend" : " bends") + " in the file " + (bends == 1 ? "was" : "were") + " not turned into microtones: every note stands on its key"
                   + (centsGiven ? " or on the cents of its channel." : "."));
    if (controllerValues > 0 && ! curvesAsked)
        lines.add ("The file has controllers 1 or 11; they were left out (the import window has a tick that brings them in as the curves of slots 2 and 3).");
    if (curves > 0)
        lines.add (juce::String (curves) + (curves == 1 ? " curve" : " curves") + " made of controllers 1 and 11 (slots 2 and 3).");
    if (notesWithoutEnd > 0)
        lines.add (juce::String (notesWithoutEnd) + (notesWithoutEnd == 1 ? " note has" : " notes have") + " no end in the file and got half a second.");
    return lines.joinIntoString (" ");
}

ReadOptions optionsOf (const transfer::ImportPlan* plan, const slots::Plan* table)
{
    ReadOptions options;
    options.table = table;
    if (plan == nullptr) return options;
    options.curves = plan->midiCurves;
    options.voicePerTrack = plan->midiPerTrack;
    if (plan->midiPerTrack) options.channelCents = midi::deviationsFromText (plan->midiCents);
    return options;
}

juce::Result read (juce::InputStream& in, Roll& roll, const ReadOptions& options, ReadFacts* factsOut)
{
    juce::MidiFile file;
    if (! file.readFrom (in, true)) return juce::Result::fail ("It is not a MIDI file Maket can read.");
    if (file.getNumTracks() == 0) return juce::Result::fail ("The MIDI file has no tracks.");
    file.convertTimestampTicksToSeconds();

    ReadFacts facts;
    facts.tracks = file.getNumTracks();

    Roll made;
    HeaderEntry table;
    table.name = "slotinfo";
    made.header.push_back (std::move (table));
    made.slotInfo = (options.table != nullptr ? *options.table : slots::Plan()).slotInfo();

    struct Raw { double on = 0.0, off = 0.0, cents = 6000.0; int key = 60, velocity = 100, channel = 1; };
    using Stream = std::vector<std::pair<double, int>>;             // ms, value
    juce::StringArray namesUsed;

    for (int t = 0; t < file.getNumTracks(); ++t)
    {
        const auto* track = file.getTrack (t);
        if (track == nullptr) continue;
        juce::String trackName;
        std::map<int, std::vector<Raw>> notesOf;                    // by channel
        std::map<int, Stream> level, colour;                        // controller 1, controller 11, by channel

        for (int i = 0; i < track->getNumEvents(); ++i)
        {
            const auto* event = track->getEventPointer (i);
            const auto& m = event->message;
            const double ms = thousandth (m.getTimeStamp() * 1000.0);
            if (m.isNoteOn())
            {
                Raw raw;
                raw.on = ms;
                raw.key = m.getNoteNumber();
                raw.channel = m.getChannel();
                raw.cents = 100.0 * raw.key;
                raw.velocity = juce::jlimit (1, 127, (int) m.getVelocity());
                if (event->noteOffObject != nullptr) raw.off = thousandth (event->noteOffObject->message.getTimeStamp() * 1000.0);
                else { raw.off = ms + 500.0; ++facts.notesWithoutEnd; }
                notesOf[m.getChannel()].push_back (raw);
            }
            else if (m.isTrackNameEvent())                          { if (trackName.isEmpty()) trackName = m.getTextFromTextMetaEvent().trim(); }
            else if (m.isTextMetaEvent() && (m.getMetaEventType() == 6 || m.getMetaEventType() == 7))
            {
                Marker marker;
                marker.position = ms;
                const auto name = m.getTextFromTextMetaEvent().trim();
                if (name.isNotEmpty()) marker.names.items.push_back (Llll::makeSymbol (name));
                made.markers.push_back (std::move (marker));
            }
            else if (m.isPitchWheel())                              ++facts.bends;
            else if (m.isController() && (m.getControllerNumber() == 1 || m.getControllerNumber() == 11))
            {
                ++facts.controllerValues;
                (m.getControllerNumber() == 1 ? level : colour)[m.getChannel()].push_back ({ ms, m.getControllerValue() });
            }
        }

        if (notesOf.empty()) continue;
        // The voices of the track: one for each channel, or one for all of them (the channels then may stand for cents).
        struct Group { juce::String suffix; std::vector<Raw> notes; };
        std::vector<Group> groups;
        if (options.voicePerTrack)
        {
            Group all;
            for (auto& entry : notesOf)
                for (auto raw : entry.second)
                {
                    if (! options.channelCents.empty()) raw.cents += options.channelCents[(size_t) (raw.channel - 1) % options.channelCents.size()];
                    all.notes.push_back (raw);
                }
            groups.push_back (std::move (all));
        }
        else
            for (auto& entry : notesOf)
                groups.push_back ({ notesOf.size() > 1 ? " ch " + juce::String (entry.first) : juce::String(), entry.second });

        for (auto& group : groups)
        {
            auto& raws = group.notes;
            std::stable_sort (raws.begin(), raws.end(), [] (const Raw& a, const Raw& b) { return a.on < b.on || (! (b.on < a.on) && a.cents < b.cents); });

            Voice voice;
            auto name = (trackName.isNotEmpty() ? trackName : "track " + juce::String (t + 1)) + group.suffix;
            if (namesUsed.contains (name))
            {
                int n = 2;
                while (namesUsed.contains (name + " (" + juce::String (n) + ")")) ++n;
                name << " (" << n << ")";
            }
            namesUsed.add (name);
            voice.name = name;
            voice.midiChannel = slots::channelOf (playing::VoiceEngine::synth);       // (ScAst's code for the engine, not the file's channel)

            std::vector<int> channelOfNote;         // in the order the notes are made
            for (const auto& raw : raws)
            {
                Note note;
                note.cents = raw.cents;
                note.duration = std::max (1.0, thousandth (raw.off - raw.on));
                note.velocity = raw.velocity;
                if (voice.chords.empty() || voice.chords.back().onset < raw.on || raw.on < voice.chords.back().onset)
                {
                    Chord chord;
                    chord.onset = raw.on;
                    voice.chords.push_back (std::move (chord));
                }
                voice.chords.back().notes.push_back (std::move (note));
                channelOfNote.push_back (raw.channel);
                ++facts.notes;
                facts.lengthMs = std::max (facts.lengthMs, raw.off);
            }
            voice.clef = voices::autoClef (voice);
            made.voices.push_back (std::move (voice));
            const int index = (int) made.voices.size() - 1;

            if (! options.curves) continue;
            // A controller is a line of a whole channel; the roll keeps a curve per note: each note gets the part of
            // its channel's line that lies under it, beginning at the value that held when it began.
            const auto curveFrom = [&] (const std::map<int, Stream>& streams, int slot)
            {
                if (streams.empty()) return;
                size_t count = 0;
                for (auto& chord : made.voices[(size_t) index].chords)
                    for (auto& note : chord.notes)
                    {
                        const auto found = streams.find (channelOfNote[count++]);
                        if (found == streams.end() || found->second.empty()) continue;
                        const auto& stream = found->second;
                        const double from = chord.onset, to = chord.onset + note.duration;
                        const auto frame = curves::frameOf (made, slot, note.duration);
                        if (! frame.isCurve) return;
                        int before = -1;
                        std::vector<curves::Point> points;
                        for (const auto& value : stream)
                        {
                            if (value.first <= from) { before = value.second; continue; }
                            if (value.first >= to) break;
                            if (points.empty() && before >= 0) points.push_back ({ 0.0, before / 127.0, 0.0 });
                            if (points.empty()) points.push_back ({ 0.0, value.second / 127.0, 0.0 });
                            points.push_back ({ value.first - from, value.second / 127.0, 0.0 });
                        }
                        if (points.empty())
                        {
                            if (before < 0) continue;               // nothing was said before the note or under it
                            points.push_back ({ 0.0, before / 127.0, 0.0 });
                        }
                        points.push_back ({ note.duration, points.back().y, 0.0 });
                        std::vector<bool> keep (points.size(), false);
                        keep.front() = keep.back() = true;
                        thin (points, 0, points.size() - 1, 1.01 / 127.0, keep);      // (to one step of the controller)
                        std::vector<curves::Point> kept;
                        for (size_t p = 0; p < points.size(); ++p)
                            if (keep[p])
                                kept.push_back ({ frame.fromMs (points[p].x, note.duration), frame.yLow + points[p].y * (frame.yHigh - frame.yLow), 0.0 });
                        curves::setPoints (note, slot, kept);
                        ++facts.curves;
                    }
            };
            curveFrom (level, 2);
            curveFrom (colour, 3);
        }
    }

    if (made.voices.empty()) return juce::Result::fail ("The MIDI file has no notes.");
    std::stable_sort (made.markers.begin(), made.markers.end(), [] (const Marker& a, const Marker& b) { return a.position < b.position; });
    facts.voices = (int) made.voices.size();
    facts.centsGiven = options.voicePerTrack && ! options.channelCents.empty();
    facts.markers = (int) made.markers.size();
    voices::syncHeader (made);
    roll = std::move (made);
    if (factsOut != nullptr) *factsOut = facts;
    return juce::Result::ok();
}

juce::Result readFile (const juce::File& file, Roll& roll, juce::StringArray& remarks, const ReadOptions& options, ReadFacts* factsOut)
{
    if (! file.existsAsFile()) return juce::Result::fail ("There is no file " + file.getFullPathName() + ".");
    juce::FileInputStream in (file);
    if (! in.openedOk()) return juce::Result::fail (file.getFileName() + " could not be opened.");
    ReadFacts facts;
    const auto done = read (in, roll, options, &facts);
    if (done.failed()) return juce::Result::fail (file.getFileName() + ": " + done.getErrorMessage());
    const auto told = facts.remark (options.curves);
    if (told.isNotEmpty()) remarks.add (file.getFileNameWithoutExtension() + ": " + told);
    if (factsOut != nullptr) *factsOut = facts;
    return juce::Result::ok();
}

} // namespace maket::midifile

namespace maket
{

juce::Result readRollFile (const juce::File& file, Roll& roll, juce::StringArray& remarks, const midifile::ReadOptions& forMidi)
{
    return midifile::looksLikeMidiFile (file) ? midifile::readFile (file, roll, remarks, forMidi) : readBachRollFile (file, roll, remarks);
}

} // namespace maket
