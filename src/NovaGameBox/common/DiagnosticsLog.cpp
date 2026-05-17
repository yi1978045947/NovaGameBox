#include "common/DiagnosticsLog.h"

#include <strsafe.h>

namespace
{
void GetLogPath(wchar_t* path, size_t pathCount)
{
    GetModuleFileNameW(nullptr, path, static_cast<DWORD>(pathCount));
    wchar_t* lastSlash = wcsrchr(path, L'\\');
    if (lastSlash)
    {
        *(lastSlash + 1) = L'\0';
    }
    StringCchCatW(path, pathCount, L"NovaGameBox.log");
}
}

namespace DiagnosticsLog
{
void Write(const wchar_t* message)
{
    if (!message)
    {
        return;
    }

    OutputDebugStringW(message);
    OutputDebugStringW(L"\n");

    wchar_t path[MAX_PATH] = {};
    GetLogPath(path, MAX_PATH);
    HANDLE file = CreateFileW(path, FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE)
    {
        return;
    }

    wchar_t line[1024] = {};
    SYSTEMTIME now = {};
    GetLocalTime(&now);
    StringCchPrintfW(
        line,
        1024,
        L"[%04u-%02u-%02u %02u:%02u:%02u] %s\r\n",
        now.wYear,
        now.wMonth,
        now.wDay,
        now.wHour,
        now.wMinute,
        now.wSecond,
        message);

    DWORD bytesWritten = 0;
    WriteFile(file, line, static_cast<DWORD>(wcslen(line) * sizeof(wchar_t)), &bytesWritten, nullptr);
    CloseHandle(file);
}

void WriteHresult(const wchar_t* message, HRESULT hr)
{
    wchar_t line[512] = {};
    StringCchPrintfW(line, 512, L"%s hr=0x%08X", message, static_cast<unsigned int>(hr));
    Write(line);
}

void WriteLastError(const wchar_t* message)
{
    wchar_t line[512] = {};
    StringCchPrintfW(line, 512, L"%s GetLastError=%lu", message, GetLastError());
    Write(line);
}
}
