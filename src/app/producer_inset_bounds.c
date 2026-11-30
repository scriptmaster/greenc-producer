/*
 ** producer_inset_bounds.c - 1 function.
 ** producer_inset_bounds - Locate the scaled picture within the clipped canvas.
 ** See also: producer_monitor_edit.c, producer_texture_win32.c.
 */

#include "producer_canvas.h"
#include "producer_video.h"
#include <math.h>

producer_rect producer_inset_bounds(const producer_app* app, producer_rect canvas, const producer_transform* transform) {
    u32 width = 0, height = 0;
    f64 w = canvas.w, h = canvas.h;
    if (producer_video_dimensions(app->cut_video, &width, &height)) {
        f64 cover = fmax(w / width, h / height);
        w = width * cover;
        h = height * cover;
    }
    i32 scaled_w = (i32)round(w * transform->scale), scaled_h = (i32)round(h * transform->scale);
    i32 x = canvas.x + (i32)round((canvas.w - scaled_w) / 2.0 + transform->x * canvas.w);
    i32 y = canvas.y + (i32)round((canvas.h - scaled_h) / 2.0 + transform->y * canvas.h);

    return (producer_rect){x, y, scaled_w, scaled_h};
}
