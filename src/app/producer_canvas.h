/*
 ** producer_canvas.h - 5 functions.
 ** producer_canvas_id - Get the project preview canvas ID.
 ** producer_canvas_rect - Fit the project canvas to a workspace rectangle.
 ** producer_monitor_area - Get the shared timeline preview bounds.
 ** producer_inset_control - Get the inset toggle bounds.
 ** producer_inset_clip - Resolve the active overlay eligible for inset editing.
 ** See also: project_canvas.c, producer_monitor_edit.c, producer_monitor.c.
 */
#pragma once
#include "producer.h"

typedef struct {
    const char* id;
    const char* name;
    u32 width, height;
} producer_canvas;

extern const producer_canvas producer_canvases[PRODUCER_CANVAS_COUNT];
size_t producer_canvas_index(const char* id);
u32 producer_canvas_mask(const producer_project* project);
producer_rect producer_canvas_fit(const producer_canvas* format, producer_rect area);
producer_transform producer_canvas_transform(const producer_project* project, const producer_clip* clip, size_t format);
const char* producer_canvas_id(const producer_project* project);
producer_rect producer_canvas_rect(const producer_project* project, producer_rect area);
producer_rect producer_preview_cell(const producer_app* app, size_t format);
producer_rect producer_monitor_area(const producer_app* app);
producer_rect producer_inset_control(const producer_app* app);
size_t producer_inset_clip(const producer_app* app);
producer_rect producer_inset_bounds(const producer_app* app, producer_rect canvas, const producer_transform* transform);
