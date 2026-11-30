/*
 ** producer_canvas_preview.c - 2 functions.
 ** Draw the open canvas grid and track decoded previews for export eligibility.
 ** See also: producer_monitor.c, producer_canvas_controls.c.
 */
#include "producer_view.h"
#include "producer_canvas.h"
#include <stdio.h>

static bool preview_canvas(producer_app* app, size_t format, producer_rect canvas,
                           const producer_clip* stack[PRODUCER_VIDEO_LAYERS], size_t count) {
    bool drawn = false;
    producer_fill(app, canvas, 0x090b0au);
    for (size_t i = count; i > 0; --i) {
        const producer_clip* clip = stack[i - 1];
        producer_video* video = i == 1 ? app->cut_video : app->lower_video[i - 2];
        char path[PRODUCER_PATH];
        if (producer_path(app->folder, app->project.sources[clip->source].file, path)) {
            drawn |= producer_video_compose(video, path, producer_layer_time(clip, app->playhead), app->painter, canvas,
                producer_canvas_transform(&app->project, clip, format), producer_layer_opacity(clip, app->playhead));
        }
    }
    if (!drawn && count && app->playing && !app->waiting_audio) {
        const producer_clip* clip = stack[count - 1];
        char path[PRODUCER_PATH];
        if (producer_path(app->folder, app->project.sources[clip->source].file, path)) {
            producer_transform transform = producer_canvas_transform(&app->project, clip, format);
            producer_video* layer = count == 1 ? app->cut_video : app->lower_video[count - 2];
            if (!producer_video_hold(layer, path, clip->start, clip->end, app->painter, canvas, transform, true)) {
                producer_video_hold(app->next_video, path, clip->start, clip->end, app->painter, canvas, transform, true);
            }
        }
    }
    producer_draw_titles(app, canvas);
    return drawn;
}

void producer_draw_canvases(producer_app* app) {
    if (app->preview_revision != app->revision) {
        app->seen_canvases = 0;
        app->preview_revision = app->revision;
    }
    const producer_clip* stack[PRODUCER_VIDEO_LAYERS];
    size_t count = producer_video_stack(app, app->playhead, stack);
    bool audio_only = !count && app->playing && app->playhead > 0;
    for (size_t i = 0; audio_only && i < app->project.clip_count; ++i) {
        audio_only = !app->project.clips[i].video || app->project.clips[i].source >= app->project.source_count;
    }
    for (size_t i = 0; i < PRODUCER_CANVAS_COUNT; ++i) {
        producer_rect cell = producer_preview_cell(app, i);
        if (cell.w < 32 || cell.h < 42) { continue; }
        producer_rect canvas = producer_canvas_fit(&producer_canvases[i], (producer_rect){cell.x, cell.y + 19, cell.w, cell.h - 19});
        if (preview_canvas(app, i, canvas, stack, count) || audio_only) { app->seen_canvases |= (u32)1 << i; }
        char name[64];
        snprintf(name, sizeof(name), "%s  %u × %u", producer_canvases[i].name,
            producer_canvases[i].width, producer_canvases[i].height);
        producer_text(app->painter, (producer_rect){cell.x + 4, cell.y, cell.w - 8, 18}, name, COLOR_MUTED, true);
    }
}
