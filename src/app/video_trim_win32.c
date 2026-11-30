/*
 ** video_trim_win32.c - 4 functions.
 ** video_store_sample - Copy the selected Windows media sample into RAM.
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

static bool video_scan_trim(producer_decoder* decoder, producer_frame_range range, f64 seek) {
    if (!video_seek(decoder, seek)) { return false; }

    IMFSample* chosen = NULL;
    LONGLONG chosen_time = 0;
    HRESULT result;
    for (;;) {
        DWORD flags = 0;
        LONGLONG time = 0;
        IMFSample* sample = NULL;
        result = IMFSourceReader_ReadSample(decoder->reader, MF_SOURCE_READER_FIRST_VIDEO_STREAM,
            0, NULL, &flags, &time, &sample);
        f64 stamp = (f64)time / 10000000.0;
        bool at_end = sample && stamp >= range.end;
        if (SUCCEEDED(result) && sample && stamp >= range.start && !at_end) {
            if (chosen) { IMFSample_Release(chosen); }
            chosen = sample;
            chosen_time = time;
            if (range.edge == FRAME_TRIM_IN) { break; }
        } else if (sample) {
            IMFSample_Release(sample);
        }
        if (FAILED(result) || (flags & MF_SOURCE_READERF_ENDOFSTREAM) || at_end) { break; }
    }

    if (!chosen) { return false; }
    bool copied = SUCCEEDED(result) && video_store_sample(decoder, chosen, chosen_time);
    IMFSample_Release(chosen);
    return copied;
}

bool video_decode_trim(producer_decoder* decoder, producer_frame_range range) {
    if (range.end <= range.start) { return false; }

    // A long range usually needs only a seek near Out. Search from In if a sparse stream has no frame there.
    f64 first = fmax(0, range.start - .05);
    f64 seek = range.edge == FRAME_TRIM_OUT ? fmax(first, range.end - 1) : first;
    decoder->needs_seek = true;
    return video_scan_trim(decoder, range, seek) || (seek > first && video_scan_trim(decoder, range, first));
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
        producer_text(target, area, settled ? "No included video frame" : "Seeking frame…", COLOR_INK, true);
    }
}
