#pragma once

#include "bridge/NativeBridge.h"
#include "cef/CefOsrHost.h"
#include "download/DownloadService.h"
#include "game/GameService.h"
#include "login/LoginSdkAdapter.h"
#include "render/Dx11RenderContext.h"
#include "update/UpdateService.h"
#include "window/MainWindow.h"

#include <Windows.h>

class NovaGameBoxApp final : public MainWindowDelegate
{
public:
    bool Initialize(HINSTANCE instance, int showCommand);
    int Run();
    void Shutdown();

    void OnWindowCreated(HWND hwnd, int width, int height) override;
    void OnWindowDestroy() override;
    void OnRenderFrame() override;
    LRESULT OnWindowMessage(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam, bool& handled) override;

private:
    void RegisterNativeCommands();
    void HandleLoginSuccess();

    HINSTANCE instance_ = nullptr;
    MainWindow mainWindow_;
    Dx11RenderContext renderContext_;
    LoginSdkAdapter loginSdk_;
    CefOsrHost cefHost_;
    NativeBridge bridge_;
    GameService gameService_;
    DownloadService downloadService_;
    UpdateService updateService_;
    bool running_ = false;
};
