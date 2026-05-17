#include "app/NovaGameBoxApp.h"
#include "cef/CefOsrHost.h"

#include <Windows.h>

int APIENTRY wWinMain(HINSTANCE instance, HINSTANCE, LPWSTR, int showCommand)
{
    const int cefExitCode = CefOsrHost::ExecuteSubProcess(instance);
    if (cefExitCode >= 0)
    {
        return cefExitCode;
    }

    NovaGameBoxApp app;
    if (!app.Initialize(instance, showCommand))
    {
        return -1;
    }

    const int exitCode = app.Run();
    app.Shutdown();
    return exitCode;
}
