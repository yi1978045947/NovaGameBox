#include "download/DownloadService.h"

NativeResponse DownloadService::ListTasks(const std::string& paramJson)
{
    (void)paramJson;
    return NativeResponse::Ok("{\"tasks\":[]}");
}

NativeResponse DownloadService::StartDownload(const std::string& paramJson)
{
    (void)paramJson;
    // TODO: Create a real download task, persist it, and let NovaGameBoxUpdater or a download worker handle transfer.
    return NativeResponse::Ok("{\"task\":{\"id\":\"mxd-default\",\"gameId\":\"mxd\",\"name\":\"MapleStory\",\"state\":\"queued\",\"progress\":0,\"sizeText\":\"33.9GB\"}}");
}

NativeResponse DownloadService::PauseDownload(const std::string& paramJson)
{
    (void)paramJson;
    return NativeResponse::Ok("{\"paused\":true}");
}

NativeResponse DownloadService::ResumeDownload(const std::string& paramJson)
{
    (void)paramJson;
    return NativeResponse::Ok("{\"resumed\":true}");
}
