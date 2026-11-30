/*
 ** project_write.h - 5 functions.
 ** project_append - Grow an owned output buffer with formatted UTF-8.
 ** project_keep_fields - Append members that are outside the edit model.
 ** project_write_clips - Write the timeline with all extension fields intact.
 ** project_write_cuts - Write range changes and preserve cut metadata.
 ** producer_project_save - Save a complete JSON project atomically.
 ** See also: project_write.c, project_write_items.c, project.c.
 */
#pragma once

#include "producer.h"

typedef struct {
    char* bytes;
    size_t length, capacity;
    bool failed;
} project_writer;

void project_append(project_writer* writer, const char* format, ...);
void project_keep_fields(project_writer* writer, const data_json* json, size_t object,
                         const char* const* replaced, size_t count, bool* comma);
void project_write_transform(project_writer* writer, const producer_project* project, const producer_clip* clip, bool* comma);
void project_write_canvas_list(project_writer* writer, const producer_project* project);
void project_write_library(project_writer* writer, const producer_project* project);
void project_write_clips(project_writer* writer, const producer_project* project);
void project_write_cuts(project_writer* writer, const producer_project* project);
bool producer_project_save(const producer_project* project, const char* path, u32 layout);
