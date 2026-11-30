/*
 ** video_win32.h - 8 functions.
 ** video_decode_open - Open and configure a native Windows frame reader.
 ** video_decode_close - Release the current reader and its frame.
 ** video_decode_frame - Advance or seek and copy a frame into worker-owned RAM.
 ** video_seek - Reposition the source reader to a media timestamp.
 ** video_decode_trim - Find the included frame at a sample boundary.
 ** video_store_sample - Copy the media sample's pixels into the decoder cache.
 ** video_copy_pixels - Copy Media Foundation RGB32 into a top-down image.
 ** video_thread - Decode the most recent requested frame until shutdown.
 ** See also: video_decode_win32.c, video_worker_win32.c, video_frame_win32.c.
 */
#pragma once

#define COBJMACROS
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>

#include "producer_video.h"

typedef struct {
    IMFSourceReader* reader;
    char path[PRODUCER_PATH];
    u32* pixels;
    u32 width, height;
    size_t capacity;
    i32 stride;
    f64 duration, position;
    bool needs_seek;
} producer_decoder;

struct producer_video {
    HANDLE wake, worker;
    CRITICAL_SECTION guard;
    char requested_path[PRODUCER_PATH], frame_path[PRODUCER_PATH];
    f64 requested_time, duration, frame_time;
    producer_frame_range requested_range, frame_range;
    u64 serial, completed_serial, revision;
    u32* pixels;
    u32 width, height;
    bool stopping;
};

bool video_decode_open(producer_decoder* decoder, const char* path);
void video_decode_close(producer_decoder* decoder);
bool video_decode_frame(producer_decoder* decoder, f64 seconds);
bool video_seek(producer_decoder* decoder, f64 seconds);
bool video_decode_trim(producer_decoder* decoder, producer_frame_range range, producer_video* worker, u64 serial);
bool video_store_sample(producer_decoder* decoder, IMFSample* sample, LONGLONG time);
bool video_copy_pixels(IMFMediaBuffer* buffer, producer_decoder* decoder);
DWORD WINAPI video_thread(LPVOID parameter);
