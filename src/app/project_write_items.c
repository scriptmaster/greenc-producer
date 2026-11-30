/*
 ** project_write_items.c - 4 functions.
 ** write_clip_identity - Preserve existing source references and quote replacements.
 ** project_write_clips - Serialize the current clip ordering and known properties.
 ** write_cut - Store this source's edit while preserving unknown cut fields.
 ** project_write_cuts - Write source ranges alongside cuts from unknown sources.
 ** See also: project_write.h, project_sequence.c.
 */

#include "project_write.h"
#include <stdlib.h>

static void write_clip_identity(project_writer* writer, const producer_project* project,
                                const producer_clip* clip, bool* comma) {
    char* id = data_json_quote(clip->id);
    char* name = data_json_quote(clip->name);
    if (!id || !name) {
        writer->failed = true;
    } else {
        project_append(writer, "%s\"id\": %s, \"name\": %s", *comma ? ", " : "", id, name);
        *comma = true;
    }
    free(id);
    free(name);

    if (clip->original != DATA_JSON_NONE || clip->source >= project->source_count) { return; }

    const producer_source* source = &project->sources[clip->source];
    char* source_id = data_json_quote(source->id);
    char* file = data_json_quote(source->file);
    if (!source_id || !file) {
        writer->failed = true;
    } else {
        project_append(writer, ", \"sourceId\": %s, \"file\": %s", source_id, file);
    }
    free(source_id);
    free(file);
}

void project_write_clips(project_writer* writer, const producer_project* project) {
    static const char* const replaced[] = {"id", "name", "at", "in", "out", "lane", "gain",
        "video", "audio", "mode", "loops", "fadeIn", "fadeOut", "transforms"};
    project_append(writer, "[");
    for (size_t i = 0; i < project->clip_count; ++i) {
        const producer_clip* clip = &project->clips[i];
        project_append(writer, "%s\n    {", i ? "," : "");
        bool comma = false;
        project_keep_fields(writer, &project->json, clip->original, replaced,
            sizeof(replaced) / sizeof(replaced[0]) - (clip->transform.changed ? 0 : 1), &comma);
        if (clip->transform.changed) { project_write_transform(writer, project, clip, &comma); }
        write_clip_identity(writer, project, clip, &comma);
        project_append(writer, ", \"at\": %.9g, \"in\": %.9g, \"out\": %.9g, \"lane\": %u, "
            "\"gain\": %.9g, \"video\": %s, \"audio\": %s, \"mode\": \"%s\", \"loops\": %u, "
            "\"fadeIn\": %.9g, \"fadeOut\": %.9g}",
            clip->at, clip->start, clip->end, clip->lane, clip->gain, clip->video ? "true" : "false",
            clip->audio ? "true" : "false", clip->loop ? "loop" : "cut", clip->repeats, clip->fade_in, clip->fade_out);
    }
    project_append(writer, "%s]", project->clip_count ? "\n  " : "");
}

static void write_cut(project_writer* writer, const data_json* json, size_t cuts, const producer_source* source,
                      bool* comma) {
    static const char* const replaced[] = {"in", "out", "video", "audio", "mode", "loops"};
    char* id = data_json_quote(source->id);
    if (!id) {
        writer->failed = true;
        return;
    }
    project_append(writer, "%s\n    %s: {", *comma ? "," : "", id);
    free(id);
    bool field = false;
    project_keep_fields(writer, json, data_json_field(json, cuts, source->id), replaced,
        sizeof(replaced) / sizeof(replaced[0]), &field);
    project_append(writer, "%s\"in\": %.9g, \"out\": %.9g, \"video\": %s, \"audio\": %s, "
        "\"mode\": \"%s\", \"loops\": %u}", field ? ", " : "", source->start, source->end,
        source->video ? "true" : "false", source->audio ? "true" : "false",
        source->loop ? "loop" : "cut", source->repeats);
    *comma = true;
}

void project_write_cuts(project_writer* writer, const producer_project* project) {
    const data_json* json = &project->json;
    size_t cuts = data_json_field(json, 0, "cuts");
    const char* known[PRODUCER_MAX_ITEMS];
    for (size_t i = 0; i < project->source_count; ++i) { known[i] = project->sources[i].id; }

    project_append(writer, "{");
    bool comma = false;
    project_keep_fields(writer, json, cuts, known, project->source_count, &comma);
    for (size_t i = 0; i < project->source_count; ++i) {
        write_cut(writer, json, cuts, &project->sources[i], &comma);
    }
    project_append(writer, "%s}", comma ? "\n  " : "");
}
