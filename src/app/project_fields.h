/*
 ** project_fields.h - 5 functions.
 ** project_string - Copy a UTF-8 field into bounded project storage.
 ** project_number - Read a finite numeric field.
 ** project_boolean - Read an optional boolean field.
 ** project_read_sources - Extract source records and their last cut.
 ** project_read_sequence - Extract arranged clips and title geometry.
 ** See also: project.c, project_sources.c, project_sequence.c.
 */
#pragma once

#include "producer.h"

void project_string(const data_json* json, size_t object, const char* key, char* value, size_t capacity);
f64 project_number(const data_json* json, size_t object, const char* key, f64 fallback);
bool project_boolean(const data_json* json, size_t object, const char* key, bool fallback);
bool project_read_sources(producer_project* project);
void project_read_canvas(producer_project* project);
void project_read_transform(const producer_project* project, producer_clip* clip);
bool project_read_sequence(producer_project* project);
