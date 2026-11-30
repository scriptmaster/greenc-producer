/*
 ** live_gestures.c - 3 functions.
 ** live_pointer_angle - Get a spindle-centered angle from a captured pointer.
 ** live_drag - Apply a speed slider or temporary platter jog movement.
 ** live_deck_input - Route play, speed, jog and scrub actions to one deck.
 ** See also: live_input.c, live_geometry.c, live_transport.c.
 */

#include "live_private.h"
#include "producer_sequence_input.h"
#include <math.h>

static f64 live_pointer_angle(producer_rect platter, const ui_input* input) {
    return atan2(input->y - platter.y - platter.h / 2.0, input->x - platter.x - platter.w / 2.0);
}

bool live_drag(producer_live* live, const live_layout* g, const ui_input* input) {
    i32 i = live->dragging;
    if (i == LIVE_NONE || (input->mouse != UI_MOUSE_DRAG && input->mouse != UI_MOUSE_UP)) { return false; }

    live_deck* deck = &live->decks[i];
    if (input->mouse == UI_MOUSE_UP || deck->pad == LIVE_NONE) {
        deck->jog = 0;
        live->dragging = LIVE_NONE;
        return true;
    }
    if (live->dragging_speed) {
        producer_rect speed = g->speed[i];
        live->pads[deck->pad].speed = .5 + fmin(1, fmax(0, (f64)(input->x - speed.x) / speed.w));
    } else {
        f64 turn = live_pointer_angle(g->platter[i], input);
        f64 motion = remainder(turn - live->jog_angle, 6.283185307179586);
        u64 now = ui_time_ms();
        f64 ms = fmax(12, (f64)(now - live->jog_tick));
        deck->jog = fmin(.49, fmax(-.75, motion * 145 / ms));
        deck->angle += motion * 57.29577951308232;
        live->jog_angle = turn;
        live->jog_tick = now;
    }

    return true;
}

bool live_deck_input(producer_live* live, const live_layout* g, const ui_input* input) {
    for (i32 i = 0; i < 2; ++i) {
        live_deck* deck = &live->decks[i];
        if (deck->pad == LIVE_NONE || !producer_hit(g->decks[i], input)) { continue; }

        live_track* track = &live->pads[deck->pad];
        if (input->mouse == UI_MOUSE_WHEEL && (producer_hit(g->platter[i], input) || producer_hit(g->speed[i], input))) {
            track->speed = fmin(1.5, fmax(.5, track->speed + input->wheel_delta / 6000.0));
            return true;
        }
        if (input->mouse != UI_MOUSE_DOWN) { continue; }

        if (producer_hit(g->play[i], input)) {
            live_trigger(live, deck->pad, input->shift, input->control);
        } else if (producer_hit(g->seek[i], input)) {
            producer_rect seek = g->seek[i];
            track->head = track->duration * fmin(1, fmax(0, (f64)(input->x - seek.x) / seek.w));
            if (deck->playing) { live_audio_flush(live->audio); }
        } else if (producer_hit(g->speed[i], input)) {
            live->dragging = i;
            live->dragging_speed = true;
            ui_input move = *input;
            move.mouse = UI_MOUSE_DRAG;
            live_drag(live, g, &move);
        } else if (producer_hit(g->platter[i], input)) {
            live->selected = deck->pad;
            live->dragging = i;
            live->dragging_speed = false;
            live->jog_angle = live_pointer_angle(g->platter[i], input);
            live->jog_tick = ui_time_ms();
        } else if (producer_hit(g->video[i], input)) {
            live_trigger(live, deck->pad, input->shift, input->control);
        }

        return true;
    }

    return false;
}
