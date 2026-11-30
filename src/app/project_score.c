/*
 ** project_score.c - 4 functions.
 ** read_region - Read one bounded piano region and its instrument choices.
 ** read_note - Read one note and its roll and region membership.
 ** project_read_score - Load the current score or import the legacy arrangement.
 ** project_write_score - Serialize piano rolls, regions and notes.
 ** See also: project_music.c, project_write.c.
 */

#include "producer_score.h"
#include "project_fields.h"
#include "project_write.h"
#include <math.h>

static void read_region(const data_json* json, size_t i, producer_region* region, size_t rolls) {
    region->original = i;
    region->start = fmax(0, fmin(14399.75, project_number(json, i, "start", 0)));
    region->end = fmax(region->start + .25, project_number(json, i, "end", region->start + 4));
    region->end = fmin(14400, region->end);
    region->roll = (u8)fmax(0, fmin((f64)(rolls - 1), project_number(json, i, "roll", 0)));
    region->low = (u8)fmax(0, fmin(127, project_number(json, i, "low", 0)));
    region->high = (u8)fmax(region->low, fmin(127, project_number(json, i, "high", 127)));
    region->volume = (f32)fmax(0, fmin(2, project_number(json, i, "volume", 1)));
    region->pan = (f32)fmax(-1, fmin(1, project_number(json, i, "pan", 0)));
    size_t list = data_json_field(json, i, "instruments"), count = 0;
    if (data_json_array_count(json, list, &count)) {
        for (size_t k = list + 1; k < json->tokens[list].after && region->count < PRODUCER_REGION_INSTRUMENTS;
             k = json->tokens[k].after) {
            size_t type = 0;
            if (data_json_size(json, k, &type) && type < SCORE_INSTRUMENTS) {
                region->instruments[region->count++] = (u8)type;
            }
        }
    }
    if (!region->count) { region->count = 1; }
    region->active = (u8)fmax(0, fmin(region->count - 1, project_number(json, i, "active", 0)));
}

static void read_note(const data_json* json, size_t i, producer_score* score, producer_note* note) {
    note->original = i;
    f64 region = project_number(json, i, "region", -1);
    note->region = region >= 0 && region < (f64)score->regions ? (u16)region : PRODUCER_NO_REGION;
    note->roll = note->region == PRODUCER_NO_REGION ?
        (u8)fmax(0, fmin((f64)(score->rolls - 1), project_number(json, i, "roll", 0))) : score->region[note->region].roll;
    note->beat = fmax(0, project_number(json, i, "beat", 0));
    note->length = fmax(.0625, fmin(512, project_number(json, i, "length", .25)));
    note->key = (u8)fmax(0, fmin(127, project_number(json, i, "key", 60)));
    note->velocity = (f32)fmax(0, fmin(1, project_number(json, i, "velocity", .8)));
}

bool project_read_score(producer_project* project) {
    const data_json* json = &project->json;
    producer_score* score = &project->score;
    size_t object = data_json_field(json, 0, "audioScore");
    if (object == DATA_JSON_NONE) { return project_import_music(project); }

    score->bpm = fmax(20, fmin(400, project_number(json, object, "bpm", 120)));
    score->master = (f32)fmax(0, fmin(2, project_number(json, object, "master", .85)));
    score->metronome = project_boolean(json, object, "metronome", false);
    score->rolls = (size_t)fmax(1, fmin(PRODUCER_ROLLS, project_number(json, object, "rolls", 1)));
    size_t regions = data_json_field(json, object, "regions"), notes = data_json_field(json, object, "notes");
    if ((regions != DATA_JSON_NONE && !data_json_array_count(json, regions, &score->regions)) ||
        (notes != DATA_JSON_NONE && !data_json_array_count(json, notes, &score->notes)) ||
        score->regions > PRODUCER_REGIONS || score->notes > PRODUCER_NOTES) { return false; }

    for (size_t k = 0, i = regions + 1; k < score->regions; ++k, i = json->tokens[i].after) {
        read_region(json, i, &score->region[k], score->rolls);
    }
    for (size_t k = 0, i = notes + 1; k < score->notes; ++k, i = json->tokens[i].after) {
        read_note(json, i, score, &score->note[k]);
    }
    return true;
}

void project_write_score(project_writer* writer, const producer_project* project) {
    static const char* const score_keys[] = {"bpm", "master", "metronome", "rolls", "regions", "notes"};
    static const char* const region_keys[] = {
        "start", "end", "roll", "low", "high", "volume", "pan", "active", "instruments"
    };
    static const char* const note_keys[] = {"beat", "length", "key", "velocity", "roll", "region"};
    const producer_score* score = &project->score;
    const data_json* json = &project->json;
    project_append(writer, "{ \"bpm\": %.9g, \"master\": %.9g, \"metronome\": %s, \"rolls\": %zu, \"regions\": [",
        producer_score_bpm(score), score->master, score->metronome ? "true" : "false", score->rolls ? score->rolls : 1);
    for (size_t i = 0; i < score->regions; ++i) {
        const producer_region* r = &score->region[i];
        project_append(writer, "%s\n    { \"start\": %.9g, \"end\": %.9g, \"roll\": %u, \"low\": %u, \"high\": %u, "
            "\"volume\": %.9g, \"pan\": %.9g, \"active\": %u, \"instruments\": [",
            i ? "," : "", r->start, r->end, (u32)r->roll, (u32)r->low, (u32)r->high,
            r->volume, r->pan, (u32)r->active);
        for (u8 k = 0; k < r->count; ++k) { project_append(writer, "%s%u", k ? ", " : "", (u32)r->instruments[k]); }
        project_append(writer, "]");
        bool comma = true;
        if (r->original) {
            project_keep_fields(writer, json, r->original, region_keys, sizeof(region_keys) / sizeof(*region_keys), &comma);
        }
        project_append(writer, " }");
    }
    project_append(writer, "], \"notes\": [");
    for (size_t i = 0; i < score->notes; ++i) {
        const producer_note* n = &score->note[i];
        project_append(writer, "%s\n    { \"beat\": %.9g, \"length\": %.9g, \"key\": %u, \"velocity\": %.9g, "
            "\"roll\": %u, \"region\": %d", i ? "," : "", n->beat, n->length,
            (u32)n->key, n->velocity, (u32)n->roll, n->region == PRODUCER_NO_REGION ? -1 : (i32)n->region);
        bool comma = true;
        if (n->original) {
            project_keep_fields(writer, json, n->original, note_keys, sizeof(note_keys) / sizeof(*note_keys), &comma);
        }
        project_append(writer, " }");
    }
    project_append(writer, "]");
    bool comma = true;
    project_keep_fields(writer, json, data_json_field(json, 0, "audioScore"),
        score_keys, sizeof(score_keys) / sizeof(*score_keys), &comma);
    project_append(writer, " }");
}
