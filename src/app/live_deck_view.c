/*
 ** live_deck_view.c - 2 functions.
 ** live_deck_media - Draw the frame that follows the native audio clock.
 ** live_draw_deck - Paint the platter, video, transport and speed controls.
 ** See also: live_view.c, live_art_win32.c, live_transport.c.
 */

#include "live_private.h"
#include "producer_paint.h"
#include <math.h>
#include <stdio.h>

static void live_deck_media(producer_app* app, producer_rect area, live_deck* deck, const live_track* track) {
    producer_shape(app->painter, area, 4, 0x09080fu);
    if (area.h < 25) { return; }
    if (track && producer_video_paint(deck->video, track->path, app->painter, area, false)) { return; }

    const char* text = !track ? "No media" : deck->failed ? "Media unavailable" :
        !deck->ready ? "Buffering…" : deck->expects_video ? "Waiting for video" : "Audio";
    producer_text(app->painter, area, text, LIVE_MUTED, true);
}

void live_draw_deck(producer_app* app, const live_layout* layout, i32 index) {
    producer_live* live = app->live;
    live_deck* deck = &live->decks[index];
    const live_track* track = deck->pad == LIVE_NONE ? NULL : &live->pads[deck->pad];
    producer_rect panel = layout->decks[index], platter = layout->platter[index];
    u32 accent = index ? LIVE_VIOLET : LIVE_CYAN;
    const char* name = index ? "DECK B" : "DECK A";
    bool active = deck->playing;
    producer_shape(app->painter, panel, 8, active ? accent : LIVE_EDGE);
    producer_shape(app->painter, (producer_rect){panel.x + 1, panel.y + 1, panel.w - 2, panel.h - 2}, 7, LIVE_PANEL);
    producer_fill(app, (producer_rect){panel.x + 15, panel.y + 55, panel.w - 30, 1}, LIVE_EDGE);
    producer_text(app->painter, (producer_rect){panel.x + 15, panel.y + 11, panel.w - 80, 16}, name, accent, false);
    producer_text(app->painter, (producer_rect){panel.x + 15, panel.y + 29, panel.w - 80, 22},
        track ? track->title : "Empty deck", LIVE_INK, false);
    live_button(app, layout->play[index], active ? "Ⅱ" : "▶", accent, active);

    producer_shape(app->painter, (producer_rect){platter.x - 5, platter.y - 5, platter.w + 10, platter.h + 10},
        (f32)platter.w / 2 + 5, active ? accent : LIVE_EDGE);
    producer_shape(app->painter, (producer_rect){platter.x - 4, platter.y - 4, platter.w + 8, platter.h + 8},
        (f32)platter.w / 2 + 4, 0x0d0c13u);
    live_platter(app->painter, platter, deck->angle);
    if (track) {
        char pad[5];
        snprintf(pad, sizeof(pad), "%d", deck->pad);
        producer_text(app->painter, (producer_rect){panel.x + 15, panel.y + 57, 24, 20}, pad, accent, true);
    }

    live_deck_media(app, layout->video[index], deck, track);
    f64 progress = track && track->duration > 0 ? track->head / track->duration : 0;
    live_slider(app, layout->seek[index], progress, accent);
    f64 rate = track ? track->speed : 1;
    live_slider(app, layout->speed[index], rate - .5, accent);
    char time[32], speed[32];
    u32 at = track ? (u32)track->head : 0, end = track ? (u32)track->duration : 0;
    snprintf(time, sizeof(time), "%02u:%02u / %02u:%02u", at / 60, at % 60, end / 60, end % 60);
    snprintf(speed, sizeof(speed), "Speed %.2f×", fmax(.12, fmin(1.9, rate + deck->jog)));
    i32 status = layout->speed[index].y - 21;
    producer_text(app->painter, (producer_rect){panel.x + 15, status, panel.w - 104, 20}, time, LIVE_MUTED, false);
    producer_text(app->painter, (producer_rect){panel.x + panel.w - 95, status, 83, 20}, speed, accent, true);
}
