/*
 ** project_sources.c - 5 functions.
 ** project_string - Decode text from a bounded Producer field.
 ** project_number - Read a finite number in the Producer time domain.
 ** project_boolean - Read a boolean or use the caller's default.
 ** project_source - Read a source, paused position, and saved range.
 ** project_read_sources - Extract source metadata and the selected layout.
 ** See also: project_fields.h, project.c.
 */

#include "project_fields.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void project_string(const data_json* json, size_t object, const char* key, char* value, size_t capacity) {
    char* decoded = data_json_string(json, data_json_field(json, object, key));
    if (decoded) {
        snprintf(value, capacity, "%s", decoded);
        free(decoded);
    }
}

f64 project_number(const data_json* json, size_t object, const char* key, f64 fallback) {
    size_t field = data_json_field(json, object, key);
    if (field == DATA_JSON_NONE || json->tokens[field].kind != DATA_JSON_NUMBER) { return fallback; }

    const data_json_token* token = &json->tokens[field];
    char* end = NULL;
    f64 number = strtod(json->text + token->start, &end);
    return end == json->text + token->end && isfinite(number) && fabs(number) <= 14400 ? number : fallback;
}

bool project_boolean(const data_json* json, size_t object, const char* key, bool fallback) {
    bool value = false;
    return data_json_bool(json, data_json_field(json, object, key), &value) ? value : fallback;
}

static bool project_source(producer_source* source, const data_json* json, size_t item, size_t cuts) {
    project_string(json, item, "id", source->id, sizeof(source->id));
    project_string(json, item, "file", source->file, sizeof(source->file));
    project_string(json, item, "title", source->title, sizeof(source->title));
    if (!source->id[0]) { return false; }

    size_t range = data_json_field(json, cuts, source->id);
    source->rendered = project_boolean(json, item, "rendered", false);
    source->paused = project_number(json, item, "pausedAt", project_number(json, item, "position", 0));
    source->start = fmax(0, project_number(json, range, "in", 0));
    source->end = fmax(source->start, project_number(json, range, "out", source->start));
    source->duration = fmax(source->end, project_number(json, item, "duration", 0));
    source->video = project_boolean(json, range, "video", true);
    source->audio = project_boolean(json, range, "audio", true);
    source->repeats = (u32)fmax(1, fmin(101, project_number(json, range, "loops", 1)));
    char mode[12] = {0};
    project_string(json, range, "mode", mode, sizeof(mode));
    source->loop = !strcmp(mode, "loop");
    return true;
}

bool project_read_sources(producer_project* project) {
    const data_json* json = &project->json;
    size_t list = data_json_field(json, 0, "sources");
    size_t cuts = data_json_field(json, 0, "cuts");
    char layout[12] = {0};
    project_string(json, 0, "layout", layout, sizeof(layout));
    project->sampling_layout = !strcmp(layout, "source") ? 1u : !strcmp(layout, "edit") ? 2u : 0u;
    if (list == DATA_JSON_NONE) { return true; }
    if (!data_json_array_count(json, list, &project->source_count) ||
        project->source_count > PRODUCER_MAX_ITEMS) { return false; }

    size_t item = list + 1;
    for (size_t index = 0; index < project->source_count; ++index) {
        if (!project_source(&project->sources[index], json, item, cuts)) { return false; }
        item = json->tokens[item].after;
    }

    return true;
}
