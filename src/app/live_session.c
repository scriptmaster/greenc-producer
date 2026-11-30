/*
 ** live_session.c - 4 functions.
 ** producer_live_create - Own the two independently cached decoders and mixer.
 ** producer_live_destroy - Shut down the session and background jobs.
 ** producer_live_pause - Save the deck positions and stop the live output.
 ** producer_live_tick - Service lookahead, downloads, and native output.
 ** See also: live_private.h, live_transport.c, live_audio_win32.c.
 */

#include "live_private.h"
#include <stdlib.h>
#include <stdio.h>

producer_live* producer_live_create(const char* folder) {
    producer_live* live = calloc(1, sizeof(*live));
    if (!live) { return NULL; }

    live->active = live->pending = live->dragging = live->last_row = live->web_pad = LIVE_NONE;
    snprintf(live->folder, sizeof(live->folder), "%s", folder);
    for (i32 i = 0; i < LIVE_PADS; ++i) { live->pads[i].speed = 1; }
    for (size_t i = 0; i < 2; ++i) {
        live_deck* deck = &live->decks[i];
        deck->pad = LIVE_NONE;
        deck->wave = producer_wave_create();
        producer_wave_set_limit(deck->wave, 128u * 1024 * 1024);
        deck->video = producer_video_create();
        if (!deck->wave || !deck->video) {
            producer_live_destroy(live);
            return NULL;
        }
    }
    live->audio = live_audio_create();
    if (!live->audio) {
        producer_live_destroy(live);
        return NULL;
    }
    live_library_read(live);

    return live;
}

void producer_live_destroy(producer_live* live) {
    if (!live) { return; }

    live_audio_destroy(live->audio);
    live_web_close(live->search);
    live_web_close(live->download);
    for (size_t i = 0; i < 2; ++i) {
        producer_video_destroy(live->decks[i].video);
        producer_wave_destroy(live->decks[i].wave);
    }
    free(live);
}

void producer_live_pause(producer_live* live) {
    if (!live) { return; }

    live->pending = live->dragging = LIVE_NONE;
    live->query_focus = false;
    for (size_t i = 0; i < 2; ++i) {
        live_deck* deck = &live->decks[i];
        deck->playing = false;
        deck->gain = deck->target = deck->jog = 0;
    }
    live_audio_flush(live->audio);
}

bool producer_live_tick(producer_live* live, bool performing, bool visible) {
    if (!live) { return false; }

    bool changed = live_web_poll(live);
    if (!performing) { return false; }

    bool ready[2] = {live->decks[0].ready, live->decks[1].ready};
    bool failed[2] = {live->decks[0].failed, live->decks[1].failed};
    live_transport_tick(live, visible);
    bool sounding = live_audio_update(live);
    for (i32 i = 0; i < 2; ++i) {
        live_deck* deck = &live->decks[i];
        u64 revision = 0;
        producer_video_size(deck->video, NULL, NULL, &revision);
        changed |= ready[i] != deck->ready || failed[i] != deck->failed || revision != deck->visible_revision;
        deck->visible_revision = revision;
    }

    return changed || sounding;
}
