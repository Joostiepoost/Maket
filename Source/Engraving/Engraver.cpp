// Engraver.cpp — see Engraver.h.

#include "Engraver.h"

#include <memory>
#include <mutex>

#include "pugixml.hpp"
#include "vrv/toolkit.h"
#include "vrv/vrv.h"

namespace maket::engraver
{

namespace
{
    std::mutex oneAtATime;
    std::unique_ptr<vrv::Toolkit> toolkit;
    std::string folderInUse;
}

std::string version()
{
    // "6.4.1", without the mark of the library's own repository that follows it ("[undefined]" in a build like this one).
    const std::string all = vrv::GetVersion();
    return all.substr (0, all.find ('['));
}

Engraved engrave (const std::string& musicXml, const std::string& dataFolder, const Options& options)
{
    const std::lock_guard<std::mutex> lock (oneAtATime);
    Engraved made;
    {
        // The library takes for granted that it is given a score; a text that is none would stop the program in it.
        pugi::xml_document document;
        const auto parsed = document.load_buffer (musicXml.data(), musicXml.size());
        const auto root = document.child ("score-partwise");
        if (! parsed || ! root || ! root.child ("part"))
        {
            made.trouble = "The text given to the engraving library is no MusicXML score.";
            return made;
        }
    }
    vrv::EnableLogToBuffer (true);
    if (toolkit == nullptr || folderInUse != dataFolder)
    {
        auto fresh = std::make_unique<vrv::Toolkit> (false);
        if (! fresh->SetResourcePath (dataFolder))
        {
            made.trouble = "The music fonts of the engraving library were not found in " + dataFolder + ".";
            return made;
        }
        toolkit = std::move (fresh);
        folderInUse = dataFolder;
    }
    toolkit->ResetOptions();
    std::string set = "{\"adjustPageWidth\":true,\"adjustPageHeight\":true,\"header\":\"none\",\"footer\":\"none\",\"font\":\"Bravura\","
                      "\"smuflTextFont\":\"none\",\"scale\":" + std::to_string (options.scale < 10 ? 10 : options.scale > 200 ? 200 : options.scale);
    if (options.oneSystem) set += ",\"breaks\":\"none\"";
    else                   set += ",\"breaks\":\"auto\",\"pageWidth\":" + std::to_string (options.pageWidth < 400 ? 400 : options.pageWidth);
    set += "}";
    toolkit->SetOptions (set);
    toolkit->SetInputFrom ("musicxml");
    const bool loaded = toolkit->LoadData (musicXml);
    made.log = toolkit->GetLog();
    if (! loaded)
    {
        made.trouble = "The engraving library could not read the MusicXML" + (made.log.empty() ? std::string (".") : ": " + made.log);
        return made;
    }
    made.svg = toolkit->RenderToSVG (1);
    made.ok = ! made.svg.empty();
    if (! made.ok) made.trouble = "The engraving library gave no picture.";
    return made;
}

} // namespace maket::engraver
