/*
 ** producer_history.h - 3 functions.
 ** producer_history_begin - Record the state immediately before an edit.
 ** producer_history_step - Apply one undo or redo step.
 ** producer_history_clear - Free all retained versions.
 ** See also: producer_history.c, producer_input.c.
 */
#pragma once

#include "producer.h"

bool producer_history_begin(producer_app* app);
void producer_history_step(producer_app* app, bool redo);
void producer_history_clear(producer_app* app);
