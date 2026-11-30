/*
 ** live_mix.c - 3 functions.
 ** live_pcm_sample - Interpolate source PCM at the deck's transport position.
 ** live_step_deck - Advance the fader and playback clock by one audio frame.
 ** live_mix - Fill an interleaved output block from both decks.
 ** See also: live_audio_win32.c, live_transport.c, producer_wave.h.
 */

#include "live_private.h"
#include <math.h>

static f64 live_pcm_sample(const producer_pcm* pcm, f64 seconds, u32 channel) {
    f64 at = seconds * pcm->rate;
    if (!pcm->data || at >= (f64)pcm->frames || at < 0) { return 0; }

    size_t sample = (size_t)at;
    size_t next = sample + 1 < pcm->frames ? sample + 1 : sample;
    size_t source = pcm->channels > 1 ? channel : 0;
    f64 a = pcm->data[sample * pcm->channels + source];
    f64 b = pcm->data[next * pcm->channels + source];

    return a + (at - (f64)sample) * (b - a);
}

static void live_step_deck(live_deck* deck, live_track* track) {
    f64 change = 1 / (LIVE_FADE_SECONDS * PRODUCER_AUDIO_RATE);
    f64 speed = fmax(.12, fmin(1.9, track->speed + deck->jog));
    f64 step = speed / PRODUCER_AUDIO_RATE;
    deck->gain += fmax(-change, fmin(change, deck->target - deck->gain));
    track->head = fmin(track->duration, track->head + step);
    deck->angle = fmod(deck->angle + step * 200, 360);
    if ((deck->gain == 0 && deck->target == 0) || track->head >= track->duration) {
        deck->playing = false;
        deck->gain = deck->target = 0;
    }
}

void live_mix(producer_live* live, i16* stereo, size_t frames) {
    producer_pcm pcm[2] = {0};
    live_track* tracks[2] = {0};
    bool borrowed[2] = {0};
    for (i32 i = 0; i < 2; ++i) {
        live_deck* deck = &live->decks[i];
        if (!deck->playing || deck->pad == LIVE_NONE) { continue; }

        tracks[i] = &live->pads[deck->pad];
        borrowed[i] = producer_wave_acquire(deck->wave, tracks[i]->path, &pcm[i]);
    }
    for (size_t frame = 0; frame < frames; ++frame) {
        f64 output[2] = {0};
        for (i32 i = 0; i < 2; ++i) {
            live_deck* deck = &live->decks[i];
            if (!tracks[i] || !deck->playing) { continue; }

            f64 gain = sin(deck->gain * 1.5707963267948966) * .70;
            output[0] += gain * live_pcm_sample(&pcm[i], tracks[i]->head, 0);
            output[1] += gain * live_pcm_sample(&pcm[i], tracks[i]->head, 1);
            live_step_deck(deck, tracks[i]);
        }
        for (u32 channel = 0; channel < 2; ++channel) {
            stereo[frame * 2 + channel] = (i16)fmax(-32768, fmin(32767, output[channel]));
        }
    }
    for (i32 i = 0; i < 2; ++i) {
        if (borrowed[i]) { producer_wave_release(live->decks[i].wave); }
    }
}
