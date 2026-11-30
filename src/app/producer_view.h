/*
 ** producer_view.h - 8 functions.
 ** producer_tab_area - Return a top-level tab's visible and clickable rectangle.
 ** producer_draw_header - Draw project actions, memory and source header.
 ** producer_draw_library - Draw existing sources and their local status.
 ** producer_draw_sampling - Draw the selected split layout and cue range.
 ** producer_draw_monitor - Draw the timeline picture and active clips.
 ** producer_draw_sequence - Draw the persistent edit lanes and playhead.
 ** producer_draw_other - Draw available title and music project views.
 ** producer_active_video - Find the highest visible clip at the playhead.
 ** See also: producer_view.c, producer_sampling.c, producer_sequence_view.c.
 */
#pragma once

#include "producer_paint.h"
#include "producer_video.h"

producer_rect producer_tab_area(producer_tab tab);
void producer_draw_header(producer_app* app);
void producer_draw_library(producer_app* app);
void producer_draw_sampling(producer_app* app);
void producer_draw_canvases(producer_app* app);
void producer_draw_titles(producer_app* app, producer_rect canvas);
void producer_draw_monitor(producer_app* app);
void producer_draw_sequence(producer_app* app);
void producer_draw_other(producer_app* app);
size_t producer_video_stack(const producer_app* app, f64 position, const producer_clip* stack[PRODUCER_VIDEO_LAYERS]);
f64 producer_layer_time(const producer_clip* clip, f64 position);
f64 producer_layer_opacity(const producer_clip* clip, f64 position);
bool producer_monitor_press(producer_app* app, const ui_input* input);
void producer_monitor_drag(producer_app* app, const ui_input* input);
const producer_clip* producer_video_at(const producer_app* app, f64 position);
const producer_clip* producer_active_video(const producer_app* app);
