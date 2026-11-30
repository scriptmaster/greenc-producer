/*
 ** publish_oauth_win32.c - 5 functions.
 ** Run browser-based authorization code with PKCE and exchange the callback.
 ** See also: publish_callback_win32.c, publish_fields_win32.c.
 */
#include <winsock2.h>
#include "publish_win32.h"
#include <bcrypt.h>
#include <wincrypt.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char *client, *secret, *authorize, *token, *domain, *scope, *port;
    u16 default_port;
} oauth_profile;

static const oauth_profile profiles[PUBLISH_COUNT] = {
    [PUBLISH_YOUTUBE] = {"GREENCP_YOUTUBE_CLIENT_ID", "GREENCP_YOUTUBE_CLIENT_SECRET",
        "https://accounts.google.com/o/oauth2/v2/auth", "https://oauth2.googleapis.com/token", "googleapis.com",
        "https://www.googleapis.com/auth/youtube.upload", "GREENCP_YOUTUBE_CALLBACK_PORT", 0},
    [PUBLISH_LINKEDIN] = {"GREENCP_LINKEDIN_CLIENT_ID", "GREENCP_LINKEDIN_CLIENT_SECRET",
        "https://www.linkedin.com/oauth/native-pkce/authorization", "https://www.linkedin.com/oauth/v2/accessToken",
        "linkedin.com", "openid profile w_member_social", "GREENCP_LINKEDIN_CALLBACK_PORT", 0},
    [PUBLISH_SOUNDCLOUD] = {"GREENCP_SOUNDCLOUD_CLIENT_ID", "GREENCP_SOUNDCLOUD_CLIENT_SECRET",
        "https://secure.soundcloud.com/authorize", "https://secure.soundcloud.com/oauth/token", "soundcloud.com",
        "", "GREENCP_SOUNDCLOUD_CALLBACK_PORT", 7912}
};

static bool base64_url(const u8 bytes[32], char result[64]) {
    DWORD size = 64;
    if (!CryptBinaryToStringA(bytes, 32, CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, result, &size)) { return false; }

    for (char* c = result; *c; ++c) {
        if (*c == '+') { *c = '-'; }
        if (*c == '/') { *c = '_'; }
        if (*c == '=') { *c = '\0'; break; }
    }
    return true;
}

static bool oauth_pkce(char verifier[64], char challenge[64], char state[64]) {
    u8 bytes[32];
    if (BCryptGenRandom(NULL, bytes, sizeof(bytes), BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0 || !base64_url(bytes, state) ||
        BCryptGenRandom(NULL, bytes, sizeof(bytes), BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0 || !base64_url(bytes, verifier)) {
        return false;
    }
    BCRYPT_ALG_HANDLE hash = NULL;
    if (BCryptOpenAlgorithmProvider(&hash, BCRYPT_SHA256_ALGORITHM, NULL, 0) < 0) { return false; }

    NTSTATUS hr = BCryptHash(hash, NULL, 0, (u8*)verifier, (ULONG)strlen(verifier), bytes, sizeof(bytes));
    BCryptCloseAlgorithmProvider(hash, 0);
    return hr >= 0 && base64_url(bytes, challenge);
}

static bool oauth_browser(publish_task* task, const oauth_profile* profile, const char* client,
                          char redirect[96], const char* challenge, const char* state, char code[2048]) {
    WSADATA data;
    if (WSAStartup(MAKEWORD(2, 2), &data)) { return false; }

    u16 port = profile->default_port;
    char configured[16];
    if (publish_env(profile->port, configured, sizeof(configured))) {
        char* end = NULL;
        unsigned long parsed = strtoul(configured, &end, 10);
        if (*end || parsed > UINT16_MAX || !parsed) { WSACleanup(); return false; }
        port = (u16)parsed;
    }
    UINT_PTR server = publish_listen(port, &port);
    bool ok = false;
    if (server != (UINT_PTR)INVALID_SOCKET) {
        snprintf(redirect, 96, "http://127.0.0.1:%u/callback", (u32)port);
        char query[4096] = {0}, url[4300];
        bool built = publish_form(query, sizeof(query), "client_id", client) &&
            publish_form(query, sizeof(query), "redirect_uri", redirect) &&
            publish_form(query, sizeof(query), "response_type", "code") &&
            publish_form(query, sizeof(query), "state", state) &&
            publish_form(query, sizeof(query), "code_challenge", challenge) &&
            publish_form(query, sizeof(query), "code_challenge_method", "S256") &&
            (!*profile->scope || publish_form(query, sizeof(query), "scope", profile->scope));
        if (built) {
            snprintf(url, sizeof(url), "%s?%s", profile->authorize, query);
            ok = publish_open_url(url) && publish_callback(server, state, code, 2048, &task->stop);
        }
        closesocket((SOCKET)server);
    }
    WSACleanup();
    return ok;
}

static bool oauth_exchange(publish_task* task, const oauth_profile* profile, const char* client,
                           const char* redirect, const char* verifier, const char* code, publish_account* account) {
    char secret[512] = {0}, form[8192] = {0};
    bool has_secret = publish_env(profile->secret, secret, sizeof(secret));
    bool ok = (task->site != PUBLISH_SOUNDCLOUD || has_secret) &&
        publish_form(form, sizeof(form), "client_id", client) &&
        publish_form(form, sizeof(form), "redirect_uri", redirect) &&
        publish_form(form, sizeof(form), "grant_type", "authorization_code") &&
        publish_form(form, sizeof(form), "code", code) &&
        publish_form(form, sizeof(form), "code_verifier", verifier) &&
        (!has_secret || publish_form(form, sizeof(form), "client_secret", secret));
    SecureZeroMemory(secret, sizeof(secret));
    publish_response response = {0};
    if (ok) {
        ok = publish_http(&(publish_request){.verb = "POST", .url = profile->token, .domain = profile->domain,
            .headers = "Content-Type: application/x-www-form-urlencoded\r\n", .prefix = form}, &response, &task->stop) &&
            response.status >= 200 && response.status < 300 && publish_field(response.body, "access_token",
                account->token, sizeof(account->token)) && !strchr(account->token, '\r') && !strchr(account->token, '\n');
    }
    SecureZeroMemory(form, sizeof(form));
    if (!ok) {
        snprintf(task->message, sizeof(task->message), "Token exchange failed (HTTP %u).", response.status);
        SecureZeroMemory(&response, sizeof(response));
        return false;
    }
    size_t seconds = 3500;
    data_json json = {0};
    if (data_json_parse(&json, response.body)) {
        data_json_size(&json, data_json_field(&json, 0, "expires_in"), &seconds);
        data_json_free(&json);
    }
    if (seconds > 15552000) { seconds = 15552000; }
    account->expires = GetTickCount64() + (u64)seconds * 1000;
    SecureZeroMemory(&response, sizeof(response));
    if (task->site == PUBLISH_LINKEDIN) {
        char auth[PUBLISH_TOKEN + 12];
        snprintf(auth, sizeof(auth), "Bearer %s", account->token);
        ok = publish_json("GET", "https://api.linkedin.com/v2/userinfo", "linkedin.com", auth, NULL, NULL, &response, &task->stop) &&
            publish_field(response.body, "sub", account->identity, sizeof(account->identity));
        SecureZeroMemory(auth, sizeof(auth));
    }
    return ok;
}

bool publish_oauth(publish_task* task) {
    const oauth_profile* profile = &profiles[task->site];
    char client[512], verifier[64], challenge[64], state[64], redirect[96], code[2048];
    publish_account account = {0};
    bool ok = profile->client && publish_env(profile->client, client, sizeof(client)) &&
        oauth_pkce(verifier, challenge, state) && oauth_browser(task, profile, client, redirect, challenge, state, code) &&
        oauth_exchange(task, profile, client, redirect, verifier, code, &account);
    SecureZeroMemory(verifier, sizeof(verifier));
    SecureZeroMemory(code, sizeof(code));
    if (ok) {
        task->account = account;
        snprintf(task->message, sizeof(task->message), "Account connected.");
    }
    SecureZeroMemory(&account, sizeof(account));
    return ok;
}
