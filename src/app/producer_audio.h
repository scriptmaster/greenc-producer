/*
 ** producer_audio.h - 6 functions.
 ** producer_audio_create - Allocate the native preview output state.
 ** producer_audio_destroy - Stop audio and close the Windows output device.
 ** producer_audio_update - Keep the preview queue close to the visual transport.
 ** producer_audio_mix - Produce a stereo block from resident source samples.
 ** producer_audio_timeline_mix - Mix a timeline source and any piano regions.
 ** producer_audio_timeline_source - Find the source required by the first overlapping audio clip.
 ** See also: audio_output_win32.c, producer_audio_mix.c, producer_wave.h.
 */
#pragma once

#include "producer_wave.h"

#define PRODUCER_AUDIO_RATE 48000
#define PRODUCER_AUDIO_BLOCK 1600

producer_audio* producer_audio_create(void);
void producer_audio_destroy(producer_audio* audio);
void producer_audio_update(producer_app* app);
bool producer_audio_position(const producer_app* app, f64* position);
void producer_audio_mix(const producer_app* app, const producer_pcm* pcm, f64 position, i16* output, size_t frames);
f64 producer_audio_source_sample(const producer_app* app, const producer_pcm* pcm, size_t source, f64 at, u32 channel);
void producer_audio_timeline_mix(const producer_app* app, const producer_pcm* pcm, size_t source,
                                 f64 position, i16* output, size_t frames);
size_t producer_audio_timeline_source(const producer_app* app, f64 position, f64 ahead);
