/*
 ** producer_sequence_input.c - 5 functions.
 ** sequence_time - Map a pointer to seconds at the current scroll position.
 ** producer_sequence_end - Recalculate the timeline duration after an edit.
 ** producer_place - Put a source range at the playhead with an automatic name.
 ** producer_sequence_press - Open a clip's sampling range or scrub the timeline.
 ** producer_sequence_drag - Update a clip or the yellow playhead live.
 ** See also: producer_sequence_input.h, producer_input.c.
 */

#include "producer_sequence_input.h"
#include "producer_transport.h"
#include "producer_history.h"
#include <math.h>
#include <stdio.h>

static f64 sequence_time(const producer_app* app, i32 x) {
    return fmax(0, app->sequence_scroll + (x - app->geometry.ruler.x) / app->geometry.scale);
}

void producer_sequence_end(producer_app* app) {
    f64 end = 0;
    for (size_t i = 0; i < app->project.clip_count; ++i) {
        const producer_clip* clip = &app->project.clips[i];
        end = fmax(end, clip->at + producer_clip_length(clip));
    }

    for (size_t i = 0; i < app->project.title_count; ++i) {
        const producer_title* title = &app->project.titles[i];
        end = fmax(end, title->at + title->duration);
    }
    app->project.end = end;
    app->playhead = fmin(app->playhead, end);
}

void producer_place(producer_app* app) {
    if (app->source >= app->project.source_count || app->project.clip_count >= PRODUCER_MAX_ITEMS) { return; }

    producer_clip sample = producer_sample_range(app);
    if (!producer_has_sample(app) || sample.end <= sample.start || !producer_history_begin(app)) { return; }

    app->clip = app->project.clip_count++;
    producer_clip* clip = &app->project.clips[app->clip];
    *clip = (producer_clip){.source = app->source, .original = DATA_JSON_NONE,
        .start = sample.start, .end = sample.end, .at = app->playhead, .transform = {.scale = 1},
        .video = sample.video, .audio = sample.audio, .loop = sample.loop, .repeats = sample.repeats, .gain = 1};
    producer_sample_reset(app);
    if (app->draft_sample_name[0]) {
        snprintf(clip->name, sizeof(clip->name), "%s", app->draft_sample_name);
        app->draft_sample_name[0] = '\0';
    } else {
        snprintf(clip->name, sizeof(clip->name), "Sample %zu", app->clip + 1);
    }
    snprintf(clip->id, sizeof(clip->id), "v3-%llu-%llu", (unsigned long long)ui_time_ms(),
        (unsigned long long)++app->clip_serial);
    producer_sequence_end(app);
    app->edited = true;
    producer_status(app, "Placed a source range on the timeline.");
}

void producer_sequence_press(producer_app* app, const ui_input* input) {
    f64 at = sequence_time(app, input->x);
    i32 row = (input->y - app->geometry.ruler.y - 18) / 22;
    bool inside_lanes = input->y >= app->geometry.ruler.y + 18 && row >= 0 && row < 4;
    if (inside_lanes) {
        for (size_t i = app->project.clip_count; i > 0; --i) {
            producer_clip* clip = &app->project.clips[i - 1];
            if (clip->lane != (u32)(3 - row) || at < clip->at || at >= clip->at + producer_clip_length(clip)) { continue; }

            if (app->clip == i - 1) {
                app->deselect_on_up = true;
            } else {
                producer_select_clip(app, i - 1);
            }
            app->drag = DRAG_CLIP;
            app->drag_origin = at - clip->at;
            app->clip_press_x = input->x;
            app->clip_press_y = input->y;
            return;
        }
    }

    bool had_clip = app->clip < app->project.clip_count;
    if (had_clip) { producer_clear_clip(app); }
    if (input->y < app->geometry.ruler.y + 18 || !had_clip || app->tab != PRODUCER_SAMPLING) {
        producer_change_tab(app, PRODUCER_TIMELINE);
    }
    app->drag = DRAG_RULER;
    app->playhead = fmin(at, app->project.end);
    producer_seek(app);
}

void producer_sequence_drag(producer_app* app, const ui_input* input) {
    f64 time = sequence_time(app, input->x);
    if (app->drag == DRAG_RULER) {
        app->playhead = fmin(time, app->project.end);
        producer_seek(app);
    } else if (app->drag == DRAG_CLIP && app->clip < app->project.clip_count) {
        producer_clip* clip = &app->project.clips[app->clip];
        i32 row = (input->y - app->geometry.ruler.y - 18) / 22;
        clip->at = round(fmax(0, time - app->drag_origin) * 100) / 100;
        clip->lane = (u32)fmax(0, fmin(3, 3 - row));
        producer_sequence_end(app);
        app->edited = true;
    }
}
