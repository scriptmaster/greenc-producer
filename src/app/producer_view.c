/*
 ** producer_view.c - 4 functions.
 ** draw_header_meter - Paint a cached reading and its fill.
 ** producer_draw_header - Draw the shared project and resource header.
 ** producer_draw_library - Draw the current local-source library.
 ** producer_draw - Paint tabs and stable workspace geometry.
 ** See also: producer_view.h, producer_controls.c.
 */

#include "producer_view.h"
#include "audio_editor.h"
#include "producer_live.h"
#include <math.h>

static void draw_header_meter(producer_app* app, i32 x, i32 width, const producer_meter_reading* reading) {
    producer_text(app->painter, (producer_rect){x, 5, width, 15}, reading->label, 0xa5d8ffu, false);
    producer_fill(app, (producer_rect){x, 23, width, 4}, 0x243b4au);
    i32 level = (i32)round(width * fmax(0, fmin(1, reading->fill)));
    producer_fill(app, (producer_rect){x, 23, level, 4}, 0x66aee3u);
}

void producer_draw_header(producer_app* app) {
    i32 width = app->geometry.width;
    producer_fill(app, (producer_rect){0, 0, width, 40}, COLOR_CHROME);
    producer_fill(app, (producer_rect){0, 39, width, 1}, 0x313a34u);
    i32 x = width - 548;
    i32 field = (i32)fmax(0, fmin(532, x - 18));
    if (app->tab != PRODUCER_LIVE) {
        producer_fill(app, (producer_rect){8, 7, field, 26}, COLOR_BORDER);
        producer_fill(app, (producer_rect){9, 8, field - 2, 24}, 0x242923u);
        producer_text(app->painter, (producer_rect){14, 7, field - 18, 26}, "YouTube link or keywords", COLOR_MUTED, false);
    }

    const producer_meters* meters = &app->meters;
    draw_header_meter(app, x, 97, &meters->buffer);
    draw_header_meter(app, x + 101, 84, &meters->ram);
    draw_header_meter(app, x + 189, 68, &meters->cpu);
    producer_box(app, app->geometry.open, "Open", false);
    producer_box(app, (producer_rect){app->geometry.open.x - 64, 7, 30, 25}, "↶", false);
    producer_box(app, (producer_rect){app->geometry.open.x - 32, 7, 30, 25}, "↷", false);
    if (app->project.embedded) {
        producer_box(app, (producer_rect){width - 169, 7, 94, 25}, "Embedded", true);
    }
    producer_box(app, app->geometry.save, "Save .pjn", false);
}

void producer_draw_library(producer_app* app) {
    producer_rect library = app->geometry.library;
    producer_fill(app, library, COLOR_CHROME);
    producer_fill(app, (producer_rect){175, library.y, 1, library.h}, 0x344037u);
    producer_text(app->painter, (producer_rect){6, 43, 155, 21}, "LIBRARY", COLOR_MUTED, false);
    for (size_t index = 0; index < app->project.source_count; ++index) {
        const producer_source* source = &app->project.sources[index];
        i32 y = 67 + 106 * (i32)index;
        if (y + 103 > app->geometry.height - 23) { break; }

        producer_fill(app, (producer_rect){7, y, 161, 102}, app->source == index ? COLOR_GOLD : COLOR_BORDER);
        producer_fill(app, (producer_rect){8, y + 1, 159, 100}, 0x202923u);
        producer_rect image = {8, y + 1, 159, 80};
        producer_fill(app, image, COLOR_MONITOR);
        char path[PRODUCER_PATH];
        if (index == app->source && producer_path(app->folder, source->file, path)) {
            producer_video_paint(app->source_video, path, app->painter, image, false);
        }
        if (source->file[0]) {
            producer_text(app->painter, (producer_rect){11, y + 65, 40, 16}, "✓", 0x9de6b8u, false);
        }
        producer_text(app->painter, (producer_rect){11, y + 80, 153, 20}, source->title, COLOR_INK, false);
    }
}

void producer_draw(producer_app* app) {
    static const char* tabs[] = {"Sampling", "Timeline", "Text", "Audio", "Render", "Live"};
    static const i32 widths[] = {72, 66, 43, 53, 60, 53};
    const producer_geometry* g = &app->geometry;
    producer_fill(app, (producer_rect){0, 0, g->width, g->height}, COLOR_BG);
    producer_draw_header(app);
    if (app->tab != PRODUCER_LIVE) {
        producer_draw_library(app);
        producer_fill(app, g->body, COLOR_BORDER);
        producer_fill(app, (producer_rect){g->body.x + 1, g->body.y + 1, g->body.w - 2, g->body.h - 2}, COLOR_PANEL);
    }
    i32 x = 179;
    for (size_t i = 0; i < sizeof(widths) / sizeof(widths[0]); ++i) {
        producer_box(app, (producer_rect){x, 46, widths[i], 25}, tabs[i], (size_t)app->tab == i);
        x += widths[i];
    }

    if (app->tab == PRODUCER_SAMPLING) {
        producer_draw_sampling(app);
    } else if (app->tab == PRODUCER_TIMELINE) {
        producer_draw_monitor(app);
    } else if (app->tab == PRODUCER_AUDIO) {
        audio_draw(app);
    } else if (app->tab == PRODUCER_LIVE) {
        producer_live_draw(app);
    } else {
        producer_draw_other(app);
    }

    producer_draw_sequence(app);
    producer_fill(app, (producer_rect){0, g->height - 22, g->width, 22}, COLOR_CHROME);
    producer_fill(app, (producer_rect){0, g->height - 22, g->width, 1}, COLOR_BORDER);
    producer_text(app->painter, (producer_rect){6, g->height - 21, g->width - 12, 19}, app->status, COLOR_MUTED, false);
}
