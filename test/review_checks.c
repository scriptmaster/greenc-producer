/*
 ** review_checks.c - 4 functions.
 ** callback_thread - Run the native authorization callback on a test listener.
 ** check_callback - Confirm a complete loopback request and clean cancellation.
 ** check_voice_budget - Confirm excluded notes do not consume synth voices.
 ** review_checks - Run the targeted code review regressions.
 ** See also: publish_callback_win32.c, producer_synth.c, producer_checks.c.
 */
#include <winsock2.h>
#include "publish_win32.h"
#include "producer_audio.h"
#include "producer_synth.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>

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
    score->regions = 1;
    score->region[0] = (producer_region){.start = 0, .end = 2, .low = 60, .high = 72,
        .instruments = {SCORE_PIANO}, .volume = 1};
    score->notes = 97;
    for (size_t i = 0; i < 97; ++i) {
        score->note[i] = (producer_note){.beat = 0, .length = 1, .key = i == 96 ? 64 : 40, .velocity = 1};
    }
    f32 samples[64] = {0};
    producer_synth_mix(score, .05, samples, 32);
    bool audible = false;
    for (size_t i = 0; i < 64; ++i) { audible |= samples[i] != 0; }
    assert(audible);
    free(score);
}

void review_checks(void) {
    check_callback(true);
    check_callback(false);
    check_voice_budget();
    puts("Loopback callback completion and cancellation, and the synth voice budget passed.");
}
