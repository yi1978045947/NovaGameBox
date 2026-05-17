#include "cef/CefClientImpl.h"

#include "include/cef_parser.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <string>
#include <vector>
#include <winhttp.h>
#include <windows.h>

namespace
{
class ScopedWinHttpHandle
{
public:
    explicit ScopedWinHttpHandle(HINTERNET handle = nullptr)
        : handle_(handle)
    {
    }

    ~ScopedWinHttpHandle()
    {
        if (handle_)
        {
            WinHttpCloseHandle(handle_);
        }
    }

    HINTERNET Get() const
    {
        return handle_;
    }

private:
    HINTERNET handle_ = nullptr;
};

std::wstring Utf8ToWide(const std::string& value)
{
    if (value.empty())
    {
        return {};
    }

    const int required = MultiByteToWideChar(CP_UTF8, 0, value.c_str(), -1, nullptr, 0);
    if (required <= 0)
    {
        return {};
    }

    std::wstring result(static_cast<size_t>(required - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, value.c_str(), -1, &result[0], required);
    return result;
}

std::string WideToUtf8(const std::wstring& value)
{
    if (value.empty())
    {
        return {};
    }

    const int required = WideCharToMultiByte(CP_UTF8, 0, value.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (required <= 0)
    {
        return {};
    }

    std::string result(static_cast<size_t>(required - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, value.c_str(), -1, &result[0], required, nullptr, nullptr);
    return result;
}

std::string ToLowerAscii(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return value;
}

std::string CefPartToString(const cef_string_t& value)
{
    return CefString(&value).ToString();
}

bool IsTrustedMapleStoryHost(const std::string& host)
{
    const std::string normalizedHost = ToLowerAscii(host);
    return normalizedHost == "mxd.web.sdo.com" || normalizedHost == "mxdact.web.sdo.com";
}

bool IsTrustedMapleStoryDocumentUrl(const std::string& url)
{
    CefURLParts parts;
    if (!CefParseURL(url, parts))
    {
        return false;
    }

    const std::string scheme = ToLowerAscii(CefPartToString(parts.scheme));
    return scheme == "https" && IsTrustedMapleStoryHost(CefPartToString(parts.host));
}

std::string HtmlEscape(const std::string& value)
{
    std::string escaped;
    escaped.reserve(value.size());
    for (char ch : value)
    {
        switch (ch)
        {
        case '&':
            escaped += "&amp;";
            break;
        case '<':
            escaped += "&lt;";
            break;
        case '>':
            escaped += "&gt;";
            break;
        case '"':
            escaped += "&quot;";
            break;
        default:
            escaped += ch;
            break;
        }
    }
    return escaped;
}

std::string JavaScriptStringEscape(const std::string& value)
{
    std::string escaped;
    escaped.reserve(value.size());
    for (char ch : value)
    {
        switch (ch)
        {
        case '\\':
            escaped += "\\\\";
            break;
        case '"':
            escaped += "\\\"";
            break;
        case '\n':
            escaped += "\\n";
            break;
        case '\r':
            escaped += "\\r";
            break;
        case '\t':
            escaped += "\\t";
            break;
        default:
            escaped += ch;
            break;
        }
    }

    return escaped;
}

std::string BuildFrameErrorPage(const std::string& url, const std::string& detail)
{
    return "<!doctype html><html><head><meta charset=\"utf-8\">"
           "<style>body{margin:0;background:#090d13;color:#d7e1ef;font-family:Microsoft YaHei,Arial,sans-serif;}"
           ".box{padding:48px}.tag{color:#f6b44b;font-size:13px}.title{font-size:24px;margin:12px 0}"
           ".url{background:#111824;border:1px solid #253247;border-radius:8px;padding:12px;color:#91a6c1;word-break:break-all}"
           ".detail{margin-top:14px;color:#aeb8c6}</style></head><body><div class=\"box\">"
           "<div class=\"tag\">NovaGameBox</div><div class=\"title\">页面加载失败</div><div class=\"url\">"
        + HtmlEscape(url) + "</div><div class=\"detail\">" + HtmlEscape(detail)
        + "</div></div></body></html>";
}

bool FetchTrustedDocument(
    const std::string& url,
    std::string& body,
    std::string& contentType,
    int& statusCode,
    std::string& statusText)
{
    const std::wstring wideUrl = Utf8ToWide(url);
    if (wideUrl.empty())
    {
        statusText = "Invalid URL";
        return false;
    }

    URL_COMPONENTS parts = {};
    parts.dwStructSize = sizeof(parts);
    parts.dwSchemeLength = static_cast<DWORD>(-1);
    parts.dwHostNameLength = static_cast<DWORD>(-1);
    parts.dwUrlPathLength = static_cast<DWORD>(-1);
    parts.dwExtraInfoLength = static_cast<DWORD>(-1);
    if (!WinHttpCrackUrl(wideUrl.c_str(), 0, 0, &parts))
    {
        statusText = "Unable to parse URL";
        return false;
    }

    std::wstring host(parts.lpszHostName, parts.dwHostNameLength);
    std::wstring path(parts.lpszUrlPath, parts.dwUrlPathLength);
    path.append(parts.lpszExtraInfo, parts.dwExtraInfoLength);
    if (path.empty())
    {
        path = L"/";
    }

    ScopedWinHttpHandle session(WinHttpOpen(
        L"NovaGameBox/0.1",
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS,
        0));
    if (!session.Get())
    {
        statusText = "Unable to open HTTP session";
        return false;
    }

    WinHttpSetTimeouts(session.Get(), 5000, 5000, 10000, 10000);

    ScopedWinHttpHandle connection(WinHttpConnect(session.Get(), host.c_str(), parts.nPort, 0));
    if (!connection.Get())
    {
        statusText = "Unable to connect to host";
        return false;
    }

    const DWORD flags = parts.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0;
    ScopedWinHttpHandle request(WinHttpOpenRequest(
        connection.Get(),
        L"GET",
        path.c_str(),
        nullptr,
        WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES,
        flags));
    if (!request.Get())
    {
        statusText = "Unable to open HTTP request";
        return false;
    }

    const wchar_t headers[] = L"Accept-Encoding: identity\r\n";
    if (!WinHttpSendRequest(
            request.Get(),
            headers,
            static_cast<DWORD>(-1),
            WINHTTP_NO_REQUEST_DATA,
            0,
            0,
            0)
        || !WinHttpReceiveResponse(request.Get(), nullptr))
    {
        statusText = "Unable to receive HTTP response";
        return false;
    }

    DWORD status = 0;
    DWORD statusSize = sizeof(status);
    if (WinHttpQueryHeaders(
            request.Get(),
            WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX,
            &status,
            &statusSize,
            WINHTTP_NO_HEADER_INDEX))
    {
        statusCode = static_cast<int>(status);
    }
    else
    {
        statusCode = 200;
    }

    DWORD contentTypeSize = 0;
    WinHttpQueryHeaders(
        request.Get(),
        WINHTTP_QUERY_CONTENT_TYPE,
        WINHTTP_HEADER_NAME_BY_INDEX,
        WINHTTP_NO_OUTPUT_BUFFER,
        &contentTypeSize,
        WINHTTP_NO_HEADER_INDEX);
    if (GetLastError() == ERROR_INSUFFICIENT_BUFFER && contentTypeSize > 0)
    {
        std::wstring wideContentType(contentTypeSize / sizeof(wchar_t), L'\0');
        if (WinHttpQueryHeaders(
                request.Get(),
                WINHTTP_QUERY_CONTENT_TYPE,
                WINHTTP_HEADER_NAME_BY_INDEX,
                &wideContentType[0],
                &contentTypeSize,
                WINHTTP_NO_HEADER_INDEX))
        {
            if (!wideContentType.empty() && wideContentType.back() == L'\0')
            {
                wideContentType.pop_back();
            }
            contentType = WideToUtf8(wideContentType);
        }
    }
    if (contentType.empty())
    {
        contentType = "text/html; charset=utf-8";
    }

    std::vector<char> buffer;
    for (;;)
    {
        DWORD available = 0;
        if (!WinHttpQueryDataAvailable(request.Get(), &available))
        {
            statusText = "Unable to read response body";
            return false;
        }
        if (available == 0)
        {
            break;
        }

        const size_t offset = buffer.size();
        buffer.resize(offset + available);
        DWORD downloaded = 0;
        if (!WinHttpReadData(request.Get(), buffer.data() + offset, available, &downloaded))
        {
            statusText = "Unable to read response body";
            return false;
        }
        buffer.resize(offset + downloaded);
    }

    body.assign(buffer.begin(), buffer.end());
    statusText = "OK";
    return true;
}

class TrustedFrameResourceHandler final : public CefResourceHandler
{
public:
    TrustedFrameResourceHandler() = default;

    bool Open(CefRefPtr<CefRequest> request, bool& handleRequest, CefRefPtr<CefCallback> callback) override
    {
        (void)callback;
        handleRequest = true;

        const std::string url = request ? request->GetURL().ToString() : std::string();
        if (!FetchTrustedDocument(url, body_, contentType_, statusCode_, statusText_))
        {
            statusCode_ = 502;
            contentType_ = "text/html; charset=utf-8";
            body_ = BuildFrameErrorPage(url, statusText_);
        }

        offset_ = 0;
        return true;
    }

    void GetResponseHeaders(CefRefPtr<CefResponse> response, int64& responseLength, CefString& redirectUrl) override
    {
        (void)redirectUrl;
        responseLength = static_cast<int64>(body_.size());
        if (!response)
        {
            return;
        }

        response->SetStatus(statusCode_);
        response->SetStatusText(statusText_);
        response->SetMimeType(contentType_);

        CefResponse::HeaderMap headers;
        headers.insert(std::make_pair("Content-Type", contentType_));
        headers.insert(std::make_pair("Cache-Control", "no-store"));
        response->SetHeaderMap(headers);
    }

    bool Read(void* dataOut, int bytesToRead, int& bytesRead, CefRefPtr<CefResourceReadCallback> callback) override
    {
        (void)callback;
        bytesRead = 0;
        if (!dataOut || bytesToRead <= 0 || offset_ >= body_.size())
        {
            return false;
        }

        const size_t remaining = body_.size() - offset_;
        const size_t copySize = std::min(remaining, static_cast<size_t>(bytesToRead));
        std::memcpy(dataOut, body_.data() + offset_, copySize);
        offset_ += copySize;
        bytesRead = static_cast<int>(copySize);
        return true;
    }

    void Cancel() override
    {
        body_.clear();
        offset_ = 0;
    }

private:
    std::string body_;
    std::string contentType_ = "text/html; charset=utf-8";
    std::string statusText_ = "OK";
    int statusCode_ = 200;
    size_t offset_ = 0;

    IMPLEMENT_REFCOUNTING(TrustedFrameResourceHandler);
    DISALLOW_COPY_AND_ASSIGN(TrustedFrameResourceHandler);
};

std::string ExtractJsonString(const std::string& json, const std::string& key)
{
    const std::string marker = "\"" + key + "\"";
    const size_t keyPos = json.find(marker);
    if (keyPos == std::string::npos)
    {
        return {};
    }

    const size_t colon = json.find(':', keyPos + marker.size());
    if (colon == std::string::npos)
    {
        return {};
    }

    const size_t firstQuote = json.find('"', colon + 1);
    if (firstQuote == std::string::npos)
    {
        return {};
    }

    const size_t secondQuote = json.find('"', firstQuote + 1);
    if (secondQuote == std::string::npos)
    {
        return {};
    }

    return json.substr(firstQuote + 1, secondQuote - firstQuote - 1);
}

std::string ExtractParamJson(const std::string& json)
{
    const std::string marker = "\"param\"";
    const size_t keyPos = json.find(marker);
    if (keyPos == std::string::npos)
    {
        return "{}";
    }

    const size_t colon = json.find(':', keyPos + marker.size());
    if (colon == std::string::npos)
    {
        return "{}";
    }

    const size_t start = json.find_first_not_of(" \t\r\n", colon + 1);
    if (start == std::string::npos)
    {
        return "{}";
    }

    if (json[start] != '{')
    {
        return "{}";
    }

    int depth = 0;
    for (size_t i = start; i < json.size(); ++i)
    {
        if (json[i] == '{')
        {
            ++depth;
        }
        else if (json[i] == '}')
        {
            --depth;
            if (depth == 0)
            {
                return json.substr(start, i - start + 1);
            }
        }
    }

    return "{}";
}
}

CefClientImpl::CefClientImpl(NativeBridge* bridge)
    : bridge_(bridge)
{
    CefMessageRouterConfig config;
    config.js_query_function = "cefQuery";
    config.js_cancel_function = "cefQueryCancel";
    messageRouter_ = CefMessageRouterBrowserSide::Create(config);
    messageRouter_->AddHandler(this, false);
}

CefRefPtr<CefLifeSpanHandler> CefClientImpl::GetLifeSpanHandler()
{
    return this;
}

CefRefPtr<CefLoadHandler> CefClientImpl::GetLoadHandler()
{
    return this;
}

CefRefPtr<CefRequestHandler> CefClientImpl::GetRequestHandler()
{
    return this;
}

CefRefPtr<CefRenderHandler> CefClientImpl::GetRenderHandler()
{
    return this;
}

CefRefPtr<CefResourceRequestHandler> CefClientImpl::GetResourceRequestHandler(
    CefRefPtr<CefBrowser> browser,
    CefRefPtr<CefFrame> frame,
    CefRefPtr<CefRequest> request,
    bool is_navigation,
    bool is_download,
    const CefString& request_initiator,
    bool& disable_default_handling)
{
    (void)browser;
    (void)frame;
    (void)request_initiator;
    disable_default_handling = false;

    if (!is_navigation || is_download || !request)
    {
        return nullptr;
    }

    return IsTrustedMapleStoryDocumentUrl(request->GetURL().ToString()) ? this : nullptr;
}

CefRefPtr<CefResourceHandler> CefClientImpl::GetResourceHandler(
    CefRefPtr<CefBrowser> browser,
    CefRefPtr<CefFrame> frame,
    CefRefPtr<CefRequest> request)
{
    (void)browser;
    (void)frame;
    if (!request)
    {
        return nullptr;
    }

    const CefRequest::ResourceType resourceType = request->GetResourceType();
    if ((resourceType == RT_MAIN_FRAME || resourceType == RT_SUB_FRAME)
        && IsTrustedMapleStoryDocumentUrl(request->GetURL().ToString()))
    {
        return new TrustedFrameResourceHandler();
    }

    return nullptr;
}

bool CefClientImpl::OnProcessMessageReceived(
    CefRefPtr<CefBrowser> browser,
    CefRefPtr<CefFrame> frame,
    CefProcessId sourceProcess,
    CefRefPtr<CefProcessMessage> message)
{
    return messageRouter_ && messageRouter_->OnProcessMessageReceived(browser, frame, sourceProcess, message);
}

bool CefClientImpl::OnBeforePopup(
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
    bool* no_javascript_access)
{
    (void)frame;
    (void)target_frame_name;
    (void)target_disposition;
    (void)user_gesture;
    (void)popupFeatures;
    (void)windowInfo;
    (void)client;
    (void)settings;
    (void)extra_info;
    if (no_javascript_access)
    {
        *no_javascript_access = true;
    }

    const std::string popupUrl = target_url.ToString();
    if (!browser || popupUrl.empty() || ToLowerAscii(popupUrl).find("javascript:") == 0)
    {
        return true;
    }

    CefRefPtr<CefFrame> mainFrame = browser->GetMainFrame();
    if (mainFrame)
    {
        const std::string script = "window.NovaGameBox && window.NovaGameBox.openReferenceChild"
            " && window.NovaGameBox.openReferenceChild(\"" + JavaScriptStringEscape(popupUrl) + "\", \"链接窗口\");";
        mainFrame->ExecuteJavaScript(script, mainFrame->GetURL(), 0);
    }

    return true;
}

void CefClientImpl::OnAfterCreated(CefRefPtr<CefBrowser> browser)
{
    browser_ = browser;
    if (browser_)
    {
        browser_->GetHost()->WasResized();
        browser_->GetHost()->Invalidate(PET_VIEW);
    }
}

void CefClientImpl::OnBeforeClose(CefRefPtr<CefBrowser> browser)
{
    if (browser_ && browser_->IsSame(browser))
    {
        browser_ = nullptr;
    }
}

void CefClientImpl::OnLoadEnd(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, int httpStatusCode)
{
    (void)httpStatusCode;
    if (frame && frame->IsMain())
    {
        frame->ExecuteJavaScript(
            "window.nativeReady = true;",
            frame->GetURL(),
            0);
        if (browser)
        {
            browser->GetHost()->Invalidate(PET_VIEW);
        }
    }
}

void CefClientImpl::GetViewRect(CefRefPtr<CefBrowser> browser, CefRect& rect)
{
    (void)browser;
    rect = CefRect(0, 0, std::max(1, width_), std::max(1, height_));
}

void CefClientImpl::OnPaint(
    CefRefPtr<CefBrowser> browser,
    PaintElementType type,
    const RectList& dirtyRects,
    const void* buffer,
    int width,
    int height)
{
    (void)browser;
    (void)dirtyRects;

    if (type != PET_VIEW || !buffer || width <= 0 || height <= 0)
    {
        return;
    }

    const size_t frameSize = static_cast<size_t>(width) * static_cast<size_t>(height) * 4;
    std::lock_guard<std::mutex> lock(frameMutex_);
    latestFrame_.resize(frameSize);
    std::memcpy(latestFrame_.data(), buffer, frameSize);
    latestFrameWidth_ = width;
    latestFrameHeight_ = height;
    hasFrame_ = true;
}

bool CefClientImpl::OnQuery(
    CefRefPtr<CefBrowser> browser,
    CefRefPtr<CefFrame> frame,
    int64 queryId,
    const CefString& request,
    bool persistent,
    CefRefPtr<Callback> callback)
{
    (void)browser;
    (void)frame;
    (void)queryId;
    (void)persistent;

    if (!bridge_)
    {
        callback->Failure(-1, "native bridge is not available");
        return true;
    }

    const NativeRequest nativeRequest = ParseRequest(request.ToString());
    std::string trace = "NovaGameBox NativeBridge command: " + nativeRequest.cmd + "\n";
    OutputDebugStringA(trace.c_str());
    const NativeResponse response = bridge_->Dispatch(nativeRequest);
    if (response.success)
    {
        callback->Success(response.payloadJson);
    }
    else
    {
        callback->Failure(-2, response.payloadJson);
    }

    return true;
}

void CefClientImpl::OnQueryCanceled(
    CefRefPtr<CefBrowser> browser,
    CefRefPtr<CefFrame> frame,
    int64 queryId)
{
    (void)browser;
    (void)frame;
    (void)queryId;
}

CefRefPtr<CefBrowser> CefClientImpl::GetBrowser() const
{
    return browser_;
}

void CefClientImpl::SetSize(int width, int height)
{
    width_ = width;
    height_ = height;
    if (browser_)
    {
        browser_->GetHost()->WasResized();
        browser_->GetHost()->Invalidate(PET_VIEW);
    }
}

void CefClientImpl::ShutdownRouter()
{
    if (messageRouter_)
    {
        messageRouter_->RemoveHandler(this);
        messageRouter_ = nullptr;
    }
}

bool CefClientImpl::CopyLatestFrame(std::vector<unsigned char>& pixels, int& width, int& height)
{
    std::lock_guard<std::mutex> lock(frameMutex_);
    if (!hasFrame_ || latestFrame_.empty())
    {
        return false;
    }

    pixels = latestFrame_;
    width = latestFrameWidth_;
    height = latestFrameHeight_;
    return true;
}

NativeRequest CefClientImpl::ParseRequest(const std::string& request) const
{
    NativeRequest nativeRequest;
    nativeRequest.id = ExtractJsonString(request, "id");
    nativeRequest.cmd = ExtractJsonString(request, "cmd");
    nativeRequest.paramJson = ExtractParamJson(request);
    return nativeRequest;
}
