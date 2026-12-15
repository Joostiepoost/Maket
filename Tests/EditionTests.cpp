// EditionTests.cpp — stage 9a: the frame of the Edition commands, and the first commands on a curve in a slot.
//
// What each command does to a row of points is checked on one curve with uneven spacing, distinct values and bent
// lines, so that no two commands can be mistaken for each other. Whether a command gives what its module in ScAst
// gives can only be seen beside ScAst: the test leaves that curve as a bach.roll text file for ScAst, with Maket's
// own results beside it, in Temp/written by Maket/Edition test of 9a by Maket.

#include "TestReport.h"
#include "../Source/Formats/BachRoll.h"
#include "../Source/Model/Bindings.h"
#include "../Source/Model/CurveEdit.h"
#include "../Source/Model/Edition.h"
#include "../Source/Model/Project.h"
#include "../Source/Model/RollEdit.h"
#include "../Source/Model/RollExport.h"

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
        checkRow (whole && edition::commands().size() == 7 && own && given && edition::find ("curve.nothing") == nullptr,
                  "Seven commands stand in one table, each with a name, a heading, the ScAst module it comes from and its settings. Each has an entry under Keys and mouse "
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
        const auto stays = edition::scale (flat, 0.0, 1.0, wasFlat);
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
            const auto found = settings.find (c.id);
            const auto result = edition::applyTo (c, found != settings.end() ? found->second : edition::Values(), curve, frame);
            text << c.label << (juce::String (c.module).isNotEmpty() ? " (ScAst: " + juce::String (c.module) + ")" : juce::String (" (no module of ScAst)")) << ":\n    " << asScAst (result) << "\n\n";
        }
        const auto results = out.getChildFile ("Maket's results on the test curve.txt");
        ok = ok && results.replaceWithText (text) && results.loadFileAsString().contains ("REV_Y") && results.loadFileAsString().contains ("(0 ms, 64.00, 0.00)");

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
    line ("**What these checks do not show:** whether each command gives what its module gives in ScAst. \"Reverse the Values\" follows Joost's own script; "
          "the others follow what the modules' names and their common skeleton say (one of time, value or bend is changed, the others are put back as they were). "
          "The test beside ScAst, with the files above, settles it.");
    line();
}
