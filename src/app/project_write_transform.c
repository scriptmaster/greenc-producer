/*
 ** project_write_transform.c - 1 function.
 ** project_write_transform - Save edited placement and preserve other canvas data.
 ** See also: project_canvas.c, project_write_items.c.
 */

#include "producer_canvas.h"
#include "project_write.h"
#include <stdlib.h>

void project_write_transform(project_writer* writer, const producer_project* project, const producer_clip* clip,
                             bool* comma) {
    const data_json* json = &project->json;
    const char* id = producer_canvas_id(project);
    char* key = data_json_quote(id);
    if (!key) {
        writer->failed = true;
        return;
    }

    const char* const canvas_keys[] = {id};
    static const char* const transform_keys[] = {"x", "y", "scale"};
    size_t transforms = data_json_field(json, clip->original, "transforms");
    project_append(writer, "%s\"transforms\": {", *comma ? ", " : "");
    bool another_canvas = false, another_field = false;
    project_keep_fields(writer, json, transforms, canvas_keys, 1, &another_canvas);
    project_append(writer, "%s%s: {", another_canvas ? ", " : "", key);
    project_keep_fields(writer, json, data_json_field(json, transforms, id), transform_keys, 3, &another_field);
    project_append(writer, "%s\"x\": %.9g, \"y\": %.9g, \"scale\": %.9g}}", another_field ? ", " : "",
        clip->transform.x, clip->transform.y, clip->transform.scale);
    *comma = true;
    free(key);
}
