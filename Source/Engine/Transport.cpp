// Transport.cpp — see Transport.h.

#include "Transport.h"
#include "SurfaceNotes.h"
#include "ConTimbre.h"
#include "Playing.h"

#include <algorithm>
#include <cmath>

namespace maket
{

Transport::Transport (OscScheduler& schedulerToUse, int tagToUse) : scheduler (schedulerToUse), tag (tagToUse) {}

Transport::~Transport()
{
    if (playing) stop();
}

void Transport::setRoll (const Roll& newRoll)
{
    if (playing) stop();
    roll = newRoll;
    engines = playing::defaultEngines (roll);
    preparedValid = false;
    rollSet = true;
    length = roll.length();
    started = stopped = 0.0;
}

void Transport::updateRoll (const Roll& newRoll)
{
    if (playing) stop();
    const auto enginesBefore = engines;
    const double startedBefore = started, stoppedBefore = stopped;
    const bool had = rollSet;
    setRoll (newRoll);
    if (! had) return;
    // Stage 4e.1: a voice that names its engine keeps it through the roll itself; what was set by hand for a voice
    // that names none stays as it was.
    if (enginesBefore.size() == roll.voices.size())
        for (size_t v = 0; v < engines.size(); ++v)
            if (roll.voices[v].engine.isEmpty()) engines[v] = enginesBefore[v];
    started = startedBefore;
    stopped = stoppedBefore;
}

void Transport::setLoop (double start, double end)
{
    loopFrom = std::max (0.0, std::min (start, end));
    loopTo = std::max (start, end);
}

Transport::Pass Transport::nextPass (const Pass* previous, double from, double clockStart) const
{
    Pass pass;
    pass.clockStart = clockStart;
    pass.firstNumber = previous != nullptr ? previous->firstNumber + previous->numbers : 1;
    pass.first = previous == nullptr;

    const bool round = loopOn && hasLoop() && (previous != nullptr || from < loopTo);
    if (previous == nullptr)
    {
        pass.rollFrom = from;
        pass.rollTo = round ? loopTo : std::numeric_limits<double>::max();
    }
    else
    {
        pass.rollFrom = loopFrom;
        pass.rollTo = loopTo;
    }
    if (! preparedValid)
    {
        unknown.clear();
        withoutPort.clear();
        withoutAddress.clear();
        if (voiceTable.isEmpty() && instrumentLevels.empty() && voicesByPitch.isEmpty() && midiDestinations.empty() && openDestinations.empty())
        {
            prepared = playing::prepare (roll, engines, gainStep);
            withoutAddress = openEngine::voicesWithoutAddress (prepared.open);      // stage 15c: as for a MIDI voice, below
            // Stage 8d: a VSTi/MIDI voice plays when it carries its port (the build surface's roll does).
            for (size_t v = 0; v < roll.voices.size() && v < engines.size(); ++v)
                if (engines[v] == playing::VoiceEngine::midi && ! roll.voices[v].chords.empty() && roll.voices[v].playPort.isEmpty())
                    withoutPort.addIfNotAlreadyThere (roll.voices[v].playsOn().isNotEmpty() ? roll.voices[v].playsOn() : juce::String ("(a voice without a name)"));
        }
        else
        {
            // By name: the roll written out on the list's voices, as the build surface does with its note blocks.
            NoteBlock whole;
            whole.roll = std::make_shared<Roll> (roll);
            whole.length = 1.0e15;
            whole.engines = engines;
            const auto made = rollOfNoteBlocks ({ whole }, voiceTable, instrumentLevels, voicesByPitch, midiDestinations, openDestinations);
            prepared = playing::prepare (made.roll, made.engines, gainStep);
            unknown = made.unknownVoices;
            withoutPort = made.withoutPort;
            withoutAddress = made.withoutAddress;
        }
        midiNotes = midi::notesOf (prepared.midi);
        midiSetup = midi::setupOf (prepared.midi);          // stage 8b.1
        preparedValid = true;
    }
    pass.messages = playing::messagesForPass (prepared, pass.rollFrom, pass.rollTo, pass.firstNumber, pass.numbers);
    pass.synthNotes = playing::synthNotesForPass (prepared, pass.rollFrom, pass.rollTo);
    if (! midiNotes.empty())
    {
        // Stage 8b.1: a pass begins with the bend range and the bends that are set once, then its notes.
        pass.midi = midiSetup;
        for (auto& m : pass.midi) m.time = pass.rollFrom;
        auto notes = midi::messagesForPass (midiNotes, pass.rollFrom, pass.rollTo, controllerStep);
        pass.midi.insert (pass.midi.end(), std::make_move_iterator (notes.begin()), std::make_move_iterator (notes.end()));
    }
    if (! prepared.open.voices.empty())         // stage 15c; 15d: with the streams
    {
        auto made = openEngine::passOfNotes (prepared.open, pass.rollFrom, pass.rollTo);
        pass.open = std::move (made.notes);
        pass.openValues = std::move (made.values);
        pass.tooLarge = made.tooLarge;
        pass.widenedBy = made.widenedBy;
    }
    if (! followers.empty())                    // stage 15d
        for (const auto& m : prepared.markers)
            if (m.position >= pass.rollFrom && m.position < pass.rollTo) pass.markers.push_back (m);
    return pass;
}

std::vector<SynthNote> Transport::onClock (const Pass& pass, double offsetMs)
{
    auto notes = pass.synthNotes;
    for (auto& n : notes)
    {
        n.start = pass.clockStart + (n.start - pass.rollFrom) + offsetMs;
        n.end = pass.clockStart + (n.end - pass.rollFrom) + offsetMs;
    }
    return notes;
}

void Transport::schedule (const Pass& pass)
{
    // The synth first: that is quick, and its audio device asks for its notes a little ahead of their time.
    if (synth != nullptr && ! pass.synthNotes.empty()) synth->addNotes (onClock (pass, synthOffset));

    // Stage 8d: the MIDI messages for the ports, at the moments the ePlayer's commands have (no delay of Maket's own
    // sound). Stage 8a: those for a plugin inside Maket go to the rack, with that delay, as the synth's notes do.
    if (! pass.midi.empty())
    {
        std::vector<midi::TimedMidi> toPorts, toPlugins;
        for (const auto& m : pass.midi)
        {
            auto timed = m;
            const bool inside = midi::isPluginPort (m.port);
            timed.time = pass.clockStart + (m.time - pass.rollFrom) + (inside ? synthOffset : 0.0);
            (inside ? toPlugins : toPorts).push_back (std::move (timed));
        }
        if (midiOut != nullptr && ! toPorts.empty())    { midiOut->sendAt (toPorts, tag); midiMessages += (int) toPorts.size(); }
        if (plugins != nullptr && ! toPlugins.empty())  { plugins->addMidi (toPlugins, tag); midiMessages += (int) toPlugins.size(); }
    }

    // Stage 15d: what the patches that follow hear of the transport, at its moments (no instrument's delay is in
    // them). Before the notes, so that a patch hears of the play before the first note of the same moment.
    if (! followers.empty())
    {
        const bool round = pass.rollTo < std::numeric_limits<double>::max();
        const double passEnd = round ? pass.rollTo : pass.rollFrom + std::max (0.0, endClock - pass.clockStart);
        const auto at = [&pass] (double place) { return pass.clockStart + (place - pass.rollFrom); };
        std::vector<OscScheduler::Addressed> toPlaces;
        for (const auto& f : followers)
        {
            if (round)      toPlaces.push_back ({ pass.clockStart, f.host, f.port, openEngine::loopMessage (loopFrom, loopTo) });
            if (pass.first) toPlaces.push_back ({ pass.clockStart, f.host, f.port, openEngine::playMessage (pass.rollFrom) });
            if (f.playheadEvery > 0.0)
            {
                const double every = juce::jlimit (openEngine::leastPlayheadEvery, openEngine::mostPlayheadEvery, f.playheadEvery);
                // (Up to the end of what is played: a last note that leaves late, by its instrument's delay, keeps the
                // play going that much longer, but the playhead has no place beyond the end.)
                const double lastPlace = round ? passEnd : std::min (passEnd, wholeLength());
                for (int k = 1; pass.rollFrom + k * every < lastPlace - 1.0e-6; ++k)
                    toPlaces.push_back ({ at (pass.rollFrom + k * every), f.host, f.port, openEngine::playheadMessage (pass.rollFrom + k * every) });
            }
            // (A marker on the very end of the play is still told, before the end itself.)
            for (const auto& m : pass.markers)
                if (round ? m.position < passEnd : m.position <= passEnd + 1.0e-6)
                    toPlaces.push_back ({ at (m.position), f.host, f.port, openEngine::markerMessage (m, m.position) });
        }
        scheduler.sendAt (toPlaces, tag);
        followMessages += (int) toPlaces.size();
    }

    // Stage 15c: the notes of the open engine, each to the address of its instrument, at its moment and its
    // instrument's delay after it. By the scheduler that serves the ePlayer, so that Stop forgets them with the rest.
    // Stage 15d: the values of the streams after them, so that a note leaves before its first value.
    if (! pass.open.empty())
    {
        std::vector<OscScheduler::Addressed> toPlaces;
        toPlaces.reserve (pass.open.size());
        for (const auto& n : pass.open)
            toPlaces.push_back ({ pass.clockStart + (n.time - pass.rollFrom) + n.delay, n.host, n.port, n.message });
        scheduler.sendAt (toPlaces, tag);
        openNotes += (int) pass.open.size();
    }
    if (! pass.openValues.empty())
    {
        std::vector<OscScheduler::Addressed> toPlaces;
        toPlaces.reserve (pass.openValues.size());
        for (const auto& v : pass.openValues)
            toPlaces.push_back ({ pass.clockStart + (v.time - pass.rollFrom) + v.delay, v.host, v.port, v.message });
        scheduler.sendAt (toPlaces, tag);
        streamValues += (int) pass.openValues.size();
    }
    notesTooLarge += pass.tooLarge;
    widenedBy = std::max (widenedBy, pass.widenedBy);

    // The end, when the play is not round a loop: after the notes and the values, so that what falls on the very
    // end (the last value of a stream) leaves before it.
    if (! followers.empty() && pass.rollTo >= std::numeric_limits<double>::max())
    {
        const double passEnd = pass.rollFrom + std::max (0.0, endClock - pass.clockStart);
        std::vector<OscScheduler::Addressed> toPlaces;
        for (const auto& f : followers)
            toPlaces.push_back ({ pass.clockStart + (passEnd - pass.rollFrom), f.host, f.port, openEngine::endMessage (std::min (wholeLength(), passEnd)) });
        scheduler.sendAt (toPlaces, tag);
        followMessages += (int) toPlaces.size();
    }

    // In order of time and a few thousand at once: the send thread has the first commands while the later ones
    // of a very large roll are still being handed over.
    std::vector<std::pair<double, OscMessage>> batch;
    const size_t most = 4000;
    batch.reserve (std::min (most, pass.messages.size()));
    for (const auto& m : pass.messages)
    {
        batch.emplace_back (pass.clockStart + (m.time - pass.rollFrom), m.message);
        if (batch.size() == most) { scheduler.sendAt (batch, OscScheduler::toPlayer, tag); batch.clear(); }
    }
    if (! batch.empty()) scheduler.sendAt (batch, OscScheduler::toPlayer, tag);
    commands += (int) pass.messages.size();
}

bool Transport::play (double from, double standardPitch, juce::String& problem)
{
    if (! rollSet)          { problem = "No roll is open."; return false; }
    if (playing) stop();

    from = std::max (0.0, from);
    if (from >= wholeLength())  { problem = "The roll ends at " + juce::String (wholeLength() / 1000.0, 1) + " seconds."; return false; }

    looping = loopOn && hasLoop() && from < loopTo;
    auto first = nextPass (nullptr, from, 0.0);
    // (Stage 15d: when something else plays along and a patch follows, the transport runs without notes of its own.)
    const bool alongOnly = runsTo > from && ! followers.empty();
    if (first.messages.empty() && first.synthNotes.empty() && first.midi.empty() && first.open.empty() && ! looping && ! alongOnly)
    {
        problem = "Nothing plays from there: no note that is not muted, in a voice that plays.";
        return false;
    }

    commands = 0;
    midiMessages = 0;
    openNotes = 0;
    notesTooLarge = 0;
    followMessages = 0;
    streamValues = 0;
    widenedBy = 1.0;
    passes.clear();
    started = from;
    playing = true;

    // The standard pitch first, ahead of the first note (stage 1f.8).
    scheduler.sendImmediately (contimbre::kammerton (standardPitch), OscScheduler::toPlayer, tag);

    // The clock is read only now: working out a very large roll takes a moment, and the first note keeps its lead.
    first.clockStart = OscScheduler::now() + leadTime;
    playClockStart = first.clockStart;

    endClock = first.clockStart;
    for (const auto& m : first.messages) endClock = std::max (endClock, first.clockStart + (m.time - first.rollFrom));
    for (const auto& n : first.synthNotes) endClock = std::max (endClock, first.clockStart + (n.end - first.rollFrom));
    for (const auto& m : first.midi) endClock = std::max (endClock, first.clockStart + (m.time - first.rollFrom) + (midi::isPluginPort (m.port) ? std::max (0.0, synthOffset) : 0.0));
    // Stage 15c; 15d: to the end of the note (a snippet with open voices alone ended at the beginning of its last note).
    for (const auto& n : first.open) endClock = std::max (endClock, first.clockStart + (n.end - first.rollFrom) + std::max (0.0, n.delay));
    if (runsTo > from) endClock = std::max (endClock, first.clockStart + (runsTo - from));      // stage 15d: what plays along
    schedule (first);
    passes.push_back (std::move (first));
    service();
    return true;
}

void Transport::service()
{
    if (! playing) return;
    const double now = OscScheduler::now();

    if (! looping)
    {
        if (now > endClock + 50.0)
        {
            playing = false;
            stopped = wholeLength();
            passes.clear();
        }
        return;
    }

    // A loop: keep passes waiting up to `ahead` beyond now.
    for (;;)
    {
        const auto& last = passes.back();
        const double lastEnd = last.clockStart + (last.rollTo - last.rollFrom);
        if (lastEnd > now + ahead) break;
        auto next = nextPass (&last, loopFrom, lastEnd);
        schedule (next);
        passes.push_back (std::move (next));
    }

    // Passes that are over are no longer needed.
    while (passes.size() > 1 && passes[1].clockStart <= now)
        passes.pop_front();
}

double Transport::positionAt (const std::deque<Pass>& passes, double clock)
{
    if (passes.empty()) return 0.0;
    const Pass* current = &passes.front();
    for (const auto& p : passes)
        if (p.clockStart <= clock) current = &p;
    const double into = std::max (0.0, clock - current->clockStart);
    return current->rollFrom + (current->rollTo < std::numeric_limits<double>::max() ? std::min (into, current->rollTo - current->rollFrom) : into);
}

double Transport::position() const
{
    if (! playing) return started;
    return std::min (wholeLength(), positionAt (passes, OscScheduler::now()));
}

void Transport::sendMidiNow (const midi::TimedMidi& message)
{
    if (midi::isPluginPort (message.port))  { if (plugins != nullptr) plugins->sendNow (message); }
    else if (midiOut != nullptr)            midiOut->sendImmediately (message);
}

void Transport::stop()
{
    if (! playing) return;
    const double now = OscScheduler::now();
    stopped = std::min (wholeLength(), positionAt (passes, now));
    // Stage 15d: a stop after the end has been told (the play ran out and nobody has looked yet) is no Stop to a patch.
    const bool ranOut = ! looping && now >= endClock;

    scheduler.clear (tag);
    if (midiOut != nullptr) midiOut->clear (tag);
    if (plugins != nullptr) plugins->clearWaiting (tag);

    // Stage 15d: the patches that follow hear of the Stop, and every open instrument is told to end what it was sent.
    // From this thread, at once, as the ePlayer's last words below: they must leave even when Maket quits.
    if (! ranOut)
    {
        for (const auto& f : followers)
            scheduler.sendImmediately (OscScheduler::Addressed { now, f.host, f.port, openEngine::stopMessage (stopped) }, tag);
        if (openNotes > 0)
            for (const auto& [name, to] : openAll)
            {
                juce::ignoreUnused (name);
                if (to.isSet()) scheduler.sendImmediately (OscScheduler::Addressed { now, to.host, to.port, openEngine::allOffMessage (to.voice, to.channel) }, tag);
            }
    }

    // Every note that sounds is ended by its number; `all_notes_off` after them for whatever else rings.
    for (const auto& pass : passes)
    {
        if (pass.clockStart > now) continue;
        const double end = pass.rollTo < std::numeric_limits<double>::max() ? pass.clockStart + (pass.rollTo - pass.rollFrom) : std::numeric_limits<double>::max();
        if (now >= end) continue;
        for (int number : playing::soundingAt (pass.messages, pass.rollFrom + (now - pass.clockStart)))
            scheduler.sendImmediately (contimbre::ctNoteOff (number), OscScheduler::toPlayer, tag);
        for (const auto& off : playing::noteOffsAt (pass.messages, pass.rollFrom + (now - pass.clockStart)))       // stage 7e: those by pitch
            scheduler.sendImmediately (off, OscScheduler::toPlayer, tag);
        // Stage 8d: the keys that are down. (For a plugin the sound runs `synthOffset` behind: a key that is not down
        // yet in the sound gets its note-off all the same, and "all notes off" after it.)
        for (const auto& off : midi::noteOffsAt (midiNotes, pass.rollFrom, pass.rollTo, pass.rollFrom + (now - pass.clockStart)))
            sendMidiNow (off);
    }
    for (const auto& off : midi::allNotesOff (midiNotes))
        sendMidiNow (off);
    scheduler.sendImmediately (contimbre::allNotesOff(), OscScheduler::toPlayer, tag);
    if (synth != nullptr) synth->allNotesOff();

    playing = false;
    passes.clear();
}

} // namespace maket
