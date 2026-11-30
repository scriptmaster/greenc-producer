/*
 ** producer_text_win32.c - 2 functions.
 ** producer_d2d_text_format - Create one cached font and alignment.
 ** producer_text - Draw a clipped, properly shaped UTF-8 label.
 ** See also: producer_d2d_win32.h, producer_paint.h.
 */

#include "producer_d2d_win32.h"
#include <wchar.h>

bool producer_d2d_text_format(producer_painter* painter, IDWriteTextFormat** format, bool center) {
    HRESULT result = IDWriteFactory_CreateTextFormat(painter->write, L"Segoe UI", NULL, DWRITE_FONT_WEIGHT_NORMAL,
        DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 12, L"", format);
    if (FAILED(result)) { return false; }

    IDWriteTextFormat_SetWordWrapping(*format, DWRITE_WORD_WRAPPING_NO_WRAP);
    IDWriteTextFormat_SetParagraphAlignment(*format, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    IDWriteTextFormat_SetTextAlignment(*format, center ? DWRITE_TEXT_ALIGNMENT_CENTER : DWRITE_TEXT_ALIGNMENT_LEADING);
    DWRITE_TRIMMING trim = {.granularity = DWRITE_TRIMMING_GRANULARITY_CHARACTER};
    IDWriteInlineObject* ellipsis = NULL;
    if (SUCCEEDED(IDWriteFactory_CreateEllipsisTrimmingSign(painter->write, *format, &ellipsis))) {
        IDWriteTextFormat_SetTrimming(*format, &trim, ellipsis);
        IDWriteInlineObject_Release(ellipsis);
    }

    return true;
}

void producer_text(producer_painter* painter, producer_rect area, const char* text, u32 color, bool center) {
    if (area.w <= 0 || area.h <= 0 || !text[0]) { return; }

    wchar_t wide[512];
    i32 length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, wide, 512);
    if (length <= 1) { return; }

    D2D1_RECT_F bounds = {(f32)area.x, (f32)area.y, (f32)(area.x + area.w), (f32)(area.y + area.h)};
    D2D1_COLOR_F ink = producer_d2d_color(color);
    ID2D1SolidColorBrush_SetColor(painter->brush, &ink);
    ID2D1RenderTarget_DrawText((ID2D1RenderTarget*)painter->target, wide, (u32)(length - 1),
        center ? painter->centered : painter->normal, &bounds, (ID2D1Brush*)painter->brush,
        D2D1_DRAW_TEXT_OPTIONS_CLIP, DWRITE_MEASURING_MODE_NATURAL);
}
