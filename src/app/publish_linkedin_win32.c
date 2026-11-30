/*
 ** publish_linkedin_win32.c - 4 functions.
 ** Upload signed video parts, wait for processing and publish a member post.
 ** See also: publish_win32.h, publish_processing_win32.c.
 */
#include "publish_win32.h"
#include "project_write.h"
#include <stdlib.h>
#include <string.h>

typedef struct { size_t first, last; char* url; } linkedin_part;

static i32 linkedin_order(const void* x, const void* y) {
    const linkedin_part* a = x;
    const linkedin_part* b = y;
    return (a->first > b->first) - (a->first < b->first);
}

static char* linkedin_value(const data_json* json, size_t item, const char* key) {
    return data_json_string(json, data_json_field(json, item, key));
}

static bool linkedin_upload(publish_task* task, FILE* file, u64 length, const data_json* json, size_t list,
                            project_writer* parts, publish_response* response) {
    size_t count = 0;
    if (!data_json_array_count(json, list, &count) || !count || count > 1024) { return false; }

    linkedin_part* instructions = calloc(count, sizeof(*instructions));
    if (!instructions) { return false; }
    bool ok = true;
    size_t index = 0;
    for (size_t i = list + 1; ok && index < count; i = json->tokens[i].after, ++index) {
        linkedin_part* part = &instructions[index];
        part->url = linkedin_value(json, i, "uploadUrl");
        ok = part->url && data_json_size(json, data_json_field(json, i, "firstByte"), &part->first) &&
            data_json_size(json, data_json_field(json, i, "lastByte"), &part->last);
    }
    if (ok) { qsort(instructions, count, sizeof(*instructions), linkedin_order); }
    u64 position = 0;
    for (size_t i = 0; i < count && ok; ++i) {
        linkedin_part* part = &instructions[i];
        if (part->first != position || part->last < part->first || part->first >= length || part->last - part->first >= 16777216) {
            ok = false;
            break;
        }
        u64 end = part->last + 1;
        if (end > length) { end = length; }
        const char* domains[] = {"linkedin.com", "licdn.com"};
        publish_request request = {.verb = "PUT", .url = part->url, .domain = domains[0],
            .headers = "Content-Type: application/octet-stream\r\n", .file = file, .offset = position, .length = end - position};
        ok = publish_http(&request, response, &task->stop);
        if (!ok && !response->status) {
            request.domain = domains[1];
            ok = publish_http(&request, response, &task->stop);
        }
        if (!ok || response->status < 200 || response->status >= 300 || !response->etag[0]) { ok = false; break; }

        char* value = response->etag;
        size_t bytes = strlen(value);
        if (bytes >= 2 && value[0] == '"' && value[bytes - 1] == '"') { value[bytes - 1] = '\0'; ++value; }
        char* etag = data_json_quote(value);
        if (!etag) { ok = false; break; }
        project_append(parts, "%s%s", i ? "," : "", etag);
        free(etag);
        position = end;
    }
    for (size_t i = 0; i < count; ++i) { free(instructions[i].url); }
    free(instructions);
    return ok && position == length && !parts->failed && parts->bytes;
}

bool publish_linkedin(publish_task* task, FILE* file, u64 length) {
    if (!task->account.identity[0] || strspn(task->account.identity,
        "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_-") != strlen(task->account.identity)) { return false; }

    char auth[PUBLISH_TOKEN + 12], headers[128], version[16], initialize[420];
    if (!publish_env("GREENCP_LINKEDIN_VERSION", version, sizeof(version))) { snprintf(version, sizeof(version), "202607"); }
    if (strlen(version) != 6 || strspn(version, "0123456789") != 6) { return false; }
    snprintf(auth, sizeof(auth), "Bearer %s", task->account.token);
    snprintf(headers, sizeof(headers), "LinkedIn-Version: %s\r\nX-Restli-Protocol-Version: 2.0.0\r\n", version);
    snprintf(initialize, sizeof(initialize), "{\"initializeUploadRequest\":{\"owner\":\"urn:li:person:%s\","
        "\"fileSizeBytes\":%llu,\"uploadCaptions\":false,\"uploadThumbnail\":false}}",
        task->account.identity, (unsigned long long)length);
    publish_response response;
    project_writer parts = {0}, body = {0};
    data_json json = {0};
    char* video = NULL;
    char* token = NULL;
    char* title = NULL;
    char* quoted_video = NULL;
    char* quoted_token = NULL;
    bool ok = publish_json("POST", "https://api.linkedin.com/rest/videos?action=initializeUpload", "linkedin.com",
        auth, headers, initialize, &response, &task->stop) && data_json_parse(&json, response.body);
    if (!ok) { goto done; }
    size_t result = data_json_field(&json, 0, "value");
    video = linkedin_value(&json, result, "video");
    token = linkedin_value(&json, result, "uploadToken");
    title = data_json_quote(task->title);
    if (video) { quoted_video = data_json_quote(video); }
    quoted_token = data_json_quote(token ? token : "");
    ok = quoted_video && quoted_token && title && linkedin_upload(task, file, length, &json,
        data_json_field(&json, result, "uploadInstructions"), &parts, &response);
    if (!ok) { goto done; }

    project_append(&body, "{\"finalizeUploadRequest\":{\"video\":%s,\"uploadToken\":%s,\"uploadedPartIds\":[%s]}}",
        quoted_video, quoted_token, parts.bytes);
    ok = !body.failed && publish_json("POST", "https://api.linkedin.com/rest/videos?action=finalizeUpload",
        "linkedin.com", auth, headers, body.bytes, &response, &task->stop);
    if (!ok) { goto done; }

    char url[1100] = "https://api.linkedin.com/rest/videos/", encoded[900] = {0};
    ok = publish_form(encoded, sizeof(encoded), "id", video);
    if (!ok) { goto done; }
    snprintf(url, sizeof(url), "https://api.linkedin.com/rest/videos/%s", encoded + 3);
    ok = publish_wait_ready(url, "linkedin.com", auth, headers, "status", "AVAILABLE", 240, task, &response);
    if (!ok) { goto done; }

    body.length = 0;
    project_append(&body, "{\"author\":\"urn:li:person:%s\",\"commentary\":%s,\"visibility\":\"PUBLIC\","
        "\"distribution\":{\"feedDistribution\":\"MAIN_FEED\",\"targetEntities\":[],\"thirdPartyDistributionChannels\":[]},"
        "\"content\":{\"media\":{\"id\":%s,\"title\":%s}},\"lifecycleState\":\"PUBLISHED\",\"isReshareDisabledByAuthor\":false}",
        task->account.identity, title, quoted_video, title);
    ok = !body.failed && publish_json("POST", "https://api.linkedin.com/rest/posts", "linkedin.com",
        auth, headers, body.bytes, &response, &task->stop);

done:
    if (ok) { snprintf(task->message, sizeof(task->message), "LinkedIn post published."); }
    else { snprintf(task->message, sizeof(task->message), "LinkedIn publishing failed (HTTP %u).", response.status); }
    data_json_free(&json);
    free(video); free(token); free(title); free(quoted_video); free(quoted_token);
    free(parts.bytes); free(body.bytes);
    return ok;
}
