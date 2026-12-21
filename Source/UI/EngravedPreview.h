// EngravedPreview.h — stage 11d: the quantized roll as engraved music, in a
// strip under the roll.
//
// The strip shows what the quantizer makes of the roll with the settings as
// they stand: the roll is fitted into its bars (Model/Quantize.h), written as
// MusicXML (Formats/MusicXml.h) and drawn from that very text by Verovio
// (Engraving/Engraver.h), as one long system. It is read only: nothing in it
// can be clicked or changed, and it follows the roll a moment after every
// change. The lines and signs are drawn from Verovio's picture; its texts
// (tempo marks, names, lyrics, words) Maket writes itself (EngravedText.h). All of the work is done on a thread of its own, so that a long
// roll does not hold up the window.

#pragma once

#include <map>
#include <JuceHeader.h>

#include "../Engraving/EngravedText.h"
#include "../Model/Quantize.h"
#include "../Model/Roll.h"

class EngravedPreview : public juce::Component,
                        private juce::Timer
{
public:
    EngravedPreview();
    ~EngravedPreview() override;

    /** Draws the roll as the quantizer fits it with these settings. The picture comes a moment later. */
    void show (const maket::Roll&, const maket::quantize::Settings&);
    /** Nothing to draw, and why ("The roll has no bars yet …"). */
    void showNothing (const juce::String& why);

    /** The cross at the right was pressed. */
    std::function<void()> onClose;
    /** The upper edge was dragged: the height that is asked for. */
    std::function<void (int)> onHeightWanted;

    /** What the strip says in its head, and whether a picture stands in it (for the trial on a virtual screen). */
    const juce::String& said() const        { return status; }
    bool hasPicture() const                 { return picture != nullptr; }

    /** Where Verovio's music fonts stand: in the app, or else in Verovio's source as it was built. */
    static juce::File fontsFolder();

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

    static constexpr int headHeight = 24;
    static constexpr int standardHeight = 230;

private:
    struct Job;
    struct Sheet : public juce::Component
    {
        explicit Sheet (EngravedPreview& o) : owner (o) { setOpaque (true); }
        void paint (juce::Graphics&) override;
        EngravedPreview& owner;
    };

    void timerCallback() override;
    void start();
    void layoutSheet();

    std::unique_ptr<Job> job;
    bool waiting = false;                       // a newer roll came while the job ran: it is drawn next
    maket::Roll waitingRoll;
    maket::quantize::Settings waitingSettings;

    std::unique_ptr<juce::Drawable> picture;
    juce::Rectangle<float> pictureBounds;
    std::vector<maket::engravedtext::Line> texts;               // the tempo marks, names, lyrics and words of the picture
    std::map<juce::juce_wchar, juce::Path> signs;               // the shapes of the music font those use, an em 1000 high
    void drawTexts (juce::Graphics&, juce::Point<float> corner) const;
    juce::String status;
    bool trouble = false;

    juce::Viewport viewport;
    Sheet sheet { *this };
    juce::TextButton closeButton { "x" };
    int dragFromHeight = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EngravedPreview)
};
