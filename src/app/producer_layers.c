/*
 ** producer_layers.c - 5 functions.
 ** producer_video_stack - Collect active clips from front to back.
 ** producer_video_at - Return the foremost clip at a particular timeline time.
 ** producer_active_video - Get the foremost clip at the playhead.
 ** producer_layer_time - Convert timeline time to the clip's source time.
 ** producer_layer_opacity - Apply the clip fade on the shared timeline clock.
 ** See also: producer_view.h, producer_monitor.c, producer_transport.c.
 */

#include "producer_view.h"
#include "producer_transport.h"
#include <math.h>

size_t producer_video_stack(const producer_app* app, f64 position, const producer_clip* stack[PRODUCER_VIDEO_LAYERS]) {
    size_t count = 0;
    for (size_t i = app->project.clip_count; i > 0; --i) {
        const producer_clip* clip = &app->project.clips[i - 1];
        if (!clip->video || clip->source >= app->project.source_count ||
            position < clip->at || position >= clip->at + producer_clip_length(clip)) { continue; }

        size_t slot = 0;
        while (slot < count && stack[slot]->lane >= clip->lane) { ++slot; }
        if (slot >= PRODUCER_VIDEO_LAYERS) { continue; }

        if (count < PRODUCER_VIDEO_LAYERS) { ++count; }
        for (size_t j = count - 1; j > slot; --j) { stack[j] = stack[j - 1]; }
        stack[slot] = clip;
    }

    return count;
}

const producer_clip* producer_video_at(const producer_app* app, f64 position) {
    const producer_clip* stack[PRODUCER_VIDEO_LAYERS];
    return producer_video_stack(app, position, stack) ? stack[0] : NULL;
}

const producer_clip* producer_active_video(const producer_app* app) {
    return producer_video_at(app, app->playhead);
}

f64 producer_layer_time(const producer_clip* clip, f64 position) {
    return producer_media_time(clip->start, clip->end, position - clip->at);
}

f64 producer_layer_opacity(const producer_clip* clip, f64 position) {
    f64 half = (clip->end - clip->start) / 2;
    f64 fade_in = fmin(clip->fade_in, half), fade_out = fmin(clip->fade_out, half);
    f64 elapsed = position - clip->at;
    f64 opacity = fade_in > 0 ? fmin(1, elapsed / fade_in) : 1;
    if (fade_out > 0) { opacity = fmin(opacity, (producer_clip_length(clip) - elapsed) / fade_out); }

    return fmax(0, opacity);
}
