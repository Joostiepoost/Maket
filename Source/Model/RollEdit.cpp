// RollEdit.cpp

#include "RollEdit.h"
#include "../Formats/LlllText.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace maket
{
namespace edit
{

const Chord* chordAt (const Roll& roll, int voice, int chord)
{
    if (voice < 0 || voice >= (int) roll.voices.size()) return nullptr;
    const auto& chords = roll.voices[(size_t) voice].chords;
    return chord >= 0 && chord < (int) chords.size() ? &chords[(size_t) chord] : nullptr;
}

const Note* noteAt (const Roll& roll, const NoteRef& r)
{
    const auto* chord = chordAt (roll, r.voice, r.chord);
    return chord != nullptr && r.note >= 0 && r.note < (int) chord->notes.size() ? &chord->notes[(size_t) r.note] : nullptr;
}

Note* noteAt (Roll& roll, const NoteRef& r)
{
    return const_cast<Note*> (noteAt (static_cast<const Roll&> (roll), r));
}

void fit (const Roll& roll, RollSelection& selection)
{
    for (auto it = selection.notes.begin(); it != selection.notes.end();)
        it = noteAt (roll, *it) == nullptr ? selection.notes.erase (it) : std::next (it);
    if (selection.voice >= (int) roll.voices.size()) selection.voice = -1;
    if (selection.voice >= 0) selection.notes.clear();
}

bool wholeChord (const Roll& roll, const RollSelection& selection, int voice, int chord)
{
    const auto* c = chordAt (roll, voice, chord);
    if (c == nullptr || c->notes.empty()) return false;
    for (int n = 0; n < (int) c->notes.size(); ++n)
        if (! selection.has ({ voice, chord, n })) return false;
    return true;
}

void addChord (const Roll& roll, RollSelection& selection, int voice, int chord)
{
    const auto* c = chordAt (roll, voice, chord);
    if (c == nullptr) return;
    selection.voice = -1;
    for (int n = 0; n < (int) c->notes.size(); ++n)
        selection.notes.insert ({ voice, chord, n });
}

void toggle (RollSelection& selection, const NoteRef& r)
{
    selection.voice = -1;
    const auto found = selection.notes.find (r);
    if (found != selection.notes.end()) selection.notes.erase (found);
    else                                selection.notes.insert (r);
}

namespace
{
    template <typename Keep>
    RollSelection chordsWhere (const Roll& roll, Keep&& keep)
    {
        RollSelection s;
        for (int v = 0; v < (int) roll.voices.size(); ++v)
        {
            const auto& chords = roll.voices[(size_t) v].chords;
            for (int c = 0; c < (int) chords.size(); ++c)
                if (keep (chords[(size_t) c]))
                    for (int n = 0; n < (int) chords[(size_t) c].notes.size(); ++n)
                        s.notes.insert ({ v, c, n });
        }
        return s;
    }

    /** Calls back once for every selected item: a voice, a whole chord, or a single note. */
    template <typename OnVoice, typename OnChord, typename OnNote>
    void forEachItem (const Roll& roll, const RollSelection& selection, OnVoice&& onVoice, OnChord&& onChord, OnNote&& onNote)
    {
        if (selection.voice >= 0 && selection.voice < (int) roll.voices.size()) { onVoice (selection.voice); return; }

        int lastVoice = -1, lastChord = -1;
        bool lastWhole = false;
        for (const auto& r : selection.notes)
        {
            if (noteAt (roll, r) == nullptr) continue;
            if (r.voice != lastVoice || r.chord != lastChord)
            {
                lastVoice = r.voice;
                lastChord = r.chord;
                lastWhole = wholeChord (roll, selection, r.voice, r.chord);
                if (lastWhole) onChord (r.voice, r.chord);
            }
            if (! lastWhole) onNote (r);
        }
    }
}

RollSelection everything (const Roll& roll)             { return chordsWhere (roll, [] (const Chord&) { return true; }); }
RollSelection until (const Roll& roll, double ms)       { return chordsWhere (roll, [ms] (const Chord& c) { return c.onset < ms; }); }
RollSelection from (const Roll& roll, double ms)        { return chordsWhere (roll, [ms] (const Chord& c) { return c.onset >= ms; }); }

Summary summary (const Roll& roll, const RollSelection& selection)
{
    Summary s;
    bool first = true;
    auto count = [&] (int v, int c, const Note& note)
    {
        const double onset = roll.voices[(size_t) v].chords[(size_t) c].onset;
        ++s.notes;
        s.firstOnset = first ? onset : juce::jmin (s.firstOnset, onset);
        s.lastEnd = first ? onset + note.duration : juce::jmax (s.lastEnd, onset + note.duration);
        first = false;
    };

    if (selection.voice >= 0 && selection.voice < (int) roll.voices.size())
    {
        const auto& chords = roll.voices[(size_t) selection.voice].chords;
        s.voices = 1;
        for (int c = 0; c < (int) chords.size(); ++c)
        {
            if (chords[(size_t) c].notes.empty()) continue;
            ++s.chords;
            ++s.wholeChords;
            for (const auto& note : chords[(size_t) c].notes) count (selection.voice, c, note);
        }
        return s;
    }

    int lastVoice = -1, lastChord = -1;
    std::set<int> voices;
    for (const auto& r : selection.notes)
    {
        const auto* note = noteAt (roll, r);
        if (note == nullptr) continue;
        if (r.voice != lastVoice || r.chord != lastChord)
        {
            lastVoice = r.voice;
            lastChord = r.chord;
            ++s.chords;
            if (wholeChord (roll, selection, r.voice, r.chord)) ++s.wholeChords;
        }
        voices.insert (r.voice);
        count (r.voice, r.chord, *note);
    }
    s.voices = (int) voices.size();
    return s;
}

// --- Locked, muted, solo ---------------------------------------------------------------

namespace
{
    enum class FlagAction { toggle, on, off };

    bool applyFlag (int& flags, int flag, FlagAction action)
    {
        const int before = flags;
        if (action == FlagAction::toggle)   flags ^= flag;
        else if (action == FlagAction::on)  flags |= flag;
        else                                flags &= ~flag;
        return flags != before;
    }

    bool changeFlag (Roll& roll, const RollSelection& selection, int flag, FlagAction action)
    {
        bool changed = false;
        forEachItem (roll, selection,
                     [&] (int v)                { changed |= applyFlag (roll.voices[(size_t) v].flags, flag, action); },
                     [&] (int v, int c)         { changed |= applyFlag (roll.voices[(size_t) v].chords[(size_t) c].flags, flag, action); },
                     [&] (const NoteRef& r)     { changed |= applyFlag (noteAt (roll, r)->flags, flag, action); });
        return changed;
    }
}

bool toggleFlag (Roll& roll, const RollSelection& selection, int flag)          { return changeFlag (roll, selection, flag, FlagAction::toggle); }
bool setFlag (Roll& roll, const RollSelection& selection, int flag, bool on)    { return changeFlag (roll, selection, flag, on ? FlagAction::on : FlagAction::off); }

bool clearFlag (Roll& roll, int flag)
{
    bool changed = false;
    for (auto& voice : roll.voices)
    {
        changed |= applyFlag (voice.flags, flag, FlagAction::off);
        for (auto& chord : voice.chords)
        {
            changed |= applyFlag (chord.flags, flag, FlagAction::off);
            for (auto& note : chord.notes)
                changed |= applyFlag (note.flags, flag, FlagAction::off);
        }
    }
    return changed;
}

int flagState (const Roll& roll, const RollSelection& selection, int flag)
{
    int items = 0, carrying = 0;
    auto see = [&] (int flags) { ++items; if (flags & flag) ++carrying; };
    forEachItem (roll, selection,
                 [&] (int v)                { see (roll.voices[(size_t) v].flags); },
                 [&] (int v, int c)         { see (roll.voices[(size_t) v].chords[(size_t) c].flags); },
                 [&] (const NoteRef& r)     { see (noteAt (roll, r)->flags); });
    return carrying == 0 ? 0 : carrying == items ? 1 : 2;
}

// --- Typed values ----------------------------------------------------------------------

bool setOnset (Roll& roll, RollSelection& selection, int voice, int chord, double ms)
{
    if (chordAt (roll, voice, chord) == nullptr || ! std::isfinite (ms)) return false;
    auto& chords = roll.voices[(size_t) voice].chords;
    ms = juce::jmax (0.0, ms);
    if (juce::exactlyEqual (chords[(size_t) chord].onset, ms)) return false;
    chords[(size_t) chord].onset = ms;

    // The chords of a voice in the order of their onsets; among equal onsets the order they had.
    std::vector<int> order (chords.size());
    std::iota (order.begin(), order.end(), 0);
    std::stable_sort (order.begin(), order.end(), [&chords] (int a, int b) { return chords[(size_t) a].onset < chords[(size_t) b].onset; });

    std::vector<int> newPlace (chords.size());
    std::vector<Chord> sorted;
    sorted.reserve (chords.size());
    for (size_t i = 0; i < order.size(); ++i)
    {
        newPlace[(size_t) order[i]] = (int) i;
        sorted.push_back (std::move (chords[(size_t) order[i]]));
    }
    chords = std::move (sorted);

    std::set<NoteRef> moved;
    for (const auto& r : selection.notes)
        moved.insert (r.voice == voice && r.chord >= 0 && r.chord < (int) newPlace.size() ? NoteRef { r.voice, newPlace[(size_t) r.chord], r.note } : r);
    selection.notes = std::move (moved);
    return true;
}

namespace
{
    template <typename Change>
    bool forEachSelectedNote (Roll& roll, const RollSelection& selection, Change&& change)
    {
        bool changed = false;
        if (selection.voice >= 0 && selection.voice < (int) roll.voices.size())
        {
            for (auto& chord : roll.voices[(size_t) selection.voice].chords)
                for (auto& note : chord.notes)
                    changed |= change (note);
            return changed;
        }
        for (const auto& r : selection.notes)
            if (auto* note = noteAt (roll, r))
                changed |= change (*note);
        return changed;
    }
}

bool setDuration (Roll& roll, const RollSelection& selection, double ms)
{
    if (! std::isfinite (ms)) return false;
    ms = juce::jmax (1.0, ms);
    return forEachSelectedNote (roll, selection, [ms] (Note& note)
    {
        if (juce::exactlyEqual (note.duration, ms)) return false;
        note.duration = ms;
        return true;
    });
}

bool setVelocity (Roll& roll, const RollSelection& selection, int velocity)
{
    velocity = juce::jlimit (1, 127, velocity);
    return forEachSelectedNote (roll, selection, [velocity] (Note& note)
    {
        if (note.velocity == velocity) return false;
        note.velocity = velocity;
        return true;
    });
}

bool setPitch (Roll& roll, const NoteRef& r, double cents, const juce::String& name)
{
    auto* note = noteAt (roll, r);
    if (note == nullptr || ! std::isfinite (cents)) return false;
    cents = juce::jlimit (0.0, 14400.0, cents);
    if (juce::exactlyEqual (note->cents, cents) && note->pitchName == name) return false;
    note->cents = cents;
    note->pitchName = name;
    return true;
}

bool readPitch (const juce::String& text, double& cents, juce::String& name)
{
    const auto t = text.trim();
    if (t.isEmpty()) return false;
    if (t.containsOnly ("0123456789.-+"))
    {
        if (! t.containsAnyOf ("0123456789")) return false;
        cents = t.getDoubleValue();
        name.clear();
        return true;
    }
    const auto word = readLlllWord (t);
    if (word.kind != Llll::Kind::pitch) return false;
    cents = word.value;
    name = word.spelling;
    return true;
}

juce::String numberText (double value)
{
    auto s = juce::String (value, 3);
    if (s.containsChar ('.'))
    {
        while (s.endsWithChar ('0')) s = s.dropLastCharacters (1);
        if (s.endsWithChar ('.')) s = s.dropLastCharacters (1);
    }
    return s == "-0" ? "0" : s;
}

juce::String pitchText (const Note& note)
{
    if (note.pitchName.isNotEmpty())
    {
        const auto asNamed = readLlllWord (note.pitchName);
        if (asNamed.kind == Llll::Kind::pitch && std::abs (asNamed.value - note.cents) < 1.0e-9) return note.pitchName;
    }
    return numberText (note.cents);
}

// --- From element to element -------------------------------------------------------------

namespace
{
    /** The next chord of the voice that has notes, going by `direction` from `chord`; -1 when there is none. */
    int chordBeside (const Roll& roll, int voice, int chord, int direction)
    {
        const auto& chords = roll.voices[(size_t) voice].chords;
        for (int c = chord + direction; c >= 0 && c < (int) chords.size(); c += direction)
            if (! chords[(size_t) c].notes.empty()) return c;
        return -1;
    }

    /** The chord nearest in time to `ms` in the nearest voice in that direction that has one. */
    bool chordInNextVoice (const Roll& roll, int voice, int direction, double ms, int& foundVoice, int& foundChord)
    {
        for (int v = voice + direction; v >= 0 && v < (int) roll.voices.size(); v += direction)
        {
            const auto& chords = roll.voices[(size_t) v].chords;
            int best = -1;
            double distance = 0.0;
            for (int c = 0; c < (int) chords.size(); ++c)
            {
                if (chords[(size_t) c].notes.empty()) continue;
                const double d = std::abs (chords[(size_t) c].onset - ms);
                if (best < 0 || d < distance) { best = c; distance = d; }
            }
            if (best >= 0) { foundVoice = v; foundChord = best; return true; }
        }
        return false;
    }

    void selectOnly (RollSelection& selection, const NoteRef& r)
    {
        selection.clear();
        selection.notes.insert (r);
    }

    void selectChordOnly (const Roll& roll, RollSelection& selection, int voice, int chord)
    {
        selection.clear();
        addChord (roll, selection, voice, chord);
    }
}

bool step (const Roll& roll, RollSelection& selection, Step direction)
{
    RollSelection s = selection;
    fit (roll, s);

    // A voice as such.
    if (s.voice >= 0)
    {
        if (direction == Step::up || direction == Step::down)
        {
            const int v = s.voice + (direction == Step::up ? -1 : 1);
            if (v < 0 || v >= (int) roll.voices.size()) return false;
            selection.clear();
            selection.voice = v;
            return true;
        }
        if (direction == Step::son)
        {
            const int c = chordBeside (roll, s.voice, -1, 1);
            if (c < 0) return false;
            selectChordOnly (roll, selection, s.voice, c);
            return true;
        }
        return false;
    }
    if (s.notes.empty()) return false;

    const bool fromEnd = direction == Step::right || direction == Step::down;
    const NoteRef anchor = fromEnd ? *s.notes.rbegin() : *s.notes.begin();
    const auto& chord = roll.voices[(size_t) anchor.voice].chords[(size_t) anchor.chord];

    // Are the selected notes one whole chord, or some notes of one chord?
    bool oneChord = true;
    for (const auto& r : s.notes)
        if (r.voice != anchor.voice || r.chord != anchor.chord) { oneChord = false; break; }
    const bool whole = wholeChord (roll, s, anchor.voice, anchor.chord);
    const bool noteLevel = oneChord && ! whole;

    // Of the selected notes of the anchor's chord: the highest (for going up) or the lowest.
    NoteRef outer = anchor;
    for (const auto& r : s.notes)
        if (r.voice == anchor.voice && r.chord == anchor.chord)
        {
            const double a = chord.notes[(size_t) r.note].cents, b = chord.notes[(size_t) outer.note].cents;
            if (direction == Step::up ? a > b : a < b) outer = r;
        }

    switch (direction)
    {
        case Step::left:
        case Step::right:
        {
            const int c = chordBeside (roll, anchor.voice, anchor.chord, direction == Step::right ? 1 : -1);
            if (c < 0) return false;
            const auto& target = roll.voices[(size_t) anchor.voice].chords[(size_t) c];
            if (noteLevel && target.notes.size() > 1)
            {
                // From a note: the note of the neighbouring chord that is nearest in pitch.
                const double cents = chord.notes[(size_t) outer.note].cents;
                int best = 0;
                for (int n = 1; n < (int) target.notes.size(); ++n)
                    if (std::abs (target.notes[(size_t) n].cents - cents) < std::abs (target.notes[(size_t) best].cents - cents)) best = n;
                selectOnly (selection, { anchor.voice, c, best });
            }
            else selectChordOnly (roll, selection, anchor.voice, c);
            return true;
        }

        case Step::up:
        case Step::down:
        {
            if (noteLevel)
            {
                // The next note of the chord in that direction of pitch.
                const double cents = chord.notes[(size_t) outer.note].cents;
                int best = -1;
                for (int n = 0; n < (int) chord.notes.size(); ++n)
                {
                    if (n == outer.note) continue;
                    const double other = chord.notes[(size_t) n].cents;
                    const bool beyond = direction == Step::up ? (other > cents || (juce::exactlyEqual (other, cents) && n > outer.note))
                                                              : (other < cents || (juce::exactlyEqual (other, cents) && n < outer.note));
                    if (! beyond) continue;
                    if (best < 0 || (direction == Step::up ? other < chord.notes[(size_t) best].cents : other > chord.notes[(size_t) best].cents)) best = n;
                }
                if (best >= 0) { selectOnly (selection, { anchor.voice, anchor.chord, best }); return true; }
            }
            int v = -1, c = -1;
            if (! chordInNextVoice (roll, anchor.voice, direction == Step::up ? -1 : 1, chord.onset, v, c)) return false;
            selectChordOnly (roll, selection, v, c);
            return true;
        }

        case Step::son:
        {
            if (! whole || ! oneChord || chord.notes.size() < 2) return false;
            int lowest = 0;
            for (int n = 1; n < (int) chord.notes.size(); ++n)
                if (chord.notes[(size_t) n].cents < chord.notes[(size_t) lowest].cents) lowest = n;
            selectOnly (selection, { anchor.voice, anchor.chord, lowest });
            return true;
        }

        case Step::father:
        {
            if (noteLevel) { selectChordOnly (roll, selection, anchor.voice, anchor.chord); return true; }
            selection.clear();
            selection.voice = anchor.voice;
            return true;
        }
    }
    return false;
}

// --- For playing -------------------------------------------------------------------------

Roll onlySelected (const Roll& roll, const RollSelection& selection, bool atOnce)
{
    Roll result;
    result.header = roll.header;
    result.slotInfo = roll.slotInfo;
    if (! atOnce) result.markers = roll.markers;

    for (int v = 0; v < (int) roll.voices.size(); ++v)
    {
        const auto& voice = roll.voices[(size_t) v];
        auto kept = voice.withoutChords();
        for (int c = 0; c < (int) voice.chords.size(); ++c)
        {
            const auto& chord = voice.chords[(size_t) c];
            auto some = chord.withoutNotes();
            for (int n = 0; n < (int) chord.notes.size(); ++n)
                if (selection.voice == v || selection.has ({ v, c, n }))
                    some.notes.push_back (chord.notes[(size_t) n]);
            if (some.notes.empty()) continue;
            if (atOnce) some.onset = 0.0;
            kept.chords.push_back (std::move (some));
        }
        result.voices.push_back (std::move (kept));
    }
    return result;
}

} // namespace edit

// --- The way back ----------------------------------------------------------------------

int RollHistory::stepsFor (int numNotes)
{
    return juce::jlimit (20, 200, 400000 / juce::jmax (1, numNotes));
}

void RollHistory::clear()
{
    steps.clear();
    position = 0;
}

void RollHistory::record (Step step)
{
    const int limit = stepsFor (step.after != nullptr ? step.after->numNotes() : 1);
    steps.resize ((size_t) position);           // what was undone is forgotten
    steps.push_back (std::move (step));
    if ((int) steps.size() > limit)
        steps.erase (steps.begin(), steps.begin() + ((int) steps.size() - limit));
    position = (int) steps.size();
}

const RollHistory::Step* RollHistory::undo()
{
    if (! canUndo()) return nullptr;
    return &steps[(size_t) --position];
}

const RollHistory::Step* RollHistory::redo()
{
    if (! canRedo()) return nullptr;
    return &steps[(size_t) position++];
}

} // namespace maket
