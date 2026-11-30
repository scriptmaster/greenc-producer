/*
 ** project.c - 5 functions.
 ** project_read - Load a bounded UTF-8 project allocation.
 ** producer_project_open - Parse, validate, and replace an opened project.
 ** producer_project_close - Drop the JSON tree and its storage.
 ** producer_media_folder - Resolve the media library on this machine.
 ** producer_path - Join the media folder and a single validated filename.
 ** See also: project_fields.h, producer.h.
 */

#include "project_fields.h"
#include "producer_score.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char* project_read(const char* path) {
    FILE* stream = fopen(path, "rb");
    if (!stream) { return NULL; }

    char* text = NULL;
    if (fseek(stream, 0, SEEK_END) == 0) {
        long length = ftell(stream);
        if (length > 0 && length <= 272L * 1024 * 1024 && fseek(stream, 0, SEEK_SET) == 0) {
            size_t size = (size_t)length;
            text = malloc(size + 1);
            if (text && (fread(text, 1, size, stream) != size || memchr(text, '\0', size))) {
                free(text);
                text = NULL;
            }

            if (text) { text[size] = '\0'; }
        }
    }

    fclose(stream);
    return text;
}

bool producer_project_open(producer_project* project, const char* path) {
    producer_project* candidate = calloc(1, sizeof(*candidate));
    if (!candidate) { return false; }

    candidate->text = project_read(path);
    bool valid = candidate->text && data_json_parse(&candidate->json, candidate->text) &&
        candidate->json.tokens[0].kind == DATA_JSON_OBJECT &&
        project_number(&candidate->json, 0, "schemaVersion", 1) == 1 &&
        project_read_sources(candidate) && project_read_sequence(candidate) && project_read_score(candidate);
    if (valid) {
        size_t embeds = data_json_field(&candidate->json, 0, "embeddedMedia");
        size_t count = 0;
        candidate->embedded = data_json_array_count(&candidate->json, embeds, &count) && count > 0;
        producer_project_close(project);
        *project = *candidate;
    } else {
        producer_project_close(candidate);
    }

    free(candidate);
    return valid;
}

void producer_project_close(producer_project* project) {
    data_json_free(&project->json);
    free(project->text);
    memset(project, 0, sizeof(*project));
}

bool producer_media_folder(char folder[PRODUCER_PATH]) {
    const char* custom = getenv("GREENCP_MEDIA");
    const char* home = getenv("USERPROFILE");
    i32 length = custom && *custom ? snprintf(folder, PRODUCER_PATH, "%s", custom) :
        home ? snprintf(folder, PRODUCER_PATH, "%s\\Videos\\Greenc", home) : 0;
    return length > 0 && length < PRODUCER_PATH;
}

bool producer_path(const char* folder, const char* name, char path[PRODUCER_PATH]) {
    if (!name[0] || strpbrk(name, "\\/:") || !strcmp(name, ".") || !strcmp(name, "..")) { return false; }

    i32 length = snprintf(path, PRODUCER_PATH, "%s\\%s", folder, name);
    return length > 0 && length < PRODUCER_PATH;
}
