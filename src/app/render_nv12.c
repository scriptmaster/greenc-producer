/*
 ** render_nv12.c - 1 function.
 ** Convert an opaque BGRA frame into the Windows H.264 encoder's NV12 format.
 ** See also: render_picture_win32.c.
 */
#include "render_win32.h"

void producer_convert_nv12(const u8* source, u32 stride, u32 width, u32 height, u8* yuv) {
    u8* chroma = yuv + (size_t)width * height;
    for (u32 y = 0; y < height; y += 2) {
        const u8* top = source + (size_t)y * stride;
        const u8* bottom = top + stride;
        u8* luma = yuv + (size_t)y * width;
        for (u32 x = 0; x < width; x += 2) {
            const u8* pixels[] = {top + x * 4, top + (x + 1) * 4, bottom + x * 4, bottom + (x + 1) * 4};
            i32 r = 0, g = 0, b = 0;
            for (size_t i = 0; i < 4; ++i) {
                const u8* p = pixels[i];
                luma[(i / 2) * width + x + i % 2] = (u8)(((66 * p[2] + 129 * p[1] + 25 * p[0] + 128) >> 8) + 16);
                r += p[2];
                g += p[1];
                b += p[0];
            }
            chroma[x] = (u8)(((-38 * r - 74 * g + 112 * b + 512) >> 10) + 128);
            chroma[x + 1] = (u8)(((112 * r - 94 * g - 18 * b + 512) >> 10) + 128);
        }
        chroma += width;
    }
}
