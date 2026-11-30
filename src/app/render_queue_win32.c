/*
 ** render_queue_win32.c - 5 functions.
 ** Snapshot projects and run two independent native render jobs.
 ** See also: render_win32.h, render_status_win32.c, producer_render_view.c.
 */
#include "render_win32.h"
#include "render_queue_win32.h"
#include "producer_transport.h"
#include "project_fields.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

producer_render_queue* producer_render_create(void) {
    return calloc(1, sizeof(producer_render_queue));
}

void producer_render_destroy(producer_render_queue* queue) {
    if (!queue) { return; }

    for (size_t i = 0; i < queue->count; ++i) { InterlockedExchange(&queue->jobs[i].stop, 1); }
    for (size_t i = 0; i < queue->count; ++i) {
        producer_render_job* job = &queue->jobs[i];
        if (job->thread) {
            WaitForSingleObject(job->thread, INFINITE);
            CloseHandle(job->thread);
        }
        free(job->snapshot);
    }
    producer_publish_destroy(queue->publish);
    free(queue);
}

bool producer_export_ready(const producer_app* app) {
    u32 open = producer_canvas_mask(&app->project);
    return app->project.end > 0 && app->project.end <= 14400 && app->preview_revision == app->revision &&
        (app->seen_canvases & open) == open;
}

static producer_app* render_snapshot(producer_app* app, size_t canvas, bool wav) {
    producer_app* copy = calloc(1, sizeof(*copy));
    if (!copy) { return NULL; }

    copy->project = app->project;
    copy->project.text = NULL;
    copy->project.json = (data_json){0};
    snprintf(copy->folder, sizeof(copy->folder), "%s", app->folder);
    if (!wav) {
        for (size_t i = 0; i < copy->project.clip_count; ++i) {
            copy->project.clips[i].transform = producer_canvas_transform(&app->project, &app->project.clips[i], canvas);
        }
    }
    return copy;
}

bool producer_render_enqueue(producer_app* app, bool wav) {
    if (!app->renders || !producer_export_ready(app)) {
        producer_status(app, "Preview every open canvas in Timeline before exporting.");
        return false;
    }
    producer_render_queue* queue = app->renders;
    u32 mask = producer_canvas_mask(&app->project);
    size_t begin = queue->count;
    FILETIME now;
    GetSystemTimeAsFileTime(&now);
    u64 stamp = ((u64)now.dwHighDateTime << 32) | now.dwLowDateTime;
    for (size_t i = 0; i < PRODUCER_CANVAS_COUNT; ++i) {
        if (!wav && !(mask & ((u32)1 << i))) { continue; }
        if (queue->count >= PRODUCER_RENDER_ROWS) { goto failed; }
        producer_render_job* job = &queue->jobs[queue->count];
        job->snapshot = render_snapshot(app, i, wav);
        if (!job->snapshot) { goto failed; }

        job->row = (producer_render_row){.state = RENDER_QUEUED, .wav = wav, .canvas = i,
            .source = DATA_JSON_NONE, .duration = app->project.end, .document = app->document_serial, .revision = app->revision};
        project_string(&app->project.json, 0, "title", job->row.title, sizeof(job->row.title));
        snprintf(job->row.file, sizeof(job->row.file), "producer-render-%llu-%zu-%s.%s",
            (unsigned long long)stamp, queue->count, wav ? "mix" : producer_canvases[i].id, wav ? "wav" : "mp4");
        ++queue->count;
        if (wav) { break; }
    }
    producer_change_tab(app, PRODUCER_RENDER);
    producer_status(app, wav ? "WAV mix queued." : "Open preview canvases queued.");
    producer_render_poll(app);
    return true;

failed:
    while (queue->count > begin) { free(queue->jobs[--queue->count].snapshot); }
    producer_status(app, "Could not queue this export batch. The queue may be full.");
    return false;
}
