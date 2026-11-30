/*
 ** publish_stream_win32.c - 2 functions.
 ** Stream private YouTube video and private SoundCloud WAV uploads.
 ** See also: publish_http_win32.c, publish_jobs_win32.c.
 */
#include "publish_win32.h"
#include <stdlib.h>

bool publish_youtube(publish_task* task, FILE* file, u64 length) {
    char* title = data_json_quote(task->title);
    if (!title) { return false; }
    char metadata[1200], auth[PUBLISH_TOKEN + 12], headers[180];
    snprintf(metadata, sizeof(metadata), "{\"snippet\":{\"title\":%s,\"categoryId\":\"22\"},\"status\":{\"privacyStatus\":\"private\"}}", title);
    free(title);
    snprintf(auth, sizeof(auth), "Bearer %s", task->account.token);
    snprintf(headers, sizeof(headers), "X-Upload-Content-Type: video/mp4\r\nX-Upload-Content-Length: %llu\r\n",
        (unsigned long long)length);
    publish_response response;
    bool ok = publish_json("POST",
        "https://www.googleapis.com/upload/youtube/v3/videos?uploadType=resumable&part=snippet%2Cstatus&notifySubscribers=false",
        "googleapis.com", auth, headers, metadata, &response, &task->stop);
    if (!ok || !response.url[0]) {
        snprintf(task->message, sizeof(task->message), "YouTube session failed (HTTP %u).", response.status);
        return false;
    }
    char url[sizeof(response.url)];
    snprintf(url, sizeof(url), "%s", response.url);
    char upload[PUBLISH_TOKEN + 75];
    snprintf(upload, sizeof(upload), "Authorization: %s\r\nContent-Type: video/mp4\r\n", auth);
    ok = publish_http(&(publish_request){.verb = "PUT", .url = url, .domain = "googleapis.com", .headers = upload,
        .file = file, .length = length}, &response, &task->stop) && response.status >= 200 && response.status < 300;
    char id[64];
    ok = ok && publish_field(response.body, "id", id, sizeof(id));
    if (ok) { snprintf(task->message, sizeof(task->message), "Uploaded privately · %.64s", id); }
    else { snprintf(task->message, sizeof(task->message), "YouTube upload failed (HTTP %u).", response.status); }
    return ok;
}

bool publish_soundcloud(publish_task* task, FILE* file, u64 length) {
    char boundary[72], headers[PUBLISH_TOKEN + 180], start[900], finish[90];
    snprintf(boundary, sizeof(boundary), "GreenCProducer%08lx%016llx", (unsigned long)GetCurrentProcessId(),
        (unsigned long long)GetTickCount64());
    snprintf(headers, sizeof(headers), "Authorization: OAuth %s\r\nContent-Type: multipart/form-data; boundary=%s\r\n",
        task->account.token, boundary);
    snprintf(start, sizeof(start), "--%s\r\nContent-Disposition: form-data; name=\"track[title]\"\r\n\r\n%s\r\n"
        "--%s\r\nContent-Disposition: form-data; name=\"track[sharing]\"\r\n\r\nprivate\r\n"
        "--%s\r\nContent-Disposition: form-data; name=\"track[asset_data]\"; filename=\"mix.wav\"\r\n"
        "Content-Type: audio/wav\r\n\r\n", boundary, task->title, boundary, boundary);
    snprintf(finish, sizeof(finish), "\r\n--%s--\r\n", boundary);
    publish_response response;
    bool ok = publish_http(&(publish_request){.verb = "POST", .url = "https://api.soundcloud.com/tracks",
        .domain = "soundcloud.com", .headers = headers, .prefix = start, .file = file, .length = length,
        .suffix = finish}, &response, &task->stop) && response.status >= 200 && response.status < 300;
    if (ok) { snprintf(task->message, sizeof(task->message), "Private track accepted for processing."); }
    else { snprintf(task->message, sizeof(task->message), "SoundCloud upload failed (HTTP %u).", response.status); }
    return ok;
}
