/*
 ** producer_sequence_view.c - 5 functions.
 ** sequence_commands - Center the current workspace actions.
 ** sequence_grid - Paint the scrollable seconds ruler and track grid.
 ** sequence_items - Draw arranged source and text clips.
 ** sequence_properties - Draw the selected clip's time and stream controls.
 ** producer_draw_sequence - Paint the timeline that remains across tabs.
 ** See also: producer_view.h, producer_input.c.
 */

#include "producer_view.h"
#include "producer_render.h"
#include "sequence_controls.h"
#include <math.h>
#include <stdio.h>

static void sequence_commands(producer_app* app) {
    producer_rect area = app->geometry.transport;
    producer_text(app->painter, (producer_rect){area.x + 8, area.y, 90, 30}, "Timeline", COLOR_MUTED, false);
    if (app->tab == PRODUCER_SAMPLING) {
        i32 x = area.x + area.w / 2 - 76;
        const char* labels[] = {"Split", "Source", "Editor"};
        const i32 widths[] = {42, 55, 50};
        for (u32 i = 0; i < 3; ++i) {
            producer_box(app, (producer_rect){x, area.y + 3, widths[i], 24}, labels[i], app->sampling_layout == i);
            x += widths[i] + 3;
        }
    } else if (app->tab == PRODUCER_TIMELINE) {
        i32 x = area.x + area.w / 2 - 140;
        producer_box(app, (producer_rect){x, area.y + 3, 68, 24}, "Duplicate", false);
        producer_box(app, (producer_rect){x + 72, area.y + 3, 61, 24}, "Remove", false);
        producer_box(app, (producer_rect){x + 137, area.y + 3, 65, 24}, app->playing ? "Ⅱ Pause" : "▶ Play", app->playing);
        producer_box(app, producer_export_control(app), "Export", producer_export_ready(app));
        producer_box(app, producer_canvases_control(app), "Canvases", false);
        producer_box(app, (producer_rect){area.x + area.w - 57, area.y + 3, 56, 24}, "Follow", app->follow);
    }
}

static void sequence_grid(producer_app* app, producer_rect ruler) {
    producer_fill(app, (producer_rect){178, ruler.y, app->geometry.width - 182, ruler.h}, 0x141a16u);
    producer_fill(app, (producer_rect){ruler.x, ruler.y, ruler.w, 16}, 0x1a241eu);
    for (i32 row = 0; row < 5; ++row) {
        i32 y = ruler.y + 18 + row * 22;
        producer_fill(app, (producer_rect){179, y, 33, 21}, 0x252f28u);
        char name[8];
        snprintf(name, sizeof(name), "%c", row < 4 ? '4' - row : 'T');
        producer_text(app->painter, (producer_rect){182, y, 26, 21}, name, COLOR_MUTED, false);
        producer_fill(app, (producer_rect){212, y, ruler.w, 1}, 0x33423au);
    }

    f64 scale = app->geometry.scale;
    i32 eighth = (i32)floor(app->sequence_scroll * 8);
    i32 limit = eighth + (i32)(ruler.w / scale * 8) + 3;
    for (; eighth < limit; ++eighth) {
        i32 x = ruler.x + (i32)round(((f64)eighth / 8 - app->sequence_scroll) * scale);
        if (x < ruler.x || x >= ruler.x + ruler.w) { continue; }
        bool second = eighth % 8 == 0;
        i32 grid_top = second ? 16 : 18;
        producer_fill(app, (producer_rect){x, ruler.y + grid_top, 1, ruler.h - grid_top},
            second ? 0x3e4b40u : 0x243127u);
        if (second && x + 10 < ruler.x + ruler.w) {
            char label[16];
            snprintf(label, sizeof(label), "%ds", eighth / 8);
            i32 room = (i32)fmin(32, ruler.x + ruler.w - x - 6);
            producer_text(app->painter, (producer_rect){x + 6, ruler.y + 1, room, 14}, label, COLOR_MUTED, false);
        }
    }
}

static void sequence_items(producer_app* app, producer_rect ruler) {
    f64 scale = app->geometry.scale, scroll = app->sequence_scroll;
    for (size_t i = 0; i < app->project.clip_count; ++i) {
        const producer_clip* clip = &app->project.clips[i];
        i32 left = ruler.x + (i32)round((clip->at - scroll) * scale);
        i32 right = left + (i32)fmax(3, round(producer_clip_length(clip) * scale));
        i32 x = (i32)fmax(ruler.x, left), end = (i32)fmin(ruler.x + ruler.w, right);
        i32 row = 3 - (i32)fmin(clip->lane, 3);
        i32 y = ruler.y + 19 + row * 22;
        if (x >= end) { continue; }

        bool selected = i == app->clip;
        producer_fill(app, (producer_rect){x, y, end - x, 20}, selected ? 0x6b562au : 0x335a47u);
        producer_fill(app, (producer_rect){x, y, end - x, 1}, selected ? COLOR_GOLD : 0x648f74u);
        if (left >= ruler.x) { producer_fill(app, (producer_rect){x, y + 1, 2, 17}, 0xb29b55u); }
        producer_text(app->painter, (producer_rect){x + 4, y, end - x - 7, 18}, clip->name, COLOR_INK, false);
    }

    for (size_t i = 0; i < app->project.title_count; ++i) {
        const producer_title* title = &app->project.titles[i];
        i32 left = ruler.x + (i32)round((title->at - scroll) * scale);
        i32 right = left + (i32)fmax(3, round(title->duration * scale));
        i32 x = (i32)fmax(ruler.x, left), end = (i32)fmin(ruler.x + ruler.w, right);
        i32 y = ruler.y + 107;
        if (x >= end) { continue; }

        producer_fill(app, (producer_rect){x, y, end - x, 20}, 0x5a4461u);
        producer_fill(app, (producer_rect){x, y, end - x, 1}, 0x7c6590u);
        producer_text(app->painter, (producer_rect){x + 4, y, end - x - 7, 18}, title->text, COLOR_INK, false);
    }
}

static void sequence_properties(producer_app* app) {
    if (app->project.clip_count == 0) { return; }

    const producer_clip* clip = app->clip < app->project.clip_count ? &app->project.clips[app->clip] : NULL;
    producer_sequence_controls c = sequence_controls(app);
    producer_box(app, c.cut, "✂", clip && !clip->loop);
    producer_box(app, c.loop, "⟳", clip && clip->loop);
    producer_box(app, c.fewer, "−", false);
    producer_box(app, c.more, "+", false);
    char values[56];
    snprintf(values, sizeof(values), "%u×", clip ? clip->repeats : 1);
    producer_box(app, c.repeats, values, clip && clip->loop);
    snprintf(values, sizeof(values), "At %.2f", clip ? clip->at : 0);
    producer_box(app, c.position, values, false);
    f64 max = fmax(app->project.end, app->geometry.ruler.w / app->geometry.scale);
    i32 bar = clip && max > 0 ? (i32)round(c.position.w * clip->at / max) : 0;
    producer_fill(app, (producer_rect){c.position.x, c.position.y + c.position.h - 3, bar, 2}, COLOR_GOLD);
    f64 fade_in = clip ? clip->fade_in : 0, fade_out = clip ? clip->fade_out : 0;
    f64 gain = clip ? 20 * log10(fmax(.01, clip->gain)) : 0;
    snprintf(values, sizeof(values), "%.2f", fade_in);
    producer_dial(app, c.fade_in, fade_in / 5, values);
    snprintf(values, sizeof(values), "%.2f", fade_out);
    producer_dial(app, c.fade_out, fade_out / 5, values);
    snprintf(values, sizeof(values), "%.1fdB", gain);
    producer_dial(app, c.gain, (gain + 10) / 20, values);
    producer_box(app, c.video, "▣", clip && clip->video);
    producer_box(app, c.audio, "♪", clip && clip->audio);
}

void producer_draw_sequence(producer_app* app) {
    const producer_geometry* g = &app->geometry;
    producer_fill(app, (producer_rect){177, g->timeline_y, g->width - 179, 193}, COLOR_CHROME);
    sequence_commands(app);
    sequence_grid(app, g->ruler);
    sequence_items(app, g->ruler);

    i32 playhead = g->ruler.x + (i32)round((app->playhead - app->sequence_scroll) * g->scale);
    if (playhead >= g->ruler.x && playhead < g->ruler.x + g->ruler.w) {
        producer_fill(app, (producer_rect){playhead, g->ruler.y + 16, 1, g->ruler.h - 16}, COLOR_GOLD);
        for (i32 y = 0; y < 5; ++y) {
            producer_fill(app, (producer_rect){playhead - 4 + y, g->ruler.y + 15 + y, 9 - 2 * y, 1}, COLOR_GOLD);
        }
    }

    producer_rect rail = sequence_controls(app).scroll;
    producer_fill(app, rail, 0x131714u);
    f64 shown = g->ruler.w / g->scale;
    f64 total = fmax(shown, app->project.end + 1);
    i32 scroll = (i32)(app->sequence_scroll / total * g->ruler.w);
    i32 thumb = (i32)(shown / total * g->ruler.w);
    producer_fill(app, (producer_rect){rail.x + scroll, rail.y + 1, thumb, 4}, 0x3b4540u);
    sequence_properties(app);
}
