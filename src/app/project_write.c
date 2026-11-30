/*
 ** project_write.c - 5 functions.
 ** project_append - Append formatted UTF-8 to an owned buffer.
 ** project_field_replaced - Decide whether the editor writes an object member.
 ** project_keep_fields - Copy untouched fields as their original JSON tokens.
 ** project_write_document - Build an arrangement-first Producer envelope.
 ** producer_project_save - Atomically save the new project copy.
 ** See also: project_write.h, project_write_items.c.
 */

#include "project_write.h"
#include "producer_score.h"
#include "sys/fs/write_atomic.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void project_append(project_writer* writer, const char* format, ...) {
    if (writer->failed) { return; }

    va_list args, copy;
    va_start(args, format);
    va_copy(copy, args);
    i32 count = vsnprintf(NULL, 0, format, copy);
    va_end(copy);
    if (count < 0 || (size_t)count > (SIZE_MAX - 1 - writer->length)) {
        writer->failed = true;
    } else {
        size_t required = writer->length + (size_t)count + 1;
        if (required > writer->capacity) {
            size_t capacity = writer->capacity <= SIZE_MAX / 2 ? writer->capacity * 2 : required;
            if (capacity < required) { capacity = required; }
            char* grown = realloc(writer->bytes, capacity);
            if (grown) {
                writer->bytes = grown;
                writer->capacity = capacity;
            } else {
                writer->failed = true;
            }
        }
        if (!writer->failed) {
            vsnprintf(writer->bytes + writer->length, required - writer->length, format, args);
            writer->length += (size_t)count;
        }
    }
    va_end(args);
}

static bool project_field_replaced(const data_json* json, size_t token, const char* const* replaced, size_t count) {
    char* key = data_json_string(json, token);
    if (!key) { return false; }

    bool found = false;
    for (size_t i = 0; i < count && !found; ++i) { found = strcmp(key, replaced[i]) == 0; }
    free(key);
    return found;
}

void project_keep_fields(project_writer* writer, const data_json* json, size_t object,
                         const char* const* replaced, size_t count, bool* comma) {
    if (object == DATA_JSON_NONE || object >= json->count || json->tokens[object].kind != DATA_JSON_OBJECT) { return; }

    size_t limit = json->tokens[object].after;
    for (size_t token = object + 1; token + 1 < limit; token = json->tokens[token + 1].after) {
        if (project_field_replaced(json, token, replaced, count)) { continue; }

        size_t start = json->tokens[token].start;
        size_t length = json->tokens[token + 1].end - start;
        project_append(writer, "%s%.*s", *comma ? ", " : "", (i32)length, json->text + start);
        *comma = true;
    }
}

static void project_write_document(project_writer* writer, const producer_project* project, u32 layout) {
    static const char* const replaced[] = {"clips", "cuts", "layout", "audioScore", "embeddedMedia", "canvasSizes", "sources"};
    const data_json* json = &project->json;
    project_append(writer, "{\n  ");
    bool comma = false;
    if (!project->text) {
        project_append(writer, "\"schemaVersion\": 1");
        comma = true;
    }
    project_keep_fields(writer, json, 0, replaced, sizeof(replaced) / sizeof(replaced[0]), &comma);
    project_append(writer, "%s\n  \"layout\": \"%s\",\n  \"clips\": ",
        comma ? "," : "", layout == 1 ? "source" : layout == 2 ? "edit" : "split");
    project_write_clips(writer, project);
    project_append(writer, ",\n  \"cuts\": ");
    project_write_cuts(writer, project);
    project_append(writer, ",\n  \"audioScore\": ");
    project_write_score(writer, &project->score);
    project_write_library(writer, project);
    project_write_canvas_list(writer, project);
    size_t embedded = data_json_field(json, 0, "embeddedMedia");
    if (embedded != DATA_JSON_NONE) {
        const data_json_token* token = &json->tokens[embedded];
        project_append(writer, ",\n  \"embeddedMedia\": %.*s", (i32)(token->end - token->start), json->text + token->start);
    }
    project_append(writer, "\n}\n");
}

bool producer_project_save(const producer_project* project, const char* path, u32 layout) {
    project_writer writer = {0};
    project_write_document(&writer, project, layout);
    bool saved = !writer.failed && sys_file_write_atomic(path, writer.bytes, writer.length);
    free(writer.bytes);
    return saved;
}
