#include "HttpJson.h"

#include <windows.h>
#include <winhttp.h>

#include <vector>

namespace httpjson {
namespace {

class Handle {
public:
    explicit Handle(HINTERNET handle = nullptr) : handle_(handle) {}
    ~Handle() {
        if (handle_ != nullptr) WinHttpCloseHandle(handle_);
    }
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;

    HINTERNET get() const { return handle_; }
    bool valid() const { return handle_ != nullptr; }

private:
    HINTERNET handle_;
};

HINTERNET Session() {
    struct SessionHolder {
        HINTERNET handle;
        SessionHolder()
            : handle(WinHttpOpen(L"TRTCEffectDemo/1.0 (Windows)",
                                 WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME,
                                 WINHTTP_NO_PROXY_BYPASS, 0)) {}
        ~SessionHolder() {
            if (handle != nullptr) WinHttpCloseHandle(handle);
        }
    };
    static SessionHolder holder;
    return holder.handle;
}

std::wstring LastError(const wchar_t* what) {
    return std::wstring(what) + L"（WinHTTP error " + std::to_wstring(::GetLastError()) + L"）";
}

}  // namespace

bool GetBinary(const std::wstring& url, std::string* bytes, std::wstring* error) {
    if (bytes == nullptr) return false;
    bytes->clear();
    if (error) error->clear();

    HINTERNET session = Session();
    if (session == nullptr) {
        if (error) *error = LastError(L"WinHttpOpen 失败");
        return false;
    }

    std::vector<wchar_t> buffer(url.begin(), url.end());
    buffer.push_back(L'\0');

    URL_COMPONENTS parts;
    ZeroMemory(&parts, sizeof(parts));
    parts.dwStructSize = sizeof(parts);
    parts.dwSchemeLength = static_cast<DWORD>(-1);
    parts.dwHostNameLength = static_cast<DWORD>(-1);
    parts.dwUrlPathLength = static_cast<DWORD>(-1);
    parts.dwExtraInfoLength = static_cast<DWORD>(-1);
    if (!WinHttpCrackUrl(buffer.data(), static_cast<DWORD>(url.size()), 0, &parts)) {
        if (error) *error = LastError(L"URL 解析失败");
        return false;
    }

    const std::wstring host(parts.lpszHostName, parts.dwHostNameLength);
    std::wstring path(parts.lpszUrlPath, parts.dwUrlPathLength);
    if (parts.dwExtraInfoLength > 0 && parts.lpszExtraInfo != nullptr) {
        path.append(parts.lpszExtraInfo, parts.dwExtraInfoLength);
    }
    if (path.empty()) path = L"/";

    const bool secure = parts.nScheme == INTERNET_SCHEME_HTTPS;
    const INTERNET_PORT port = parts.nPort != 0
                                   ? parts.nPort
                                   : (secure ? INTERNET_DEFAULT_HTTPS_PORT
                                             : INTERNET_DEFAULT_HTTP_PORT);

    Handle connection(WinHttpConnect(session, host.c_str(), port, 0));
    if (!connection.valid()) {
        if (error) *error = LastError(L"WinHttpConnect 失败");
        return false;
    }
    Handle request(WinHttpOpenRequest(connection.get(), L"GET", path.c_str(), nullptr,
                                      WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                      secure ? WINHTTP_FLAG_SECURE : 0));
    if (!request.valid()) {
        if (error) *error = LastError(L"WinHttpOpenRequest 失败");
        return false;
    }

    const int timeout = 8000;
    WinHttpSetTimeouts(request.get(), timeout, timeout, timeout, timeout);

    if (!WinHttpSendRequest(request.get(), WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                            WINHTTP_NO_REQUEST_DATA, 0, 0, 0)) {
        if (error) *error = LastError(L"WinHttpSendRequest 失败");
        return false;
    }
    if (!WinHttpReceiveResponse(request.get(), nullptr)) {
        if (error) *error = LastError(L"WinHttpReceiveResponse 失败");
        return false;
    }

    DWORD status = 0;
    DWORD statusSize = sizeof(status);
    if (!WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                             WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize,
                             WINHTTP_NO_HEADER_INDEX)) {
        if (error) *error = LastError(L"读取状态码失败");
        return false;
    }
    if (status != 200) {
        if (error) *error = L"HTTP " + std::to_wstring(status);
        return false;
    }

    std::string data;
    for (;;) {
        DWORD available = 0;
        if (!WinHttpQueryDataAvailable(request.get(), &available)) {
            if (error) *error = LastError(L"WinHttpQueryDataAvailable 失败");
            return false;
        }
        if (available == 0) break;
        if (data.size() + available > 2u * 1024u * 1024u) {
            if (error) *error = L"图片过大";
            return false;
        }
        std::string chunk(available, '\0');
        DWORD read = 0;
        if (!WinHttpReadData(request.get(), &chunk[0], available, &read)) {
            if (error) *error = LastError(L"WinHttpReadData 失败");
            return false;
        }
        if (read == 0) break;
        data.append(chunk.data(), read);
    }
    bytes->swap(data);
    return true;
}

}  // namespace httpjson
