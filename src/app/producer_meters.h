/*
 ** producer_meters.h - 1 function.
 ** producer_meters_poll - Sample CPU when due and return true only when the displayed readings refresh.
 ** See also: producer_meters_win32.c, producer_run.c, producer_view.c.
 */
#pragma once

#include "producer.h"

bool producer_meters_poll(producer_app* app, u64 now);
