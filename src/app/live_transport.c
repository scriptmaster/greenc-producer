/*
 ** live_transport.c - 5 functions.
 ** live_has_video - Identify media that should have a picture before cueing.
 ** live_prepare_deck - Load an incoming pad without interrupting the current deck.
 ** live_read_deck - Derive media readiness and request the frame at the audio position.
 ** live_start_deck - Apply the pending switch once the incoming media is ready.
 ** live_transport_tick - Preload the queue and advance automatically at track end.
 ** See also: live_commands.c, live_mix.c, live_session.c.
 */

#include "live_private.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static bool live_has_video(const char* path) {
    const char* extension = strrchr(path, '.');
    if (!extension) { return false; }

    static const char* const formats[] = {".mp4", ".m4v", ".mov", ".mkv", ".webm", ".wmv", ".avi", ".mpeg", ".mpg", ".ts"};
    for (size_t i = 0; i < sizeof(formats) / sizeof(formats[0]); ++i) {
        if (!_stricmp(extension, formats[i])) { return true; }
    }

    return false;
}

static void live_prepare_deck(producer_live* live, i32 deck_index, i32 pad) {
    live_deck* deck = &live->decks[deck_index];
    if (deck->pad == pad || deck->playing) { return; }

    producer_wave* wave = deck->wave;
    producer_video* video = deck->video;
    *deck = (live_deck){.pad = pad, .wave = wave, .video = video, .requested = ui_time_ms()};
    live_track* track = &live->pads[pad];
    deck->expects_video = live_has_video(track->path);
    producer_wave_request(deck->wave, track->path);
    producer_video_request(deck->video, track->path, track->head);
}

static void live_read_deck(producer_live* live, live_deck* deck, bool visible) {
    if (deck->pad == LIVE_NONE || deck->failed) { return; }

    live_track* track = &live->pads[deck->pad];
    if (visible) { producer_video_request(deck->video, track->path, track->head); }
    if (deck->ready) { return; }

    f64 audio_end = 0, video_end = 0, stamp = 0;
    producer_wave_status state = producer_wave_state(deck->wave, track->path, &audio_end);
    producer_video_size(deck->video, track->path, &video_end, NULL);
    track->duration = fmax(audio_end, video_end);
    bool timed_out = ui_time_ms() - deck->requested > 1800;
    f64 preview = fmin(track->head, fmax(0, video_end - .04));
    bool picture = producer_video_position(deck->video, track->path, &stamp) && fabs(stamp - preview) < .16;
    deck->ready = (state == WAVE_READY && (!deck->expects_video || picture || timed_out)) ||
        (state == WAVE_UNAVAILABLE && picture);
    if (!deck->ready && (state == WAVE_TOO_LARGE || (state == WAVE_UNAVAILABLE && timed_out))) {
        deck->failed = true;
        if (live->pending == deck->pad) { live->pending = LIVE_NONE; }
        live_queue_remove(live, deck->pad);
        snprintf(live->status, sizeof(live->status), state == WAVE_TOO_LARGE ?
            "Pad %d exceeds the deck audio buffer." : "Could not open the media on pad %d.", deck->pad);
    }
}

static void live_start_deck(producer_live* live, i32 index) {
    live_deck* incoming = &live->decks[index];
    if (live->pending == LIVE_NONE || incoming->pad != live->pending || !incoming->ready || incoming->failed) { return; }

    if (live->active != LIVE_NONE && live->active != index) {
        live_deck* outgoing = &live->decks[live->active];
        outgoing->target = 0;
        if (!live->fade_pending) {
            outgoing->gain = 0;
            outgoing->playing = false;
        }
    }
    live_track* track = &live->pads[incoming->pad];
    if (track->head >= track->duration) { track->head = 0; }
    incoming->playing = true;
    incoming->target = 1;
    if (!live->fade_pending) { incoming->gain = 1; }
    live->active = index;
    live->pending = LIVE_NONE;
    live_queue_remove(live, incoming->pad);
    snprintf(live->status, sizeof(live->status), "Playing pad %d", incoming->pad);
}

void live_transport_tick(producer_live* live, bool visible) {
    if (live->dragging != LIVE_NONE && ui_time_ms() - live->jog_tick > 130) {
        live->decks[live->dragging].jog = 0;
    }
    if (live->active != LIVE_NONE && live->pending == LIVE_NONE) {
        const live_deck* current = &live->decks[live->active];
        const live_track* track = &live->pads[current->pad];
        if (!current->playing && track->duration > 0 && track->head >= track->duration) { live_next(live, false); }
    }

    i32 standby = live->active == 0 ? 1 : 0;
    i32 next = live->pending != LIVE_NONE ? live->pending : live->queue_count ? live->queue[0] : LIVE_NONE;
    if (next != LIVE_NONE) {
        i32 destination = live->active != LIVE_NONE && live->decks[live->active].pad == next ? live->active : standby;
        live_prepare_deck(live, destination, next);
    }
    for (i32 i = 0; i < 2; ++i) { live_read_deck(live, &live->decks[i], visible); }
    if (live->pending == LIVE_NONE) { return; }

    for (i32 i = 0; i < 2; ++i) { live_start_deck(live, i); }
}
