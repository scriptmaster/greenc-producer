/*
 ** producer_audio_mix.c - 5 functions.
 ** audio_mix_sample - Sample the resident PCM with linear interpolation.
 ** audio_arranged_sample - Mix clips referencing this source at one instant.
 ** producer_audio_mix - Fill a stereo preview block for the chosen transport.
 ** producer_audio_timeline_mix - Fill a block with timeline media and piano notes.
 ** producer_audio_timeline_source - Choose a file by the active audio clips.
 ** See also: producer_audio.h, audio_output_win32.c.
 */

#include "producer_audio.h"
#include "producer_transport.h"
#include "producer_score.h"
#include "producer_synth.h"
#include <math.h>

static f64 audio_mix_sample(const producer_pcm* pcm, f64 time, u32 channel) {
    f64 position = time * pcm->rate;
    if (position < 0 || position >= (f64)pcm->frames) { return 0; }

    size_t frame = (size_t)position;
    size_t next = frame + 1 < pcm->frames ? frame + 1 : frame;
    u32 source_channel = pcm->channels > 1 ? channel : 0;
    f64 blend = position - (f64)frame;
    i16 a = pcm->data[frame * pcm->channels + source_channel];
    i16 b = pcm->data[next * pcm->channels + source_channel];
    return a + blend * (b - a);
}

f64 producer_audio_source_sample(const producer_app* app, const producer_pcm* pcm, size_t source, f64 at, u32 channel) {
    if (!pcm || !pcm->data) { return 0; }
    f64 result = 0;
    for (size_t i = 0; i < app->project.clip_count; ++i) {
        const producer_clip* clip = &app->project.clips[i];
        f64 elapsed = at - clip->at;
        f64 total = producer_clip_length(clip);
        if (clip->source != source || !clip->audio || clip->music || elapsed < 0 || elapsed >= total) { continue; }

        f64 span = clip->end - clip->start;
        f64 fade_in = fmin(span / 2, clip->fade_in), fade_out = fmin(span / 2, clip->fade_out);
        f64 gain = clip->gain;
        if (fade_in > 0) { gain *= fmin(1, elapsed / fade_in); }
        if (fade_out > 0) { gain *= fmin(1, (total - elapsed) / fade_out); }
        result += gain * audio_mix_sample(pcm, producer_media_time(clip->start, clip->end, elapsed), channel);
    }
    return result;
}

static void audio_click(f64 bpm, f64 position, f32* output, size_t frames) {
    f64 spacing = 60 / bpm;
    for (size_t i = 0; i < frames; ++i) {
        f64 time = position + (f64)i / PRODUCER_AUDIO_RATE;
        f64 phase = fmod(time, spacing);
        if (phase >= .026) { continue; }

        bool downbeat = (u64)floor(time / spacing) % 4 == 0;
        f64 angle = phase * (downbeat ? 11200 : 7900);
        f32 sample = (f32)((downbeat ? 4700 : 3200) * sin(angle) * exp(-phase * 220));
        output[i * 2] += sample;
        output[i * 2 + 1] += sample;
    }
}

void producer_audio_mix(const producer_app* app, const producer_pcm* pcm, f64 position, i16* output, size_t frames) {
    if (app->focus == PREVIEW_TIMELINE) {
        producer_audio_timeline_mix(app, pcm, app->source, position, output, frames);
        return;
    }
    producer_clip range = producer_sample_range(app);
    f64 length = producer_clip_length(&range);
    if (app->focus == PREVIEW_AUDIO && frames <= PRODUCER_AUDIO_BLOCK) {
        f32 stereo[PRODUCER_AUDIO_BLOCK * 2] = {0};
        producer_synth_mix(&app->project.score, position, stereo, frames);
        if (app->project.score.metronome) { audio_click(producer_score_bpm(&app->project.score), position, stereo, frames); }
        for (size_t i = 0; i < frames * 2; ++i) { output[i] = (i16)fmax(-32768, fmin(32767, round(stereo[i]))); }
        return;
    }
    for (size_t i = 0; i < frames; ++i) {
        f64 time = position + (f64)i / PRODUCER_AUDIO_RATE;
        for (u32 channel = 0; channel < 2; ++channel) {
            f64 sample = 0;
            if (pcm && pcm->data && app->focus == PREVIEW_SOURCE) {
                sample = audio_mix_sample(pcm, time, channel);
            } else if (pcm && pcm->data && range.audio && app->focus == PREVIEW_CUT && time < length) {
                f64 gain = range.gain;
                f64 half = (range.end - range.start) / 2;
                if (range.fade_in > 0) { gain *= fmin(1, time / fmin(half, range.fade_in)); }
                if (range.fade_out > 0) { gain *= fmin(1, (length - time) / fmin(half, range.fade_out)); }
                sample = gain * audio_mix_sample(pcm, producer_media_time(range.start, range.end, time), channel);
            }
            output[i * 2 + channel] = (i16)fmax(-32768, fmin(32767, round(sample)));
        }
    }
}

void producer_audio_timeline_mix(const producer_app* app, const producer_pcm* pcm, size_t source,
                                 f64 position, i16* output, size_t frames) {
    f32 synth[PRODUCER_AUDIO_BLOCK * 2] = {0};
    f64 finish = position + (f64)frames / PRODUCER_AUDIO_RATE;
    for (size_t j = 0; frames <= PRODUCER_AUDIO_BLOCK && j < app->project.clip_count; ++j) {
        const producer_clip* clip = &app->project.clips[j];
        f64 span = clip->end - clip->start;
        f64 stop = clip->at + producer_clip_length(clip);
        if (!clip->audio || !clip->music || span <= 0 || stop <= position || clip->at >= finish) { continue; }
        for (f64 at = fmax(position, clip->at); at < fmin(stop, finish) - 1e-8;) {
            f64 within = fmod(at - clip->at, span);
            if (span - within < 1e-8) { within = 0; }
            f64 end = fmin(fmin(stop, finish), at + span - within);
            size_t a = (size_t)fmax(0, ceil((at - position) * PRODUCER_AUDIO_RATE - 1e-7));
            size_t b = (size_t)fmin((f64)frames, ceil((end - position) * PRODUCER_AUDIO_RATE - 1e-7));
            if (b > a) {
                f32 region[PRODUCER_AUDIO_BLOCK * 2] = {0};
                f64 start = clip->start + within + position + (f64)a / PRODUCER_AUDIO_RATE - at;
                producer_synth_mix(&app->project.score, start, region, b - a);
                f64 fade_in = fmin(span / 2, clip->fade_in), fade_out = fmin(span / 2, clip->fade_out);
                for (size_t i = a; i < b; ++i) {
                    f64 time = position + (f64)i / PRODUCER_AUDIO_RATE;
                    f64 gain = clip->gain;
                    if (fade_in > 0) { gain *= fmin(1, fmax(0, time - clip->at) / fade_in); }
                    if (fade_out > 0) { gain *= fmin(1, fmax(0, stop - time) / fade_out); }
                    synth[i * 2] += (f32)gain * region[(i - a) * 2];
                    synth[i * 2 + 1] += (f32)gain * region[(i - a) * 2 + 1];
                }
            }
            at = end;
        }
    }
    for (size_t i = 0; i < frames; ++i) {
        f64 time = position + (f64)i / PRODUCER_AUDIO_RATE;
        for (u32 channel = 0; channel < 2; ++channel) {
            f64 sample = producer_audio_source_sample(app, pcm, source, time, channel);
            if (frames <= PRODUCER_AUDIO_BLOCK) { sample += synth[i * 2 + channel]; }
            output[i * 2 + channel] = (i16)fmax(-32768, fmin(32767, round(sample)));
        }
    }
}

size_t producer_audio_timeline_source(const producer_app* app, f64 position, f64 ahead) {
    size_t source = DATA_JSON_NONE;
    f64 nearest = position + ahead;
    for (size_t i = 0; i < app->project.clip_count; ++i) {
        const producer_clip* clip = &app->project.clips[i];
        if (!clip->audio || clip->music || clip->source >= app->project.source_count ||
            clip->at + producer_clip_length(clip) <= position || clip->at > nearest) { continue; }
        if (clip->at <= position) { return clip->source; }
        source = clip->source;
        nearest = clip->at;
    }
    return source;
}
