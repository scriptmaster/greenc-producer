/*
 ** producer_publish_view.c - 5 functions.
 ** Select publish destinations and show independent account and upload results.
 ** See also: producer_publish.h, producer_render_view.c.
 */
#include "producer_publish.h"
#include "render_queue_win32.h"
#include "producer_sequence_input.h"
#include "producer_paint.h"

static producer_rect upload_panel(const producer_app* app) {
    producer_rect body = app->geometry.body;
    i32 w = body.w > 565 ? 550 : body.w - 20;
    return (producer_rect){body.x + (body.w - w) / 2, body.y + 32, w, 281};
}

static producer_rect upload_button(producer_rect panel, size_t index, bool account) {
    return (producer_rect){account ? panel.x + panel.w - 128 : panel.x + 13,
        panel.y + 48 + (i32)index * 30, account ? 114 : 104, 25};
}

void producer_publish_open(producer_app* app, size_t row) {
    app->renders->upload_open = true;
    app->renders->upload_row = row;
    app->renders->destinations = 0;
    app->dirty = true;
}

void producer_publish_draw(producer_app* app) {
    producer_render_queue* queue = app->renders;
    if (!queue || !queue->upload_open || queue->upload_row >= queue->count) { return; }

    producer_rect panel = upload_panel(app);
    const producer_render_row* row = &queue->jobs[queue->upload_row].row;
    producer_shape(app->painter, panel, 5, COLOR_BORDER);
    producer_shape(app->painter, (producer_rect){panel.x + 1, panel.y + 1, panel.w - 2, panel.h - 2}, 4, COLOR_PANEL);
    producer_text(app->painter, (producer_rect){panel.x + 13, panel.y + 7, panel.w - 26, 26}, "Upload export", COLOR_INK, false);
    for (size_t i = 0; i < PUBLISH_COUNT; ++i) {
        bool compatible = row->wav ? i == PUBLISH_SOUNDCLOUD :
            i != PUBLISH_SOUNDCLOUD || producer_render_wav(app, row);
        bool connected = false;
        const char* status = producer_publish_status(app, (producer_site)i, &connected);
        const char* account = i == PUBLISH_TWITCH ? "Video Producer" : connected ? "Account" : "Connect";
        producer_box(app, upload_button(panel, i, false), producer_site_names[i], (queue->destinations & ((u32)1 << i)) != 0);
        producer_box(app, upload_button(panel, i, true), account, false);
        producer_text(app->painter, (producer_rect){panel.x + 126, panel.y + 48 + (i32)i * 30, panel.w - 260, 25},
            compatible ? status : row->wav ? "Requires video" : "Render a WAV mix for this edit", COLOR_MUTED, false);
    }
    producer_text(app->painter, (producer_rect){panel.x + 13, panel.y + 203, panel.w - 26, 23},
        "YouTube and SoundCloud start private. LinkedIn and Instagram publish to your profile.", COLOR_MUTED, false);
    producer_box(app, (producer_rect){panel.x + panel.w - 244, panel.y + 237, 131, 27}, "Upload selected", queue->destinations != 0);
    producer_box(app, (producer_rect){panel.x + panel.w - 107, panel.y + 237, 93, 27}, "Close", false);
}

bool producer_publish_input(producer_app* app, const ui_input* input) {
    producer_render_queue* queue = app->renders;
    if (!queue || !queue->upload_open || queue->upload_row >= queue->count) { return false; }

    if (input->close_requested) { return false; }
    if (input->key == UI_KEY_ESCAPE) { queue->upload_open = false; app->dirty = true; return true; }
    if (input->mouse != UI_MOUSE_DOWN) { return true; }
    producer_rect panel = upload_panel(app);
    const producer_render_row* row = &queue->jobs[queue->upload_row].row;
    for (size_t i = 0; i < PUBLISH_COUNT; ++i) {
        if (producer_hit(upload_button(panel, i, true), input)) {
            producer_publish_account(app, (producer_site)i);
        }
        if (producer_hit(upload_button(panel, i, false), input) &&
            (row->wav ? i == PUBLISH_SOUNDCLOUD : i != PUBLISH_SOUNDCLOUD || producer_render_wav(app, row))) {
            queue->destinations ^= (u32)1 << i;
        }
    }
    if (producer_hit((producer_rect){panel.x + panel.w - 244, panel.y + 237, 131, 27}, input) && queue->destinations) {
        producer_publish_submit(app, row, queue->destinations);
    }
    if (producer_hit((producer_rect){panel.x + panel.w - 107, panel.y + 237, 93, 27}, input)) { queue->upload_open = false; }
    app->dirty = true;
    return true;
}
