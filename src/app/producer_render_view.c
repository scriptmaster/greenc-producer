/*
 ** producer_render_view.c - 5 functions.
 ** Draw the native render list and route user actions.
 ** See also: render_status_win32.c, producer_publish.h.
 */
#include "render_queue_win32.h"
#include "producer_paint.h"
#include "producer_publish.h"
#include "producer_sequence_input.h"
#include "producer_transport.h"
#include <math.h>
#include <stdio.h>

static producer_rect render_button(const producer_app* app, size_t button) {
    producer_rect body = app->geometry.body;
    const i32 offsets[] = {8, 132, 264};
    const i32 widths[] = {119, 127, 82};
    return (producer_rect){body.x + offsets[button], body.y + 7, widths[button], 25};
}

static producer_rect render_row(const producer_app* app, size_t row) {
    producer_rect body = app->geometry.body;
    return (producer_rect){body.x + 8, body.y + 45 + (i32)row * 55, body.w - 16, 50};
}

static producer_rect render_action(producer_rect row, size_t button) {
    return (producer_rect){row.x + row.w - (i32)(3 - button) * 75 - 4, row.y + 6, 71, 24};
}

void producer_render_draw(producer_app* app) {
    bool ready = producer_export_ready(app);
    producer_box(app, render_button(app, 0), "Preview canvases", false);
    producer_box(app, render_button(app, 1), "Render open canvases", ready);
    producer_box(app, render_button(app, 2), "WAV mix", ready);
    producer_rect body = app->geometry.body;
    if (!ready) {
        producer_text(app->painter, (producer_rect){body.x + 356, body.y + 7, body.w - 365, 25},
            "Preview every open canvas in Timeline", COLOR_MUTED, false);
    }
    if (!app->renders) { return; }

    producer_render_row rows[PRODUCER_RENDER_ROWS];
    size_t count = producer_render_rows(app, rows);
    for (size_t i = app->renders->first_row; i < count; ++i) {
        producer_rect row = render_row(app, i - app->renders->first_row);
        if (row.y + row.h >= body.y + body.h) { break; }
        const producer_render_row* job = &rows[i];
        const char* status[] = {"Queued", "Decoding audio", "Encoding", "Finalizing file", "Ready", "Failed", "Cancelled"};
        char name[100], details[140];
        if (job->wav) { snprintf(name, sizeof(name), "WAV mix"); }
        else {
            const producer_canvas* canvas = &producer_canvases[job->canvas];
            snprintf(name, sizeof(name), "%s  %u × %u", canvas->name, canvas->width, canvas->height);
        }
        if (job->message[0]) { snprintf(details, sizeof(details), "%s", job->message); }
        else if (job->state == RENDER_ENCODING) {
            f64 eta = job->progress > .001 ? job->elapsed * (1 - job->progress) / job->progress : 0;
            snprintf(details, sizeof(details), "%s  %.0f%%  ·  %.0fs elapsed  ·  %.0fs left  ·  CPU %.0f%%",
                status[job->state], job->progress * 100, job->elapsed, eta, job->cpu);
        } else {
            snprintf(details, sizeof(details), "%s  ·  %.0fs  ·  CPU %.0f%%", status[job->state], job->elapsed, job->cpu);
        }
        producer_shape(app->painter, row, 3, COLOR_CHROME);
        producer_text(app->painter, (producer_rect){row.x + 8, row.y + 2, row.w - 240, 22}, name, COLOR_INK, false);
        producer_text(app->painter, (producer_rect){row.x + 8, row.y + 23, row.w - 240, 19}, details, COLOR_MUTED, false);
        f64 progress = job->state == RENDER_DONE ? 1 : job->progress;
        producer_fill(app, (producer_rect){row.x + 7, row.y + 45, row.w - 14, 2}, COLOR_BORDER);
        producer_fill(app, (producer_rect){row.x + 7, row.y + 45, (i32)((row.w - 14) * progress), 2}, COLOR_GOLD);
        if (job->state == RENDER_DONE) {
            producer_box(app, render_action(row, 0), "Play", false);
            producer_box(app, render_action(row, 1), "Open folder", false);
            producer_box(app, render_action(row, 2), "Upload", false);
        }
    }
    producer_publish_draw(app);
}

bool producer_render_input(producer_app* app, const ui_input* input) {
    if (producer_publish_input(app, input)) { return true; }
    if (app->tab != PRODUCER_RENDER || !producer_hit(app->geometry.body, input)) { return false; }

    if (input->mouse == UI_MOUSE_WHEEL && app->renders) {
        i32 visible = (app->geometry.body.h - 45) / 55;
        i32 last = (i32)app->renders->count - visible;
        i32 step = input->wheel_delta < 0 ? 1 : -1;
        app->renders->first_row = (size_t)fmax(0, fmin(last, (i32)app->renders->first_row + step));
        app->dirty = true;
        return true;
    }
    if (input->mouse != UI_MOUSE_DOWN) { return false; }
    if (producer_hit(render_button(app, 0), input)) { producer_change_tab(app, PRODUCER_TIMELINE); return true; }
    if (producer_hit(render_button(app, 1), input)) { producer_render_enqueue(app, false); return true; }
    if (producer_hit(render_button(app, 2), input)) { producer_render_enqueue(app, true); return true; }
    if (!app->renders || input->y < app->geometry.body.y + 45) { return true; }

    size_t n = (size_t)(input->y - app->geometry.body.y - 45) / 55;
    producer_rect row = render_row(app, n);
    size_t index = n + app->renders->first_row;
    if (index >= app->renders->count || !producer_hit(row, input)) { return true; }

    const producer_render_row* job = &app->renders->jobs[index].row;
    if (job->state != RENDER_DONE) { return true; }
    if (producer_hit(render_action(row, 0), input)) { producer_render_action(app, job, false); }
    if (producer_hit(render_action(row, 1), input)) { producer_render_action(app, job, true); }
    if (producer_hit(render_action(row, 2), input)) { producer_publish_open(app, index); }
    return true;
}
