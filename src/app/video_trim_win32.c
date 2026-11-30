/*
 ** video_trim_win32.c - 5 functions.
 ** video_store_sample - Copy the selected Windows media sample into RAM.
 ** video_trim_work_allowed - Stop stale or over-budget trim work.
 ** video_scan_trim - Find the first or last sample in the marked interval.
 ** video_decode_trim - Resolve a trim boundary using native frame timestamps.
 ** producer_video_paint_trim - Display the inspected boundary frame.
 ** See also: video_decode_win32.c, video_worker_win32.c, producer_sampling.c.
 */

#include "video_win32.h"
#include "producer_paint.h"
#include "producer_view.h"
#include <math.h>
#include <string.h>

typedef enum { TRIM_EMPTY, TRIM_READY, TRIM_STOPPED } trim_result;
typedef struct {
    producer_video* worker;
    u64 serial, deadline;
    size_t reads;
} trim_budget;

bool video_store_sample(producer_decoder* decoder, IMFSample* sample, LONGLONG time) {
    IMFMediaBuffer* buffer = NULL;
    DWORD count = 0;
    HRESULT result = SUCCEEDED(IMFSample_GetBufferCount(sample, &count)) && count == 1 ?
        IMFSample_GetBufferByIndex(sample, 0, &buffer) : IMFSample_ConvertToContiguousBuffer(sample, &buffer);
    if (FAILED(result)) { return false; }

    bool copied = video_copy_pixels(buffer, decoder);
    IMFMediaBuffer_Release(buffer);
    if (copied) { decoder->position = (f64)time / 10000000.0; }
    return copied;
}

static bool video_trim_work_allowed(const trim_budget* budget) {
    if (!budget->reads || GetTickCount64() >= budget->deadline) { return false; }
    if (!budget->worker) { return true; }

    producer_video* worker = budget->worker;
    EnterCriticalSection(&worker->guard);
    bool current = !worker->stopping && worker->serial == budget->serial;
    LeaveCriticalSection(&worker->guard);
    return current;
}

static trim_result video_scan_trim(producer_decoder* decoder, producer_frame_range range, f64 seek, trim_budget* budget) {
    if (!video_trim_work_allowed(budget) || !video_seek(decoder, seek)) { return TRIM_STOPPED; }

    IMFSample* chosen = NULL;
    LONGLONG chosen_time = 0;
    bool reached_boundary = false;
    while (video_trim_work_allowed(budget)) {
        --budget->reads;
        DWORD flags = 0;
        LONGLONG time = 0;
        IMFSample* sample = NULL;
        HRESULT result = IMFSourceReader_ReadSample(decoder->reader, MF_SOURCE_READER_FIRST_VIDEO_STREAM,
            0, NULL, &flags, &time, &sample);
        f64 stamp = (f64)time / 10000000.0;
        bool at_end = sample && stamp >= range.end;
        if (SUCCEEDED(result) && sample && stamp >= range.start && !at_end) {
            if (chosen) { IMFSample_Release(chosen); }
            chosen = sample;
            chosen_time = time;
        } else if (sample) {
            IMFSample_Release(sample);
        }
        if (FAILED(result)) { break; }
        if ((range.edge == FRAME_TRIM_IN && chosen) || (flags & MF_SOURCE_READERF_ENDOFSTREAM) || at_end) {
            reached_boundary = true;
            break;
        }
    }

    trim_result status = reached_boundary ? TRIM_EMPTY : TRIM_STOPPED;
    if (chosen) {
        if (reached_boundary) { status = video_store_sample(decoder, chosen, chosen_time) ? TRIM_READY : TRIM_STOPPED; }
        IMFSample_Release(chosen);
    }
    return status;
}

bool video_decode_trim(producer_decoder* decoder, producer_frame_range range, producer_video* worker, u64 serial) {
    if (range.end <= range.start) { return false; }

    // A long range usually needs only a seek near Out. Search from In if a sparse stream has no frame there.
    f64 first = fmax(0, range.start - .05);
    f64 seek = range.edge == FRAME_TRIM_OUT ? fmax(first, range.end - 1) : first;
    decoder->needs_seek = true;
    trim_budget budget = {.worker = worker, .serial = serial, .deadline = GetTickCount64() + 1500, .reads = 960};
    trim_result result = video_scan_trim(decoder, range, seek, &budget);
    if (result == TRIM_EMPTY && seek > first) { result = video_scan_trim(decoder, range, first, &budget); }
    return result == TRIM_READY;
}

void producer_video_paint_trim(producer_video* video, const char* path, producer_frame_range range,
                               producer_painter* target, producer_rect area) {
    if (!video || area.w <= 0 || area.h <= 0) { return; }

    EnterCriticalSection(&video->guard);
    bool ready = video->pixels && !strcmp(path, video->frame_path) && video->frame_range.edge == range.edge;
    bool exact = ready && video->frame_range.start == range.start && video->frame_range.end == range.end;
    bool settled = !strcmp(path, video->requested_path) && video->completed_serial == video->serial &&
        video->requested_range.edge == range.edge && video->requested_range.start == range.start &&
        video->requested_range.end == range.end;
    if (exact || (ready && !settled && video->frame_time >= range.start && video->frame_time < range.end)) {
        producer_texture(target, video->pixels, video->width, video->height, video, video->revision, area, false);
    }
    LeaveCriticalSection(&video->guard);
    if (!exact) {
        producer_text(target, area, settled ? "No trim frame available" : "Seeking frame…", COLOR_INK, true);
    }
}
