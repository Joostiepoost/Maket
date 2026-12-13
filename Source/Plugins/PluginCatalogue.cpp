// PluginCatalogue.cpp — see PluginCatalogue.h.

#include "PluginCatalogue.h"

namespace
{
    const char* const helperWord = "--maket-look-at-plugin";
    constexpr int helperPatience = 90000;       // ms a plugin may take to be looked at

    juce::AudioPluginFormat* formatNamed (juce::AudioPluginFormatManager& manager, const juce::String& name)
    {
        for (auto* format : manager.getFormats())
            if (format->getName() == name) return format;
        return nullptr;
    }
}

PluginCatalogue::PluginCatalogue (const juce::File& folderToUse) : juce::Thread ("Maket plugin look"), folder (folderToUse)
{
    juce::addDefaultFormatsToManager (formatManager);
    if (auto xml = juce::parseXML (listFile()))
        known.recreateFromXml (*xml);
    loadLeftOut();
}

PluginCatalogue::~PluginCatalogue()
{
    cancelPendingUpdate();
    stopLooking();
}

juce::Array<juce::PluginDescription> PluginCatalogue::instruments() const
{
    juce::Array<juce::PluginDescription> found;
    for (const auto& type : known.getTypes())
        if (type.isInstrument) found.add (type);
    std::stable_sort (found.begin(), found.end(), [] (const juce::PluginDescription& a, const juce::PluginDescription& b)
    {
        const int maker = a.manufacturerName.compareIgnoreCase (b.manufacturerName);
        if (maker != 0) return maker < 0;
        const int name = a.name.compareIgnoreCase (b.name);
        return name != 0 ? name < 0 : a.pluginFormatName < b.pluginFormatName;
    });
    return found;
}

juce::String PluginCatalogue::describe (const juce::PluginDescription& description)
{
    if (auto xml = description.createXml())
        return xml->toString (juce::XmlElement::TextFormat().singleLine().withoutHeader());
    return {};
}

bool PluginCatalogue::fromText (const juce::String& text, juce::PluginDescription& description)
{
    if (auto xml = juce::parseXML (text))
        return description.loadFromXml (*xml);
    return false;
}

bool PluginCatalogue::isThere (const juce::PluginDescription& description) const
{
    return formatManager.doesPluginStillExist (description);
}

// --- Looking -------------------------------------------------------------------

void PluginCatalogue::startLooking (bool alsoLeftOut)
{
    if (isThreadRunning()) return;
    retryLeftOut = alsoLeftOut;
    done = 0; total = 0; foundLast = 0;
    startThread();
}

void PluginCatalogue::stopLooking()
{
    signalThreadShouldExit();
    stopThread (helperPatience + 5000);
}

juce::String PluginCatalogue::progress() const
{
    if (! isThreadRunning()) return {};
    const juce::ScopedLock sl (lock);
    return total.load() == 0 ? juce::String ("listing the plugins on this computer")
                             : "looking at " + juce::String (juce::jmin (done.load() + 1, total.load())) + " of " + juce::String (total.load()) + (current.isNotEmpty() ? ": " + current : juce::String());
}

juce::StringArray PluginCatalogue::leftOut() const
{
    juce::StringArray all;
    const juce::ScopedLock sl (lock);
    for (const auto& entry : left) all.add (entry.second);
    return all;
}

void PluginCatalogue::run()
{
    // What there is to look at: the formats list their plugins without running any of them.
    struct Candidate { juce::AudioPluginFormat* format; juce::String identifier; };
    std::vector<Candidate> candidates;
    for (auto* format : formatManager.getFormats())
    {
        if (threadShouldExit()) return;
        if (! format->canScanForPlugins()) continue;
        for (const auto& identifier : format->searchPathsForPlugins (format->getDefaultLocationsToSearch(), true, true))
        {
            if (known.getTypeForFile (identifier) != nullptr) continue;         // in the list already
            {
                const juce::ScopedLock sl (lock);
                if (! retryLeftOut && left.find (identifier) != left.end()) continue;
            }
            candidates.push_back ({ format, identifier });
        }
    }
    total = (int) candidates.size();

    for (const auto& candidate : candidates)
    {
        if (threadShouldExit()) break;
        auto name = candidate.format->getNameOfPluginFromIdentifier (candidate.identifier);
        if (name.containsAnyOf ("/\\")) name = juce::File::createFileWithoutCheckingPath (name).getFileNameWithoutExtension();     // (a VST3 is named by its file)
        {
            const juce::ScopedLock sl (lock);
            current = name;
        }
        const int before = known.getNumTypes();
        const auto reason = lookAt (*candidate.format, candidate.identifier);
        {
            const juce::ScopedLock sl (lock);
            if (reason.isEmpty()) left.erase (candidate.identifier);
            else left[candidate.identifier] = name + " (" + candidate.format->getName() + "): " + reason;
        }
        foundLast += known.getNumTypes() - before;
        ++done;
        triggerAsyncUpdate();
    }
    triggerAsyncUpdate();
}

juce::String PluginCatalogue::lookAt (juce::AudioPluginFormat& format, const juce::String& identifier)
{
    const auto result = juce::File::createTempFile (".maket-plugin.xml");
    juce::ChildProcess helper;
    const juce::StringArray command { juce::File::getSpecialLocation (juce::File::currentExecutableFile).getFullPathName(),
                                      helperWord, format.getName(), identifier, result.getFullPathName() };
    if (! helper.start (command, 0)) return "the helper could not be started";

    // Waiting in short stretches, so that a stop of the looking is not held up by one slow plugin.
    const auto began = juce::Time::getMillisecondCounter();
    bool ended = false;
    while (! (ended = helper.waitForProcessToFinish (200)))
    {
        if (threadShouldExit()) { helper.kill(); result.deleteFile(); return "the looking was stopped"; }
        if (juce::Time::getMillisecondCounter() - began > (juce::uint32) helperPatience) break;
    }
    if (! ended)
    {
        helper.kill();
        result.deleteFile();
        return "it kept the helper busy for more than " + juce::String (helperPatience / 1000) + " seconds";
    }

    juce::String reason;
    if (auto xml = juce::parseXML (result))
    {
        for (auto* child : xml->getChildIterator())
        {
            juce::PluginDescription description;
            if (description.loadFromXml (*child)) known.addType (description);
        }
    }
    else reason = "the helper ended without an answer (the plugin crashed while it was looked at)";
    result.deleteFile();
    return reason;
}

void PluginCatalogue::handleAsyncUpdate()
{
    saveList();
    saveLeftOut();
    if (onChanged) onChanged();
}

void PluginCatalogue::saveList()
{
    folder.createDirectory();
    if (auto xml = known.createXml()) xml->writeTo (listFile());
}

void PluginCatalogue::loadLeftOut()
{
    const auto read = juce::JSON::parse (leftOutFile().loadFileAsString());
    if (const auto* items = read.getArray())
        for (const auto& item : *items)
            if (const auto id = item.getProperty ("plugin", "").toString(); id.isNotEmpty())
                left[id] = item.getProperty ("why", "").toString();
}

void PluginCatalogue::saveLeftOut()
{
    juce::Array<juce::var> items;
    {
        const juce::ScopedLock sl (lock);
        for (const auto& entry : left)
        {
            auto* object = new juce::DynamicObject();
            object->setProperty ("plugin", entry.first);
            object->setProperty ("why", entry.second);
            items.add (juce::var (object));
        }
    }
    folder.createDirectory();
    leftOutFile().replaceWithText (juce::JSON::toString (juce::var (items)));
}

// --- The helper ----------------------------------------------------------------

bool PluginCatalogue::isHelperCommand (const juce::StringArray& commandLine)
{
    return commandLine.size() >= 4 && commandLine[0] == helperWord;
}

void PluginCatalogue::runHelper (const juce::StringArray& commandLine, std::function<void()> whenDone)
{
    const auto formatName = commandLine[1], identifier = commandLine[2];
    const juce::File result (commandLine[3]);

    const auto look = [formatName, identifier, result]
    {
        juce::AudioPluginFormatManager manager;
        juce::addDefaultFormatsToManager (manager);
        juce::XmlElement found ("FOUND");
        if (auto* format = formatNamed (manager, formatName))
        {
            juce::OwnedArray<juce::PluginDescription> types;
            format->findAllTypesForFile (types, identifier);
            for (auto* type : types)
                if (auto xml = type->createXml()) found.addChildElement (xml.release());
        }
        found.writeTo (result);
    };

    // An Audio Unit of the newer kind can only be looked at from a thread beside the main one, with the main one
    // free; the other formats are looked at on the main thread, where their plugins expect to be.
    if (formatName == "AudioUnit")
    {
        juce::Thread::launch ([look, whenDone]
        {
            look();
            juce::MessageManager::callAsync (whenDone);
        });
        return;
    }
    look();
    juce::MessageManager::callAsync (whenDone);
}
