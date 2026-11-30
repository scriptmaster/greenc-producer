/*
 ** audio_editor.h - 13 functions.
 ** audio_editor_reset - Initialize editor-only state for a new document.
 ** audio_layout - Calculate the shared ruler, scrollbar and roll area.
 ** audio_roll_height - Return the height of each stacked roll.
 ** audio_beat_at - Map a pointer onto the common beat grid.
 ** audio_key_at - Map a pointer onto a roll's piano keys.
 ** audio_scroll_limit - Calculate the available horizontal scroll extent.
 ** audio_draw - Draw the shared timeline, rolls, regions and notes.
 ** audio_draw_roll - Draw one piano roll and its arrangement.
 ** audio_editor_input - Dispatch one event to the audio editor.
 ** audio_editor_press - Begin a piano gesture or activate a toolbar control.
 ** audio_editor_finish - Apply a completed region or note gesture.
 ** audio_editor_menu - Choose or assign instruments to the selected region.
 ** audio_editor_toolbar - Apply a shared-piano toolbar action.
 ** See also: audio_editor_geometry.c, audio_editor_view.c, audio_editor_input.c.
 */
#pragma once

#include "producer.h"

#define AUDIO_KEY_HEIGHT 9
#define AUDIO_PITCH_ROWS 24

typedef struct {
    producer_rect area, scroll, ruler, add_roll, play, metronome, time, tempo, tempo_slider;
    producer_rect pencil, duplicate, instrument, zoom_out, zoom_in;
    i32 grid_left, grid_width;
} producer_audio_layout;

void audio_editor_reset(producer_app* app);
producer_audio_layout audio_layout(const producer_app* app);
i32 audio_roll_height(void);
f64 audio_beat_at(const producer_app* app, const producer_audio_layout* layout, i32 x);
u8 audio_key_at(const producer_app* app, size_t roll, i32 y);
f64 audio_scroll_limit(const producer_app* app, const producer_audio_layout* layout);
void audio_draw(producer_app* app);
void audio_draw_roll(producer_app* app, const producer_audio_layout* layout, size_t roll, i32 y);
bool audio_editor_input(producer_app* app, const ui_input* input);
void audio_editor_press(producer_app* app, const producer_audio_layout* layout, const ui_input* input);
void audio_editor_finish(producer_app* app);
void audio_editor_menu(producer_app* app, i32 x, i32 y);
void audio_editor_tempo(producer_app* app, f64 bpm);
f64 audio_tempo_at(const producer_audio_layout* layout, i32 x);
bool audio_editor_toolbar(producer_app* app, const producer_audio_layout* layout, const ui_input* input);
