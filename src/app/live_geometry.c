/*
 ** live_geometry.c - 1 function.
 ** live_geometry - Position two decks and the center pad and queue controls.
 ** See also: live_view.c, live_input.c, live_private.h.
 */

#include "live_private.h"
#include <math.h>

live_layout live_geometry(const producer_app* app) {
    i32 width = app->geometry.width;
    i32 room = app->geometry.timeline_y - 84;
    live_layout g = {.body = {5, 74, width - 10, room + 6}};
    i32 side = (i32)fmax(104, fmin(440, (width - 50) * .255));
    i32 center = width - side * 2 - 40;
    g.center = (producer_rect){side + 20, 80, center, room - 8};
    g.decks[0] = (producer_rect){10, 80, side, room - 8};
    g.decks[1] = (producer_rect){width - side - 10, 80, side, room - 8};
    for (i32 i = 0; i < 2; ++i) {
        producer_rect deck = g.decks[i];
        i32 size = (i32)fmax(0, fmin(deck.w - 34, (deck.h - 115) * .61));
        g.play[i] = (producer_rect){deck.x + deck.w - 58, deck.y + 12, 44, 38};
        g.platter[i] = (producer_rect){deck.x + (deck.w - size) / 2, deck.y + 78, size, size};
        i32 monitor_top = g.platter[i].y + size + 10;
        g.video[i] = (producer_rect){deck.x + 15, monitor_top, deck.w - 30, deck.y + deck.h - monitor_top - 77};
        g.seek[i] = (producer_rect){deck.x + 15, deck.y + deck.h - 69, deck.w - 30, 16};
        g.speed[i] = (producer_rect){deck.x + 15, deck.y + deck.h - 28, deck.w - 30, 19};
    }

    i32 x = g.center.x + 12, y = g.center.y + 11, w = center - 24;
    g.local = (producer_rect){x, y, 63, 31};
    g.query = (producer_rect){x + 69, y, w - 136, 31};
    g.go = (producer_rect){x + w - 61, y, 61, 31};
    i32 cap = (i32)fmax(28, fmin(67, (room - 192) / 5.0));
    i32 gap = 6, key = (w - gap * 2) / 3;
    y += 64;
    for (i32 pad = 1; pad < LIVE_PADS; ++pad) {
        i32 row = (9 - pad) / 3, column = (pad - 1) % 3;
        g.pads[pad] = (producer_rect){x + column * (key + gap), y + row * (cap + gap), key, cap};
    }
    i32 bottom = y + 3 * (cap + gap);
    g.pads[0] = (producer_rect){x, bottom, key, cap};
    g.clear = (producer_rect){x + key + gap, bottom, key, cap};
    g.next = (producer_rect){x + 2 * (key + gap), bottom, key, cap};
    i32 top = bottom + cap + 9;
    g.list_tab = (producer_rect){x, top, w, 27};
    g.list = (producer_rect){x, top + 31, w, (i32)fmax(0, g.center.y + g.center.h - top - 43)};

    return g;
}
