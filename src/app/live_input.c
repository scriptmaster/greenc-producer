/*
 ** live_input.c - 5 functions.
 ** live_submit_text - Submit the focused search and yield to the performance keys.
 ** live_edit_query - Handle text entry, deletion and pasted links.
 ** live_list_input - Select, queue or assign the item in the clicked list row.
 ** live_center_input - Route pointer actions to pad and source controls.
 ** producer_live_input - Dispatch all application-level Live interactions.
 ** See also: live_keys_win32.c, live_gestures.c, live_geometry.c.
 */

#include "live_private.h"
#include "producer_sequence_input.h"
#include <math.h>
#include <string.h>

static void live_submit_text(producer_live* live) {
    live->query_focus = live->query_replace = false;
    live_web_submit(live, live->query);
}

static bool live_edit_query(producer_app* app, const ui_input* input) {
    producer_live* live = app->live;
    if (!live->query_focus || input->mouse != UI_MOUSE_NONE) { return false; }

    if (input->key == UI_KEY_ESCAPE) {
        live->query_focus = live->query_replace = false;
    } else if (input->character == '\n') {
        live_submit_text(live);
    } else if (input->control && input->key == UI_KEY_A) {
        live->query_replace = true;
    } else if (input->control && input->key == UI_KEY_V) {
        live_paste_query(app);
    } else if (input->character == '\b' || input->key == UI_KEY_DELETE) {
        size_t size = strlen(live->query);
        if (live->query_replace) { live->query[0] = 0; }
        else if (size) {
            do { --size; } while (size && ((u8)live->query[size] & 0xc0) == 0x80);
            live->query[size] = 0;
        }
        live->query_replace = false;
    } else if (!input->control && input->character >= 32 && input->character < 127) {
        size_t size = live->query_replace ? 0 : strlen(live->query);
        if (size + 1 < sizeof(live->query)) {
            live->query[size] = (char)input->character;
            live->query[size + 1] = 0;
        }
        live->query_replace = false;
    }

    return true;
}

static void live_list_input(producer_live* live, producer_rect area, const ui_input* input) {
    if (input->mouse == UI_MOUSE_WHEEL) {
        i32 total = live->result_count;
        if (!live->results_open) {
            total = 0;
            for (i32 pad = 0; pad < LIVE_PADS; ++pad) { total += live->pads[pad].path[0] != 0; }
        }
        i32 max_offset = (i32)fmax(0, total - area.h / LIVE_ROW_HEIGHT);
        live->row_offset = (i32)fmin(max_offset, fmax(0, live->row_offset - input->wheel_delta / 120));
        return;
    }
    if (input->mouse != UI_MOUSE_DOWN) { return; }

    i32 row = (input->y - area.y) / LIVE_ROW_HEIGHT;
    if (row >= area.h / LIVE_ROW_HEIGHT) { return; }

    row += live->row_offset;
    if (live->results_open) {
        live_web_pick(live, row);
        return;
    }
    i32 pad = live_list_pad(live, row);
    if (pad == LIVE_NONE) { return; }

    u64 now = ui_time_ms();
    live->selected = pad;
    if (input->control || (live->last_row == pad && live->last_click && now - live->last_click < 450)) {
        live_trigger(live, pad, false, true);
        live->last_click = 0;
    } else {
        live->last_row = pad;
        live->last_click = now;
    }
}

static bool live_center_input(producer_app* app, const live_layout* g, const ui_input* input) {
    producer_live* live = app->live;
    if (producer_hit(g->list, input)) {
        live_list_input(live, g->list, input);
        return true;
    }
    if (input->mouse != UI_MOUSE_DOWN && input->mouse != UI_MOUSE_CONTEXT) { return false; }

    for (i32 pad = 0; pad < LIVE_PADS; ++pad) {
        if (!producer_hit(g->pads[pad], input)) { continue; }

        if (input->mouse == UI_MOUSE_CONTEXT) { live->selected = pad; }
        else { live_trigger(live, pad, input->shift, input->control); }

        return true;
    }
    if (input->mouse == UI_MOUSE_CONTEXT) { return false; }

    if (producer_hit(g->query, input)) { live->query_focus = true; }
    else if (producer_hit(g->go, input)) { live_submit_text(live); }
    else if (producer_hit(g->local, input)) { live_pick_local(app); }
    else if (producer_hit(g->clear, input)) { live_track_assign(live, live->selected, "", ""); }
    else if (producer_hit(g->next, input)) { live_next(live, input->shift); }
    else if (producer_hit(g->list_tab, input)) {
        i32 x = input->x - g->list_tab.x;
        if (x < 91 || (x >= 97 && x < 199 && (live->search || live->result_count || live->results_open))) {
            live->results_open = x >= 97;
            live->row_offset = 0;
        }
    }

    return true;
}

bool producer_live_input(producer_app* app, const ui_input* input) {
    if (app->tab != PRODUCER_LIVE || !app->live) { return false; }

    producer_live* live = app->live;
    if (live_edit_query(app, input)) { return true; }
    if (input->character == ' ') {
        i32 pad = live->active != LIVE_NONE ? live->decks[live->active].pad : live->selected;
        live_trigger(live, pad, input->shift, false);
        return true;
    }
    if (input->key == UI_KEY_ESCAPE) {
        producer_live_pause(live);
        return true;
    }
    live_layout g = live_geometry(app);
    if (live_drag(live, &g, input)) { return true; }
    if (input->mouse == UI_MOUSE_DOWN || input->mouse == UI_MOUSE_CONTEXT) {
        if (!producer_hit(g.query, input)) { live->query_focus = live->query_replace = false; }
    }
    if (!input->mouse || !producer_hit(g.body, input)) { return false; }
    if (live_deck_input(live, &g, input)) { return true; }

    return live_center_input(app, &g, input);
}
