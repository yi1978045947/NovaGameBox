#pragma once

#include "bridge/NativeBridge.h"

#include <string>

class GameService final
{
public:
    NativeResponse ScanInstalledGames(const std::string& paramJson);
    NativeResponse ListInstalledGames(const std::string& paramJson);
    NativeResponse AddLocalGame(const std::string& paramJson);
    NativeResponse LaunchGame(const std::string& paramJson);
    NativeResponse OpenInstallDirectory(const std::string& paramJson);
    NativeResponse UninstallGame(const std::string& paramJson);
    NativeResponse RemoveLocalGame(const std::string& paramJson);
    NativeResponse RepairGame(const std::string& paramJson);
};
