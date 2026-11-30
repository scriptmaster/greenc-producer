/*
 ** producer_controls.c - 4 functions.
 ** producer_fill - Fill one rectangle inside the native framebuffer.
 ** producer_box - Paint a dark or gold compact action button.
 ** producer_tab_area - Align the visible tabs with their hit targets.
 ** producer_layout - Calculate tab, library, preview, range and timeline rectangles.
 ** See also: producer.h, producer_paint.h, producer_view.c.
 */

#include "producer_view.h"
#include <math.h>

void producer_fill(producer_app* app, producer_rect area, u32 color) {
    producer_shape(app->painter, area, 0, color);
}

void producer_box(producer_app* app, producer_rect area, const char* text, bool selected) {
    producer_shape(app->painter, area, 3, selected ? 0xb99b51u : COLOR_BORDER);
    producer_shape(app->painter, (producer_rect){area.x + 1, area.y + 1, area.w - 2, area.h - 2}, 2,
        selected ? COLOR_SELECTED : COLOR_BUTTON);
    producer_text(app->painter, area, text, selected ? 0xfff1c4u : COLOR_INK, true);
}

producer_rect producer_tab_area(producer_tab tab) {
    static const i32 edges[] = {179, 251, 317, 360, 413, 473, 526};
    size_t i = (size_t)tab;
    if (i >= sizeof(edges) / sizeof(*edges) - 1) { return (producer_rect){0}; }

    return (producer_rect){edges[i], 46, edges[i + 1] - edges[i], 25};
}

void producer_layout(producer_app* app) {
    i32 w = (i32)app->client_width, h = (i32)app->client_height;
    i32 content = w - 181, y = (i32)fmax(245, h - 237);
    i32 split = content / 2;
    i32 sample_left = app->sampling_layout == 2 ? 185 : 185 + split;
    i32 toolbar_y = y - 35;
    i32 range_y = toolbar_y - 58;
    i32 source_width = (app->sampling_layout == 1 ? content : split) - 12;
    i32 sample_width = w - sample_left - 11;
    f64 toolbar_scale = fmax(.60, fmin(1, (sample_width - 166) / 303.0));
    i32 name_left = (i32)round(303 * toolbar_scale);
    i32 name_width = (i32)fmax(22, fmin(180, sample_width - name_left - 92));
    app->geometry = (producer_geometry){
        .width = w, .height = h, .timeline_x = 212, .timeline_y = y,
        .library = {0, 40, 176, h - 62},
        .body = {178, 71, w - 181, y - 72},
        .source_view = {185, 107, source_width, toolbar_y - 112},
        .source_slider = {221, toolbar_y, source_width - 125, 24},
        .sample_view = {sample_left, 107, w - sample_left - 11, range_y - 107},
        .range = {sample_left, range_y, w - sample_left - 11, 53},
        .sample_name = {sample_left + name_left, toolbar_y, name_width, 24},
        .add_sample = {sample_left + name_left + name_width + 5, toolbar_y, 87, 24},
        .sample_controls_scale = toolbar_scale,
        .ruler = {212, y + 31, w - 217, 130},
        .transport = {178, y, w - 181, 30},
        .open = {w - 219, 7, 46, 25},
        .save = {w - 72, 7, 65, 25},
        .scale = 40
    };
}
