/*
 ** producer.h - 12 functions.
 ** producer_run - Own the GreenC window and application lifetime.
 ** producer_project_open - Load a compatible Producer project transactionally.
 ** producer_project_close - Release project storage.
 ** producer_media_folder - Resolve the Windows Videos library or test override.
 ** producer_clip_length - Calculate the arranged length including repeats.
 ** producer_path - Resolve one media library filename.
 ** producer_layout - Calculate the workspace and transport geometry.
 ** producer_draw - Paint the current workspace into the native framebuffer.
 ** producer_input - Apply a GreenC window input event.
 ** producer_tick - Update transport and request media frames.
 ** producer_select - Activate a project source and restore its range.
 ** producer_status - Update the status line.
 ** See also: main.gc, project.c, producer_view.c, producer_input.c.
 */
#pragma once

#include "ui/ui_window.h"
#include "data_json.h"
#include "producer_score_types.h"

#define PRODUCER_PATH 260
#define PRODUCER_MAX_ITEMS 256
#define PRODUCER_HISTORY 100
#define PRODUCER_VIDEO_LAYERS 8
#define PRODUCER_CANVAS_COUNT 14

typedef struct {
    char id[96], file[PRODUCER_PATH], title[160];
    f64 start, end, paused, duration;
    u32 repeats;
    bool video, audio, loop, rendered;
} producer_source;

typedef struct {
    f64 x, y, scale;
    bool changed;
} producer_transform;

typedef struct {
    char id[96], name[160];
    size_t source, original;
    f64 start, end, at, fade_in, fade_out, gain;
    u32 lane, repeats;
    bool video, audio, loop, music;
    producer_transform transform;
} producer_clip;

typedef struct {
    char text[160], background[16], ink[16];
    f64 at, duration, x, y;
} producer_title;

typedef struct {
    char* text;
    data_json json;
    producer_source sources[PRODUCER_MAX_ITEMS];
    producer_clip clips[PRODUCER_MAX_ITEMS];
    producer_title titles[PRODUCER_MAX_ITEMS];
    producer_score score;
    size_t source_count, clip_count, title_count;
    f64 end;
    u32 sampling_layout;
    char canvas[24];
    u32 canvas_mask;
    bool embedded;
} producer_project;

typedef struct { i32 x, y, w, h; } producer_rect;
typedef enum { PRODUCER_SAMPLING, PRODUCER_TIMELINE, PRODUCER_TEXT, PRODUCER_AUDIO, PRODUCER_RENDER, PRODUCER_LIVE } producer_tab;
typedef enum { PREVIEW_SOURCE, PREVIEW_CUT, PREVIEW_TIMELINE, PREVIEW_AUDIO } producer_transport;
typedef enum {
    DRAG_NONE, DRAG_RULER, DRAG_SOURCE_HEAD, DRAG_NEW_RANGE, DRAG_RANGE, DRAG_IN, DRAG_OUT, DRAG_CLIP, DRAG_FADE_IN, DRAG_FADE_OUT, DRAG_GAIN,
    DRAG_CLIP_POSITION, DRAG_SEQUENCE_SCROLL, DRAG_INSET_MOVE
} producer_drag;
typedef struct producer_video producer_video;
typedef struct producer_wave producer_wave;
typedef struct producer_audio producer_audio;
typedef struct producer_painter producer_painter;
typedef struct producer_snapshot producer_snapshot;
typedef struct producer_render_queue producer_render_queue;
typedef struct producer_live producer_live;

typedef struct {
    producer_rect body, library, source_view, source_slider, sample_view, range, sample_name, add_sample, ruler, transport, open, save;
    i32 timeline_x, timeline_y, width, height;
    f64 scale, sample_controls_scale;
} producer_geometry;

typedef struct {
    char label[32];
    f64 fill;
} producer_meter_reading;

typedef struct {
    u64 next_cpu_poll, next_display, idle_time, kernel_time, user_time, busy_ticks, total_ticks;
    producer_meter_reading buffer, ram, cpu;
    bool cpu_baseline;
} producer_meters;

typedef struct {
    ui_window* window;
    u32 client_width, client_height;
    producer_painter* painter;
    producer_video* source_video;
    producer_video* cut_video;
    producer_video* next_video;
    producer_video* lower_video[PRODUCER_VIDEO_LAYERS - 1];
    producer_wave* waveform;
    producer_audio* audio_output;
    producer_render_queue* renders;
    producer_live* live;
    u32 seen_canvases;
    u64 preview_revision, document_serial;
    producer_project project;
    producer_geometry geometry;
    producer_meters meters;
    producer_audio_editor audio_editor;
    char folder[PRODUCER_PATH], status[200];
    char draft_sample_name[160], name_text[160];
    size_t name_cursor, name_anchor, name_clip;
    bool name_editing;
    producer_tab tab;
    producer_transport focus;
    producer_drag drag, trim_preview;
    size_t source, clip;
    u32 sampling_layout;
    f64 playhead, source_head, cut_head, cut_elapsed, sequence_scroll, drag_origin, drag_start, drag_end, video_cue;
    u64 tick, last_click, clip_serial, transport_revision, video_wait_until;
    i32 clip_press_x, clip_press_y;
    size_t inset_clip;
    u64 revision, saved_revision, edit_serial;
    producer_snapshot* undo[PRODUCER_HISTORY];
    producer_snapshot* redo[PRODUCER_HISTORY];
    size_t undo_count, redo_count;
    bool playing, follow, dirty, edited, drag_changed, waiting_audio, sample_marked, deselect_on_up;
} producer_app;

i32 producer_run(void);
bool producer_project_open(producer_project* project, const char* path);
void producer_project_close(producer_project* project);
bool producer_media_folder(char folder[PRODUCER_PATH]);
f64 producer_clip_length(const producer_clip* clip);
bool producer_path(const char* folder, const char* name, char path[PRODUCER_PATH]);
void producer_layout(producer_app* app);
void producer_draw(producer_app* app);
void producer_input(producer_app* app, const ui_input* input);
bool producer_tick(producer_app* app);
void producer_select(producer_app* app, size_t source);
void producer_status(producer_app* app, const char* text);
