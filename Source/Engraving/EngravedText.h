// EngravedText.h — stage 11d: the texts of an engraved picture.
//
// Verovio gives its picture as SVG. Lines, note heads and signs are shapes in
// it, which JUCE draws as they are. Texts are another matter: a tempo mark, a
// voice name, a syllable or a word over the staff is an SVG text made of
// nested pieces, each with a size of its own and some in the music font (the
// little note of a tempo mark), and JUCE's reader of SVG does not lay those
// out. So the texts are taken out of the picture here and written by Maket
// itself, at the place and in the size the picture gives them (the writing is
// the preview's, UI/EngravedPreview.cpp: the signs of the music font are
// drawn from the shapes that come with Verovio's fonts).

#pragma once

#include <JuceHeader.h>

namespace maket::engravedtext
{

/** A piece of a line of text: words in one size, or signs of the music font. */
struct Run
{
    juce::String text;
    float size = 12.0f;         // the height of an em, in pixels of the picture
    bool music = false, italic = false, bold = false;
};

/** One line of text of the picture. */
struct Line
{
    float x = 0.0f, y = 0.0f;   // where it begins (or its middle, or its end) and its baseline, in pixels of the picture
    int anchor = 0;             // 0: begins at x, 1: centred on x, 2: ends at x
    std::vector<Run> runs;

    /** The line as plain words, a sign of the music font as a star: "* = 120". */
    juce::String words() const;
};

/** Takes the texts out of Verovio's SVG: `svg` is left without them, the lines come back. */
std::vector<Line> takeOut (juce::String& svg);

} // namespace maket::engravedtext
