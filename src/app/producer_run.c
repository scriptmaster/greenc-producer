/*
 ** producer_run.c - 4 functions.
 ** producer_status - Write the current workspace status.
 ** producer_open_active - Find the selected project in the media folder.
 ** producer_loop - Dispatch native input and paint live frames.
 ** producer_run - Own the application's windows, project, and platform resources.
 ** See also: main.gc, producer.h, producer_video.h.
 */

#include "producer_view.h"
#include "producer_audio.h"
#include "audio_editor.h"
#include "producer_wave.h"
#include "producer_history.h"
#include "producer_live.h"
#include "producer_meters.h"
#include "producer_files.h"
#include "producer_render.h"
#include "producer_sequence_input.h"
#include "producer_transport.h"
#include "ui/ui_window_win32.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void producer_status(producer_app* app, const char* text) {
    snprintf(app->status, sizeof(app->status), "%s", text);
    app->dirty = true;
}

static void producer_open_active(producer_app* app) {
    if (!producer_media_folder(app->folder)) { return; }

    char active[PRODUCER_PATH], path[PRODUCER_PATH], name[PRODUCER_PATH] = {0};
    const char* initial = getenv("GREENCP_START_PROJECT");
    if (initial && strlen(initial) < sizeof(name)) {
        snprintf(name, sizeof(name), "%s", initial);
    } else if (producer_path(app->folder, ".active-project", active)) {
        FILE* marker = fopen(active, "rb");
        if (marker) {
            (void)fgets(name, sizeof(name), marker);
            fclose(marker);
            name[strcspn(name, "\r\n")] = '\0';
        }
    }

    bool opened = producer_path(app->folder, name, path) && producer_project_open(&app->project, path);
    if (!opened) { opened = producer_path(app->folder, "project.json", path) && producer_project_open(&app->project, path); }
    if (opened) {
        app->sampling_layout = app->project.sampling_layout;
        producer_select(app, 0);
        producer_project_title(app, path);
    }
}

static void producer_pointer_cursor(producer_app* app) {
    ui_input pointer = {0};
    if (!ui_window_pointer(app->window, &pointer.x, &pointer.y)) { return; }

    producer_drag handle = app->drag == DRAG_NONE ? producer_sample_handle(app, &pointer) : app->drag;
    bool name = app->tab == PRODUCER_SAMPLING && app->sampling_layout != 1 &&
        app->source < app->project.source_count && producer_hit(app->geometry.sample_name, &pointer);
    LPCSTR cursor = name ? IDC_IBEAM : handle == DRAG_IN || handle == DRAG_OUT ? IDC_SIZEWE :
        handle == DRAG_RANGE || handle == DRAG_CLIP || handle == DRAG_INSET_MOVE ? IDC_SIZEALL :
        handle == DRAG_NEW_RANGE ? IDC_CROSS : IDC_ARROW;
    HCURSOR native = LoadCursorA(NULL, cursor);
    if (native && native != app->window->cursor) {
        app->window->cursor = native;
        SetCursor(native);
    }
}

static i32 producer_loop(producer_app* app) {
    u64 last_paint = 0, previous_source = 0, previous_cut = 0, previous_wave = 0, previous_layers = 0;
    while (ui_window_poll_events()) {
        ui_input input;
        while (ui_window_next_input(app->window, &input)) { producer_input(app, &input); }
        producer_render_poll(app);
        bool visible = ui_window_is_visible(app->window);
        bool live_changed = producer_live_tick(app->live, app->tab == PRODUCER_LIVE, visible);
        if (!visible) {
            ui_sleep_ms(app->tab == PRODUCER_LIVE ? 16 : 50);
            app->tick = ui_time_ms();
            continue;
        }

        u32 width = 0, height = 0;
        if (!ui_window_client_size(app->window, &width, &height) || !width || !height) { continue; }
        if (width != app->client_width || height != app->client_height) { app->dirty = true; }
        app->client_width = width;
        app->client_height = height;

        producer_layout(app);
        producer_pointer_cursor(app);
        bool changed = producer_tick(app);
        producer_audio_update(app);
        u64 source = 0, cut = 0, wave = 0, now = ui_time_ms();
        bool meters_changed = producer_meters_poll(app, now);
        producer_video_size(app->source_video, NULL, NULL, &source);
        producer_video_size(app->cut_video, NULL, NULL, &cut);
        producer_wave_read(app->waveform, NULL, NULL, &wave);
        u64 layers = 0;
        for (size_t i = 0; app->tab == PRODUCER_TIMELINE && i < PRODUCER_VIDEO_LAYERS - 1; ++i) {
            u64 revision = 0;
            producer_video_size(app->lower_video[i], NULL, NULL, &revision);
            layers += revision;
        }
        if (changed || live_changed || meters_changed || source != previous_source || cut != previous_cut ||
            layers != previous_layers || wave != previous_wave || now - last_paint > 250) {
            if (!producer_painter_begin(app->painter, width, height)) { return 1; }
            producer_draw(app);
            if (!producer_painter_end(app->painter)) { return 1; }
            previous_source = source;
            previous_cut = cut;
            previous_wave = wave;
            previous_layers = layers;
            last_paint = now;
            app->dirty = false;
        }
        if (!ui_window_wait_frame(app->window)) { return 1; }
    }

    return 0;
}

i32 producer_run(void) {
    const ui_window_config options = {
        .title = "GreenC Producer", .width = 1334, .height = 872, .target_fps = 30,
        .mode = UI_WINDOW_WINDOWED, .title_bar = true, .resizable = true,
        .minimize_button = true, .maximize_button = true, .close_button = true
    };
    producer_app* app = calloc(1, sizeof(*app));
    if (!app) { return 1; }

    app->source = app->clip = DATA_JSON_NONE;
    app->project.score = (producer_score){.bpm = 120, .master = .85f, .rolls = 1};
    app->follow = app->dirty = true;
    app->tick = ui_time_ms();
    app->window = ui_window_create(&options);
    app->painter = producer_painter_create(app->window);
    app->source_video = producer_video_create();
    app->cut_video = producer_video_create();
    app->next_video = producer_video_create();
    app->waveform = producer_wave_create();
    app->audio_output = producer_audio_create();
    app->renders = producer_render_create();
    producer_live_bind_keys(app, true);
    i32 result = 1;
    if (app->window && app->painter && app->source_video && app->cut_video && app->waveform) {
        producer_open_active(app);
        producer_render_library(app);
        audio_editor_reset(app);
        producer_status(app, "");
        result = producer_loop(app);
    }

    producer_live_bind_keys(app, false);
    producer_live_destroy(app->live);
    producer_video_destroy(app->source_video);
    producer_video_destroy(app->cut_video);
    producer_video_destroy(app->next_video);
    for (size_t i = 0; i < PRODUCER_VIDEO_LAYERS - 1; ++i) {
        producer_video_destroy(app->lower_video[i]);
    }
    producer_audio_destroy(app->audio_output);
    producer_render_destroy(app->renders);
    producer_wave_destroy(app->waveform);
    producer_history_clear(app);
    producer_project_close(&app->project);
    producer_painter_destroy(app->painter);
    if (app->window) { ui_window_destroy(app->window); }
    free(app);
    return result ? ui_report_error("Producer could not initialize or present the native workspace.") : 0;
}
