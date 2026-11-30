/*
 ** producer_transport.h - 4 functions.
 ** producer_toggle - Play or pause the requested focused transport.
 ** producer_change_tab - Switch workspaces and keep the main timeline in place.
 ** producer_place - Put the current source range on the timeline.
 ** producer_sequence_end - Recalculate arrangement length after an edit.
 ** See also: producer_transport.c, producer_sequence_input.c.
 */
#pragma once

#include "producer.h"

void producer_toggle(producer_app* app, producer_transport focus);
void producer_change_tab(producer_app* app, producer_tab tab);
void producer_place(producer_app* app);
producer_drag producer_sample_handle(const producer_app* app, const ui_input* input);
bool producer_has_sample(const producer_app* app);
producer_clip producer_sample_range(const producer_app* app);
void producer_sample_apply(producer_app* app, const producer_clip* range);
void producer_select_clip(producer_app* app, size_t index);
void producer_clear_clip(producer_app* app);
void producer_sample_reset(producer_app* app);
f64 producer_media_time(f64 start, f64 end, f64 elapsed);
void producer_seek(producer_app* app);
void producer_timeline_picture(producer_app* app);
void producer_sample_picture(producer_app* app, const char* file);
void producer_sequence_end(producer_app* app);
