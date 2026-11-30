/*
 ** project_canvas.c - 4 functions.
 ** producer_canvas_id - Use the project's selected canvas or the landscape default.
 ** producer_canvas_rect - Fit that canvas inside the native monitor.
 ** project_read_canvas - Resolve the primary or first enabled canvas ID.
 ** project_read_transform - Read the placement saved for this canvas.
 ** See also: producer_canvas.h, project_sequence.c, project_write_items.c.
 */

#include "producer_canvas.h"
#include "project_fields.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char* producer_canvas_id(const producer_project* project) {
    return project->canvas[0] ? project->canvas : "fullhd";
}

producer_rect producer_canvas_rect(const producer_project* project, producer_rect area) {
    return producer_canvas_fit(&producer_canvases[producer_canvas_index(producer_canvas_id(project))], area);
}

void project_read_canvas(producer_project* project) {
    const data_json* json = &project->json;
    char primary[24] = {0};
    project_string(json, 0, "primaryCanvas", primary, sizeof(primary));
    size_t list = data_json_field(json, 0, "canvasSizes"), count = 0;
    if (data_json_array_count(json, list, &count)) {
        for (size_t token = list + 1; token < json->tokens[list].after; token = json->tokens[token].after) {
            char* id = data_json_string(json, token);
            if (!id) { continue; }

            size_t format = producer_canvas_index(id);
            if (!strcmp(id, producer_canvases[format].id)) {
                project->canvas_mask |= (u32)1 << format;
                if (!project->canvas[0]) { snprintf(project->canvas, sizeof(project->canvas), "%s", id); }
            }
            free(id);
        }
    }
    if (primary[0] && !strcmp(primary, producer_canvases[producer_canvas_index(primary)].id)) {
        snprintf(project->canvas, sizeof(project->canvas), "%s", primary);
    }
}

void project_read_transform(const producer_project* project, producer_clip* clip) {
    clip->transform = producer_canvas_transform(project, clip, producer_canvas_index(producer_canvas_id(project)));
}
