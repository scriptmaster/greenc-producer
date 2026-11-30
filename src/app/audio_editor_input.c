/*
 ** audio_editor_input.c - 5 functions.
 ** piano_point - Map to a visible roll and pitch.
 ** scroll_thumb - Drag the common audio overview.
 ** audio_editor_press - Start a note, region, resize or scroll gesture.
 ** audio_editor_context - Remove a note or open the region instrument chooser.
 ** audio_editor_input - Dispatch shared piano roll input.
 ** See also: audio_editor_tools.c, audio_editor_view.c.
 */

#include "audio_editor.h"
#include "producer_history.h"
#include "producer_sequence_input.h"
#include "producer_score.h"
#include "producer_transport.h"
#include <math.h>
#include <string.h>

static bool piano_point(const producer_app* app, const producer_audio_layout* layout, const ui_input* input,
                        size_t* roll, u8* key) {
    if (!producer_hit(layout->area, input) || input->x < layout->grid_left) { return false; }
    i32 dy = input->y - layout->area.y;
    i32 in_roll = dy % audio_roll_height() - 19;
    *roll = app->audio_editor.first_roll + (size_t)(dy / audio_roll_height());
    if (in_roll < 0 || in_roll >= AUDIO_KEY_HEIGHT * AUDIO_PITCH_ROWS || *roll >= PRODUCER_ROLLS) { return false; }
    *key = audio_key_at(app, *roll, in_roll);
    return true;
}

static void scroll_thumb(producer_app* app, const producer_audio_layout* layout, i32 x) {
    f64 limit = audio_scroll_limit(app, layout);
    f64 shown = layout->grid_width / app->audio_editor.pixels_per_beat;
    f64 total = shown + limit;
    f64 fraction = (x - layout->scroll.x - app->audio_editor.scrollbar_offset) / layout->scroll.w;
    app->audio_editor.scroll = fmax(0, fmin(limit, fraction * total));
}

void audio_editor_press(producer_app* app, const producer_audio_layout* layout, const ui_input* input) {
    producer_audio_editor* editor = &app->audio_editor;
    producer_score* score = &app->project.score;
    if (audio_editor_toolbar(app, layout, input)) { return; }
    if (producer_hit(layout->scroll, input)) {
        f64 shown = layout->grid_width / editor->pixels_per_beat;
        f64 total = shown + audio_scroll_limit(app, layout);
        f64 offset = input->x - layout->scroll.x - editor->scroll / total * layout->scroll.w;
        f64 width = shown / total * layout->scroll.w;
        editor->scrollbar_offset = offset >= 0 && offset < width ? offset : width / 2;
        editor->gesture = AUDIO_GESTURE_SCROLL;
        scroll_thumb(app, layout, input->x);
        return;
    }
    f64 beat = audio_beat_at(app, layout, input->x);
    if (producer_hit(layout->ruler, input)) {
        editor->head = beat * 60 / producer_score_bpm(score);
        producer_seek(app);
        return;
    }
    size_t roll = 0;
    u8 key = 0;
    if (!piano_point(app, layout, input, &roll, &key) || roll > score->rolls) { return; }
    if (editor->copy < score->regions && roll < score->rolls) {
        if (producer_history_begin(app) && producer_score_duplicate(score, editor->copy, roll, beat)) {
            editor->selected = score->regions - 1;
            producer_status(app, "Duplicated region and notes.");
        }
        editor->copy = DATA_JSON_NONE;
        return;
    }
    editor->roll = roll;
    editor->origin = editor->cursor = beat;
    editor->key = editor->cursor_key = key;
    editor->selected = producer_score_region_at(score, roll, beat, key);
    if (editor->draw_notes && roll < score->rolls) {
        editor->gesture = AUDIO_GESTURE_NOTE;
        return;
    }
    for (size_t i = score->regions; i > 0 && !input->shift; --i) {
        const producer_region* region = &score->region[i - 1];
        f64 right = layout->grid_left + (region->end - editor->scroll) * editor->pixels_per_beat;
        if (region->roll == roll && key >= region->low && key <= region->high && fabs(input->x - right) <= 5) {
            editor->selected = i - 1;
            editor->cursor = region->end;
            editor->gesture = AUDIO_GESTURE_RESIZE;
            return;
        }
    }
    if (input->shift || editor->selected == DATA_JSON_NONE) { editor->gesture = AUDIO_GESTURE_REGION; }
}

static void audio_editor_context(producer_app* app, const producer_audio_layout* layout, const ui_input* input) {
    size_t roll = 0;
    u8 key = 0;
    if (!piano_point(app, layout, input, &roll, &key)) { return; }
    f64 beat = audio_beat_at(app, layout, input->x);
    producer_score* score = &app->project.score;
    if (app->audio_editor.draw_notes) {
        for (size_t i = score->notes; i > 0; --i) {
            producer_note* note = &score->note[i - 1];
            if (note->roll == roll && note->key == key && beat >= note->beat && beat < note->beat + note->length) {
                if (producer_history_begin(app)) {
                    memmove(note, note + 1, (score->notes - i) * sizeof(*note));
                    --score->notes;
                }
                return;
            }
        }
    }
    app->audio_editor.selected = producer_score_region_at(score, roll, beat, key);
    audio_editor_menu(app, input->x, input->y);
}

bool audio_editor_input(producer_app* app, const ui_input* input) {
    producer_audio_editor* editor = &app->audio_editor;
    producer_audio_layout layout = audio_layout(app);
    if (layout.grid_width <= 0 || layout.area.h <= 0) { return false; }
    bool active = editor->gesture != AUDIO_GESTURE_NONE;
    if (!active && (!producer_hit(app->geometry.body, input) || input->mouse == UI_MOUSE_NONE)) { return false; }
    if (input->mouse == UI_MOUSE_DOWN) {
        audio_editor_press(app, &layout, input);
    } else if (input->mouse == UI_MOUSE_CONTEXT) {
        audio_editor_context(app, &layout, input);
    } else if (input->mouse == UI_MOUSE_DRAG && editor->gesture == AUDIO_GESTURE_SCROLL) {
        scroll_thumb(app, &layout, input->x);
    } else if (input->mouse == UI_MOUSE_DRAG && editor->gesture == AUDIO_GESTURE_TEMPO) {
        audio_editor_tempo(app, audio_tempo_at(&layout, input->x));
    } else if (input->mouse == UI_MOUSE_DRAG && active) {
        i32 y = layout.area.y + ((i32)editor->roll - (i32)editor->first_roll) * audio_roll_height() + 19;
        editor->cursor = audio_beat_at(app, &layout, input->x);
        editor->cursor_key = audio_key_at(app, editor->roll,
            (i32)fmax(0, fmin(AUDIO_PITCH_ROWS * AUDIO_KEY_HEIGHT - 1, input->y - y)));
    } else if (input->mouse == UI_MOUSE_UP && active) {
        audio_editor_finish(app);
    } else if (input->mouse == UI_MOUSE_WHEEL) {
        i32 dy = input->y - layout.area.y;
        if (producer_hit(layout.tempo, input) || producer_hit(layout.tempo_slider, input)) {
            f64 bpm = producer_score_bpm(&app->project.score);
            i32 step = (input->wheel_delta > 0 ? 1 : -1) * (input->shift ? 5 : 1);
            if (input->wheel_delta && bpm + step >= 20 && bpm + step <= 400 && producer_history_begin(app)) {
                audio_editor_tempo(app, bpm + step);
            }
        } else if (input->x < layout.grid_left && dy >= 0 && dy < layout.area.h && !input->shift) {
            size_t roll = editor->first_roll + (size_t)(dy / audio_roll_height());
            if (roll < app->project.score.rolls) {
                editor->top_key[roll] = (u8)fmax(23, fmin(127, editor->top_key[roll] + input->wheel_delta / 20));
            }
        } else if (input->shift || !producer_hit(layout.area, input) || app->project.score.rolls == 1) {
            editor->scroll = fmax(0, fmin(audio_scroll_limit(app, &layout), editor->scroll - input->wheel_delta / 30.0));
        } else {
            size_t visible = (size_t)fmax(1, layout.area.h / audio_roll_height());
            i32 last = (i32)app->project.score.rolls - (i32)visible;
            editor->first_roll = (size_t)fmax(0, fmin(last, (i32)editor->first_roll - input->wheel_delta / 120));
        }
    }
    app->dirty = true;
    return true;
}
