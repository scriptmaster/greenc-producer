/*
 ** producer_render.h - 8 functions.
 ** Producer's native render queue and completed result actions.
 ** See also: render_queue_win32.c, producer_render_view.c.
 */
#pragma once
#include "producer.h"
#include "producer_canvas.h"

#define PRODUCER_RENDER_ROWS 24

typedef enum { RENDER_QUEUED, RENDER_PREPARING, RENDER_ENCODING, RENDER_FINISHING,
    RENDER_DONE, RENDER_FAILED, RENDER_CANCELLED } producer_render_state;

typedef struct {
    producer_render_state state;
    bool wav;
    size_t canvas, source;
    f64 progress, elapsed, cpu, duration;
    u64 document, revision;
    char file[PRODUCER_PATH], title[160], message[128];
} producer_render_row;

producer_render_queue* producer_render_create(void);
void producer_render_destroy(producer_render_queue* queue);
void producer_render_poll(producer_app* app);
bool producer_render_enqueue(producer_app* app, bool wav);
size_t producer_render_rows(producer_app* app, producer_render_row output[PRODUCER_RENDER_ROWS]);
void producer_render_draw(producer_app* app);
bool producer_render_input(producer_app* app, const ui_input* input);
size_t producer_render_add_source(producer_app* app, const char* name, bool wav, f64 duration);
void producer_render_library(producer_app* app);
bool producer_render_action(producer_app* app, const producer_render_row* row, bool folder);
producer_rect producer_canvases_control(const producer_app* app);
producer_rect producer_export_control(const producer_app* app);
bool producer_canvas_press(producer_app* app, const ui_input* input);
const producer_render_row* producer_render_wav(const producer_app* app, const producer_render_row* row);
bool producer_export_ready(const producer_app* app);
