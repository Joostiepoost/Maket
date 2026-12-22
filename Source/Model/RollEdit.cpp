// RollEdit.cpp

#include "RollEdit.h"
#include "SlotPlan.h"
#include "CurveEdit.h"
#include "Dynamics.h"
#include "../Notation/Glides.h"

#include <map>
#include <set>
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
    // Stage 4f.3: markers that are gone; and markers are never selected together with anything else.
    for (auto it = selection.markers.begin(); it != selection.markers.end();)
        it = (*it < 0 || *it >= (int) roll.markers.size()) ? selection.markers.erase (it) : std::next (it);
    if (! selection.markers.empty()) { const auto kept = selection.markers; selection.clear(); selection.markers = kept; return; }

    for (auto it = selection.notes.begin(); it != selection.notes.end();)
        it = noteAt (roll, *it) == nullptr ? selection.notes.erase (it) : std::next (it);
    if (selection.voice >= (int) roll.voices.size()) selection.voice = -1;
    for (auto it = selection.voices.begin(); it != selection.voices.end();)
        it = (selection.voice < 0 || *it < 0 || *it >= (int) roll.voices.size() || *it == selection.voice) ? selection.voices.erase (it) : std::next (it);
    if (selection.voice >= 0) selection.notes.clear();

    // Stage 4e.2: points of notes that are gone, or that their note no longer has; and never points and notes at once.
    for (auto it = selection.points.begin(); it != selection.points.end();)
    {
        const auto* note = noteAt (roll, it->owner());
        const bool there = note != nullptr && (it->isTail() || (it->point >= 1 && it->point + 1 < (int) note->breakpoints.size()));
        it = there ? std::next (it) : selection.points.erase (it);
    }
    if (! selection.notes.empty() || selection.voice >= 0) selection.points.clear();
    // Stage 4e.6: selected dynamics, lyrics and annotations: only what a chord still holds, and never beside notes or points.
    for (auto it = selection.texts.begin(); it != selection.texts.end();)
    {
        const bool there = it->kind >= 0 && it->kind <= 2 && dynamics::textOf (roll, it->voice, it->chord, (dynamics::Kind) it->kind).isNotEmpty();
        it = there ? std::next (it) : selection.texts.erase (it);
    }
    if (! selection.notes.empty() || selection.voice >= 0 || ! selection.points.empty()) selection.texts.clear();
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

// --- The mouse on notes (stage 4b) -----------------------------------------------------------

namespace
{
    // Marks that live only inside one of the functions below: they follow a note while chords are sorted,
    // removed and made, and are taken off before the function returns.
    constexpr int flagTagged = 1 << 20;     // the note is selected
    constexpr int flagLeaving = 1 << 21;    // the note goes to another voice, or is deleted

    void tag (Roll& roll, const RollSelection& selection)
    {
        if (selection.voice >= 0 && selection.voice < (int) roll.voices.size())
        {
            for (auto& chord : roll.voices[(size_t) selection.voice].chords)
                for (auto& note : chord.notes) note.flags |= flagTagged;
            return;
        }
        for (const auto& r : selection.notes)
            if (auto* note = noteAt (roll, r)) note->flags |= flagTagged;
    }

    /** The chords of every voice in the order of their onsets, those without notes gone, the notes marked
        "leaving" gone. */
    void tidy (Roll& roll)
    {
        for (auto& voice : roll.voices)
        {
            for (auto& chord : voice.chords)
                chord.notes.erase (std::remove_if (chord.notes.begin(), chord.notes.end(), [] (const Note& n) { return (n.flags & flagLeaving) != 0; }),
                                   chord.notes.end());
            voice.chords.erase (std::remove_if (voice.chords.begin(), voice.chords.end(), [] (const Chord& c) { return c.notes.empty(); }),
                                voice.chords.end());
            std::stable_sort (voice.chords.begin(), voice.chords.end(), [] (const Chord& a, const Chord& b) { return a.onset < b.onset; });
        }
    }

    /** Takes the marks off again; the selection is where the marked notes are now. */
    void untag (Roll& roll, RollSelection& selection)
    {
        const int voiceWas = selection.voice;
        selection.clear();
        for (int v = 0; v < (int) roll.voices.size(); ++v)
        {
            auto& chords = roll.voices[(size_t) v].chords;
            for (int c = 0; c < (int) chords.size(); ++c)
                for (int n = 0; n < (int) chords[(size_t) c].notes.size(); ++n)
                {
                    auto& note = chords[(size_t) c].notes[(size_t) n];
                    if (note.flags & flagTagged) selection.notes.insert ({ v, c, n });
                    note.flags &= ~(flagTagged | flagLeaving);
                }
        }
        if (voiceWas >= 0 && voiceWas < (int) roll.voices.size())
        {
            selection.clear();
            selection.voice = voiceWas;
        }
    }

    bool locked (const Voice& voice, const Chord& chord, const Note& note)
    {
        return ((voice.flags | chord.flags | note.flags) & flagLocked) != 0;
    }

    /** Calls back for every selected note that is not locked. */
    template <typename Change>
    bool forEachFree (Roll& roll, const RollSelection& selection, Change&& change)
    {
        bool changed = false;
        for (int v = 0; v < (int) roll.voices.size(); ++v)
        {
            auto& voice = roll.voices[(size_t) v];
            if (selection.voice >= 0 && selection.voice != v) continue;
            for (int c = 0; c < (int) voice.chords.size(); ++c)
            {
                auto& chord = voice.chords[(size_t) c];
                for (int n = 0; n < (int) chord.notes.size(); ++n)
                {
                    auto& note = chord.notes[(size_t) n];
                    if ((selection.voice == v || selection.has ({ v, c, n })) && ! locked (voice, chord, note))
                        changed |= change (chord, note);
                }
            }
        }
        return changed;
    }

    /** Where a glide stands at a place between its head (0) and its tail (1). */
    double glideAt (const Note& note, double position)
    {
        const auto& points = note.breakpoints;
        if (points.size() < 2) return 0.0;
        for (size_t i = 1; i < points.size(); ++i)
            if (position <= points[i].position)
            {
                const double span = points[i].position - points[i - 1].position;
                const double part = span > 0.0 ? (position - points[i - 1].position) / span : 1.0;
                return points[i - 1].cents + part * (points[i].cents - points[i - 1].cents);
            }
        return points.back().cents;
    }

    /** The inner points of a glide keep their places in time while the note's start moves by `startMs` and its
        duration becomes `newDuration`; those that fall outside go. */
    void keepGlideTimes (Note& note, double startMs, double newDuration)
    {
        if (note.breakpoints.size() < 3) return;
        std::vector<Breakpoint> kept;
        kept.push_back (note.breakpoints.front());
        for (size_t i = 1; i + 1 < note.breakpoints.size(); ++i)
        {
            auto point = note.breakpoints[i];
            point.position = (point.position * note.duration - startMs) / newDuration;
            if (point.position > 0.0 && point.position < 1.0) kept.push_back (point);
        }
        kept.push_back (note.breakpoints.back());
        note.breakpoints = std::move (kept);
    }
}

namespace
{
    /** A pitch name with its octave moved: "Db5" two octaves down is "Db3". Empty when the name has no octave. */
    juce::String nameInOctave (const juce::String& name, int octaves)
    {
        int from = 1;
        while (from < name.length() && ! juce::CharacterFunctions::isDigit (name[from]) && name[from] != '-') ++from;
        int to = from;
        if (to < name.length() && name[to] == '-') ++to;
        const int firstDigit = to;
        while (to < name.length() && juce::CharacterFunctions::isDigit (name[to])) ++to;
        if (to == firstDigit) return {};
        return name.substring (0, from) + juce::String (name.substring (from, to).getIntValue() + octaves) + name.substring (to);
    }

    /** After a pitch changed a little: the name is written anew with the letter it had, or goes. */
    void rename (Note& note, const juce::String& nameBefore, int toneDivision)
    {
        note.pitchName.clear();
        if (nameBefore.isEmpty()) return;
        const auto drawn = notation::spellAs (nameBefore, note.cents, toneDivision);
        if (drawn == notation::spell (note.cents, toneDivision)) return;        // the automatic spelling needs no name
        note.pitchName = notation::pitchNameFor (drawn, note.cents);
    }
}

bool isLocked (const Roll& roll, const NoteRef& r)
{
    const auto* note = noteAt (roll, r);
    return note != nullptr && locked (roll.voices[(size_t) r.voice], roll.voices[(size_t) r.voice].chords[(size_t) r.chord], *note);
}

double snapCents (double cents, double grid)
{
    return grid > 0.0 ? std::round (cents / grid) * grid : cents;
}

NoteRef insertChord (Roll& roll, int voice, double onset, double cents, double duration, int velocity)
{
    if (voice < 0 || voice >= (int) roll.voices.size()) return {};
    Chord chord;
    chord.onset = juce::jmax (0.0, onset);
    Note note;
    note.cents = juce::jlimit (0.0, 14400.0, cents);
    note.duration = juce::jmax (1.0, duration);
    note.velocity = juce::jlimit (1, 127, velocity);
    chord.notes.push_back (note);

    auto& chords = roll.voices[(size_t) voice].chords;
    const auto at = std::upper_bound (chords.begin(), chords.end(), chord.onset, [] (double ms, const Chord& c) { return ms < c.onset; });
    const int index = (int) (at - chords.begin());
    chords.insert (at, std::move (chord));
    return { voice, index, 0 };
}

bool removeNotes (Roll& roll, RollSelection& selection)
{
    tag (roll, selection);
    bool changed = false;
    for (auto& voice : roll.voices)
        for (auto& chord : voice.chords)
            for (auto& note : chord.notes)
                if ((note.flags & flagTagged) && ! locked (voice, chord, note))
                {
                    note.flags |= flagLeaving;
                    changed = true;
                }
    tidy (roll);
    selection.voice = -1;       // a voice whose notes were deleted is still there, but nothing of it is selected
    untag (roll, selection);
    return changed;
}

bool removeNote (Roll& roll, RollSelection& selection, const NoteRef& r)
{
    if (noteAt (roll, r) == nullptr || isLocked (roll, r)) return false;
    tag (roll, selection);
    noteAt (roll, r)->flags |= flagLeaving;
    tidy (roll);
    untag (roll, selection);
    return true;
}

bool move (Roll& roll, RollSelection& selection, const Move& how, const notation::RollLayout* layout)
{
    tag (roll, selection);
    bool changed = false;

    // --- Time: the chords that hold a selected, free note. Nothing goes before 0. ---
    if (! juce::exactlyEqual (how.ms, 0.0))
    {
        double earliest = -1.0;
        auto moves = [] (const Voice& voice, const Chord& chord)
        {
            if ((voice.flags | chord.flags) & flagLocked) return false;
            for (const auto& note : chord.notes)
                if ((note.flags & flagTagged) && ! (note.flags & flagLocked)) return true;
            return false;
        };
        for (const auto& voice : roll.voices)
            for (const auto& chord : voice.chords)
                if (moves (voice, chord)) earliest = earliest < 0.0 ? chord.onset : juce::jmin (earliest, chord.onset);
        const double ms = earliest < 0.0 ? 0.0 : juce::jmax (how.ms, -earliest);
        if (! juce::exactlyEqual (ms, 0.0))
            for (auto& voice : roll.voices)
                for (auto& chord : voice.chords)
                    if (moves (voice, chord))
                    {
                        chord.onset = juce::jmax (0.0, chord.onset + ms);
                        changed = true;
                    }
    }

    // --- Pitch, and with it the voice ---
    if (! juce::exactlyEqual (how.cents, 0.0))
    {
        // The voice whose staves a voice is drawn on (itself, or the first of its ensemble).
        auto stavesOf = [layout] (int v)
        {
            int owner = v;
            while (owner > 0 && ! layout->voices[(size_t) owner].ownsStaves) --owner;
            return owner;
        };
        struct Leaver { Note note; int voice; double onset; };
        std::vector<Leaver> leavers;

        for (int v = 0; v < (int) roll.voices.size(); ++v)
        {
            auto& voice = roll.voices[(size_t) v];
            const bool placed = layout != nullptr && v < (int) layout->voices.size() && ! layout->voices[(size_t) v].hidden;
            for (auto& chord : voice.chords)
                for (auto& note : chord.notes)
                {
                    if (! (note.flags & flagTagged) || locked (voice, chord, note)) continue;
                    const double moved = juce::jlimit (0.0, 14400.0, note.cents + how.cents);
                    changed = true;

                    if (placed && how.mayChangeVoice)
                    {
                        // Where the note would be drawn on its own staves, and whose room that is.
                        const auto& here = layout->voices[(size_t) stavesOf (v)];
                        const double units = notation::unitsOfCents (here, moved);
                        const int there = notation::voiceAtUnits (*layout, units);
                        // It goes over when that is another voice and the note moved towards it (up into a voice above).
                        if (there >= 0 && there != stavesOf (v) && there < (int) roll.voices.size() && (moved - note.cents) * (there - v) < 0.0
                            && ! (roll.voices[(size_t) there].flags & flagLocked))
                        {
                            Note copy = note;
                            copy.cents = snapCents (juce::jlimit (0.0, 14400.0, notation::centsAtUnits (layout->voices[(size_t) there], units)), how.pitchGrid);
                            copy.pitchName.clear();
                            // Stage 4e.1: in a voice of another engine its engine slots mean something else, so they go.
                            if (slots::losesSlots (voice.engine, roll.voices[(size_t) there].engine)) slots::emptyEngineSlots (copy);
                            leavers.push_back ({ std::move (copy), there, chord.onset });
                            note.flags |= flagLeaving;
                            continue;
                        }
                    }
                    const double landed = snapCents (moved, how.pitchGrid);
                    const double octaves = (landed - note.cents) / 1200.0;
                    // bach: a jump by whole octaves keeps the spelling, any other move spells the note anew.
                    if (how.octavesKeepNames && note.pitchName.isNotEmpty() && std::abs (octaves - std::round (octaves)) < 1.0e-9)
                        note.pitchName = nameInOctave (note.pitchName, (int) std::lround (octaves));
                    else
                        note.pitchName.clear();
                    note.cents = landed;
                }
        }

        // The notes that changed voice: into a chord with exactly their onset, or into a chord of their own.
        for (auto& leaver : leavers)
        {
            auto& chords = roll.voices[(size_t) leaver.voice].chords;
            Chord* into = nullptr;
            for (auto& chord : chords)
                if (juce::exactlyEqual (chord.onset, leaver.onset) && ! (chord.flags & flagLocked)) { into = &chord; break; }
            if (into == nullptr)
            {
                Chord made;
                made.onset = leaver.onset;
                chords.push_back (std::move (made));
                into = &chords.back();
            }
            into->notes.push_back (std::move (leaver.note));
        }
    }

    tidy (roll);
    untag (roll, selection);
    return changed;
}

bool changeDuration (Roll& roll, const RollSelection& selection, double ms)
{
    return forEachFree (roll, selection, [ms] (Chord&, Note& note)
    {
        const double wanted = juce::jmax (1.0, note.duration + ms);
        if (juce::exactlyEqual (wanted, note.duration)) return false;
        note.duration = wanted;
        return true;
    });
}

bool trimEnd (Roll& roll, const RollSelection& selection, double ms)
{
    return forEachFree (roll, selection, [ms] (Chord&, Note& note)
    {
        const double wanted = juce::jmax (1.0, note.duration + ms);
        if (juce::exactlyEqual (wanted, note.duration)) return false;
        keepGlideTimes (note, 0.0, wanted);
        note.duration = wanted;
        return true;
    });
}

bool trimStart (Roll& roll, RollSelection& selection, double ms)
{
    tag (roll, selection);
    bool changed = false;
    for (auto& voice : roll.voices)
        for (auto& chord : voice.chords)
        {
            if ((voice.flags | chord.flags) & flagLocked) continue;
            // How far this chord's start may move: not before 0, and every selected note keeps at least 1 ms.
            double by = juce::jmax (ms, -chord.onset);
            bool any = false;
            for (const auto& note : chord.notes)
                if ((note.flags & flagTagged) && ! (note.flags & flagLocked))
                {
                    by = juce::jmin (by, note.duration - 1.0);
                    any = true;
                }
            if (! any || juce::exactlyEqual (by, 0.0)) continue;
            for (auto& note : chord.notes)
                if ((note.flags & flagTagged) && ! (note.flags & flagLocked))
                {
                    keepGlideTimes (note, by, note.duration - by);
                    note.duration -= by;
                }
            chord.onset += by;
            changed = true;
        }
    tidy (roll);
    untag (roll, selection);
    return changed;
}

bool moveTail (Roll& roll, const RollSelection& selection, double cents, double pitchGrid)
{
    if (juce::exactlyEqual (cents, 0.0)) return false;
    return forEachFree (roll, selection, [cents, pitchGrid] (Chord&, Note& note)
    {
        if (note.breakpoints.size() < 2)
        {
            note.breakpoints.clear();
            note.breakpoints.push_back ({ 0.0, 0.0, 0.0, false, 0 });
            note.breakpoints.push_back ({ 1.0, 0.0, 0.0, false, 0 });
        }
        auto& tail = note.breakpoints.back();
        tail.cents = snapCents (juce::jlimit (0.0, 14400.0, note.cents + tail.cents + cents), pitchGrid) - note.cents;
        // A tail back at the head's pitch, with nothing in between: no glide any more.
        if (note.breakpoints.size() == 2 && std::abs (tail.cents) < 1.0e-9) note.breakpoints.clear();
        return true;
    });
}

// --- Stage 4e.2: glide points and tails -----------------------------------------------------

namespace
{
    /** A note whose line is straight and level again needs no points. */
    void tidyGlide (Note& note)
    {
        auto& b = note.breakpoints;
        if (b.size() == 2 && std::abs (b.back().cents) < 1.0e-9) b.clear();
    }

    /** Head and tail, for a note that had no points. */
    void openGlide (Note& note)
    {
        if (note.breakpoints.size() >= 2) return;
        note.breakpoints.clear();
        note.breakpoints.push_back ({ 0.0, 0.0, 0.0, false, 0 });
        note.breakpoints.push_back ({ 1.0, 0.0, 0.0, false, 0 });
    }

    Note* freeNoteAt (Roll& roll, const NoteRef& r)
    {
        auto* note = noteAt (roll, r);
        if (note == nullptr || locked (roll.voices[(size_t) r.voice], roll.voices[(size_t) r.voice].chords[(size_t) r.chord], *note)) return nullptr;
        return note;
    }
}

bool onlyTails (const RollSelection& selection)
{
    if (selection.points.empty()) return false;
    for (const auto& p : selection.points)
        if (! p.isTail()) return false;
    return true;
}

RollSelection notesOfTails (const RollSelection& selection)
{
    RollSelection notes;
    for (const auto& p : selection.points)
        if (p.isTail()) notes.notes.insert (p.owner());
    return notes;
}

int addPoint (Roll& roll, const NoteRef& r, double position)
{
    auto* note = freeNoteAt (roll, r);
    if (note == nullptr || ! (position > 0.0 && position < 1.0) || note->duration <= 0.0) return -1;
    openGlide (*note);
    auto& b = note->breakpoints;
    for (size_t k = 1; k < b.size(); ++k)
    {
        if (b[k].position <= position) continue;
        const auto& before = b[k - 1];
        auto& after = b[k];
        const double span = after.position - before.position;
        const double t = span > 0.0 ? (position - before.position) / span : 0.0;
        Breakpoint made;
        made.position = position;
        if (std::abs (after.slope) < 1.0e-5)
            made.cents = before.cents + t * (after.cents - before.cents);
        else
        {
            // As bach: on the curve, and both halves get half the slope.
            made.cents = before.cents + (after.cents - before.cents) * notation::slopeCurve (t, after.slope);
            after.slope *= 0.5;
            made.slope = after.slope;
        }
        b.insert (b.begin() + (std::ptrdiff_t) k, made);
        return (int) k;
    }
    return -1;
}

bool removePoint (Roll& roll, const PointRef& r)
{
    auto* note = freeNoteAt (roll, r.owner());
    if (note == nullptr) return false;
    auto& b = note->breakpoints;
    if (r.isTail())
    {
        if (b.size() < 2 || (std::abs (b.back().cents) < 1.0e-9 && std::abs (b.back().slope) < 1.0e-9)) return false;
        b.back().cents = 0.0;
        b.back().slope = 0.0;
    }
    else
    {
        if (r.point < 1 || r.point + 1 >= (int) b.size()) return false;
        b.erase (b.begin() + r.point);
    }
    tidyGlide (*note);
    return true;
}

bool removePoints (Roll& roll, RollSelection& selection)
{
    bool changed = false;
    // From the last point of a note to its first: the indices of those still to go stay right.
    for (auto it = selection.points.rbegin(); it != selection.points.rend(); ++it)
        changed |= removePoint (roll, *it);
    if (! changed) return false;
    for (auto it = selection.points.begin(); it != selection.points.end();)
        it = it->isTail() ? std::next (it) : selection.points.erase (it);
    return true;
}

bool movePoints (Roll& roll, const RollSelection& selection, double ms, double cents, double pitchGrid, bool trim)
{
    bool changed = false;
    const bool inTime = ! juce::exactlyEqual (ms, 0.0), inPitch = ! juce::exactlyEqual (cents, 0.0);
    if (! inTime && ! inPitch) return false;

    // The points between head and tail. Those of one note in the order in which none runs into a neighbour that
    // has yet to move: later in time, the last one first.
    std::vector<PointRef> inner;
    for (const auto& p : selection.points)
        if (! p.isTail()) inner.push_back (p);
    if (ms > 0.0) std::reverse (inner.begin(), inner.end());
    for (const auto& p : inner)
    {
        auto* note = freeNoteAt (roll, p.owner());
        if (note == nullptr || p.point < 1 || p.point + 1 >= (int) note->breakpoints.size()) continue;
        auto& b = note->breakpoints;
        auto& point = b[(size_t) p.point];
        if (inTime && note->duration > 0.0)
        {
            const double room = 1.0e-4;
            const double low = b[(size_t) p.point - 1].position + room, high = b[(size_t) p.point + 1].position - room;
            if (high > low) point.position = juce::jlimit (low, high, point.position + ms / note->duration);
        }
        if (inPitch) point.cents = snapCents (juce::jlimit (0.0, 14400.0, note->cents + point.cents + cents), pitchGrid) - note->cents;
        changed = true;
    }

    // The tails: the duration of their notes, and the pitch they glide to.
    const auto tails = notesOfTails (selection);
    if (! tails.notes.empty())
    {
        if (inTime)  changed |= trim ? trimEnd (roll, tails, ms) : changeDuration (roll, tails, ms);
        if (inPitch) changed |= moveTail (roll, tails, cents, pitchGrid);
    }
    return changed;
}

int segmentAt (const Roll& roll, const NoteRef& r, double position)
{
    const auto* note = noteAt (roll, r);
    if (note == nullptr || note->breakpoints.size() < 2) return -1;
    const auto& b = note->breakpoints;
    for (size_t k = 1; k < b.size(); ++k)
        if (b[k].position > position) return (int) k;
    return (int) b.size() - 1;
}

bool changeSlope (Roll& roll, const NoteRef& r, int point, double delta)
{
    auto* note = freeNoteAt (roll, r);
    if (note == nullptr || point < 1 || point >= (int) note->breakpoints.size() || juce::exactlyEqual (delta, 0.0)) return false;
    auto& b = note->breakpoints;
    auto& to = b[(size_t) point];
    // bach's `change_breakpoint_slope`: the hand's way up bends the line upward, whichever way the segment goes.
    const double wanted = juce::jlimit (-1.0, 1.0, to.slope + (to.cents <= b[(size_t) point - 1].cents ? 1.0 : -1.0) * delta);
    if (juce::exactlyEqual (wanted, to.slope)) return false;
    to.slope = wanted;
    return true;
}

bool resetSlopes (Roll& roll, const RollSelection& selection)
{
    bool changed = false;
    for (const auto& p : selection.points)
    {
        auto* note = freeNoteAt (roll, p.owner());
        if (note == nullptr || note->breakpoints.size() < 2) continue;
        const int index = p.isTail() ? (int) note->breakpoints.size() - 1 : p.point;
        if (index < 1 || index >= (int) note->breakpoints.size()) continue;
        auto& slope = note->breakpoints[(size_t) index].slope;
        if (std::abs (slope) < 1.0e-12) continue;
        slope = 0.0;
        changed = true;
    }
    return changed;
}

bool setPoint (Roll& roll, const PointRef& r, const double* ms, const double* cents, const double* slope)
{
    auto* note = freeNoteAt (roll, r.owner());
    if (note == nullptr) return false;
    if (r.isTail()) openGlide (*note);
    auto& b = note->breakpoints;
    const int index = r.isTail() ? (int) b.size() - 1 : r.point;
    if (index < 1 || index >= (int) b.size()) return false;
    auto& point = b[(size_t) index];
    const auto before = point;
    if (ms != nullptr && ! r.isTail() && note->duration > 0.0)
    {
        const double room = 1.0e-4;
        const double low = b[(size_t) index - 1].position + room, high = b[(size_t) index + 1].position - room;
        if (high > low) point.position = juce::jlimit (low, high, *ms / note->duration);
    }
    if (cents != nullptr) point.cents = juce::jlimit (0.0, 14400.0, note->cents + *cents) - note->cents;
    if (slope != nullptr) point.slope = juce::jlimit (-1.0, 1.0, *slope);
    const bool changed = std::abs (point.position - before.position) > 1.0e-12 || std::abs (point.cents - before.cents) > 1.0e-9
                         || std::abs (point.slope - before.slope) > 1.0e-12;
    tidyGlide (*note);
    return changed;
}

LineClip copyLine (const Roll& roll, const NoteRef& r)
{
    LineClip clip;
    if (const auto* note = noteAt (roll, r))
    {
        clip.points = note->breakpoints;
        clip.filled = true;
    }
    return clip;
}

bool pasteLine (Roll& roll, const RollSelection& selection, const LineClip& clip)
{
    if (! clip.filled) return false;
    return forEachFree (roll, selection, [&clip] (Chord&, Note& note)
    {
        const auto same = [] (const std::vector<Breakpoint>& a, const std::vector<Breakpoint>& b)
        {
            if (a.size() != b.size()) return false;
            for (size_t i = 0; i < a.size(); ++i)
                if (std::abs (a[i].position - b[i].position) > 1.0e-12 || std::abs (a[i].cents - b[i].cents) > 1.0e-9 || std::abs (a[i].slope - b[i].slope) > 1.0e-12) return false;
            return true;
        };
        if (same (note.breakpoints, clip.points)) return false;
        note.breakpoints = clip.points;
        // A pitch of the line may not leave the range of pitches: kept within it, as a drag does.
        for (auto& point : note.breakpoints) point.cents = juce::jlimit (0.0, 14400.0, note.cents + point.cents) - note.cents;
        tidyGlide (note);
        return true;
    });
}

bool changeVelocity (Roll& roll, const RollSelection& selection, double amount)
{
    return forEachFree (roll, selection, [amount] (Chord&, Note& note)
    {
        const int wanted = juce::jlimit (1, 127, juce::roundToInt (note.velocity + amount));
        if (wanted == note.velocity) return false;
        note.velocity = wanted;
        return true;
    });
}

bool copyNotes (Roll& roll, RollSelection& selection, bool intoSameChords)
{
    bool changed = false;
    RollSelection copies;       // filled through the marks, once everything stands where it will stand
    for (int v = 0; v < (int) roll.voices.size(); ++v)
    {
        auto& chords = roll.voices[(size_t) v].chords;
        for (int c = (int) chords.size() - 1; c >= 0; --c)          // from the back: a new chord does not shift what is still to come
        {
            std::vector<Note> made;
            for (int n = 0; n < (int) chords[(size_t) c].notes.size(); ++n)
                if (selection.voice == v || selection.has ({ v, c, n }))
                {
                    Note copy = chords[(size_t) c].notes[(size_t) n];
                    copy.flags |= flagTagged;
                    made.push_back (std::move (copy));
                }
            if (made.empty()) continue;
            changed = true;
            if (intoSameChords)
                for (auto& note : made) chords[(size_t) c].notes.push_back (std::move (note));
            else
            {
                auto chord = chords[(size_t) c].withoutNotes();
                chord.notes = std::move (made);
                chords.insert (chords.begin() + c + 1, std::move (chord));
            }
        }
    }
    selection.voice = -1;
    untag (roll, copies);
    if (changed) selection = copies;
    return changed;
}

bool dilateTime (Roll& roll, RollSelection& selection, double factor, double fixedMs, double rightMs)
{
    if (juce::exactlyEqual (factor, 1.0) || factor <= 0.0) return false;
    tag (roll, selection);
    bool changed = false;
    for (auto& voice : roll.voices)
        for (auto& chord : voice.chords)
        {
            if ((voice.flags | chord.flags) & flagLocked) continue;
            const double before = chord.onset;
            bool any = false;
            for (auto& note : chord.notes)
            {
                if (! (note.flags & flagTagged) || (note.flags & flagLocked)) continue;
                any = true;
                if (before + note.duration <= rightMs + 1.0e-9) note.duration *= factor;
                else if (before <= rightMs)                     note.duration = (before + note.duration - rightMs) + (rightMs - before) * factor;
                note.duration = juce::jmax (1.0, note.duration);
            }
            if (! any) continue;
            chord.onset = juce::jmax (0.0, fixedMs + (before - fixedMs) * factor);
            changed = true;
        }
    tidy (roll);
    untag (roll, selection);
    return changed;
}

bool dilatePitch (Roll& roll, const RollSelection& selection, double factor, double fixedUnits, const notation::RollLayout& layout)
{
    if (juce::exactlyEqual (factor, 1.0) || factor <= 0.0) return false;
    bool changed = false;
    for (int v = 0; v < (int) roll.voices.size() && v < (int) layout.voices.size(); ++v)
    {
        if (selection.voice >= 0 && selection.voice != v) continue;
        auto& voice = roll.voices[(size_t) v];
        int owner = v;
        while (owner > 0 && ! layout.voices[(size_t) owner].ownsStaves) --owner;
        const double fixed = notation::centsAtUnits (layout.voices[(size_t) owner], fixedUnits);
        for (int c = 0; c < (int) voice.chords.size(); ++c)
        {
            auto& chord = voice.chords[(size_t) c];
            for (int n = 0; n < (int) chord.notes.size(); ++n)
            {
                auto& note = chord.notes[(size_t) n];
                if (! (selection.voice == v || selection.has ({ v, c, n })) || locked (voice, chord, note)) continue;
                note.cents = juce::jlimit (0.0, 14400.0, fixed + (note.cents - fixed) * factor);
                note.pitchName.clear();
                changed = true;
            }
        }
    }
    return changed;
}

bool slice (Roll& roll, RollSelection& selection, const NoteRef& r, double ms)
{
    auto* note = noteAt (roll, r);
    if (note == nullptr || isLocked (roll, r)) return false;
    auto& chord = roll.voices[(size_t) r.voice].chords[(size_t) r.chord];
    const double first = ms - chord.onset;
    if (first < 1.0 || first > note->duration - 1.0) return false;

    tag (roll, selection);
    const double cut = first / note->duration;
    Note second = *note;
    second.flags &= ~flagTagged;
    second.duration = note->duration - first;

    if (note->breakpoints.size() >= 2)
    {
        // The glide is cut where it stands at that moment: the first half ends there, the second begins there.
        const double at = glideAt (*note, cut);
        std::vector<Breakpoint> before, after;
        before.push_back (note->breakpoints.front());
        after.push_back ({ 0.0, 0.0, 0.0, false, 0 });
        for (size_t i = 1; i + 1 < note->breakpoints.size(); ++i)
        {
            auto point = note->breakpoints[i];
            if (point.position < cut)       { point.position /= cut; before.push_back (point); }
            else if (point.position > cut)  { point.position = (point.position - cut) / (1.0 - cut); point.cents -= at; after.push_back (point); }
        }
        auto tail = note->breakpoints.back();
        auto firstTail = tail;
        firstTail.cents = at;
        before.push_back (firstTail);
        tail.cents -= at;
        after.push_back (tail);
        const auto plain = [] (const std::vector<Breakpoint>& points) { return points.size() == 2 && std::abs (points.back().cents) < 1.0e-9; };
        note->breakpoints = plain (before) ? std::vector<Breakpoint>() : before;
        second.breakpoints = plain (after) ? std::vector<Breakpoint>() : after;
        second.cents = juce::jlimit (0.0, 14400.0, note->cents + at);
        if (std::abs (at) > 1.0e-9) second.pitchName.clear();
    }
    // Stage 4e.4: the curves that lie along the note are cut at the same moment (bach's `slice_note`).
    curves::slice (roll, note->duration, first, *note, second);
    // Stage 4e.6: the second half does not say the dynamics, the lyrics and the annotation again.
    dynamics::afterSlice (roll, second);
    note->duration = first;

    auto made = chord.withoutNotes();
    made.onset = ms;
    made.notes.push_back (std::move (second));
    roll.voices[(size_t) r.voice].chords.push_back (std::move (made));
    tidy (roll);
    untag (roll, selection);
    return true;
}

// --- Stage 4c.1: the keys on notes -----------------------------------------------------

double keyStepMs (double zoomAcross, bool fast)
{
    return juce::jmax (1.0, std::round ((fast ? 5.0 : 1.0) * 20.0 / juce::jmax (0.001, zoomAcross)));
}

bool setPitchClass (Roll& roll, const RollSelection& selection, int degree)
{
    static constexpr double centsOfDegree[7] = { 0.0, 200.0, 400.0, 500.0, 700.0, 900.0, 1100.0 };
    if (degree < 0 || degree > 6) return false;
    return forEachFree (roll, selection, [degree] (Chord&, Note& note)
    {
        // As bach: the letter in the note's own octave, or an octave further when that lies nearer.
        double wanted = centsOfDegree[degree] + 1200.0 * std::floor (note.cents / 1200.0);
        if (std::abs (wanted + 1200.0 - note.cents) < std::abs (wanted - note.cents))        wanted += 1200.0;
        else if (std::abs (wanted - 1200.0 - note.cents) < std::abs (wanted - note.cents))   wanted -= 1200.0;
        if (juce::exactlyEqual (wanted, note.cents) && note.pitchName.isEmpty()) return false;
        note.cents = wanted;
        note.pitchName.clear();
        return true;
    });
}

bool snapPitches (Roll& roll, const RollSelection& selection, double grid)
{
    if (grid <= 0.0) return false;
    const int division = juce::roundToInt (200.0 / grid);
    return forEachFree (roll, selection, [grid, division] (Chord&, Note& note)
    {
        const double wanted = snapCents (note.cents, grid);
        if (juce::exactlyEqual (wanted, note.cents)) return false;
        const auto nameBefore = note.pitchName;
        note.cents = wanted;
        rename (note, nameBefore, division);
        return true;
    });
}

bool respell (Roll& roll, const NoteRef& r, const notation::Spelling& wanted, int toneDivision)
{
    auto* note = noteAt (roll, r);
    if (note == nullptr || isLocked (roll, r)) return false;
    const auto possible = notation::spellings (note->cents, toneDivision);
    if (std::find (possible.begin(), possible.end(), wanted) == possible.end()) return false;
    const auto name = wanted == possible.front() ? juce::String() : notation::pitchNameFor (wanted, note->cents);
    if (name.isEmpty() && ! (wanted == possible.front())) return false;         // a pitch off the eighth tones has no other spelling
    if (name == note->pitchName) return false;
    note->pitchName = name;
    return true;
}

bool respellNext (Roll& roll, const RollSelection& selection, int toneDivision)
{
    return forEachFree (roll, selection, [toneDivision] (Chord&, Note& note)
    {
        const auto possible = notation::spellings (note.cents, toneDivision);
        const auto now = notation::spellAs (note.pitchName, note.cents, toneDivision);
        size_t at = 0;
        while (at < possible.size() && ! (possible[at] == now)) ++at;
        // From a spelling that is not in the list (one the file gave with a larger sign): to the automatic one.
        for (size_t tried = 1; tried <= possible.size(); ++tried)
        {
            const auto& next = possible[(at < possible.size() ? at + tried : tried - 1) % possible.size()];
            const auto name = next == possible.front() ? juce::String() : notation::pitchNameFor (next, note.cents);
            if (name.isEmpty() && ! (next == possible.front())) continue;
            if (name == note.pitchName) return false;
            note.pitchName = name;
            return true;
        }
        return false;
    });
}

bool retranscribe (Roll& roll, const RollSelection& selection)
{
    return forEachFree (roll, selection, [] (Chord&, Note& note)
    {
        if (note.pitchName.isEmpty()) return false;
        note.pitchName.clear();
        return true;
    });
}

// --- Stage 4c.2: the time grid ----------------------------------------------------------

double snapMs (double ms, double step)
{
    if (step <= 0.0) return juce::jmax (0.0, ms);
    return juce::jmax (0.0, std::round (ms / step) * step);
}

bool snapOnsets (Roll& roll, RollSelection& selection, double step)
{
    TimeGrid grid;
    grid.step = step;
    return snapOnsets (roll, selection, grid);
}

bool snapTails (Roll& roll, const RollSelection& selection, double step)
{
    TimeGrid grid;
    grid.step = step;
    return snapTails (roll, selection, grid);
}

// --- Stage 11e: a grid that need not be even --------------------------------------------

double TimeGrid::snap (double ms) const
{
    if (lines.empty()) return snapMs (ms, step);
    if (ms < lines.front() || ms > lines.back()) return juce::jmax (0.0, ms);
    const auto above = std::lower_bound (lines.begin(), lines.end(), ms);
    if (above == lines.begin()) return juce::jmax (0.0, *above);
    const double low = *(above - 1), high = *above;
    return juce::jmax (0.0, ms - low <= high - ms ? low : high);
}

double TimeGrid::next (double ms, int direction) const
{
    const double same = 1.0e-6;
    if (lines.empty())
    {
        if (step <= 0.0) return ms;
        const double on = std::round (ms / step) * step;
        const double from = std::abs (on - ms) < same ? on : (direction > 0 ? std::floor (ms / step) * step : std::ceil (ms / step) * step);
        return juce::jmax (0.0, from + (direction > 0 ? step : -step));
    }
    if (direction > 0)
    {
        const auto above = std::upper_bound (lines.begin(), lines.end(), ms + same);
        return above == lines.end() ? ms : *above;
    }
    const auto notBelow = std::lower_bound (lines.begin(), lines.end(), ms - same);
    return notBelow == lines.begin() ? ms : juce::jmax (0.0, *(notBelow - 1));
}

double TimeGrid::stepAt (double ms) const
{
    if (lines.size() < 2) return lines.empty() ? juce::jmax (0.0, step) : 0.0;
    auto above = std::upper_bound (lines.begin(), lines.end(), ms);
    if (above == lines.begin()) ++above;
    if (above == lines.end()) --above;
    return *above - *(above - 1);
}

bool snapOnsets (Roll& roll, RollSelection& selection, const TimeGrid& grid)
{
    if (! grid.isOn()) return false;
    tag (roll, selection);
    bool any = false;
    for (auto& voice : roll.voices)
    {
        if ((voice.flags & flagLocked) != 0) continue;
        for (auto& chord : voice.chords)
        {
            if ((chord.flags & flagLocked) != 0) continue;
            bool chosen = false, free = false;
            for (const auto& note : chord.notes)
                if ((note.flags & flagTagged) != 0) { chosen = true; free = free || (note.flags & flagLocked) == 0; }
            if (! chosen || ! free) continue;
            const double wanted = grid.snap (chord.onset);
            if (juce::exactlyEqual (wanted, chord.onset)) continue;
            chord.onset = wanted;
            any = true;
        }
    }
    tidy (roll);
    untag (roll, selection);
    return any;
}

bool snapTails (Roll& roll, const RollSelection& selection, const TimeGrid& grid)
{
    if (! grid.isOn()) return false;
    return forEachFree (roll, selection, [&grid] (Chord& chord, Note& note)
    {
        double end = grid.snap (chord.onset + note.duration);
        if (end <= chord.onset + 1.0e-6) end = grid.next (chord.onset, 1);      // the line the note starts on is no end for it
        if (end <= chord.onset + 1.0e-6) return false;
        const double wanted = juce::jmax (1.0, end - chord.onset);
        if (std::abs (wanted - note.duration) < 1.0e-9) return false;
        note.duration = wanted;
        return true;
    });
}

double firstOnset (const Roll& roll, const RollSelection& selection)
{
    double first = -1.0;
    for (const auto& ref : selection.notes)
    {
        if (ref.voice < 0 || ref.voice >= (int) roll.voices.size()) continue;
        const auto& voice = roll.voices[(size_t) ref.voice];
        if (ref.chord < 0 || ref.chord >= (int) voice.chords.size()) continue;
        const auto& chord = voice.chords[(size_t) ref.chord];
        if (((voice.flags | chord.flags) & flagLocked) != 0) continue;
        if (first < 0.0 || chord.onset < first) first = chord.onset;
    }
    return first;
}

bool retime (Roll& roll, RollSelection& selection, const std::function<double (double)>& to)
{
    if (to == nullptr) return false;
    tag (roll, selection);
    bool any = false;
    for (auto& voice : roll.voices)
    {
        if ((voice.flags & flagLocked) != 0) continue;
        for (auto& chord : voice.chords)
        {
            if ((chord.flags & flagLocked) != 0) continue;
            bool chosen = false, free = false;
            for (const auto& note : chord.notes)
                if ((note.flags & flagTagged) != 0) { chosen = true; free = free || (note.flags & flagLocked) == 0; }
            if (! chosen || ! free) continue;
            const double onset = juce::jmax (0.0, to (chord.onset));
            for (auto& note : chord.notes)
            {
                const double wanted = juce::jmax (1.0, to (chord.onset + note.duration) - onset);
                if (std::abs (wanted - note.duration) > 1.0e-9) { note.duration = wanted; any = true; }
            }
            if (std::abs (onset - chord.onset) > 1.0e-9) { chord.onset = onset; any = true; }
        }
    }
    tidy (roll);
    untag (roll, selection);
    return any;
}

bool retimeEnds (Roll& roll, const RollSelection& selection, const std::function<double (double)>& to, bool trim)
{
    if (to == nullptr) return false;
    return forEachFree (roll, selection, [&to, trim] (Chord& chord, Note& note)
    {
        const double end = to (chord.onset + note.duration);
        if (end <= chord.onset + 1.0e-6) return false;
        const double wanted = juce::jmax (1.0, end - chord.onset);
        if (std::abs (wanted - note.duration) < 1.0e-9) return false;
        if (trim) keepGlideTimes (note, 0.0, wanted);
        note.duration = wanted;
        return true;
    });
}

// --- Stage 4c.2: entry note by note ------------------------------------------------------

int chordAtOnset (const Roll& roll, int voice, double ms, double tolerance)
{
    if (voice < 0 || voice >= (int) roll.voices.size()) return -1;
    const auto& chords = roll.voices[(size_t) voice].chords;
    for (size_t c = 0; c < chords.size(); ++c)
        if (chords[c].onset >= ms - tolerance && chords[c].onset <= ms + tolerance) return (int) c;
    return -1;
}

double endOf (const Chord& chord)
{
    double longest = 0.0;
    for (const auto& note : chord.notes) longest = juce::jmax (longest, note.duration);
    return chord.onset + longest;
}

double nearestOfLetter (double around, int degree)
{
    static constexpr double centsOfDegree[7] = { 0.0, 200.0, 400.0, 500.0, 700.0, 900.0, 1100.0 };
    double wanted = centsOfDegree[juce::jlimit (0, 6, degree)] + 1200.0 * std::floor (around / 1200.0);
    if (std::abs (wanted + 1200.0 - around) < std::abs (wanted - around))        wanted += 1200.0;
    else if (std::abs (wanted - 1200.0 - around) < std::abs (wanted - around))   wanted -= 1200.0;
    return wanted;
}

int noteOnCursor (const Chord& chord, double cursorCents, int toneDivision)
{
    for (size_t n = 0; n < chord.notes.size(); ++n)
    {
        const auto drawn = notation::spellAs (chord.notes[n].pitchName, chord.notes[n].cents, toneDivision);
        if (std::abs (notation::centsOf ({ drawn.steps, 0 }) - cursorCents) < 0.5) return (int) n;
    }
    return -1;
}

namespace
{
    Chord* freeChord (Roll& roll, int voice, int chord)
    {
        if (voice < 0 || voice >= (int) roll.voices.size()) return nullptr;
        auto& v = roll.voices[(size_t) voice];
        if ((v.flags & flagLocked) != 0 || chord < 0 || chord >= (int) v.chords.size()) return nullptr;
        return (v.chords[(size_t) chord].flags & flagLocked) != 0 ? nullptr : &v.chords[(size_t) chord];
    }

    /** The note on the cursor alone, or all of them when none is drawn there (as bach). */
    template <typename Do>
    bool onCursorOrAll (Chord& chord, double cursorCents, int toneDivision, Do&& change)
    {
        const int at = noteOnCursor (chord, cursorCents, toneDivision);
        bool any = false;
        for (size_t n = 0; n < chord.notes.size(); ++n)
            if ((at < 0 || at == (int) n) && (chord.notes[n].flags & flagLocked) == 0)
                any = change (chord.notes[n]) || any;
        return any;
    }
}

bool linearPitch (Roll& roll, int voice, int chord, double cursorCents, int degree, int toneDivision)
{
    auto* c = freeChord (roll, voice, chord);
    if (c == nullptr || degree < 0 || degree > 6) return false;
    const double wanted = nearestOfLetter (cursorCents, degree);
    return onCursorOrAll (*c, cursorCents, toneDivision, [wanted] (Note& note)
    {
        if (juce::exactlyEqual (note.cents, wanted) && note.pitchName.isEmpty()) return false;
        note.cents = wanted;
        note.pitchName.clear();
        return true;
    });
}

bool linearAlter (Roll& roll, int voice, int chord, double cursorCents, int direction, int toneDivision)
{
    auto* c = freeChord (roll, voice, chord);
    if (c == nullptr || direction == 0 || toneDivision < 1) return false;
    const double step = 200.0 / toneDivision * (direction > 0 ? 1.0 : -1.0);
    return onCursorOrAll (*c, cursorCents, toneDivision, [step, toneDivision] (Note& note)
    {
        // The letter it is drawn with stays, as far as a sign reaches (bach: the same degree, the alteration a step on).
        const auto drawn = notation::spellAs (note.pitchName, note.cents, toneDivision);
        note.cents = juce::jlimit (0.0, 12700.0, note.cents + step);
        const double off = (note.cents - notation::centsOf ({ drawn.steps, 0 })) / 25.0;
        const bool reaches = std::abs (off - std::round (off)) < 1.0e-6 && std::abs (off) <= 8.0;
        const notation::Spelling kept { drawn.steps, (int) std::lround (off) };
        note.pitchName = reaches && ! (kept == notation::spell (note.cents, toneDivision)) ? notation::pitchNameFor (kept, note.cents) : juce::String();
        return true;
    });
}

bool linearDuration (Roll& roll, int voice, int chord, double duration)
{
    auto* c = freeChord (roll, voice, chord);
    if (c == nullptr || duration < 1.0) return false;
    bool any = false;
    for (auto& note : c->notes)
        if ((note.flags & flagLocked) == 0 && std::abs (note.duration - duration) > 1.0e-9) { note.duration = duration; any = true; }
    return any;
}

bool linearStretch (Roll& roll, int voice, int chord, double ms, double factor)
{
    auto* c = freeChord (roll, voice, chord);
    if (c == nullptr) return false;
    bool any = false;
    for (auto& note : c->notes)
    {
        if ((note.flags & flagLocked) != 0) continue;
        const double wanted = juce::jmax (1.0, juce::exactlyEqual (factor, 1.0) ? std::round (note.duration + ms) : note.duration * factor);
        if (std::abs (wanted - note.duration) > 1.0e-9) { note.duration = wanted; any = true; }
    }
    return any;
}

bool linearAddNote (Roll& roll, int voice, int chord, double cursorCents, int velocity)
{
    auto* c = freeChord (roll, voice, chord);
    if (c == nullptr || c->notes.empty()) return false;
    for (const auto& note : c->notes)
        if (std::abs (note.cents - cursorCents) < 0.5) return false;
    Note added;
    added.cents = cursorCents;
    added.duration = c->notes.front().duration;
    added.velocity = juce::jlimit (1, 127, velocity);
    c->notes.push_back (added);
    return true;
}

bool linearDeleteChord (Roll& roll, int voice, int chord)
{
    if (freeChord (roll, voice, chord) == nullptr) return false;
    auto& chords = roll.voices[(size_t) voice].chords;
    for (const auto& note : chords[(size_t) chord].notes)
        if ((note.flags & flagLocked) != 0) return false;
    chords.erase (chords.begin() + chord);
    return true;
}

bool linearDeleteNote (Roll& roll, int voice, int chord, double cursorCents, int toneDivision)
{
    auto* c = freeChord (roll, voice, chord);
    if (c == nullptr) return false;
    const int at = noteOnCursor (*c, cursorCents, toneDivision);
    if (at < 0 || (c->notes[(size_t) at].flags & flagLocked) != 0) return false;
    if (c->notes.size() == 1) return linearDeleteChord (roll, voice, chord);
    c->notes.erase (c->notes.begin() + at);
    return true;
}

// --- Stage 4d.1: copy and paste, align, distribute, legato, ripple delete ---------------------

bool Clip::isEmpty() const
{
    return firstVoice() < 0;
}

int Clip::numNotes() const
{
    int count = 0;
    for (const auto& chords : voices)
        for (const auto& chord : chords) count += (int) chord.notes.size();
    return count;
}

int Clip::firstVoice() const
{
    for (int v = 0; v < (int) voices.size(); ++v)
        if (! voices[(size_t) v].empty()) return v;
    return -1;
}

int topmostVoice (const RollSelection& selection)
{
    if (selection.voice >= 0) return selection.voice;
    return selection.notes.empty() ? -1 : selection.notes.begin()->voice;
}

namespace
{
    /** True when the chord has a note that is selected. */
    bool touched (const RollSelection& selection, int v, int c, const Chord& chord)
    {
        if (selection.voice == v) return ! chord.notes.empty();
        for (int n = 0; n < (int) chord.notes.size(); ++n)
            if (selection.has ({ v, c, n })) return true;
        return false;
    }

    bool hasTagged (const Chord& chord)
    {
        for (const auto& note : chord.notes)
            if (note.flags & flagTagged) return true;
        return false;
    }

    /** A chord that may be moved: neither it nor its voice is locked, and not every selected note of it is. */
    bool mayMove (const Voice& voice, const Chord& chord)
    {
        if ((voice.flags | chord.flags) & flagLocked) return false;
        for (const auto& note : chord.notes)
            if ((note.flags & flagTagged) && ! (note.flags & flagLocked)) return true;
        return false;
    }
}

bool onsetSpan (const Roll& roll, const RollSelection& selection, double& first, double& last)
{
    bool any = false;
    for (int v = 0; v < (int) roll.voices.size(); ++v)
    {
        const auto& chords = roll.voices[(size_t) v].chords;
        for (int c = 0; c < (int) chords.size(); ++c)
            if (touched (selection, v, c, chords[(size_t) c]))
            {
                const double onset = chords[(size_t) c].onset;
                first = any ? juce::jmin (first, onset) : onset;
                last = any ? juce::jmax (last, onset) : onset;
                any = true;
            }
    }
    return any;
}

Clip copy (const Roll& roll, const RollSelection& selection)
{
    Clip clip;
    clip.voices.resize (roll.voices.size());
    for (const auto& voice : roll.voices) clip.engines.push_back (voice.engine);
    bool any = false;
    for (int v = 0; v < (int) roll.voices.size(); ++v)
    {
        const auto& chords = roll.voices[(size_t) v].chords;
        for (int c = 0; c < (int) chords.size(); ++c)
        {
            std::vector<Note> taken;
            for (int n = 0; n < (int) chords[(size_t) c].notes.size(); ++n)
                if (selection.voice == v || selection.has ({ v, c, n }))
                    taken.push_back (chords[(size_t) c].notes[(size_t) n]);
            if (taken.empty()) continue;
            auto chord = chords[(size_t) c].withoutNotes();
            chord.notes = std::move (taken);
            clip.onset = any ? juce::jmin (clip.onset, chord.onset) : chord.onset;
            any = true;
            clip.voices[(size_t) v].push_back (std::move (chord));
        }
    }
    while (! clip.voices.empty() && clip.voices.back().empty()) clip.voices.pop_back();
    return clip;
}

bool paste (Roll& roll, RollSelection& selection, const Clip& clip, bool keepOnsets, double ms, int firstVoice)
{
    const int clipFirst = clip.firstVoice();
    if (clipFirst < 0) return false;
    const int shift = firstVoice < 0 ? 0 : firstVoice - clipFirst;
    const double delta = keepOnsets ? 0.0 : juce::jmax (0.0, ms) - clip.onset;

    bool changed = false;
    for (int v = clipFirst; v < (int) clip.voices.size(); ++v)
    {
        const int target = v + shift;
        if (target < 0 || target >= (int) roll.voices.size()) continue;
        // Stage 4e.1: pasted into a voice of another engine, the notes lose their engine slots.
        const bool loses = v < (int) clip.engines.size() && slots::losesSlots (clip.engines[(size_t) v], roll.voices[(size_t) target].engine);
        for (auto chord : clip.voices[(size_t) v])
        {
            chord.onset = juce::jmax (0.0, chord.onset + delta);
            for (auto& note : chord.notes)
            {
                note.flags |= flagTagged;
                if (loses) slots::emptyEngineSlots (note);
            }
            roll.voices[(size_t) target].chords.push_back (std::move (chord));
            changed = true;
        }
    }
    if (! changed) return false;
    tidy (roll);            // the new chords come after those that already stood at their onset
    RollSelection pasted;
    untag (roll, pasted);
    selection = pasted;
    return true;
}

bool alignOnsets (Roll& roll, RollSelection& selection)
{
    double first = 0.0, last = 0.0;
    if (! onsetSpan (roll, selection, first, last) || last <= first) return false;
    tag (roll, selection);
    bool changed = false;
    for (auto& voice : roll.voices)
        for (auto& chord : voice.chords)
            if (hasTagged (chord) && mayMove (voice, chord) && chord.onset > first)
            {
                chord.onset = first;
                changed = true;
            }
    tidy (roll);
    untag (roll, selection);
    return changed;
}

bool distributeOnsets (Roll& roll, RollSelection& selection)
{
    tag (roll, selection);
    struct Item { Voice* voice; Chord* chord; };
    std::vector<Item> items;
    for (auto& voice : roll.voices)
        for (auto& chord : voice.chords)
            if (hasTagged (chord)) items.push_back ({ &voice, &chord });
    bool changed = false;
    if (items.size() > 2)
    {
        std::stable_sort (items.begin(), items.end(), [] (const Item& a, const Item& b) { return a.chord->onset < b.chord->onset; });
        const double first = items.front().chord->onset;
        const double step = (items.back().chord->onset - first) / (double) (items.size() - 1);
        for (size_t i = 1; i + 1 < items.size(); ++i)
        {
            const double onset = first + step * (double) i;
            if (! mayMove (*items[i].voice, *items[i].chord) || std::abs (items[i].chord->onset - onset) < 1.0e-9) continue;
            items[i].chord->onset = onset;
            changed = true;
        }
    }
    tidy (roll);
    untag (roll, selection);
    return changed;
}

bool legato (Roll& roll, const RollSelection& selection)
{
    bool changed = false;
    for (int v = 0; v < (int) roll.voices.size(); ++v)
    {
        auto& voice = roll.voices[(size_t) v];
        if (selection.voice >= 0 && selection.voice != v) continue;
        for (int c = 0; c < (int) voice.chords.size(); ++c)
        {
            auto& chord = voice.chords[(size_t) c];
            // The next chord of the voice that begins later (bach takes the very next one, and gives a note
            // no length at all when that one begins at the same moment).
            double next = -1.0;
            for (int later = c + 1; later < (int) voice.chords.size() && next < 0.0; ++later)
                if (voice.chords[(size_t) later].onset > chord.onset) next = voice.chords[(size_t) later].onset;
            if (next < 0.0) continue;
            for (int n = 0; n < (int) chord.notes.size(); ++n)
            {
                auto& note = chord.notes[(size_t) n];
                if (! (selection.voice == v || selection.has ({ v, c, n })) || locked (voice, chord, note)) continue;
                const double duration = next - chord.onset;
                if (std::abs (note.duration - duration) < 1.0e-9) continue;
                note.duration = duration;
                changed = true;
            }
        }
    }
    return changed;
}

bool rippleDelete (Roll& roll, RollSelection& selection)
{
    double first = 0.0, last = 0.0;
    if (! onsetSpan (roll, selection, first, last)) return false;
    if (! removeNotes (roll, selection)) return false;
    const double delta = first - last;      // never above 0
    if (delta < 0.0)
    {
        for (auto& voice : roll.voices)
            for (auto& chord : voice.chords)
                if (chord.onset >= last && ! ((voice.flags | chord.flags) & flagLocked))
                    chord.onset = juce::jmax (0.0, chord.onset + delta);
        for (auto& marker : roll.markers)
            if (marker.position >= last) marker.position = juce::jmax (0.0, marker.position + delta);
        std::stable_sort (roll.markers.begin(), roll.markers.end(), [] (const Marker& a, const Marker& b) { return a.position < b.position; });
        tidy (roll);
    }
    selection.clear();
    return true;
}

// --- Stage 4d.2: bach's groups; align and merge ---------------------------------------------

RollSelection withGroups (const Roll& roll, const RollSelection& selection)
{
    if (selection.voice >= 0) return selection;
    std::set<int> groups;
    for (const auto& ref : selection.notes)
        if (const int group = groupAt (roll, ref)) groups.insert (group);
    if (groups.empty()) return selection;
    auto all = selection;
    for (int v = 0; v < (int) roll.voices.size(); ++v)
        for (int c = 0; c < (int) roll.voices[(size_t) v].chords.size(); ++c)
            if (groups.count (roll.voices[(size_t) v].chords[(size_t) c].group) > 0)
                addChord (roll, all, v, c);
    return all;
}

int groupAt (const Roll& roll, NoteRef ref)
{
    if (ref.voice < 0 || ref.voice >= (int) roll.voices.size()) return 0;
    const auto& chords = roll.voices[(size_t) ref.voice].chords;
    return ref.chord >= 0 && ref.chord < (int) chords.size() ? chords[(size_t) ref.chord].group : 0;
}

int groupOfAll (const Roll& roll, const RollSelection& selection)
{
    int group = 0;
    bool any = false;
    for (int v = 0; v < (int) roll.voices.size(); ++v)
        for (int c = 0; c < (int) roll.voices[(size_t) v].chords.size(); ++c)
        {
            const auto& chord = roll.voices[(size_t) v].chords[(size_t) c];
            if (! touched (selection, v, c, chord)) continue;
            if (chord.group == 0 || (any && chord.group != group)) return 0;
            group = chord.group;
            any = true;
        }
    return group;
}

void dropLoneGroups (Roll& roll)
{
    std::map<int, int> count;
    for (const auto& voice : roll.voices)
        for (const auto& chord : voice.chords)
            if (chord.group > 0) ++count[chord.group];
    for (auto& voice : roll.voices)
        for (auto& chord : voice.chords)
            if (chord.group > 0 && count[chord.group] < 2) { chord.group = 0; chord.groupPlace = 0; }
}

bool toggleGroup (Roll& roll, const RollSelection& selection, bool& made)
{
    made = false;
    if (const int group = groupOfAll (roll, selection))
    {
        for (auto& voice : roll.voices)
            for (auto& chord : voice.chords)
                if (chord.group == group) { chord.group = 0; chord.groupPlace = 0; }
        return true;
    }
    int highest = 0, members = 0;
    for (int v = 0; v < (int) roll.voices.size(); ++v)
        for (int c = 0; c < (int) roll.voices[(size_t) v].chords.size(); ++c)
        {
            const auto& chord = roll.voices[(size_t) v].chords[(size_t) c];
            highest = juce::jmax (highest, chord.group);
            if (touched (selection, v, c, chord)) ++members;
        }
    if (members < 2) return false;
    int place = 0;
    for (int v = 0; v < (int) roll.voices.size(); ++v)
        for (int c = 0; c < (int) roll.voices[(size_t) v].chords.size(); ++c)
        {
            auto& chord = roll.voices[(size_t) v].chords[(size_t) c];
            if (! touched (selection, v, c, chord)) continue;
            chord.group = highest + 1;
            chord.groupPlace = place++;
        }
    dropLoneGroups (roll);      // a group that lost all but one of its chords to the new one
    made = true;
    return true;
}

bool alignAndMerge (Roll& roll, RollSelection& selection)
{
    double first = 0.0, last = 0.0;
    if (! onsetSpan (roll, selection, first, last)) return false;
    tag (roll, selection);
    bool changed = false;
    for (auto& voice : roll.voices)
    {
        // The chords of this voice that take part, in their order; the first of them takes the notes of the others.
        Chord* into = nullptr;
        for (auto& chord : voice.chords)
        {
            if (! hasTagged (chord) || ! mayMove (voice, chord)) continue;
            if (chord.onset > first) { chord.onset = first; changed = true; }
            if (into == nullptr) { into = &chord; continue; }
            for (auto& note : chord.notes)
            {
                note.flags |= flagTagged;       // the whole chord went: all of it stays selected
                into->notes.push_back (std::move (note));
            }
            chord.notes.clear();                // tidy takes the emptied chord away
            changed = true;
        }
        if (into != nullptr)
        {
            for (auto& note : into->notes) note.flags |= flagTagged;
            std::stable_sort (into->notes.begin(), into->notes.end(), [] (const Note& a, const Note& b) { return a.cents < b.cents; });
        }
    }
    tidy (roll);
    untag (roll, selection);
    if (changed) dropLoneGroups (roll);
    return changed;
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

bool RollHistory::extendLast (std::shared_ptr<const Roll> after, const RollSelection& selectedAfter)
{
    if (position == 0 || position != (int) steps.size()) return false;
    steps.back().after = std::move (after);
    steps.back().selectedAfter = selectedAfter;
    return true;
}

void RollHistory::mapRolls (const std::function<std::shared_ptr<const Roll> (const std::shared_ptr<const Roll>&)>& how)
{
    // A step's `after` is the next step's `before`: each roll is passed once, so that they stay one roll.
    std::map<const Roll*, std::shared_ptr<const Roll>> done;
    auto mapped = [&] (std::shared_ptr<const Roll>& roll)
    {
        if (roll == nullptr) return;
        const auto found = done.find (roll.get());
        if (found != done.end()) { roll = found->second; return; }
        const auto* key = roll.get();
        auto next = how (roll);
        if (next == nullptr) next = roll;
        done[key] = next;
        roll = next;
    };
    for (auto& step : steps) { mapped (step.before); mapped (step.after); }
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
