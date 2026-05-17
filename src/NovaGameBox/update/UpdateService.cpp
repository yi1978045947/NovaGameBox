#include "update/UpdateService.h"

NativeResponse UpdateService::CheckForUpdates(const std::string& paramJson)
{
    (void)paramJson;
    return NativeResponse::Ok("{\"hasUpdate\":false,\"version\":\"0.1.0\",\"channel\":\"dev\",\"message\":\"Update check completed.\"}");
}

NativeResponse UpdateService::StartUpdate(const std::string& paramJson)
{
    (void)paramJson;
    // TODO: Launch NovaGameBoxUpdater.exe to download patch, stage files, and replace binaries after exit.
    return NativeResponse::Ok("{\"started\":true,\"progress\":100,\"message\":\"No patch is required.\"}");
}
