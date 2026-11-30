/*
 ** producer_d2d_win32.h - 4 functions.
 ** producer_d2d_target - Create resources bound to a GreenC window.
 ** producer_d2d_drop_target - Dispose all device-dependent graphics.
 ** producer_d2d_text_format - Configure proportionally spaced UI text.
 ** producer_d2d_color - Convert a packed application color into a brush color.
 ** See also: producer_d2d_win32.c, producer_primitives_win32.c, producer_text_win32.c.
 */
#pragma once

#define COBJMACROS
#include "ui/ui_window_win32.h"
#include <d2d1.h>
#include <dwrite.h>

#include "producer_paint.h"

typedef struct {
    const void* owner;
    u64 revision;
    ID2D1Bitmap* bitmap;
    u32 width, height;
} producer_texture_slot;

struct producer_painter {
    ui_window* window;
    ID2D1Factory* factory;
    IDWriteFactory* write;
    IDWriteTextFormat* normal;
    IDWriteTextFormat* centered;
    IDWriteTextFormat* live_numbers;
    ID2D1RenderTarget* target;
    ID2D1Bitmap* live_record;
    ID2D1SolidColorBrush* brush;
    producer_texture_slot textures[PRODUCER_VIDEO_LAYERS + 2];
    u32 next_texture, width, height;
};

bool producer_d2d_target(producer_painter* painter, u32 width, u32 height);
void producer_d2d_drop_target(producer_painter* painter);
bool producer_d2d_text_format(producer_painter* painter, IDWriteTextFormat** format, bool center);
D2D1_COLOR_F producer_d2d_color(u32 rgb);
