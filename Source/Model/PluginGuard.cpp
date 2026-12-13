// PluginGuard.cpp — see PluginGuard.h.

#include "PluginGuard.h"

#include <algorithm>

namespace maket
{

namespace
{
    const char* const runningFile = "plugins-running.json";
    const char* const loadingFile = "plugins-loading.json";
    const char* const windowsFile = "plugins-windows.json";
    const char* const offFile     = "plugins-switched-off.json";
}

juce::var PluginGuard::toVar (const Entry& e)
{
    auto* object = new juce::DynamicObject();
    object->setProperty ("project", e.project);
    object->setProperty ("instrument", e.instrument);
    object->setProperty ("plugin", e.plugin);
    return juce::var (object);
}

PluginGuard::Entry PluginGuard::fromVar (const juce::var& v)
{
    return { v.getProperty ("project", "").toString(), v.getProperty ("instrument", "").toString(), v.getProperty ("plugin", "").toString() };
}

std::vector<PluginGuard::Entry> PluginGuard::readList (const juce::File& f)
{
    std::vector<Entry> list;
    if (! f.existsAsFile()) return list;
    const auto read = juce::JSON::parse (f.loadFileAsString());       // kept: the list below lives in it
    if (const auto* items = read.getArray())
        for (const auto& item : *items)
            if (auto e = fromVar (item); e.instrument.isNotEmpty()) list.push_back (std::move (e));
    return list;
}

void PluginGuard::writeList (const juce::File& f, const std::vector<Entry>& list)
{
    if (list.empty()) { f.deleteFile(); return; }
    juce::Array<juce::var> items;
    for (const auto& e : list) items.add (toVar (e));
    f.getParentDirectory().createDirectory();
    f.replaceWithText (juce::JSON::toString (juce::var (items)));
}

PluginGuard::LastRun PluginGuard::beginRun()
{
    LastRun last;
    const auto running = file (runningFile);
    if (running.existsAsFile())
    {
        last.unexpected = true;
        last.project = juce::JSON::parse (running.loadFileAsString()).getProperty ("project", "").toString();
        if (const auto loading = file (loadingFile); loading.existsAsFile())
        {
            last.loading = fromVar (juce::JSON::parse (loading.loadFileAsString()));
            last.wasLoading = last.loading.instrument.isNotEmpty();
            if (last.wasLoading) switchOff (last.loading);          // not loaded again until the user says so
        }
        last.windows = readList (file (windowsFile));
    }
    file (loadingFile).deleteFile();
    file (windowsFile).deleteFile();
    noteProject ({});
    return last;
}

void PluginGuard::endRun()
{
    file (runningFile).deleteFile();
    file (loadingFile).deleteFile();
    file (windowsFile).deleteFile();
}

void PluginGuard::noteProject (const juce::String& projectFolder)
{
    auto* object = new juce::DynamicObject();
    object->setProperty ("project", projectFolder);
    folder.createDirectory();
    file (runningFile).replaceWithText (juce::JSON::toString (juce::var (object)));
}

void PluginGuard::beginLoading (const Entry& e)
{
    folder.createDirectory();
    file (loadingFile).replaceWithText (juce::JSON::toString (toVar (e)));
}

void PluginGuard::endLoading()
{
    file (loadingFile).deleteFile();
}

void PluginGuard::noteWindows (const std::vector<Entry>& open)
{
    writeList (file (windowsFile), open);
}

std::vector<PluginGuard::Entry> PluginGuard::switchedOff() const
{
    return readList (file (offFile));
}

bool PluginGuard::isSwitchedOff (const juce::String& projectFolder, const juce::String& instrument) const
{
    for (const auto& e : switchedOff())
        if (e.project == projectFolder && e.instrument == instrument) return true;
    return false;
}

void PluginGuard::switchOff (const Entry& e)
{
    auto list = switchedOff();
    list.erase (std::remove_if (list.begin(), list.end(), [&e] (const Entry& o) { return o.project == e.project && o.instrument == e.instrument; }), list.end());
    list.push_back (e);
    writeList (file (offFile), list);
}

void PluginGuard::switchOn (const juce::String& projectFolder, const juce::String& instrument)
{
    auto list = switchedOff();
    list.erase (std::remove_if (list.begin(), list.end(), [&] (const Entry& o) { return o.project == projectFolder && o.instrument == instrument; }), list.end());
    writeList (file (offFile), list);
}

} // namespace maket
