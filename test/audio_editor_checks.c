/*
 ** audio_editor_checks.c - 4 functions.
 ** editor_pointer - Send one input event through the application controls.
 ** audio_editor_check - Exercise region editing, duplication and shared playback.
 ** timeline_controls_check - Verify the selected clip's controls change its state.
 ** audio_device_check - Submit a silent PCM buffer to the Windows output device.
 ** See also: producer_checks.c, audio_editor_input.c, audio_output_win32.c.
 */

#include "audio_editor.h"
#include "producer_audio.h"
#include "producer_history.h"
#include "producer_score.h"
#include "sequence_controls.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <mmsystem.h>

static void editor_pointer(producer_app* app, const ui_input* input) {
    producer_input(app, input);
}

void audio_editor_check(void) {
    producer_app* app = calloc(1, sizeof(*app));
    assert(app);
    app->client_width = 1334;
    app->client_height = 872;
    app->source = app->clip = DATA_JSON_NONE;
    app->project.score.rolls = 1;
    app->project.score.bpm = 120;
    app->project.score.master = .85f;
    app->tab = PRODUCER_AUDIO;
    app->focus = PREVIEW_AUDIO;
    audio_editor_reset(app);
    producer_layout(app);
    producer_audio_layout grid = audio_layout(app);
    i32 y = grid.area.y + 29;
    editor_pointer(app, &(ui_input){.mouse = UI_MOUSE_DOWN, .x = grid.grid_left + 1, .y = y});
    editor_pointer(app, &(ui_input){.mouse = UI_MOUSE_DRAG, .x = grid.grid_left + 145, .y = y + 35});
    editor_pointer(app, &(ui_input){.mouse = UI_MOUSE_UP, .x = grid.grid_left + 145, .y = y + 35});
    assert(app->project.score.regions == 1);
    assert(app->project.score.region[0].end == 4.25);

    editor_pointer(app, &(ui_input){.mouse = UI_MOUSE_DOWN, .x = grid.pencil.x + 2, .y = grid.pencil.y + 2});
    editor_pointer(app, &(ui_input){.mouse = UI_MOUSE_DOWN, .x = grid.grid_left + 1, .y = y + 8});
    editor_pointer(app, &(ui_input){.mouse = UI_MOUSE_UP, .x = grid.grid_left + 1, .y = y + 8});
    assert(app->project.score.notes == 1 && app->project.score.note[0].region == 0);
    u8 key = app->project.score.note[0].key;
    i16 piano[PRODUCER_AUDIO_BLOCK * 2], bell[PRODUCER_AUDIO_BLOCK * 2], layered[PRODUCER_AUDIO_BLOCK * 2];
    producer_audio_mix(app, NULL, .02, piano, PRODUCER_AUDIO_BLOCK);
    app->project.score.region[0].instruments[1] = SCORE_BELL;
    app->project.score.region[0].count = 2;
    app->project.score.region[0].active = 1;
    producer_audio_mix(app, NULL, .02, bell, PRODUCER_AUDIO_BLOCK);
    assert(memcmp(piano, bell, sizeof(piano)) && app->project.score.note[0].key == key);

    editor_pointer(app, &(ui_input){.mouse = UI_MOUSE_DOWN, .x = grid.add_roll.x + 2, .y = grid.add_roll.y + 2});
    assert(app->project.score.rolls == 2);
    editor_pointer(app, &(ui_input){.mouse = UI_MOUSE_DOWN, .x = grid.duplicate.x + 2, .y = grid.duplicate.y + 2});
    editor_pointer(app, &(ui_input){.mouse = UI_MOUSE_DOWN, .x = grid.grid_left + 1, .y = y + audio_roll_height()});
    assert(app->project.score.regions == 2 && app->project.score.notes == 2);
    assert(app->project.score.note[1].key == key && app->project.score.note[1].roll == 1);
    producer_audio_mix(app, NULL, .02, layered, PRODUCER_AUDIO_BLOCK);
    for (size_t i = 0; i < PRODUCER_AUDIO_BLOCK * 2; ++i) {
        assert(abs(layered[i] - 2 * bell[i]) <= 1);
    }
    producer_history_step(app, false);
    assert(app->project.score.notes == 1 && app->project.score.regions == 1);
    producer_history_clear(app);
    free(app);
    puts("Audio gestures, instrument replacement and two simultaneous rolls verified.");
}

void timeline_controls_check(void) {
    producer_app* app = calloc(1, sizeof(*app));
    assert(app);
    app->client_width = 1334;
    app->client_height = 872;
    app->clip = 0;
    app->project.clip_count = 1;
    app->project.clips[0] = (producer_clip){.start = 1, .end = 4, .repeats = 1, .gain = 1, .audio = true, .video = true};
    producer_layout(app);
    producer_sequence_controls c = sequence_controls(app);
    editor_pointer(app, &(ui_input){.mouse = UI_MOUSE_DOWN, .x = c.audio.x + 1, .y = c.audio.y + 1});
    editor_pointer(app, &(ui_input){.mouse = UI_MOUSE_DOWN, .x = c.video.x + 1, .y = c.video.y + 1});
    editor_pointer(app, &(ui_input){.mouse = UI_MOUSE_DOWN, .x = c.more.x + 1, .y = c.more.y + 1});
    assert(!app->project.clips[0].audio && !app->project.clips[0].video && app->project.clips[0].repeats == 2);
    editor_pointer(app, &(ui_input){.mouse = UI_MOUSE_WHEEL, .x = c.fade_in.x + 3, .y = c.fade_in.y + 3, .wheel_delta = 120});
    assert(app->project.clips[0].fade_in == .05);
    editor_pointer(app, &(ui_input){.mouse = UI_MOUSE_DOWN, .x = c.gain.x + 3, .y = c.gain.y + 15});
    editor_pointer(app, &(ui_input){.mouse = UI_MOUSE_DRAG, .x = c.gain.x + 3, .y = c.gain.y + 1});
    editor_pointer(app, &(ui_input){.mouse = UI_MOUSE_UP});
    assert(app->project.clips[0].gain > 1);
    editor_pointer(app, &(ui_input){.mouse = UI_MOUSE_DOWN, .x = c.position.x + c.position.w / 2, .y = c.position.y + 2});
    editor_pointer(app, &(ui_input){.mouse = UI_MOUSE_UP});
    assert(app->project.clips[0].at > 0);
    producer_history_clear(app);
    free(app);
    puts("Timeline stream, repeat, fade, gain and position controls verified.");
}

void audio_device_check(void) {
    HWAVEOUT device = NULL;
    WAVEFORMATEX format = {.wFormatTag = WAVE_FORMAT_PCM, .nChannels = 2, .nSamplesPerSec = PRODUCER_AUDIO_RATE,
        .nAvgBytesPerSec = PRODUCER_AUDIO_RATE * 4, .nBlockAlign = 4, .wBitsPerSample = 16};
    MMRESULT error = waveOutOpen(&device, WAVE_MAPPER, &format, 0, 0, CALLBACK_NULL);
    if (error != MMSYSERR_NOERROR) {
        printf("Windows audio device unavailable for endpoint check (error %u).\\n", (u32)error);
        return;
    }
    i16 silence[PRODUCER_AUDIO_BLOCK * 2] = {0};
    WAVEHDR header = {.lpData = (char*)silence, .dwBufferLength = sizeof(silence)};
    assert(waveOutPrepareHeader(device, &header, sizeof(header)) == MMSYSERR_NOERROR);
    assert(waveOutWrite(device, &header, sizeof(header)) == MMSYSERR_NOERROR);
    for (u32 i = 0; i < 200 && !(header.dwFlags & WHDR_DONE); ++i) { Sleep(5); }
    assert(header.dwFlags & WHDR_DONE);
    assert(waveOutUnprepareHeader(device, &header, sizeof(header)) == MMSYSERR_NOERROR);
    assert(waveOutClose(device) == MMSYSERR_NOERROR);
    puts("Windows default output opened and consumed a silent PCM buffer.");
}
