// RollView.cpp

#include "RollView.h"
#include "Keys.h"
#include "PlayheadFlag.h"
#include "MusicFont.h"
#include "Theme.h"
#include "../Notation/Chords.h"
#include "../Notation/Glides.h"
#include "../Notation/Spelling.h"

#include <algorithm>
#include <cmath>
#include <map>

using namespace maket::notation;

namespace
{
    constexpr int rulerHeight = 28;
    constexpr int barThickness = 12;
    constexpr double tailMs = 2000.0;           // empty paper after the last note
    constexpr double edgeInside = 8.0;          // stage 4c.1: a drag pulls the paper along from this many pixels inside its right and bottom edge

    // The paper and what is drawn on it.
    const juce::Colour paper       { 0xfffdfdfb };
    const juce::Colour ink         { 0xff101010 };
    const juce::Colour staffLine   { 0xff3c3c3c };
    const juce::Colour gridMinor   { 0xffeeeeeb };
    const juce::Colour gridMajor   { 0xffdcdcd8 };
    const juce::Colour rulerText   { 0xff454545 };
    const juce::Colour rulerLine   { 0xffb9b9b4 };
    const juce::Colour loopColour  = juce::Colour::fromFloatRGBA (0.68f, 0.48f, 0.69f, 1.0f);      // bach's
    const juce::Colour playColour  = juce::Colour::fromFloatRGBA (0.34f, 0.87f, 0.20f, 1.0f);      // bach's
    const juce::Colour selectionColour = juce::Colour::fromFloatRGBA (0.8f, 0.0f, 0.8f, 1.0f);     // bach's "selectioncolor"
    const juce::Colour regionColour { 0xff2f6fd0 };                                                 // the band of "zoom into the region"

    juce::String clockLabel (double seconds, bool withTenths)
    {
        const int minutes = (int) std::floor (seconds / 60.0 + 1.0e-9);
        const double rest = seconds - 60.0 * minutes;
        return juce::String (minutes) + "'" + (withTenths ? juce::String (rest, 1).paddedLeft ('0', 4)
                                                          : juce::String (juce::roundToInt (rest)).paddedLeft ('0', 2)) + "\"";
    }

    /** The distance between labelled ticks and between small ticks, in seconds, for a zoom. */
    void tickSteps (double pixelsPerSecond, double& major, double& minor)
    {
        static const double majors[] = { 0.1, 0.2, 0.5, 1.0, 2.0, 5.0, 10.0, 15.0, 30.0, 60.0, 120.0, 300.0, 600.0 };
        static const double minors[] = { 0.02, 0.05, 0.1, 0.25, 0.5, 1.0, 2.0, 5.0, 10.0, 15.0, 30.0, 60.0, 120.0 };
        size_t i = 0;
        while (i + 1 < std::size (majors) && majors[i] * pixelsPerSecond < 72.0) ++i;
        major = majors[i];
        minor = minors[i];
    }

    juce::juce_wchar clefSign (const Staff& s)
    {
        switch (s.sign)
        {
            case ClefSign::g:
                return s.octaves == 2 ? MusicFont::gClef15ma : s.octaves == 1 ? MusicFont::gClef8va
                     : s.octaves == -1 ? MusicFont::gClef8vb : s.octaves == -2 ? MusicFont::gClef15mb : MusicFont::gClef;
            case ClefSign::f:
                return s.octaves == 2 ? MusicFont::fClef15ma : s.octaves == 1 ? MusicFont::fClef8va
                     : s.octaves == -1 ? MusicFont::fClef8vb : s.octaves == -2 ? MusicFont::fClef15mb : MusicFont::fClef;
            case ClefSign::c:           return MusicFont::cClef;
            case ClefSign::percussion:  return MusicFont::percussionClef;
            case ClefSign::none:        break;
        }
        return 0;
    }
}

RollView::RollView()
{
    setOpaque (true);
    setWantsKeyboardFocus (true);       // a click on the paper takes the keys away from a text field
    paperLayer.setOpaque (true);
    paperLayer.setBufferedToImage (true);
    for (auto* layer : { &paperLayer, &overlayLayer })
    {
        layer->setInterceptsMouseClicks (false, false);
        addAndMakeVisible (*layer);
    }
    for (auto* bar : { &horizontalBar, &verticalBar })
    {
        bar->setAutoHide (false);
        bar->addListener (this);
        addAndMakeVisible (*bar);
    }
    // Stage 13a.2: the proportion strip under the time ruler, between the paper and the playhead's layer. It asks the
    // view where a time stands; the strip itself, and what a change does, are the editor's (see proportions()).
    addChildComponent (stripView, 1);
    stripView.xOf = [this] (double ms) { return xOf (ms); };
    stripView.msAt = [this] (double x) { return timeAt (x); };
    stripView.axisLeft = [this] { return rollArea().getX(); };
    stripView.playhead = [this] { return playheadMs; };
    stripView.holds = [this] { return timesInView(); };
}

RollView::~RollView() = default;

// --- The roll ---------------------------------------------------------------------

void RollView::clear()
{
    roll = {};
    selected.clear();
    voices.clear();
    rollLength = heightUnits = 0.0;
    scrollMs = scrollY = 0.0;
    updateScrollBars();
    paperLayer.repaint();
}

namespace
{
    juce::juce_wchar signOf (Accidental a)
    {
        switch (a)
        {
            case Accidental::naturalUp:     return MusicFont::naturalArrowUp;
            case Accidental::quarterSharp:  return MusicFont::quarterSharp;
            case Accidental::quarterSharpUp: return MusicFont::quarterSharpArrowUp;
            case Accidental::sharp:         return MusicFont::sharp;
            case Accidental::naturalDown:   return MusicFont::naturalArrowDown;
            case Accidental::quarterFlat:   return MusicFont::quarterFlat;
            case Accidental::quarterFlatDown: return MusicFont::quarterFlatArrowDown;
            case Accidental::flat:          return MusicFont::flat;
            case Accidental::sharpUp:       return MusicFont::sharpArrowUp;
            case Accidental::sesquiSharp:   return MusicFont::sesquiSharp;
            case Accidental::sesquiSharpUp: return MusicFont::sesquiSharpArrowUp;
            case Accidental::doubleSharp:   return MusicFont::doubleSharp;
            case Accidental::flatDown:      return MusicFont::flatArrowDown;
            case Accidental::sesquiFlat:    return MusicFont::sesquiFlat;
            case Accidental::sesquiFlatDown: return MusicFont::sesquiFlatArrowDown;
            case Accidental::doubleFlat:    return MusicFont::doubleFlat;
            case Accidental::none:          break;
        }
        return 0;
    }
}

void RollView::setRoll (const maket::Roll& newRoll)
{
    roll = newRoll;
    selected.clear();
    dilationShown = false;
    rebuild();
    scrollMs = scrollY = 0.0;
    updateScrollBars();
    paperLayer.repaint();
}

void RollView::updateRoll (const maket::Roll& newRoll)
{
    roll = newRoll;
    maket::edit::fit (roll, selected);
    rebuild();
    viewChanged();          // the roll may have become shorter: the place is brought within its limits
}

void RollView::setSelection (const maket::RollSelection& newSelection)
{
    if (newSelection == selected) return;
    selected = newSelection;
    markSelection();
    paperLayer.repaint();
}

void RollView::markSelection()
{
    const bool none = selected.notes.empty();
    for (auto& v : voices)
        for (auto& c : v.chords)
        {
            bool all = ! c.notes.empty();
            for (auto& n : c.notes)
            {
                n.selected = ! none && selected.has ({ v.place.voice, c.index, n.index });
                all = all && n.selected;
            }
            c.selected = all;
        }
    for (auto& v : voices)
        for (auto& t : v.texts)
            t.selected = selected.hasText ({ v.place.voice, t.chord, t.kind });
}

void RollView::revealSelection()
{
    const auto area = rollArea();
    if (area.isEmpty()) return;
    for (const auto& v : voices)
    {
        if (v.place.hidden) continue;
        const bool voiceItself = selected.hasVoice (v.place.voice);
        for (const auto& c : v.chords)
            for (const auto& n : c.notes)
            {
                if (! n.selected && ! voiceItself) continue;
                const double x = xOf (c.onset), y = voiceItself ? yOf (v.place.offset + 0.5 * (v.place.clef.topUnits() + v.place.clef.bottomUnits())) : yOf (n.units);
                bool moved = false;
                if (! voiceItself && (x < area.getX() + 4.0 * spacePixels() || x > area.getRight() - 6.0 * spacePixels()))
                {
                    scrollMs = c.onset - 0.3 * area.getWidth() / pixelsPerMs();
                    moved = true;
                }
                if (y < area.getY() + 3.0 * spacePixels() || y > area.getBottom() - 3.0 * spacePixels())
                {
                    scrollY += y - area.getCentreY();
                    moved = true;
                }
                if (moved) viewChanged();
                return;
            }
    }
}

// --- Stage 4c.2: the time grid, what is shown, the cursor of entry note by note ---

void RollView::gridSteps (double& major, double& minor) const
{
    const double pixelsPerSecond = pixelsPerMs() * 1000.0;
    tickSteps (pixelsPerSecond, major, minor);
    if (! gridFixed) return;
    // A grid of a fixed size, as long as its main lines can be told apart at this zoom; else the lines follow the zoom.
    const double period = gridPeriodMs / 1000.0;
    if (period * pixelsPerSecond < 5.0) return;
    major = period;
    minor = period / juce::jmax (1, gridParts);
    if (minor * pixelsPerSecond < 5.0) minor = major;      // bach: only the divisions
}

double RollView::gridStepMs() const
{
    double major = 1.0, minor = 0.5;
    gridSteps (major, minor);
    return minor * 1000.0;
}

double RollView::gridMainMs() const
{
    double major = 1.0, minor = 0.5;
    gridSteps (major, minor);
    return major * 1000.0;
}

void RollView::setGrid (bool fixed, double periodMs, int parts)
{
    if (fixed == gridFixed && juce::exactlyEqual (periodMs, gridPeriodMs) && parts == gridParts) return;
    gridFixed = fixed;
    gridPeriodMs = juce::jmax (1.0, periodMs);
    gridParts = juce::jmax (1, parts);
    paperLayer.repaint();
}

void RollView::setSlotText (bool shown, int size)
{
    size = juce::jlimit (6, 40, size);
    if (shown == slotTextShown && size == slotTextSize) return;
    slotTextShown = shown;
    slotTextSize = size;
    if (hasRoll()) { rebuild(); setSelection (selected); }
    paperLayer.repaint();           // the notes are drawn on the paper's own layer
}

void RollView::setChordTexts (bool dynamics, bool lyrics, bool annotations)
{
    if (dynamics == dynamicsShown && lyrics == lyricsShown && annotations == annotationsShown) return;
    dynamicsShown = dynamics;
    lyricsShown = lyrics;
    annotationsShown = annotations;
    if (hasRoll()) { rebuild(); setSelection (selected); markSelection(); }
    paperLayer.repaint();
}

float RollView::textLineY (const VoiceItem& v, int kind) const
{
    // Dynamics under the staff and under the voice's lowest note; the lyrics under them; the annotation over the
    // staff and over the stems of the highest notes. One line per voice, so that a phrase reads as a line.
    const float space = spacePixels();
    const float staffTop = (float) yOf (v.place.offset + v.place.clef.topUnits()), staffBottom = (float) yOf (v.place.offset + v.place.clef.bottomUnits());
    if (kind == 2) return juce::jmin (staffTop - 2.6f * space, (float) yOf (v.highUnits) - 5.0f * space);
    const float dynamicsY = juce::jmax (staffBottom + 3.0f * space, (float) yOf (v.lowUnits) + 2.6f * space);
    return kind == 0 ? dynamicsY : dynamicsY + 2.9f * space;
}

bool RollView::textPlace (const maket::TextRef& ref, juce::Point<float>& place) const
{
    for (const auto& v : voices)
    {
        if (v.place.voice != ref.voice || v.place.hidden) continue;
        for (const auto& c : v.chords)
            if (c.index == ref.chord)
            {
                place = { (float) xOf (c.onset) - 0.6f * spacePixels(), textLineY (v, ref.kind) };
                return true;
            }
    }
    return false;
}

bool RollView::textAt (juce::Point<float> at, maket::TextRef& found) const
{
    if (! rollArea().toFloat().contains (at)) return false;
    for (const auto& v : voices)
    {
        if (v.place.hidden) continue;
        for (const auto& t : v.texts)
            if (t.bounds.expanded (3.0f).contains (at))
            {
                found = { v.place.voice, t.chord, t.kind };
                return true;
            }
    }
    return false;
}

void RollView::setCurves (bool shown, const std::vector<int>& slotNumbers, int strength)
{
    strength = juce::jlimit (1, 100, strength);
    if (shown == curvesShown && slotNumbers == curveSlots && strength == curveStrength) return;
    curvesShown = shown;
    curveSlots = slotNumbers;
    curveStrength = strength;
    if (hasRoll()) { rebuild(); setSelection (selected); }
    paperLayer.repaint();
}

bool RollView::headPlace (const maket::NoteRef& ref, juce::Point<float>& place) const
{
    for (const auto& v : voices)
    {
        if (v.place.voice != ref.voice || v.place.hidden) continue;
        for (const auto& c : v.chords)
        {
            if (c.index != ref.chord) continue;
            for (const auto& n : c.notes)
                if (n.index == ref.note)
                {
                    const auto p = placeOf (v, c, n);
                    place = { p.headLeft + p.headWidth, p.y };
                    return true;
                }
        }
    }
    return false;
}

bool RollView::noteSpan (const maket::NoteRef& ref, float& startX, float& endX) const
{
    for (const auto& v : voices)
    {
        if (v.place.voice != ref.voice || v.place.hidden) continue;
        for (const auto& c : v.chords)
        {
            if (c.index != ref.chord) continue;
            for (const auto& n : c.notes)
                if (n.index == ref.note)
                {
                    startX = (float) xOf (c.onset);
                    endX = (float) xOf (n.end);
                    return true;
                }
        }
    }
    return false;
}

void RollView::setBars (bool barsOn, bool beatsOn, bool tempiOn)
{
    if (barsOn == barsShown && beatsOn == beatsShown && tempiOn == barTempiShown) return;
    barsShown = barsOn;
    beatsShown = beatsOn;
    barTempiShown = tempiOn;
    paperLayer.repaint();
}

void RollView::setBeatGrid (bool on, const juce::String& units)
{
    if (on == beatGrid && units == beatUnits) return;
    beatGrid = on;
    beatUnits = units;
    refreshBeatLines();
    paperLayer.repaint();
}

void RollView::refreshBeatLines()
{
    beatLines.clear();
    beatStarts.clear();
    beatBars = {};
    if (! beatGrid || bars.isEmpty()) return;
    std::vector<maket::quantize::Rational> units;
    if (maket::musical::parseUnits (beatUnits, units).failed()) maket::musical::parseUnits ("1/16", units);
    // The bars go on for a while after the last note, so that a note put there finds lines too.
    beatBars = maket::bars::layout (roll, juce::jmax (roll.length(), bars.bars.back().end) + 20000.0);
    beatLines = maket::musical::gridLines (beatBars, units);
    for (const auto& bar : beatBars.bars)
        for (const auto& beat : bar.beats) beatStarts.push_back (beat.ms);
}

maket::edit::TimeGrid RollView::beatsGrid() const
{
    maket::edit::TimeGrid grid;
    if (beatGridIsOn()) grid.lines = beatStarts;
    else
        for (const auto& bar : bars.bars)
            for (const auto& beat : bar.beats) grid.lines.push_back (beat.ms);
    return grid;
}

maket::musical::TimeMap RollView::clock() const
{
    return maket::musical::mapOf (beatGridIsOn() ? beatBars : bars);
}

maket::edit::TimeGrid RollView::timeGrid() const
{
    maket::edit::TimeGrid grid;
    if (beatGridIsOn()) grid.lines = beatLines;
    else                grid.step = gridStepMs();
    return grid;
}

int RollView::barStripHeight() const
{
    return barsShown && ! bars.isEmpty() ? 17 : 0;
}

void RollView::setShown (bool stems, bool durationLines, bool groups)
{
    if (stems == stemsShown && durationLines == durationLinesShown && groups == groupsShown) return;
    if (groups != groupsShown)
    {
        groupsShown = groups;       // the beams change the stems' directions: the roll is laid out anew
        if (hasRoll()) { rebuild(); setSelection (selected); }
    }
    stemsShown = stems;
    durationLinesShown = durationLines;
    paperLayer.repaint();
}

void RollView::setLinearCursor (const LinearCursor& where)
{
    linearCursor = where;
    overlayLayer.repaint();
}

void RollView::revealTime (double ms)
{
    const auto area = rollArea();
    const double x = xOf (ms);
    if (x >= area.getX() + 2 && x <= area.getRight() - 8) return;
    scrollMs = juce::jmax (0.0, ms - 0.2 * area.getWidth() / pixelsPerMs());
    viewChanged();
}

void RollView::paintLinearCursor (juce::Graphics& g)
{
    if (! linearCursor.on || linearCursor.voice < 0 || linearCursor.voice >= (int) rollLayout.voices.size()) return;
    const auto& place = rollLayout.voices[(size_t) linearCursor.voice];
    if (place.hidden) return;
    const auto area = rollArea().toFloat();
    const float x = (float) xOf (linearCursor.ms);
    if (x < area.getX() - 2.0f || x > area.getRight() + 2.0f) return;

    // bach's lineareditcolor, and its shape: a line through the staves, on to the cursor's note when that lies
    // outside them with its ledger lines, and a tick on the note.
    const juce::Colour colour = juce::Colour::fromFloatRGBA (0.78f, 0.63f, 0.04f, 1.0f);
    const float space = spacePixels();
    const float top = (float) yOf (place.offset + place.clef.topUnits()), bottom = (float) yOf (place.offset + place.clef.bottomUnits());
    const float y = (float) yOf (place.offset + place.clef.unitsOf ((double) linearCursor.step));
    juce::Graphics::ScopedSaveState state (g);
    g.reduceClipRegion (area.toNearestInt());
    g.setColour (colour);
    g.fillRect (juce::Rectangle<float> (x - 1.0f, top, 2.0f, bottom - top));
    const float pitch = space;                                  // from one line to the next
    if (y < top)
    {
        g.fillRect (juce::Rectangle<float> (x - 0.5f, y, 1.0f, top - y));
        g.setColour (staffLine);
        for (float ly = top - pitch; ly > y - 0.25f * pitch; ly -= pitch)
            g.fillRect (juce::Rectangle<float> (x - 1.1f * space, ly - 0.5f, 2.2f * space, 1.0f));
    }
    else if (y > bottom)
    {
        g.fillRect (juce::Rectangle<float> (x - 0.5f, bottom, 1.0f, y - bottom));
        g.setColour (staffLine);
        for (float ly = bottom + pitch; ly < y + 0.25f * pitch; ly += pitch)
            g.fillRect (juce::Rectangle<float> (x - 1.1f * space, ly - 0.5f, 2.2f * space, 1.0f));
    }
    g.setColour (colour);
    g.fillRect (juce::Rectangle<float> (x - 0.7f * space, y - 1.25f, 1.4f * space, 2.5f));
}

bool RollView::firstSelectedShows() const
{
    const auto area = rollArea();
    for (const auto& v : voices)
    {
        if (v.place.hidden) continue;
        for (const auto& c : v.chords)
            for (const auto& n : c.notes)
                if (n.selected)
                {
                    const double x = xOf (c.onset), y = yOf (n.units);
                    return x >= area.getX() && x <= area.getRight() && y >= area.getY() && y <= area.getBottom();
                }
    }
    return false;
}

void RollView::scrollByPages (double pages)
{
    scrollMs += pages * rollArea().getWidth() / pixelsPerMs();
    viewChanged();
}

void RollView::setToneDivision (int newDivision)
{
    newDivision = newDivision == 2 || newDivision == 4 ? newDivision : 8;
    if (newDivision == division) return;
    division = newDivision;
    rebuild();
    paperLayer.repaint();
}

void RollView::setVelocityDisplay (VelocityDisplay newMode)
{
    if (newMode == velocityMode) return;
    velocityMode = newMode;
    paperLayer.repaint();
}

juce::Colour RollView::flagColour (int itemFlags, juce::Colour otherwise)
{
    // bach's colours for what is locked, muted or solo; together, their mean.
    float r = 0.0f, g = 0.0f, b = 0.0f;
    int count = 0;
    if (itemFlags & maket::flagLocked)  { r += 0.83f; g += 0.04f; b += 0.04f; ++count; }
    if (itemFlags & maket::flagMuted)   { r += 0.29f; g += 0.29f; b += 0.72f; ++count; }
    if (itemFlags & maket::flagSolo)    { r += 0.61f; g += 0.61f; b += 0.21f; ++count; }
    if (count == 0) return otherwise;
    return juce::Colour::fromFloatRGBA (r / (float) count, g / (float) count, b / (float) count, 1.0f);
}

juce::Colour RollView::colourOf (int velocity, int itemFlags) const
{
    // bach counts from velocity 1 to 127.
    const float loud = (float) juce::jlimit (0, 126, velocity - 1) / 126.0f;
    const auto base = flagColour (itemFlags, ink);
    switch (velocityMode)
    {
        case VelocityDisplay::spectrum:     return juce::Colour::fromHSL ((240.0f / 360.0f) * (1.0f - loud), 0.85f, 0.42f, 1.0f);
        case VelocityDisplay::alpha:        return base.withAlpha (0.3f + 0.7f * loud);
        case VelocityDisplay::greyScale:    break;
    }
    return base.interpolatedWith (juce::Colours::white, 0.8f * (1.0f - loud));
}

void RollView::refreshPitchRemarks()
{
    std::map<std::tuple<int, int, int>, juce::String> now;
    if (pitchRemarksOf)
        for (const auto& remark : pitchRemarksOf (roll))
            now[std::make_tuple (remark.voice, remark.chord, remark.note)] = remark.why;
    if (now == pitchRemarks) return;
    pitchRemarks = std::move (now);
    paperLayer.repaint();
}

juce::String RollView::pitchRemarkOf (const maket::NoteRef& ref) const
{
    const auto found = pitchRemarks.find (std::make_tuple (ref.voice, ref.chord, ref.note));
    return found != pitchRemarks.end() ? found->second : juce::String();
}

void RollView::rebuild()
{
    refreshPitchRemarks();
    const double began = juce::Time::getMillisecondCounterHiRes();
    auto& font = MusicFont::get();
    voices.clear();
    startReach = 0.0;
    const auto layout = layoutVoices (roll);
    rollLayout = layout;
    heightUnits = layout.height;
    rollLength = roll.length();

    const auto nameFont = Theme::font (13.0f);
    nameWidth = 0.0f;

    // Stage 4e.3: the text of slot 1 beside the notes, when that slot is a text in this roll's table.
    const auto* slotOne = roll.slot (1);
    const bool slotOneIsText = slotTextShown && slotOne != nullptr && slotOne->type == "text";

    // Stage 4d.2: bach's groups, shown its default way, as beams (`roll_preprocess_group_beamings`): the stems of
    // a group's chords all go one way and end on one level line, seven steps beyond the group's outermost note.
    // A group within one voice takes the direction a chord of all its notes would have; across voices, upwards.
    struct Beam { const maket::notation::VoicePlace* place = nullptr; bool oneVoice = true; double steps = 0.0; int notes = 0, chords = 0;
                  double high = 1.0e18, low = -1.0e18; int direction = 1; double units = 0.0; };
    std::map<int, Beam> beams;
    if (groupsShown)
    {
        for (const auto& place : layout.voices)
        {
            if (place.hidden) continue;
            for (const auto& chord : roll.voices[(size_t) place.voice].chords)
            {
                if (chord.group <= 0 || chord.notes.empty()) continue;
                auto& beam = beams[chord.group];
                if (beam.place == nullptr) beam.place = &place;
                else if (beam.place != &place) beam.oneVoice = false;
                ++beam.chords;
                for (const auto& note : chord.notes)
                {
                    const int step = spellAs (note.pitchName, note.cents, division).steps;
                    const double units = place.offset + place.clef.unitsOf (step);
                    beam.steps += step;
                    ++beam.notes;
                    beam.high = juce::jmin (beam.high, units);
                    beam.low = juce::jmax (beam.low, units);
                }
            }
        }
        for (auto& [number, beam] : beams)
        {
            juce::ignoreUnused (number);
            beam.direction = beam.oneVoice && beam.notes > 0 ? stemDirection (*beam.place, beam.steps / (double) beam.notes) : 1;
            beam.units = beam.direction == 1 ? beam.high - 7.0 * stepUnits : beam.low + 7.0 * stepUnits;
        }
    }

    const auto linked = maket::dynamics::linkedSlots (roll);       // stage 4e.6: the slots drawn at the staff
    for (const auto& place : layout.voices)
    {
        VoiceItem item;
        item.place = place;
        const auto& voice = roll.voices[(size_t) place.voice];
        item.name = voice.name;
        item.flags = voice.flags;
        if (! place.hidden)
            nameWidth = juce::jmax (nameWidth, juce::GlyphArrangement::getStringWidth (nameFont, item.name));

        for (const auto& chord : voice.chords)
        {
            if (chord.notes.empty()) continue;

            ChordItem c;
            c.index = (int) (&chord - voice.chords.data());
            c.onset = chord.onset;
            c.flags = chord.flags | voice.flags;
            int lowest = 1 << 20, highest = -(1 << 20);
            double sum = 0.0;

            // bach's order within a chord: by pitch, lowest first.
            std::vector<const maket::Note*> byPitch;
            for (const auto& note : chord.notes) byPitch.push_back (&note);
            std::stable_sort (byPitch.begin(), byPitch.end(), [] (const maket::Note* a, const maket::Note* b) { return a->cents < b->cents; });

            c.maxVelocity = 1;
            for (const auto* notePointer : byPitch)
            {
                const auto& note = *notePointer;
                NoteItem n;
                n.index = (int) (notePointer - chord.notes.data());
                const auto spelling = spellAs (note.pitchName, note.cents, division);
                n.step = spelling.steps;
                n.accidental = signOf (accidentalOf (spelling.alteration));
                n.units = place.offset + place.clef.unitsOf (n.step);
                n.end = chord.onset + note.duration;
                n.velocity = note.velocity;
                n.flags = note.flags | c.flags;
                n.glide = glidePoints (spelling, note.breakpoints);
                if (slotOneIsText)
                    if (const auto* held = note.slot (1); held != nullptr && held->content.size() > 0)
                    {
                        juce::StringArray words;
                        for (const auto& word : held->content.items)
                        {
                            if (word.isSymbol()) words.add (word.text);
                            else if (word.kind == maket::Llll::Kind::integer) words.add (juce::String (word.num));     // (stage 8c.2: "key 24" is shown whole)
                        }
                        n.slotText = words.joinIntoString (" ");
                    }
                // Stage 4e.4: its curves, in parts of the note's length and of the slot's range.
                if (curvesShown && note.duration > 0.0)
                    for (int number : curveSlots)
                    {
                        if (note.slot (number) == nullptr) continue;
                        const auto frame = maket::curves::frameOf (roll, number, note.duration);
                        if (! frame.isCurve || ! frame.alongTheNote() || frame.yHigh <= frame.yLow) continue;
                        NoteItem::Curve curve;
                        curve.points = maket::curves::pointsOf (note, number);
                        if (curve.points.empty()) continue;
                        for (auto& p : curve.points)
                        {
                            p.x = frame.toMs (p.x, note.duration) / note.duration;
                            p.y = juce::jlimit (0.0, 1.0, (p.y - frame.yLow) / (frame.yHigh - frame.yLow));
                        }
                        curve.colour = juce::Colour::fromFloatRGBA ((float) frame.red, (float) frame.green, (float) frame.blue, 1.0f);
                        n.curves.push_back (std::move (curve));
                    }
                n.ledgers = ledgerSteps (place.clef, n.step);
                c.end = juce::jmax (c.end, n.end);
                c.maxVelocity = juce::jmax (c.maxVelocity, note.velocity);
                lowest = juce::jmin (lowest, n.step);
                highest = juce::jmax (highest, n.step);
                sum += n.step;
                c.notes.push_back (std::move (n));
            }

            // The stem: bach's rule for its direction (Notation/Staves); an octave long beyond the outer note.
            c.direction = stemDirection (place, sum / (double) c.notes.size());
            const double lowUnits = place.offset + place.clef.unitsOf (lowest), highUnits = place.offset + place.clef.unitsOf (highest);
            c.topUnits = highUnits;
            c.bottomUnits = lowUnits;
            const auto beam = chord.group > 0 ? beams.find (chord.group) : beams.end();
            if (beam != beams.end() && beam->second.chords >= 2)
            {
                c.group = chord.group;
                c.direction = beam->second.direction;
            }
            if (c.direction == 1)   { c.stemFromUnits = lowUnits;  c.stemToUnits = highUnits - 7.0 * stepUnits; }
            else                    { c.stemFromUnits = highUnits; c.stemToUnits = lowUnits + 7.0 * stepUnits; }
            if (c.group > 0) c.stemToUnits = beam->second.units;

            // The heads against the stem, and the accidentals left of the chord: bach's methods (Notation/Chords),
            // with the sizes of this font's signs.
            {
                const double headWidth = font.noteheadWidth();
                std::vector<int> steps;
                for (const auto& n : c.notes) steps.push_back (n.step);
                const auto heads = placeHeads (steps, c.direction, headWidth);

                std::vector<ChordNote> placing;
                for (size_t i = 0; i < c.notes.size(); ++i)
                {
                    auto& n = c.notes[i];
                    n.headLeft = (float) heads[i].left;
                    n.auxiliaryStem = heads[i].auxiliaryStem;

                    ChordNote p;
                    p.step = n.step;
                    p.headLeft = heads[i].left;
                    const auto b = n.accidental != 0 ? font.bounds (n.accidental) : juce::Rectangle<float>();
                    if (b.isEmpty()) n.accidental = 0;
                    p.hasAccidental = n.accidental != 0;
                    p.above = -b.getY();
                    p.below = b.getBottom();
                    p.width = b.getRight();
                    placing.push_back (p);
                }
                const auto right = placeAccidentals (placing);
                double reach = 0.0;
                for (size_t i = 0; i < c.notes.size(); ++i)
                {
                    c.notes[i].accidentalLeft = (float) (right[i] - placing[i].width);
                    reach = juce::jmax (reach, -placing[i].headLeft, placing[i].hasAccidental ? -(double) c.notes[i].accidentalLeft : 0.0);
                }
                // The stem stands half a head beside the onset (see paintNotes).
                if (c.onset <= 250.0) startReach = juce::jmax (startReach, reach - c.direction * 0.5 * headWidth);
            }

            item.chords.push_back (std::move (c));
        }

        // Stage 4e.6: what the chords say under and over the staff, and how far the voice's notes reach.
        item.lowUnits = place.offset + place.clef.bottomUnits();
        item.highUnits = place.offset + place.clef.topUnits();
        for (const auto& c : item.chords)
        {
            item.lowUnits = juce::jmax (item.lowUnits, c.bottomUnits);
            item.highUnits = juce::jmin (item.highUnits, c.topUnits);
        }
        if (linked.dynamics > 0 || linked.lyrics > 0 || linked.annotation > 0)
            for (const auto& chord : voice.chords)
            {
                if (chord.notes.empty()) continue;
                const int index = (int) (&chord - voice.chords.data());
                for (int kind = 0; kind <= 2; ++kind)
                {
                    if ((kind == 0 && ! dynamicsShown) || (kind == 1 && ! lyricsShown) || (kind == 2 && ! annotationsShown)) continue;
                    const int slot = linked.of ((maket::dynamics::Kind) kind);
                    const int bearer = maket::dynamics::bearerOf (chord, slot);
                    if (bearer < 0) continue;
                    const auto& note = chord.notes[(size_t) bearer];
                    TextItem text;
                    text.kind = kind;
                    text.chord = index;
                    text.onset = chord.onset;
                    text.end = chord.onset + note.duration;
                    if (kind == 0)
                    {
                        text.marks = maket::dynamics::fromContent (note.slot (slot)->content);
                        for (size_t b = 1; b < note.breakpoints.size(); ++b) text.glide.push_back (note.breakpoints[b].position);
                        if (text.marks.isEmpty()) continue;
                    }
                    else
                    {
                        text.text = maket::dynamics::textOf (roll, place.voice, index, (maket::dynamics::Kind) kind);
                        if (text.text.isEmpty()) continue;
                    }
                    item.texts.push_back (std::move (text));
                }
            }
        voices.push_back (std::move (item));
    }

    bars = maket::bars::layout (roll);         // stage 11a
    refreshBeatLines();                         // stage 11e

    markers.clear();
    for (const auto& m : roll.markers)
    {
        MarkerItem item;
        item.ms = m.position;
        item.role = m.role == "none" ? juce::String() : m.role;
        // bach writes the name of a plain marker; for a tempo or a time signature what it holds; for other roles nothing.
        if (item.role.isEmpty())
            item.name = m.nameAsText();
        else if ((item.role == "tempo" || item.role == "timesig") && m.hasContent)
        {
            juce::StringArray words;
            if (m.content.isList()) for (const auto& w : m.content.items) words.add (w.toLine());
            else                    words.add (m.content.toLine());
            item.name = words.joinIntoString (" ");
        }
        markers.push_back (std::move (item));
    }
    std::stable_sort (markers.begin(), markers.end(), [] (const MarkerItem& a, const MarkerItem& b) { return a.ms < b.ms; });
    markSelection();
    rebuildMs = juce::Time::getMillisecondCounterHiRes() - began;
}

// --- Geometry ---------------------------------------------------------------------

int RollView::headerWidth() const
{
    const float space = spacePixels();
    return juce::roundToInt (nameColumn() + 4.8f * space + 6.0f);
}

float RollView::nameColumn() const
{
    // Room for the names, and for the tags (2e) when there are tags: under the name, or small beside it when the
    // staves stand close (3a). The column is as wide either way, so that it does not jump with the zoom.
    // (Stage 7b: and for a tag that names its instrument.)
    return voiceTags.isEmpty() ? juce::jmax (36.0f, nameWidth + 20.0f) : juce::jmax (72.0f, nameWidth + 20.0f + smallTag + 2.0f, widestTag + 12.0f);
}

juce::String RollView::tagText (int voice) const
{
    const auto tag = voiceTags[voice];
    return voice < voiceInstruments.size() && voiceInstruments[voice].isNotEmpty() ? tag + ": " + voiceInstruments[voice] : tag;
}

void RollView::updateTagLayout()
{
    // Does a name with its tag under it fit between neighbouring staves everywhere? If not, every tag goes small.
    compactTags = false;
    if (voiceTags.isEmpty()) return;
    bool first = true;
    double reachOfPrevious = 0.0;
    for (const auto& v : voices)
    {
        if (v.place.hidden || ! v.place.ownsStaves) continue;
        const double middle = (v.place.offset + 0.5 * (v.place.clef.topUnits() + v.place.clef.bottomUnits())) * pixelsPerUnit();
        const double parts = v.place.numParts;
        const double above = parts <= 1 ? 10.0 : 14.5 * parts, below = parts <= 1 ? 27.0 : 14.5 * parts;
        if (! first && middle - above < reachOfPrevious + 1.0) { compactTags = true; return; }
        reachOfPrevious = middle + below;
        first = false;
    }
}

void RollView::toggleVoice (int voice)
{
    maket::RollSelection next = selected;
    if (next.voice < 0) { next.clear(); next.voice = voice; }
    else if (next.hasVoice (voice))
    {
        if (voice != next.voice) next.voices.erase (voice);
        else if (next.voices.empty()) next.voice = -1;
        else { next.voice = *next.voices.begin(); next.voices.erase (next.voices.begin()); }
    }
    else next.voices.insert (voice);
    if (next != selected)
    {
        setSelection (next);
        if (onSelectionChanged) onSelectionChanged (selected);
    }
}

int RollView::markerAt (juce::Point<float> where, bool* onName) const
{
    if (onName != nullptr) *onName = false;
    for (int i = 0; i < (int) markers.size(); ++i)
        if (markers[(size_t) i].nameBox.contains (where))
        {
            if (onName != nullptr) *onName = true;
            return i;
        }
    int found = -1;
    double nearest = 4.5;
    for (int i = 0; i < (int) markers.size(); ++i)
    {
        const double distance = std::abs (xOf (markers[(size_t) i].ms) - (double) where.x);
        if (distance < nearest) { nearest = distance; found = i; }
    }
    return found;
}

juce::Rectangle<int> RollView::markerNameBounds (int marker) const
{
    if (marker < 0 || marker >= (int) markers.size()) return {};
    const auto& m = markers[(size_t) marker];
    if (! m.nameBox.isEmpty()) return m.nameBox.getSmallestIntegerContainer();
    return juce::Rectangle<int> (juce::roundToInt (xOf (m.ms)) + 4, rollArea().getY() + 2, 120, 20);
}

int RollView::voiceLeftAt (juce::Point<float> where, bool* onName) const
{
    if (onName != nullptr) *onName = false;
    for (const auto& v : voices)
        if (! v.place.hidden && nameBounds (v).expanded (2.0f).contains (where))
        {
            if (onName != nullptr) *onName = true;
            return v.place.voice;
        }
    for (const auto& v : voices)
    {
        if (v.place.hidden || ! v.place.ownsStaves) continue;
        const float top = (float) yOf (v.place.offset + v.place.clef.topUnits()), bottom = (float) yOf (v.place.offset + v.place.clef.bottomUnits());
        if (where.y >= top - 3.0f && where.y <= bottom + 3.0f) return v.place.voice;
    }
    return -1;
}

juce::Rectangle<int> RollView::voiceNameBounds (int voice) const
{
    for (const auto& v : voices)
        if (v.place.voice == voice && ! v.place.hidden) return nameBounds (v).getSmallestIntegerContainer();
    return {};
}

juce::Rectangle<float> RollView::nameBounds (const VoiceItem& v) const
{
    const float topY = (float) yOf (v.place.offset + v.place.clef.topUnits()), bottomY = (float) yOf (v.place.offset + v.place.clef.bottomUnits());
    const float middle = (topY + bottomY) * 0.5f;
    const float left = compactTags ? 4.0f + smallTag + 2.0f : 4.0f, width = nameColumn() - 4.0f - left;
    if (v.place.numParts <= 1) return { left, middle - 10.0f, width, 20.0f };

    // Voices that share their staves (bach's voice ensemble): their names one under the other beside the staves, as in bach.roll.
    const float row = voiceTags.isEmpty() || compactTags ? 15.0f : 29.0f;
    return { left, middle - 0.5f * row * (float) v.place.numParts + row * (float) v.place.partIndex, width, 15.0f };
}

double RollView::zeroPad() const
{
    // Between the clefs and time zero: room for the heads and the accidentals of the chords that begin the roll.
    return juce::jmax (4.0, startReach + 0.4) * spacePixels();
}

int RollView::paperTop() const
{
    return rulerHeight + (stripShown ? ProportionStripView::stripHeight : 0);
}

void RollView::setProportionStripShown (bool shouldShow)
{
    if (shouldShow == stripShown) return;
    stripShown = shouldShow;
    stripView.setVisible (shouldShow);
    viewChanged();
}

void RollView::refreshProportions()
{
    stripView.refresh();
    overlayLayer.repaint();
}

std::vector<double> RollView::timesInView() const
{
    // What a mark or the span's end catches on: the playhead, the loop, the markers, and where the notes in view
    // begin and end (left out when there are very many of them).
    std::vector<double> out { playheadMs, rollLength };
    if (loopEndMs > loopStartMs) { out.push_back (loopStartMs); out.push_back (loopEndMs); }
    for (const auto& m : markers) out.push_back (m.ms);
    const auto area = rollArea();
    const double from = timeAt (area.getX()), to = timeAt (area.getRight());
    std::vector<double> notes;
    for (const auto& v : voices)
        for (const auto& c : v.chords)
        {
            if (c.onset > to) break;
            if (c.end < from) continue;
            notes.push_back (c.onset);
            for (const auto& n : c.notes) notes.push_back (n.end);
            if (notes.size() > 6000) return out;
        }
    out.insert (out.end(), notes.begin(), notes.end());
    return out;
}

juce::Rectangle<int> RollView::rollArea() const
{
    return getLocalBounds().withTrimmedTop (paperTop()).withTrimmedLeft (headerWidth())
                           .withTrimmedRight (barThickness).withTrimmedBottom (barThickness);
}

double RollView::xOf (double ms) const
{
    return rollArea().getX() + zeroPad() + (ms - scrollMs) * pixelsPerMs();
}

double RollView::timeAt (double x) const
{
    return scrollMs + (x - rollArea().getX() - zeroPad()) / pixelsPerMs();
}

double RollView::yOf (double units) const
{
    return paperTop() + units * pixelsPerUnit() - scrollY;
}

juce::String RollView::describeView() const
{
    return "across " + juce::String (juce::roundToInt (zoomX * 100.0)) + " %   down " + juce::String (juce::roundToInt (zoomY * 100.0)) + " %";
}

// --- Zoom and scroll ----------------------------------------------------------------

void RollView::setHorizontalZoom (double zoom, double anchorX)
{
    const auto area = rollArea();
    if (anchorX < area.getX()) anchorX = area.getX() + zeroPad();
    const double time = timeAt (anchorX);
    zoomX = juce::jlimit (minZoomX, maxZoomX, zoom);
    scrollMs = time - (anchorX - area.getX() - zeroPad()) / pixelsPerMs();
    viewChanged();
}

void RollView::setVerticalZoom (double zoom, double anchorY)
{
    if (anchorY < paperTop()) anchorY = paperTop();
    const double units = (anchorY - paperTop() + scrollY) / pixelsPerUnit();
    const double timeLeft = scrollMs;                   // the header widens with the zoom; keep the time at the left edge
    zoomY = juce::jlimit (minZoomY, maxZoomY, zoom);
    scrollY = units * pixelsPerUnit() - (anchorY - paperTop());
    scrollMs = timeLeft;
    viewChanged();
}

void RollView::zoomToFit()
{
    if (! hasRoll()) return;
    const auto area = rollArea();
    zoomY = juce::jlimit (minZoomY, 1.5, (area.getHeight() - 10.0) / juce::jmax (1.0, heightUnits));
    const auto after = rollArea();
    zoomX = juce::jlimit (minZoomX, maxZoomX, (after.getWidth() - 5.0 * spacePixels()) / juce::jmax (1.0, rollLength * 0.1));
    scrollMs = scrollY = 0.0;
    viewChanged();
}

void RollView::viewChanged()
{
    updateTagLayout();
    const auto area = rollArea();
    const double visibleMs = area.getWidth() / pixelsPerMs();
    scrollMs = juce::jlimit (0.0, juce::jmax (0.0, rollLength + tailMs - visibleMs), scrollMs);
    scrollY = juce::jlimit (0.0, juce::jmax (0.0, heightUnits * pixelsPerUnit() + 20.0 - area.getHeight()), scrollY);
    updateScrollBars();
    paperLayer.repaint();
    overlayLayer.repaint();
    stripView.repaint();
    if (onViewChanged) onViewChanged();
}

void RollView::updateScrollBars()
{
    const auto area = rollArea();
    const double visibleMs = area.getWidth() / pixelsPerMs();
    horizontalBar.setRangeLimits (0.0, juce::jmax (visibleMs, rollLength + tailMs), juce::dontSendNotification);
    horizontalBar.setCurrentRange (scrollMs, visibleMs, juce::dontSendNotification);
    verticalBar.setRangeLimits (0.0, juce::jmax ((double) area.getHeight(), heightUnits * pixelsPerUnit() + 20.0), juce::dontSendNotification);
    verticalBar.setCurrentRange (scrollY, area.getHeight(), juce::dontSendNotification);
}

void RollView::scrollBarMoved (juce::ScrollBar* bar, double newRangeStart)
{
    if (bar == &horizontalBar) scrollMs = newRangeStart;
    else                       scrollY = newRangeStart;
    paperLayer.repaint();
    overlayLayer.repaint();
    stripView.repaint();
    if (onViewChanged) onViewChanged();
}

void RollView::resized()
{
    paperLayer.setBounds (getLocalBounds());
    overlayLayer.setBounds (getLocalBounds());
    stripView.setBounds (0, rulerHeight, getWidth() - barThickness, ProportionStripView::stripHeight);
    auto area = getLocalBounds();
    verticalBar.setBounds (area.removeFromRight (barThickness).withTrimmedBottom (barThickness));
    horizontalBar.setBounds (area.removeFromBottom (barThickness));
    viewChanged();
}

void RollView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (! hasRoll()) return;

    // Which added key makes the wheel zoom comes from the keys table (stage 4a).
    if (mouseIs ("mouse.wheel.zoom", e.mods))
    {
        setHorizontalZoom (zoomX * std::pow (2.0, wheel.deltaY * 2.0), e.position.x);
        return;
    }
    if (mouseIs ("mouse.wheel.staves", e.mods))
    {
        setVerticalZoom (zoomY * std::pow (2.0, wheel.deltaY * 2.0), e.position.y);
        return;
    }

    double dx = wheel.deltaX, dy = wheel.deltaY;
    if (e.mods.isShiftDown() && std::abs (dx) < 1.0e-6) { dx = dy; dy = 0.0; }
    scrollMs -= dx * 400.0 / pixelsPerMs();
    scrollY -= dy * 400.0;
    viewChanged();
}

void RollView::mouseMagnify (const juce::MouseEvent& e, float scaleFactor)
{
    if (hasRoll()) setHorizontalZoom (zoomX * scaleFactor, e.position.x);
}

// --- Drawing ------------------------------------------------------------------------

void RollView::paint (juce::Graphics& g)
{
    g.fillAll (paper);      // the layers cover it
}

void RollView::paintPaper (juce::Graphics& g)
{
    const double began = juce::Time::getMillisecondCounterHiRes();
    notesDrawn = 0;
    g.fillAll (paper);

    const auto area = rollArea();
    if (hasRoll() && ! area.isEmpty())
    {
        {
            juce::Graphics::ScopedSaveState state (g);
            g.reduceClipRegion (area);

            // The time grid behind everything.
            if (beatGridIsOn())
            {
                // Stage 11e: the note values inside the beats of the bars. A line that would stand closer than four
                // pixels to the one before it is left out, a beat never.
                const double from = timeAt (area.getX()), to = timeAt (area.getRight());
                float lastX = -1.0e9f;
                auto beat = std::lower_bound (beatStarts.begin(), beatStarts.end(), from - 1.0e-6);
                for (auto line = std::lower_bound (beatLines.begin(), beatLines.end(), from); line != beatLines.end() && *line <= to; ++line)
                {
                    while (beat != beatStarts.end() && *beat < *line - 1.0e-6) ++beat;
                    const bool isBeat = beat != beatStarts.end() && std::abs (*beat - *line) < 1.0e-6;
                    const float x = (float) xOf (*line);
                    if (! isBeat && x - lastX < 4.0f) continue;
                    g.setColour (isBeat ? gridMajor : gridMinor);
                    g.fillRect (juce::Rectangle<float> (x - 0.5f, (float) area.getY(), 1.0f, (float) area.getHeight()));
                    lastX = x;
                }
            }
            else
            {
                double major = 1.0, minor = 0.5;
                gridSteps (major, minor);
                const double first = std::floor (timeAt (area.getX()) / 1000.0 / minor) * minor;
                for (double t = juce::jmax (0.0, first); xOf (t * 1000.0) < area.getRight(); t += minor)
                {
                    const bool isMajor = std::abs (t / major - std::round (t / major)) < 1.0e-6;
                    g.setColour (isMajor ? gridMajor : gridMinor);
                    g.fillRect (juce::Rectangle<float> ((float) xOf (t * 1000.0) - 0.5f, (float) area.getY(), 1.0f, (float) area.getHeight()));
                }
            }

            // The loop region over the staves, when play goes round it.
            if (loopShownOn && loopEndMs > loopStartMs)
            {
                const float x1 = (float) xOf (loopStartMs), x2 = (float) xOf (loopEndMs);
                g.setColour (loopColour.withAlpha (0.10f));
                g.fillRect (juce::Rectangle<float> (x1, (float) area.getY(), x2 - x1, (float) area.getHeight()));
                g.setColour (loopColour.withAlpha (0.8f));
                g.fillRect (juce::Rectangle<float> (x1 - 0.5f, (float) area.getY(), 1.0f, (float) area.getHeight()));
                g.fillRect (juce::Rectangle<float> (x2 - 0.5f, (float) area.getY(), 1.0f, (float) area.getHeight()));
            }

            paintStaves (g, area.getX(), area.getRight());
            paintBars (g, area, false);         // stage 11a
            paintMarkers (g, area, false);
            paintNotes (g, area);
            paintTexts (g, area);
            paintMarkers (g, area.withTrimmedTop (barStripHeight()), true);     // (the names stand under the bars' numbers)
            paintBars (g, area, true);
        }
        paintHeader (g, { 0, paperTop(), headerWidth(), area.getHeight() });
        paintRuler (g, { 0, 0, getWidth() - barThickness, rulerHeight });

        // The loop region in the ruler: always shown when there is one, stronger when play goes round it.
        if (loopEndMs > loopStartMs)
        {
            juce::Graphics::ScopedSaveState state (g);
            g.reduceClipRegion (area.getX(), 0, area.getWidth(), rulerHeight);
            const float x1 = (float) xOf (loopStartMs), x2 = (float) xOf (loopEndMs);
            g.setColour (loopColour.withAlpha (loopShownOn ? 0.45f : 0.18f));
            g.fillRect (juce::Rectangle<float> (x1, 0.0f, x2 - x1, (float) rulerHeight));
            g.setColour (loopColour.withAlpha (loopShownOn ? 1.0f : 0.5f));
            g.fillRect (juce::Rectangle<float> (x1 - 1.0f, 0.0f, 2.0f, (float) rulerHeight));
            g.fillRect (juce::Rectangle<float> (x2 - 1.0f, 0.0f, 2.0f, (float) rulerHeight));
            // The bar under the loop region (stage 4a): dragged, it moves the whole loop.
            g.setColour (loopColour.darker (0.35f).withAlpha (loopShownOn ? 1.0f : 0.6f));
            g.fillRect (juce::Rectangle<float> (x1, (float) (rulerHeight - loopBarHeight), x2 - x1, (float) loopBarHeight - 1.0f));
        }
    }

    // The corner between the two scroll bars.
    g.setColour (Theme::panel);
    g.fillRect (getWidth() - barThickness, getHeight() - barThickness, barThickness, barThickness);

    if (showTimes && hasRoll())
    {
        const double took = juce::Time::getMillisecondCounterHiRes() - began;
        const juce::String text = "drawn in " + juce::String (took, 1) + " ms (" + juce::String (notesDrawn) + " notes in view); notation worked out in "
                                  + juce::String (rebuildMs, 1) + " ms";
        const auto font = Theme::font (11.0f);
        const auto box = juce::Rectangle<int> (4, getHeight() - barThickness - 20, juce::roundToInt (juce::GlyphArrangement::getStringWidth (font, text)) + 12, 18);
        g.setColour (paper.withAlpha (0.9f));
        g.fillRect (box);
        g.setColour (juce::Colour (0xff555555));
        g.setFont (font);
        g.drawText (text, box.reduced (6, 0), juce::Justification::centredLeft, false);
    }
}

// --- The playhead and the loop (stage 2d) ------------------------------------------

juce::Rectangle<int> RollView::playheadStrip (double ms) const
{
    const int x = juce::roundToInt (xOf (ms));
    return { x - 8, 0, 16, getHeight() - barThickness };
}

void RollView::setPlayhead (double ms, bool showTime)
{
    if (std::abs (ms - playheadMs) < 1.0e-6 && showTime == playheadShowsTime) return;
    // Only the strip of the playhead is drawn again, with the time that rides on it: see PlayheadFlag.h.
    const int right = rollArea().getRight();
    const auto strip = [this, right] (double at)
    {
        auto area = playheadStrip (at);
        return playheadShowsTime ? area.getUnion (playheadflag::bounds (juce::roundToInt (xOf (at)), 0, right)) : area;
    };
    overlayLayer.repaint (strip (playheadMs));
    playheadMs = ms;
    playheadShowsTime = showTime;
    overlayLayer.repaint (strip (playheadMs));
}

void RollView::paintOverlay (juce::Graphics& g)
{
    if (! hasRoll()) return;
    const auto area = rollArea();

    // Stage 4a: the rectangle of a selection being dragged, and the band of "zoom into the region".
    if (dragged && gesture == Gesture::rectangle)
    {
        const auto box = rectangleBox().getIntersection (area.toFloat().expanded (2.0f, 2.0f));
        g.setColour (ink.withAlpha (0.06f));
        g.fillRect (box);
        g.setColour (ink.withAlpha (0.55f));
        g.drawRect (box, 1.0f);
    }
    else if (dragged && (gesture == Gesture::zoomIn || gesture == Gesture::zoomOut))
    {
        const float x1 = juce::jlimit ((float) area.getX(), (float) area.getRight(), juce::jmin (pressedAt.x, draggedTo.x));
        const float x2 = juce::jlimit ((float) area.getX(), (float) area.getRight(), juce::jmax (pressedAt.x, draggedTo.x));
        g.setColour (regionColour.withAlpha (gesture == Gesture::zoomIn ? 0.14f : 0.07f));
        g.fillRect (juce::Rectangle<float> (x1, (float) area.getY(), x2 - x1, (float) area.getHeight()));
        g.setColour (regionColour.withAlpha (0.8f));
        g.fillRect (juce::Rectangle<float> (x1 - 0.5f, (float) area.getY(), 1.0f, (float) area.getHeight()));
        g.fillRect (juce::Rectangle<float> (x2 - 0.5f, (float) area.getY(), 1.0f, (float) area.getHeight()));
    }

    if (dilationShown) paintDilation (g);
    paintLinearCursor (g);

    // Stage 13a.2: the lines of the proportion strip go on through the paper: the lines with a written fraction
    // faintly, the series in their green, the frame's ends, and the marks dashed.
    if (stripShown)
    {
        using Kind = ProportionStripView::Through::Kind;
        const float top = (float) area.getY(), height = (float) area.getHeight();
        for (const auto& line : stripView.throughLines())
        {
            const float at = (float) xOf (line.ms);
            if (at < (float) area.getX() - 1.0f || at > (float) area.getRight() + 1.0f) continue;
            if (line.kind == Kind::mark)
            {
                g.setColour (ProportionStripView::markColour.withAlpha (0.85f));
                for (float y = top; y < top + height; y += 7.0f) g.fillRect (juce::Rectangle<float> (at - 0.5f, y, 1.0f, 4.0f));
                continue;
            }
            g.setColour (line.kind == Kind::series ? ProportionStripView::seriesColour.withAlpha (0.4f)
                         : line.kind == Kind::frameEnd ? ink.withAlpha (0.35f)
                         : ink.withAlpha (line.kind == Kind::plain ? 0.2f : 0.1f));
            g.fillRect (juce::Rectangle<float> (at - 0.5f, top, 1.0f, height));
        }
    }

    const float x = (float) xOf (playheadMs);
    if (x < (float) area.getX() - 1.0f || x > (float) area.getRight() + 1.0f) return;

    // bach's play colour, a shade darker so that it reads on paper.
    g.setColour (playColour.darker (0.15f));
    g.fillRect (juce::Rectangle<float> (x - 0.75f, 0.0f, 1.5f, (float) area.getBottom()));
    juce::Path flag;
    flag.addTriangle (x - 6.0f, 0.0f, x + 6.0f, 0.0f, x, 9.0f);
    g.fillPath (flag);
    if (playheadShowsTime)
        playheadflag::draw (g, playheadflag::bounds (juce::roundToInt (x), 0, area.getRight()), playheadMs, playColour.darker (0.05f));
}

void RollView::turnPageTo (double ms)
{
    const auto area = rollArea();
    const double x = xOf (ms);
    if (x >= area.getX() && x <= area.getRight() - 2) return;
    scrollMs = ms;
    viewChanged();
}

void RollView::setLoop (double startMs, double endMs, bool on)
{
    if (std::abs (startMs - loopStartMs) < 1.0e-6 && std::abs (endMs - loopEndMs) < 1.0e-6 && on == loopShownOn) return;
    loopStartMs = startMs;
    loopEndMs = endMs;
    loopShownOn = on;
    paperLayer.repaint();
}

void RollView::setVoiceTags (const juce::StringArray& tags, const juce::StringArray& instruments)
{
    if (tags == voiceTags && instruments == voiceInstruments) return;
    const float widestBefore = widestTag;
    const bool hadTags = ! voiceTags.isEmpty();
    voiceTags = tags;
    voiceInstruments = instruments;
    widestTag = 0.0f;
    for (int i = 0; i < voiceInstruments.size() && i < voiceTags.size(); ++i)
        if (voiceInstruments[i].isNotEmpty())
            widestTag = juce::jmax (widestTag, juce::jmin (150.0f, juce::GlyphArrangement::getStringWidth (Theme::font (10.5f), tagText (i)) + 12.0f));
    const bool widthChanges = hadTags == voiceTags.isEmpty() || std::abs (widestTag - widestBefore) > 0.5f;
    updateTagLayout();
    if (widthChanges) viewChanged();        // the names' column gets room for the tags
    paperLayer.repaint();
}

juce::Rectangle<float> RollView::tagBounds (const VoiceItem& v) const
{
    const auto name = nameBounds (v);
    // Staves close together: a small tag with one letter, left of the name.
    if (compactTags) return { 4.0f, name.getCentreY() - 6.5f, smallTag, 13.0f };

    // Under the name, in the middle of the names' column. (Stage 7b: wider when it names its instrument.)
    const bool namesIt = v.place.voice < voiceInstruments.size() && voiceInstruments[v.place.voice].isNotEmpty();
    const float width = namesIt ? juce::jmin (150.0f, name.getWidth(), juce::GlyphArrangement::getStringWidth (Theme::font (10.5f), tagText (v.place.voice)) + 12.0f)
                                : juce::jmin (64.0f, name.getWidth());
    const bool shared = v.place.numParts > 1;
    return { name.getCentreX() - 0.5f * width, name.getBottom() + (shared ? -1.0f : 1.0f), width, shared ? 13.0f : 15.0f };
}

// --- The mouse (stage 2d: the ruler; stage 4a: selecting and the rest) ----------------

int RollView::addedKeys (const juce::ModifierKeys& mods)                               { return keys::addedKeys (mods); }
bool RollView::mouseIs (const char* gestureName, const juce::ModifierKeys& mods) const  { return keys::mouseIs (bindings, gestureName, mods); }

RollView::NotePlace RollView::placeOf (const VoiceItem& v, const ChordItem& c, const NoteItem& n) const
{
    // As paintNotes draws it.
    const float space = spacePixels();
    NotePlace p;
    p.headWidth = MusicFont::get().noteheadWidth() * space;
    p.stemX = (float) xOf (c.onset) + (float) c.direction * 0.5f * p.headWidth;
    p.y = (float) yOf (n.units);
    p.headLeft = p.stemX + n.headLeft * space;
    p.lineStart = p.headLeft + p.headWidth - 0.08f * space;
    p.lineEnd = (float) xOf (n.end);
    p.tailY = n.glide.empty() ? p.y : (float) yOf (v.place.offset + v.place.clef.unitsOf (n.glide.back().steps));
    return p;
}

RollView::Hit RollView::hitAt (juce::Point<float> point) const
{
    Hit head, line, stem, tail, glidePoint;
    if (! rollArea().toFloat().contains (point)) return head;
    const float space = spacePixels();
    const double fromMs = timeAt (point.x - 4.0 * space), toMs = timeAt (point.x + 4.0 * space);
    const float reach = juce::jmax (3.0f, space / 3.0f);

    for (const auto& v : voices)
    {
        if (v.place.hidden) continue;
        for (const auto& c : v.chords)
        {
            if (c.end < fromMs || c.onset > toMs) continue;
            for (const auto& n : c.notes)
            {
                const auto p = placeOf (v, c, n);
                const maket::NoteRef ref { v.place.voice, c.index, n.index };
                if (juce::Rectangle<float> (p.headLeft, p.y - 0.5f * space, p.headWidth, space).expanded (1.5f).contains (point))
                    head = { Part::head, ref };
                // The tail: the last few pixels of the duration line (stage 4b).
                if (std::abs (point.x - p.lineEnd) <= 4.0f && std::abs (point.y - p.tailY) <= reach + 1.0f && p.lineEnd > p.lineStart + 2.0f)
                    tail = { Part::tail, ref };

                if (n.glide.empty())
                {
                    if (point.x >= p.lineStart - 1.0f && point.x <= p.lineEnd + 3.0f && std::abs (point.y - p.y) <= reach)
                        line = { Part::line, ref };
                }
                else
                {
                    // A glide: from point to point, as straight pieces (near enough for a click).
                    const double onsetX = xOf (c.onset), length = (double) p.lineEnd - onsetX;
                    juce::Point<float> from (p.lineStart, p.y);
                    for (size_t i = 1; i < n.glide.size(); ++i)
                    {
                        const juce::Point<float> to ((float) (onsetX + n.glide[i].position * length),
                                                     (float) yOf (v.place.offset + v.place.clef.unitsOf (n.glide[i].steps)));
                        juce::Point<float> nearest;
                        if (juce::Line<float> (from, to).getDistanceFromPoint (point, nearest) <= reach + 1.0f) line = { Part::line, ref };
                        // Stage 4e.2: the diamond of a point between head and tail.
                        if (i + 1 < n.glide.size() && std::abs (point.x - to.x) <= 0.3f * space + 2.0f && std::abs (point.y - to.y) <= 0.5f * space + 2.0f)
                            glidePoint = { Part::point, ref, (int) i };
                        from = to;
                    }
                }
            }

            const float stemX = (float) xOf (c.onset) + (float) c.direction * 0.5f * MusicFont::get().noteheadWidth() * space;
            const float y1 = (float) yOf (c.stemFromUnits), y2 = (float) yOf (c.stemToUnits);
            if (std::abs (point.x - stemX) <= 3.0f && point.y >= juce::jmin (y1, y2) && point.y <= juce::jmax (y1, y2) && ! c.notes.empty())
                stem = { Part::stem, { v.place.voice, c.index, c.notes.front().index } };
        }
    }
    return head.part != Part::none ? head : glidePoint.part != Part::none ? glidePoint : tail.part != Part::none ? tail
         : stem.part != Part::none ? stem : line;
}

maket::RollSelection RollView::notesIn (juce::Rectangle<float> box) const
{
    maket::RollSelection found;
    const float space = spacePixels();
    const double fromMs = timeAt (box.getX() - 4.0 * space), toMs = timeAt (box.getRight() + 4.0 * space);
    for (const auto& v : voices)
    {
        if (v.place.hidden) continue;
        for (const auto& c : v.chords)
        {
            if (c.onset < fromMs || c.onset > toMs) continue;
            for (const auto& n : c.notes)
            {
                const auto p = placeOf (v, c, n);
                // bach takes a note whose head lies in the rectangle.
                if (box.intersects (juce::Rectangle<float> (p.headLeft, p.y - 0.5f * space, p.headWidth, space)))
                    found.notes.insert ({ v.place.voice, c.index, n.index });
            }
        }
    }
    return found;
}

RollView::LoopPart RollView::loopPartAt (juce::Point<float> point) const
{
    if (loopEndMs <= loopStartMs || point.y < 0.0f || point.y >= (float) rulerHeight) return LoopPart::none;
    const float x1 = (float) xOf (loopStartMs), x2 = (float) xOf (loopEndMs);
    const bool nearStart = std::abs (point.x - x1) <= 5.0f, nearEnd = std::abs (point.x - x2) <= 5.0f;
    if (nearStart && nearEnd) return point.x < 0.5f * (x1 + x2) ? LoopPart::start : LoopPart::end;
    if (nearStart) return LoopPart::start;
    if (nearEnd)   return LoopPart::end;
    return point.x > x1 && point.x < x2 && point.y >= (float) (rulerHeight - loopBarHeight - 1) ? LoopPart::bar : LoopPart::none;
}

namespace
{
    /** bach's pointer for a trim: a square bracket, [ at the start of a note and ] at its end (stage 4c.1, Joost's
        wish at the test of 4b). Drawn at twice its size, for sharp screens; the pointer's point is the bracket's bar. */
    juce::MouseCursor bracketPointer (bool opening)
    {
        juce::Image image (juce::Image::ARGB, 44, 44, true);
        juce::Graphics g (image);
        const float bar = opening ? 18.0f : 26.0f, arm = opening ? 9.0f : -9.0f;
        juce::Path bracket;
        bracket.startNewSubPath (bar + arm, 8.0f);
        bracket.lineTo (bar, 8.0f);
        bracket.lineTo (bar, 36.0f);
        bracket.lineTo (bar + arm, 36.0f);
        g.setColour (juce::Colours::white);
        g.strokePath (bracket, juce::PathStrokeType (7.0f, juce::PathStrokeType::mitered, juce::PathStrokeType::square));
        g.setColour (juce::Colours::black);
        g.strokePath (bracket, juce::PathStrokeType (3.2f, juce::PathStrokeType::mitered, juce::PathStrokeType::square));
        // The pointer's point is given in the size the image is shown at (half of what is drawn). Given in drawn
        // pixels (stage 4c.1) it lay on the image's lower edge, and the Mac then showed no bracket at all.
        return juce::MouseCursor (image, (int) (bar / 2.0f), 11, 2.0f);
    }

    /** The pointers of the glide gestures (Joost's wish at the test of 4e.2: the pointer should say that the mouse
        is in "bend" mode). 0: bend a segment, an arc with an arrow up and down; 1: add a point, a diamond with a
        plus; 2: delete a point, a diamond with a cross. Drawn at twice their size, as the brackets. */
    juce::MouseCursor glidePointer (int which)
    {
        juce::Image image (juce::Image::ARGB, 44, 44, true);
        juce::Graphics g (image);
        juce::Path shape, sign;
        if (which == 0)
        {
            shape.startNewSubPath (5.0f, 31.0f);
            shape.quadraticTo (22.0f, 9.0f, 39.0f, 31.0f);                     // the bent line
            sign.startNewSubPath (22.0f, 4.0f);   sign.lineTo (22.0f, 40.0f);  // the way of the hand
            sign.startNewSubPath (17.0f, 9.0f);   sign.lineTo (22.0f, 4.0f);   sign.lineTo (27.0f, 9.0f);
            sign.startNewSubPath (17.0f, 35.0f);  sign.lineTo (22.0f, 40.0f);  sign.lineTo (27.0f, 35.0f);
        }
        else
        {
            shape.startNewSubPath (16.0f, 14.0f);
            shape.lineTo (24.0f, 22.0f);  shape.lineTo (16.0f, 30.0f);  shape.lineTo (8.0f, 22.0f);
            shape.closeSubPath();                                               // the point
            if (which == 1)
            {
                sign.startNewSubPath (33.0f, 6.0f);   sign.lineTo (33.0f, 18.0f);
                sign.startNewSubPath (27.0f, 12.0f);  sign.lineTo (39.0f, 12.0f);
            }
            else
            {
                sign.startNewSubPath (28.0f, 7.0f);   sign.lineTo (38.0f, 17.0f);
                sign.startNewSubPath (38.0f, 7.0f);   sign.lineTo (28.0f, 17.0f);
            }
        }
        const juce::PathStrokeType halo (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        const juce::PathStrokeType line (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        g.setColour (juce::Colours::white);
        g.strokePath (shape, halo);
        g.strokePath (sign, halo);
        if (which != 0) g.fillPath (shape);         // the diamond: white inside
        g.setColour (juce::Colours::black);
        g.strokePath (shape, line);
        g.strokePath (sign, line);
        // The pointer's point, in the size the image is shown at: the middle of the arc, or of the diamond.
        return which == 0 ? juce::MouseCursor (image, 11, 11, 2.0f) : juce::MouseCursor (image, 8, 11, 2.0f);
    }

    const juce::MouseCursor& bendPointer()          { static const juce::MouseCursor pointer = glidePointer (0); return pointer; }
    const juce::MouseCursor& addPointPointer()      { static const juce::MouseCursor pointer = glidePointer (1); return pointer; }
    const juce::MouseCursor& deletePointPointer()   { static const juce::MouseCursor pointer = glidePointer (2); return pointer; }

    const juce::MouseCursor& trimStartPointer()     { static const juce::MouseCursor pointer = bracketPointer (true);  return pointer; }
    const juce::MouseCursor& trimEndPointer()       { static const juce::MouseCursor pointer = bracketPointer (false); return pointer; }
}

void RollView::mouseMove (const juce::MouseEvent& e)
{
    updatePointer (e.position, e.mods);
}

void RollView::modifierKeysChanged (const juce::ModifierKeys& mods)
{
    // The trim keys pressed or let go while the mouse rests on a note: the pointer says so at once.
    if (gesture == Gesture::none && isMouseOver (true)) updatePointer (getMouseXYRelative().toFloat(), mods);
}

void RollView::updatePointer (juce::Point<float> at, const juce::ModifierKeys& mods)
{
    // In the ruler the ends of the loop and the bar under it show that they can be dragged.
    const auto part = hasRoll() && addedKeys (mods) == 0 ? loopPartAt (at) : LoopPart::none;
    auto shape = part == LoopPart::start || part == LoopPart::end ? juce::MouseCursor::LeftRightResizeCursor
                 : part == LoopPart::bar ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor;

    // Stage 4b: the handles of the dilation rectangle, and a note's tail.
    if (hasRoll() && part == LoopPart::none && at.y >= (float) paperTop())
    {
        switch (dilationShown ? dilationPartAt (at) : DilationPart::none)
        {
            case DilationPart::body:        shape = juce::MouseCursor::DraggingHandCursor; break;
            case DilationPart::left:
            case DilationPart::right:       shape = juce::MouseCursor::LeftRightResizeCursor; break;
            case DilationPart::top:
            case DilationPart::bottom:      shape = juce::MouseCursor::UpDownResizeCursor; break;
            case DilationPart::topLeft:     shape = juce::MouseCursor::TopLeftCornerResizeCursor; break;
            case DilationPart::topRight:    shape = juce::MouseCursor::TopRightCornerResizeCursor; break;
            case DilationPart::bottomLeft:  shape = juce::MouseCursor::BottomLeftCornerResizeCursor; break;
            case DilationPart::bottomRight: shape = juce::MouseCursor::BottomRightCornerResizeCursor; break;
            case DilationPart::none:
            {
                const auto on = hitAt (at).part;
                if (on == Part::tail) shape = juce::MouseCursor::LeftRightResizeCursor;
                if (on == Part::point) shape = juce::MouseCursor::UpDownLeftRightResizeCursor;      // stage 4e.2
                // With the key of a glide gesture held over a duration line, the pointer says what a press will do.
                {
                    const int held = addedKeys (mods);
                    const bool onLine = on == Part::line || on == Part::point || on == Part::tail;
                    if (held != 0 && on == Part::line && held == keys::mouseKeys (bindings, "mouse.roll.addPoint"))     { setMouseCursor (addPointPointer()); return; }
                    if (held != 0 && on == Part::point && held == keys::mouseKeys (bindings, "mouse.roll.deletePoint")) { setMouseCursor (deletePointPointer()); return; }
                    if (held != 0 && onLine && held == keys::mouseKeys (bindings, "mouse.roll.slope"))
                    {
                        // Only where there is a segment to bend: a note with glide points.
                        const auto hit = hitAt (at);
                        if (maket::edit::segmentAt (roll, hit.note, 0.5) >= 1) { setMouseCursor (bendPointer()); return; }
                    }
                }
                // With the trim keys held: a bracket, as in bach.
                if (addedKeys (mods) == keys::mouseKeys (bindings, "mouse.drag.trim"))
                {
                    if (on == Part::tail)                                   { setMouseCursor (trimEndPointer()); return; }
                    if (on == Part::head || on == Part::line || on == Part::stem)   { setMouseCursor (trimStartPointer()); return; }
                }
                break;
            }
        }
    }
    setMouseCursor (shape);
}

void RollView::mouseDown (const juce::MouseEvent& e)
{
    if (onPressed) onPressed();         // stage 4e.3: an open slot window closes at any press in the roll

    gesture = Gesture::none;
    dragged = false;
    stopTimer();
    pressedAt = draggedTo = lastMouse = e.position;
    scrollMsAtPress = scrollMs;
    scrollYAtPress = scrollY;
    pressedUnits = unitsAt (e.position.y);

    // A click on a voice's tag.
    if (hasRoll() && e.x < rollArea().getX() && e.y > paperTop() && onVoiceTagClicked)
        for (size_t i = 0; i < voices.size(); ++i)
            if (! voices[i].place.hidden && voices[i].place.voice < voiceTags.size()
                && tagBounds (voices[i]).expanded (2.0f).contains (e.position))
            {
                onVoiceTagClicked (voices[i].place.voice);
                return;
            }

    if (! hasRoll()) return;
    grabKeyboardFocus();

    // Stage 4e.6: a click on dynamics, lyrics or an annotation selects them, as in bach; with the key that adds to a
    // selection it joins the selected ones or leaves them.
    if (maket::TextRef text; ! e.mods.isPopupMenu() && e.y > paperTop() && textAt (e.position, text) && hitAt (e.position).part == Part::none)
    {
        maket::RollSelection next;
        if (mouseIs ("mouse.roll.add", e.mods))
        {
            next.texts = selected.texts;
            if (next.hasText (text)) next.texts.erase (text);
            else next.texts.insert (text);
        }
        else next.texts.insert (text);
        if (next != selected)
        {
            setSelection (next);
            if (onSelectionChanged) onSelectionChanged (next);
        }
        return;
    }

    // A click on a voice's name, or left of the paper on its staves (the clefs): the voice is selected, as in bach
    // (Joost at the test of 4e.2: "I can't seem to select voices in Maket itself"). Until now a voice could only
    // be reached with the keys, by going out from a chord.
    if (e.x < rollArea().getX() && e.y > paperTop())
    {
        bool onName = false;
        const int found = voiceLeftAt (e.position, &onName);
        if (found >= 0)
        {
            auto selectOnly = [this, found]
            {
                maket::RollSelection next;
                next.voice = found;
                if (next != selected)
                {
                    setSelection (next);
                    if (onSelectionChanged) onSelectionChanged (selected);
                }
            };
            // Stage 4f.1: the right button opens the voice's menu (4f.2: of the selected voices, when it is one of
            // them); a drag on the clefs with its key changes the space before the voice or after it (bach's ⇧-drag
            // and ⇧⌥-drag on a clef).
            if (e.mods.isRightButtonDown())
            {
                if (! selected.hasVoice (found)) selectOnly();
                if (onVoiceMenuWanted) onVoiceMenuWanted (found);
                return;
            }
            // Stage 4f.2 (Joost, 9 Dec): a click with the key that adds to a selection selects a further voice, or
            // takes one out. On the clefs that key is also the key of the space before a voice: a press that ends
            // without a drag is the click.
            const bool adds = mouseIs ("mouse.roll.add", e.mods);
            const bool before = mouseIs ("mouse.voice.spaceBefore", e.mods), after = mouseIs ("mouse.voice.spaceAfter", e.mods);
            if (! onName && (before || after))
            {
                gesture = Gesture::voiceSpace;
                spaceVoice = found;
                spaceAfter = after;
                dragBegun = false;
                voiceToggle = adds ? found : -1;
                if (! adds) selectOnly();
                setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
                return;
            }
            if (adds) toggleVoice (found);
            else selectOnly();
            return;
        }
        if (e.mods.isRightButtonDown()) return;
    }

    // Stage 4f.2: markers (bach's M29 to M32). A marker is taken by its name or by its line where no note lies.
    if (e.y > paperTop() && rollArea().contains (e.getPosition()) && hitAt (e.position).part == Part::none
        && ! (dilationShown && dilationPartAt (e.position) != DilationPart::none))
    {
        const int marker = markerAt (e.position);
        if (marker >= 0)
        {
            if (e.mods.isRightButtonDown()) { if (onMarkerMenuWanted) onMarkerMenuWanted (marker); return; }
            if (mouseIs ("mouse.marker.delete", e.mods)) { if (onMarkerDelete) onMarkerDelete (marker); return; }
            gesture = Gesture::marker;
            dragMarker = marker;
            markerCopies = mouseIs ("mouse.marker.duplicate", e.mods);
            markerAdds = mouseIs ("mouse.roll.add", e.mods);
            markerPressMs = timeAt (e.position.x);
            markerGrabMs = markers[(size_t) marker].ms - markerPressMs;
            dragBegun = false;
            setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
            return;
        }
        if (! e.mods.isRightButtonDown() && mouseIs ("mouse.marker.add", e.mods) && timeAt (e.position.x) >= 0.0)
        {
            if (onMarkerAdd) onMarkerAdd (timeAt (e.position.x));
            return;
        }
    }
    const auto area = rollArea();
    const bool rightButton = e.mods.isRightButtonDown();

    // --- The ruler: the playhead and the loop ---
    if (e.y < rulerHeight && e.x >= area.getX() && e.x < area.getRight())
    {
        if (rightButton) return;
        pressMs = juce::jlimit (0.0, rollLength, timeAt (e.x));
        loopStartAtPress = loopStartMs;
        loopEndAtPress = loopEndMs;
        if (mouseIs ("mouse.ruler.loop", e.mods))
        {
            gesture = Gesture::loopNew;
            loopAnchorMs = pressMs;
            return;
        }
        if (addedKeys (e.mods) != 0) return;
        switch (loopPartAt (e.position))
        {
            case LoopPart::start:   gesture = Gesture::loopStart; return;      // a click without a drag still sets the playhead: see mouseUp
            case LoopPart::end:     gesture = Gesture::loopEnd; return;
            case LoopPart::bar:     gesture = Gesture::loopMove; return;
            case LoopPart::none:    break;
        }
        gesture = Gesture::playhead;
        if (onPlayheadSet) onPlayheadSet (pressMs, false);
        return;
    }
    if (! area.contains (e.getPosition())) return;

    // --- The paper ---
    if (rightButton)
    {
        // The real right button only: with the control key the click is bach's, for later stages.
        const auto hit = hitAt (e.position);
        if (hit.part != Part::none)
        {
            const bool isIn = hit.part == Part::stem ? maket::edit::wholeChord (roll, selected, hit.note.voice, hit.note.chord) : selected.has (hit.note);
            if (! isIn)
            {
                maket::RollSelection only;
                if (hit.part == Part::stem) maket::edit::addChord (roll, only, hit.note.voice, hit.note.chord);
                else                        only.notes.insert (hit.note);
                setSelection (only);
                if (onSelectionChanged) onSelectionChanged (selected);
            }
        }
        if (onMenuWanted) onMenuWanted (hit.part == Part::none ? 0 : hit.part == Part::line || hit.part == Part::tail || hit.part == Part::point ? 2 : 1,
                                        hit.note, juce::jmax (0.0, timeAt (e.x)));
        return;
    }

    // --- Stage 4b: the dilation rectangle, when it shows ---
    effective = lastDragPoint = e.position;
    mainDirection = 0;
    dragBegun = sidewaysOpen = upDownOpen = copyWanted = removeOnUp = false;
    if (dilationShown)
    {
        const int held = addedKeys (e.mods);
        const bool dragKeys = held == 0 || held == keys::mouseKeys (bindings, "mouse.drag.constrain") || held == keys::mouseKeys (bindings, "mouse.drag.fine");
        dilationPart = dragKeys ? dilationPartAt (e.position) : DilationPart::none;
        if (dilationPart != DilationPart::none)
        {
            gesture = Gesture::dilation;
            dilationAtPress = dilation;
            pressedStaves = juce::jmax (0, maket::notation::voiceAtUnits (rollLayout, unitsAt (e.position.y)));
            return;
        }
        hideDilation();         // a click anywhere else takes it away
    }

    if (mouseIs ("mouse.roll.zoomIn", e.mods))      { gesture = Gesture::zoomIn; return; }
    if (mouseIs ("mouse.roll.zoomOut", e.mods))     { gesture = Gesture::zoomOut; return; }
    if (mouseIs ("mouse.roll.hand", e.mods) || mouseIs ("mouse.roll.handFine", e.mods))
    {
        gesture = Gesture::hand;
        handFine = mouseIs ("mouse.roll.handFine", e.mods);
        scrollMsAtPress = scrollMs;
        scrollYAtPress = scrollY;
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
        return;
    }

    const auto hit = hitAt (e.position);
    const int held = addedKeys (e.mods);
    selectionAtPress = selected;

    // The voice whose staves a note is drawn on: heights are measured there.
    const auto stavesOf = [this] (int voice)
    {
        int owner = juce::jlimit (0, juce::jmax (0, (int) rollLayout.voices.size() - 1), voice);
        while (owner > 0 && ! rollLayout.voices[(size_t) owner].ownsStaves) --owner;
        return owner;
    };
    // The pressed note becomes the selection unless it is part of it already.
    const auto selectPressed = [this, &hit]
    {
        const bool isIn = hit.part == Part::stem ? maket::edit::wholeChord (roll, selected, hit.note.voice, hit.note.chord) : selected.has (hit.note);
        if (isIn) return;
        maket::RollSelection only;
        if (hit.part == Part::stem) maket::edit::addChord (roll, only, hit.note.voice, hit.note.chord);
        else                        only.notes.insert (hit.note);
        setSelection (only);
        if (onSelectionChanged) onSelectionChanged (selected);
    };

    // --- Stage 4c.2: entry note by note. Its key and a click on a staff, not on a note, puts the cursor there;
    //     any other press of the mouse while the cursor stands ends it, and does nothing else (as in bach). ---
    if (hit.part == Part::none && mouseIs ("mouse.roll.linearEdit", e.mods))
    {
        const double units = unitsAt (e.position.y);
        const int voice = maket::notation::voiceAtUnits (rollLayout, units);
        if (voice >= 0 && timeAt (e.x) >= 0.0)
        {
            const auto& place = rollLayout.voices[(size_t) voice];
            const double within = units - place.offset;
            if (within >= place.clef.topUnits() - stepUnits && within <= place.clef.bottomUnits() + stepUnits)
            {
                const double cents = maket::notation::centsAtUnits (place, units);
                if (onLinearWanted) onLinearWanted (voice, timeAt (e.x), juce::roundToInt (maket::notation::stepAtCents (cents)));
                return;
            }
        }
    }
    if (linearCursor.on)
    {
        if (onLinearLeft) onLinearLeft();
        return;
    }

    // --- Stage 4b: delete, copy, velocity. Stage 4c.1: the click on empty paper that bach adds a chord with lets
    //     the selection sound instead (Joost, 1 Dec 2026); a chord is added with a double click. ---
    if (hit.part == Part::head && mouseIs ("mouse.roll.delete", e.mods))
    {
        if (onDeleteNote) onDeleteNote (hit.note);
        return;
    }
    if (hit.part == Part::none && mouseIs ("mouse.roll.sound", e.mods))
    {
        if (onSoundWanted) onSoundWanted();
        return;
    }
    // --- Stage 4e.2: glide points. As in bach: the added key and a click on a duration line makes a point, which
    //     can be dragged on at once; the delete key and a click on a point takes it away; the slope key and a drag
    //     on a duration line bends that segment. ---
    if (hit.part == Part::line && mouseIs ("mouse.roll.addPoint", e.mods))
    {
        const auto* chord = maket::edit::chordAt (roll, hit.note.voice, hit.note.chord);
        const auto* note = maket::edit::noteAt (roll, hit.note);
        if (chord == nullptr || note == nullptr || note->duration <= 0.0 || ! onAddPoint) return;
        const auto owner = hit.note;
        const int staves = stavesOf (owner.voice);
        const int made = onAddPoint (owner, (timeAt (e.x) - chord->onset) / note->duration);     // (the roll is another one after this)
        if (made < 1) return;
        maket::RollSelection only;
        pressedPoint = { owner.voice, owner.chord, owner.note, made };
        only.points.insert (pressedPoint);
        setSelection (only);
        if (onSelectionChanged) onSelectionChanged (selected);
        gesture = Gesture::points;
        pointMadeAtPress = true;
        pressedNote = owner;
        pressedStaves = staves;
        return;
    }
    if (hit.part == Part::point && mouseIs ("mouse.roll.deletePoint", e.mods))
    {
        if (onDeletePoint) onDeletePoint ({ hit.note.voice, hit.note.chord, hit.note.note, hit.point });
        return;
    }
    if ((hit.part == Part::line || hit.part == Part::point || hit.part == Part::tail) && mouseIs ("mouse.roll.slope", e.mods))
    {
        const auto* chord = maket::edit::chordAt (roll, hit.note.voice, hit.note.chord);
        const auto* note = maket::edit::noteAt (roll, hit.note);
        if (chord == nullptr || note == nullptr || note->duration <= 0.0) return;
        slopePoint = maket::edit::segmentAt (roll, hit.note, (timeAt (e.x) - chord->onset) / note->duration);
        if (slopePoint < 1) return;         // a straight line without points: a slope would not show
        slopeNote = hit.note;
        gesture = Gesture::slope;
        pressedNote = hit.note;
        return;
    }

    // (Stage 4e.2: the copy key on a duration line makes a glide point in bach, so a copy is dragged by a head or a stem.)
    if ((hit.part == Part::head || hit.part == Part::stem) && (mouseIs ("mouse.roll.copy", e.mods) || mouseIs ("mouse.roll.copyInto", e.mods)))
    {
        selectPressed();
        gesture = Gesture::notes;
        copyWanted = true;
        pressedNote = hit.note;
        pressedStaves = stavesOf (hit.note.voice);
        return;
    }
    if (hit.part == Part::head && mouseIs ("mouse.roll.velocity", e.mods))
    {
        selectPressed();
        gesture = Gesture::velocity;
        pressedNote = hit.note;
        return;
    }

    // --- Selecting, and dragging what is selected ---
    addingToSelection = mouseIs ("mouse.roll.add", e.mods);
    const bool dragKeys = held == 0 || held == keys::mouseKeys (bindings, "mouse.drag.constrain") || held == keys::mouseKeys (bindings, "mouse.drag.fine")
                          || held == keys::mouseKeys (bindings, "mouse.drag.trim");
    if (! addingToSelection && ! dragKeys) return;

    if (hit.part == Part::none)
    {
        if (held != 0 && ! addingToSelection) return;
        gesture = Gesture::rectangle;
        return;
    }

    pressedNote = hit.note;
    pressedStaves = stavesOf (hit.note.voice);
    if (hit.part == Part::tail && selected.has (hit.note))
    {
        // The tail of a selected note: the duration of all that is selected, and the pitch each glides to.
        gesture = Gesture::tail;
        return;
    }
    if (hit.part == Part::tail || hit.part == Part::point)
    {
        // Stage 4e.2, as bach: a glide point or a tail is selected by itself (the add key puts it with the points
        // already selected, or takes it out again when the mouse is let go without a drag), and what is selected
        // is dragged.
        pressedPoint = { hit.note.voice, hit.note.chord, hit.note.note, hit.part == Part::tail ? -1 : hit.point };
        pointMadeAtPress = false;
        auto next = selected;
        next.notes.clear();
        next.voice = -1;
        if (addingToSelection)
        {
            if (next.hasPoint (pressedPoint)) removeOnUp = true;
            else                              next.points.insert (pressedPoint);
        }
        else if (! next.hasPoint (pressedPoint))
        {
            next.points.clear();
            next.points.insert (pressedPoint);
        }
        gesture = Gesture::points;
        if (next != selected)
        {
            setSelection (next);
            if (onSelectionChanged) onSelectionChanged (selected);
        }
        return;
    }

    auto next = selected;
    const bool whole = maket::edit::wholeChord (roll, selected, hit.note.voice, hit.note.chord);
    const bool isIn = hit.part == Part::stem ? whole : selected.has (hit.note);
    if (addingToSelection)
    {
        // As bach: the add key puts the note in at once; a note that was in goes out when the mouse is let go
        // without a drag, so that the same key can also begin a drag of the selection.
        if (isIn) removeOnUp = true;
        else if (hit.part == Part::stem) maket::edit::addChord (roll, next, hit.note.voice, hit.note.chord);
        else { next.voice = -1; next.notes.insert (hit.note); }
    }
    else if (! isIn)
    {
        next.clear();
        if (hit.part == Part::stem) maket::edit::addChord (roll, next, hit.note.voice, hit.note.chord);     // the stem stands for the whole chord
        else                        next.notes.insert (hit.note);
    }
    // Stage 4d.2, bach's groups. A click on a chord of a group selects the whole group. A click on a chord of the
    // group when nothing but (part of) that group is selected takes that note alone, so that one member can be
    // changed by itself ("the second click on a group item", roll.c).
    const int group = maket::edit::groupAt (roll, hit.note);
    if (group > 0 && isIn && ! addingToSelection && maket::edit::groupOfAll (roll, selected) == group)
    {
        next.clear();
        if (hit.part == Part::stem) maket::edit::addChord (roll, next, hit.note.voice, hit.note.chord);
        else                        next.notes.insert (hit.note);
    }
    else if (group > 0 && ! isIn)
        next = maket::edit::withGroups (roll, next);
    gesture = Gesture::notes;
    if (next != selected)
    {
        setSelection (next);
        if (onSelectionChanged) onSelectionChanged (selected);
    }
}

RollView::Place RollView::placeAt (juce::Point<float> at) const
{
    Place place;
    if (! hasRoll() || ! rollArea().toFloat().contains (at) || at.y < (float) paperTop()) return place;
    place.ms = juce::jmax (0.0, timeAt (at.x));
    place.voice = maket::notation::voiceAtUnits (rollLayout, unitsAt (at.y));
    return place;
}

void RollView::mouseDoubleClick (const juce::MouseEvent& e)
{
    // Joost's addition to bach (M2): a double click on empty paper adds a chord. Since stage 4c.1 it is the only way
    // with the mouse: bach's click with the command key lets the selection sound in Maket.
    // Stage 4f.1, as bach: a double click on a voice's name types it.
    if (hasRoll() && ! e.mods.isRightButtonDown() && e.x < rollArea().getX() && e.y > paperTop())
    {
        bool onName = false;
        const int voice = voiceLeftAt (e.position, &onName);
        if (voice >= 0 && onName && onVoiceNameEditWanted) onVoiceNameEditWanted (voice);
        return;
    }
    // Stage 4f.2, as bach: a double click on a marker's name types it; on its line nothing is added.
    if (hasRoll() && ! e.mods.isRightButtonDown() && rollArea().contains (e.getPosition()) && e.y > paperTop() && hitAt (e.position).part == Part::none)
    {
        bool onName = false;
        const int marker = markerAt (e.position, &onName);
        if (marker >= 0)
        {
            if (onName && onMarkerNameEditWanted) onMarkerNameEditWanted (marker);
            return;
        }
    }
    if (! hasRoll() || e.mods.isRightButtonDown() || addedKeys (e.mods) != 0 || ! rollArea().contains (e.getPosition()) || e.y < paperTop()) return;
    if (hitAt (e.position).part != Part::none || (dilationShown && dilationPartAt (e.position) != DilationPart::none)) return;
    // Stage 4e.6: a double click on dynamics, lyrics or an annotation types them (bach: lyrics are edited directly).
    if (maket::TextRef text; textAt (e.position, text))
    {
        if (onTextEditWanted) onTextEditWanted (text);
        return;
    }
    const double units = unitsAt (e.position.y);
    const int voice = maket::notation::voiceAtUnits (rollLayout, units);
    if (voice >= 0 && timeAt (e.x) >= 0.0 && onAddChord)
        onAddChord (voice, timeAt (e.x), maket::notation::centsAtUnits (rollLayout.voices[(size_t) voice], units));
}

// --- Stage 4b: measuring a drag of notes ------------------------------------------------

double RollView::unitsAt (double y) const
{
    return (y - paperTop() + scrollY) / pixelsPerUnit();
}

double RollView::visibleMs() const
{
    return rollArea().getWidth() / pixelsPerMs();
}

void RollView::hideDilation()
{
    if (! dilationShown) return;
    dilationShown = false;
    overlayLayer.repaint();
}

juce::Rectangle<float> RollView::dilationBounds() const
{
    return juce::Rectangle<float>::leftTopRightBottom ((float) xOf (dilation.leftMs), (float) yOf (dilation.topUnits),
                                                       (float) xOf (dilation.rightMs), (float) yOf (dilation.bottomUnits));
}

RollView::DilationPart RollView::dilationPartAt (juce::Point<float> point) const
{
    const auto box = dilationBounds();
    constexpr float reach = 6.0f;
    if (! box.expanded (reach).contains (point)) return DilationPart::none;
    const bool left = std::abs (point.x - box.getX()) <= reach, right = std::abs (point.x - box.getRight()) <= reach;
    const bool top = std::abs (point.y - box.getY()) <= reach, bottom = std::abs (point.y - box.getBottom()) <= reach;
    const bool midX = std::abs (point.x - box.getCentreX()) <= reach, midY = std::abs (point.y - box.getCentreY()) <= reach;
    if (top && left)        return DilationPart::topLeft;
    if (top && right)       return DilationPart::topRight;
    if (bottom && left)     return DilationPart::bottomLeft;
    if (bottom && right)    return DilationPart::bottomRight;
    if (left && midY)       return DilationPart::left;
    if (right && midY)      return DilationPart::right;
    if (top && midX)        return DilationPart::top;
    if (bottom && midX)     return DilationPart::bottom;
    return box.contains (point) ? DilationPart::body : DilationPart::none;
}

void RollView::paintDilation (juce::Graphics& g)
{
    const auto area = rollArea().toFloat();
    const auto box = dilationBounds();
    g.saveState();
    g.reduceClipRegion (area.toNearestInt());
    g.setColour (selectionColour.withAlpha (0.05f));
    g.fillRect (box);
    g.setColour (selectionColour.withAlpha (0.9f));
    const float dashes[2] = { 5.0f, 4.0f };
    juce::Path outline;
    outline.addRectangle (box);
    juce::Path dashed;
    juce::PathStrokeType (1.0f).createDashedStroke (dashed, outline, dashes, 2);
    g.fillPath (dashed);
    // Eight handles: the corners and the middles of the edges.
    for (const auto& at : { box.getTopLeft(), box.getTopRight(), box.getBottomLeft(), box.getBottomRight(),
                            juce::Point<float> (box.getX(), box.getCentreY()), juce::Point<float> (box.getRight(), box.getCentreY()),
                            juce::Point<float> (box.getCentreX(), box.getY()), juce::Point<float> (box.getCentreX(), box.getBottom()) })
    {
        const auto square = juce::Rectangle<float> (7.0f, 7.0f).withCentre (at);
        g.setColour (paper);
        g.fillRect (square);
        g.setColour (selectionColour);
        g.drawRect (square, 1.0f);
    }
    g.restoreState();
}

juce::Point<float> RollView::scrolledSincePress() const
{
    return { (float) ((scrollMs - scrollMsAtPress) * pixelsPerMs()), (float) (scrollY - scrollYAtPress) };
}

juce::Rectangle<float> RollView::rectangleBox() const
{
    // From where the press now is on the paper (it may have scrolled out of sight) to the mouse, kept on the paper.
    const auto area = rollArea().toFloat();
    const juce::Point<float> mouse (juce::jlimit (area.getX(), area.getRight(), draggedTo.x), juce::jlimit (area.getY(), area.getBottom(), draggedTo.y));
    return juce::Rectangle<float> (pressedAt - scrolledSincePress(), mouse);
}

bool RollView::scrollsAlong() const
{
    switch (gesture)
    {
        case Gesture::notes: case Gesture::tail: case Gesture::points: case Gesture::dilation: case Gesture::rectangle:
        case Gesture::playhead: case Gesture::loopNew: case Gesture::loopStart: case Gesture::loopEnd: case Gesture::loopMove:
            return dragged;
        case Gesture::none: case Gesture::zoomIn: case Gesture::zoomOut: case Gesture::hand: case Gesture::pressOnNote: case Gesture::velocity:
        case Gesture::slope: case Gesture::voiceSpace: case Gesture::marker:
            break;
    }
    return false;
}

juce::Point<double> RollView::edgePull (juce::Point<float> mouse) const
{
    // The further the mouse is past an edge, the faster the paper goes: from 60 pixels a second to 1800. On the
    // right and at the bottom the pull begins a few pixels inside, since there the window may end right after.
    const auto area = rollArea();
    constexpr double inside = edgeInside;       // on the right and at the bottom the pull begins inside the paper
    const auto speed = [] (double beyond) { return juce::jlimit (60.0, 1800.0, beyond * 14.0); };
    const bool inRuler = gesture == Gesture::playhead || gesture == Gesture::loopNew || gesture == Gesture::loopStart
                         || gesture == Gesture::loopEnd || gesture == Gesture::loopMove;
    juce::Point<double> pull;
    const double x = mouse.x, y = mouse.y;
    const double left = area.getX(), right = area.getRight() - inside, top = area.getY(), bottom = area.getBottom() - inside;
    if (x > right)          pull.x = speed (x - right);
    else if (x < left)      pull.x = -speed (left - x);
    if (! inRuler)
    {
        if (y > bottom)     pull.y = speed (y - bottom);
        else if (y < top)   pull.y = -speed (top - y);
    }
    return pull;
}

void RollView::timerCallback()
{
    if (gesture == Gesture::none || ! scrollsAlong()) { stopTimer(); return; }
    const auto pull = edgePull (lastMouse);
    if (pull.isOrigin()) { stopTimer(); return; }

    const double msBefore = scrollMs, yBefore = scrollY;
    scrollMs += pull.x / 30.0 / pixelsPerMs();
    scrollY += pull.y / 30.0;
    viewChanged();                                  // keeps the place within the roll
    if (juce::exactlyEqual (scrollMs, msBefore) && juce::exactlyEqual (scrollY, yBefore)) return;      // at the end of the paper
    dragTo (lastMouse, juce::ModifierKeys::currentModifiers);      // the mouse stands still, the paper moved under it
}

void RollView::dragMeasured (juce::Point<float> mouse, const juce::ModifierKeys& mods)
{
    // Everything is measured on the paper as it lay when the mouse was pressed: where the paper has scrolled
    // since (stage 4c.1), the mouse has gone that much further.
    const auto at = mouse + scrolledSincePress();

    // bach's rules for the added keys (`roll_mousedrag`): with "fine" each move of the mouse counts for a
    // twenty-fifth; with "constrain" (and with "fine") only the direction the drag began in follows the mouse.
    const int held = addedKeys (mods);
    const bool fine = held == keys::mouseKeys (bindings, "mouse.drag.fine");
    const bool trim = held == keys::mouseKeys (bindings, "mouse.drag.trim") && gesture != Gesture::dilation;
    const bool constrain = fine || trim || held == keys::mouseKeys (bindings, "mouse.drag.constrain");
    const bool copyInto = copyWanted && mouseIs ("mouse.roll.copyInto", mods);

    // The pointer of a trim, as long as its keys are held.
    if (gesture == Gesture::notes)      setMouseCursor (trim ? trimStartPointer() : juce::MouseCursor (juce::MouseCursor::NormalCursor));
    else if (gesture == Gesture::tail)  setMouseCursor (trim ? trimEndPointer() : juce::MouseCursor (juce::MouseCursor::LeftRightResizeCursor));
    else if (gesture == Gesture::points && pressedPoint.isTail())
        setMouseCursor (trim ? trimEndPointer() : juce::MouseCursor (juce::MouseCursor::LeftRightResizeCursor));
    else if (gesture == Gesture::slope)
        setMouseCursor (bendPointer());

    if (mainDirection == 0)
        mainDirection = trim ? -1 : std::abs (at.x - pressedAt.x) > std::abs (at.y - pressedAt.y) ? -1 : 1;
    if (fine)                   effective += (at - lastDragPoint) * 0.04f;
    else if (constrain || copyInto)
    {
        if (mainDirection < 0 && ! copyInto)    effective.x = at.x;
        else                                    effective.y = at.y;
    }
    else                        effective = at;
    lastDragPoint = at;

    // A direction opens once the mouse has gone 4 pixels along it, so that a drag sideways does not change the
    // pitch by the tremble of a hand (Maket's own; in bach both follow from the first pixel).
    if (std::abs (at.x - pressedAt.x) >= 4.0f) sidewaysOpen = true;
    if (std::abs (at.y - pressedAt.y) >= 4.0f) upDownOpen = true;
    const double dx = sidewaysOpen ? (double) (effective.x - pressedAt.x) : 0.0;
    const double dy = upDownOpen ? (double) (effective.y - pressedAt.y) : 0.0;

    if (! dragBegun)
    {
        dragBegun = true;
        if (onDragBegin) onDragBegin();
    }

    NoteDrag drag;
    const auto& staves = rollLayout.voices[(size_t) juce::jlimit (0, juce::jmax (0, (int) rollLayout.voices.size() - 1), pressedStaves)];
    const double centsMoved = maket::notation::centsAtUnits (staves, pressedUnits + dy / pixelsPerUnit()) - maket::notation::centsAtUnits (staves, pressedUnits);
    drag.ms = dx / pixelsPerMs();
    drag.cents = juce::exactlyEqual (dy, 0.0) ? 0.0 : centsMoved;
    drag.trim = trim;
    drag.mayChangeVoice = ! fine;

    if (gesture == Gesture::notes)
    {
        drag.kind = NoteDrag::Kind::notes;
        drag.copy = copyWanted;
        drag.copyIntoSameChords = copyInto;
        if (copyInto || trim) { if (copyInto) drag.ms = 0.0; else drag.cents = 0.0; }
    }
    else if (gesture == Gesture::tail)
    {
        drag.kind = NoteDrag::Kind::tail;
    }
    else if (gesture == Gesture::points)
    {
        drag.kind = NoteDrag::Kind::points;
        drag.newPoint = pointMadeAtPress;
    }
    else if (gesture == Gesture::slope)
    {
        // bach: the whole way from -1 to 1 is 120 pixels at 100 % of vertical zoom (`CONST_SLOPE_DRAG_UCHANGE`).
        drag.kind = NoteDrag::Kind::slope;
        drag.slope = -(double) (effective.y - pressedAt.y) / (60.0 * juce::jmax (0.05, zoomY));
        drag.slopeNote = slopeNote;
        drag.slopePoint = slopePoint;
        drag.ms = drag.cents = 0.0;
    }
    else if (gesture == Gesture::velocity)
    {
        drag.kind = NoteDrag::Kind::velocity;
        drag.velocity = -(double) (effective.y - pressedAt.y) / juce::jmax (0.05, zoomY);
    }
    else
    {
        drag.kind = NoteDrag::Kind::dilation;
        const auto& was = dilationAtPress;
        const auto part = dilationPart;
        const bool movesLeft = part == DilationPart::left || part == DilationPart::topLeft || part == DilationPart::bottomLeft;
        const bool movesRight = part == DilationPart::right || part == DilationPart::topRight || part == DilationPart::bottomRight;
        const bool movesTop = part == DilationPart::top || part == DilationPart::topLeft || part == DilationPart::topRight;
        const bool movesBottom = part == DilationPart::bottom || part == DilationPart::bottomLeft || part == DilationPart::bottomRight;
        dilation = was;
        drag.ms = drag.cents = 0.0;
        drag.rightMs = was.rightMs;
        if (movesLeft)
        {
            dilation.leftMs = juce::jlimit (0.0, was.rightMs - 1.0, was.leftMs + dx / pixelsPerMs());
            drag.timeFactor = (was.rightMs - dilation.leftMs) / (was.rightMs - was.leftMs);
            drag.fixedMs = was.rightMs;
        }
        if (movesRight)
        {
            dilation.rightMs = juce::jmax (was.leftMs + 1.0, was.rightMs + dx / pixelsPerMs());
            drag.timeFactor = (dilation.rightMs - was.leftMs) / (was.rightMs - was.leftMs);
            drag.fixedMs = was.leftMs;
        }
        if (movesTop)
        {
            dilation.topUnits = juce::jmin (was.bottomUnits - 0.5, was.topUnits + dy / pixelsPerUnit());
            drag.pitchFactor = (was.bottomUnits - dilation.topUnits) / (was.bottomUnits - was.topUnits);
            drag.fixedUnits = was.bottomUnits;
        }
        if (movesBottom)
        {
            dilation.bottomUnits = juce::jmax (was.topUnits + 0.5, was.bottomUnits + dy / pixelsPerUnit());
            drag.pitchFactor = (dilation.bottomUnits - was.topUnits) / (was.bottomUnits - was.topUnits);
            drag.fixedUnits = was.topUnits;
        }
        if (part == DilationPart::body)
        {
            // A drag inside it moves the selection, and the rectangle with it.
            drag.ms = juce::jmax (-was.leftMs, dx / pixelsPerMs());
            drag.cents = juce::exactlyEqual (dy, 0.0) ? 0.0 : centsMoved;
            dilation.leftMs = was.leftMs + drag.ms;
            dilation.rightMs = was.rightMs + drag.ms;
            dilation.topUnits = was.topUnits + dy / pixelsPerUnit();
            dilation.bottomUnits = was.bottomUnits + dy / pixelsPerUnit();
        }
    }
    if (onDrag) onDrag (drag);
    overlayLayer.repaint();
}

void RollView::mouseDrag (const juce::MouseEvent& e)
{
    if (gesture == Gesture::none) return;
    draggedTo = lastMouse = e.position;
    if (! dragged && e.getDistanceFromDragStart() < 3) return;
    dragged = true;
    dragTo (e.position, e.mods);

    // Stage 4c.1: held at or past an edge, the paper scrolls along, also while the mouse stands still.
    if (scrollsAlong() && ! edgePull (e.position).isOrigin())  { if (! isTimerRunning()) startTimerHz (30); }
    else                                                        stopTimer();
}

void RollView::dragTo (juce::Point<float> mouse, const juce::ModifierKeys& mods)
{
    const double ms = juce::jlimit (0.0, rollLength, timeAt (mouse.x));
    constexpr double shortest = 50.0;       // the shortest loop the transport takes

    switch (gesture)
    {
        case Gesture::playhead:
            if (onPlayheadSet) onPlayheadSet (ms, true);
            break;
        case Gesture::loopNew:
            if (onLoopSet) onLoopSet (juce::jmin (loopAnchorMs, ms), juce::jmax (loopAnchorMs, ms));
            break;
        case Gesture::loopStart:
            if (onLoopMoved) onLoopMoved (juce::jmin (ms, loopEndAtPress - shortest), loopEndAtPress);
            break;
        case Gesture::loopEnd:
            if (onLoopMoved) onLoopMoved (loopStartAtPress, juce::jmax (ms, loopStartAtPress + shortest));
            break;
        case Gesture::loopMove:
        {
            const double length = loopEndAtPress - loopStartAtPress;
            const double start = juce::jlimit (0.0, juce::jmax (0.0, rollLength - length), loopStartAtPress + timeAt (mouse.x) - timeAt (pressedAt.x - scrolledSincePress().x));
            if (onLoopMoved) onLoopMoved (start, start + length);
            break;
        }
        case Gesture::rectangle:
        {
            auto inBox = maket::edit::withGroups (roll, notesIn (rectangleBox()));      // stage 4d.2: a group goes in whole
            if (addingToSelection)
                for (const auto& r : selectionAtPress.notes) inBox.notes.insert (r);
            setSelection (inBox);
            overlayLayer.repaint();
            break;
        }
        case Gesture::zoomIn:
        case Gesture::zoomOut:
            overlayLayer.repaint();
            break;
        case Gesture::hand:
        {
            const double part = handFine ? 0.25 : 1.0;
            scrollMs = scrollMsAtPress - part * (mouse.x - pressedAt.x) / pixelsPerMs();
            scrollY = scrollYAtPress - part * (mouse.y - pressedAt.y);
            viewChanged();
            break;
        }
        case Gesture::notes:
        case Gesture::tail:
        case Gesture::points:
        case Gesture::dilation:
        {
            // What is dragged stays on the paper: past an edge it waits there, in sight, while the paper scrolls under it.
            const auto area = rollArea().toFloat();
            dragMeasured ({ juce::jlimit (area.getX(), area.getRight() - (float) edgeInside, mouse.x),
                            juce::jlimit (area.getY(), area.getBottom() - (float) edgeInside, mouse.y) }, mods);
            break;
        }
        case Gesture::velocity:
        case Gesture::slope:
            dragMeasured (mouse, mods);
            break;
        case Gesture::voiceSpace:
        {
            // Stage 4f.1: the space changes by what the mouse went, in the layout's units.
            if (! dragBegun)
            {
                dragBegun = true;
                if (onDragBegin) onDragBegin();
            }
            NoteDrag how;
            how.kind = NoteDrag::Kind::voiceSpace;
            how.spaceVoice = spaceVoice;
            how.spaceAfter = spaceAfter;
            how.units = unitsAt (mouse.y) - pressedUnits;
            if (onDrag) onDrag (how);
            break;
        }
        case Gesture::marker:
        {
            // Stage 4f.2: the marker goes with the mouse; the keys held decide what goes with it.
            if (! dragBegun)
            {
                dragBegun = true;
                if (onDragBegin) onDragBegin();
            }
            NoteDrag how;
            how.kind = NoteDrag::Kind::marker;
            how.marker = dragMarker;
            how.markerCopies = markerCopies;
            double went = timeAt (mouse.x) - markerPressMs;
            if (! markerCopies)
            {
                if (keys::mouseHolds (bindings, "mouse.marker.stretch", mods)) how.markerMode = 2;
                else if (keys::mouseHolds (bindings, "mouse.marker.after", mods)) how.markerMode = 1;
            }
            if (how.markerMode == 0 && keys::mouseHolds (bindings, "mouse.marker.fine", mods)) went *= 0.04;
            else if (how.markerMode == 0 && keys::mouseHolds (bindings, "mouse.marker.snap", mods)) how.snapWithin = std::abs (timeAt (8.0) - timeAt (0.0));
            how.ms = markerPressMs + markerGrabMs + went;
            if (onDrag) onDrag (how);
            break;
        }
        case Gesture::pressOnNote:
        case Gesture::none:
            break;
    }
}

void RollView::mouseUp (const juce::MouseEvent& e)
{
    const auto was = gesture;
    const bool wasDragged = dragged;
    const auto box = rectangleBox();        // of a selection rectangle, before the gesture is over
    gesture = Gesture::none;
    dragged = false;
    stopTimer();
    const auto area = rollArea();
    if (was == Gesture::voiceSpace)
    {
        setMouseCursor (juce::MouseCursor::NormalCursor);
        if (dragBegun && onDragEnd) onDragEnd (spaceAfter ? "Space after a voice" : "Space before a voice");
        else if (! dragBegun && voiceToggle >= 0) toggleVoice (voiceToggle);       // stage 4f.2: it was a click
        voiceToggle = -1;
        dragBegun = false;
        return;
    }
    if (was == Gesture::marker)
    {
        setMouseCursor (juce::MouseCursor::NormalCursor);
        if (dragBegun && onDragEnd) onDragEnd (markerCopies ? "Duplicate Marker" : "Move Marker");
        else if (! dragBegun && dragMarker >= 0)
        {
            // Stage 4f.3 (Joost, 9 Dec), as bach: a click selects the marker; with the key that adds, it joins the
            // selected markers or leaves them.
            maket::RollSelection next;
            if (markerAdds)
            {
                next.markers = selected.markers;
                if (next.markers.count (dragMarker) > 0) next.markers.erase (dragMarker);
                else next.markers.insert (dragMarker);
            }
            else next.markers.insert (dragMarker);
            if (next != selected)
            {
                setSelection (next);
                if (onSelectionChanged) onSelectionChanged (selected);
            }
        }
        dragBegun = false;
        return;
    }

    switch (was)
    {
        case Gesture::voiceSpace: case Gesture::marker: break;    // (done above)
        case Gesture::loopNew:
            if (! wasDragged && onLoopSet) onLoopSet (0.0, 0.0);        // the loop's key and a click without a drag: no loop
            break;
        case Gesture::loopStart:
        case Gesture::loopEnd:
        case Gesture::loopMove:
            if (! wasDragged && onPlayheadSet) onPlayheadSet (pressMs, false);
            break;
        case Gesture::rectangle:
            if (! wasDragged && ! addingToSelection) setSelection ({});     // a click on empty paper: nothing is selected
            if (selected != selectionAtPress && onSelectionChanged) onSelectionChanged (selected);
            // Stage 4b, bach's dilation rectangle: with its key held when the rectangle is let go, it stays, with handles.
            if (wasDragged && ! selected.isEmpty()
                && (keys::mouseHolds (bindings, "mouse.roll.dilation", e.mods) || keys::mouseHolds (bindings, "mouse.roll.dilation", juce::ModifierKeys::getCurrentModifiersRealtime())))
            {
                if (box.getWidth() >= 4.0f && box.getHeight() >= 4.0f)
                {
                    dilation.leftMs = juce::jmax (0.0, timeAt (box.getX()));
                    dilation.rightMs = juce::jmax (dilation.leftMs + 1.0, timeAt (box.getRight()));
                    dilation.topUnits = unitsAt (box.getY());
                    dilation.bottomUnits = unitsAt (box.getBottom());
                    dilationShown = true;
                }
            }
            break;
        case Gesture::notes:
            if (! dragBegun && removeOnUp)
            {
                // The add key on a note that was selected, and no drag: it goes out of the selection.
                auto next = selected;
                for (auto it = next.notes.begin(); it != next.notes.end();)
                    it = *it == pressedNote || (maket::edit::wholeChord (roll, selectionAtPress, pressedNote.voice, pressedNote.chord)
                                                && hitAt (pressedAt).part == Part::stem && it->voice == pressedNote.voice && it->chord == pressedNote.chord)
                             ? next.notes.erase (it) : std::next (it);
                // Stage 4d.2, as bach: a chord of a group that goes out takes its whole group out with it.
                if (const int leaving = maket::edit::groupAt (roll, pressedNote))
                    for (auto it = next.notes.begin(); it != next.notes.end();)
                        it = maket::edit::groupAt (roll, *it) == leaving ? next.notes.erase (it) : std::next (it);
                setSelection (next);
                if (onSelectionChanged) onSelectionChanged (selected);
            }
            [[fallthrough]];
        case Gesture::tail:
        case Gesture::velocity:
        case Gesture::dilation:
            if (dragBegun && onDragEnd)
                onDragEnd (was == Gesture::tail ? "Duration" : was == Gesture::velocity ? "Velocity" : was == Gesture::dilation ? "Dilation"
                           : copyWanted ? "Copy" : "Move");
            dragBegun = false;
            break;
        case Gesture::points:
            if (! dragBegun && removeOnUp)
            {
                // The add key on a point that was selected, and no drag: it goes out of the selection.
                auto next = selected;
                next.points.erase (pressedPoint);
                setSelection (next);
                if (onSelectionChanged) onSelectionChanged (selected);
            }
            if (dragBegun && onDragEnd) onDragEnd (pressedPoint.isTail() ? "Tail" : "Glide point");
            dragBegun = false;
            break;
        case Gesture::slope:
            if (dragBegun && onDragEnd) onDragEnd ("Slope");
            dragBegun = false;
            break;
        case Gesture::zoomIn:
        case Gesture::zoomOut:
        {
            const double x1 = juce::jlimit ((double) area.getX(), (double) area.getRight(), (double) juce::jmin (pressedAt.x, draggedTo.x));
            const double x2 = juce::jlimit ((double) area.getX(), (double) area.getRight(), (double) juce::jmax (pressedAt.x, draggedTo.x));
            if (! wasDragged || x2 - x1 < 4.0) break;
            // As bach (`roll_mouseup`): in, the dragged stretch fills the width; out, the zoom shrinks by the same
            // ratio. Either way the start of the dragged stretch comes to stand at the left.
            const double fromMs = timeAt (x1);
            const double ratio = area.getWidth() / (x2 - x1);
            zoomX = juce::jlimit (minZoomX, maxZoomX, was == Gesture::zoomIn ? zoomX * ratio : zoomX / ratio);
            scrollMs = fromMs - zeroPad() / pixelsPerMs();
            viewChanged();
            break;
        }
        case Gesture::hand:
            setMouseCursor (juce::MouseCursor::NormalCursor);
            break;
        case Gesture::playhead:
        case Gesture::pressOnNote:
        case Gesture::none:
            break;
    }
    juce::ignoreUnused (e);
    overlayLayer.repaint();
}

void RollView::paintStaves (juce::Graphics& g, int fromX, int toX)
{
    const float thickness = juce::jmax (1.0f, 0.11f * spacePixels());
    const auto clip = g.getClipBounds();

    for (const auto& v : voices)
    {
        if (v.place.hidden || ! v.place.ownsStaves) continue;
        g.setColour (flagColour (v.flags, staffLine));
        for (const auto& staff : v.place.clef.staves)
            for (int k = 0; k < 5; ++k)
            {
                const float y = (float) yOf (v.place.offset + v.place.clef.unitsOf (staff.topLineStep - 2 * k));
                if (y < (float) (clip.getY() - 2) || y > (float) (clip.getBottom() + 2)) continue;
                g.fillRect (juce::Rectangle<float> ((float) fromX, y - thickness * 0.5f, (float) (toX - fromX), thickness));
            }
    }
}

namespace
{
    // Stage 4e.6: the signs of dynamics in Bravura (SMuFL): whole marks where the font has them, else letter by letter.
    juce::juce_wchar wholeDynamicSign (const juce::String& word)
    {
        static const std::map<juce::String, juce::juce_wchar> signs {
            { "p", 0xE520 }, { "m", 0xE521 }, { "f", 0xE522 }, { "r", 0xE523 }, { "s", 0xE524 }, { "z", 0xE525 }, { "n", 0xE526 },
            { "pppp", 0xE529 }, { "ppp", 0xE52A }, { "pp", 0xE52B }, { "mp", 0xE52C }, { "mf", 0xE52D }, { "pf", 0xE52E }, { "ff", 0xE52F },
            { "fff", 0xE530 }, { "ffff", 0xE531 }, { "fp", 0xE534 }, { "fz", 0xE535 }, { "sf", 0xE536 }, { "sfp", 0xE537 }, { "sfpp", 0xE538 },
            { "sfz", 0xE539 }, { "sfzp", 0xE53A }, { "sffz", 0xE53B }, { "rf", 0xE53C }, { "rfz", 0xE53D } };
        const auto found = signs.find (word);
        return found != signs.end() ? found->second : 0;
    }

    /** A dynamic sign as a path in staff spaces, its left edge at 0 and its base line at 0. */
    juce::Path dynamicPath (MusicFont& font, const juce::String& word)
    {
        juce::Path whole;
        if (const auto sign = wholeDynamicSign (word); sign != 0) whole = font.path (sign);
        if (whole.isEmpty())
        {
            float x = 0.0f;
            for (int i = 0; i < word.length(); ++i)
            {
                const auto letter = wholeDynamicSign (juce::String::charToString (word[i]));
                if (letter == 0) continue;
                const auto& path = font.path (letter);
                if (path.isEmpty()) continue;
                const auto bounds = path.getBounds();
                whole.addPath (path, juce::AffineTransform::translation (x - bounds.getX(), 0.0f));
                x += bounds.getWidth() * 0.9f;
            }
        }
        if (! whole.isEmpty()) whole.applyTransform (juce::AffineTransform::translation (-whole.getBounds().getX(), 0.0f));
        return whole;
    }

    void strokeHairpin (juce::Graphics& g, maket::dynamics::Hairpin hairpin, float x1, float x2, float y, float aperture, float thickness, float dash)
    {
        using H = maket::dynamics::Hairpin;
        if (x2 - x1 < 2.0f || hairpin == H::none) return;
        const int way = maket::dynamics::direction (hairpin);
        const bool dashed = hairpin == H::dashed || hairpin == H::crescendoDashed || hairpin == H::diminuendoDashed;
        const bool bent = hairpin == H::crescendoExp || hairpin == H::diminuendoExp;
        juce::Path lines;
        if (way == 0)
        {
            lines.startNewSubPath (x1, y);
            lines.lineTo (x2, y);
        }
        else
            for (float side : { -1.0f, 1.0f })
            {
                // Closed at the soft end, open at the loud one; the "exponential" hairpin opens slowly, then fast.
                const float closedX = way > 0 ? x1 : x2, openX = way > 0 ? x2 : x1;
                lines.startNewSubPath (closedX, y);
                if (bent) lines.quadraticTo (closedX + 0.6f * (openX - closedX), y, openX, y + side * aperture);
                else      lines.lineTo (openX, y + side * aperture);
            }
        juce::PathStrokeType stroke (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::butt);
        if (dashed)
        {
            const float dashes[2] = { dash, dash };
            juce::Path broken;
            stroke.createDashedStroke (broken, lines, dashes, 2);
            g.fillPath (broken);
        }
        else g.strokePath (lines, stroke);
    }
}

void RollView::paintTexts (juce::Graphics& g, juce::Rectangle<int> area)
{
    auto& font = MusicFont::get();
    const float space = spacePixels();
    const float signSize = 0.82f * space;                           // a staff space of the dynamic signs
    const auto wordFont = juce::Font (juce::FontOptions (juce::jmax (9.0f, 1.9f * space), juce::Font::italic));
    const auto lyricFont = juce::Font (juce::FontOptions (juce::jmax (9.0f, 1.95f * space)));
    const auto noteFont = juce::Font (juce::FontOptions (juce::jmax (9.0f, 1.75f * space)));
    const float pad = 0.4f * space, aperture = 0.5f * space, thin = juce::jmax (1.0f, 0.13f * space);
    const auto markInk = juce::Colour (0xff1c1c1c), annotationInk = juce::Colour (0xff4a4a4a);
    const float fromX = (float) area.getX() - 40.0f * space, toX = (float) area.getRight() + 40.0f * space;

    for (auto& v : voices)
    {
        if (v.place.hidden) continue;
        for (auto& t : v.texts) t.bounds = {};

        // The dynamics first lay out their marks, so that a hairpin after a last mark can run to the next chord that
        // has dynamics.
        struct Laid { TextItem* item; std::vector<float> left, right; };
        std::vector<Laid> dynamics;
        for (auto& t : v.texts)
        {
            if (t.kind != 0) continue;
            Laid laid;
            laid.item = &t;
            const float x1 = (float) xOf (t.onset), x2 = (float) xOf (t.end);
            for (int i = 0; i < (int) t.marks.marks.size(); ++i)
            {
                const auto& mark = t.marks.marks[(size_t) i];
                float width = 0.0f, first = 0.0f;
                for (int w = 0; w < mark.words.size(); ++w)
                {
                    const auto& word = mark.words[w];
                    const float one = word == "o" ? 0.9f * space
                                    : maket::dynamics::isSign (word) ? dynamicPath (font, word).getBounds().getWidth() * signSize
                                                                     : juce::GlyphArrangement::getStringWidth (wordFont, word);
                    if (w == 0) first = one;
                    width += one + (w > 0 ? 0.45f * space : 0.0f);
                }
                // A sign is centred on its place; words begin there.
                const float at = x1 + (float) maket::dynamics::placeOf (t.marks, i, t.glide) * (x2 - x1);
                const bool centred = ! mark.words.isEmpty() && maket::dynamics::isSign (mark.words[0]);
                const float left = centred ? at - 0.5f * first : at;
                laid.left.push_back (left);
                laid.right.push_back (left + width);
            }
            dynamics.push_back (std::move (laid));
        }

        const float dynamicsY = textLineY (v, 0);
        for (size_t d = 0; d < dynamics.size(); ++d)
        {
            auto& t = *dynamics[d].item;
            const auto& laid = dynamics[d];
            if (laid.left.empty()) continue;
            float endX = laid.right.back();
            const auto lastHairpin = t.marks.marks.back().toNext;
            if (lastHairpin != maket::dynamics::Hairpin::none)
            {
                // To the next chord with dynamics; without one, to the end of the note, or a short one after it.
                if (d + 1 < dynamics.size() && ! dynamics[d + 1].left.empty()) endX = dynamics[d + 1].left.front() - pad;
                else endX = juce::jmax ((float) xOf (t.end), laid.right.back() + 5.0f * space);
            }
            if (endX < fromX || laid.left.front() > toX) { t.bounds = {}; continue; }

            const auto colour = t.selected ? selectionColour : markInk;
            g.setColour (colour);
            for (int i = 0; i < (int) t.marks.marks.size(); ++i)
            {
                const auto& mark = t.marks.marks[(size_t) i];
                float x = laid.left[(size_t) i];
                for (int w = 0; w < mark.words.size(); ++w)
                {
                    const auto& word = mark.words[w];
                    if (w > 0) x += 0.45f * space;
                    if (word == "o")
                    {
                        // Niente: bach's small circle.
                        g.drawEllipse (x + 0.1f * space, dynamicsY - 0.35f * space, 0.7f * space, 0.7f * space, thin);
                        x += 0.9f * space;
                    }
                    else if (maket::dynamics::isSign (word))
                    {
                        const auto path = dynamicPath (font, word);
                        g.fillPath (path, juce::AffineTransform::scale (signSize).translated (x, dynamicsY + 0.55f * space));
                        x += path.getBounds().getWidth() * signSize;
                    }
                    else
                    {
                        g.setFont (wordFont);
                        const float width = juce::GlyphArrangement::getStringWidth (wordFont, word);
                        g.drawText (word, juce::Rectangle<float> (x, dynamicsY - 1.3f * space, width + 2.0f, 2.6f * space), juce::Justification::centredLeft, false);
                        x += width;
                    }
                }
                // The hairpin to the next mark, or on from the last one.
                const bool last = i + 1 == (int) t.marks.marks.size();
                const float from = laid.right[(size_t) i] + pad, to = last ? endX : laid.left[(size_t) i + 1] - pad;
                strokeHairpin (g, mark.toNext, from, to, dynamicsY, aperture, thin, juce::jmax (2.0f, 0.6f * space));
            }
            t.bounds = juce::Rectangle<float>::leftTopRightBottom (laid.left.front(), dynamicsY - 1.3f * space, juce::jmax (endX, laid.right.back()), dynamicsY + 1.3f * space);
        }

        // Lyrics: centred under the chord; a syllable that ends with "-" sends dashes to the next piece of lyrics.
        const float lyricsY = textLineY (v, 1);
        const TextItem* before = nullptr;
        float beforeRight = 0.0f;
        for (auto& t : v.texts)
        {
            if (t.kind != 1) continue;
            const bool goesOn = t.text.endsWithChar ('-') && t.text.length() > 1;
            const auto shown = goesOn ? t.text.dropLastCharacters (1) : t.text;
            const float width = juce::GlyphArrangement::getStringWidth (lyricFont, shown);
            const float left = (float) xOf (t.onset) - 0.5f * width;
            t.bounds = { left, lyricsY - 1.2f * space, width, 2.4f * space };
            if (before != nullptr && left - beforeRight > 1.2f * space)
            {
                g.setColour (before->selected ? selectionColour : markInk);
                const float dashes[2] = { 0.7f * space, 0.9f * space };
                g.drawDashedLine (juce::Line<float> (beforeRight + 0.5f * space, lyricsY + 0.1f * space, left - 0.5f * space, lyricsY + 0.1f * space), dashes, 2, thin);
            }
            if (left <= toX && left + width >= fromX)
            {
                g.setColour (t.selected ? selectionColour : markInk);
                g.setFont (lyricFont);
                g.drawText (shown, t.bounds.expanded (2.0f, 0.0f), juce::Justification::centred, false);
            }
            before = goesOn ? &t : nullptr;
            beforeRight = left + width;
        }
        if (before != nullptr)
        {
            // The last syllable asks for more and nothing follows: one dash says so.
            g.setColour (before->selected ? selectionColour : markInk);
            g.fillRect (juce::Rectangle<float> (beforeRight + 0.3f * space, lyricsY + 0.1f * space - 0.5f * thin, 0.7f * space, thin));
        }

        // The annotation: over the staff, beginning at the chord.
        const float annotationY = textLineY (v, 2);
        for (auto& t : v.texts)
        {
            if (t.kind != 2) continue;
            const float width = juce::GlyphArrangement::getStringWidth (noteFont, t.text);
            const float left = (float) xOf (t.onset) - 0.6f * space;
            t.bounds = { left, annotationY - 1.1f * space, width, 2.2f * space };
            if (left > toX || left + width < fromX) continue;
            g.setColour (t.selected ? selectionColour : annotationInk);
            g.setFont (noteFont);
            g.drawText (t.text, t.bounds.expanded (2.0f, 0.0f), juce::Justification::centredLeft, false);
        }
    }
}

void RollView::paintNotes (juce::Graphics& g, juce::Rectangle<int> area)
{
    auto& font = MusicFont::get();
    const float space = spacePixels();
    const float headWidth = font.noteheadWidth() * space;
    const float lineThickness = juce::jmax (1.5f, space / 3.0f);       // bach: 2 of its units; a staff space is 6
    const float thin = juce::jmax (1.0f, 0.12f * space);
    const float tailWidth = juce::jmax (1.0f, space / 3.0f), tailHalf = space / 3.0f;       // bach: 2 units wide, 2 up and down
    const float ledgerThickness = juce::jmax (1.0f, 0.14f * space);

    const double fromMs = timeAt (area.getX() - 3.0 * space), toMs = timeAt (area.getRight() + 3.0 * space);
    const float top = (float) area.getY() - 8.0f * space, bottom = (float) area.getBottom() + 8.0f * space;

    for (const auto& v : voices)
    {
        if (v.place.hidden) continue;

        for (const auto& c : v.chords)
        {
            if (c.end < fromMs || c.onset > toMs) continue;

            // As in bach.roll, the onset is the middle of the head that sits at the stem; the stem half a head beside it.
            const float stemX = (float) xOf (c.onset) + (float) c.direction * 0.5f * headWidth;
            const float topY = (float) yOf (c.topUnits);            // the highest note
            const float bottomY = (float) yOf (c.bottomUnits);      // the lowest note
            const float stemLength = 3.5f * space;
            const auto stemColour = c.selected ? selectionColour : colourOf (c.maxVelocity, c.flags);

            for (const auto& n : c.notes)
            {
                const float y = (float) yOf (n.units);
                if (y < top || y > bottom) continue;
                ++notesDrawn;
                const float headLeft = stemX + n.headLeft * space;
                const float headCentre = headLeft + headWidth * 0.5f;

                // Ledger lines.
                g.setColour (staffLine);
                for (int step : n.ledgers)
                {
                    const float ly = (float) yOf (v.place.offset + v.place.clef.unitsOf (step));
                    g.fillRect (juce::Rectangle<float> (headLeft - 0.38f * space, ly - ledgerThickness * 0.5f, headWidth + 0.76f * space, ledgerThickness));
                }

                // The duration line and its tail: from the right edge of the head to the note's end.
                const auto colour = n.selected ? selectionColour : colourOf (n.velocity, n.flags);
                const float startX = headLeft + headWidth - 0.08f * space;
                const float endX = (float) xOf (n.end);

                // Stage 4e.4: the note's curves, behind it: thin, each in its slot's colour, from the onset to the end.
                // The top of the slot's range lies two staff spaces above the head's line, the bottom two below it.
                if (! n.curves.empty())
                {
                    const float fromX = (float) xOf (c.onset), band = 4.0f * space, low = y + 0.5f * band;
                    if (endX - fromX >= 2.0f)
                    {
                        const float strength = (float) curveStrength / 100.0f;
                        const float thickness = juce::jmax (1.0f, 0.2f * space);
                        g.saveState();
                        g.reduceClipRegion (juce::Rectangle<float> (fromX, y - 0.5f * band - thickness, endX - fromX, band + 2.0f * thickness).getSmallestIntegerContainer());
                        for (const auto& curve : n.curves)
                        {
                            const auto px = [&] (double x) { return fromX + (float) x * (endX - fromX); };
                            const auto py = [&] (double height) { return low - (float) height * band; };
                            juce::Path line;
                            line.startNewSubPath (fromX, py (curve.points.front().y));
                            line.lineTo (px (curve.points.front().x), py (curve.points.front().y));
                            for (size_t i = 1; i < curve.points.size(); ++i)
                            {
                                const auto& a = curve.points[i - 1];
                                const auto& b = curve.points[i];
                                const float x1 = px (a.x), x2 = px (b.x), y1 = py (a.y), y2 = py (b.y);
                                const int pieces = std::abs (b.slope) < 1.0e-9 || std::abs (y1 - y2) < 0.01f ? 1 : juce::jlimit (4, 200, (int) ((x2 - x1) / 3.0f));
                                for (int k = 1; k <= pieces; ++k)
                                {
                                    const double t = (double) k / pieces;
                                    line.lineTo (x1 + (x2 - x1) * (float) t, y1 + (y2 - y1) * (float) slopeCurve (t, b.slope));
                                }
                            }
                            line.lineTo (juce::jmax (endX, px (curve.points.back().x)), py (curve.points.back().y));
                            g.setColour (curve.colour.withAlpha (strength));
                            g.strokePath (line, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
                        }
                        g.restoreState();
                    }
                }
                // Stage 4e.2: a glide point or a tail selected by itself shows in the colour of the selection.
                const bool pointsChosen = ! selected.points.empty();
                const bool tailChosen = pointsChosen && selected.hasPoint ({ v.place.voice, c.index, n.index, -1 });
                g.setColour (colour);
                if (n.glide.empty())
                {
                    if (endX > startX && durationLinesShown)
                    {
                        g.fillRect (juce::Rectangle<float> (startX, y - lineThickness * 0.5f, endX - startX, lineThickness));
                        if (tailChosen) { g.setColour (selectionColour); g.fillRect (juce::Rectangle<float> (endX - tailWidth, y - 1.5f * tailHalf, 2.0f * tailWidth, 3.0f * tailHalf)); }
                        else            g.fillRect (juce::Rectangle<float> (endX - tailWidth * 0.5f, y - tailHalf, tailWidth, 2.0f * tailHalf));
                        g.setColour (colour);
                    }
                }
                else
                {
                    // A glide: from point to point along bach's curve, a diamond at each point between head and tail.
                    const double onsetX = xOf (c.onset), length = (double) endX - onsetX;
                    auto pointX = [&] (const GlidePoint& p)   { return p.position <= 0.0 ? startX : (float) (onsetX + p.position * length); };
                    auto pointY = [&] (double steps)          { return (float) yOf (v.place.offset + v.place.clef.unitsOf (steps)); };

                    juce::Path line;
                    line.startNewSubPath (startX, y);
                    for (size_t i = 1; i < n.glide.size(); ++i)
                    {
                        const auto& a = n.glide[i - 1];
                        const auto& b = n.glide[i];
                        const float x1 = pointX (a), x2 = pointX (b);
                        const float y1 = i == 1 ? y : pointY (a.steps), y2 = pointY (b.steps);
                        const int pieces = std::abs (b.slope) < 1.0e-9 || std::abs (y1 - y2) < 0.01f ? 1 : juce::jlimit (4, 200, (int) ((x2 - x1) / 3.0f));
                        for (int k = 1; k <= pieces; ++k)
                        {
                            const double t = (double) k / pieces;
                            line.lineTo (x1 + (x2 - x1) * (float) t, y1 + (y2 - y1) * (float) slopeCurve (t, b.slope));
                        }
                    }
                    g.strokePath (line, juce::PathStrokeType (lineThickness, juce::PathStrokeType::curved, juce::PathStrokeType::butt));

                    for (size_t i = 1; i + 1 < n.glide.size(); ++i)
                    {
                        const float px = pointX (n.glide[i]), py = pointY (n.glide[i].steps);
                        juce::Path diamond;
                        diamond.addQuadrilateral (px - 0.3f * space, py, px, py - 0.5f * space, px + 0.3f * space, py, px, py + 0.5f * space);
                        const bool chosen = pointsChosen && selected.hasPoint ({ v.place.voice, c.index, n.index, (int) i });
                        if (chosen) diamond.applyTransform (juce::AffineTransform::scale (1.35f, 1.35f, px, py));
                        g.setColour (chosen ? selectionColour : colour);
                        g.fillPath (diamond);
                        g.setColour (paper);
                        g.strokePath (diamond, juce::PathStrokeType (0.9f));
                    }
                    const float tailY = pointY (n.glide.back().steps);
                    if (tailChosen) { g.setColour (selectionColour); g.fillRect (juce::Rectangle<float> (endX - tailWidth, tailY - 1.5f * tailHalf, 2.0f * tailWidth, 3.0f * tailHalf)); }
                    else            { g.setColour (colour); g.fillRect (juce::Rectangle<float> (endX - tailWidth * 0.5f, tailY - tailHalf, tailWidth, 2.0f * tailHalf)); }
                    g.setColour (colour);
                }

                // A head away from the stem: bach's branch, from the stem to above (or under) the head.
                if (n.auxiliaryStem && stemsShown)
                {
                    g.setColour (stemColour);
                    const float fromY = c.direction == 1 ? topY - 0.4f * stemLength : bottomY + 0.4f * stemLength;
                    const float bendY = c.direction == 1 ? topY - 0.2f * stemLength : bottomY + 0.2f * stemLength;
                    const float headY = c.direction == 1 ? y - 0.25f * space : y + 0.25f * space;
                    const float branch = juce::jmax (1.0f, 0.87f * thin);
                    g.drawLine (stemX - (float) c.direction * 0.5f * thin, fromY, headCentre, bendY, branch);
                    g.drawLine (headCentre, bendY, headCentre, headY, branch);
                    g.setColour (colour);
                }

                // The head.
                if (font.isLoaded())
                    font.draw (g, MusicFont::noteheadBlack, headLeft, y, space);
                else
                    g.fillEllipse (headLeft, y - 0.5f * space, headWidth, space);

                // Stage 8b.1: a note that cannot be played with its exact pitch: a small mark above the head.
                if (! pitchRemarks.empty() && pitchRemarks.count (std::make_tuple (v.place.voice, c.index, n.index)) != 0)
                {
                    juce::Path mark;
                    const float mx = headLeft + 0.5f * headWidth, my = y - 1.13f * space, half = 0.525f * space;      // (a quarter larger: Joost, 14 Dec 2026)
                    mark.addTriangle (mx - half, my - 0.8f * half, mx + half, my - 0.8f * half, mx, my + 0.8f * half);
                    g.setColour (Theme::warning);
                    g.fillPath (mark);
                    g.setColour (colour);
                }

                // The accidental.
                if (n.accidental != 0)
                    font.draw (g, n.accidental, stemX + n.accidentalLeft * space, y, space);

                // Stage 4e.3: the text of slot 1, small, right of the head and above its line (bach's slot in the background).
                if (n.slotText.isNotEmpty())
                {
                    const float size = (float) slotTextSize * (float) juce::jlimit (0.75, 1.5, zoomY);
                    g.setFont (Theme::font (size));
                    g.setColour (colour.withMultipliedAlpha (0.8f));
                    g.drawSingleLineText (n.slotText, juce::roundToInt (headLeft + headWidth + 3.0f), juce::roundToInt (y - 0.5f * space - 1.0f));
                    g.setColour (colour);
                }
            }

            // The stem.
            const float y1 = (float) yOf (c.stemFromUnits), y2 = (float) yOf (c.stemToUnits);
            if ((stemsShown || c.group > 0) && juce::jmax (y1, y2) >= top && juce::jmin (y1, y2) <= bottom)       // as bach: a beamed chord keeps its stem
            {
                g.setColour (stemColour);
                const float x = c.direction == 1 ? stemX - thin : stemX;
                g.fillRect (juce::Rectangle<float> (x, juce::jmin (y1, y2), thin, std::abs (y2 - y1)));
            }
        }
    }

    // Stage 4d.2: the beam of every group (bach's `roll_paint_groups_as_beams`): from the stem of its first chord
    // to the stem of its last, in the colour of the first one's stem, half a staff space thick.
    struct Span { double first = 0.0, last = 0.0; float y = 0.0f; int direction = 1; juce::Colour colour; bool any = false; };
    std::map<int, Span> spans;
    for (const auto& v : voices)
    {
        if (v.place.hidden) continue;
        for (const auto& c : v.chords)
        {
            if (c.group <= 0) continue;
            auto& span = spans[c.group];
            if (! span.any || c.onset < span.first)
            {
                span.first = c.onset;
                span.colour = c.selected ? selectionColour : colourOf (c.maxVelocity, c.flags);
            }
            if (! span.any || c.onset > span.last) span.last = c.onset;
            span.y = (float) yOf (c.stemToUnits);
            span.direction = c.direction;
            span.any = true;
        }
    }
    for (const auto& [number, span] : spans)
    {
        juce::ignoreUnused (number);
        if (span.last < fromMs || span.first > toMs || span.y < top || span.y > bottom) continue;
        const float side = (float) span.direction * 0.5f * headWidth;
        const float x1 = (float) xOf (span.first) + side - (span.direction == 1 ? thin : 0.0f), x2 = (float) xOf (span.last) + side + (span.direction == 1 ? 0.0f : thin);
        const float thick = 0.5f * space;
        g.setColour (span.colour);
        g.fillRect (juce::Rectangle<float> (x1, span.direction == 1 ? span.y : span.y - thick, juce::jmax (thin, x2 - x1), thick));
    }
}

void RollView::paintMarkers (juce::Graphics& g, juce::Rectangle<int> area, bool names)
{
    if (markers.empty()) return;

    // bach's marker: a green line over the whole height, its name in bold beside the top of it. A marker with a
    // role (bar line, time signature, tempo ...) is dashed in that role's colour, with the role written along it.
    const juce::Colour green = juce::Colour::fromFloatRGBA (0.24f, 0.70f, 0.19f, 0.9f);
    auto roleColour = [] (const juce::String& role)
    {
        if (role == "tempo")    return juce::Colour::fromFloatRGBA (0.6f, 0.2f, 0.2f, 1.0f);
        if (role == "timesig")  return juce::Colour::fromFloatRGBA (0.2f, 0.2f, 0.6f, 1.0f);
        if (role == "barline")  return juce::Colour::fromFloatRGBA (0.2f, 0.6f, 0.6f, 1.0f);
        if (role == "division") return juce::Colour::fromFloatRGBA (0.6f, 0.6f, 0.2f, 1.0f);
        return juce::Colour::fromFloatRGBA (0.6f, 0.2f, 0.6f, 1.0f);
    };
    auto roleWord = [] (const juce::String& role)
    {
        if (role == "tempo")    return juce::String ("TEMPO");
        if (role == "timesig")  return juce::String ("TIME SIG");
        if (role == "barline")  return juce::String ("BARLINE");
        if (role == "division") return juce::String ("DIVISION");
        return role.toUpperCase();
    };

    const float space = spacePixels();
    const float top = (float) area.getY(), bottom = (float) area.getBottom();
    const auto nameFont = Theme::font (juce::jlimit (10.0f, 18.0f, 1.5f * space)).boldened();        // bach: 9 units, bold

    if (! names)
    {
        for (const auto& m : markers)
        {
            const float x = (float) xOf (m.ms);
            if (x < (float) area.getX() - 2.0f || x > (float) area.getRight() + 2.0f) continue;
            const bool chosen = selected.markers.count ((int) (&m - markers.data())) > 0;       // stage 4f.3
            g.setColour (chosen ? selectionColour : green);
            g.fillRect (juce::Rectangle<float> (x - (chosen ? 1.25f : 0.75f), top, chosen ? 2.5f : 1.5f, bottom - top));
            if (m.role.isNotEmpty())
            {
                g.setColour (roleColour (m.role));
                const float dash[2] = { 0.5f * space, 0.5f * space };
                g.drawDashedLine (juce::Line<float> (x, top, x, bottom), dash, 2, 1.5f);
            }
        }
        return;
    }

    // The names: bach's "smart" placing over all markers, so that a name keeps its line while the roll scrolls.
    std::vector<double> xs, widths;
    for (const auto& m : markers)
    {
        xs.push_back (xOf (m.ms));
        widths.push_back (m.name.isEmpty() ? 0.0 : (double) juce::GlyphArrangement::getStringWidth (nameFont, m.name) + 0.5 * space);
    }
    const auto lines = markerNameLines (xs, widths, space);
    const float lineHeight = nameFont.getHeight();

    for (size_t i = 0; i < markers.size(); ++i)
    {
        const auto& m = markers[i];
        const float x = (float) xs[i];
        if (x + (float) widths[i] < (float) area.getX() || x > (float) area.getRight()) continue;

        if (m.role.isNotEmpty())
        {
            // The role, as bach writes it: small capitals one under the other, left of the line (a tempo at its foot).
            const auto small = Theme::font (juce::jlimit (8.0f, 13.0f, space)).boldened();
            const auto word = roleWord (m.role);
            const float letter = small.getHeight() * 0.86f;
            const float wordTop = m.role == "tempo" ? bottom - 0.5f * space - letter * (float) word.length() : top + 0.5f * space;
            g.setColour (roleColour (m.role));
            g.setFont (small);
            for (int k = 0; k < word.length(); ++k)
                g.drawText (word.substring (k, k + 1), juce::Rectangle<float> (x - 1.7f * space, wordTop + letter * (float) k, 1.7f * space, letter),
                            juce::Justification::centred, false);
        }

        if (m.name.isNotEmpty())
        {
            const juce::Rectangle<float> box (x + 0.5f * space, top + 2.0f + (float) lines[i] * lineHeight, (float) widths[i], lineHeight);
            markers[i].nameBox = box;       // for the mouse (stage 4f.2)
            g.setColour (paper.withAlpha (0.8f));
            g.fillRect (box.withTrimmedRight (0.4f * space));
            g.setColour (selected.markers.count ((int) i) > 0 ? selectionColour : green.withAlpha (1.0f).darker (0.25f));
            g.setFont (nameFont);
            g.drawText (m.name, box, juce::Justification::centredLeft, false);
        }
    }
}

// --- Stage 11a: the bars the markers draw -------------------------------------------

namespace
{
    /** The note that stands for a tempo's note value, from Bravura's small notes for metronome marks; 0 when it has none. */
    juce::juce_wchar tempoNote (const maket::bars::Figure& figure, bool& dotted)
    {
        dotted = figure.num == 3;
        if (figure.num != 1 && figure.num != 3) return 0;
        const int plain = dotted ? figure.den / 2 : figure.den;      // 3/8 is a dotted 1/4
        if (dotted && figure.den % 2 != 0) return 0;
        switch (plain)
        {
            case 1:   return 0xECA2;    // metNoteWhole
            case 2:   return 0xECA3;    // metNoteHalfUp
            case 4:   return 0xECA5;    // metNoteQuarterUp
            case 8:   return 0xECA7;    // metNote8thUp
            case 16:  return 0xECA9;    // metNote16thUp
            case 32:  return 0xECAB;    // metNote32ndUp
            default:  return 0;
        }
    }
}

void RollView::paintBars (juce::Graphics& g, juce::Rectangle<int> area, bool texts)
{
    if (bars.isEmpty() || ! (barsShown || beatsShown)) return;
    const float top = (float) area.getY(), bottom = (float) area.getBottom();
    const float left = (float) area.getX(), right = (float) area.getRight();
    const juce::Colour barInk = juce::Colour::fromFloatRGBA (0.13f, 0.42f, 0.42f, 1.0f);        // the colour of a bar line marker, darker

    if (! texts)
    {
        for (const auto& bar : bars.bars)
        {
            const float x1 = (float) xOf (bar.start), x2 = (float) xOf (bar.end);
            if (x2 < left - 2.0f) continue;
            if (x1 > right + 2.0f) break;
            // A bar that no marker begins (before the first bar marker, after the last): a dashed line of its own.
            if (barsShown && bar.marker < 0 && x1 >= left - 2.0f)
            {
                g.setColour (barInk.withAlpha (0.55f));
                const float dash[2] = { 3.0f, 3.0f };
                g.drawDashedLine (juce::Line<float> (x1, top, x1, bottom), dash, 2, 1.0f);
            }
            // The beats: faint lines, left out where they would stand closer than six pixels.
            if (beatsShown && bar.beats.size() > 1 && (x2 - x1) / (float) bar.beats.size() >= 6.0f)
            {
                g.setColour (barInk.withAlpha (0.24f));
                for (size_t b = 1; b < bar.beats.size(); ++b)
                {
                    if (bar.beats[b].marked) continue;          // (its division marker is drawn there)
                    const float x = (float) xOf (bar.beats[b].ms);
                    if (x >= left && x <= right) g.fillRect (juce::Rectangle<float> (x - 0.5f, top, 1.0f, bottom - top));
                }
            }
        }
        return;
    }
    if (! barsShown) return;

    // Along the top of the paper: each bar's number, its metre where that changes, its tempo.
    const float height = (float) barStripHeight();
    g.setColour (paper.withAlpha (0.86f));
    g.fillRect (juce::Rectangle<float> (left, top, right - left, height));
    g.setColour (barInk.withAlpha (0.35f));
    g.fillRect (juce::Rectangle<float> (left, top + height - 1.0f, right - left, 1.0f));

    const auto bold = Theme::font (11.5f).boldened();
    const auto plain = Theme::font (11.0f);
    const float noteSpace = 3.1f;       // the staff space the small note of a tempo is drawn at
    auto& music = MusicFont::get();
    bool metreOwed = false;             // a metre that found no room in its own bar is written in the next one
    for (const auto& bar : bars.bars)
    {
        const float x1 = (float) xOf (bar.start), x2 = (float) xOf (bar.end);
        if (x2 < left) continue;
        if (x1 > right) break;
        // A tick where the bar begins, so that the number is read with its line.
        g.setColour (barInk);
        g.fillRect (juce::Rectangle<float> (x1 - 0.5f, top, 1.0f, height));

        // (A bar laid before the first marker may begin before the roll does: its words begin where the roll begins.)
        const float from = bar.start < 0.0 ? juce::jmax (x1, (float) xOf (0.0)) : x1;
        const float room = x2 - from - 7.0f;
        const auto number = juce::String (bar.number);
        const auto metre = bar.metreShown || metreOwed ? bar.metre.text() : juce::String();
        bool dotted = false;
        const auto note = music.isLoaded() ? tempoNote (bar.figure, dotted) : (juce::juce_wchar) 0;
        const auto tempoWords = (note != 0 ? juce::String ("= ") : bar.figure.text() + " = ")
                                + (std::abs (bar.tempo - std::round (bar.tempo)) < 0.05 ? juce::String (juce::roundToInt (bar.tempo)) : juce::String (bar.tempo, 1));
        const float numberWidth = juce::GlyphArrangement::getStringWidth (bold, number);
        const float metreWidth = metre.isEmpty() ? 0.0f : juce::GlyphArrangement::getStringWidth (bold, metre) + 7.0f;
        const float noteWidth = note != 0 ? (dotted ? 11.0f : 7.5f) : 0.0f;
        const float tempoWidth = barTempiShown ? 8.0f + noteWidth + juce::GlyphArrangement::getStringWidth (plain, tempoWords) : 0.0f;
        if (numberWidth > room) { metreOwed = metre.isNotEmpty(); continue; }      // too narrow even for its number
        const bool withMetre = metre.isNotEmpty() && numberWidth + metreWidth <= room;
        metreOwed = metre.isNotEmpty() && ! withMetre;
        const bool withTempo = barTempiShown && numberWidth + (withMetre ? metreWidth : 0.0f) + tempoWidth <= room;

        float x = from + 4.0f;
        const juce::Rectangle<float> line (x, top + 1.0f, room, height - 3.0f);
        g.setFont (bold);
        g.setColour (bar.marker >= 0 ? barInk.darker (0.4f) : barInk.withAlpha (0.7f));
        g.drawText (number, line, juce::Justification::centredLeft, false);
        x += numberWidth;
        if (withMetre)
        {
            g.setColour (juce::Colour::fromFloatRGBA (0.2f, 0.2f, 0.6f, 1.0f));        // a time signature marker's colour
            g.drawText (metre, line.withX (x + 7.0f), juce::Justification::centredLeft, false);
            x += metreWidth;
        }
        if (withTempo)
        {
            x += 8.0f;
            g.setColour (juce::Colour (0xff5a5a5a));
            if (note != 0)
            {
                music.draw (g, note, x, top + height - 4.5f, noteSpace);
                if (dotted) music.draw (g, 0xECB7, x + 6.2f, top + height - 4.5f, noteSpace);      // metAugmentationDot
                x += noteWidth;
            }
            g.setFont (plain);
            g.drawText (tempoWords, line.withX (x), juce::Justification::centredLeft, false);
        }
    }
}

void RollView::paintHeader (juce::Graphics& g, juce::Rectangle<int> area)
{
    juce::Graphics::ScopedSaveState state (g);
    g.reduceClipRegion (area);
    g.setColour (paper);
    g.fillRect (area);

    auto& font = MusicFont::get();
    const float space = spacePixels();
    const int staffStart = juce::roundToInt (nameColumn());

    paintStaves (g, staffStart, area.getRight());

    for (const auto& v : voices)
    {
        if (v.place.hidden) continue;

        const float topY = (float) yOf (v.place.offset + v.place.clef.topUnits());
        const float bottomY = (float) yOf (v.place.offset + v.place.clef.bottomUnits());
        if (bottomY < (float) (area.getY() - 40) || topY > (float) (area.getBottom() + 40)) continue;

        // What sounds the voice: a small tag under the name (a click changes it).
        if (v.place.voice < voiceTags.size())
        {
            const auto tag = voiceTags[v.place.voice];
            const auto box = tagBounds (v);
            const bool silent = tag == "silent";
            // Stage 4e.1: a colour and, when the tags are small, a letter of its own for every engine.
            const auto tint = tag == "synth" ? juce::Colour (0xff5b4fa8) : silent ? juce::Colour (0xff8a8a86)
                            : tag == "soundfont" ? juce::Colour (0xff9a6a1a) : tag == "VSTi/MIDI" ? juce::Colour (0xff2a62b0)
                            : tag == "open" ? juce::Colour (0xffa8456b) : juce::Colour (0xff1f7a6d);
            const auto letter = tag == "soundfont" ? juce::String ("f") : tag == "VSTi/MIDI" ? juce::String ("m") : tag.substring (0, 1);
            g.setColour (tint.withAlpha (silent ? 0.0f : 0.14f));
            g.fillRoundedRectangle (box, 4.0f);
            g.setColour (tint.withAlpha (silent ? 0.6f : 0.85f));
            g.drawRoundedRectangle (box.reduced (0.5f), 4.0f, 1.0f);
            g.setFont (Theme::font (10.5f));
            g.drawText (compactTags ? (silent ? juce::String::fromUTF8 ("\xe2\x80\x93") : letter) : tagText (v.place.voice), box.reduced (compactTags ? 0.0f : 3.0f, 0.0f),
                        juce::Justification::centred, true);
            // Stage 7b: a small tag has no room for the instrument's name: a corner tells that the voice plays on another one.
            if (compactTags && v.place.voice < voiceInstruments.size() && voiceInstruments[v.place.voice].isNotEmpty())
            {
                juce::Path corner;
                corner.addTriangle (box.getRight() - 6.0f, box.getY(), box.getRight(), box.getY(), box.getRight(), box.getY() + 6.0f);
                g.setColour (tint);
                g.fillPath (corner);
            }
        }

        // The name: in the middle of its column, in the colour of a locked, muted or solo voice, as in ScAst's roll.
        // A voice selected as such (reached from one of its chords, stage 4a) is written in the selection's colour.
        const bool voiceSelected = selected.hasVoice (v.place.voice);
        g.setFont (voiceSelected ? Theme::font (13.0f, true) : Theme::font (13.0f));
        g.setColour (voiceSelected ? selectionColour : flagColour (v.flags, ink));
        g.drawText (v.name, nameBounds (v), juce::Justification::centred, false);

        // The left end of the staves and their clefs: once for voices that share them.
        if (! v.place.ownsStaves) continue;
        g.setColour (flagColour (v.flags, staffLine));
        g.fillRect (juce::Rectangle<float> ((float) staffStart, topY, juce::jmax (1.0f, 0.11f * space), bottomY - topY));
        g.setColour (voiceSelected ? selectionColour : flagColour (v.flags, ink));       // a selected voice: its clefs too, as bach marks it
        for (const auto& staff : v.place.clef.staves)
            if (const auto sign = clefSign (staff))
                font.draw (g, sign, (float) staffStart + 0.7f * space,
                           (float) yOf (v.place.offset + v.place.clef.unitsOf (staff.clefLineStep)), space);
    }
}

void RollView::paintRuler (juce::Graphics& g, juce::Rectangle<int> area)
{
    g.setColour (paper);
    g.fillRect (area);
    g.setColour (rulerLine);
    g.fillRect (area.getX(), area.getBottom() - 1, area.getWidth(), 1);

    const auto across = rollArea();
    juce::Graphics::ScopedSaveState state (g);
    g.reduceClipRegion (area.withLeft (across.getX() - 24).withRight (across.getRight()));      // a little room for the label of 0'00"

    double major = 1.0, minor = 0.5;
    tickSteps (pixelsPerMs() * 1000.0, major, minor);
    const bool tenths = major < 1.0;
    g.setFont (Theme::font (11.0f));

    const double first = std::floor (timeAt (across.getX() - 60.0) / 1000.0 / minor) * minor;
    for (double t = juce::jmax (0.0, first); xOf (t * 1000.0) < across.getRight() + 60.0; t += minor)
    {
        const float x = (float) xOf (t * 1000.0);
        const bool isMajor = std::abs (t / major - std::round (t / major)) < 1.0e-6;
        g.setColour (rulerLine);
        g.fillRect (juce::Rectangle<float> (x - 0.5f, (float) area.getBottom() - (isMajor ? 9.0f : 5.0f), 1.0f, isMajor ? 9.0f : 5.0f));
        if (isMajor && x >= (float) across.getX() - 1.0f)
        {
            g.setColour (rulerText);
            g.drawText (clockLabel (t, tenths), juce::Rectangle<float> (x - 40.0f, 3.0f, 80.0f, 14.0f), juce::Justification::centred, false);
        }
    }
}
