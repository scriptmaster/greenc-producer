/*
 ** audio_output_win32.c - 5 functions.
 ** audio_open_device - Prepare a fixed pool of native output buffers.
 ** audio_stop - Drop queued preview samples on pause or seek.
 ** producer_audio_create - Allocate native audio output state.
 ** producer_audio_destroy - Shutdown output before releasing the buffer pool.
 ** producer_audio_update - Queue upcoming stereo blocks from decoded RAM.
 ** See also: producer_audio.h, producer_audio_mix.c.
 */

#include "producer_audio.h"
#include "producer_transport.h"
#include "producer_view.h"
#include <windows.h>
#include <mmsystem.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define AUDIO_FRAMES PRODUCER_AUDIO_BLOCK
#define AUDIO_BUFFERS 3

struct producer_audio {
    HWAVEOUT device;
    WAVEHDR header[AUDIO_BUFFERS];
    i16 samples[AUDIO_BUFFERS][AUDIO_FRAMES * 2];
    f64 origin, next;
    u64 revision;
    producer_transport focus;
    bool active, output_failed;
};

static MMRESULT audio_open_device(producer_audio* audio) {
    WAVEFORMATEX format = {.wFormatTag = WAVE_FORMAT_PCM, .nChannels = 2, .nSamplesPerSec = PRODUCER_AUDIO_RATE,
        .nAvgBytesPerSec = PRODUCER_AUDIO_RATE * 4, .nBlockAlign = 4, .wBitsPerSample = 16};
    MMRESULT status = waveOutOpen(&audio->device, WAVE_MAPPER, &format, 0, 0, CALLBACK_NULL);
    if (status != MMSYSERR_NOERROR) { return status; }

    for (size_t i = 0; i < AUDIO_BUFFERS; ++i) {
        audio->header[i].lpData = (char*)audio->samples[i];
        audio->header[i].dwBufferLength = sizeof(audio->samples[i]);
        status = waveOutPrepareHeader(audio->device, &audio->header[i], sizeof(WAVEHDR));
        if (status != MMSYSERR_NOERROR) {
            for (size_t j = 0; j < i; ++j) { waveOutUnprepareHeader(audio->device, &audio->header[j], sizeof(WAVEHDR)); }
            waveOutClose(audio->device);
            audio->device = NULL;
            return status;
        }
    }
    return MMSYSERR_NOERROR;
}

static void audio_stop(producer_audio* audio) {
    if (audio->active && audio->device) { waveOutReset(audio->device); }
    audio->active = false;
}

producer_audio* producer_audio_create(void) {
    return calloc(1, sizeof(producer_audio));
}

void producer_audio_destroy(producer_audio* audio) {
    if (!audio) { return; }

    audio_stop(audio);
    if (audio->device) {
        for (size_t i = 0; i < AUDIO_BUFFERS; ++i) {
            waveOutUnprepareHeader(audio->device, &audio->header[i], sizeof(WAVEHDR));
        }
        waveOutClose(audio->device);
    }
    free(audio);
}

bool producer_audio_position(const producer_app* app, f64* position) {
    const producer_audio* audio = app->audio_output;
    if (!audio || !audio->active || audio->focus != app->focus ||
        audio->revision != app->transport_revision) { return false; }

    MMTIME time = {.wType = TIME_SAMPLES};
    if (waveOutGetPosition(audio->device, &time, sizeof(time)) != MMSYSERR_NOERROR) { return false; }
    f64 elapsed = 0;
    switch (time.wType) {
        case TIME_SAMPLES: elapsed = (f64)time.u.sample / PRODUCER_AUDIO_RATE; break;
        case TIME_BYTES: elapsed = (f64)time.u.cb / (PRODUCER_AUDIO_RATE * 4); break;
        case TIME_MS: elapsed = (f64)time.u.ms / 1000; break;
        default: return false;
    }

    *position = fmin(audio->origin + elapsed, audio->next);
    return true;
}

static bool audio_wait_for_video(const producer_app* app) {
    if (!app->cut_video || ui_time_ms() >= app->video_wait_until) { return false; }

    size_t source = app->source;
    f64 expected = app->cut_head;
    if (app->focus == PREVIEW_TIMELINE) {
        const producer_clip* clip = producer_active_video(app);
        if (!clip) { return false; }

        source = clip->source;
        expected = producer_media_time(clip->start, clip->end, app->playhead - clip->at);
    } else if (app->focus != PREVIEW_CUT || source >= app->project.source_count || !producer_sample_range(app).video) {
        return false;
    }

    char path[PRODUCER_PATH];
    if (!producer_path(app->folder, app->project.sources[source].file, path)) { return false; }

    f64 actual = 0;
    if (app->focus == PREVIEW_CUT && !producer_video_position(app->source_video, path, &actual)) {
        const char* extension = strrchr(path, '.');
        if (!extension || (_stricmp(extension, ".mp4") && _stricmp(extension, ".mov") && _stricmp(extension, ".m4v") &&
            _stricmp(extension, ".wmv") && _stricmp(extension, ".avi") && _stricmp(extension, ".mkv") &&
            _stricmp(extension, ".webm"))) { return false; }
    }

    return !producer_video_position(app->cut_video, path, &actual) || fabs(actual - expected) > .075;
}

void producer_audio_update(producer_app* app) {
    producer_audio* audio = app->audio_output;
    if (!audio) { return; }
    if (!app->playing) {
        audio_stop(audio);
        audio->output_failed = false;
        app->waiting_audio = false;
        return;
    }

    if (audio->active && (audio->focus != app->focus || audio->revision != app->transport_revision)) {
        audio_stop(audio);
    }

    bool timeline = app->focus == PREVIEW_TIMELINE;
    f64 clock = timeline ? app->playhead : app->focus == PREVIEW_AUDIO ? app->audio_editor.head :
        app->focus == PREVIEW_SOURCE ? app->source_head : app->cut_elapsed;
    size_t source = timeline ? producer_audio_timeline_source(app, audio->active ? audio->next : clock, .33) :
        app->focus == PREVIEW_AUDIO ? DATA_JSON_NONE : app->source;
    if (app->focus == PREVIEW_CUT && !producer_sample_range(app).audio) {
        source = DATA_JSON_NONE;
    }
    producer_pcm pcm = {0};
    bool borrowed = false;
    producer_wave_status state = WAVE_UNAVAILABLE;
    if (source < app->project.source_count) {
        char path[PRODUCER_PATH];
        if (producer_path(app->folder, app->project.sources[source].file, path)) {
            producer_wave_request(app->waveform, path);
            state = producer_wave_state(app->waveform, path, NULL);
            if (state == WAVE_READY) { borrowed = producer_wave_acquire(app->waveform, path, &pcm); }
        }
        if (app->waiting_audio && state == WAVE_PENDING) {
            if (strcmp(app->status, "Buffering preview audio...")) { producer_status(app, "Buffering preview audio..."); }
            audio_stop(audio);
            return;
        }
    }
    if (app->waiting_audio && audio_wait_for_video(app)) {
        if (borrowed) { producer_wave_release(app->waveform); }
        return;
    }
    if (app->waiting_audio) {
        app->waiting_audio = false;
        app->tick = ui_time_ms();
        if (source < app->project.source_count && state != WAVE_READY) {
            producer_status(app, state == WAVE_TOO_LARGE ? "Source audio exceeds the preview PCM buffer." :
                "Windows could not decode audio from this source.");
        } else if (!strcmp(app->status, "Buffering preview audio...")) {
            producer_status(app, "");
        }
    }

    if (!borrowed && !timeline && app->focus != PREVIEW_AUDIO) {
        audio_stop(audio);
        return;
    }
    if (!audio->device && !audio->output_failed) {
        MMRESULT status = audio_open_device(audio);
        if (status != MMSYSERR_NOERROR) {
            char message[72];
            snprintf(message, sizeof(message), "Windows audio output could not open (error %u).", (u32)status);
            producer_status(app, message);
            audio->output_failed = true;
        }
    }
    if (audio->output_failed) {
        if (borrowed) { producer_wave_release(app->waveform); }
        return;
    }
    if (!audio->active) {
        audio->active = true;
        audio->origin = audio->next = clock;
        audio->revision = app->transport_revision;
        audio->focus = app->focus;
    }
    for (size_t i = 0; i < AUDIO_BUFFERS; ++i) {
        if (audio->header[i].dwFlags & WHDR_INQUEUE) { continue; }

        if (timeline) {
            producer_audio_timeline_mix(app, borrowed ? &pcm : NULL, source, audio->next, audio->samples[i], AUDIO_FRAMES);
        } else {
            producer_audio_mix(app, borrowed ? &pcm : NULL, audio->next, audio->samples[i], AUDIO_FRAMES);
        }
        MMRESULT status = waveOutWrite(audio->device, &audio->header[i], sizeof(WAVEHDR));
        if (status != MMSYSERR_NOERROR) {
            char message[72];
            snprintf(message, sizeof(message), "Windows rejected the preview audio (error %u).", (u32)status);
            producer_status(app, message);
            audio_stop(audio);
            audio->output_failed = true;
            break;
        }
        audio->next += (f64)AUDIO_FRAMES / PRODUCER_AUDIO_RATE;
    }
    if (borrowed) { producer_wave_release(app->waveform); }
}
