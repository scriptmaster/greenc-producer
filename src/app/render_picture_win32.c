/*
 ** render_picture_win32.c - 5 functions.
 ** Draw the native composition into a WIC surface and convert it to encoder NV12.
 ** See also: render_work_win32.c, producer_texture_win32.c, producer_monitor.c.
 */
#include "render_win32.h"
#include "producer_d2d_win32.h"
#include "producer_view.h"
#include <wincodec.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

struct producer_render_picture {
    producer_app* app;
    IWICBitmap* bitmap;
    producer_decoder decoder[PRODUCER_VIDEO_LAYERS];
    const producer_canvas* format;
    u8* nv12;
};

static bool render_target(producer_render_picture* picture) {
    IWICImagingFactory* factory = NULL;
    producer_painter* painter = picture->app->painter;
    const producer_canvas* format = picture->format;
    HRESULT hr = CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER,
        &IID_IWICImagingFactory, (void**)&factory);
    if (SUCCEEDED(hr)) {
        hr = IWICImagingFactory_CreateBitmap(factory, format->width, format->height,
            &GUID_WICPixelFormat32bppBGR, WICBitmapCacheOnLoad, &picture->bitmap);
        IWICImagingFactory_Release(factory);
    }

    const D2D1_RENDER_TARGET_PROPERTIES props = {.type = D2D1_RENDER_TARGET_TYPE_SOFTWARE,
        .pixelFormat = {DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE}, .dpiX = 96, .dpiY = 96};
    const D2D1_COLOR_F color = producer_d2d_color(COLOR_INK);
    if (SUCCEEDED(hr)) {
        hr = ID2D1Factory_CreateWicBitmapRenderTarget(painter->factory, picture->bitmap, &props, &painter->target);
    }
    if (SUCCEEDED(hr)) {
        hr = ID2D1RenderTarget_CreateSolidColorBrush(painter->target, &color, NULL, &painter->brush);
    }
    painter->width = format->width;
    painter->height = format->height;
    return SUCCEEDED(hr);
}

producer_render_picture* producer_render_picture_create(producer_app* app, const producer_canvas* format) {
    producer_render_picture* picture = calloc(1, sizeof(*picture));
    if (!picture) { return NULL; }

    picture->app = app;
    picture->format = format;
    picture->nv12 = malloc((size_t)format->width * format->height * 3 / 2);
    app->painter = producer_painter_create(NULL);
    if (!picture->nv12 || !app->painter || !render_target(picture)) {
        producer_render_picture_destroy(picture);
        return NULL;
    }
    return picture;
}

void producer_render_picture_destroy(producer_render_picture* picture) {
    if (!picture) { return; }
    for (size_t i = 0; i < PRODUCER_VIDEO_LAYERS; ++i) { video_decode_close(&picture->decoder[i]); }
    producer_painter_destroy(picture->app->painter);
    if (picture->bitmap) { IWICBitmap_Release(picture->bitmap); }
    free(picture->nv12);
    free(picture);
}

static bool render_layers(producer_render_picture* picture, f64 time, char error[128]) {
    producer_app* app = picture->app;
    const producer_canvas* format = picture->format;
    const producer_clip* stack[PRODUCER_VIDEO_LAYERS];
    size_t count = producer_video_stack(app, time, stack);
    producer_rect area = {0, 0, (i32)format->width, (i32)format->height};
    if (!producer_painter_begin(app->painter, format->width, format->height)) { return false; }
    producer_fill(app, area, 0x090b0a);
    for (size_t i = count; i > 0; --i) {
        const producer_clip* clip = stack[i - 1];
        producer_decoder* decoder = &picture->decoder[i - 1];
        char path[PRODUCER_PATH];
        bool readable = producer_path(app->folder, app->project.sources[clip->source].file, path);
        if (readable && strcmp(path, decoder->path)) {
            video_decode_close(decoder);
            readable = video_decode_open(decoder, path);
        }
        if (!readable || !video_decode_frame(decoder, producer_layer_time(clip, time))) {
            snprintf(error, 128, "Could not decode video: %.92s", app->project.sources[clip->source].file);
            producer_painter_end(app->painter);
            return false;
        }
        producer_texture_compose(app->painter, decoder->pixels, decoder->width, decoder->height,
            decoder, ++app->tick, area, clip->transform, producer_layer_opacity(clip, time), true);
    }
    app->playhead = time;
    f32 scale = (f32)format->height / 480;
    D2D1_MATRIX_3X2_F transform = {._11 = scale, ._22 = scale};
    ID2D1RenderTarget* target = (ID2D1RenderTarget*)app->painter->target;
    ID2D1RenderTarget_SetTransform(target, &transform);
    producer_draw_titles(app, (producer_rect){0, 0, (i32)(format->width / scale), 480});
    const D2D1_MATRIX_3X2_F identity = {._11 = 1, ._22 = 1};
    ID2D1RenderTarget_SetTransform(target, &identity);
    return producer_painter_end(app->painter);
}

const u8* producer_render_frame(producer_render_picture* picture, f64 time, char error[128]) {
    if (!render_layers(picture, time, error)) { return NULL; }

    IWICBitmapLock* lock = NULL;
    HRESULT hr = IWICBitmap_Lock(picture->bitmap, NULL, WICBitmapLockRead, &lock);
    if (FAILED(hr)) { return NULL; }
    UINT bytes = 0, stride = 0;
    BYTE* source = NULL;
    hr = IWICBitmapLock_GetDataPointer(lock, &bytes, &source);
    if (SUCCEEDED(hr)) { hr = IWICBitmapLock_GetStride(lock, &stride); }
    if (SUCCEEDED(hr)) {
        producer_convert_nv12(source, stride, picture->format->width, picture->format->height, picture->nv12);
    }
    IWICBitmapLock_Release(lock);
    return SUCCEEDED(hr) ? picture->nv12 : NULL;
}
