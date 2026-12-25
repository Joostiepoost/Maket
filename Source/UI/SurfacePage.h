// SurfacePage.h — the page of the Build surface tab (stage 3d).
//
// The project's build surface: tracks under one another, each with its name,
// mute, solo, gain and pan on the left, and to the right its lane under a
// time ruler, with the blocks of sound placed on it. A block is dragged to
// another time or track, and by its edges to use less or more of its sound.
// Play, stop, loop and playhead work as in the roll and the sound's view.
// Every change is heard at once, kept in the project, and can be undone.
//
// The page does not own the project: that is the library's. It is told when
// the project or one of its snippets changes.

#pragma once

#include <JuceHeader.h>
#include "../Model/Bindings.h"
#include <functional>
#include <map>
#include <memory>
#include <vector>

#include "../Model/Project.h"
#include "../Model/Settings.h"
#include "../Engine/OscScheduler.h"
#include "../Engine/Synth.h"
#include "../Engine/Transport.h"
#include "../Engine/SurfaceNotes.h"
#include "../Notation/Miniature.h"
#include "../Model/Surface.h"
#include "../Model/Proportion.h"
#include "../Sound/SurfaceEngine.h"
#include "Inspector.h"
#include "ProportionStripView.h"

class SurfacePage : public juce::Component,
                    private juce::Timer,
                    private juce::ScrollBar::Listener
{
public:
    SurfacePage (maket::SurfaceEngine&, const maket::Project&, maket::Settings&, maket::OscScheduler&, maket::Synth&);
    ~SurfacePage() override;

    /** The project was opened or closed, or its library changed. */
    void projectChanged();
    /** A snippet was updated from its file, renamed, or taken out of the library. */
    void snippetChanged (const juce::String& id);
    /** Stage 7b: an instrument got another name: the rolls are read again, with what their voices play on now. */
    void instrumentsRenamed();
    /** Stage 8d: the thread that sends MIDI. */
    void setMidiOut (maket::MidiScheduler* out)     { transport.setMidiOut (out); }
    /** Stage 8a: the rack of plugins inside Maket. */
    void setPlugins (maket::PluginRack* rack)       { transport.setPlugins (rack); }
    /** Why a MIDI port is not open (empty: it is). */
    std::function<juce::String (const juce::String& port)> midiPortProblem;
    bool hasProject() const                 { return project.isOpen(); }

    /** The list on the left: the library's sounds, to be dragged onto the tracks (stage 3d.4). */
    bool hasList() const                    { return project.isOpen(); }
    /** Stage 15f: puts the keys in the search field of the list of snippets (which must show). */
    void searchList();
    void setListWidth (int width);
    int getListWidth() const                { return listWidth; }
    void setListVisible (bool shouldShow);

    bool isPlaying() const                  { return playing; }
    bool isLoopOn() const                   { return loopOn; }
    void playOrStop();
    /** Play without a moving playhead: nothing on screen follows the sound (as "play prescheduled" in the roll). */
    void playPrescheduled();
    void stopPlaying();
    void toggleLoop();
    void toStart();
    void zoomAcross (int direction);
    void zoomToFit();

    void addTrack();
    bool canUndo() const                    { return ! undoStack.empty(); }
    bool canRedo() const                    { return ! redoStack.empty(); }
    void undo();
    void redo();
    bool hasSelection() const               { return ! selection.isEmpty(); }
    int selectedCount() const               { return selection.size(); }
    void deleteSelected();
    void duplicateSelected();
    /** Stage 13b: every block selected; the selected blocks cut at the playhead (every block under it when none
        is selected); the two selected blocks swapped. */
    void selectAll();
    bool canCutAtPlayhead() const;
    void cutAtPlayhead();
    bool canSwap() const                    { return selection.size() == 2; }
    void swapSelected();
    // Stage 13d: containers.
    bool canGroup() const                   { return ! selection.isEmpty(); }
    void groupSelected();
    bool canUngroup() const;
    void ungroupSelected();
    void goInside (const juce::String& containerId);
    void goInsideSelected()                 { if (canUngroup()) goInside (selection[0]); }
    /** Back up to the level that many containers deep (0: the surface itself). */
    void goUp (int toDepth);
    int depth() const                       { return path.size(); }
    // Stage 13e: a container kept in the library, and one broken off from it again.
    bool canKeepInLibrary() const;
    void keepSelectedInLibrary();
    bool canMakeUnique() const;
    void makeSelectedUnique();
    // Stage 14a: the render.
    bool canRender() const;
    /** "Render": asks what is rendered and under which name, then renders. */
    void showRenderWindow();
    /** What is rendered: the whole surface, the selected blocks of the level that is shown, the loop's stretch of
        that level, or all of that level (the container that is shown). */
    enum class RenderWhat { surface = 0, blocks, loop, level };
    /** Renders and hands the render to the library. An empty name: named after what was rendered. Stage 14b,
        `inPlace`: one block of the render then takes the place of the blocks of notes it was made from. */
    void renderNow (RenderWhat, const juce::String& name, bool blockMarkers, bool inPlace = false);
    /** Stage 14b. Shows a block: goes to the level it lies on (`containers`, from the surface down) and selects it.
        Says so when a container on the way or the block itself is no longer there. */
    void showBlock (const juce::StringArray& containers, const juce::String& blockId);
    /** A container snippet was clicked in the library: the surface goes inside the first block of it that lies on
        the surface itself; when none does, it says how one gets there. */
    void showContainerSnippet (const juce::String& snippetId);

    /** Stage 13a: the proportion strip under the time ruler. */
    bool stripIsShown() const               { return surface.strip.shown; }
    void toggleStrip();
    void markAtPlayhead();

    /** Set by the main window. */
    std::function<juce::String()> turnAudioOn;
    std::function<void()> onWillPlay;       // whatever else sounds is to stop
    std::function<void()> onChanged;        // something the menus show has changed
    std::function<void (const juce::String& kind, const juce::String& name, const juce::StringPairArray& lines)> showDetail;
    std::function<void()> clearDetail;
    /** Stage 13b: the selected block as fields, some of which can be typed in. */
    std::function<void (const juce::String& kind, const juce::String& name, std::vector<Inspector::Field> fields, const juce::String& note)> showFields;
    /** A double click on a block: its snippet is to be opened in the library (stage 3f). */
    std::function<void (const juce::String& snippetId)> onOpenSnippet;
    /** Stage 13e. A container is to be kept in the library as a snippet of that name: gives the new snippet's id,
        or nothing when it could not be kept. */
    std::function<juce::String (const juce::String& name, const maket::Surface& inside)> onKeepContainer;
    /** Stage 13e. What a container snippet holds was changed on the surface: the library is to keep it. Gives
        what is wrong, or nothing. */
    std::function<juce::String (const juce::String& snippetId, const maket::Surface& inside)> onContainerEdited;
    /** Stage 14a. A render is to join the library under that name (the library gives it a free one): gives the new
        snippet's id, or nothing when it could not be kept. */
    std::function<juce::String (const juce::String& name, const maket::render::Rendered&, const maket::render::Order&, bool staysOnSurface)> onRender;
    /** A notes snippet's small picture (the library has them). */
    std::function<const std::vector<maket::notation::MiniLine>* (const juce::String& id)> miniatureOf;
    void audioChanged (bool isOn);
    /** The tab was brought in front: the inspector shows the selected block again. */
    void tabShown()                         { showSelection(); }

    /** Stage 4a: where the keys and the added keys of the mouse gestures are read from; and: they were changed. */
    void setBindings (const maket::Bindings* b)     { bindings = b; keysChanged(); }
    void keysChanged();

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseMagnify (const juce::MouseEvent&, float scale) override;
    bool keyPressed (const juce::KeyPress&) override;

    static constexpr int headerWidth = 204, trackHeight = 92;

private:
    class Header;
    class Shelf;
    friend class Header;
    friend class Shelf;
    enum class Drag { none, move, trimStart, trimEnd, fadeIn, fadeOut, gain, playhead, loop,
                      frame };      // stage 13b: a selection frame drawn over the tracks
    /** What of a block lies under the mouse. */
    enum class Part { none, body, start, end, fadeIn, fadeOut, gain };

    void timerCallback() override;
    void scrollBarMoved (juce::ScrollBar*, double newRangeStart) override;

    // --- The surface and its sounds ---
    void load();
    void save();
    std::shared_ptr<const maket::Sound> soundOf (const juce::String& snippetId);
    std::shared_ptr<const maket::Roll> rollOf (const juce::String& snippetId);         // stage 3e: a notes snippet's roll
    bool isNotes (const juce::String& snippetId) const;
    std::vector<maket::NoteBlock> noteBlocks();                                         // of the tracks that sound
    double soundLength (const juce::String& snippetId) const;
    void rebuild();                         // the arrangement the engine plays, from the surface as it is
    void derive();                          // what drawing needs of the surface, worked out once per change (see `drawn`)
    void beginGesture();
    void touched();
    void endGesture();
    void edit (const std::function<void()>& change);
    void restore (const maket::Surface&);
    void syncHeaders();
    void select (const juce::String& placementId);         // that block alone; empty: nothing
    /** Stage 13b: several blocks can be selected. */
    void setSelection (const juce::StringArray& placementIds);
    bool isSelected (const juce::String& placementId) const    { return selection.contains (placementId); }
    /** The selected block when exactly one is selected; otherwise null. */
    const maket::Placement* onlySelected() const;
    void showSelection();
    /** A typed time ("12'00", "65.455"), or a proportion of the strip's frame when the strip shows ("1/3", "golden",
        a mark's name). `asLength`: a stretch of the frame, not a place in it. Below 0: not understood. */
    double typedTime (const juce::String& text, bool asLength) const;
    void setNotice (const juce::String& text, bool isProblem = false);
    void updateBar();

    // --- Tracks (called by their headers) ---
    void trackChanged (const juce::String& trackId, const std::function<void (maket::SurfaceTrack&)>& change);
    void showTrackMenu (const juce::String& trackId);
    void moveTrack (const juce::String& trackId, int by);
    void setCurrentTrack (const juce::String& trackId);

    // --- Blocks ---
    void showLaneMenu (int trackIndex, double atMs);
    void showBlockMenu (const juce::String& placementId);
    void showSoundsMenu();
    juce::PopupMenu soundsMenu (int firstId, std::vector<juce::String>& ids) const;
    void addBlock (const juce::String& snippetId, const juce::String& trackId, double atMs);
    const maket::Placement* blockAt (juce::Point<int>) const;
    juce::Rectangle<int> blockBounds (const maket::Placement&) const;
    void paintBlock (juce::Graphics&, const maket::Placement&, juce::Rectangle<int> lanes, double crossingInMs) const;
    Part partAt (const maket::Placement&, juce::Point<int>) const;
    juce::Rectangle<int> gainTagBounds (const maket::Placement&) const;
    void paintHandles (juce::Graphics&, const maket::Placement&) const;
    void setHovered (const juce::String& placementId);

    // --- Snapping ---
    bool snapping (const juce::ModifierKeys& m) const;
    std::vector<double> snapTargets (const juce::StringArray& exceptPlacements, bool withPlayhead) const;
    /** Stage 13a. The lines of the proportion strip a drag catches on, after the targets above: its divisions and
        series. (Marks and the frame's ends are among the targets themselves: they hold more strongly.) */
    std::vector<double> stripLines() const;
    /** `ms` at the nearest target within reach; failing that at the nearest line of the strip, within a shorter reach. */
    double snapTo (double ms, const std::vector<double>& targets, const std::vector<double>& lines, double reach, double* caught = nullptr) const;

    // --- The proportion strip (stage 13a; since 13b the part the edition view uses too draws and handles it) ---
    void setUpStrip();
    juce::Rectangle<int> stripBounds() const;       // under the time ruler, from the track headers on; empty when the strip is hidden
    void placeStrip();
    juce::String frameName (const maket::ProportionFrame&) const;
    /** The strip was changed on the strip itself (a drag under way, or a change that is done). */
    void stripChanged (const maket::ProportionStrip& next, bool finished, const juce::String& what);
    /** A change to the strip alone: kept and undone as any other, but nothing that sounds is built anew. */
    void stripEdit (const std::function<void()>& change);
    void stripTouched();
    void paintStripLines (juce::Graphics&, juce::Rectangle<int> lanes, int tracksEnd) const;
    double snapReach() const                                { return 8.0 / pixelsPerMs; }
    const maket::Bindings* bindings = nullptr;

    // --- The list of sounds on the left (called by it) ---
    void shelfDragged (const juce::String& snippetId, juce::Point<int> at, const juce::ModifierKeys&);
    void shelfDropped (const juce::String& snippetId, juce::Point<int> at, const juce::ModifierKeys&);
    void shelfPicked (const juce::String& snippetId);
    juce::Rectangle<int> workArea() const;      // the page without the list

    // --- The view ---
    juce::Rectangle<int> rulerArea() const;
    juce::Rectangle<int> lanesArea() const;
    double msAt (int x) const;
    int xOf (double ms) const;
    int trackTop (int index) const;
    int trackIndexAt (int y) const;
    int rowsToShow() const;                 // the tracks, and one more while a block is dragged (the track it may make)
    void viewChanged();
    void zoomAround (double factor, double anchorMs);
    void repaintPlayhead (double before, double after);

    maket::SurfaceEngine& engine;
    const maket::Project& project;
    juce::File loadedFolder;
    maket::Surface surface;             // the level that is shown: the whole surface, or the inside of a container (stage 13d)
    maket::Surface root;                // the whole surface as the project keeps it
    juce::StringArray path;             // the containers gone into, from the surface down
    mutable std::vector<juce::Rectangle<int>> crumbAreas;       // the names of the row at the top that can be clicked
    void commitLevel();
    /** Stage 13e: the container snippet the level that is shown belongs to (the innermost linked container gone
        into); empty when it belongs to the surface alone. */
    juce::String levelOwner() const;
    void showLevel();
    double wholeOf (const maket::Placement&) const;
    void paintContainer (juce::Graphics&, const maket::Placement&, juce::Rectangle<int> bounds, juce::Rectangle<int> shown, bool picked) const;
    void paintFolderBand (juce::Graphics&, const maket::Placement&, juce::Rectangle<int> block) const;     // stage 15f
    std::map<juce::String, std::shared_ptr<const maket::Sound>> sounds;     // by snippet; null: could not be read
    std::map<juce::String, std::shared_ptr<const maket::Roll>> rolls;       // the same for notes snippets
    maket::Settings& settings;
    maket::OscScheduler& scheduler;
    maket::Synth& synth;
    maket::Transport transport;             // plays the note blocks, as one roll (stage 3e)
    std::vector<maket::Surface> undoStack, redoStack;
    /** Stage 3f.1. What a redraw needs to know of all blocks together, kept from one change of the surface to the
        next, so that the thirty redraws a second of a moving playhead do not work it out anew for thousands of
        blocks: the order in which blocks are drawn (by their start), and how long each fades in and out (its own
        fades and the crossings with its neighbours). One entry per placement, in the surface's order. */
    struct Drawn { std::vector<int> order; std::vector<double> fadeIn, fadeOut; };
    Drawn drawn;
    maket::Surface beforeGesture;
    bool gestureOpen = false, gestureChanged = false;

    juce::StringArray selection;            // the selected blocks (stage 13b: there can be several)
    juce::String currentTrack, hovered;
    bool snapOn = true;
    double snapLine = -1.0;                 // where a drag has caught on (ms), shown as a line; -1: nowhere
    ProportionStripView stripView;          // the proportion strip, under the time ruler
    juce::String ghostSnippet;              // a sound being dragged from the list
    double ghostMs = 0.0;
    int ghostTrack = -1;                    // the track under it; one past the last: a new track; -1: not over the tracks
    std::unique_ptr<Shelf> shelf;
    int listWidth = 200;
    bool listVisible = true;
    Drag drag = Drag::none;
    maket::Placement grabbed;               // the block as it was when the drag began
    // Stage 13b.
    bool clickedInGroup = false;            // the press was on one of several selected blocks: a click without a drag selects it alone
    juce::StringArray frameBase;            // what was selected when a selection frame began (kept when the add key is held)
    juce::Rectangle<int> frameDrawn;        // the selection frame as it is drawn now; empty: none
    double grabMs = 0.0, dragAnchor = 0.0;
    // Stage 4a: an end of the loop, or the bar under it, caught in the ruler.
    int loopCaught = 0;             // a loophandles::Part
    bool loopCaughtMoved = false;
    double loopStartAtPress = 0.0, loopEndAtPress = 0.0, pressedMs = 0.0;
    juce::Point<int> downAt;

    double pixelsPerMs = 0.05, scrollMs = 0.0;
    int scrollY = 0;
    double playhead = 0.0, playedFrom = 0.0;
    double loopStart = 0.0, loopEnd = 0.0;
    bool loopOn = false, playing = false, wasPlaying = false;
    bool newTrackBelow = false;             // a block is being dragged below the last track: it gets a new one when let go
    juce::String notice;
    bool noticeIsProblem = false;

    juce::Component headerHolder;
    juce::OwnedArray<Header> headers;
    juce::TextButton playButton { "Play" }, stillButton { "Play ps" }, stopButton { "Stop" }, loopButton { "Loop" };
    bool still = false;                     // this play goes without a moving playhead: nothing is drawn while it sounds
    juce::TextButton addTrackButton { "+ Track" }, addSoundButton { "+ Snippet" }, snapButton { "Snap" }, stripButton { "Proportions" };
    juce::TextButton zoomOutButton { juce::String::fromUTF8 ("\xe2\x88\x92") }, zoomInButton { "+" }, fitButton { "Fit" };
    juce::ScrollBar scrollBar { false }, downBar { true };

    static constexpr int rowHeight = 40, rulerHeight = 28, stripHeight = 30, barThickness = 12, undoMost = 200;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SurfacePage)
};
