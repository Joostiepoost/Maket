// EngravedText.cpp — see EngravedText.h.

#include "EngravedText.h"

namespace maket::engravedtext
{

namespace
{
    float pixels (const juce::String& text, float fallback)
    {
        const auto t = text.trim();
        return t.isEmpty() ? fallback : (float) t.getDoubleValue();
    }

    /** Where a point of the SVG lands in the picture: scaled, then moved. */
    struct Place
    {
        float sx = 1.0f, sy = 1.0f, tx = 0.0f, ty = 0.0f;

        void point (float& x, float& y) const   { x = x * sx + tx; y = y * sy + ty; }
        /** This place for something that is itself first placed by `inner`. */
        Place with (const Place& inner) const   { return { inner.sx * sx, inner.sy * sy, inner.tx * sx + tx, inner.ty * sy + ty }; }
    };

    /** "translate(500, 500)", "scale(0.72, 0.72)" and a row of them (the first named is applied last). */
    Place placeOf (const juce::String& text)
    {
        Place made;
        auto rest = text.trim();
        std::vector<Place> row;
        while (rest.isNotEmpty() && rest.containsChar (')'))
        {
            const auto name = rest.upToFirstOccurrenceOf ("(", false, false).trim();
            const auto inside = rest.fromFirstOccurrenceOf ("(", false, false).upToFirstOccurrenceOf (")", false, false);
            juce::StringArray numbers;
            numbers.addTokens (inside, ", ", {});
            numbers.removeEmptyStrings();
            const auto n = [&numbers] (int i, float fallback) { return i < numbers.size() ? (float) numbers[i].getDoubleValue() : fallback; };
            Place one;
            if (name == "translate")    { one.tx = n (0, 0.0f); one.ty = n (1, 0.0f); }
            else if (name == "scale")   { one.sx = n (0, 1.0f); one.sy = n (1, one.sx); }
            row.push_back (one);
            rest = rest.fromFirstOccurrenceOf (")", false, false).trim();
        }
        for (size_t i = row.size(); i-- > 0;) made = row[i].with (made);
        return made;
    }

    struct Style
    {
        float size = 0.0f;
        bool music = false, italic = false, bold = false;
    };

    Style styleOf (const juce::XmlElement& element, Style from)
    {
        if (element.hasAttribute ("font-size")) from.size = pixels (element.getStringAttribute ("font-size").upToFirstOccurrenceOf ("px", false, true), from.size);
        if (element.hasAttribute ("font-family"))
        {
            const auto family = element.getStringAttribute ("font-family");
            from.music = ! (family.containsIgnoreCase ("Times") || family.containsIgnoreCase ("serif") || family.containsIgnoreCase ("Helvetica") || family.containsIgnoreCase ("Arial"));
        }
        if (element.hasAttribute ("font-style"))  from.italic = element.getStringAttribute ("font-style") == "italic";
        if (element.hasAttribute ("font-weight")) from.bold = element.getStringAttribute ("font-weight") == "bold";
        return from;
    }

    struct Gatherer
    {
        std::vector<Line>& lines;
        float scale = 1.0f;         // from the units of the text's place to pixels of the picture, for sizes

        void piecesOf (const juce::XmlElement& element, Style style, const Place& place, float& y)
        {
            for (const auto* node : element.getChildIterator())
            {
                if (node->isTextElement())
                {
                    auto text = node->getText();
                    if (text.containsOnly (" \t\r\n") && text.containsAnyOf ("\r\n")) continue;      // the indentation of the file
                    if (style.size <= 0.0f || lines.empty()) continue;
                    Run run;
                    run.text = text.replaceCharacters ("\r\n\t", "   ");
                    run.size = style.size * scale;
                    run.music = style.music;
                    run.italic = style.italic;
                    run.bold = style.bold;
                    lines.back().runs.push_back (std::move (run));
                    continue;
                }
                if (! node->hasTagName ("tspan")) continue;
                if (node->hasAttribute ("x"))
                {
                    // A piece with a place of its own begins a new line.
                    Line line;
                    line.anchor = lines.empty() ? 0 : lines.back().anchor;
                    y += pixels (node->getStringAttribute ("dy"), 0.0f);
                    float x = pixels (node->getStringAttribute ("x"), 0.0f), atY = y;
                    place.point (x, atY);
                    line.x = x;
                    line.y = atY;
                    lines.push_back (std::move (line));
                }
                piecesOf (*node, styleOf (*node, style), place, y);
            }
        }

        void walk (juce::XmlElement& element, Place place, Style style)
        {
            style = styleOf (element, style);
            if (element.hasAttribute ("transform")) place = place.with (placeOf (element.getStringAttribute ("transform")));
            if (element.hasTagName ("text"))
            {
                Line line;
                const auto anchor = element.getStringAttribute ("text-anchor");
                line.anchor = anchor == "middle" ? 1 : anchor == "end" ? 2 : 0;
                float y = pixels (element.getStringAttribute ("y"), 0.0f);
                float x = pixels (element.getStringAttribute ("x"), 0.0f), atY = y;
                place.point (x, atY);
                line.x = x;
                line.y = atY;
                lines.push_back (std::move (line));
                piecesOf (element, style, place, y);
                return;
            }
            for (auto* child : element.getChildIterator())
                if (! child->isTextElement()) walk (*child, place, style);
        }
    };

    void removeTexts (juce::XmlElement& element)
    {
        for (auto* child = element.getFirstChildElement(); child != nullptr;)
        {
            auto* next = child->getNextElement();
            if (child->hasTagName ("text")) element.removeChildElement (child, true);
            else if (! child->isTextElement()) removeTexts (*child);
            child = next;
        }
    }
}

juce::String Line::words() const
{
    juce::String all;
    for (const auto& run : runs) all << (run.music ? juce::String ("*") : run.text);
    return all;
}

std::vector<Line> takeOut (juce::String& svg)
{
    std::vector<Line> lines;
    const auto root = juce::parseXML (svg);
    if (root == nullptr || ! root->hasTagName ("svg")) return lines;

    // The picture is so many pixels wide; inside it stands a second svg whose view box has the units of the music.
    Place place;
    float scale = 1.0f;
    if (auto* inner = root->getChildByName ("svg"))
    {
        juce::StringArray box;
        box.addTokens (inner->getStringAttribute ("viewBox"), ", ", {});
        box.removeEmptyStrings();
        const float pixelsWide = pixels (root->getStringAttribute ("width").upToFirstOccurrenceOf ("px", false, true), 0.0f);
        if (box.size() == 4 && box[2].getDoubleValue() > 0.0 && pixelsWide > 0.0f)
        {
            scale = pixelsWide / (float) box[2].getDoubleValue();
            place = { scale, scale, -(float) box[0].getDoubleValue() * scale, -(float) box[1].getDoubleValue() * scale };
        }
    }
    Gatherer gatherer { lines, scale };
    gatherer.walk (*root, place, {});
    lines.erase (std::remove_if (lines.begin(), lines.end(), [] (const Line& line)
    {
        for (const auto& run : line.runs)
            if (run.text.trim().isNotEmpty()) return false;
        return true;
    }), lines.end());

    removeTexts (*root);
    svg = root->toString (juce::XmlElement::TextFormat().singleLine());
    return lines;
}

} // namespace maket::engravedtext
