/*
 ** audio_wave_win32.h - 3 functions.
 ** audio_wave_read_pcm - Decode from a reader configured for 16-bit interleaved PCM.
 ** audio_wave_decode - Read source PCM and reduce it to visible waveform peaks.
 ** producer_wave_thread - Own the waveform worker and Media Foundation session.
 ** See also: audio_wave_decode_win32.c, audio_wave_worker_win32.c.
 */
#pragma once

#include "video_win32.h"
#include "producer_wave.h"

struct producer_wave {
    HANDLE wake, worker;
    CRITICAL_SECTION guard;
    char request_path[PRODUCER_PATH], drawn_path[PRODUCER_PATH];
    u16 peaks[PRODUCER_WAVE_BUCKETS];
    producer_pcm pcm;
    producer_wave_status state;
    f64 duration;
    size_t pcm_limit;
    u64 request, revision;
    bool stopping;
};

bool audio_wave_read_pcm(IMFSourceReader* reader, producer_wave* wave, u64 version, u16 peaks[PRODUCER_WAVE_BUCKETS],
                         producer_pcm* preview, f64 duration, size_t limit, volatile LONG* stop);
bool audio_wave_decode(producer_wave* wave, u64 version, const char* path, u16 peaks[PRODUCER_WAVE_BUCKETS],
                       producer_pcm* preview, f64* duration, size_t limit, volatile LONG* stop);
DWORD WINAPI producer_wave_thread(LPVOID parameter);
