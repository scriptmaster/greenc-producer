/*
 ** live_checks.c - 5 functions.
 ** live_wait_pad - Wait for an actual native audio and video decoder.
 ** live_check_transport - Check switching, crossfading and playhead persistence.
 ** live_check_gestures - Drive the compositor's real hit targets for Live control.
 ** live_check_web - Run the background online assigned-media workflow on demand.
 ** capture_live_checks - Set up the reproducible Live workspace and validate its state.
 ** See also: producer_capture.c, live_commands.c, live_gestures.c.
 */

#include "live_private.h"
#include "producer_transport.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>

static void live_wait_pad(producer_live* live, i32 index, bool active) {
    for (u32 attempt = 0; attempt < 1200; ++attempt) {
        live_transport_tick(live, true);
        for (i32 i = 0; i < 2; ++i) {
            if (live->decks[i].pad == index && live->decks[i].ready && (!active || live->active == i)) { return; }
        }
        Sleep(10);
    }
    fprintf(stderr, "Live pad %d did not prepare: %s\n", index, live->status);
    assert(false);
}

static void live_check_transport(producer_app* app) {
    producer_live* live = app->live;
    live->pads[1].head = 8;
    live->pads[2].head = 2;
    assert(producer_live_key(app, 1, false, false));
    live_wait_pad(live, 1, true);
    i32 a = live->active;
    i16 output[1920];
    live_mix(live, output, 960);
    bool audible = false;
    for (size_t i = 0; i < 1920; ++i) { audible |= output[i] != 0; }
    assert(audible && live->pads[1].head > 8);
    f64 before = live->pads[1].head;
    assert(producer_live_key(app, 2, false, true));
    live_wait_pad(live, 2, false);
    assert(live->queue_count == 1 && live_list_pad(live, 0) == 2 && live->active == a);
    assert(producer_live_key(app, 2, true, false));
    live_wait_pad(live, 2, true);
    i32 b = live->active;
    assert(b != a && live->decks[a].playing && live->decks[b].playing && live->queue_count == 0);
    for (u32 i = 0; i < 40; ++i) { live_mix(live, output, 960); }
    assert(!live->decks[a].playing && live->decks[b].gain == 1 && live->pads[1].head > before);
    f64 paused = live->pads[1].head;
    assert(producer_live_key(app, 1, false, false));
    live_wait_pad(live, 1, true);
    assert(live->pads[1].head == paused && !live->decks[b].playing);
    assert(producer_live_key(app, 1, false, false));
    assert(!live->decks[a].playing && live->pads[1].head == paused);
    assert(producer_live_key(app, 1, true, false));
    live_wait_pad(live, 1, true);
    live_mix(live, output, 960);
    assert(live->decks[a].gain > 0 && live->decks[a].gain < 1);
}

static void live_check_gestures(producer_app* app) {
    producer_live* live = app->live;
    live_layout g = live_geometry(app);
    i32 a = live->active;
    producer_rect speed = g.speed[a];
    producer_input(app, &(ui_input){.mouse = UI_MOUSE_DOWN, .x = speed.x + 3 * speed.w / 4, .y = speed.y + 8});
    producer_input(app, &(ui_input){.mouse = UI_MOUSE_UP, .x = speed.x, .y = speed.y + 8});
    assert(fabs(live->pads[1].speed - 1.25) < .01);
    i16 output[1920];
    f64 before = live->pads[1].head;
    live_mix(live, output, 960);
    assert(fabs(live->pads[1].head - before - .025) < .001);

    producer_rect platter = g.platter[a];
    producer_input(app, &(ui_input){.mouse = UI_MOUSE_DOWN, .x = platter.x + platter.w - 5, .y = platter.y + platter.h / 2});
    producer_input(app, &(ui_input){.mouse = UI_MOUSE_DRAG, .x = platter.x + platter.w / 2, .y = platter.y + platter.h - 5});
    assert(live->decks[a].jog > 0);
    producer_input(app, &(ui_input){.mouse = UI_MOUSE_UP});
    assert(live->decks[a].jog == 0);

    i32 y = g.list.y + LIVE_ROW_HEIGHT + 5;
    i32 x = g.list.x + 17;
    for (u32 i = 0; i < 2; ++i) {
        producer_input(app, &(ui_input){.mouse = UI_MOUSE_DOWN, .x = x, .y = y});
        producer_input(app, &(ui_input){.mouse = UI_MOUSE_UP, .x = x, .y = y});
    }
    assert(live->queue_count == 1 && live->queue[0] == 2);
    live_wait_pad(live, 2, false);
    f64 original = live->pads[1].head;
    f64 duration = live->pads[1].duration;
    live->pads[1].head = duration - .005;
    live_mix(live, output, 960);
    assert(!live->decks[a].playing);
    live_transport_tick(live, true);
    assert(live->decks[live->active].pad == 2 && live->queue_count == 0);
    live->pads[1].head = original;
    assert(producer_live_key(app, 1, false, true));
}

static void live_check_web(producer_live* live) {
    assert(live_is_youtube("https://youtu.be/pvjzva-q58Y") && live_is_youtube("youtube.com/watch?v=pvjzva-q58Y"));
    assert(!live_is_youtube("https://youtube.com.example.com/watch") && !live_is_youtube("brief search"));
    assert(live_web_submit(live, "NASA best of 2024"));
    for (u32 i = 0; i < 1500 && live->search; ++i) { Sleep(25); live_web_poll(live); }
    assert(live->result_count > 0);
    printf("YouTube search returned %d item(s): %s\n", live->result_count, live->results[0].title);
    live->selected = 4;
    assert(live_web_pick(live, 0));
    live->selected = 5;
    for (u32 i = 0; i < 4000 && live->download; ++i) { Sleep(25); live_web_poll(live); }
    if (!live->pads[4].path[0]) { fprintf(stderr, "Live download: %s\n", live->status); }
    assert(live->pads[4].path[0] && !live->pads[5].path[0]);
    live_trigger(live, 4, false, true);
    assert(live->queue_count == 2 && live->queue[1] == 4);
    printf("YouTube video downloaded and assigned to pad 4: %s\n", live->pads[4].title);
}

void capture_live_checks(producer_app* app, const char* folder, bool test_web) {
    app->live = producer_live_create(folder);
    assert(app->live);
    producer_change_tab(app, PRODUCER_LIVE);
    char tutorial[PRODUCER_PATH], edit[PRODUCER_PATH];
    assert(producer_path(app->folder, "avicii-tutorial-local.mp4", tutorial));
    assert(producer_path(app->folder, "Wake Me Up - Producer Demo.mp4", edit));
    assert(live_track_assign(app->live, 1, tutorial, "Wake Me Up · Tutorial"));
    assert(live_track_assign(app->live, 2, edit, "Wake Me Up · Producer Mix"));
    producer_live restored = {0};
    strcpy(restored.folder, app->live->folder);
    live_library_read(&restored);
    assert(!strcmp(restored.pads[1].path, tutorial) && !strcmp(restored.pads[2].title, app->live->pads[2].title));
    live_check_transport(app);
    live_check_gestures(app);
    if (test_web) { live_check_web(app->live); }
    bool picture[2] = {false, false};
    for (u32 attempt = 0; attempt < 180 && (!picture[0] || !picture[1]); ++attempt) {
        live_transport_tick(app->live, true);
        for (i32 i = 0; i < 2; ++i) {
            live_deck* deck = &app->live->decks[i];
            live_track* track = &app->live->pads[deck->pad];
            f64 stamp = 0;
            picture[i] = producer_video_position(deck->video, track->path, &stamp) && fabs(stamp - track->head) < .16;
        }
        if (!picture[0] || !picture[1]) { Sleep(10); }
    }
    assert(picture[0] && picture[1]);
    printf("Live two-deck PCM, crossfade, resume, queue, speed slider and jog passed.\n");
}
