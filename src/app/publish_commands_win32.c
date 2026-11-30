/*
 ** publish_commands_win32.c - 3 functions.
 ** Route account actions and publish each selected destination independently.
 ** See also: publish_jobs_win32.c, producer_publish_view.c.
 */
#include "publish_win32.h"
#include "project_fields.h"
#include <string.h>

const char* producer_publish_status(producer_app* app, producer_site site, bool* connected) {
    *connected = false;
    producer_publish* publish = producer_publishing_context(app);
    if (!publish) { return "Publishing is unavailable"; }
    publish_task* task = &publish->tasks[site];
    if (!publish_task_ready(task)) { return task->connect ? "Waiting for browser sign-in…" : "Uploading / processing…"; }

    *connected = task->account.token[0] != '\0';
    if (task->message[0]) { return task->message; }

    return site == PUBLISH_TWITCH ? "Finish in Twitch Video Producer" : *connected ? "Connected" : "Account not connected";
}

void producer_publish_account(producer_app* app, producer_site site) {
    producer_publish* publish = producer_publishing_context(app);
    if (!publish) { return; }
    publish_task* task = &publish->tasks[site];
    if (!publish_task_ready(task)) { return; }

    const char* env[] = {"GREENCP_YOUTUBE_CLIENT_ID", "", "GREENCP_LINKEDIN_CLIENT_ID", "", "GREENCP_SOUNDCLOUD_CLIENT_ID"};
    char configured[512];
    if (*env[site] && publish_env(env[site], configured, sizeof(configured))) {
        publish_task_start(task, true);
    } else {
        publish_open_url(producer_publish_portal(site));
        if (site != PUBLISH_TWITCH && !task->account.token[0]) {
            snprintf(task->message, sizeof(task->message), "Provider opened. Configure API access for direct upload.");
        }
    }
}

void producer_publish_submit(producer_app* app, const producer_render_row* row, u32 destinations) {
    producer_publish* publish = producer_publishing_context(app);
    if (!publish) { return; }

    const char* title = row->title[0] ? row->title : "GreenC Producer export";
    for (size_t i = 0; i < PUBLISH_COUNT; ++i) {
        const producer_render_row* selected = i == PUBLISH_SOUNDCLOUD ? producer_render_wav(app, row) : row->wav ? NULL : row;
        if (!selected || !(destinations & ((u32)1 << i))) { continue; }

        publish_task* task = &publish->tasks[i];
        if (!publish_task_ready(task)) { continue; }
        if (i == PUBLISH_TWITCH) {
            bool opened = publish_open_url(producer_publish_portal(PUBLISH_TWITCH));
            if (opened) { producer_render_action(app, row, true); }
            snprintf(task->message, sizeof(task->message), "%s", opened ?
                "Video Producer opened. Select the MP4 to upload." : "Could not open Twitch Video Producer.");
        } else if (!task->account.token[0]) {
            snprintf(task->message, sizeof(task->message), "%s", "Connect this destination before uploading.");
        } else if (producer_path(app->folder, selected->file, task->path)) {
            snprintf(task->title, sizeof(task->title), "%s", title);
            publish_task_start(task, false);
        }
    }
}
