#include "cef/CefAppImpl.h"

CefAppImpl::CefAppImpl()
{
    routerConfig_.js_query_function = "cefQuery";
    routerConfig_.js_cancel_function = "cefQueryCancel";
}

CefRefPtr<CefRenderProcessHandler> CefAppImpl::GetRenderProcessHandler()
{
    return this;
}

void CefAppImpl::OnWebKitInitialized()
{
    messageRouter_ = CefMessageRouterRendererSide::Create(routerConfig_);
}

void CefAppImpl::OnContextCreated(
    CefRefPtr<CefBrowser> browser,
    CefRefPtr<CefFrame> frame,
    CefRefPtr<CefV8Context> context)
{
    if (messageRouter_)
    {
        messageRouter_->OnContextCreated(browser, frame, context);
    }
}

void CefAppImpl::OnContextReleased(
    CefRefPtr<CefBrowser> browser,
    CefRefPtr<CefFrame> frame,
    CefRefPtr<CefV8Context> context)
{
    if (messageRouter_)
    {
        messageRouter_->OnContextReleased(browser, frame, context);
    }
}

bool CefAppImpl::OnProcessMessageReceived(
    CefRefPtr<CefBrowser> browser,
    CefRefPtr<CefFrame> frame,
    CefProcessId sourceProcess,
    CefRefPtr<CefProcessMessage> message)
{
    return messageRouter_ && messageRouter_->OnProcessMessageReceived(browser, frame, sourceProcess, message);
}
