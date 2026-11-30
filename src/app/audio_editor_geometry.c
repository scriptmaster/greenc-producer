/*
 ** audio_editor_geometry.c - 5 functions.
 ** audio_editor_reset - Initialize scroll, selection and visible pitches.
 ** audio_layout - Place the single ruler and all shared toolbar controls.
 ** audio_roll_height - Keep the piano rows aligned within each roll.
 ** audio_beat_at - Convert a horizontal position to a quantized beat.
 ** audio_key_at - Convert a vertical position to a note on this piano roll.
 ** See also: audio_editor.h, audio_editor_view.c.
 */

#include "audio_editor.h"
#include <math.h>

void audio_editor_reset(producer_app* app) {
    producer_audio_editor* editor = &app->audio_editor;
    *editor = (producer_audio_editor){.pixels_per_beat = 36, .selected = DATA_JSON_NONE, .copy = DATA_JSON_NONE};
    for (size_t roll = 0; roll < PRODUCER_ROLLS; ++roll) {
        u8 high = 0;
        for (size_t i = 0; i < app->project.score.notes; ++i) {
            const producer_note* note = &app->project.score.note[i];
            if (note->roll == roll && note->key > high) { high = note->key; }
        }
        editor->top_key[roll] = high ? (u8)fmin(127, fmax(23, high + 3)) : 76;
    }
}

producer_audio_layout audio_layout(const producer_app* app) {
    producer_rect body = app->geometry.body;
    i32 x = body.x + 7, y = body.y + 6;
    i32 grid = x + 65, width = body.w - 78;
    return (producer_audio_layout){
        .area = {x, y + 72, body.w - 14, body.h - 104},
        .scroll = {grid, y + 31, width, 12}, .ruler = {grid, y + 47, width, 22},
        .add_roll = {x, body.y + body.h - 26, 81, 22},
        .play = {x, y, 57, 24}, .metronome = {x + 61, y, 66, 24}, .time = {x + 132, y, 56, 24},
        .tempo = {x + 193, y, 68, 24}, .tempo_slider = {x + 266, y, 109, 24},
        .pencil = {x + 380, y, 67, 24}, .duplicate = {x + 452, y, 75, 24},
        .instrument = {x + 532, y, 132, 24},
        .zoom_out = {body.x + body.w - 68, y, 28, 24}, .zoom_in = {body.x + body.w - 36, y, 28, 24},
        .grid_left = grid, .grid_width = width
    };
}

f64 audio_tempo_at(const producer_audio_layout* layout, i32 x) {
    f64 fraction = (x - layout->tempo_slider.x - 4) / (f64)(layout->tempo_slider.w - 8);
    return round(20 + 380 * fmax(0, fmin(1, fraction)));
}

i32 audio_roll_height(void) {
    return AUDIO_KEY_HEIGHT * AUDIO_PITCH_ROWS + 20;
}

f64 audio_beat_at(const producer_app* app, const producer_audio_layout* layout, i32 x) {
    f64 at = app->audio_editor.scroll + (x - layout->grid_left) / app->audio_editor.pixels_per_beat;
    return fmax(0, fmin(14399.75, floor(at * 4 + .0001) / 4));
}

u8 audio_key_at(const producer_app* app, size_t roll, i32 y) {
    i32 key = app->audio_editor.top_key[roll] - y / AUDIO_KEY_HEIGHT;
    return (u8)fmax(0, fmin(127, key));
}
