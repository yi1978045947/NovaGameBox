#include "app/NovaGameBoxApp.h"

#include "common/DiagnosticsLog.h"

#include <shellapi.h>

#include <string>

namespace
{
constexpr UINT kLoginSuccessMessage = WM_APP + 1;

bool StartsWithHttpScheme(const std::string& value)
{
    return value.rfind("https://", 0) == 0 || value.rfind("http://", 0) == 0;
}

std::string ExtractJsonString(const std::string& json, const std::string& key)
{
    const std::string marker = "\"" + key + "\"";
    const size_t keyPos = json.find(marker);
    if (keyPos == std::string::npos)
    {
        return {};
    }

    const size_t colon = json.find(':', keyPos + marker.size());
    if (colon == std::string::npos)
    {
        return {};
    }

    const size_t firstQuote = json.find('"', colon + 1);
    if (firstQuote == std::string::npos)
    {
        return {};
    }

    std::string value;
    bool escaped = false;
    for (size_t index = firstQuote + 1; index < json.size(); ++index)
    {
        const char current = json[index];
        if (escaped)
        {
            value.push_back(current);
            escaped = false;
            continue;
        }

        if (current == '\\')
        {
            escaped = true;
            continue;
        }

        if (current == '"')
        {
            return value;
        }

        value.push_back(current);
    }

    return {};
}

std::wstring Utf8ToWide(const std::string& value)
{
    if (value.empty())
    {
        return {};
    }

    const int required = MultiByteToWideChar(
        CP_UTF8,
        0,
        value.data(),
        static_cast<int>(value.size()),
        nullptr,
        0);
    if (required <= 0)
    {
        return {};
    }

    std::wstring output(static_cast<size_t>(required), L'\0');
    MultiByteToWideChar(
        CP_UTF8,
        0,
        value.data(),
        static_cast<int>(value.size()),
        &output[0],
        required);
    return output;
}
}

bool NovaGameBoxApp::Initialize(HINSTANCE instance, int showCommand)
{
    instance_ = instance;
    mainWindow_.SetDelegate(this);

    if (!mainWindow_.Create(instance_, L"NovaGameBox", 1600, 900))
    {
        return false;
    }

    mainWindow_.Show(showCommand);
    running_ = true;
    return true;
}

int NovaGameBoxApp::Run()
{
    MSG msg = {};
    while (running_)
    {
        while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE))
        {
            if (msg.message == WM_QUIT)
            {
                running_ = false;
                break;
            }

            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }

        if (running_)
        {
            mainWindow_.RequestFrame();
        }
    }

    return static_cast<int>(msg.wParam);
}

void NovaGameBoxApp::Shutdown()
{
    cefHost_.Shutdown();
    loginSdk_.Shutdown();
    renderContext_.Destroy();
}

void NovaGameBoxApp::OnWindowCreated(HWND hwnd, int width, int height)
{
    if (!renderContext_.Create(hwnd, width, height))
    {
        PostQuitMessage(-1);
        return;
    }

    loginSdk_.Initialize(hwnd, renderContext_.GetDevice(), renderContext_.GetSwapChain());
    cefHost_.Initialize(hwnd, &bridge_);
    loginSdk_.SetLoginSuccessCallback([this]() {
        PostMessageW(mainWindow_.GetHwnd(), kLoginSuccessMessage, 0, 0);
    });
    RegisterNativeCommands();
}

void NovaGameBoxApp::OnWindowDestroy()
{
    running_ = false;
    PostQuitMessage(0);
}

void NovaGameBoxApp::OnRenderFrame()
{
    renderContext_.BeginFrame(0.08f, 0.09f, 0.11f, 1.0f);
    cefHost_.Render(&renderContext_);
    loginSdk_.Render();
    renderContext_.EndFrame();
}

LRESULT NovaGameBoxApp::OnWindowMessage(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam, bool& handled)
{
    if (message == kLoginSuccessMessage)
    {
        HandleLoginSuccess();
        handled = true;
        return 0;
    }

    if (message == WM_KEYDOWN && wParam == VK_F2)
    {
        DiagnosticsLog::Write(L"NovaGameBoxApp::OnWindowMessage F2 login shortcut");
        loginSdk_.ShowLogin();
        handled = true;
        return 0;
    }

    if (message == WM_KEYDOWN && wParam == VK_F3)
    {
        loginSdk_.HideLogin();
        handled = true;
        return 0;
    }

    if (loginSdk_.IsVisible())
    {
        LRESULT sdkResult = 0;
        if (loginSdk_.ForwardWindowMessage(hwnd, message, wParam, lParam, &sdkResult))
        {
            handled = true;
            return sdkResult;
        }
    }

    if (message == WM_SIZE && wParam != SIZE_MINIMIZED)
    {
        renderContext_.Resize(LOWORD(lParam), HIWORD(lParam));
    }

    cefHost_.ForwardWindowMessage(hwnd, message, wParam, lParam);
    handled = false;
    return 0;
}

void NovaGameBoxApp::HandleLoginSuccess()
{
    DiagnosticsLog::Write(L"NovaGameBoxApp::HandleLoginSuccess");
    loginSdk_.HideLogin();
    cefHost_.ExecuteJavaScript("window.NovaGameBox && window.NovaGameBox.onNativeLoginSuccess && window.NovaGameBox.onNativeLoginSuccess();");
}

void NovaGameBoxApp::RegisterNativeCommands()
{
    bridge_.Register("window.minimize", [this](const NativeRequest&) {
        ShowWindow(mainWindow_.GetHwnd(), SW_MINIMIZE);
        return NativeResponse::Ok("{}");
    });

    bridge_.Register("window.maximize", [this](const NativeRequest&) {
        const HWND hwnd = mainWindow_.GetHwnd();
        ShowWindow(hwnd, IsZoomed(hwnd) ? SW_RESTORE : SW_MAXIMIZE);
        return NativeResponse::Ok("{}");
    });

    bridge_.Register("window.close", [this](const NativeRequest&) {
        DestroyWindow(mainWindow_.GetHwnd());
        return NativeResponse::Ok("{}");
    });

    bridge_.Register("window.drag", [this](const NativeRequest&) {
        ReleaseCapture();
        SendMessageW(mainWindow_.GetHwnd(), WM_NCLBUTTONDOWN, HTCAPTION, 0);
        return NativeResponse::Ok("{}");
    });

    bridge_.Register("login.open", [this](const NativeRequest&) {
        DiagnosticsLog::Write(L"NativeBridge login.open");
        loginSdk_.ShowLogin();
        return NativeResponse::Ok("{\"visible\":true}");
    });

    bridge_.Register("login.close", [this](const NativeRequest&) {
        DiagnosticsLog::Write(L"NativeBridge login.close");
        loginSdk_.HideLogin();
        return NativeResponse::Ok("{\"visible\":false}");
    });

    bridge_.Register("app.openExternal", [this](const NativeRequest& request) {
        const std::string url = ExtractJsonString(request.paramJson, "url");
        if (!StartsWithHttpScheme(url))
        {
            return NativeResponse::Error("unsupported external url");
        }

        const std::wstring wideUrl = Utf8ToWide(url);
        if (wideUrl.empty())
        {
            return NativeResponse::Error("invalid external url");
        }

        HINSTANCE result = ShellExecuteW(mainWindow_.GetHwnd(), L"open", wideUrl.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        if (reinterpret_cast<INT_PTR>(result) <= 32)
        {
            return NativeResponse::Error("failed to open external url");
        }

        return NativeResponse::Ok("{\"opened\":true}");
    });

    bridge_.Register("app.checkUpdate", [this](const NativeRequest& request) {
        return updateService_.CheckForUpdates(request.paramJson);
    });

    bridge_.Register("game.scan", [this](const NativeRequest& request) {
        return gameService_.ScanInstalledGames(request.paramJson);
    });

    bridge_.Register("game.list", [this](const NativeRequest& request) {
        return gameService_.ListInstalledGames(request.paramJson);
    });

    bridge_.Register("game.add", [this](const NativeRequest& request) {
        return gameService_.AddLocalGame(request.paramJson);
    });

    bridge_.Register("game.launch", [this](const NativeRequest& request) {
        return gameService_.LaunchGame(request.paramJson);
    });

    bridge_.Register("game.openInstallDir", [this](const NativeRequest& request) {
        return gameService_.OpenInstallDirectory(request.paramJson);
    });

    bridge_.Register("game.uninstall", [this](const NativeRequest& request) {
        return gameService_.UninstallGame(request.paramJson);
    });

    bridge_.Register("game.remove", [this](const NativeRequest& request) {
        return gameService_.RemoveLocalGame(request.paramJson);
    });

    bridge_.Register("game.repair", [this](const NativeRequest& request) {
        return gameService_.RepairGame(request.paramJson);
    });

    bridge_.Register("app.update", [this](const NativeRequest& request) {
        return updateService_.StartUpdate(request.paramJson);
    });

    bridge_.Register("download.list", [this](const NativeRequest& request) {
        return downloadService_.ListTasks(request.paramJson);
    });

    bridge_.Register("download.start", [this](const NativeRequest& request) {
        return downloadService_.StartDownload(request.paramJson);
    });

    bridge_.Register("download.pause", [this](const NativeRequest& request) {
        return downloadService_.PauseDownload(request.paramJson);
    });

    bridge_.Register("download.resume", [this](const NativeRequest& request) {
        return downloadService_.ResumeDownload(request.paramJson);
    });
}
