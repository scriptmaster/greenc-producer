/*
 ** project_write_library.c - 2 functions.
 ** Persist preview choices and retain exported files used as timeline sources.
 ** See also: project_write.c, render_status_win32.c.
 */
#include "project_write.h"
#include "producer_canvas.h"
#include <stdlib.h>

void project_write_canvas_list(project_writer* writer, const producer_project* project) {
    u32 mask = producer_canvas_mask(project);
    size_t primary = producer_canvas_index(producer_canvas_id(project));
    bool comma = (mask & ((u32)1 << primary)) != 0;
    project_append(writer, ",\n  \"canvasSizes\": [");
    if (comma) { project_append(writer, "\"%s\"", producer_canvases[primary].id); }
    for (size_t i = 0; i < PRODUCER_CANVAS_COUNT; ++i) {
        if (i == primary || !(mask & ((u32)1 << i))) { continue; }

        project_append(writer, "%s\"%s\"", comma ? ", " : "", producer_canvases[i].id);
        comma = true;
    }
    project_append(writer, "]");
}

void project_write_library(project_writer* writer, const producer_project* project) {
    const data_json* json = &project->json;
    size_t raw = data_json_field(json, 0, "sources"), saved = 0;
    data_json_array_count(json, raw, &saved);
    bool appended = false;
    for (size_t i = saved; i < project->source_count; ++i) {
        appended |= project->sources[i].rendered;
    }
    if (!appended || raw == DATA_JSON_NONE) {
        if (raw != DATA_JSON_NONE && !appended) {
            const data_json_token* token = &json->tokens[raw];
            project_append(writer, ",\n  \"sources\": %.*s", (i32)(token->end - token->start), json->text + token->start);
        }
        if (!appended) { return; }
    }
    project_append(writer, ",\n  \"sources\": [");
    if (saved && raw != DATA_JSON_NONE) {
        const data_json_token* token = &json->tokens[raw];
        project_append(writer, "%.*s", (i32)(token->end - token->start - 2), json->text + token->start + 1);
    }
    bool comma = saved > 0;
    for (size_t i = saved; i < project->source_count; ++i) {
        const producer_source* source = &project->sources[i];
        if (!source->rendered) { continue; }

        char* id = data_json_quote(source->id);
        char* file = data_json_quote(source->file);
        char* title = data_json_quote(source->title);
        if (!id || !file || !title) { writer->failed = true; }
        else {
            project_append(writer, "%s{\"id\":%s,\"file\":%s,\"title\":%s,\"duration\":%.9g,\"rendered\":true}",
                comma ? ", " : "", id, file, title, source->duration);
        }
        free(id); free(file); free(title);
        comma = true;
    }
    project_append(writer, "]");
}
