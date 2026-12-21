// BachScore.cpp — see BachScore.h.

#include "BachScore.h"
#include "BachRoll.h"

#include <algorithm>
#include <cmath>

namespace maket::score
{

namespace
{
    Llll rationalItem (juce::int64 num, juce::int64 den)
    {
        Llll a;
        a.kind = den == 1 ? Llll::Kind::integer : Llll::Kind::rational;
        a.num = num;
        a.den = den;
        a.value = (double) num / (double) den;
        return a;
    }

    /** A tempo of one voice, at its place counted in whole notes from the start of the voice. */
    struct Tempo
    {
        double at = 0.0;
        double quarters = 60.0;     // quarters a minute
        bool moves = false;         // towards the next one
        Llll figure, value;         // as the score names it, for the marker
    };

    struct Measure
    {
        double start = 0.0, length = 1.0;   // in whole notes
        Llll signature;                     // [ 3 4 ] or [ [ 3 2 ] 8 ]
    };

    /** A chord of the score in the order of the voice. */
    struct Event
    {
        const Llll* chord = nullptr;
        double at = 0.0, length = 0.0;      // in whole notes (a grace chord: `at` is the chord it leads to)
        bool grace = false, rest = false;
        double onsetMs = 0.0, lengthMs = 0.0;
    };

    /** The clock of one voice: whole notes into seconds, by bach's rules. */
    struct Clock
    {
        std::vector<Tempo> tempi;       // in the order of time

        /** How long a whole note lasts at that place, in seconds. */
        double wholeAt (double place) const
        {
            if (tempi.empty()) return 240.0 / 60.0;
            if (place <= tempi.front().at) return 240.0 / tempi.front().quarters;
            for (size_t i = 0; i < tempi.size(); ++i)
            {
                const bool last = i + 1 == tempi.size();
                if (! last && place >= tempi[i + 1].at) continue;
                const double here = 240.0 / tempi[i].quarters;
                if (last || ! tempi[i].moves || tempi[i + 1].at <= tempi[i].at) return here;
                const double there = 240.0 / tempi[i + 1].quarters;
                return here + (there - here) * (place - tempi[i].at) / (tempi[i + 1].at - tempi[i].at);
            }
            return 240.0 / tempi.back().quarters;
        }

        /** The seconds from the start of the voice to that place. Where a tempo moves, the time of a whole note
            changes evenly, so the mean of both ends is exact (bach's `get_tempo_trapece_sec`). */
        double secondsAt (double place) const
        {
            if (place <= 0.0) return 0.0;
            std::vector<double> cuts { 0.0 };
            for (const auto& tempo : tempi)
                if (tempo.at > 0.0 && tempo.at < place) cuts.push_back (tempo.at);
            cuts.push_back (place);
            double seconds = 0.0;
            for (size_t i = 0; i + 1 < cuts.size(); ++i)
            {
                const double from = cuts[i], to = cuts[i + 1];
                if (to <= from) continue;
                // (just inside the piece at both ends, so that each end is read with the tempo of this piece)
                const double inside = (to - from) * 1.0e-9;
                seconds += 0.5 * (wholeAt (from + inside) + wholeAt (to - inside)) * (to - from);
            }
            return seconds;
        }

        double quartersAt (double place) const      { return 240.0 / wholeAt (place); }
    };

    bool readSignature (const Llll& item, double& length)
    {
        if (! item.isList() || item.size() < 2 || ! item[1].isNumber() || item[1].value < 1.0) return false;
        double upper = 0.0;
        if (item[0].isList())
        {
            for (const auto& part : item[0].items)
                if (part.isNumber()) upper += part.value;
        }
        else if (item[0].isNumber())
            upper = item[0].value;
        if (upper <= 0.0) return false;
        length = upper / item[1].value;
        return true;
    }

    void readTempo (const Llll& item, double measureStart, std::vector<Tempo>& tempi)
    {
        if (! item.isList() || item.size() < 1) return;
        Tempo tempo;
        tempo.at = measureStart;
        if (item.size() == 1)
        {
            if (! item[0].isNumber() || item[0].value <= 0.0) return;
            tempo.quarters = item[0].value;
            tempo.figure = rationalItem (1, 4);
            tempo.value = item[0];
        }
        else
        {
            if (! item[0].isNumber() || ! item[1].isNumber() || item[0].value <= 0.0 || item[1].value <= 0.0) return;
            tempo.quarters = item[1].value * item[0].value * 4.0;
            tempo.figure = item[0];
            tempo.value = item[1];
            if (item.size() >= 3 && item[2].isNumber()) tempo.at = measureStart + juce::jmax (0.0, item[2].value);
            if (item.size() >= 4 && item[3].isNumber()) tempo.moves = std::abs (item[3].value) > 0.0;
        }
        tempi.push_back (std::move (tempo));
    }

    /** The chords of a measure's content, through the levels of its rhythmic tree. */
    juce::Result readContent (const Llll& item, bool grace, double& cursor, std::vector<Event>& events, int voiceNumber, int measureNumber)
    {
        if (! item.isList() || item.size() == 0) return juce::Result::ok();
        const auto& first = item[0];
        if (first.isNumber())
        {
            Event event;
            event.chord = &item;
            event.grace = grace;
            event.length = std::abs (first.value);
            event.rest = first.value < 0.0;
            if (! event.rest)
            {
                bool anyNote = false;
                for (int i = 1; i < item.size(); ++i) anyNote = anyNote || (item[i].isList() && item[i].size() > 0 && item[i][0].isNumber());
                event.rest = ! anyNote;
            }
            event.at = cursor;
            if (! grace) cursor += event.length;
            events.push_back (event);
            return juce::Result::ok();
        }
        if (first.isSymbol())
        {
            // A named note of bach to itself about the level it stands in (`leveltype`, `tupletinfo` ...): no music.
            if (first.text != "g") return juce::Result::ok();
            for (int i = 1; i < item.size(); ++i)
                if (const auto r = readContent (item[i], true, cursor, events, voiceNumber, measureNumber); r.failed()) return r;
            return juce::Result::ok();
        }
        // bach itself writes a level of grace chords as [ [ leveltype 32 ] g [ 1/8 ... ] ]: the g after the level's type.
        bool graceHere = grace;
        for (const auto& inner : item.items)
            if (! inner.isList() && inner.isSymbol() && inner.text == "g") graceHere = true;
        for (const auto& inner : item.items)
            if (inner.isList())
                if (const auto r = readContent (inner, graceHere, cursor, events, voiceNumber, measureNumber); r.failed()) return r;
        return juce::Result::ok();
    }

    /** A note of the roll being made: the score's note, when it sounds and for how long. */
    struct Sounding
    {
        const Llll* note = nullptr;
        double cents = 0.0, lengthMs = 0.0;
        bool tied = false, gone = false;
    };
    struct SoundingChord
    {
        const Llll* chord = nullptr;
        double onsetMs = 0.0;
        bool afterRest = false;         // a rest stands between it and the chord before
        std::vector<Sounding> notes;
    };

    struct VoiceResult
    {
        std::vector<Measure> measures;
        Clock clock;
        Llll asList;
        double endMs = 0.0;
    };

    juce::Result readVoice (const Llll& voice, int number, VoiceResult& result, Facts& facts, const Options& options)
    {
        std::vector<Event> events;
        double start = 0.0, length = 1.0;
        Llll signature;
        signature.items.push_back (Llll::makeInteger (4));
        signature.items.push_back (Llll::makeInteger (4));
        Llll voiceFlag;
        bool hasFlag = false;

        for (int m = 0; m < voice.size(); ++m)
        {
            const auto& measure = voice[m];
            if (! measure.isList())
            {
                if (measure.isNumber() && m == voice.size() - 1) { voiceFlag = measure; hasFlag = true; }
                continue;
            }
            if (measure.size() == 0) continue;
            const int measureNumber = (int) result.measures.size() + 1;
            if (! measure[0].isList())
                return juce::Result::fail ("Voice " + juce::String (number) + ", measure " + juce::String (measureNumber) + " does not begin with its time signature and tempo.");

            // The measure's own information: [ signature tempo-or-tempi specifications ].
            const auto& info = measure[0];
            if (info.size() > 0 && readSignature (info[0], length)) signature = info[0];
            if (info.size() > 1 && info[1].isList() && info[1].size() > 0 && info[1].head().isEmpty())
            {
                if (info[1][0].isList()) { for (const auto& one : info[1].items) readTempo (one, start, result.clock.tempi); }
                else                     readTempo (info[1], start, result.clock.tempi);
            }
            result.measures.push_back ({ start, length, signature });

            double cursor = start;
            for (int i = 1; i < measure.size(); ++i)
                if (const auto r = readContent (measure[i], false, cursor, events, number, measureNumber); r.failed()) return r;
            // Grace chords at the very end of a measure lead to the bar line.
            for (auto it = events.rbegin(); it != events.rend() && it->grace && it->at >= cursor; ++it) it->at = juce::jmin (cursor, start + length);
            start += length;
        }
        std::stable_sort (result.clock.tempi.begin(), result.clock.tempi.end(), [] (const Tempo& a, const Tempo& b) { return a.at < b.at; });
        const auto& clock = result.clock;
        result.endMs = clock.secondsAt (start) * 1000.0;

        // When each chord sounds.
        for (auto& event : events)
        {
            if (event.grace) continue;
            event.onsetMs = clock.secondsAt (event.at) * 1000.0;
            event.lengthMs = clock.secondsAt (event.at + event.length) * 1000.0 - event.onsetMs;
        }
        // Grace chords: before the chord they lead to, each an eighth of its written value times the grace note
        // equivalent, at the tempo of that place; together no more than nine tenths of the chord before them.
        for (size_t i = 0; i < events.size();)
        {
            if (! events[i].grace) { ++i; continue; }
            size_t last = i;
            while (last + 1 < events.size() && events[last + 1].grace) ++last;
            const double target = clock.secondsAt (events[i].at) * 1000.0;
            const double msForWhole = options.graceEquivalent * 8.0 * 240000.0 / clock.quartersAt (events[i].at);
            double total = 0.0;
            for (size_t k = i; k <= last; ++k) total += events[k].length * msForWhole;
            double room = target;
            for (size_t k = i; k-- > 0;)
                if (! events[k].grace) { room = juce::jmin (room, 0.9 * events[k].lengthMs); break; }
            const double scale = total > room && total > 0.0 ? room / total : 1.0;
            double before = total * scale;
            for (size_t k = i; k <= last; ++k)
            {
                events[k].onsetMs = target - before;
                events[k].lengthMs = events[k].length * msForWhole * scale;
                before -= events[k].lengthMs;
            }
            i = last + 1;
        }

        // The chords that sound, and the ties: a tied note and the note of its pitch in the next chord are one note.
        std::vector<SoundingChord> chords;
        bool restSince = false;
        for (const auto& event : events)
        {
            if (event.rest) { restSince = true; continue; }
            SoundingChord made;
            made.chord = event.chord;
            made.onsetMs = event.onsetMs;
            made.afterRest = restSince;
            restSince = false;
            for (int i = 1; i < event.chord->size(); ++i)
            {
                const auto& note = (*event.chord)[i];
                if (! note.isList() || note.size() == 0 || ! note[0].isNumber()) continue;
                Sounding one;
                one.note = &note;
                one.cents = note[0].value;
                one.lengthMs = event.lengthMs;
                one.tied = note.size() > 2 && note[2].isNumber() && std::abs (note[2].value) > 0.0;
                made.notes.push_back (one);
            }
            if (event.grace) ++facts.graceChords;
            ++facts.chords;
            chords.push_back (std::move (made));
        }
        for (size_t i = chords.size(); i-- > 0;)
            for (auto& note : chords[i].notes)
            {
                if (! note.tied) continue;
                Sounding* next = nullptr;
                if (i + 1 < chords.size() && ! chords[i + 1].afterRest)
                    for (auto& other : chords[i + 1].notes)
                        if (! other.gone && std::abs (other.cents - note.cents) < 0.5) { next = &other; break; }
                if (next == nullptr) { ++facts.tiesOpen; continue; }
                note.lengthMs = chords[i + 1].onsetMs + next->lengthMs - chords[i].onsetMs;
                next->gone = true;
                ++facts.tiesJoined;
            }

        // The voice as a bach.roll voice: [ chord chord ... flag ], chord [ onset note ... specifications flag ],
        // note [ cents duration velocity specifications flag ].
        result.asList = Llll::makeList();
        for (const auto& chord : chords)
        {
            Llll made = Llll::makeList();
            made.items.push_back (Llll::makeReal (juce::jmax (0.0, chord.onsetMs)));
            int kept = 0;
            for (const auto& note : chord.notes)
            {
                if (note.gone) continue;
                const auto& from = *note.note;
                Llll one = Llll::makeList();
                one.items.push_back (from[0]);
                one.items.push_back (Llll::makeReal (juce::jmax (1.0, note.lengthMs)));
                one.items.push_back (from.size() > 1 && from[1].isNumber() ? from[1] : Llll::makeInteger (100));
                for (int i = 3; i < from.size(); ++i)
                {
                    if (from[i].isList() && (from[i].head() == "articulation" || from[i].head() == "articulations")) { ++facts.articulations; continue; }
                    one.items.push_back (from[i]);
                }
                made.items.push_back (std::move (one));
                ++kept;
                ++facts.notes;
            }
            if (kept == 0) continue;
            for (int i = 1; i < chord.chord->size(); ++i)
            {
                const auto& item = (*chord.chord)[i];
                if (item.isList() && item.head() == "name") made.items.push_back (item);
                else if (item.isList() && (item.head() == "articulation" || item.head() == "articulations")) ++facts.articulations;
                else if (! item.isList() && item.isNumber() && i == chord.chord->size() - 1) made.items.push_back (item);     // its flag
            }
            result.asList.items.push_back (std::move (made));
        }
        if (hasFlag) result.asList.items.push_back (voiceFlag);
        return juce::Result::ok();
    }

    Marker barMarker (double ms, const char* role, const Llll* content)
    {
        Marker marker;
        marker.position = ms;
        marker.names = Llll::makeList();
        marker.role = role;
        marker.hasContent = content != nullptr;
        if (content != nullptr) marker.content = *content;
        return marker;
    }
}

bool looksLikeScore (const Llll& content)
{
    return content.isList() && content.size() > 0 && content[0].isSymbol ("score");
}

juce::String Facts::remark() const
{
    auto count = [] (int n, const char* one, const char* many) { return juce::String (n) + " " + (n == 1 ? one : many); };
    juce::String text = "A bach.score of " + count (voices, "voice", "voices") + " and " + count (measures, "measure", "measures") + ", turned into a roll: " + count (notes, "note", "notes");
    if (tiesJoined > 0)   text << ", " << count (tiesJoined, "tie", "ties") << " joined";
    if (graceChords > 0)  text << ", " << count (graceChords, "grace chord", "grace chords") << " placed before the beat";
    text << "; " << (tempi == 0 ? juce::String ("no tempo, so a quarter = 60") : count (tempi, "tempo", "tempi"));
    if (moving > 0)       text << " (" << count (moving, "accelerando or rallentando", "accelerandi or rallentandi") << " followed)";
    text << ". The bars are kept as markers.";
    if (tiesOpen > 0)     text << " " << count (tiesOpen, "tie has", "ties have") << " no note of that pitch after " << (tiesOpen == 1 ? "it" : "them") << " and " << (tiesOpen == 1 ? "was" : "were") << " left.";
    if (articulations > 0) text << " " << count (articulations, "articulation was", "articulations were") << " left behind: a roll has none.";
    if (voicesDiffer)     text << " The voices do not have the same bars or tempi: the markers follow the first voice.";
    return text;
}

juce::Result asRollList (const Llll& content, Llll& rollList, std::vector<Marker>& barMarkers, Facts& facts, const Options& options)
{
    facts = {};
    barMarkers.clear();
    if (! looksLikeScore (content)) return juce::Result::fail ("This does not begin with `score`, so it is not a bach.score.");

    std::vector<VoiceResult> voices;
    std::vector<const Llll*> header;
    for (int i = 1; i < content.size(); ++i)
    {
        const auto& item = content[i];
        if (! item.isList()) continue;
        if (item.head().isNotEmpty()) { header.push_back (&item); continue; }
        VoiceResult voice;
        if (const auto r = readVoice (item, (int) voices.size() + 1, voice, facts, options); r.failed()) return r;
        voices.push_back (std::move (voice));
    }
    if (voices.empty()) return juce::Result::fail ("The bach.score holds no voice.");

    const auto& first = voices.front();
    facts.voices = (int) voices.size();
    facts.measures = (int) first.measures.size();
    facts.tempi = (int) first.clock.tempi.size();
    for (size_t i = 0; i < first.clock.tempi.size(); ++i)
        if (first.clock.tempi[i].moves && i + 1 < first.clock.tempi.size()) ++facts.moving;
    for (const auto& voice : voices)
    {
        facts.lengthMs = juce::jmax (facts.lengthMs, voice.endMs);
        facts.voicesDiffer = facts.voicesDiffer || voice.measures.size() != first.measures.size() || std::abs (voice.endMs - first.endMs) > 0.5;
    }

    rollList = Llll::makeList();
    rollList.items.push_back (Llll::makeSymbol ("roll"));
    for (const auto* entry : header)
    {
        if (entry->head() != "markers") { rollList.items.push_back (*entry); continue; }
        // The score's own markers: one tied to a place in a measure ([ measure place voice ]) gets the time of that place.
        Llll markers = *entry;
        for (size_t i = 1; i < markers.items.size(); ++i)
        {
            auto& marker = markers.items[i];
            if (! marker.isList() || marker.size() == 0 || ! marker[0].isList()) continue;
            const auto& place = marker[0];
            double ms = 0.0;
            // bach's timepoint: [ measure ], [ measure place ] or [ voice measure place ].
            const bool withVoice = place.size() >= 3;
            const Llll* measureItem = place.size() >= 1 ? &place[withVoice ? 1 : 0] : nullptr;
            const Llll* placeItem = withVoice ? &place[2] : place.size() >= 2 ? &place[1] : nullptr;
            if (measureItem != nullptr && measureItem->isNumber())
            {
                const int voiceIndex = withVoice && place[0].isNumber() ? juce::jlimit (1, (int) voices.size(), juce::roundToInt (place[0].value)) - 1 : 0;
                const auto& of = voices[(size_t) voiceIndex];
                // (a measure number may be a real one: 4.5 is the middle of measure 4)
                const int measure = (int) std::floor (measureItem->value) - 1;
                const double part = measureItem->value - std::floor (measureItem->value);
                if (measure >= 0 && measure < (int) of.measures.size())
                {
                    const auto& in = of.measures[(size_t) measure];
                    const double within = placeItem != nullptr && placeItem->isNumber() ? juce::jmax (0.0, placeItem->value) : part * in.length;
                    ms = of.clock.secondsAt (in.start + within) * 1000.0;
                }
                else if (measure >= (int) of.measures.size())
                    ms = of.endMs;
            }
            marker.items[0] = Llll::makeReal (ms);
        }
        rollList.items.push_back (std::move (markers));
    }
    for (auto& voice : voices) rollList.items.push_back (std::move (voice.asList));

    if (options.barMarkers)
    {
        const Llll* before = nullptr;
        for (const auto& measure : first.measures)
        {
            const bool changed = before == nullptr || ! Llll::sameContent (*before, measure.signature);
            barMarkers.push_back (barMarker (first.clock.secondsAt (measure.start) * 1000.0, changed ? "timesig" : "barline", changed ? &measure.signature : nullptr));
            before = &measure.signature;
        }
        if (! first.measures.empty()) barMarkers.push_back (barMarker (first.endMs, "barline", nullptr));
        for (const auto& tempo : first.clock.tempi)
        {
            Llll value = Llll::makeList();
            value.items.push_back (tempo.figure);
            value.items.push_back (tempo.value);
            barMarkers.push_back (barMarker (first.clock.secondsAt (tempo.at) * 1000.0, "tempo", &value));
        }
    }
    return juce::Result::ok();
}

juce::Result read (const Llll& content, Roll& roll, juce::StringArray& remarks, Facts* factsOut, const Options& options)
{
    Llll rollList;
    std::vector<Marker> barMarkers;
    Facts facts;
    if (const auto r = asRollList (content, rollList, barMarkers, facts, options); r.failed()) return r;
    juce::StringArray inner;
    if (const auto r = readBachRoll (rollList, roll, inner); r.failed()) return juce::Result::fail ("The bach.score could not be turned into a roll: " + r.getErrorMessage());
    for (auto& marker : barMarkers) roll.markers.push_back (std::move (marker));
    std::stable_sort (roll.markers.begin(), roll.markers.end(), [] (const Marker& a, const Marker& b) { return a.position < b.position; });
    remarks.add (facts.remark());
    remarks.addArray (inner);
    if (factsOut != nullptr) *factsOut = facts;
    return juce::Result::ok();
}

} // namespace maket::score
