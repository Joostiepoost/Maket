// HelpText.cpp — see HelpText.h.

#include "HelpText.h"
#include "AppInfo.h"
#include "Edition.h"
#include "Settings.h"

namespace maket::help
{

namespace
{
    juce::String withoutSigns (const juce::String& line)
    {
        return line.replace ("**", "").removeCharacters ("`*").trim();
    }

    /** The help texts of the tables were written stage by stage and many begin with "Stage 15b: ": that is taken off. */
    juce::String withoutStage (const juce::String& help)
    {
        if (! help.startsWith ("Stage")) return help;
        const int colon = help.indexOf (": ");
        if (colon < 0 || colon > 28) return help;
        const auto rest = help.substring (colon + 2);
        return rest.substring (0, 1).toUpperCase() + rest.substring (1);
    }

    /** Lines gathered under headings, the headings in the order they first come. */
    struct Grouped
    {
        juce::StringArray names;
        std::vector<juce::String> lines;
        void add (const juce::String& group, const juce::String& line)
        {
            int at = names.indexOf (group);
            if (at < 0) { names.add (group); lines.push_back ({}); at = names.size() - 1; }
            lines[(size_t) at] << line << "\n";
        }
        juce::String text() const
        {
            juce::String t;
            for (int i = 0; i < names.size(); ++i) t << "\n## " << names[i] << "\n\n" << lines[(size_t) i];
            return t;
        }
    };

    juce::String placeName (BindingPlace place)
    {
        switch (place)
        {
            case BindingPlace::everywhere:      return "everywhere";
            case BindingPlace::roll:            return "while a roll is in front";
            case BindingPlace::surface:         return "on the build surface";
            case BindingPlace::inspector:       return "in the inspector";
            case BindingPlace::rollPaper:       return "on the paper of a roll";
            case BindingPlace::rollNote:        return "on a note";
            case BindingPlace::rollEmpty:       return "on empty paper";
            case BindingPlace::rollLine:        return "on a duration line, a glide point or a tail";
            case BindingPlace::rollDrag:        return "held while a note or a tail is dragged";
            case BindingPlace::rollRelease:     return "held when a selection rectangle is let go";
            case BindingPlace::voiceClef:       return "on the clefs of a voice";
            case BindingPlace::marker:          return "on a marker";
            case BindingPlace::markerDrag:      return "held while a marker is dragged";
            case BindingPlace::curvePoint:      return "on a point of a curve";
            case BindingPlace::curveSegment:    return "on a segment of a curve";
            case BindingPlace::curveBack:       return "in the window of a curve";
            case BindingPlace::curveDouble:     return "held at a double click on a point of a curve";
            case BindingPlace::curveRelease:    return "held when a selection rectangle in a curve is let go";
            case BindingPlace::ruler:           return "in a ruler";
            case BindingPlace::wheel:           return "with the wheel or two fingers";
            case BindingPlace::surfaceBlocks:   return "held while something is dragged on the build surface";
            case BindingPlace::surfaceClick:    return "held at a click on the build surface";
        }
        return {};
    }
}

std::vector<Topic> topicsFrom (std::vector<std::pair<juce::String, juce::String>> files)
{
    std::sort (files.begin(), files.end(), [] (const auto& a, const auto& b) { return a.first.compareIgnoreCase (b.first) < 0; });
    std::vector<Topic> topics;
    for (const auto& file : files)
    {
        Topic topic;
        // "03-the-roll.md" is the topic "the-roll".
        auto name = file.first.upToLastOccurrenceOf (".", false, false);
        while (name.isNotEmpty() && (juce::CharacterFunctions::isDigit (name[0]) || name[0] == '-' || name[0] == ' ')) name = name.substring (1);
        topic.id = name;
        topic.text = file.second.replace ("\r\n", "\n");
        for (const auto& line : juce::StringArray::fromLines (topic.text))
            if (line.startsWith ("# ")) { topic.title = withoutSigns (line.substring (2)); break; }
        if (topic.title.isEmpty()) topic.title = name.replaceCharacter ('-', ' ');
        topics.push_back (topic);
    }
    return topics;
}

juce::String bachStatement()
{
    return "bach (the bach.roll and bach.score objects for Max, and the libraries around them) is the work of Andrea Agostini and Daniele Ghisi. "
           "Maket reads and writes bach's text format and draws a roll the way bach does; how notes are spelled, staves laid out, heads and accidentals "
           "placed and glides drawn follows bach's source, read as a reference. Nothing of bach's code is in Maket, and Maket is no product of its makers.";
}

juce::StringArray notices()
{
    return { "JUCE (Raw Material Software), used under the GNU Affero General Public License, version 3: the windows, the sound, the plugins, and the engine that runs scripts (QuickJS by Fabrice Bellard and Charlie Gordon, MIT licence, which JUCE brings).",
             "Verovio 6.4.1 (RISM Digital Center), GNU Lesser General Public License, version 3: the engraved preview. Its music fonts go with the app under the SIL Open Font License.",
             "Bravura (Steinberg), SIL Open Font License: the music signs of the roll.",
             "TinySoundFont by Bernhard Schelling, based on SFZero by Steve Folta, MIT licence: it plays the soundfonts.",
             "Mikrolab's functions for scripts are Mikrolab's own code, by the maker of Maket.",
             "Nothing of conTimbre is in Maket: each user needs their own conTimbre ePlayer and points Maket at it. No soundfont is built in either." };
}

/** The credits are his own lines: each stays a line of its own on the page, where the reader of the topics would run them together. */
static juce::String linesKept (const juce::String& text)
{
    juce::StringArray lines;
    for (const auto& line : juce::StringArray::fromLines (text.replace ("\r\n", "\n")))
        if (line.trim().isNotEmpty()) lines.add (line.trim());
    return lines.joinIntoString ("\n\n");
}

std::vector<Topic> madeTopics (const Bindings& bindings, const juce::String& credits)
{
    std::vector<Topic> topics;
    {
        Topic keys;
        keys.id = "keys";
        keys.title = "Keys and mouse, as they are set now";
        keys.made = true;
        juce::String t;
        t << "# " << keys.title << "\n\n"
          << "Every command that can have a key and every gesture of the mouse, with what it is set to on this Mac. All of them are changed on Utilities > Keys and mouse: "
             "click a row and press the keys. A command without a key shows none.\n";
        Grouped grouped;
        for (const auto& info : Bindings::all())
        {
            const auto chord = bindings.get (info.id);
            const bool isKey = info.kind == BindingKind::key;
            const auto shown = chord.isEmpty() ? juce::String (isKey ? "no key" : "no added key") : chord.toDisplay();
            const auto target = juce::String::fromUTF8 (info.target);
            juce::String line;
            line << "- " << juce::String::fromUTF8 (info.label) << ": " << shown
                 << (isKey ? (info.place == BindingPlace::everywhere ? juce::String() : " (" + placeName (info.place) + ")")
                           : " (" + (target.isNotEmpty() ? target : placeName (info.place)) + ")")
                 << ". " << withoutStage (juce::String::fromUTF8 (info.help));
            grouped.add (juce::String::fromUTF8 (info.group), line);
        }
        keys.text = t + grouped.text();
        topics.push_back (keys);
    }
    {
        Topic prefs;
        prefs.id = "preferences";
        prefs.title = "The preferences, one by one";
        prefs.made = true;
        juce::String t;
        t << "# " << prefs.title << "\n\n"
          << "Every setting of Utilities > Preferences, with what it is for and what it is when Maket is new. They are kept on this Mac, not in a project.\n";
        Grouped grouped;
        for (const auto& info : Settings::all())
        {
            const juce::String standard (juce::String::fromUTF8 (info.defaultValue));
            grouped.add (juce::String::fromUTF8 (info.group),
                         "- " + juce::String::fromUTF8 (info.label) + " (new: " + (standard.isEmpty() ? juce::String ("not set") : standard) + "). "
                             + withoutStage (juce::String::fromUTF8 (info.help)));
        }
        prefs.text = t + grouped.text();
        topics.push_back (prefs);
    }
    {
        Topic commands;
        commands.id = "edition";
        commands.title = "The Edition commands, one by one";
        commands.made = true;
        juce::String t;
        t << "# " << commands.title << "\n\n"
          << "Every command of the Edition menu and the Edition panel, with what it does. The topic on Edition says how they are used.\n";
        Grouped grouped;
        for (const auto& command : edition::commands())
            grouped.add (juce::String::fromUTF8 (command.group), "- " + juce::String::fromUTF8 (command.label) + ". " + juce::String::fromUTF8 (command.help));
        commands.text = t + grouped.text();
        topics.push_back (commands);
    }
    {
        Topic about;
        about.id = "about";
        about.title = "About Maket: credits and licence";
        about.made = true;
        const auto& app = appInfo();
        juce::String t;
        t << "# " << about.title << "\n\n"
          << app.name << ", version " << app.shown << ".\n\n"
          << "## Credits\n\n" << linesKept (credits) << "\n\n"
          << "## bach\n\n" << bachStatement() << "\n\n"
          << "## Licence\n\n"
          << "Maket is free software, published under the GNU Affero General Public License, version 3: you may use it, study it, change it and pass it on, "
             "changed or not, under that same licence, and whoever gets it from you gets its source too. It comes without any warranty. The whole text is "
             "the file LICENSE.md of the repository, and the last topic of this Help.\n\n"
          << "## What Maket is built on\n\n";
        for (const auto& notice : notices()) t << "- " << notice << "\n";
        about.text = t;
        topics.push_back (about);
    }
    return topics;
}

std::vector<Block> blocksOf (const juce::String& text)
{
    std::vector<Block> blocks;
    juce::String gathered;
    Block::Kind gatheredAs = Block::text;
    auto flush = [&]
    {
        if (gathered.isNotEmpty()) blocks.push_back ({ gatheredAs, gathered });
        gathered.clear();
        gatheredAs = Block::text;
    };
    for (const auto& raw : juce::StringArray::fromLines (text.replace ("\r\n", "\n")))
    {
        if (raw.startsWith ("    ") && raw.trim().isNotEmpty() && gathered.isEmpty()) { blocks.push_back ({ Block::code, raw.substring (4).trimEnd() }); continue; }
        const auto line = raw.trim();
        if (line.isEmpty()) { flush(); continue; }
        if (line.startsWith ("### "))   { flush(); blocks.push_back ({ Block::sub, withoutSigns (line.substring (4)) }); continue; }
        if (line.startsWith ("## "))    { flush(); blocks.push_back ({ Block::heading, withoutSigns (line.substring (3)) }); continue; }
        if (line.startsWith ("# "))     { flush(); blocks.push_back ({ Block::title, withoutSigns (line.substring (2)) }); continue; }
        if (line.startsWith ("- "))     { flush(); gathered = withoutSigns (line.substring (2)); gatheredAs = Block::bullet; continue; }
        gathered << (gathered.isEmpty() ? "" : " ") << withoutSigns (line);
    }
    flush();
    return blocks;
}

std::vector<int> found (const std::vector<Topic>& topics, const juce::String& typed)
{
    juce::StringArray words;
    words.addTokens (typed.toLowerCase(), " \t", {});
    words.removeEmptyStrings();
    std::vector<int> indices;
    for (int i = 0; i < (int) topics.size(); ++i)
    {
        const auto all = (topics[(size_t) i].title + "\n" + topics[(size_t) i].text).toLowerCase();
        bool holds = true;
        for (const auto& word : words) holds = holds && all.contains (word);
        if (holds) indices.push_back (i);
    }
    return indices;
}

} // namespace maket::help
