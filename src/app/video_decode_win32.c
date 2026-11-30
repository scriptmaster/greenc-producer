/*
 ** video_decode_win32.c - 5 functions.
 ** video_type - Ask the Windows source reader for editable RGB pixels.
 ** video_decode_open - Open a persistent source reader for a local file.
 ** video_decode_close - Release the active reader and its work buffer.
 ** video_seek - Reposition the reader to an exact time in 100 ns units.
 ** video_decode_frame - Decode to a requested time using the current reader.
 ** See also: video_win32.h, video_frame_win32.c.
 */

#include "video_win32.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static bool video_type(producer_decoder* decoder) {
    IMFMediaType* type = NULL;
    HRESULT result = MFCreateMediaType(&type);
    if (FAILED(result)) { return false; }

    result = IMFMediaType_SetGUID(type, &MF_MT_MAJOR_TYPE, &MFMediaType_Video);
    if (SUCCEEDED(result)) { result = IMFMediaType_SetGUID(type, &MF_MT_SUBTYPE, &MFVideoFormat_RGB32); }
    if (SUCCEEDED(result)) {
        result = IMFSourceReader_SetCurrentMediaType(decoder->reader, MF_SOURCE_READER_FIRST_VIDEO_STREAM, NULL, type);
    }
    IMFMediaType_Release(type);

    if (FAILED(result) || FAILED(IMFSourceReader_GetCurrentMediaType(
            decoder->reader, MF_SOURCE_READER_FIRST_VIDEO_STREAM, &type))) { return false; }

    UINT64 dimensions = 0;
    result = IMFMediaType_GetUINT64(type, &MF_MT_FRAME_SIZE, &dimensions);
    UINT32 stride = 0;
    if (SUCCEEDED(IMFMediaType_GetUINT32(type, &MF_MT_DEFAULT_STRIDE, &stride))) { decoder->stride = (i32)stride; }
    IMFMediaType_Release(type);
    decoder->width = (u32)(dimensions >> 32);
    decoder->height = (u32)dimensions;
    return SUCCEEDED(result) && decoder->width > 0 && decoder->height > 0 &&
        decoder->width <= 4096 && decoder->height <= 4096;
}

bool video_decode_open(producer_decoder* decoder, const char* path) {
    wchar_t wide[PRODUCER_PATH];
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, wide, PRODUCER_PATH)) { return false; }

    IMFAttributes* options = NULL;
    HRESULT result = MFCreateAttributes(&options, 1);
    if (FAILED(result)) { return false; }

    result = IMFAttributes_SetUINT32(options, &MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE);
    if (SUCCEEDED(result)) { result = MFCreateSourceReaderFromURL(wide, options, &decoder->reader); }
    IMFAttributes_Release(options);
    if (FAILED(result)) { return false; }

    IMFSourceReader_SetStreamSelection(decoder->reader, MF_SOURCE_READER_ALL_STREAMS, FALSE);
    result = IMFSourceReader_SetStreamSelection(decoder->reader, MF_SOURCE_READER_FIRST_VIDEO_STREAM, TRUE);
    if (FAILED(result) || !video_type(decoder)) {
        video_decode_close(decoder);
        return false;
    }

    PROPVARIANT duration = {0};
    if (SUCCEEDED(IMFSourceReader_GetPresentationAttribute(decoder->reader,
            MF_SOURCE_READER_MEDIASOURCE, &MF_PD_DURATION, &duration)) && duration.vt == VT_UI8) {
        decoder->duration = (f64)duration.uhVal.QuadPart / 10000000.0;
    }
    PropVariantClear(&duration);
    strcpy(decoder->path, path);
    decoder->position = -1;
    return true;
}

void video_decode_close(producer_decoder* decoder) {
    if (decoder->reader) { IMFSourceReader_Release(decoder->reader); }
    free(decoder->pixels);
    *decoder = (producer_decoder){0};
}

bool video_seek(producer_decoder* decoder, f64 seconds) {
    PROPVARIANT position = {0};
    position.vt = VT_I8;
    position.hVal.QuadPart = (LONGLONG)(seconds * 10000000.0);
    return SUCCEEDED(IMFSourceReader_SetCurrentPosition(decoder->reader, &GUID_NULL, &position));
}

bool video_decode_frame(producer_decoder* decoder, f64 seconds) {
    seconds = fmax(0, seconds);
    if (decoder->duration > .05) { seconds = fmin(seconds, decoder->duration - .04); }
    if (decoder->needs_seek || decoder->position < 0 || seconds < decoder->position - .07 ||
            seconds > decoder->position + .42) {
        if (!video_seek(decoder, seconds)) { return false; }
        decoder->needs_seek = false;
    } else if (fabs(seconds - decoder->position) < .024 && decoder->pixels) {
        return true;
    }

    for (u32 i = 0; i < 480; ++i) {
        DWORD flags = 0;
        LONGLONG time = 0;
        IMFSample* sample = NULL;
        HRESULT result = IMFSourceReader_ReadSample(decoder->reader, MF_SOURCE_READER_FIRST_VIDEO_STREAM,
            0, NULL, &flags, &time, &sample);
        if (FAILED(result)) { return false; }

        if (sample) {
            f64 timestamp = (f64)time / 10000000.0;
            bool wanted = timestamp >= seconds - .025 || (flags & MF_SOURCE_READERF_ENDOFSTREAM);
            bool copied = wanted && video_store_sample(decoder, sample, time);
            IMFSample_Release(sample);
            if (copied) { return true; }
        }

        if (flags & MF_SOURCE_READERF_ENDOFSTREAM) { return false; }
    }

    return false;
}
