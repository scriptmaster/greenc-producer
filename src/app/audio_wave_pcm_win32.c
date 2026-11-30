/*
 ** audio_wave_pcm_win32.c - 5 functions.
 ** producer_wave_acquire - Borrow the matching decoded PCM with its lock held.
 ** producer_wave_release - Release a successful PCM borrow.
 ** producer_wave_bytes - Report the selected source's resident PCM size.
 ** producer_wave_state - Report playback readiness and known duration.
 ** producer_wave_set_limit - Set a decoder-specific PCM memory budget.
 ** See also: producer_wave.h, audio_wave_worker_win32.c.
 */

#include "audio_wave_win32.h"
#include <string.h>

void producer_wave_set_limit(producer_wave* wave, size_t bytes) {
    if (!wave) { return; }

    EnterCriticalSection(&wave->guard);
    wave->pcm_limit = bytes;
    LeaveCriticalSection(&wave->guard);
}

bool producer_wave_acquire(producer_wave* wave, const char* path, producer_pcm* pcm) {
    if (!wave) { return false; }

    EnterCriticalSection(&wave->guard);
    if (wave->pcm.data && !strcmp(path, wave->drawn_path)) {
        *pcm = wave->pcm;
        return true;
    }
    LeaveCriticalSection(&wave->guard);
    return false;
}

void producer_wave_release(producer_wave* wave) {
    LeaveCriticalSection(&wave->guard);
}

size_t producer_wave_bytes(producer_wave* wave) {
    if (!wave) { return 0; }

    EnterCriticalSection(&wave->guard);
    size_t bytes = wave->pcm.frames * wave->pcm.channels * sizeof(i16);
    LeaveCriticalSection(&wave->guard);
    return bytes;
}

producer_wave_status producer_wave_state(producer_wave* wave, const char* path, f64* duration) {
    if (!wave) { return WAVE_UNAVAILABLE; }
    EnterCriticalSection(&wave->guard);
    producer_wave_status state = WAVE_PENDING;
    if (path && !strcmp(path, wave->drawn_path)) {
        state = wave->state;
        if (duration) { *duration = wave->duration; }
    }
    LeaveCriticalSection(&wave->guard);
    return state;
}
