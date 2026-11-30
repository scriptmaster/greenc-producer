/*
 ** video_request_win32.c - 3 functions.
 ** video_request - Replace the worker's queued frame request.
 ** producer_video_request - Request a frame for ordinary preview or playback.
 ** producer_video_request_trim - Request an exact frame at a trim boundary.
 ** See also: video_win32.h, video_worker_win32.c, video_trim_win32.c.
 */

#include "video_win32.h"
#include <math.h>
#include <string.h>

static void video_request(producer_video* video, const char* path, f64 seconds, producer_frame_range range) {
    if (!video || !path[0] || strlen(path) >= PRODUCER_PATH) { return; }

    EnterCriticalSection(&video->guard);
    bool changed = range.edge == FRAME_PLAYBACK ? fabs(seconds - video->requested_time) >= .014 :
        range.start != video->requested_range.start || range.end != video->requested_range.end;

    if (strcmp(video->requested_path, path) || range.edge != video->requested_range.edge || changed) {
        strcpy(video->requested_path, path);
        video->requested_time = seconds;
        video->requested_range = range;
        ++video->serial;
        SetEvent(video->wake);
    }

    LeaveCriticalSection(&video->guard);
}

void producer_video_request(producer_video* video, const char* path, f64 seconds) {
    video_request(video, path, seconds, (producer_frame_range){0});
}

void producer_video_request_trim(producer_video* video, const char* path, producer_frame_range range) {
    video_request(video, path, 0, range);
}
