// PluginHost.cpp — see PluginHost.h.

#include "PluginHost.h"

#include <algorithm>
#include <atomic>

// --- One plugin behind the rack's doorway ---------------------------------------

class PluginHost::Hosted : public maket::HostedInstrument,
                           private juce::AudioProcessorListener
{
public:
    explicit Hosted (std::unique_ptr<juce::AudioPluginInstance> instance) : plugin (std::move (instance))
    {
        // An instrument with many outputs plays through its main one: Maket has one stereo output (Joost, 10 Dec 2026).
        plugin->disableNonMainBuses();
        plugin->addListener (this);
    }

    ~Hosted() override
    {
        plugin->removeListener (this);
        const juce::ScopedLock sl (plugin->getCallbackLock());
        if (prepared) plugin->releaseResources();
    }

    juce::AudioPluginInstance& instance()       { return *plugin; }

    void prepare (double sampleRate, int largestBlock) override
    {
        const juce::ScopedLock sl (plugin->getCallbackLock());
        if (prepared) plugin->releaseResources();
        plugin->setRateAndBufferSizeDetails (sampleRate, largestBlock);
        plugin->prepareToPlay (sampleRate, largestBlock);
        outputs = plugin->getTotalNumOutputChannels();
        wide.setSize (juce::jmax (2, plugin->getTotalNumInputChannels(), outputs), largestBlock, false, false, true);
        prepared = true;
    }

    void process (juce::AudioBuffer<float>& stereo, juce::MidiBuffer& midi) override
    {
        const juce::ScopedLock sl (plugin->getCallbackLock());
        const int numSamples = stereo.getNumSamples();
        if (! prepared || plugin->isSuspended() || numSamples > wide.getNumSamples() || outputs < 1) return;
        juce::AudioBuffer<float> block (wide.getArrayOfWritePointers(), wide.getNumChannels(), numSamples);
        block.clear();
        const juce::ScopedNoDenormals noDenormals;
        plugin->processBlock (block, midi);
        stereo.copyFrom (0, 0, block, 0, 0, numSamples);
        stereo.copyFrom (1, 0, block, outputs >= 2 ? 1 : 0, 0, numSamples);     // a plugin with one output: on both sides
    }

    juce::MemoryBlock settings()
    {
        juce::MemoryBlock block;
        plugin->getStateInformation (block);
        return block;
    }

    void setSettings (const juce::MemoryBlock& block)
    {
        plugin->setStateInformation (block.getData(), (int) block.getSize());
        touched = false;
    }

    /** True once when something of the plugin changed since the last call (a dial, a preset). */
    bool takeTouched()      { return touched.exchange (false); }

private:
    // May be called from any thread: they only set a mark.
    void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override        { touched = true; }
    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override       { touched = true; }

    std::unique_ptr<juce::AudioPluginInstance> plugin;
    juce::AudioBuffer<float> wide;
    int outputs = 2;
    bool prepared = false;
    std::atomic<bool> touched { false };
};

// --- A plugin's own window (after Trajet's) --------------------------------------

class PluginHost::Window : public juce::DocumentWindow
{
public:
    Window (juce::AudioPluginInstance& plugin, const juce::String& title, std::function<void()> whenClosed)
        : DocumentWindow (title, juce::Colours::black, DocumentWindow::closeButton), onClose (std::move (whenClosed))
    {
        setUsingNativeTitleBar (true);
        juce::AudioProcessorEditor* editor = plugin.hasEditor() ? plugin.createEditorAndMakeActive() : nullptr;
        if (editor == nullptr) editor = new juce::GenericAudioProcessorEditor (plugin);     // a plain panel of the plugin's dials
        setContentOwned (editor, true);
        setResizable (editor->isResizable(), false);
        setTopLeftPosition (140, 140);
        setVisible (true);
    }

    ~Window() override      { clearContentComponent(); }       // the plugin's panel goes before the plugin does

    void closeButtonPressed() override      { if (onClose) onClose(); }

private:
    std::function<void()> onClose;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Window)
};

// --- The host -------------------------------------------------------------------

PluginHost::PluginHost (PluginCatalogue& c, maket::PluginRack& r, maket::PluginGuard& g) : catalogue (c), rack (r), guard (g) {}

PluginHost::~PluginHost()
{
    *alive = false;
    unloadAll (true);
}

PluginHost::Item* PluginHost::find (const juce::String& instrument)
{
    for (auto& item : items)
        if (item->instrument == instrument) return item.get();
    return nullptr;
}

const PluginHost::Item* PluginHost::find (const juce::String& instrument) const
{
    for (const auto& item : items)
        if (item->instrument == instrument) return item.get();
    return nullptr;
}

void PluginHost::sync (maket::Project* project)
{
    const auto folder = project != nullptr && project->isOpen() ? project->getFolder().getFullPathName() : juce::String();
    if (folder != projectFolder)
    {
        unloadAll (true);       // the project that closes keeps its plugins' settings
        projectFolder = folder;
        ++generation;
        held = holdNext && folder.isNotEmpty();
        holdNext = false;
        guard.noteProject (folder);
    }
    if (folder.isEmpty()) { changed(); return; }

    std::vector<maket::Project::Instrument> wanted;
    for (auto& one : project->getInstruments())
        if (one.engine == maket::slots::VoiceEngine::midi && one.plugin.isNotEmpty()) wanted.push_back (std::move (one));
    const auto wantedNamed = [&wanted] (const juce::String& name) -> const maket::Project::Instrument*
    {
        for (const auto& one : wanted)
            if (one.name == name) return &one;
        return nullptr;
    };

    // What is no longer asked for, or is to be another plugin now, is let go. (Its settings went with the choice.)
    for (size_t i = items.size(); i-- > 0;)
    {
        const auto* still = wantedNamed (items[i]->instrument);
        if (still != nullptr && still->pluginDescription == items[i]->description) continue;
        unload (*items[i], false);
        pending.erase (std::remove (pending.begin(), pending.end(), items[i]->instrument), pending.end());
        items.erase (items.begin() + (std::ptrdiff_t) i);
    }

    const auto levels = project->pluginLevels();
    for (const auto& one : wanted)
    {
        auto* item = find (one.name);
        if (item == nullptr)
        {
            auto made = std::make_unique<Item>();
            made->instrument = one.name;
            made->description = one.pluginDescription;
            made->pluginName = one.plugin;
            made->state = held ? State::held : guard.isSwitchedOff (folder, one.name) ? State::switchedOff : State::waiting;
            if (made->state == State::waiting) pending.push_back (one.name);
            item = made.get();
            items.push_back (std::move (made));
        }
        item->stateFile = project->pluginStateFile (one.name);
        const auto level = levels.find (one.name);
        item->level = level != levels.end() ? level->second : 0.0;
        if (item->state == State::loaded) rack.setLevel (one.name, item->level);
    }
    loadNext();
    changed();
}

void PluginHost::release (maket::Project* project)
{
    if (! held) return;
    held = false;
    for (auto& item : items)
        if (item->state == State::held)
        {
            item->state = guard.isSwitchedOff (projectFolder, item->instrument) ? State::switchedOff : State::waiting;
            if (item->state == State::waiting) pending.push_back (item->instrument);
        }
    sync (project);
}

void PluginHost::tryAgain (maket::Project* project, const juce::String& instrument)
{
    auto* item = find (instrument);
    if (item == nullptr || item->state == State::loaded || item->state == State::loading || item->state == State::waiting) return;
    guard.switchOn (projectFolder, instrument);
    held = false;
    item->state = State::waiting;
    item->problem.clear();
    pending.push_back (instrument);
    sync (project);
}

void PluginHost::instrumentRenamed (const juce::String& was, const juce::String& now)
{
    auto* item = find (was);
    if (item == nullptr || find (now) != nullptr) return;
    item->instrument = now;
    for (auto& name : pending)
        if (name == was) name = now;
    if (item->hosted != nullptr)
    {
        rack.set (was, nullptr);
        rack.set (now, item->hosted);
        rack.setLevel (now, item->level);
    }
    if (item->window != nullptr) item->window->setName (item->pluginName + juce::String::fromUTF8 ("  \xc2\xb7  ") + now);
    noteWindows();
}

void PluginHost::loadNext()
{
    while (! busy && ! pending.empty())
    {
        const auto name = pending.front();
        pending.pop_front();
        auto* item = find (name);
        if (item == nullptr || item->state != State::waiting) continue;

        juce::PluginDescription description;
        if (! PluginCatalogue::fromText (item->description, description))
        {
            item->state = State::failed;
            item->problem = "what the project keeps of it cannot be read";
            continue;
        }
        if (! catalogue.isThere (description)) { item->state = State::notThere; continue; }

        // One at a time, and written down first: should Maket go down now, the next start knows which plugin it was.
        busy = true;
        item->state = State::loading;
        guard.beginLoading ({ projectFolder, name, item->pluginName });
        std::weak_ptr<bool> stillAlive = alive;
        const auto text = item->description;
        const int generationNow = generation;
        catalogue.formats().createPluginInstanceAsync (description, rack.getSampleRate(), rack.getLargestBlock(),
            [this, stillAlive, name, text, generationNow] (std::unique_ptr<juce::AudioPluginInstance> instance, const juce::String& error)
            {
                if (stillAlive.expired()) return;
                loaded (name, text, generationNow, std::move (instance), error);
            });
    }
}

void PluginHost::loaded (const juce::String& instrument, const juce::String& description, int generationThen,
                         std::unique_ptr<juce::AudioPluginInstance> instance, const juce::String& error)
{
    busy = false;
    auto* item = find (instrument);
    if (generationThen != generation || item == nullptr || item->description != description || item->state != State::loading)
    {
        // The project changed while the plugin was on its way: it is let go.
        instance.reset();
        guard.endLoading();
        loadNext();
        return;
    }

    if (instance == nullptr)
    {
        item->state = State::failed;
        item->problem = error.isNotEmpty() ? error : juce::String ("the plugin did not start");
    }
    else
    {
        auto hosted = std::make_shared<Hosted> (std::move (instance));
        juce::MemoryBlock kept;
        if (item->stateFile.existsAsFile() && item->stateFile.loadFileAsData (kept) && kept.getSize() > 0) hosted->setSettings (kept);
        item->hosted = hosted;
        rack.set (instrument, hosted);
        rack.setLevel (instrument, item->level);
        item->state = State::loaded;
    }
    guard.endLoading();
    changed();
    loadNext();
}

void PluginHost::save (Item& item)
{
    if (item.hosted == nullptr) return;
    const auto block = item.hosted->settings();
    item.stateFile.getParentDirectory().createDirectory();
    item.stateFile.replaceWithData (block.getData(), block.getSize());
    item.hosted->takeTouched();
    item.windowSinceSave = item.window != nullptr;
}

void PluginHost::saveSettings (bool all)
{
    for (auto& item : items)
    {
        if (item->hosted == nullptr) continue;
        const bool touched = item->hosted->takeTouched();
        if (all || touched || item->windowSinceSave || ! item->stateFile.existsAsFile()) save (*item);
    }
}

void PluginHost::unload (Item& item, bool saveFirst)
{
    if (saveFirst) save (item);
    item.window.reset();
    if (item.hosted != nullptr)
    {
        auto inRack = rack.set (item.instrument, nullptr);
        item.hosted.reset();
        inRack.reset();         // the plugin goes here, outside the audio thread's way
    }
    noteWindows();
}

void PluginHost::unloadAll (bool saveFirst)
{
    for (auto& item : items) unload (*item, saveFirst);
    items.clear();
    pending.clear();
    held = false;
}

PluginHost::Status PluginHost::statusOf (const juce::String& instrument) const
{
    Status status;
    const auto* item = find (instrument);
    if (item == nullptr) return status;
    status.state = item->state;
    status.hasWindow = item->window != nullptr;
    switch (item->state)
    {
        case State::none:           break;
        case State::waiting:        status.words = "waiting to be loaded"; break;
        case State::loading:        status.words = juce::String::fromUTF8 ("loading\xe2\x80\xa6"); break;
        case State::loaded:         break;
        case State::notThere:       status.words = "not on this computer"; break;
        case State::failed:         status.words = "not loaded: " + item->problem; break;
        case State::switchedOff:    status.words = "switched off after a crash: click"; break;
        case State::held:           status.words = "not loaded"; break;
    }
    return status;
}

bool PluginHost::anyLoading() const
{
    if (busy) return true;
    for (const auto& item : items)
        if (item->state == State::waiting || item->state == State::loading) return true;
    return false;
}

void PluginHost::showWindow (const juce::String& instrument)
{
    auto* item = find (instrument);
    if (item == nullptr || item->hosted == nullptr) return;
    if (item->window != nullptr) { item->window->toFront (true); return; }
    std::weak_ptr<bool> stillAlive = alive;
    item->window = std::make_unique<Window> (item->hosted->instance(), item->pluginName + juce::String::fromUTF8 ("  \xc2\xb7  ") + instrument,
        [this, stillAlive, item]
        {
            // Not while the window's own click is still being handled.
            juce::MessageManager::callAsync ([this, stillAlive, item] { if (! stillAlive.expired()) closeWindow (item); });
        });
    item->windowSinceSave = true;
    noteWindows();
    changed();
}

void PluginHost::closeWindow (Item* item)
{
    // (The item may have gone in the meantime, with its project or its plugin.)
    const bool stillThere = std::any_of (items.begin(), items.end(), [item] (const std::unique_ptr<Item>& one) { return one.get() == item; });
    if (! stillThere || item->window == nullptr) return;
    item->window.reset();
    save (*item);               // what was set in the window is on disk as soon as the window closes
    noteWindows();
    changed();
}

void PluginHost::noteWindows()
{
    std::vector<maket::PluginGuard::Entry> open;
    for (const auto& item : items)
        if (item->window != nullptr) open.push_back ({ projectFolder, item->instrument, item->pluginName });
    guard.noteWindows (open);
}
