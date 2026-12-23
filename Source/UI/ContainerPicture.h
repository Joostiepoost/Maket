// ContainerPicture.h — the small picture of what a container holds (stage 13e).
//
// A container snippet in the library's list, and in the list beside the build
// surface, is shown as its blocks: a row for every track, a bar for every
// block, across by time over the whole of its inside; a container inside it
// with its own inside in its bar, three levels deep. The colours are those of
// the miniature a container shows on the build surface.

#pragma once

#include <JuceHeader.h>
#include <functional>

#include "../Model/Surface.h"

namespace containerpicture
{

inline void paint (juce::Graphics& g, juce::Rectangle<float> area, const maket::Surface& inside,
                   const std::function<bool (const juce::String& snippetId)>& isNotes, juce::Colour ink, int level = 1)
{
    const double whole = inside.length();
    if (whole <= 0.0 || area.getWidth() < 2.0f || area.getHeight() < 2.0f) return;
    const int rows = juce::jmax (1, (int) inside.tracks.size());
    const float rowTall = area.getHeight() / (float) rows;
    for (const auto& p : inside.placements)
    {
        const int row = inside.trackIndex (p.trackId);
        if (row < 0) continue;
        const float x0 = area.getX() + (float) (p.start / whole) * area.getWidth();
        const float x1 = juce::jmin (area.getRight(), juce::jmax (x0 + 1.5f, area.getX() + (float) (p.end() / whole) * area.getWidth()));
        const juce::Rectangle<float> bar (x0, area.getY() + (float) row * rowTall + 0.5f, x1 - x0, juce::jmax (1.5f, rowTall - 1.0f));
        const bool deeper = p.isContainer() && level < 3 && bar.getHeight() >= 6.0f && bar.getWidth() >= 5.0f && p.inside->length() > 0.0;
        const bool notes = ! p.isContainer() && isNotes && isNotes (p.snippetId);
        g.setColour ((p.isLinked() ? juce::Colour (0xff5f9c93) : p.isContainer() ? juce::Colour (0xff8a78a8) : notes ? juce::Colour (0xff6f8aa3) : juce::Colour (0xffa39878))
                         .withAlpha (deeper ? 0.3f : p.mute ? 0.35f : 0.85f));
        g.fillRect (bar);
        if (bar.getWidth() >= 3.0f && bar.getHeight() >= 3.0f)
        {
            g.setColour (ink.withAlpha (0.3f));
            g.drawRect (bar, 0.75f);
        }
        if (deeper)
        {
            // What the block shows of its inside, over the width of its bar.
            const double shownFrom = p.offset, shown = p.inner(), insideLength = p.inside->length();
            if (shown > 0.0)
            {
                g.saveState();
                g.reduceClipRegion (bar.reduced (0.75f).getSmallestIntegerContainer());
                const float perMs = bar.getWidth() / (float) shown;
                paint (g, { bar.getX() - (float) shownFrom * perMs, bar.getY() + 0.75f, (float) insideLength * perMs, bar.getHeight() - 1.5f }, *p.inside, isNotes, ink, level + 1);
                g.restoreState();
            }
        }
    }
}

} // namespace containerpicture
