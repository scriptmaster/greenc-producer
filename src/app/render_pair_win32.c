/*
 ** render_pair_win32.c - 1 function.
 ** Find a completed lossless mix from the same project revision as a video.
 ** See also: render_queue_win32.c, producer_publish_view.c.
 */
#include "render_queue_win32.h"

const producer_render_row* producer_render_wav(const producer_app* app, const producer_render_row* row) {
    if (row->wav) { return row; }
    if (!app->renders) { return NULL; }

    for (size_t i = app->renders->count; i > 0; --i) {
        const producer_render_row* mix = &app->renders->jobs[i - 1].row;
        if (mix->wav && mix->state == RENDER_DONE && mix->document == row->document && mix->revision == row->revision) {
            return mix;
        }
    }
    return NULL;
}
