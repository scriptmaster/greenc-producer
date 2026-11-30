/*
 ** producer_canvas.c - 4 functions.
 ** producer_canvas_index - Find the native canvas preset.
 ** producer_canvas_mask - Return the currently open canvas resolutions.
 ** producer_canvas_fit - Center a preview at the target aspect ratio.
 ** producer_canvas_transform - Resolve saved placement for a specific resolution.
 ** See also: project_canvas.c, producer_monitor.c.
 */
#include "producer_canvas.h"
#include "project_fields.h"
#include <math.h>
#include <string.h>

const producer_canvas producer_canvases[PRODUCER_CANVAS_COUNT] = {
    {"hd","HD 720p",1280,720}, {"fullhd","Full HD",1920,1080}, {"dci2k","DCI 2K",2048,1080},
    {"qhd","QHD",2560,1440}, {"uhd","4K UHD",3840,2160}, {"dci4k","DCI 4K",4096,2160},
    {"shorts","YouTube Shorts",1080,1920}, {"reels","Instagram Reels",1080,1920},
    {"vertical4k","Vertical 4K",2160,3840}, {"square","Square",1080,1080},
    {"feed45","Feed 4:5",1080,1350}, {"feed34","Feed 3:4",1080,1440},
    {"classic","Classic 4:3",1440,1080}, {"wide","Scope",2048,858}
};

size_t producer_canvas_index(const char* id) {
    for (size_t i = 0; i < PRODUCER_CANVAS_COUNT; ++i) {
        if (!strcmp(id, producer_canvases[i].id)) { return i; }
    }
    return 1;
}

u32 producer_canvas_mask(const producer_project* project) {
    return project->canvas_mask ? project->canvas_mask : (u32)1 << producer_canvas_index(producer_canvas_id(project));
}

producer_rect producer_canvas_fit(const producer_canvas* format, producer_rect area) {
    f64 aspect = (f64)format->width / format->height;
    i32 w = (i32)fmax(0, fmin(area.w, round(area.h * aspect)));
    i32 h = (i32)fmax(0, fmin(area.h, round(w / aspect)));
    return (producer_rect){area.x + (area.w - w) / 2, area.y + (area.h - h) / 2, w, h};
}

producer_transform producer_canvas_transform(const producer_project* project, const producer_clip* clip, size_t format) {
    if (format == producer_canvas_index(producer_canvas_id(project)) && clip->transform.scale > 0) {
        return clip->transform;
    }
    const data_json* json = &project->json;
    size_t all = data_json_field(json, clip->original, "transforms");
    size_t canvas = data_json_field(json, all, producer_canvases[format].id);
    return (producer_transform){
        .x = fmax(-3, fmin(3, project_number(json, canvas, "x", 0))),
        .y = fmax(-3, fmin(3, project_number(json, canvas, "y", 0))),
        .scale = fmax(.1, fmin(3, project_number(json, canvas, "scale", 1)))
    };
}
