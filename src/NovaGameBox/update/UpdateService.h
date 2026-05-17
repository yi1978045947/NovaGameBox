#pragma once

#include "bridge/NativeBridge.h"

#include <string>

class UpdateService final
{
public:
    NativeResponse CheckForUpdates(const std::string& paramJson);
    NativeResponse StartUpdate(const std::string& paramJson);
};
