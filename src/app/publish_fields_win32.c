/*
 ** publish_fields_win32.c - 5 functions.
 ** Encode OAuth forms, read JSON fields and open a provider's documented portal.
 ** See also: publish_http_win32.c, publish_oauth_win32.c.
 */
#include "publish_win32.h"
#include <shellapi.h>
#include <stdlib.h>
#include <string.h>

bool publish_json(const char* verb, const char* url, const char* domain, const char* auth, const char* extra,
                  const char* body, publish_response* response, volatile LONG* stop) {
    *response = (publish_response){0};
    char headers[8192];
    i32 n = snprintf(headers, sizeof(headers), "%s%s%s%s%s",
        auth && *auth ? "Authorization: " : "", auth ? auth : "", auth && *auth ? "\r\n" : "",
        body ? "Content-Type: application/json; charset=utf-8\r\n" : "", extra ? extra : "");
    if (n < 0 || (size_t)n >= sizeof(headers)) { return false; }
    return publish_http(&(publish_request){.verb = verb, .url = url, .domain = domain,
        .headers = headers, .prefix = body}, response, stop) && response->status >= 200 && response->status < 300;
}

bool publish_field(const char* response, const char* name, char* value, size_t capacity) {
    data_json json = {0};
    if (!data_json_parse(&json, response)) { return false; }
    char* field = data_json_string(&json, data_json_field(&json, 0, name));
    bool ok = field && *field && strlen(field) < capacity;
    if (ok) { memcpy(value, field, strlen(field) + 1); }
    free(field);
    data_json_free(&json);
    return ok;
}

bool publish_env(const char* key, char* value, size_t capacity) {
    DWORD size = GetEnvironmentVariableA(key, value, (DWORD)capacity);
    if (!size || size >= capacity || strchr(value, '\r') || strchr(value, '\n')) {
        value[0] = '\0';
        return false;
    }
    return true;
}

bool publish_form(char* form, size_t cap, const char* key, const char* value) {
    size_t at = strlen(form);
    i32 used = snprintf(form + at, cap - at, "%s%s=", at ? "&" : "", key);
    if (used < 0 || (size_t)used >= cap - at) { return false; }
    at += (size_t)used;
    static const char hex[] = "0123456789ABCDEF";
    for (const u8* p = (const u8*)value; *p; ++p) {
        u8 c = *p;
        bool plain = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
            c == '-' || c == '_' || c == '.' || c == '~';
        if (cap - at <= (plain ? 1u : 3u)) { return false; }
        if (plain) { form[at++] = (char)c; }
        else {
            form[at++] = '%';
            form[at++] = hex[c >> 4];
            form[at++] = hex[c & 15];
        }
    }
    form[at] = '\0';
    return true;
}

bool publish_open_url(const char* url) {
    wchar_t target[8192];
    return MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, url, -1, target, 8192) &&
        (INT_PTR)ShellExecuteW(NULL, L"open", target, NULL, NULL, SW_SHOWNORMAL) > 32;
}
