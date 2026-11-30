/*
 ** live_view.c - 3 functions.
 ** live_button - Draw one high-contrast neon performance control.
 ** live_slider - Draw a seek or speed control with a visible pointer target.
 ** producer_live_draw - Paint the theater-style three-column performance workspace.
 ** See also: live_deck_view.c, live_center_view.c, live_geometry.c.
 */

#include "live_private.h"
#include "producer_paint.h"
#include <math.h>

void live_button(producer_app* app, producer_rect area, const char* text, u32 accent, bool selected) {
    producer_shape(app->painter, area, 5, selected ? accent : LIVE_EDGE);
    producer_shape(app->painter, (producer_rect){area.x + 1, area.y + 1, area.w - 2, area.h - 2}, 4,
        selected ? 0x2b2439u : 0x211c2du);
    producer_text(app->painter, area, text, selected ? accent : LIVE_INK, true);
}

void live_slider(producer_app* app, producer_rect area, f64 fraction, u32 accent) {
    fraction = fmax(0, fmin(1, fraction));
    i32 level = (i32)round((area.w - 8) * fraction);
    i32 center = area.y + area.h / 2;
    producer_shape(app->painter, (producer_rect){area.x, center - 2, area.w, 4}, 2, LIVE_EDGE);
    producer_shape(app->painter, (producer_rect){area.x, center - 2, level + 4, 4}, 2, accent);
    producer_shape(app->painter, (producer_rect){area.x + level, center - 6, 8, 12}, 3, accent);
}

void producer_live_draw(producer_app* app) {
    live_layout g = live_geometry(app);
    producer_shape(app->painter, g.body, 8, LIVE_BG);
    if (!app->live) {
        producer_text(app->painter, g.body, "Live could not initialize.", LIVE_INK, true);
        return;
    }

    producer_fill(app, (producer_rect){5, g.body.y, g.body.w, 1}, LIVE_EDGE);
    live_draw_deck(app, &g, 0);
    live_draw_deck(app, &g, 1);
    live_draw_center(app, &g);
    i32 y = app->geometry.timeline_y;
    producer_text(app->painter, (producer_rect){14, y + 15, 145, 22}, "Space   Play / pause", LIVE_MUTED, false);
    producer_text(app->painter, (producer_rect){14, y + 37, 145, 22}, "Shift + pad   Fade", LIVE_CYAN, false);
    producer_text(app->painter, (producer_rect){14, y + 59, 145, 22}, "Ctrl + pad   Queue", LIVE_VIOLET, false);
}
