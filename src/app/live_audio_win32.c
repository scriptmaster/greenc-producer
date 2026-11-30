/*
 ** live_audio_win32.c - 5 functions.
 ** live_audio_create - Allocate the final low-latency stereo output buffers.
 ** live_audio_open - Prepare the Windows audio device and short blocks.
 ** live_audio_destroy - Release all prepared blocks and the device.
 ** live_audio_flush - Stop outstanding blocks when leaving the workspace.
 ** live_audio_update - Queue the current two-deck mix.
 ** See also: live_mix.c, live_session.c, live_private.h.
 */

#include "live_private.h"
#include <windows.h>
#include <mmsystem.h>
#include <stdio.h>
#include <stdlib.h>

#define LIVE_AUDIO_FRAMES 960
#define LIVE_AUDIO_BLOCKS 3

struct live_audio {
    HWAVEOUT device;
    WAVEHDR blocks[LIVE_AUDIO_BLOCKS];
    i16 samples[LIVE_AUDIO_BLOCKS][LIVE_AUDIO_FRAMES * 2];
    size_t prepared, head;
    bool failed;
};

live_audio* live_audio_create(void) {
    return calloc(1, sizeof(live_audio));
}

static bool live_audio_open(live_audio* audio) {
    WAVEFORMATEX format = {.wFormatTag = WAVE_FORMAT_PCM, .nChannels = 2, .nSamplesPerSec = PRODUCER_AUDIO_RATE,
        .nAvgBytesPerSec = PRODUCER_AUDIO_RATE * 4, .nBlockAlign = 4, .wBitsPerSample = 16};
    if (waveOutOpen(&audio->device, WAVE_MAPPER, &format, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) { return false; }

    for (size_t i = 0; i < LIVE_AUDIO_BLOCKS; ++i) {
        audio->blocks[i].lpData = (char*)audio->samples[i];
        audio->blocks[i].dwBufferLength = sizeof(audio->samples[i]);
        if (waveOutPrepareHeader(audio->device, &audio->blocks[i], sizeof(WAVEHDR)) != MMSYSERR_NOERROR) { return false; }

        ++audio->prepared;
    }

    return true;
}

void live_audio_destroy(live_audio* audio) {
    if (!audio) { return; }

    if (audio->device) {
        waveOutReset(audio->device);
        for (size_t i = 0; i < audio->prepared; ++i) {
            waveOutUnprepareHeader(audio->device, &audio->blocks[i], sizeof(WAVEHDR));
        }
        waveOutClose(audio->device);
    }
    free(audio);
}

void live_audio_flush(live_audio* audio) {
    if (audio && audio->device) { waveOutReset(audio->device); }
}

bool live_audio_update(producer_live* live) {
    live_audio* audio = live->audio;
    if (!live->decks[0].playing && !live->decks[1].playing) { return false; }
    if (!audio || audio->failed) { return false; }

    if (!audio->device && !live_audio_open(audio)) { audio->failed = true; }
    for (size_t i = 0; i < LIVE_AUDIO_BLOCKS && !audio->failed; ++i) {
        WAVEHDR* block = &audio->blocks[audio->head];
        if ((block->dwFlags & WHDR_INQUEUE) || (!live->decks[0].playing && !live->decks[1].playing)) { break; }

        live_mix(live, audio->samples[audio->head], LIVE_AUDIO_FRAMES);
        audio->failed = waveOutWrite(audio->device, block, sizeof(WAVEHDR)) != MMSYSERR_NOERROR;
        audio->head = (audio->head + 1) % LIVE_AUDIO_BLOCKS;
    }
    if (audio->failed) {
        snprintf(live->status, sizeof(live->status), "Windows audio output is unavailable.");
        producer_live_pause(live);
    }

    return !audio->failed;
}
