/*
 ** render_status_win32.c - 5 functions.
 ** Advance workers and copy a stable snapshot of the render queue.
 ** See also: render_queue_win32.c, producer_render_view.c.
 */
#include "render_queue_win32.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static u64 duration_of(FILETIME value) {
    return ((u64)value.dwHighDateTime << 32) | value.dwLowDateTime;
}

size_t producer_render_add_source(producer_app* app, const char* name, bool wav, f64 duration) {
    for (size_t i = 0; i < app->project.source_count; ++i) {
        if (!strcmp(app->project.sources[i].file, name)) { return i; }
    }
    if (app->project.source_count == PRODUCER_MAX_ITEMS) { return DATA_JSON_NONE; }

    size_t index = app->project.source_count++;
    producer_source* source = &app->project.sources[index];
    *source = (producer_source){.video = !wav, .audio = true, .repeats = 1, .duration = duration, .rendered = true};
    snprintf(source->id, sizeof(source->id), "%.95s", name);
    snprintf(source->file, sizeof(source->file), "%s", name);
    snprintf(source->title, sizeof(source->title), "Export · %.130s", name + sizeof("producer-render-") - 1);
    app->dirty = true;
    return index;
}

void producer_render_library(producer_app* app) {
    char pattern[PRODUCER_PATH];
    if (!producer_path(app->folder, "producer-render-*", pattern)) { return; }
    WIN32_FIND_DATAA result;
    HANDLE files = FindFirstFileA(pattern, &result);
    if (files == INVALID_HANDLE_VALUE) { return; }

    do {
        const char* name = result.cFileName;
        size_t len = strlen(name);
        if (len < 4 || strstr(name, ".partial.") || (result.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) { continue; }
        bool wav = !_stricmp(name + len - 4, ".wav");
        if (wav || !_stricmp(name + len - 4, ".mp4")) { producer_render_add_source(app, name, wav, 0); }
    } while (FindNextFileA(files, &result));
    FindClose(files);
}

void producer_render_poll(producer_app* app) {
    producer_render_queue* queue = app->renders;
    if (!queue) { return; }
    u64 now = GetTickCount64();
    size_t running = 0;
    for (size_t i = 0; i < queue->count; ++i) {
        producer_render_job* job = &queue->jobs[i];
        if (!job->thread) { continue; }

        if (WaitForSingleObject(job->thread, 0) == WAIT_OBJECT_0) {
            CloseHandle(job->thread);
            job->thread = NULL;
            job->row.state = (producer_render_state)InterlockedCompareExchange(&job->state, 0, 0);
            job->row.elapsed = (f64)(now - job->started) / 1000;
            job->row.cpu = 0;
            free(job->snapshot);
            job->snapshot = NULL;
            if (job->row.state == RENDER_DONE) {
                job->row.source = producer_render_add_source(app, job->row.file, job->row.wav, job->row.duration);
            }
            if (job->row.state == RENDER_DONE) { job->row.progress = 1; }
            app->dirty = true;
            continue;
        }
        ++running;
        if (now - job->cpu_at >= 1000) {
            FILETIME creation, exit, kernel, user;
            if (GetThreadTimes(job->thread, &creation, &exit, &kernel, &user)) {
                u64 ticks = duration_of(kernel) + duration_of(user);
                job->row.cpu = (f64)(ticks - job->cpu_ticks) / ((now - job->cpu_at) * 100);
                job->cpu_ticks = ticks;
            }
            job->cpu_at = now;
        }
    }
    for (size_t i = 0; i < queue->count && running < 2; ++i) {
        producer_render_job* job = &queue->jobs[i];
        if (job->row.state != RENDER_QUEUED || job->thread) { continue; }
        job->cpu_at = job->started = now;
        job->row.state = RENDER_PREPARING;
        InterlockedExchange(&job->state, RENDER_PREPARING);
        job->thread = CreateThread(NULL, 0, producer_render_worker, job, 0, NULL);
        if (!job->thread) {
            job->row.state = RENDER_FAILED;
            snprintf(job->row.message, sizeof(job->row.message), "Could not start the render worker.");
        } else {
            ++running;
        }
        app->dirty = true;
    }
}

size_t producer_render_rows(producer_app* app, producer_render_row output[PRODUCER_RENDER_ROWS]) {
    if (!app->renders) { return 0; }
    size_t count = app->renders->count;
    for (size_t i = 0; i < count; ++i) {
        producer_render_job* job = &app->renders->jobs[i];
        if (!job->thread) {
            output[i] = job->row;
            continue;
        }
        output[i] = (producer_render_row){
            .state = (producer_render_state)InterlockedCompareExchange(&job->state, 0, 0),
            .wav = job->row.wav, .canvas = job->row.canvas, .cpu = job->row.cpu,
            .elapsed = (f64)(GetTickCount64() - job->started) / 1000,
            .progress = (f64)InterlockedCompareExchange(&job->progress, 0, 0) / 1000,
            .duration = job->row.duration
        };
        snprintf(output[i].file, sizeof(output[i].file), "%s", job->row.file);
    }
    return count;
}
