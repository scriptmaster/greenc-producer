/*
 ** publish_jobs_win32.c - 5 functions.
 ** Own publishing requests and browser connections for each destination.
 ** See also: producer_publish_view.c, publish_oauth_win32.c.
 */
#include "publish_win32.h"
#include "render_queue_win32.h"
#include <stdlib.h>
#include <string.h>

const char* const producer_site_names[PUBLISH_COUNT] = {"YouTube", "Twitch", "LinkedIn", "Instagram", "SoundCloud"};
static const char* const portals[PUBLISH_COUNT] = {
    "https://studio.youtube.com/", "https://dashboard.twitch.tv/content/video-producer",
    "https://www.linkedin.com/feed/", "https://www.instagram.com/", "https://soundcloud.com/upload"
};

static producer_publish* publishing(producer_app* app) {
    if (!app->renders->publish) {
        app->renders->publish = calloc(1, sizeof(producer_publish));
        if (app->renders->publish) {
            for (size_t i = 0; i < PUBLISH_COUNT; ++i) { app->renders->publish->tasks[i].site = (producer_site)i; }
        }
    }
    return app->renders->publish;
}

static DWORD WINAPI publish_worker(LPVOID parameter) {
    publish_task* task = parameter;
    if (task->connect) {
        if (!publish_oauth(task) && !task->message[0]) {
            snprintf(task->message, sizeof(task->message), "Could not connect the account.");
        }
    } else {
        wchar_t path[PRODUCER_PATH];
        FILE* file = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, task->path, -1, path, PRODUCER_PATH) ?
            _wfopen(path, L"rb") : NULL;
        bool sent = false;
        if (file && !_fseeki64(file, 0, SEEK_END)) {
            i64 size = _ftelli64(file);
            if (size > 0 && size < MAXDWORD - 65536) {
                switch (task->site) {
                    case PUBLISH_YOUTUBE: sent = publish_youtube(task, file, (u64)size); break;
                    case PUBLISH_LINKEDIN: sent = publish_linkedin(task, file, (u64)size); break;
                    case PUBLISH_INSTAGRAM: sent = publish_instagram(task, file, (u64)size); break;
                    case PUBLISH_SOUNDCLOUD: sent = publish_soundcloud(task, file, (u64)size); break;
                    default: break;
                }
            } else {
                snprintf(task->message, sizeof(task->message), "The upload file is empty or larger than 4 GB.");
            }
        }
        if (file) { fclose(file); }
        if (!sent && !task->message[0]) { snprintf(task->message, sizeof(task->message), "Upload could not start."); }
    }
    InterlockedExchange(&task->busy, 0);
    return 0;
}

bool publish_task_ready(publish_task* task) {
    if (InterlockedCompareExchange(&task->busy, 0, 0)) { return false; }

    if (task->thread) {
        CloseHandle(task->thread);
        task->thread = NULL;
    }
    if (!task->account.token[0] || task->account.expires <= GetTickCount64()) {
        const char* keys[] = {"GREENCP_YOUTUBE_ACCESS_TOKEN", "", "GREENCP_LINKEDIN_ACCESS_TOKEN",
            "GREENCP_INSTAGRAM_PAGE_TOKEN", "GREENCP_SOUNDCLOUD_ACCESS_TOKEN"};
        const char* ids[] = {"", "", "GREENCP_LINKEDIN_MEMBER_ID", "GREENCP_INSTAGRAM_ACCOUNT_ID", ""};
        SecureZeroMemory(task->account.token, sizeof(task->account.token));
        if (task->site != PUBLISH_TWITCH && publish_env(keys[task->site], task->account.token, sizeof(task->account.token))) {
            if (*ids[task->site] && !publish_env(ids[task->site], task->account.identity, sizeof(task->account.identity))) {
                SecureZeroMemory(task->account.token, sizeof(task->account.token));
            }
            task->account.expires = UINT64_MAX;
        }
    }
    return true;
}

void publish_task_start(publish_task* task, bool connect) {
    task->connect = connect;
    task->message[0] = '\0';
    InterlockedExchange(&task->stop, 0);
    InterlockedExchange(&task->busy, 1);
    task->thread = CreateThread(NULL, 0, publish_worker, task, 0, NULL);
    if (!task->thread) {
        InterlockedExchange(&task->busy, 0);
        snprintf(task->message, sizeof(task->message), "Could not start a publishing worker.");
    }
}

void producer_publish_destroy(producer_publish* publish) {
    if (!publish) { return; }

    for (size_t i = 0; i < PUBLISH_COUNT; ++i) { InterlockedExchange(&publish->tasks[i].stop, 1); }
    for (size_t i = 0; i < PUBLISH_COUNT; ++i) {
        if (publish->tasks[i].thread) {
            WaitForSingleObject(publish->tasks[i].thread, INFINITE);
            CloseHandle(publish->tasks[i].thread);
        }
    }
    SecureZeroMemory(publish, sizeof(*publish));
    free(publish);
}

producer_publish* producer_publishing_context(producer_app* app) { return publishing(app); }
const char* producer_publish_portal(producer_site site) { return portals[site]; }
