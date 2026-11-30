/*
 ** live_process_win32.c - 4 functions.
 ** live_command_arg - Append one argument with Windows command-line quoting.
 ** live_process_start - Launch the local media provider with a nonblocking output pipe.
 ** live_web_close - Cancel a pending job and release all of its handles.
 ** live_process_poll - Drain the small metadata response without blocking the editor.
 ** See also: live_process_win32.h, live_youtube_win32.c.
 */

#include "live_process_win32.h"
#include <stdlib.h>
#include <wchar.h>

static bool live_command_arg(wchar_t line[4096], size_t* size, const wchar_t* value) {
    size_t at = *size;
    if (at + wcslen(value) * 2 + 4 >= 4096) { return false; }

    if (at) { line[at++] = L' '; }
    line[at++] = L'"';
    size_t slashes = 0;
    for (; *value; ++value) {
        if (*value == L'\\') {
            ++slashes;
            continue;
        }
        size_t count = *value == L'"' ? slashes * 2 + 1 : slashes;
        for (size_t i = 0; i < count; ++i) { line[at++] = L'\\'; }
        slashes = 0;
        line[at++] = *value;
    }
    for (size_t i = 0; i < slashes * 2; ++i) { line[at++] = L'\\'; }
    line[at++] = L'"';
    line[at] = 0;
    *size = at;

    return true;
}

live_web* live_process_start(const wchar_t* const* arguments, size_t count, u64 timeout) {
    wchar_t tool[PRODUCER_PATH], command[4096];
    DWORD tool_size = SearchPathW(NULL, L"yt-dlp.exe", NULL, PRODUCER_PATH, tool, NULL);
    if (!tool_size || tool_size >= PRODUCER_PATH) { return NULL; }

    size_t written = 0;
    if (!live_command_arg(command, &written, tool)) { return NULL; }
    for (size_t i = 0; i < count; ++i) {
        if (!live_command_arg(command, &written, arguments[i])) { return NULL; }
    }
    live_web* job = calloc(1, sizeof(*job));
    if (!job) { return NULL; }

    SECURITY_ATTRIBUTES inherit = {sizeof(inherit), NULL, TRUE};
    HANDLE pipe = NULL, null_file = CreateFileW(L"NUL", GENERIC_READ | GENERIC_WRITE,
        FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    bool ready = null_file != INVALID_HANDLE_VALUE && CreatePipe(&job->reader, &pipe, &inherit, 0) &&
        SetHandleInformation(job->reader, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOW startup = {.cb = sizeof(startup), .dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW,
        .wShowWindow = SW_HIDE, .hStdInput = null_file, .hStdOutput = pipe, .hStdError = null_file};
    PROCESS_INFORMATION spawned = {0};
    job->group = CreateJobObjectW(NULL, NULL);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits = {0};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (job->group && !SetInformationJobObject(job->group, JobObjectExtendedLimitInformation, &limits, sizeof(limits))) {
        CloseHandle(job->group);
        job->group = NULL;
    }
    bool started = ready && CreateProcessW(tool, command, NULL, NULL, TRUE,
        CREATE_NO_WINDOW | CREATE_SUSPENDED, NULL, NULL, &startup, &spawned);
    if (pipe) { CloseHandle(pipe); }
    if (null_file != INVALID_HANDLE_VALUE) { CloseHandle(null_file); }
    if (!started) {
        live_web_close(job);
        return NULL;
    }
    job->process = spawned.hProcess;
    if (job->group) { AssignProcessToJobObject(job->group, spawned.hProcess); }
    DWORD resumed = ResumeThread(spawned.hThread);
    CloseHandle(spawned.hThread);
    if (resumed == (DWORD)-1) {
        live_web_close(job);
        return NULL;
    }
    job->deadline = ui_time_ms() + timeout;

    return job;
}

void live_web_close(live_web* job) {
    if (!job) { return; }

    if (job->process) {
        if (WaitForSingleObject(job->process, 0) == WAIT_TIMEOUT) { TerminateProcess(job->process, 1); }
        CloseHandle(job->process);
    }
    if (job->group) { CloseHandle(job->group); }
    if (job->reader) { CloseHandle(job->reader); }
    free(job);
}

bool live_process_poll(live_web* job) {
    DWORD waiting = 0;
    if (PeekNamedPipe(job->reader, NULL, 0, NULL, &waiting, NULL) && waiting) {
        DWORD read = 0;
        size_t space = sizeof(job->output) - job->used - 1;
        if (waiting > space) { return true; }
        if (ReadFile(job->reader, job->output + job->used, waiting, &read, NULL)) {
            job->used += read;
            job->output[job->used] = 0;
        }
    }
    if (WaitForSingleObject(job->process, 0) == WAIT_OBJECT_0) {
        // The writer may have closed just after the first peek.
        if (PeekNamedPipe(job->reader, NULL, 0, NULL, &waiting, NULL) && waiting) { return false; }

        DWORD code = 1;
        job->ok = GetExitCodeProcess(job->process, &code) && code == 0;
        return true;
    }

    return ui_time_ms() >= job->deadline;
}
