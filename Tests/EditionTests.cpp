// EditionTests.cpp — stage 9a: the frame of the Edition commands, and the first commands on a curve in a slot.
//
// What each command does to a row of points is checked on one curve with uneven spacing, distinct values and bent
// lines, so that no two commands can be mistaken for each other. Whether a command gives what its module in ScAst
// gives can only be seen beside ScAst: the test leaves that curve as a bach.roll text file for ScAst, with Maket's
// own results beside it, in Temp/written by Maket/Edition test of 9a by Maket.

#include "TestReport.h"
#include "../Source/Formats/BachRoll.h"
#include "../Source/Formats/LlllText.h"
#include "../Source/Model/Bindings.h"
#include "../Source/Model/CurveEdit.h"
#include "../Source/Model/Edition.h"
#include "../Source/Model/Project.h"
#include "../Source/Model/RollEdit.h"
#include "../Source/Model/RollExport.h"

#include <algorithm>
#include <cmath>
#include <set>

using namespace testreport;
using maket::Roll;
using maket::curves::Point;
using maket::playing::VoiceEngine;
namespace edition = maket::edition;

namespace
{
    using Row = std::vector<Point>;

    /** The curve of the test: five points in a note of one second. As ScAst counts slot 2, its values are
        0, 127, 32, 96 and 64. */
    Row testCurve()
    {
        return { { 0.0, 0.0, 0.0 }, { 100.0, 1.0, 0.5 }, { 300.0, 32.0 / 127.0, 0.0 }, { 700.0, 96.0 / 127.0, -0.4 }, { 1000.0, 64.0 / 127.0, 0.2 } };
    }

    bool near (double a, double b, double within = 1.0e-9)      { return std::abs (a - b) <= within; }

    /** The commands that came with stage 9e (the sections of the stages before count without them). */
    bool ofStage9e (const juce::String& id)
    {
        return juce::StringArray { "curve.smooth", "curve.wave", "curve.chance", "curve.formula", "pair.spread", "notes.slice", "notes.explode" }.contains (id);
    }

    /** What came with stage 9f.1: the command that runs a script (it has its own section). */
    bool ofStage9f (const juce::String& id)     { return id == edition::scriptCommand; }

    bool same (const Row& a, const Row& b, double within = 1.0e-9)
    {
        if (a.size() != b.size()) return false;
        for (size_t i = 0; i < a.size(); ++i)
            if (! near (a[i].x, b[i].x, within) || ! near (a[i].y, b[i].y, within) || ! near (a[i].slope, b[i].slope, within)) return false;
        return true;
    }

    std::vector<double> xs (const Row& r)       { std::vector<double> v; for (const auto& p : r) v.push_back (p.x); return v; }
    std::vector<double> ys (const Row& r)       { std::vector<double> v; for (const auto& p : r) v.push_back (p.y); return v; }
    std::vector<double> slopes (const Row& r)   { std::vector<double> v; for (const auto& p : r) v.push_back (p.slope); return v; }

    bool sameNumbers (const std::vector<double>& a, const std::vector<double>& b)
    {
        if (a.size() != b.size()) return false;
        for (size_t i = 0; i < a.size(); ++i) if (! near (a[i], b[i])) return false;
        return true;
    }

    std::vector<double> turned (std::vector<double> v)      { std::reverse (v.begin(), v.end()); return v; }

    maket::Note& noteOf (Roll& roll, const maket::NoteRef& ref)
    {
        return roll.voices[(size_t) ref.voice].chords[(size_t) ref.chord].notes[(size_t) ref.note];
    }

    const edition::Command& command (const char* id)        { return *edition::find (id); }

    /** A row of points as a line of text, in ScAst's numbers for slot 2: milliseconds, 0 to 127, the bend. */
    juce::String asScAst (const Row& r)
    {
        juce::StringArray parts;
        for (const auto& p : r)
            parts.add ("(" + juce::String (juce::roundToInt (p.x)) + " ms, " + juce::String (p.y * 127.0, 2) + ", " + juce::String (p.slope, 2) + ")");
        return parts.joinIntoString ("  ");
    }
}

void testEdition (const juce::File& work, const juce::File& temp)
{
    line ("## 43. Edition: the frame, and the commands on a curve in a slot (stage 9a)");
    line();
    line ("Step 9 brings the commands that change a whole curve or many notes in one go. This stage has the frame (a table of commands, their settings, "
          "what is kept between uses, a command applied to the selected notes) and the first seven commands on a curve. "
          "The curve they are tried on has five points in a note of one second, at 0, 100, 300, 700 and 1000 ms, with the values 0, 127, 32, 96 and 64 "
          "as ScAst counts slot 2, and three bent lines.");
    line();
    line ("| Check | Result |");
    line ("|---|---|");

    const Row curve = testCurve();
    maket::curves::Frame frame;         // as the project's table has slot 2: milliseconds along the note, 0 to 1
    frame.isCurve = true;
    frame.xLow = 0.0;
    frame.xHigh = 1000.0;

    // --- The table, and the keys ---
    {
        std::set<juce::String> ids;
        bool whole = true;
        for (const auto& c : edition::commands())
        {
            whole = whole && juce::String (c.id).isNotEmpty() && juce::String (c.label).isNotEmpty() && juce::String (c.group).isNotEmpty()
                    && juce::String (c.help).isNotEmpty() && ids.insert (c.id).second && edition::find (c.id) == &c;
            const auto* key = maket::Bindings::find ("edition." + juce::String (c.id));
            whole = whole && key != nullptr && juce::String (key->defaultValue).isEmpty() && juce::String (key->group) == "Edition"
                    && key->kind == maket::BindingKind::key && key->place == maket::BindingPlace::roll;
            for (const auto& s : c.settings)
                whole = whole && edition::standardValues (c).count (s.id) == 1;
        }
        maket::Bindings keys (work.getChildFile ("keys of the edition test.json"));
        const bool own = keys.get ("edition.panel").toText() == "cmd+E" && keys.get ("edition.again").toText() == "cmd+R" && keys.allClashes().isEmpty();
        // A command gets a key as any other; a key that is taken is refused.
        const bool given = keys.set ("edition.curve.reverseValues", maket::KeyChord::fromText ("alt+cmd+R")).wasOk()
                           && keys.get ("edition.curve.reverseValues").toText() == "alt+cmd+R"
                           && keys.set ("edition.curve.invert", maket::KeyChord::fromText ("cmd+R")).failed();
        checkRow (whole && edition::commands().size() == 40 && own && given && edition::find ("curve.nothing") == nullptr,
                  "The commands stand in one table (forty since stage 9f.1), each with a name, a heading, a word of help and its settings. Each has an entry under Keys and mouse "
                  "(heading \"Edition\"), without a key at first; the Edition panel has " + maket::KeyChord::fromText ("cmd+E").toDisplay() + " and \"again\" "
                  + maket::KeyChord::fromText ("cmd+R").toDisplay() + ", and no two keys of Maket clash. A command takes a key that is free and is refused one that is taken");
    }

    // --- The two reversals of ScAst, and the curve backwards ---
    {
        const auto values = edition::reverseValues (curve);
        const bool a = sameNumbers (xs (values), xs (curve)) && sameNumbers (ys (values), turned (ys (curve))) && sameNumbers (slopes (values), slopes (curve))
                       && same (edition::reverseValues (values), curve);
        const auto spacing = edition::reverseSpacing (curve);
        const bool b = sameNumbers (xs (spacing), { 0.0, 300.0, 700.0, 900.0, 1000.0 }) && sameNumbers (ys (spacing), ys (curve)) && sameNumbers (slopes (spacing), slopes (curve))
                       && same (edition::reverseSpacing (spacing), curve);
        checkRow (a && b, "\"Reverse the Values\" (REV_Y, as Joost's own script \"y-axis retrograde\"): the values come in the order 64, 96, 32, 127, 0 while every point keeps its time "
                          "and the bend of its line. \"Reverse the Spacing\" (REV_X): the points come at 0, 300, 700, 900 and 1000 ms, the distances 100, 200, 400, 300 turned round, "
                          "with the values in their order. Each of them twice gives the curve as it was");

        const auto back = edition::retrograde (curve, 0.0, 1000.0);
        bool mirror = back.size() == curve.size() && sameNumbers (xs (back), { 0.0, 300.0, 700.0, 900.0, 1000.0 }) && sameNumbers (ys (back), turned (ys (curve)));
        // At every moment the curve backwards has the height the curve had at the mirrored moment: also inside the bent lines.
        double worst = 0.0;
        for (double t = 0.0; t <= 1000.0; t += 12.5)
            worst = std::max (worst, std::abs (maket::curves::valueAt (back, 1000.0 - t) - maket::curves::valueAt (curve, t)));
        mirror = mirror && worst < 1.0e-9 && sameNumbers (slopes (back), { 0.0, -0.2, 0.4, 0.0, -0.5 }) && same (edition::retrograde (back, 0.0, 1000.0), curve);
        // A curve that does not fill its note is mirrored within the note, so it ends where it began to count from the end.
        const Row part { { 200.0, 0.2, 0.0 }, { 500.0, 0.8, 0.3 } };
        const auto partBack = edition::applyTo (command ("curve.retrograde"), {}, part, frame);
        mirror = mirror && same (partBack, { { 500.0, 0.8, 0.0 }, { 800.0, 0.2, -0.3 } });
        checkRow (mirror, "\"Play the Curve Backwards\": at every moment the result has the height the curve had at the mirrored moment, inside the bent lines too "
                          "(tried every 12.5 ms; each bend moves to the neighbouring point and changes its sign). Twice gives the curve as it was. "
                          "A curve from 200 to 500 ms in a note of one second comes at 500 to 800 ms");
    }

    // --- Upside down ---
    {
        const auto whole = edition::applyTo (command ("curve.invert"), { { "within", 0.0 } }, curve, frame);
        double worst = 0.0;
        for (double t = 0.0; t <= 1000.0; t += 12.5)
            worst = std::max (worst, std::abs (maket::curves::valueAt (whole, t) - (1.0 - maket::curves::valueAt (curve, t))));
        const Row narrow { { 0.0, 0.25, 0.0 }, { 400.0, 0.5, 0.3 }, { 1000.0, 0.75, 0.0 } };
        const auto own = edition::applyTo (command ("curve.invert"), { { "within", 1.0 } }, narrow, frame);
        const auto inRange = edition::applyTo (command ("curve.invert"), { { "within", 0.0 } }, narrow, frame);
        checkRow (worst < 1.0e-9 && sameNumbers (xs (whole), xs (curve)) && sameNumbers (slopes (whole), slopes (curve))
                  && sameNumbers (ys (own), { 0.75, 0.5, 0.25 }) && sameNumbers (ys (inRange), { 0.75, 0.5, 0.25 })
                  && sameNumbers (ys (edition::applyTo (command ("curve.invert"), { { "within", 1.0 } }, { { 0.0, 0.0, 0.0 }, { 500.0, 0.5, 0.0 } }, frame)), { 0.5, 0.0 })
                  && sameNumbers (ys (edition::applyTo (command ("curve.invert"), { { "within", 0.0 } }, { { 0.0, 0.0, 0.0 }, { 500.0, 0.5, 0.0 } }, frame)), { 1.0, 0.5 }),
                  "\"Turn Upside Down\" (INVERT_Y) within the slot's whole range: at every moment the result is as far under the top as the curve was above the bottom "
                  "(0 becomes 127, 32 becomes 95), times and bends as they were. Within the curve's own lowest and highest: a curve from 0 to 64 becomes one from 64 to 0, "
                  "where within the whole range it becomes one from 127 to 64");
    }

    // --- The rotations ---
    {
        const auto one = edition::rotateValues (curve, 1), minus = edition::rotateValues (curve, -1);
        const bool values = sameNumbers (ys (one), { 1.0, 32.0 / 127.0, 96.0 / 127.0, 64.0 / 127.0, 0.0 }) && sameNumbers (ys (minus), { 64.0 / 127.0, 0.0, 1.0, 32.0 / 127.0, 96.0 / 127.0 })
                            && sameNumbers (xs (one), xs (curve)) && sameNumbers (slopes (one), slopes (curve))
                            && same (edition::rotateValues (one, -1), curve) && same (edition::rotateValues (curve, 5), curve) && same (edition::rotateValues (curve, 7), edition::rotateValues (curve, 2))
                            && same (edition::rotateValues (curve, -13), edition::rotateValues (curve, 2));
        const auto space = edition::rotateSpacing (curve, 1);
        const bool spacing = sameNumbers (xs (space), { 0.0, 200.0, 600.0, 900.0, 1000.0 }) && sameNumbers (ys (space), ys (curve))
                             && sameNumbers (xs (edition::rotateSpacing (curve, -1)), { 0.0, 300.0, 400.0, 600.0, 1000.0 })
                             && same (edition::rotateSpacing (space, -1), curve) && same (edition::rotateSpacing (curve, 4), curve)
                             && same (edition::rotateSpacing ({ { 0.0, 0.1, 0.0 }, { 400.0, 0.9, 0.0 } }, 3), { { 0.0, 0.1, 0.0 }, { 400.0, 0.9, 0.0 } });
        checkRow (values && spacing, "\"Rotate the Values\" (ROT_Y) by 1 step: every value moves to the point before it and the first goes to the end (127, 32, 96, 64, 0); by -1 the other way "
                                     "(64, 0, 127, 32, 96); 5 steps of 5 values give the curve as it was, 7 steps are 2. \"Rotate the Spacing\" (ROT_X) by 1 step: the distances "
                                     "100, 200, 400, 300 become 200, 400, 300, 100, so the points come at 0, 200, 600, 900 and 1000 ms with the values in their order; "
                                     "the first and the last point never move");
    }

    // --- Scaling, also in a roll that keeps its curves from 0 to 127 ---
    {
        const auto scaled = edition::applyTo (command ("curve.scale"), { { "low", 0.25 }, { "high", 0.75 } }, curve, frame);
        const auto turnedRound = edition::applyTo (command ("curve.scale"), { { "low", 1.0 }, { "high", 0.5 } }, curve, frame);
        maket::curves::Frame midi = frame;
        midi.yLow = 0.0;
        midi.yHigh = 127.0;
        Row in127 = curve;
        for (auto& p : in127) p.y *= 127.0;
        const auto scaled127 = edition::applyTo (command ("curve.scale"), { { "low", 0.25 }, { "high", 0.75 } }, in127, midi);
        const Row flat { { 0.0, 0.4, 0.0 }, { 1000.0, 0.4, 0.0 } };
        bool wasFlat = false;
        const auto stays = edition::applyTo (command ("curve.scale"), {}, flat, frame);
        edition::scale (flat, 0.4, 0.4, 0.0, 1.0, wasFlat);
        checkRow (sameNumbers (ys (scaled), { 0.25, 0.75, 0.25 + 0.5 * 32.0 / 127.0, 0.25 + 0.5 * 96.0 / 127.0, 0.25 + 0.5 * 64.0 / 127.0 })
                  && sameNumbers (xs (scaled), xs (curve)) && sameNumbers (slopes (scaled), slopes (curve))
                  && sameNumbers (ys (turnedRound), { 1.0, 0.5, 1.0 - 0.5 * 32.0 / 127.0, 1.0 - 0.5 * 96.0 / 127.0, 1.0 - 0.5 * 64.0 / 127.0 })
                  && sameNumbers (ys (scaled127), { 31.75, 95.25, 47.75, 79.75, 63.75 })
                  && wasFlat && same (stays, flat)
                  && edition::inWords (command ("curve.scale"), { { "low", 0.25 }, { "high", 0.75 } }) == juce::String::fromUTF8 ("to 25 % \xe2\x80\xa6 75 %")
                  && edition::inWords (command ("curve.rotateValues"), { { "steps", -2.0 } }) == "-2 steps" && edition::inWords (command ("curve.reverseValues"), {}).isEmpty(),
                  "\"Scale the Values\" (SCALE_Y): the curve's lowest value goes to \"Lowest\" and its highest to \"Highest\", the others in proportion; with a quarter and three quarters "
                  "of the range, 0, 127, 32, 96, 64 become 31.75, 95.25, 47.75, 79.75, 63.75. \"Lowest\" above \"Highest\" turns the curve upside down as it scales. "
                  "The same in a roll that keeps its curves from 0 to 127. A flat curve cannot be stretched and stays as it is. The settings are told in a few words for the menu");
    }

    // --- A command on the notes of a roll ---
    const auto folder = work.getChildFile ("Edition project");
    folder.deleteRecursively();
    maket::Project project;
    juce::String id;
    Roll roll;
    juce::StringArray remarks;
    bool made = maket::Project::create (folder, 48000.0, 442.0, project).wasOk()
                && project.newRoll ("curves", { { "test", "G" }, { "other", "G" } }, VoiceEngine::synth, id).wasOk()
                && project.loadRoll (id, roll, remarks).wasOk();
    std::vector<maket::NoteRef> refs;
    if (made)
    {
        // Five notes: the test curve; a curve of two points; no curve in slot 2 (one in slot 3); a locked note with a curve; a flat curve.
        for (int i = 0; i < 5; ++i)
            refs.push_back (maket::edit::insertChord (roll, 0, i * 1500.0, 6000.0 + i * 200.0, 1000.0, 90));
        maket::curves::setPoints (noteOf (roll, refs[0]), 2, curve);
        maket::curves::setPoints (noteOf (roll, refs[0]), 3, { { 0.0, 0.5, 0.0 }, { 1000.0, 0.7, 0.0 } });
        maket::curves::setPoints (noteOf (roll, refs[1]), 2, { { 0.0, 0.2, 0.0 }, { 1000.0, 0.9, 0.0 } });
        maket::curves::setPoints (noteOf (roll, refs[2]), 3, { { 0.0, 0.5, 0.0 }, { 1000.0, 0.6, 0.0 } });
        maket::curves::setPoints (noteOf (roll, refs[3]), 2, { { 0.0, 0.1, 0.0 }, { 1000.0, 0.3, 0.0 } });
        noteOf (roll, refs[3]).flags |= maket::flagLocked;
        maket::curves::setPoints (noteOf (roll, refs[4]), 2, { { 0.0, 0.4, 0.0 }, { 1000.0, 0.4, 0.0 } });
        // A note of the other voice with the test curve: it is never among the selected ones.
        refs.push_back (maket::edit::insertChord (roll, 1, 0.0, 7200.0, 1000.0, 90));
        maket::curves::setPoints (noteOf (roll, refs[5]), 2, curve);
    }
    {
        bool ok = made;
        Roll changed = roll;
        const std::set<maket::NoteRef> chosen (refs.begin(), refs.begin() + (made ? 5 : 0));
        const auto outcome = made ? edition::apply (changed, chosen, 2, command ("curve.reverseValues"), {}) : edition::Outcome();
        ok = ok && outcome.changed == 2 && outcome.same == 1 && outcome.without == 1 && outcome.locked == 1 && outcome.asked() == 5
             && outcome.inWords (2) == "2 notes changed; 1 note came out as it was; 1 note holds no curve in slot 2; 1 note is locked";
        if (ok)
        {
            ok = same (maket::curves::pointsOf (noteOf (changed, refs[0]), 2), edition::reverseValues (curve))
                 && sameNumbers (ys (maket::curves::pointsOf (noteOf (changed, refs[1]), 2)), { 0.9, 0.2 })
                 && same (maket::curves::pointsOf (noteOf (changed, refs[0]), 3), maket::curves::pointsOf (noteOf (roll, refs[0]), 3))      // another slot of a changed note
                 && same (maket::curves::pointsOf (noteOf (changed, refs[2]), 3), maket::curves::pointsOf (noteOf (roll, refs[2]), 3))
                 && same (maket::curves::pointsOf (noteOf (changed, refs[3]), 2), maket::curves::pointsOf (noteOf (roll, refs[3]), 2))      // the locked one
                 && same (maket::curves::pointsOf (noteOf (changed, refs[5]), 2), curve)                                                     // not selected
                 && edition::holding (roll, chosen, 2) == 4 && edition::holding (roll, chosen, 3) == 2 && edition::holding (roll, chosen, 1) == 0;
            // A slot that is no curve (slot 1, the sound's name) is passed over whole.
            Roll untouched = roll;
            const auto none = edition::apply (untouched, chosen, 1, command ("curve.reverseValues"), {});
            ok = ok && none.changed == 0 && none.without == 5 && maket::writeBachRollText (untouched) == maket::writeBachRollText (roll);
            // In a roll written for ScAst (slot 2 from 0 to 127) the same command gives the same curve, in its numbers.
            Roll forScAst = maket::transfer::forExport (roll, maket::transfer::ExportPlan::of ("scast", roll));
            const auto there = edition::apply (forScAst, chosen, 2, command ("curve.invert"), { { "within", 0.0 } });
            const auto inverted = maket::curves::pointsOf (noteOf (forScAst, refs[0]), 2);
            ok = ok && there.changed == 3 && sameNumbers (ys (inverted), { 127.0, 0.0, 95.0, 31.0, 63.0 });
        }
        checkRow (ok, "Applied to five selected notes of a roll, in slot 2: the two that hold a curve there are changed, a flat one comes out as it was, the one without a curve "
                      "in that slot and the locked one are left alone, and the outcome says so in words. The same notes' curves in slot 3 and the notes that are not selected "
                      "stay as they were. A slot that is no curve changes nothing. In a roll written for ScAst, with slot 2 from 0 to 127, \"Turn Upside Down\" gives 127, 0, 95, 31, 63");
    }

    // --- What is kept between uses ---
    {
        const auto file = work.getChildFile ("edition of the test.json");
        file.deleteFile();
        edition::Memory memory (file);
        bool ok = memory.load().wasOk() && memory.last.isEmpty() && ! memory.panelShown && ! memory.asNewSnippet
                  && near (memory.valuesOf (command ("curve.rotateValues")).at ("steps"), 1.0);
        memory.setValues (command ("curve.rotateValues"), { { "steps", -3.4 } });                       // a whole number is made of it
        memory.setValues (command ("curve.scale"), { { "low", -0.5 }, { "high", 0.6 } });               // and a height stays inside the range
        memory.setValues (command ("curve.invert"), { { "within", 7.0 }, { "something", 2.0 } });       // a choice is one of those there are
        memory.last = "curve.scale";
        memory.slot = 3;
        memory.asNewSnippet = true;
        memory.panelShown = true;
        ok = ok && memory.save().wasOk();
        edition::Memory again (file);
        ok = ok && again.load().wasOk() && again.last == "curve.scale" && again.slot == 3 && again.asNewSnippet && again.panelShown
             && near (again.valuesOf (command ("curve.rotateValues")).at ("steps"), -3.0)
             && near (again.valuesOf (command ("curve.scale")).at ("low"), 0.0) && near (again.valuesOf (command ("curve.scale")).at ("high"), 0.6)
             && near (again.valuesOf (command ("curve.invert")).at ("within"), 1.0) && again.valuesOf (command ("curve.invert")).size() == 1;
        // A file that is no JSON, and one that names a command Maket does not have: everything at its standard, and said.
        file.replaceWithText ("not a file of Maket");
        edition::Memory broken (file);
        ok = ok && broken.load().failed() && broken.last.isEmpty() && near (broken.valuesOf (command ("curve.scale")).at ("high"), 1.0);
        file.replaceWithText ("{ \"last\": \"curve.gone\", \"slot\": 99, \"settings\": { \"curve.gone\": { \"steps\": 4 }, \"curve.rotateSpacing\": { \"steps\": 2 } } }");
        edition::Memory older (file);
        ok = ok && older.load().wasOk() && older.last.isEmpty() && older.slot == 30 && near (older.valuesOf (command ("curve.rotateSpacing")).at ("steps"), 2.0);
        file.deleteFile();
        checkRow (ok, "What is kept between uses (`edition.json` beside the settings): the settings each command was last used with, the command used last, the slot, "
                      "\"as a new snippet\" and whether the panel shows. Written and read back the same; a number that a setting cannot have is made one it can "
                      "(-3.4 steps are -3, a height under the range is its bottom). A file that cannot be read, or one that names a command Maket does not have, "
                      "leaves the standard settings");
    }

    // --- The result as a new snippet ---
    {
        bool ok = made && project.saveRoll (id, roll).wasOk();
        Roll result = roll;
        const std::set<maket::NoteRef> chosen { refs.empty() ? maket::NoteRef() : refs[0] };
        ok = ok && edition::apply (result, chosen, 2, command ("curve.retrograde"), {}).changed == 1;
        juce::String newId;
        const auto instrumentsBefore = ok ? project.getInstruments().size() : 0;
        ok = ok && project.addRoll ("curves (play the curve backwards)", result, newId).wasOk() && newId != id && project.getSnippets().size() == 2;
        maket::Project again;
        Roll first, second;
        juce::StringArray said;
        ok = ok && maket::Project::open (folder, again, said).wasOk() && again.getSnippets().size() == 2
             && again.loadRoll (id, first, said).wasOk() && again.loadRoll (newId, second, said).wasOk();
        if (ok)
            ok = same (maket::curves::pointsOf (noteOf (first, refs[0]), 2), curve, 1.0e-6)
                 && same (maket::curves::pointsOf (noteOf (second, refs[0]), 2), edition::retrograde (curve, 0.0, 1000.0), 1.0e-6)
                 && same (maket::curves::pointsOf (noteOf (second, refs[5]), 2), curve, 1.0e-6)
                 && second.numNotes() == first.numNotes() && again.find (newId)->name == "curves (play the curve backwards)"
                 && again.getInstruments().size() == instrumentsBefore && again.find (newId)->voices == 2
                 && again.addRoll ("  ", result, newId).failed();
        checkRow (ok, "\"As a new snippet\": the result joins the project's library as a snippet of its own, with all the notes, voices and slots of the first; "
                      "the snippet the command was used on is as it was. Opened again, both are there, the new one with the curve backwards; "
                      "the project's instruments are the same, since the copy's voices play on them too. A snippet without a name is refused");
    }

    // --- For the test beside ScAst ---
    {
        const auto written = temp.getChildFile ("written by Maket");
        const auto out = written.getChildFile ("Edition test of 9a by Maket");
        out.deleteRecursively();
        bool ok = out.createDirectory().wasOk();

        // The curve alone in one note, for ScAst: slot 2 from 0 to 127.
        maket::Project small;
        juce::String smallId;
        Roll one;
        juce::StringArray said;
        const auto smallFolder = work.getChildFile ("Edition test, one note");
        smallFolder.deleteRecursively();
        ok = ok && maket::Project::create (smallFolder, 48000.0, 442.0, small).wasOk()
             && small.newRoll ("Edition test curve", { { "test", "G" } }, VoiceEngine::conTimbre, smallId).wasOk()
             && small.loadRoll (smallId, one, said).wasOk();
        maket::NoteRef ref;
        if (ok)
        {
            ref = maket::edit::insertChord (one, 0, 0.0, 6000.0, 1000.0, 90);
            maket::curves::setPoints (noteOf (one, ref), 2, curve);
        }
        const auto forScAst = maket::transfer::forExport (one, maket::transfer::ExportPlan::of ("scast", one));
        const auto file = out.getChildFile ("Edition test curve (for ScAst).txt");
        ok = ok && maket::writeBachRollFile (file, forScAst).wasOk();
        Roll back;
        ok = ok && maket::readBachRollFile (file, back, said).wasOk() && back.numNotes() == 1;
        if (ok)
        {
            const auto points = maket::curves::pointsOf (noteOf (back, ref), 2);
            ok = points.size() == 5 && sameNumbers (ys (points), { 0.0, 127.0, 32.0, 96.0, 64.0 }) && sameNumbers (xs (points), xs (curve)) && sameNumbers (slopes (points), slopes (curve));
        }

        // What Maket makes of it, command by command, in ScAst's numbers.
        juce::String text;
        text << "The Edition commands of stage 9a on the test curve, as Maket does them.\n"
             << "Each point: (time in the note, value from 0 to 127 as ScAst counts slot 2, bend of the line that leads to it).\n"
             << "Settings: Rotate by 1 step; Scale to 32 ... 96; Turn Upside Down within the whole range.\n\n"
             << "The curve:\n    " << asScAst (curve) << "\n\n";
        const std::map<juce::String, edition::Values> settings { { "curve.scale", { { "low", 32.0 / 127.0 }, { "high", 96.0 / 127.0 } } } };
        for (const auto& c : edition::commands())
        {
            if (! juce::String (c.id).startsWith ("curve.") || c.acts != edition::Command::onCurve) continue;         // (the commands on one curve alone)
            const auto found = settings.find (c.id);
            const auto result = edition::applyTo (c, found != settings.end() ? found->second : edition::Values(), curve, frame);
            text << c.label << ":\n    " << asScAst (result) << "\n\n";
        }
        const auto results = out.getChildFile ("Maket's results on the test curve.txt");
        ok = ok && results.replaceWithText (text) && results.loadFileAsString().contains ("Reverse the Values") && results.loadFileAsString().contains ("(0 ms, 64.00, 0.00)");

        // And a project to try the commands in: the curve in several notes, a note without one, a locked one.
        const auto tryFolder = out.getChildFile ("Edition project of 9a by Maket");
        maket::Project tryIn;
        juce::String tryId;
        Roll tryRoll;
        ok = ok && made && maket::Project::create (tryFolder, 48000.0, 442.0, tryIn).wasOk()
             && tryIn.newRoll ("Edition test of 9a", { { "test", "G" }, { "other", "G" } }, VoiceEngine::synth, tryId).wasOk()
             && tryIn.loadRoll (tryId, tryRoll, said).wasOk();
        if (ok)
        {
            // The notes of the roll above, carried over voice by voice.
            for (size_t v = 0; v < roll.voices.size() && v < tryRoll.voices.size(); ++v)
                tryRoll.voices[v].chords = roll.voices[v].chords;
            ok = tryIn.saveRoll (tryId, tryRoll).wasOk();
            maket::Project reopened;
            Roll tryBack;
            ok = ok && maket::Project::open (tryFolder, reopened, said).wasOk() && reopened.loadRoll (tryId, tryBack, said).wasOk() && tryBack.numNotes() == 6
                 && same (maket::curves::pointsOf (noteOf (tryBack, refs[0]), 2), curve, 1.0e-6);
        }
        checkRow (ok, "Left for the test beside ScAst, in `Temp/written by Maket/Edition test of 9a by Maket`: the test curve alone in one note as bach.roll text with slot 2 "
                      "from 0 to 127 (`Edition test curve (for ScAst).txt`; read back: 0, 127, 32, 96, 64 at 0, 100, 300, 700, 1000 ms with its bends), "
                      "what Maket makes of it with each command, in the same numbers (`Maket's results on the test curve.txt`), and a project to try the commands in "
                      "(`Edition project of 9a by Maket`: the curve in two voices, a curve of two points, a note with a curve in slot 3 only, a locked note, a flat curve)");
        smallFolder.deleteRecursively();
    }

    folder.deleteRecursively();
    line();
    line ("**Beside the patch.** The modules of EDITION were read from the ScAst patch on 15 Dec 2026 (`Max/ScAst patches`); section 44 has a check on what they do. "
          "In short: `REV_Y` is \"Reverse the Values\" and `INVERT_Y` is \"Turn Upside Down\" within the whole range, exactly; `SCALE_Y` is \"Scale the Values\" "
          "from the slot's whole range; `INVERT_X` mirrors the times, as \"Play the Curve Backwards\" does; `REV_X` and `ROT_X` turn and rotate the list of times "
          "and pair it anew with the values, which gives the values turned or rotated with their bends. The commands on the spacing are Maket's own.");
    line();
}

// --- Stage 9b ------------------------------------------------------------------------------

void testEditionMore (const juce::File& work)
{
    line ("## 44. Edition: shuffle, repeat, thin, two curves, and from slot to slot (stage 9b)");
    line();
    line ("Ten more commands, on the test curve of section 43 (0, 127, 32, 96, 64 at 0, 100, 300, 700 and 1000 ms), and a check on what the modules of the ScAst patch do.");
    line();
    line ("| Check | Result |");
    line ("|---|---|");

    const Row curve = testCurve();
    maket::curves::Frame frame;
    frame.isCurve = true;
    frame.xLow = 0.0;
    frame.xHigh = 1000.0;
    auto in127 = [] (const Row& r) { std::vector<double> v; for (const auto& p : r) v.push_back (p.y * 127.0); return v; };
    auto sorted = [] (std::vector<double> v) { std::sort (v.begin(), v.end()); return v; };
    auto distances = [] (const Row& r) { std::vector<double> v; for (size_t i = 1; i < r.size(); ++i) v.push_back (r[i].x - r[i - 1].x); return v; };

    // --- What the modules of the patch do, beside Maket's commands ---
    {
        // The patch splits a curve into its times, values and bends, changes one of the three lists, and puts the points
        // together again by their place in the lists. bach then has them in the order of their times.
        auto together = [] (const std::vector<double>& x, const std::vector<double>& y, const std::vector<double>& bend)
        {
            Row r;
            for (size_t i = 0; i < x.size(); ++i) r.push_back ({ x[i], y[i], bend[i] });
            std::stable_sort (r.begin(), r.end(), [] (const Point& a, const Point& b) { return a.x < b.x; });
            return r;
        };
        auto rotated = [] (std::vector<double> v, int shift) { std::rotate (v.begin(), v.begin() + shift, v.end()); return v; };     // bach.rot: to the left
        const auto x = xs (curve), y = ys (curve), bend = slopes (curve);

        const auto revY = together (x, turned (y), bend);
        const auto revX = together (turned (x), y, bend);
        const auto rotY = together (x, rotated (y, 1), bend);
        const auto rotX = together (rotated (x, 1), y, bend);
        auto mirroredTimes = x;
        for (auto& t : mirroredTimes) t = 1000.0 - t;
        const auto invX = together (mirroredTimes, y, bend);
        auto upsideDown = y;
        for (auto& value : upsideDown) value = 1.0 - value;
        const auto invY = together (x, upsideDown, bend);
        auto squeezed = y;
        for (auto& value : squeezed) value = 0.25 + value * 0.5;        // bach.scale 0. 1. 0.25 0.75
        const auto scaleY = together (x, squeezed, bend);

        const auto back = edition::retrograde (curve, 0.0, 1000.0);
        const bool ok = same (revY, edition::reverseValues (curve))
                        && sameNumbers (ys (revX), ys (edition::reverseValues (curve))) && sameNumbers (xs (revX), x) && sameNumbers (slopes (revX), turned (bend))
                        && same (rotY, edition::rotateValues (curve, 1))
                        && sameNumbers (ys (rotX), ys (edition::rotateValues (curve, -1))) && sameNumbers (xs (rotX), x)
                        && sameNumbers (xs (invX), xs (back)) && sameNumbers (ys (invX), ys (back)) && ! sameNumbers (slopes (invX), slopes (back))
                        && same (invY, edition::applyTo (command ("curve.invert"), { { "within", 0.0 } }, curve, frame))
                        && same (scaleY, edition::applyTo (command ("curve.scale"), { { "from", 1.0 }, { "low", 0.25 }, { "high", 0.75 } }, curve, frame));
        checkRow (ok, "The modules as the patch wires them, worked out here on the test curve. `REV_Y` gives exactly \"Reverse the Values\", `ROT_Y` \"Rotate the Values\" "
                      "(bach.rot turns to the left, as a positive number of steps does), `INVERT_Y` \"Turn Upside Down\" within the whole range, and `SCALE_Y` "
                      "\"Scale the Values\" from the slot's whole range. `REV_X` and `ROT_X` give the values of \"Reverse the Values\" and of \"Rotate the Values\" by -1, "
                      "at the same times, with the bends travelling along. `INVERT_X` gives the times and values of \"Play the Curve Backwards\"; "
                      "the bends differ, since Maket hands each line's bend to the point it now leads to");
    }

    // --- Scale from the whole range ---
    {
        const Row narrow { { 0.0, 0.25, 0.0 }, { 400.0, 0.5, 0.3 }, { 1000.0, 0.75, 0.0 } };
        const auto own = edition::applyTo (command ("curve.scale"), { { "from", 0.0 }, { "low", 0.0 }, { "high", 0.5 } }, narrow, frame);
        const auto whole = edition::applyTo (command ("curve.scale"), { { "from", 1.0 }, { "low", 0.0 }, { "high", 0.5 } }, narrow, frame);
        checkRow (sameNumbers (ys (own), { 0.0, 0.25, 0.5 }) && sameNumbers (ys (whole), { 0.125, 0.25, 0.375 })
                  && edition::inWords (command ("curve.scale"), { { "from", 1.0 }, { "low", 0.25 }, { "high", 0.75 } }) == juce::String::fromUTF8 ("to 25 % \xe2\x80\xa6 75 %, from the slot's whole range")
                  && near (edition::standardValues (command ("curve.scale")).at ("from"), 0.0),
                  "\"Scale the Values\" has a choice: from the curve's own lowest and highest (the standard way, as in 9a), or from the slot's whole range (the patch's way). "
                  "A curve from a quarter to three quarters of the range, scaled to the lower half: 0, a quarter, a half the first way; an eighth, a quarter, three eighths the second");
    }

    // --- Chance ---
    {
        bool ok = edition::shuffled (5, 1) == std::vector<int> ({ 2, 1, 4, 3, 0 }) && edition::shuffled (5, 2) == std::vector<int> ({ 1, 3, 4, 2, 0 })
                  && edition::shuffled (4, 1) == std::vector<int> ({ 2, 0, 3, 1 }) && edition::shuffled (5, 1) == edition::shuffled (5, 1)
                  && edition::shuffled (1, 9) == std::vector<int> ({ 0 }) && edition::shuffled (0, 9).empty();
        const auto values = edition::applyTo (command ("curve.shuffleValues"), { { "seed", 1.0 } }, curve, frame);
        edition::Extra second;
        second.order = 1;
        const auto other = edition::applyTo (command ("curve.shuffleValues"), { { "seed", 1.0 } }, curve, frame, second);
        const auto spacing = edition::applyTo (command ("curve.shuffleSpacing"), { { "seed", 1.0 } }, curve, frame);
        ok = ok && sameNumbers (in127 (values), { 32.0, 127.0, 64.0, 96.0, 0.0 }) && sameNumbers (xs (values), xs (curve)) && sameNumbers (slopes (values), slopes (curve))
             && sameNumbers (in127 (other), { 64.0, 32.0, 96.0, 127.0, 0.0 })
             && sameNumbers (xs (spacing), { 0.0, 400.0, 500.0, 800.0, 1000.0 }) && sameNumbers (ys (spacing), ys (curve))
             && sameNumbers (sorted (distances (spacing)), sorted (distances (curve)))
             && same (edition::applyTo (command ("curve.shuffleValues"), { { "seed", 1.0 } }, curve, frame), values)
             && edition::inWords (command ("curve.shuffleValues"), { { "seed", 7.0 } }) == "seed 7";
        checkRow (ok, "Chance comes from a seed, and the same seed gives the same result on every machine (the order of five things for seed 1 is 2, 1, 4, 3, 0 here, "
                      "on the Mac and with both compilers). \"Shuffle the Values\" with seed 1: 32, 127, 64, 96, 0 at the same times, bends in place; the second note of a selection "
                      "gets another order with the same seed (64, 32, 96, 127, 0). \"Shuffle the Spacing\" with seed 1: points at 0, 400, 500, 800 and 1000 ms, "
                      "the same four distances in another order, the values in their order");
    }

    // --- Repeat ---
    {
        const auto twice = edition::applyTo (command ("curve.repeat"), { { "times", 2.0 } }, curve, frame);
        const Row arch { { 0.0, 0.2, 0.0 }, { 500.0, 0.8, 0.4 }, { 1000.0, 0.2, -0.4 } };
        const auto arches = edition::applyTo (command ("curve.repeat"), { { "times", 2.0 } }, arch, frame);
        const auto rising = edition::applyTo (command ("curve.repeatRising"), { { "times", 2.0 } }, curve, frame);
        const auto three = edition::applyTo (command ("curve.repeatRising"), { { "times", 3.0 } }, arch, frame);
        const Row part { { 200.0, 0.2, 0.0 }, { 600.0, 0.8, 0.3 } };
        const auto parts = edition::applyTo (command ("curve.repeat"), { { "times", 2.0 } }, part, frame);
        checkRow (sameNumbers (xs (twice), { 0.0, 50.0, 150.0, 350.0, 500.0, 500.0, 550.0, 650.0, 850.0, 1000.0 })
                  && sameNumbers (in127 (twice), { 0.0, 127.0, 32.0, 96.0, 64.0, 0.0, 127.0, 32.0, 96.0, 64.0 })
                  && sameNumbers (slopes (twice), { 0.0, 0.5, 0.0, -0.4, 0.2, 0.0, 0.5, 0.0, -0.4, 0.2 })
                  && sameNumbers (xs (arches), { 0.0, 250.0, 500.0, 750.0, 1000.0 }) && sameNumbers (ys (arches), { 0.2, 0.8, 0.2, 0.8, 0.2 })
                  && sameNumbers (slopes (arches), { 0.0, 0.4, -0.4, 0.4, -0.4 })
                  && sameNumbers (in127 (rising), { 0.0, 63.5, 16.0, 48.0, 32.0, 63.5, 127.0, 79.5, 111.5, 95.5 }) && sameNumbers (xs (rising), xs (twice))
                  && three.size() == 9 && near (three.front().y, 0.2 / 3.0) && near (three.back().y, (0.2 + 2.0) / 3.0) && near (three[3].y, (0.2 + 1.0) / 3.0)
                  && sameNumbers (xs (parts), { 100.0, 300.0, 600.0, 800.0 }) && sameNumbers (slopes (parts), { 0.0, 0.3, 0.0, 0.3 })
                  && same (edition::applyTo (command ("curve.repeat"), { { "times", 1.0 } }, curve, frame), curve)
                  && edition::inWords (command ("curve.repeat"), { { "times", 3.0 } }) == "3 times",
                  "\"Repeat the Curve\" twice: the curve from 0 to 500 ms and once more from 500 to 1000 ms, ten points, with a jump where the second begins (64 down to 0) "
                  "and every bend in its place. A curve that ends where it began is joined without a doubled point (an arch twice: five points). "
                  "\"Repeat in Rising Steps\" twice: the first copy in the lower half of the range (0, 63.5, 16, 48, 32), the second in the upper half (63.5, 127, 79.5, 111.5, 95.5). "
                  "A curve that fills only part of its note is repeated with its gaps. Once leaves the curve as it is");
    }

    // --- Thin ---
    {
        const Row straight { { 0.0, 0.0, 0.0 }, { 250.0, 0.25, 0.0 }, { 500.0, 0.5, 0.0 }, { 750.0, 0.75, 0.0 }, { 1000.0, 1.0, 0.0 } };
        const Row nearly { { 0.0, 0.0, 0.0 }, { 250.0, 0.26, 0.0 }, { 500.0, 0.5, 0.0 }, { 750.0, 0.74, 0.0 }, { 1000.0, 1.0, 0.0 } };
        const Row hill { { 0.0, 0.0, 0.0 }, { 200.0, 0.02, 0.0 }, { 400.0, 0.9, 0.0 }, { 500.0, 0.91, 0.0 }, { 600.0, 0.9, 0.0 }, { 800.0, 0.03, 0.0 }, { 1000.0, 0.0, 0.0 } };
        const auto coarse = edition::thinned (hill, 0.05);
        double worst = 0.0;
        for (double t = 0.0; t <= 1000.0; t += 5.0)
            worst = std::max (worst, std::abs (maket::curves::valueAt (coarse, t) - maket::curves::valueAt (hill, t)));
        const auto bent = edition::thinned (curve, 0.001);
        checkRow (edition::thinned (straight, 1.0e-9).size() == 2 && edition::thinned (nearly, 0.02).size() == 2 && edition::thinned (nearly, 0.005).size() > 2
                  && coarse.size() < hill.size() && coarse.size() >= 4 && worst <= 0.05 + 1.0e-9 && near (coarse.front().x, 0.0) && near (coarse.back().x, 1000.0)
                  && same (bent, curve) && edition::thinned (curve, 1.0).size() == 2 && near (edition::thinned (curve, 1.0).back().slope, 0.0)
                  && same (edition::applyTo (command ("curve.thin"), { { "tolerance", 0.02 } }, nearly, frame), edition::thinned (nearly, 0.02))
                  && edition::inWords (command ("curve.thin"), { { "tolerance", 0.02 } }) == "within 2 %",
                  "\"Thin the Curve\": five points on one straight line become two; points that lie 1 % of the range off the line go at a tolerance of 2 % and stay at half a percent. "
                  "A hill of seven points thinned at 5 % keeps fewer, and nowhere does the thinned curve lie further than 5 % from the first (tried every 5 ms). "
                  "The first and the last point always stay. The test curve at a tenth of a percent keeps all its points and bends; at a tolerance as large as the range "
                  "two points are left, joined by a straight line");
    }

    // --- Two curves ---
    {
        maket::curves::Frame long127 = frame;          // a note of two seconds, in a slot that counts from 0 to 127
        long127.xHigh = 2000.0;
        long127.yHigh = 127.0;
        const auto unit = edition::toUnit (curve, frame);
        const auto there = edition::fromUnit (unit, long127);
        bool ok = sameNumbers (xs (unit), { 0.0, 0.1, 0.3, 0.7, 1.0 }) && sameNumbers (ys (unit), ys (curve))
                  && sameNumbers (xs (there), { 0.0, 200.0, 600.0, 1400.0, 2000.0 }) && sameNumbers (ys (there), { 0.0, 127.0, 32.0, 96.0, 64.0 })
                  && same (edition::fromUnit (edition::toUnit (there, long127), frame), curve);

        edition::Extra extra;
        extra.curveB = edition::toUnit ({ { 0.0, 0.5, 0.0 }, { 1000.0, 1.0, 0.6 } }, frame);
        const auto join = edition::applyTo (command ("pair.join"), {}, curve, frame, extra);
        ok = ok && sameNumbers (xs (join), { 0.0, 50.0, 150.0, 350.0, 500.0, 500.0, 1000.0 }) && sameNumbers (in127 (join), { 0.0, 127.0, 32.0, 96.0, 64.0, 63.5, 127.0 })
             && sameNumbers (slopes (join), { 0.0, 0.5, 0.0, -0.4, 0.2, 0.0, 0.6 })
             && same (edition::applyTo (command ("pair.join"), {}, curve, frame), curve);         // no Curve B: as it was

        // Morph: with as many points, point by point.
        edition::Extra five;
        five.curveB = edition::toUnit ({ { 0.0, 1.0, 0.0 }, { 200.0, 0.0, 0.0 }, { 500.0, 0.5, 0.2 }, { 800.0, 0.5, 0.0 }, { 1000.0, 0.0, -0.2 } }, frame);
        const auto none = edition::applyTo (command ("pair.morph"), { { "amount", 0.0 } }, curve, frame, five);
        const auto all = edition::applyTo (command ("pair.morph"), { { "amount", 1.0 } }, curve, frame, five);
        const auto half = edition::applyTo (command ("pair.morph"), { { "amount", 0.5 } }, curve, frame, five);
        ok = ok && same (none, curve) && same (all, edition::fromUnit (five.curveB, frame))
             && sameNumbers (xs (half), { 0.0, 150.0, 400.0, 750.0, 1000.0 }) && near (half[1].y, 0.5) && near (half[2].slope, 0.1) && near (half[4].slope, 0.0);
        // With other numbers of points: a point wherever either has one, at the blended height.
        const auto mixed = edition::applyTo (command ("pair.morph"), { { "amount", 0.5 } }, curve, frame, extra);
        const auto towards = edition::applyTo (command ("pair.morph"), { { "amount", 1.0 } }, curve, frame, extra);
        ok = ok && mixed.size() == 5 && near (mixed[0].y, 0.25) && near (mixed[4].y, (64.0 / 127.0 + 1.0) / 2.0) && near (towards[0].y, 0.5) && near (towards[4].y, 1.0)
             && edition::inWords (command ("pair.morph"), { { "amount", 0.5 } }) == "50 %";
        // In a longer note and another range Curve B lies at the same places of the note and the same heights of the range.
        const auto inLong = edition::applyTo (command ("pair.morph"), { { "amount", 1.0 } }, there, long127, five);
        ok = ok && sameNumbers (xs (inLong), { 0.0, 400.0, 1000.0, 1600.0, 2000.0 }) && sameNumbers (ys (inLong), { 127.0, 0.0, 63.5, 63.5, 0.0 });
        checkRow (ok, "Curve B is kept free of its note and its slot (across from 0 to 1, in height from 0 to 1), so it serves a note of two seconds in a slot from 0 to 127 "
                      "as well as the note it came from. \"Join with Curve B\": the note's own curve from 0 to 500 ms, Curve B from 500 to 1000 ms, each with its bends. "
                      "\"Morph towards Curve B\": 0 % leaves the curve, 100 % gives Curve B, 50 % lies half-way in times, values and bends when both have as many points; "
                      "with other numbers of points the result has a point wherever either has one, at the blended height. Without a Curve B both leave the curve as it is");
    }

    // --- On a roll: Curve B from a note, and from slot to slot ---
    const auto folder = work.getChildFile ("Edition project of 9b");
    folder.deleteRecursively();
    maket::Project project;
    juce::String id;
    Roll roll;
    juce::StringArray remarks;
    const bool made = maket::Project::create (folder, 48000.0, 442.0, project).wasOk()
                      && project.newRoll ("curves", { { "test", "G" } }, VoiceEngine::synth, id).wasOk()
                      && project.loadRoll (id, roll, remarks).wasOk();
    std::vector<maket::NoteRef> refs;
    if (made)
    {
        for (int i = 0; i < 4; ++i)
            refs.push_back (maket::edit::insertChord (roll, 0, i * 2500.0, 6000.0 + i * 200.0, i == 1 ? 2000.0 : 1000.0, 90));
        maket::curves::setPoints (noteOf (roll, refs[0]), 2, curve);
        maket::curves::setPoints (noteOf (roll, refs[1]), 2, { { 0.0, 0.5, 0.0 }, { 2000.0, 1.0, 0.6 } });
        maket::curves::setPoints (noteOf (roll, refs[1]), 3, { { 0.0, 0.1, 0.0 }, { 2000.0, 0.2, 0.0 } });
        maket::curves::setPoints (noteOf (roll, refs[2]), 2, curve);
        maket::curves::setPoints (noteOf (roll, refs[3]), 2, curve);
        noteOf (roll, refs[3]).flags |= maket::flagLocked;
    }
    {
        bool ok = made;
        const std::set<maket::NoteRef> all (refs.begin(), refs.end());
        // Curve B from the second note (two seconds long): kept as it lies in its note.
        maket::NoteRef from;
        edition::Extra extra;
        extra.curveB = made ? edition::firstCurve (roll, { refs[1] }, 2, &from) : Row();
        ok = ok && from == refs[1] && sameNumbers (xs (extra.curveB), { 0.0, 1.0 }) && sameNumbers (ys (extra.curveB), { 0.5, 1.0 })
             && edition::firstCurve (roll, { refs[0], refs[1] }, 3, &from).size() == 2 && from == refs[1] && edition::firstCurve (roll, all, 1).empty()
             && edition::apply (roll, all, 2, command ("pair.keep"), {}).asked() == 0;       // it changes no note
        Roll joinedRoll = roll;
        const auto outcome = made ? edition::apply (joinedRoll, { refs[0], refs[2], refs[3] }, 2, command ("pair.join"), {}, extra) : edition::Outcome();
        ok = ok && outcome.changed == 2 && outcome.locked == 1
             && sameNumbers (xs (maket::curves::pointsOf (noteOf (joinedRoll, refs[0]), 2)), { 0.0, 50.0, 150.0, 350.0, 500.0, 500.0, 1000.0 })
             && same (maket::curves::pointsOf (noteOf (joinedRoll, refs[3]), 2), curve);
        // Chance on several notes: each its own order, the same again with the same seed.
        Roll once = roll, again = roll;
        edition::apply (once, { refs[0], refs[2] }, 2, command ("curve.shuffleValues"), { { "seed", 1.0 } });
        edition::apply (again, { refs[0], refs[2] }, 2, command ("curve.shuffleValues"), { { "seed", 1.0 } });
        ok = ok && sameNumbers (in127 (maket::curves::pointsOf (noteOf (once, refs[0]), 2)), { 32.0, 127.0, 64.0, 96.0, 0.0 })
             && sameNumbers (in127 (maket::curves::pointsOf (noteOf (once, refs[2]), 2)), { 64.0, 32.0, 96.0, 127.0, 0.0 })
             && maket::writeBachRollText (once) == maket::writeBachRollText (again);
        checkRow (ok, "On a roll: \"Keep as Curve B\" takes the curve of the first selected note that holds one in the slot (here from a note of two seconds) and changes no note. "
                      "\"Join with Curve B\" on three notes changes the two that are not locked. \"Shuffle the Values\" on two notes with one seed gives each its own order, "
                      "and the same two orders when it is done again from the same curves");
    }
    {
        bool ok = made;
        const std::set<maket::NoteRef> all (refs.begin(), refs.end());
        Roll copied = roll;
        const auto copy = made ? edition::apply (copied, all, 2, command ("slot.copyTo"), { { "to", 3.0 } }) : edition::Outcome();
        ok = ok && copy.changed == 3 && copy.locked == 1 && copy.without == 0
             && same (maket::curves::pointsOf (noteOf (copied, refs[0]), 3), curve) && same (maket::curves::pointsOf (noteOf (copied, refs[0]), 2), curve)
             && sameNumbers (ys (maket::curves::pointsOf (noteOf (copied, refs[1]), 3)), { 0.5, 1.0 })              // what slot 3 held is replaced
             && maket::curves::pointsOf (noteOf (copied, refs[3]), 3).empty();                                        // the locked note
        const auto second = made ? edition::apply (copied, all, 2, command ("slot.copyTo"), { { "to", 3.0 } }) : edition::Outcome();
        ok = ok && second.changed == 0 && second.same == 3;
        Roll moved = roll;
        const auto move = made ? edition::apply (moved, all, 2, command ("slot.moveTo"), { { "to", 3.0 } }) : edition::Outcome();
        ok = ok && move.changed == 3 && same (maket::curves::pointsOf (noteOf (moved, refs[0]), 3), curve) && maket::curves::pointsOf (noteOf (moved, refs[0]), 2).empty()
             && same (maket::curves::pointsOf (noteOf (moved, refs[3]), 2), curve);
        // No slot chosen, the slot itself, or a slot that is no curve: nothing is done.
        Roll untouched = roll;
        ok = ok && edition::apply (untouched, all, 2, command ("slot.copyTo"), {}).asked() == 0
             && edition::apply (untouched, all, 2, command ("slot.copyTo"), { { "to", 2.0 } }).asked() == 0
             && edition::apply (untouched, all, 2, command ("slot.moveTo"), { { "to", 1.0 } }).asked() == 0
             && maket::writeBachRollText (untouched) == maket::writeBachRollText (roll);
        // Between slots of other ranges the curve keeps its place in the range: 0 to 127 against -20 to 20.
        maket::curves::Frame midi = frame, decibels = frame;
        midi.yHigh = 127.0;
        decibels.yLow = -20.0;
        decibels.yHigh = 20.0;
        const auto inDecibels = edition::fromUnit (edition::toUnit ({ { 0.0, 0.0, 0.0 }, { 500.0, 63.5, 0.3 }, { 1000.0, 127.0, 0.0 } }, midi), decibels);
        ok = ok && sameNumbers (ys (inDecibels), { -20.0, 0.0, 20.0 }) && near (inDecibels[1].slope, 0.3)
             && edition::inWords (command ("slot.copyTo"), { { "to", 3.0 } }) == "to slot 3" && edition::inWords (command ("slot.copyTo"), {}) == "no slot chosen";
        checkRow (ok, "From slot to slot: \"Copy to Another Slot\" puts the curve of slot 2 into slot 3 of the same note, replacing what slot 3 held; done again it changes nothing, "
                      "and says so. \"Move to Another Slot\" empties slot 2 as well. A locked note is left alone. With no slot chosen, the slot itself, or a slot that is no curve, "
                      "nothing is done. Between slots that count differently the curve keeps its place in the range: 0, 63.5, 127 of a slot from 0 to 127 become -20, 0, 20 "
                      "in one from -20 to 20");
    }

    // --- Kept between uses ---
    {
        const auto file = work.getChildFile ("edition of the test, 9b.json");
        file.deleteFile();
        edition::Memory memory (file);
        memory.load();
        memory.curveB = edition::toUnit (curve, frame);
        memory.curveBFrom = "C5, slot 2 in \"curves\"";
        memory.setValues (command ("curve.repeat"), { { "times", 0.0 } });                  // at least once
        memory.setValues (command ("curve.shuffleValues"), { { "seed", -4.0 } });           // a seed is not negative
        memory.setValues (command ("pair.morph"), { { "amount", 1.7 } });
        memory.setValues (command ("slot.copyTo"), { { "to", 3.0 } });
        bool ok = memory.save().wasOk();
        edition::Memory again (file);
        ok = ok && again.load().wasOk() && same (again.curveB, edition::toUnit (curve, frame)) && again.curveBFrom == "C5, slot 2 in \"curves\""
             && near (again.valuesOf (command ("curve.repeat")).at ("times"), 1.0) && near (again.valuesOf (command ("curve.shuffleValues")).at ("seed"), 0.0)
             && near (again.valuesOf (command ("pair.morph")).at ("amount"), 1.0) && near (again.valuesOf (command ("slot.copyTo")).at ("to"), 3.0);
        file.deleteFile();
        checkRow (ok, "Curve B, with the words on where it came from, is kept in `edition.json` with the settings, and read back the same after a restart. "
                      "The new settings are held to what they can be: a curve is repeated at least once, a seed is not negative, an amount is not more than the whole");
    }

    folder.deleteRecursively();
    line();
}

// --- Stage 9c ------------------------------------------------------------------------------

namespace
{
    /** The sound named in slot 1 of a note. */
    juce::String soundOf (const maket::Note& note)      { return maket::slots::contentText (note, 1, "text"); }

    /** The notes of a voice as "onset pitch length", one after the other, for comparing two rolls. */
    juce::String lineOf (const Roll& roll, int voice)
    {
        juce::StringArray parts;
        for (const auto& chord : roll.voices[(size_t) voice].chords)
            for (const auto& note : chord.notes)
                parts.add (juce::String (chord.onset, 1) + " " + juce::String (note.cents, 1) + " " + juce::String (note.duration, 1) + " " + juce::String (note.velocity));
        return parts.joinIntoString (" | ");
    }

    std::set<maket::NoteRef> allOf (const Roll& roll, int voice)
    {
        std::set<maket::NoteRef> refs;
        for (int c = 0; c < (int) roll.voices[(size_t) voice].chords.size(); ++c)
            for (int n = 0; n < (int) roll.voices[(size_t) voice].chords[(size_t) c].notes.size(); ++n) refs.insert ({ voice, c, n });
        return refs;
    }

    maket::Breakpoint glidePoint (double position, double cents, double slope)
    {
        maket::Breakpoint p;
        p.position = position;
        p.cents = cents;
        p.slope = slope;
        return p;
    }

    bool sameGlide (const std::vector<maket::Breakpoint>& a, const std::vector<maket::Breakpoint>& b)
    {
        if (a.size() != b.size()) return false;
        for (size_t i = 0; i < a.size(); ++i)
            if (! near (a[i].position, b[i].position, 1.0e-9) || ! near (a[i].cents, b[i].cents, 1.0e-9) || ! near (a[i].slope, b[i].slope, 1.0e-9)) return false;
        return true;
    }
}

void testEditionNotes (const juce::File& work, const juce::File& temp)
{
    line ("## 45. Edition: commands on notes, sounds by chance, and bends that travel (stage 9c)");
    line();
    line ("The commands of this stage change the notes themselves and ask for no slot: the selected notes backwards in time, their pitches mirrored, "
          "several notes made into one gliding note, and starts, pitches, lengths and velocities varied by chance. \"Sounds by Chance\" writes a sound's name, "
          "drawn by chance, into slot 1 of every selected note (Joost, 16 Dec 2026: to mimic improvisation). And three commands of the earlier stages can let the "
          "bends travel with the values, as the patch's modules on the list of times do.");
    line();
    line ("| Check | Result |");
    line ("|---|---|");

    const Row curve = testCurve();
    maket::curves::Frame frame;
    frame.isCurve = true;
    frame.xLow = 0.0;
    frame.xHigh = 1000.0;

    // --- The table ---
    {
        int onNotes = 0, onCurves = 0;
        juce::StringArray groups;
        for (const auto& c : edition::commands())
        {
            const juce::String group (c.group);
            if (group == "Time and pitch" || group == "Along Curve B" || ofStage9e (c.id) || ofStage9f (c.id)) continue;        // (stages 9d.1, 9d.2 and 9e have their own sections)
            groups.addIfNotAlreadyThere (group);
            if (c.acts == edition::Command::onNotes) ++onNotes; else ++onCurves;
        }
        const auto& vary = command ("notes.vary");
        const auto held = edition::complete (vary, { { "onsets", -20.0 }, { "velocities", 300.0 }, { "pitches", 25.4 } });
        bool ok = onNotes == 5 && onCurves == 17 && groups == juce::StringArray { "A curve in a slot", "Two curves", "From slot to slot", "Notes", "Sounds" }
                  && near (held.at ("onsets"), 0.0) && near (held.at ("velocities"), 127.0) && near (held.at ("pitches"), 25.4) && near (held.at ("lengths"), 0.0);
        const juce::String pm = juce::String::fromUTF8 (" \xc2\xb1");
        ok = ok && edition::inWords (vary, { { "onsets", 50.0 }, { "velocities", 10.0 }, { "seed", 3.0 } }) == "starts" + pm + "50 ms, velocities" + pm + "10, seed 3"
             && edition::inWords (command ("notes.invert"), { { "around", 0.0 }, { "axis", 6000.0 } }) == "around the pitch typed below, 6000 cents"
             && edition::inWords (command ("notes.invert"), { { "around", 2.0 } }) == "around the middle of the selected notes";
        const edition::Texts typed { { "sounds", "clbat, pizz , pizz cl,,pizzBartok" } }, none { { "sounds", "" } };
        ok = ok && edition::namesIn (typed.at ("sounds")) == juce::StringArray { "clbat", "pizz", "pizz cl", "pizzBartok" }
             && edition::inWords (command ("sound.random"), {}, nullptr, &typed) == "from clbat, pizz, pizz cl, pizzBartok, a sound may come twice in a row, seed 1"
             && edition::inWords (command ("sound.random"), { { "repeats", 1.0 } }, nullptr, &none) == "from all the voice offers, never the same sound twice in a row, seed 1"
             && edition::inWords (command ("curve.reverseValues"), {}).isEmpty()
             && edition::inWords (command ("curve.rotateValues"), { { "steps", 2.0 }, { "bends", 1.0 } }) == "2 steps, the bends travel with the values";
        // A command on notes is not for one slot's curve, and the other way round.
        Roll empty;
        std::set<maket::NoteRef> nothing;
        ok = ok && edition::apply (empty, nothing, 2, vary, {}).asked() == 0 && edition::applyToNotes (empty, nothing, command ("curve.invert"), {}).asked() == 0;
        checkRow (ok, "With this stage, twenty-two commands under five headings: the seventeen on curves, four under \"Notes\" and one under \"Sounds\". A command on notes says so, and asks for no slot. "
                      "Its settings are amounts in ms, cents and velocity (never negative, a velocity at most 127), a pitch, or words; in a menu item they read as "
                      "\"starts" + pm + "50 ms, velocities" + pm + "10, seed 3\", an amount of 0 not being said. A list of sounds is read by its commas, so that a name of two words "
                      "(\"pizz cl\") stays one name");
    }

    // --- Bends that travel ---
    {
        // The patch's way: the list of times changed, joined again by place with the values and the bends, and put in time order.
        auto byTimes = [&curve] (std::vector<double> times)
        {
            Row row;
            for (size_t i = 0; i < curve.size(); ++i) row.push_back ({ times[i], curve[i].y, curve[i].slope });
            std::stable_sort (row.begin(), row.end(), [] (const Point& a, const Point& b) { return a.x < b.x; });
            return row;
        };
        const auto turnedTimes = turned (xs (curve));
        std::vector<double> rotated = xs (curve);
        std::rotate (rotated.begin(), rotated.begin() + 1, rotated.end());              // bach.rot, one step to the left
        const auto order = edition::shuffled (5, 7);
        bool ok = same (edition::reverseValues (curve, true), byTimes (turnedTimes))
                  && same (edition::rotateValues (curve, -1, true), byTimes (rotated))
                  && same (edition::reverseValues (edition::reverseValues (curve, true), true), curve)
                  && same (edition::rotateValues (edition::rotateValues (curve, 2, true), -2, true), curve);
        const auto shuffledWith = edition::shuffleValues (curve, 7, true), shuffledWithout = edition::shuffleValues (curve, 7);
        for (size_t k = 0; k < curve.size(); ++k)
            ok = ok && near (shuffledWith[k].y, curve[(size_t) order[k]].y) && near (shuffledWith[k].slope, curve[(size_t) order[k]].slope) && near (shuffledWith[k].x, curve[k].x)
                 && near (shuffledWithout[k].y, shuffledWith[k].y) && near (shuffledWithout[k].slope, curve[k].slope);
        // Without the choice everything is as it was tested in 9a and 9b; through a command, the choice is a setting.
        ok = ok && sameNumbers (slopes (edition::reverseValues (curve)), slopes (curve)) && sameNumbers (slopes (edition::rotateValues (curve, 1)), slopes (curve))
             && same (edition::applyTo (command ("curve.reverseValues"), {}, curve, frame), edition::reverseValues (curve))
             && same (edition::applyTo (command ("curve.reverseValues"), { { "bends", 1.0 } }, curve, frame), edition::reverseValues (curve, true))
             && same (edition::applyTo (command ("curve.rotateValues"), { { "steps", -1.0 }, { "bends", 1.0 } }, curve, frame), byTimes (rotated))
             && same (edition::applyTo (command ("curve.shuffleValues"), { { "seed", 7.0 }, { "bends", 1.0 } }, curve, frame), shuffledWith);
        checkRow (ok, "\"The bends travel with the values\" (Joost, 16 Dec 2026), a choice of Reverse, Rotate and Shuffle the Values: every value moves together with the bend of the line "
                      "that leads to it. So Reverse gives exactly what the patch's `REV_X` gives (the list of times turned round and joined again with the values and bends), "
                      "and Rotate by -1 step what `ROT_X` gives with a shift of 1. Without the choice the bends stay with their lines, as tested in 9a and 9b; "
                      "each of them done and undone gives the curve as it was");
    }

    // --- A glide backwards ---
    {
        maket::Note note;
        note.cents = 6000.0;
        note.duration = 1000.0;
        note.breakpoints = { glidePoint (0.0, 0.0, 0.0), glidePoint (0.25, 200.0, 0.5), glidePoint (1.0, -100.0, -0.3) };
        maket::Note once = note;
        bool ok = edition::retrogradeGlide (once) && near (once.cents, 5900.0)
                  && sameGlide (once.breakpoints, { glidePoint (0.0, 0.0, 0.0), glidePoint (0.75, 300.0, 0.3), glidePoint (1.0, 100.0, -0.5) });
        maket::Note twice = once;
        ok = ok && edition::retrogradeGlide (twice) && near (twice.cents, 6000.0) && sameGlide (twice.breakpoints, note.breakpoints);
        maket::Note plain;
        ok = ok && ! edition::retrogradeGlide (plain) && plain.breakpoints.empty();
        // The sounding pitch at any moment is what it was at the mirrored moment.
        ok = ok && near (once.cents + once.breakpoints[1].cents, note.cents + note.breakpoints[1].cents) && near (once.cents + once.breakpoints[2].cents, note.cents);
        checkRow (ok, "A glide backwards: a note on C5 that rises 200 cents in its first quarter and ends 100 cents under its pitch begins, turned round, 100 cents lower (B4), "
                      "is at 300 cents above that three quarters along, and ends on what was its own pitch. Every line keeps its bend as it is heard backwards. "
                      "Turned round twice it is as it was; a note without a glide is left alone");
    }

    // --- The notes of a roll ---
    const auto folder = work.getChildFile ("Edition project of 9c");
    folder.deleteRecursively();
    maket::Project project;
    juce::String id;
    Roll roll;
    juce::StringArray remarks;
    const bool made = maket::Project::create (folder, 48000.0, 442.0, project).wasOk()
                      && project.newRoll ("notes", { { "line", "G" }, { "sounds", "G" } }, VoiceEngine::synth, id).wasOk()
                      && project.loadRoll (id, roll, remarks).wasOk();
    maket::NoteRef a, b, c;
    if (made)
    {
        a = maket::edit::insertChord (roll, 0, 0.0, 6000.0, 500.0, 90);
        b = maket::edit::insertChord (roll, 0, 1000.0, 6200.0, 1000.0, 80);
        c = maket::edit::insertChord (roll, 0, 2500.0, 6400.0, 500.0, 70);
        noteOf (roll, b).breakpoints = { glidePoint (0.0, 0.0, 0.0), glidePoint (0.25, 200.0, 0.5), glidePoint (1.0, -100.0, -0.3) };
        maket::curves::setPoints (noteOf (roll, c), 2, { { 0.0, 0.0, 0.0 }, { 100.0, 1.0, 0.5 }, { 500.0, 0.25, 0.0 } });
        for (double at : { 200.0, 1800.0, 2900.0 })
        {
            maket::Marker marker;
            marker.position = at;
            roll.markers.push_back (marker);
        }
    }

    // --- Backwards ---
    {
        bool ok = made;
        const auto& backwards = command ("notes.retrograde");
        Roll whole = roll;
        auto chosen = allOf (whole, 0);
        const auto outcome = made ? edition::applyToNotes (whole, chosen, backwards, {}) : edition::Outcome();
        ok = ok && outcome.changed == 3 && outcome.markers == 0 && outcome.inWords (0) == "3 notes changed" && chosen.size() == 3;
        if (ok)
        {
            const auto& chords = whole.voices[0].chords;
            ok = chords.size() == 3 && near (chords[0].onset, 0.0) && near (chords[0].notes[0].cents, 6400.0)           // the last note first
                 && near (chords[1].onset, 1000.0) && near (chords[1].notes[0].cents, 6100.0)                           // the glide begins where it ended
                 && sameGlide (chords[1].notes[0].breakpoints, { glidePoint (0.0, 0.0, 0.0), glidePoint (0.75, 300.0, 0.3), glidePoint (1.0, 100.0, -0.5) })
                 && near (chords[2].onset, 2500.0) && near (chords[2].notes[0].cents, 6000.0)
                 && same (maket::curves::pointsOf (chords[0].notes[0], 2), edition::retrograde ({ { 0.0, 0.0, 0.0 }, { 100.0, 1.0, 0.5 }, { 500.0, 0.25, 0.0 } }, 0.0, 500.0))
                 && near (whole.markers[0].position, 200.0);
            // Twice: the roll as it was.
            auto again = chosen;
            edition::applyToNotes (whole, again, backwards, {});
            ok = ok && maket::writeBachRollText (whole) == maket::writeBachRollText (roll);
        }
        // Two of the three: within their own span, or within the whole roll; the markers of that span along, when asked.
        Roll part = roll;
        std::set<maket::NoteRef> two { a, b };
        const auto own = made ? edition::applyToNotes (part, two, backwards, { { "markers", 1.0 } }) : edition::Outcome();
        ok = ok && own.changed == 2 && own.markers == 2 && own.inWords (0) == "2 notes changed; 2 markers turned along" && two.size() == 2;
        if (ok)
            ok = lineOf (part, 0).startsWith ("0.0 6100.0 1000.0 80 | 1500.0 6000.0 500.0 90 | 2500.0 6400.0 500.0 70")
                 && near (part.markers[0].position, 200.0) && near (part.markers[1].position, 1800.0) && near (part.markers[2].position, 2900.0)
                 && two.count ({ 0, 0, 0 }) == 1 && two.count ({ 0, 1, 0 }) == 1;
        Roll wide = roll;
        two = { a, b };
        const auto inRoll = made ? edition::applyToNotes (wide, two, backwards, { { "within", 1.0 } }) : edition::Outcome();
        ok = ok && inRoll.changed == 2 && lineOf (wide, 0) == "1000.0 6100.0 1000.0 80 | 2500.0 6000.0 500.0 90 | 2500.0 6400.0 500.0 70";
        // A chord whose notes differ in length comes apart, as in the patch; a locked note stays where it is.
        Roll chordRoll = roll;
        chordRoll.voices[0].chords.clear();
        const auto low = maket::edit::insertChord (chordRoll, 0, 0.0, 6000.0, 500.0, 90);
        maket::Note upper = noteOf (chordRoll, low);
        upper.cents = 6700.0;
        upper.duration = 1000.0;
        chordRoll.voices[0].chords[0].notes.push_back (upper);
        const auto lockedOne = maket::edit::insertChord (chordRoll, 0, 3000.0, 7200.0, 500.0, 90);
        noteOf (chordRoll, lockedOne).flags |= maket::flagLocked;
        auto three = allOf (chordRoll, 0);
        const auto apart = made ? edition::applyToNotes (chordRoll, three, backwards, {}) : edition::Outcome();
        ok = ok && apart.changed == 1 && apart.same == 1 && apart.locked == 1 && lineOf (chordRoll, 0) == "0.0 6700.0 1000.0 90 | 500.0 6000.0 500.0 90 | 3000.0 7200.0 500.0 90"
             && three.size() == 3;
        checkRow (ok, "\"Play the Notes Backwards\": three notes at 0, 1000 and 2500 ms (the second with a glide, the third with a curve in slot 2) come in the order third, second, first, "
                      "each beginning as long before the end of the span as it used to end after its start; the glide and the curve are turned round with their notes. "
                      "Done twice the roll is as it was, to the letter. With two of the three selected they turn within their own span (or within the whole roll, when chosen), "
                      "and the markers of that span turn along when asked. A chord whose notes differ in length comes apart, as in the patch; a locked note stays where it is");
    }

    // --- Mirrored pitches ---
    {
        bool ok = made;
        const auto& mirror = command ("notes.invert");
        Roll typed = roll;
        auto chosen = allOf (typed, 0);
        const auto outcome = made ? edition::applyToNotes (typed, chosen, mirror, { { "around", 0.0 }, { "axis", 6100.0 } }) : edition::Outcome();
        ok = ok && outcome.changed == 3 && lineOf (typed, 0) == "0.0 6200.0 500.0 90 | 1000.0 6000.0 1000.0 80 | 2500.0 5800.0 500.0 70"
             && sameGlide (noteOf (typed, b).breakpoints, { glidePoint (0.0, 0.0, 0.0), glidePoint (0.25, -200.0, 0.5), glidePoint (1.0, 100.0, -0.3) });
        Roll byFirst = roll, byMiddle = roll;
        chosen = allOf (byFirst, 0);
        if (made) edition::applyToNotes (byFirst, chosen, mirror, { { "around", 1.0 } });
        chosen = allOf (byMiddle, 0);
        if (made) edition::applyToNotes (byMiddle, chosen, mirror, { { "around", 2.0 } });
        ok = ok && lineOf (byFirst, 0) == "0.0 6000.0 500.0 90 | 1000.0 5800.0 1000.0 80 | 2500.0 5600.0 500.0 70"
             && lineOf (byMiddle, 0) == "0.0 6400.0 500.0 90 | 1000.0 6200.0 1000.0 80 | 2500.0 6000.0 500.0 70";
        // Twice around the same axis: as it was. A pitch that would leave the range stops at its edge, and it is said.
        chosen = allOf (typed, 0);
        if (made) edition::applyToNotes (typed, chosen, mirror, { { "around", 0.0 }, { "axis", 6100.0 } });
        ok = ok && maket::writeBachRollText (typed) == maket::writeBachRollText (roll);
        Roll edge = roll;
        chosen = { a };
        const auto atEdge = made ? edition::applyToNotes (edge, chosen, mirror, { { "around", 0.0 }, { "axis", 100.0 } }) : edition::Outcome();
        ok = ok && atEdge.changed == 1 && near (noteOf (edge, a).cents, 0.0) && atEdge.inWords (0).contains ("stopped at its edge");
        checkRow (ok, "\"Mirror the Pitches\": around 6100 cents the pitches 6000, 6200 and 6400 become 6200, 6000 and 5800, and a glide that rose now falls as far; "
                      "around the first selected note they become 6000, 5800 and 5600; around the middle of the selected notes 6400, 6200 and 6000. "
                      "Twice around the same axis gives the roll as it was. A pitch that would leave the range stops at its edge, and the notice says so");
    }

    // --- Notes to one gliding note ---
    {
        bool ok = made;
        const auto& glide = command ("notes.toGlide");
        Roll one = roll;
        auto chosen = allOf (one, 0);
        const auto outcome = made ? edition::applyToNotes (one, chosen, glide, {}) : edition::Outcome();
        ok = ok && outcome.changed == 1 && outcome.removed == 2 && outcome.inWords (0) == "1 note changed; 2 notes went into it" && chosen.size() == 1 && one.numNotes() == 3 - 2
             && one.voices[0].chords.size() == 1;
        if (ok)
        {
            const auto& note = one.voices[0].chords[0].notes[0];
            ok = near (one.voices[0].chords[0].onset, 0.0) && near (note.cents, 6000.0) && near (note.duration, 3000.0) && note.velocity == 90
                 && sameGlide (note.breakpoints, { glidePoint (0.0, 0.0, 0.0), glidePoint (1.0 / 3.0, 200.0, 0.0), glidePoint (2500.0 / 3000.0, 400.0, 0.0), glidePoint (1.0, 400.0, 0.0) });
        }
        Roll patchWay = roll;
        chosen = allOf (patchWay, 0);
        if (made) edition::applyToNotes (patchWay, chosen, glide, { { "ends", 1.0 } });
        if (ok)
        {
            const auto& note = patchWay.voices[0].chords[0].notes[0];
            ok = near (note.duration, 2500.0) && sameGlide (note.breakpoints, { glidePoint (0.0, 0.0, 0.0), glidePoint (0.4, 200.0, 0.0), glidePoint (1.0, 400.0, 0.0) });
        }
        // One note alone is left as it is; a locked note stays out of it, and the others glide without it.
        Roll alone = roll;
        chosen = { b };
        const auto single = made ? edition::applyToNotes (alone, chosen, glide, {}) : edition::Outcome();
        Roll withLocked = roll;
        if (made) noteOf (withLocked, c).flags |= maket::flagLocked;
        chosen = allOf (withLocked, 0);
        const auto kept = made ? edition::applyToNotes (withLocked, chosen, glide, {}) : edition::Outcome();
        ok = ok && single.changed == 0 && single.same == 1 && maket::writeBachRollText (alone) == maket::writeBachRollText (roll)
             && kept.changed == 1 && kept.removed == 1 && kept.locked == 1 && withLocked.numNotes() == 2 && chosen.size() == 2
             && kept.inWords (0) == "1 note changed; 1 note went into it; 1 note is locked";
        if (ok)
        {
            const auto& chords = withLocked.voices[0].chords;
            ok = chords.size() == 2 && near (chords[0].notes[0].duration, 2000.0) && near (chords[1].onset, 2500.0) && near (chords[1].notes[0].cents, 6400.0)
                 && sameGlide (chords[0].notes[0].breakpoints, { glidePoint (0.0, 0.0, 0.0), glidePoint (0.5, 200.0, 0.0), glidePoint (1.0, 200.0, 0.0) });
        }
        checkRow (ok, "\"Notes to One Gliding Note\": the three notes become one, on the first note's pitch and with its velocity and slots, three seconds long, "
                      "that reaches 200 cents higher where the second note began and 400 cents higher where the third began, and holds that to the end of the third. "
                      "With \"it ends where the last note began\" (the patch's way) it is 2500 ms long and arrives at its end. A single note is left as it is. "
                      "A locked note among the selected stays out of it: the others glide without it");
    }

    // --- Varied by chance ---
    {
        bool ok = made;
        const auto& vary = command ("notes.vary");
        Roll base = roll;
        // A chord of two, so that it can be seen to stay together.
        if (made)
        {
            maket::Note upper = noteOf (base, a);
            upper.cents = 6700.0;
            base.voices[0].chords[0].notes.push_back (upper);
        }
        const edition::Values all { { "onsets", 80.0 }, { "pitches", 50.0 }, { "lengths", 100.0 }, { "velocities", 12.0 }, { "seed", 5.0 } };
        Roll first = base, second = base, other = base, none = base, onlyVelocity = base, velocityAndPitch = base;
        auto chosen = allOf (first, 0);
        const auto outcome = made ? edition::applyToNotes (first, chosen, vary, all) : edition::Outcome();
        chosen = allOf (second, 0);
        if (made) edition::applyToNotes (second, chosen, vary, all);
        chosen = allOf (other, 0);
        auto otherSeed = all;
        otherSeed["seed"] = 6.0;
        if (made) edition::applyToNotes (other, chosen, vary, otherSeed);
        chosen = allOf (none, 0);
        const auto nothing = made ? edition::applyToNotes (none, chosen, vary, { { "seed", 5.0 } }) : edition::Outcome();
        ok = ok && outcome.changed == 4 && chosen.size() == 4 && lineOf (first, 0) == lineOf (second, 0) && lineOf (first, 0) != lineOf (base, 0) && lineOf (other, 0) != lineOf (first, 0)
             && nothing.changed == 0 && nothing.same == 4 && lineOf (none, 0) == lineOf (base, 0);
        if (ok)
        {
            // Every change within its amount; the chord of two still one chord.
            const auto& was = base.voices[0].chords;
            const auto& now = first.voices[0].chords;
            ok = now.size() == was.size() && now[0].notes.size() == 2;
            for (size_t k = 0; ok && k < was.size(); ++k)
                for (size_t n = 0; ok && n < was[k].notes.size(); ++n)
                    ok = std::abs (now[k].onset - was[k].onset) <= 80.0 && std::abs (now[k].notes[n].cents - was[k].notes[n].cents) <= 50.0
                         && std::abs (now[k].notes[n].duration - was[k].notes[n].duration) <= 100.0 && std::abs (now[k].notes[n].velocity - was[k].notes[n].velocity) <= 12;
        }
        // One amount alone changes that alone; and what it gives does not depend on the other amounts.
        chosen = allOf (onlyVelocity, 0);
        if (made) edition::applyToNotes (onlyVelocity, chosen, vary, { { "velocities", 12.0 }, { "seed", 5.0 } });
        chosen = allOf (velocityAndPitch, 0);
        if (made) edition::applyToNotes (velocityAndPitch, chosen, vary, { { "velocities", 12.0 }, { "pitches", 50.0 }, { "seed", 5.0 } });
        if (ok)
            for (size_t k = 0; k < base.voices[0].chords.size(); ++k)
                for (size_t n = 0; n < base.voices[0].chords[k].notes.size(); ++n)
                {
                    const auto& was = base.voices[0].chords[k].notes[n];
                    const auto& v = onlyVelocity.voices[0].chords[k].notes[n];
                    ok = ok && near (onlyVelocity.voices[0].chords[k].onset, base.voices[0].chords[k].onset) && near (v.cents, was.cents) && near (v.duration, was.duration)
                         && v.velocity == first.voices[0].chords[k].notes[n].velocity && v.velocity == velocityAndPitch.voices[0].chords[k].notes[n].velocity;
                }
        ok = ok && lineOf (onlyVelocity, 0) != lineOf (base, 0);
        checkRow (ok, "\"Vary by Chance\": starts by at most 80 ms, pitches by 50 cents, lengths by 100 ms and velocities by 12, each note its own throw, no change beyond its amount. "
                      "The same seed gives the same result again, another seed another. The notes of a chord keep one start. An amount of 0 leaves that one alone "
                      "(all four at 0: nothing changes), and what one amount gives does not depend on the others: the velocities come out the same with or without the pitches varied");
    }

    // --- Sounds by chance ---
    {
        bool ok = made;
        const auto& sounds = command ("sound.random");
        Roll base = roll;
        if (made)
            for (int i = 0; i < 24; ++i) maket::edit::insertChord (base, 1, i * 250.0, 6000.0 + (i % 5) * 100.0, 200.0, 90);
        const juce::StringArray offered { "clbat", "pizz", "pizz cl", "pizzBartok" };
        edition::NotesContext context;
        context.soundsOf = [&offered] (int voice) { return voice == 1 ? offered : juce::StringArray(); };
        context.soundKindOf = [] (int) { return juce::String ("text"); };
        auto row = [] (const Roll& r)
        {
            juce::StringArray names;
            for (const auto& chord : r.voices[1].chords) names.add (soundOf (chord.notes[0]));
            return names;
        };
        Roll first = base, second = base, other = base, noRepeat = base, fromTyped = base;
        auto chosen = allOf (first, 1);
        const auto outcome = made ? edition::applyToNotes (first, chosen, sounds, { { "seed", 3.0 } }, context) : edition::Outcome();
        chosen = allOf (second, 1);
        if (made) edition::applyToNotes (second, chosen, sounds, { { "seed", 3.0 } }, context);
        chosen = allOf (other, 1);
        if (made) edition::applyToNotes (other, chosen, sounds, { { "seed", 4.0 } }, context);
        ok = ok && outcome.changed == 24 && outcome.inWords (0) == "24 notes changed; drawn from the 4 sounds of \"sounds\"" && row (first) == row (second) && row (first) != row (other);
        std::set<juce::String> used;
        bool twice = false;
        if (ok)
        {
            const auto names = row (first);
            for (int i = 0; i < names.size(); ++i)
            {
                ok = ok && offered.contains (names[i]);
                used.insert (names[i]);
                twice = twice || (i > 0 && names[i] == names[i - 1]);
            }
            ok = ok && used.size() == 4 && twice;           // (24 draws from four: every sound comes, and one comes twice in a row)
        }
        chosen = allOf (noRepeat, 1);
        if (made) edition::applyToNotes (noRepeat, chosen, sounds, { { "seed", 3.0 }, { "repeats", 1.0 } }, context);
        if (ok)
        {
            const auto names = row (noRepeat);
            for (int i = 1; i < names.size(); ++i) ok = ok && names[i] != names[i - 1] && offered.contains (names[i]);
        }
        // From the names typed: only those, a name of two words whole; and a voice without sounds, a locked note.
        context.texts["sounds"] = "pizz cl, clbat";
        if (made) noteOf (fromTyped, { 1, 0, 0 }).flags |= maket::flagLocked;
        chosen = allOf (fromTyped, 1);
        for (const auto& ref : allOf (fromTyped, 0)) chosen.insert (ref);       // the three notes of "line" too: typed names serve any voice
        const auto typed = made ? edition::applyToNotes (fromTyped, chosen, sounds, { { "seed", 3.0 } }, context) : edition::Outcome();
        ok = ok && typed.changed == 23 + 3 && typed.locked == 1 && soundOf (noteOf (fromTyped, { 1, 0, 0 })).isEmpty();
        if (ok)
        {
            for (int i = 1; i < 24; ++i)
            {
                const auto name = soundOf (fromTyped.voices[1].chords[(size_t) i].notes[0]);
                ok = ok && (name == "pizz cl" || name == "clbat");
            }
            Roll back;
            juce::StringArray said;
            maket::Llll list;
            ok = ok && maket::readLlllText (maket::writeBachRollText (fromTyped), list).wasOk() && maket::readBachRoll (list, back, said).wasOk();
            for (int i = 1; ok && i < 24; ++i)
                ok = soundOf (back.voices[1].chords[(size_t) i].notes[0]) == soundOf (fromTyped.voices[1].chords[(size_t) i].notes[0]);
        }
        context.texts["sounds"] = "";
        Roll without = base;
        chosen = allOf (without, 0);
        const auto nowhere = made ? edition::applyToNotes (without, chosen, sounds, { { "seed", 3.0 } }, context) : edition::Outcome();
        ok = ok && nowhere.changed == 0 && nowhere.without == 3 && nowhere.inWords (0) == "3 notes have no sounds to draw from" && maket::writeBachRollText (without) == maket::writeBachRollText (base);
        checkRow (ok, "\"Sounds by Chance\": 24 notes of a voice that offers clbat, pizz, pizz cl and pizzBartok each get one of those names in slot 1, by chance; all four come, and "
                      "one may come twice in a row. The same seed gives the same row again, another seed another row. With \"never the same sound twice in a row\" no two neighbours "
                      "are alike. With names typed (\"pizz cl, clbat\") only those are drawn, in any voice, and a name of two words is written and read back whole in the bach file. "
                      "A locked note keeps its slot; notes of a voice that offers no sounds, with nothing typed, are left alone, and it is said");
    }

    // --- Kept between uses ---
    {
        const auto file = work.getChildFile ("edition of the test, 9c.json");
        file.deleteFile();
        edition::Memory memory (file);
        memory.load();
        const auto& sounds = command ("sound.random");
        bool ok = memory.textsOf (sounds).at ("sounds").isEmpty();
        memory.setText (sounds, "sounds", "  clbat, pizz cl ");
        memory.setValues (sounds, { { "seed", 41.0 }, { "repeats", 1.0 } });
        memory.setValues (command ("notes.vary"), { { "onsets", 35.5 }, { "velocities", 8.0 } });
        memory.setValues (command ("curve.reverseValues"), { { "bends", 1.0 } });
        ok = ok && memory.save().wasOk();
        edition::Memory again (file);
        ok = ok && again.load().wasOk() && again.textsOf (sounds).at ("sounds") == "clbat, pizz cl" && near (again.valuesOf (sounds).at ("seed"), 41.0)
             && near (again.valuesOf (sounds).at ("repeats"), 1.0) && near (again.valuesOf (command ("notes.vary")).at ("onsets"), 35.5)
             && near (again.valuesOf (command ("notes.vary")).at ("velocities"), 8.0) && near (again.valuesOf (command ("curve.reverseValues")).at ("bends"), 1.0)
             && again.textsOf (command ("notes.vary")).empty();
        // A file of stage 9b (no words, no "bends") is read as before.
        file.replaceWithText ("{ \"last\": \"curve.rotateValues\", \"settings\": { \"curve.rotateValues\": { \"steps\": 3 } } }");
        edition::Memory older (file);
        ok = ok && older.load().wasOk() && older.last == "curve.rotateValues" && near (older.valuesOf (command ("curve.rotateValues")).at ("steps"), 3.0)
             && near (older.valuesOf (command ("curve.rotateValues")).at ("bends"), 0.0) && older.textsOf (sounds).at ("sounds").isEmpty();
        file.deleteFile();
        checkRow (ok, "The list of sounds typed for \"Sounds by Chance\" is kept in `edition.json` with the numbers, and read back the same after a restart, as are the amounts of "
                      "\"Vary by Chance\" and the choice for the bends. A file written by stage 9b is read as before: the bends stay with their lines until chosen otherwise");
    }

    // --- A project to try the commands in ---
    {
        const auto out = temp.getChildFile ("written by Maket").getChildFile ("Edition test of 9c by Maket");
        out.deleteRecursively();
        bool ok = made && out.createDirectory().wasOk();
        const auto tryFolder = out.getChildFile ("Edition project of 9c by Maket");
        maket::Project tryIn;
        juce::String tryId;
        Roll tryRoll;
        juce::StringArray said;
        ok = ok && maket::Project::create (tryFolder, 48000.0, 442.0, tryIn).wasOk()
             && tryIn.newRoll ("Edition test of 9c", { { "line", "G" }, { "sounds", "G" } }, VoiceEngine::synth, tryId).wasOk()
             && tryIn.loadRoll (tryId, tryRoll, said).wasOk();
        if (ok)
        {
            // "line": the three notes of the checks, a chord of two lengths, and a locked note. "sounds": 24 short notes.
            tryRoll.voices[0].chords = roll.voices[0].chords;
            tryRoll.markers = roll.markers;
            const auto low = maket::edit::insertChord (tryRoll, 0, 3500.0, 5700.0, 500.0, 90);
            maket::Note upper = noteOf (tryRoll, low);
            upper.cents = 6500.0;
            upper.duration = 1000.0;
            tryRoll.voices[(size_t) low.voice].chords[(size_t) low.chord].notes.push_back (upper);
            const auto lockedOne = maket::edit::insertChord (tryRoll, 0, 5000.0, 7200.0, 500.0, 90);
            noteOf (tryRoll, lockedOne).flags |= maket::flagLocked;
            for (int i = 0; i < 24; ++i) maket::edit::insertChord (tryRoll, 1, i * 250.0, 6000.0 + (i % 5) * 200.0, 200.0, 90);
            ok = tryIn.saveRoll (tryId, tryRoll).wasOk();
            maket::Project reopened;
            Roll tryBack;
            ok = ok && maket::Project::open (tryFolder, reopened, said).wasOk() && reopened.loadRoll (tryId, tryBack, said).wasOk() && tryBack.numNotes() == 3 + 2 + 1 + 24
                 && tryBack.markers.size() == 3 && sameGlide (tryBack.voices[0].chords[1].notes[0].breakpoints, noteOf (roll, b).breakpoints);
        }
        checkRow (ok, "Left to try the commands in, in `Temp/written by Maket/Edition test of 9c by Maket`: the project `Edition project of 9c by Maket` with the snippet "
                      "\"Edition test of 9c\". Its voice \"line\" has the three notes of these checks (C5 at 0 ms; D5 at 1 s with a glide; E5 at 2.5 s with a curve in slot 2), "
                      "a chord of a short and a long note at 3.5 s, a locked note at 5 s, and markers at 0.2, 1.8 and 2.9 s; its voice \"sounds\" has 24 short notes for "
                      "\"Sounds by Chance\", on Maket's own synth, which offers its ten sounds");
    }

    folder.deleteRecursively();
    line();
}

// --- Stage 9d.1 ----------------------------------------------------------------------------

void testEditionTime (const juce::File& work)
{
    line ("## 46. Edition: time and pitch by an amount, and a new seed with Apply (stage 9d.1)");
    line();
    line ("Five commands under the heading \"Time and pitch\" change the selected notes by an amount that is typed: stretched in time, moved in time, transposed, "
          "shifted in frequency, rotated in time. They follow the cage functions of the patch (`cage.timestretch`, `cage.offset`, `cage.transp`, `cage.freqshift`, `cage.rot`), "
          "on the selected notes where the patch takes the whole roll. And a command that uses chance can be applied with a new seed in one go (Joost, 16 Dec 2026).");
    line();
    line ("| Check | Result |");
    line ("|---|---|");

    // The three notes of section 45: C5 at 0 ms (500 long), D5 at 1000 (1000 long, with a glide), E5 at 2500 (500 long, with a curve in slot 2).
    const auto folder = work.getChildFile ("Edition project of 9d");
    folder.deleteRecursively();
    maket::Project project;
    juce::String id;
    Roll roll;
    juce::StringArray remarks;
    const bool made = maket::Project::create (folder, 48000.0, 442.0, project).wasOk()
                      && project.newRoll ("notes", { { "line", "G" } }, VoiceEngine::synth, id).wasOk()
                      && project.loadRoll (id, roll, remarks).wasOk();
    maket::NoteRef a, b, c;
    const Row curveOfC { { 0.0, 0.0, 0.0 }, { 100.0, 1.0, 0.5 }, { 500.0, 0.25, 0.0 } };
    if (made)
    {
        a = maket::edit::insertChord (roll, 0, 0.0, 6000.0, 500.0, 90);
        b = maket::edit::insertChord (roll, 0, 1000.0, 6200.0, 1000.0, 80);
        c = maket::edit::insertChord (roll, 0, 2500.0, 6400.0, 500.0, 70);
        noteOf (roll, b).breakpoints = { glidePoint (0.0, 0.0, 0.0), glidePoint (0.25, 200.0, 0.5), glidePoint (1.0, -100.0, -0.3) };
        maket::curves::setPoints (noteOf (roll, c), 2, curveOfC);
    }
    const auto original = made ? maket::writeBachRollText (roll) : juce::String();
    auto run = [made] (Roll& r, std::set<maket::NoteRef> chosen, const char* commandId, const edition::Values& values, const edition::NotesContext& context = {})
    {
        return made ? edition::applyToNotes (r, chosen, command (commandId), values, context) : edition::Outcome();
    };

    // --- The table ---
    {
        juce::StringArray groups, byChance;
        int inGroup = 0;
        int counted = 0;
        for (const auto& one : edition::commands())
        {
            if (juce::String (one.group) == "Along Curve B" || juce::String (one.id) == "notes.agogics" || ofStage9e (one.id) || ofStage9f (one.id)) continue;      // (stages 9d.2 and 9e have their own sections)
            ++counted;
            groups.addIfNotAlreadyThere (one.group);
            if (juce::String (one.group) == "Time and pitch") { ++inGroup; if (one.acts != edition::Command::onNotes) inGroup = -100; }
            if (edition::usesChance (one)) byChance.add (one.id);
        }
        bool ok = counted == 27 && inGroup == 5
                  && groups == juce::StringArray { "A curve in a slot", "Two curves", "From slot to slot", "Notes", "Time and pitch", "Sounds" }
                  && byChance == juce::StringArray { "curve.shuffleValues", "curve.shuffleSpacing", "notes.vary", "sound.random" };
        ok = ok && edition::inWords (command ("notes.stretch"), {}) == "to 100 %"
             && edition::inWords (command ("notes.stretch"), { { "percent", 150.0 } }) == "to 150 %"
             && edition::inWords (command ("notes.stretch"), { { "how", 1.0 }, { "length", 3000.0 } }) == "to a length of 3000 ms"
             && edition::inWords (command ("notes.move"), { { "by", -250.0 } }) == "by -250 ms"
             && edition::inWords (command ("notes.transpose"), { { "by", 350.0 } }) == "by 350 cents"
             && edition::inWords (command ("notes.freqShift"), { { "by", 100.0 } }) == "by 100 Hz"
             && edition::inWords (command ("notes.rotate"), { { "by", 500.0 } }) == "by 500 ms, within the span of the selected notes";
        const auto held = edition::complete (command ("notes.stretch"), { { "percent", 0.0 }, { "length", -5.0 } });
        ok = ok && near (held.at ("percent"), 1.0) && near (held.at ("length"), 0.0)
             && near (edition::complete (command ("notes.freqShift"), { { "by", -1.0e6 } }).at ("by"), -20000.0)
             && near (edition::complete (command ("notes.transpose"), { { "by", -350.5 } }).at ("by"), -350.5);
        checkRow (ok, "With this stage, twenty-seven commands under six headings: \"Time and pitch\" is new, with five commands on notes. Their amounts may be negative (earlier, lower), "
                      "and a menu item reads \"to 150 %\", \"to a length of 3000 ms\", \"by -250 ms\", \"by 350 cents\", \"by 100 Hz\". Four commands use chance and have a seed: "
                      "Shuffle the Values, Shuffle the Spacing, Vary by Chance and Sounds by Chance");
    }

    // --- Stretched ---
    {
        bool ok = made;
        Roll twice = roll;
        const auto outcome = run (twice, allOf (twice, 0), "notes.stretch", { { "percent", 200.0 } });
        ok = ok && outcome.changed == 3 && lineOf (twice, 0) == "0.0 6000.0 1000.0 90 | 2000.0 6200.0 2000.0 80 | 5000.0 6400.0 1000.0 70";
        if (ok)
        {
            // What a note holds stretches with it: the glide's points keep their places along the note, the curve reaches its new end.
            const auto& glide = twice.voices[0].chords[1].notes[0];
            const auto stretched = maket::curves::pointsOf (twice.voices[0].chords[2].notes[0], 2);
            ok = sameGlide (glide.breakpoints, noteOf (roll, b).breakpoints) && stretched.size() == 3 && near (stretched[1].x, 200.0, 1.0e-6) && near (stretched[2].x, 1000.0, 1.0e-6)
                 && near (stretched[1].y, 1.0) && near (stretched[1].slope, 0.5);
        }
        // Back to half: as it was, to the letter. And 100 % changes nothing.
        run (twice, allOf (twice, 0), "notes.stretch", { { "percent", 50.0 } });
        Roll same = roll;
        const auto nothing = run (same, allOf (same, 0), "notes.stretch", {});
        ok = ok && maket::writeBachRollText (twice) == original && nothing.changed == 0 && nothing.same == 3 && maket::writeBachRollText (same) == original;
        // To a length: the three notes span 3000 ms, so 1500 ms is half.
        Roll toLength = roll;
        run (toLength, allOf (toLength, 0), "notes.stretch", { { "how", 1.0 }, { "length", 1500.0 } });
        ok = ok && lineOf (toLength, 0) == "0.0 6000.0 250.0 90 | 500.0 6200.0 500.0 80 | 1250.0 6400.0 250.0 70";
        // Two of the three: from the start of the first of them; the other stays.
        Roll part = roll;
        const auto two = run (part, { b, c }, "notes.stretch", { { "percent", 50.0 } });
        Roll zero = roll;
        const auto none = run (zero, allOf (zero, 0), "notes.stretch", { { "how", 1.0 }, { "length", 0.0 } });
        ok = ok && two.changed == 2 && lineOf (part, 0) == "0.0 6000.0 500.0 90 | 1000.0 6200.0 500.0 80 | 1750.0 6400.0 250.0 70"
             && none.changed == 0 && none.inWords (0).contains ("type a length first") && maket::writeBachRollText (zero) == original;
        checkRow (ok, "\"Stretch in Time\": to 200 % the notes at 0, 1000 and 2500 ms begin at 0, 2000 and 5000 ms and are twice as long; a glide keeps its shape along its note, "
                      "and a curve in a slot reaches the note's new end. Back to 50 % the roll is as it was, to the letter; 100 % changes nothing. \"To a length\" of 1500 ms "
                      "squeezes the three notes, which span 3000 ms, to half. With two of the three selected they stretch from the start of the first of them, and the third stays");
    }

    // --- Moved ---
    {
        bool ok = made;
        Roll later = roll;
        const auto outcome = run (later, allOf (later, 0), "notes.move", { { "by", 250.0 } });
        ok = ok && outcome.changed == 3 && lineOf (later, 0) == "250.0 6000.0 500.0 90 | 1250.0 6200.0 1000.0 80 | 2750.0 6400.0 500.0 70";
        run (later, allOf (later, 0), "notes.move", { { "by", -250.0 } });
        ok = ok && maket::writeBachRollText (later) == original;
        // Before the start of the roll nothing can begin: the first stops there and the others keep their distances.
        Roll early = roll;
        const auto stopped = run (early, { b, c }, "notes.move", { { "by", -5000.0 } });
        ok = ok && stopped.changed == 2 && stopped.inWords (0).contains ("stopped at the start of the roll")
             && lineOf (early, 0) == "0.0 6000.0 500.0 90 | 0.0 6200.0 1000.0 80 | 1500.0 6400.0 500.0 70";
        // One note of a chord: it leaves the chord.
        Roll chordRoll = roll;
        if (made)
        {
            maket::Note upper = noteOf (chordRoll, a);
            upper.cents = 6700.0;
            chordRoll.voices[0].chords[0].notes.push_back (upper);
        }
        const auto one = run (chordRoll, { { 0, 0, 1 } }, "notes.move", { { "by", 300.0 } });
        ok = ok && one.changed == 1 && chordRoll.voices[0].chords.size() == 4
             && lineOf (chordRoll, 0) == "0.0 6000.0 500.0 90 | 300.0 6700.0 500.0 90 | 1000.0 6200.0 1000.0 80 | 2500.0 6400.0 500.0 70";
        checkRow (ok, "\"Move in Time\": by 250 ms every selected note begins 250 ms later, by -250 ms earlier again, and the roll is as it was. A move to before the start of the roll "
                      "stops with the first note at 0, the others keeping their distances, and the notice says so. One note of a chord, moved alone, leaves the chord");
    }

    // --- Transposed ---
    {
        bool ok = made;
        Roll up = roll;
        const auto outcome = run (up, allOf (up, 0), "notes.transpose", { { "by", 350.0 } });
        ok = ok && outcome.changed == 3 && lineOf (up, 0) == "0.0 6350.0 500.0 90 | 1000.0 6550.0 1000.0 80 | 2500.0 6750.0 500.0 70"
             && sameGlide (noteOf (up, b).breakpoints, noteOf (roll, b).breakpoints);
        run (up, allOf (up, 0), "notes.transpose", { { "by", -350.0 } });
        Roll same = roll;
        const auto nothing = run (same, allOf (same, 0), "notes.transpose", {});
        Roll edge = roll;
        const auto atEdge = run (edge, { a }, "notes.transpose", { { "by", 14000.0 } });
        ok = ok && maket::writeBachRollText (up) == original && nothing.changed == 0 && nothing.same == 3
             && atEdge.changed == 1 && near (noteOf (edge, a).cents, 14400.0) && atEdge.inWords (0).contains ("stopped at its edge");
        checkRow (ok, "\"Transpose\": by 350 cents the pitches 6000, 6200 and 6400 become 6350, 6550 and 6750 (three and a half semitones up, an amount no key gives), "
                      "a glide going along as it is; by -350 cents the roll is as it was. 0 changes nothing; a pitch that would leave the range stops at its edge, and the notice says so");
    }

    // --- Shifted in frequency ---
    {
        bool ok = made;
        Roll base = roll;
        if (made)
        {
            base.voices[0].chords.clear();
            const auto low = maket::edit::insertChord (base, 0, 0.0, 5700.0, 500.0, 90);       // A4
            const auto mid = maket::edit::insertChord (base, 0, 1000.0, 6900.0, 500.0, 90);    // A5, with a glide an octave up
            noteOf (base, mid).breakpoints = { glidePoint (0.0, 0.0, 0.0), glidePoint (1.0, 1200.0, 0.0) };
            juce::ignoreUnused (low);
        }
        edition::NotesContext at440, at442;
        at440.standardPitch = 440.0;
        at442.standardPitch = 442.0;
        Roll shifted = base;
        const auto outcome = run (shifted, allOf (shifted, 0), "notes.freqShift", { { "by", 440.0 } }, at440);
        // With A5 at 440 Hz: A4 (220 Hz) + 440 = 660 Hz, a fifth above A5; A5 (440) + 440 = 880 Hz, A6; the glide's end A6 (880) + 440 = 1320 Hz, a fifth above A6.
        const double fifth = 1200.0 * std::log2 (1.5);
        ok = ok && outcome.changed == 2;
        if (ok)
        {
            const auto& lowNote = shifted.voices[0].chords[0].notes[0];
            const auto& midNote = shifted.voices[0].chords[1].notes[0];
            ok = near (lowNote.cents, 6900.0 + fifth, 0.002) && near (midNote.cents, 8100.0, 0.002)
                 && midNote.breakpoints.size() == 2 && near (midNote.breakpoints[0].cents, 0.0) && near (midNote.breakpoints[1].cents, fifth, 0.002);
        }
        // The same shift back: as it was, within a thousandth of a cent or two.
        run (shifted, allOf (shifted, 0), "notes.freqShift", { { "by", -440.0 } }, at440);
        if (ok)
            ok = near (shifted.voices[0].chords[0].notes[0].cents, 5700.0, 0.003) && near (shifted.voices[0].chords[1].notes[0].cents, 6900.0, 0.003)
                 && near (shifted.voices[0].chords[1].notes[0].breakpoints[1].cents, 1200.0, 0.003);
        // A5 is the project's standard pitch: at 442 Hz the same 440 Hz are a little less than an octave for A5.
        Roll other = base;
        run (other, allOf (other, 0), "notes.freqShift", { { "by", 440.0 } }, at442);
        if (ok) ok = near (other.voices[0].chords[1].notes[0].cents, 6900.0 + 1200.0 * std::log2 (882.0 / 442.0), 0.002) && other.voices[0].chords[1].notes[0].cents < 8100.0;
        // Below the range: the pitch stops at its edge.
        Roll down = base;
        const auto stopped = run (down, allOf (down, 0), "notes.freqShift", { { "by", -300.0 } }, at440);
        Roll same = base;
        const auto nothing = run (same, allOf (same, 0), "notes.freqShift", {}, at440);
        ok = ok && stopped.changed == 2 && near (noteOf (down, { 0, 0, 0 }).cents, 0.0) && stopped.inWords (0).contains ("stopped at its edge")
             && near (noteOf (down, { 0, 1, 0 }).cents, 6900.0 + 1200.0 * std::log2 (140.0 / 440.0), 0.002)
             && nothing.changed == 0 && nothing.same == 2;
        checkRow (ok, "\"Shift the Frequencies\": by 440 Hz, with A5 at 440 Hz, A4 (220 Hz) becomes 660 Hz, a fifth above A5, and A5 becomes A6: the octave between them is a fourth now. "
                      "A glide from A5 to A6 goes from A6 to the fifth above it (1320 Hz): every point is shifted. The same shift back gives the pitches as they were, "
                      "within a few thousandths of a cent. A5 is the project's standard pitch: at 442 Hz the same shift takes A5 to 882 Hz, a little under the octave. "
                      "A pitch that would fall below the range stops at its edge; 0 Hz changes nothing");
    }

    // --- Rotated ---
    {
        bool ok = made;
        Roll left = roll;
        const auto outcome = run (left, allOf (left, 0), "notes.rotate", { { "by", 1000.0 } });
        ok = ok && outcome.changed == 3 && lineOf (left, 0) == "0.0 6200.0 1000.0 80 | 1500.0 6400.0 500.0 70 | 2000.0 6000.0 500.0 90";
        // The other way round. A full circle: nothing.
        Roll right = roll;
        run (right, allOf (right, 0), "notes.rotate", { { "by", -1000.0 } });
        Roll circle = roll;
        const auto full = run (circle, allOf (circle, 0), "notes.rotate", { { "by", 3000.0 } });
        ok = ok && lineOf (right, 0) == "500.0 6400.0 500.0 70 | 1000.0 6000.0 500.0 90 | 2000.0 6200.0 1000.0 80"
             && full.changed == 0 && full.same == 3 && maket::writeBachRollText (circle) == original;
        // Two of the three: within their own span (2000 ms), or within the whole roll (3000 ms).
        Roll own = roll, wide = roll;
        run (own, { a, b }, "notes.rotate", { { "by", 500.0 } });
        run (wide, { a, b }, "notes.rotate", { { "by", 500.0 }, { "within", 1.0 } });
        ok = ok && lineOf (own, 0) == "500.0 6200.0 1000.0 80 | 1500.0 6000.0 500.0 90 | 2500.0 6400.0 500.0 70"
             && lineOf (wide, 0) == "500.0 6200.0 1000.0 80 | 2500.0 6000.0 500.0 90 | 2500.0 6400.0 500.0 70";
        checkRow (ok, "\"Rotate in Time\": by 1000 ms, within their span of 3000 ms, the notes at 0, 1000 and 2500 ms begin at 2000, 0 and 1500 ms: each 1000 ms earlier, and the one "
                      "that would begin before the start comes in at the end (cage.rot: a positive amount rotates left). By -1000 ms they go the other way: 1000, 2000 and 500 ms. "
                      "A full circle of 3000 ms changes nothing. With two of the three selected the circle is their own span, or the whole roll when chosen. "
                      "(None of these notes crosses the end of its circle; one that does is cut: section 47)");
    }

    // --- A new seed ---
    {
        const auto file = work.getChildFile ("edition of the test, 9d.json");
        file.deleteFile();
        edition::Memory memory (file);
        memory.load();
        const auto& vary = command ("notes.vary");
        memory.setValues (vary, { { "onsets", 40.0 }, { "seed", 7.0 } });
        std::set<juce::int64> seeds;
        bool ok = true;
        juce::int64 before = 7;
        for (int i = 0; i < 20; ++i)
        {
            const auto seed = memory.newSeed (vary);
            ok = ok && seed >= 1 && seed <= 999999 && seed != before && near (memory.valuesOf (vary).at ("seed"), (double) seed) && near (memory.valuesOf (vary).at ("onsets"), 40.0);
            before = seed;
            seeds.insert (seed);
        }
        ok = ok && seeds.size() >= 19;                                        // (twenty throws out of a million: all different, or as good as)
        // A command without chance has no seed to renew.
        const auto steps = memory.valuesOf (command ("curve.rotateValues"));
        ok = ok && memory.newSeed (command ("curve.rotateValues")) == -1 && memory.valuesOf (command ("curve.rotateValues")) == steps;
        // The new seed is the one that is kept, and the one the result comes from.
        ok = ok && memory.save().wasOk();
        edition::Memory again (file);
        ok = ok && again.load().wasOk() && near (again.valuesOf (vary).at ("seed"), (double) before);
        if (made)
        {
            Roll first = roll, second = roll, third = roll;
            run (first, allOf (first, 0), "notes.vary", again.valuesOf (vary));
            run (second, allOf (second, 0), "notes.vary", again.valuesOf (vary));
            again.newSeed (vary);
            run (third, allOf (third, 0), "notes.vary", again.valuesOf (vary));
            ok = ok && lineOf (first, 0) == lineOf (second, 0) && lineOf (first, 0) != lineOf (roll, 0) && lineOf (third, 0) != lineOf (first, 0);
        }
        else ok = false;
        // Its key: there, with its own chord, and no two defaults clash.
        bool hasKey = false;
        for (const auto& binding : maket::Bindings::all())
            if (juce::String (binding.id) == "edition.againNewSeed") hasKey = juce::String (binding.defaultValue) == "shift+cmd+R";
        maket::Bindings fresh (work.getChildFile ("keys none, 9d.json"));
        ok = ok && hasKey && fresh.load().wasOk() && fresh.allClashes().isEmpty();
        file.deleteFile();
        checkRow (ok, "\"Apply with new seed\" (Joost, 16 Dec 2026): a command that uses chance gets another seed, from 1 to 999999 and never the one it had, its other settings staying; "
                      "then it is applied. The seed is the one that is kept and shown, so the result can be had again with plain Apply: the same seed gives the same notes, "
                      "the next new seed others. A command without chance has no seed to renew. \"Again with a new seed\" has a key of its own, "
                      + juce::String::fromUTF8 ("\xe2\x87\xa7\xe2\x8c\x98R") + ", which clashes with no other");
    }

    folder.deleteRecursively();
    line();
}

// --- Stage 9d.2 ----------------------------------------------------------------------------

void testEditionAlong (const juce::File& work, const juce::File& temp)
{
    line ("## 47. Edition: the rotation that cuts, repetitions faster or slower, and time and pitch along Curve B (stage 9d.2)");
    line();
    line ("\"Rotate in Time\" turns the selected notes round a circle that stays where it is: a note that crosses the end of the circle is cut there, and the rest comes in at the "
          "start as a note of its own (Joost, 16 Dec 2026, with screenshots of the patch's \"rotate\"). \"Repeat, Faster or Slower\" is the patch's \"rubato repetitions\" "
          "(`cage.agogics`). And four commands follow Curve B over the span of the selected notes: velocities, speed, transposition and frequency shift "
          "(the patch's \"apply vel env\", \"apply tempo env\", \"transpose\" and \"frequency shift\", which take their curve from its slot editor).");
    line();
    line ("| Check | Result |");
    line ("|---|---|");

    const auto folder = work.getChildFile ("Edition project of 9d.2");
    folder.deleteRecursively();
    maket::Project project;
    juce::String id;
    Roll roll;
    juce::StringArray remarks;
    const bool made = maket::Project::create (folder, 48000.0, 440.0, project).wasOk()
                      && project.newRoll ("notes", { { "line", "G" }, { "cell", "G" }, { "three", "G" } }, VoiceEngine::synth, id).wasOk()
                      && project.loadRoll (id, roll, remarks).wasOk();
    // "line": the five notes of Joost's screenshots, E5 to B5 from 200 ms on, each 500 ms long, the last 550.
    // "cell": C5 and D5, 250 ms each, from 1000 ms. "three": A5 three times, 1000 ms each, velocity 100.
    if (made)
    {
        const double pitches[] = { 6400.0, 6500.0, 6700.0, 6900.0, 7100.0 };
        for (int i = 0; i < 5; ++i) maket::edit::insertChord (roll, 0, 200.0 + i * 500.0, pitches[i], i == 4 ? 550.0 : 500.0, 100);
        maket::edit::insertChord (roll, 1, 1000.0, 6000.0, 250.0, 90);
        maket::edit::insertChord (roll, 1, 1250.0, 6200.0, 250.0, 90);
        for (int i = 0; i < 3; ++i) maket::edit::insertChord (roll, 2, i * 1000.0, 6900.0, 1000.0, 100);
    }
    auto run = [made] (Roll& r, std::set<maket::NoteRef>& chosen, const char* commandId, const edition::Values& values, const edition::NotesContext& context = {})
    {
        return made ? edition::applyToNotes (r, chosen, command (commandId), values, context) : edition::Outcome();
    };
    const Row ramp { { 0.0, 0.0, 0.0 }, { 1.0, 1.0, 0.0 } };          // Curve B for these checks: a straight line from bottom left to top right
    edition::NotesContext along;
    along.curveB = ramp;
    along.standardPitch = 440.0;

    // --- The table ---
    {
        juce::StringArray groups;
        int alongB = 0, timeAndPitch = 0, counted = 0;
        for (const auto& one : edition::commands())
        {
            if (ofStage9e (one.id) || ofStage9f (one.id)) continue;       // (stages 9e and 9f.1 have their own sections)
            ++counted;
            groups.addIfNotAlreadyThere (one.group);
            if (juce::String (one.group) == "Time and pitch") ++timeAndPitch;
            if (juce::String (one.group) == "Along Curve B") { ++alongB; if (one.needs != edition::Command::curveB || one.acts != edition::Command::onNotes) alongB = -100; }
        }
        bool ok = counted == 32 && alongB == 4 && timeAndPitch == 6
                  && groups == juce::StringArray { "A curve in a slot", "Two curves", "From slot to slot", "Notes", "Time and pitch", "Along Curve B", "Sounds" };
        ok = ok && edition::inWords (command ("notes.agogics"), {}) == "4 times, to 2 times the speed"
             && edition::inWords (command ("notes.agogics"), { { "times", 1.0 }, { "how", 1.0 }, { "length", 3000.0 } }) == "1 time, to a length of 3000 ms"
             && edition::inWords (command ("notes.velocityCurve"), {}) == "from 0 to 2"
             && edition::inWords (command ("notes.speedCurve"), {}) == "from 0.2 to 5"
             && edition::inWords (command ("notes.transposeCurve"), {}) == "from -1200 to 1200 cents"
             && edition::inWords (command ("notes.freqShiftCurve"), { { "low", 0.0 }, { "high", 660.0 } }) == "from 0 to 660 Hz"
             && near (edition::complete (command ("notes.velocityCurve"), { { "low", -3.0 }, { "high", 500.0 } }).at ("low"), 0.0)
             && near (edition::complete (command ("notes.velocityCurve"), { { "low", -3.0 }, { "high", 500.0 } }).at ("high"), 100.0);
        checkRow (ok, "With this stage, thirty-two commands under seven headings. \"Repeat, Faster or Slower\" joins \"Time and pitch\"; the new heading \"Along Curve B\" has four commands on notes, "
                      "each of which needs a Curve B. Their two numbers say what the bottom and the top of Curve B stand for, in the patch's ranges at first: velocities times 0 to 2, "
                      "speed 0.2 to 5, transposition -1200 to 1200 cents, shift -900 to 900 Hz");
    }

    // --- A note cut in two ---
    {
        bool ok = made;
        Roll scratch = roll;
        const auto ref = made ? maket::edit::insertChord (scratch, 0, 5000.0, 6000.0, 1000.0, 80) : maket::NoteRef();
        if (made)
        {
            auto& note = noteOf (scratch, ref);
            note.breakpoints = { glidePoint (0.0, 0.0, 0.0), glidePoint (1.0, 1000.0, 0.0) };            // a straight glide of 1000 cents
            maket::curves::setPoints (note, 2, { { 0.0, 0.0, 0.0 }, { 1000.0, 1.0, 0.0 } });             // a straight curve from bottom to top
            bool changed = false;
            maket::slots::setContent (scratch, { ref }, 1, "text", "bell", changed);
            const auto parts = edition::splitNote (scratch, noteOf (scratch, ref), 250.0);
            const auto headCurve = maket::curves::pointsOf (parts.first, 2), tailCurve = maket::curves::pointsOf (parts.second, 2);
            ok = near (parts.first.duration, 250.0) && near (parts.second.duration, 750.0) && near (parts.first.cents, 6000.0) && near (parts.second.cents, 6250.0)
                 && sameGlide (parts.first.breakpoints, { glidePoint (0.0, 0.0, 0.0), glidePoint (1.0, 250.0, 0.0) })
                 && sameGlide (parts.second.breakpoints, { glidePoint (0.0, 0.0, 0.0), glidePoint (1.0, 750.0, 0.0) })
                 && headCurve.size() == 2 && near (headCurve[1].x, 250.0, 1.0e-6) && near (headCurve[1].y, 0.25, 1.0e-9)
                 && tailCurve.size() == 2 && near (tailCurve[0].x, 0.0, 1.0e-6) && near (tailCurve[0].y, 0.25, 1.0e-9) && near (tailCurve[1].x, 750.0, 1.0e-6) && near (tailCurve[1].y, 1.0)
                 && soundOf (parts.first) == "bell" && soundOf (parts.second) == "bell" && parts.first.velocity == 80 && parts.second.velocity == 80;
            // A point of the glide just at the cut: the first part ends on it, the second begins there.
            note.breakpoints = { glidePoint (0.0, 0.0, 0.0), glidePoint (0.5, 400.0, 0.3), glidePoint (1.0, 0.0, 0.0) };
            const auto atPoint = edition::splitNote (scratch, note, 500.0);
            ok = ok && near (atPoint.second.cents, 6400.0) && sameGlide (atPoint.first.breakpoints, { glidePoint (0.0, 0.0, 0.0), glidePoint (1.0, 400.0, 0.3) })
                 && sameGlide (atPoint.second.breakpoints, { glidePoint (0.0, 0.0, 0.0), glidePoint (1.0, -400.0, 0.0) });
            // A note without a glide or a curve: two plain notes on the same pitch.
            maket::Note plain;
            plain.cents = 6700.0;
            plain.duration = 500.0;
            const auto two = edition::splitNote (scratch, plain, 200.0);
            ok = ok && near (two.first.duration, 200.0) && near (two.second.duration, 300.0) && near (two.second.cents, 6700.0) && two.first.breakpoints.empty() && two.second.breakpoints.empty();
        }
        checkRow (ok, "A note cut in two: one of 1000 ms cut at 250 ms gives a note of 250 and one of 750 ms. A glide is cut where it is: a note that glides 1000 cents up ends "
                      "its first part 250 cents up, and the second part begins on that pitch and glides the other 750. A curve in a slot is cut at the same place, each part "
                      "keeping its piece. The sound named in slot 1 and the velocity go with both parts");
    }

    // --- The rotation that cuts ---
    {
        bool ok = made;
        // Joost's screenshots: the whole roll (2750 ms long, 200 ms of silence before the first note) rotated by 1000 ms, and again.
        Roll whole = roll;
        whole.voices[1].chords.clear();
        whole.voices[2].chords.clear();
        auto chosen = allOf (whole, 0);
        const auto once = run (whole, chosen, "notes.rotate", { { "by", 1000.0 }, { "within", 1.0 } });
        ok = ok && once.changed == 5 && chosen.size() == 6 && once.inWords (0).contains ("1 note was cut at the end of the circle")
             && lineOf (whole, 0) == "0.0 6500.0 200.0 100 | 200.0 6700.0 500.0 100 | 700.0 6900.0 500.0 100 | 1200.0 7100.0 550.0 100 | 1950.0 6400.0 500.0 100 | 2450.0 6500.0 300.0 100";
        run (whole, chosen, "notes.rotate", { { "by", 1000.0 }, { "within", 1.0 } });
        ok = ok && chosen.size() == 7
             && lineOf (whole, 0) == "0.0 6900.0 200.0 100 | 200.0 7100.0 550.0 100 | 950.0 6400.0 500.0 100 | 1450.0 6500.0 300.0 100 | 1750.0 6500.0 200.0 100 | 1950.0 6700.0 500.0 100 | 2450.0 6900.0 300.0 100";
        // Within the span of the selected notes (200 to 2750 ms): the circle begins and ends where it did.
        Roll own = roll;
        chosen = allOf (own, 0);
        const auto legato = run (own, chosen, "notes.rotate", { { "by", 1000.0 } });
        ok = ok && legato.changed == 5 && chosen.size() == 5
             && lineOf (own, 0) == "200.0 6700.0 500.0 100 | 700.0 6900.0 500.0 100 | 1200.0 7100.0 550.0 100 | 1750.0 6400.0 500.0 100 | 2250.0 6500.0 500.0 100";
        Roll cutting = roll;
        chosen = allOf (cutting, 0);
        const auto cut = run (cutting, chosen, "notes.rotate", { { "by", 1200.0 } });
        ok = ok && cut.changed == 5 && chosen.size() == 6
             && lineOf (cutting, 0) == "200.0 6700.0 300.0 100 | 500.0 6900.0 500.0 100 | 1000.0 7100.0 550.0 100 | 1550.0 6400.0 500.0 100 | 2050.0 6500.0 500.0 100 | 2550.0 6700.0 200.0 100";
        // Back by the same amount: every note where it was; the one that was cut stays in its two parts, one after the other.
        run (cutting, chosen, "notes.rotate", { { "by", -1200.0 } });
        ok = ok && chosen.size() == 6
             && lineOf (cutting, 0) == "200.0 6400.0 500.0 100 | 700.0 6500.0 500.0 100 | 1200.0 6700.0 200.0 100 | 1400.0 6700.0 300.0 100 | 1700.0 6900.0 500.0 100 | 2200.0 7100.0 550.0 100";
        // A whole turn changes nothing; the other voices were never touched.
        Roll turn = roll;
        chosen = allOf (turn, 0);
        const auto full = run (turn, chosen, "notes.rotate", { { "by", 2550.0 } });
        ok = ok && full.changed == 0 && full.same == 5 && maket::writeBachRollText (turn) == maket::writeBachRollText (roll) && lineOf (cutting, 1) == lineOf (roll, 1);
        checkRow (ok, "\"Rotate in Time\" as in Joost's screenshots: five notes from 200 ms on, the whole roll (2750 ms) rotated by 1000 ms. The second note, which sounds across "
                      "the cut, comes out in two parts: its last 200 ms at the very start, its first 300 ms at the very end; the 200 ms of silence turn along. Rotated once more, "
                      "the fourth note is cut likewise. Within the span of the selected notes (the standard way) the circle begins at 200 ms and ends at 2750 ms before and after: "
                      "by 1000 ms nothing needs cutting, by 1200 ms the third note is cut in parts of 200 and 300 ms. Back by the same amount every note is where it was, "
                      "the cut note in its two parts one after the other. A whole turn changes nothing");
    }

    // --- Repetitions, faster or slower ---
    {
        bool ok = made;
        Roll faster = roll;
        auto chosen = allOf (faster, 1);
        const auto outcome = run (faster, chosen, "notes.agogics", { { "times", 4.0 }, { "speed", 2.0 } });
        // The cell is 500 ms long; four of them are 2000 ms; a moment t comes at 2000 * log (1 + t / 2000).
        auto at = [] (double t) { return 1000.0 + 2000.0 * std::log1p (t / 2000.0); };
        ok = ok && outcome.changed == 2 && chosen.size() == 8 && faster.voices[1].chords.size() == 8 && outcome.inWords (0).contains ("6 notes made by repeating");
        if (ok)
        {
            const auto& chords = faster.voices[1].chords;
            double gapBefore = 1.0e9;
            for (int k = 0; k < 8; ++k)
            {
                const auto& chord = chords[(size_t) k];
                ok = ok && near (chord.onset, at (k * 250.0), 1.0e-6) && near (chord.notes[0].cents, k % 2 == 0 ? 6000.0 : 6200.0)
                     && near (chord.notes[0].duration, at ((k + 1) * 250.0) - at (k * 250.0), 1.0e-6) && chord.notes[0].duration < gapBefore;
                gapBefore = chord.notes[0].duration;
            }
            ok = ok && near (chords[7].onset + chords[7].notes[0].duration, 1000.0 + 2000.0 * std::log (2.0), 1.0e-6);       // 1386.3 ms for the four
        }
        // Slower: half the speed at the end; and at the same speed: plain repetitions.
        Roll slower = roll, plainRoll = roll, toLength = roll, nothing = roll;
        chosen = allOf (slower, 1);
        run (slower, chosen, "notes.agogics", { { "times", 4.0 }, { "speed", 0.5 } });
        chosen = allOf (plainRoll, 1);
        run (plainRoll, chosen, "notes.agogics", { { "times", 3.0 }, { "speed", 1.0 } });
        if (ok)
        {
            const auto& last = slower.voices[1].chords.back();
            ok = slower.voices[1].chords.size() == 8 && near (last.onset + last.notes[0].duration, 1000.0 + 2000.0 * std::log (0.5) / -0.5, 1.0e-6)     // 2772.6 ms
                 && lineOf (plainRoll, 1) == "1000.0 6000.0 250.0 90 | 1250.0 6200.0 250.0 90 | 1500.0 6000.0 250.0 90 | 1750.0 6200.0 250.0 90 | 2000.0 6000.0 250.0 90 | 2250.0 6200.0 250.0 90";
        }
        // To a length of the whole: the speed at the end is worked out (cage needs Lambert's W for it; here it is found by halving).
        chosen = allOf (toLength, 1);
        const auto byLength = run (toLength, chosen, "notes.agogics", { { "times", 4.0 }, { "how", 1.0 }, { "length", 2000.0 * std::log (2.0) } });
        chosen = allOf (nothing, 1);
        const auto none = run (nothing, chosen, "notes.agogics", { { "times", 1.0 }, { "speed", 1.0 } });
        ok = ok && near (edition::endingSpeedFor (4, 500.0, 2000.0 * std::log (2.0)), 2.0, 1.0e-6) && near (edition::endingSpeedFor (4, 500.0, 2000.0), 1.0, 1.0e-6)
             && near (edition::endingSpeedFor (4, 500.0, 2000.0 * std::log (0.5) / -0.5), 0.5, 1.0e-6)
             && byLength.inWords (0).contains ("the speed at the end is 2 times") && lineOf (toLength, 1) == lineOf (faster, 1)
             && none.changed == 0 && none.same == 2 && maket::writeBachRollText (nothing) == maket::writeBachRollText (roll);
        checkRow (ok, "\"Repeat, Faster or Slower\": a cell of two notes of 250 ms, repeated 4 times to twice the speed at the end, gives eight notes, each shorter than the one "
                      "before, at the moments 2000 * log (1 + t / 2000) that cage.agogics gives; the four cells take 1386 ms where they would take 2000. To half the speed they "
                      "take 2773 ms; at the same speed they are plain repetitions. \"To a length of the whole\" works the end speed out: 1386.3 ms gives a speed of 2 again, "
                      "and the same notes. The first cell stays where it began; once, at speed 1, changes nothing");
    }

    // --- Velocities and pitch along Curve B ---
    {
        bool ok = made;
        // "three": notes at 0, 1000 and 2000 ms, a span of 3000 ms; the line from bottom left to top right says 0, a third and two thirds at their starts.
        Roll loud = roll, narrow = roll, noCurve = roll;
        auto chosen = allOf (loud, 2);
        const auto outcome = run (loud, chosen, "notes.velocityCurve", {}, along);
        chosen = allOf (narrow, 2);
        run (narrow, chosen, "notes.velocityCurve", { { "low", 0.5 }, { "high", 1.25 } }, along);
        chosen = allOf (noCurve, 2);
        const auto without = run (noCurve, chosen, "notes.velocityCurve", {});
        ok = ok && outcome.changed == 3 && lineOf (loud, 2) == "0.0 6900.0 1000.0 1 | 1000.0 6900.0 1000.0 67 | 2000.0 6900.0 1000.0 127"
             && lineOf (narrow, 2) == "0.0 6900.0 1000.0 50 | 1000.0 6900.0 1000.0 75 | 2000.0 6900.0 1000.0 100"
             && without.changed == 0 && without.inWords (0).contains ("no Curve B is kept yet") && maket::writeBachRollText (noCurve) == maket::writeBachRollText (roll);
        Roll higher = roll, shifted = roll;
        chosen = allOf (higher, 2);
        const auto up = run (higher, chosen, "notes.transposeCurve", {}, along);
        chosen = allOf (shifted, 2);
        const auto hz = run (shifted, chosen, "notes.freqShiftCurve", { { "low", 0.0 }, { "high", 660.0 } }, along);
        ok = ok && up.changed == 3 && lineOf (higher, 2) == "0.0 5700.0 1000.0 100 | 1000.0 6500.0 1000.0 100 | 2000.0 7300.0 1000.0 100" && hz.changed == 2 && hz.same == 1;
        if (ok)
        {
            // A5 at 440 Hz: +0, +220 and +440 Hz: A5, the fifth above it (660 Hz), A6 (880 Hz).
            const auto& chords = shifted.voices[2].chords;
            ok = near (chords[0].notes[0].cents, 6900.0) && near (chords[1].notes[0].cents, 6900.0 + 1200.0 * std::log2 (1.5), 0.002) && near (chords[2].notes[0].cents, 8100.0, 0.002);
        }
        checkRow (ok, "Along Curve B (here a straight line from bottom left to top right, over three notes of 1 s at 0, 1 and 2 s): \"Velocities along Curve B\" with the patch's range "
                      "(times 0 to 2) turns velocities of 100 into 1, 67 and 127 (a velocity cannot be 0 or more than 127); from 0.5 to 1.25 into 50, 75 and 100. "
                      "\"Transpose along Curve B\" from -1200 to 1200 cents moves the three A5 by -1200, -400 and +400 cents. \"Shift the Frequencies along Curve B\" from 0 to 660 Hz "
                      "leaves the first, takes the second to 660 Hz and the third to A6. Without a Curve B nothing happens, and the notice says so");
    }

    // --- Speed along Curve B ---
    {
        bool ok = made;
        // A level Curve B at half height, with 1 at the bottom and 3 at the top: twice as fast everywhere.
        edition::NotesContext level = along;
        level.curveB = { { 0.0, 0.5, 0.0 }, { 1.0, 0.5, 0.0 } };
        Roll twice = roll, same = roll, rising = roll;
        auto chosen = allOf (twice, 2);
        const auto outcome = run (twice, chosen, "notes.speedCurve", { { "low", 1.0 }, { "high", 3.0 } }, level);
        chosen = allOf (same, 2);
        const auto none = run (same, chosen, "notes.speedCurve", { { "low", 1.0 }, { "high", 1.0 } }, along);
        ok = ok && outcome.changed == 3 && lineOf (twice, 2) == "0.0 6900.0 500.0 100 | 500.0 6900.0 500.0 100 | 1000.0 6900.0 500.0 100"
             && none.changed == 0 && none.same == 3 && maket::writeBachRollText (same) == maket::writeBachRollText (roll);
        // The speed rising evenly from 1 to 3 over the 3000 ms: a moment x comes at 1500 * log (1 + x / 1500).
        chosen = allOf (rising, 2);
        run (rising, chosen, "notes.speedCurve", { { "low", 1.0 }, { "high", 3.0 } }, along);
        if (ok)
        {
            const auto& chords = rising.voices[2].chords;
            auto at = [] (double x) { return 1500.0 * std::log1p (x / 1500.0); };
            ok = chords.size() == 3;
            for (int k = 0; ok && k < 3; ++k)
                ok = near (chords[(size_t) k].onset, at (k * 1000.0), 0.01) && near (chords[(size_t) k].notes[0].duration, at ((k + 1) * 1000.0) - at (k * 1000.0), 0.01);
            ok = ok && near (chords[2].onset + chords[2].notes[0].duration, 1500.0 * std::log (3.0), 0.01);        // 1647.9 ms in the place of 3000
        }
        // A curve in a slot of a warped note is stretched with it.
        Roll withCurve = roll;
        if (made) maket::curves::setPoints (withCurve.voices[2].chords[0].notes[0], 2, { { 0.0, 0.0, 0.0 }, { 1000.0, 1.0, 0.0 } });
        chosen = allOf (withCurve, 2);
        run (withCurve, chosen, "notes.speedCurve", { { "low", 1.0 }, { "high", 3.0 } }, level);
        if (ok)
        {
            const auto points = maket::curves::pointsOf (withCurve.voices[2].chords[0].notes[0], 2);
            ok = points.size() == 2 && near (points[1].x, 500.0, 1.0e-6);
        }
        checkRow (ok, "\"Speed along Curve B\" (the patch's tempo envelope, cage.timewarp with the curve as the speed): a level curve that says 2 makes everything twice as fast, "
                      "the notes at 0, 1000 and 2000 ms beginning at 0, 500 and 1000 ms and half as long, a curve in a slot stretched with its note. A speed of 1 everywhere changes "
                      "nothing. A speed rising evenly from 1 to 3 puts a moment x at 1500 * log (1 + x / 1500), within a hundredth of a ms: the three seconds take 1648 ms, "
                      "each note shorter than the one before");
    }

    // --- A project to try the commands in ---
    {
        const auto out = temp.getChildFile ("written by Maket").getChildFile ("Edition test of 9d by Maket");
        out.deleteRecursively();
        bool ok = made && out.createDirectory().wasOk();
        const auto tryFolder = out.getChildFile ("Edition project of 9d by Maket");
        maket::Project tryIn;
        juce::String tryId;
        Roll tryRoll;
        juce::StringArray said;
        ok = ok && maket::Project::create (tryFolder, 48000.0, 442.0, tryIn).wasOk()
             && tryIn.newRoll ("Edition test of 9d", { { "line", "G" }, { "cell", "G" }, { "three", "G" }, { "curve", "G" } }, VoiceEngine::synth, tryId).wasOk()
             && tryIn.loadRoll (tryId, tryRoll, said).wasOk();
        if (ok)
        {
            for (int v = 0; v < 3; ++v) tryRoll.voices[(size_t) v].chords = roll.voices[(size_t) v].chords;
            // "curve": one long, soft note whose slot 2 holds a straight line from bottom to top, to keep as Curve B.
            const auto ref = maket::edit::insertChord (tryRoll, 3, 0.0, 4800.0, 3000.0, 30);
            maket::curves::setPoints (noteOf (tryRoll, ref), 2, { { 0.0, 0.0, 0.0 }, { 3000.0, 1.0, 0.0 } });
            ok = tryIn.saveRoll (tryId, tryRoll).wasOk();
            maket::Project reopened;
            Roll tryBack;
            ok = ok && maket::Project::open (tryFolder, reopened, said).wasOk() && reopened.loadRoll (tryId, tryBack, said).wasOk() && tryBack.numNotes() == 5 + 2 + 3 + 1
                 && maket::curves::pointsOf (tryBack.voices[3].chords[0].notes[0], 2).size() == 2;
        }
        checkRow (ok, "Left to try the commands in, in `Temp/written by Maket/Edition test of 9d by Maket`: the project `Edition project of 9d by Maket` with the snippet "
                      "\"Edition test of 9d\". Voice \"line\": the five notes of the screenshots (E5, F5, G5, A5, B5 from 0.2 s on, half a second each). Voice \"cell\": C5 and D5, "
                      "a quarter of a second each, from 1 s. Voice \"three\": A5 three times, a second each. Voice \"curve\": one long low note whose slot 2 holds a straight "
                      "line from bottom to top, to keep as Curve B");
    }

    folder.deleteRecursively();
    line();
}

// --- Stage 9e ------------------------------------------------------------------------------

void testEditionTools (const juce::File& work, const juce::File& temp)
{
    line ("## 48. Edition: notes cut in pieces, chords to single notes, Trajet's curve tools, Curve B over the notes (stage 9e)");
    line();
    line ("What was still missing of bach's messages, by Joost's word of 17 Dec 2026: \"slice\" and \"chords to single notes\" (glissando, merge and select by condition are not needed). "
          "Trajet's tools for curves: smooth, and its three generators (LFO, random, formula) as commands that draw a curve into a slot; the formula language is Trajet's own code, "
          "copied. And the patch's \"apply mod-env selection\": Curve B laid over the selected notes, every note getting its piece.");
    line();
    line ("| Check | Result |");
    line ("|---|---|");

    const Row curve = testCurve();
    maket::curves::Frame frame;
    frame.isCurve = true;
    frame.xLow = 0.0;
    frame.xHigh = 1000.0;
    auto valueOn = [] (const Row& row, double x) { return maket::curves::valueAt (row, x); };

    // --- The table ---
    {
        int inCurves = 0, inNotes = 0, draws = 0;
        juce::StringArray byChance;
        for (const auto& one : edition::commands())
        {
            if (ofStage9f (one.id)) continue;       // (stage 9f.1 has its own section)
            if (juce::String (one.group) == "A curve in a slot") ++inCurves;
            if (juce::String (one.group) == "Notes") ++inNotes;
            if (one.acts == edition::Command::drawsCurve) ++draws;
            if (edition::usesChance (one)) byChance.add (one.id);
        }
        bool ok = edition::commands().size() == 40 && inCurves == 16 && inNotes == 6 && draws == 4
                  && command ("pair.spread").needs == edition::Command::curveB && command ("pair.spread").acts == edition::Command::drawsCurve
                  && byChance == juce::StringArray { "curve.shuffleValues", "curve.shuffleSpacing", "curve.chance", "notes.vary", "sound.random" };
        const edition::Texts typed { { "formula", "0.5 + 0.5*sin(2*pi*4*t)*(1-t)" } };
        ok = ok && edition::inWords (command ("curve.smooth"), { { "times", 3.0 } }) == "3 times"
             && edition::inWords (command ("curve.wave"), {}) == "a sine, 2 a second"
             && edition::inWords (command ("curve.wave"), { { "shape", 1.0 }, { "rate", 0.5 }, { "phase", 0.25 }, { "low", 0.25 }, { "high", 0.75 } }) == "a triangle, 0.5 a second, beginning 25 % into its cycle, between 25 % and 75 %"
             && edition::inWords (command ("curve.chance"), {}) == "in steps, 4 a second, seed 1"
             && edition::inWords (command ("curve.formula"), {}, nullptr, &typed) == "0.5 + 0.5*sin(2*pi*4*t)*(1-t)"
             && edition::inWords (command ("pair.spread"), {}).isEmpty()
             && edition::inWords (command ("notes.slice"), {}) == "at the playhead"
             && edition::inWords (command ("notes.slice"), { { "how", 1.0 }, { "at", 1250.0 } }) == "at 1250 ms"
             && edition::inWords (command ("notes.slice"), { { "how", 2.0 }, { "parts", 4.0 } }) == "into 4 equal parts"
             && edition::inWords (command ("notes.slice"), { { "how", 3.0 } }) == "every 250 ms"
             && near (edition::complete (command ("curve.wave"), { { "rate", 0.0 } }).at ("rate"), 0.001);
        checkRow (ok, "Thirty-nine commands. \"A curve in a slot\" has four more: Smooth the Curve, and three that draw a curve whether the note held one or not (a wave, chance, a formula). "
                      "\"Two curves\" has \"Curve B over the Notes\", which draws too. \"Notes\" has \"Cut the Notes\" and \"Chords to Single Notes\". "
                      "\"Draw by Chance\" has a seed, and so the second Apply with a new seed");
    }

    // --- Smoothed ---
    {
        const auto once = edition::smoothed (curve);
        bool ok = sameNumbers (xs (once), xs (curve)) && sameNumbers (slopes (once), slopes (curve)) && near (once.front().y, curve.front().y) && near (once.back().y, curve.back().y);
        for (size_t i = 1; i + 1 < curve.size(); ++i) ok = ok && near (once[i].y, 0.25 * curve[i - 1].y + 0.5 * curve[i].y + 0.25 * curve[i + 1].y);
        // Many times over: every value lies between its neighbours, as on a line that hangs between the two ends.
        const auto often = edition::smoothed (curve, 64);
        for (size_t i = 1; i + 1 < often.size(); ++i) ok = ok && near (often[i].y, 0.5 * (often[i - 1].y + often[i + 1].y), 0.002);
        ok = ok && same (edition::applyTo (command ("curve.smooth"), {}, curve, frame), once) && same (edition::applyTo (command ("curve.smooth"), { { "times", 64.0 } }, curve, frame), often)
             && same (edition::smoothed ({ { 0.0, 0.0, 0.0 }, { 10.0, 1.0, 0.0 } }), { { 0.0, 0.0, 0.0 }, { 10.0, 1.0, 0.0 } });
        checkRow (ok, "\"Smooth the Curve\" (Trajet's smooth): every value between the two ends becomes a quarter of each neighbour and half of itself; the ends, the times and the bends stay. "
                      "Done 64 times over, every value lies midway between its neighbours. A curve of two points has nothing to smooth");
    }

    // --- A wave ---
    {
        bool ok = same (edition::waveRow (1, 1.0, 0.0, 2000.0), { { 0.0, 0.0, 0.0 }, { 500.0, 1.0, 0.0 }, { 1000.0, 0.0, 0.0 }, { 1500.0, 1.0, 0.0 }, { 2000.0, 0.0, 0.0 } }, 1.0e-6)
                  && same (edition::waveRow (2, 1.0, 0.0, 1000.0), { { 0.0, 1.0, 0.0 }, { 500.0, 1.0, 0.0 }, { 500.0, 0.0, 0.0 }, { 1000.0, 0.0, 0.0 } }, 1.0e-6)
                  && same (edition::waveRow (3, 2.0, 0.0, 1000.0), { { 0.0, 0.0, 0.0 }, { 500.0, 1.0, 0.0 }, { 500.0, 0.0, 0.0 }, { 1000.0, 1.0, 0.0 } }, 1.0e-6)
                  && same (edition::waveRow (4, 2.0, 0.0, 1000.0), { { 0.0, 1.0, 0.0 }, { 500.0, 0.0, 0.0 }, { 500.0, 1.0, 0.0 }, { 1000.0, 0.0, 0.0 } }, 1.0e-6)
                  && same (edition::waveRow (1, 1.0, 0.25, 1000.0), { { 0.0, 0.5, 0.0 }, { 250.0, 1.0, 0.0 }, { 750.0, 0.0, 0.0 }, { 1000.0, 0.5, 0.0 } }, 1.0e-6)
                  && same (edition::waveRow (3, 0.5, 0.0, 1000.0), { { 0.0, 0.0, 0.0 }, { 1000.0, 0.5, 0.0 } }, 1.0e-6);       // half a cycle of a slow saw: a ramp to the middle
        // The sine: drawn finely and thinned; never further than 0.4 % of the range from the true wave.
        const auto sine = edition::waveRow (0, 1.0, 0.0, 1000.0);
        ok = ok && sine.size() > 8 && sine.size() < 80 && near (sine.front().y, 0.0, 1.0e-9) && near (sine.back().x, 1000.0, 1.0e-6);
        for (int i = 0; i <= 200; ++i)
        {
            const double x = 5.0 * i;
            ok = ok && near (valueOn (sine, x), 0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * x / 1000.0), 0.004);
        }
        checkRow (ok, "\"Draw a Wave\" (Trajet's LFO): a triangle of 1 cycle a second over 2 s is five points, bottom, top, bottom, top, bottom; a square and the two saws have a jump "
                      "(two points at one time) where the shape jumps; a quarter of a cycle in, the triangle begins half-way up. These straight shapes are exact. "
                      "The sine begins at the bottom, is drawn finely and thinned to a few dozen points, and stays within 0.4 % of the range of the true wave");
    }

    // --- Chance ---
    {
        const auto steps = edition::chanceRow (0, 4.0, 7, 1000.0);
        bool ok = steps.size() == 8;
        if (ok)
            for (int k = 0; k < 4; ++k)
                ok = ok && near (steps[(size_t) (2 * k)].x, 250.0 * k, 1.0e-6) && near (steps[(size_t) (2 * k + 1)].x, 250.0 * (k + 1), 1.0e-6)
                     && near (steps[(size_t) (2 * k)].y, steps[(size_t) (2 * k + 1)].y) && steps[(size_t) (2 * k)].y >= 0.0 && steps[(size_t) (2 * k)].y <= 1.0;
        const auto rounded = edition::chanceRow (1, 4.0, 7, 1000.0), drift = edition::chanceRow (2, 4.0, 7, 1000.0);
        // Rounded into each other: the same values as the steps, reached at the steps' starts.
        if (ok)
            for (int k = 0; k < 4; ++k) ok = ok && near (valueOn (rounded, 250.0 * k), steps[(size_t) (2 * k)].y, 0.004);
        ok = ok && same (edition::chanceRow (0, 4.0, 7, 1000.0), steps) && ! same (edition::chanceRow (0, 4.0, 8, 1000.0), steps)
             && same (edition::chanceRow (2, 4.0, 7, 1000.0), drift) && ! same (edition::chanceRow (2, 4.0, 8, 1000.0), drift) && drift.size() >= 2;
        for (const auto& p : drift) ok = ok && p.y >= 0.0 && p.y <= 1.0 && p.x >= 0.0 && p.x <= 1000.0 + 1.0e-6;
        // A length that is no whole number of steps: the last step is cut at the note's end.
        const auto cutShort = edition::chanceRow (0, 4.0, 7, 600.0);
        ok = ok && cutShort.size() == 6 && near (cutShort.back().x, 600.0, 1.0e-6);
        checkRow (ok, "\"Draw by Chance\" (Trajet's random): in steps, 4 values a second over 1 s are four values, each held for 250 ms, with a jump to the next; "
                      "\"rounded into each other\" passes through the same four values; \"a slow drift\" wanders between bottom and top. The same seed gives the same curve, "
                      "another seed another. A last step that does not fit is cut at the note's end");
    }

    // --- A formula ---
    {
        juce::String error;
        const auto ramp = edition::formulaRow ("t", 2000.0, error);
        bool ok = error.isEmpty() && same (ramp, { { 0.0, 0.0, 0.0 }, { 2000.0, 1.0, 0.0 } }, 1.0e-6);
        const auto seconds = edition::formulaRow ("s", 500.0, error);
        ok = ok && error.isEmpty() && same (seconds, { { 0.0, 0.0, 0.0 }, { 500.0, 0.5, 0.0 } }, 1.0e-6);
        const auto dying = edition::formulaRow ("0.5 + 0.5*sin(2*pi*4*t)*(1-t)", 1000.0, error);
        ok = ok && error.isEmpty() && dying.size() > 8;
        for (int i = 0; i <= 100; ++i)
        {
            const double t = i / 100.0;
            ok = ok && near (valueOn (dying, 1000.0 * t), 0.5 + 0.5 * std::sin (juce::MathConstants<double>::twoPi * 4.0 * t) * (1.0 - t), 0.006);
        }
        // What a formula gives is kept between bottom and top; one that cannot be read gives nothing, and says why.
        const auto over = edition::formulaRow ("3*t - 1", 1000.0, error);
        ok = ok && error.isEmpty() && near (valueOn (over, 0.0), 0.0) && near (valueOn (over, 1000.0), 1.0) && near (valueOn (over, 500.0), 0.5, 0.004);
        const auto wrong = edition::formulaRow ("sin(", 1000.0, error);
        ok = ok && wrong.empty() && error.isNotEmpty();
        const auto none = edition::formulaRow ("  ", 1000.0, error);
        ok = ok && none.empty() && error.isNotEmpty();
        checkRow (ok, "\"Draw a Formula\" (Trajet's formula language, its own code): `t` is a straight line from bottom to top over the note; `s` reaches a half after half a second; "
                      "`0.5 + 0.5*sin(2*pi*4*t)*(1-t)`, four cycles that die away, is followed within 0.6 % of the range. What a formula gives is kept between bottom and top. "
                      "A formula that cannot be read draws nothing and says what is wrong");
    }

    // --- On the notes of a roll ---
    const auto folder = work.getChildFile ("Edition project of 9e");
    folder.deleteRecursively();
    maket::Project project;
    juce::String id;
    Roll roll;
    juce::StringArray remarks;
    const bool made = maket::Project::create (folder, 48000.0, 442.0, project).wasOk()
                      && project.newRoll ("notes", { { "three", "G" }, { "chords", "G" } }, VoiceEngine::synth, id).wasOk()
                      && project.loadRoll (id, roll, remarks).wasOk();
    // "three": A5 at 0, 1000 and 2000 ms, a second each. "chords": a chord of three notes at 0 ms (two of 1000 ms, one of 500), a single note at 1500.
    if (made)
    {
        for (int i = 0; i < 3; ++i) maket::edit::insertChord (roll, 0, i * 1000.0, 6900.0, 1000.0, 100);
        const auto low = maket::edit::insertChord (roll, 1, 0.0, 6000.0, 1000.0, 90);
        for (double cents : { 6400.0, 6700.0 })
        {
            maket::Note more = noteOf (roll, low);
            more.cents = cents;
            if (cents > 6500.0) more.duration = 500.0;
            roll.voices[1].chords[0].notes.push_back (more);
        }
        maket::edit::insertChord (roll, 1, 1500.0, 7200.0, 500.0, 90);
    }
    const auto original = made ? maket::writeBachRollText (roll) : juce::String();

    {
        bool ok = made;
        const int slot = 2;         // (the synth's amplitude: a curve from 0 to 1, its times in ms)
        const edition::Values triangle { { "shape", 1.0 }, { "rate", 1.0 }, { "low", 0.25 }, { "high", 0.75 } };
        Roll drawn = roll;
        if (made) noteOf (drawn, { 0, 2, 0 }).flags |= maket::flagLocked;
        const auto notes = allOf (drawn, 0);
        const auto outcome = made ? edition::apply (drawn, notes, slot, command ("curve.wave"), triangle) : edition::Outcome();
        ok = ok && outcome.changed == 2 && outcome.locked == 1 && outcome.without == 0
             && same (maket::curves::pointsOf (noteOf (drawn, { 0, 0, 0 }), slot), { { 0.0, 0.25, 0.0 }, { 500.0, 0.75, 0.0 }, { 1000.0, 0.25, 0.0 } }, 1.0e-6)
             && same (maket::curves::pointsOf (noteOf (drawn, { 0, 1, 0 }), slot), { { 0.0, 0.25, 0.0 }, { 500.0, 0.75, 0.0 }, { 1000.0, 0.25, 0.0 } }, 1.0e-6)
             && maket::curves::pointsOf (noteOf (drawn, { 0, 2, 0 }), slot).empty();
        // Once more: nothing changes. Another wave takes the place of the first.
        const auto again = made ? edition::apply (drawn, notes, slot, command ("curve.wave"), triangle) : edition::Outcome();
        const auto square = made ? edition::apply (drawn, notes, slot, command ("curve.wave"), { { "shape", 2.0 }, { "rate", 1.0 } }) : edition::Outcome();
        ok = ok && again.changed == 0 && again.same == 2 && square.changed == 2
             && same (maket::curves::pointsOf (noteOf (drawn, { 0, 0, 0 }), slot), { { 0.0, 1.0, 0.0 }, { 500.0, 1.0, 0.0 }, { 500.0, 0.0, 0.0 }, { 1000.0, 0.0, 0.0 } }, 1.0e-6);
        // Chance: every note its own values from the one seed. A formula from the words kept beside the numbers.
        Roll byChance = roll;
        const auto all = allOf (byChance, 0);
        const auto thrown = made ? edition::apply (byChance, all, slot, command ("curve.chance"), { { "seed", 5.0 } }) : edition::Outcome();
        ok = ok && thrown.changed == 3 && ! same (maket::curves::pointsOf (noteOf (byChance, { 0, 0, 0 }), slot), maket::curves::pointsOf (noteOf (byChance, { 0, 1, 0 }), slot))
             && same (maket::curves::pointsOf (noteOf (byChance, { 0, 0, 0 }), slot), edition::chanceRow (0, 4.0, 5, 1000.0), 1.0e-6);
        edition::Extra words;
        words.texts["formula"] = "t";
        Roll byFormula = roll;
        const auto written = made ? edition::apply (byFormula, all, slot, command ("curve.formula"), {}, words) : edition::Outcome();
        words.texts["formula"] = "sin(";
        const auto wrong = made ? edition::apply (byFormula, all, slot, command ("curve.formula"), {}, words) : edition::Outcome();
        ok = ok && written.changed == 3 && same (maket::curves::pointsOf (noteOf (byFormula, { 0, 1, 0 }), slot), { { 0.0, 0.0, 0.0 }, { 1000.0, 1.0, 0.0 } }, 1.0e-6)
             && wrong.changed == 0 && wrong.inWords (slot).contains ("the formula is not right");
        // A slot that holds no curves (slot 1, the sound's name) is left alone.
        Roll other = roll;
        const auto notHere = made ? edition::apply (other, all, 1, command ("curve.wave"), triangle) : edition::Outcome();
        ok = ok && notHere.changed == 0 && notHere.inWords (1).contains ("slot 1 holds no curves") && maket::writeBachRollText (other) == original;
        checkRow (ok, "The three commands that draw, on notes that held no curve: a triangle of 1 cycle a second between 25 % and 75 % gives every selected note of 1 s the points "
                      "25 %, 75 %, 25 % at 0, 500 and 1000 ms in the slot; a locked note is left alone. Applied once more nothing changes; another wave takes the place of the first. "
                      "By chance every note gets its own values from the one seed. A formula comes from the words kept beside the numbers; one that cannot be read changes nothing, "
                      "and the notice says so. A slot that holds no curves is left alone");
    }

    // --- Curve B over the notes ---
    {
        bool ok = made;
        const Row hill { { 0.0, 0.0, 0.0 }, { 0.5, 1.0, 0.0 }, { 1.0, 0.0, 0.0 } };          // Curve B: up to the top at the middle, and down again
        ok = ok && same (edition::pieceOf (hill, 0.0, 1.0), hill) && same (edition::pieceOf (hill, 0.25, 0.75), { { 0.0, 0.5, 0.0 }, { 0.5, 1.0, 0.0 }, { 1.0, 0.5, 0.0 } })
             && same (edition::pieceOf (hill, 0.0, 0.25), { { 0.0, 0.0, 0.0 }, { 1.0, 0.5, 0.0 } }) && edition::pieceOf ({}, 0.0, 1.0).empty();
        edition::Extra extra;
        extra.curveB = hill;
        Roll spread = roll;
        const auto notes = allOf (spread, 0);
        const auto outcome = made ? edition::apply (spread, notes, 2, command ("pair.spread"), {}, extra) : edition::Outcome();
        // Three notes of 1 s over 3 s: thirds of the hill. The middle note holds the top.
        const double third = 2.0 / 3.0;
        ok = ok && outcome.changed == 3
             && same (maket::curves::pointsOf (noteOf (spread, { 0, 0, 0 }), 2), { { 0.0, 0.0, 0.0 }, { 1000.0, third, 0.0 } }, 1.0e-6)
             && same (maket::curves::pointsOf (noteOf (spread, { 0, 1, 0 }), 2), { { 0.0, third, 0.0 }, { 500.0, 1.0, 0.0 }, { 1000.0, third, 0.0 } }, 1.0e-6)
             && same (maket::curves::pointsOf (noteOf (spread, { 0, 2, 0 }), 2), { { 0.0, third, 0.0 }, { 1000.0, 0.0, 0.0 } }, 1.0e-6);
        // Two of the three: the hill lies over those two alone. Without a Curve B nothing happens.
        Roll two = roll;
        const std::set<maket::NoteRef> last { { 0, 1, 0 }, { 0, 2, 0 } };
        const auto over = made ? edition::apply (two, last, 2, command ("pair.spread"), {}, extra) : edition::Outcome();
        Roll none = roll;
        const auto without = made ? edition::apply (none, notes, 2, command ("pair.spread"), {}) : edition::Outcome();
        ok = ok && over.changed == 2 && maket::curves::pointsOf (noteOf (two, { 0, 0, 0 }), 2).empty()
             && same (maket::curves::pointsOf (noteOf (two, { 0, 1, 0 }), 2), { { 0.0, 0.0, 0.0 }, { 1000.0, 1.0, 0.0 } }, 1.0e-6)
             && same (maket::curves::pointsOf (noteOf (two, { 0, 2, 0 }), 2), { { 0.0, 1.0, 0.0 }, { 1000.0, 0.0, 0.0 } }, 1.0e-6)
             && without.changed == 0 && maket::writeBachRollText (none) == original;
        checkRow (ok, "\"Curve B over the Notes\" (the patch's \"apply mod-env selection\"): Curve B, here a hill with its top in the middle, is laid over three notes of 1 s from the first "
                      "start to the last end, and every note gets its third of it in the slot: the first rises to two thirds, the middle one goes over the top, the last falls back. "
                      "With two notes selected the hill lies over those two. The piece of a curve between two places is cut with a point at each end");
    }

    // --- Cut in pieces ---
    {
        bool ok = made;
        edition::NotesContext context;
        context.playhead = 1250.0;
        auto run = [made] (Roll& r, std::set<maket::NoteRef>& chosen, const char* commandId, const edition::Values& values, const edition::NotesContext& with = {})
        {
            return made ? edition::applyToNotes (r, chosen, command (commandId), values, with) : edition::Outcome();
        };
        // At the playhead (1250 ms): of the three A5 only the second sounds there.
        Roll atHead = roll;
        auto chosen = allOf (atHead, 0);
        const auto outcome = run (atHead, chosen, "notes.slice", {}, context);
        ok = ok && outcome.changed == 1 && outcome.same == 2 && chosen.size() == 4 && outcome.inWords (0).contains ("cut in 2 pieces")
             && lineOf (atHead, 0) == "0.0 6900.0 1000.0 100 | 1000.0 6900.0 250.0 100 | 1250.0 6900.0 750.0 100 | 2000.0 6900.0 1000.0 100";
        // At a typed time outside every note: nothing, and it is said. Just at a note's start: nothing to cut.
        Roll nowhere = roll;
        chosen = allOf (nowhere, 0);
        const auto none = run (nowhere, chosen, "notes.slice", { { "how", 1.0 }, { "at", 5000.0 } });
        Roll atStart = roll;
        chosen = allOf (atStart, 0);
        const auto edge = run (atStart, chosen, "notes.slice", { { "how", 1.0 }, { "at", 1000.0 } });
        ok = ok && none.changed == 0 && none.inWords (0).contains ("lies inside none of the selected notes") && edge.changed == 0 && maket::writeBachRollText (atStart) == original;
        // Into equal parts; and every 300 ms, on a grid from the first selected start, so that the cuts fall together.
        Roll quarters = roll;
        chosen = { { 0, 0, 0 } };
        run (quarters, chosen, "notes.slice", { { "how", 2.0 }, { "parts", 4.0 } });
        Roll grid = roll;
        chosen = { { 0, 0, 0 }, { 0, 1, 0 } };
        const auto onGrid = run (grid, chosen, "notes.slice", { { "how", 3.0 }, { "every", 300.0 } });
        ok = ok && chosen.size() == 8 && onGrid.changed == 2
             && lineOf (quarters, 0).startsWith ("0.0 6900.0 250.0 100 | 250.0 6900.0 250.0 100 | 500.0 6900.0 250.0 100 | 750.0 6900.0 250.0 100 | 1000.0 6900.0 1000.0 100")
             && lineOf (grid, 0) == "0.0 6900.0 300.0 100 | 300.0 6900.0 300.0 100 | 600.0 6900.0 300.0 100 | 900.0 6900.0 100.0 100 | 1000.0 6900.0 200.0 100 | 1200.0 6900.0 300.0 100 | "
                                    "1500.0 6900.0 300.0 100 | 1800.0 6900.0 200.0 100 | 2000.0 6900.0 1000.0 100";
        // A chord: its notes are cut together and stay chords; the short one, which ends at the cut, is not cut.
        Roll chordRoll = roll;
        chosen = allOf (chordRoll, 1);
        const auto chord = run (chordRoll, chosen, "notes.slice", { { "how", 1.0 }, { "at", 500.0 } });
        ok = ok && chord.changed == 2 && chord.same == 2 && chordRoll.voices[1].chords.size() == 3 && chordRoll.voices[1].chords[0].notes.size() == 3
             && chordRoll.voices[1].chords[1].notes.size() == 2 && near (chordRoll.voices[1].chords[1].onset, 500.0)
             && lineOf (chordRoll, 1) == "0.0 6000.0 500.0 90 | 0.0 6400.0 500.0 90 | 0.0 6700.0 500.0 90 | 500.0 6000.0 500.0 90 | 500.0 6400.0 500.0 90 | 1500.0 7200.0 500.0 90";
        // A glide and a curve are cut with their note (section 47 has the numbers).
        Roll gliding = roll;
        if (made)
        {
            auto& note = noteOf (gliding, { 0, 0, 0 });
            note.breakpoints = { glidePoint (0.0, 0.0, 0.0), glidePoint (1.0, 1000.0, 0.0) };
            maket::curves::setPoints (note, 2, { { 0.0, 0.0, 0.0 }, { 1000.0, 1.0, 0.0 } });
        }
        chosen = { { 0, 0, 0 } };
        run (gliding, chosen, "notes.slice", { { "how", 2.0 }, { "parts", 2.0 } });
        if (ok)
        {
            const auto& second = gliding.voices[0].chords[1].notes[0];
            const auto piece = maket::curves::pointsOf (second, 2);
            ok = near (second.cents, 7400.0) && sameGlide (second.breakpoints, { glidePoint (0.0, 0.0, 0.0), glidePoint (1.0, 500.0, 0.0) })
                 && piece.size() == 2 && near (piece[0].y, 0.5, 1.0e-9) && near (piece[1].x, 500.0, 1.0e-6) && near (piece[1].y, 1.0);
        }
        checkRow (ok, "\"Cut the Notes\" (bach's slice, with more ways to say where): at the playhead, the one note that sounds there becomes two, and the others stay; at a time "
                      "outside every note, or just at a note's start, nothing is cut, and the notice says so. Into 4 equal parts a note of 1 s becomes four of 250 ms. "
                      "Every 300 ms, on a grid from the first selected start, two notes of 1 s are cut at 300, 600, 900, 1200, 1500 and 1800 ms. The notes of a chord are cut together "
                      "and stay chords. A glide and a curve in a slot are cut with their note, the second piece beginning on the pitch the glide had reached");
    }

    // --- Chords to single notes ---
    {
        bool ok = made;
        Roll apart = roll;
        auto chosen = allOf (apart, 1);
        const auto outcome = made ? edition::applyToNotes (apart, chosen, command ("notes.explode"), {}) : edition::Outcome();
        ok = ok && outcome.changed == 3 && outcome.same == 1 && chosen.size() == 4 && apart.voices[1].chords.size() == 4 && apart.numNotes() == roll.numNotes();
        if (ok)
        {
            const auto& chords = apart.voices[1].chords;
            for (int k = 0; k < 3; ++k) ok = ok && chords[(size_t) k].notes.size() == 1 && near (chords[(size_t) k].onset, 0.0);
            ok = ok && lineOf (apart, 1) == lineOf (roll, 1) && lineOf (apart, 0) == lineOf (roll, 0);         // every note where it was, as long and as loud as it was
        }
        // One note of the chord selected: it alone leaves; the other two stay a chord.
        Roll one = roll;
        chosen = { { 1, 0, 2 } };
        const auto single = made ? edition::applyToNotes (one, chosen, command ("notes.explode"), {}) : edition::Outcome();
        ok = ok && single.changed == 1 && one.voices[1].chords.size() == 3 && one.voices[1].chords[0].notes.size() == 2 && one.voices[1].chords[1].notes.size() == 1
             && near (one.voices[1].chords[1].notes[0].cents, 6700.0) && chosen.size() == 1 && chosen.count ({ 1, 1, 0 }) == 1;
        // Once more on what is single already: nothing changes.
        chosen = allOf (apart, 1);
        const auto again = made ? edition::applyToNotes (apart, chosen, command ("notes.explode"), {}) : edition::Outcome();
        ok = ok && again.changed == 0 && again.same == 4;
        checkRow (ok, "\"Chords to Single Notes\" (bach's explodechords): a chord of three notes becomes three chords of one note at the same time, every note as it was; "
                      "a note that stood alone stays as it is. With one note of the chord selected that note alone leaves, and the other two stay a chord. Done once more nothing changes");
    }

    // --- Kept between uses; a project to try the commands in ---
    {
        const auto file = work.getChildFile ("edition of the test, 9e.json");
        file.deleteFile();
        edition::Memory memory (file);
        memory.load();
        const auto& formula = command ("curve.formula");
        bool ok = memory.textsOf (formula).at ("formula").isEmpty();
        memory.setText (formula, "formula", " 0.5 + 0.5*sin(2*pi*4*t)*(1-t) ");
        memory.setValues (formula, { { "low", 0.25 } });
        memory.setValues (command ("curve.wave"), { { "shape", 3.0 }, { "rate", 0.5 } });
        ok = ok && memory.save().wasOk();
        edition::Memory again (file);
        ok = ok && again.load().wasOk() && again.textsOf (formula).at ("formula") == "0.5 + 0.5*sin(2*pi*4*t)*(1-t)" && near (again.valuesOf (formula).at ("low"), 0.25)
             && near (again.valuesOf (command ("curve.wave")).at ("shape"), 3.0) && near (again.valuesOf (command ("curve.wave")).at ("rate"), 0.5);
        file.deleteFile();

        const auto out = temp.getChildFile ("written by Maket").getChildFile ("Edition test of 9e by Maket");
        out.deleteRecursively();
        ok = ok && made && out.createDirectory().wasOk();
        const auto tryFolder = out.getChildFile ("Edition project of 9e by Maket");
        maket::Project tryIn;
        juce::String tryId;
        Roll tryRoll;
        juce::StringArray said;
        ok = ok && maket::Project::create (tryFolder, 48000.0, 442.0, tryIn).wasOk()
             && tryIn.newRoll ("Edition test of 9e", { { "three", "G" }, { "chords", "G" }, { "long", "G" }, { "curve", "G" } }, VoiceEngine::synth, tryId).wasOk()
             && tryIn.loadRoll (tryId, tryRoll, said).wasOk();
        if (ok)
        {
            for (int v = 0; v < 2; ++v) tryRoll.voices[(size_t) v].chords = roll.voices[(size_t) v].chords;
            maket::edit::insertChord (tryRoll, 2, 0.0, 5500.0, 4000.0, 80);                        // "long": one note of 4 s, to draw waves into
            const auto ref = maket::edit::insertChord (tryRoll, 3, 0.0, 4800.0, 3000.0, 30);       // "curve": a hill in slot 2, to keep as Curve B
            maket::curves::setPoints (noteOf (tryRoll, ref), 2, { { 0.0, 0.0, 0.0 }, { 1500.0, 1.0, 0.0 }, { 3000.0, 0.0, 0.0 } });
            ok = tryIn.saveRoll (tryId, tryRoll).wasOk();
            maket::Project reopened;
            Roll tryBack;
            ok = ok && maket::Project::open (tryFolder, reopened, said).wasOk() && reopened.loadRoll (tryId, tryBack, said).wasOk() && tryBack.numNotes() == 3 + 4 + 1 + 1
                 && tryBack.voices[1].chords[0].notes.size() == 3 && maket::curves::pointsOf (tryBack.voices[3].chords[0].notes[0], 2).size() == 3;
        }
        checkRow (ok, "A formula typed for \"Draw a Formula\" is kept in `edition.json` as it was typed, with the numbers, and read back after a restart. Left to try the commands in, "
                      "in `Temp/written by Maket/Edition test of 9e by Maket`: the project `Edition project of 9e by Maket` with the snippet \"Edition test of 9e\". Voice \"three\": A5 three "
                      "times, a second each. Voice \"chords\": a chord of C5, E5 and G5 (the G5 half as long) and a single C6. Voice \"long\": one note of 4 s to draw curves into. "
                      "Voice \"curve\": a long low note whose slot 2 holds a hill, to keep as Curve B");
    }

    folder.deleteRecursively();
    line();
}
