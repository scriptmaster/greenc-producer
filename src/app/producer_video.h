/*
 ** producer_video.h - 11 functions.
 ** producer_video_create - Start a native frame-decoder worker.
 ** producer_video_destroy - Stop decoding and free its resident frame.
 ** producer_video_request - Send the newest time and source to the decoder.
 ** producer_video_request_trim - Request the included frame at a sample boundary.
 ** producer_video_paint_trim - Show the currently inspected sample boundary.
 ** producer_video_paint - Draw the latest matching frame into the workspace.
 ** producer_video_compose - Draw a frame positioned inside a canvas.
 ** producer_video_dimensions - Read the dimensions of the resident frame.
 ** producer_video_hold - Keep a recently shown picture during playback.
 ** producer_video_position - Read the timestamp of the resident playback frame.
 ** producer_video_size - Read the resident result and decoded duration.
 ** See also: video_win32.h, video_decode_win32.c, video_worker_win32.c.
 */
#pragma once

#include "producer.h"

typedef enum { FRAME_PLAYBACK, FRAME_TRIM_IN, FRAME_TRIM_OUT } producer_frame_edge;
typedef struct { f64 start, end; producer_frame_edge edge; } producer_frame_range;

producer_video* producer_video_create(void);
void producer_video_destroy(producer_video* video);
void producer_video_request(producer_video* video, const char* path, f64 seconds);
void producer_video_request_trim(producer_video* video, const char* path, producer_frame_range range);
void producer_video_paint_trim(producer_video* video, const char* path, producer_frame_range range,
                               producer_painter* target, producer_rect area);
bool producer_video_paint(producer_video* video, const char* path, producer_painter* target, producer_rect area,
                          bool cover);
bool producer_video_compose(producer_video* video, const char* path, f64 seconds,
                            producer_painter* target, producer_rect viewport, producer_transform transform, f64 opacity);
bool producer_video_dimensions(producer_video* video, u32* width, u32* height);
bool producer_video_hold(producer_video* video, const char* path, f64 start, f64 end,
                         producer_painter* target, producer_rect viewport, producer_transform transform, bool cover);
bool producer_video_position(producer_video* video, const char* path, f64* position);
size_t producer_video_size(producer_video* video, const char* path, f64* duration, u64* revision);
