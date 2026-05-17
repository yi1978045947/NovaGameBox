#pragma once

#include "include/cef_app.h"
#include "include/wrapper/cef_message_router.h"

class CefAppImpl final
    : public CefApp
    , public CefRenderProcessHandler
{
public:
    CefAppImpl();

    CefRefPtr<CefRenderProcessHandler> GetRenderProcessHandler() override;

    void OnWebKitInitialized() override;
    void OnContextCreated(
        CefRefPtr<CefBrowser> browser,
        CefRefPtr<CefFrame> frame,
        CefRefPtr<CefV8Context> context) override;
    void OnContextReleased(
        CefRefPtr<CefBrowser> browser,
        CefRefPtr<CefFrame> frame,
        CefRefPtr<CefV8Context> context) override;
    bool OnProcessMessageReceived(
        CefRefPtr<CefBrowser> browser,
        CefRefPtr<CefFrame> frame,
        CefProcessId sourceProcess,
        CefRefPtr<CefProcessMessage> message) override;

private:
    CefMessageRouterConfig routerConfig_;
    CefRefPtr<CefMessageRouterRendererSide> messageRouter_;

    IMPLEMENT_REFCOUNTING(CefAppImpl);
    DISALLOW_COPY_AND_ASSIGN(CefAppImpl);
};
