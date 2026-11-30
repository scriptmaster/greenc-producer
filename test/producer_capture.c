/*
 ** producer_capture.c - 4 functions.
 ** capture_bitmap - Bind the real drawing backend to an offscreen WIC bitmap.
 ** capture_write - Save the exact client pixels as a lossless BMP.
 ** capture_tab - Render one actual application tab into the comparison fixture.
 ** main - Save deterministic captures of all v3 workspaces.
 ** See also: producer_checks.c, producer_d2d_win32.c, producer_view.c.
 */

#include "producer_d2d_win32.h"
#include "producer_history.h"
#include "producer_live.h"
#include "producer_meters.h"
#include "audio_editor.h"
#include "producer_view.h"
#include "producer_wave.h"
#include "producer_transport.h"
#include "producer_render.h"
#include "producer_publish.h"
#include "video_win32.h"
#include <math.h>
#include <wincodec.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static IWICBitmap* capture_bitmap(producer_app* app) {
    IWICImagingFactory* wic = NULL;
    IWICBitmap* bitmap = NULL;
    assert(SUCCEEDED(CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER,
        &IID_IWICImagingFactory, (void**)&wic)));
    assert(SUCCEEDED(IWICImagingFactory_CreateBitmap(wic, app->client_width, app->client_height,
        &GUID_WICPixelFormat32bppBGR, WICBitmapCacheOnLoad, &bitmap)));
    IWICImagingFactory_Release(wic);
    producer_painter* painter = app->painter;
    const D2D1_RENDER_TARGET_PROPERTIES properties = {.type = D2D1_RENDER_TARGET_TYPE_SOFTWARE,
        .pixelFormat = {DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE}, .dpiX = 96, .dpiY = 96};
    assert(SUCCEEDED(ID2D1Factory_CreateWicBitmapRenderTarget(painter->factory, bitmap, &properties, &painter->target)));
    const D2D1_COLOR_F brush = producer_d2d_color(COLOR_INK);
    assert(SUCCEEDED(ID2D1RenderTarget_CreateSolidColorBrush(painter->target, &brush, NULL, &painter->brush)));
    ID2D1RenderTarget_SetTextAntialiasMode(painter->target, D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
    painter->width = app->client_width;
    painter->height = app->client_height;
    return bitmap;
}

static void capture_write(IWICBitmap* bitmap, u32 width, u32 height, const char* path) {
    u32 bytes = width * height * 4;
    u8* pixels = malloc(bytes);
    assert(pixels);
    assert(SUCCEEDED(IWICBitmap_CopyPixels(bitmap, NULL, width * 4, bytes, pixels)));

    const BITMAPFILEHEADER header = {.bfType = 0x4d42, .bfSize = sizeof(header) + sizeof(BITMAPINFOHEADER) + bytes,
        .bfOffBits = sizeof(header) + sizeof(BITMAPINFOHEADER)};
    const BITMAPINFOHEADER info = {.biSize = sizeof(info), .biWidth = (LONG)width, .biHeight = -(LONG)height,
        .biPlanes = 1, .biBitCount = 32, .biSizeImage = bytes};
    FILE* stream = fopen(path, "wb");
    assert(stream);
    assert(fwrite(&header, sizeof(header), 1, stream) == 1);
    assert(fwrite(&info, sizeof(info), 1, stream) == 1);
    assert(fwrite(pixels, bytes, 1, stream) == 1);
    assert(fclose(stream) == 0);
    free(pixels);
}

static void capture_tab(producer_app* app, IWICBitmap* bitmap, producer_tab tab, const char* folder, const char* name) {
    app->tab = tab;
    app->playing = false;
    producer_tick(app);
    Sleep(200);
    assert(producer_painter_begin(app->painter, app->client_width, app->client_height));
    producer_draw(app);
    assert(producer_painter_end(app->painter));
    char file[PRODUCER_PATH];
    assert(producer_path(folder, name, file));
    capture_write(bitmap, app->client_width, app->client_height, file);
}

static void capture_trim(producer_app* app, IWICBitmap* bitmap, const char* folder) {
    producer_select_clip(app, 0);
    producer_layout(app);
    const producer_rect strip = app->geometry.range;
    const f64 duration = app->project.sources[app->source].duration;
    const i32 y = strip.y + strip.h / 2;
    for (u32 last = 0; last <= 1; ++last) {
        producer_clip clip = producer_sample_range(app);
        i32 x = strip.x + (i32)round(strip.w * (last ? clip.end : clip.start) / duration);
        i32 moved = x + (last ? 6 : -6);
        producer_input(app, &(ui_input){.mouse = UI_MOUSE_DOWN, .x = x, .y = y});
        producer_input(app, &(ui_input){.mouse = UI_MOUSE_DRAG, .x = moved, .y = y});
        assert(app->trim_preview == (last ? DRAG_OUT : DRAG_IN));
        producer_tick(app);
        producer_video* video = app->cut_video;
        bool ready = false;
        for (u32 i = 0; i < 350 && !ready; ++i) {
            EnterCriticalSection(&video->guard);
            ready = video->completed_serial == video->serial && video->frame_range.edge ==
                (last ? FRAME_TRIM_OUT : FRAME_TRIM_IN);
            if (ready) {
                clip = producer_sample_range(app);
                assert(video->frame_range.start == clip.start && video->frame_range.end == clip.end);
                assert(video->frame_time >= clip.start && video->frame_time < clip.end);
                printf("Sample %s frame %.7f for [%.7f, %.7f)\n", last ? "Out" : "In", video->frame_time,
                    clip.start, clip.end);
            }
            LeaveCriticalSection(&video->guard);
            if (!ready) { Sleep(10); }
        }
        assert(ready);
        capture_tab(app, bitmap, PRODUCER_SAMPLING, folder, last ? "trim-out.bmp" : "trim-in.bmp");
        producer_input(app, &(ui_input){.mouse = UI_MOUSE_UP, .x = moved, .y = y});
    }
    producer_history_clear(app);
}

static void verify_export(producer_app* app, IWICBitmap* bitmap, const char* folder) {
    producer_clip backing = app->project.clips[4], inset = app->project.clips[5], music = app->project.clips[7];
    backing.at = 0;
    backing.end = backing.start + 2;
    backing.loop = false;
    inset.at = .3;
    inset.end = inset.start + 1;
    inset.loop = false;
    music.at = 1.15;
    music.end = .8;
    app->project.clip_count = 3;
    app->project.clips[0] = backing;
    app->project.clips[1] = inset;
    app->project.clips[2] = music;
    app->project.title_count = 1;
    app->project.titles[0].at = .3;
    app->project.titles[0].duration = .65;
    producer_sequence_end(app);
    app->project.canvas_mask = (1u << 0) | (1u << 6);
    app->renders = producer_render_create();
    assert(app->renders);
    app->seen_canvases = 0;
    assert(!producer_render_enqueue(app, false));
    producer_change_tab(app, PRODUCER_TIMELINE);
    app->playhead = .6;
    for (u32 i = 0; i < 350 && !producer_export_ready(app); ++i) {
        producer_tick(app);
        assert(producer_painter_begin(app->painter, app->client_width, app->client_height));
        producer_draw(app);
        assert(producer_painter_end(app->painter));
        Sleep(15);
    }
    assert(producer_export_ready(app));
    assert(producer_render_enqueue(app, false));
    assert(producer_render_enqueue(app, true));
    producer_render_row rows[PRODUCER_RENDER_ROWS];
    assert(producer_render_rows(app, rows) == 3 && rows[0].canvas == 0 && rows[1].canvas == 6 && rows[2].wav);
    bool done = false;
    for (u32 i = 0; i < 2500 && !done; ++i) {
        producer_render_poll(app);
        producer_render_rows(app, rows);
        done = true;
        for (size_t j = 0; j < 3; ++j) { done &= rows[j].state >= RENDER_DONE; }
        if (!done) { Sleep(25); }
    }
    for (size_t j = 0; j < 3; ++j) {
        printf("Render %s state=%u time=%.1f %s\n", rows[j].file, (u32)rows[j].state, rows[j].elapsed, rows[j].message);
    }
    fflush(stdout);
    assert(done && rows[0].state == RENDER_DONE && rows[1].state == RENDER_DONE && rows[2].state == RENDER_DONE);
    capture_tab(app, bitmap, PRODUCER_RENDER, folder, "render-complete.bmp");
    producer_publish_open(app, 0);
    capture_tab(app, bitmap, PRODUCER_RENDER, folder, "upload-popup.bmp");
    producer_input(app, &(ui_input){.key = UI_KEY_ESCAPE});
    producer_input(app, &(ui_input){.mouse = UI_MOUSE_DOWN,
        .x = app->geometry.body.x + app->geometry.body.w - 218, .y = app->geometry.body.y + 58});
    assert(app->tab == PRODUCER_SAMPLING && app->playing && app->focus == PREVIEW_SOURCE);
    assert(app->source < app->project.source_count && app->project.sources[app->source].rendered);
    producer_render_destroy(app->renders);
    app->renders = NULL;
}

void capture_live_checks(producer_app* app, const char* folder, bool test_web);

int main(int argc, char** argv) {
    bool export = argc == 5 && !strcmp(argv[4], "--export");
    bool trim = argc == 5 && !strcmp(argv[4], "--trim");
    bool web = argc == 5 && !strcmp(argv[4], "--live-web");
    bool live = web || (argc == 5 && !strcmp(argv[4], "--live"));
    assert(argc == 4 || export || trim || live);
    assert(SUCCEEDED(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED)));
    producer_app* app = calloc(1, sizeof(*app));
    assert(app && strlen(argv[2]) < sizeof(app->folder));
    strcpy(app->folder, argv[2]);
    assert(producer_project_open(&app->project, argv[1]));
    app->client_width = 1334;
    app->client_height = 872;
    app->painter = producer_painter_create(NULL);
    app->source_video = producer_video_create();
    app->cut_video = producer_video_create();
    app->waveform = producer_wave_create();
    assert(app->painter && app->source_video && app->cut_video && app->waveform);
    IWICBitmap* bitmap = capture_bitmap(app);
    producer_select(app, 0);
    app->source_head = app->cut_head;
    app->clip = DATA_JSON_NONE;
    app->follow = true;
    audio_editor_reset(app);
    producer_layout(app);
    producer_tick(app);
    char path[PRODUCER_PATH];
    assert(producer_path(app->folder, app->project.sources[0].file, path));
    u16 peaks[PRODUCER_WAVE_BUCKETS];
    bool ready = false;
    for (u32 i = 0; i < 400 && !ready; ++i) {
        Sleep(15);
        ready = producer_video_size(app->source_video, path, NULL, NULL) &&
            producer_video_size(app->cut_video, path, NULL, NULL) && producer_wave_read(app->waveform, path, peaks, NULL);
    }
    assert(ready);
    producer_meters_poll(app, ui_time_ms());
    Sleep(1010);
    producer_meters_poll(app, ui_time_ms());
    Sleep(1010);
    producer_meters_poll(app, ui_time_ms());
    capture_tab(app, bitmap, PRODUCER_SAMPLING, argv[3], "v3-sampling.bmp");
    capture_tab(app, bitmap, PRODUCER_TIMELINE, argv[3], "v3-timeline.bmp");
    app->playhead = 17;
    producer_tick(app);
    const producer_clip* stack[PRODUCER_VIDEO_LAYERS];
    assert(producer_video_stack(app, app->playhead, stack) == 2);
    ready = false;
    for (u32 i = 0; i < 350 && !ready; ++i) {
        f64 front = 0, back = 0;
        ready = producer_video_position(app->cut_video, path, &front) &&
            producer_video_position(app->lower_video[0], path, &back) &&
            fabs(front - producer_layer_time(stack[0], app->playhead)) < .08 &&
            fabs(back - producer_layer_time(stack[1], app->playhead)) < .08;
        if (!ready) { Sleep(15); }
    }
    assert(ready);
    capture_tab(app, bitmap, PRODUCER_TIMELINE, argv[3], "producer-inset.bmp");
    capture_tab(app, bitmap, PRODUCER_TEXT, argv[3], "v3-text.bmp");
    capture_tab(app, bitmap, PRODUCER_AUDIO, argv[3], "v3-audio.bmp");
    capture_tab(app, bitmap, PRODUCER_RENDER, argv[3], "v3-render.bmp");
    if (export) { verify_export(app, bitmap, argv[3]); }
    if (trim) { capture_trim(app, bitmap, argv[3]); }
    if (live) {
        capture_live_checks(app, argv[3], web);
        capture_tab(app, bitmap, PRODUCER_LIVE, argv[3], "producer-live.bmp");
        assert(app->painter->live_record);
        producer_change_tab(app, PRODUCER_SAMPLING);
        producer_live_destroy(app->live);
    }
    producer_video_destroy(app->source_video);
    producer_video_destroy(app->cut_video);
    for (size_t i = 0; i < PRODUCER_VIDEO_LAYERS - 1; ++i) {
        producer_video_destroy(app->lower_video[i]);
    }
    producer_wave_destroy(app->waveform);
    producer_painter_destroy(app->painter);
    IWICBitmap_Release(bitmap);
    producer_project_close(&app->project);
    free(app);
    CoUninitialize();
    return 0;
}
