#include "core/entry.h"
#include "dynamon_app.h"

int core::entry()
{
    DynamonApp application;
    WindowInfo window_info;
    window_info.windowName = "Dynamon - Demo";
    window_info.windowSize = IVec2{1280, 720};
    const Bool initialized = application.Initialize(window_info);
    if (initialized)
    {
        application.Update();
    }
    application.Destroy();
    return initialized ? 0 : 1;
}
