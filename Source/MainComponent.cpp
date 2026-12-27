// MainComponent.cpp

#include "MainComponent.h"
#include <typeinfo>
#include "UI/KeyLog.h"
#include "UI/Keys.h"
#include "Model/AppInfo.h"
#include "Engine/ConTimbre.h"

MainComponent::MainComponent()
{
    synth.setSoundfontPlayer (&soundfonts);         // stage 4g.2: the soundfont voices sound along with the synth
    midiScheduler.setSink (&midiPorts);             // stage 8d: MIDI messages leave by the ports
    audioOutput.setPluginRack (&pluginRack);        // stage 8a: the plugins sound through Maket's own output
    juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
    setOpaque (true);

    const auto& app = maket::appInfo();
    tabBar.setNote (juce::String (app.name) + " " + app.shown);
    tabBar.onSelect = [this] (int index) { showTab (index); };
    tabBar.listButton.onClick      = [this] { setListShown (! listShown); };
    tabBar.inspectorButton.onClick = [this] { setInspectorShown (! inspectorShown); };
    tabBar.editionButton.onClick = [this] { commandManager.invokeDirectly (cmdEditionPanel, true); };      // stage 9b
    // Stage 9f.1: the script window is opened from the Edition panel ("Edit…"), the menu or its key; the panel lists the saved scripts.
    scriptdesk::desk().show = [this] { showScriptWindow(); };
    scriptdesk::desk().saved = maket::script::Shelf (settings.getFolder ("scriptsFolder")).saved();
    tabBar.audioButton.onClick     = [this] { setAudioOn (! isAudioOn()); };
    addAndMakeVisible (tabBar);

    // How the window was left: panels, widths, the tab in front.
    windowState.load();
    listShown = windowState.listShown();
    inspectorShown = windowState.inspectorShown();

    // Read the settings before anything uses them. A problem with the file
    // is shown on the preferences page; Maket starts all the same.
    newOnThisMac = ! settings.getFile().existsAsFile();        // stage 15f
    const auto settingsRead = settings.load();
    const auto keysRead = bindings.load();          // stage 4a; what could not be used is told on the page "Keys and mouse"

    for (int i = 0; i < Tabs::count; ++i)
    {
        if (i == Tabs::utilities)
        {
            auto page = std::make_unique<UtilitiesPage> (settings, bindings, oscScheduler);
            utilities = page.get();
            utilities->setSettingsNotice (settingsRead.getErrorMessage());
            utilities->setKeysNotice (keysRead.getErrorMessage());
            utilities->onKeysChanged = [this] { keysChanged(); };
            // Stage 7a: the page "Instruments" shows and changes the list of the project that is open.
            utilities->instruments().project = [this] () -> maket::Project*
            {
                return library != nullptr && library->hasProject() ? &library->getProject() : nullptr;
            };
            utilities->instruments().onRenamed = [this] (const juce::String& was, maket::slots::VoiceEngine engine, const juce::String& now)
            {
                if (engine == maket::slots::VoiceEngine::midi) pluginHost.instrumentRenamed (was, now);       // stage 8a: its plugin stays as it is
                if (library != nullptr) library->instrumentRenamed (was, engine, now);
                if (surface != nullptr) surface->instrumentsRenamed();
            };
            utilities->instruments().preferredLevel = [this] (maket::slots::VoiceEngine e)
            {
                return settings.getDouble (e == maket::slots::VoiceEngine::soundfont ? "soundfontLevel" : "synthLevel");
            };
            // Stage 8d: the MIDI ports an instrument on VSTi/MIDI can go to.
            utilities->instruments().midiPorts = [this] { return midiPorts.existingPorts(); };
            utilities->instruments().midiPortProblem = [this] (const juce::String& port) { return midiPorts.problemOf (port); };
            utilities->instruments().onChanged = [this] { refreshMidiPorts(); refreshPlugins(); if (library != nullptr) library->instrumentsChanged(); };
            // Stage 8a: the plugins this computer has, and those of the open project.
            utilities->instruments().pluginChoices = [this]
            {
                std::vector<InstrumentsPage::PluginChoice> choices;
                for (const auto& found : pluginCatalogue.instruments())
                    choices.push_back ({ found.name, found.manufacturerName, found.pluginFormatName == "AudioUnit" ? juce::String ("AU") : found.pluginFormatName, PluginCatalogue::describe (found) });
                return choices;
            };
            utilities->instruments().pluginStatus = [this] (const juce::String& instrument)
            {
                const auto status = pluginHost.statusOf (instrument);
                InstrumentsPage::PluginStatus told;
                told.words = status.words;
                told.loaded = status.state == PluginHost::State::loaded;
                told.canTryAgain = status.state == PluginHost::State::switchedOff || status.state == PluginHost::State::failed || status.state == PluginHost::State::notThere;
                return told;
            };
            utilities->instruments().showPluginWindow = [this] (const juce::String& instrument) { pluginHost.showWindow (instrument); };
            utilities->instruments().pluginDials = [this] (const juce::String& instrument) { return pluginHost.dialsOf (instrument); };                 // stage 8c.3
            utilities->instruments().listenForDial = [this] (const juce::String& instrument, bool on) { pluginHost.listenForDial (instrument, on); };
            utilities->instruments().takeTurnedDial = [this] (const juce::String& instrument) { return pluginHost.takeTurnedDial (instrument); };
            utilities->instruments().sendMidiNow = [this] (const std::vector<maket::midi::TimedMidi>& messages)        // stage 8b.1
            {
                for (const auto& m : messages)
                {
                    if (maket::midi::isPluginPort (m.port)) pluginRack.sendNow (m);
                    else                                    midiPorts.sendMidi (m.port, m.message);
                }
            };
            utilities->instruments().tryPluginAgain = [this] (const juce::String& instrument)
            {
                if (library != nullptr && library->hasProject()) pluginHost.tryAgain (&library->getProject(), instrument);
            };
            utilities->instruments().lookForPlugins = [this] (bool alsoLeftOut) { pluginCatalogue.startLooking (alsoLeftOut); };
            utilities->instruments().stopLooking = [this] { pluginCatalogue.stopLooking(); };
            utilities->instruments().lookingProgress = [this] { return pluginCatalogue.progress(); };
            utilities->instruments().pluginsLeftOut = [this] { return pluginCatalogue.leftOut(); };
            utilities->instruments().pluginsHeld = [this] { return pluginHost.isHeld(); };
            utilities->instruments().loadHeldPlugins = [this]
            {
                if (library != nullptr && library->hasProject()) pluginHost.release (&library->getProject());
            };
            utilities->instruments().pluginsLoading = [this] { return pluginHost.anyLoading(); };
            pluginHost.onChanged = [this] { if (utilities != nullptr) utilities->instruments().refresh(); };
            pluginCatalogue.onChanged = [this] { if (utilities != nullptr) utilities->instruments().refresh(); };
            // Stage 4e.1: the page "Slots" shows and changes the table of the project that is open.
            utilities->slots().projectPlan = [this] (maket::slots::Plan& plan)
            {
                if (library == nullptr || ! library->hasProject()) return false;
                plan = library->getProject().getPlan();
                return true;
            };
            utilities->slots().addSlot = [this] (int number, const juce::String& name, const juce::String& kind)
            {
                return library != nullptr ? library->addProjectSlot (number, name, kind) : juce::Result::fail ("No project is open.");
            };
            utilities->slots().removeSlot = [this] (int number)
            {
                return library != nullptr ? library->removeProjectSlot (number) : juce::Result::fail ("No project is open.");
            };
            // Stage 4e.7: the velocity of each dynamic mark, kept with the project.
            utilities->slots().projectLevels = [this] (maket::dynamics::Levels& levels)
            {
                if (library == nullptr || ! library->hasProject()) return false;
                levels = library->getProject().getLevels();
                return true;
            };
            utilities->slots().setLevel = [this] (const juce::String& mark, int velocity)
            {
                return library != nullptr ? library->setProjectLevel (mark, velocity) : juce::Result::fail ("No project is open.");
            };
            utilities->slots().resetLevels = [this]
            {
                return library != nullptr ? library->resetProjectLevels() : juce::Result::fail ("No project is open.");
            };
            utilities->onKeySelected = [this] (const maket::BindingInfo& info)
            {
                const bool isMouse = info.kind == maket::BindingKind::mouse;
                const auto now = bindings.get (info.id), usual = maket::KeyChord::fromText (info.defaultValue);
                juce::StringPairArray lines;
                lines.set ("What it does", juce::String::fromUTF8 (info.help));
                if (isMouse) lines.set ("Made on", juce::String::fromUTF8 (info.target));
                lines.set (isMouse ? "Added keys now" : "Key now", now.isEmpty() ? juce::String ("none") : now.toDisplay());
                lines.set ("Default", usual.isEmpty() ? juce::String ("none") : usual.toDisplay());
                lines.set ("Counts", info.place == maket::BindingPlace::everywhere ? "everywhere in the window"
                                     : info.place == maket::BindingPlace::roll || info.place == maket::BindingPlace::rollPaper ? "while a roll is in front"
                                     : info.place == maket::BindingPlace::surface || info.place == maket::BindingPlace::surfaceBlocks ? "on the build surface"
                                     : info.place == maket::BindingPlace::surfaceClick ? "at a click on the build surface, and when a selection frame is begun there"
                                     : info.place == maket::BindingPlace::inspector ? "while the inspector has the keys"
                                     : info.place == maket::BindingPlace::rollNote ? "on a note of the roll in front"
                                     : info.place == maket::BindingPlace::rollEmpty ? "on empty paper of the roll in front"
                                     : info.place == maket::BindingPlace::rollLine ? "on a duration line of the roll in front"
                                     : info.place == maket::BindingPlace::curvePoint ? "on a point of a curve, in the window of its slot"
                                     : info.place == maket::BindingPlace::curveSegment ? "on a segment of a curve, in the window of its slot"
                                     : info.place == maket::BindingPlace::curveBack ? "in the window of a curve's slot, away from its points"
                                     : info.place == maket::BindingPlace::curveDouble ? "at a double click on a point of a curve"
                                     : info.place == maket::BindingPlace::curveRelease ? "when a selection rectangle in the window of a curve is let go"
                                     : info.place == maket::BindingPlace::rollDrag ? "while a note, a tail or the dilation rectangle is dragged in a roll"
                                     : info.place == maket::BindingPlace::rollRelease ? "at the moment a selection rectangle is let go in a roll"
                                     : info.place == maket::BindingPlace::ruler ? "in the ruler of a roll, of a sound and of the build surface"
                                     : "in a roll, a sound and on the build surface");
                if (juce::String (info.row).isNotEmpty()) lines.set ("Row in the list of bach's commands", info.row);
                lines.set ("Name in the keys file", info.id);
                inspector.showDetail (juce::String::fromUTF8 (isMouse ? "Mouse gesture  \xc2\xb7  " : "Key  \xc2\xb7  ") + juce::String::fromUTF8 (info.group), juce::String::fromUTF8 (info.label), lines);
            };
            utilities->onSettingSelected = [this] (const maket::SettingInfo& info) { showSetting (info); };
            pages[(size_t) i] = std::move (page);
        }
        else if (i == Tabs::library)
        {
            audioOutput.setSoundPlayer (&soundPlayer);
            auto page = std::make_unique<LibraryPage> (settings, bindings, windowState, oscScheduler, synth, audioOutput, soundPlayer);
            page->setInspector (&inspector);
            page->showInspectorPanel = [this] { if (! inspectorShown) setInspectorShown (true); };
            page->onCommandsChanged = [this] { commandManager.commandStatusChanged(); updatePanelButtons(); };
            PreferencesPage::audioOutputNames = [this] { return audioOutput.outputNames(); };
            PreferencesPage::audioOutputState = [this] { return audioOutput.describe(); };
            library = page.get();
            library->setMidiOut (&midiScheduler);        // stage 8d
            library->setPlugins (&pluginRack);           // stage 8a
            library->midiPortProblem = [this] (const juce::String& port) { return midiPorts.problemOf (port); };
            library->turnAudioOn = [this] { return setAudioOn (true); };
            library->onChanged = [this]
            {
                refreshMidiPorts();                     // (a project was opened: its ports are there before the first Play)
                refreshPlugins();                       // stage 8a: and its plugins are loaded
                if (surface != nullptr) surface->projectChanged();
                if (utilities != nullptr) utilities->projectChanged();
                resized();
                updatePanelButtons();
                commandManager.commandStatusChanged();
            };
            library->onSnippetChanged = [this] (const juce::String& id)
            {
                if (surface != nullptr) surface->snippetChanged (id);
                if (utilities != nullptr) utilities->projectChanged();      // stage 7b: the list of instruments follows the rolls
            };
            library->onWillPlay = [this] { refreshMidiPorts(); pluginHost.saveSettings(); if (surface != nullptr) surface->stopPlaying(); };
            library->onHelp = [this] { showHelp(); };       // stage 15f
            library->onAbout = [this] { showAbout(); };
            library->onBeforeProjectCopy = [this] { pluginHost.saveSettings (true); };      // stage 15b: the copy holds the plugins' settings as they are now
            library->onShowBlock = [this] (const juce::StringArray& containers, const juce::String& blockId)      // stage 14b: the block a rendered note came from
            {
                if (surface == nullptr) return;
                showTab (Tabs::buildSurface);
                surface->showBlock (containers, blockId);
                commandManager.commandStatusChanged();
            };
            library->onShowContainer = [this] (const juce::String& id)      // stage 13e: a container snippet is looked into on the build surface
            {
                if (surface == nullptr) return;
                showTab (Tabs::buildSurface);
                surface->showContainerSnippet (id);
                commandManager.commandStatusChanged();
            };
            pages[(size_t) i] = std::move (page);
        }
        else if (i == Tabs::buildSurface && library != nullptr)
        {
            // Stage 3d. The library's page was made just before this one and outlives it.
            audioOutput.setSurfaceEngine (&surfaceEngine);
            auto page = std::make_unique<SurfacePage> (surfaceEngine, library->getProject(), settings, oscScheduler, synth);
            page->setBindings (&bindings);
            surface = page.get();
            surface->setMidiOut (&midiScheduler);        // stage 8d
            surface->setPlugins (&pluginRack);           // stage 8a
            surface->midiPortProblem = [this] (const juce::String& port) { return midiPorts.problemOf (port); };
            surface->turnAudioOn = [this] { return setAudioOn (true); };
            surface->onWillPlay = [this] { refreshMidiPorts(); pluginHost.saveSettings(); if (library != nullptr) library->stopEverything(); };
            surface->onChanged = [this] { commandManager.commandStatusChanged(); };
            surface->onOpenSnippet = [this] (const juce::String& id)
            {
                if (library == nullptr) return;
                library->showSnippet (id);
                showTab (Tabs::library);
                cameFromSurface = true;         // (after the change of tab, which forgets it)
                commandManager.commandStatusChanged();
            };
            surface->miniatureOf = [this] (const juce::String& id) { return library != nullptr ? library->miniature (id) : nullptr; };
            // Stage 13e: a container kept in the library, and a change inside one that is.
            surface->onKeepContainer = [this] (const juce::String& name, const maket::Surface& inside)
            {
                return library != nullptr ? library->keepContainer (name, inside) : juce::String();
            };
            surface->onContainerEdited = [this] (const juce::String& id, const maket::Surface& inside)
            {
                return library != nullptr ? library->containerEdited (id, inside) : juce::String();
            };
            // Stage 14a: a render joins the library and is shown there, in the edition view.
            // Stage 14b: a render whose block takes the place of its blocks is looked at where it lies, on the surface.
            surface->onRender = [this] (const juce::String& name, const maket::render::Rendered& rendered, const maket::render::Order& order, bool staysOnSurface)
            {
                if (library == nullptr) return juce::String();
                const auto id = library->keepRender (name, rendered, order);
                if (id.isEmpty() || staysOnSurface) return id;
                showTab (Tabs::library);
                cameFromSurface = true;         // (after the change of tab, which forgets it)
                commandManager.commandStatusChanged();
                return id;
            };
            // Only while the build surface is in front: a roll that is being edited is kept a moment after every
            // change, the surface behind it reads the project again, and its selected block must not take the
            // inspector away from the roll (Joost, 6 Dec: "the inspector jumps to a summary display after typing").
            surface->showDetail = [this] (const juce::String& kind, const juce::String& name, const juce::StringPairArray& lines)
            {
                if (tabBar.getCurrent() == Tabs::buildSurface) inspector.showDetail (kind, name, lines);
            };
            surface->clearDetail = [this] { if (tabBar.getCurrent() == Tabs::buildSurface) inspector.clearDetail(); };
            // Stage 13b: the selected block as fields; start, end and length can be typed, and gain and fades of a sound.
            surface->showFields = [this, owner = surface] (const juce::String& kind, const juce::String& name, std::vector<Inspector::Field> fields, const juce::String& note)
            {
                if (tabBar.getCurrent() == Tabs::buildSurface) inspector.showFields (owner, kind, name, std::move (fields), note);
            };
            pages[(size_t) i] = std::move (page);
        }
        else
        {
            pages[(size_t) i] = std::make_unique<EmptyPage> (i);
        }
        addChildComponent (*pages[(size_t) i]);
    }
    addAndMakeVisible (inspector);

    // The edges of the two panels: drag to change the width, double click for the first width.
    listEdge.onDragStart = [this] { widthAtDragStart = windowState.listWidth(); };
    listEdge.onDrag      = [this] (int moved) { windowState.setListWidth (widthAtDragStart + moved); applyPanelWidths(); };
    listEdge.onReset     = [this] { windowState.setListWidth (maket::WindowState::listWidthDefault); applyPanelWidths(); };
    listEdge.onDragEnd   = [this] { windowState.save(); };
    inspectorEdge.onDragStart = [this] { widthAtDragStart = windowState.inspectorWidth(); };
    inspectorEdge.onDrag      = [this] (int moved) { windowState.setInspectorWidth (widthAtDragStart - moved); applyPanelWidths(); };
    inspectorEdge.onReset     = [this] { windowState.setInspectorWidth (maket::WindowState::inspectorWidthDefault); applyPanelWidths(); };
    inspectorEdge.onDragEnd   = [this] { windowState.save(); };
    addChildComponent (listEdge);
    addChildComponent (inspectorEdge);
    if (utilities != nullptr)
    {
        utilities->setListWidth (windowState.listWidth());
        utilities->setListVisible (listShown);
    }
    if (library != nullptr)
    {
        library->setListWidth (windowState.listWidth());
        library->setListVisible (listShown);
    }
    if (surface != nullptr)
    {
        surface->setListWidth (windowState.listWidth());
        surface->setListVisible (listShown);
    }
    inspector.setVisible (inspectorShown);

    commandManager.registerAllCommandsForTarget (this);
    commandManager.setFirstCommandTarget (this);
    addKeyListener (commandManager.getKeyMappings());
    addKeyListener (&keyLogger);        // added last, so asked first: it only writes the key down
    setApplicationCommandManagerToWatch (&commandManager);
   #if JUCE_MAC
    appleMenuExtra.addCommandItem (&commandManager, cmdAbout);      // stage 15f: "About Maket" where a Mac has it
    juce::MenuBarModel::setMacMainMenu (this, &appleMenuExtra);
   #endif

    tabBar.setCurrent (Tabs::library);          // stage 3b: Maket opens on the start panel, in the first tab
    pages[(size_t) tabBar.getCurrent()]->setVisible (true);
    inspector.setTab (tabBar.getCurrent());
    updatePanelButtons();

    // Stage 15f: on a Mac that never ran Maket nothing is set yet. Maket opens all the same, says so on its start
    // panel, and puts the Help's first topic beside it. The settings are written now, so that this happens once.
    if (newOnThisMac)
    {
        settings.save();
        if (library != nullptr)
            library->sayOnStartPanel ("Maket is new on this Mac, and nothing needs setting to look around. What there is to set (where the conTimbre ePlayer "
                                "listens, the audio output, the folders for projects and scripts) is on Utilities > Preferences, and Help > Getting started "
                                "goes through it.");
        juce::Timer::callAfterDelay (900, [safe = juce::Component::SafePointer<MainComponent> (this)]
        {
            if (safe != nullptr) safe->showHelp ("getting-started");
        });
    }

    setWantsKeyboardFocus (true);
    setSize (1400, 860);

    // Stage 8a: how the last run ended. After an unexpected end nothing with plugins is opened before the user has
    // been asked (Joost, 13 Dec 2026): a project that comes in meanwhile, from the command line, is held without them.
    const auto lastRun = pluginGuard.beginRun();
    if (lastRun.unexpected)
    {
        pluginHost.holdNextProject();
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<MainComponent> (this), lastRun] { if (safe != nullptr) safe->askAfterUnexpectedClose (lastRun); });
    }
}

void MainComponent::refreshPlugins()
{
    auto* project = library != nullptr && library->hasProject() ? &library->getProject() : nullptr;
    // A project opened with the Option key down is opened without its plugins.
    if (project != nullptr && project->getFolder().getFullPathName() != pluginHost.folder() && juce::ModifierKeys::currentModifiers.isAltDown())
        pluginHost.holdNextProject();
    pluginHost.sync (project);
}

void MainComponent::askAfterUnexpectedClose (const maket::PluginGuard::LastRun& last)
{
    juce::String words ("Maket did not quit in the ordinary way the last time. Your rolls are on disk as they were after their last change.");
    if (last.wasLoading)
        words << "\n\nIt was loading the plugin \"" << last.loading.plugin << "\" for the instrument \"" << last.loading.instrument << "\" of the project \""
              << juce::File (last.loading.project).getFileName() << "\". That plugin stays switched off for this instrument until you ask for it again on the page Instruments (click its row).";
    for (const auto& window : last.windows)
        words << "\n\nThe window of the plugin \"" << window.plugin << "\" (instrument \"" << window.instrument << "\") was open.";

    const juce::File folder (last.project);
    const bool canOpen = last.project.isNotEmpty() && maket::Project::isProject (folder) && library != nullptr;
    auto options = juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::WarningIcon)
                                            .withTitle ("Maket closed unexpectedly")
                                            .withAssociatedComponent (this);
    if (! canOpen)
    {
        pluginHost.holdNextProject (false);
        juce::AlertWindow::showAsync (options.withMessage (words).withButton ("OK"), nullptr);
        return;
    }
    words << "\n\nThe project that was open: \"" << folder.getFileName() << "\".";
    juce::AlertWindow::showAsync (options.withMessage (words).withButton ("Open It").withButton ("Open It without Its Plugins").withButton ("Not Now"),
        [safe = juce::Component::SafePointer<MainComponent> (this), folder] (int chosen)
        {
            if (safe == nullptr || safe->library == nullptr) return;
            auto& self = *safe;
            const bool openAlready = self.library->hasProject() && self.library->getProject().getFolder() == folder;
            self.pluginHost.holdNextProject (false);
            if (chosen == 1)            // open it, with its plugins
            {
                if (openAlready) self.pluginHost.release (&self.library->getProject());
                else             { self.showTab (Tabs::library); self.library->openProject (folder); }
            }
            else if (chosen == 2)       // without its plugins
            {
                if (! openAlready) { self.pluginHost.holdNextProject(); self.showTab (Tabs::library); self.library->openProject (folder); }
            }
            // "Not now": nothing is opened; a project that came in meanwhile stays without its plugins until "Load them".
        });
}

void MainComponent::refreshMidiPorts()
{
    if (library == nullptr || ! library->hasProject()) return;
    juce::StringArray wanted;
    for (const auto& entry : library->getProject().midiDestinations())
        if (! maket::midi::isPluginPort (entry.second.port)) wanted.addIfNotAlreadyThere (entry.second.port);      // (a plugin inside Maket is no port)
    midiPorts.ensure (wanted);
}

MainComponent::~MainComponent()
{
    // A value still being typed on the preferences page is taken over, so
    // that quitting right after typing does not lose it.
    if (utilities != nullptr) utilities->commitPendingEdits();
    if (library != nullptr)
    {
        library->flushChanges();            // stage 4a: a change that still waits is written to its snippet
        library->setInspector (nullptr);    // the inspector goes before the pages do
    }
    windowState.save();
    PreferencesPage::audioOutputNames = nullptr;
    PreferencesPage::audioOutputState = nullptr;

    midiScheduler.clear();      // stage 8d (a transport that still plays ends its own keys when it goes)

    // Stage 8a: the plugins' settings are written and the plugins let go while everything else still stands; only
    // then is this run marked as ended in the ordinary way.
    scriptdesk::desk().show = nullptr;      // stage 9f.1
    scriptWindow.reset();
    helpWindow.reset();
    aboutWindow.reset();
    pluginCatalogue.stopLooking();
    pluginHost.onChanged = nullptr;
    pluginCatalogue.onChanged = nullptr;
    pluginHost.sync (nullptr);
    pluginGuard.endRun();

    // Messages that still wait are dropped, and the ePlayer is told to
    // stop every note: nothing is left sounding when Maket has gone.
    if (oscScheduler.numWaiting() > 0)
    {
        oscScheduler.clear();
        oscScheduler.sendImmediately (maket::contimbre::allNotesOff(), maket::OscScheduler::toPlayer);
    }

   #if JUCE_MAC
    juce::MenuBarModel::setMacMainMenu (nullptr);
   #endif
    juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
}

void MainComponent::paint (juce::Graphics& g)
{
    g.fillAll (Theme::background);
}

void MainComponent::resized()
{
    auto area = getLocalBounds();
    tabBar.setBounds (area.removeFromTop (TabBar::height));
    if (inspectorShown)
    {
        // The inspector never takes more than the window can spare.
        const int width = juce::jmin (windowState.inspectorWidth(), juce::jmax (maket::WindowState::inspectorWidthMin, area.getWidth() - 480));
        inspector.setBounds (area.removeFromRight (width));
    }
    for (auto& page : pages)
        page->setBounds (area);

    // The edges lie over the borders, in front of everything.
    inspectorEdge.setVisible (inspectorShown);
    inspectorEdge.setBounds (area.getRight() - PanelEdge::thickness / 2, area.getY(), PanelEdge::thickness, area.getHeight());
    const bool list = listShown && currentTabHasList() && utilities != nullptr && library != nullptr;
    listEdge.setVisible (list);
    if (list)
    {
        const int width = tabBar.getCurrent() == Tabs::library ? library->getListWidth()
                        : tabBar.getCurrent() == Tabs::buildSurface && surface != nullptr ? surface->getListWidth() : utilities->getListWidth();
        listEdge.setBounds (area.getX() + width - PanelEdge::thickness / 2 - 1, area.getY(), PanelEdge::thickness, area.getHeight());
    }
    listEdge.toFront (false);
    inspectorEdge.toFront (false);
}

void MainComponent::applyPanelWidths()
{
    const int listWidth = juce::jmin (windowState.listWidth(), juce::jmax (maket::WindowState::listWidthMin, getWidth() / 3));
    if (utilities != nullptr) utilities->setListWidth (listWidth);
    if (library != nullptr)   library->setListWidth (listWidth);
    if (surface != nullptr)   surface->setListWidth (listWidth);
    resized();
}

juce::String MainComponent::setAudioOn (bool shouldBeOn)
{
    juce::String problem;
    if (shouldBeOn)
    {
        // Opens the output of the preferences; when it is open already with that output, nothing happens.
        problem = audioOutput.open (settings.get ("audioOutput"));
    }
    else
    {
        synth.allNotesOff();
        soundPlayer.stop();
        audioOutput.close();
        surfaceEngine.halt();
    }

    tabBar.setAudioOn (isAudioOn());
    if (library != nullptr) library->audioChanged (isAudioOn(), problem);
    if (surface != nullptr) surface->audioChanged (isAudioOn());
    commandManager.commandStatusChanged();
    return problem;
}

void MainComponent::showTab (int index)
{
    index = juce::jlimit (0, (int) Tabs::count - 1, index);
    if (index == tabBar.getCurrent()) return;
    cameFromSurface = false;

    for (int i = 0; i < Tabs::count; ++i)
        pages[(size_t) i]->setVisible (i == index);

    tabBar.setCurrent (index);
    inspector.setTab (index);
    if (index == Tabs::library && library != nullptr) library->refreshInspector();      // stage 4a: what is selected in the roll in front
    if (index == Tabs::buildSurface && surface != nullptr) surface->tabShown();
    windowState.setTab (index);
    resized();                  // the list's edge shows only in a tab with a list
    updatePanelButtons();
    commandManager.commandStatusChanged();        // the View menu ticks the tab in front
}

void MainComponent::setListShown (bool shouldShow)
{
    listShown = shouldShow;
    windowState.setListShown (listShown);
    if (utilities != nullptr) utilities->setListVisible (listShown);
    if (library != nullptr)   library->setListVisible (listShown);
    if (surface != nullptr)   surface->setListVisible (listShown);
    resized();
    updatePanelButtons();
    commandManager.commandStatusChanged();
}

void MainComponent::setInspectorShown (bool shouldShow)
{
    inspectorShown = shouldShow;
    windowState.setInspectorShown (inspectorShown);
    inspector.setVisible (inspectorShown);
    resized();
    updatePanelButtons();
    commandManager.commandStatusChanged();
}

void MainComponent::updatePanelButtons()
{

    auto& list = tabBar.listButton;
    list.setEnabled (currentTabHasList());
    list.setPanelShown (listShown);
    list.setTooltip (! currentTabHasList() ? juce::String ("This tab has no list yet")
                                           : (listShown ? "Hide the list" : "Show the list") + keys::hint (bindings, "view.list"));

    // Stage 9b: the Edition panel belongs to the rolls of the Library tab.
    auto& edition = tabBar.editionButton;
    const bool onLibrary = tabBar.getCurrent() == Tabs::library && library != nullptr;
    const bool editionShown = library != nullptr && library->editionPanelShown();
    edition.setEnabled (onLibrary);
    edition.setPanelShown (editionShown);
    edition.setTooltip (! onLibrary ? juce::String ("The Edition panel stands beside a roll, on the Library tab")
                                    : (editionShown ? "Hide the Edition panel" : "Show the Edition panel") + keys::hint (bindings, "edition.panel"));

    auto& insp = tabBar.inspectorButton;
    insp.setPanelShown (inspectorShown);
    insp.setTooltip ((inspectorShown ? "Hide the inspector" : "Show the inspector") + keys::hint (bindings, "view.inspector"));
}

void MainComponent::showSetting (const maket::SettingInfo& info)
{
    juce::StringPairArray lines;
    lines.set ("What it is for", info.help);
    lines.set ("Default", juce::String (info.defaultValue).isEmpty() ? "not set" : info.defaultValue);
    lines.set ("Name in the settings file", info.key);
    inspector.showDetail (juce::String::fromUTF8 ("Setting  \xc2\xb7  ") + info.group, info.label, lines);
}

// --- Commands and the menu bar -----------------------------------------------

namespace
{
    // Stage 4c.1: the keys on notes, in the order of EditionPage::NoteKey; names and descriptions are those of Model/Bindings.
    constexpr const char* noteKeyBindings[] =
    {
        "roll.later", "roll.earlier", "roll.laterFast", "roll.earlierFast", "roll.longer", "roll.shorter", "roll.longerFast", "roll.shorterFast",
        "roll.trimLonger", "roll.trimShorter", "roll.trimLongerFast", "roll.trimShorterFast",
        "roll.up", "roll.down", "roll.octaveUp", "roll.octaveDown", "roll.octaveUpVoices", "roll.octaveDownVoices",
        "roll.pitchC", "roll.pitchD", "roll.pitchE", "roll.pitchF", "roll.pitchG", "roll.pitchA", "roll.pitchB",
        "roll.respell", "roll.snapToGrid", "roll.retranscribe"
    };
    constexpr int numNoteKeys = (int) (sizeof (noteKeyBindings) / sizeof (noteKeyBindings[0]));
}

void MainComponent::addKey (juce::ApplicationCommandInfo& info, const char* bindingId) const
{
    // Stage 4a: a command's key is what Model/Bindings holds for it (the default, or what the preferences changed it to).
    const auto chord = bindings.get (bindingId);
    const auto press = keys::pressOf (chord);
    if (! press.isValid()) return;
    info.defaultKeypresses.add (press);
    // On many keyboards "+" is the shifted "=": with the key of "more time detail" at its default, both do it.
    if (chord.key == "=" && juce::String (bindingId) == "view.zoomIn")
        info.defaultKeypresses.add (juce::KeyPress ('+', press.getModifiers(), 0));
}

void MainComponent::keysChanged()
{
    // The command manager keeps each command's keys from the moment it was registered: register them anew.
    commandManager.clearCommands();
    commandManager.registerAllCommandsForTarget (this);
    commandManager.commandStatusChanged();
    if (library != nullptr) library->keysChanged();
    if (surface != nullptr) surface->keysChanged();
    updatePanelButtons();
    menuItemsChanged();
}


void MainComponent::getAllCommands (juce::Array<juce::CommandID>& c)
{
    for (int i = 0; i < Tabs::count; ++i)
        c.add (cmdShowTab + i);
    c.add (cmdToggleList);
    c.add (cmdToggleInspector);
    for (auto id : { cmdOpen, cmdZoomAcrossIn, cmdZoomAcrossOut, cmdZoomDownIn, cmdZoomDownOut, cmdZoomToFit, cmdDrawingTimes,
                     cmdPlayStop, cmdPlayPrescheduled, cmdPlayOn, cmdToggleLoop, cmdToStart, cmdToggleAudio,
                     cmdNewProject, cmdOpenProject, cmdCloseProject, cmdImportRolls, cmdProjectPitch, cmdCloseTab,
                     cmdUndo, cmdRedo, cmdDeleteBlock, cmdDuplicateBlock, cmdAddTrack, cmdProjectVoices, cmdBackToSurface,
                     cmdExportRoll, cmdSelectAll, cmdSelectRight, cmdSelectLeft, cmdSelectUp, cmdSelectDown,
                     cmdLock, cmdMute, cmdSolo, cmdSoundSelection, cmdPlaySelection, cmdInspect, cmdDeleteSelection, cmdSnapPitch })
        c.add (id);
    for (int i = 0; i < numNoteKeys; ++i)
        c.add (cmdNoteKey + i);
    c.add (cmdLinearEdit);
    for (auto id : { cmdCut, cmdCopy, cmdPaste, cmdPasteInPlace, cmdPasteReplace, cmdAlign, cmdDistribute, cmdLegato, cmdRippleDelete, cmdAlignMerge, cmdGroup,
                     cmdNewSnippet, cmdEnginesFromChannels, cmdApplyTable, cmdSlotNext, cmdSlotPrevious, cmdSlotCopyAll, cmdSlotPasteKeeping, cmdEditDynamics, cmdEditLyrics, cmdDynamicsToVelocities, cmdDynamicsToLevelCurve })
        c.add (id);
    for (int slot = 1; slot <= 30; ++slot)
        c.add (cmdSlotOpen + slot);
    c.add (cmdEditionPanel);        // stage 9a
    c.add (cmdEditionAgain);
    c.add (cmdEditionAgainNewSeed);     // stage 9d.1
    c.add (cmdScriptWindow);            // stage 9f.1
    c.add (cmdExportMidi);              // stage 10a
    c.add (cmdExportOpenMusic);         // stage 10b
    c.add (cmdExportSpear);             // stage 10c
    c.add (cmdExportShelf);             // stage 10d
    c.add (cmdQuantize);                // stage 11b
    c.add (cmdEngravedPreview);         // stage 11d
    c.add (cmdMusicalTime);             // stage 11e
    c.add (cmdRebar);
    c.add (cmdSnapToBeats);
    c.add (cmdLinearOriginal);
    c.add (cmdProportionStrip);         // stage 13a
    c.add (cmdMarkAtPlayhead);
    c.add (cmdStripNotes);              // stage 13a.2
    c.add (cmdCutAtPlayhead);           // stage 13b
    c.add (cmdSwapBlocks);
    for (auto id : { cmdGroupBlocks, cmdUngroupBlocks, cmdGoInside, cmdLevelUp }) c.add (id);      // stage 13d
    for (auto id : { cmdKeepInLibrary, cmdMakeUnique }) c.add (id);                                 // stage 13e
    c.add (cmdRender);                  // stage 14a
    c.add (cmdRenderAgain);             // stage 14b
    c.add (cmdSaveProjectAs);           // stage 15b
    c.add (cmdSaveProjectCopy);
    c.add (cmdSearchList);              // stage 15f
    c.add (cmdHelp);
    c.add (cmdAbout);
    for (int i = 0; i < (int) maket::edition::commands().size(); ++i)
        c.add (cmdEdition + i);
}

// --- Stage 9f.1: the script window ---

bool MainComponent::scriptWindowHasKeys() const
{
    if (scriptWindow == nullptr || ! scriptWindow->isVisible()) return false;
    const auto* focused = juce::Component::getCurrentlyFocusedComponent();
    return focused != nullptr && (focused == scriptWindow.get() || scriptWindow->isParentOf (focused));
}

void MainComponent::showScriptWindow()
{
    if (scriptWindow == nullptr)
    {
        scriptWindow = std::make_unique<ScriptWindow>();
        auto& board = scriptWindow->board;
        board.scriptsFolder = [this] { return settings.getFolder ("scriptsFolder"); };
        board.onRun = [this] (const juce::String& name, const juce::String& source, const scriptdesk::How& how)
        {
            if (auto* edition = editor(); edition != nullptr && edition->hasRoll()) edition->runScript (name, source, how);
            else scriptdesk::desk().say ("Open a snippet first: a script acts on the selected notes of the snippet in front.", scriptdesk::Line::problem);
            commandManager.commandStatusChanged();
        };
        board.onExpression = [this] (const juce::String& expression)
        {
            if (auto* edition = editor(); edition != nullptr && edition->hasRoll()) edition->runExpression (expression);
            else scriptdesk::desk().say ("Open a snippet first.", scriptdesk::Line::problem);
        };
        board.onScriptsChanged = [this]
        {
            if (library != nullptr) library->scriptsChanged();
            commandManager.commandStatusChanged();
        };
        board.actsOn = [this] { return editor() != nullptr ? editor()->scriptActsOn() : juce::String ("No snippet is open."); };
        // Stage 18a: the helper, as it is set in the preferences, and what it works on.
        board.helperSetup = [this]
        {
            ScriptBoard::HelperSetup setup;
            maket::helper::readAddress (settings.get ("helperAddress"), setup.address);
            setup.model = settings.get ("helperModel");
            setup.key = settings.get ("helperKey");
            setup.tries = juce::jlimit (1, 10, settings.getInt ("helperTries"));
            setup.seconds = 60.0 * settings.getInt ("helperMinutes");
            return setup;
        };
        board.helperGround = [this] (maket::helper::Ground& ground)
        {
            auto* edition = editor();
            if (edition == nullptr || ! edition->hasRoll()) return false;
            edition->fillGround (ground);
            return true;
        };
        board.onModelChosen = [this] (const juce::String& model)
        {
            auto done = settings.set ("helperModel", model);
            if (done.wasOk()) done = settings.save();
            return done;
        };
    }
    juce::String named;
    if (const auto* command = maket::edition::find (maket::edition::scriptCommand))
        named = maket::edition::memory().textsOf (*command).at ("script");
    scriptWindow->setVisible (true);
    scriptWindow->toFront (true);
    scriptWindow->board.refresh (named);
}

bool MainComponent::openRollFile (const juce::File& file)
{
    showTab (Tabs::library);
    // A folder that holds a project is opened as a project; a file as a single roll, outside any project.
    const bool opened = library != nullptr && (file.isDirectory() ? library->openProject (file) : library->openLooseRoll (file));
    commandManager.commandStatusChanged();
    return opened;
}

void MainComponent::openFiles (const juce::Array<juce::File>& files)
{
    if (library == nullptr || files.isEmpty()) return;
    showTab (Tabs::library);
    juce::Array<juce::File> rolls;
    for (const auto& f : files)
    {
        if (f.isDirectory()) library->openProject (f);
        else                 rolls.add (f);
    }
    if (library->hasProject()) library->importFiles (rolls);
    else for (const auto& f : rolls) library->openLooseRoll (f);
    commandManager.commandStatusChanged();
}

void MainComponent::getCommandInfo (juce::CommandID id, juce::ApplicationCommandInfo& info)
{

    if (id == cmdToggleList)
    {
        info.setInfo (listShown ? "Hide the list" : "Show the list",
                      "Hide or show the list on the left of the tab", "View", 0);
        addKey (info, "view.list");
        info.setActive (currentTabHasList());
        return;
    }
    if (id == cmdToggleInspector)
    {
        info.setInfo (inspectorShown ? "Hide the inspector" : "Show the inspector",
                      "Hide or show the inspector on the right", "View", 0);
        addKey (info, "view.inspector");
        return;
    }
    if (id == cmdHelp)              // stage 15f
    {
        info.setInfo ("Maket Help", "Open the Help window: the topics, and every key, preference and Edition command", "Help", 0);
        addKey (info, "help.show");
        return;
    }
    if (id == cmdAbout)
    {
        info.setInfo ("About Maket", "The version, the credits and the licence", "Help", 0);
        return;
    }
    if (id == cmdSearchList)        // stage 15f
    {
        info.setInfo ("Search in the List of Snippets", "Put the keys in the search field of the list of snippets", "View", 0);
        addKey (info, "view.search");
        info.setActive ((tabBar.getCurrent() == Tabs::library && library != nullptr && library->hasList())
                        || (tabBar.getCurrent() == Tabs::buildSurface && surface != nullptr && surface->hasList()));
        return;
    }

    const bool rollInFront = editor() != nullptr && editor()->hasRoll() && tabBar.getCurrent() == Tabs::library;
    if (id >= cmdNoteKey && id < cmdNoteKey + numNoteKeys)
    {
        // Stage 4c.1: the keys on notes.
        const char* binding = noteKeyBindings[id - cmdNoteKey];
        if (const auto* about = maket::Bindings::find (binding))
            info.setInfo (juce::String::fromUTF8 (about->label), juce::String::fromUTF8 (about->help), "Notes", 0);
        addKey (info, binding);
        // Active with nothing selected too: the key then says so in the roll's bar, where a command that is
        // not active makes the Mac sound its alert at every press.
        info.setActive (rollInFront);
        return;
    }
    if (id == cmdEditDynamics || id == cmdEditLyrics)
    {
        // Stage 4e.6: bach's Cmd-Shift-D and Cmd-Shift-L.
        const char* binding = id == cmdEditDynamics ? "chord.editDynamics" : "chord.editLyrics";
        if (const auto* about = maket::Bindings::find (binding))
            info.setInfo (juce::String::fromUTF8 (about->label), juce::String::fromUTF8 (about->help), "Notes", 0);
        addKey (info, binding);
        info.setActive (rollInFront && editor()->canEditChordText());
        return;
    }
    // Stage 9a: the Edition menu.
    if (id == cmdEditionPanel)
    {
        const bool shown = library != nullptr && library->editionPanelShown();
        info.setInfo (shown ? "Hide the Edition Panel" : "Show the Edition Panel",
                      "The panel beside the roll that lists the Edition commands, with the settings of the chosen one.", "Edition", 0);
        addKey (info, "edition.panel");
        info.setActive (library != nullptr && tabBar.getCurrent() == Tabs::library);
        return;
    }
    if (id == cmdEditionAgain)
    {
        const auto* last = maket::edition::find (maket::edition::memory().last);
        info.setInfo (last != nullptr ? "Again: " + juce::String (last->label) : juce::String ("Again"),
                      "The Edition command used last, with the settings it has now, on what is selected now.", "Edition", 0);
        addKey (info, "edition.again");
        info.setActive (rollInFront && last != nullptr);
        return;
    }
    if (id == cmdEditionAgainNewSeed)
    {
        // Stage 9d.1: for a command that uses chance.
        const auto* last = maket::edition::find (maket::edition::memory().last);
        const bool byChance = last != nullptr && maket::edition::usesChance (*last);
        info.setInfo (byChance ? "Again with a New Seed: " + juce::String (last->label) : juce::String ("Again with a New Seed"),
                      "The Edition command used last, if it uses chance: it takes a new seed and is applied at once.", "Edition", 0);
        addKey (info, "edition.againNewSeed");
        info.setActive (rollInFront && byChance);
        return;
    }
    if (id == cmdScriptWindow)
    {
        info.setInfo ("Script Window", "The window in which the scripts of \"Run a Script\" are written, tried and saved, with its console.", "Edition", 0);
        addKey (info, "edition.scriptWindow");
        info.setActive (true);
        return;
    }
    if (id >= cmdEdition && id < cmdEdition + (int) maket::edition::commands().size())
    {
        const auto& command = maket::edition::commands()[(size_t) (id - cmdEdition)];
        // The item names the settings the command would be applied with.
        const auto texts = maket::edition::memory().textsOf (command);
        const auto setAs = rollInFront ? editor()->editionSettingsInWords (command.id)
                                       : maket::edition::inWords (command, maket::edition::memory().valuesOf (command), nullptr, &texts);
        info.setInfo (juce::String (command.label) + (setAs.isNotEmpty() ? juce::String::fromUTF8 ("  \xc2\xb7  ") + setAs : juce::String()),
                      juce::String (command.help), "Edition", 0);
        addKey (info, ("edition." + juce::String (command.id)).toRawUTF8());
        info.setActive (rollInFront);       // (with nothing selected the roll's bar says so, as for the dynamics)
        return;
    }
    if (id == cmdDynamicsToVelocities || id == cmdDynamicsToLevelCurve)
    {
        // Stage 4e.7: no key of their own (bach has none either); one can be given under Keys and mouse.
        const char* binding = id == cmdDynamicsToVelocities ? "dynamics.toVelocities" : "dynamics.toLevelCurve";
        if (const auto* about = maket::Bindings::find (binding))
            info.setInfo (juce::String::fromUTF8 (about->label), juce::String::fromUTF8 (about->help), "Notes", 0);
        addKey (info, binding);
        info.setActive (rollInFront);
        return;
    }
    if (id == cmdSlotCopyAll || id == cmdSlotPasteKeeping)
    {
        // Stage 4e.5: bach's Cmd-Shift-C and Cmd-V with the Ctrl key.
        const char* binding = id == cmdSlotCopyAll ? "slot.copyAll" : "slot.pasteKeeping";
        if (const auto* about = maket::Bindings::find (binding))
            info.setInfo (juce::String::fromUTF8 (about->label), juce::String::fromUTF8 (about->help), "Edit", 0);
        addKey (info, binding);
        info.setActive (rollInFront && (id == cmdSlotCopyAll ? (editor()->slotWindowOpen() || editor()->hasSelection())
                                                             : (EditionPage::canPasteSlot() || EditionPage::canPaste())));
        return;
    }
    if ((id > cmdSlotOpen && id <= cmdSlotOpen + 30) || id == cmdSlotNext || id == cmdSlotPrevious)
    {
        // Stage 4e.3: the slot windows. Names and descriptions are those of Model/Bindings.
        const auto binding = id == cmdSlotNext ? juce::String ("slot.next") : id == cmdSlotPrevious ? juce::String ("slot.previous")
                                               : "slot.open." + juce::String (id - cmdSlotOpen);
        if (const auto* about = maket::Bindings::find (binding))
            info.setInfo (juce::String::fromUTF8 (about->label), juce::String::fromUTF8 (about->help), "Notes", 0);
        addKey (info, binding.toRawUTF8());
        // The two that go from slot to slot only while a slot window is open: Shift-Tab is otherwise not Maket's.
        info.setActive (rollInFront && (id > cmdSlotOpen && id <= cmdSlotOpen + 30 ? true : editor()->slotWindowOpen()));
        return;
    }
    const bool project = library != nullptr && library->hasProject();
    const bool soundInFront = library != nullptr && library->frontSound() != nullptr && tabBar.getCurrent() == Tabs::library;
    const bool onSurface = surfaceInFront();
    const bool anyInFront = rollInFront || soundInFront || onSurface;
    switch (id)
    {
        case cmdOpen:
            info.setInfo (juce::String::fromUTF8 ("Open a bach roll\xe2\x80\xa6"), "Open a single bach.roll text file or MIDI file, outside any project", "File", 0);
            addKey (info, "file.openRoll");
            return;
        case cmdNewProject:
            info.setInfo (juce::String::fromUTF8 ("New project\xe2\x80\xa6"), "Make a new project: a folder with a library", "File", 0);
            addKey (info, "file.newProject");
            return;
        case cmdOpenProject:
            info.setInfo (juce::String::fromUTF8 ("Open project\xe2\x80\xa6"), "Open a project by its folder", "File", 0);
            addKey (info, "file.openProject");
            return;
        case cmdCloseProject:
            info.setInfo ("Close the project", "Close the project; Maket shows the start panel again", "File", 0);
            info.setActive (project);
            return;
        case cmdSaveProjectAs:          // stage 15b
            info.setInfo (juce::String::fromUTF8 ("Save As\xe2\x80\xa6"), "Copy the whole project folder under a new name and go on in the copy", "File", 0);
            info.setActive (project);
            addKey (info, "file.saveAs");
            return;
        case cmdSaveProjectCopy:
            info.setInfo (juce::String::fromUTF8 ("Save a Copy\xe2\x80\xa6"), "Copy the whole project folder under a new name and stay in this project", "File", 0);
            info.setActive (project);
            addKey (info, "file.saveCopy");
            return;
        case cmdImportRolls:
            info.setInfo (juce::String::fromUTF8 ("Import\xe2\x80\xa6"), "Bring bach.roll text files and sound files into the project's library", "File", 0);
            addKey (info, "file.import");
            info.setActive (project);
            return;
        case cmdBackToSurface:
            info.setInfo ("Back to the build surface", "After a double click on a block has opened its snippet: back to the build surface", "View", 0);
            addKey (info, "view.backToSurface");
            // Stage 4e.2 (K41): with glide points selected in the roll in front, Esc is bach's: their segments go straight.
            info.setActive ((cameFromSurface && tabBar.getCurrent() == Tabs::library) || (rollInFront && editor() != nullptr && editor()->hasPointsSelected()));
            return;
        case cmdProjectVoices:
            info.setInfo (juce::String::fromUTF8 ("Instruments\xe2\x80\xa6"), "The project's instruments: what its voices play on, the ePlayer's voice of each, the level of the synth's and the soundfonts'", "File", 0);
            info.setActive (library != nullptr && library->hasProject());
            return;
        case cmdProjectPitch:
            info.setInfo (juce::String::fromUTF8 ("The project's standard pitch\xe2\x80\xa6"), "Set the frequency of the A for everything in this project", "File", 0);
            info.setActive (project);
            return;
        case cmdCloseTab:
            info.setInfo ("Close the snippet's tab", "Close the tab in front; the snippet stays in the library", "File", 0);
            addKey (info, "file.closeTab");
            info.setActive (editor() != nullptr && tabBar.getCurrent() == Tabs::library);
            return;
        case cmdUndo:
            info.setInfo (rollInFront && editor()->canUndo() ? "Undo: " + editor()->undoName() : juce::String ("Undo"),
                          "Take back the last change, in the roll or on the build surface", "Edit", 0);
            addKey (info, "edit.undo");
            info.setActive ((onSurface && surface->canUndo()) || (rollInFront && editor()->canUndo()));
            return;
        case cmdRedo:
            info.setInfo (rollInFront && editor()->canRedo() ? "Redo: " + editor()->redoName() : juce::String ("Redo"),
                          "Do again what was taken back", "Edit", 0);
            addKey (info, "edit.redo");
            info.setActive ((onSurface && surface->canRedo()) || (rollInFront && editor()->canRedo()));
            return;

        // --- Stage 4a: the roll ---
        case cmdExportRoll:
            info.setInfo (juce::String::fromUTF8 ("Export as a bach roll\xe2\x80\xa6"), "Write the roll in front as a bach.roll text file", "File", 0);
            addKey (info, "file.export");
            info.setActive (rollInFront);
            return;
        case cmdExportMidi:
            info.setInfo (juce::String::fromUTF8 ("Export as a MIDI File\xe2\x80\xa6"), "Write the roll in front as a MIDI file, with the messages its instruments send to a port", "File", 0);
            addKey (info, "file.exportMidi");
            info.setActive (rollInFront);
            return;
        case cmdExportOpenMusic:
            info.setInfo (juce::String::fromUTF8 ("Export as an OpenMusic Instance\xe2\x80\xa6"), "Write the roll in front as an instance OpenMusic opens: a chord-seq, or a multi-seq of its voices", "File", 0);
            addKey (info, "file.exportOpenMusic");
            info.setActive (rollInFront);
            return;
        case cmdExportSpear:
            info.setInfo (juce::String::fromUTF8 ("Export as SPEAR Partials\xe2\x80\xa6"), "Write the roll in front as a text of partials SPEAR opens: a partial for each note", "File", 0);
            addKey (info, "file.exportSpear");
            info.setActive (rollInFront);
            return;
        case cmdQuantize:
            info.setInfo (juce::String::fromUTF8 ("Quantize\xe2\x80\xa6"), "Fit the notes of the roll in front into the bars its markers draw; the result is a new snippet, a bach.score file or a MusicXML file", "Edition", 0);
            addKey (info, "edition.quantize");
            info.setActive (rollInFront);
            return;
        case cmdEngravedPreview:
            info.setInfo ("Engraved Preview", "Show or hide the strip under the roll that draws the quantized roll as engraved music, with the quantize settings as they stand", "Edition", 0);
            addKey (info, "edition.preview");
            info.setActive (rollInFront);
            info.setTicked (rollInFront && editor()->previewShown());
            return;
        case cmdMusicalTime:
            info.setInfo ("Musical Time", "The roll in front in musical time: the lines of its paper are note values inside the beats of its bars, its notes begin and end on them, and a bar's tempo takes its notes along", "Edition", 0);
            addKey (info, "edition.musicalTime");
            info.setActive (rollInFront);
            info.setTicked (rollInFront && editor()->inMusicalTime());
            return;
        case cmdRebar:
            info.setInfo (juce::String::fromUTF8 ("Re-bar\xe2\x80\xa6"), "The same music under other time signatures, and another tempo if wanted; also lays bars over a roll that has none", "Edition", 0);
            addKey (info, "edition.rebar");
            info.setActive (rollInFront);
            return;
        case cmdSnapToBeats:
            info.setInfo ("Snap to the Beat Grid", "The selected notes (all of them when none is selected) begin and end on the nearest note value inside the beats of the bars", "Edition", 0);
            addKey (info, "edition.snapToBeats");
            info.setActive (rollInFront && editor()->hasBars());
            return;
        case cmdLinearOriginal:
        {
            const auto original = rollInFront && editor()->linearOriginalName ? editor()->linearOriginalName() : juce::String();
            info.setInfo (original.isNotEmpty() ? "Open the Linear Original: " + original : juce::String ("Open the Linear Original"),
                          "Opens the snippet this one was quantized from, which stayed as it was", "Edition", 0);
            addKey (info, "edition.linearOriginal");
            info.setActive (original.isNotEmpty());
            return;
        }
        case cmdExportShelf:
            info.setInfo (juce::String::fromUTF8 ("Export the Library as a bach Shelf\xe2\x80\xa6"), "Write note snippets of the library as a shelf that a bach.shelf in Max reads", "File", 0);
            addKey (info, "file.exportShelf");
            info.setActive (library != nullptr && library->hasProject());
            return;
        case cmdSelectAll:
            info.setInfo ("Select everything", "Select every note of the roll, or every block of the build surface", "Edit", 0);
            addKey (info, "roll.selectAll");
            addKey (info, "surface.selectAll");     // stage 13b
            info.setActive (rollInFront || onSurface);
            return;
        case cmdSelectRight:
        case cmdSelectLeft:
        case cmdSelectUp:
        case cmdSelectDown:
            info.setInfo (id == cmdSelectRight ? "Select the element to the right" : id == cmdSelectLeft ? "Select the element to the left"
                          : id == cmdSelectUp ? "Select the element above" : "Select the element below",
                          "Go from the selected element to its neighbour; with nothing selected, left and right scroll", "Edit", 0);
            addKey (info, id == cmdSelectRight ? "roll.selectRight" : id == cmdSelectLeft ? "roll.selectLeft" : id == cmdSelectUp ? "roll.selectUp" : "roll.selectDown");
            info.setActive (rollInFront);
            return;
        case cmdLock:
        case cmdMute:
        case cmdSolo:
            info.setInfo (id == cmdLock ? "Lock or unlock the selection" : id == cmdMute ? "Mute or unmute the selection" : "Solo or unsolo the selection",
                          "As in bach: every selected chord or note goes to its other state", "Edit", 0);
            addKey (info, id == cmdLock ? "roll.lock" : id == cmdMute ? "roll.mute" : "roll.solo");
            info.setActive (rollInFront && editor()->hasSelection());
            return;
        case cmdSoundSelection:
            info.setInfo ("Let the selection sound at once", "bach's off-line play: every selected note sounds now, all together", "Edit", 0);
            addKey (info, "roll.sound");
            info.setActive (rollInFront && editor()->hasSelection());
            return;
        case cmdPlaySelection:
            info.setInfo ("Play the selection", "Play the selected notes only, in time, from the first of them", "Transport", 0);
            addKey (info, "transport.playSelection");
            info.setActive (rollInFront && editor()->hasSelection());
            return;
        case cmdDeleteSelection:
            info.setInfo ("Delete the selection", "Delete the selected notes; what is locked stays", "Edit", 0);
            addKey (info, "roll.delete");
            if (bindings.get ("roll.delete").toText() == "backspace") info.defaultKeypresses.add (juce::KeyPress (juce::KeyPress::deleteKey));     // the other delete key
            info.setActive (rollInFront && editor()->hasSelection());
            return;
        case cmdLinearEdit:
            info.setInfo ("Entry note by note", "bach's linear editing: a cursor on a staff; A to G and the digits put notes there. Again, or Esc, ends it", "Notes", 0);
            addKey (info, "roll.linearEdit");
            info.setTicked (rollInFront && editor()->inLinearEdit());
            info.setActive (rollInFront);
            return;
        // --- Stage 4d.1: copy and paste, align, distribute, legato, ripple delete ---
        case cmdCut:
        case cmdCopy:
        case cmdPaste:
        case cmdPasteInPlace:
        case cmdPasteReplace:
        {
            // In a text field these are the field's own cut, copy and paste.
            const bool typing = dynamic_cast<juce::TextEditor*> (juce::Component::getCurrentlyFocusedComponent()) != nullptr;
            const bool chosen = rollInFront && editor()->hasSelection();
            if (id == cmdCut)
            {
                info.setInfo ("Cut", "Copy the selected notes and delete them", "Edit", 0);
                addKey (info, "roll.cut");
                info.setActive (typing || chosen || (rollInFront && editor()->slotWindowOpen()));
            }
            else if (id == cmdCopy)
            {
                info.setInfo ("Copy", "Copy the selected notes, for this roll or another snippet", "Edit", 0);
                addKey (info, "roll.copy");
                info.setActive (typing || chosen || (rollInFront && editor()->slotWindowOpen()));
            }
            else if (id == cmdPaste)
            {
                info.setInfo ("Paste", "As bach: the copied chords come where the mouse is, in the voice it is over", "Edit", 0);
                addKey (info, "roll.paste");
                info.setActive (typing || (rollInFront && (EditionPage::canPaste() || EditionPage::canPasteSlot())));
            }
            else if (id == cmdPasteInPlace)
            {
                info.setInfo ("Paste at the original times", "As bach: the copied chords come at the times they were copied from", "Edit", 0);
                addKey (info, "roll.pasteInPlace");
                info.setActive (rollInFront && EditionPage::canPaste());
            }
            else
            {
                info.setInfo ("Paste in place of the selection", "As bach: the selection is deleted and the copied chords take its place", "Edit", 0);
                addKey (info, "roll.pasteReplace");
                info.setActive (chosen && EditionPage::canPaste());
            }
            return;
        }
        case cmdAlign:
            info.setInfo ("Align in time", "Every selected chord starts when the first of them starts", "Notes", 0);
            addKey (info, "roll.align");
            info.setActive (rollInFront && editor()->hasSelection());
            return;
        case cmdAlignMerge:
            info.setInfo ("Align in time and merge into one chord", "The selected chords start when the first of them starts; those of one voice become one chord", "Notes", 0);
            addKey (info, "roll.alignMerge");
            info.setActive (rollInFront && editor()->hasSelection());
            return;
        case cmdNewSnippet:
            info.setInfo (juce::String::fromUTF8 ("New Snippet\xe2\x80\xa6"), "Make an empty note snippet in the project: its name, its type and its voices", "File", 0);
            addKey (info, "file.newSnippet");
            info.setActive (library != nullptr && library->hasProject());
            return;
        case cmdEnginesFromChannels:
            info.setInfo ("Engines From The MIDI Channels", "Every voice of the roll goes on the engine its MIDI channel stands for in ScAst", "Notes", 0);
            info.setActive (rollInFront);
            return;
        case cmdApplyTable:
            info.setInfo (juce::String::fromUTF8 ("Apply The Project's Slot Table\xe2\x80\xa6"), "Shows what the project's slot table keeps and loses in this roll, and applies it when you confirm", "Notes", 0);
            info.setActive (rollInFront);
            return;
        case cmdGroup:
            info.setInfo ("Group or ungroup", "As bach: the selected chords become a group; when they are all in one group, it is dissolved", "Notes", 0);
            addKey (info, "roll.group");
            info.setActive (rollInFront && editor()->hasSelection());
            return;
        case cmdDistribute:
            info.setInfo ("Distribute evenly in time", "The selected chords start at equal distances between the first and the last", "Notes", 0);
            addKey (info, "roll.distribute");
            info.setActive (rollInFront && editor()->hasSelection());
            return;
        case cmdLegato:
            info.setInfo ("Legato", "Every selected note lasts until the next chord of its voice begins", "Notes", 0);
            addKey (info, "roll.legato");
            info.setActive (rollInFront && editor()->hasSelection());
            return;
        case cmdRippleDelete:
            info.setInfo ("Ripple delete the selection", "Delete the selection; what began at or after its last onset moves earlier by the distance between its first and last onset", "Edit", 0);
            addKey (info, "roll.rippleDelete");
            info.setActive (rollInFront && editor()->hasSelection());
            return;
        case cmdSnapPitch:
            info.setInfo ("Snap pitch to the grid when editing", "Dragged and added notes land on the roll's pitch grid (bach's snappitch)", "Edit", 0);
            addKey (info, "roll.snapPitch");
            info.setTicked (settings.isOn ("snapPitch"));
            info.setActive (true);
            return;
        case cmdInspect:
            info.setInfo ("Keys into the inspector", "Show the inspector and give it the keyboard: the arrows then go from element to element", "Edit", 0);
            addKey (info, "roll.inspect");
            info.setActive (rollInFront);
            return;
        case cmdDeleteBlock:
            info.setInfo (onSurface && surface->selectedCount() > 1 ? "Remove the blocks" : "Remove the block",
                          "Take the selected blocks off the build surface; their snippets stay in the library", "Edit", 0);
            info.setActive (onSurface && surface->hasSelection());
            return;
        case cmdDuplicateBlock:
            info.setInfo (onSurface && surface->selectedCount() > 1 ? "Duplicate the blocks" : "Duplicate the block",
                          "Put a copy of the selected block right after it; of several blocks, copies as a group right after the last of them", "Edit", 0);
            addKey (info, "surface.duplicate");
            info.setActive (onSurface && surface->hasSelection());
            return;
        case cmdCutAtPlayhead:          // stage 13b
            info.setInfo ("Cut at the Playhead", "Cut the selected blocks of the build surface in two at the playhead; with no block selected, every block under it", "Edit", 0);
            addKey (info, "surface.cut");
            info.setActive (onSurface);         // (always there: with nothing under the playhead the bar says so, as in Projet)
            return;
        case cmdSwapBlocks:             // stage 13b
            info.setInfo ("Swap the Two Blocks", "The two selected blocks of the build surface change places, each keeping its length", "Edit", 0);
            addKey (info, "surface.swap");
            info.setActive (onSurface && surface->canSwap());
            return;
        case cmdGroupBlocks:            // stage 13d
            info.setInfo ("Group into a Container", "The selected blocks of the build surface become one container, a block with tracks and a timeline of its own", "Edit", 0);
            addKey (info, "surface.group");
            info.setActive (onSurface && surface->canGroup());
            return;
        case cmdUngroupBlocks:
            info.setInfo ("Ungroup the Container", "The blocks of the selected container go back onto the tracks, where they sounded", "Edit", 0);
            addKey (info, "surface.ungroup");
            info.setActive (onSurface && surface->canUngroup());
            return;
        case cmdGoInside:
            info.setInfo ("Go inside the Container", "Show the inside of the selected container: its own tracks and its own time", "Edit", 0);
            addKey (info, "surface.inside");
            info.setActive (onSurface && surface->canUngroup());
            return;
        case cmdLevelUp:
            info.setInfo ("Up One Level", "From the inside of a container back to where it stands", "Edit", 0);
            addKey (info, "surface.up");
            info.setActive (onSurface && surface->depth() > 0);
            return;
        case cmdKeepInLibrary:          // stage 13e
            info.setInfo ("Keep in the Library", "The selected container becomes a snippet of the library: it can lie in several places, and a change inside one is a change in all", "Edit", 0);
            addKey (info, "surface.keep");
            info.setActive (onSurface && surface->canKeepInLibrary());
            return;
        case cmdMakeUnique:
            info.setInfo ("Make Unique", "The selected block of a container of the library becomes a container of its own again, a variant", "Edit", 0);
            addKey (info, "surface.unique");
            info.setActive (onSurface && surface->canMakeUnique());
            return;
        case cmdRender:                 // stage 14a
            info.setInfo (juce::String::fromUTF8 ("Render\xe2\x80\xa6"), "Write the build surface, the selected blocks, the loop's stretch of time or the container that is shown out as one snippet of notes", "Edit", 0);
            addKey (info, "surface.render");
            info.setActive (onSurface && surface->canRender());
            return;
        case cmdRenderAgain:            // stage 14b
            info.setInfo (juce::String::fromUTF8 ("Render Again\xe2\x80\xa6"), "A stretch of the render in front, or some voices in it, replaced by a fresh copy from the build surface as it is now", "Edit", 0);
            addKey (info, "roll.renderAgain");
            info.setActive (tabBar.getCurrent() == Tabs::library && library != nullptr && library->canRenderAgain());
            return;
        case cmdAddTrack:
            info.setInfo ("Add a track", "Add a track at the bottom of the build surface", "Edit", 0);
            addKey (info, "surface.addTrack");
            info.setActive (onSurface);
            return;
        case cmdProportionStrip:        // stage 13a; stage 13a.2: a roll has one as well
            info.setInfo ("Proportion Strip", "Show or hide the proportion strip under the time ruler of the build surface, or of the roll in front", "Edit", 0);
            addKey (info, "surface.strip");
            addKey (info, "roll.strip");
            info.setActive (onSurface || rollInFront);
            info.setTicked ((onSurface && surface->stripIsShown()) || (rollInFront && editor()->stripIsShown()));
            return;
        case cmdMarkAtPlayhead:
            info.setInfo ("New Mark at the Playhead", "A named mark on the proportion strip, where the playhead stands", "Edit", 0);
            addKey (info, "surface.mark");
            addKey (info, "roll.mark");
            info.setActive (onSurface || rollInFront);
            return;
        case cmdStripNotes:             // stage 13a.2
            info.setInfo ("Selected Notes as the Strip's Frame", "The proportion strip of the roll measures the selected notes: from where the first begins to where the last one ends", "Edit", 0);
            addKey (info, "roll.stripNotes");
            info.setActive (rollInFront && editor()->canFrameSelection());
            return;
        case cmdZoomAcrossIn:
            info.setInfo ("More time detail", "Zoom in along the time axis", "View", 0);
            addKey (info, "view.zoomIn");
            info.setActive (anyInFront);
            return;
        case cmdZoomAcrossOut:
            info.setInfo ("Less time detail", "Zoom out along the time axis", "View", 0);
            addKey (info, "view.zoomOut");
            info.setActive (anyInFront);
            return;
        case cmdZoomDownIn:
            info.setInfo ("Larger staves", "Zoom in on the staves", "View", 0);
            addKey (info, "view.stavesLarger");
            info.setActive (rollInFront);
            return;
        case cmdZoomDownOut:
            info.setInfo ("Smaller staves", "Zoom out on the staves", "View", 0);
            addKey (info, "view.stavesSmaller");
            info.setActive (rollInFront);
            return;
        case cmdZoomToFit:
            info.setInfo ("The whole roll in the window", "Zoom so that the whole roll shows", "View", 0);
            addKey (info, "view.fit");
            info.setActive (anyInFront);
            return;
        case cmdPlayStop:
            info.setInfo (onSurface ? (surface->isPlaying() ? "Stop" : "Play")
                                    : (editor() != nullptr && editor()->isPlaying()) || (library != nullptr && library->frontSound() != nullptr && library->frontSound()->isPlaying()) ? "Stop" : "Play",
                          "Play what is in front from its playhead, or stop", "Transport", 0);
            addKey (info, "transport.play");
            info.setActive (anyInFront);
            return;
        case cmdPlayPrescheduled:
            info.setInfo ("Play prescheduled", "Play from the playhead without anything on screen following the sound", "Transport", 0);
            addKey (info, "transport.playPs");
            info.setActive (anyInFront);
            return;
        case cmdDrawingTimes:
            info.setInfo ("Show drawing times", "Write in the corner of the roll how long its last drawing took", "View", 0);
            addKey (info, "view.drawingTimes");
            info.setTicked (editor() != nullptr && editor()->showsDrawingTimes());
            info.setActive (rollInFront);
            return;
        case cmdPlayOn:
            info.setInfo ("Play on from where it stopped", "Play from where the last play was stopped", "Transport", 0);
            addKey (info, "transport.playOn");
            info.setActive (rollInFront && ! editor()->isPlaying());
            return;
        case cmdToggleLoop:
            info.setInfo ("Go round the loop", "Play goes round the loop region marked in the ruler", "Transport", 0);
            addKey (info, "transport.loop");
            info.setTicked (onSurface ? surface->isLoopOn() : editor() != nullptr && editor()->isLoopOn());
            info.setActive (anyInFront);
            return;
        case cmdToggleAudio:
            info.setInfo ("Audio on", "Open or close Maket's audio output. Off: no sound from Maket itself and no processor time for it; conTimbre plays on", "Transport", 0);
            addKey (info, "transport.audio");
            info.setTicked (isAudioOn());
            return;
        case cmdToStart:
            info.setInfo ("Playhead to the start", "Put the playhead at the start of the roll", "Transport", 0);
            addKey (info, "transport.toStart");
            info.setActive (anyInFront);
            return;
        default: break;
    }

    const int tab = (int) id - cmdShowTab;
    if (tab < 0 || tab >= Tabs::count) return;

    const juce::String name (Tabs::info (tab).name);
    info.setInfo (name, "Bring the tab " + name + " in front", "View", 0);
    info.setTicked (tab == tabBar.getCurrent());
    addKey (info, tab == 0 ? "view.tab1" : tab == 1 ? "view.tab2" : "view.tab3");
}

bool MainComponent::perform (const InvocationInfo& info)
{
    keylog::add ("ran \"" + commandManager.getNameOfCommand (info.commandID) + "\" "
                 + (info.invocationMethod == InvocationInfo::fromKeyPress ? "by its key, taken by Maket"
                    : info.invocationMethod == InvocationInfo::fromMenu ? "from the menu bar"
                    : info.invocationMethod == InvocationInfo::fromButton ? "from a button" : "directly"));
    // Stage 9f.1: while the script window has the keys, cut, copy, paste, undo, redo and "select all" are its
    // editor's (the menu bar's keys come here whichever window is in front); "close" hides the window, "new" is a new script.
    if (scriptWindowHasKeys())
    {
        auto& board = scriptWindow->board;
        switch (info.commandID)
        {
            case cmdCut:        board.editCut();        return true;
            case cmdCopy:       board.editCopy();       return true;
            case cmdPaste:      board.editPaste();      return true;
            case cmdUndo:       board.editUndo();       return true;
            case cmdRedo:       board.editRedo();       return true;
            case cmdSelectAll:  board.editSelectAll();  return true;
            case cmdCloseTab:   scriptWindow->setVisible (false); return true;
            case cmdNewSnippet: board.newScript();      return true;
            default: break;
        }
    }
    if (info.commandID == cmdScriptWindow) { showScriptWindow(); return true; }
    // Inside entry note by note a letter without the command key runs no command (as in bach): the roll takes
    // these keys itself when it has the keyboard, and this covers the case that it has not.
    if (info.invocationMethod == InvocationInfo::fromKeyPress && info.commandID != cmdLinearEdit
        && editor() != nullptr && tabBar.getCurrent() == Tabs::library && editor()->inLinearEdit()
        && ! info.keyPress.getModifiers().isCommandDown()
        && juce::CharacterFunctions::isLetter ((juce::juce_wchar) info.keyPress.getKeyCode()) && info.keyPress.getKeyCode() < 128)
        return true;
    // Stage 4d.1: in a text field, cut, copy and paste are the field's own.
    if (info.commandID == cmdCut || info.commandID == cmdCopy || info.commandID == cmdPaste)
        if (auto* field = dynamic_cast<juce::TextEditor*> (juce::Component::getCurrentlyFocusedComponent()))
        {
            if (info.commandID == cmdCut)       field->cut();
            else if (info.commandID == cmdCopy) field->copy();
            else                                field->paste();
            return true;
        }
    if (info.commandID == cmdLinearEdit)
    {
        // Not while a value is typed (the key is a capital N).
        if (info.invocationMethod == InvocationInfo::fromKeyPress
            && dynamic_cast<juce::TextEditor*> (juce::Component::getCurrentlyFocusedComponent()) != nullptr)
            return true;
        if (auto* edition = editor())
            if (tabBar.getCurrent() == Tabs::library)
                edition->toggleLinearEdit();
        commandManager.commandStatusChanged();
        return true;
    }
    if (info.commandID == cmdSnapPitch)
    {
        settings.set ("snapPitch", settings.isOn ("snapPitch") ? "off" : "on");
        settings.save();
        commandManager.commandStatusChanged();
        return true;
    }
    if (info.commandID == cmdToggleList)      { setListShown (! listShown); return true; }
    if (info.commandID == cmdToggleInspector) { setInspectorShown (! inspectorShown); return true; }
    if (info.commandID == cmdHelp)      { showHelp(); return true; }        // stage 15f
    if (info.commandID == cmdAbout)     { showAbout(); return true; }
    if (info.commandID == cmdSearchList)        // stage 15f
    {
        if (! listShown) setListShown (true);
        if (tabBar.getCurrent() == Tabs::library && library != nullptr) library->searchList();
        else if (tabBar.getCurrent() == Tabs::buildSurface && surface != nullptr) surface->searchList();
        return true;
    }
    if (info.commandID == cmdEditionPanel)      // stage 9a
    {
        if (library != nullptr) library->setEditionPanelShown (! library->editionPanelShown());
        commandManager.commandStatusChanged();
        updatePanelButtons();
        return true;
    }
    if (info.commandID >= cmdEdition && info.commandID < cmdEdition + (int) maket::edition::commands().size())
    {
        if (auto* edition = editor())
            edition->runEdition (maket::edition::commands()[(size_t) (info.commandID - cmdEdition)].id);
        commandManager.commandStatusChanged();
        return true;
    }
    if (info.commandID == cmdToggleAudio)     { setAudioOn (! isAudioOn()); return true; }

    if (library != nullptr)
    {
        switch (info.commandID)
        {
            case cmdOpen:           showTab (Tabs::library); library->chooseRoll();             return true;
            case cmdNewProject:     showTab (Tabs::library); library->newProject();             return true;
            case cmdOpenProject:    showTab (Tabs::library); library->chooseProject();          return true;
            case cmdCloseProject:   library->closeProject();                                    return true;
            case cmdSaveProjectAs:   showTab (Tabs::library); library->saveProjectAs (true);    return true;      // stage 15b
            case cmdSaveProjectCopy: showTab (Tabs::library); library->saveProjectAs (false);   return true;
            case cmdImportRolls:    showTab (Tabs::library); library->chooseRollsToImport();    return true;
            case cmdExportShelf:    showTab (Tabs::library); library->exportShelf();            return true;
            case cmdNewSnippet:     showTab (Tabs::library); library->newSnippet();             return true;
            case cmdProjectPitch:   library->editStandardPitch();                               return true;
            case cmdProjectVoices:  showTab (Tabs::utilities); if (utilities != nullptr) utilities->showInstruments();   return true;     // (stage 7a: the list is a page now)
            case cmdBackToSurface:
                if (auto* edition = editor(); edition != nullptr && tabBar.getCurrent() == Tabs::library && edition->hasPointsSelected())
                    edition->resetSlopes();
                else
                    showTab (Tabs::buildSurface);
                return true;
            case cmdCloseTab:       library->closeFrontTab();                                   return true;
            default: break;
        }
    }
    if (surfaceInFront())
        switch (info.commandID)
        {
            case cmdZoomAcrossIn:   surface->zoomAcross (1);        return true;
            case cmdZoomAcrossOut:  surface->zoomAcross (-1);       return true;
            case cmdZoomToFit:      surface->zoomToFit();           return true;
            case cmdPlayStop:       surface->playOrStop();          commandManager.commandStatusChanged(); return true;
            case cmdPlayPrescheduled: surface->playPrescheduled();  commandManager.commandStatusChanged(); return true;
            case cmdToggleLoop:     surface->toggleLoop();          commandManager.commandStatusChanged(); return true;
            case cmdToStart:        surface->toStart();             return true;
            case cmdUndo:           surface->undo();                return true;
            case cmdRedo:           surface->redo();                return true;
            case cmdDeleteBlock:    surface->deleteSelected();      return true;
            case cmdDuplicateBlock: surface->duplicateSelected();   return true;
            case cmdSelectAll:      surface->selectAll();           return true;
            case cmdCutAtPlayhead:  surface->cutAtPlayhead();       commandManager.commandStatusChanged(); return true;
            case cmdSwapBlocks:     surface->swapSelected();        return true;
            case cmdGroupBlocks:    surface->groupSelected();       commandManager.commandStatusChanged(); return true;
            case cmdUngroupBlocks:  surface->ungroupSelected();     commandManager.commandStatusChanged(); return true;
            case cmdGoInside:       surface->goInsideSelected();    commandManager.commandStatusChanged(); return true;
            case cmdLevelUp:        surface->goUp (surface->depth() - 1); commandManager.commandStatusChanged(); return true;
            case cmdKeepInLibrary:  surface->keepSelectedInLibrary(); commandManager.commandStatusChanged(); return true;
            case cmdMakeUnique:     surface->makeSelectedUnique();  commandManager.commandStatusChanged(); return true;
            case cmdRender:         surface->showRenderWindow();    return true;
            case cmdAddTrack:       surface->addTrack();            return true;
            case cmdProportionStrip: surface->toggleStrip();        commandManager.commandStatusChanged(); return true;
            case cmdMarkAtPlayhead: surface->markAtPlayhead();      return true;
            default: break;
        }
    if (tabBar.getCurrent() != Tabs::library && info.commandID >= cmdOpen && info.commandID < cmdToggleAudio) return true;     // a roll's command, and no roll in front
    if (auto* sound = library != nullptr ? library->frontSound() : nullptr)
        switch (info.commandID)
        {
            case cmdZoomAcrossIn:   sound->zoomAcross (1);      return true;
            case cmdZoomAcrossOut:  sound->zoomAcross (-1);     return true;
            case cmdZoomToFit:      sound->zoomToFit();         return true;
            case cmdPlayStop:       sound->playOrStop();        commandManager.commandStatusChanged(); return true;
            case cmdPlayPrescheduled: sound->playPrescheduled(); commandManager.commandStatusChanged(); return true;
            case cmdToggleLoop:     sound->toggleLoop();        commandManager.commandStatusChanged(); return true;
            case cmdToStart:        sound->toStart();           return true;
            default: break;
        }
    if (auto* edition = editor())
        switch (info.commandID)
        {
            case cmdZoomAcrossIn:   edition->zoomAcross (1);    return true;
            case cmdZoomAcrossOut:  edition->zoomAcross (-1);   return true;
            case cmdZoomDownIn:     edition->zoomDown (1);      return true;
            case cmdZoomDownOut:    edition->zoomDown (-1);     return true;
            case cmdZoomToFit:      edition->zoomToFit();       return true;
            case cmdDrawingTimes:   edition->toggleDrawingTimes(); commandManager.commandStatusChanged(); return true;
            case cmdPlayStop:           edition->playOrStop();          commandManager.commandStatusChanged(); return true;
            case cmdPlayPrescheduled:   edition->playPrescheduled();    commandManager.commandStatusChanged(); return true;
            case cmdPlayOn:             edition->playOn();              commandManager.commandStatusChanged(); return true;
            case cmdToggleLoop:         edition->toggleLoop();          commandManager.commandStatusChanged(); return true;
            case cmdToStart:            edition->toStart();             return true;

            // Stage 4a.
            case cmdUndo:               edition->undo();                commandManager.commandStatusChanged(); return true;
            case cmdRedo:               edition->redo();                commandManager.commandStatusChanged(); return true;
            case cmdExportRoll:         edition->exportRoll();          return true;
            case cmdExportMidi:         edition->exportMidi();          return true;
            case cmdExportOpenMusic:    edition->exportOpenMusic();     return true;
            case cmdExportSpear:        edition->exportSpear();         return true;
            case cmdQuantize:           edition->quantize();            return true;
            case cmdEngravedPreview:    edition->showPreview (! edition->previewShown()); commandManager.commandStatusChanged(); return true;
            case cmdMusicalTime:        edition->setMusicalTime (! edition->inMusicalTime()); commandManager.commandStatusChanged(); return true;
            // Stage 13a.2: the proportion strip of the roll.
            case cmdProportionStrip:    edition->toggleStrip();         commandManager.commandStatusChanged(); return true;
            case cmdMarkAtPlayhead:     edition->markAtPlayhead();      commandManager.commandStatusChanged(); return true;
            case cmdStripNotes:         edition->frameSelection();      commandManager.commandStatusChanged(); return true;
            case cmdRebar:              edition->rebar();               return true;
            case cmdRenderAgain:        library->renderAgain();         return true;      // stage 14b
            case cmdSnapToBeats:        edition->snapToBeatGrid();      return true;
            case cmdLinearOriginal:     if (edition->openLinearOriginal) edition->openLinearOriginal(); return true;
            case cmdSelectAll:          edition->selectAll();           return true;
            // Stage 4d.1.
            case cmdCut:                edition->copySelection (true);  commandManager.commandStatusChanged(); return true;
            case cmdCopy:               edition->copySelection (false); commandManager.commandStatusChanged(); return true;
            case cmdPaste:              edition->pasteClip (EditionPage::Paste::atMouse);   commandManager.commandStatusChanged(); return true;
            case cmdPasteInPlace:       edition->pasteClip (EditionPage::Paste::inPlace);   commandManager.commandStatusChanged(); return true;
            case cmdPasteReplace:       edition->pasteClip (EditionPage::Paste::replace);   commandManager.commandStatusChanged(); return true;
            case cmdSlotCopyAll:        edition->copyAllSlots();                            commandManager.commandStatusChanged(); return true;
            case cmdEditDynamics:       edition->editChordText (0);                         return true;
            case cmdEditLyrics:         edition->editChordText (1);                         return true;
            case cmdEditionAgain:       edition->editionAgain();                            commandManager.commandStatusChanged(); return true;
            case cmdEditionAgainNewSeed: edition->editionAgainNewSeed();                    commandManager.commandStatusChanged(); return true;
            case cmdDynamicsToVelocities: edition->dynamicsToVelocities();                  return true;
            case cmdDynamicsToLevelCurve: edition->dynamicsToLevelCurve();                  return true;
            case cmdSlotPasteKeeping:   edition->pasteKeeping();                            commandManager.commandStatusChanged(); return true;
            case cmdAlign:              edition->alignSelection();          return true;
            case cmdAlignMerge:         edition->alignMergeSelection();     return true;
            case cmdGroup:              edition->toggleGroup();             return true;
            case cmdEnginesFromChannels: edition->enginesFromChannels();    return true;
            case cmdApplyTable:         edition->applyProjectTable();       return true;
            case cmdDistribute:         edition->distributeSelection();     return true;
            case cmdLegato:             edition->legatoSelection();         return true;
            case cmdRippleDelete:       edition->rippleDeleteSelection();   return true;
            case cmdSelectRight:        edition->stepSelection (maket::edit::Step::right);  return true;
            case cmdSelectLeft:         edition->stepSelection (maket::edit::Step::left);   return true;
            case cmdSelectUp:           edition->stepSelection (maket::edit::Step::up);     return true;
            case cmdSelectDown:         edition->stepSelection (maket::edit::Step::down);   return true;
            case cmdLock:               edition->toggleFlag (maket::flagLocked);    return true;
            case cmdMute:               edition->toggleFlag (maket::flagMuted);     return true;
            case cmdSolo:               edition->toggleFlag (maket::flagSolo);      return true;
            case cmdSoundSelection:     edition->soundSelection();      commandManager.commandStatusChanged(); return true;
            case cmdPlaySelection:      edition->playSelection();       commandManager.commandStatusChanged(); return true;
            case cmdInspect:            edition->inspectWithKeys();     return true;
            case cmdDeleteSelection:    edition->deleteSelection();     return true;
            default: break;
        }
    if ((info.commandID > cmdSlotOpen && info.commandID <= cmdSlotOpen + 30) || info.commandID == cmdSlotNext || info.commandID == cmdSlotPrevious)
    {
        // Not while something is typed in a text field (the slot window's own field takes Shift-Tab itself).
        if (info.invocationMethod == InvocationInfo::fromKeyPress
            && dynamic_cast<juce::TextEditor*> (juce::Component::getCurrentlyFocusedComponent()) != nullptr)
            return true;
        if (auto* edition = editor())
            if (tabBar.getCurrent() == Tabs::library)
            {
                if (info.commandID == cmdSlotNext)          edition->stepSlot (1);
                else if (info.commandID == cmdSlotPrevious) edition->stepSlot (-1);
                else                                        edition->openSlot (info.commandID - cmdSlotOpen);
            }
        return true;
    }
    if (info.commandID >= cmdNoteKey && info.commandID < cmdNoteKey + numNoteKeys)
    {
        // A key that a text field let pass while something is typed there (the control key with a letter) is not meant for the notes.
        if (info.invocationMethod == InvocationInfo::fromKeyPress
            && dynamic_cast<juce::TextEditor*> (juce::Component::getCurrentlyFocusedComponent()) != nullptr)
            return true;
        if (auto* edition = editor())
            if (tabBar.getCurrent() == Tabs::library)
                edition->noteKey ((EditionPage::NoteKey) (info.commandID - cmdNoteKey));
        commandManager.commandStatusChanged();
        return true;
    }

    const int tab = (int) info.commandID - cmdShowTab;
    if (tab < 0 || tab >= Tabs::count) return false;
    showTab (tab);
    return true;
}

juce::StringArray MainComponent::getMenuBarNames()
{
    return { "File", "Edit", "Notes", "Edition", "View", "Transport", "Help" };
}

bool MainComponent::KeyLogger::keyPressed (const juce::KeyPress& key, juce::Component* from)
{
    const auto chord = keys::chordOf (key);
    auto name = chord.toDisplay();
    if (chord.key.isEmpty()) name << "(key code " << key.getKeyCode() << ")";
    if (from != nullptr) name << "   [came up from " << typeid (*from).name() << "]";
    keylog::add ("key " + name);
    return false;
}

void MainComponent::addToMenu (juce::PopupMenu& menu, juce::CommandID id)
{
    juce::ApplicationCommandInfo info (id);
    getCommandInfo (id, info);
    // (Stage 4e.3: the keys of the slots are plain letters; as keys of the menu bar they would be taken away
    // from every text field.)
    const bool noteKey = (id >= cmdNoteKey && id < cmdNoteKey + numNoteKeys) || id == cmdLinearEdit
                         || (id > cmdSlotOpen && id <= cmdSlotOpen + 30) || id == cmdSlotNext || id == cmdSlotPrevious;
    if (! noteKey)
    {
        menu.addCommandItem (&commandManager, id);
        return;
    }
    // The Mac's menu bar, given an arrow or the control key as an item's key, was seen to run "Longer" for the
    // key of "Longer, a glide's points keep their times", and to sound the alert for an arrow held down
    // (Joost's test of 4c.1). So these items carry no key of the menu bar's: the key press comes to Maket,
    // which matches it exactly and takes every repeat, and the item's name says which key it is.
    juce::String name = info.shortName;
    if (! info.defaultKeypresses.isEmpty())
        name << "      " << keys::chordOf (info.defaultKeypresses.getFirst()).toDisplay();
    juce::PopupMenu::Item item (name);
    item.itemID = (int) id;
    item.isEnabled = (info.flags & juce::ApplicationCommandInfo::isDisabled) == 0;
    item.isTicked = (info.flags & juce::ApplicationCommandInfo::isTicked) != 0;
    item.action = [this, id] { commandManager.invokeDirectly (id, true); };
    menu.addItem (item);
}

juce::PopupMenu MainComponent::getMenuForIndex (int menuIndex, const juce::String&)
{
    juce::PopupMenu m;
    if (menuIndex == 0)
    {
        for (auto id : { cmdNewProject, cmdOpenProject, cmdSaveProjectAs, cmdSaveProjectCopy, cmdCloseProject })       // (stage 15b: the two in the middle)
            m.addCommandItem (&commandManager, id);
        m.addSeparator();
        m.addCommandItem (&commandManager, cmdNewSnippet);
        m.addCommandItem (&commandManager, cmdImportRolls);
        m.addCommandItem (&commandManager, cmdExportRoll);
        m.addCommandItem (&commandManager, cmdExportMidi);
        m.addCommandItem (&commandManager, cmdExportOpenMusic);
        m.addCommandItem (&commandManager, cmdExportSpear);
        m.addCommandItem (&commandManager, cmdExportShelf);
        m.addCommandItem (&commandManager, cmdProjectPitch);
        m.addCommandItem (&commandManager, cmdProjectVoices);
        m.addSeparator();
        m.addCommandItem (&commandManager, cmdOpen);
        m.addCommandItem (&commandManager, cmdCloseTab);
    }
    else if (menuIndex == 1)
    {
        m.addCommandItem (&commandManager, cmdUndo);
        m.addCommandItem (&commandManager, cmdRedo);
        m.addSeparator();
        // The roll (stage 4a).
        m.addCommandItem (&commandManager, cmdSelectAll);
        for (auto id : { cmdSelectLeft, cmdSelectRight, cmdSelectUp, cmdSelectDown })
            m.addCommandItem (&commandManager, id);
        m.addSeparator();
        for (auto id : { cmdLock, cmdMute, cmdSolo })
            m.addCommandItem (&commandManager, id);
        m.addCommandItem (&commandManager, cmdSoundSelection);
        m.addCommandItem (&commandManager, cmdInspect);
        m.addSeparator();
        for (auto id : { cmdCut, cmdCopy, cmdSlotCopyAll, cmdPaste, cmdPasteInPlace, cmdPasteReplace, cmdSlotPasteKeeping })
            m.addCommandItem (&commandManager, id);
        m.addSeparator();
        m.addCommandItem (&commandManager, cmdDeleteSelection);
        m.addCommandItem (&commandManager, cmdRippleDelete);
        m.addSeparator();
        // The build surface.
        m.addCommandItem (&commandManager, cmdDuplicateBlock);
        m.addCommandItem (&commandManager, cmdCutAtPlayhead);
        m.addCommandItem (&commandManager, cmdSwapBlocks);
        m.addCommandItem (&commandManager, cmdGroupBlocks);
        m.addCommandItem (&commandManager, cmdUngroupBlocks);
        m.addCommandItem (&commandManager, cmdGoInside);
        m.addCommandItem (&commandManager, cmdLevelUp);
        m.addCommandItem (&commandManager, cmdKeepInLibrary);
        m.addCommandItem (&commandManager, cmdMakeUnique);
        m.addCommandItem (&commandManager, cmdDeleteBlock);
        m.addSeparator();
        m.addCommandItem (&commandManager, cmdRender);
        m.addCommandItem (&commandManager, cmdRenderAgain);      // stage 14b
        m.addSeparator();
        m.addCommandItem (&commandManager, cmdAddTrack);
        m.addSeparator();
        m.addSeparator();
        // The proportion strip, of the build surface or of the roll in front (stages 13a and 13a.2).
        m.addCommandItem (&commandManager, cmdProportionStrip);
        m.addCommandItem (&commandManager, cmdMarkAtPlayhead);
        m.addCommandItem (&commandManager, cmdStripNotes);
    }
    else if (menuIndex == 2)
    {
        // Stage 4c.1: the keys on the selected notes, as bach has them.
        using K = EditionPage::NoteKey;
        const auto add = [this] (juce::PopupMenu& menu, std::initializer_list<K> keys)
        {
            for (auto key : keys) addToMenu (menu, cmdNoteKey + (int) key);
        };
        add (m, { K::later, K::earlier, K::longer, K::shorter, K::trimLonger, K::trimShorter });
        juce::PopupMenu fast;
        add (fast, { K::laterFast, K::earlierFast, K::longerFast, K::shorterFast, K::trimLongerFast, K::trimShorterFast });
        m.addSubMenu ("Five times as far", fast);
        m.addSeparator();
        add (m, { K::up, K::down, K::octaveUp, K::octaveDown, K::octaveUpVoices, K::octaveDownVoices });
        juce::PopupMenu letters;
        add (letters, { K::pitchC, K::pitchD, K::pitchE, K::pitchF, K::pitchG, K::pitchA, K::pitchB });
        m.addSubMenu ("To the nearest", letters);
        m.addSeparator();
        add (m, { K::respell, K::snapToGrid, K::retranscribe });
        m.addSeparator();
        for (auto id : { cmdAlign, cmdAlignMerge, cmdDistribute, cmdLegato })
            m.addCommandItem (&commandManager, id);
        m.addSeparator();
        m.addCommandItem (&commandManager, cmdGroup);
        m.addSeparator();
        m.addCommandItem (&commandManager, cmdEditDynamics);       // stage 4e.6
        m.addCommandItem (&commandManager, cmdEditLyrics);
        m.addCommandItem (&commandManager, cmdDynamicsToVelocities);       // stage 4e.7
        m.addCommandItem (&commandManager, cmdDynamicsToLevelCurve);
        m.addSeparator();
        m.addCommandItem (&commandManager, cmdEnginesFromChannels);
        m.addCommandItem (&commandManager, cmdApplyTable);
        {
            // Stage 4e.3: the slots that have a key, and the two that go from slot to slot.
            juce::PopupMenu slots;
            for (int slot = 1; slot <= 30; ++slot)
                if (! bindings.get ("slot.open." + juce::String (slot)).isEmpty()) addToMenu (slots, cmdSlotOpen + slot);
            slots.addSeparator();
            addToMenu (slots, cmdSlotNext);
            addToMenu (slots, cmdSlotPrevious);
            m.addSubMenu ("Slots", slots);
        }
        m.addSeparator();
        addToMenu (m, cmdLinearEdit);
        m.addSeparator();
        m.addCommandItem (&commandManager, cmdSnapPitch);
    }
    else if (menuIndex == 3)
    {
        // Stage 9a: the Edition commands, under the headings of the panel.
        m.addCommandItem (&commandManager, cmdEditionPanel);
        m.addCommandItem (&commandManager, cmdEditionAgain);
        m.addCommandItem (&commandManager, cmdEditionAgainNewSeed);
        m.addCommandItem (&commandManager, cmdScriptWindow);       // stage 9f.1
        m.addCommandItem (&commandManager, cmdQuantize);           // stage 11b
        m.addCommandItem (&commandManager, cmdEngravedPreview);    // stage 11d
        m.addSeparator();
        m.addCommandItem (&commandManager, cmdMusicalTime);        // stage 11e
        m.addCommandItem (&commandManager, cmdSnapToBeats);
        m.addCommandItem (&commandManager, cmdRebar);
        m.addCommandItem (&commandManager, cmdLinearOriginal);
        juce::String group;
        const auto& commands = maket::edition::commands();
        const bool rollThere = editor() != nullptr && editor()->hasRoll() && tabBar.getCurrent() == Tabs::library;
        for (int i = 0; i < (int) commands.size(); ++i)
        {
            if (group != commands[(size_t) i].group)
            {
                group = commands[(size_t) i].group;
                m.addSeparator();
                m.addSectionHeader (group);
            }
            // Stage 9f.1: a command that has presets shows them under it: the command as it is set now, then each
            // preset, which is applied at once.
            const auto presets = maket::edition::presets().of (commands[(size_t) i]);
            if (presets.empty()) { m.addCommandItem (&commandManager, cmdEdition + i); continue; }
            juce::PopupMenu under;
            under.addCommandItem (&commandManager, cmdEdition + i);
            under.addSeparator();
            under.addSectionHeader ("Presets");
            for (const auto& preset : presets)
            {
                juce::PopupMenu::Item item (preset.name);
                item.isEnabled = rollThere;
                const juce::String commandId (commands[(size_t) i].id), name (preset.name);
                item.action = [this, commandId, name]
                {
                    if (auto* edition = editor()) edition->runPreset (commandId, name);
                    commandManager.commandStatusChanged();
                };
                item.itemID = 0x5000 + i * 64 + juce::jmin (63, (int) (&preset - presets.data()));
                under.addItem (item);
            }
            m.addSubMenu (commands[(size_t) i].label, under);
        }
    }
    else if (menuIndex == 4)
    {
        for (auto id : { cmdZoomAcrossIn, cmdZoomAcrossOut, cmdZoomDownIn, cmdZoomDownOut, cmdZoomToFit })
            m.addCommandItem (&commandManager, id);
        m.addCommandItem (&commandManager, cmdDrawingTimes);
        m.addSeparator();
        for (int i = 0; i < Tabs::count; ++i)
            m.addCommandItem (&commandManager, cmdShowTab + i);
        m.addCommandItem (&commandManager, cmdBackToSurface);
        m.addSeparator();
        m.addCommandItem (&commandManager, cmdToggleList);
        m.addCommandItem (&commandManager, cmdToggleInspector);
        m.addCommandItem (&commandManager, cmdSearchList);
    }
    else if (menuIndex == 5)
    {
        for (auto id : { cmdPlayStop, cmdPlayPrescheduled, cmdPlayOn, cmdPlaySelection })
            m.addCommandItem (&commandManager, id);
        m.addSeparator();
        m.addCommandItem (&commandManager, cmdToggleLoop);
        m.addCommandItem (&commandManager, cmdToStart);
        m.addSeparator();
        m.addCommandItem (&commandManager, cmdToggleAudio);
    }
    else if (menuIndex == 6)        // stage 15f
    {
        m.addCommandItem (&commandManager, cmdHelp);
        m.addSeparator();
        int item = helpTopicItem;
        for (const auto& topic : HelpBoard::writtenTopics()) m.addItem (item++, topic.first);
        m.addSeparator();
        m.addItem (helpTopicItem + 100, "Keys and mouse, as they are set now");
        m.addItem (helpTopicItem + 101, "The preferences, one by one");
        m.addItem (helpTopicItem + 102, "The Edition commands, one by one");
        m.addSeparator();
        m.addCommandItem (&commandManager, cmdAbout);
    }
    return m;
}

void MainComponent::menuItemSelected (int menuItemID, int)
{
    // Stage 15f: the topics of the Help menu are plain items.
    if (menuItemID >= helpTopicItem + 100 && menuItemID <= helpTopicItem + 102)
    {
        static const char* const made[] = { "keys", "preferences", "edition" };
        showHelp (made[menuItemID - helpTopicItem - 100]);
        return;
    }
    const auto topics = HelpBoard::writtenTopics();
    const int index = menuItemID - helpTopicItem;
    if (index >= 0 && index < (int) topics.size()) showHelp (topics[(size_t) index].second);
}

void MainComponent::showHelp (const juce::String& topicId)
{
    if (helpWindow == nullptr) helpWindow = std::make_unique<HelpWindow> (bindings);
    helpWindow->board.show (topicId);
    helpWindow->setVisible (true);
    helpWindow->toFront (true);
}

void MainComponent::showAbout()
{
    if (aboutWindow == nullptr)
    {
        aboutWindow = std::make_unique<AboutWindow>();
        aboutWindow->onNotices = [this] { showHelp ("about"); };
    }
    aboutWindow->setVisible (true);
    aboutWindow->toFront (true);
}
