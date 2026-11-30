#include "producer_audio.h"
#include "producer_history.h"
#include "producer_transport.h"
#include "audio_editor.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void pointer(producer_app* app, i32 x, i32 y, int action) {
    producer_input(app, &(ui_input){.x = x, .y = y, .mouse = action});
}

static void press(producer_app* app, i32 x, i32 y) {
    pointer(app, x, y, UI_MOUSE_DOWN);
    pointer(app, x, y, UI_MOUSE_UP);
}

static void name_sample(producer_app* app, const char* text, bool commit) {
    producer_rect name = app->geometry.sample_name;
    press(app, name.x + 2, name.y + 2);
    for (const char* c = text; *c; ++c) {
        producer_input(app, &(ui_input){.character = (u32)(unsigned char)*c});
    }
    if (commit) { producer_input(app, &(ui_input){.character = '\n'}); }
}

void sample_transport_check(void) {
    producer_app* app = calloc(1, sizeof(*app));
    assert(app);
    app->source = app->clip = DATA_JSON_NONE;
    app->client_width = 1334;
    app->client_height = 872;
    app->project.source_count = 1;
    app->project.sources[0] = (producer_source){.start = 1, .end = 3, .duration = 20, .paused = 11,
        .video = true, .audio = true, .repeats = 1};
    app->project.clip_count = 1;
    app->project.clips[0] = (producer_clip){.source = 0, .start = 8, .end = 12, .at = 2,
        .lane = 1, .repeats = 2, .audio = true, .video = true, .loop = true, .gain = 1};
    producer_select(app, 0);
    producer_sequence_end(app);
    producer_layout(app);
    assert(app->source_head == 0 && app->cut_head == 1);

    producer_rect slider = app->geometry.source_slider;
    pointer(app, slider.x + 4, slider.y + 12, UI_MOUSE_DOWN);
    pointer(app, slider.x + slider.w - 4, slider.y + 12, UI_MOUSE_DRAG);
    pointer(app, slider.x + slider.w - 4, slider.y + 12, UI_MOUSE_UP);
    assert(app->source_head == 20 && app->cut_head == 1);

    producer_rect ruler = app->geometry.ruler, range = app->geometry.range;
    i32 clip_x = ruler.x + 100, clip_y = ruler.y + 18 + 44 + 3;
    press(app, clip_x, clip_y);
    assert(app->clip == 0 && app->tab == PRODUCER_SAMPLING && app->cut_head == 8 && app->cut_elapsed == 0);
    strcpy(app->project.clips[0].name, "Original");
    name_sample(app, "Full refrain", true);
    assert(!strcmp(app->project.clips[0].name, "Full refrain"));
    producer_history_step(app, false);
    assert(!strcmp(app->project.clips[0].name, "Original"));
    producer_history_step(app, true);
    assert(!strcmp(app->project.clips[0].name, "Full refrain"));
    app->focus = PREVIEW_SOURCE;
    producer_input(app, &(ui_input){.character = ' '});
    assert(app->focus == PREVIEW_CUT && app->playing);
    i16 ramp[20] = {0}, mixed[2] = {0};
    for (size_t i = 0; i < 20; ++i) { ramp[i] = (i16)(100 * i); }
    producer_pcm pcm = {.data = ramp, .frames = 20, .channels = 1, .rate = 1};
    producer_audio_mix(app, &pcm, 0, mixed, 1);
    assert(mixed[0] == 800 && mixed[1] == 800);
    producer_audio_mix(app, &pcm, 4.5, mixed, 1);
    assert(mixed[0] == 850 && mixed[1] == 850);

    i32 in = range.x + (i32)round(range.w * 8 / 20.0), y = range.y + 15;
    assert(producer_sample_handle(app, &(ui_input){.x = in, .y = y}) == DRAG_IN);
    assert(producer_sample_handle(app, &(ui_input){.x = range.x + range.w / 2, .y = y}) == DRAG_RANGE);
    assert(producer_sample_handle(app, &(ui_input){.x = range.x + (i32)round(range.w * .6), .y = y}) == DRAG_OUT);
    pointer(app, in, y, UI_MOUSE_DOWN);
    assert(app->trim_preview == DRAG_IN && !app->playing);
    pointer(app, in + 35, y, UI_MOUSE_DRAG);
    assert(app->project.clips[0].start > 9 && app->project.sources[0].start == 1);
    assert(app->cut_head == app->project.clips[0].start && !app->playing);
    pointer(app, in + 35, y, UI_MOUSE_UP);
    assert(app->trim_preview == DRAG_IN);
    producer_history_step(app, false);
    assert(app->project.clips[0].start == 8 && app->cut_head == 8 && app->trim_preview == DRAG_NONE);
    producer_history_step(app, true);
    assert(app->project.clips[0].start > 9);

    i32 out = range.x + (i32)round(range.w * .6);
    pointer(app, out, y, UI_MOUSE_DOWN);
    assert(app->trim_preview == DRAG_OUT);
    pointer(app, out + 35, y, UI_MOUSE_DRAG);
    pointer(app, out + 35, y, UI_MOUSE_UP);
    assert(app->project.clips[0].end > 13 && app->trim_preview == DRAG_OUT);
    producer_input(app, &(ui_input){.character = ' '});
    assert(app->playing && app->focus == PREVIEW_CUT && app->trim_preview == DRAG_NONE);
    assert(app->cut_head == app->project.clips[0].start && app->cut_elapsed == 0);

    press(app, clip_x, clip_y);
    assert(app->clip == DATA_JSON_NONE && !producer_has_sample(app) && app->cut_head == 0);
    press(app, clip_x, clip_y);
    press(app, clip_x, clip_y - 22);
    assert(app->tab == PRODUCER_SAMPLING && app->clip == DATA_JSON_NONE && !producer_has_sample(app));
    pointer(app, range.x + 30, y, UI_MOUSE_DOWN);
    pointer(app, range.x + 85, y, UI_MOUSE_DRAG);
    pointer(app, range.x + 85, y, UI_MOUSE_UP);
    assert(producer_has_sample(app) && app->clip == DATA_JSON_NONE);
    f64 start = app->project.sources[0].start;
    name_sample(app, "New accent", false);
    press(app, app->geometry.add_sample.x + 2, app->geometry.add_sample.y + 2);
    assert(app->clip == 1 && app->project.clips[1].start == start && app->project.clips[0].start > 9);
    assert(!strcmp(app->project.clips[1].name, "New accent"));
    producer_history_clear(app);
    free(app);
    puts("Source scrubbing, clip-specific sample audio and loop, live trim, undo, deselect, and new sample passed.");
}

void audio_tempo_check(void) {
    producer_app* app = calloc(1, sizeof(*app));
    assert(app);
    app->client_width = 1334;
    app->client_height = 872;
    app->source = app->clip = DATA_JSON_NONE;
    app->tab = PRODUCER_AUDIO;
    app->focus = PREVIEW_AUDIO;
    app->project.score.bpm = 120;
    app->project.score.rolls = 1;
    audio_editor_reset(app);
    producer_layout(app);
    producer_audio_layout layout = audio_layout(app);
    press(app, layout.metronome.x + 5, layout.metronome.y + 5);
    assert(app->project.score.metronome);
    i16 mixed[2] = {0};
    producer_audio_mix(app, NULL, .002, mixed, 1);
    assert(abs(mixed[0]) > 100 && mixed[0] == mixed[1]);
    producer_audio_mix(app, NULL, .100, mixed, 1);
    assert(!mixed[0] && !mixed[1]);

    producer_rect slider = layout.tempo_slider;
    app->audio_editor.head = 2;
    app->project.clip_count = 1;
    app->project.clips[0] = (producer_clip){.music = true, .end = 4, .at = 3, .repeats = 1};
    pointer(app, slider.x + 60, slider.y + 10, UI_MOUSE_DOWN);
    pointer(app, slider.x + slider.w - 4, slider.y + 10, UI_MOUSE_DRAG);
    pointer(app, slider.x + slider.w - 4, slider.y + 10, UI_MOUSE_UP);
    assert(app->project.score.bpm == 400 && fabs(app->audio_editor.head - .6) < .001);
    assert(fabs(app->project.clips[0].end - 1.2) < .001 && app->project.clips[0].at == 3);
    producer_history_step(app, false);
    assert(app->project.score.bpm == 120 && app->audio_editor.head == 2);
    assert(app->project.clips[0].end == 4);
    producer_history_clear(app);
    free(app);
    puts("Audio metronome, tempo drag, beat-preserving retiming, and undo passed.");
}
