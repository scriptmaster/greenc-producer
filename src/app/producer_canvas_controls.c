#include "producer_render.h"
#include "producer_history.h"
#include "producer_paint.h"
#include "producer_sequence_input.h"
#include "producer_transport.h"
#include "ui/ui_dialog.h"
#include <stdio.h>

producer_rect producer_canvases_control(const producer_app* app) {
    producer_rect bar = app->geometry.transport;
    return (producer_rect){bar.x + bar.w - 153, bar.y + 3, 89, 24};
}

producer_rect producer_export_control(const producer_app* app) {
    producer_rect bar = app->geometry.transport;
    return (producer_rect){bar.x + bar.w / 2 + 66, bar.y + 3, 72, 24};
}

bool producer_canvas_press(producer_app* app, const ui_input* input) {
    if (app->tab != PRODUCER_TIMELINE || input->mouse != UI_MOUSE_DOWN) { return false; }
    if (producer_hit(producer_export_control(app), input)) {
        producer_render_enqueue(app, false);
        return true;
    }
    if (!producer_hit(producer_canvases_control(app), input)) { return false; }

    ui_popup_item items[PRODUCER_CANVAS_COUNT];
    char names[PRODUCER_CANVAS_COUNT][54];
    u32 mask = producer_canvas_mask(&app->project);
    for (size_t i = 0; i < PRODUCER_CANVAS_COUNT; ++i) {
        const producer_canvas* canvas = &producer_canvases[i];
        snprintf(names[i], sizeof(names[i]), "%s%s  %u × %u", mask & ((u32)1 << i) ? "✓ " : "    ",
            canvas->name, canvas->width, canvas->height);
        items[i] = (ui_popup_item){names[i], (u16)(i + 1)};
    }
    u16 selected = ui_popup_menu(app->window, input->x, input->y, items, PRODUCER_CANVAS_COUNT);
    if (selected && selected <= PRODUCER_CANVAS_COUNT) {
        u32 updated = mask ^ ((u32)1 << (selected - 1));
        if (updated && producer_history_begin(app)) {
            app->project.canvas_mask = updated;
            app->seen_canvases = 0;
        }
    }
    return true;
}
