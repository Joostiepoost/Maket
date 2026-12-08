// DynamicsApplyTests.cpp — stage 4e.7: dynamics to velocities, and dynamics
// to the level curve.

#include <JuceHeader.h>

#include "TestReport.h"
#include "../Source/Model/DynamicsApply.h"
#include "../Source/Model/SlotPlan.h"
#include "../Source/Model/Project.h"
#include "../Source/Model/Bindings.h"

using namespace testreport;
using maket::Roll;
namespace dyn = maket::dynamics;
namespace slots = maket::slots;
namespace curves = maket::curves;

namespace
{
    bool near (double a, double b, double within = 0.01)    { return std::abs (a - b) <= within; }

    /** The project's table; one voice with `count` chords of one note, a second apart, 800 ms long. */
    Roll phrase (int count)
    {
        Roll roll;
        maket::HeaderEntry table;
        table.name = "slotinfo";
        roll.header.push_back (table);
        roll.slotInfo = slots::Plan().slotInfo();
        maket::Voice voice;
        voice.name = "Voice 1";
        voice.clef = "G";
        voice.engine = slots::engineId (maket::playing::VoiceEngine::conTimbre);
        for (int c = 0; c < count; ++c)
        {
            maket::Chord chord;
            chord.onset = 1000.0 * c;
            maket::Note note;
            note.cents = 6000.0;
            note.duration = 800.0;
            note.velocity = 100;
            chord.notes.push_back (note);
            voice.chords.push_back (std::move (chord));
        }
        roll.voices.push_back (std::move (voice));
        return roll;
    }

    bool say (Roll& roll, int chord, const juce::String& text)
    {
        bool changed = false;
        return dyn::setText (roll, 0, chord, dyn::Kind::dynamics, text, changed).wasOk();
    }

    int velocityOf (const Roll& roll, int chord)    { return roll.voices[0].chords[(size_t) chord].notes[0].velocity; }

    std::vector<curves::Point> levelOf (const Roll& roll, int chord)    { return curves::pointsOf (roll.voices[0].chords[(size_t) chord].notes[0], 2); }

    /** The points as "x:y" with the height as a velocity, for comparing. */
    juce::String shape (const std::vector<curves::Point>& points)
    {
        juce::StringArray parts;
        for (const auto& p : points)
            parts.add (juce::String (juce::roundToInt (p.x)) + ":" + juce::String (juce::roundToInt (p.y * 127.0)) + (std::abs (p.slope) > 0.01 ? "~" : ""));
        return parts.joinIntoString (" ");
    }
}

void testDynamicsApply (const juce::File& work)
{
    line ("## 28. Dynamics to velocities and to the level curve (stage 4e.7)");
    line();
    line ("| Check | Passed |");
    line ("| --- | --- |");

    // --- The table ---
    {
        dyn::Levels levels;
        static const int wanted[] = { 10, 24, 36, 50, 63, 77, 88, 96, 105, 116 };
        static const char* const marks[] = { "pppp", "ppp", "pp", "p", "mp", "mf", "f", "ff", "fff", "ffff" };
        bool ok = levels.isStandard();
        for (int i = 0; i < 10; ++i) ok = ok && near (levels.levelOf (marks[i]), wanted[i]) && dyn::Levels::standard (marks[i]) == wanted[i];
        ok = ok && near (levels.levelOf ("o"), 0.0) && near (levels.levelOf ("fffff"), 127.0) && near (levels.levelOf ("ppppp"), 4.0) && near (levels.levelOf ("ffffff"), 127.0)
                && levels.levelOf ("sfz") < 0.0 && levels.levelOf ("fp") < 0.0 && levels.levelOf ("cresc.") < 0.0 && levels.valueOf ("sfz") == 96;
        checkRow (ok, "The velocity of each mark is Joost's table of 8 Dec: pppp 10, ppp 24, pp 36, p 50, mp 63, mf 77, f 88, ff 96, fff 105, ffff 116; fffff has the room "
                      "above it (127), ppppp 4, o is nothing, and the accents begin as ff");

        levels.set ("mf", 80);
        levels.set ("p", 500);
        levels.set ("nothing", 12);
        ok = ! levels.isStandard() && levels.valueOf ("mf") == 80 && levels.valueOf ("p") == 127 && levels.valueOf ("nothing") == -1;
        dyn::Levels read;
        read.fromVar (juce::JSON::parse (juce::JSON::toString (levels.toVar())));
        ok = ok && read.valueOf ("mf") == 80 && read.valueOf ("p") == 127 && read.valueOf ("f") == 88;
        levels.set ("mf", 77);
        levels.set ("p", 50);
        ok = ok && levels.isStandard();

        const auto folder = work.getChildFile ("project levels 4e7");
        maket::Project project;
        ok = ok && maket::Project::create (folder, 48000.0, 442.0, project).wasOk() && project.getLevels().isStandard()
                && project.setLevel ("mp", 60).wasOk() && project.setLevel ("mp", 0).failed() && project.setLevel ("loud", 60).failed();
        maket::Project opened;
        juce::StringArray remarks;
        ok = ok && maket::Project::open (folder, opened, remarks).wasOk() && opened.getLevels().valueOf ("mp") == 60 && opened.getLevels().valueOf ("mf") == 77
                && opened.resetLevels().wasOk();
        maket::Project again;
        ok = ok && maket::Project::open (folder, again, remarks).wasOk() && again.getLevels().isStandard();
        checkRow (ok, "Each mark can get another velocity (1 to 127); only what differs from the table is kept, in project.json, and \"Standard values\" takes it out again");
    }

    const dyn::Levels levels;

    // --- Marks hold, hairpins lead ---
    {
        Roll roll = phrase (6);
        bool ok = say (roll, 1, "p") && say (roll, 3, "f");
        const auto applied = dyn::toVelocities (roll, nullptr, levels);
        ok = ok && velocityOf (roll, 0) == 100 && velocityOf (roll, 1) == 50 && velocityOf (roll, 2) == 50 && velocityOf (roll, 3) == 88 && velocityOf (roll, 5) == 88
                && applied.notes == 5 && applied.before == 1 && applied.voices == 1 && applied.locked == 0;
        checkRow (ok, "A mark holds: every chord after it gets its velocity until the next mark; a chord before the first mark of its voice keeps the velocity it had");

        roll = phrase (6);
        ok = say (roll, 0, "p<") && say (roll, 4, "f>") && say (roll, 5, "pp");
        dyn::toVelocities (roll, nullptr, levels);
        // From 50 to 88 over four seconds: 9.5 a second.
        ok = ok && velocityOf (roll, 0) == 50 && velocityOf (roll, 1) == 60 && velocityOf (roll, 2) == 69 && velocityOf (roll, 3) == 79 && velocityOf (roll, 4) == 88 && velocityOf (roll, 5) == 36;
        // The chords need not be evenly spread: the onset decides.
        roll.voices[0].chords[1].onset = 3000.0;
        roll.voices[0].chords[2].onset = 3200.0;
        dyn::toVelocities (roll, nullptr, levels);
        ok = ok && velocityOf (roll, 1) == 79 && velocityOf (roll, 2) == 80;
        checkRow (ok, "Between a mark with a hairpin and the next mark the chords get the velocities in between, by their onsets, on a straight line");

        roll = phrase (5);
        ok = say (roll, 0, "p<<") && say (roll, 4, "f");
        dyn::toVelocities (roll, nullptr, levels);
        const int bentMiddle = velocityOf (roll, 2);
        ok = ok && velocityOf (roll, 0) == 50 && velocityOf (roll, 4) == 88 && bentMiddle > 50 && bentMiddle < 60 && velocityOf (roll, 1) <= bentMiddle && velocityOf (roll, 3) > bentMiddle;
        Roll down = phrase (5);
        ok = ok && say (down, 0, "f>>") && say (down, 4, "p");
        dyn::toVelocities (down, nullptr, levels);
        ok = ok && velocityOf (down, 2) > 78 && velocityOf (down, 2) < 88 && velocityOf (down, 4) == 50;
        // A hairpin that leads nowhere changes nothing; one that begins without a mark begins at the level in force.
        Roll open = phrase (4);
        ok = ok && say (open, 0, "mf<");
        dyn::toVelocities (open, nullptr, levels);
        ok = ok && velocityOf (open, 0) == 77 && velocityOf (open, 3) == 77;
        Roll later = phrase (5);
        ok = ok && say (later, 0, "p") && say (later, 2, "<") && say (later, 4, "f");
        dyn::toVelocities (later, nullptr, levels);
        ok = ok && velocityOf (later, 1) == 50 && velocityOf (later, 2) == 50 && velocityOf (later, 3) == 69 && velocityOf (later, 4) == 88;
        checkRow (ok, "<< and >> are bent, slow first (bach's slope 0.6); a hairpin with no mark after it changes nothing, and one typed without a mark begins at the level in force");
    }

    // --- One note with several marks, niente, accents, words ---
    {
        Roll roll = phrase (4);
        roll.voices[0].chords[0].notes[0].duration = 2000.0;
        bool ok = say (roll, 0, "p<f");
        dyn::toVelocities (roll, nullptr, levels);
        // The long note: its first mark. The chord that begins halfway the note is halfway the hairpin; after the note f holds.
        ok = ok && velocityOf (roll, 0) == 50 && velocityOf (roll, 1) == 69 && velocityOf (roll, 2) == 88 && velocityOf (roll, 3) == 88;

        Roll nothing = phrase (3);
        ok = ok && say (nothing, 0, "o<") && say (nothing, 2, "mf>") ;
        dyn::toVelocities (nothing, nullptr, levels);
        ok = ok && velocityOf (nothing, 0) == 1 && velocityOf (nothing, 1) == 39 && velocityOf (nothing, 2) == 77;
        checkRow (ok, "A note with several marks gets the velocity of its first one (the change inside the note is for the level curve); o is velocity 1");

        Roll accents = phrase (8);
        ok = say (accents, 0, "sfz") && say (accents, 1, "p") && say (accents, 2, "sf") && say (accents, 4, "fp") && say (accents, 6, "sfz>") && say (accents, 7, "pp");
        const auto applied = dyn::toVelocities (accents, nullptr, levels);
        ok = ok && velocityOf (accents, 0) == 96         // an accent with nothing in force before it
                && velocityOf (accents, 1) == 50 && velocityOf (accents, 2) == 96 && velocityOf (accents, 3) == 50     // the accent does not hold
                && velocityOf (accents, 4) == 88 && velocityOf (accents, 5) == 50                                      // fp: f on the chord, p after it
                && velocityOf (accents, 6) == 96 && velocityOf (accents, 7) == 36 && applied.notes == 8;
        dyn::Levels own;
        own.set ("sfz", 120);
        dyn::toVelocities (accents, nullptr, own);
        ok = ok && velocityOf (accents, 2) == 120 && velocityOf (accents, 3) == 50;
        checkRow (ok, "sfz, sf and fz are an accent on their chord only, at ff's velocity (their own place in the table); fp is f on the chord and p after it");

        Roll words = phrase (5);
        ok = say (words, 0, "mp") && say (words, 1, "cresc. _") && say (words, 2, "sub. f") && say (words, 3, "dolce") && say (words, 4, "p_<_");
        dyn::toVelocities (words, nullptr, levels);
        ok = ok && velocityOf (words, 1) == 63 && velocityOf (words, 2) == 88 && velocityOf (words, 3) == 88 && velocityOf (words, 4) == 50;
        checkRow (ok, "Words in letters change nothing by themselves (cresc. with a dashed line is no hairpin); a sign beside a word counts as the sign");
    }

    // --- Which notes ---
    {
        Roll roll = phrase (4);
        maket::Voice second = roll.voices[0];
        second.name = "Voice 2";
        roll.voices.push_back (second);
        bool ok = say (roll, 0, "p<") && say (roll, 3, "f");
        roll.voices[0].chords[2].notes[0].flags |= maket::flagLocked;
        const std::set<maket::NoteRef> only { { 0, 1, 0 }, { 0, 2, 0 }, { 1, 1, 0 } };
        const auto applied = dyn::toVelocities (roll, &only, levels);
        ok = ok && velocityOf (roll, 0) == 100 && velocityOf (roll, 1) == 63 && velocityOf (roll, 2) == 100 && velocityOf (roll, 3) == 100
                && roll.voices[1].chords[1].notes[0].velocity == 100 && applied.notes == 1 && applied.locked == 1 && applied.voices == 1;
        Roll bare = phrase (3);
        const auto none = dyn::toVelocities (bare, nullptr, levels);
        ok = ok && none.voices == 0 && none.notes == 0 && velocityOf (bare, 1) == 100;
        checkRow (ok, "With chords selected only they change, in the middle of a hairpin too; a locked note is left alone; a voice without dynamics is not touched");
    }

    // --- The level curve ---
    {
        Roll roll = phrase (4);
        bool ok = say (roll, 1, "p<") && say (roll, 3, "f");
        curves::setPoints (roll.voices[0].chords[1].notes[0], 2, { { 0.0, 1.0, 0.0 }, { 300.0, 0.2, 0.0 }, { 800.0, 0.9, 0.0 } });
        curves::setPoints (roll.voices[0].chords[0].notes[0], 2, { { 0.0, 0.3, 0.0 }, { 800.0, 0.6, 0.0 } });
        dyn::Applied applied;
        ok = ok && dyn::toLevelCurves (roll, nullptr, levels, applied).wasOk() && applied.notes == 3 && applied.before == 1;
        // The note before the first mark keeps its curve; the others follow the hairpin in time: 19 a second.
        ok = ok && shape (levelOf (roll, 0)) == "0:38 800:76" && shape (levelOf (roll, 1)) == "0:50 800:65" && shape (levelOf (roll, 2)) == "0:69 800:84"
                && shape (levelOf (roll, 3)) == "0:88 800:88" && velocityOf (roll, 1) == 100;
        checkRow (ok, "Dynamics to the level curve: every note from the first mark on gets a curve in slot 2 that follows the marks and hairpins in time; a held level is a "
                      "level line; the curve the note had there is replaced, and its velocity stays");

        Roll longNote = phrase (2);
        longNote.voices[0].chords[0].notes[0].duration = 2000.0;
        longNote.voices[0].chords[1].onset = 2500.0;
        ok = say (longNote, 0, "sfz> p<<ff") && dyn::toLevelCurves (longNote, nullptr, levels, applied).wasOk();
        // 96 at the start, down to p in the middle, then one bent piece up to ff at the end.
        ok = ok && shape (levelOf (longNote, 0)) == "0:96 1000:50 2000:96~" && near (levelOf (longNote, 0)[2].slope, 0.6) && shape (levelOf (longNote, 1)) == "0:96 800:96";
        Roll step = phrase (1);
        step.voices[0].chords[0].notes[0].duration = 2000.0;
        ok = ok && say (step, 0, "p = 0.5 f = 0.75 o") && dyn::toLevelCurves (step, nullptr, levels, applied).wasOk()
                && shape (levelOf (step, 0)) == "0:50 1000:50 1000:88 1500:88 1500:0 2000:0";
        checkRow (ok, "Inside a long note the curve follows what is typed on it: a hairpin as a line, << and >> as one bent piece, a new mark without a hairpin (p = f) as a step; o is 0");

        Roll partial = phrase (3);
        ok = say (partial, 0, "p<<") && say (partial, 2, "f") && dyn::toLevelCurves (partial, nullptr, levels, applied).wasOk();
        const auto first = levelOf (partial, 0);
        // The hairpin lasts two seconds, the note has its first 800 ms: steps every 250 ms, no bend of its own.
        ok = ok && first.size() == 5 && near (first[1].x, 250.0) && near (first[3].x, 750.0) && near (first[4].x, 800.0) && first[1].y < first[2].y && first[2].y < first[4].y
                && near (first[4].y * 127.0, 50.0 + 38.0 * std::pow (0.4, 4.0), 0.05) && std::abs (first[4].slope) < 0.01;
        checkRow (ok, "A bent hairpin that runs over several notes is followed in each of them in small straight steps along the bend");

        Roll accents = phrase (3);
        accents.voices[0].chords[1].notes[0].duration = 200.0;
        ok = say (accents, 0, "mp<") && say (accents, 1, "fp") && say (accents, 2, "sfz") && dyn::toLevelCurves (accents, nullptr, levels, applied).wasOk();
        // fp: f at the start, p after 150 ms (in a short note: after half of it). sfz: ff, then back to the level in force.
        ok = ok && shape (levelOf (accents, 0)) == "0:63 800:83" && shape (levelOf (accents, 1)) == "0:88 100:50 200:50" && shape (levelOf (accents, 2)) == "0:96 150:50 800:50";
        Roll alone = phrase (2);
        ok = ok && say (alone, 0, "sfz") && dyn::toLevelCurves (alone, nullptr, levels, applied).wasOk() && shape (levelOf (alone, 0)) == "0:96 800:96" && levelOf (alone, 1).empty()
                && applied.notes == 1 && applied.before == 1;
        checkRow (ok, "An accent and the loud beginning of an fp stand at their moment and fall to the level in force in 150 ms (half the rest of a shorter note)");

        Roll own = phrase (2);
        own.slotInfo.clear();
        const auto refused = dyn::toLevelCurves (own, nullptr, levels, applied);
        maket::Bindings bindings (work.getChildFile ("keys of 4e7.json"));
        ok = refused.failed() && applied.notes == 0 && bindings.get ("dynamics.toVelocities").toText().isEmpty() && bindings.get ("dynamics.toLevelCurve").toText().isEmpty()
                && bindings.allClashes().isEmpty();
        checkRow (ok, "A roll whose slot 2 is no curve along the note says so and stays as it is; the two commands stand under Keys and mouse without a key of their own");
    }

    line();
}
