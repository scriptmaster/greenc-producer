/*
 ** audio_editor_tools.c - 3 functions.
 ** audio_editor_menu - Assign and select a region instrument template.
 ** audio_editor_toolbar - Route play, tool, duplicate, zoom and roll commands.
 ** audio_editor_finish - Commit one audio canvas gesture as one edit.
 ** See also: audio_editor_input.c, producer_score.c.
 */

#include "audio_editor.h"
#include "producer_history.h"
#include "producer_score.h"
#include "producer_sequence_input.h"
#include "producer_transport.h"
#include "ui/ui_dialog.h"
#include <math.h>
#include <stdio.h>

void audio_editor_menu(producer_app* app, i32 x, i32 y) {
    if (app->audio_editor.selected >= app->project.score.regions || !app->window) { return; }
    producer_region* region = &app->project.score.region[app->audio_editor.selected];
    ui_popup_item menu[PRODUCER_REGION_INSTRUMENTS + SCORE_INSTRUMENTS];
    char label[PRODUCER_REGION_INSTRUMENTS + SCORE_INSTRUMENTS][48];
    size_t count = 0;
    for (u8 i = 0; i < region->count; ++i) {
        snprintf(label[count], sizeof(label[count]), "%s%s", i == region->active ? "* " : "", producer_score_name(region->instruments[i]));
        menu[count] = (ui_popup_item){label[count], (u16)(i + 1)};
        ++count;
    }
    for (u8 i = 0; i < SCORE_INSTRUMENTS; ++i) {
        bool assigned = false;
        for (u8 k = 0; k < region->count; ++k) { assigned |= region->instruments[k] == i; }
        if (assigned && region->count == 1) { continue; }
        if (!assigned && region->count == PRODUCER_REGION_INSTRUMENTS) { continue; }
        snprintf(label[count], sizeof(label[count]), "%s %s", assigned ? "Remove" : "Add", producer_score_name(i));
        menu[count] = (ui_popup_item){label[count], (u16)(i + 16)};
        ++count;
    }
    u16 result = ui_popup_menu(app->window, x, y, menu, count);
    if (!result || (result < 16 && result == region->active + 1) || !producer_history_begin(app)) { return; }
    if (result < 16) {
        region->active = (u8)(result - 1);
        return;
    }
    u8 type = (u8)(result - 16), slot = 0;
    while (slot < region->count && region->instruments[slot] != type) { ++slot; }
    if (slot == region->count) {
        region->active = region->count;
        region->instruments[region->count++] = type;
    } else {
        for (u8 k = slot; k + 1 < region->count; ++k) { region->instruments[k] = region->instruments[k + 1]; }
        --region->count;
        if (region->active > slot) { --region->active; }
        if (region->active >= region->count) { region->active = region->count - 1; }
    }
}

void audio_editor_tempo(producer_app* app, f64 bpm) {
    producer_score* score = &app->project.score;
    f64 old = producer_score_bpm(score);
    bpm = fmax(20, fmin(400, bpm));
    if (old == bpm) { return; }

    f64 ratio = old / bpm;
    score->bpm = bpm;
    app->audio_editor.head *= ratio;
    for (size_t i = 0; i < app->project.clip_count; ++i) {
        producer_clip* clip = &app->project.clips[i];
        if (clip->music) {
            clip->start *= ratio;
            clip->end *= ratio;
        }
    }
    producer_sequence_end(app);
    producer_seek(app);
}

bool audio_editor_toolbar(producer_app* app, const producer_audio_layout* layout, const ui_input* input) {
    producer_audio_editor* editor = &app->audio_editor;
    producer_score* score = &app->project.score;
    if (producer_hit(layout->play, input)) {
        producer_toggle(app, PREVIEW_AUDIO);
    } else if (producer_hit(layout->metronome, input)) {
        if (producer_history_begin(app)) {
            score->metronome = !score->metronome;
            if (app->playing && app->focus == PREVIEW_AUDIO) { producer_seek(app); }
        }
    } else if (producer_hit(layout->tempo_slider, input)) {
        if (producer_history_begin(app)) {
            editor->gesture = AUDIO_GESTURE_TEMPO;
            audio_editor_tempo(app, audio_tempo_at(layout, input->x));
        }
    } else if (producer_hit(layout->pencil, input)) {
        editor->draw_notes = !editor->draw_notes;
        editor->copy = DATA_JSON_NONE;
    } else if (producer_hit(layout->duplicate, input)) {
        if (editor->selected < score->regions) {
            editor->copy = editor->copy == DATA_JSON_NONE ? editor->selected : DATA_JSON_NONE;
            producer_status(app, editor->copy == DATA_JSON_NONE ? "" : "Click the destination beat and roll.");
        }
    } else if (producer_hit(layout->instrument, input)) {
        audio_editor_menu(app, layout->instrument.x, layout->instrument.y + layout->instrument.h);
    } else if (producer_hit(layout->add_roll, input)) {
        if (score->rolls < PRODUCER_ROLLS && producer_history_begin(app)) {
            ++score->rolls;
            editor->first_roll = score->rolls > 1 ? score->rolls - 2 : 0;
        }
    } else if (producer_hit(layout->zoom_out, input) || producer_hit(layout->zoom_in, input)) {
        f64 factor = producer_hit(layout->zoom_in, input) ? 1.25 : .8;
        editor->pixels_per_beat = fmax(12, fmin(144, editor->pixels_per_beat * factor));
        editor->scroll = fmin(editor->scroll, audio_scroll_limit(app, layout));
    } else {
        return false;
    }
    return true;
}

void audio_editor_finish(producer_app* app) {
    producer_audio_editor* editor = &app->audio_editor;
    producer_score* score = &app->project.score;
    producer_audio_gesture gesture = editor->gesture;
    editor->gesture = AUDIO_GESTURE_NONE;
    if (gesture == AUDIO_GESTURE_REGION && (editor->origin != editor->cursor || editor->key != editor->cursor_key) &&
        score->regions < PRODUCER_REGIONS && editor->roll < PRODUCER_ROLLS && producer_history_begin(app)) {
        if (editor->roll >= score->rolls) { score->rolls = editor->roll + 1; }
        editor->selected = score->regions++;
        score->region[editor->selected] = (producer_region){
            .start = fmin(editor->origin, editor->cursor), .end = fmax(editor->origin, editor->cursor) + .25,
            .low = (u8)fmin(editor->key, editor->cursor_key), .high = (u8)fmax(editor->key, editor->cursor_key),
            .roll = (u8)editor->roll, .count = 1, .volume = 1, .instruments = {SCORE_PIANO}};
    } else if (gesture == AUDIO_GESTURE_RESIZE && editor->selected < score->regions) {
        producer_region* region = &score->region[editor->selected];
        f64 end = fmax(region->start + .25, editor->cursor);
        if (end != region->end && producer_history_begin(app)) { region->end = end; }
    } else if (gesture == AUDIO_GESTURE_NOTE && editor->roll < score->rolls && score->notes < PRODUCER_NOTES) {
        f64 beat = fmin(editor->origin, editor->cursor);
        f64 end = fmax(editor->origin, editor->cursor) + .25;
        size_t region = producer_score_region_at(score, editor->roll, beat, editor->key);
        if (region < score->regions) { end = fmin(end, score->region[region].end); }
        if (producer_history_begin(app)) {
            score->note[score->notes++] = (producer_note){.beat = beat, .length = end - beat, .velocity = .8f,
                .region = region < score->regions ? (u16)region : PRODUCER_NO_REGION,
                .roll = (u8)editor->roll, .key = editor->key};
        }
    }
}
