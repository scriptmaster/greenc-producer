/*
 ** live_art_win32.c - 3 functions.
 ** live_load_record - Decode the embedded platter once for each graphics device.
 ** live_platter - Rotate the antialiased sprite around the spindle.
 ** live_large_text - Draw large, high-contrast pad numerals.
 ** See also: live_private.h, producer_d2d_win32.c, assets/producer.rc.
 */

#include "live_private.h"
#include "producer_d2d_win32.h"
#include <math.h>
#include <wincodec.h>

static void live_load_record(producer_painter* painter) {
    HMODULE module = GetModuleHandleW(NULL);
    HRSRC resource = FindResourceW(module, MAKEINTRESOURCEW(201), MAKEINTRESOURCEW(10));
    if (!resource) { return; }

    HGLOBAL memory = LoadResource(module, resource);
    BYTE* data = memory ? LockResource(memory) : NULL;
    if (!data) { return; }

    HRESULT apartment = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    if (FAILED(apartment) && apartment != RPC_E_CHANGED_MODE) { return; }

    IWICImagingFactory* factory = NULL;
    IWICStream* stream = NULL;
    IWICBitmapDecoder* decoder = NULL;
    IWICBitmapFrameDecode* frame = NULL;
    IWICFormatConverter* converter = NULL;
    HRESULT result = CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER,
        &IID_IWICImagingFactory, (void**)&factory);
    if (SUCCEEDED(result)) { result = IWICImagingFactory_CreateStream(factory, &stream); }
    if (SUCCEEDED(result)) { result = IWICStream_InitializeFromMemory(stream, data, SizeofResource(module, resource)); }
    if (SUCCEEDED(result)) {
        result = IWICImagingFactory_CreateDecoderFromStream(factory, (IStream*)stream, NULL,
            WICDecodeMetadataCacheOnLoad, &decoder);
    }
    if (SUCCEEDED(result)) { result = IWICBitmapDecoder_GetFrame(decoder, 0, &frame); }
    if (SUCCEEDED(result)) { result = IWICImagingFactory_CreateFormatConverter(factory, &converter); }
    if (SUCCEEDED(result)) {
        result = IWICFormatConverter_Initialize(converter, (IWICBitmapSource*)frame, &GUID_WICPixelFormat32bppPBGRA,
            WICBitmapDitherTypeNone, NULL, 0, WICBitmapPaletteTypeCustom);
    }
    if (SUCCEEDED(result)) {
        ID2D1RenderTarget_CreateBitmapFromWicBitmap(painter->target, (IWICBitmapSource*)converter, NULL, &painter->live_record);
    }
    if (converter) { IWICFormatConverter_Release(converter); }
    if (frame) { IWICBitmapFrameDecode_Release(frame); }
    if (decoder) { IWICBitmapDecoder_Release(decoder); }
    if (stream) { IWICStream_Release(stream); }
    if (factory) { IWICImagingFactory_Release(factory); }
    if (SUCCEEDED(apartment)) { CoUninitialize(); }
}

void live_platter(producer_painter* painter, producer_rect area, f64 angle) {
    if (area.w < 1 || area.h < 1) { return; }
    if (!painter->live_record) { live_load_record(painter); }
    if (!painter->live_record) { return; }

    f32 radians = (f32)(angle * .017453292519943295), c = cosf(radians), s = sinf(radians);
    f32 x = (f32)area.x + (f32)area.w / 2, y = (f32)area.y + (f32)area.h / 2;
    D2D1_MATRIX_3X2_F old;
    D2D1_MATRIX_3X2_F spin = {._11 = c, ._12 = s, ._21 = -s, ._22 = c, ._31 = x - c * x + s * y,
        ._32 = y - s * x - c * y};
    D2D1_RECT_F bounds = {(f32)area.x, (f32)area.y, (f32)(area.x + area.w), (f32)(area.y + area.h)};
    ID2D1RenderTarget_GetTransform(painter->target, &old);
    ID2D1RenderTarget_SetTransform(painter->target, &spin);
    ID2D1RenderTarget_DrawBitmap(painter->target, painter->live_record, &bounds, 1, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, NULL);
    ID2D1RenderTarget_SetTransform(painter->target, &old);
}

void live_large_text(producer_painter* painter, producer_rect area, const char* text, u32 color) {
    if (area.w <= 0 || area.h <= 0 || !text[0]) { return; }
    if (!painter->live_numbers) {
        HRESULT result = IDWriteFactory_CreateTextFormat(painter->write, L"Segoe UI Variable", NULL, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 32, L"", &painter->live_numbers);
        if (FAILED(result)) { return; }

        IDWriteTextFormat_SetTextAlignment(painter->live_numbers, DWRITE_TEXT_ALIGNMENT_CENTER);
        IDWriteTextFormat_SetParagraphAlignment(painter->live_numbers, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        IDWriteTextFormat_SetWordWrapping(painter->live_numbers, DWRITE_WORD_WRAPPING_NO_WRAP);
    }
    wchar_t wide[32];
    i32 length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, wide, 32);
    if (length <= 1) { return; }

    D2D1_RECT_F bounds = {(f32)area.x, (f32)area.y, (f32)(area.x + area.w), (f32)(area.y + area.h)};
    const D2D1_COLOR_F tint = producer_d2d_color(color);
    ID2D1SolidColorBrush_SetColor(painter->brush, &tint);
    ID2D1RenderTarget_DrawText(painter->target, wide, (u32)(length - 1), painter->live_numbers, &bounds,
        (ID2D1Brush*)painter->brush, D2D1_DRAW_TEXT_OPTIONS_CLIP, DWRITE_MEASURING_MODE_NATURAL);
}
