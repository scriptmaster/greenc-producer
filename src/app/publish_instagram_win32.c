/*
 ** publish_instagram_win32.c - 1 function.
 ** Upload and publish a Reel using a configured professional account.
 ** See also: publish_processing_win32.c, publish_http_win32.c.
 */
#include "publish_win32.h"
#include <stdlib.h>
#include <string.h>

bool publish_instagram(publish_task* task, FILE* file, u64 length) {
    char auth[PUBLISH_TOKEN + 12], call[300], payload[1200], graph[100];
    if (!task->account.identity[0] || strspn(task->account.identity, "0123456789") != strlen(task->account.identity)) { return false; }
    char api_version[20];
    if (!publish_env("GREENCP_INSTAGRAM_API_VERSION", api_version, sizeof(api_version))) {
        snprintf(api_version, sizeof(api_version), "v27.0");
    }
    if (api_version[0] != 'v' || strspn(api_version + 1, "0123456789.") != strlen(api_version + 1)) { return false; }

    snprintf(graph, sizeof(graph), "https://graph.facebook.com/%s/", api_version);
    snprintf(auth, sizeof(auth), "Bearer %s", task->account.token);
    snprintf(call, sizeof(call), "%s%s/media", graph, task->account.identity);
    char* caption = data_json_quote(task->title);
    if (!caption) { return false; }
    snprintf(payload, sizeof(payload), "{\"media_type\":\"REELS\",\"upload_type\":\"resumable\",\"caption\":%s}", caption);
    free(caption);
    publish_response response;
    char id[100];
    bool ok = publish_json("POST", call, "facebook.com", auth, NULL, payload, &response, &task->stop) &&
        publish_field(response.body, "id", id, sizeof(id)) && strspn(id, "0123456789") == strlen(id);
    if (!ok) { goto failed; }

    char headers[PUBLISH_TOKEN + 180];
    snprintf(call, sizeof(call), "https://rupload.facebook.com/ig-api-upload/%s/%s", api_version, id);
    snprintf(headers, sizeof(headers), "Authorization: OAuth %s\r\noffset: 0\r\nfile_size: %llu\r\n"
        "Content-Type: application/octet-stream\r\n", task->account.token, (unsigned long long)length);
    ok = publish_http(&(publish_request){.verb = "POST", .url = call, .domain = "facebook.com", .headers = headers,
        .file = file, .length = length}, &response, &task->stop) && response.status >= 200 && response.status < 300;
    if (!ok) { goto failed; }

    snprintf(call, sizeof(call), "%s%s?fields=status_code", graph, id);
    if (!publish_wait_ready(call, "facebook.com", auth, NULL, "status_code", "FINISHED", 240, task, &response)) { goto failed; }

    snprintf(call, sizeof(call), "%s%s/media_publish", graph, task->account.identity);
    snprintf(payload, sizeof(payload), "{\"creation_id\":\"%s\"}", id);
    if (!publish_json("POST", call, "facebook.com", auth, NULL, payload, &response, &task->stop) ||
        !publish_field(response.body, "id", id, sizeof(id))) { goto failed; }
    snprintf(task->message, sizeof(task->message), "Reel published · %.80s", id);
    return true;

failed:
    snprintf(task->message, sizeof(task->message), "Instagram publishing failed (HTTP %u).", response.status);
    return false;
}
