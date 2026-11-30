/*
 ** producer_name.h - 3 functions.
 ** Edit timeline names and draft sample names from the Sampling toolbar.
 ** See also: producer_name.c, producer_sampling.c, producer_sequence_input.c.
 */
#pragma once
#include "producer.h"

producer_rect producer_sample_control(const producer_app* app, i32 offset, i32 width);
void producer_name_draw(producer_app* app);
bool producer_name_input(producer_app* app, const ui_input* input);
