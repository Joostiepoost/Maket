// Edition.cpp — see Edition.h.

#include "Edition.h"
#include "Formula.h"

#include <algorithm>
#include <cmath>

namespace maket::edition
{

// --- The table ---------------------------------------------------------------------------

const std::vector<Command>& commands()
{
    static const char* onCurve = "A curve in a slot";
    static const char* twoCurves = "Two curves";
    static const char* slotToSlot = "From slot to slot";
    static const char* onNotes = "Notes";
    static const char* sounds = "Sounds";
    static const char* timeAndPitch = "Time and pitch";
    static const char* alongB = "Along Curve B";
    static const char* scripts = "Scripts";
    static const char* bends = "the bends stay with their lines|the bends travel with the values";
    static const std::vector<Command> all =
    {
        { "curve.reverseValues", onCurve, "Reverse the Values",
          "The values of the curve change places, the last first. Every point stays at its time.",
          { { "bends", "Bends", Setting::choice, 0.0, bends } } },
        { "curve.reverseSpacing", onCurve, "Reverse the Spacing",
          "The distances between the points change places, the last first. The values stay in their order.", {} },
        { "curve.retrograde", onCurve, "Play the Curve Backwards",
          "The whole curve backwards in time within the note: values, spacing and the bend of every line.", {} },
        { "curve.invert", onCurve, "Turn Upside Down",
          "Every value is mirrored: what was low becomes high.",
          { { "within", "Mirrored", Setting::choice, 0.0, "within the slot's whole range|within the curve's own lowest and highest" } } },
        { "curve.rotateValues", onCurve, "Rotate the Values",
          "Every value moves to the point before it, the first going round to the end. A negative number of steps goes the other way.",
          { { "steps", "Steps", Setting::steps, 1.0, "" }, { "bends", "Bends", Setting::choice, 0.0, bends } } },
        { "curve.rotateSpacing", onCurve, "Rotate the Spacing",
          "The distances between the points move one place earlier, the first going round to the end. The values stay in their order.",
          { { "steps", "Steps", Setting::steps, 1.0, "" } } },
        { "curve.scale", onCurve, "Scale the Values",
          "What is lowest goes to \"Lowest\", what is highest to \"Highest\", everything between in proportion.",
          { { "from", "From", Setting::choice, 0.0, "from the curve's own lowest and highest|from the slot's whole range" },
            { "low", "Lowest", Setting::height, 0.0, "" }, { "high", "Highest", Setting::height, 1.0, "" } } },
        { "curve.shuffleValues", onCurve, "Shuffle the Values",
          "The values come in an order left to chance. Every point stays at its time. The same seed gives the same order again.",
          { { "seed", "Seed", Setting::seed, 1.0, "" }, { "bends", "Bends", Setting::choice, 0.0, bends } } },
        { "curve.shuffleSpacing", onCurve, "Shuffle the Spacing",
          "The distances between the points come in an order left to chance. The values stay in their order.",
          { { "seed", "Seed", Setting::seed, 1.0, "" } } },
        { "curve.repeat", onCurve, "Repeat the Curve",
          "The curve so many times in a row, squeezed into the length of the note.",
          { { "times", "Times", Setting::count, 2.0, "" } } },
        { "curve.repeatRising", onCurve, "Repeat in Rising Steps",
          "The curve so many times in a row, each time a step higher: the copies share the slot's range between them, the first at the bottom.",
          { { "times", "Times", Setting::count, 2.0, "" } } },
        { "curve.thin", onCurve, "Thin the Curve",
          "Points are left out as long as the curve stays within the tolerance of what it was. The first and the last point stay.",
          { { "tolerance", "Tolerance", Setting::span, 0.02, "" } } },

        // Stage 9e: Trajet's curve tools. The three that draw make a curve whether the note held one or not.
        { "curve.smooth", onCurve, "Smooth the Curve",
          "Every value between the two ends is drawn towards its neighbours, so that corners get rounder. Times and bends stay.",
          { { "times", "Times", Setting::count, 1.0, "" } } },
        { "curve.wave", onCurve, "Draw a Wave",
          "A wave is drawn into the slot of every selected note, in the place of what was there: so many cycles a second, between the two heights.",
          { { "shape", "Shape", Setting::choice, 0.0, "a sine|a triangle|a square|a saw going up|a saw going down" },
            { "rate", "Cycles", Setting::rate, 2.0, "" }, { "phase", "Begins at", Setting::amount, 0.0, "" },
            { "low", "Lowest", Setting::height, 0.0, "" }, { "high", "Highest", Setting::height, 1.0, "" } },
          Command::nothing, Command::drawsCurve },
        { "curve.chance", onCurve, "Draw by Chance",
          "Values left to chance are drawn into the slot of every selected note, in the place of what was there: so many a second, between the two heights.",
          { { "mode", "Mode", Setting::choice, 0.0, "in steps|rounded into each other|a slow drift" },
            { "rate", "Values", Setting::rate, 4.0, "" },
            { "low", "Lowest", Setting::height, 0.0, "" }, { "high", "Highest", Setting::height, 1.0, "" },
            { "seed", "Seed", Setting::seed, 1.0, "" } },
          Command::nothing, Command::drawsCurve },
        { "curve.formula", onCurve, "Draw a Formula",
          "A formula draws the curve of every selected note: t runs from 0 to 1 over the note, s is the seconds since its start. What it gives, from 0 to 1, lies between the two heights.",
          { { "formula", "Formula", Setting::formula, 0.0, "" },
            { "low", "Lowest", Setting::height, 0.0, "" }, { "high", "Highest", Setting::height, 1.0, "" } },
          Command::nothing, Command::drawsCurve },

        { "pair.keep", twoCurves, "Keep as Curve B",
          "The curve of the selected note is kept as Curve B, for the commands below and those along Curve B. No note is changed.", {}, Command::readsOnly },
        { "pair.join", twoCurves, "Join with Curve B",
          "The note's own curve is squeezed into the first half of the note, and Curve B follows in the second half.", {}, Command::curveB },
        { "pair.morph", twoCurves, "Morph towards Curve B",
          "The curve moves so far towards Curve B: 0 % leaves it as it is, 100 % makes it Curve B.",
          { { "amount", "Amount", Setting::amount, 0.5, "" } }, Command::curveB },

        // Stage 9e: the patch's "apply mod-env selection".
        { "pair.spread", twoCurves, "Curve B over the Notes",
          "Curve B is laid over the selected notes, from the first start to the last end, and every note gets its piece of it in the slot, in the place of what was there.",
          {}, Command::curveB, Command::drawsCurve },

        { "slot.copyTo", slotToSlot, "Copy to Another Slot",
          "The curve is copied into another slot of the same note, at the same heights of that slot's range. What that slot held is replaced.",
          { { "to", "To", Setting::slot, 0.0, "" } } },
        { "slot.moveTo", slotToSlot, "Move to Another Slot",
          "The curve goes to another slot of the same note, and the slot it came from is emptied.",
          { { "to", "To", Setting::slot, 0.0, "" } } },

        // Stage 9c: on the notes themselves.
        { "notes.retrograde", onNotes, "Play the Notes Backwards",
          "The selected notes backwards in time: the note that ended last begins first. The glide and the curves of every note are turned round with it.",
          { { "within", "Turned", Setting::choice, 0.0, "within the span of the selected notes|within the whole roll" },
            { "markers", "Markers", Setting::choice, 0.0, "the markers stay|the markers in that span turn along" } },
          Command::nothing, Command::onNotes },
        { "notes.invert", onNotes, "Mirror the Pitches",
          "Every pitch is mirrored around an axis: what lay above it comes as far below. A glide is mirrored with its note.",
          { { "around", "Around", Setting::choice, 0.0, "around the pitch typed below|around the first selected note|around the middle of the selected notes" },
            { "axis", "Axis", Setting::pitch, 6000.0, "" } },
          Command::nothing, Command::onNotes },
        { "notes.toGlide", onNotes, "Notes to One Gliding Note",
          "The selected notes of a voice become one note that glides from pitch to pitch: it begins as the first note and reaches every next pitch where that note began.",
          { { "ends", "Ends", Setting::choice, 0.0, "it ends where the last note ended|it ends where the last note began" } },
          Command::nothing, Command::onNotes },
        // Stage 9e: bach's slice and explodechords.
        { "notes.slice", onNotes, "Cut the Notes",
          "The selected notes are cut in pieces: at the playhead, at a time, in equal parts, every so many ms, or in proportions (3:5:2:1). A glide and the curves are cut with their note.",
          { { "how", "How", Setting::choice, 0.0, "at the playhead|at the time typed below|into equal parts|every so many ms|in the proportions typed below" },
            { "at", "At", Setting::ms, 1000.0, "" }, { "parts", "Parts", Setting::count, 2.0, "" }, { "every", "Every", Setting::ms, 250.0, "" },
            { "proportions", "Proportions", Setting::words, 0.0, "" } },
          Command::nothing, Command::onNotes },
        { "notes.explode", onNotes, "Chords to Single Notes",
          "Every selected note that stands in a chord with others gets a chord of its own, at the same time: the notes can then be moved and timed one by one.",
          {}, Command::nothing, Command::onNotes },
        { "notes.vary", onNotes, "Vary by Chance",
          "Every selected note is moved a little, by chance: its start, pitch, length and velocity each by at most the amount given. 0 leaves that one as it is.",
          { { "onsets", "Starts", Setting::ms, 0.0, "" }, { "pitches", "Pitches", Setting::cents, 0.0, "" },
            { "lengths", "Lengths", Setting::ms, 0.0, "" }, { "velocities", "Velocities", Setting::velocity, 0.0, "" },
            { "seed", "Seed", Setting::seed, 1.0, "" } },
          Command::nothing, Command::onNotes },

        // Stage 9d.1: time and pitch of the selected notes, by an amount.
        { "notes.stretch", timeAndPitch, "Stretch in Time",
          "The selected notes are stretched or squeezed in time, from the start of the first: their starts and their lengths alike. 100 % changes nothing.",
          { { "how", "How", Setting::choice, 0.0, "to a percentage|to a length" },
            { "percent", "Percent", Setting::percent, 100.0, "" }, { "length", "Length", Setting::ms, 1000.0, "" } },
          Command::nothing, Command::onNotes },
        { "notes.move", timeAndPitch, "Move in Time",
          "The selected notes begin that much later, or earlier with a negative amount.",
          { { "by", "By", Setting::shift, 0.0, "" } },
          Command::nothing, Command::onNotes },
        { "notes.transpose", timeAndPitch, "Transpose",
          "The selected notes sound that many cents higher, or lower with a negative amount. 100 cents is a semitone, 25 an eighth tone.",
          { { "by", "By", Setting::interval, 0.0, "" } },
          Command::nothing, Command::onNotes },
        { "notes.freqShift", timeAndPitch, "Shift the Frequencies",
          "Every pitch moves by the same number of Hz, not of cents: low notes move further on the staff than high ones, and intervals change. A glide is shifted point by point.",
          { { "by", "By", Setting::hertz, 0.0, "" } },
          Command::nothing, Command::onNotes },
        { "notes.rotate", timeAndPitch, "Rotate in Time",
          "The selected notes go round a circle of time that stays where it is; a positive amount is earlier. A note that crosses the end is cut: the rest comes in at the start as a new note.",
          { { "by", "By", Setting::shift, 0.0, "" },
            { "within", "Turned", Setting::choice, 0.0, "within the span of the selected notes|within the whole roll" } },
          Command::nothing, Command::onNotes },
        { "notes.agogics", timeAndPitch, "Repeat, Faster or Slower",
          "The selected notes repeated, the speed changing evenly to the end: an accelerando or a rallentando. Give the speed at the end (2 is twice as fast) or the length of the whole.",
          { { "times", "Times", Setting::count, 4.0, "" },
            { "how", "How", Setting::choice, 0.0, "to a speed at the end|to a length of the whole" },
            { "speed", "End speed", Setting::factor, 2.0, "" }, { "length", "Length", Setting::ms, 4000.0, "" } },
          Command::nothing, Command::onNotes },

        // Stage 9d.2: along Curve B, which lies over the span of the selected notes: its left end at the first start, its right end at the last end.
        { "notes.velocityCurve", alongB, "Velocities along Curve B",
          "Every velocity is multiplied by what Curve B says at the note's start: its bottom stands for the first number, its top for the second. 1 leaves a velocity as it is.",
          { { "low", "Bottom", Setting::factor, 0.0, "" }, { "high", "Top", Setting::factor, 2.0, "" } },
          Command::curveB, Command::onNotes },
        { "notes.speedCurve", alongB, "Speed along Curve B",
          "Time is warped: Curve B gives the speed at every moment. 2 is twice as fast there (notes closer and shorter), 0.5 half as fast; 1 changes nothing.",
          { { "low", "Bottom", Setting::factor, 0.2, "" }, { "high", "Top", Setting::factor, 5.0, "" } },
          Command::curveB, Command::onNotes },
        { "notes.transposeCurve", alongB, "Transpose along Curve B",
          "Every note is transposed by what Curve B says at its start, in cents.",
          { { "low", "Bottom", Setting::interval, -1200.0, "" }, { "high", "Top", Setting::interval, 1200.0, "" } },
          Command::curveB, Command::onNotes },
        { "notes.freqShiftCurve", alongB, "Shift the Frequencies along Curve B",
          "Every note is shifted by what Curve B says at its start, in Hz.",
          { { "low", "Bottom", Setting::hertz, -900.0, "" }, { "high", "Top", Setting::hertz, 900.0, "" } },
          Command::curveB, Command::onNotes },

        { "sound.random", sounds, "Sounds by Chance",
          "Every selected note gets a sound in slot 1, drawn by chance from the names typed here, with commas between them. Nothing typed: from all the sounds its voice offers.",
          { { "sounds", "From these sounds", Setting::text, 0.0, "" },
            { "repeats", "Repeats", Setting::choice, 0.0, "a sound may come twice in a row|never the same sound twice in a row" },
            { "seed", "Seed", Setting::seed, 1.0, "" } },
          Command::nothing, Command::onNotes },

        // Stage 9f.1: a script gets the selected notes and gives them back changed (Model/Script does the work).
        { scriptCommand, scripts, "Run a Script",
          "A script in JavaScript gets the selected notes, with their glides and slots, and what it returns stands in their place. Scripts are written in the script window.",
          { { "script", "Script", Setting::script, 0.0, "" }, { "seed", "Seed", Setting::seed, 1.0, "" } },
          Command::nothing, Command::onNotes }
    };
    return all;
}

const Command* find (const juce::String& id)
{
    for (const auto& c : commands())
        if (id == c.id) return &c;
    return nullptr;
}

static double made (const Setting& s, double value)
{
    if (! std::isfinite (value)) return s.standard;
    switch (s.kind)
    {
        case Setting::steps:    return juce::jlimit (-999.0, 999.0, std::round (value));
        case Setting::count:    return juce::jlimit (1.0, 64.0, std::round (value));
        case Setting::height:
        case Setting::span:
        case Setting::amount:   return juce::jlimit (0.0, 1.0, value);
        case Setting::seed:     return juce::jlimit (0.0, 999999.0, std::round (value));
        case Setting::slot:     return juce::jlimit (0.0, 30.0, std::round (value));
        case Setting::choice:
        {
            const int count = juce::StringArray::fromTokens (s.choices, "|", "").size();
            return (double) juce::jlimit (0, juce::jmax (0, count - 1), juce::roundToInt (value));
        }
        case Setting::ms:       return juce::jlimit (0.0, 600000.0, value);
        case Setting::cents:    return juce::jlimit (0.0, 14400.0, value);
        case Setting::velocity: return juce::jlimit (0.0, 127.0, std::round (value));
        case Setting::pitch:    return juce::jlimit (0.0, 14400.0, value);
        case Setting::text:     return 0.0;
        case Setting::formula:  return 0.0;
        case Setting::words:    return 0.0;
        case Setting::script:   return 0.0;
        case Setting::rate:     return juce::jlimit (0.001, 1000.0, value);
        case Setting::percent:  return juce::jlimit (1.0, 10000.0, value);
        case Setting::shift:    return juce::jlimit (-600000.0, 600000.0, value);
        case Setting::interval: return juce::jlimit (-14400.0, 14400.0, value);
        case Setting::hertz:    return juce::jlimit (-20000.0, 20000.0, value);
        case Setting::factor:   return juce::jlimit (0.0, 100.0, value);
    }
    return value;
}

Values standardValues (const Command& c)
{
    Values v;
    for (const auto& s : c.settings) v[s.id] = s.standard;
    return v;
}

Values complete (const Command& c, const Values& given)
{
    Values v;
    for (const auto& s : c.settings)
    {
        const auto found = given.find (s.id);
        v[s.id] = made (s, found != given.end() ? found->second : s.standard);
    }
    return v;
}

static juce::String plainNumber (double value)
{
    if (std::abs (value - std::round (value)) < 1.0e-6) return juce::String (juce::roundToInt (value));
    return juce::String (value, 2).trimCharactersAtEnd ("0").trimCharactersAtEnd (".");
}

bool usesChance (const Command& c)
{
    for (const auto& s : c.settings)
        if (s.kind == Setting::seed) return true;
    return false;
}

juce::String inWords (const Command& c, const Values& given, const slots::Unit* unit, const Texts* texts)
{
    const auto v = complete (c, given);
    // (The stretch has two ways and says only the one chosen.)
    if (juce::String (c.id) == "notes.stretch")
        return juce::roundToInt (v.at ("how")) == 1 ? "to a length of " + plainNumber (v.at ("length")) + " ms" : "to " + plainNumber (v.at ("percent")) + " %";
    if (juce::String (c.id) == "notes.slice")
    {
        const int how = juce::roundToInt (v.at ("how"));
        if (how == 4)
        {
            // (The proportions as they were understood: "3:5:2:1".)
            juce::StringArray numbers;
            if (texts != nullptr && texts->count ("proportions") > 0)
                for (const double part : proportionsIn (texts->at ("proportions"))) numbers.add (plainNumber (part));
            return numbers.isEmpty() ? juce::String ("in proportions (none typed yet)") : "in the proportions " + numbers.joinIntoString (":");
        }
        return how == 1 ? "at " + plainNumber (v.at ("at")) + " ms" : how == 2 ? "into " + plainNumber (v.at ("parts")) + " equal parts"
             : how == 3 ? "every " + plainNumber (v.at ("every")) + " ms" : juce::String ("at the playhead");
    }
    if (juce::String (c.id) == "notes.agogics")
        return plainNumber (v.at ("times")) + (juce::roundToInt (v.at ("times")) == 1 ? " time, " : " times, ")
               + (juce::roundToInt (v.at ("how")) == 1 ? "to a length of " + plainNumber (v.at ("length")) + " ms" : "to " + plainNumber (v.at ("speed")) + " times the speed");
    // (Along Curve B: what its bottom and its top stand for.)
    if (c.needs == Command::curveB && c.acts == Command::onNotes)
    {
        const juce::String id (c.id);
        const juce::String unitWord = id == "notes.transposeCurve" ? " cents" : id == "notes.freqShiftCurve" ? " Hz" : juce::String();
        return "from " + plainNumber (v.at ("low")) + " to " + plainNumber (v.at ("high")) + unitWord;
    }
    const juce::String dots = juce::String::fromUTF8 (" \xe2\x80\xa6 ");
    auto height = [unit] (double part)
    {
        if (unit == nullptr) return plainNumber (part * 100.0) + " %";
        return unit->text (unit->low + part * (unit->high - unit->low));
    };
    const bool isScale = juce::String (c.id) == "curve.scale";
    const juce::String plusMinus = juce::String::fromUTF8 (" \xc2\xb1");
    juce::StringArray words;
    for (const auto& s : c.settings)
    {
        const double value = v.at (s.id);
        const int n = juce::roundToInt (value);
        switch (s.kind)
        {
            case Setting::steps:    words.add (juce::String (n) + (std::abs (n) == 1 ? " step" : " steps")); break;
            case Setting::count:    words.add (juce::String (n) + (n == 1 ? " time" : " times")); break;
            case Setting::seed:     words.add ("seed " + juce::String (n)); break;
            case Setting::amount:
                // (Where a wave begins in its cycle is said only when it is not at the start.)
                if (juce::String (s.id) == "phase") { if (value > 0.0) words.add ("beginning " + plainNumber (value * 100.0) + " % into its cycle"); }
                else words.add (plainNumber (value * 100.0) + " %");
                break;
            case Setting::slot:     words.add (n > 0 ? "to slot " + juce::String (n) : juce::String ("no slot chosen")); break;
            case Setting::span:
                words.add ("within " + (unit == nullptr ? plainNumber (value * 100.0) + " %"
                                                         : plainNumber (value * std::abs (unit->high - unit->low)) + (unit->suffix.isNotEmpty() ? " " + unit->suffix : juce::String())));
                break;
            case Setting::choice:
                if (! ((isScale || juce::String (s.id) == "bends") && n == 0))      // (the usual way is not said every time)
                    words.add (juce::StringArray::fromTokens (s.choices, "|", "")[n]);
                break;
            case Setting::height:   break;      // (told below, both together)
            // Stage 9c. An amount of 0 changes nothing and is not said.
            case Setting::ms:       if (value > 0.0) words.add (juce::String (s.label).toLowerCase() + plusMinus + plainNumber (value) + " ms"); break;
            case Setting::cents:    if (value > 0.0) words.add (juce::String (s.label).toLowerCase() + plusMinus + plainNumber (value) + " cents"); break;
            case Setting::velocity: if (n > 0) words.add (juce::String (s.label).toLowerCase() + plusMinus + juce::String (n)); break;
            case Setting::pitch:
                if (! (v.count ("around") > 0 && juce::roundToInt (v.at ("around")) != 0)) words.add (plainNumber (value) + " cents");
                break;
            case Setting::percent:  words.add (plainNumber (value) + " %"); break;
            case Setting::shift:    words.add ("by " + plainNumber (value) + " ms"); break;
            case Setting::interval: words.add ("by " + plainNumber (value) + " cents"); break;
            case Setting::hertz:    words.add ("by " + plainNumber (value) + " Hz"); break;
            case Setting::factor:   words.add ("times " + plainNumber (value)); break;
            case Setting::rate:     words.add (plainNumber (value) + " a second"); break;
            case Setting::formula:
            case Setting::words:
                if (texts != nullptr && texts->count (s.id) > 0 && texts->at (s.id).isNotEmpty()) words.add (texts->at (s.id));
                break;
            case Setting::script:
                words.insert (0, texts != nullptr && texts->count (s.id) > 0 && texts->at (s.id).isNotEmpty() ? "\"" + texts->at (s.id) + "\"" : juce::String ("no script chosen"));
                break;
            case Setting::text:
            {
                const auto names = texts != nullptr && texts->count (s.id) > 0 ? namesIn (texts->at (s.id)) : juce::StringArray();
                if (names.isEmpty())        words.add ("from all the voice offers");
                else if (names.size() <= 4) words.add ("from " + names.joinIntoString (", "));
                else                        words.add ("from " + juce::String (names.size()) + " sounds");
                break;
            }
        }
    }
    if (isScale)
        words.insert (0, "to " + height (v.at ("low")) + dots + height (v.at ("high")));
    // (A curve that is drawn: between which heights, when not over the whole range.)
    if (c.acts == Command::drawsCurve && v.count ("low") > 0 && v.count ("high") > 0 && ! (v.at ("low") <= 0.0 && v.at ("high") >= 1.0))
        words.add ("between " + height (v.at ("low")) + " and " + height (v.at ("high")));
    return words.joinIntoString (", ");
}

// --- The rows ----------------------------------------------------------------------------


static int wrapped (int index, int count)
{
    const int r = index % count;
    return r < 0 ? r + count : r;
}

Row reverseValues (Row points, bool bendsTravel)
{
    const size_t n = points.size();
    for (size_t i = 0; i < n / 2; ++i)
    {
        std::swap (points[i].y, points[n - 1 - i].y);
        if (bendsTravel) std::swap (points[i].slope, points[n - 1 - i].slope);
    }
    return points;
}

/** The row with the distances between its points taken from `distance (k)`, k from 0. */
template <typename Distance>
static Row respaced (Row points, Distance distance)
{
    for (size_t k = 1; k < points.size(); ++k)
        points[k].x = points[k - 1].x + distance ((int) k - 1);
    return points;
}

Row reverseSpacing (Row points)
{
    const int n = (int) points.size();
    if (n < 3) return points;
    const Row was = points;
    return respaced (std::move (points), [&was, n] (int k) { return was[(size_t) (n - 1 - k)].x - was[(size_t) (n - 2 - k)].x; });
}

Row retrograde (const Row& points, double low, double high)
{
    const int n = (int) points.size();
    Row result;
    result.reserve (points.size());
    for (int j = 0; j < n; ++j)
    {
        const auto& from = points[(size_t) (n - 1 - j)];
        // The line that leads to this point is the one that left it, heard the other way round.
        const double left = j == 0 ? 0.0 : points[(size_t) (n - j)].slope;
        const double slope = std::abs (left) < 1.0e-12 ? 0.0 : -left;
        result.push_back ({ low + high - from.x, from.y, slope });
    }
    return result;
}

Row invert (Row points, double low, double high)
{
    for (auto& p : points) p.y = low + high - p.y;
    return points;
}

Row rotateValues (Row points, int steps, bool bendsTravel)
{
    const int n = (int) points.size();
    if (n < 2) return points;
    const Row was = points;
    for (int k = 0; k < n; ++k)
    {
        const auto& from = was[(size_t) wrapped (k + steps, n)];
        points[(size_t) k].y = from.y;
        if (bendsTravel) points[(size_t) k].slope = from.slope;
    }
    return points;
}

Row rotateSpacing (Row points, int steps)
{
    const int n = (int) points.size();
    if (n < 3) return points;
    const Row was = points;
    return respaced (std::move (points), [&was, n, steps] (int k)
    {
        const int from = wrapped (k + steps, n - 1);
        return was[(size_t) from + 1].x - was[(size_t) from].x;
    });
}

Row scale (Row points, double fromLow, double fromHigh, double toLow, double toHigh, bool& wasFlat)
{
    wasFlat = false;
    if (points.empty()) return points;
    if (std::abs (fromHigh - fromLow) < 1.0e-12) { wasFlat = true; return points; }
    for (auto& p : points) p.y = toLow + (p.y - fromLow) / (fromHigh - fromLow) * (toHigh - toLow);
    return points;
}

// --- Stage 9b ---

/** The next number of a row that depends on its start alone (SplitMix64): the same on every machine and with
    every compiler, which the standard library's shuffle does not promise. */
static juce::uint64 nextOf (juce::uint64& state)
{
    state += 0x9E3779B97F4A7C15ULL;
    juce::uint64 z = state;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

std::vector<int> shuffled (int count, juce::int64 seed)
{
    std::vector<int> order;
    for (int i = 0; i < count; ++i) order.push_back (i);
    auto state = (juce::uint64) seed;
    for (int i = count - 1; i > 0; --i)
        std::swap (order[(size_t) i], order[(size_t) (nextOf (state) % (juce::uint64) (i + 1))]);
    return order;
}

Row shuffleValues (Row points, juce::int64 seed, bool bendsTravel)
{
    const Row was = points;
    const auto order = shuffled ((int) points.size(), seed);
    for (size_t k = 0; k < points.size(); ++k)
    {
        points[k].y = was[(size_t) order[k]].y;
        if (bendsTravel) points[k].slope = was[(size_t) order[k]].slope;
    }
    return points;
}

Row shuffleSpacing (Row points, juce::int64 seed)
{
    const int n = (int) points.size();
    if (n < 3) return points;
    const Row was = points;
    const auto order = shuffled (n - 1, seed);
    return respaced (std::move (points), [&was, &order] (int k)
    {
        const auto from = (size_t) order[(size_t) k];
        return was[from + 1].x - was[from].x;
    });
}

/** Adds a point to a row that grows from left to right. A point that lies exactly on the last one is left out;
    one that begins a new stretch is reached by a straight line. */
static void addTo (Row& row, curves::Point p, bool beginsStretch)
{
    if (beginsStretch)
    {
        p.slope = 0.0;
        if (! row.empty() && std::abs (row.back().x - p.x) < 1.0e-9 && std::abs (row.back().y - p.y) < 1.0e-9) return;
    }
    row.push_back (p);
}

Row repeated (const Row& points, int times, double low, double high, bool rise, double bottom, double top)
{
    if (points.empty() || times < 2) return points;
    Row result;
    result.reserve (points.size() * (size_t) times);
    for (int k = 0; k < times; ++k)
        for (size_t i = 0; i < points.size(); ++i)
        {
            auto p = points[i];
            p.x = low + ((p.x - low) + k * (high - low)) / times;
            if (rise) p.y = bottom + ((p.y - bottom) + k * (top - bottom)) / times;
            addTo (result, p, k > 0 && i == 0);
        }
    return result;
}

Row thinned (const Row& points, double tolerance)
{
    const int n = (int) points.size();
    if (n < 3) return points;

    // Where the two curves are compared: at every point, and at eight places inside every line (a line can be bent).
    std::vector<double> places;
    for (int i = 0; i < n; ++i)
    {
        places.push_back (points[(size_t) i].x);
        if (i + 1 < n && points[(size_t) i + 1].x > points[(size_t) i].x)
            for (int k = 1; k <= 8; ++k)
                places.push_back (points[(size_t) i].x + (points[(size_t) i + 1].x - points[(size_t) i].x) * k / 9.0);
    }

    std::vector<char> stays ((size_t) n, 0);
    stays.front() = stays.back() = 1;
    // The curve made of the points that stay; a line that lost points on its way is straight.
    auto made = [&points, &stays, n]
    {
        Row now;
        int before = -1;
        for (int i = 0; i < n; ++i)
            if (stays[(size_t) i])
            {
                auto p = points[(size_t) i];
                if (before >= 0 && before != i - 1) p.slope = 0.0;
                now.push_back (p);
                before = i;
            }
        return now;
    };
    // How far it lies from the first curve at its worst, and where.
    auto worstOf = [&points, &places] (const Row& now, double& where)
    {
        double worst = 0.0;
        for (double x : places)
        {
            const double off = std::abs (curves::valueAt (points, x) - curves::valueAt (now, x));
            if (off > worst) { worst = off; where = x; }
        }
        return worst;
    };

    // Points come back one by one, each time the one nearest to where the curves differ most, until the curve is
    // within the tolerance.
    for (;;)
    {
        double worstAt = 0.0;
        if (worstOf (made(), worstAt) <= tolerance) break;
        int back = -1;
        double nearest = 0.0;
        for (int i = 0; i < n; ++i)
            if (! stays[(size_t) i])
            {
                const double away = std::abs (points[(size_t) i].x - worstAt);
                if (back < 0 || away < nearest) { back = i; nearest = away; }
            }
        if (back < 0) break;
        stays[(size_t) back] = 1;
    }
    // Then every point that came back is tried once more: it goes again when the curve stays within the tolerance
    // without it (a point brought back early can be made needless by its neighbours).
    for (int i = 1; i + 1 < n; ++i)
        if (stays[(size_t) i])
        {
            stays[(size_t) i] = 0;
            double where = 0.0;
            if (worstOf (made(), where) > tolerance) stays[(size_t) i] = 1;
        }
    return made();
}

std::vector<double> proportionsIn (const juce::String& typed)
{
    std::vector<double> parts;
    juce::StringArray tokens;
    tokens.addTokens (typed.replaceCharacter (',', '.'), ": ;/\t", "");       // (a comma is a decimal comma here: 1,5:2)
    tokens.removeEmptyStrings();
    for (const auto& token : tokens)
    {
        if (! (token.containsOnly ("0123456789.") && token.containsAnyOf ("0123456789") && token.indexOfChar ('.') == token.lastIndexOfChar ('.'))) return {};
        const double value = token.getDoubleValue();
        if (! (value > 0.0) || ! std::isfinite (value)) return {};
        parts.push_back (value);
    }
    if (parts.size() < 2 || parts.size() > 2000) return {};
    return parts;
}

Row toUnit (const Row& points, const curves::Frame& frame)
{
    Row unit = points;
    const double across = frame.xHigh - frame.xLow, up = frame.yHigh - frame.yLow;
    for (auto& p : unit)
    {
        p.x = std::abs (across) > 1.0e-12 ? (p.x - frame.xLow) / across : 0.0;
        p.y = std::abs (up) > 1.0e-12 ? (p.y - frame.yLow) / up : 0.0;
    }
    return unit;
}

Row fromUnit (const Row& unit, const curves::Frame& frame)
{
    Row points = unit;
    for (auto& p : points)
    {
        p.x = frame.xLow + p.x * (frame.xHigh - frame.xLow);
        p.y = frame.yLow + p.y * (frame.yHigh - frame.yLow);
    }
    return points;
}

Row joined (const Row& first, const Row& second, double low, double high)
{
    if (second.empty()) return first;
    Row result;
    for (auto p : first)
    {
        p.x = low + (p.x - low) / 2.0;
        result.push_back (p);
    }
    for (size_t i = 0; i < second.size(); ++i)
    {
        auto p = second[i];
        p.x = (low + high) / 2.0 + (p.x - low) / 2.0;
        addTo (result, p, i == 0);
    }
    return result;
}

Row morphed (const Row& from, const Row& to, double amount)
{
    if (from.empty() || to.empty()) return from;
    Row result;
    if (from.size() == to.size())
    {
        // Point by point: time, value and bend (as the "interp A/B" of the Max patch does).
        for (size_t i = 0; i < from.size(); ++i)
            result.push_back ({ from[i].x + (to[i].x - from[i].x) * amount, from[i].y + (to[i].y - from[i].y) * amount,
                                from[i].slope + (to[i].slope - from[i].slope) * amount });
        return result;
    }
    // Other numbers of points: a point wherever either curve has one, at the blended height.
    std::vector<double> places;
    for (const auto& p : from) places.push_back (p.x);
    for (const auto& p : to) places.push_back (p.x);
    std::sort (places.begin(), places.end());
    for (double x : places)
    {
        if (! result.empty() && std::abs (result.back().x - x) < 1.0e-9) continue;
        const double a = curves::valueAt (from, x), b = curves::valueAt (to, x);
        result.push_back ({ x, a + (b - a) * amount, 0.0 });
    }
    return result;
}

// --- Stage 9e: Trajet's curve tools -------------------------------------------------------

Row smoothed (Row points, int times)
{
    if (points.size() < 3) return points;
    for (int pass = 0; pass < juce::jmax (1, times); ++pass)
    {
        const Row was = points;
        for (size_t i = 1; i + 1 < points.size(); ++i)
            points[i].y = 0.25 * was[i - 1].y + 0.5 * was[i].y + 0.25 * was[i + 1].y;
    }
    return points;
}

namespace
{
    /** A row drawn finely from `valueAt (ms)` and thinned, as Trajet bakes a smooth generator. */
    template <typename ValueAt>
    Row drawnFinely (double length, double cycles, ValueAt&& valueAt)
    {
        const int samples = juce::jlimit (32, 8000, (int) (cycles * 48.0));
        Row row;
        for (int i = 0; i <= samples; ++i)
        {
            const double x = length * (double) i / (double) samples;
            row.push_back ({ x, juce::jlimit (0.0, 1.0, (double) valueAt (x)), 0.0 });
        }
        return thinned (row, 0.0015);
    }

    /** Adds a point, unless it is the same as the last one. */
    void put (Row& row, double x, double y)
    {
        y = std::round (y * 1.0e7) / 1.0e7;         // (a corner is read a hair inside its stretch: 0.999999999 is 1)
        if (! row.empty() && std::abs (row.back().x - x) < 1.0e-6 && std::abs (row.back().y - y) < 1.0e-6) return;
        row.push_back ({ x, y, 0.0 });
    }
}

Row waveRow (int shape, double perSecond, double phase, double length)
{
    if (length <= 0.0) return {};
    perSecond = juce::jlimit (0.001, 1000.0, perSecond);
    const double perMs = perSecond / 1000.0;
    phase -= std::floor (phase);
    auto valueAtPhase = [shape] (double p)      // p: where in the cycle, 0 to 1 (Trajet's shapes)
    {
        switch (shape)
        {
            case 0:  return 0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * p);     // starts at the bottom
            case 1:  return p < 0.5 ? 2.0 * p : 2.0 - 2.0 * p;
            case 2:  return p < 0.5 ? 1.0 : 0.0;
            case 3:  return p;
            default: return 1.0 - p;
        }
    };
    if (shape == 0)
        return drawnFinely (length, std::max (1.0, length * perMs), [&] (double x)
        {
            const double at = x * perMs + phase;
            return valueAtPhase (at - std::floor (at));
        });

    // The straight shapes, exactly: a point at every corner; a jump is two points at one time.
    const double corner = shape == 1 || shape == 2 ? 0.5 : 1.0;        // corners every half cycle, or every cycle
    const double from = phase, to = length * perMs + phase;           // in cycles
    Row row;
    double here = from;
    int guard = 0;
    while (here < to - 1.0e-12 && guard++ < 200000)
    {
        const double next = std::min (to, (std::floor (here / corner + 1.0e-9) + 1.0) * corner);
        const double inside = 1.0e-9 * corner;
        auto at = [&] (double cycles) { const double p = cycles - std::floor (cycles); return valueAtPhase (p); };
        put (row, (here - from) / perMs, at (here + inside));
        // (What the shape reaches at the end of this stretch, coming from inside it.)
        const double endValue = shape == 1 ? (((juce::int64) std::floor (here / corner + 1.0e-9)) % 2 == 0 ? at (here + inside) + (next - here) * 2.0 : at (here + inside) - (next - here) * 2.0)
                              : shape == 3 ? at (here + inside) + (next - here)
                              : shape == 4 ? at (here + inside) - (next - here)
                              : at (here + inside);
        put (row, (next - from) / perMs, juce::jlimit (0.0, 1.0, endValue));
        here = next;
    }
    if (! row.empty()) row.back().x = length;
    return row;
}

Row chanceRow (int mode, double perSecond, juce::int64 seed, double length)
{
    if (length <= 0.0) return {};
    perSecond = juce::jlimit (0.001, 1000.0, perSecond);
    const double perMs = perSecond / 1000.0;
    const int key = (int) (seed & 0x7fffffff);
    if (mode == 0)
    {
        // In steps: each value held to the next (Trajet's "stepped").
        Row row;
        const int steps = juce::jlimit (1, 200000, (int) std::ceil (length * perMs - 1.0e-9));
        for (int k = 0; k < steps; ++k)
        {
            const double value = Formula::hash01 (key, k);
            put (row, (double) k / perMs, value);
            put (row, std::min (length, (double) (k + 1) / perMs), value);
        }
        return row;
    }
    if (mode == 1)
        return drawnFinely (length, std::max (1.0, length * perMs), [&] (double x)
        {
            const double at = x * perMs, whole = std::floor (at), part = at - whole;
            const double blend = 0.5 - 0.5 * std::cos (juce::MathConstants<double>::pi * part);
            return Formula::hash01 (key, (juce::int64) whole) * (1.0 - blend) + Formula::hash01 (key, (juce::int64) whole + 1) * blend;
        });
    // A slow wandering: three layers of smooth noise at different speeds (Trajet's "drift").
    return drawnFinely (length, std::max (1.0, length * perMs * 5.17), [&] (double x)
    {
        const double at = x * perMs;
        const double value = 0.57 * Formula::valueNoise (key, at) + 0.29 * Formula::valueNoise (key + 101, at * 2.31) + 0.14 * Formula::valueNoise (key + 211, at * 5.17);
        return juce::jlimit (0.0, 1.0, (value - 0.5) * 1.35 + 0.5);
    });
}

Row formulaRow (const juce::String& formula, double length, juce::String& error)
{
    error.clear();
    if (formula.trim().isEmpty()) { error = "no formula is typed yet"; return {}; }
    const auto expression = Formula::parseCached (formula.trim(), error);
    if (expression == nullptr) { if (error.isEmpty()) error = "the formula cannot be read"; return {}; }
    if (length <= 0.0) return {};
    return drawnFinely (length, 32.0, [&] (double x)
    {
        Formula::Variables variables;
        variables.t = x / length;
        variables.s = x / 1000.0;
        variables.b = variables.s;
        const double value = expression->eval (variables);
        return std::isfinite (value) ? juce::jlimit (0.0, 1.0, value) : 0.0;
    });
}

Row pieceOf (const Row& unit, double from, double to)
{
    Row piece;
    if (unit.empty() || to - from <= 1.0e-12) return piece;
    const double across = to - from;
    double bendAtEnd = 0.0;
    bool endHasBend = false;
    piece.push_back ({ 0.0, juce::jlimit (0.0, 1.0, curves::valueAt (unit, from)), 0.0 });
    for (const auto& p : unit)
    {
        if (p.x <= from + 1.0e-12) continue;
        if (p.x >= to - 1.0e-12) { if (! endHasBend) { bendAtEnd = p.slope; endHasBend = true; } continue; }
        piece.push_back ({ (p.x - from) / across, p.y, p.slope });
    }
    piece.push_back ({ 1.0, juce::jlimit (0.0, 1.0, curves::valueAt (unit, to)), bendAtEnd });
    return piece;
}

Row applyTo (const Command& c, const Values& given, const Row& points, const curves::Frame& frame, const Extra& extra)
{
    if (points.empty()) return points;
    const auto v = complete (c, given);
    const juce::String id (c.id);
    const double range = frame.yHigh - frame.yLow;
    // Within the note; a curve that reaches beyond the note's end (a note made shorter) counts within its own reach.
    const double across0 = std::min (frame.xLow, points.front().x), across1 = std::max (frame.xHigh, points.back().x);
    auto ownExtremes = [&points] (double& low, double& high)
    {
        low = high = points.front().y;
        for (const auto& p : points) { low = std::min (low, p.y); high = std::max (high, p.y); }
    };
    auto chance = [&v, &extra]     { return (juce::int64) juce::roundToInt (v.at ("seed")) + (juce::int64) extra.order * 1000003; };
    auto travel = [&v]             { return v.count ("bends") > 0 && juce::roundToInt (v.at ("bends")) == 1; };
    Row result = points;

    if (id == "curve.reverseValues")        result = reverseValues (points, travel());
    else if (id == "curve.reverseSpacing")  result = reverseSpacing (points);
    else if (id == "curve.retrograde")      result = retrograde (points, across0, across1);
    else if (id == "curve.invert")
    {
        double low = frame.yLow, high = frame.yHigh;
        if (juce::roundToInt (v.at ("within")) == 1) ownExtremes (low, high);
        result = invert (points, low, high);
    }
    else if (id == "curve.rotateValues")    result = rotateValues (points, juce::roundToInt (v.at ("steps")), travel());
    else if (id == "curve.rotateSpacing")   result = rotateSpacing (points, juce::roundToInt (v.at ("steps")));
    else if (id == "curve.scale")
    {
        double low = frame.yLow, high = frame.yHigh;
        if (juce::roundToInt (v.at ("from")) == 0) ownExtremes (low, high);
        bool flat = false;
        result = scale (points, low, high, frame.yLow + v.at ("low") * range, frame.yLow + v.at ("high") * range, flat);
    }
    else if (id == "curve.shuffleValues")   result = shuffleValues (points, chance(), travel());
    else if (id == "curve.shuffleSpacing")  result = shuffleSpacing (points, chance());
    else if (id == "curve.repeat")          result = repeated (points, juce::roundToInt (v.at ("times")), across0, across1);
    else if (id == "curve.repeatRising")    result = repeated (points, juce::roundToInt (v.at ("times")), across0, across1, true, frame.yLow, frame.yHigh);
    else if (id == "curve.thin")            result = thinned (points, v.at ("tolerance") * std::abs (range));
    else if (id == "curve.smooth")          result = smoothed (points, juce::roundToInt (v.at ("times")));
    else if (id == "pair.join" && ! extra.curveB.empty())
    {
        curves::Frame whole = frame;
        whole.xLow = across0;
        whole.xHigh = across1;
        result = joined (points, fromUnit (extra.curveB, whole), across0, across1);
    }
    else if (id == "pair.morph" && ! extra.curveB.empty())
        result = morphed (points, fromUnit (extra.curveB, frame), v.at ("amount"));

    for (auto& p : result) p.y = juce::jlimit (std::min (frame.yLow, frame.yHigh), std::max (frame.yLow, frame.yHigh), p.y);
    return result;
}

// --- On the notes of a roll ---------------------------------------------------------------

static bool sameRow (const Row& a, const Row& b)
{
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (std::abs (a[i].x - b[i].x) > 1.0e-9 || std::abs (a[i].y - b[i].y) > 1.0e-9 || std::abs (a[i].slope - b[i].slope) > 1.0e-9) return false;
    return true;
}

Outcome apply (Roll& roll, const std::set<NoteRef>& notes, int slot, const Command& command, const Values& values, const Extra& given)
{
    Outcome outcome;
    if (command.needs == Command::readsOnly || command.acts == Command::onNotes) return outcome;
    const bool isCurve = curves::frameOf (roll, slot, 1000.0).isCurve;      // what the roll's table says of that slot

    // From slot to slot: the slot the curve goes to must be another curve slot.
    const juce::String id (command.id);
    const bool toSlot = id == "slot.copyTo" || id == "slot.moveTo";
    const int target = toSlot ? juce::roundToInt (complete (command, values).at ("to")) : 0;
    if (toSlot && (target < 1 || target == slot || ! curves::frameOf (roll, target, 1000.0).isCurve)) return outcome;

    Extra extra = given;
    extra.order = 0;

    // Stage 9e: a command that draws the curve itself, whether the note held one or not.
    if (command.acts == Command::drawsCurve)
    {
        if (! isCurve) { outcome.remarks.add ("slot " + juce::String (slot) + " holds no curves"); return outcome; }
        const auto v = complete (command, values);
        // Over which stretch of time the notes lie (for Curve B over the notes).
        double first = 0.0, last = 0.0;
        bool any = false;
        auto onsetOf = [&roll] (const NoteRef& ref) { return roll.voices[(size_t) ref.voice].chords[(size_t) ref.chord].onset; };
        for (const auto& ref : notes)
            if (const auto* note = edit::noteAt (roll, ref))
            {
                if (edit::isLocked (roll, ref)) continue;
                const double begins = onsetOf (ref), ends = begins + note->duration;
                first = any ? std::min (first, begins) : begins;
                last = any ? std::max (last, ends) : ends;
                any = true;
            }
        const double low = v.count ("low") > 0 ? v.at ("low") : 0.0, high = v.count ("high") > 0 ? v.at ("high") : 1.0;
        for (const auto& ref : notes)
        {
            auto* note = edit::noteAt (roll, ref);
            if (note == nullptr) continue;
            if (edit::isLocked (roll, ref)) { ++outcome.locked; continue; }
            const auto frame = curves::frameOf (roll, slot, note->duration);
            const double length = std::max (1.0, note->duration);
            Row drawn;          // across in ms from the note's start (or from 0 to 1 for a piece of Curve B), up from 0 to 1
            bool unitAcross = false;
            if (id == "curve.wave")         drawn = waveRow (juce::roundToInt (v.at ("shape")), v.at ("rate"), v.at ("phase"), length);
            else if (id == "curve.chance")  drawn = chanceRow (juce::roundToInt (v.at ("mode")), v.at ("rate"), (juce::int64) juce::roundToInt (v.at ("seed")) + (juce::int64) extra.order * 1000003, length);
            else if (id == "curve.formula")
            {
                juce::String error;
                drawn = formulaRow (extra.texts.count ("formula") > 0 ? extra.texts.at ("formula") : juce::String(), length, error);
                if (error.isNotEmpty()) { outcome.remarks.addIfNotAlreadyThere ("the formula is not right: " + error); break; }
            }
            else if (id == "pair.spread")
            {
                if (extra.curveB.empty() || last - first <= 0.0) break;
                drawn = pieceOf (extra.curveB, (onsetOf (ref) - first) / (last - first), (onsetOf (ref) + note->duration - first) / (last - first));
                unitAcross = true;
            }
            ++extra.order;
            Row result;
            for (const auto& p : drawn)
                result.push_back ({ frame.xLow + (unitAcross ? p.x : p.x / length) * (frame.xHigh - frame.xLow),
                                    frame.yLow + (id == "pair.spread" ? p.y : low + p.y * (high - low)) * (frame.yHigh - frame.yLow), p.slope });
            if (result.empty() || sameRow (curves::pointsOf (*note, slot), result)) { ++outcome.same; continue; }
            curves::setPoints (*note, slot, result);
            ++outcome.changed;
        }
        return outcome;
    }

    for (const auto& ref : notes)
    {
        auto* note = edit::noteAt (roll, ref);
        if (note == nullptr) continue;
        const auto points = isCurve ? curves::pointsOf (*note, slot) : Row();
        if (points.empty()) { ++outcome.without; continue; }
        if (edit::isLocked (roll, ref)) { ++outcome.locked; continue; }
        const auto frame = curves::frameOf (roll, slot, note->duration);

        if (toSlot)
        {
            // At the same places of the note and the same heights of the other slot's range.
            const auto there = fromUnit (toUnit (points, frame), curves::frameOf (roll, target, note->duration));
            if (id == "slot.copyTo" && sameRow (curves::pointsOf (*note, target), there)) { ++outcome.same; continue; }
            curves::setPoints (*note, target, there);
            if (id == "slot.moveTo") curves::setPoints (*note, slot, {});
            ++outcome.changed;
            continue;
        }

        const auto result = applyTo (command, values, points, frame, extra);
        ++extra.order;
        if (sameRow (points, result)) { ++outcome.same; continue; }
        curves::setPoints (*note, slot, result);
        ++outcome.changed;
    }
    return outcome;
}

int holding (const Roll& roll, const std::set<NoteRef>& notes, int slot)
{
    if (! curves::frameOf (roll, slot, 1000.0).isCurve) return 0;
    int count = 0;
    for (const auto& ref : notes)
        if (const auto* note = edit::noteAt (roll, ref))
            if (! curves::pointsOf (*note, slot).empty()) ++count;
    return count;
}

Row firstCurve (const Roll& roll, const std::set<NoteRef>& notes, int slot, NoteRef* from)
{
    if (! curves::frameOf (roll, slot, 1000.0).isCurve) return {};
    for (const auto& ref : notes)
        if (const auto* note = edit::noteAt (roll, ref))
        {
            const auto points = curves::pointsOf (*note, slot);
            if (points.empty()) continue;
            if (from != nullptr) *from = ref;
            return toUnit (points, curves::frameOf (roll, slot, note->duration));
        }
    return {};
}

juce::String Outcome::inWords (int slot) const
{
    auto notes = [] (int n) { return juce::String (n) + (n == 1 ? " note" : " notes"); };
    juce::StringArray parts;
    if (changed > 0) parts.add (notes (changed) + " changed");
    if (removed > 0) parts.add (notes (removed) + " went into " + (changed == 1 ? "it" : "them"));
    if (same > 0)    parts.add (notes (same) + (same == 1 ? " came out as it was" : " came out as they were"));
    if (without > 0 && slot > 0) parts.add (notes (without) + (without == 1 ? " holds" : " hold") + " no curve in slot " + juce::String (slot));
    if (without > 0 && slot <= 0) parts.add (notes (without) + (without == 1 ? " has" : " have") + " no sounds to draw from");
    if (locked > 0)  parts.add (notes (locked) + (locked == 1 ? " is locked" : " are locked"));
    if (markers > 0) parts.add (juce::String (markers) + (markers == 1 ? " marker" : " markers") + " turned along");
    parts.addArray (remarks);
    return parts.joinIntoString ("; ");
}

// --- Stage 9c: on the notes themselves ----------------------------------------------------

juce::StringArray namesIn (const juce::String& typed)
{
    juce::StringArray names;
    for (auto name : juce::StringArray::fromTokens (typed, ",;\r\n", ""))
    {
        name = name.trim();
        if (name.isNotEmpty()) names.add (name);        // (the same name twice makes it twice as likely)
    }
    return names;
}

bool retrogradeGlide (Note& note)
{
    auto& b = note.breakpoints;
    const int n = (int) b.size();
    if (n < 2) return false;
    Row row;
    for (const auto& p : b) row.push_back ({ p.position, p.cents, p.slope });
    const double end = b.back().cents;      // where the glide ended: the note begins there now
    const auto turned = retrograde (row, 0.0, 1.0);
    const auto was = b;
    bool changed = std::abs (end) > 1.0e-9;
    for (int k = 0; k < n; ++k)
    {
        auto& p = b[(size_t) k];
        const auto& from = was[(size_t) (n - 1 - k)];
        p.position = juce::jlimit (0.0, 1.0, turned[(size_t) k].x);
        p.cents = turned[(size_t) k].y - end;
        p.slope = turned[(size_t) k].slope;
        p.hasVelocity = from.hasVelocity;
        p.velocity = from.velocity;
        const auto& before = was[(size_t) k];
        changed = changed || std::abs (p.position - before.position) > 1.0e-9 || std::abs (p.cents - before.cents) > 1.0e-9
                  || std::abs (p.slope - before.slope) > 1.0e-9 || p.hasVelocity != before.hasVelocity || p.velocity != before.velocity;
    }
    b.front().position = 0.0;
    b.front().cents = 0.0;
    b.front().slope = 0.0;
    b.back().position = 1.0;
    if (std::abs (end) > 1.0e-9)
    {
        note.cents = juce::jlimit (0.0, 14400.0, note.cents + end);
        note.pitchName.clear();
    }
    return changed;
}

namespace
{
    // Marks that live only inside applyToNotes (RollEdit.cpp has its own two, on other bits).
    constexpr int flagMark = 1 << 22;       // the note is one of those the command was given
    constexpr int flagGone = 1 << 23;       // the note went into another

    bool isFree (const Voice& voice, const Chord& chord, const Note& note)
    {
        return ((voice.flags | chord.flags | note.flags) & flagLocked) == 0;
    }

    /** The chords of every voice in the order of their onsets; notes marked "gone" and chords without notes go. */
    void inOrder (Roll& roll)
    {
        for (auto& voice : roll.voices)
        {
            for (auto& chord : voice.chords)
                chord.notes.erase (std::remove_if (chord.notes.begin(), chord.notes.end(), [] (const Note& n) { return (n.flags & flagGone) != 0; }), chord.notes.end());
            voice.chords.erase (std::remove_if (voice.chords.begin(), voice.chords.end(), [] (const Chord& c) { return c.notes.empty(); }), voice.chords.end());
            std::stable_sort (voice.chords.begin(), voice.chords.end(), [] (const Chord& a, const Chord& b) { return a.onset < b.onset; });
        }
    }

    /** Every marked note that is not locked is replaced by the pieces `piecesOf (chord, note)` gives: notes with
        the onsets they go to (one piece for a note that only moves, several for one that is cut or repeated, none
        for one that stays as it is). A chord that goes as a whole to one onset stays the chord it was (with its
        group); pieces that go elsewhere become chords of their own, those of one chord with the same onset
        together. Returns how many notes were replaced. */
    template <typename PiecesOf>
    int placeMarked (Roll& roll, PiecesOf&& piecesOf)
    {
        int placed = 0;
        for (auto& voice : roll.voices)
        {
            std::vector<Chord> made;
            for (auto& chord : voice.chords)
            {
                // Every note of the chord with where it is now: its own onset when it stays, or the onsets of its pieces.
                std::vector<std::pair<double, Note>> all;
                bool any = false;
                for (auto& note : chord.notes)
                {
                    if ((note.flags & flagMark) && isFree (voice, chord, note))
                    {
                        std::vector<std::pair<double, Note>> pieces = piecesOf (chord, note);
                        if (! pieces.empty())
                        {
                            ++placed;
                            any = true;
                            for (auto& piece : pieces) all.push_back ({ std::max (0.0, piece.first), std::move (piece.second) });
                            continue;
                        }
                    }
                    all.push_back ({ chord.onset, note });
                }
                if (! any) continue;
                // What is at the chord's own onset stays in the chord, in the order the notes had. A chord none of
                // whose notes stays there goes, as the chord it is (with its group), with the earliest of them.
                double home = chord.onset;
                bool someAtHome = false;
                for (const auto& one : all) someAtHome = someAtHome || std::abs (one.first - home) < 1.0e-9;
                if (! someAtHome)
                {
                    home = all.front().first;
                    for (const auto& one : all) home = std::min (home, one.first);
                }
                const Chord empty = chord.withoutNotes();
                chord.onset = home;
                chord.notes.clear();
                std::vector<std::pair<double, Note>> leaving;
                for (auto& one : all)
                {
                    if (std::abs (one.first - home) < 1.0e-9) chord.notes.push_back (std::move (one.second));
                    else leaving.push_back (std::move (one));
                }
                std::stable_sort (leaving.begin(), leaving.end(), [] (const auto& x, const auto& y) { return x.first < y.first; });
                size_t from = 0;
                while (from < leaving.size())
                {
                    Chord one = empty;
                    one.onset = leaving[from].first;
                    while (from < leaving.size() && std::abs (leaving[from].first - one.onset) < 1.0e-9) one.notes.push_back (leaving[from++].second);
                    made.push_back (std::move (one));
                }
            }
            for (auto& one : made) voice.chords.push_back (std::move (one));
        }
        inOrder (roll);
        return placed;
    }

    /** Every marked note that is not locked goes to the onset `newOnset (chord, note)` gives (see placeMarked).
        Returns how many notes moved. */
    template <typename NewOnset>
    int moveMarked (Roll& roll, NewOnset&& newOnset)
    {
        return placeMarked (roll, [&newOnset] (const Chord& chord, const Note& note)
        {
            std::vector<std::pair<double, Note>> pieces;
            const double to = std::max (0.0, (double) newOnset (chord, note));
            if (std::abs (to - chord.onset) > 1.0e-9) pieces.push_back ({ to, note });
            return pieces;
        });
    }

    /** The curves of a note whose times are in ms, stretched for a new length of the note (a curve whose times
        are a share of the note follows by itself). Call it BEFORE the note gets its new length. */
    void stretchCurves (const Roll& roll, Note& note, double newLength)
    {
        if (note.duration <= 0.0) return;
        const double ratio = newLength / note.duration;
        if (std::abs (ratio - 1.0) <= 1.0e-12) return;
        for (int slot = 1; slot <= 30; ++slot)
        {
            const auto frame = curves::frameOf (roll, slot, note.duration);
            if (! frame.isCurve || frame.time != curves::Frame::Time::milliseconds) continue;
            auto points = curves::pointsOf (note, slot);
            if (points.empty()) continue;
            for (auto& point : points) point.x *= ratio;
            curves::setPoints (note, slot, points);
        }
    }

    /** A note's pitch moved by `by` Hz, every point of its glide too (cage.freqshift). True when anything changed. */
    bool shiftFrequency (Note& note, double by, double a4, int& atEdge)
    {
        auto hzOf = [a4] (double cents)     { return a4 * std::pow (2.0, (cents - 6900.0) / 1200.0); };
        auto centsOf = [a4] (double hz)     { return 6900.0 + 1200.0 * std::log2 (hz / a4); };
        const double lowestHz = hzOf (0.0);
        auto shifted = [&] (double cents)
        {
            const double hz = hzOf (cents) + by;
            if (hz <= lowestHz) { ++atEdge; return 0.0; }
            const double wanted = std::round (centsOf (hz) * 1000.0) / 1000.0;
            if (wanted > 14400.0) { ++atEdge; return 14400.0; }
            return wanted;
        };
        const double was = note.cents;
        const double there = shifted (was);
        bool changed = std::abs (there - was) > 1.0e-9;
        for (auto& point : note.breakpoints)
        {
            // (The head of a glide is the note's own pitch.)
            const double delta = point.position <= 0.0 ? 0.0 : shifted (was + point.cents) - there;
            if (std::abs (delta - point.cents) > 1.0e-9) { point.cents = delta; changed = true; }
        }
        if (changed) { note.cents = there; note.pitchName.clear(); }
        return changed;
    }

    /** What Curve B says at a share of the span (0 at its left end, 1 at its right), between `low` and `high`. */
    double alongCurve (const Row& curveB, double share, double low, double high)
    {
        if (curveB.empty()) return low;
        return low + juce::jlimit (0.0, 1.0, curves::valueAt (curveB, juce::jlimit (0.0, 1.0, share))) * (high - low);
    }

    /** A number from 0 up to (not with) 1 out of the row that `state` stands in. */
    double unitOf (juce::uint64& state)
    {
        return (double) (nextOf (state) >> 11) * (1.0 / 9007199254740992.0);
    }

    /** Calls back for every marked note, in the order of the voices, the chords and the notes. */
    template <typename Each>
    void forMarked (Roll& roll, Each&& each)
    {
        for (int v = 0; v < (int) roll.voices.size(); ++v)
        {
            auto& voice = roll.voices[(size_t) v];
            for (auto& chord : voice.chords)
                for (auto& note : chord.notes)
                    if (note.flags & flagMark) each (v, voice, chord, note);
        }
    }

    bool turnCurves (const Roll& roll, Note& note)
    {
        bool changed = false;
        for (int slot = 1; slot <= 30; ++slot)
        {
            const auto frame = curves::frameOf (roll, slot, note.duration);
            if (! frame.isCurve) continue;
            const auto points = curves::pointsOf (note, slot);
            if (points.empty()) continue;
            const auto turned = retrograde (points, std::min (frame.xLow, points.front().x), std::max (frame.xHigh, points.back().x));
            if (sameRow (points, turned)) continue;
            curves::setPoints (note, slot, turned);
            changed = true;
        }
        return changed;
    }
}

std::pair<Note, Note> splitNote (const Roll& roll, const Note& note, double at)
{
    Note head = note, tail = note;
    const double whole = note.duration;
    at = juce::jlimit (0.0, whole, at);
    head.duration = at;
    tail.duration = whole - at;
    if (whole <= 0.0 || at <= 0.0 || at >= whole) return { head, tail };
    const double share = at / whole;

    // The glide: the head ends on the pitch reached at the cut, the tail begins there.
    if (note.breakpoints.size() >= 2)
    {
        Row glide;
        for (const auto& p : note.breakpoints) glide.push_back ({ p.position, p.cents, p.slope });
        const double reached = curves::valueAt (glide, share);
        head.breakpoints.clear();
        tail.breakpoints.clear();
        Breakpoint first;                       // (the head of a glide: at the note's start, on its own pitch)
        tail.breakpoints.push_back (first);
        double bendAtCut = 0.0;
        bool cutHasBend = false;
        for (const auto& p : note.breakpoints)
        {
            if (p.position < share - 1.0e-9)
            {
                Breakpoint one = p;
                one.position = p.position / share;
                head.breakpoints.push_back (one);
            }
            else if (p.position <= share + 1.0e-9) { bendAtCut = p.slope; cutHasBend = true; }     // a point just at the cut: the head ends with its bend
            else
            {
                if (! cutHasBend) { bendAtCut = p.slope; cutHasBend = true; }     // the line that is cut keeps its bend on both sides
                Breakpoint one = p;
                one.position = (p.position - share) / (1.0 - share);
                one.cents = p.cents - reached;
                tail.breakpoints.push_back (one);
            }
        }
        Breakpoint end;
        end.position = 1.0;
        end.cents = reached;
        end.slope = bendAtCut;
        head.breakpoints.push_back (end);
        if (head.breakpoints.front().position > 0.0) head.breakpoints.insert (head.breakpoints.begin(), first);
        tail.breakpoints.back().position = 1.0;
        tail.cents = juce::jlimit (0.0, 14400.0, note.cents + reached);
        if (std::abs (reached) > 1.0e-9) tail.pitchName.clear();
        auto flat = [] (const std::vector<Breakpoint>& points)
        {
            for (const auto& p : points)
                if (std::abs (p.cents) > 1.0e-9) return false;
            return true;
        };
        if (flat (head.breakpoints)) head.breakpoints.clear();
        if (flat (tail.breakpoints)) tail.breakpoints.clear();
    }

    // The curves of the slots that run along the note: cut at the same share of it.
    for (int slot = 1; slot <= 30; ++slot)
    {
        const auto frame = curves::frameOf (roll, slot, whole);
        if (! frame.isCurve || frame.time == curves::Frame::Time::none) continue;
        const auto points = curves::pointsOf (note, slot);
        if (points.empty() || frame.xHigh <= frame.xLow) continue;
        const auto headFrame = curves::frameOf (roll, slot, head.duration), tailFrame = curves::frameOf (roll, slot, tail.duration);
        auto shareOf = [&frame] (double x) { return (x - frame.xLow) / (frame.xHigh - frame.xLow); };
        const double cutX = frame.xLow + share * (frame.xHigh - frame.xLow);
        const double reached = curves::valueAt (points, cutX);
        Row headRow, tailRow;
        double bendAtCut = 0.0;
        bool cutHasBend = false;
        for (const auto& p : points)
        {
            const double place = shareOf (p.x);
            if (place < share - 1.0e-9)
                headRow.push_back ({ headFrame.xLow + (place / share) * (headFrame.xHigh - headFrame.xLow), p.y, p.slope });
            else if (place <= share + 1.0e-9) { bendAtCut = p.slope; cutHasBend = true; }
            else
            {
                if (! cutHasBend) { bendAtCut = p.slope; cutHasBend = true; }
                tailRow.push_back ({ tailFrame.xLow + ((place - share) / (1.0 - share)) * (tailFrame.xHigh - tailFrame.xLow), p.y, p.slope });
            }
        }
        // (A curve that ends before the cut, or begins after it, is not drawn out to the cut.)
        if (shareOf (points.back().x) >= share - 1.0e-9 && ! headRow.empty()) headRow.push_back ({ headFrame.xHigh, reached, bendAtCut });
        if (shareOf (points.front().x) <= share + 1.0e-9 && ! tailRow.empty()) tailRow.insert (tailRow.begin(), curves::Point { tailFrame.xLow, reached, 0.0 });
        curves::setPoints (head, slot, headRow);
        curves::setPoints (tail, slot, tailRow);
    }
    return { head, tail };
}

double endingSpeedFor (int times, double cell, double length)
{
    // (vE - 1) tF = times * cell * log (vE): the length falls as the speed at the end rises; found by halving, in the logarithm.
    const double logic = (double) juce::jmax (1, times) * cell;
    if (logic <= 0.0 || length <= 0.0) return 1.0;
    auto lengthFor = [logic] (double speed) { return std::abs (speed - 1.0) < 1.0e-12 ? logic : logic * std::log (speed) / (speed - 1.0); };
    double low = std::log (0.001), high = std::log (1000.0);
    if (length >= lengthFor (0.001)) return 0.001;
    if (length <= lengthFor (1000.0)) return 1000.0;
    for (int i = 0; i < 200; ++i)
    {
        const double middle = 0.5 * (low + high);
        if (lengthFor (std::exp (middle)) > length) low = middle; else high = middle;
    }
    return std::exp (0.5 * (low + high));
}

Outcome applyToNotes (Roll& roll, std::set<NoteRef>& notes, const Command& command, const Values& values, const NotesContext& context)
{
    Outcome outcome;
    if (command.acts != Command::onNotes) return outcome;
    const auto v = complete (command, values);
    const juce::String id (command.id);
    auto choice = [&v] (const char* name) { return juce::roundToInt (v.at (name)); };

    for (const auto& ref : notes)
        if (auto* note = edit::noteAt (roll, ref)) note->flags |= flagMark;

    // The notes it may change, and what they span.
    int free = 0;
    double first = 0.0, last = 0.0, lowest = 0.0, highest = 0.0, firstCents = 0.0;
    forMarked (roll, [&] (int, Voice& voice, Chord& chord, Note& note)
    {
        if (! isFree (voice, chord, note)) { ++outcome.locked; return; }
        const double end = chord.onset + note.duration;
        if (free == 0 || chord.onset < first) { first = chord.onset; firstCents = note.cents; }
        last = free == 0 ? end : std::max (last, end);
        lowest = free == 0 ? note.cents : std::min (lowest, note.cents);
        highest = free == 0 ? note.cents : std::max (highest, note.cents);
        ++free;
    });

    if (id == "notes.retrograde" && free > 0)
    {
        double from = first, to = last;
        if (choice ("within") == 1)
        {
            from = 0.0;
            to = roll.length();
            for (const auto& marker : roll.markers) to = std::max (to, marker.position);
        }
        forMarked (roll, [&] (int, Voice& voice, Chord& chord, Note& note)
        {
            if (! isFree (voice, chord, note)) return;
            const bool glide = retrogradeGlide (note);
            const bool curves = turnCurves (roll, note);
            const bool moves = std::abs ((from + to - (chord.onset + note.duration)) - chord.onset) > 1.0e-9;
            if (glide || curves || moves) ++outcome.changed; else ++outcome.same;
        });
        moveMarked (roll, [from, to] (const Chord& chord, const Note& note) { return from + to - (chord.onset + note.duration); });
        if (choice ("markers") == 1)
        {
            for (auto& marker : roll.markers)
                if (marker.position >= from - 1.0e-9 && marker.position <= to + 1.0e-9)
                {
                    const double there = from + to - marker.position;
                    if (std::abs (there - marker.position) > 1.0e-9) ++outcome.markers;
                    marker.position = there;
                }
            std::stable_sort (roll.markers.begin(), roll.markers.end(), [] (const Marker& a, const Marker& b) { return a.position < b.position; });
        }
    }
    else if (id == "notes.invert" && free > 0)
    {
        const int around = choice ("around");
        const double axis = around == 1 ? firstCents : around == 2 ? 0.5 * (lowest + highest) : v.at ("axis");
        int atEdge = 0;
        forMarked (roll, [&] (int, Voice& voice, Chord& chord, Note& note)
        {
            if (! isFree (voice, chord, note)) return;
            const double wanted = 2.0 * axis - note.cents;
            const double there = juce::jlimit (0.0, 14400.0, wanted);
            if (std::abs (there - wanted) > 1.0e-9) ++atEdge;
            bool changed = std::abs (there - note.cents) > 1.0e-9;
            if (changed) { note.cents = there; note.pitchName.clear(); }
            for (auto& point : note.breakpoints)
                if (std::abs (point.cents) > 1.0e-9) { point.cents = -point.cents; changed = true; }
            if (changed) ++outcome.changed; else ++outcome.same;
        });
        if (atEdge > 0) outcome.remarks.add (juce::String (atEdge) + (atEdge == 1 ? " pitch" : " pitches") + " would have left the range and stopped at its edge");
    }
    else if (id == "notes.toGlide" && free > 0)
    {
        const bool toLastStart = choice ("ends") == 1;
        int together = 0;
        for (auto& voice : roll.voices)
        {
            // The marked notes of this voice, one for every onset, in time.
            struct One { Chord* chord; Note* note; };
            std::vector<One> row;
            for (auto& chord : voice.chords)
            {
                bool taken = false;
                for (auto& note : chord.notes)
                {
                    if (! (note.flags & flagMark) || ! isFree (voice, chord, note)) continue;        // (a locked note stays out of it)
                    if (taken || (! row.empty() && chord.onset - row.back().chord->onset < 1.0e-6)) { ++together; continue; }
                    row.push_back ({ &chord, &note });
                    taken = true;
                }
            }
            if (row.size() < 2) { outcome.same += (int) row.size(); continue; }

            auto& head = *row.front().note;
            const double begins = row.front().chord->onset;
            const double length = (toLastStart ? row.back().chord->onset : row.back().chord->onset + row.back().note->duration) - begins;
            std::vector<Breakpoint> glide;
            glide.push_back ({});
            for (size_t k = 1; k < row.size(); ++k)
            {
                Breakpoint point;
                point.position = juce::jlimit (0.0, 1.0, (row[k].chord->onset - begins) / length);
                point.cents = row[k].note->cents - head.cents;
                glide.push_back (point);
                row[k].note->flags |= flagGone;
                ++outcome.removed;
            }
            if (toLastStart) glide.back().position = 1.0;
            else
            {
                Breakpoint tail = glide.back();
                tail.position = 1.0;
                glide.push_back (tail);
            }
            head.duration = std::max (1.0, length);
            head.breakpoints = glide;
            ++outcome.changed;
        }
        inOrder (roll);
        if (together > 0)
            outcome.remarks.add (juce::String (together) + (together == 1 ? " note that begins together with another was" : " notes that begin together with another were") + " left as " + (together == 1 ? "it is" : "they are"));
    }
    else if (id == "notes.vary" && free > 0)
    {
        auto state = (juce::uint64) juce::roundToInt (v.at ("seed"));
        auto draw = [&state] (double amount) { return (2.0 * unitOf (state) - 1.0) * amount; };     // (always drawn, so that one amount does not change what another gives)
        const double onsets = v.at ("onsets"), pitches = v.at ("pitches"), lengths = v.at ("lengths"), velocities = v.at ("velocities");
        std::map<const Chord*, double> goesTo;
        forMarked (roll, [&] (int, Voice& voice, Chord& chord, Note& note)
        {
            // One throw for the start of a chord: its notes stay together.
            if (goesTo.count (&chord) == 0) goesTo[&chord] = std::max (0.0, chord.onset + std::round (draw (onsets)));
            const double byCents = std::round (draw (pitches)), byMs = std::round (draw (lengths));
            const int byVelocity = juce::roundToInt (draw (velocities));
            if (! isFree (voice, chord, note)) return;
            bool any = std::abs (goesTo[&chord] - chord.onset) > 1.0e-9;
            const double cents = juce::jlimit (0.0, 14400.0, note.cents + byCents);
            if (std::abs (cents - note.cents) > 1.0e-9) { note.cents = cents; note.pitchName.clear(); any = true; }
            const double duration = std::max (1.0, note.duration + byMs);
            if (std::abs (duration - note.duration) > 1.0e-9) { note.duration = duration; any = true; }
            const int velocity = juce::jlimit (1, 127, note.velocity + byVelocity);
            if (velocity != note.velocity) { note.velocity = velocity; any = true; }
            if (any) ++outcome.changed; else ++outcome.same;
        });
        moveMarked (roll, [&goesTo] (const Chord& chord, const Note&) { return goesTo.at (&chord); });
    }
    else if (id == "notes.stretch" && free > 0)
    {
        // From the start of the first selected note; lengths and starts alike (cage.timestretch, which stretches a whole roll from 0).
        const double span = last - first;
        const double factor = choice ("how") == 1 ? (span > 0.0 ? v.at ("length") / span : 1.0) : v.at ("percent") / 100.0;
        if (factor <= 0.0) outcome.remarks.add ("a length of 0 ms cannot be made: type a length first");
        else
        {
            const double from = first;
            forMarked (roll, [&] (int, Voice& voice, Chord& chord, Note& note)
            {
                if (! isFree (voice, chord, note)) return;
                const double length = std::max (1.0, note.duration * factor);
                const bool moves = std::abs ((from + (chord.onset - from) * factor) - chord.onset) > 1.0e-9;
                if (moves || std::abs (length - note.duration) > 1.0e-9) ++outcome.changed; else ++outcome.same;
                stretchCurves (roll, note, length);
                note.duration = length;
            });
            moveMarked (roll, [from, factor] (const Chord& chord, const Note&) { return from + (chord.onset - from) * factor; });
        }
    }
    else if (id == "notes.move" && free > 0)
    {
        double by = v.at ("by");
        if (first + by < 0.0)
        {
            by = -first;
            outcome.remarks.add ("the first note stopped at the start of the roll, and the others moved as far");
        }
        const int moved = moveMarked (roll, [by] (const Chord& chord, const Note&) { return chord.onset + by; });
        outcome.changed = moved;
        outcome.same = free - moved;
    }
    else if (id == "notes.transpose" && free > 0)
    {
        const double by = v.at ("by");
        int atEdge = 0;
        forMarked (roll, [&] (int, Voice& voice, Chord& chord, Note& note)
        {
            if (! isFree (voice, chord, note)) return;
            const double wanted = note.cents + by;
            const double there = juce::jlimit (0.0, 14400.0, wanted);
            if (std::abs (there - wanted) > 1.0e-9) ++atEdge;
            if (std::abs (there - note.cents) > 1.0e-9) { note.cents = there; note.pitchName.clear(); ++outcome.changed; }
            else ++outcome.same;
        });
        if (atEdge > 0) outcome.remarks.add (juce::String (atEdge) + (atEdge == 1 ? " pitch" : " pitches") + " would have left the range and stopped at its edge");
    }
    else if (id == "notes.freqShift" && free > 0)
    {
        // cage.freqshift: every frequency moves by the same number of Hz. A4 is the project's standard pitch.
        const double a4 = context.standardPitch > 0.0 ? context.standardPitch : 440.0;
        const double by = v.at ("by");
        int atEdge = 0;
        forMarked (roll, [&] (int, Voice& voice, Chord& chord, Note& note)
        {
            if (! isFree (voice, chord, note)) return;
            if (shiftFrequency (note, by, a4, atEdge)) ++outcome.changed; else ++outcome.same;
        });
        if (atEdge > 0) outcome.remarks.add (juce::String (atEdge) + (atEdge == 1 ? " pitch" : " pitches") + " would have left the range and stopped at its edge");
    }
    else if (id == "notes.rotate" && free > 0)
    {
        // cage.rot: a circular shift in time; a positive amount rotates left (earlier).
        double from = first, to = last;
        if (choice ("within") == 1)
        {
            from = 0.0;
            to = roll.length();
        }
        const double span = to - from, by = v.at ("by");
        if (span > 0.0)
        {
            // Joost, 16 Dec 2026 (and cage.rot, which cuts the roll at the end of the circle): the circle stays where it is;
            // a note that crosses its end is cut there, and the rest comes in at the start as a note of its own.
            int cut = 0;
            const int moved = placeMarked (roll, [&] (const Chord& chord, const Note& note)
            {
                std::vector<std::pair<double, Note>> pieces;
                double at = std::fmod (chord.onset - from - by, span);
                if (at < 0.0) at += span;
                if (span - at < 1.0e-6) at = 0.0;                                      // (as good as a whole turn)
                const double room = span - at;                                         // from where it begins to the end of the circle
                if (note.duration > room + 1.0e-6 && room > 1.0e-6 && chord.onset >= from - 1.0e-6 && chord.onset + note.duration <= to + 1.0e-6)
                {
                    auto parts = splitNote (roll, note, room);
                    pieces.push_back ({ from + at, std::move (parts.first) });
                    pieces.push_back ({ from, std::move (parts.second) });
                    ++cut;
                }
                else if (std::abs (from + at - chord.onset) > 1.0e-9) pieces.push_back ({ from + at, note });
                return pieces;
            });
            outcome.changed = moved;
            outcome.same = free - moved;
            if (cut > 0)
                outcome.remarks.add (juce::String (cut) + (cut == 1 ? " note was" : " notes were") + " cut at the end of the circle, the rest coming in at the start");
        }
        else outcome.same = free;
    }
    else if (id == "notes.slice" && free > 0)
    {
        // bach's slice, and more ways to say where: the pieces are notes of their own, a glide and the curves cut with them.
        const int how = choice ("how");
        const double at = how == 0 ? context.playhead : v.at ("at");
        const int parts = juce::jmax (2, choice ("parts"));
        const double every = std::max (1.0, v.at ("every"));
        const double from = first;
        // Stage 9f.1 (Joost, 17 Dec 2026): in proportions, as 3:5:2:1: every note in pieces whose lengths stand so to each other.
        const auto shares = how == 4 ? proportionsIn (context.texts.count ("proportions") > 0 ? context.texts.at ("proportions") : juce::String()) : std::vector<double>();
        double allShares = 0.0;
        for (const double share : shares) allShares += share;
        int made = 0;
        const int cut = placeMarked (roll, [&] (const Chord& chord, const Note& note)
        {
            // Where this note is cut, in ms after its start; no piece shorter than 1 ms.
            std::vector<double> cuts;
            auto wanted = [&] (double offset) { if (offset >= 1.0 && offset <= note.duration - 1.0 && (cuts.empty() || offset - cuts.back() >= 1.0)) cuts.push_back (offset); };
            if (how <= 1) wanted (at - chord.onset);
            else if (how == 2) for (int k = 1; k < parts; ++k) wanted (note.duration * (double) k / (double) parts);
            else if (how == 4)
            {
                double before = 0.0;
                for (size_t k = 0; k + 1 < shares.size(); ++k) { before += shares[k]; wanted (note.duration * before / allShares); }
            }
            else
            {
                // A grid from the first selected start, so that the cuts of all the notes fall together.
                const double firstLine = std::floor ((chord.onset - from) / every + 1.0e-9) + 1.0;
                for (double line = firstLine; cuts.size() < 2000 && from + line * every < chord.onset + note.duration - 1.0e-9; line += 1.0) wanted (from + line * every - chord.onset);
            }
            std::vector<std::pair<double, Note>> pieces;
            if (cuts.empty()) return pieces;
            Note rest = note;
            double done = 0.0;
            for (const double offset : cuts)
            {
                auto two = splitNote (roll, rest, offset - done);
                pieces.push_back ({ chord.onset + done, std::move (two.first) });
                rest = std::move (two.second);
                done = offset;
            }
            pieces.push_back ({ chord.onset + done, std::move (rest) });
            made += (int) cuts.size();
            return pieces;
        });
        outcome.changed = cut;
        outcome.same = free - cut;
        if (how == 4 && shares.empty()) outcome.remarks.add ("type the proportions first, as 3:5:2:1");
        else if (made > 0) outcome.remarks.add ("cut in " + juce::String (cut + made) + " pieces");
        else if (how <= 1) outcome.remarks.add ((how == 0 ? juce::String ("the playhead") : juce::String ("that time")) + " lies inside none of the selected notes");
    }
    else if (id == "notes.explode" && free > 0)
    {
        // bach's explodechords: every marked note of a chord of several gets a chord of its own, at the same time.
        for (auto& voice : roll.voices)
        {
            std::vector<Chord> chords;
            for (auto& chord : voice.chords)
            {
                int marked = 0;
                for (const auto& note : chord.notes)
                    if ((note.flags & flagMark) && isFree (voice, chord, note)) ++marked;
                if (marked == 0 || chord.notes.size() < 2) { outcome.same += marked; chords.push_back (std::move (chord)); continue; }
                const Chord empty = chord.withoutNotes();
                std::vector<Note> staying, leaving;
                for (auto& note : chord.notes)
                    ((note.flags & flagMark) && isFree (voice, chord, note) ? leaving : staying).push_back (note);
                // The chord itself stays with the notes that were not selected, or else with the lowest of those that were.
                size_t from = 0;
                if (staying.empty()) staying.push_back (leaving[from++]);
                chord.notes = staying;
                chords.push_back (chord);
                for (; from < leaving.size(); ++from)
                {
                    Chord one = empty;
                    one.notes.push_back (leaving[from]);
                    chords.push_back (std::move (one));
                }
                outcome.changed += marked;
            }
            voice.chords = std::move (chords);
        }
        inOrder (roll);
    }
    else if (id == "notes.agogics" && free > 0)
    {
        // cage.agogics: the cell repeated, the speed changing evenly (in the cell's own time) from 1 to the speed at the end;
        // a moment t of the repeated cells comes at log (1 + a t) / a, with a = (vE - 1) / (times * cell).
        const int times = juce::jmax (1, choice ("times"));
        const double cell = last - first;
        double endSpeed = std::max (0.01, v.at ("speed"));
        if (choice ("how") == 1)
        {
            endSpeed = endingSpeedFor (times, cell, v.at ("length"));
            if (endSpeed <= 0.0011 || endSpeed >= 999.0) outcome.remarks.add ("that length is out of reach for these repetitions: the nearest was taken");
        }
        if (cell > 0.0 && ! (times == 1 && std::abs (endSpeed - 1.0) < 1.0e-9))
        {
            const double a = (endSpeed - 1.0) / ((double) times * cell);
            auto warped = [a] (double t) { return std::abs (a) < 1.0e-15 ? t : std::log1p (a * t) / a; };
            const double from = first;
            const int placed = placeMarked (roll, [&] (const Chord& chord, const Note& note)
            {
                std::vector<std::pair<double, Note>> pieces;
                for (int k = 0; k < times; ++k)
                {
                    const double begins = (chord.onset - from) + (double) k * cell;
                    const double length = std::max (1.0, warped (begins + note.duration) - warped (begins));
                    Note one = note;
                    stretchCurves (roll, one, length);
                    one.duration = length;
                    pieces.push_back ({ from + warped (begins), std::move (one) });
                }
                return pieces;
            });
            outcome.changed = placed;
            outcome.same = free - placed;
            if (times > 1) outcome.remarks.add (juce::String (placed * (times - 1)) + (placed * (times - 1) == 1 ? " note" : " notes") + " made by repeating");
            if (choice ("how") == 1) outcome.remarks.add ("the speed at the end is " + plainNumber (std::round (endSpeed * 1000.0) / 1000.0) + " times that at the start");
        }
        else outcome.same = free;
    }
    else if (command.needs == Command::curveB && free > 0)
    {
        // Along Curve B, which lies over the span of the selected notes (cage's functions with "normalize": time from 0 to 1).
        const double span = last - first, low = v.at ("low"), high = v.at ("high");
        const auto& curveB = context.curveB;
        auto shareOf = [first, span] (double time) { return span > 0.0 ? (time - first) / span : 0.0; };
        if (curveB.empty()) outcome.remarks.add ("no Curve B is kept yet");
        else if (id == "notes.velocityCurve")
        {
            forMarked (roll, [&] (int, Voice& voice, Chord& chord, Note& note)
            {
                if (! isFree (voice, chord, note)) return;
                const int velocity = juce::jlimit (1, 127, juce::roundToInt ((double) note.velocity * alongCurve (curveB, shareOf (chord.onset), low, high)));
                if (velocity != note.velocity) { note.velocity = velocity; ++outcome.changed; } else ++outcome.same;
            });
        }
        else if (id == "notes.transposeCurve")
        {
            int atEdge = 0;
            forMarked (roll, [&] (int, Voice& voice, Chord& chord, Note& note)
            {
                if (! isFree (voice, chord, note)) return;
                const double wanted = note.cents + std::round (alongCurve (curveB, shareOf (chord.onset), low, high) * 1000.0) / 1000.0;
                const double there = juce::jlimit (0.0, 14400.0, wanted);
                if (std::abs (there - wanted) > 1.0e-9) ++atEdge;
                if (std::abs (there - note.cents) > 1.0e-9) { note.cents = there; note.pitchName.clear(); ++outcome.changed; }
                else ++outcome.same;
            });
            if (atEdge > 0) outcome.remarks.add (juce::String (atEdge) + (atEdge == 1 ? " pitch" : " pitches") + " would have left the range and stopped at its edge");
        }
        else if (id == "notes.freqShiftCurve")
        {
            const double a4 = context.standardPitch > 0.0 ? context.standardPitch : 440.0;
            int atEdge = 0;
            forMarked (roll, [&] (int, Voice& voice, Chord& chord, Note& note)
            {
                if (! isFree (voice, chord, note)) return;
                if (shiftFrequency (note, alongCurve (curveB, shareOf (chord.onset), low, high), a4, atEdge)) ++outcome.changed; else ++outcome.same;
            });
            if (atEdge > 0) outcome.remarks.add (juce::String (atEdge) + (atEdge == 1 ? " pitch" : " pitches") + " would have left the range and stopped at its edge");
        }
        else if (id == "notes.speedCurve" && span > 0.0)
        {
            // cage.timewarp with order 1: the curve is the speed; a moment comes at the sum of 1 / speed up to it.
            // Summed in steps of a quarter of a ms at most (cage: 100 steps a second), with the trapezoid rule.
            const int steps = juce::jlimit (2000, 2000000, (int) std::ceil (span * 4.0));
            const double step = span / (double) steps;
            std::vector<double> sum ((size_t) steps + 1, 0.0);
            auto slowness = [&] (int k) { return 1.0 / std::max (0.01, alongCurve (curveB, (double) k / (double) steps, low, high)); };
            double before = slowness (0);
            for (int k = 1; k <= steps; ++k)
            {
                const double here = slowness (k);
                sum[(size_t) k] = sum[(size_t) k - 1] + 0.5 * (before + here) * step;
                before = here;
            }
            auto warped = [&] (double time)
            {
                const double place = juce::jlimit (0.0, (double) steps, (time - first) / step);
                const int k = juce::jmin (steps - 1, (int) place);
                return first + sum[(size_t) k] + (place - (double) k) * (sum[(size_t) k + 1] - sum[(size_t) k]);
            };
            forMarked (roll, [&] (int, Voice& voice, Chord& chord, Note& note)
            {
                if (! isFree (voice, chord, note)) return;
                const double begins = std::round (warped (chord.onset) * 1000.0) / 1000.0;
                const double length = std::max (1.0, std::round ((warped (chord.onset + note.duration) - warped (chord.onset)) * 1000.0) / 1000.0);
                if (std::abs (begins - chord.onset) > 1.0e-9 || std::abs (length - note.duration) > 1.0e-9) ++outcome.changed; else ++outcome.same;
                stretchCurves (roll, note, length);
                note.duration = length;
            });
            // (The lengths are set; now the starts. The chords still have their old onsets here.)
            moveMarked (roll, [&] (const Chord& chord, const Note&) { return std::round (warped (chord.onset) * 1000.0) / 1000.0; });
        }
        else outcome.same = free;
    }
    else if (id == "sound.random" && free > 0)
    {
        const auto typed = namesIn (context.texts.count ("sounds") > 0 ? context.texts.at ("sounds") : juce::String());
        const bool mayRepeat = choice ("repeats") == 0;
        auto state = (juce::uint64) juce::roundToInt (v.at ("seed"));
        for (int vi = 0; vi < (int) roll.voices.size(); ++vi)
        {
            auto& voice = roll.voices[(size_t) vi];
            std::vector<NoteRef> row;
            for (int c = 0; c < (int) voice.chords.size(); ++c)
                for (int n = 0; n < (int) voice.chords[(size_t) c].notes.size(); ++n)
                {
                    const auto& note = voice.chords[(size_t) c].notes[(size_t) n];
                    if ((note.flags & flagMark) && isFree (voice, voice.chords[(size_t) c], note)) row.push_back ({ vi, c, n });
                }
            if (row.empty()) continue;
            const auto kind = context.soundKindOf ? context.soundKindOf (vi) : juce::String ("text");
            const auto pool = ! typed.isEmpty() ? typed : context.soundsOf ? context.soundsOf (vi) : juce::StringArray();
            if (pool.isEmpty() || ! slots::isTyped (kind)) { outcome.without += (int) row.size(); continue; }
            if (typed.isEmpty())
                outcome.remarks.add ("drawn from the " + juce::String (pool.size()) + (pool.size() == 1 ? " sound" : " sounds") + " of \""
                                     + (voice.name.trim().isNotEmpty() ? voice.name.trim() : "voice " + juce::String (vi + 1)) + "\"");
            int before = -1;
            for (const auto& ref : row)
            {
                int pick = (int) (nextOf (state) % (juce::uint64) pool.size());
                if (! mayRepeat && pool.size() > 1 && before >= 0 && pool[pick] == pool[before])
                {
                    // Another one: a step of 1 to size-1 further, by chance, until the name differs.
                    const int step = 1 + (int) (nextOf (state) % (juce::uint64) (pool.size() - 1));
                    for (int tries = 0; tries < pool.size() && pool[pick] == pool[before]; ++tries) pick = (pick + step) % pool.size();
                }
                before = pick;
                bool changed = false;
                slots::setContent (roll, { ref }, 1, kind, pool[pick], changed);
                if (changed) ++outcome.changed; else ++outcome.same;
            }
        }
    }

    // Where the notes are now.
    notes.clear();
    for (int vi = 0; vi < (int) roll.voices.size(); ++vi)
    {
        auto& chords = roll.voices[(size_t) vi].chords;
        for (int c = 0; c < (int) chords.size(); ++c)
            for (int n = 0; n < (int) chords[(size_t) c].notes.size(); ++n)
            {
                auto& note = chords[(size_t) c].notes[(size_t) n];
                if (note.flags & flagMark) notes.insert ({ vi, c, n });
                note.flags &= ~(flagMark | flagGone);
            }
    }
    return outcome;
}

// --- The memory ---------------------------------------------------------------------------

juce::File Memory::defaultFile()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
#if JUCE_MAC
               .getChildFile ("Application Support")
#endif
               .getChildFile ("Maket").getChildFile ("edition.json");
}

Memory::Memory (const juce::File& fileToUse) : file (fileToUse) {}

juce::Result Memory::load()
{
    kept.clear();
    keptTexts.clear();
    last = {};
    slot = 0;
    asNewSnippet = false;
    panelShown = false;
    curveB.clear();
    curveBFrom = {};
    if (! file.existsAsFile()) return juce::Result::ok();

    juce::var parsed;
    const auto read = juce::JSON::parse (file.loadFileAsString(), parsed);
    if (read.failed() || ! parsed.isObject()) return juce::Result::fail (file.getFileName() + " could not be read; the Edition commands start from their standard settings.");

    last = parsed.getProperty ("last", "").toString();
    if (find (last) == nullptr) last = {};
    slot = juce::jlimit (0, 30, (int) parsed.getProperty ("slot", 0));
    asNewSnippet = (bool) parsed.getProperty ("asNewSnippet", false);
    panelShown = (bool) parsed.getProperty ("panelShown", false);
    if (const auto* points = parsed.getProperty ("curveB", juce::var()).getArray())
    {
        for (const auto& one : *points)
            if (const auto* numbers = one.getArray())
                if (numbers->size() >= 2)
                    curveB.push_back ({ juce::jlimit (0.0, 1.0, (double) (*numbers)[0]), juce::jlimit (0.0, 1.0, (double) (*numbers)[1]),
                                        numbers->size() > 2 ? juce::jlimit (-1.0, 1.0, (double) (*numbers)[2]) : 0.0 });
        std::stable_sort (curveB.begin(), curveB.end(), [] (const curves::Point& a, const curves::Point& b) { return a.x < b.x; });
        curveBFrom = parsed.getProperty ("curveBFrom", "").toString();
    }
    if (const auto* all = parsed.getProperty ("settings", juce::var()).getDynamicObject())
        for (const auto& entry : all->getProperties())
            if (const auto* command = find (entry.name.toString()))
                if (const auto* one = entry.value.getDynamicObject())
                {
                    Values v;
                    for (const auto& value : one->getProperties())
                    {
                        if (value.value.isDouble() || value.value.isInt() || value.value.isInt64()) v[value.name.toString()] = (double) value.value;
                        else if (value.value.isString()) keptTexts[command->id][value.name.toString()] = value.value.toString();
                    }
                    kept[command->id] = complete (*command, v);
                }
    return juce::Result::ok();
}

juce::Result Memory::save() const
{
    auto* root = new juce::DynamicObject();
    juce::var whole (root);
    root->setProperty ("last", last);
    root->setProperty ("slot", slot);
    root->setProperty ("asNewSnippet", asNewSnippet);
    root->setProperty ("panelShown", panelShown);
    if (! curveB.empty())
    {
        juce::Array<juce::var> points;
        for (const auto& p : curveB)
        {
            juce::Array<juce::var> one;
            one.add (p.x);
            one.add (p.y);
            one.add (p.slope);
            points.add (juce::var (one));
        }
        root->setProperty ("curveB", juce::var (points));
        root->setProperty ("curveBFrom", curveBFrom);
    }
    auto* all = new juce::DynamicObject();
    for (const auto& entry : kept)
    {
        auto* one = new juce::DynamicObject();
        const auto* command = find (entry.first);
        for (const auto& value : entry.second)
        {
            bool isText = false;
            if (command != nullptr)
                for (const auto& setting : command->settings) isText = isText || (value.first == setting.id && Setting::isWords (setting.kind));
            if (! isText) one->setProperty (value.first, value.second);
        }
        if (const auto texts = keptTexts.find (entry.first); texts != keptTexts.end())
            for (const auto& text : texts->second) one->setProperty (text.first, text.second);
        all->setProperty (entry.first, juce::var (one));
    }
    root->setProperty ("settings", juce::var (all));

    if (! file.getParentDirectory().createDirectory().wasOk()) return juce::Result::fail ("The folder of " + file.getFileName() + " could not be made.");
    if (! file.replaceWithText (juce::JSON::toString (whole) + "\n")) return juce::Result::fail (file.getFileName() + " could not be written.");
    return juce::Result::ok();
}

Values Memory::valuesOf (const Command& c) const
{
    const auto found = kept.find (c.id);
    return found != kept.end() ? complete (c, found->second) : standardValues (c);
}

void Memory::setValues (const Command& c, const Values& v)
{
    kept[c.id] = complete (c, v);
}

juce::int64 Memory::newSeed (const Command& c)
{
    if (! usesChance (c)) return -1;
    auto values = valuesOf (c);
    const auto before = (juce::int64) juce::roundToInt (values.at ("seed"));
    juce::int64 seed = before;
    while (seed == before) seed = juce::Random::getSystemRandom().nextInt (999999) + 1;
    values["seed"] = (double) seed;
    setValues (c, values);
    return seed;
}

Texts Memory::textsOf (const Command& c) const
{
    Texts texts;
    const auto found = keptTexts.find (c.id);
    for (const auto& setting : c.settings)
        if (Setting::isWords (setting.kind))
            texts[setting.id] = found != keptTexts.end() && found->second.count (setting.id) > 0 ? found->second.at (setting.id) : juce::String();
    return texts;
}

juce::String Memory::extraOf (const Command& c, const juce::String& key) const
{
    const auto found = keptTexts.find (c.id);
    return found != keptTexts.end() && found->second.count (key) > 0 ? found->second.at (key) : juce::String();
}

void Memory::setText (const Command& c, const juce::String& settingId, const juce::String& text)
{
    if (kept.count (c.id) == 0) kept[c.id] = standardValues (c);       // (so that the command has its entry in the file)
    keptTexts[c.id][settingId] = text.trim();
}

Memory& memory()
{
    static Memory one (Memory::defaultFile());
    static bool read = false;
    if (! read) { read = true; one.load(); }
    return one;
}

// --- Stage 9f.1: presets --------------------------------------------------------------------

juce::File Presets::defaultFile()
{
    return Memory::defaultFile().getSiblingFile ("presets.json");
}

Presets::Presets (const juce::File& fileToUse) : file (fileToUse) {}

namespace
{
    bool sameName (const juce::String& a, const juce::String& b)     { return a.trim().equalsIgnoreCase (b.trim()); }

    void inOrderOfNames (std::vector<Preset>& list)
    {
        std::stable_sort (list.begin(), list.end(), [] (const Preset& a, const Preset& b) { return a.name.compareNatural (b.name) < 0; });
    }

    /** A preset as the command can use it: every setting it has, each one a value the setting can have. */
    Preset tidied (const Command& c, Preset p)
    {
        p.name = p.name.trim();
        p.values = complete (c, p.values);
        Texts texts;
        for (const auto& setting : c.settings)
            if (Setting::isWords (setting.kind))
                texts[setting.id] = p.texts.count (setting.id) > 0 ? p.texts.at (setting.id).trim() : juce::String();
        // (Stage 9f.2: a preset of "Run a Script" keeps the script's own settings too, under "@name".)
        for (const auto& text : p.texts)
            if (text.first.startsWithChar ('@') && juce::String (c.id) == scriptCommand) texts[text.first] = text.second.trim();
        p.texts = texts;
        p.slot = c.acts == Command::onNotes ? 0 : juce::jlimit (0, 30, p.slot);
        return p;
    }
}

juce::Result Presets::readFrom (const juce::File& from, std::map<juce::String, std::vector<Preset>>& into) const
{
    juce::var parsed;
    const auto read = juce::JSON::parse (from.loadFileAsString(), parsed);
    const auto* all = parsed.getProperty ("presets", juce::var()).getDynamicObject();
    if (read.failed() || all == nullptr) return juce::Result::fail (from.getFileName() + " could not be read as a file of Maket's presets.");
    for (const auto& entry : all->getProperties())
    {
        const auto* command = edition::find (entry.name.toString());
        const auto* list = entry.value.getArray();
        if (command == nullptr || list == nullptr) continue;       // (a command this Maket does not know is passed over)
        for (const auto& one : *list)
        {
            Preset p;
            p.name = one.getProperty ("name", "").toString().trim();
            if (p.name.isEmpty()) continue;
            p.slot = (int) one.getProperty ("slot", 0);
            if (const auto* settings = one.getProperty ("settings", juce::var()).getDynamicObject())
                for (const auto& value : settings->getProperties())
                {
                    if (value.value.isDouble() || value.value.isInt() || value.value.isInt64()) p.values[value.name.toString()] = (double) value.value;
                    else if (value.value.isString()) p.texts[value.name.toString()] = value.value.toString();
                }
            p = tidied (*command, std::move (p));
            auto& there = into[command->id];
            there.erase (std::remove_if (there.begin(), there.end(), [&p] (const Preset& other) { return sameName (other.name, p.name); }), there.end());
            there.push_back (std::move (p));
        }
        inOrderOfNames (into[command->id]);
    }
    return juce::Result::ok();
}

juce::Result Presets::load()
{
    kept.clear();
    if (! file.existsAsFile()) return juce::Result::ok();
    std::map<juce::String, std::vector<Preset>> read;
    const auto result = readFrom (file, read);
    if (result.failed()) return result;
    kept = std::move (read);
    return juce::Result::ok();
}

juce::Result Presets::writeTo (const juce::File& to) const
{
    auto* root = new juce::DynamicObject();
    juce::var whole (root);
    root->setProperty ("what", "Presets of Maket's Edition commands");
    auto* all = new juce::DynamicObject();
    for (const auto& entry : kept)
    {
        if (entry.second.empty()) continue;
        const auto* command = edition::find (entry.first);
        juce::Array<juce::var> list;
        for (const auto& preset : entry.second)
        {
            auto* one = new juce::DynamicObject();
            one->setProperty ("name", preset.name);
            if (preset.slot > 0) one->setProperty ("slot", preset.slot);
            auto* settings = new juce::DynamicObject();
            for (const auto& value : preset.values)
            {
                bool isText = false;
                if (command != nullptr)
                    for (const auto& setting : command->settings) isText = isText || (value.first == setting.id && Setting::isWords (setting.kind));
                if (! isText) settings->setProperty (value.first, value.second);
            }
            for (const auto& text : preset.texts) settings->setProperty (text.first, text.second);
            one->setProperty ("settings", juce::var (settings));
            list.add (juce::var (one));
        }
        all->setProperty (entry.first, juce::var (list));
    }
    root->setProperty ("presets", juce::var (all));
    if (! to.getParentDirectory().createDirectory().wasOk()) return juce::Result::fail ("The folder of " + to.getFileName() + " could not be made.");
    if (! to.replaceWithText (juce::JSON::toString (whole) + "\n")) return juce::Result::fail (to.getFileName() + " could not be written.");
    return juce::Result::ok();
}

std::vector<Preset> Presets::of (const Command& c) const
{
    const auto found = kept.find (c.id);
    return found != kept.end() ? found->second : std::vector<Preset>();
}

const Preset* Presets::find (const Command& c, const juce::String& name) const
{
    const auto found = kept.find (c.id);
    if (found == kept.end()) return nullptr;
    for (const auto& preset : found->second)
        if (sameName (preset.name, name)) return &preset;
    return nullptr;
}

juce::Result Presets::keep (const Command& c, Preset preset)
{
    preset = tidied (c, std::move (preset));
    if (preset.name.isEmpty()) return juce::Result::fail ("A preset needs a name.");
    auto& list = kept[c.id];
    list.erase (std::remove_if (list.begin(), list.end(), [&preset] (const Preset& other) { return sameName (other.name, preset.name); }), list.end());
    list.push_back (std::move (preset));
    inOrderOfNames (list);
    return juce::Result::ok();
}

juce::Result Presets::rename (const Command& c, const juce::String& from, const juce::String& to)
{
    const auto name = to.trim();
    if (name.isEmpty()) return juce::Result::fail ("A preset needs a name.");
    const auto found = kept.find (c.id);
    Preset* mine = nullptr;
    if (found != kept.end())
        for (auto& preset : found->second)
            if (sameName (preset.name, from)) mine = &preset;
    if (mine == nullptr) return juce::Result::fail ("There is no preset \"" + from.trim() + "\" of " + juce::String (c.label) + ".");
    for (const auto& other : found->second)
        if (&other != mine && sameName (other.name, name)) return juce::Result::fail ("Another preset of " + juce::String (c.label) + " is called \"" + other.name + "\" already.");
    mine->name = name;
    inOrderOfNames (found->second);
    return juce::Result::ok();
}

bool Presets::remove (const Command& c, const juce::String& name)
{
    const auto found = kept.find (c.id);
    if (found == kept.end()) return false;
    const auto before = found->second.size();
    found->second.erase (std::remove_if (found->second.begin(), found->second.end(), [&name] (const Preset& p) { return sameName (p.name, name); }), found->second.end());
    return found->second.size() != before;
}

int Presets::count() const
{
    int n = 0;
    for (const auto& entry : kept) n += (int) entry.second.size();
    return n;
}

juce::String Presets::matching (const Command& c, const Values& values, const Texts& texts, int slot) const
{
    const auto found = kept.find (c.id);
    if (found == kept.end()) return {};
    Preset now;
    now.name = "now";
    now.values = values;
    now.texts = texts;
    now.slot = slot;
    now = tidied (c, std::move (now));
    for (const auto& preset : found->second)
    {
        bool same = preset.texts == now.texts && (preset.slot == 0 || preset.slot == now.slot);
        for (const auto& value : now.values)
            same = same && preset.values.count (value.first) > 0 && std::abs (preset.values.at (value.first) - value.second) < 1.0e-9;
        if (same) return preset.name;
    }
    return {};
}

juce::Result Presets::importFrom (const juce::File& from, int& added, int& replaced)
{
    added = replaced = 0;
    std::map<juce::String, std::vector<Preset>> read;
    const auto result = readFrom (from, read);
    if (result.failed()) return result;
    for (auto& entry : read)
        if (const auto* command = edition::find (entry.first))
            for (auto& preset : entry.second)
            {
                if (find (*command, preset.name) != nullptr) ++replaced; else ++added;
                keep (*command, std::move (preset));
            }
    return juce::Result::ok();
}

Presets& presets()
{
    static Presets one (Presets::defaultFile());
    static bool read = false;
    if (! read) { read = true; one.load(); }
    return one;
}

void takeOver (Memory& memory, const Command& c, const Preset& preset)
{
    memory.setValues (c, preset.values);
    // (A script's own settings are kept per script: "@name" of the preset is "@script@name" in the memory.)
    const auto script = preset.texts.count ("script") > 0 ? preset.texts.at ("script") : juce::String();
    for (const auto& text : preset.texts)
        memory.setText (c, text.first.startsWithChar ('@') ? "@" + script + text.first : text.first, text.second);
    if (preset.slot > 0 && c.acts != Command::onNotes) memory.slot = preset.slot;
}

} // namespace maket::edition
