#include "login/LoginSdkAdapter.h"

#include "common/ComPtrUtil.h"
#include "common/DiagnosticsLog.h"

#include <cstdint>
#include <strsafe.h>
#include <utility>

namespace
{
bool FileExists(const wchar_t* path)
{
    const DWORD attributes = GetFileAttributesW(path);
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

}

bool LoginSdkAdapter::Initialize(HWND hostHwnd, ID3D11Device* device, IDXGISwapChain* swapChain)
{
    hostHwnd_ = hostHwnd;
    device_ = device;
    swapChain_ = swapChain;
    GetCurrentDirectoryW(MAX_PATH, originalCurrentDirectory_);

    BuildDefaultAppInfo();
    if (!LoadSdkDll())
    {
        DiagnosticsLog::Write(L"LoginSdkAdapter::Initialize failed: LoadSdkDll");
        initialized_ = false;
        return false;
    }

    const int initializeResult = igwInitialize_(SDOA_SDK_VERSION, appInfo_);
    if (initializeResult != SDOA_OK && initializeResult != SDOA_FALSE)
    {
        wchar_t message[256] = {};
        StringCchPrintfW(message, 256, L"LoginSdkAdapter::Initialize failed: igwInitialize result=%d", initializeResult);
        DiagnosticsLog::Write(message);
        Shutdown();
        return false;
    }
    {
        wchar_t message[256] = {};
        StringCchPrintfW(message, 256, L"LoginSdkAdapter::Initialize: igwInitialize result=%d", initializeResult);
        DiagnosticsLog::Write(message);
    }

    if (!igwGetModule_(__uuidof(ISDOADx11), reinterpret_cast<void**>(&dx11Sdk_)) || !dx11Sdk_)
    {
        DiagnosticsLog::Write(L"LoginSdkAdapter::Initialize failed: get ISDOADx11");
        Shutdown();
        return false;
    }
    DiagnosticsLog::Write(L"LoginSdkAdapter::Initialize: get ISDOADx11 ok");

    if (igwGetModule_(__uuidof(ISDOAApp4), reinterpret_cast<void**>(&app4Sdk_)) && app4Sdk_)
    {
        appSdk_ = app4Sdk_;
        DiagnosticsLog::Write(L"LoginSdkAdapter::Initialize: get ISDOAApp4 ok");
    }
    else if (!igwGetModule_(__uuidof(ISDOAApp), reinterpret_cast<void**>(&appSdk_)) || !appSdk_)
    {
        DiagnosticsLog::Write(L"LoginSdkAdapter::Initialize failed: get ISDOAApp/ISDOAApp4");
        Shutdown();
        return false;
    }
    else
    {
        DiagnosticsLog::Write(L"LoginSdkAdapter::Initialize: get ISDOAApp ok");
    }

    initialized_ = true;
    DiagnosticsLog::Write(L"LoginSdkAdapter::Initialize ok, DX11 initialize deferred");
    return true;
}

void LoginSdkAdapter::Shutdown()
{
    if (dx11Sdk_)
    {
        dx11Sdk_->Finalize();
    }

    ReleaseSdkInterfaces();

    if (igwTerminal_)
    {
        igwTerminal_();
    }

    if (sdkModule_)
    {
        FreeLibrary(sdkModule_);
    }

    if (originalCurrentDirectory_[0])
    {
        SetCurrentDirectoryW(originalCurrentDirectory_);
        originalCurrentDirectory_[0] = L'\0';
    }

    delete appInfo_;
    appInfo_ = nullptr;
    igwInitialize_ = nullptr;
    igwGetModule_ = nullptr;
    igwTerminal_ = nullptr;
    sdkModule_ = nullptr;
    visible_ = false;
    dx11Initialized_ = false;
    initialized_ = false;
    hostHwnd_ = nullptr;
    device_ = nullptr;
    swapChain_ = nullptr;
}

void LoginSdkAdapter::ShowLogin()
{
    if (!initialized_)
    {
        DiagnosticsLog::Write(L"LoginSdkAdapter::ShowLogin ignored: not initialized");
        return;
    }

    DiagnosticsLog::Write(L"LoginSdkAdapter::ShowLogin begin");
    if (!EnsureDx11Initialized())
    {
        DiagnosticsLog::Write(L"LoginSdkAdapter::ShowLogin failed: EnsureDx11Initialized");
        return;
    }

    visible_ = true;
    if (appSdk_)
    {
        appSdk_->SetScreenEnabled(true);
        appSdk_->SetFocus(true);
        if (app4Sdk_)
        {
            const int ownerResult = app4Sdk_->SetOwnerWindow(hostHwnd_);
            const int modeResult = app4Sdk_->SetLoginMode(1);
            const int closeResult = app4Sdk_->NotifyCloseCheckBox(&LoginSdkAdapter::NotifyCheckCallback);
            const int getResult = app4Sdk_->NotifyGetCheckBox(&LoginSdkAdapter::NotifyCheckCallback);
            const int serviceResult = app4Sdk_->NotifyServiceProtocolCheckBox(&LoginSdkAdapter::NotifyCheckCallback);
            const int protocolResult = app4Sdk_->NotifyProtocolCheckBox(&LoginSdkAdapter::NotifyCheckCallback);
            wchar_t message[512] = {};
            StringCchPrintfW(
                message,
                512,
                L"LoginSdkAdapter::ShowLogin ISDOAApp4 setup owner=%d mode=%d close=%d get=%d service=%d protocol=%d",
                ownerResult,
                modeResult,
                closeResult,
                getResult,
                serviceResult,
                protocolResult);
            DiagnosticsLog::Write(message);
        }

        const int showResult = appSdk_->ShowLoginDialog(&LoginSdkAdapter::LoginCallback, static_cast<int>(reinterpret_cast<intptr_t>(this)), 0);
        wchar_t message[256] = {};
        StringCchPrintfW(message, 256, L"LoginSdkAdapter::ShowLogin ShowLoginDialog result=%d", showResult);
        DiagnosticsLog::Write(message);
    }
    else
    {
        DiagnosticsLog::Write(L"LoginSdkAdapter::ShowLogin failed: appSdk is null");
    }
}

void LoginSdkAdapter::HideLogin()
{
    visible_ = false;
    if (appSdk_)
    {
        appSdk_->SetFocus(false);
        if (app4Sdk_)
        {
            app4Sdk_->SetLoginDialogState(2);
        }
    }
}

bool LoginSdkAdapter::IsVisible() const
{
    return visible_;
}

bool LoginSdkAdapter::IsInitialized() const
{
    return initialized_;
}

void LoginSdkAdapter::SetLoginSuccessCallback(std::function<void()> callback)
{
    loginSuccessCallback_ = std::move(callback);
}

void LoginSdkAdapter::Render()
{
    if (!initialized_ || !visible_ || !dx11Sdk_)
    {
        return;
    }

    dx11Sdk_->Render();
}

bool LoginSdkAdapter::EnsureDx11Initialized()
{
    if (dx11Initialized_)
    {
        return true;
    }

    if (!dx11Sdk_ || !device_ || !swapChain_)
    {
        DiagnosticsLog::Write(L"LoginSdkAdapter::EnsureDx11Initialized failed: missing dx11/device/swapChain");
        return false;
    }

    DiagnosticsLog::Write(L"LoginSdkAdapter::EnsureDx11Initialized: before ISDOADx11::Initialize");
    const HRESULT dxInitializeResult = dx11Sdk_->Initialize(device_, swapChain_, false);
    DiagnosticsLog::WriteHresult(L"LoginSdkAdapter::EnsureDx11Initialized: after ISDOADx11::Initialize", dxInitializeResult);
    if (FAILED(dxInitializeResult))
    {
        return false;
    }

    dx11Initialized_ = true;
    return true;
}

bool LoginSdkAdapter::ForwardWindowMessage(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT* result)
{
    if (!initialized_ || !visible_ || !dx11Initialized_ || !dx11Sdk_)
    {
        return false;
    }

    LRESULT sdkResult = 0;
    const HRESULT hr = dx11Sdk_->OnWindowProc(hwnd, message, wParam, lParam, &sdkResult);
    if (result)
    {
        *result = sdkResult;
    }

    if (visible_ && (message == WM_LBUTTONDOWN ||
        message == WM_LBUTTONUP ||
        message == WM_MOUSEMOVE ||
        message == WM_KEYDOWN ||
        message == WM_KEYUP ||
        message == WM_CHAR ||
        message == WM_IME_COMPOSITION))
    {
        wchar_t log[256] = {};
        StringCchPrintfW(
            log,
            256,
            L"LoginSdkAdapter::ForwardWindowMessage msg=0x%04X hr=0x%08X result=%ld",
            message,
            static_cast<unsigned int>(hr),
            static_cast<long>(sdkResult));
        DiagnosticsLog::Write(log);
    }

    return hr == SDOA_OK;
}

BOOL CALLBACK LoginSdkAdapter::LoginCallback(int errorCode, const LoginResult* loginResult, int userData, int reserved)
{
    (void)loginResult;
    (void)reserved;

    LoginSdkAdapter* self = reinterpret_cast<LoginSdkAdapter*>(userData);
    if (self && errorCode == SDOA_OK)
    {
        self->visible_ = false;
        if (self->loginSuccessCallback_)
        {
            self->loginSuccessCallback_();
        }
    }

    wchar_t message[256] = {};
    StringCchPrintfW(message, 256, L"LoginSdkAdapter::LoginCallback errorCode=%d reserved=%d", errorCode, reserved);
    DiagnosticsLog::Write(message);
    return TRUE;
}

BOOL CALLBACK LoginSdkAdapter::NotifyCheckCallback(int errorCode)
{
    (void)errorCode;
    return TRUE;
}

bool LoginSdkAdapter::LoadSdkDll()
{
    wchar_t exePath[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    wchar_t* lastSlash = wcsrchr(exePath, L'\\');
    if (lastSlash)
    {
        *lastSlash = L'\0';
    }

    const wchar_t* candidates[] = {
        L"%s\\sdo\\sdologinentry.dll",
        L"%s\\sdo\\sdologinentry32.dll",
        L"%s\\sdologinentry.dll"
    };

    wchar_t dllPath[MAX_PATH] = {};
    for (int index = 0; index < static_cast<int>(sizeof(candidates) / sizeof(candidates[0])); ++index)
    {
        if (candidates[index][0] == L'%' && candidates[index][1] == L's')
        {
            StringCchPrintfW(dllPath, MAX_PATH, candidates[index], exePath);
        }
        else
        {
            StringCchCopyW(dllPath, MAX_PATH, candidates[index]);
        }

        if (FileExists(dllPath))
        {
            wchar_t dllDirectory[MAX_PATH] = {};
            StringCchCopyW(dllDirectory, MAX_PATH, dllPath);
            wchar_t* dllLastSlash = wcsrchr(dllDirectory, L'\\');
            if (dllLastSlash)
            {
                *dllLastSlash = L'\0';
                wchar_t dependencyDirectory[MAX_PATH] = {};
                StringCchPrintfW(dependencyDirectory, MAX_PATH, L"%s\\sdologin", dllDirectory);
                SetCurrentDirectoryW(dllDirectory);
                if (GetFileAttributesW(dependencyDirectory) != INVALID_FILE_ATTRIBUTES)
                {
                    SetDllDirectoryW(dependencyDirectory);
                }
                else
                {
                    SetDllDirectoryW(dllDirectory);
                }
            }

            sdkModule_ = LoadLibraryW(dllPath);
            if (!sdkModule_)
            {
                DiagnosticsLog::WriteLastError(L"LoginSdkAdapter::LoadSdkDll LoadLibraryW failed");
            }
            else
            {
                wchar_t message[512] = {};
                StringCchPrintfW(message, 512, L"LoginSdkAdapter::LoadSdkDll loaded %s", dllPath);
                DiagnosticsLog::Write(message);
                wchar_t currentDirectory[MAX_PATH] = {};
                GetCurrentDirectoryW(MAX_PATH, currentDirectory);
                StringCchPrintfW(message, 512, L"LoginSdkAdapter::LoadSdkDll current directory %s", currentDirectory);
                DiagnosticsLog::Write(message);
            }
            break;
        }
    }

    if (!sdkModule_)
    {
        DiagnosticsLog::Write(L"LoginSdkAdapter::LoadSdkDll failed: no sdk module");
        return false;
    }

    igwInitialize_ = reinterpret_cast<LPigwInitialize>(GetProcAddress(sdkModule_, "igwInitialize"));
    igwGetModule_ = reinterpret_cast<LPigwGetModule>(GetProcAddress(sdkModule_, "igwGetModule"));
    igwTerminal_ = reinterpret_cast<LPigwTerminal>(GetProcAddress(sdkModule_, "igwTerminal"));

    const bool exportsReady = igwInitialize_ && igwGetModule_ && igwTerminal_;
    if (!exportsReady)
    {
        DiagnosticsLog::Write(L"LoginSdkAdapter::LoadSdkDll failed: missing exports");
    }
    return exportsReady;
}

void LoginSdkAdapter::ReleaseSdkInterfaces()
{
    if (app4Sdk_)
    {
        SafeRelease(app4Sdk_);
        appSdk_ = nullptr;
    }
    else
    {
        SafeRelease(appSdk_);
    }
    SafeRelease(dx11Sdk_);
}

void LoginSdkAdapter::BuildDefaultAppInfo()
{
    if (!appInfo_)
    {
        appInfo_ = new AppInfo();
    }

    appInfo_->cbSize = sizeof(AppInfo);
    appInfo_->nAppID = 344;
    appInfo_->pwcsAppName = L"\x6D4B\x8BD5";
    appInfo_->pwcsAppVer = L"1.0.0.0";
    appInfo_->nRenderType = SDOA_RENDERTYPE_D3D10;
    appInfo_->nMaxUser = 1;
    appInfo_->nAreaId = 1;
    appInfo_->nGroupId = 1;
}
