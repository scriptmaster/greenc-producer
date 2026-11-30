/*
 ** audio_editor_view.c - 3 functions.
 ** audio_scroll_limit - Determine the shared scroll range.
 ** audio_draw_ruler - Paint the FL-style overview thumb and bar ruler.
 ** audio_draw - Draw the Audio workspace in the existing content area.
 ** See also: audio_editor_roll.c, audio_editor.h.
 */

#include "audio_editor.h"
#include "producer_paint.h"
#include "producer_score.h"
#include <math.h>
#include <stdio.h>

f64 audio_scroll_limit(const producer_app* app, const producer_audio_layout* layout) {
    f64 shown = layout->grid_width / app->audio_editor.pixels_per_beat;
    return fmax(0, fmax(64, producer_score_end(&app->project.score) + 16) - shown);
}

static void audio_draw_ruler(producer_app* app, const producer_audio_layout* layout) {
    const producer_audio_editor* editor = &app->audio_editor;
    f64 shown = layout->grid_width / editor->pixels_per_beat;
    f64 total = shown + audio_scroll_limit(app, layout);
    i32 pointer = (i32)round(editor->scroll / total * layout->scroll.w);
    i32 thumb = (i32)fmax(1, round(shown / total * layout->scroll.w));
    producer_shape(app->painter, layout->scroll, 3, 0x101813u);
    producer_shape(app->painter, (producer_rect){layout->scroll.x + pointer, layout->scroll.y + 1, thumb, 10},
        3, 0x53655au);
    producer_fill(app, (producer_rect){layout->scroll.x + pointer + thumb - 7, layout->scroll.y + 3, 2, 6}, COLOR_MUTED);

    i32 first = (i32)floor(editor->scroll / 4);
    i32 last = first + (i32)ceil(shown / 4) + 1;
    producer_fill(app, layout->ruler, 0x18231du);
    for (i32 bar = first; bar <= last; ++bar) {
        i32 x = layout->grid_left + (i32)round((bar * 4 - editor->scroll) * editor->pixels_per_beat);
        if (x < layout->grid_left || x + 20 >= layout->grid_left + layout->grid_width) { continue; }
        char label[16];
        snprintf(label, sizeof(label), "%d", bar + 1);
        producer_text(app->painter, (producer_rect){x + 5, layout->ruler.y + 1, 31, 16}, label, COLOR_MUTED, false);
        producer_fill(app, (producer_rect){x, layout->ruler.y + 17, 1, 5}, 0x607366u);
    }
}

void audio_draw(producer_app* app) {
    producer_audio_layout layout = audio_layout(app);
    if (layout.grid_width <= 0 || layout.area.h <= 0) { return; }

    const producer_audio_editor* editor = &app->audio_editor;
    const producer_score* score = &app->project.score;
    bool playing = app->playing && app->focus == PREVIEW_AUDIO;
    f64 bpm = producer_score_bpm(score);
    f64 beat = editor->head * bpm / 60;
    char time[32], tempo[32];
    u32 quarter = (u32)floor(beat);
    snprintf(time, sizeof(time), "%03u:%02u", quarter / 4 + 1, quarter % 4 + 1);
    snprintf(tempo, sizeof(tempo), "%.0f BPM", bpm);
    producer_box(app, layout.play, playing ? "Pause" : "Play", playing);
    producer_box(app, layout.metronome, "Metronome", score->metronome);
    producer_box(app, layout.time, time, false);
    producer_box(app, layout.tempo, tempo, false);
    producer_rect slider = layout.tempo_slider;
    i32 thumb = (i32)round((slider.w - 8) * (bpm - 20) / 380);
    producer_fill(app, (producer_rect){slider.x, slider.y + 11, slider.w, 4}, COLOR_BORDER);
    producer_fill(app, (producer_rect){slider.x, slider.y + 11, thumb + 4, 4}, 0xa88e4du);
    producer_shape(app->painter, (producer_rect){slider.x + thumb, slider.y + 6, 8, 14}, 2, COLOR_GOLD);
    producer_box(app, layout.pencil, editor->draw_notes ? "Notes" : "Regions", editor->draw_notes);
    producer_box(app, layout.duplicate, "Duplicate", editor->copy != DATA_JSON_NONE);
    const char* label = "Instrument";
    if (editor->selected < score->regions) {
        const producer_region* region = &score->region[editor->selected];
        label = producer_score_name(region->instruments[region->active]);
    }
    char instrument[47];
    snprintf(instrument, sizeof(instrument), "%s  ▾", label);
    producer_box(app, layout.instrument, instrument, editor->selected < score->regions);
    producer_box(app, layout.zoom_out, "−", false);
    producer_box(app, layout.zoom_in, "+", false);
    producer_box(app, layout.add_roll, "+ Piano roll", false);
    audio_draw_ruler(app, &layout);

    producer_fill(app, layout.area, 0x19221du);
    size_t rolls = score->rolls + (editor->gesture == AUDIO_GESTURE_REGION && editor->roll == score->rolls);
    for (size_t i = editor->first_roll; i < rolls; ++i) {
        i32 y = layout.area.y + (i32)(i - editor->first_roll) * audio_roll_height();
        if (y >= layout.area.y + layout.area.h) { break; }
        audio_draw_roll(app, &layout, i, y);
    }
    i32 x = layout.grid_left + (i32)round((beat - editor->scroll) * editor->pixels_per_beat);
    if (x >= layout.grid_left && x < layout.grid_left + layout.grid_width) {
        producer_fill(app, (producer_rect){x, layout.ruler.y + 16, 1, layout.area.y + layout.area.h - layout.ruler.y - 16},
            COLOR_GOLD);
    }
}
