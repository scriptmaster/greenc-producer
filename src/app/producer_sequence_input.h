/*
 ** producer_sequence_input.h - 3 functions.
 ** producer_hit - Check a client point inside an application rectangle.
 ** producer_sequence_press - Select an item or start a ruler seek.
 ** producer_sequence_drag - Move an arrangement clip or scrub the ruler.
 ** See also: producer_input.c, producer_sequence_input.c.
 */
#pragma once

#include "producer.h"

bool producer_hit(producer_rect rect, const ui_input* input);
void producer_sequence_press(producer_app* app, const ui_input* input);
void producer_sequence_drag(producer_app* app, const ui_input* input);
