/*
 ** producer_synth.c - 3 functions.
 ** instrument_wave - Calculate the active instrument's oscillator.
 ** mix_note - Add one note with its instrument, panning and envelope.
 ** producer_synth_mix - Mix all overlapping regions against one timebase.
 ** See also: producer_synth.h, producer_audio_mix.c.
 */

#include "producer_audio.h"
#include "producer_score.h"
#include "producer_synth.h"
#include <math.h>

static f64 instrument_wave(u8 instrument, u8 key, f64 t, f64 angle, f64 noise) {
    const f64 tau = 6.283185307179586;
    switch (instrument) {
        case SCORE_ELECTRIC_KEYS:
            return sin(angle + 1.7 * sin(2 * angle) * exp(-3 * t)) * exp(-1.6 * t);
        case SCORE_ORGAN:
            return .66 * sin(angle) + .22 * sin(angle * 2) + .12 * sin(angle * 3);
        case SCORE_BASS:
            return (.76 * sin(angle) + .24 * sin(angle * 2)) * exp(-.7 * t);
        case SCORE_BELL:
            return (.54 * sin(angle) + .3 * sin(angle * 2.76) + .16 * sin(angle * 4.07)) * exp(-3.8 * t);
        case SCORE_DRUMS:
            if (key == 36) { return sin(tau * (48 * t + 4 * (1 - exp(-25 * t)))) * exp(-15 * t); }
            if (key == 37 || key == 40) { return (noise * .7 + sin(tau * 172 * t) * .3) * exp(-22 * t); }
            return noise * exp(-35 * t) * .55;
        default:
            return (.75 * sin(angle) + .17 * sin(angle * 2) + .08 * sin(angle * 3)) * exp(-2.1 * t);
    }
}

static bool mix_note(const producer_score* score, const producer_note* note, const producer_region* region,
                     f64 seconds_per_beat, f64 position, f32* stereo, size_t frames) {
    if (region && (note->key < region->low || note->key > region->high)) { return false; }

    f64 origin = note->beat * seconds_per_beat;
    f64 begin = region ? fmax(origin, region->start * seconds_per_beat) : origin;
    f64 end = (note->beat + note->length) * seconds_per_beat;
    if (region) { end = fmin(end, region->end * seconds_per_beat); }
    if (end <= begin || end <= position || begin >= position + (f64)frames / PRODUCER_AUDIO_RATE) { return false; }

    size_t first = (size_t)fmax(0, ceil((begin - position) * PRODUCER_AUDIO_RATE));
    size_t stop = (size_t)fmin((f64)frames, ceil((end - position) * PRODUCER_AUDIO_RATE));
    if (first >= stop) { return false; }

    f64 gain = 5600 * score->master * note->velocity * (region ? region->volume : 1);
    if (gain <= 0) { return false; }

    u8 instrument = region ? region->instruments[region->active] : SCORE_PIANO;
    f64 key = note->key - 69;
    if (instrument == SCORE_BASS) { key -= 12; }
    f64 frequency = 440 * exp2(key / 12);
    f64 pan = region ? region->pan : 0;
    f64 left = gain * (1 - fmax(0, pan)), right = gain * (1 + fmin(0, pan));
    for (size_t i = first; i < stop; ++i) {
        f64 time = position + (f64)i / PRODUCER_AUDIO_RATE;
        f64 t = time - origin;
        f64 fade = fmax(0, fmin(1, fmin((time - begin) * 190, (end - time) * 52)));
        u32 hash = (u32)(t * PRODUCER_AUDIO_RATE + 1) * 2654435761u;
        hash ^= hash >> 15;
        hash *= 2246822519u;
        f64 noise = (f64)(hash & 65535) / 32767.5 - 1;
        f64 sample = fade * instrument_wave(instrument, note->key, t, t * frequency * 6.283185307179586, noise);
        stereo[i * 2] += (f32)(sample * left);
        stereo[i * 2 + 1] += (f32)(sample * right);
    }
    return true;
}

void producer_synth_mix(const producer_score* score, f64 position, f32* stereo, size_t frames) {
    f64 seconds_per_beat = 60 / producer_score_bpm(score);
    f64 end = position + (f64)frames / PRODUCER_AUDIO_RATE;
    size_t voices = 0;
    for (size_t i = 0; i < score->notes && voices < 96; ++i) {
        const producer_note* note = &score->note[i];
        if (note->beat * seconds_per_beat >= end || (note->beat + note->length) * seconds_per_beat <= position) { continue; }
        const producer_region* region = note->region < score->regions ? &score->region[note->region] : NULL;
        if (mix_note(score, note, region, seconds_per_beat, position, stereo, frames)) { ++voices; }
    }
}
