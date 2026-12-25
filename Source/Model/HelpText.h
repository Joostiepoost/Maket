// HelpText.h — stage 15f: what the Help window shows.
//
// The topics are plain text files in the repository's folder Help, written
// in a small part of Markdown and built into the app; beside them stand
// pages Maket makes of what it knows of itself, so that they cannot fall
// behind: every key and mouse gesture as it is set now, every preference,
// every Edition command, and what a script finds.
//
// No interface code.

#pragma once

#include <JuceHeader.h>
#include <vector>

#include "Bindings.h"

namespace maket::help
{

struct Topic
{
    juce::String id;            // from its file's name ("getting-started"), or the name of a made page ("keys")
    juce::String title;         // its first heading
    juce::String text;          // the whole of it, in the small Markdown
    bool made = false;          // made by Maket of its own tables
};

/** The topics of the files (name and text of each; the order is that of the names, which begin with a number). A
    file without a title line (`# ...`) gets its name as title. */
std::vector<Topic> topicsFrom (std::vector<std::pair<juce::String, juce::String>> files);

/** The pages Maket makes itself: "keys" (every key and mouse gesture with what it is set to now), "preferences",
    "edition" (every Edition command) and "about" (version, credits, licence, what Maket is built on; `credits` is
    the text of Help/credits.txt). */
std::vector<Topic> madeTopics (const Bindings&, const juce::String& credits);

/** A piece of a topic as it is shown. */
struct Block
{
    enum Kind { title, heading, sub, text, bullet, code };
    Kind kind = text;
    juce::String words;         // without the signs of the markup
};

/** A topic's text read: headings, paragraphs (lines that follow each other are one), list items, lines of code
    (indented by four spaces). The signs for bold, italic and code inside a line are taken out. */
std::vector<Block> blocksOf (const juce::String& text);

/** The topics whose text or title holds every word typed (capitals of no account), as indices into `topics`. */
std::vector<int> found (const std::vector<Topic>& topics, const juce::String& typed);

/** The statement on bach, and the notices of what Maket is built on (shown in About and in the page "about"). */
juce::String bachStatement();
juce::StringArray notices();

} // namespace maket::help
