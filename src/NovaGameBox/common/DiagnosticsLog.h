#pragma once

#include <Windows.h>

namespace DiagnosticsLog
{
void Write(const wchar_t* message);
void WriteHresult(const wchar_t* message, HRESULT hr);
void WriteLastError(const wchar_t* message);
}
