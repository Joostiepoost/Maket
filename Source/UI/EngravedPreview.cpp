// EngravedPreview.cpp — see EngravedPreview.h.

#include "EngravedPreview.h"

#include "Theme.h"
#include "../Engraving/Engraver.h"
#include "../Formats/MusicXml.h"

namespace
{
    const juce::Colour paper { 0xfffdfdfb };        // as the roll's
    constexpr int edge = 4;                         // the strip's upper edge, which is dragged to make it higher
    constexpr int margin = 10;
}

/** The whole way from the roll to the picture, on a thread of its own. */
struct EngravedPreview::Job : public juce::Thread
{
    Job (const maket::Roll& r, const maket::quantize::Settings& s, const juce::File& f)
        : juce::Thread ("Maket engraved preview"), roll (r), settings (s), fonts (f) {}
    ~Job() override     { stopThread (20000); }

    void run() override
    {
        namespace q = maket::quantize;
        q::Result result;
        if (const auto r = q::quantize (roll, settings, result); r.failed()) { trouble = r.getErrorMessage(); return; }
        maket::musicxml::WriteOptions options;
        options.date = false;
        maket::musicxml::Written written;
        const auto xml = maket::musicxml::write (roll, result, options, &written);
        if (threadShouldExit()) return;
        const auto engraved = maket::engraver::engrave (xml.toStdString(), fonts.getFullPathName().toStdString());
        if (! engraved.ok) { trouble = juce::String (engraved.trouble); return; }
        svg = juce::String::fromUTF8 (engraved.svg.c_str());
        texts = maket::engravedtext::takeOut (svg);
        // The shapes of the signs of the music font that stand in the texts (the little note of a tempo mark).
        for (const auto& line : texts)
            for (const auto& run : line.runs)
            {
                if (! run.music) continue;
                for (auto c = run.text.getCharPointer(); ! c.isEmpty(); ++c)
                {
                    if (signs.count (*c) > 0) continue;
                    juce::Path shape;
                    if (const auto glyph = juce::parseXML (fonts.getChildFile ("Bravura").getChildFile (juce::String::toHexString ((int) *c).toUpperCase() + ".xml")))
                        if (const auto* path = glyph->getChildByName ("path"))
                            shape = juce::Drawable::parseSVGPath (path->getStringAttribute ("d"));
                    signs[*c] = shape;
                }
            }
        said = juce::String (written.measures) + (written.measures == 1 ? " measure" : " measures") + ", smallest units " + settings.unitsText();
    }

    const maket::Roll roll;
    const maket::quantize::Settings settings;
    const juce::File fonts;
    juce::String svg, said, trouble;
    std::vector<maket::engravedtext::Line> texts;
    std::map<juce::juce_wchar, juce::Path> signs;
};

EngravedPreview::EngravedPreview()
{
    setOpaque (true);
    viewport.setViewedComponent (&sheet, false);
    viewport.setScrollBarsShown (true, true);
    viewport.setScrollBarThickness (10);
    addAndMakeVisible (viewport);
    closeButton.setTooltip ("Close the engraved preview");
    closeButton.setColour (juce::TextButton::buttonColourId, Theme::panel2);
    closeButton.setColour (juce::TextButton::textColourOffId, Theme::textMuted);
    closeButton.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible (closeButton);
    status = "Engraved preview";
}

EngravedPreview::~EngravedPreview()
{
    stopTimer();
    job.reset();
}

juce::File EngravedPreview::fontsFolder()
{
   #if JUCE_MAC
    const auto own = juce::File::getSpecialLocation (juce::File::currentApplicationFile).getChildFile ("Contents/Resources/verovio");
   #else
    const auto own = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getSiblingFile ("verovio");
   #endif
    if (own.getChildFile ("Bravura.xml").existsAsFile()) return own;
    return juce::File (juce::String (MAKET_VEROVIO_DATA));
}

void EngravedPreview::show (const maket::Roll& roll, const maket::quantize::Settings& settings)
{
    waitingRoll = roll;
    waitingSettings = settings;
    waiting = true;
    if (job == nullptr) start();
}

void EngravedPreview::showNothing (const juce::String& why)
{
    waiting = false;
    picture.reset(); texts.clear();
    status = why;
    trouble = true;
    layoutSheet();
    repaint();
}

void EngravedPreview::start()
{
    waiting = false;
    job = std::make_unique<Job> (waitingRoll, waitingSettings, fontsFolder());
    waitingRoll = {};
    job->startThread();
    if (picture == nullptr) { status = juce::String::fromUTF8 ("Engraved preview: drawing\xe2\x80\xa6"); trouble = false; repaint(); }
    startTimer (40);
}

void EngravedPreview::timerCallback()
{
    if (job == nullptr) { stopTimer(); return; }
    if (job->isThreadRunning()) return;
    const auto done = std::move (job);
    stopTimer();
    if (done->trouble.isNotEmpty())
    {
        picture.reset(); texts.clear();
        status = "No engraved preview. " + done->trouble;
        trouble = true;
    }
    else
    {
        std::unique_ptr<juce::Drawable> made;
        made = juce::Drawable::createFromSVGString (done->svg);
        if (made != nullptr)
        {
            pictureBounds = made->getDrawableBounds();
            picture = std::move (made);
            texts = done->texts;
            signs = done->signs;
            status = "Engraved preview, read only: " + done->said + ". It follows the roll.";
            trouble = false;
        }
        else
        {
            picture.reset(); texts.clear();
            status = "No engraved preview: the picture of the engraving library could not be drawn.";
            trouble = true;
        }
    }
    layoutSheet();
    repaint();
    if (waiting) start();
}

void EngravedPreview::layoutSheet()
{
    const int width = picture != nullptr ? juce::roundToInt (pictureBounds.getRight()) + 2 * margin : 0;
    const int height = picture != nullptr ? juce::roundToInt (pictureBounds.getBottom()) + 2 * margin : 0;
    sheet.setSize (juce::jmax (viewport.getMaximumVisibleWidth(), width), juce::jmax (viewport.getMaximumVisibleHeight(), height));
    sheet.repaint();
}

void EngravedPreview::resized()
{
    auto area = getLocalBounds();
    area.removeFromTop (edge);
    auto head = area.removeFromTop (headHeight);
    closeButton.setBounds (head.removeFromRight (headHeight + 6).reduced (4, 3));
    viewport.setBounds (area);
    layoutSheet();
}

void EngravedPreview::paint (juce::Graphics& g)
{
    g.fillAll (Theme::header);
    g.setColour (Theme::lineStrong);
    g.fillRect (0, 0, getWidth(), 1);
    g.setColour (Theme::line);
    g.fillRect (0, edge + headHeight - 1, getWidth(), 1);
    g.setColour (trouble ? Theme::warning : Theme::textMuted);
    g.setFont (Theme::font (12.5f));
    g.drawText (status, juce::Rectangle<int> (10, edge, getWidth() - headHeight - 26, headHeight), juce::Justification::centredLeft, true);
}

void EngravedPreview::Sheet::paint (juce::Graphics& g)
{
    g.fillAll (paper);
    if (owner.picture != nullptr)
    {
        owner.picture->draw (g, 1.0f, juce::AffineTransform::translation ((float) margin, (float) margin));
        owner.drawTexts (g, { (float) margin, (float) margin });
    }
}

namespace
{
    juce::Font fontOf (const maket::engravedtext::Run& run)
    {
        int flags = juce::Font::plain;
        if (run.bold)   flags |= juce::Font::bold;
        if (run.italic) flags |= juce::Font::italic;
        return juce::Font (juce::FontOptions().withName (juce::Font::getDefaultSerifFontName()).withStyleFlags (flags).withPointHeight (juce::jmax (1.0f, run.size)));
    }

    constexpr float afterSign = 60.0f;      // the room after a sign of the music font, in thousandths of an em
}

void EngravedPreview::drawTexts (juce::Graphics& g, juce::Point<float> corner) const
{
    g.setColour (juce::Colours::black);
    const auto widthOf = [this] (const maket::engravedtext::Run& run)
    {
        if (! run.music) return juce::GlyphArrangement::getStringWidth (fontOf (run), run.text);
        float width = 0.0f;
        for (auto c = run.text.getCharPointer(); ! c.isEmpty(); ++c)
            if (const auto found = signs.find (*c); found != signs.end()) width += (found->second.getBounds().getRight() + afterSign) * run.size / 1000.0f;
        return width;
    };
    for (const auto& line : texts)
    {
        float width = 0.0f;
        for (const auto& run : line.runs) width += widthOf (run);
        float x = corner.x + line.x - (line.anchor == 1 ? width * 0.5f : line.anchor == 2 ? width : 0.0f);
        const float y = corner.y + line.y;
        for (const auto& run : line.runs)
        {
            if (run.music)
            {
                const float k = run.size / 1000.0f;
                for (auto c = run.text.getCharPointer(); ! c.isEmpty(); ++c)
                    if (const auto found = signs.find (*c); found != signs.end())
                    {
                        g.fillPath (found->second, juce::AffineTransform::scale (k, -k).translated (x, y));
                        x += (found->second.getBounds().getRight() + afterSign) * k;
                    }
            }
            else
            {
                juce::GlyphArrangement glyphs;
                glyphs.addLineOfText (fontOf (run), run.text, x, y);
                glyphs.draw (g);
                x += widthOf (run);
            }
        }
    }
}

void EngravedPreview::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (e.y < edge + 2 ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
}

void EngravedPreview::mouseDown (const juce::MouseEvent& e)
{
    dragFromHeight = e.y < edge + 2 ? getHeight() : 0;
}

void EngravedPreview::mouseDrag (const juce::MouseEvent& e)
{
    if (dragFromHeight > 0 && onHeightWanted) onHeightWanted (dragFromHeight - (e.getScreenY() - e.getMouseDownScreenY()));
}
