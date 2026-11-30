/*
 ** producer_paint.h - 10 functions.
 ** producer_painter_create - Set up native Direct2D and DirectWrite for the GreenC window.
 ** producer_painter_destroy - Release the renderer and its window-bound resources.
 ** producer_painter_begin - Resize the drawing target and begin a frame.
 ** producer_painter_end - Present the frame and recover a lost drawing target.
 ** producer_text - Clip and paint antialiased text.
 ** producer_texture - Draw a decoded image using a reusable GPU resource.
 ** producer_shape - Fill an antialiased rounded rectangle.
 ** producer_dial - Draw an antialiased dial and display its value.
 ** producer_fill - Fill a clipped rectangle.
 ** producer_box - Draw the v2-style border, background and label.
 ** See also: producer_paint_win32.c, producer_controls.c.
 */
#pragma once

#include "producer.h"

#define COLOR_BG 0x151817u
#define COLOR_CHROME 0x1a201du
#define COLOR_PANEL 0x1d2220u
#define COLOR_BUTTON 0x282f2bu
#define COLOR_BORDER 0x404c44u
#define COLOR_INK 0xe7efeau
#define COLOR_MUTED 0xa4b1a9u
#define COLOR_GOLD 0xf1ce72u
#define COLOR_SELECTED 0x534521u
#define COLOR_MONITOR 0x101311u

producer_painter* producer_painter_create(ui_window* window);
void producer_painter_destroy(producer_painter* painter);
bool producer_painter_begin(producer_painter* painter, u32 w, u32 h);
bool producer_painter_end(producer_painter* painter);
void producer_text(producer_painter* painter, producer_rect area, const char* text, u32 color, bool center);
void producer_texture(producer_painter* painter, const u32* pixels, u32 width, u32 height,
                      const void* owner, u64 revision, producer_rect area, bool cover);
void producer_texture_compose(producer_painter* painter, const u32* pixels, u32 width, u32 height,
                              const void* owner, u64 revision, producer_rect area,
                              producer_transform transform, f64 opacity, bool cover);
void producer_shape(producer_painter* painter, producer_rect area, f32 radius, u32 color);
void producer_dial(producer_app* app, producer_rect area, f64 portion, const char* value);
void producer_fill(producer_app* app, producer_rect area, u32 color);
void producer_box(producer_app* app, producer_rect area, const char* text, bool selected);
