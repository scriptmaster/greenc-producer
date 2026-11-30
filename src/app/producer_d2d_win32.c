/*
 ** producer_d2d_win32.c - 5 functions.
 ** producer_d2d_drop_target - Release textures and their render target together.
 ** producer_painter_create - Create factories and proportional UI text styles.
 ** producer_painter_destroy - Dispose the drawing backend in ownership order.
 ** producer_painter_begin - Update canvas size and begin the draw pass.
 ** producer_painter_end - Present the scene and recover if the device was lost.
 ** See also: producer_d2d_win32.h, producer_primitives_win32.c.
 */

#include "producer_d2d_win32.h"
#include <dwmapi.h>
#include <stdlib.h>

void producer_d2d_drop_target(producer_painter* painter) {
    if (painter->live_record) { ID2D1Bitmap_Release(painter->live_record); }
    painter->live_record = NULL;
    for (size_t i = 0; i < sizeof(painter->textures) / sizeof(painter->textures[0]); ++i) {
        if (painter->textures[i].bitmap) { ID2D1Bitmap_Release(painter->textures[i].bitmap); }
        painter->textures[i] = (producer_texture_slot){0};
    }
    if (painter->brush) { ID2D1SolidColorBrush_Release(painter->brush); }
    if (painter->target) { ID2D1RenderTarget_Release(painter->target); }
    painter->brush = NULL;
    painter->target = NULL;
}

producer_painter* producer_painter_create(ui_window* window) {
    producer_painter* painter = calloc(1, sizeof(*painter));
    if (!painter) { return NULL; }

    painter->window = window;
    if (window) {
        BOOL dark_caption = TRUE;
        DwmSetWindowAttribute(window->handle, 20, &dark_caption, sizeof(dark_caption));
        HINSTANCE module = GetModuleHandleW(NULL);
        HICON large = LoadImageW(module, MAKEINTRESOURCEW(101), IMAGE_ICON,
            GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_SHARED);
        HICON small = LoadImageW(module, MAKEINTRESOURCEW(101), IMAGE_ICON,
            GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED);
        if (large) { SendMessageW(window->handle, WM_SETICON, ICON_BIG, (LPARAM)large); }
        if (small) { SendMessageW(window->handle, WM_SETICON, ICON_SMALL, (LPARAM)small); }
    }
    static const GUID d2d_factory = {0x06152247, 0x6f50, 0x465a, {0x92, 0x45, 0x11, 0x8b, 0xfd, 0x3b, 0x60, 0x07}};
    static const GUID write_factory = {0xb859ee5a, 0xd838, 0x4b5b, {0xa2, 0xe8, 0x1a, 0xdc, 0x7d, 0x93, 0xdb, 0x48}};
    HRESULT result = D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &d2d_factory, NULL, (void**)&painter->factory);
    if (SUCCEEDED(result)) {
        result = DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, &write_factory, (IUnknown**)&painter->write);
    }
    if (FAILED(result) || !producer_d2d_text_format(painter, &painter->normal, false) ||
        !producer_d2d_text_format(painter, &painter->centered, true)) {
        producer_painter_destroy(painter);
        return NULL;
    }

    return painter;
}

void producer_painter_destroy(producer_painter* painter) {
    if (!painter) { return; }

    producer_d2d_drop_target(painter);
    if (painter->centered) { IDWriteTextFormat_Release(painter->centered); }
    if (painter->normal) { IDWriteTextFormat_Release(painter->normal); }
    if (painter->live_numbers) { IDWriteTextFormat_Release(painter->live_numbers); }
    if (painter->write) { IDWriteFactory_Release(painter->write); }
    if (painter->factory) { ID2D1Factory_Release(painter->factory); }
    free(painter);
}

bool producer_painter_begin(producer_painter* painter, u32 w, u32 h) {
    if (!w || !h || w > 16384 || h > 16384) { return false; }
    if (!painter->target && (!painter->window || !producer_d2d_target(painter, w, h))) { return false; }

    if (w != painter->width || h != painter->height) {
        D2D1_SIZE_U size = {w, h};
        if (!painter->window) { return false; }
        if (FAILED(ID2D1HwndRenderTarget_Resize((ID2D1HwndRenderTarget*)painter->target, &size))) {
            producer_d2d_drop_target(painter);
            if (!producer_d2d_target(painter, w, h)) { return false; }
        }
        painter->width = w;
        painter->height = h;
    }
    ID2D1RenderTarget_BeginDraw(painter->target);
    return true;
}

bool producer_painter_end(producer_painter* painter) {
    HRESULT result = ID2D1RenderTarget_EndDraw(painter->target, NULL, NULL);
    if (result == (HRESULT)D2DERR_RECREATE_TARGET) {
        producer_d2d_drop_target(painter);
        return true;
    }

    return SUCCEEDED(result);
}
