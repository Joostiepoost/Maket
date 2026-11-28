// AppInfo.cpp

#include "AppInfo.h"

namespace maket
{

const AppInfo& appInfo()
{
   #if MAKET_METAL_LAYER
    // The experiment of stage 3d.3 (`./build.sh metal`): the label says which of the two builds is running.
    static const AppInfo info { "Maket", MAKET_VERSION, MAKET_BUILD_STAGE " Metal" };
   #else
    static const AppInfo info { "Maket", MAKET_VERSION, MAKET_BUILD_STAGE };
   #endif
    return info;
}

} // namespace maket
