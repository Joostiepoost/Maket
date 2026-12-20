// ShelfTests.cpp — stage 10d: the file a bach.shelf writes and reads.
//
// The shelves these checks read are written out here in the form bach's own code gives a shelf (shelf.c and
// llll_store_in_dictionary: a Max dictionary as JSON, the names first, each list as Max atoms in chunks of 4096,
// a real number as a marker and the two halves of its 64 bits). Joost's own shelves are not in the repository; when
// one lies in Temp/from Joost the last row reads it. Whether a bach.shelf in Max reads what Maket writes is tried
// by hand: a file is left in Temp/written by Maket for that.

#include "TestReport.h"
#include "../Source/Formats/BachRoll.h"
#include "../Source/Formats/BachShelf.h"
#include "../Source/Formats/LlllText.h"
#include "../Source/Formats/RollFiles.h"
#include "../Source/Model/CurveEdit.h"
#include "../Source/Model/Project.h"
#include "../Source/Model/RollEdit.h"
#include "../Source/Model/RollExport.h"
#include "../Source/Model/SlotPlan.h"
#include "../Source/Model/VoiceEdit.h"

#include <cmath>

using namespace testreport;
using maket::Llll;
using maket::Roll;
namespace sh = maket::shelf;

namespace
{
    Roll rollWith (const juce::StringArray& names)
    {
        Roll roll;
        maket::HeaderEntry table;
        table.name = "slotinfo";
        roll.header.push_back (std::move (table));
        roll.slotInfo = maket::slots::Plan().slotInfo();
        for (const auto& name : names)
        {
            maket::Voice voice;
            voice.name = name;
            voice.clef = "G";
            voice.midiChannel = maket::slots::channelOf (maket::playing::VoiceEngine::synth);
            roll.voices.push_back (std::move (voice));
        }
        maket::voices::syncHeader (roll);
        return roll;
    }

    void put (Roll& roll, int voice, double onset, double cents, double duration, int velocity = 100)
    {
        maket::edit::insertChord (roll, voice, onset, cents, duration, velocity);
    }

    /** A roll with what a shelf has to carry: two voices, a microtone, a glide, a curve, a name in slot 1. */
    Roll phrase (double firstCents, int notes = 4)
    {
        auto roll = rollWith ({ "flute", "viola" });
        for (int i = 0; i < notes; ++i) put (roll, 0, 500.0 * i, firstCents + 150.0 * i, 400.0, 60 + 10 * (i % 5));
        put (roll, 1, 0.0, 5350.0, 2000.0, 80);
        auto& held = roll.voices[1].chords[0].notes[0];
        held.breakpoints = { { 0.0, 0.0, 0.0, false, 0 }, { 1.0, 250.0, 0.0, false, 0 } };
        const auto frame = maket::curves::frameOf (roll, 2, held.duration);
        maket::curves::setPoints (held, 2, { { frame.fromMs (0.0, held.duration), frame.yLow, 0.0 }, { frame.fromMs (1000.0, held.duration), frame.yHigh, 0.3 },
                                              { frame.fromMs (held.duration, held.duration), frame.yLow, 0.0 } });
        return roll;
    }

    juce::String asText (const Roll& roll)      { return maket::writeBachRollText (roll); }

    /** A shelf as Max writes it, by hand: two rolls, a score and a plain list. */
    juce::String shelfByHand()
    {
        return "{\n"
               "\t\"_x_x_x_x_keys_x_x_x_x_\" : [ \"opening\", \"a score\", \"second phrase\", \"numbers\" ],\n"
               "\t\"opening_0000000000\" : [ \"roll\", \"[\", \"slotinfo\", \"[\", 1, \"[\", \"name\", \"gain (dB)\", \"]\", \"[\", \"type\", \"text\", \"]\", \"]\", \"]\", "
               "\"[\", \"clefs\", \"G\", \"]\", \"[\", \"voicenames\", \"flute\", \"]\", \"[\", \"midichannels\", 5, \"]\", "
               "\"[\", \"[\", \"_x_x_x_x_bach_float64_x_x_x_x_\", 0, 1071644672, \"[\", \"_x_x_x_x_bach_float64_x_x_x_x_\", 0, 1085776384, "
               "\"_x_x_x_x_bach_float64_x_x_x_x_\", 0, 1071644672, 100, \"[\", \"slots\", \"[\", 1, \"`1\", \"]\", \"]\", 0, \"]\", 0, \"]\", "
               "\"[\", \"_x_x_x_x_bach_float64_x_x_x_x_\", 0, 1085227008, \"[\", \"C5\", 250, 64, 0, \"]\", 0, \"]\", 0, \"]\" ],\n"
               "\t\"opening_count\" : [ 1 ],\n"
               "\t\"a score_0000000000\" : [ \"score\", \"[\", \"clefs\", \"G\", \"]\", \"[\", \"[\", \"[\", \"[\", 4, 4, \"]\", \"[\", \"[\", \"1/4\", 60, \"]\", \"]\", \"]\", \"]\", \"]\" ],\n"
               "\t\"a score_count\" : [ 1 ],\n"
               "\t\"second phrase_0000000000\" : [ \"roll\", \"[\", \"clefs\", \"F\", \"]\", \"[\", \"[\", 0, \"[\", 4800, 1000, 90, 0, \"]\", 0, \"]\", 0, \"]\" ],\n"
               "\t\"second phrase_count\" : 1,\n"
               "\t\"numbers_0000000000\" : [ 1, 2, \"[\", 3, \"1/4\", \"]\" ],\n"
               "\t\"numbers_count\" : [ 1 ]\n"
               "}\n";
    }
}

void testShelf (const juce::File& work, const juce::File& temp)
{
    line ("## 54. The bach shelf (stage 10d)");
    line();
    line ("A shelf file is read into the library, each roll on it a note snippet, and note snippets are written as a shelf for a `bach.shelf` in Max. "
          "The shelves read here are written out in the checks in the form bach's own code gives one. Whether Max reads what Maket writes is tried by hand.");
    line();
    line ("| Check | Passed |");
    line ("|---|---|");

    // --- Reading ---
    {
        std::vector<sh::Item> items;
        const auto read = sh::readText (shelfByHand(), items);
        juce::StringArray names;
        for (const auto& item : items) names.add (item.name);
        checkRow (read.wasOk() && names.joinIntoString ("|") == "opening|a score|second phrase|numbers",
                  "A shelf as Max writes it (a dictionary as JSON, the names first, each list under `name_0000000000` with `name_count`): four names, in the shelf's own order, a name with a space among them");

        Roll first;
        juce::StringArray remarks;
        const bool ok = items.size() == 4 && maket::readBachRoll (items[0].content, first, remarks).wasOk() && first.voices.size() == 1 && first.voices[0].chords.size() == 2;
        const auto* note = ok ? &first.voices[0].chords[0].notes[0] : nullptr;
        checkRow (ok && std::abs (first.voices[0].chords[0].onset - 0.5) < 1.0e-12 && std::abs (note->cents - 6050.0) < 1.0e-12 && std::abs (note->duration - 0.5) < 1.0e-12
                      && std::abs (first.voices[0].chords[1].onset - 4000.0) < 1.0e-12,
                  "A real number stands in the file as a marker and the two halves of its 64 bits (low half first): 6050.0, 0.5 and 4000.0 come back to the last bit");
        const auto& second = ok ? first.voices[0].chords[1].notes[0] : maket::Note();
        checkRow (ok && std::abs (second.cents - 6000.0) < 1.0e-9 && first.voices[0].name == "flute" && first.slotInfo.size() >= 1 && first.slotInfo[0].name == "gain (dB)",
                  "A pitch name is a pitch (`C5` is 6000 cents), a text with a space and brackets is one symbol (`gain (dB)`), the header's names and clefs are read as from a text file");

        Llll list;
        const juce::var atoms (juce::Array<juce::var> { "`1", "`C5", "C5", "1/4", "nil", "null", "[1", "2]", "a b, c", 7, juce::String::fromUTF8 ("\xcb\x87\xcb\x87\xcb\x87\xcb\x87_float64_\xcb\x87\xcb\x87\xcb\x87\xcb\x87"), 0, (juce::int64) 3218079744LL, "`[x]" });
        const bool made = sh::contentOf (atoms, list).wasOk() && list.size() == 10;
        checkRow (made && list[0].isSymbol ("1") && list[1].isSymbol ("C5") && list[2].kind == Llll::Kind::pitch && list[3].kind == Llll::Kind::rational && list[3].num == 1 && list[3].den == 4
                      && list[4].isList() && list[4].size() == 0 && list[5].isList() && list[5].size() == 2 && list[5][0].num == 1 && list[5][1].num == 2
                      && list[6].isSymbol ("a b, c") && list[7].num == 7 && std::abs (list[8].value + 0.25) < 1.0e-15 && list[9].isSymbol ("[x]"),
                  "The atoms by bach's rules: a backtick makes a symbol of what follows (`` `1 ``, `` `C5 ``, `` `[x] ``), `1/4` is a fraction, `nil` an empty list and `null` nothing, "
                  "a bracket inside an atom opens or closes a list (`[1` `2]`), a text with a space is one symbol, and the marker of bach's older versions is read alike (-0.25)");

        Llll bad;
        const auto closes = sh::contentOf (juce::var (juce::Array<juce::var> { 1, "]" }), bad);
        juce::Array<juce::var> neverClosed;          // (not in braces: a text and a count in braces would be taken for a pointer and a length)
        neverClosed.add ("[");
        neverClosed.add (1);
        const auto opens = sh::contentOf (juce::var (neverClosed), bad);
        std::vector<sh::Item> none;
        const auto noNames = sh::readText ("{ \"some\" : [ 1, 2 ], \"other\" : \"text\" }", none);
        const auto noJson = sh::readText ("roll [ slotinfo ]", none);
        const auto cut = sh::readText ("{ \"_x_x_x_x_keys_x_x_x_x_\" : [ \"a\" ], \"a_0000000000\" : [ 1, 2", none);
        checkRow (closes.failed() && opens.failed() && noNames.failed() && noNames.getErrorMessage().contains ("not written by a bach.shelf") && noJson.failed() && cut.failed(),
                  "Refused, each with a sentence: a list that is closed and was never opened, one that is never closed, a JSON file without the shelf's list of names, a text that is no JSON, a file that is cut off");
    }

    // --- Writing ---
    {
        Llll content;
        const bool read = maket::readLlllText ("roll [ a 1 0.5 [ 1/4 C5 ] ] `7 `nil \"two words\" `[b] \"(dB) gain\"", content).wasOk();
        const auto atoms = sh::atomsOf (content);
        juce::StringArray shown;
        if (const auto* all = atoms.getArray()) for (const auto& a : *all) shown.add (a.isString() ? "\"" + a.toString() + "\"" : a.toString());
        checkRow (read && shown.joinIntoString (" ") == "\"roll\" \"[\" \"a\" 1 \"_x_x_x_x_bach_float64_x_x_x_x_\" 0 1071644672 \"[\" \"1/4\" \"C5\" \"]\" \"]\" \"`7\" \"`nil\" \"two words\" \"`[b]\" \"(dB) gain\"",
                  "A list as Max atoms, as bach hands one to a dictionary: brackets as the symbols `[` and `]`, a whole number as it is, a real number as the marker and two whole numbers, "
                  "a fraction and a pitch as symbols, a backtick before a symbol that would read as something else (`7`, `nil`, `[b]`) and none before one with a space (" + shown.joinIntoString (" ").substring (0, 60) + " ...)");

        std::vector<sh::Item> one (1);
        one[0].name = "my phrase";
        maket::readLlllText ("roll [ 6000.0 ]", one[0].content);
        const auto text = sh::writeText (one);
        checkRow (text == "{\n\t\"_x_x_x_x_keys_x_x_x_x_\" : [ \"my phrase\" ],\n\t\"my phrase_0000000000\" : [ \"roll\", \"[\", \"_x_x_x_x_bach_float64_x_x_x_x_\", 0, 1085763584, \"]\" ],\n\t\"my phrase_count\" : [ 1 ]\n}\n",
                  "The file, letter for letter: the names first, then each list on one line under its name and a ten-digit number, then how many such lines it has");

        // More than 4096 atoms: several chunks.
        auto longRoll = rollWith ({ "v" });
        for (int i = 0; i < 700; ++i) put (longRoll, 0, 100.0 * i, 6000.0 + i, 80.0, 90);
        std::vector<sh::Item> items { sh::itemOf ("long", longRoll) };
        const auto count = sh::atomsOf (items[0].content).getArray()->size();
        const auto longText = sh::writeText (items);
        std::vector<sh::Item> back;
        const bool again = sh::readText (longText, back).wasOk() && back.size() == 1;
        checkRow (count > 8192 && longText.contains ("\"long_0000000002\"") && longText.contains ("\"long_count\" : [ " + juce::String ((count + 4095) / 4096) + " ]")
                      && again && Llll::sameContent (back[0].content, items[0].content),
                  "A roll of 700 notes is " + juce::String (count) + " atoms: written 4096 to a line (" + juce::String ((count + 4095) / 4096) + " lines), read back as the same list");

        checkRow (sh::uniqueNames ({ "phrase", "phrase", "", "phrase 2", "phrase" }).joinIntoString ("|") == "phrase|phrase 2|untitled|phrase 2 2|phrase 3",
                  "A shelf has each name once: a second \"phrase\" becomes \"phrase 2\", a snippet without a name \"untitled\"");
    }

    // --- There and back, and what is on a shelf ---
    const auto shelfFile = work.getChildFile ("shelf of the checks.json");
    {
        const auto a = phrase (6000.0), b = phrase (7225.0, 6);
        std::vector<sh::Item> items { sh::itemOf ("opening", a), sh::itemOf ("second phrase", b) };
        std::vector<sh::Item> back;
        Roll backA, backB;
        juce::StringArray remarks;
        const bool ok = sh::readText (sh::writeText (items), back).wasOk() && back.size() == 2
                        && maket::readBachRoll (back[0].content, backA, remarks).wasOk() && maket::readBachRoll (back[1].content, backB, remarks).wasOk();
        checkRow (ok && asText (backA) == asText (a) && asText (backB) == asText (b) && remarks.isEmpty(),
                  "Two rolls with two voices, a microtone, a glide and a curve, written as a shelf and read again: each is the same roll, to the letter of its bach.roll text");

        // A shelf with two rolls, a score, an item that is no roll.
        Llll score, numbers;
        maket::readLlllText ("score [ clefs G ] [ [ [ [ 4 4 ] [ [ 1/4 60 ] ] ] ] ]", score);
        maket::readLlllText ("1 2 [ 3 4 ]", numbers);
        items.insert (items.begin() + 1, sh::Item { "a score", score });
        items.push_back (sh::Item { "numbers", numbers });
        const bool wrote = sh::writeFile (shelfFile, items).wasOk();
        std::vector<sh::RollItem> rolls;
        sh::ReadFacts facts;
        const bool read = wrote && sh::readRolls (shelfFile, rolls, &facts).wasOk();
        checkRow (read && rolls.size() == 2 && rolls[0].name == "opening" && rolls[1].name == "second phrase" && facts.items == 4 && facts.rolls == 2
                      && facts.scores.isEmpty() && facts.others.size() == 2 && facts.others[0] == "a score: a bach.score without a note" && facts.others[1].startsWith ("numbers: ")
                      && facts.remark() == "a bach shelf of 4 items: 2 rolls. Passed over: 2 items that are no rolls (a score: a bach.score without a note; numbers: it begins with `1`).",
                  "A shelf with two rolls, a bach.score that holds no note and a plain list: the two rolls come out, the empty score and the list are passed over and named (\"" + facts.remark() + "\"). "
                  "(A score with notes comes in as a roll since stage 11a.1: section 56)");

        const auto bachText = work.getChildFile ("a roll for the shelf checks.txt");
        maket::writeBachRollFile (bachText, a);
        const auto otherJson = work.getChildFile ("another.json");
        otherJson.replaceWithText ("{ \"maket\" : 1 }");
        Roll one;
        juce::StringArray said;
        const auto missing = sh::readRoll (shelfFile, "not there", one, said);
        std::vector<sh::RollItem> noRolls;
        const auto onlyScore = work.getChildFile ("only a score.json");
        sh::writeFile (onlyScore, { sh::Item { "a score", score } });
        const auto refused = sh::readRolls (onlyScore, noRolls);
        checkRow (sh::looksLikeShelf (shelfFile) && ! sh::looksLikeShelf (bachText) && ! sh::looksLikeShelf (otherJson) && maket::kindOfRollFile (bachText) == maket::RollFileKind::bachText
                      && sh::readRoll (shelfFile, "second phrase", one, said).wasOk() && asText (one) == asText (b) && missing.failed() && missing.getErrorMessage().contains ("no longer holds")
                      && refused.failed() && refused.getErrorMessage().contains ("Nothing on it is a bach.roll"),
                  "A shelf is known by its list of names, another JSON file and a bach.roll text are not taken for one; one roll is read by its name; a name the shelf does not hold, "
                  "and a shelf without any roll, are refused with a sentence");
    }

    // --- The fault of 20 Dec 2026: a voice without a name in the import choices ---
    {
        const auto folder = work.getChildFile ("Unnamed voice project");
        folder.deleteRecursively();
        maket::Project project;
        juce::StringArray ids, remarks;
        maket::transfer::ImportPlan choices;
        choices.voiceEngines[juce::String()] = "synth";         // the engine chosen for a voice that has no name
        choices.voiceEngines["viola"] = "synth";
        const bool made = maket::Project::create (folder, 48000.0, 442.0, project).wasOk() && project.importShelf (shelfFile, ids, remarks, &choices).wasOk()
                          && project.keepImportPlan (choices).wasOk();
        maket::Project again;
        juce::StringArray openRemarks;
        const bool opens = made && maket::Project::isProject (folder) && maket::Project::open (folder, again, openRemarks).wasOk()
                           && (int) again.getSnippets().size() == ids.size() && again.getLastImportPlan().voiceEngines.count (juce::String()) == 1
                           && again.getLastImportPlan().voiceEngines.at ("viola") == "synth" && ! openRemarks.joinIntoString (" ").contains ("repaired");

        // The same project as Maket wrote it until then: the names as keys, the empty one among them.
        const auto projectFile = folder.getChildFile ("project.json");
        const auto good = projectFile.loadFileAsString();
        const auto oldWay = juce::String ("\"engines\": \"guess\",\n    \"voiceNames\": {\"\": \"flute\", \"viola\": \"alto\"},");
        const auto broken = good.replace ("\"engines\": \"guess\",", oldWay);
        const auto infoFile = folder.getChildFile ("Snippets").getChildFile (ids.isEmpty() ? juce::String ("none") : ids[0] + ".json");
        const auto goodInfo = infoFile.loadFileAsString();
        const auto brokenInfo = goodInfo.replace ("\"engines\": \"guess\",", oldWay);
        juce::var none;
        const bool wasBroken = opens && broken != good && brokenInfo != goodInfo && juce::JSON::parse (broken, none).failed() && juce::JSON::parse (brokenInfo, none).failed()
                               && projectFile.replaceWithText (broken, false, false, "\n") && infoFile.replaceWithText (brokenInfo, false, false, "\n");
        maket::Project mended;
        juce::StringArray mendedRemarks;
        const bool repaired = wasBroken && maket::Project::isProject (folder) && maket::Project::open (folder, mended, mendedRemarks).wasOk()
                              && (int) mended.getSnippets().size() == ids.size() && mendedRemarks.joinIntoString (" ").contains ("It is repaired")
                              && mended.getLastImportPlan().voiceEngines.count (juce::String()) == 1 && mended.getLastImportPlan().voiceNames.count (juce::String()) == 1
                              && mended.getLastImportPlan().voiceNames.at ("viola") == "alto"
                              && folder.getChildFile ("project before repair.json").loadFileAsString().trim() == broken.trim()
                              && juce::JSON::parse (projectFile.loadFileAsString(), none).wasOk() && juce::JSON::parse (infoFile.loadFileAsString(), none).wasOk();
        maket::Project third;
        juce::StringArray thirdRemarks;
        const bool stays = repaired && maket::Project::open (folder, third, thirdRemarks).wasOk() && ! thirdRemarks.joinIntoString (" ").contains ("repaired");
        // A file that is no JSON at all is refused with the reason, and left as it is.
        const bool refusedWell = stays && projectFile.replaceWithText ("{ \"maket-project\": 1, \"voices\": [ }", false, false, "\n")
                                 && ! maket::Project::isProject (folder) && maket::Project::open (folder, third, thirdRemarks).getErrorMessage().contains ("project.json cannot be read:");
        checkRow (opens && repaired && stays && refusedWell,
                  "The fault Joost found on 20 Dec 2026: an engine chosen in the import window for a voice without a name. Such a project is written so that it opens again "
                  "(the choices for single voices as a list of pairs). A project the earlier Maket wrote with the empty name as a key, and a snippet's file with the same, "
                  "are read with that entry mended, written anew, and open without a remark from then on; the unreadable file is kept as `project before repair.json`. "
                  "A project.json that cannot be read at all is refused with the reason and left untouched");
    }

    // --- In a project ---
    {
        const auto folder = work.getChildFile ("Shelf project");
        folder.deleteRecursively();
        maket::Project project;
        juce::StringArray ids, remarks;
        const bool imported = maket::Project::create (folder, 48000.0, 442.0, project).wasOk() && project.importShelf (shelfFile, ids, remarks, nullptr).wasOk() && ids.size() == 2;
        const auto* first = imported ? project.find (ids[0]) : nullptr;
        const auto* second = imported ? project.find (ids[1]) : nullptr;
        Roll loaded;
        juce::StringArray odd;
        checkRow (imported && first->name == "opening" && second->name == "second phrase" && first->sourceItem == "opening" && second->voices == 2 && second->notes == 7
                      && project.loadRoll (ids[1], loaded, odd).wasOk() && loaded.numNotes() == 7 && remarks.joinIntoString (" ").contains ("a score: a bach.score without a note"),
                  "Import of a shelf into a project: each roll is a note snippet under its name on the shelf (\"opening\", \"second phrase\" with 2 voices and 7 notes), "
                  "and the remark names what was passed over");

        // The same shelf with ScAst's engine codes turned into engines by the choices of the import window.
        maket::transfer::ImportPlan choices;
        choices.engines = "synth";
        juce::StringArray chosenIds, chosenRemarks;
        const bool withChoices = imported && project.importShelf (shelfFile, chosenIds, chosenRemarks, &choices).wasOk() && chosenIds.size() == 2;
        const auto* chosen = withChoices ? project.find (chosenIds[0]) : nullptr;
        checkRow (withChoices && chosen->engines.size() == 2 && chosen->engines[0] == "synth" && ! chosen->importPlan.isVoid(),
                  "The choices of the import window count for every roll of the shelf alike (here: every voice on the synth), and are kept with each snippet");

        // Stage 11a (Joost's call 88): a roll that is not ticked in the import window stays on the shelf.
        maket::transfer::ImportPlan ticked;
        ticked.leftOut.add (maket::transfer::ImportPlan::shelfKey (shelfFile, "opening"));
        juce::StringArray tickedIds, tickedRemarks;
        const bool someLeft = imported && project.importShelf (shelfFile, tickedIds, tickedRemarks, &ticked).wasOk() && tickedIds.size() == 1;
        const auto* onlyOne = someLeft ? project.find (tickedIds[0]) : nullptr;
        ticked.name = "kept";
        checkRow (someLeft && onlyOne->name == "second phrase" && tickedRemarks.joinIntoString (" ").contains ("1 roll not ticked and left on the shelf: opening.")
                      && project.keepImportPlan (ticked).wasOk() && project.getLastImportPlan().leftOut.isEmpty()
                      && project.getImportPresets().size() == 1 && project.getImportPresets()[0].leftOut.isEmpty(),
                  "Stage 11a: a roll of the shelf that is not ticked in the import window is left on the shelf (of \"opening\" and \"second phrase\" only the second comes in, "
                  "and the remark names the other); which rolls were ticked is not kept with the choices made last nor in a preset");

        // Update from file: the item's roll on the shelf, by its name.
        auto changed = phrase (7225.0, 9);
        std::vector<sh::Item> now { sh::itemOf ("second phrase", changed) };
        const bool rewrote = imported && sh::writeFile (shelfFile, now).wasOk();
        maket::Project again;
        juce::StringArray openRemarks, updateRemarks;
        const bool reopened = rewrote && maket::Project::open (folder, again, openRemarks).wasOk() && again.find (ids[1]) != nullptr && again.find (ids[1])->sourceItem == "second phrase";
        const bool updated = reopened && again.updateFromFile (ids[1], updateRemarks).wasOk() && again.find (ids[1])->notes == 10;
        const auto gone = reopened ? again.updateFromFile (ids[0], updateRemarks) : juce::Result::ok();
        checkRow (updated && gone.failed() && gone.getErrorMessage().contains ("no longer holds \"opening\"") && again.find (ids[0])->notes == 5,
                  "The project opened again still knows each snippet's name on the shelf. \"Update from file\" takes that roll from the changed shelf (7 notes become 10); "
                  "a snippet whose name is gone from the shelf stays as it was, with a sentence");

        // Export: two snippets of one name, the curves as ScAst reads them.
        juce::String extra;
        juce::StringArray extraRemarks;
        const auto extraFile = work.getChildFile ("opening.txt");
        maket::writeBachRollFile (extraFile, phrase (5000.0, 3));
        const bool added = reopened && again.importRoll (extraFile, extra, extraRemarks).wasOk();
        const auto out = work.getChildFile ("shelf written by the project.json");
        juce::StringArray written, exportRemarks;
        maket::transfer::ExportPlan asKept, forScast;
        forScast.preset = "scast";
        const bool exported = added && again.exportShelf (out, { ids[0], ids[1], extra }, asKept, written, exportRemarks).wasOk();
        std::vector<sh::RollItem> back;
        Roll a0, a1, a2;
        juce::StringArray r;
        const bool readBack = exported && sh::readRolls (out, back).wasOk() && back.size() == 3
                              && again.loadRoll (ids[0], a0, r).wasOk() && again.loadRoll (ids[1], a1, r).wasOk() && again.loadRoll (extra, a2, r).wasOk();
        checkRow (readBack && written.joinIntoString ("|") == "opening|second phrase|opening 2" && back[2].name == "opening 2"
                      && asText (back[0].roll) == asText (a0) && asText (back[1].roll) == asText (a1) && asText (back[2].roll) == asText (a2),
                  "Export of three note snippets as a shelf: each is on it as its bach.roll, to the letter; two snippets of one name are \"opening\" and \"opening 2\"");

        const auto outScast = work.getChildFile ("shelf for ScAst.json");
        juce::StringArray writtenScast;
        const bool scast = readBack && again.exportShelf (outScast, { ids[1] }, forScast, writtenScast, exportRemarks).wasOk() && sh::readRolls (outScast, back).wasOk() && back.size() == 1;
        const auto meant = readBack ? maket::transfer::forExport (a1, maket::transfer::ExportPlan::of ("scast", a1)) : Roll();
        juce::StringArray none;
        const auto nothing = again.exportShelf (work.getChildFile ("empty.json"), {}, asKept, none, exportRemarks);
        checkRow (scast && asText (back[0].roll) == asText (meant) && asText (meant) != asText (a1) && nothing.failed(),
                  "With the curves \"as ScAst reads them\" each roll is written as File > Export writes it with that choice (slot 2 from 0 to 127); with no snippet chosen nothing is written, with a sentence");
    }

    // --- Joost's own shelves, when they are there ---
    {
        const auto folder = temp.getChildFile ("from Joost");
        juce::StringArray told;
        bool ok = true;
        for (const auto& file : folder.findChildFiles (juce::File::findFiles, false, "*.json"))
        {
            if (! sh::looksLikeShelf (file)) continue;
            std::vector<sh::RollItem> rolls;
            sh::ReadFacts facts;
            const auto read = sh::readRolls (file, rolls, &facts);
            ok = ok && read.wasOk();
            int notes = 0;
            bool same = true;
            for (const auto& item : rolls)
            {
                notes += item.roll.numNotes();
                // Each roll written to a shelf again and read back is the same roll.
                std::vector<sh::Item> back;
                Roll again;
                juce::StringArray r;
                same = same && sh::readText (sh::writeText ({ sh::itemOf (item.name, item.roll) }), back).wasOk() && back.size() == 1
                       && maket::readBachRoll (back[0].content, again, r).wasOk() && asText (again) == asText (item.roll);
            }
            ok = ok && same;
            told.add ("`" + file.getFileName() + "`: " + (read.wasOk() ? facts.remark() + " " + juce::String (notes) + " notes in all; written and read again each roll is " + (same ? "the same" : "NOT the same")
                                                                      : read.getErrorMessage()));
        }
        checkRow (ok, "Joost's own shelves, when they lie in `Temp/from Joost` (any `.json` file a bach.shelf wrote): "
                      + (told.isEmpty() ? juce::String ("none there on this machine (they are not in the repository): nothing to read") : told.joinIntoString (" ")));
    }

    // --- A file to load in Max ---
    {
        const auto out = temp.getChildFile ("written by Maket");
        out.createDirectory();
        auto third = rollWith ({ "harp" });
        for (int i = 0; i < 8; ++i) put (third, 0, 250.0 * i, 4800.0 + 175.0 * i, 600.0, 50 + 10 * i);
        const auto file = out.getChildFile ("bach shelf of 10d by Maket.json");
        const bool wrote = sh::writeFile (file, { sh::itemOf ("opening", phrase (6000.0)), sh::itemOf ("second phrase", phrase (7225.0, 6)), sh::itemOf ("harp line", third) }).wasOk();
        checkRow (wrote, "A file is left in `Temp/written by Maket` to load in a bach.shelf in Max (message `read`): `" + file.getFileName()
                         + "`, three rolls: \"opening\" and \"second phrase\" (flute and viola, the viola with a glide and a curve in slot 2) and \"harp line\" (eight notes rising in steps of 175 cents)");
    }
    line();
}
