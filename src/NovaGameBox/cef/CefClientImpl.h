#pragma once

#include "bridge/NativeBridge.h"

#include "include/cef_client.h"
#include "include/cef_request_handler.h"
#include "include/cef_resource_request_handler.h"
#include "include/wrapper/cef_message_router.h"

#include <mutex>
#include <vector>

class CefClientImpl final
    : public CefClient
    , public CefLifeSpanHandler
    , public CefLoadHandler
    , public CefRequestHandler
    , public CefResourceRequestHandler
    , public CefRenderHandler
    , public CefMessageRouterBrowserSide::Handler
{
public:
    explicit CefClientImpl(NativeBridge* bridge);

    CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override;
    CefRefPtr<CefLoadHandler> GetLoadHandler() override;
    CefRefPtr<CefRequestHandler> GetRequestHandler() override;
    CefRefPtr<CefRenderHandler> GetRenderHandler() override;
    CefRefPtr<CefResourceRequestHandler> GetResourceRequestHandler(
        CefRefPtr<CefBrowser> browser,
        CefRefPtr<CefFrame> frame,
        CefRefPtr<CefRequest> request,
        bool is_navigation,
        bool is_download,
        const CefString& request_initiator,
        bool& disable_default_handling) override;
    CefRefPtr<CefResourceHandler> GetResourceHandler(
        CefRefPtr<CefBrowser> browser,
        CefRefPtr<CefFrame> frame,
        CefRefPtr<CefRequest> request) override;
    bool OnProcessMessageReceived(
        CefRefPtr<CefBrowser> browser,
        CefRefPtr<CefFrame> frame,
        CefProcessId sourceProcess,
        CefRefPtr<CefProcessMessage> message) override;

    bool OnBeforePopup(
        CefRefPtr<CefBrowser> browser,
        CefRefPtr<CefFrame> frame,
        const CefString& target_url,
        const CefString& target_frame_name,
        CefLifeSpanHandler::WindowOpenDisposition target_disposition,
        bool user_gesture,
        const CefPopupFeatures& popupFeatures,
        CefWindowInfo& windowInfo,
        CefRefPtr<CefClient>& client,
        CefBrowserSettings& settings,
        CefRefPtr<CefDictionaryValue>& extra_info,
        bool* no_javascript_access) override;
    void OnAfterCreated(CefRefPtr<CefBrowser> browser) override;
    void OnBeforeClose(CefRefPtr<CefBrowser> browser) override;
    void OnLoadEnd(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, int httpStatusCode) override;

    void GetViewRect(CefRefPtr<CefBrowser> browser, CefRect& rect) override;
    void OnPaint(
        CefRefPtr<CefBrowser> browser,
        PaintElementType type,
        const RectList& dirtyRects,
        const void* buffer,
        int width,
        int height) override;

    bool OnQuery(
        CefRefPtr<CefBrowser> browser,
        CefRefPtr<CefFrame> frame,
        int64 queryId,
        const CefString& request,
        bool persistent,
        CefRefPtr<Callback> callback) override;
    void OnQueryCanceled(
        CefRefPtr<CefBrowser> browser,
        CefRefPtr<CefFrame> frame,
        int64 queryId) override;

    CefRefPtr<CefBrowser> GetBrowser() const;
    void SetSize(int width, int height);
    void ShutdownRouter();
    bool CopyLatestFrame(std::vector<unsigned char>& pixels, int& width, int& height);

private:
    NativeRequest ParseRequest(const std::string& request) const;

    NativeBridge* bridge_ = nullptr;
    CefRefPtr<CefBrowser> browser_;
    CefRefPtr<CefMessageRouterBrowserSide> messageRouter_;
    int width_ = 1600;
    int height_ = 900;
    std::mutex frameMutex_;
    std::vector<unsigned char> latestFrame_;
    int latestFrameWidth_ = 0;
    int latestFrameHeight_ = 0;
    bool hasFrame_ = false;

    IMPLEMENT_REFCOUNTING(CefClientImpl);
    DISALLOW_COPY_AND_ASSIGN(CefClientImpl);
};
