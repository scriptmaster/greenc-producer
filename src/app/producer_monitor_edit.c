/*
 ** producer_monitor_edit.c - 5 functions.
 ** producer_monitor_area - Locate the timeline preview.
 ** producer_inset_control - Locate the monitor's inset toggle.
 ** producer_inset_clip - Resolve the overlay above the active background.
 ** producer_monitor_press - Toggle, move or scale the inset.
 ** producer_monitor_drag - Move the inset within the preview.
 ** See also: producer_canvas.h, producer_monitor.c, producer_input.c.
 */

#include "producer_canvas.h"
#include "producer_history.h"
#include "producer_view.h"
#include "producer_sequence_input.h"
#include "producer_video.h"
#include <math.h>

producer_rect producer_monitor_area(const producer_app* app) {
    const producer_geometry* g = &app->geometry;
    return (producer_rect){185, 77, g->width - 348, g->timeline_y - 117};
}

producer_rect producer_inset_control(const producer_app* app) {
    producer_rect picture = producer_monitor_area(app);
    return (producer_rect){picture.x + picture.w - 58, picture.y + picture.h + 7, 56, 24};
}

size_t producer_inset_clip(const producer_app* app) {
    const producer_clip* stack[PRODUCER_VIDEO_LAYERS];
    size_t count = producer_video_stack(app, app->playhead, stack);
    size_t primary = producer_canvas_index(producer_canvas_id(&app->project));
    return count >= 2 && (producer_canvas_mask(&app->project) & ((u32)1 << primary)) ? (size_t)(stack[0] - app->project.clips) : DATA_JSON_NONE;
}

bool producer_monitor_press(producer_app* app, const ui_input* input) {
    if (app->tab != PRODUCER_TIMELINE) { return false; }

    size_t index = producer_inset_clip(app);
    if (index >= app->project.clip_count) { return false; }

    producer_transform* transform = &app->project.clips[index].transform;
    producer_rect cell = producer_preview_cell(app, producer_canvas_index(producer_canvas_id(&app->project)));
    producer_rect canvas = producer_canvas_rect(&app->project, (producer_rect){cell.x, cell.y + 19, cell.w, cell.h - 19});
    bool inset = transform->scale > 0 && transform->scale < 1;
    if (input->mouse == UI_MOUSE_DOWN && producer_hit(producer_inset_control(app), input)) {
        if (producer_history_begin(app)) {
            f64 scale = .15;
            if (canvas.w > 0 && canvas.h > 0) {
                const producer_transform fill = {.scale = 1};
                producer_rect bounds = producer_inset_bounds(app, canvas, &fill);
                scale = fmax(.1, fmin(.36 * canvas.w / bounds.w, .43 * canvas.h / bounds.h));
            }
            *transform = inset ? (producer_transform){.scale = 1, .changed = true} :
                (producer_transform){.x = .25, .y = -.23, .scale = scale, .changed = true};
        }

        return true;
    }

    if (!inset || !producer_hit(canvas, input) ||
        !producer_hit(producer_inset_bounds(app, canvas, transform), input)) { return false; }

    if (input->mouse == UI_MOUSE_WHEEL && input->wheel_delta) {
        f64 scale = fmax(.1, fmin(.98, transform->scale + (input->wheel_delta > 0 ? .04 : -.04)));
        if (scale != transform->scale && producer_history_begin(app)) {
            transform->scale = scale;
            transform->changed = true;
        }
        app->dirty = true;

        return true;
    }

    if (input->mouse != UI_MOUSE_DOWN) { return false; }

    app->drag = DRAG_INSET_MOVE;
    app->inset_clip = index;
    app->clip_press_x = input->x;
    app->clip_press_y = input->y;
    app->drag_start = transform->x;
    app->drag_end = transform->y;

    return true;
}

void producer_monitor_drag(producer_app* app, const ui_input* input) {
    if (app->inset_clip >= app->project.clip_count) { return; }

    producer_rect cell = producer_preview_cell(app, producer_canvas_index(producer_canvas_id(&app->project)));
    producer_rect canvas = producer_canvas_rect(&app->project, (producer_rect){cell.x, cell.y + 19, cell.w, cell.h - 19});
    if (canvas.w <= 0 || canvas.h <= 0) { return; }

    producer_transform* transform = &app->project.clips[app->inset_clip].transform;
    transform->x = fmax(-3, fmin(3, app->drag_start + (input->x - app->clip_press_x) / (f64)canvas.w));
    transform->y = fmax(-3, fmin(3, app->drag_end + (input->y - app->clip_press_y) / (f64)canvas.h));
    transform->changed = true;
}
