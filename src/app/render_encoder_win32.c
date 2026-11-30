/*
 ** render_encoder_win32.c - 5 functions.
 ** Configure and feed the Windows H.264/AAC MP4 sink writer.
 ** See also: render_win32.h, render_work_win32.c.
 */
#include "render_win32.h"
#include <string.h>

#define MF_TRY(expr) do { if (SUCCEEDED(hr)) { hr = (expr); } } while (0)

static HRESULT encoder_video(producer_encoder* encoder, const producer_canvas* format) {
    IMFMediaType* output = NULL;
    IMFMediaType* input = NULL;
    HRESULT hr = MFCreateMediaType(&output);
    MF_TRY(IMFMediaType_SetGUID(output, &MF_MT_MAJOR_TYPE, &MFMediaType_Video));
    MF_TRY(IMFMediaType_SetGUID(output, &MF_MT_SUBTYPE, &MFVideoFormat_H264));
    MF_TRY(IMFMediaType_SetUINT64(output, &MF_MT_FRAME_SIZE, ((u64)format->width << 32) | format->height));
    MF_TRY(IMFMediaType_SetUINT64(output, &MF_MT_FRAME_RATE, ((u64)30 << 32) | 1));
    MF_TRY(IMFMediaType_SetUINT64(output, &MF_MT_PIXEL_ASPECT_RATIO, ((u64)1 << 32) | 1));
    MF_TRY(IMFMediaType_SetUINT32(output, &MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive));
    MF_TRY(IMFMediaType_SetUINT32(output, &MF_MT_AVG_BITRATE, format->width * format->height * 4));
    MF_TRY(IMFSinkWriter_AddStream(encoder->writer, output, &encoder->video));

    MF_TRY(MFCreateMediaType(&input));
    MF_TRY(IMFMediaType_CopyAllItems(output, (IMFAttributes*)input));
    MF_TRY(IMFMediaType_DeleteItem(input, &MF_MT_AVG_BITRATE));
    MF_TRY(IMFMediaType_SetGUID(input, &MF_MT_SUBTYPE, &MFVideoFormat_NV12));
    MF_TRY(IMFMediaType_SetUINT32(input, &MF_MT_DEFAULT_STRIDE, format->width));
    MF_TRY(IMFSinkWriter_SetInputMediaType(encoder->writer, encoder->video, input, NULL));
    if (input) { IMFMediaType_Release(input); }
    if (output) { IMFMediaType_Release(output); }
    return hr;
}

static HRESULT encoder_audio(producer_encoder* encoder) {
    IMFMediaType* output = NULL;
    IMFMediaType* input = NULL;
    HRESULT hr = MFCreateMediaType(&output);
    MF_TRY(IMFMediaType_SetGUID(output, &MF_MT_MAJOR_TYPE, &MFMediaType_Audio));
    MF_TRY(IMFMediaType_SetGUID(output, &MF_MT_SUBTYPE, &MFAudioFormat_AAC));
    MF_TRY(IMFMediaType_SetUINT32(output, &MF_MT_AUDIO_NUM_CHANNELS, 2));
    MF_TRY(IMFMediaType_SetUINT32(output, &MF_MT_AUDIO_SAMPLES_PER_SECOND, 48000));
    MF_TRY(IMFMediaType_SetUINT32(output, &MF_MT_AUDIO_BITS_PER_SAMPLE, 16));
    MF_TRY(IMFMediaType_SetUINT32(output, &MF_MT_AUDIO_AVG_BYTES_PER_SECOND, 24000));
    MF_TRY(IMFMediaType_SetUINT32(output, &MF_MT_AAC_PAYLOAD_TYPE, 0));
    MF_TRY(IMFSinkWriter_AddStream(encoder->writer, output, &encoder->audio));

    MF_TRY(MFCreateMediaType(&input));
    MF_TRY(IMFMediaType_SetGUID(input, &MF_MT_MAJOR_TYPE, &MFMediaType_Audio));
    MF_TRY(IMFMediaType_SetGUID(input, &MF_MT_SUBTYPE, &MFAudioFormat_PCM));
    MF_TRY(IMFMediaType_SetUINT32(input, &MF_MT_AUDIO_NUM_CHANNELS, 2));
    MF_TRY(IMFMediaType_SetUINT32(input, &MF_MT_AUDIO_SAMPLES_PER_SECOND, 48000));
    MF_TRY(IMFMediaType_SetUINT32(input, &MF_MT_AUDIO_BITS_PER_SAMPLE, 16));
    MF_TRY(IMFMediaType_SetUINT32(input, &MF_MT_AUDIO_BLOCK_ALIGNMENT, 4));
    MF_TRY(IMFMediaType_SetUINT32(input, &MF_MT_AUDIO_AVG_BYTES_PER_SECOND, 192000));
    MF_TRY(IMFSinkWriter_SetInputMediaType(encoder->writer, encoder->audio, input, NULL));
    if (input) { IMFMediaType_Release(input); }
    if (output) { IMFMediaType_Release(output); }
    return hr;
}

HRESULT producer_encoder_open(producer_encoder* encoder, const wchar_t* path, const producer_canvas* format) {
    IMFAttributes* options = NULL;
    HRESULT hr = MFCreateAttributes(&options, 2);
    MF_TRY(IMFAttributes_SetUINT32(options, &MF_SINK_WRITER_DISABLE_THROTTLING, TRUE));
    MF_TRY(MFCreateSinkWriterFromURL(path, NULL, options, &encoder->writer));
    MF_TRY(encoder_video(encoder, format));
    MF_TRY(encoder_audio(encoder));
    MF_TRY(IMFSinkWriter_BeginWriting(encoder->writer));
    if (options) { IMFAttributes_Release(options); }
    return hr;
}

HRESULT producer_encoder_sample(producer_encoder* encoder, DWORD track, const void* data, DWORD length,
                                LONGLONG start, LONGLONG duration) {
    IMFMediaBuffer* buffer = NULL;
    IMFSample* sample = NULL;
    BYTE* bytes = NULL;
    HRESULT hr = MFCreateMemoryBuffer(length, &buffer);
    MF_TRY(IMFMediaBuffer_Lock(buffer, &bytes, NULL, NULL));
    if (SUCCEEDED(hr)) {
        memcpy(bytes, data, length);
        hr = IMFMediaBuffer_Unlock(buffer);
    }
    MF_TRY(IMFMediaBuffer_SetCurrentLength(buffer, length));
    MF_TRY(MFCreateSample(&sample));
    MF_TRY(IMFSample_AddBuffer(sample, buffer));
    MF_TRY(IMFSample_SetSampleTime(sample, start));
    MF_TRY(IMFSample_SetSampleDuration(sample, duration));
    MF_TRY(IMFSinkWriter_WriteSample(encoder->writer, track, sample));
    if (sample) { IMFSample_Release(sample); }
    if (buffer) { IMFMediaBuffer_Release(buffer); }
    return hr;
}

HRESULT producer_encoder_finish(producer_encoder* encoder) {
    if (!encoder->writer) { return E_POINTER; }
    HRESULT hr = IMFSinkWriter_Finalize(encoder->writer);
    IMFSinkWriter_Release(encoder->writer);
    encoder->writer = NULL;
    return hr;
}
