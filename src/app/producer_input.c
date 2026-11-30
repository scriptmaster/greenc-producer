/*
 ** producer_input.c - 4 functions.
 ** producer_hit - Test a bounded client point.
 ** producer_sample_drag - Move or resize the current sampling range.
 ** producer_press - Route clicks to the visible workspace geometry.
 ** producer_input - Dispatch pointer, keyboard and close events from GreenC.
 ** See also: producer_sequence_input.h, producer_transport.h.
 */

#include "producer_sequence_input.h"
#include "producer_transport.h"
#include "producer_history.h"
#include "producer_live.h"
#include "producer_render.h"
#include "producer_name.h"
#include "producer_view.h"
#include "producer_files.h"
#include "audio_editor.h"
#include "sequence_controls.h"
#include "ui/ui_dialog.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

bool producer_hit(producer_rect rect, const ui_input* input) {
    return input->x >= rect.x && input->x < rect.x + rect.w &&
        input->y >= rect.y && input->y < rect.y + rect.h;
}

static f64 sample_position(const producer_app* app, i32 x) {
    producer_rect range = app->geometry.range;
    f64 duration = app->project.sources[app->source].duration;
    return fmax(0, fmin(duration, (x - range.x) * duration / fmax(1, range.w)));
}

producer_drag producer_sample_handle(const producer_app* app, const ui_input* input) {
    if (app->tab != PRODUCER_SAMPLING || app->sampling_layout == 1 ||
        !producer_has_sample(app) || !producer_hit(app->geometry.range, input)) { return DRAG_NONE; }
    const producer_source* source = &app->project.sources[app->source];
    if (source->duration <= 0) { return DRAG_NONE; }

    producer_clip clip = producer_sample_range(app);
    f64 pos = sample_position(app, input->x);
    f64 edge = 6 * source->duration / fmax(1, app->geometry.range.w);
    f64 from_in = fabs(pos - clip.start), from_out = fabs(pos - clip.end);
    if (fmin(from_in, from_out) <= edge) { return from_in <= from_out ? DRAG_IN : DRAG_OUT; }
    return pos > clip.start && pos < clip.end ? DRAG_RANGE : DRAG_NONE;
}

static void producer_source_seek(producer_app* app, i32 x) {
    producer_rect slider = app->geometry.source_slider;
    f64 fraction = (x - slider.x - 4) / fmax(1, slider.w - 8);
    app->source_head = app->project.sources[app->source].duration * fmax(0, fmin(1, fraction));
    app->playing = false;
    app->focus = PREVIEW_SOURCE;
    producer_seek(app);
}

static void producer_sample_drag(producer_app* app, const ui_input* input) {
    f64 duration = app->project.sources[app->source].duration;
    f64 pos = sample_position(app, input->x);
    f64 min_span = fmin(.05, duration);
    producer_clip clip = producer_sample_range(app);
    if (app->drag == DRAG_IN) {
        clip.start = fmax(0, fmin(clip.end - min_span, pos));
    } else if (app->drag == DRAG_OUT) {
        clip.end = fmin(duration, fmax(pos, clip.start + min_span));
    } else if (app->drag == DRAG_NEW_RANGE) {
        clip.start = fmin(fmin(pos, app->drag_origin), duration - min_span);
        clip.end = fmax(clip.start + min_span, fmax(pos, app->drag_origin));
        app->sample_marked = true;
    } else {
        f64 length = app->drag_end - app->drag_start;
        clip.start = fmax(0, fmin(duration - length, app->drag_start + pos - app->drag_origin));
        clip.end = clip.start + length;
    }
    producer_sample_apply(app, &clip);
    if (app->drag == DRAG_IN || app->drag == DRAG_OUT) { app->trim_preview = app->drag; }
}

static void producer_press(producer_app* app, const ui_input* input) {
    const producer_geometry* g = &app->geometry;
    if (producer_hit(g->open, input)) { producer_open_file(app); return; }
    if (producer_hit(g->save, input)) { producer_save_file(app); return; }
    if (producer_hit((producer_rect){g->open.x - 64, 7, 30, 25}, input)) { producer_history_step(app, false); return; }
    if (producer_hit((producer_rect){g->open.x - 32, 7, 30, 25}, input)) { producer_history_step(app, true); return; }
    if (producer_canvas_press(app, input)) { return; }
    if (producer_hit(g->ruler, input)) { producer_sequence_press(app, input); return; }
    if (sequence_clip_controls_press(app, input)) { return; }
    if (app->tab != PRODUCER_LIVE && input->x < 176 && input->y >= 67 && input->y < g->height - 22) {
        producer_change_tab(app, PRODUCER_SAMPLING);
        producer_select(app, (size_t)((input->y - 67) / 106));
        return;
    }

    if (input->y >= 46 && input->y < 71 && input->x >= 179 && input->x < 526) {
        i32 x = input->x;
        producer_change_tab(app, x < 251 ? PRODUCER_SAMPLING : x < 317 ? PRODUCER_TIMELINE :
            x < 360 ? PRODUCER_TEXT : x < 413 ? PRODUCER_AUDIO : x < 473 ? PRODUCER_RENDER : PRODUCER_LIVE);
        return;
    }

    if (producer_hit(g->transport, input)) {
        i32 relative = input->x - (g->transport.x + g->transport.w / 2);
        if (app->tab == PRODUCER_SAMPLING && relative >= -76 && relative <= 77) {
            u32 layout = relative < -31 ? 0u : relative < 27 ? 1u : 2u;
            if (app->sampling_layout != layout && producer_history_begin(app)) {
                app->sampling_layout = layout;
                app->playing = false;
                app->focus = layout != 1 && (app->clip < app->project.clip_count || layout == 2) ?
                    PREVIEW_CUT : PREVIEW_SOURCE;
            }
        } else if (app->tab == PRODUCER_TIMELINE) {
            if (relative >= -3 && relative < 62) {
                producer_toggle(app, PREVIEW_TIMELINE);
            } else if (input->x >= g->transport.x + g->transport.w - 57) {
                if (producer_history_begin(app)) { app->follow = !app->follow; }
            } else if (app->clip < app->project.clip_count && relative >= -140 && relative < -7) {
                if (relative < -72 && app->project.clip_count < PRODUCER_MAX_ITEMS) {
                    if (!producer_history_begin(app)) { return; }
                    size_t at = app->project.clip_count++;
                    app->project.clips[at] = app->project.clips[app->clip];
                    snprintf(app->project.clips[at].id, sizeof(app->project.clips[at].id), "v3-%llu-%llu",
                        (unsigned long long)ui_time_ms(), (unsigned long long)++app->clip_serial);
                    app->project.clips[at].at += producer_clip_length(&app->project.clips[at]);
                    app->clip = at;
                } else if (relative >= -68) {
                    if (!producer_history_begin(app)) { return; }
                    producer_clip* clip = &app->project.clips[app->clip];
                    --app->project.clip_count;
                    memmove(clip, clip + 1, (app->project.clip_count - app->clip) * sizeof(*clip));
                    producer_clear_clip(app);
                }
                producer_sequence_end(app);
            }
        }
        return;
    }

    if (producer_monitor_press(app, input)) { return; }
    if (app->tab == PRODUCER_TIMELINE && producer_hit(g->body, input)) {
        producer_toggle(app, PREVIEW_TIMELINE);
        return;
    }
    if (app->tab != PRODUCER_SAMPLING || app->source >= app->project.source_count) { return; }

    const producer_source* source = &app->project.sources[app->source];
    producer_clip clip = producer_sample_range(app);
    producer_rect range = g->range;
    if (app->sampling_layout != 2 && g->source_slider.w > 8 && producer_hit(g->source_slider, input)) {
        app->drag = DRAG_SOURCE_HEAD;
        producer_source_seek(app, input->x);
    } else if (app->sampling_layout != 2 && (producer_hit(g->source_view, input) ||
        producer_hit((producer_rect){g->source_view.x + 5, g->source_slider.y, 27, 24}, input))) {
        producer_toggle(app, PREVIEW_SOURCE);
    } else if (app->sampling_layout != 1 && producer_hit(g->sample_view, input)) {
        producer_toggle(app, PREVIEW_CUT);
    } else if (app->sampling_layout != 1 && source->duration > 0 && producer_hit(range, input)) {
        f64 position = sample_position(app, input->x);
        app->drag = producer_sample_handle(app, input);
        app->clip_press_x = input->x;
        app->trim_preview = DRAG_NONE;
        if (app->drag == DRAG_IN || app->drag == DRAG_OUT) {
            producer_sample_reset(app);
            app->trim_preview = app->drag;
        }
        if (app->drag == DRAG_RANGE) {
            u64 now = ui_time_ms();
            if (app->last_click && now - app->last_click < 420) {
                app->last_click = 0;
                app->drag = DRAG_NONE;
                producer_place(app);
                return;
            }
            app->last_click = now;
        } else {
            app->last_click = 0;
        }
        if (app->drag == DRAG_NONE && !producer_has_sample(app)) {
            app->drag = DRAG_NEW_RANGE;
            app->cut_head = app->cut_elapsed = position;
            app->playing = false;
            app->focus = PREVIEW_CUT;
            producer_seek(app);
        }
        app->drag_origin = position;
        app->drag_start = clip.start;
        app->drag_end = clip.end;
    } else if (app->sampling_layout != 1) {
        if (producer_hit(g->add_sample, input)) {
            producer_place(app);
        } else if (producer_hit(producer_sample_control(app, 138, 42), input)) {
            if (producer_history_begin(app)) { clip.video = !clip.video; producer_sample_apply(app, &clip); }
        } else if (producer_hit(producer_sample_control(app, 184, 44), input)) {
            if (producer_history_begin(app)) { clip.audio = !clip.audio; producer_sample_apply(app, &clip); }
        } else if (producer_hit(producer_sample_control(app, 232, 68), input)) {
            bool loop = input->x >= producer_sample_control(app, 268, 32).x;
            if (loop != clip.loop && producer_history_begin(app)) { clip.loop = loop; producer_sample_apply(app, &clip); }
        } else if (producer_hit((producer_rect){g->sample_view.x + g->sample_view.w - 103, 81, 103, 24}, input)) {
            if (input->x < g->sample_view.x + g->sample_view.w - 47) {
                if (!app->playing || app->focus != PREVIEW_SOURCE) { app->source_head = clip.start; }
                producer_toggle(app, PREVIEW_SOURCE);
            } else {
                producer_toggle(app, PREVIEW_CUT);
            }
        }
    }
}

void producer_input(producer_app* app, const ui_input* input) {
    if (producer_name_input(app, input)) { return; }
    if (producer_render_input(app, input)) { return; }
    if (input->close_requested || (input->control && input->key == UI_KEY_Q)) {
        if (!app->edited || ui_confirm("Close project", "Discard the unsaved project edits?")) {
            ui_window_request_close(app->window);
        }
        return;
    }
    if (producer_live_input(app, input)) { app->dirty = true; return; }
    if (input->key == UI_KEY_ESCAPE) {
        app->playing = false;
        app->waiting_audio = false;
        app->drag = DRAG_NONE;
        app->trim_preview = DRAG_NONE;
        app->deselect_on_up = false;
        app->audio_editor.gesture = AUDIO_GESTURE_NONE;
    }
    if (input->character == ' ' && (app->tab <= PRODUCER_TIMELINE || app->tab == PRODUCER_AUDIO)) {
        bool clip_sample = app->tab == PRODUCER_SAMPLING && app->sampling_layout != 1 &&
            app->clip < app->project.clip_count &&
            app->project.clips[app->clip].source == app->source && app->source < app->project.source_count;
        producer_toggle(app, clip_sample ? PREVIEW_CUT : app->focus);
    }
    if (input->control && input->key == UI_KEY_O) { producer_open_file(app); }
    if (input->control && input->key == UI_KEY_S) { producer_save_file(app); }
    if (input->control && input->key == UI_KEY_Z) { producer_history_step(app, input->shift); }
    if (input->control && input->key == UI_KEY_Y) { producer_history_step(app, true); }
    if (app->tab == PRODUCER_AUDIO && audio_editor_input(app, input)) { return; }

    if (input->mouse == UI_MOUSE_DOWN) {
        app->drag_changed = false;
        app->deselect_on_up = false;
        producer_press(app, input);
    } else if (input->mouse == UI_MOUSE_DRAG) {
        if (app->drag == DRAG_SOURCE_HEAD) {
            producer_source_seek(app, input->x);
            return;
        }
        bool sample_drag = app->drag >= DRAG_NEW_RANGE && app->drag <= DRAG_OUT;
        bool spatial_drag = app->drag == DRAG_CLIP || app->drag == DRAG_INSET_MOVE;
        if ((sample_drag || spatial_drag) && !app->drag_changed &&
            abs(input->x - app->clip_press_x) < 2 &&
            (!spatial_drag || abs(input->y - app->clip_press_y) < 2)) { return; }
        if (app->drag > DRAG_SOURCE_HEAD && app->drag != DRAG_SEQUENCE_SCROLL && !app->drag_changed) {
            if (!producer_history_begin(app)) { return; }
            app->drag_changed = true;
            app->deselect_on_up = false;
            if (sample_drag) { app->last_click = 0; }
        }
        if (app->drag == DRAG_RULER || app->drag == DRAG_CLIP) {
            producer_sequence_drag(app, input);
        } else if (app->drag == DRAG_INSET_MOVE) {
            producer_monitor_drag(app, input);
        } else if (app->drag >= DRAG_FADE_IN) {
            sequence_clip_controls_drag(app, input);
        } else if (app->drag != DRAG_NONE) {
            producer_sample_drag(app, input);
        }
    } else if (input->mouse == UI_MOUSE_UP) {
        if (app->deselect_on_up) { producer_clear_clip(app); }
        app->deselect_on_up = false;
        app->drag = DRAG_NONE;
    } else if (input->mouse == UI_MOUSE_WHEEL && !producer_monitor_press(app, input) &&
               !sequence_clip_controls_wheel(app, input) &&
               producer_hit(app->geometry.ruler, input)) {
        f64 shown = app->geometry.ruler.w / app->geometry.scale;
        app->sequence_scroll = fmax(0, fmin(app->project.end - shown,
            app->sequence_scroll - input->wheel_delta / 60.0));
    }

    app->dirty = true;
}
