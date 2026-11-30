#pragma once
#include "render_win32.h"
#include "producer_publish.h"

struct producer_render_queue {
    producer_render_job jobs[PRODUCER_RENDER_ROWS];
    size_t count;
    producer_publish* publish;
    size_t upload_row;
    u32 destinations;
    bool upload_open;
    size_t first_row;
};
