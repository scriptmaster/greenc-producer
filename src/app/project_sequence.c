/*
 ** project_sequence.c - 5 functions.
 ** producer_clip_length - Calculate the arranged length of a timeline clip.
 ** project_source_index - Match a clip to its original source.
 ** project_clip - Load source markers, arrangement positions and mix properties.
 ** project_title - Load the visible part of a saved text overlay.
 ** project_read_sequence - Extract the timeline bounds and its layers.
 ** See also: project_fields.h, producer.h.
 */

#include "project_fields.h"
#include <math.h>
#include <string.h>

f64 producer_clip_length(const producer_clip* clip) {
    return (clip->end - clip->start) * (clip->loop ? clip->repeats : 1u);
}

static size_t project_source_index(const producer_project* project, const char* id, const char* file) {
    for (size_t i = 0; i < project->source_count; ++i) {
        if ((id[0] && !strcmp(id, project->sources[i].id)) ||
            (file[0] && !strcmp(file, project->sources[i].file))) { return i; }
    }

    return DATA_JSON_NONE;
}

static void project_clip(producer_project* project, producer_clip* clip, size_t item) {
    const data_json* json = &project->json;
    char id[96] = {0}, file[PRODUCER_PATH] = {0}, mode[12] = {0};
    project_string(json, item, "sourceId", id, sizeof(id));
    project_string(json, item, "file", file, sizeof(file));
    project_string(json, item, "mode", mode, sizeof(mode));
    project_string(json, item, "id", clip->id, sizeof(clip->id));
    project_string(json, item, "name", clip->name, sizeof(clip->name));
    clip->original = item;
    project_read_transform(project, clip);
    clip->source = project_source_index(project, id, file);
    clip->start = fmax(0, project_number(json, item, "in", 0));
    clip->end = fmax(clip->start, project_number(json, item, "out", clip->start));
    clip->at = fmax(0, project_number(json, item, "at", 0));
    clip->lane = (u32)fmax(0, fmin(7, project_number(json, item, "lane", 0)));
    clip->repeats = (u32)fmax(1, fmin(101, project_number(json, item, "loops", 1)));
    clip->loop = !strcmp(mode, "loop");
    clip->audio = project_boolean(json, item, "audio", true);
    clip->video = project_boolean(json, item, "video", true);
    clip->music = project_boolean(json, item, "music", false);
    clip->gain = project_number(json, item, "gain", 1);
    clip->fade_in = project_number(json, item, "fadeIn", project_number(json, item, "fade", 0));
    clip->fade_out = project_number(json, item, "fadeOut", project_number(json, item, "fade", 0));
    project->end = fmax(project->end, clip->at + producer_clip_length(clip));
    if (clip->source < project->source_count) {
        producer_source* source = &project->sources[clip->source];
        source->duration = fmax(source->duration, clip->end);
    }
}

static void project_title(producer_project* project, producer_title* title, size_t item) {
    const data_json* json = &project->json;
    size_t style = data_json_field(json, item, "style");
    title->at = fmax(0, project_number(json, item, "at", 0));
    title->duration = fmax(0, project_number(json, item, "duration", 2));
    title->x = fmax(0, fmin(1, project_number(json, item, "x", .5)));
    title->y = fmax(0, fmin(1, project_number(json, item, "y", .82)));
    project_string(json, item, "text", title->text, sizeof(title->text));
    project_string(json, style, "background", title->background, sizeof(title->background));
    project_string(json, style, "color", title->ink, sizeof(title->ink));
    project->end = fmax(project->end, title->at + title->duration);
}

bool project_read_sequence(producer_project* project) {
    project_read_canvas(project);
    const data_json* json = &project->json;
    size_t clips = data_json_field(json, 0, "clips"), titles = data_json_field(json, 0, "texts");
    if ((clips != DATA_JSON_NONE && !data_json_array_count(json, clips, &project->clip_count)) ||
        (titles != DATA_JSON_NONE && !data_json_array_count(json, titles, &project->title_count)) ||
        project->clip_count > PRODUCER_MAX_ITEMS || project->title_count > PRODUCER_MAX_ITEMS) { return false; }

    for (size_t i = 0, item = clips + 1; i < project->clip_count; ++i, item = json->tokens[item].after) {
        project_clip(project, &project->clips[i], item);
    }

    for (size_t i = 0, item = titles + 1; i < project->title_count; ++i, item = json->tokens[item].after) {
        project_title(project, &project->titles[i], item);
    }

    return true;
}
