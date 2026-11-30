/*
 ** publish_win32.h - 10 functions.
 ** Internal HTTPS, OAuth and multi-destination publishing contract.
 ** See also: publish_http_win32.c, publish_jobs_win32.c.
 */
#pragma once
#include "producer_publish.h"
#include <windows.h>
#include <winhttp.h>
#include <stdio.h>

#define PUBLISH_TOKEN 3072

typedef struct {
    char token[PUBLISH_TOKEN], identity[128], message[140];
    u64 expires;
} publish_account;

typedef struct {
    char url[4096];
    char etag[512];
    char body[32768];
    u32 status;
} publish_response;

typedef struct {
    const char* verb;
    const char* url;
    const char* domain;
    const char* headers;
    const char* prefix;
    FILE* file;
    u64 offset, length;
    const char* suffix;
} publish_request;

typedef struct {
    HANDLE thread;
    volatile LONG stop, busy;
    producer_site site;
    publish_account account;
    char path[PRODUCER_PATH], title[160], message[140];
    bool connect;
} publish_task;

struct producer_publish {
    publish_task tasks[PUBLISH_COUNT];
};

producer_publish* producer_publishing_context(producer_app* app);
const char* producer_publish_portal(producer_site site);
bool publish_task_ready(publish_task* task);
void publish_task_start(publish_task* task, bool connect);
bool publish_http(const publish_request* request, publish_response* response, volatile LONG* stop);
bool publish_json(const char* verb, const char* url, const char* domain, const char* auth, const char* extra,
                  const char* body, publish_response* response, volatile LONG* stop);
bool publish_field(const char* response, const char* name, char* value, size_t capacity);
bool publish_env(const char* key, char* value, size_t capacity);
bool publish_form(char* form, size_t cap, const char* key, const char* value);
bool publish_open_url(const char* url);
UINT_PTR publish_listen(u16 port, u16* bound);
bool publish_callback(UINT_PTR socket_id, const char* state, char* code, size_t cap, volatile LONG* stop);
bool publish_oauth(publish_task* task);
bool publish_wait_ready(const char* url, const char* domain, const char* auth, const char* extra,
    const char* field, const char* expected, u32 seconds, publish_task* task, publish_response* response);
bool publish_youtube(publish_task* task, FILE* file, u64 length);
bool publish_soundcloud(publish_task* task, FILE* file, u64 length);
bool publish_linkedin(publish_task* task, FILE* file, u64 length);
bool publish_instagram(publish_task* task, FILE* file, u64 length);
