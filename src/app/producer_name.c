/*
 ** producer_name.c - 5 functions.
 ** Draw and edit one inline name with selection and a single history entry.
 ** See also: producer_name.h, producer_sampling.c, producer_history.c.
 */
#include "producer_name.h"
#include "producer_history.h"
#include "producer_paint.h"
#include "producer_sequence_input.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

producer_rect producer_sample_control(const producer_app* app, i32 offset, i32 width) {
    producer_rect range = app->geometry.range;
    f64 scale = app->geometry.sample_controls_scale;
    return (producer_rect){range.x + (i32)round(offset * scale), range.y + range.h + 5,
        (i32)round(width * scale), 24};
}

static void name_finish(producer_app* app, bool accept) {
    app->name_editing = false;
    app->dirty = true;
    if (!accept) { return; }

    const char* start = app->name_text + strspn(app->name_text, " ");
    size_t length = strlen(start);
    while (length && start[length - 1] == ' ') { --length; }
    if (app->name_clip >= app->project.clip_count) {
        snprintf(app->draft_sample_name, sizeof(app->draft_sample_name), "%.*s", (i32)length, start);
        return;
    }

    producer_clip* clip = &app->project.clips[app->name_clip];
    if (!length || (strlen(clip->name) == length && !memcmp(clip->name, start, length))) { return; }
    if (producer_history_begin(app)) {
        snprintf(clip->name, sizeof(clip->name), "%.*s", (i32)length, start);
    }
}

static void name_replace(producer_app* app, const char* text) {
    size_t first = app->name_cursor < app->name_anchor ? app->name_cursor : app->name_anchor;
    size_t last = app->name_cursor > app->name_anchor ? app->name_cursor : app->name_anchor;
    size_t length = strlen(app->name_text);
    size_t n = strcspn(text, "\r\n\t");
    if (n + length - (last - first) >= sizeof(app->name_text)) { return; }

    memmove(app->name_text + first + n, app->name_text + last, length - last + 1);
    memcpy(app->name_text + first, text, n);
    app->name_cursor = app->name_anchor = first + n;
}

void producer_name_draw(producer_app* app) {
    producer_rect area = app->geometry.sample_name;
    const char* text = app->name_editing ? app->name_text :
        app->clip < app->project.clip_count ? app->project.clips[app->clip].name : app->draft_sample_name;
    producer_shape(app->painter, area, 3, app->name_editing ? COLOR_GOLD : COLOR_BORDER);
    producer_shape(app->painter, (producer_rect){area.x + 1, area.y + 1, area.w - 2, area.h - 2}, 2, COLOR_MONITOR);
    bool selected = app->name_editing && app->name_cursor != app->name_anchor;
    if (selected) {
        producer_fill(app, (producer_rect){area.x + 3, area.y + 4, area.w - 6, area.h - 8}, COLOR_SELECTED);
    }
    char display[164];
    const char* visible = text;
    if (app->name_editing && !selected) {
        size_t shown = (size_t)fmax(3, (area.w - 16) / 7);
        if (app->name_cursor > shown) {
            visible += app->name_cursor - shown;
            while (((u8)*visible & 0xc0) == 0x80) { ++visible; }
        }
        i32 at = (i32)(app->name_cursor - (size_t)(visible - text));
        snprintf(display, sizeof(display), "%.*s│%s", at, visible, visible + at);
        visible = display;
    }
    producer_text(app->painter, (producer_rect){area.x + 5, area.y, area.w - 10, area.h},
        *visible ? visible : "Clip name", *visible ? COLOR_INK : COLOR_MUTED, false);
}

bool producer_name_input(producer_app* app, const ui_input* input) {
    bool here = app->tab == PRODUCER_SAMPLING && app->sampling_layout != 1 &&
        app->source < app->project.source_count && producer_hit(app->geometry.sample_name, input);
    if (input->mouse == UI_MOUSE_DOWN) {
        if (!here) {
            if (app->name_editing) { name_finish(app, true); }
            return false;
        }
        if (!app->name_editing) {
            app->name_clip = app->clip;
            const char* current = app->clip < app->project.clip_count ?
                app->project.clips[app->clip].name : app->draft_sample_name;
            snprintf(app->name_text, sizeof(app->name_text), "%s", current);
            app->name_editing = true;
        }
        app->name_anchor = 0;
        app->name_cursor = strlen(app->name_text);
        app->dirty = true;
        return true;
    }

    if (!app->name_editing) { return false; }
    if (input->close_requested) { name_finish(app, true); return false; }
    if (input->key == UI_KEY_ESCAPE || input->character == '\n' || input->character == '\t') {
        name_finish(app, input->key != UI_KEY_ESCAPE);
        return true;
    }
    if (input->control && (input->key == UI_KEY_S || input->key == UI_KEY_Z || input->key == UI_KEY_Y)) {
        name_finish(app, true);
        return false;
    }

    size_t length = strlen(app->name_text);
    if (input->control && input->key == UI_KEY_A) {
        app->name_anchor = 0;
        app->name_cursor = length;
    } else if (input->control && input->key == UI_KEY_V) {
        char pasted[160];
        if (app->window && ui_clipboard_read(app->window, pasted, sizeof(pasted))) { name_replace(app, pasted); }
    } else if (input->key == UI_KEY_HOME || input->key == UI_KEY_END || input->key == UI_KEY_LEFT || input->key == UI_KEY_RIGHT) {
        size_t position = app->name_cursor;
        if (input->key == UI_KEY_HOME) { position = 0; }
        if (input->key == UI_KEY_END) { position = length; }
        if (input->key == UI_KEY_LEFT && position) { --position; }
        if (input->key == UI_KEY_RIGHT && position < length) { ++position; }
        while (position && position < length && ((u8)app->name_text[position] & 0xc0) == 0x80) {
            if (input->key == UI_KEY_LEFT) { --position; } else { ++position; }
        }
        app->name_cursor = position;
        if (!input->shift) { app->name_anchor = position; }
    } else if (input->character == '\b' || input->key == UI_KEY_DELETE) {
        if (app->name_cursor == app->name_anchor && input->character == '\b' && app->name_anchor) {
            do { --app->name_anchor; } while (app->name_anchor && ((u8)app->name_text[app->name_anchor] & 0xc0) == 0x80);
        }
        if (app->name_cursor == app->name_anchor && input->key == UI_KEY_DELETE && app->name_anchor < length) {
            do { ++app->name_anchor; } while (((u8)app->name_text[app->name_anchor] & 0xc0) == 0x80);
        }
        name_replace(app, "");
    } else if (!input->control && input->character >= 32 && input->character < 127) {
        char character[] = {(char)input->character, '\0'};
        name_replace(app, character);
    }
    app->dirty = true;
    return true;
}
