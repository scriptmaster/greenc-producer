/*
 ** producer_publish.h - 7 functions.
 ** Multi-destination publishing panel and account/job lifetime.
 ** See also: producer_publish_view.c, publish_jobs_win32.c.
 */
#pragma once
#include "producer_render.h"

typedef enum { PUBLISH_YOUTUBE, PUBLISH_TWITCH, PUBLISH_LINKEDIN, PUBLISH_INSTAGRAM, PUBLISH_SOUNDCLOUD,
    PUBLISH_COUNT } producer_site;
typedef struct producer_publish producer_publish;
extern const char* const producer_site_names[PUBLISH_COUNT];

void producer_publish_open(producer_app* app, size_t row);
void producer_publish_draw(producer_app* app);
bool producer_publish_input(producer_app* app, const ui_input* input);
void producer_publish_destroy(producer_publish* publish);
void producer_publish_account(producer_app* app, producer_site site);
void producer_publish_submit(producer_app* app, const producer_render_row* row, u32 destinations);
const char* producer_publish_status(producer_app* app, producer_site site, bool* connected);
