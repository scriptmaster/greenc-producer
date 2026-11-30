/*
 ** live_center_view.c - 4 functions.
 ** live_pad_draw - Show assignment, queue and playback state on a large pad.
 ** live_queue_draw - Display assigned and queued tracks with their pad numbers.
 ** live_results_draw - Show the most recent YouTube search results.
 ** live_draw_center - Draw source entry, the pad bank and the center list.
 ** See also: live_geometry.c, live_input.c, live_view.c.
 */

#include "live_private.h"
#include "producer_paint.h"
#include <stdio.h>

static void live_pad_draw(producer_app* app, producer_rect area, i32 pad) {
    producer_live* live = app->live;
    const live_track* track = &live->pads[pad];
    bool assigned = track->path[0], selected = live->selected == pad;
    bool playing = false, queued = false;
    for (i32 i = 0; i < 2; ++i) { playing |= live->decks[i].playing && live->decks[i].pad == pad; }
    for (i32 i = 0; i < live->queue_count; ++i) { queued |= live->queue[i] == pad; }

    u32 tint = playing ? LIVE_CYAN : queued ? LIVE_VIOLET : selected ? 0xffdb92u : assigned ? LIVE_INK : LIVE_MUTED;
    u32 outline = playing || queued || selected ? tint : LIVE_EDGE;
    producer_shape(app->painter, area, 7, outline);
    producer_rect inside = {area.x + 1, area.y + 1, area.w - 2, area.h - 2};
    producer_shape(app->painter, inside, 6, playing ? 0x19333au : queued ? 0x2a203eu : selected ? 0x30283au : 0x211d2bu);
    char number[2] = {(char)('0' + pad), 0};
    live_large_text(app->painter, (producer_rect){area.x + 7, area.y + 1, 32, area.h - 2}, number, tint);
    const char* title = assigned ? track->title : "Unassigned";
    if (live->downloading && live->web_pad == pad) { title = "Downloading…"; }
    producer_text(app->painter, (producer_rect){area.x + 44, area.y + 3, area.w - 49, area.h - 6},
        title, assigned ? LIVE_INK : LIVE_MUTED, false);
}

static void live_queue_draw(producer_app* app, producer_rect list) {
    producer_live* live = app->live;
    for (i32 row = 0; row < list.h / LIVE_ROW_HEIGHT; ++row) {
        i32 item = row + live->row_offset;
        i32 pad = live_list_pad(live, item);
        if (pad == LIVE_NONE) {
            if (!item) { producer_text(app->painter, list, "Choose a pad, then add media", LIVE_MUTED, true); }

            break;
        }
        producer_rect line = {list.x, list.y + row * LIVE_ROW_HEIGHT, list.w, LIVE_ROW_HEIGHT - 2};
        bool queued = item < live->queue_count;
        u32 tint = queued ? LIVE_VIOLET : LIVE_MUTED;
        producer_shape(app->painter, line, 4, live->selected == pad ? 0x312744u : 0x201a2bu);
        char label[8] = "—", number[2] = {(char)('0' + pad), 0};
        if (queued) { snprintf(label, sizeof(label), "%02u", (u32)(item + 1)); }
        producer_text(app->painter, (producer_rect){line.x + 2, line.y, 33, line.h}, label, tint, true);
        producer_text(app->painter, (producer_rect){line.x + 38, line.y, line.w - 80, line.h},
            live->pads[pad].title, LIVE_INK, false);
        producer_shape(app->painter, (producer_rect){line.x + line.w - 31, line.y + 2, 28, line.h - 4}, 3, 0x33283fu);
        producer_text(app->painter, (producer_rect){line.x + line.w - 31, line.y, 28, line.h}, number, tint, true);
    }
}

static void live_results_draw(producer_app* app, producer_rect list) {
    producer_live* live = app->live;
    if (!live->result_count) {
        producer_text(app->painter, list, live->search ? "Searching…" : "No results", LIVE_MUTED, true);
    }
    for (i32 row = 0; row < list.h / LIVE_ROW_HEIGHT && row + live->row_offset < live->result_count; ++row) {
        live_result* result = &live->results[row + live->row_offset];
        producer_rect line = {list.x, list.y + row * LIVE_ROW_HEIGHT, list.w, LIVE_ROW_HEIGHT - 2};
        producer_shape(app->painter, line, 4, 0x221b31u);
        producer_text(app->painter, (producer_rect){line.x + 9, line.y, line.w - 51, line.h}, result->title, LIVE_INK, false);
        producer_text(app->painter, (producer_rect){line.x + line.w - 35, line.y, 28, line.h}, "+", LIVE_CYAN, true);
    }
}

void live_draw_center(producer_app* app, const live_layout* g) {
    producer_live* live = app->live;
    producer_shape(app->painter, g->center, 8, LIVE_PANEL);
    live_button(app, g->local, "+ Local", LIVE_CYAN, false);
    live_button(app, g->go, "Go", LIVE_CYAN, live->query_focus);
    producer_shape(app->painter, g->query, 4, live->query_focus ? LIVE_CYAN : LIVE_EDGE);
    producer_shape(app->painter, (producer_rect){g->query.x + 1, g->query.y + 1, g->query.w - 2, g->query.h - 2}, 3, 0x0e0c16u);
    producer_text(app->painter, (producer_rect){g->query.x + 9, g->query.y, g->query.w - 19, g->query.h},
        live->query[0] ? live->query : "YouTube URL or search", live->query[0] ? LIVE_INK : LIVE_MUTED, false);
    i32 y = g->local.y + g->local.h + 2;
    char assignment[64];
    snprintf(assignment, sizeof(assignment), "ASSIGN TO PAD %d", live->selected);
    producer_text(app->painter, (producer_rect){g->local.x + 1, y, 130, 24}, assignment, 0xffdb92u, false);
    producer_text(app->painter, (producer_rect){g->local.x + 140, y, g->list.w - 145, 24}, live->status, LIVE_MUTED, false);

    for (i32 pad = 0; pad < LIVE_PADS; ++pad) { live_pad_draw(app, g->pads[pad], pad); }
    live_button(app, g->clear, "Clear pad", LIVE_VIOLET, false);
    live_button(app, g->next, "Next  →", LIVE_CYAN, live->queue_count > 0);
    char queue[32];
    snprintf(queue, sizeof(queue), "Queue  %d", live->queue_count);
    producer_rect tabs = g->list_tab;
    live_button(app, (producer_rect){tabs.x, tabs.y, 91, tabs.h}, queue, LIVE_VIOLET, !live->results_open);
    if (live->search || live->result_count || live->results_open) {
        live_button(app, (producer_rect){tabs.x + 97, tabs.y, 102, tabs.h}, "YouTube", LIVE_CYAN, live->results_open);
    }
    if (live->results_open) { live_results_draw(app, g->list); }
    else { live_queue_draw(app, g->list); }
}
