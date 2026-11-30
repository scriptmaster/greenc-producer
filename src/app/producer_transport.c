/*
 ** producer_transport.c - 5 functions.
 ** producer_select - Activate an asset and show its cue position.
 ** producer_toggle - Change the playback state of the focused panel.
 ** producer_change_tab - Change workspace without resetting the arrangement.
 ** producer_read_frames - Seek buffered native video to the visible positions.
 ** producer_tick - Advance the playback clock and consume ready frames.
 ** See also: producer_transport.h, producer_video.h.
 */

#include "producer_transport.h"
#include "audio_editor.h"
#include "producer_audio.h"
#include "producer_live.h"
#include "producer_score.h"
#include "producer_view.h"
#include "producer_wave.h"
#include <math.h>
#include <string.h>

void producer_select(producer_app* app, size_t source) {
    if (source >= app->project.source_count) { return; }

    app->source = source;
    app->draft_sample_name[0] = '\0';
    app->clip = DATA_JSON_NONE;
    app->source_head = 0;
    const producer_source* item = &app->project.sources[source];
    app->sample_marked = item->end > item->start;
    app->last_click = 0;
    producer_sample_reset(app);
    app->focus = app->sampling_layout == 2 ? PREVIEW_CUT : PREVIEW_SOURCE;
}

void producer_seek(producer_app* app) {
    ++app->transport_revision;
    app->tick = ui_time_ms();
    app->video_wait_until = app->tick + 1400;
    app->video_cue = INFINITY;
    app->waiting_audio = app->playing;
    app->dirty = true;
}

void producer_toggle(producer_app* app, producer_transport focus) {
    if (app->playing && app->focus == focus) {
        app->playing = false;
        app->waiting_audio = false;
        if (!strcmp(app->status, "Buffering preview audio...")) { producer_status(app, ""); }
    } else {
        app->focus = focus;
        f64 score_end = producer_score_end(&app->project.score) * 60 / producer_score_bpm(&app->project.score);
        app->playing = focus == PREVIEW_AUDIO ? score_end > 0 || app->project.score.metronome :
            focus == PREVIEW_TIMELINE ? app->project.end > 0 : app->source < app->project.source_count;
        if (focus == PREVIEW_TIMELINE && app->playhead >= app->project.end) { app->playhead = 0; }
        if (focus == PREVIEW_AUDIO && score_end > 0 && app->audio_editor.head >= score_end) { app->audio_editor.head = 0; }
        if (focus == PREVIEW_SOURCE && app->source < app->project.source_count &&
            app->source_head >= app->project.sources[app->source].duration) { app->source_head = 0; }
        if (focus == PREVIEW_CUT) {
            app->trim_preview = DRAG_NONE;
            producer_clip range = producer_sample_range(app);
            if (app->cut_elapsed >= producer_clip_length(&range) || app->cut_elapsed < 0) {
                app->cut_elapsed = 0;
                app->cut_head = range.start;
            }
        }
        producer_seek(app);
    }
    app->dirty = true;
}

void producer_change_tab(producer_app* app, producer_tab tab) {
    if (app->tab == tab) { return; }

    if (app->tab == PRODUCER_LIVE) {
        producer_live_pause(app->live);
        if (app->window) { ui_window_set_target_fps(app->window, 30); }
    }
    app->tab = tab;
    app->trim_preview = DRAG_NONE;
    app->playing = false;
    app->waiting_audio = false;
    app->dirty = true;
    if (tab == PRODUCER_LIVE) {
        if (!app->live) { app->live = producer_live_create(app->folder); }
        if (app->window) { ui_window_set_target_fps(app->window, 60); }
    }
    if (tab == PRODUCER_TIMELINE) { app->focus = PREVIEW_TIMELINE; }
    if (tab == PRODUCER_AUDIO) { app->focus = PREVIEW_AUDIO; }
    if (tab == PRODUCER_SAMPLING) {
        app->focus = app->sampling_layout != 1 && (app->clip < app->project.clip_count || app->sampling_layout == 2) ?
            PREVIEW_CUT : PREVIEW_SOURCE;
    }
}

static void producer_read_frames(producer_app* app) {
    char file[PRODUCER_PATH];
    if (app->source < app->project.source_count) {
        producer_source* source = &app->project.sources[app->source];
        if (producer_path(app->folder, source->file, file)) {
            if (!source->rendered || source->video) {
                producer_video_request(app->source_video, file, app->source_head);
            }
            if (app->tab == PRODUCER_SAMPLING) { producer_wave_request(app->waveform, file); }
            f64 duration = 0;
            producer_video_size(app->source_video, file, &duration, NULL);
            source->duration = fmax(source->duration, duration);
            producer_wave_state(app->waveform, file, &duration);
            source->duration = fmax(source->duration, duration);
            if (app->tab == PRODUCER_SAMPLING && app->sampling_layout != 1 && (!source->rendered || source->video)) {
                producer_sample_picture(app, file);
            }
        }
    }

    if (app->tab == PRODUCER_TIMELINE) {
        if (!app->playing) {
            size_t audio = producer_audio_timeline_source(app, app->playhead, .33);
            if (audio < app->project.source_count && producer_path(app->folder, app->project.sources[audio].file, file)) {
                producer_wave_request(app->waveform, file);
            }
        }
        producer_timeline_picture(app);
    }
}

bool producer_tick(producer_app* app) {
    u64 now = ui_time_ms();
    f64 advance = (f64)(now - app->tick) / 1000.0;
    app->tick = now;
    if (app->waiting_audio) { advance = 0; }
    f64 clock = 0;
    bool audible_clock = app->playing && producer_audio_position(app, &clock);
    if (app->playing && app->focus == PREVIEW_AUDIO) {
        f64 bpm = producer_score_bpm(&app->project.score);
        f64 end = producer_score_end(&app->project.score) * 60 / bpm;
        if (end <= 0 && app->project.score.metronome) { end = INFINITY; }
        app->audio_editor.head = fmin(end, audible_clock ? clock : app->audio_editor.head + advance);
        app->playing = app->audio_editor.head < end;
        producer_audio_layout layout = audio_layout(app);
        f64 width = layout.grid_width / app->audio_editor.pixels_per_beat;
        if (app->follow && width > 0) {
            f64 beat = app->audio_editor.head * bpm / 60;
            if (beat > app->audio_editor.scroll + width * .82) {
                app->audio_editor.scroll = fmin(audio_scroll_limit(app, &layout), beat - width * .18);
            }
        }
        app->dirty = true;
    } else if (app->playing && app->focus == PREVIEW_TIMELINE) {
        app->playhead = fmin(app->project.end, audible_clock ? clock : app->playhead + advance);
        app->playing = app->playhead < app->project.end;
        if (app->follow) {
            f64 shown = app->geometry.ruler.w / app->geometry.scale;
            app->sequence_scroll = fmax(0, fmin(app->project.end - shown, app->playhead - shown / 2));
        }
        app->dirty = true;
    } else if (app->playing && app->source < app->project.source_count) {
        producer_source* source = &app->project.sources[app->source];
        if (app->focus == PREVIEW_SOURCE) {
            if (!app->waiting_audio) {
                app->source_head = fmin(audible_clock ? clock : app->source_head + advance, source->duration);
                app->playing = app->source_head < source->duration;
            }
        } else {
            producer_clip range = producer_sample_range(app);
            f64 length = producer_clip_length(&range);
            if (!app->waiting_audio && length > 0) {
                app->cut_elapsed = fmin(length, audible_clock ? clock : app->cut_elapsed + advance);
                app->playing = app->cut_elapsed < length;
                app->cut_head = app->playing ?
                    producer_media_time(range.start, range.end, app->cut_elapsed) : range.end;
            } else if (!app->waiting_audio) {
                app->playing = false;
            }
        }
        app->dirty = true;
    }

    producer_read_frames(app);
    return app->dirty;
}
