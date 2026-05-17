#pragma once

#include <Windows.h>
#include <D3D11.h>
#include <DXGI.h>

#include <functional>

#include "login/LoginSdkInterfaces.h"

class LoginSdkAdapter final
{
public:
    bool Initialize(HWND hostHwnd, ID3D11Device* device, IDXGISwapChain* swapChain);
    void Shutdown();

    void ShowLogin();
    void HideLogin();
    bool IsVisible() const;
    bool IsInitialized() const;
    void SetLoginSuccessCallback(std::function<void()> callback);

    void Render();
    bool ForwardWindowMessage(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT* result);

private:
    static BOOL CALLBACK LoginCallback(int errorCode, const LoginResult* loginResult, int userData, int reserved);
    static BOOL CALLBACK NotifyCheckCallback(int errorCode);
    bool LoadSdkDll();
    bool EnsureDx11Initialized();
    void ReleaseSdkInterfaces();
    void BuildDefaultAppInfo();

    HWND hostHwnd_ = nullptr;
    ID3D11Device* device_ = nullptr;
    IDXGISwapChain* swapChain_ = nullptr;
    HMODULE sdkModule_ = nullptr;
    ISDOADx11* dx11Sdk_ = nullptr;
    ISDOAApp* appSdk_ = nullptr;
    ISDOAApp4* app4Sdk_ = nullptr;
    LPigwInitialize igwInitialize_ = nullptr;
    LPigwGetModule igwGetModule_ = nullptr;
    LPigwTerminal igwTerminal_ = nullptr;
    AppInfo* appInfo_ = nullptr;
    std::function<void()> loginSuccessCallback_;
    wchar_t originalCurrentDirectory_[MAX_PATH] = {};
    bool initialized_ = false;
    bool dx11Initialized_ = false;
    bool visible_ = false;
};
