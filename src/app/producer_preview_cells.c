#include "producer_canvas.h"

static u32 count_canvases(u32 mask) {
    u32 count = 0;
    for (size_t i = 0; i < PRODUCER_CANVAS_COUNT; ++i) {
        count += (mask >> i) & 1;
    }
    return count;
}

producer_rect producer_preview_cell(const producer_app* app, size_t format) {
    u32 mask = producer_canvas_mask(&app->project);
    if (format >= PRODUCER_CANVAS_COUNT || !(mask & ((u32)1 << format))) { return (producer_rect){0}; }
    u32 count = count_canvases(mask);
    u32 columns = count <= 2 ? count : count <= 6 ? 3 : 4;
    u32 rows = (count + columns - 1) / columns;
    u32 index = count_canvases(mask & (((u32)1 << format) - 1));
    producer_rect area = producer_monitor_area(app);
    i32 x = area.x + (i32)(index % columns) * area.w / (i32)columns;
    i32 y = area.y + (i32)(index / columns) * area.h / (i32)rows;
    return (producer_rect){x + 2, y + 1, area.w / (i32)columns - 4, area.h / (i32)rows - 2};
}
