/*
 ** live_private.h - 31 functions.
 ** live_geometry - Calculate the Live workspace's drawable and clickable areas.
 ** live_draw_center - Draw the media input, pads, results and queue.
 ** live_draw_deck - Draw one deck and its native media monitor.
 ** live_platter - Rotate the cached platter image about its spindle.
 ** live_large_text - Draw a pad's oversized numeral.
 ** live_button - Draw a neon performance action.
 ** live_slider - Draw progress or speed with a thumb.
 ** live_track_assign - Replace a pad's media and save the assignment.
 ** live_library_read - Load saved local media assignments.
 ** live_library_save - Update the stored assignment for one pad.
 ** live_list_pad - Resolve a row in the queued and assigned track list.
 ** live_queue_remove - Remove a pad from the upcoming tracks.
 ** live_trigger - Select, play, fade or queue a pad.
 ** live_next - Request the next track in the queue.
 ** live_transport_tick - Refresh decoder readiness and switch decks.
 ** live_mix - Mix both deck signals into one native stereo block.
 ** live_audio_create - Allocate the output buffer pool.
 ** live_audio_destroy - Release the pool and close the audio device.
 ** live_audio_flush - Discard queued native output after a seek or tab change.
 ** live_audio_update - Submit ready audio blocks to Windows.
 ** live_web_submit - Request a YouTube search or an exact video.
 ** live_web_pick - Download the selected search result to the armed pad.
 ** live_web_poll - Collect finished background searches and downloads.
 ** live_web_close - Release all resources held by one background job.
 ** live_is_youtube - Check a link against the supported YouTube hosts.
 ** live_search_results - Extract search rows from the completed response.
 ** live_download_result - Assign the completed local media to its pad.
 ** live_drag - Update a captured platter or speed slider gesture.
 ** live_deck_input - Route the pointer to one deck's controls.
 ** live_pick_local - Select a local file for the armed pad.
 ** live_paste_query - Paste one line of Unicode source text.
 ** See also: live_session.c, live_transport.c, live_input.c, live_view.c.
 */
#pragma once

#include "producer_audio.h"
#include "producer_video.h"
#include "producer_live.h"

#define LIVE_PADS 10
#define LIVE_RESULTS 7
#define LIVE_NONE (-1)
#define LIVE_FADE_SECONDS .75
#define LIVE_ROW_HEIGHT 23
#define LIVE_CYAN 0x61e8ecu
#define LIVE_VIOLET 0xcd9fffu
#define LIVE_INK 0xf1edf7u
#define LIVE_MUTED 0xb2abc3u
#define LIVE_BG 0x121018u
#define LIVE_PANEL 0x191623u
#define LIVE_EDGE 0x3a314du

typedef struct {
    char path[PRODUCER_PATH], title[192];
    f64 head, duration, speed;
} live_track;

typedef struct {
    producer_wave* wave;
    producer_video* video;
    i32 pad;
    f64 gain, target, jog, angle;
    u64 requested, visible_revision;
    bool playing, ready, failed, expects_video;
} live_deck;

typedef struct { char id[12], title[192]; } live_result;
typedef struct live_audio live_audio;
typedef struct live_web live_web;

struct producer_live {
    live_track pads[LIVE_PADS];
    live_deck decks[2];
    i32 selected, active, pending, dragging, queue[LIVE_PADS], queue_count;
    i32 row_offset, last_row, web_pad;
    u64 last_click, jog_tick;
    f64 jog_angle;
    bool fade_pending, query_focus, results_open, downloading, dragging_speed, query_replace;
    char folder[PRODUCER_PATH], query[384], status[160];
    live_result results[LIVE_RESULTS];
    i32 result_count;
    live_audio* audio;
    live_web* search;
    live_web* download;
};

typedef struct {
    producer_rect body, decks[2], platter[2], video[2], play[2], speed[2], seek[2];
    producer_rect center, query, go, local, pads[LIVE_PADS], list, list_tab, clear, next;
} live_layout;

live_layout live_geometry(const producer_app* app);
void live_draw_center(producer_app* app, const live_layout* layout);
void live_draw_deck(producer_app* app, const live_layout* layout, i32 deck);
void live_platter(producer_painter* painter, producer_rect area, f64 angle);
void live_large_text(producer_painter* painter, producer_rect area, const char* text, u32 color);
void live_button(producer_app* app, producer_rect area, const char* text, u32 accent, bool selected);
void live_slider(producer_app* app, producer_rect area, f64 fraction, u32 accent);
bool live_track_assign(producer_live* live, i32 pad, const char* path, const char* title);
void live_library_read(producer_live* live);
bool live_library_save(producer_live* live, i32 pad);
i32 live_list_pad(const producer_live* live, i32 row);
void live_queue_remove(producer_live* live, i32 pad);
void live_trigger(producer_live* live, i32 pad, bool fade, bool queue);
void live_next(producer_live* live, bool fade);
void live_transport_tick(producer_live* live, bool visible);
void live_mix(producer_live* live, i16* stereo, size_t frames);
live_audio* live_audio_create(void);
void live_audio_destroy(live_audio* audio);
void live_audio_flush(live_audio* audio);
bool live_audio_update(producer_live* live);
bool live_web_submit(producer_live* live, const char* query);
bool live_web_pick(producer_live* live, i32 index);
bool live_web_poll(producer_live* live);
void live_web_close(live_web* job);
bool live_is_youtube(const char* query);
void live_search_results(producer_live* live, char* output, bool ok);
void live_download_result(producer_live* live, char* output, bool ok);
bool live_drag(producer_live* live, const live_layout* g, const ui_input* input);
bool live_deck_input(producer_live* live, const live_layout* g, const ui_input* input);
void live_pick_local(producer_app* app);
void live_paste_query(producer_app* app);
