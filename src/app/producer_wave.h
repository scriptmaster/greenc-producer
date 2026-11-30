/*
 ** producer_wave.h - 9 functions.
 ** producer_wave_create - Start a background waveform decoder.
 ** producer_wave_destroy - Stop the decoder and release its source data.
 ** producer_wave_request - Decode envelope peaks for a selected file.
 ** producer_wave_read - Read the current matching waveform and its revision.
 ** producer_wave_acquire - Borrow the selected source PCM during a mix pass.
 ** producer_wave_release - End the short borrowed PCM lifetime.
 ** producer_wave_bytes - Return the resident PCM bytes.
 ** producer_wave_state - Report when a requested source can play or lacks preview audio.
 ** producer_wave_set_limit - Set the PCM memory budget for this decoder.
 ** See also: audio_wave_win32.h, audio_wave_decode_win32.c, audio_wave_worker_win32.c.
 */
#pragma once

#include "producer.h"

#define PRODUCER_WAVE_BUCKETS 512

typedef struct {
    const i16* data;
    size_t frames;
    u32 rate, channels;
} producer_pcm;

typedef enum { WAVE_PENDING, WAVE_READY, WAVE_UNAVAILABLE, WAVE_TOO_LARGE } producer_wave_status;

producer_wave* producer_wave_create(void);
void producer_wave_set_limit(producer_wave* wave, size_t bytes);
void producer_wave_destroy(producer_wave* wave);
void producer_wave_request(producer_wave* wave, const char* path);
bool producer_wave_read(producer_wave* wave, const char* path, u16 samples[PRODUCER_WAVE_BUCKETS], u64* revision);
bool producer_wave_acquire(producer_wave* wave, const char* path, producer_pcm* pcm);
void producer_wave_release(producer_wave* wave);
size_t producer_wave_bytes(producer_wave* wave);
producer_wave_status producer_wave_state(producer_wave* wave, const char* path, f64* duration);
