/*
 ** producer_sampling.c - 4 functions.
 ** sample_marker - Map a saved source range into the sampling strip.
 ** sample_toolbar - Draw the cue time and the positioned transport controls.
 ** sample_waveform - Draw antialiased strokes using the actual PCM envelope.
 ** producer_draw_sampling - Draw the source and sample views for this layout.
 ** See also: producer_view.h, producer_input.c.
 */

#include "producer_view.h"
#include "producer_wave.h"
#include "producer_transport.h"
#include "producer_name.h"
#include <math.h>
#include <stdio.h>

static void sample_marker(producer_app* app, f64 start, f64 end, f64 duration, bool current) {
    producer_rect area = app->geometry.range;
    i32 x = area.x + (i32)floor(fmin(duration, start) / duration * area.w);
    i32 right = area.x + (i32)ceil(fmin(duration, end) / duration * area.w);
    if (right <= x) { return; }

    producer_fill(app, (producer_rect){x, area.y + 1, right - x, area.h - 2}, current ? 0x3f2427u : 0x233b54u);
    if (current) {
        producer_fill(app, (producer_rect){x, area.y, 2, area.h}, 0xce555eu);
        producer_fill(app, (producer_rect){right - 2, area.y, 2, area.h}, 0xce555eu);
        for (i32 i = -3; i <= 3; i += 3) {
            producer_fill(app, (producer_rect){x - 2, area.y + area.h / 2 + i, 6, 1}, 0xff959bu);
            producer_fill(app, (producer_rect){right - 4, area.y + area.h / 2 + i, 6, 1}, 0xff959bu);
        }
    }
}

static void sample_toolbar(producer_app* app, const producer_clip* source, bool marked) {
    char value[48];
    producer_text(app->painter, producer_sample_control(app, 7, 16), "In", COLOR_INK, false);
    snprintf(value, sizeof(value), "%.2f", marked ? source->start : 0);
    producer_box(app, producer_sample_control(app, 21, 42), value, false);
    producer_text(app->painter, producer_sample_control(app, 69, 23), "Out", COLOR_INK, false);
    snprintf(value, sizeof(value), "%.2f", marked ? source->end : 0);
    producer_box(app, producer_sample_control(app, 91, 42), value, false);
    producer_box(app, producer_sample_control(app, 138, 42), "Video", source->video);
    producer_box(app, producer_sample_control(app, 184, 44), "Audio", source->audio);
    producer_box(app, producer_sample_control(app, 232, 32), "✂", !source->loop);
    producer_box(app, producer_sample_control(app, 268, 32), "⟳", source->loop);
    producer_name_draw(app);
    producer_box(app, app->geometry.add_sample, "+ Timeline", false);
}

static void sample_waveform(producer_app* app, const char* path, producer_rect range) {
    u16 peaks[PRODUCER_WAVE_BUCKETS];
    if (!producer_wave_read(app->waveform, path, peaks, NULL) || range.w <= 0) { return; }

    i32 middle = range.y + range.h / 2;
    producer_fill(app, (producer_rect){range.x, middle, range.w, 1}, 0x3b594bu);
    for (i32 x = 0; x < range.w; ++x) {
        size_t bucket = (size_t)x * PRODUCER_WAVE_BUCKETS / (size_t)range.w;
        i32 height = (i32)round((f64)peaks[bucket] / 32768 * (range.h / 2 - 1));
        if (height > 0) {
            producer_fill(app, (producer_rect){range.x + x, middle - height, 1, height * 2 + 1}, 0x83b89cu);
        }
    }
}

void producer_draw_sampling(producer_app* app) {
    if (app->source >= app->project.source_count) { return; }

    const producer_source* source = &app->project.sources[app->source];
    producer_clip sample = producer_sample_range(app);
    bool marked = producer_has_sample(app);
    char path[PRODUCER_PATH] = {0};
    producer_path(app->folder, source->file, path);
    producer_rect left = app->geometry.source_view, right = app->geometry.sample_view;
    if (app->sampling_layout != 2) {
        producer_text(app->painter, (producer_rect){left.x + 4, left.y - 27, 100, 25}, "SOURCE", COLOR_MUTED, false);
        producer_fill(app, left, COLOR_MONITOR);
        producer_video_paint(app->source_video, path, app->painter, left, false);
        producer_rect slider = app->geometry.source_slider;
        i32 y = slider.y;
        bool playing = app->playing && app->focus == PREVIEW_SOURCE;
        producer_box(app, (producer_rect){left.x + 5, y, 27, 24}, playing ? "Ⅱ" : "▶", playing);
        producer_fill(app, (producer_rect){slider.x, y + 11, slider.w, 4}, 0x404c44u);
        f64 progress = source->duration > 0 ? app->source_head / source->duration : 0;
        i32 thumb = (i32)round((slider.w - 8) * fmax(0, fmin(progress, 1)));
        producer_fill(app, (producer_rect){slider.x + thumb, y + 6, 8, 14}, COLOR_GOLD);
        char time[40];
        snprintf(time, sizeof(time), "%02u:%02u / %02u:%02u",
            (u32)app->source_head / 60, (u32)app->source_head % 60,
            (u32)source->duration / 60, (u32)source->duration % 60);
        producer_text(app->painter, (producer_rect){left.x + left.w - 86, y, 82, 24}, time, COLOR_INK, false);
    }

    if (app->sampling_layout == 1) { return; }

    producer_rect range = app->geometry.range;
    producer_text(app->painter, (producer_rect){right.x + 4, right.y - 27, 80, 25}, "SAMPLE", COLOR_MUTED, false);
    producer_box(app, (producer_rect){right.x + right.w - 103, right.y - 26, 53, 24}, "Before", false);
    producer_box(app, (producer_rect){right.x + right.w - 46, right.y - 26, 45, 24}, app->playing && app->focus == PREVIEW_CUT ? "Ⅱ" : "After",
        app->playing && app->focus == PREVIEW_CUT);
    producer_fill(app, right, COLOR_MONITOR);
    bool inspecting = app->trim_preview != DRAG_NONE && (!source->rendered || source->video);
    if (inspecting) {
        producer_frame_edge edge = app->trim_preview == DRAG_IN ? FRAME_TRIM_IN : FRAME_TRIM_OUT;
        producer_video_paint_trim(app->cut_video, path, (producer_frame_range){sample.start, sample.end, edge},
            app->painter, right);
    } else if (sample.video || !marked) {
        f64 frame = 0;
        if (producer_video_position(app->cut_video, path, &frame) && fabs(frame - app->cut_head) <= .16) {
            producer_video_paint(app->cut_video, path, app->painter, right, false);
        } else if (app->playing && app->focus == PREVIEW_CUT && !app->waiting_audio) {
            producer_transform fit = {.scale = 1};
            if (!producer_video_hold(app->cut_video, path, sample.start, sample.end, app->painter, right, fit, false)) {
                producer_video_hold(app->next_video, path, sample.start, sample.end, app->painter, right, fit, false);
            }
        }
    } else {
        producer_text(app->painter, right, "Audio only", COLOR_MUTED, true);
    }
    producer_fill(app, range, 0x182420u);
    if (source->duration > 0) {
        for (size_t i = 0; i < app->project.clip_count; ++i) {
            const producer_clip* clip = &app->project.clips[i];
            if (i != app->clip && clip->source == app->source) { sample_marker(app, clip->start, clip->end, source->duration, false); }
        }
        if (marked) { sample_marker(app, sample.start, sample.end, source->duration, true); }
    }
    sample_waveform(app, path, range);
    if (source->duration > 0) {
        f64 cue = inspecting && app->trim_preview == DRAG_OUT ? sample.end : app->cut_head;
        i32 head = range.x + (i32)round(fmax(0, fmin(1, cue / source->duration)) * (range.w - 1));
        producer_fill(app, (producer_rect){head, range.y, 1, 5}, COLOR_GOLD);
    }
    sample_toolbar(app, &sample, marked);
}
