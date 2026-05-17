#pragma once

#include <Windows.h>

class MainWindowDelegate
{
public:
    virtual ~MainWindowDelegate() = default;
    virtual void OnWindowCreated(HWND hwnd, int width, int height) = 0;
    virtual void OnWindowDestroy() = 0;
    virtual void OnRenderFrame() = 0;
    virtual LRESULT OnWindowMessage(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam, bool& handled) = 0;
};

class MainWindow final
{
public:
    void SetDelegate(MainWindowDelegate* delegate);
    bool Create(HINSTANCE instance, const wchar_t* title, int width, int height);
    void Show(int showCommand);
    void RequestFrame();
    HWND GetHwnd() const;

private:
    static LRESULT CALLBACK StaticWndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
    LRESULT WndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);

    MainWindowDelegate* delegate_ = nullptr;
    HWND hwnd_ = nullptr;
    int width_ = 0;
    int height_ = 0;
};
