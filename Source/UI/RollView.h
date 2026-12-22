// RollView.h — a roll on paper: one set of staves per voice, the notes with
// their duration lines in proportional time, a time ruler, zoom and scroll.
//
// Stage 2a draws voices, clefs, note heads, stems, ledger lines and duration
// lines; 2b the accidentals; 2c glides (pitch breakpoints), markers and the
// colours of what is locked, muted or solo; 2d the playhead and the loop
// region. Not yet: the content of slots (step 5), selecting and editing
// (step 4).
//
// Stage 4a, the first of editing: notes are selected with the mouse as in
// bach.roll (a click, ⇧ to add, a rectangle from empty paper), the real right
// button asks for a menu, ⌥⌘-drag zooms into a region, ⌃⌥-drag scrolls with a
// dragging hand; the loop's ends and the bar under it are dragged in the
// ruler. Which added keys a gesture needs comes from Model/Bindings. The view
// only shows and reports: the roll and the selection belong to the editor.
//
// The layout is bach's (Notation/Staves, Notation/Spelling), so that a roll
// looks as it does in bach.roll. The roll area is light with dark notation,
// as Joost asked on 24 Nov 2026; the frame around it keeps Maket's theme.
//
// The clefs and voice names stay at the left while the notes scroll under
// them, and the ruler stays at the top.

#pragma once

#include <JuceHeader.h>
#include <map>
#include <tuple>
#include <functional>
#include <vector>

#include "../Model/Bars.h"
#include "../Model/Bindings.h"
#include "../Model/MusicalTime.h"
#include "../Model/Roll.h"
#include "../Model/RollEdit.h"
#include "../Model/CurveEdit.h"
#include "../Model/Dynamics.h"
#include "../Notation/Glides.h"
#include "../Notation/Staves.h"
#include "ProportionStripView.h"

class RollView : public juce::Component,
                 private juce::ScrollBar::Listener,
                 private juce::Timer
{
public:
    RollView();
    ~RollView() override;

    /** Shows a roll (a copy is kept). */
    void setRoll (const maket::Roll&);

    /** How a note shows its velocity: bach's grey scale (softest almost white), a colour from blue (softest)
        to red (loudest), or bach's alpha (softest almost clear). */
    enum class VelocityDisplay { greyScale = 1, spectrum, alpha };
    VelocityDisplay velocityDisplay() const     { return velocityMode; }
    void setVelocityDisplay (VelocityDisplay);

    /** The grid notes are drawn on: 8 eighth tones, 4 quarter tones, 2 semitones (bach's tone division). */
    int toneDivision() const            { return division; }
    void setToneDivision (int);

    // --- Selecting (stage 4a) ---

    /** Where the added keys of the mouse gestures are read from. Without it: the defaults. */
    void setBindings (const maket::Bindings* b)     { bindings = b; }

    /** The roll after a change: the same view (zoom, place, playhead), the notation worked out anew. */
    void updateRoll (const maket::Roll&);

    /** Stage 8b.1: the notes that cannot be played with their exact pitch get a small mark above the head. The view
        asks for them whenever its roll changes; `refreshPitchRemarks` asks again (the instruments changed). */
    struct PitchRemark { int voice = 0, chord = 0, note = 0; juce::String why; };
    std::function<std::vector<PitchRemark> (const maket::Roll&)> pitchRemarksOf;
    void refreshPitchRemarks();
    /** The reason a note carries, or empty. */
    juce::String pitchRemarkOf (const maket::NoteRef&) const;

    /** What is drawn as selected. */
    void setSelection (const maket::RollSelection&);
    const maket::RollSelection& getSelection() const   { return selected; }
    /** The mouse changed the selection (a click at once, a rectangle when the button is let go). */
    std::function<void (const maket::RollSelection&)> onSelectionChanged;

    /** The real right button, at that time: on the paper (0), on a note (1; it is selected first if it was not),
        or on a note's duration line (2). */
    std::function<void (int where, const maket::NoteRef&, double ms)> onMenuWanted;

    // --- The mouse on notes (stage 4b) ---
    //
    // The view only measures: how far the mouse went, in milliseconds, cents and steps of velocity, with bach's
    // rules for the added keys worked in. The editor makes the change, each time anew from the roll as it was
    // when the drag began, so that a drag can go back and forth, change voices and come back.

    struct NoteDrag
    {
        enum class Kind { notes, tail, velocity, dilation, points, slope, voiceSpace, marker };
        // Stage 4f.2. `marker`: marker number `marker` (as it stood when the drag began) goes to `ms`; `markerMode` 1:
        // everything after it goes along, 2: the region before it is stretched; `markerCopies`: a copy goes instead;
        // `snapWithin` over 0: onto an onset or tail within that many ms.
        int marker = -1, markerMode = 0;
        bool markerCopies = false;
        double snapWithin = 0.0;
        // Stage 4f.1. `voiceSpace`: the space before `spaceVoice` (or after it) changes by `units` of the layout.
        int spaceVoice = -1;
        bool spaceAfter = false;
        double units = 0.0;
        Kind kind = Kind::notes;
        // Stage 4e.2. `points`: the selected glide points and tails go by `ms` and `cents`. `slope`: the segment
        // that leads to `slopePoint` of `slopeNote` bends by `slope` (up is positive).
        double slope = 0.0;
        maket::NoteRef slopeNote;
        int slopePoint = -1;
        bool newPoint = false;              // the dragged point was made by this same press: one step to undo, as in bach
        double ms = 0.0, cents = 0.0;       // since the press
        double velocity = 0.0;              // steps of velocity since the press
        bool trim = false;                  // bach's trim: the points of a glide keep their times
        bool mayChangeVoice = true;
        bool copy = false, copyIntoSameChords = false;      // the drag moves copies
        // The dilation rectangle: the factors by which it grew, and what stayed where it was.
        double timeFactor = 1.0, fixedMs = 0.0, rightMs = 0.0;
        double pitchFactor = 1.0, fixedUnits = 0.0;
    };
    std::function<void()> onDragBegin;
    std::function<void (const NoteDrag&)> onDrag;
    std::function<void (const juce::String& what)> onDragEnd;
    /** A double click on empty paper: a chord in that voice, at that time and pitch. */
    std::function<void (int voice, double ms, double cents)> onAddChord;
    /** Stage 4d.1: a place on the paper: its time, and the voice in whose room it lies (-1: in none, or not on the paper). */
    struct Place { double ms = 0.0; int voice = -1; };
    Place placeAt (juce::Point<float>) const;
    /** Where the mouse is now (bach pastes there). */
    Place mousePlace() const            { return placeAt (getMouseXYRelative().toFloat()); }
    /** Stage 4e.2, bach's click on a duration line with its added key: a glide point there (`position` from 0 to 1
        along the note). The editor makes it and answers with its index, or -1. */
    std::function<int (const maket::NoteRef&, double position)> onAddPoint;
    /** Stage 4e.2, bach's click on a glide point with its added key: that point goes. */
    std::function<void (const maket::PointRef&)> onDeletePoint;
    /** The delete key and a click on a notehead. */
    std::function<void (const maket::NoteRef&)> onDeleteNote;
    /** Stage 4c.1: the sound key and a click on empty paper: the selection is to sound at once. */
    std::function<void()> onSoundWanted;

    // --- Stage 4c.2: the time grid, what is shown, the cursor of entry note by note ---

    /** The lines of the paper: following the zoom as the ruler does (`fixed` false), or one every `periodMs`
        divided in `parts`. Parts that would lie closer than five pixels are left out, as in bach. */
    void setGrid (bool fixed, double periodMs, int parts);
    /** The distance between two lines of the paper as they are drawn now, and between two main lines, in ms.
        This is what snapping goes by (bach's current_grid_subdivision_ms). */
    double gridStepMs() const;
    double gridMainMs() const;
    bool gridIsFixed() const        { return gridFixed; }
    /** Chords without their stems, notes without the line of their duration (glides stay). */
    void setShown (bool stems, bool durationLines, bool groups = true);
    /** Stage 11a: the bars the markers draw (Model/Bars.h). `bars`: a line where a bar begins that no marker begins,
        and along the top of the paper each bar's number and its metre where that changes; `beats`: a faint line at
        every beat; `tempi`: the tempo of each bar beside its number. */
    void setBars (bool bars, bool beats, bool tempi);
    const maket::bars::Layout& barLayout() const        { return bars; }
    /** Stage 11e: the beat grid of a roll in musical time. `on`: the lines of the paper are the note values `units`
        ("1/16 1/12") inside every beat of the bars, in place of the even grid, and snapping goes by them. Lines that
        would lie closer than a few pixels are left out of the drawing, not of the snapping. Without bars the even
        grid stays. */
    void setBeatGrid (bool on, const juce::String& units);
    bool beatGridIsOn() const                           { return beatGrid && ! beatLines.empty(); }
    /** What onsets and ends snap to now: the beat grid when it is on, else the even grid as it is drawn. */
    maket::edit::TimeGrid timeGrid() const;
    /** The beats alone, as lines to go by: where every beat of every bar begins. Empty without bars. */
    maket::edit::TimeGrid beatsGrid() const;
    /** The clock of the bars (Model/MusicalTime.h), for moves along the beats. */
    maket::musical::TimeMap clock() const;
    /** Stage 4e.3: the text of slot 1 written small beside every note (bach's slot in the background), in letters
        of `size` points; only when the roll's slot 1 is a text slot. */
    void setSlotText (bool shown, int size);
    /** Stage 4e.4: the curves the notes hold in those slots, drawn thin behind them along their duration lines, each
        in its slot's colour; `strength` from 1 (hardly there) to 100 (the full colour). */
    void setCurves (bool shown, const std::vector<int>& slotNumbers, int strength);
    /** Stage 4e.3: where the head of a note is drawn now (its right edge, at its middle height), for the slot
        window; false when the note is not there. */
    bool headPlace (const maket::NoteRef&, juce::Point<float>& place) const;
    /** Stage 4e.6: the dynamics (with their hairpins) and the lyrics under the staves, the annotations over them. */
    void setChordTexts (bool dynamics, bool lyrics, bool annotations);
    /** Where a chord's dynamics, lyrics or annotation are typed: the left end and the middle of the line of a field. */
    bool textPlace (const maket::TextRef&, juce::Point<float>& place) const;
    /** A double click on dynamics, lyrics or an annotation: they are to be typed. */
    std::function<void (const maket::TextRef&)> onTextEditWanted;
    /** Stage 4e.4: where that note begins (its onset) and ends across. */
    bool noteSpan (const maket::NoteRef&, float& startX, float& endX) const;
    /** Stage 4e.3: called at every press of the mouse in the view, before anything else. */
    std::function<void()> onPressed;
    /** Stage 4e.3: a key pressed while the view has the keyboard, before anything else gets it (the Tab key would
        otherwise move the keyboard to another part of the window before a command could have it). */
    std::function<bool (const juce::KeyPress&)> onKey;
    bool keyPressed (const juce::KeyPress& key) override     { return onKey && onKey (key); }

    /** The cursor of bach's linear editing: a line through the staves of a voice at a time, with a tick on a
        natural note (`step` counts lines and spaces from middle C). */
    struct LinearCursor { bool on = false; int voice = 0; double ms = 0.0; int step = 0; };
    void setLinearCursor (const LinearCursor& where);
    /** Scrolls so that the cursor shows (bach: to a fifth from the left edge). */
    void revealTime (double ms);
    /** The key of linear editing and a click on a staff, not on a note: the cursor is wanted there. */
    std::function<void (int voice, double ms, int step)> onLinearWanted;
    /** Any other press of the mouse while the cursor stands: linear editing is over (as in bach). */
    std::function<void()> onLinearLeft;

    /** How the voices are stacked (for changes that need the heights). */
    const maket::notation::RollLayout& layout() const      { return rollLayout; }
    /** How much time the paper shows at this zoom. */
    double visibleMs() const;
    /** Takes the dilation rectangle away (the selection changed, or the roll was changed by something else). */
    void hideDilation();
    void mouseDoubleClick (const juce::MouseEvent&) override;

    /** Scrolls, if needed, so that the first selected note shows (after a step with the keys). */
    void revealSelection();
    /** Whether the first selected note shows now (stage 4c.1: only a note that showed is followed when the keys move it). */
    bool firstSelectedShows() const;
    /** Scrolls sideways by a part of what shows: 0.5 is half a page to the right. */
    void scrollByPages (double pages);

    void clear();
    bool hasRoll() const                { return ! voices.empty() || rollLength > 0.0; }

    // Zoom. Horizontal: 1 is 100 pixels a second. Vertical: 1 is bach's 100 % (a staff space of 6 pixels).
    double horizontalZoom() const       { return zoomX; }
    double verticalZoom() const         { return zoomY; }
    void setHorizontalZoom (double zoom, double anchorX = -1.0);    // anchorX: the pixel that keeps its time (default: the left edge)
    void setVerticalZoom (double zoom, double anchorY = -1.0);
    void zoomToFit();

    static constexpr double minZoomX = 0.02, maxZoomX = 40.0, minZoomY = 0.4, maxZoomY = 6.0;

    /** Called when zoom or position changed. */
    std::function<void()> onViewChanged;

    /** The time under a pixel, in ms; and what the view shows, for tests on screen. */
    double timeAt (double x) const;
    juce::String describeView() const;

    // --- The playhead and the loop (stage 2d) ---

    /** The playhead: where the sound is, or where play will begin. It is drawn in a layer of its own,
        so moving it does not draw the notes again. */
    /** `showTime`: the running time rides on the playhead (while it follows a play). */
    void setPlayhead (double ms, bool showTime = false);
    double playhead() const             { return playheadMs; }

    /** Scrolls so that `ms` shows, as bach's "ChangePage": when it has passed the right edge (or lies
        left of the view) the page turns and it stands at the left. */
    void turnPageTo (double ms);

    /** The loop region, shown in the ruler; when `on` it is tinted over the staves too. */
    void setLoop (double startMs, double endMs, bool on);

    /** A small tag under each voice's name (stage 2e: what sounds the voice); a click on it is reported. */
    /** `tags`: the engine of each voice. Stage 7b, `instruments`: the name of the instrument a voice plays on, where it
        is not the instrument of the voice's own name (else empty): the tag then reads "synth: lead". */
    void setVoiceTags (const juce::StringArray& tags, const juce::StringArray& instruments = {});

    /** Stage 2f: writes in the lower left corner how long the last drawing of the paper took, and the working out
        of the notation when the roll was opened. For judging speed with large rolls. */
    void setShowTimes (bool shouldShow)         { showTimes = shouldShow; paperLayer.repaint(); }
    bool showsTimes() const                     { return showTimes; }
    juce::String voiceName (int voice) const    { return voice >= 0 && voice < (int) voices.size() ? voices[(size_t) voice].name : juce::String(); }
    std::function<void (int voice)> onVoiceTagClicked;
    /** Stage 4f.1: the right button on a voice's name or clefs; a double click on its name. */
    std::function<void (int voice)> onVoiceMenuWanted;
    std::function<void (int voice)> onVoiceNameEditWanted;
    /** Stage 4f.2: markers. */
    std::function<void (double ms)> onMarkerAdd;
    std::function<void (int marker)> onMarkerDelete;
    std::function<void (int marker)> onMarkerMenuWanted;
    std::function<void (int marker)> onMarkerNameEditWanted;
    juce::Rectangle<int> markerNameBounds (int marker) const;
    /** Where a voice's name stands, for a field to type it in; empty when the voice is not shown. */
    juce::Rectangle<int> voiceNameBounds (int voice) const;

    /** A click or drag in the ruler: the playhead is wanted there. */
    std::function<void (double ms, bool dragging)> onPlayheadSet;
    /** A drag in the ruler with the loop's added key (⌥), or of the loop's ends or of the bar under it: the loop
        is wanted from here to there (both 0: no loop). */
    std::function<void (double startMs, double endMs)> onLoopSet;
    /** Stage 4a: an end of the loop, or the bar under it, was dragged in the ruler: the loop is wanted there,
        on or off as it was. */
    std::function<void (double startMs, double endMs)> onLoopMoved;

    // --- Stage 13a.2: the proportion strip under the time ruler ---
    /** The strip as a part of the view. The editor gives it the strip and takes its changes; the view says where a
        time stands across it. */
    ProportionStripView& proportions()              { return stripView; }
    const ProportionStripView& proportions() const  { return stripView; }
    /** Shown or not: the paper begins under it. */
    void setProportionStripShown (bool);
    bool proportionStripShown() const               { return stripShown; }
    /** The strip or its frame changed: it is drawn again, with its lines through the paper. */
    void refreshProportions();
    /** The playhead, the loop, the markers and the beginnings and ends of the notes in view. */
    std::vector<double> timesInView() const;
    /** Eight pixels in ms at this zoom: how near a dragged time must come to be caught. */
    double catchReachMs() const                     { return 8.0 / pixelsPerMs(); }

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void resized() override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseMagnify (const juce::MouseEvent&, float scaleFactor) override;

private:
    struct NoteItem
    {
        int step = 0;               // diatonic steps above middle C
        double units = 0.0;         // height in the roll, bach units
        double end = 0.0;           // ms
        int velocity = 100;
        std::vector<int> ledgers;   // steps of its ledger lines
        float headLeft = 0.0f;      // the left edge of the head, staff spaces from the stem (negative: left of it)
        bool auxiliaryStem = false; // the head does not touch the stem: a branch leads to it
        int flags = 0;              // locked, muted, solo: its own, its chord's and its voice's together
        int index = 0;              // its place in the chord, as the Roll has it
        bool selected = false;
        std::vector<maket::notation::GlidePoint> glide;     // the duration line of a note that glides; empty otherwise
        juce::String slotText;      // stage 4e.3: the text of its slot 1, when that is shown
        struct Curve { juce::Colour colour; std::vector<maket::curves::Point> points; };    // x: 0 at the onset, 1 at the end; y: 0 to 1 of the slot's range
        std::vector<Curve> curves;  // stage 4e.4: its curves that are shown behind it
        juce::juce_wchar accidental = 0;    // the sign left of the chord, 0 for none
        float accidentalLeft = 0.0f;        // the sign's left edge, staff spaces from the stem (negative: left of it)
    };
    struct ChordItem
    {
        double onset = 0.0;         // ms
        double end = 0.0;           // ms, of its longest note
        int direction = 1;          // stem: 1 up, -1 down
        int maxVelocity = 100;      // of its loudest note: the stem's
        int flags = 0;              // the chord's and its voice's
        int index = 0;              // its place in the voice, as the Roll has it
        bool selected = false;      // every note of it is selected
        double stemFromUnits = 0.0, stemToUnits = 0.0;
        double topUnits = 0.0, bottomUnits = 0.0;       // its highest and its lowest note
        int group = 0;              // stage 4d.2: bach's group it is drawn in (a beam over its chords), or 0
        std::vector<NoteItem> notes;
    };
    struct TextItem     // stage 4e.6: what a chord says under or over the staff
    {
        int kind = 0;               // 0 dynamics, 1 lyrics, 2 annotation
        int chord = 0;              // its place in the voice, as the Roll has it
        double onset = 0.0, end = 0.0;      // ms: of the note that bears it
        maket::dynamics::Dynamics marks;    // dynamics
        std::vector<double> glide;          // … and where that note's glide points stand, from 0 to 1
        juce::String text;                  // lyrics, annotation
        bool selected = false;
        juce::Rectangle<float> bounds;      // where it was drawn last: for the mouse
    };
    struct VoiceItem
    {
        maket::notation::VoicePlace place;
        juce::String name;
        int flags = 0;
        std::vector<ChordItem> chords;
        std::vector<TextItem> texts;        // in the order of the chords, the kinds of a chord together
        double lowUnits = 0.0, highUnits = 0.0;     // its lowest and its highest note (its staff, when it has no notes)
    };
    struct MarkerItem
    {
        double ms = 0.0;
        juce::String name;          // its name, or for a tempo or time signature what it holds
        juce::String role;          // empty for a plain marker
        juce::Rectangle<float> nameBox;     // where its name was drawn last: for the mouse
    };

    // The paper with everything on it is kept as a picture; the playhead lies over it.
    struct Layer : public juce::Component
    {
        Layer (RollView& o, bool isPaper) : owner (o), paper (isPaper) {}
        void paint (juce::Graphics& g) override     { if (paper) owner.paintPaper (g); else owner.paintOverlay (g); }
        RollView& owner;
        const bool paper;
    };
    Layer paperLayer { *this, true }, overlayLayer { *this, false };
    void paintPaper (juce::Graphics&);
    void paintOverlay (juce::Graphics&);
    juce::Rectangle<int> playheadStrip (double ms) const;

    bool showTimes = false;
    double rebuildMs = 0.0;
    int notesDrawn = 0;

    juce::StringArray voiceTags;
    juce::StringArray voiceInstruments;             // stage 7b
    juce::String tagText (int voice) const;
    float widestTag = 0.0f;                         // of the tags that name an instrument
    juce::Rectangle<float> tagBounds (const VoiceItem&) const;
    juce::Rectangle<float> nameBounds (const VoiceItem&) const;
    float nameColumn() const;
    void updateTagLayout();
    bool compactTags = false;                       // the staves stand too close for a tag under each name
    static constexpr float smallTag = 17.0f;

    double playheadMs = 0.0;

    bool playheadShowsTime = false;
    double loopStartMs = 0.0, loopEndMs = 0.0;
    bool loopShownOn = false;
    double loopAnchorMs = 0.0;

    // --- Stage 4a: the selection and the gestures of the mouse ---
    const maket::Bindings* bindings = nullptr;
    bool mouseIs (const char* gesture, const juce::ModifierKeys&) const;
    static int addedKeys (const juce::ModifierKeys&);

    maket::RollSelection selected;
    void markSelection();                           // brings the `selected` marks of the drawn items in line

    /** Where a note is drawn: the same reckoning as paintNotes. */
    struct NotePlace { float headLeft, headWidth, y, lineStart, lineEnd, tailY, stemX; };
    NotePlace placeOf (const VoiceItem&, const ChordItem&, const NoteItem&) const;
    enum class Part { none, head, line, stem, tail, point };
    struct Hit { Part part = Part::none; maket::NoteRef note; int point = -1; };     // `point`: which glide point (stage 4e.2)
    Hit hitAt (juce::Point<float>) const;
    maket::RollSelection notesIn (juce::Rectangle<float>) const;

    enum class Gesture { none, playhead, loopNew, loopStart, loopEnd, loopMove, rectangle, zoomIn, zoomOut, hand, pressOnNote,
                         notes, tail, velocity, dilation, points, slope, voiceSpace, marker };
    int voiceToggle = -1;           // stage 4f.2: a voice to add to the selection, or take out, if the press ends without a drag
    void toggleVoice (int voice);
    int dragMarker = -1;            // stage 4f.2: the marker being dragged
    bool markerCopies = false, markerAdds = false;
    double markerGrabMs = 0.0, markerPressMs = 0.0;
    int markerAt (juce::Point<float>, bool* onName = nullptr) const;
    int spaceVoice = -1;            // stage 4f.1: the voice whose clef is being dragged
    bool spaceAfter = false;
    int voiceLeftAt (juce::Point<float>, bool* onName = nullptr) const;     // the voice whose name or clefs lie there, left of the paper; -1

    // --- Stage 4b: dragging notes, and the dilation rectangle ---
    maket::notation::RollLayout rollLayout;
    double unitsAt (double y) const;
    void dragMeasured (juce::Point<float> mouse, const juce::ModifierKeys&);    // a move of a drag of notes, a tail, velocity or the rectangle

    // Stage 4c.1: the paper scrolls along while a drag is held at or past its edge.
    void dragTo (juce::Point<float> mouse, const juce::ModifierKeys&);
    bool scrollsAlong() const;
    juce::Point<double> edgePull (juce::Point<float> mouse) const;      // pixels a second, by how far the mouse is out
    juce::Point<float> scrolledSincePress() const;                      // how far the paper went since the press, in pixels
    juce::Rectangle<float> rectangleBox() const;                        // the selection rectangle being dragged, where it is now
    void timerCallback() override;
    juce::Point<float> lastMouse;

    // Stage 4c.2
    bool gridFixed = false;
    double gridPeriodMs = 1000.0;
    int gridParts = 10;
    bool stemsShown = true, durationLinesShown = true, groupsShown = true;
    bool barsShown = true, beatsShown = true, barTempiShown = true;            // stage 11a
    maket::bars::Layout bars;
    bool beatGrid = false;              // stage 11e
    juce::String beatUnits;
    std::vector<double> beatLines;      // the lines of the beat grid, in ms; empty when it is off or the roll has no bars
    std::vector<double> beatStarts;     // where the beats begin, to draw those lines a little darker
    maket::bars::Layout beatBars;       // the bars those lines come from: the roll's own, and more of the last one after the last note
    void refreshBeatLines();
    int barStripHeight() const;         // the room along the top of the paper for the bars' numbers; 0 when there are none
    void paintBars (juce::Graphics&, juce::Rectangle<int> area, bool texts);
    bool slotTextShown = true;          // stage 4e.3
    int slotTextSize = 11;
    bool dynamicsShown = true, lyricsShown = true, annotationsShown = true;     // stage 4e.6
    void paintTexts (juce::Graphics&, juce::Rectangle<int> area);
    float textLineY (const VoiceItem&, int kind) const;
    bool textAt (juce::Point<float>, maket::TextRef&) const;
    bool curvesShown = true;            // stage 4e.4
    std::vector<int> curveSlots { 2, 3 };
    int curveStrength = 55;
    LinearCursor linearCursor;
    void gridSteps (double& majorSeconds, double& minorSeconds) const;
    void paintLinearCursor (juce::Graphics&);
    void updatePointer (juce::Point<float> at, const juce::ModifierKeys&);     // the shape of the mouse pointer for where it is
    void modifierKeysChanged (const juce::ModifierKeys&) override;
    double pressedUnits = 0.0;                          // the height of the press on the paper
    juce::Point<float> effective, lastDragPoint;        // bach's point with the finer steps and the constraint worked in
    int mainDirection = 0;                              // -1 sideways, 1 up and down, 0 not yet known
    bool dragBegun = false, sidewaysOpen = false, upDownOpen = false;
    bool copyWanted = false, removeOnUp = false;
    maket::PointRef pressedPoint;                       // stage 4e.2: the glide point or tail the mouse was pressed on
    bool pointMadeAtPress = false;                      // ... and it was made by that press
    maket::NoteRef slopeNote;                           // the segment a slope drag bends
    int slopePoint = -1;
    maket::NoteRef pressedNote;
    int pressedStaves = 0;                              // the voice whose staves the pressed note is drawn on
    struct Dilation { double leftMs = 0.0, rightMs = 0.0, topUnits = 0.0, bottomUnits = 0.0; };
    Dilation dilation, dilationAtPress;
    bool dilationShown = false;
    enum class DilationPart { none, body, left, right, top, bottom, topLeft, topRight, bottomLeft, bottomRight };
    DilationPart dilationPart = DilationPart::none;
    DilationPart dilationPartAt (juce::Point<float>) const;
    juce::Rectangle<float> dilationBounds() const;
    void paintDilation (juce::Graphics&);
    Gesture gesture = Gesture::none;
    juce::Point<float> pressedAt, draggedTo;
    bool dragged = false, addingToSelection = false, handFine = false;
    maket::RollSelection selectionAtPress;
    double scrollMsAtPress = 0.0, scrollYAtPress = 0.0, loopStartAtPress = 0.0, loopEndAtPress = 0.0, pressMs = 0.0;
    enum class LoopPart { none, start, end, bar };
    LoopPart loopPartAt (juce::Point<float>) const;
    static constexpr int loopBarHeight = 7;

    void scrollBarMoved (juce::ScrollBar*, double newRangeStart) override;
    void updateScrollBars();
    void viewChanged();

    ProportionStripView stripView;              // stage 13a.2
    bool stripShown = false;
    int paperTop() const;                       // where the paper begins: under the ruler, and under the strip when it shows
    juce::Rectangle<int> rollArea() const;      // where notes are drawn
    double pixelsPerMs() const          { return zoomX * 0.1; }
    double pixelsPerUnit() const        { return zoomY; }
    float spacePixels() const           { return (float) (zoomY * 2.0 * maket::notation::stepUnits); }
    double xOf (double ms) const;
    double yOf (double units) const;
    int headerWidth() const;
    double zeroPad() const;

    void paintRuler (juce::Graphics&, juce::Rectangle<int> area);
    void paintMarkers (juce::Graphics&, juce::Rectangle<int> area, bool names);
    void paintStaves (juce::Graphics&, int fromX, int toX);
    void paintNotes (juce::Graphics&, juce::Rectangle<int> area);
    void paintHeader (juce::Graphics&, juce::Rectangle<int> area);

    void rebuild();
    std::map<std::tuple<int, int, int>, juce::String> pitchRemarks;        // stage 8b.1, by voice, chord and note

    maket::Roll roll;
    int division = 8;
    VelocityDisplay velocityMode = VelocityDisplay::greyScale;
    juce::Colour colourOf (int velocity, int itemFlags) const;
    static juce::Colour flagColour (int itemFlags, juce::Colour otherwise);
    std::vector<MarkerItem> markers;
    double startReach = 0.0;            // staff spaces the chords of the first quarter second reach left of their onset
    std::vector<VoiceItem> voices;
    double rollLength = 0.0;            // ms
    double heightUnits = 0.0;

    double zoomX = 0.5, zoomY = 1.0;
    double scrollMs = 0.0;              // the time at the left edge of the roll area
    double scrollY = 0.0;               // pixels scrolled down
    float nameWidth = 0.0f;             // of the widest voice name, at the font used

    juce::ScrollBar horizontalBar { false }, verticalBar { true };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RollView)
};
