#include "bridge/NativeBridge.h"

#include <utility>

NativeResponse NativeResponse::Ok(std::string payload)
{
    NativeResponse response;
    response.success = true;
    response.payloadJson = std::move(payload);
    return response;
}

NativeResponse NativeResponse::Error(std::string message)
{
    NativeResponse response;
    response.success = false;
    response.payloadJson = "{\"message\":\"" + std::move(message) + "\"}";
    return response;
}

void NativeBridge::Register(const std::string& command, Handler handler)
{
    handlers_[command] = std::move(handler);
}

NativeResponse NativeBridge::Dispatch(const NativeRequest& request) const
{
    const auto it = handlers_.find(request.cmd);
    if (it == handlers_.end())
    {
        return NativeResponse::Error("unknown native command");
    }

    return it->second(request);
}

void NativeBridge::EmitEvent(const std::string& eventName, const std::string& payloadJson)
{
    (void)eventName;
    (void)payloadJson;
    // TODO: Send event to CEF renderer: native.__emit(eventName, payload).
}
