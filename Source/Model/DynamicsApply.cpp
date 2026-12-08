// DynamicsApply.cpp — see DynamicsApply.h.

#include "DynamicsApply.h"
#include "../Notation/Glides.h"

#include <algorithm>
#include <cmath>

namespace maket::dynamics
{

namespace
{
    constexpr double bend = 0.6;            // bach's slope for << and >> (DYNAMICS_TO_VELOCITY_EXP_SLOPE)
    constexpr double fall = 150.0;          // ms: how long an accent takes to fall back to the level in force

    /** A level as a velocity: rounded, a half upwards, and never 0 (a velocity of 0 is no note). */
    int asVelocity (double level)   { return juce::jlimit (1, 127, (int) std::floor (level + 0.5)); }

    bool isBent (Hairpin h)     { return h == Hairpin::crescendoExp || h == Hairpin::diminuendoExp; }

    bool isAccent (const juce::String& word)
    {
        const int energy = energyOf (word);
        return (energy >= 200 && energy < 250) || word == "rf" || word == "rfz";
    }

    /** "fp", "sfpp", "ffmp": the loud beginning and what holds after it. */
    bool splitCompound (const juce::String& word, juce::String& loud, juce::String& after)
    {
        if (energyOf (word) != 250 || word == "rf" || word == "rfz") return false;
        auto rest = word.startsWithChar ('s') ? word.substring (1) : word;
        int count = 0;
        while (count < rest.length() && rest[count] == 'f') ++count;
        if (count == 0) return false;
        loud = juce::String::repeatedString ("f", count);
        after = rest.substring (count);
        if (after.startsWithChar ('z')) after = after.substring (1);
        return after.isNotEmpty();
    }
}

// --- The table ---

const juce::StringArray& Levels::names()
{
    static const juce::StringArray all { "ppppp", "pppp", "ppp", "pp", "p", "mp", "mf", "f", "ff", "fff", "ffff", "fffff", "sfz" };
    return all;
}

int Levels::standard (const juce::String& name)
{
    static const std::map<juce::String, int> values { { "ppppp", 4 }, { "pppp", 10 }, { "ppp", 24 }, { "pp", 36 }, { "p", 50 }, { "mp", 63 }, { "mf", 77 },
                                                      { "f", 88 }, { "ff", 96 }, { "fff", 105 }, { "ffff", 116 }, { "fffff", 127 }, { "sfz", 96 } };
    const auto found = values.find (name);
    return found != values.end() ? found->second : -1;
}

int Levels::valueOf (const juce::String& name) const
{
    const auto found = changed.find (name);
    return found != changed.end() ? found->second : standard (name);
}

void Levels::set (const juce::String& name, int velocity)
{
    if (standard (name) < 0) return;
    velocity = juce::jlimit (1, 127, velocity);
    if (velocity == standard (name)) changed.erase (name);
    else changed[name] = velocity;
}

double Levels::levelOf (const juce::String& word) const
{
    const int energy = energyOf (word);
    if (energy == 0) return 0.0;                                // niente
    if (energy < 0 || energy >= 200) return -1.0;
    // Softer than ppppp and louder than fffff: the ends of the table.
    if (energy <= 95)  return valueOf ("ppppp");
    if (energy >= 106) return valueOf ("fffff");
    return valueOf (names()[energy - 95]);
}

juce::var Levels::toVar() const
{
    auto* object = new juce::DynamicObject();
    for (const auto& [name, value] : changed) object->setProperty (name, value);
    return juce::var (object);
}

void Levels::fromVar (const juce::var& kept)
{
    changed.clear();
    if (const auto* object = kept.getDynamicObject())
        for (const auto& property : object->getProperties())
            set (property.name.toString(), (int) property.value);
}

// --- The dynamics in time ---

Timeline timelineOf (const Roll& roll, int voice, const Levels& levels)
{
    Timeline timeline;
    const int slot = linkedSlots (roll).dynamics;
    if (slot <= 0 || voice < 0 || voice >= (int) roll.voices.size()) return timeline;

    // Every mark with its moment, in the order of time.
    struct Placed { double time; const Mark* mark; };
    std::vector<Placed> marks;
    std::vector<Dynamics> kept;                                 // (the marks point into these)
    kept.reserve (roll.voices[(size_t) voice].chords.size());
    for (const auto& chord : roll.voices[(size_t) voice].chords)
    {
        const int bearer = bearerOf (chord, slot);
        if (bearer < 0) continue;
        const auto& note = chord.notes[(size_t) bearer];
        kept.push_back (fromContent (note.slot (slot)->content));
        const auto& dynamics = kept.back();
        std::vector<double> glide;
        for (size_t b = 1; b < note.breakpoints.size(); ++b) glide.push_back (note.breakpoints[b].position);
        for (int i = 0; i < (int) dynamics.marks.size(); ++i)
            marks.push_back ({ chord.onset + placeOf (dynamics, i, glide) * note.duration, &dynamics.marks[(size_t) i] });
    }
    std::stable_sort (marks.begin(), marks.end(), [] (const Placed& a, const Placed& b) { return a.time < b.time; });

    bool inForce = false;
    double now = 0.0;
    for (const auto& placed : marks)
    {
        const auto& mark = *placed.mark;
        const bool leads = direction (mark.toNext) != 0;
        // What the mark says: a level, an accent, a loud beginning with something that holds after it; words in
        // letters say nothing (row J).
        double level = -1.0, attack = -1.0;
        for (const auto& word : mark.words)
        {
            juce::String loud, after;
            if (const double named = levels.levelOf (word); named >= 0.0) level = named;
            else if (splitCompound (word, loud, after)) { attack = levels.levelOf (loud); level = levels.levelOf (after); }
            else if (isAccent (word)) attack = levels.valueOf ("sfz");
        }

        if (level < 0.0 && attack >= 0.0 && leads) { level = attack; attack = -1.0; }      // "sfz>": the hairpin begins at the accent
        if (attack >= 0.0) timeline.attacks.push_back ({ placed.time, attack });
        if (level < 0.0)
        {
            // No level of its own. A hairpin that begins here begins at the level in force (bach's placeholder).
            if (! leads || ! inForce) continue;
            level = now;
        }
        Timeline::Event event;
        event.time = placed.time;
        event.level = level;
        event.arrive = attack >= 0.0 ? attack : level;
        event.toNext = mark.toNext;
        timeline.events.push_back (event);
        inForce = true;
        now = level;
    }
    return timeline;
}

bool levelAt (const Timeline& timeline, double time, double& level)
{
    int at = -1;
    for (int i = 0; i < (int) timeline.events.size(); ++i)
        if (timeline.events[(size_t) i].time <= time + 1.0e-6) at = i;
    if (at < 0) return false;
    const auto& from = timeline.events[(size_t) at];
    level = from.level;
    if (direction (from.toNext) != 0 && at + 1 < (int) timeline.events.size())
    {
        const auto& to = timeline.events[(size_t) at + 1];
        if (to.time > from.time)
        {
            const double t = juce::jlimit (0.0, 1.0, (time - from.time) / (to.time - from.time));
            level = from.level + (to.arrive - from.level) * notation::slopeCurve (t, isBent (from.toNext) ? bend : 0.0);
        }
    }
    return true;
}

int velocityAt (const Timeline& timeline, double onset)
{
    for (const auto& attack : timeline.attacks)
        if (std::abs (attack.time - onset) < 0.5) return asVelocity (attack.level);
    double level = 0.0;
    return levelAt (timeline, onset, level) ? asVelocity (level) : -1;
}

namespace
{
    constexpr double tiny = 1.0e-6;

    /** The level the line of the dynamics has just before that moment. -1 when nothing is in force before it. */
    double arrivingAt (const Timeline& timeline, double time)
    {
        int at = -1;
        for (int i = 0; i < (int) timeline.events.size(); ++i)
            if (timeline.events[(size_t) i].time < time - tiny) at = i;
        if (at < 0) return -1.0;
        const auto& from = timeline.events[(size_t) at];
        if (direction (from.toNext) == 0 || at + 1 >= (int) timeline.events.size()) return from.level;
        const auto& to = timeline.events[(size_t) at + 1];
        if (to.time <= from.time) return from.level;
        const double t = juce::jlimit (0.0, 1.0, (time - from.time) / (to.time - from.time));
        return from.level + (to.arrive - from.level) * notation::slopeCurve (t, isBent (from.toNext) ? bend : 0.0);
    }

    const Timeline::Attack* attackAt (const Timeline& timeline, double time)
    {
        for (const auto& attack : timeline.attacks)
            if (std::abs (attack.time - time) < 0.5) return &attack;
        return nullptr;
    }

    /** Puts the point after everything that stands at its moment or before it. */
    void insertPoint (std::vector<curves::Point>& points, const curves::Point& point)
    {
        auto at = points.begin();
        while (at != points.end() && at->x <= point.x + tiny) ++at;
        points.insert (at, point);
    }
}

std::vector<curves::Point> curveFor (const Timeline& timeline, double onset, double duration)
{
    std::vector<curves::Point> points;
    if (duration <= 0.0) return points;
    const double end = onset + duration;
    double start = 0.0;
    if (! levelAt (timeline, onset, start))
    {
        // Nothing in force yet: only an accent at the note's own start gives it a level.
        if (const auto* attack = attackAt (timeline, onset)) points = { { 0.0, attack->level, 0.0 }, { duration, attack->level, 0.0 } };
        return points;
    }

    // The moments inside the note at which the line of the dynamics turns, and the bend of the piece that leads there.
    struct Turn { double time; double slope; };
    std::vector<Turn> turns;
    double endSlope = 0.0;
    const auto& events = timeline.events;
    for (size_t i = 0; i < events.size(); ++i)
    {
        const auto& event = events[i];
        // A bent hairpin that lies in the note from end to end is one bent piece; one the note only has a part of is
        // followed in eight steps.
        const bool bentBefore = i > 0 && isBent (events[i - 1].toNext) && events[i - 1].time < event.time;
        const bool wholeBefore = bentBefore && events[i - 1].time >= onset - tiny && event.time <= end + tiny;
        if (event.time > onset + tiny && event.time < end - tiny) turns.push_back ({ event.time, wholeBefore ? bend : 0.0 });
        else if (wholeBefore && std::abs (event.time - end) <= tiny) endSlope = bend;
        if (bentBefore && ! wholeBefore)
            for (int k = 1; k < 8; ++k)
            {
                const double t = events[i - 1].time + (event.time - events[i - 1].time) * k / 8.0;
                if (t > onset + tiny && t < end - tiny) turns.push_back ({ t, 0.0 });
            }
    }
    std::sort (turns.begin(), turns.end(), [] (const Turn& a, const Turn& b) { return a.time < b.time; });

    points.push_back ({ 0.0, start, 0.0 });
    for (const auto& turn : turns)
    {
        const double arriving = arrivingAt (timeline, turn.time);
        points.push_back ({ turn.time - onset, arriving, turn.slope });
        // A step: a new mark with no hairpin leading to it. (An accent there makes its own step, below.)
        double here = arriving;
        levelAt (timeline, turn.time, here);
        if (std::abs (here - arriving) > 0.01 && attackAt (timeline, turn.time) == nullptr) points.push_back ({ turn.time - onset, here, 0.0 });
    }
    points.push_back ({ duration, arrivingAt (timeline, end), endSlope });

    // Accents and loud beginnings: up at their moment, then down to the level in force.
    for (const auto& attack : timeline.attacks)
    {
        if (attack.time < onset - 0.5 || attack.time >= end - tiny) continue;
        const double at = std::max (0.0, attack.time - onset), back = std::min (fall, 0.5 * (duration - at));
        double after = attack.level;
        levelAt (timeline, onset + at + back, after);
        // What stood between the accent and the end of its fall gives way.
        points.erase (std::remove_if (points.begin(), points.end(), [at, back] (const curves::Point& p) { return p.x > at + tiny && p.x <= at + back + tiny; }), points.end());
        curves::Point* standing = nullptr;
        for (auto& p : points) if (std::abs (p.x - at) <= tiny) standing = &p;
        if (standing != nullptr && at <= tiny) standing->y = attack.level;
        else
        {
            if (standing == nullptr) insertPoint (points, { at, arrivingAt (timeline, attack.time), 0.0 });
            double there = 0.0;
            for (const auto& p : points) if (std::abs (p.x - at) <= tiny) there = p.y;
            if (std::abs (there - attack.level) > 0.01) insertPoint (points, { at, attack.level, 0.0 });
        }
        insertPoint (points, { at + back, after, 0.0 });
    }
    if (points.back().x < duration - tiny) points.push_back ({ duration, points.back().y, 0.0 });

    // A level that never moves: its beginning and its end.
    bool flat = true;
    for (const auto& p : points) flat = flat && std::abs (p.y - points.front().y) < 0.01;
    if (flat) points = { { 0.0, points.front().y, 0.0 }, { duration, points.front().y, 0.0 } };
    return points;
}

// --- Applying ---

namespace
{
    template <typename PerNote>
    Applied forEachNote (Roll& roll, const std::set<NoteRef>* only, const Levels& levels, PerNote perNote)
    {
        Applied applied;
        for (int v = 0; v < (int) roll.voices.size(); ++v)
        {
            const auto timeline = timelineOf (roll, v, levels);
            if (timeline.isEmpty()) continue;
            ++applied.voices;
            auto& voice = roll.voices[(size_t) v];
            for (int c = 0; c < (int) voice.chords.size(); ++c)
                for (int n = 0; n < (int) voice.chords[(size_t) c].notes.size(); ++n)
                {
                    const NoteRef ref { v, c, n };
                    if (only != nullptr && only->find (ref) == only->end()) continue;
                    if (edit::isLocked (roll, ref)) { ++applied.locked; continue; }
                    if (perNote (timeline, voice.chords[(size_t) c], voice.chords[(size_t) c].notes[(size_t) n])) ++applied.notes;
                    else ++applied.before;
                }
        }
        return applied;
    }
}

Applied toVelocities (Roll& roll, const std::set<NoteRef>* only, const Levels& levels)
{
    return forEachNote (roll, only, levels, [] (const Timeline& timeline, const Chord& chord, Note& note)
    {
        const int velocity = velocityAt (timeline, chord.onset);
        if (velocity < 0) return false;
        note.velocity = velocity;
        return true;
    });
}

juce::Result toLevelCurves (Roll& roll, const std::set<NoteRef>* only, const Levels& levels, Applied& applied, int slot)
{
    applied = {};
    const auto frame = curves::frameOf (roll, slot, 1000.0);
    if (! frame.isCurve || ! frame.alongTheNote())
        return juce::Result::fail ("Slot " + juce::String (slot) + " of this roll's slot table is not a curve along the note.");
    applied = forEachNote (roll, only, levels, [&roll, slot] (const Timeline& timeline, const Chord& chord, Note& note)
    {
        auto points = curveFor (timeline, chord.onset, note.duration);
        if (points.empty()) return false;
        const auto ofNote = curves::frameOf (roll, slot, note.duration);
        for (auto& p : points)
        {
            p.x = ofNote.fromMs (p.x, note.duration);
            p.y = ofNote.yLow + juce::jlimit (0.0, 1.0, p.y / 127.0) * (ofNote.yHigh - ofNote.yLow);
        }
        curves::setPoints (note, slot, points);
        return true;
    });
    return juce::Result::ok();
}

} // namespace maket::dynamics
