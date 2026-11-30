/*
 ** producer_checks.c - 5 functions.
 ** check_project - Verify editing, history and opaque JSON round trips.
 ** check_video - Decode the demo frame into a raw comparison image.
 ** check_wave - Validate nonzero audio peaks are produced from the media.
 ** check_meters - Verify that resource readings are cached between samples.
 ** main - Run the isolated project and native media checks.
 ** See also: project_write.c, video_decode_win32.c, audio_wave_worker_win32.c.
 */

#include "producer_history.h"
#include "producer_meters.h"
#include "producer_score.h"
#include "producer_audio.h"
#include "producer_canvas.h"
#include "producer_view.h"
#include "project_write.h"
#include "audio_wave_win32.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void audio_editor_check(void);
void timeline_controls_check(void);
void audio_device_check(void);

static void check_project(const char* fixture, const char* output) {
    producer_app* app = calloc(1, sizeof(*app));
    producer_project* rebuilt = calloc(1, sizeof(*rebuilt));
    assert(app && rebuilt);
    assert(producer_project_open(&app->project, fixture));
    assert(app->project.source_count == 1 && app->project.clip_count > 4 && app->project.embedded);
    f64 original = app->project.clips[0].at;
    assert(producer_history_begin(app));
    app->project.clips[0].at = 1.25;
    producer_history_step(app, false);
    assert(app->project.clips[0].at == original && !app->edited);
    producer_history_step(app, true);
    assert(app->project.clips[0].at == 1.25 && app->edited);
    app->project.score.metronome = true;
    const producer_clip* stack[PRODUCER_VIDEO_LAYERS];
    assert(!strcmp(producer_canvas_id(&app->project), "shorts"));
    assert(producer_video_stack(app, 17, stack) == 2);
    assert(stack[0] == &app->project.clips[5] && stack[1] == &app->project.clips[4]);
    assert(stack[0]->transform.scale == .35 && stack[1]->transform.scale == 1);

    app->tab = PRODUCER_TIMELINE;
    app->playhead = 17;
    app->client_width = 1334;
    app->client_height = 872;
    producer_layout(app);
    producer_rect cell = producer_preview_cell(app, producer_canvas_index(producer_canvas_id(&app->project)));
    producer_rect canvas = producer_canvas_rect(&app->project,
        (producer_rect){cell.x, cell.y + 19, cell.w, cell.h - 19});
    producer_rect bounds = producer_inset_bounds(app, canvas, &stack[0]->transform);
    i32 x = bounds.x + bounds.w / 2, y = bounds.y + bounds.h / 2;
    producer_input(app, &(ui_input){.mouse = UI_MOUSE_DOWN, .x = x, .y = y});
    producer_input(app, &(ui_input){.mouse = UI_MOUSE_DRAG, .x = x - 35, .y = y + 12});
    producer_input(app, &(ui_input){.mouse = UI_MOUSE_UP, .x = x - 35, .y = y + 12});
    assert(stack[0]->transform.changed && stack[0]->transform.x < .275 && stack[0]->transform.y > -.235);
    assert(producer_project_save(&app->project, output, 2));
    assert(producer_project_open(rebuilt, output));
    assert(rebuilt->score.metronome);
    assert(fabs(rebuilt->clips[5].transform.x - stack[0]->transform.x) < 1e-8);
    size_t transforms = data_json_field(&rebuilt->json, rebuilt->clips[5].original, "transforms");
    assert(data_json_field(&rebuilt->json, transforms, "hd") != DATA_JSON_NONE);
    puts("Layer ordering, inset drag, and per-canvas project round trip passed.");
    assert(rebuilt->source_count == app->project.source_count && rebuilt->clip_count == app->project.clip_count);
    assert(rebuilt->clips[0].at == 1.25 && rebuilt->sampling_layout == 2 && rebuilt->embedded);
    assert(rebuilt->score.rolls == 2 && rebuilt->score.regions == 2 && rebuilt->score.notes > 40);
    const char* preserved[] = {"music", "embeddedMedia", "texts", "sources"};
    for (size_t i = 0; i < sizeof(preserved) / sizeof(preserved[0]); ++i) {
        size_t before = data_json_field(&app->project.json, 0, preserved[i]);
        size_t after = data_json_field(&rebuilt->json, 0, preserved[i]);
        assert(before != DATA_JSON_NONE && after != DATA_JSON_NONE);
        const data_json_token* original_token = &app->project.json.tokens[before];
        const data_json_token* result_token = &rebuilt->json.tokens[after];
        size_t length = original_token->end - original_token->start;
        assert(length == result_token->end - result_token->start);
        assert(!memcmp(app->project.text + original_token->start, rebuilt->text + result_token->start, length));
    }
    producer_history_clear(app);
    producer_project_close(&app->project);
    producer_project_close(rebuilt);
    free(rebuilt);
    free(app);
}

static void check_video(const char* media, const char* output) {
    assert(SUCCEEDED(CoInitializeEx(NULL, COINIT_MULTITHREADED)));
    assert(SUCCEEDED(MFStartup(MF_VERSION, MFSTARTUP_FULL)));
    producer_decoder video = {0};
    assert(video_decode_open(&video, media));
    assert(video_decode_frame(&video, 14.65));
    assert(video.width == 540 && video.height == 960 && video.duration > 58);
    FILE* stream = fopen(output, "wb");
    assert(stream);
    size_t count = (size_t)video.width * video.height;
    assert(fwrite(video.pixels, sizeof(u32), count, stream) == count);
    assert(fclose(stream) == 0);
    printf("Native frame is %u x %u at %.3f seconds.\n", video.width, video.height, video.position);

    assert(video_decode_trim(&video, (producer_frame_range){14.65, 14.75, FRAME_TRIM_IN}, NULL, 0));
    assert(fabs(video.position - 14.6666667) < 1e-6);
    assert(video_decode_trim(&video, (producer_frame_range){14.65, 14.75, FRAME_TRIM_OUT}, NULL, 0));
    assert(fabs(video.position - 14.7333333) < 1e-6);
    assert(video_decode_trim(&video, (producer_frame_range){14.65, 14.7, FRAME_TRIM_OUT}, NULL, 0));
    assert(fabs(video.position - 14.6666667) < 1e-6);
    assert(video_decode_trim(&video, (producer_frame_range){14.7, 14.75, FRAME_TRIM_IN}, NULL, 0));
    assert(fabs(video.position - 14.7) < 1e-6);
    assert(!video_decode_trim(&video, (producer_frame_range){14.71, 14.72, FRAME_TRIM_OUT}, NULL, 0));
    producer_video worker = {.serial = 2};
    InitializeCriticalSection(&worker.guard);
    assert(!video_decode_trim(&video, (producer_frame_range){14.65, 14.75, FRAME_TRIM_OUT}, &worker, 1));
    worker.stopping = true;
    assert(!video_decode_trim(&video, (producer_frame_range){14.65, 14.75, FRAME_TRIM_OUT}, &worker, 2));
    DeleteCriticalSection(&worker.guard);
    assert(video_decode_frame(&video, 14.65));
    assert(fabs(video.position - 14.6333333) < 1e-6);
    puts("Native trim selects the first and last included timestamps and restores normal seeking.");
    video_decode_close(&video);
    MFShutdown();
    CoUninitialize();
}

static void check_wave(const char* source) {
    producer_wave* wave = producer_wave_create();
    assert(wave);
    producer_wave_request(wave, source);
    u16 peaks[PRODUCER_WAVE_BUCKETS] = {0};
    bool ready = false;
    for (u32 i = 0; i < 400 && !ready; ++i) {
        Sleep(15);
        ready = producer_wave_read(wave, source, peaks, NULL);
    }
    assert(ready);
    u16 maximum = 0;
    size_t nonzero = 0;
    for (size_t i = 0; i < PRODUCER_WAVE_BUCKETS; ++i) {
        if (peaks[i] > maximum) { maximum = peaks[i]; }
        if (peaks[i]) { ++nonzero; }
    }
    assert(maximum > 5000 && nonzero > 250);
    printf("Waveform contains %zu populated buckets. Peak amplitude %u.\n", nonzero, (u32)maximum);
    producer_pcm pcm = {0};
    assert(producer_wave_acquire(wave, source, &pcm));
    assert(pcm.rate >= 44100 && pcm.channels == 2 && pcm.frames > 2000000);
    producer_app* app = calloc(1, sizeof(*app));
    assert(app);
    app->focus = PREVIEW_SOURCE;
    i16 mixed[1600 * 2] = {0};
    producer_audio_mix(app, &pcm, 15, mixed, 1600);
    bool signal = false;
    for (size_t i = 0; i < 1600 * 2; ++i) {
        if (mixed[i] > 500 || mixed[i] < -500) { signal = true; }
    }
    assert(signal);
    app->project.source_count = app->project.clip_count = 1;
    app->project.clips[0] = (producer_clip){.source = 0, .start = 15, .end = 15.5, .audio = true, .gain = 1, .repeats = 1};
    producer_audio_timeline_mix(app, &pcm, 0, 0, mixed, 1600);
    signal = false;
    for (size_t i = 0; i < 1600 * 2; ++i) { signal |= mixed[i] != 0; }
    assert(signal);
    app->project.clips[0].audio = false;
    producer_audio_timeline_mix(app, &pcm, 0, 0, mixed, 1600);
    for (size_t i = 0; i < 1600 * 2; ++i) { assert(!mixed[i]); }
    producer_wave_release(wave);
    free(app);
    puts("Source and timeline PCM produced stereo preview blocks. Muting the clip made its block silent.");
    producer_wave_destroy(wave);
}

static void check_meters(void) {
    producer_app* app = calloc(1, sizeof(*app));
    assert(app);
    assert(producer_meters_poll(app, 0));
    assert(!strcmp(app->meters.cpu.label, "CPU --"));
    assert(!strcmp(app->meters.buffer.label, "Buffer 0.0 MB"));
    assert(!strncmp(app->meters.ram.label, "RAM ", 4));
    assert(!producer_meters_poll(app, 999));
    assert(!app->meters.total_ticks);
    producer_meter_reading ram = app->meters.ram;
    u64 idle = app->meters.idle_time;
    u64 kernel = app->meters.kernel_time;
    u64 user = app->meters.user_time;
    Sleep(1000);
    assert(!producer_meters_poll(app, 1000));
    assert(app->meters.total_ticks > 0);
    assert(!strcmp(app->meters.cpu.label, "CPU --"));
    assert(!strcmp(app->meters.ram.label, ram.label) && app->meters.ram.fill == ram.fill);
    u64 first_interval = app->meters.total_ticks;
    assert(!producer_meters_poll(app, 1999));
    assert(app->meters.total_ticks == first_interval);
    Sleep(1000);
    assert(producer_meters_poll(app, 2000));
    u32 percent = 0;
    assert(sscanf(app->meters.cpu.label, "CPU %u%%", &percent) == 1 && percent <= 100);
    assert(strchr(app->meters.cpu.label, '%'));
    assert(app->meters.cpu.fill >= 0 && app->meters.cpu.fill <= 1);
    u64 elapsed = (app->meters.kernel_time - kernel) + (app->meters.user_time - user);
    assert(app->meters.cpu.fill == (f64)(elapsed - (app->meters.idle_time - idle)) / (f64)elapsed);
    assert(!app->meters.total_ticks);
    printf("Verified 1-second CPU samples and 2-second display refresh. %s, %s.\n",
        app->meters.cpu.label, app->meters.ram.label);
    assert(producer_meters_poll(app, 5200));
    assert(!strcmp(app->meters.cpu.label, "CPU --"));
    assert(app->meters.next_cpu_poll == 6200 && app->meters.next_display == 7200);
    free(app);
}

void sample_transport_check(void);
void review_checks(const char* media, const char* output);
void audio_tempo_check(void);

int main(int argc, char** argv) {
    assert(argc == 5);
    check_project(argv[1], argv[3]);
    check_video(argv[2], argv[4]);
    check_wave(argv[2]);
    check_meters();
    audio_editor_check();
    timeline_controls_check();
    sample_transport_check();
    review_checks(argv[2], argv[3]);
    audio_tempo_check();
    audio_device_check();
    puts("Project round trip, history, native decode and waveform checks passed.");
    return 0;
}
