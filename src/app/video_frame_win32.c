/*
 ** video_frame_win32.c - 3 functions.
 ** video_copy_pixels - Store decoded pixels with a top-down row order.
 ** producer_video_paint - Scale the matching resident frame into a view.
 ** producer_video_size - Return decoded size and duration for buffer displays.
 ** See also: producer_video.h, video_win32.h.
 */

#include "video_win32.h"
#include "producer_paint.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

bool video_copy_pixels(IMFMediaBuffer* buffer, producer_decoder* decoder) {
    size_t width = decoder->width, height = decoder->height;
    size_t bytes = width * height * sizeof(u32);
    if (decoder->capacity < bytes) {
        u32* changed = realloc(decoder->pixels, bytes);
        if (!changed) { return false; }
        decoder->pixels = changed;
        decoder->capacity = bytes;
    }

    BYTE* scan = NULL;
    LONG stride = 0;
    IMF2DBuffer* image = NULL;
    if (SUCCEEDED(IMFMediaBuffer_QueryInterface(buffer, &IID_IMF2DBuffer, (void**)&image))) {
        HRESULT result = IMF2DBuffer_Lock2D(image, &scan, &stride);
        if (SUCCEEDED(result)) {
            for (size_t y = 0; y < height; ++y) {
                memcpy(decoder->pixels + y * width, scan + (ptrdiff_t)y * stride, width * sizeof(u32));
            }
            IMF2DBuffer_Unlock2D(image);
        }
        IMF2DBuffer_Release(image);
        return SUCCEEDED(result);
    }

    DWORD length = 0;
    if (FAILED(IMFMediaBuffer_Lock(buffer, &scan, NULL, &length))) { return false; }

    size_t row_size = width * sizeof(u32);
    size_t step = (size_t)llabs(decoder->stride);
    if (length % height == 0 && length / height >= row_size && length / height > step) { step = length / height; }
    if (step < row_size) { step = row_size; }
    bool copied = length >= (height - 1) * step + row_size;
    if (copied) {
        for (size_t y = 0; y < height; ++y) {
            size_t source_y = decoder->stride > 0 ? y : height - y - 1;
            memcpy(decoder->pixels + y * width, scan + source_y * step, row_size);
        }
    }
    IMFMediaBuffer_Unlock(buffer);
    return copied;
}

bool producer_video_paint(producer_video* video, const char* path, producer_painter* target, producer_rect area,
                          bool cover) {
    if (!video || area.w <= 0 || area.h <= 0) { return false; }

    bool drawn = false;
    EnterCriticalSection(&video->guard);
    if (video->pixels && !strcmp(path, video->frame_path)) {
        producer_texture(target, video->pixels, video->width, video->height, video, video->revision, area, cover);
        drawn = true;
    }
    LeaveCriticalSection(&video->guard);
    return drawn;
}

bool producer_video_compose(producer_video* video, const char* path, f64 seconds,
                            producer_painter* target, producer_rect viewport, producer_transform transform, f64 opacity) {
    if (!video || viewport.w <= 0 || viewport.h <= 0 || opacity <= 0) { return false; }

    EnterCriticalSection(&video->guard);
    bool ready = video->pixels && !strcmp(path, video->frame_path) && fabs(seconds - video->frame_time) <= .16;
    if (ready) {
        producer_texture_compose(target, video->pixels, video->width, video->height, video, video->revision,
            viewport, transform, opacity, true);
    }
    LeaveCriticalSection(&video->guard);

    return ready;
}

bool producer_video_hold(producer_video* video, const char* path, f64 start, f64 end,
                         producer_painter* target, producer_rect viewport, producer_transform transform, bool cover) {
    if (!video || viewport.w <= 0 || viewport.h <= 0) { return false; }

    EnterCriticalSection(&video->guard);
    bool ready = video->pixels && !strcmp(path, video->frame_path) &&
        video->frame_time >= start - .034 && video->frame_time <= end + .034;
    if (ready) {
        producer_texture_compose(target, video->pixels, video->width, video->height, video, video->revision,
            viewport, transform, 1, cover);
    }
    LeaveCriticalSection(&video->guard);
    return ready;
}

bool producer_video_position(producer_video* video, const char* path, f64* position) {
    if (!video) { return false; }
    EnterCriticalSection(&video->guard);
    bool ready = video->pixels && video->frame_range.edge == FRAME_PLAYBACK && !strcmp(path, video->frame_path);
    if (ready) { *position = video->frame_time; }
    LeaveCriticalSection(&video->guard);
    return ready;
}

bool producer_video_dimensions(producer_video* video, u32* width, u32* height) {
    if (!video) { return false; }

    EnterCriticalSection(&video->guard);
    *width = video->width;
    *height = video->height;
    LeaveCriticalSection(&video->guard);

    return *width && *height;
}

size_t producer_video_size(producer_video* video, const char* path, f64* duration, u64* revision) {
    if (!video) { return 0; }

    EnterCriticalSection(&video->guard);
    size_t bytes = (size_t)video->width * video->height * sizeof(u32);
    if (duration && path && !strcmp(path, video->frame_path)) { *duration = video->duration; }
    if (revision) { *revision = video->revision; }
    LeaveCriticalSection(&video->guard);
    return bytes;
}
