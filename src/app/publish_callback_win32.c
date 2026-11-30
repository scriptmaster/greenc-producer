/*
 ** publish_callback_win32.c - 4 functions.
 ** Accept a state-checked browser authorization callback on IPv4 loopback.
 ** See also: publish_oauth_win32.c, publish_win32.h.
 */
#include <winsock2.h>
#include <ws2tcpip.h>
#include "publish_win32.h"
#include <ctype.h>
#include <string.h>

static i32 hex_digit(char c) {
    if (c >= '0' && c <= '9') { return c - '0'; }
    if (c >= 'A' && c <= 'F') { return c - 'A' + 10; }
    if (c >= 'a' && c <= 'f') { return c - 'a' + 10; }
    return -1;
}

static bool callback_query(const char* query, const char* name, char* value, size_t cap) {
    size_t key = strlen(name);
    while (*query && *query != ' ') {
        const char* end = query + strcspn(query, "& ");
        if ((size_t)(end - query) > key && !memcmp(query, name, key) && query[key] == '=') {
            size_t n = 0;
            for (const char* p = query + key + 1; p < end; ++p) {
                char c = *p;
                if (c == '%') {
                    if (end - p < 3 || hex_digit(p[1]) < 0 || hex_digit(p[2]) < 0) { return false; }
                    c = (char)(hex_digit(p[1]) * 16 + hex_digit(p[2]));
                    p += 2;
                } else if (c == '+') { c = ' '; }
                if ((u8)c < 32 || n + 1 >= cap) { return false; }
                value[n++] = c;
            }
            value[n] = '\0';
            return n > 0;
        }
        query = *end == '&' ? end + 1 : end;
    }
    return false;
}

UINT_PTR publish_listen(u16 port, u16* bound) {
    SOCKET socket_id = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (socket_id == INVALID_SOCKET) { return (UINT_PTR)INVALID_SOCKET; }

    BOOL exclusive = TRUE;
    struct sockaddr_in address = {.sin_family = AF_INET, .sin_port = htons(port)};
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    i32 size = sizeof(address);
    if (setsockopt(socket_id, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char*)&exclusive, sizeof(exclusive)) ||
        bind(socket_id, (const struct sockaddr*)&address, sizeof(address)) || listen(socket_id, 3) ||
        getsockname(socket_id, (struct sockaddr*)&address, &size)) {
        closesocket(socket_id);
        return (UINT_PTR)INVALID_SOCKET;
    }
    *bound = ntohs(address.sin_port);
    return (UINT_PTR)socket_id;
}

bool publish_callback(UINT_PTR socket_id, const char* state, char* code, size_t cap, volatile LONG* stop) {
    SOCKET server = (SOCKET)socket_id;
    u64 deadline = GetTickCount64() + 240000;
    while (GetTickCount64() < deadline && !InterlockedCompareExchange(stop, 0, 0)) {
        fd_set readable;
        FD_ZERO(&readable);
        FD_SET(server, &readable);
        struct timeval wait = {0, 250000};
        if (select(0, &readable, NULL, NULL, &wait) <= 0) { continue; }
        SOCKET client = accept(server, NULL, NULL);
        if (client == INVALID_SOCKET) { continue; }

        DWORD timeout = 700;
        setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, (const char*)&timeout, sizeof(timeout));
        setsockopt(client, SOL_SOCKET, SO_SNDTIMEO, (const char*)&timeout, sizeof(timeout));
        char request[4096] = {0}, value[96];
        size_t used = 0;
        while (used < sizeof(request) - 1 && !strstr(request, "\r\n")) {
            i32 n = recv(client, request + used, (i32)(sizeof(request) - used - 1), 0);
            if (n <= 0) { break; }
            used += (size_t)n;
        }
        bool match = !strncmp(request, "GET /callback?", 14) && callback_query(request + 14, "state", value, sizeof(value)) &&
            !strcmp(value, state);
        bool authorized = match && callback_query(request + 14, "code", code, cap);
        const char* body = authorized ? "Return to GreenC Producer to finish connecting." : "Sign-in was declined or expired.";
        char reply[260];
        i32 n = snprintf(reply, sizeof(reply), "HTTP/1.1 %s\r\nContent-Type: text/plain; charset=utf-8\r\n"
            "Cache-Control: no-store\r\nConnection: close\r\nContent-Length: %zu\r\n\r\n%s",
            match ? "200 OK" : "400 Bad Request", strlen(body), body);
        if (n > 0 && (size_t)n < sizeof(reply)) { send(client, reply, n, 0); }
        closesocket(client);
        if (match) { return authorized; }
    }
    return false;
}
