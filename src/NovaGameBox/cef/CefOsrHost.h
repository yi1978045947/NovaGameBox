#pragma once

#include "bridge/NativeBridge.h"
#include "cef/CefClientImpl.h"
#include "render/Dx11RenderContext.h"

#include <Windows.h>
#include "include/cef_app.h"

#include <string>

class CefOsrHost final
{
public:
    static int ExecuteSubProcess(HINSTANCE instance);

    bool Initialize(HWND hostHwnd, NativeBridge* bridge);
    void Shutdown();

    void Render(Dx11RenderContext* renderContext);
    void ForwardWindowMessage(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
    void ExecuteJavaScript(const std::string& script);

private:
    HWND hostHwnd_ = nullptr;
    NativeBridge* bridge_ = nullptr;
    CefRefPtr<CefClientImpl> client_;
    bool initialized_ = false;
    bool cefInitialized_ = false;
};
