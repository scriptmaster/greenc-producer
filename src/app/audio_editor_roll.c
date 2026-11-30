/*
 ** audio_editor_roll.c - 5 functions.
 ** beat_pixel - Map a beat to a clipped horizontal coordinate.
 ** roll_grid - Paint the piano keys and shared time divisions.
 ** roll_outline - Paint one region border without obscuring notes.
 ** roll_notes - Paint the notes belonging to this roll.
 ** audio_draw_roll - Paint one section of the shared piano canvas.
 ** See also: audio_editor.h, audio_editor_view.c.
 */

#include "audio_editor.h"
#include "producer_paint.h"
#include <math.h>
#include <stdio.h>

static i32 beat_pixel(const producer_app* app, const producer_audio_layout* layout, f64 beat) {
    return layout->grid_left + (i32)round((beat - app->audio_editor.scroll) * app->audio_editor.pixels_per_beat);
}

static void roll_grid(producer_app* app, const producer_audio_layout* layout, size_t roll, i32 start, i32 end) {
    static const bool black[] = {false, true, false, true, false, false, true, false, true, false, true, false};
    for (i32 row = 0; row < AUDIO_PITCH_ROWS && start + row * AUDIO_KEY_HEIGHT < end; ++row) {
        i32 y = start + row * AUDIO_KEY_HEIGHT;
        u8 key = app->audio_editor.top_key[roll] - (u8)row;
        i32 height = (i32)fmin(AUDIO_KEY_HEIGHT, end - y);
        producer_fill(app, (producer_rect){layout->area.x, y, 63, height - 1}, black[key % 12] ? 0x303a35u : 0x53605au);
        producer_fill(app, (producer_rect){layout->grid_left, y, layout->grid_width, height - 1},
            black[key % 12] ? 0x19211du : 0x202a25u);
        if (key % 12 == 0 && height == AUDIO_KEY_HEIGHT) {
            char label[10];
            snprintf(label, sizeof(label), "C%d", (i32)key / 12 - 1);
            producer_text(app->painter, (producer_rect){layout->area.x + 4, y, 58, 9}, label, COLOR_INK, false);
        }
    }
    i32 first = (i32)floor(app->audio_editor.scroll * 4);
    i32 last = first + (i32)ceil(layout->grid_width * 4 / app->audio_editor.pixels_per_beat) + 2;
    for (i32 i = first; i < last; ++i) {
        i32 x = beat_pixel(app, layout, i / 4.0);
        if (x < layout->grid_left || x >= layout->grid_left + layout->grid_width) { continue; }
        producer_fill(app, (producer_rect){x, start, 1, end - start},
            i % 16 == 0 ? 0x607366u : i % 4 == 0 ? 0x34483cu : 0x29362eu);
    }
}

static void roll_outline(producer_app* app, const producer_audio_layout* layout, const producer_region* region,
                         i32 start, i32 end, u32 color) {
    i32 left = (i32)fmax(layout->grid_left, beat_pixel(app, layout, region->start));
    i32 right = (i32)fmin(layout->grid_left + layout->grid_width, beat_pixel(app, layout, region->end));
    i32 top = start + (app->audio_editor.top_key[region->roll] - region->high) * AUDIO_KEY_HEIGHT;
    i32 bottom = start + (app->audio_editor.top_key[region->roll] - region->low + 1) * AUDIO_KEY_HEIGHT;
    top = (i32)fmax(start, top);
    bottom = (i32)fmin(end, bottom);
    if (right <= left || bottom <= top) { return; }

    producer_fill(app, (producer_rect){left, top, right - left, 1}, color);
    producer_fill(app, (producer_rect){left, bottom - 1, right - left, 1}, color);
    producer_fill(app, (producer_rect){left, top, 1, bottom - top}, color);
    producer_fill(app, (producer_rect){right - 1, top, 1, bottom - top}, color);
}

static void roll_notes(producer_app* app, const producer_audio_layout* layout, size_t roll, i32 start, i32 end) {
    const producer_score* score = &app->project.score;
    for (size_t i = 0; i < score->notes; ++i) {
        const producer_note* note = &score->note[i];
        if (note->roll != roll) { continue; }

        i32 y = start + (app->audio_editor.top_key[roll] - note->key) * AUDIO_KEY_HEIGHT;
        if (y < start || y + AUDIO_KEY_HEIGHT > end) { continue; }
        f64 beat = note->beat, finish = beat + note->length;
        if (note->region != PRODUCER_NO_REGION) {
            const producer_region* region = &score->region[note->region];
            if (note->key < region->low || note->key > region->high) { continue; }
            beat = fmax(beat, region->start);
            finish = fmin(finish, region->end);
        }
        if (finish <= beat) { continue; }
        i32 left = (i32)fmax(layout->grid_left, beat_pixel(app, layout, beat));
        i32 right = (i32)fmin(layout->grid_left + layout->grid_width, beat_pixel(app, layout, finish));
        if (right > left + 1) {
            producer_shape(app->painter, (producer_rect){left + 1, y + 1, right - left - 1, AUDIO_KEY_HEIGHT - 2},
                2, note->region == app->audio_editor.selected ? 0xe4c77cu : 0x78b696u);
        }
    }
}

void audio_draw_roll(producer_app* app, const producer_audio_layout* layout, size_t roll, i32 y) {
    i32 start = y + 19;
    i32 end = (i32)fmin(layout->area.y + layout->area.h, start + AUDIO_KEY_HEIGHT * AUDIO_PITCH_ROWS);
    if (start >= end) { return; }
    char title[36];
    snprintf(title, sizeof(title), "Roll %zu", roll + 1);
    producer_text(app->painter, (producer_rect){layout->area.x + 4, y, 60, 18}, title, COLOR_MUTED, false);
    roll_grid(app, layout, roll, start, end);
    roll_notes(app, layout, roll, start, end);
    for (size_t i = 0; i < app->project.score.regions; ++i) {
        producer_region region = app->project.score.region[i];
        if (i == app->audio_editor.selected && app->audio_editor.gesture == AUDIO_GESTURE_RESIZE) {
            region.end = fmax(region.start + .25, app->audio_editor.cursor);
        }
        if (region.roll == roll) { roll_outline(app, layout, &region, start, end,
            i == app->audio_editor.selected ? COLOR_GOLD : 0x86a092u); }
    }
    const producer_audio_editor* editor = &app->audio_editor;
    if (editor->roll == roll && editor->gesture == AUDIO_GESTURE_REGION) {
        producer_region draft = {.roll = (u8)roll, .start = fmin(editor->origin, editor->cursor),
            .end = fmax(editor->origin, editor->cursor) + .25,
            .low = (u8)fmin(editor->key, editor->cursor_key), .high = (u8)fmax(editor->key, editor->cursor_key)};
        roll_outline(app, layout, &draft, start, end, COLOR_GOLD);
    }
}
