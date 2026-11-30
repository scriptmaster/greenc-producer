/*
 ** audio_wave_decode_win32.c - 5 functions.
 ** wave_open_pcm - Configure a local media source for 16-bit PCM.
 ** wave_interrupted - Check for a newer waveform request, shutdown, or export cancellation.
 ** wave_collect - Reduce one decoded PCM block to at most 512 visible peaks.
 ** audio_wave_read_pcm - Read PCM from a configured source reader with cancellation.
 ** audio_wave_decode - Compute the selected source waveform without audio files or a subprocess.
 ** See also: audio_wave_win32.h, audio_wave_worker_win32.c.
 */

#include "audio_wave_win32.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>


static bool wave_open_pcm(IMFSourceReader* reader, u32* channels, u32* rate) {
    const DWORD stream = MF_SOURCE_READER_FIRST_AUDIO_STREAM;
    IMFSourceReader_SetStreamSelection(reader, MF_SOURCE_READER_ALL_STREAMS, FALSE);
    if (FAILED(IMFSourceReader_SetStreamSelection(reader, stream, TRUE))) { return false; }

    IMFMediaType* type = NULL;
    if (FAILED(MFCreateMediaType(&type))) { return false; }

    HRESULT result = IMFMediaType_SetGUID(type, &MF_MT_MAJOR_TYPE, &MFMediaType_Audio);
    if (SUCCEEDED(result)) { result = IMFMediaType_SetGUID(type, &MF_MT_SUBTYPE, &MFAudioFormat_PCM); }
    if (SUCCEEDED(result)) { result = IMFMediaType_SetUINT32(type, &MF_MT_AUDIO_BITS_PER_SAMPLE, 16); }
    if (SUCCEEDED(result)) { result = IMFSourceReader_SetCurrentMediaType(reader, stream, NULL, type); }
    IMFMediaType_Release(type);
    if (FAILED(result) || FAILED(IMFSourceReader_GetCurrentMediaType(reader, stream, &type))) { return false; }

    UINT32 actual_channels = 0, actual_rate = 0, bits = 0;
    bool configured = SUCCEEDED(IMFMediaType_GetUINT32(type, &MF_MT_AUDIO_NUM_CHANNELS, &actual_channels)) &&
        SUCCEEDED(IMFMediaType_GetUINT32(type, &MF_MT_AUDIO_SAMPLES_PER_SECOND, &actual_rate)) &&
        SUCCEEDED(IMFMediaType_GetUINT32(type, &MF_MT_AUDIO_BITS_PER_SAMPLE, &bits));
    IMFMediaType_Release(type);
    *channels = actual_channels;
    *rate = actual_rate;
    return configured && bits == 16 && *channels > 0 && *channels <= 16 && *rate >= 8000 && *rate <= 192000;
}

static bool wave_interrupted(producer_wave* wave, u64 version, volatile LONG* stop) {
    if (stop && InterlockedCompareExchange(stop, 0, 0)) { return true; }
    if (!wave) { return false; }
    EnterCriticalSection(&wave->guard);
    bool interrupted = wave->stopping || wave->request != version;
    LeaveCriticalSection(&wave->guard);
    return interrupted;
}

static void wave_collect(IMFSample* sample, u16 peaks[PRODUCER_WAVE_BUCKETS], f64 time, f64 duration,
                         u32 channels, u32 rate, i16* preview, size_t preview_frames) {
    IMFMediaBuffer* buffer = NULL;
    if (FAILED(IMFSample_ConvertToContiguousBuffer(sample, &buffer))) { return; }

    BYTE* bytes = NULL;
    DWORD length = 0;
    if (SUCCEEDED(IMFMediaBuffer_Lock(buffer, &bytes, NULL, &length))) {
        const i16* pcm = (const i16*)bytes;
        size_t frames = length / sizeof(i16) / channels;
        size_t at = (size_t)fmax(0, round(time * rate));
        if (preview && at < preview_frames) {
            size_t copied = frames < preview_frames - at ? frames : preview_frames - at;
            memcpy(preview + at * channels, pcm, copied * channels * sizeof(i16));
        }
        f64 scale = PRODUCER_WAVE_BUCKETS / duration;
        for (size_t i = 0; peaks && i < frames; ++i) {
            f64 seconds = time + (f64)i / rate;
            size_t bucket = (size_t)fmax(0, fmin(PRODUCER_WAVE_BUCKETS - 1, seconds * scale));
            for (u32 channel = 0; channel < channels; ++channel) {
                i32 value = pcm[i * channels + channel];
                u16 magnitude = (u16)(value < 0 ? -value : value);
                if (magnitude > peaks[bucket]) { peaks[bucket] = magnitude; }
            }
        }
        IMFMediaBuffer_Unlock(buffer);
    }
    IMFMediaBuffer_Release(buffer);
}

bool audio_wave_read_pcm(IMFSourceReader* reader, producer_wave* wave, u64 version, u16 peaks[PRODUCER_WAVE_BUCKETS],
                         producer_pcm* preview, f64 duration, size_t limit, volatile LONG* stop) {
    u32 channels = preview->channels, rate = preview->rate;
    size_t frames = 0;
    i16* storage = NULL;
    if (ceil(duration * rate) * channels * sizeof(i16) <= limit) {
        frames = (size_t)ceil(duration * rate);
        storage = calloc(frames, channels * sizeof(i16));
    }
    bool ready = true;
    while (ready && (storage || peaks) && !wave_interrupted(wave, version, stop)) {
        IMFSample* sample = NULL;
        DWORD flags = 0;
        LONGLONG stamp = 0;
        HRESULT result = IMFSourceReader_ReadSample(reader, MF_SOURCE_READER_FIRST_AUDIO_STREAM, 0, NULL, &flags, &stamp, &sample);
        if (FAILED(result)) {
            ready = false;
            break;
        }
        if (sample) {
            wave_collect(sample, peaks, (f64)stamp / 10000000.0, duration, channels, rate, storage, frames);
            IMFSample_Release(sample);
        }
        if (flags & MF_SOURCE_READERF_ENDOFSTREAM) { break; }
    }
    if (ready && !wave_interrupted(wave, version, stop)) {
        preview->data = storage;
        preview->frames = storage ? frames : 0;
        return true;
    }
    free(storage);
    return false;
}

bool audio_wave_decode(producer_wave* wave, u64 version, const char* path, u16 peaks[PRODUCER_WAVE_BUCKETS],
                       producer_pcm* preview, f64* duration_out, size_t limit, volatile LONG* stop) {
    if (wave_interrupted(wave, version, stop)) { return false; }

    wchar_t wide[PRODUCER_PATH];
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, wide, PRODUCER_PATH)) { return false; }

    IMFSourceReader* reader = NULL;
    if (FAILED(MFCreateSourceReaderFromURL(wide, NULL, &reader))) { return false; }

    PROPVARIANT value = {0};
    HRESULT result = IMFSourceReader_GetPresentationAttribute(reader, MF_SOURCE_READER_MEDIASOURCE, &MF_PD_DURATION, &value);
    f64 duration = SUCCEEDED(result) && value.vt == VT_UI8 ? (f64)value.uhVal.QuadPart / 10000000.0 : 0;
    *duration_out = duration;
    PropVariantClear(&value);
    u32 channels = 0, rate = 0;
    bool ready = duration > 0 && wave_open_pcm(reader, &channels, &rate);
    producer_pcm pcm = {.channels = channels, .rate = rate};
    if (ready) { ready = audio_wave_read_pcm(reader, wave, version, peaks, &pcm, duration, limit, stop); }

    IMFSourceReader_Release(reader);
    if (ready && !wave_interrupted(wave, version, stop)) {
        *preview = pcm;
        return true;
    }

    free((void*)pcm.data);
    return false;
}
