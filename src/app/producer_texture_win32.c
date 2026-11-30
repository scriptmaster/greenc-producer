/*
 ** producer_texture_win32.c - 2 functions.
 ** texture_slot - Find or reserve a device-dependent bitmap cache slot.
 ** producer_texture - Upload one changed frame and draw it with linear sampling.
 ** See also: producer_d2d_win32.h, video_frame_win32.c.
 */

#include "producer_d2d_win32.h"
#include <math.h>

static producer_texture_slot* texture_slot(producer_painter* painter, const void* owner, u32 width, u32 height) {
    size_t slots = sizeof(painter->textures) / sizeof(painter->textures[0]);
    producer_texture_slot* slot = NULL;
    for (size_t i = 0; i < slots; ++i) {
        if (painter->textures[i].owner == owner) { slot = &painter->textures[i]; break; }
    }
    if (!slot) { slot = &painter->textures[painter->next_texture++ % slots]; }
    if (slot->bitmap && (slot->owner != owner || slot->width != width || slot->height != height)) {
        ID2D1Bitmap_Release(slot->bitmap);
        *slot = (producer_texture_slot){0};
    }

    if (!slot->bitmap) {
        const D2D1_BITMAP_PROPERTIES props = {.pixelFormat = {DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE},
            .dpiX = 96, .dpiY = 96};
        D2D1_SIZE_U dimensions = {width, height};
        HRESULT result = ID2D1RenderTarget_CreateBitmap((ID2D1RenderTarget*)painter->target, dimensions,
            NULL, 0, &props, &slot->bitmap);
        if (FAILED(result)) { return NULL; }

        slot->owner = owner;
        slot->width = width;
        slot->height = height;
        slot->revision = UINT64_MAX;
    }

    return slot;
}

void producer_texture(producer_painter* painter, const u32* pixels, u32 width, u32 height,
                      const void* owner, u64 revision, producer_rect area, bool cover) {
    producer_texture_compose(painter, pixels, width, height, owner, revision, area,
        (producer_transform){.scale = 1}, 1, cover);
}

void producer_texture_compose(producer_painter* painter, const u32* pixels, u32 width, u32 height,
                              const void* owner, u64 revision, producer_rect area,
                              producer_transform transform, f64 opacity, bool cover) {
    if (!pixels || !width || !height || area.w <= 0 || area.h <= 0) { return; }

    producer_texture_slot* slot = texture_slot(painter, owner, width, height);
    if (!slot) { return; }
    if (slot->revision != revision) {
        if (FAILED(ID2D1Bitmap_CopyFromMemory(slot->bitmap, NULL, pixels, width * sizeof(u32)))) { return; }
        slot->revision = revision;
    }

    f64 sx = area.w / (f64)width, sy = area.h / (f64)height;
    f64 scale = (cover ? fmax(sx, sy) : fmin(sx, sy)) * (transform.scale > 0 ? transform.scale : 1);
    f32 w = (f32)(width * scale), h = (f32)(height * scale);
    f32 x = (f32)(area.x + (area.w - w) / 2 + transform.x * area.w);
    f32 y = (f32)(area.y + (area.h - h) / 2 + transform.y * area.h);
    D2D1_RECT_F viewport = {(f32)area.x, (f32)area.y, (f32)(area.x + area.w), (f32)(area.y + area.h)};
    D2D1_RECT_F destination = {x, y, x + w, y + h};
    ID2D1RenderTarget* target = (ID2D1RenderTarget*)painter->target;
    ID2D1RenderTarget_PushAxisAlignedClip(target, &viewport, D2D1_ANTIALIAS_MODE_ALIASED);
    ID2D1RenderTarget_DrawBitmap(target, slot->bitmap, &destination, (f32)opacity, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, NULL);
    ID2D1RenderTarget_PopAxisAlignedClip(target);
}
