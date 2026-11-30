/*
 ** publish_http_win32.c - 5 functions.
 ** Make bounded HTTPS requests and stream export bodies without redirects.
 ** See also: publish_win32.h, publish_video_win32.c.
 */
#include "publish_win32.h"
#include <string.h>
#include <wchar.h>

static bool request_url(const publish_request* request, wchar_t host[256], wchar_t resource[4096]) {
    wchar_t url[4096], path[4096] = {0}, extra[4096] = {0}, domain[256];
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, request->url, -1, url, 4096) ||
        !MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, request->domain, -1, domain, 256)) { return false; }

    URL_COMPONENTS parts = {.dwStructSize = sizeof(parts), .lpszHostName = host, .dwHostNameLength = 256,
        .lpszUrlPath = path, .dwUrlPathLength = 4096, .lpszExtraInfo = extra, .dwExtraInfoLength = 4096,
        .dwUserNameLength = (DWORD)-1, .dwPasswordLength = (DWORD)-1};
    if (!WinHttpCrackUrl(url, 0, 0, &parts) || parts.nScheme != INTERNET_SCHEME_HTTPS ||
        parts.nPort != INTERNET_DEFAULT_HTTPS_PORT || parts.dwUserNameLength || parts.dwPasswordLength) { return false; }

    size_t h = wcslen(host), d = wcslen(domain);
    if (h < d || _wcsicmp(host + h - d, domain) || (h > d && host[h - d - 1] != L'.')) { return false; }
    i32 n = swprintf(resource, 4096, L"%ls%ls", path[0] ? path : L"/", extra);
    return n >= 0 && n < 4096;
}

static bool request_write(HINTERNET handle, const void* bytes, DWORD size) {
    DWORD written = 0;
    return !size || (WinHttpWriteData(handle, bytes, size, &written) && written == size);
}

static bool request_data(HINTERNET handle, const publish_request* request, volatile LONG* stop) {
    if (request->prefix && !request_write(handle, request->prefix, (DWORD)strlen(request->prefix))) { return false; }

    if (request->file) {
        if (_fseeki64(request->file, (i64)request->offset, SEEK_SET)) { return false; }
        u8 bytes[65536];
        for (u64 left = request->length; left;) {
            if (InterlockedCompareExchange(stop, 0, 0)) { return false; }
            size_t n = left > sizeof(bytes) ? sizeof(bytes) : (size_t)left;
            if (fread(bytes, 1, n, request->file) != n || !request_write(handle, bytes, (DWORD)n)) { return false; }
            left -= n;
        }
    }
    return !request->suffix || request_write(handle, request->suffix, (DWORD)strlen(request->suffix));
}

static bool response_read(HINTERNET handle, publish_response* response) {
    DWORD size = sizeof(response->status);
    if (!WinHttpQueryHeaders(handle, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, NULL, &response->status, &size, NULL)) { return false; }

    wchar_t header[4096];
    size = sizeof(header);
    if (WinHttpQueryHeaders(handle, WINHTTP_QUERY_LOCATION, NULL, header, &size, NULL)) {
        WideCharToMultiByte(CP_UTF8, 0, header, -1, response->url, sizeof(response->url), NULL, NULL);
    }
    size = sizeof(header);
    if (WinHttpQueryHeaders(handle, WINHTTP_QUERY_ETAG, NULL, header, &size, NULL)) {
        WideCharToMultiByte(CP_UTF8, 0, header, -1, response->etag, sizeof(response->etag), NULL, NULL);
    }
    size_t offset = 0;
    while (offset < sizeof(response->body) - 1) {
        DWORD n = 0;
        if (!WinHttpReadData(handle, response->body + offset, (DWORD)(sizeof(response->body) - offset - 1), &n)) { return false; }
        if (!n) { return true; }
        offset += n;
    }
    return response->status >= 200 && response->status < 300;
}

bool publish_http(const publish_request* request, publish_response* response, volatile LONG* stop) {
    *response = (publish_response){0};
    if (InterlockedCompareExchange(stop, 0, 0)) { return false; }
    wchar_t host[256] = {0}, resource[4096], verb[16], headers[8192] = {0};
    u64 total = request->length + (request->prefix ? strlen(request->prefix) : 0) +
        (request->suffix ? strlen(request->suffix) : 0);
    if (total > MAXDWORD || !request_url(request, host, resource) ||
        !MultiByteToWideChar(CP_UTF8, 0, request->verb, -1, verb, 16) ||
        (request->headers && !MultiByteToWideChar(CP_UTF8, 0, request->headers, -1, headers, 8192))) { return false; }

    HINTERNET session = WinHttpOpen(L"GreenC Producer", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, NULL, NULL, 0);
    if (!session) { return false; }

    WinHttpSetTimeouts(session, 10000, 10000, 15000, 15000);
    HINTERNET connection = WinHttpConnect(session, host, INTERNET_DEFAULT_HTTPS_PORT, 0);
    HINTERNET handle = connection ? WinHttpOpenRequest(connection, verb, resource, NULL, NULL, NULL, WINHTTP_FLAG_SECURE) : NULL;
    DWORD no_redirect = WINHTTP_DISABLE_REDIRECTS;
    bool ok = handle && WinHttpSetOption(handle, WINHTTP_OPTION_DISABLE_FEATURE, &no_redirect, sizeof(no_redirect)) &&
        WinHttpSendRequest(handle, headers[0] ? headers : NULL, headers[0] ? (DWORD)-1 : 0,
            NULL, 0, (DWORD)total, 0) && request_data(handle, request, stop) && WinHttpReceiveResponse(handle, NULL) &&
        response_read(handle, response);
    if (handle) { WinHttpCloseHandle(handle); }
    if (connection) { WinHttpCloseHandle(connection); }
    WinHttpCloseHandle(session);
    return ok;
}
