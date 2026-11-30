/*
 ** producer_primitives_win32.c - 4 functions.
 ** producer_d2d_color - Convert packed RGB to an opaque Direct2D color.
 ** producer_d2d_target - Open a hardware-preferred window drawing target.
 ** producer_shape - Fill a square or antialiased rounded rectangle.
 ** producer_dial - Paint circular track, indicator and center value.
 ** See also: producer_d2d_win32.h, producer_paint.h.
 */

#include "producer_d2d_win32.h"
#include <math.h>

D2D1_COLOR_F producer_d2d_color(u32 rgb) {
    return (D2D1_COLOR_F){.r = (f32)((rgb >> 16) & 255) / 255, .g = (f32)((rgb >> 8) & 255) / 255,
        .b = (f32)(rgb & 255) / 255, .a = 1};
}

bool producer_d2d_target(producer_painter* painter, u32 width, u32 height) {
    const D2D1_RENDER_TARGET_PROPERTIES properties = {.type = D2D1_RENDER_TARGET_TYPE_DEFAULT,
        .pixelFormat = {DXGI_FORMAT_UNKNOWN, D2D1_ALPHA_MODE_IGNORE}, .dpiX = 96, .dpiY = 96};
    const D2D1_HWND_RENDER_TARGET_PROPERTIES surface = {.hwnd = painter->window->handle, .pixelSize = {width, height}};
    ID2D1HwndRenderTarget* window_target = NULL;
    HRESULT result = ID2D1Factory_CreateHwndRenderTarget(painter->factory, &properties, &surface, &window_target);
    painter->target = (ID2D1RenderTarget*)window_target;
    if (SUCCEEDED(result)) {
        D2D1_COLOR_F color = producer_d2d_color(COLOR_INK);
        result = ID2D1RenderTarget_CreateSolidColorBrush((ID2D1RenderTarget*)painter->target, &color, NULL, &painter->brush);
    }
    if (FAILED(result)) {
        producer_d2d_drop_target(painter);
        return false;
    }

    ID2D1RenderTarget_SetAntialiasMode((ID2D1RenderTarget*)painter->target, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    ID2D1RenderTarget_SetTextAntialiasMode((ID2D1RenderTarget*)painter->target, D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
    painter->width = width;
    painter->height = height;
    return true;
}

void producer_shape(producer_painter* painter, producer_rect area, f32 radius, u32 color) {
    if (area.w <= 0 || area.h <= 0) { return; }

    D2D1_COLOR_F fill = producer_d2d_color(color);
    ID2D1SolidColorBrush_SetColor(painter->brush, &fill);
    D2D1_ROUNDED_RECT shape = {.rect = {(f32)area.x, (f32)area.y, (f32)(area.x + area.w), (f32)(area.y + area.h)},
        .radiusX = radius, .radiusY = radius};
    ID2D1RenderTarget* target = (ID2D1RenderTarget*)painter->target;
    if (radius > 0) {
        ID2D1RenderTarget_FillRoundedRectangle(target, &shape, (ID2D1Brush*)painter->brush);
    } else {
        ID2D1RenderTarget_FillRectangle(target, &shape.rect, (ID2D1Brush*)painter->brush);
    }
}

void producer_dial(producer_app* app, producer_rect area, f64 portion, const char* value) {
    i32 d = area.w < area.h ? area.w : area.h;
    producer_rect circle = {area.x + (area.w - d) / 2, area.y + (area.h - d) / 2, d, d};
    producer_shape(app->painter, circle, (f32)d / 2, 0x47554cu);
    producer_shape(app->painter, (producer_rect){circle.x + 2, circle.y + 2, d - 4, d - 4},
        (f32)(d - 4) / 2, 0x252f29u);
    f64 theta = (135 + 270 * fmax(0, fmin(1, portion))) * 3.141592653589793 / 180;
    i32 x = circle.x + d / 2 + (i32)round(cos(theta) * (d / 2 - 2));
    i32 y = circle.y + d / 2 + (i32)round(sin(theta) * (d / 2 - 2));
    producer_shape(app->painter, (producer_rect){x - 2, y - 2, 4, 4}, 2, COLOR_GOLD);
    producer_text(app->painter, area, value, COLOR_INK, true);
}
