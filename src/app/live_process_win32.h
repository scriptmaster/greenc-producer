/*
 ** live_process_win32.h - 2 functions.
 ** live_process_start - Launch one hidden media retrieval task.
 ** live_process_poll - Drain ready output and report completion.
 ** See also: live_process_win32.c, live_youtube_win32.c.
 */
#pragma once

#include "live_private.h"
#include <windows.h>

struct live_web {
    HANDLE reader, process, group;
    u64 deadline;
    size_t used;
    char output[32768];
    bool ok;
};

live_web* live_process_start(const wchar_t* const* arguments, size_t count, u64 timeout);
bool live_process_poll(live_web* job);
