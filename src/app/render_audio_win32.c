/*
 ** render_audio_win32.c - 2 functions.
 ** Decode source audio and mix it with the existing timeline instruments.
 ** See also: audio_wave_decode_win32.c, producer_audio_mix.c.
 */
#include "render_win32.h"
#include "audio_wave_win32.h"
#include "producer_audio.h"
#include "producer_transport.h"
#include <math.h>
#include <stdio.h>

bool producer_render_read_audio(producer_app* app, producer_pcm* tracks, char error[128], volatile LONG* stop) {
    bool used[PRODUCER_MAX_ITEMS] = {0};
    for (size_t i = 0; i < app->project.clip_count; ++i) {
        const producer_clip* clip = &app->project.clips[i];
        if (clip->audio && !clip->music && clip->source < app->project.source_count) { used[clip->source] = true; }
    }
    size_t remaining = 256u * 1024 * 1024;
    for (size_t i = 0; i < app->project.source_count; ++i) {
        if (InterlockedCompareExchange(stop, 0, 0)) { return false; }
        if (!used[i]) { continue; }
        char path[PRODUCER_PATH];
        wchar_t wide[PRODUCER_PATH];
        f64 duration = 0;
        if (!producer_path(app->folder, app->project.sources[i].file, path) ||
            !MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, wide, PRODUCER_PATH) ||
            GetFileAttributesW(wide) == INVALID_FILE_ATTRIBUTES) {
            snprintf(error, 128, "Source file missing: %.99s", app->project.sources[i].file);
            return false;
        }
        if (!audio_wave_decode(NULL, 0, path, NULL, &tracks[i], &duration, remaining, stop)) { continue; }
        if (!tracks[i].data) {
            snprintf(error, 128, "Audio exceeds this export's decoded audio budget: %.74s", app->project.sources[i].file);
            return false;
        }
        remaining -= tracks[i].frames * tracks[i].channels * sizeof(i16);
    }
    return !InterlockedCompareExchange(stop, 0, 0);
}

void producer_render_mix(const producer_app* app, const producer_pcm* tracks, f64 time, i16* pcm, size_t frames) {
    producer_audio_timeline_mix(app, NULL, DATA_JSON_NONE, time, pcm, frames);
    for (size_t i = 0; i < frames; ++i) {
        f64 at = time + (f64)i / PRODUCER_AUDIO_RATE;
        for (u32 channel = 0; channel < 2; ++channel) {
            f64 value = pcm[i * 2 + channel];
            for (size_t source = 0; source < app->project.source_count; ++source) {
                if (tracks[source].data) {
                    value += producer_audio_source_sample(app, &tracks[source], source, at, channel);
                }
            }
            pcm[i * 2 + channel] = (i16)fmax(-32768, fmin(32767, round(value)));
        }
    }
}
