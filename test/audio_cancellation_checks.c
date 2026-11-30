/*
 ** audio_cancellation_checks.c - 2 functions.
 ** read_sample - Return one PCM block and cancel when the decoder requests more.
 ** review_audio_cancellation - Verify that cancellation drops partial decoded audio.
 ** See also: audio_wave_decode_win32.c, review_checks.c.
 */
#include "audio_wave_win32.h"
#include <assert.h>

typedef struct {
    IMFSourceReader reader;
    IMFSample* sample;
    volatile LONG stop;
    u32 reads;
} cancellation_reader;

static HRESULT STDMETHODCALLTYPE read_sample(IMFSourceReader* reader, DWORD stream, DWORD control,
                                        DWORD* actual, DWORD* flags, LONGLONG* timestamp, IMFSample** sample) {
    cancellation_reader* fixture = (cancellation_reader*)reader;
    assert(stream == (DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM && !control && !actual);
    ++fixture->reads;
    *flags = 0;
    *timestamp = 0;
    *sample = NULL;
    if (fixture->reads == 1) {
        IMFSample_AddRef(fixture->sample);
        *sample = fixture->sample;
    } else if (fixture->reads == 2) {
        InterlockedExchange(&fixture->stop, 1);
    } else {
        *flags = MF_SOURCE_READERF_ENDOFSTREAM;
    }

    return S_OK;
}

void review_audio_cancellation(void) {
    static IMFSourceReaderVtbl reader_methods = {.ReadSample = read_sample};
    cancellation_reader fixture = {.reader = {.lpVtbl = &reader_methods}};
    assert(SUCCEEDED(CoInitializeEx(NULL, COINIT_MULTITHREADED)));
    assert(SUCCEEDED(MFStartup(MF_VERSION, MFSTARTUP_FULL)));
    assert(SUCCEEDED(MFCreateSample(&fixture.sample)));
    IMFMediaBuffer* buffer = NULL;
    assert(SUCCEEDED(MFCreateMemoryBuffer(sizeof(i16), &buffer)));
    BYTE* bytes = NULL;
    assert(SUCCEEDED(IMFMediaBuffer_Lock(buffer, &bytes, NULL, NULL)));
    bytes[0] = 0x00;
    bytes[1] = 0x20;
    assert(SUCCEEDED(IMFMediaBuffer_Unlock(buffer)));
    assert(SUCCEEDED(IMFMediaBuffer_SetCurrentLength(buffer, sizeof(i16))));
    assert(SUCCEEDED(IMFSample_AddBuffer(fixture.sample, buffer)));
    IMFMediaBuffer_Release(buffer);

    producer_pcm pcm = {.rate = 48000, .channels = 1};
    u16 peaks[PRODUCER_WAVE_BUCKETS] = {0};
    assert(!audio_wave_read_pcm(&fixture.reader, NULL, 0, peaks, &pcm, 1, SIZE_MAX, &fixture.stop));
    assert(fixture.reads == 2 && peaks[0] == 8192 && !pcm.data && !pcm.frames);
    IMFSample_Release(fixture.sample);
    MFShutdown();
    CoUninitialize();
}
