/*
 ** live_web_results.c - 3 functions.
 ** live_youtube_id - Validate the compact ID returned by YouTube search.
 ** live_search_results - Decode the provider's bounded JSON lines for selection.
 ** live_download_result - Commit a successfully downloaded file to its armed pad.
 ** See also: live_youtube_win32.c, live_library_win32.c.
 */

#include "live_private.h"
#include "project_fields.h"
#include <stdio.h>
#include <string.h>

static bool live_youtube_id(const char* id) {
    return strlen(id) == 11 && strspn(id, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") == 11;
}

void live_search_results(producer_live* live, char* output, bool ok) {
    if (ok) {
        char* line = output;
        while (*line && live->result_count < LIVE_RESULTS) {
            char* next = strchr(line, '\n');
            if (next) { *next++ = 0; }

            data_json doc = {0};
            if (data_json_parse(&doc, line)) {
                char id[32] = {0};
                project_string(&doc, 0, "id", id, sizeof(id));
                if (live_youtube_id(id)) {
                    live_result* result = &live->results[live->result_count++];
                    strcpy(result->id, id);
                    project_string(&doc, 0, "title", result->title, sizeof(result->title));
                }
            }
            data_json_free(&doc);
            if (!next) { break; }

            line = next;
        }
    }
    snprintf(live->status, sizeof(live->status), !ok ? "YouTube search is unavailable. Try a link or local video." :
        live->result_count ? "Select a result to assign it to the selected pad." : "No videos found.");
}

void live_download_result(producer_live* live, char* output, bool ok) {
    char path[PRODUCER_PATH] = {0}, title[512] = {0};
    char* end = strchr(output, '\n');
    if (end) { *end = 0; }
    data_json doc = {0};
    if (ok && data_json_parse(&doc, output)) {
        project_string(&doc, 0, "filepath", path, sizeof(path));
        project_string(&doc, 0, "title", title, sizeof(title));
    }
    data_json_free(&doc);
    if (!path[0]) {
        snprintf(live->status, sizeof(live->status), "The YouTube video could not be downloaded.");
    } else if (live_track_assign(live, live->web_pad, path, title[0] ? title : "YouTube video")) {
        if (!live->search) {
            live->results_open = false;
            live->row_offset = 0;
        }
    }
}
