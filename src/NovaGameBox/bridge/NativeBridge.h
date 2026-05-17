#pragma once

#include <functional>
#include <string>
#include <unordered_map>

struct NativeRequest
{
    std::string id;
    std::string cmd;
    std::string paramJson;
};

struct NativeResponse
{
    bool success = false;
    std::string payloadJson;

    static NativeResponse Ok(std::string payload);
    static NativeResponse Error(std::string message);
};

class NativeBridge final
{
public:
    using Handler = std::function<NativeResponse(const NativeRequest&)>;

    void Register(const std::string& command, Handler handler);
    NativeResponse Dispatch(const NativeRequest& request) const;
    void EmitEvent(const std::string& eventName, const std::string& payloadJson);

private:
    std::unordered_map<std::string, Handler> handlers_;
};
