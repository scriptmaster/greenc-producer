/*
 ** live_commands.c - 4 functions.
 ** live_queue_remove - Remove one pad from the FIFO.
 ** live_next - Request the first queued track.
 ** live_trigger - Select, toggle, crossfade to, or queue a numbered pad.
 ** producer_live_key - Route a native pad shortcut to the performance.
 ** See also: live_transport.c, live_input.c, live_private.h.
 */

#include "live_private.h"
#include <stdio.h>
#include <string.h>

void live_queue_remove(producer_live* live, i32 pad) {
    for (i32 i = 0; i < live->queue_count; ++i) {
        if (live->queue[i] != pad) { continue; }

        --live->queue_count;
        memmove(live->queue + i, live->queue + i + 1, (size_t)(live->queue_count - i) * sizeof(live->queue[0]));
        live->row_offset = 0;
        break;
    }
}

void live_next(producer_live* live, bool fade) {
    if (!live->queue_count) { return; }

    live->selected = live->pending = live->queue[0];
    live->fade_pending = fade;
}

void live_trigger(producer_live* live, i32 pad, bool fade, bool queue) {
    if (pad < 0 || pad >= LIVE_PADS) { return; }

    live->selected = pad;
    if (!live->pads[pad].path[0]) {
        snprintf(live->status, sizeof(live->status), "Assign local media or a YouTube video to pad %d.", pad);
        return;
    }
    if (queue) {
        for (i32 i = 0; i < live->queue_count; ++i) {
            if (live->queue[i] == pad) {
                live_queue_remove(live, pad);
                snprintf(live->status, sizeof(live->status), "Removed pad %d from queue", pad);
                return;
            }
        }
        live->queue[live->queue_count++] = pad;
        live->row_offset = 0;
        snprintf(live->status, sizeof(live->status), "Pad %d queued", pad);
        return;
    }
    if (live->active != LIVE_NONE && live->decks[live->active].pad == pad) {
        live_deck* deck = &live->decks[live->active];
        if (deck->playing && deck->target > 0) {
            deck->target = 0;
            if (!fade) {
                deck->gain = 0;
                deck->playing = false;
            }
            live->pending = LIVE_NONE;
            return;
        }
    }
    live->pending = pad;
    live->fade_pending = fade;
    for (i32 i = 0; i < 2; ++i) {
        if (live->decks[i].pad == pad && live->decks[i].failed) { live->decks[i].pad = LIVE_NONE; }
    }
    snprintf(live->status, sizeof(live->status), "Preparing pad %d…", pad);
}

bool producer_live_key(producer_app* app, i32 pad, bool fade, bool queue) {
    if (app->tab != PRODUCER_LIVE || !app->live || app->live->query_focus || pad < 0 || pad >= LIVE_PADS) { return false; }

    live_trigger(app->live, pad, fade, queue);
    app->dirty = true;

    return true;
}
