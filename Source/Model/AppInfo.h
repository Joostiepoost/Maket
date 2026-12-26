// AppInfo.h — the application's name, version and build stage, in one place.
//
// The version and the stage are set in CMakeLists.txt. The window shows them
// as one ("0.2.0 rc15f") at the right of the tab row and in About Maket, and
// the test program writes them at the top of its report, so that it is always
// clear which build was tested.

#pragma once

namespace maket
{
    struct AppInfo
    {
        const char* name;       // "Maket"
        const char* version;    // three numbers, as "0.2.0"
        const char* stage;      // the build stage, as "15f"
        const char* shown;      // what Maket calls itself: the version and the stage as its release candidate, "0.2.0 rc15f"
    };

    const AppInfo& appInfo();
}
