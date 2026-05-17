#include "window/MainWindow.h"

#include "resource.h"

#include <algorithm>

void MainWindow::SetDelegate(MainWindowDelegate* delegate)
{
    delegate_ = delegate;
}

bool MainWindow::Create(HINSTANCE instance, const wchar_t* title, int width, int height)
{
    width_ = width;
    height_ = height;

    WNDCLASSEX wc = {};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = MainWindow::StaticWndProc;
    wc.hInstance = instance;
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(IDI_NOVAGAMEBOX));
    wc.hIconSm = LoadIconW(instance, MAKEINTRESOURCEW(IDI_SMALL));
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszClassName = L"NovaGameBox.MainWindow";

    RegisterClassEx(&wc);

    RECT workArea = {};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0);
    const int requestedWidth = width_;
    const int requestedHeight = height_;
    const int workWidth = std::max(1, static_cast<int>(workArea.right - workArea.left));
    const int workHeight = std::max(1, static_cast<int>(workArea.bottom - workArea.top));
    const int windowWidth = std::min(requestedWidth, std::max(1, workWidth - 32));
    const int windowHeight = std::min(requestedHeight, std::max(1, workHeight - 32));
    width_ = windowWidth;
    height_ = windowHeight;

    const int x = workArea.left + ((workArea.right - workArea.left) - windowWidth) / 2;
    const int y = workArea.top + ((workArea.bottom - workArea.top) - windowHeight) / 2;

    hwnd_ = CreateWindowEx(
        WS_EX_APPWINDOW,
        wc.lpszClassName,
        title,
        WS_POPUP | WS_MINIMIZEBOX,
        x,
        y,
        windowWidth,
        windowHeight,
        nullptr,
        nullptr,
        instance,
        this);

    if (!hwnd_)
    {
        return false;
    }

    if (delegate_)
    {
        delegate_->OnWindowCreated(hwnd_, width_, height_);
    }

    return true;
}

void MainWindow::Show(int showCommand)
{
    ShowWindow(hwnd_, showCommand);
    UpdateWindow(hwnd_);
}

void MainWindow::RequestFrame()
{
    if (delegate_)
    {
        delegate_->OnRenderFrame();
    }
}

HWND MainWindow::GetHwnd() const
{
    return hwnd_;
}

LRESULT CALLBACK MainWindow::StaticWndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    MainWindow* window = nullptr;
    if (message == WM_NCCREATE)
    {
        auto createStruct = reinterpret_cast<CREATESTRUCT*>(lParam);
        window = reinterpret_cast<MainWindow*>(createStruct->lpCreateParams);
        SetWindowLongPtr(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(window));
    }
    else
    {
        window = reinterpret_cast<MainWindow*>(GetWindowLongPtr(hwnd, GWLP_USERDATA));
    }

    if (window)
    {
        return window->WndProc(hwnd, message, wParam, lParam);
    }

    return DefWindowProc(hwnd, message, wParam, lParam);
}

LRESULT MainWindow::WndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (delegate_)
    {
        bool handled = false;
        const LRESULT result = delegate_->OnWindowMessage(hwnd, message, wParam, lParam, handled);
        if (handled)
        {
            return result;
        }
    }

    switch (message)
    {
    case WM_DESTROY:
        if (delegate_)
        {
            delegate_->OnWindowDestroy();
        }
        return 0;
    default:
        return DefWindowProc(hwnd, message, wParam, lParam);
    }
}
