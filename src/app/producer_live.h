/*
 ** producer_live.h - 8 functions.
 ** producer_live_create - Create an independent performance session.
 ** producer_live_destroy - Release media, audio output, and background jobs.
 ** producer_live_pause - Pause both decks when leaving the Live workspace.
 ** producer_live_tick - Service media requests, the mixer, and the queue.
 ** producer_live_draw - Paint the native performance workspace.
 ** producer_live_input - Handle performance and assignment controls.
 ** producer_live_key - Route physical keypad keys to the current performance.
 ** producer_live_bind_keys - Bind or unbind native keypad input to the application window.
 ** See also: live_session.c, live_input.c, live_view.c, live_keys_win32.c.
 */
#pragma once

#include "producer.h"

producer_live* producer_live_create(const char* folder);
void producer_live_destroy(producer_live* live);
void producer_live_pause(producer_live* live);
bool producer_live_tick(producer_live* live, bool performing, bool visible);
void producer_live_draw(producer_app* app);
bool producer_live_input(producer_app* app, const ui_input* input);
bool producer_live_key(producer_app* app, i32 pad, bool fade, bool queue);
bool producer_live_bind_keys(producer_app* app, bool bind);
