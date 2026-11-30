/*
 ** render_win32.h - 10 functions.
 ** Internal Media Foundation encoder, frame composition and worker interfaces.
 ** See also: render_encoder_win32.c, render_work_win32.c.
 */
#pragma once
#include "producer_render.h"
#include "video_win32.h"
#include "producer_wave.h"

typedef struct {
    HANDLE thread;
    producer_app* snapshot;
    producer_render_row row;
    u64 started, cpu_at, cpu_ticks;
    volatile LONG state, progress, stop;
} producer_render_job;

typedef struct {
    IMFSinkWriter* writer;
    DWORD video, audio;
} producer_encoder;

typedef struct producer_render_picture producer_render_picture;

HRESULT producer_encoder_open(producer_encoder* encoder, const wchar_t* path, const producer_canvas* format);
HRESULT producer_encoder_sample(producer_encoder* encoder, DWORD track, const void* data, DWORD length,
                                LONGLONG start, LONGLONG duration);
void producer_convert_nv12(const u8* source, u32 stride, u32 width, u32 height, u8* yuv);
HRESULT producer_encoder_finish(producer_encoder* encoder);
producer_render_picture* producer_render_picture_create(producer_app* app, const producer_canvas* format);
void producer_render_picture_destroy(producer_render_picture* picture);
const u8* producer_render_frame(producer_render_picture* picture, f64 time, char error[128]);
bool producer_render_read_audio(producer_app* app, producer_pcm* tracks, char error[128], volatile LONG* stop);
void producer_render_mix(const producer_app* app, const producer_pcm* tracks, f64 time, i16* pcm, size_t frames);
DWORD WINAPI producer_render_worker(LPVOID parameter);
