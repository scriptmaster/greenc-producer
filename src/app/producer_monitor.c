/*
 ** producer_monitor.c - 5 functions.
 ** producer_active_video - Find the top active video clip.
 ** monitor_color - Read a saved title color with a display fallback.
 ** monitor_titles - Paint the text overlays under the playback clock.
 ** producer_draw_monitor - Draw the current timeline frame and clip strip.
 ** producer_draw_other - Show saved titles or an explicit port status.
 ** See also: producer_view.h, producer_transport.c.
 */

#include "producer_view.h"
#include "producer_transport.h"
#include "producer_canvas.h"
#include "producer_render.h"
#include <math.h>
#include <stdlib.h>

static u32 monitor_color(const char* text, u32 fallback) {
    if (*text != '#') { return fallback; }

    char* end = NULL;
    unsigned long value = strtoul(text + 1, &end, 16);
    return end == text + 7 && *end == '\0' ? (u32)value : fallback;
}

void producer_draw_titles(producer_app* app, producer_rect picture) {
    for (size_t i = 0; i < app->project.title_count; ++i) {
        const producer_title* title = &app->project.titles[i];
        if (app->playhead < title->at || app->playhead >= title->at + title->duration) { continue; }

        producer_rect card = {picture.x + (i32)(title->x * picture.w) - 85,
            picture.y + (i32)(title->y * picture.h) - 15, 170, 30};
        if (title->background[0] == '#') { producer_fill(app, card, monitor_color(title->background, 0xa7142au)); }
        producer_text(app->painter, card, title->text, monitor_color(title->ink, COLOR_INK), true);
    }
}

void producer_draw_monitor(producer_app* app) {
    producer_rect picture = producer_monitor_area(app);
    producer_rect active = {picture.x + picture.w + 3, picture.y, 149, picture.h};
    producer_fill(app, picture, COLOR_MONITOR);
    producer_fill(app, active, COLOR_CHROME);
    producer_draw_canvases(app);
    size_t inset = producer_inset_clip(app);
    if (inset < app->project.clip_count) {
        f64 scale = app->project.clips[inset].transform.scale;
        producer_box(app, producer_inset_control(app), "Inset", scale > 0 && scale < 1);
    }
    i32 y = active.y + 2;
    for (size_t i = 0; i < app->project.clip_count; ++i) {
        const producer_clip* item = &app->project.clips[i];
        if (app->playhead >= item->at && app->playhead < item->at + producer_clip_length(item)) {
            producer_text(app->painter, (producer_rect){active.x + 5, y, active.w - 8, 24}, item->name, COLOR_INK, false);
            y += 25;
        }
    }

    i32 line = picture.y + picture.h + 7;
    producer_box(app, (producer_rect){picture.x + 2, line, 28, 24}, app->playing ? "Ⅱ" : "▶", app->playing);
    i32 rail = picture.w - (inset < app->project.clip_count ? 103 : 40);
    producer_fill(app, (producer_rect){picture.x + 35, line + 11, rail, 4}, 0x404c44u);
    i32 progress = app->project.end > 0 ? (i32)((rail - 5) * app->playhead / app->project.end) : 0;
    producer_fill(app, (producer_rect){picture.x + 34 + progress, line + 6, 8, 14}, COLOR_GOLD);
}

void producer_draw_other(producer_app* app) {
    const producer_geometry* g = &app->geometry;
    if (app->tab == PRODUCER_TEXT) {
        producer_rect picture = {185, 78, g->width - 382, g->timeline_y - 116};
        producer_fill(app, picture, COLOR_MONITOR);
        producer_draw_titles(app, picture);
        producer_text(app->painter, (producer_rect){picture.x + picture.w + 12, 80, 160, 23}, "Saved titles", COLOR_MUTED, false);
        for (size_t i = 0; i < app->project.title_count && i < 20; ++i) {
            producer_text(app->painter, (producer_rect){picture.x + picture.w + 12, 106 + 21 * (i32)i, 158, 21},
                app->project.titles[i].text, COLOR_INK, false);
        }
    } else {
        producer_render_draw(app);
    }
}
