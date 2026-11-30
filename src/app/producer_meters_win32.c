/*
 ** producer_meters_win32.c - 4 functions.
 ** cpu_ticks - Convert a Windows CPU time counter to a 64-bit value.
 ** sample_cpu - Accumulate CPU activity from the latest interval.
 ** publish_cpu - Publish a time-weighted CPU average and clear the interval.
 ** producer_meters_poll - Sample CPU each second and refresh the display every two seconds.
 ** See also: producer_meters.h, producer_run.c.
 */

#include "producer_meters.h"
#include "producer_video.h"
#include "producer_wave.h"
#include <math.h>
#include <stdio.h>
#include <windows.h>

static u64 cpu_ticks(FILETIME time) {
    return ((u64)time.dwHighDateTime << 32) | time.dwLowDateTime;
}

static void sample_cpu(producer_meters* meters) {
    FILETIME idle_time, kernel_time, user_time;
    if (!GetSystemTimes(&idle_time, &kernel_time, &user_time)) {
        meters->cpu_baseline = false;
        return;
    }

    u64 idle = cpu_ticks(idle_time), kernel = cpu_ticks(kernel_time), user = cpu_ticks(user_time);
    if (meters->cpu_baseline && idle >= meters->idle_time &&
        kernel >= meters->kernel_time && user >= meters->user_time) {
        u64 idle_delta = idle - meters->idle_time;
        u64 total_delta = (kernel - meters->kernel_time) + (user - meters->user_time);
        if (total_delta && idle_delta <= total_delta) {
            // Windows includes idle time in the kernel counter.
            meters->busy_ticks += total_delta - idle_delta;
            meters->total_ticks += total_delta;
        }
    }

    meters->idle_time = idle;
    meters->kernel_time = kernel;
    meters->user_time = user;
    meters->cpu_baseline = true;
}

static void publish_cpu(producer_meters* meters) {
    meters->cpu = (producer_meter_reading){.label = "CPU --"};
    if (meters->total_ticks) {
        meters->cpu.fill = (f64)meters->busy_ticks / (f64)meters->total_ticks;
        snprintf(meters->cpu.label, sizeof(meters->cpu.label), "CPU %.0f%%", meters->cpu.fill * 100);
    }

    meters->busy_ticks = 0;
    meters->total_ticks = 0;
}

bool producer_meters_poll(producer_app* app, u64 now) {
    producer_meters* meters = &app->meters;
    if (!meters->next_display) {
        meters->next_cpu_poll = now;
        meters->next_display = now;
    }

    // Seed a new interval after a long pause instead of including the idle gap.
    if (now >= meters->next_cpu_poll) {
        u64 delay = now - meters->next_cpu_poll;
        if (delay >= 1000) {
            meters->cpu_baseline = false;
            meters->busy_ticks = 0;
            meters->total_ticks = 0;
            meters->next_display = now;
            delay = 0;
        }

        meters->next_cpu_poll = now + 1000 - delay;
        sample_cpu(meters);
    }
    if (now < meters->next_display) { return false; }

    meters->next_display = now + 2000 - (now - meters->next_display) % 2000;
    publish_cpu(meters);
    MEMORYSTATUSEX memory = {.dwLength = sizeof(memory)};
    meters->ram = (producer_meter_reading){.label = "RAM --"};
    if (GlobalMemoryStatusEx(&memory) && memory.ullTotalPhys) {
        f64 gb = (f64)memory.ullAvailPhys / 1000000000;
        if (gb < 1) {
            snprintf(meters->ram.label, sizeof(meters->ram.label), "RAM %.0f MB", gb * 1000);
        } else {
            snprintf(meters->ram.label, sizeof(meters->ram.label), "RAM %.0f GB", gb);
        }
        meters->ram.fill = (f64)memory.ullAvailPhys / (f64)memory.ullTotalPhys;
    }

    size_t buffer_bytes = producer_video_size(app->source_video, NULL, NULL, NULL) +
        producer_video_size(app->cut_video, NULL, NULL, NULL) +
        producer_video_size(app->next_video, NULL, NULL, NULL) + producer_wave_bytes(app->waveform);
    for (size_t i = 0; i < PRODUCER_VIDEO_LAYERS - 1; ++i) {
        buffer_bytes += producer_video_size(app->lower_video[i], NULL, NULL, NULL);
    }
    f64 mb = (f64)buffer_bytes / 1000000;
    f64 shown_mb = mb < 1 ? round(mb * 10) / 10 : round(mb * 2) / 2;
    snprintf(meters->buffer.label, sizeof(meters->buffer.label), "Buffer %.1f MB", shown_mb);
    meters->buffer.fill = mb / 49;
    return true;
}
