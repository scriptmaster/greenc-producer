/*
 ** producer_score_types.h - 0 functions.
 ** Shared arrangement and editor state for the Audio workspace.
 ** See also: producer_score.h, audio_editor.h.
 */
#pragma once

#include "ui/ui_window.h"

#define PRODUCER_ROLLS 24
#define PRODUCER_REGIONS 128
#define PRODUCER_NOTES 4096
#define PRODUCER_REGION_INSTRUMENTS 4
#define PRODUCER_NO_REGION UINT16_MAX

typedef enum {
    SCORE_PIANO, SCORE_ELECTRIC_KEYS, SCORE_ORGAN, SCORE_BASS, SCORE_BELL, SCORE_DRUMS, SCORE_INSTRUMENTS
} producer_instrument;

typedef struct {
    f64 start, end;
    f32 volume, pan;
    u8 roll, low, high, count, active;
    u8 instruments[PRODUCER_REGION_INSTRUMENTS];
    size_t original;  /* JSON token index. Zero for new regions. */
} producer_region;

typedef struct {
    f64 beat, length;
    f32 velocity;
    u16 region;
    u8 roll, key;
    size_t original;  /* JSON token index. Zero for new notes. */
} producer_note;

typedef struct {
    f64 bpm;
    f32 master;
    bool metronome;
    size_t rolls, regions, notes;
    producer_region region[PRODUCER_REGIONS];
    producer_note note[PRODUCER_NOTES];
} producer_score;

typedef enum { AUDIO_GESTURE_NONE, AUDIO_GESTURE_REGION, AUDIO_GESTURE_RESIZE,
    AUDIO_GESTURE_NOTE, AUDIO_GESTURE_SCROLL, AUDIO_GESTURE_TEMPO } producer_audio_gesture;

typedef struct {
    f64 head, scroll, pixels_per_beat, origin, cursor, scrollbar_offset;
    size_t roll, selected, copy, first_roll;
    u8 key, cursor_key;
    u8 top_key[PRODUCER_ROLLS];
    producer_audio_gesture gesture;
    bool draw_notes;
} producer_audio_editor;
