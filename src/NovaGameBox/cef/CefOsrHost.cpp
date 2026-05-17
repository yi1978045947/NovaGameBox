#include "cef/CefOsrHost.h"

#include "cef/CefAppImpl.h"
#include "cef/CefClientImpl.h"

#include "include/cef_browser.h"
#include "include/cef_command_line.h"
#include "include/wrapper/cef_helpers.h"

#include <windowsx.h>

#include <algorithm>
#include <string>
#include <vector>

namespace
{
bool FileExists(const std::wstring& path)
{
    const DWORD attributes = GetFileAttributesW(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

std::wstring GetExeDirectory()
{
    wchar_t exePath[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    wchar_t* lastSlash = wcsrchr(exePath, L'\\');
    if (lastSlash)
    {
        *lastSlash = L'\0';
    }
    return exePath;
}

std::wstring NormalizeFileUrlPath(std::wstring path)
{
    for (wchar_t& ch : path)
    {
        if (ch == L'\\')
        {
            ch = L'/';
        }
    }
    return path;
}

std::wstring ResolveFrontendUrl()
{
    const std::wstring exeDir = GetExeDirectory();
    const std::wstring candidates[] = {
        exeDir + L"\\frontend\\app\\index.html",
        exeDir + L"\\frontend\\dist\\index.html",
        exeDir + L"\\..\\..\\frontend\\app\\index.html",
        exeDir + L"\\..\\..\\frontend\\dist\\index.html"
    };

    wchar_t fullPath[MAX_PATH] = {};
    for (const std::wstring& candidate : candidates)
    {
        if (GetFullPathNameW(candidate.c_str(), MAX_PATH, fullPath, nullptr) > 0 && FileExists(fullPath))
        {
            return L"file:///" + NormalizeFileUrlPath(fullPath);
        }
    }

    return L"about:blank";
}
}

int CefOsrHost::ExecuteSubProcess(HINSTANCE instance)
{
    CefMainArgs mainArgs(instance);
    CefRefPtr<CefAppImpl> app = new CefAppImpl();
    return CefExecuteProcess(mainArgs, app, nullptr);
}

bool CefOsrHost::Initialize(HWND hostHwnd, NativeBridge* bridge)
{
    hostHwnd_ = hostHwnd;
    bridge_ = bridge;

    CefMainArgs mainArgs(GetModuleHandle(nullptr));
    CefRefPtr<CefAppImpl> app = new CefAppImpl();
    CefSettings settings;
    settings.no_sandbox = true;
    settings.windowless_rendering_enabled = true;
    settings.multi_threaded_message_loop = false;
    settings.external_message_pump = false;
    CefString(&settings.locale) = "zh-CN";
    CefString(&settings.cache_path) = GetExeDirectory() + L"\\cef_cache";

    wchar_t subprocessPath[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, subprocessPath, MAX_PATH);
    CefString(&settings.browser_subprocess_path) = subprocessPath;

    cefInitialized_ = CefInitialize(mainArgs, settings, app, nullptr);
    if (!cefInitialized_)
    {
        return false;
    }

    CefWindowInfo windowInfo;
    windowInfo.SetAsWindowless(hostHwnd_);

    CefBrowserSettings browserSettings;
    browserSettings.windowless_frame_rate = 60;

    client_ = new CefClientImpl(bridge_);
    RECT clientRect = {};
    GetClientRect(hostHwnd_, &clientRect);
    const int clientWidth = static_cast<int>(clientRect.right - clientRect.left);
    const int clientHeight = static_cast<int>(clientRect.bottom - clientRect.top);
    client_->SetSize(
        std::max(1, clientWidth),
        std::max(1, clientHeight));

    const std::wstring frontendUrl = ResolveFrontendUrl();
    CefBrowserHost::CreateBrowser(
        windowInfo,
        client_,
        CefString(frontendUrl),
        browserSettings,
        nullptr,
        nullptr);

    initialized_ = true;
    return true;
}

void CefOsrHost::Shutdown()
{
    if (client_ && client_->GetBrowser())
    {
        client_->GetBrowser()->GetHost()->CloseBrowser(true);
    }

    if (client_)
    {
        client_->ShutdownRouter();
        client_ = nullptr;
    }

    if (cefInitialized_)
    {
        CefShutdown();
    }

    cefInitialized_ = false;
    initialized_ = false;
    bridge_ = nullptr;
    hostHwnd_ = nullptr;
}

void CefOsrHost::Render(Dx11RenderContext* renderContext)
{
    if (!initialized_)
    {
        return;
    }

    CefDoMessageLoopWork();

    if (client_ && renderContext)
    {
        std::vector<unsigned char> pixels;
        int width = 0;
        int height = 0;
        if (client_->CopyLatestFrame(pixels, width, height))
        {
            renderContext->DrawBgraFrame(pixels.data(), width, height);
        }
    }
}

void CefOsrHost::ForwardWindowMessage(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (!initialized_)
    {
        return;
    }

    if (!client_ || !client_->GetBrowser())
    {
        return;
    }

    CefRefPtr<CefBrowserHost> host = client_->GetBrowser()->GetHost();
    switch (message)
    {
    case WM_SETFOCUS:
        host->SetFocus(true);
        break;
    case WM_KILLFOCUS:
        host->SetFocus(false);
        break;
    case WM_SIZE:
        client_->SetSize(LOWORD(lParam), HIWORD(lParam));
        break;
    case WM_MOUSEMOVE:
    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP:
    case WM_RBUTTONDOWN:
    case WM_RBUTTONUP:
    {
        CefMouseEvent event;
        event.x = GET_X_LPARAM(lParam);
        event.y = GET_Y_LPARAM(lParam);
        event.modifiers = 0;

        if (message == WM_MOUSEMOVE)
        {
            host->SendMouseMoveEvent(event, false);
        }
        else
        {
            const bool isRightButton = message == WM_RBUTTONDOWN || message == WM_RBUTTONUP;
            const bool mouseUp = message == WM_LBUTTONUP || message == WM_RBUTTONUP;
            if (!mouseUp)
            {
                host->SetFocus(true);
            }
            host->SendMouseClickEvent(event, isRightButton ? MBT_RIGHT : MBT_LEFT, mouseUp, 1);
        }
        break;
    }
    case WM_MOUSEWHEEL:
    {
        POINT point = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        ScreenToClient(hwnd, &point);
        CefMouseEvent event;
        event.x = point.x;
        event.y = point.y;
        host->SendMouseWheelEvent(event, 0, GET_WHEEL_DELTA_WPARAM(wParam));
        break;
    }
    default:
        break;
    }
}

void CefOsrHost::ExecuteJavaScript(const std::string& script)
{
    if (!initialized_ || !client_ || !client_->GetBrowser())
    {
        return;
    }

    CefRefPtr<CefFrame> frame = client_->GetBrowser()->GetMainFrame();
    if (frame)
    {
        frame->ExecuteJavaScript(script, frame->GetURL(), 0);
    }
}
