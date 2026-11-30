/*
 ** review_checks.c - 5 functions.
 ** callback_thread - Run the native authorization callback on a test listener.
 ** check_callback - Confirm a complete loopback request and clean cancellation.
 ** check_voice_budget - Confirm excluded and silent notes do not consume synth voices.
 ** check_score_extensions - Keep unknown fields attached to their score, region, and note.
 ** review_audio_cancellation - Test cancellation after a decoded PCM block.
 ** review_checks - Run the targeted code review regressions.
 ** See also: publish_callback_win32.c, producer_synth.c, producer_checks.c.
 */
#include <winsock2.h>
#include "publish_win32.h"
#include "producer_audio.h"
#include "producer_synth.h"
#include "producer_score.h"
#include "project_write.h"
#include "audio_wave_win32.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>

void review_audio_cancellation(void);

typedef struct {
    UINT_PTR server;
    volatile LONG stop;
    bool success;
    char code[64];
} callback_test;

static DWORD WINAPI callback_thread(LPVOID context) {
    callback_test* test = context;
    test->success = publish_callback(test->server, "review-state", test->code, sizeof(test->code), &test->stop);
    return 0;
}

static void check_callback(bool complete) {
    WSADATA winsock;
    assert(WSAStartup(MAKEWORD(2, 2), &winsock) == 0);
    callback_test test = {0};
    u16 port = 0;
    test.server = publish_listen(0, &port);
    assert((SOCKET)test.server != INVALID_SOCKET);
    HANDLE worker = CreateThread(NULL, 0, callback_thread, &test, 0, NULL);
    assert(worker);

    SOCKET client = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    assert(client != INVALID_SOCKET);
    struct sockaddr_in address = {.sin_family = AF_INET, .sin_port = htons(port)};
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    assert(connect(client, (const struct sockaddr*)&address, sizeof(address)) == 0);
    if (complete) {
        const char request[] = "GET /callback?state=review-state&code=example HTTP/1.1\r\n\r\n";
        i32 length = (i32)(sizeof(request) - 1);
        assert(send(client, request, length, 0) == length);
    } else {
        Sleep(50);
        InterlockedExchange(&test.stop, 1);
    }
    assert(WaitForSingleObject(worker, 1500) == WAIT_OBJECT_0);
    assert(test.success == complete && (!complete || strcmp(test.code, "example") == 0));
    closesocket(client);
    closesocket((SOCKET)test.server);
    CloseHandle(worker);
    WSACleanup();
}

static void check_voice_budget(void) {
    producer_score* score = calloc(1, sizeof(*score));
    assert(score);
    score->bpm = 120;
    score->master = 1;
    score->region[0] = (producer_region){.start = 0, .end = 2, .low = 60, .high = 72,
        .instruments = {SCORE_PIANO}, .volume = 1};
    score->regions = 2;
    score->region[1] = score->region[0];
    score->region[1].volume = 0;
    score->notes = 97;
    score->note[96] = (producer_note){.length = 1, .key = 64, .velocity = 1};
    const producer_note silent_notes[] = {
        {.length = 1, .key = 40, .velocity = 1},
        {.length = 1, .key = 64, .velocity = 0},
        {.length = 1, .key = 64, .velocity = 1, .region = 1},
    };
    for (size_t scenario = 0; scenario < sizeof(silent_notes) / sizeof(*silent_notes); ++scenario) {
        for (size_t i = 0; i < 96; ++i) { score->note[i] = silent_notes[scenario]; }
        f32 samples[64] = {0};
        producer_synth_mix(score, .05, samples, 32);
        bool audible = false;
        for (size_t i = 0; i < 64; ++i) { audible |= samples[i] != 0; }
        assert(audible);
    }
    free(score);
}

static void check_score_extensions(const char* output) {
    char path[PRODUCER_PATH];
    i32 length = snprintf(path, sizeof(path), "%s.score.pjn", output);
    assert(length > 0 && (size_t)length < sizeof(path));
    FILE* fixture = fopen(path, "wb");
    assert(fixture);
    assert(fputs("{\"audioScore\":{\"bpm\":120,\"futureScore\":{\"enabled\":true},"
        "\"regions\":[{\"start\":0,\"end\":2,\"futureRegion\":[3,4]}],"
        "\"notes\":[{\"region\":0,\"key\":60,\"futureNote\":11},{\"region\":0,\"key\":64,\"futureNote\":22}]}}",
        fixture) >= 0);
    assert(fclose(fixture) == 0);

    producer_project* project = calloc(1, sizeof(*project));
    assert(project && producer_project_open(project, path));
    project->score.bpm = 132;
    producer_note first = project->score.note[0];
    project->score.note[0] = project->score.note[1];
    project->score.note[1] = first;
    assert(producer_score_duplicate(&project->score, 0, 0, 4));
    assert(producer_project_save(project, path, 0));
    assert(producer_project_open(project, path));
    assert(project->score.bpm == 132 && project->score.regions == 2 && project->score.notes == 4);
    const data_json* json = &project->json;
    size_t score = data_json_field(json, 0, "audioScore");
    assert(data_json_field(json, data_json_field(json, score, "futureScore"), "enabled") != DATA_JSON_NONE);
    for (size_t i = 0; i < 2; ++i) {
        size_t values = data_json_field(json, project->score.region[i].original, "futureRegion"), count = 0;
        assert(data_json_array_count(json, values, &count) && count == 2);
    }
    for (size_t i = 0; i < 4; ++i) {
        const producer_note* note = &project->score.note[i];
        size_t value = 0, field = data_json_field(json, note->original, "futureNote");
        assert(note->key == (i % 2 ? 60 : 64));
        assert(data_json_size(json, field, &value) && value == (i % 2 ? 11 : 22));
    }
    producer_project_close(project);
    free(project);
    assert(remove(path) == 0);
}

void review_checks(const char* media, const char* output) {
    check_callback(true);
    check_callback(false);
    check_voice_budget();
    check_score_extensions(output);
    volatile LONG stop = 1;
    producer_pcm pcm = {0};
    f64 duration = -1;
    assert(!audio_wave_decode(NULL, 0, media, NULL, &pcm, &duration, SIZE_MAX, &stop));
    assert(!pcm.data && duration == -1);
    review_audio_cancellation();
    puts("Callback, voice budget, score extension preservation, and cancelled audio decoding checks passed.");
}
