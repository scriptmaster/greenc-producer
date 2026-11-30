/*
 ** video_worker_win32.c - 4 functions.
 ** video_publish - Copy a decoded frame to the workspace-owned display cache.
 ** video_thread - Use one persistent Windows decoder and replace obsolete requests.
 ** producer_video_create - Allocate a worker and initialize its wake event.
 ** producer_video_destroy - Stop the worker before releasing its resources.
 ** See also: video_win32.h, video_decode_win32.c, video_request_win32.c.
 */

#include "video_win32.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static void video_publish(producer_video* video, const producer_decoder* decoded, producer_frame_range range) {
    size_t count = (size_t)decoded->width * decoded->height;
    size_t bytes = count * sizeof(u32);
    if (video->width != decoded->width || video->height != decoded->height || !video->pixels) {
        u32* changed = realloc(video->pixels, bytes);
        if (!changed) { return; }
        video->pixels = changed;
    }

    memcpy(video->pixels, decoded->pixels, bytes);
    strcpy(video->frame_path, decoded->path);
    video->width = decoded->width;
    video->height = decoded->height;
    video->duration = decoded->duration;
    video->frame_time = decoded->position;
    video->frame_range = range;
    ++video->revision;
}

DWORD WINAPI video_thread(LPVOID parameter) {
    producer_video* video = parameter;
    if (FAILED(CoInitializeEx(NULL, COINIT_MULTITHREADED))) { return 1; }
    if (FAILED(MFStartup(MF_VERSION, MFSTARTUP_FULL))) {
        CoUninitialize();
        return 1;
    }

    producer_decoder decoded = {0};
    while (WaitForSingleObject(video->wake, INFINITE) == WAIT_OBJECT_0) {
        char path[PRODUCER_PATH];
        EnterCriticalSection(&video->guard);
        bool stop = video->stopping;
        f64 requested = video->requested_time;
        producer_frame_range range = video->requested_range;
        u64 serial = video->serial;
        strcpy(path, video->requested_path);
        LeaveCriticalSection(&video->guard);
        if (stop) { break; }

        bool opened = true;
        if (strcmp(decoded.path, path)) {
            video_decode_close(&decoded);
            opened = video_decode_open(&decoded, path);
        }
        bool trimming = range.edge != FRAME_PLAYBACK;
        bool ready = opened && (trimming ? video_decode_trim(&decoded, range, video, serial) :
            video_decode_frame(&decoded, requested));

        EnterCriticalSection(&video->guard);
        bool current = serial == video->serial;
        bool same_mode = !strcmp(path, video->requested_path) && range.edge == video->requested_range.edge;
        if (ready && (current || (same_mode && (trimming || fabs(video->requested_time - decoded.position) < .10)))) {
            video_publish(video, &decoded, range);
        }
        if (trimming && current) {
            video->completed_serial = serial;
            if (!ready) { ++video->revision; }
        }
        LeaveCriticalSection(&video->guard);
    }

    video_decode_close(&decoded);
    MFShutdown();
    CoUninitialize();
    return 0;
}

producer_video* producer_video_create(void) {
    producer_video* video = calloc(1, sizeof(*video));
    if (!video) { return NULL; }

    InitializeCriticalSection(&video->guard);
    video->wake = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (video->wake) { video->worker = CreateThread(NULL, 0, video_thread, video, 0, NULL); }
    if (!video->worker) {
        producer_video_destroy(video);
        return NULL;
    }

    return video;
}

void producer_video_destroy(producer_video* video) {
    if (!video) { return; }
    if (video->worker) {
        EnterCriticalSection(&video->guard);
        video->stopping = true;
        LeaveCriticalSection(&video->guard);
        SetEvent(video->wake);
        WaitForSingleObject(video->worker, INFINITE);
        CloseHandle(video->worker);
    }

    if (video->wake) { CloseHandle(video->wake); }
    DeleteCriticalSection(&video->guard);
    free(video->pixels);
    free(video);
}
