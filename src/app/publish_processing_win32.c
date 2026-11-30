/*
 ** publish_processing_win32.c - 1 function.
 ** Wait for provider processing with cancellation and terminal-state handling.
 ** See also: publish_linkedin_win32.c, publish_instagram_win32.c.
 */
#include "publish_win32.h"
#include <string.h>

bool publish_wait_ready(const char* url, const char* domain, const char* auth, const char* extra,
                        const char* field, const char* expected, u32 seconds, publish_task* task,
                        publish_response* response) {
    for (u32 attempt = 0; attempt <= seconds; attempt += 3) {
        if (attempt) {
            for (u32 i = 0; i < 12; ++i) {
                if (InterlockedCompareExchange(&task->stop, 0, 0)) { return false; }
                Sleep(250);
            }
        }
        char value[64];
        if (!publish_json("GET", url, domain, auth, extra, NULL, response, &task->stop) ||
            !publish_field(response->body, field, value, sizeof(value))) { return false; }
        if (!strcmp(value, expected)) { return true; }
        if (!strcmp(value, "ERROR") || !strcmp(value, "EXPIRED") || !strcmp(value, "FAILED") ||
            !strcmp(value, "PROCESSING_FAILED")) { return false; }
    }
    return false;
}
