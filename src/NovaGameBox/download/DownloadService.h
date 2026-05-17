#pragma once

#include "bridge/NativeBridge.h"

#include <string>

class DownloadService final
{
public:
    NativeResponse ListTasks(const std::string& paramJson);
    NativeResponse StartDownload(const std::string& paramJson);
    NativeResponse PauseDownload(const std::string& paramJson);
    NativeResponse ResumeDownload(const std::string& paramJson);
};
