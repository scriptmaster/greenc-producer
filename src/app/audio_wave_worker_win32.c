/*
 ** audio_wave_worker_win32.c - 5 functions.
 ** producer_wave_thread - Decode the most recent waveform request in the background.
 ** producer_wave_create - Allocate and start the waveform worker.
 ** producer_wave_destroy - Cancel the worker and close its native resources.
 ** producer_wave_request - Queue a source file without waiting for decoding.
 ** producer_wave_read - Copy the matching envelope and its revision.
 ** See also: audio_wave_win32.h, audio_wave_decode_win32.c.
 */

#include "audio_wave_win32.h"
#include <stdlib.h>
#include <string.h>

DWORD WINAPI producer_wave_thread(LPVOID parameter) {
    producer_wave* wave = parameter;
    if (FAILED(CoInitializeEx(NULL, COINIT_MULTITHREADED))) { return 1; }
    if (FAILED(MFStartup(MF_VERSION, MFSTARTUP_FULL))) {
        CoUninitialize();
        return 1;
    }

    while (WaitForSingleObject(wave->wake, INFINITE) == WAIT_OBJECT_0) {
        char path[PRODUCER_PATH];
        EnterCriticalSection(&wave->guard);
        bool stopping = wave->stopping;
        u64 version = wave->request;
        size_t pcm_limit = wave->pcm_limit ? wave->pcm_limit : 32u * 1024 * 1024;
        strcpy(path, wave->request_path);
        LeaveCriticalSection(&wave->guard);
        if (stopping) { break; }

        u16 peaks[PRODUCER_WAVE_BUCKETS] = {0};
        producer_pcm pcm = {0};
        f64 duration = 0;
        bool decoded = audio_wave_decode(wave, version, path, peaks, &pcm, &duration, pcm_limit, NULL);
        EnterCriticalSection(&wave->guard);
        if (version == wave->request && !wave->stopping) {
            memcpy(wave->peaks, peaks, sizeof(peaks));
            free((void*)wave->pcm.data);
            wave->pcm = pcm;
            pcm.data = NULL;
            wave->state = !decoded ? WAVE_UNAVAILABLE : wave->pcm.data ? WAVE_READY : WAVE_TOO_LARGE;
            wave->duration = duration;
            strcpy(wave->drawn_path, path);
            ++wave->revision;
        }
        LeaveCriticalSection(&wave->guard);
        free((void*)pcm.data);
    }
    MFShutdown();
    CoUninitialize();
    return 0;
}

producer_wave* producer_wave_create(void) {
    producer_wave* wave = calloc(1, sizeof(*wave));
    if (!wave) { return NULL; }

    InitializeCriticalSection(&wave->guard);
    wave->wake = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (wave->wake) { wave->worker = CreateThread(NULL, 0, producer_wave_thread, wave, 0, NULL); }
    if (!wave->worker) {
        producer_wave_destroy(wave);
        return NULL;
    }
    return wave;
}

void producer_wave_destroy(producer_wave* wave) {
    if (!wave) { return; }
    if (wave->worker) {
        EnterCriticalSection(&wave->guard);
        wave->stopping = true;
        LeaveCriticalSection(&wave->guard);
        SetEvent(wave->wake);
        WaitForSingleObject(wave->worker, INFINITE);
        CloseHandle(wave->worker);
    }
    if (wave->wake) { CloseHandle(wave->wake); }
    DeleteCriticalSection(&wave->guard);
    free((void*)wave->pcm.data);
    free(wave);
}

void producer_wave_request(producer_wave* wave, const char* path) {
    if (!wave || !path[0] || strlen(path) >= PRODUCER_PATH) { return; }

    EnterCriticalSection(&wave->guard);
    if (strcmp(wave->request_path, path)) {
        strcpy(wave->request_path, path);
        ++wave->request;
        if (strcmp(wave->drawn_path, path)) { SetEvent(wave->wake); }
    }
    LeaveCriticalSection(&wave->guard);
}

bool producer_wave_read(producer_wave* wave, const char* path, u16 samples[PRODUCER_WAVE_BUCKETS], u64* revision) {
    if (!wave) { return false; }

    EnterCriticalSection(&wave->guard);
    bool ready = samples && path && !strcmp(path, wave->drawn_path) && wave->state != WAVE_UNAVAILABLE;
    if (ready) { memcpy(samples, wave->peaks, sizeof(wave->peaks)); }
    if (revision) { *revision = wave->revision; }
    LeaveCriticalSection(&wave->guard);
    return ready;
}
