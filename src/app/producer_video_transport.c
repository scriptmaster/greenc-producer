/*
 ** producer_video_transport.c - 5 functions.
 ** Prepare the next picture before loop wraps and layer changes.
 ** See also: producer_transport.c, producer_canvas_preview.c, producer_sampling.c.
 */
#include "producer_transport.h"
#include "producer_view.h"
#include <math.h>

#define PRELOAD_SECONDS 1.55
#define DISPLAY_FRAME (1.0 / 30)

static void picture_swap(producer_video** first, producer_video** second) {
    producer_video* previous = *first;
    *first = *second;
    *second = previous;
}

static bool picture_near(const producer_app* app, producer_video* video, const producer_clip* clip, f64 time) {
    char file[PRODUCER_PATH];
    f64 stamp = 0;
    return clip && producer_path(app->folder, app->project.sources[clip->source].file, file) &&
        producer_video_position(video, file, &stamp) && fabs(stamp - producer_layer_time(clip, time)) <= .14;
}

static void picture_request(producer_app* app, producer_video* video, const producer_clip* clip, f64 time) {
    char file[PRODUCER_PATH];
    if (clip && producer_path(app->folder, app->project.sources[clip->source].file, file)) {
        producer_video_request(video, file, producer_layer_time(clip, time));
    }
}

void producer_timeline_picture(producer_app* app) {
    f64 now = app->playhead;
    bool playing = app->playing && app->focus == PREVIEW_TIMELINE;
    const producer_clip* stack[PRODUCER_VIDEO_LAYERS];
    size_t count = producer_video_stack(app, now, stack);
    const producer_clip* current = count ? stack[0] : NULL;
    bool crossed = playing && app->next_video && now >= app->video_cue;
    if (crossed) {
        producer_video** prepared = &app->next_video;
        if (!picture_near(app, *prepared, current, now)) {
            for (size_t i = 0; i < PRODUCER_VIDEO_LAYERS - 1; ++i) {
                if (picture_near(app, app->lower_video[i], current, now)) {
                    prepared = &app->lower_video[i];
                    break;
                }
            }
        }
        if (picture_near(app, *prepared, current, now) || !picture_near(app, app->cut_video, current, now)) {
            picture_swap(&app->cut_video, prepared);
        }
        app->video_cue = INFINITY;
    }
    picture_request(app, app->cut_video, current, now);
    for (size_t i = 1; i < count; ++i) {
        producer_video** lower = &app->lower_video[i - 1];
        if (!*lower) { *lower = producer_video_create(); }
        if (crossed && i == 1 && *lower && picture_near(app, app->next_video, stack[i], now)) {
            picture_swap(lower, &app->next_video);
        }
        picture_request(app, *lower, stack[i], now);
    }
    if (!playing || !app->next_video || isfinite(app->video_cue)) { return; }

    f64 horizon = now + PRELOAD_SECONDS;
    f64 next = horizon;
    if (current) {
        f64 span = current->end - current->start;
        f64 boundary = current->at + (floor((now - current->at) / span + 1e-7) + 1) * span;
        next = fmin(next, fmin(boundary, current->at + producer_clip_length(current)));
    }
    for (size_t i = 0; i < app->project.clip_count; ++i) {
        const producer_clip* candidate = &app->project.clips[i];
        if (candidate->video && candidate->source < app->project.source_count &&
            candidate->at > now && candidate->at < next &&
            (!current || candidate->lane >= current->lane) && candidate->end > candidate->start) {
            next = candidate->at;
        }
    }
    if (next >= horizon) { return; }

    // Prime the first full frame after the seam. A cut can end just before a loop wraps.
    f64 frame = next + DISPLAY_FRAME;
    const producer_clip* upcoming = producer_video_at(app, frame);
    if (upcoming) {
        picture_request(app, app->next_video, upcoming, frame);
        app->video_cue = next;
    }
}

void producer_sample_picture(producer_app* app, const char* file) {
    producer_clip sample = producer_sample_range(app);
    if (app->trim_preview != DRAG_NONE) {
        producer_frame_edge edge = app->trim_preview == DRAG_IN ? FRAME_TRIM_IN : FRAME_TRIM_OUT;
        producer_video_request_trim(app->cut_video, file, (producer_frame_range){sample.start, sample.end, edge});
        return;
    }
    bool playing = app->playing && app->focus == PREVIEW_CUT && sample.video && sample.loop && app->next_video;
    if (playing && app->cut_elapsed >= app->video_cue) {
        picture_swap(&app->cut_video, &app->next_video);
        app->video_cue = INFINITY;
    }
    producer_video_request(app->cut_video, file, app->cut_head);
    f64 span = sample.end - sample.start;
    if (!playing || isfinite(app->video_cue) || span <= 0) { return; }

    f64 wrap = (floor(app->cut_elapsed / span + 1e-7) + 1) * span;
    if (wrap < producer_clip_length(&sample) - 1e-7 && wrap - app->cut_elapsed <= PRELOAD_SECONDS) {
        producer_video_request(app->next_video, file, sample.start + fmin(DISPLAY_FRAME, span / 2));
        app->video_cue = wrap;
    }
}
