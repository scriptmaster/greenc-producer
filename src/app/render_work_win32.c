/*
 ** render_work_win32.c - 4 functions.
 ** Render an immutable composition into a local MP4 or lossless WAV.
 ** See also: render_encoder_win32.c, render_queue_win32.c.
 */
#include "render_win32.h"
#include "producer_audio.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    char riff[4]; u32 size; char wave[4], fmt[4]; u32 fmt_size;
    u16 format, channels; u32 rate, bitrate; u16 alignment, bits;
    char data[4]; u32 data_size;
} wav_header;
_Static_assert(sizeof(wav_header) == 44, "PCM WAV header");

static FILE* render_wav_open(const wchar_t* path, u64 samples) {
    if (samples > (UINT32_MAX - 36) / 4) { return NULL; }

    FILE* file = _wfopen(path, L"wbx");
    if (!file) { return NULL; }

    wav_header header = {"RIFF", (u32)samples * 4 + 36, "WAVE", "fmt ", 16, 1, 2,
        PRODUCER_AUDIO_RATE, PRODUCER_AUDIO_RATE * 4, 4, 16, "data", (u32)samples * 4};
    if (fwrite(&header, sizeof(header), 1, file) != 1) {
        fclose(file);
        return NULL;
    }
    return file;
}

static HRESULT render_samples(producer_render_job* job, const wchar_t* path, const producer_pcm* tracks) {
    producer_app* app = job->snapshot;
    bool wav = job->row.wav;
    const producer_canvas* format = &producer_canvases[wav ? 0 : job->row.canvas];
    producer_render_picture* picture = wav ? NULL : producer_render_picture_create(app, format);
    producer_encoder encoder = {0};
    u64 samples = (u64)ceil(app->project.end * PRODUCER_AUDIO_RATE);
    u64 frames = (samples + PRODUCER_AUDIO_BLOCK - 1) / PRODUCER_AUDIO_BLOCK;
    FILE* file = wav ? render_wav_open(path, samples) : NULL;
    HRESULT hr = wav ? (file ? S_OK : E_FAIL) : picture ? producer_encoder_open(&encoder, path, format) : E_OUTOFMEMORY;
    if (SUCCEEDED(hr)) { InterlockedExchange(&job->state, RENDER_ENCODING); }
    for (u64 frame = 0; SUCCEEDED(hr) && frame < frames; ++frame) {
        if (InterlockedCompareExchange(&job->stop, 0, 0)) { hr = HRESULT_FROM_WIN32(ERROR_CANCELLED); break; }

        i16 pcm[PRODUCER_AUDIO_BLOCK * 2];
        size_t count = (size_t)(samples - frame * PRODUCER_AUDIO_BLOCK);
        if (count > PRODUCER_AUDIO_BLOCK) { count = PRODUCER_AUDIO_BLOCK; }
        producer_render_mix(app, tracks, (f64)frame / 30, pcm, count);
        if (wav) {
            if (fwrite(pcm, sizeof(i16) * 2, count, file) != count) { hr = E_FAIL; }
        } else {
            const u8* video = producer_render_frame(picture, (f64)frame / 30, job->row.message);
            if (!video) { hr = E_FAIL; break; }

            LONGLONG start = (LONGLONG)(frame * 10000000 / 30);
            LONGLONG stop = (LONGLONG)((frame + 1) * 10000000 / 30);
            hr = producer_encoder_sample(&encoder, encoder.video, video, format->width * format->height * 3 / 2,
                start, stop - start);
            if (SUCCEEDED(hr)) {
                LONGLONG audio_stop = (LONGLONG)((frame * PRODUCER_AUDIO_BLOCK + count) * 10000000 / PRODUCER_AUDIO_RATE);
                hr = producer_encoder_sample(&encoder, encoder.audio, pcm, (DWORD)(count * 4), start, audio_stop - start);
            }
        }
        InterlockedExchange(&job->progress, (LONG)((frame + 1) * 990 / frames));
    }
    if (SUCCEEDED(hr)) { InterlockedExchange(&job->state, RENDER_FINISHING); }
    if (encoder.writer) {
        HRESULT finish = producer_encoder_finish(&encoder);
        if (SUCCEEDED(hr)) { hr = finish; }
    }
    if (file && fclose(file) != 0 && SUCCEEDED(hr)) { hr = E_FAIL; }
    producer_render_picture_destroy(picture);
    return hr;
}

static HRESULT render_file(producer_render_job* job) {
    wchar_t path[PRODUCER_PATH], tmp[PRODUCER_PATH];
    char output[PRODUCER_PATH];
    if (!producer_path(job->snapshot->folder, job->row.file, output) ||
        !MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, output, -1, path, PRODUCER_PATH)) {
        return HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE);
    }

    i32 length = swprintf(tmp, PRODUCER_PATH, L"%ls.partial.%ls", path, job->row.wav ? L"wav" : L"mp4");
    if (length < 0 || length >= PRODUCER_PATH) { return HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE); }
    producer_pcm* tracks = calloc(PRODUCER_MAX_ITEMS, sizeof(*tracks));
    if (!tracks) { return E_OUTOFMEMORY; }

    bool decoded = producer_render_read_audio(job->snapshot, tracks, job->row.message, &job->stop);
    HRESULT hr = E_FAIL;
    if (InterlockedCompareExchange(&job->stop, 0, 0)) {
        hr = HRESULT_FROM_WIN32(ERROR_CANCELLED);
    } else if (decoded) {
        hr = render_samples(job, tmp, tracks);
    }
    for (size_t i = 0; i < job->snapshot->project.source_count; ++i) { free((void*)tracks[i].data); }
    free(tracks);
    if (SUCCEEDED(hr) && !MoveFileExW(tmp, path, MOVEFILE_WRITE_THROUGH)) { hr = HRESULT_FROM_WIN32(GetLastError()); }
    if (FAILED(hr)) { DeleteFileW(tmp); }
    return hr;
}

DWORD WINAPI producer_render_worker(LPVOID parameter) {
    producer_render_job* job = parameter;
    HRESULT hr = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    if (SUCCEEDED(hr)) {
        hr = MFStartup(MF_VERSION, MFSTARTUP_FULL);
        if (SUCCEEDED(hr)) {
            hr = render_file(job);
            MFShutdown();
        }
        CoUninitialize();
    }
    if (FAILED(hr) && !job->row.message[0]) {
        snprintf(job->row.message, sizeof(job->row.message), "Export failed (Windows media error %08lx).", (unsigned long)hr);
    }
    if (SUCCEEDED(hr)) { InterlockedExchange(&job->progress, 1000); }
    InterlockedExchange(&job->state, SUCCEEDED(hr) ? RENDER_DONE :
        hr == HRESULT_FROM_WIN32(ERROR_CANCELLED) ? RENDER_CANCELLED : RENDER_FAILED);
    return 0;
}
