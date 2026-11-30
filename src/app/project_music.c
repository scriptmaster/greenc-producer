/*
 ** project_music.c - 3 functions.
 ** music_find - Find a saved channel or pattern by its original ID.
 ** music_notes - Copy one pattern into the associated roll without changing pitch or timing.
 ** project_import_music - Flatten old channel and pattern blocks onto the shared score.
 ** See also: project_score.c, producer_score.h.
 */

#include "producer_score.h"
#include "project_fields.h"
#include <math.h>
#include <string.h>

static size_t music_find(const data_json* json, size_t array, const char* id, size_t* index) {
    if (array == DATA_JSON_NONE || !id[0] || json->tokens[array].kind != DATA_JSON_ARRAY) { return DATA_JSON_NONE; }

    for (size_t i = array + 1, row = 0; i < json->tokens[array].after; i = json->tokens[i].after, ++row) {
        char candidate[96] = {0};
        project_string(json, i, "id", candidate, sizeof(candidate));
        if (!strcmp(id, candidate)) {
            if (index) { *index = row; }
            return i;
        }
    }
    return DATA_JSON_NONE;
}

static void music_notes(producer_score* score, const data_json* json, size_t pattern, f64 velocity) {
    producer_region* region = &score->region[score->regions - 1];
    size_t notes = data_json_field(json, pattern, "notes");
    if (notes == DATA_JSON_NONE || json->tokens[notes].kind != DATA_JSON_ARRAY) { return; }

    u8 low = 127, high = 0;
    for (size_t i = notes + 1; i < json->tokens[notes].after && score->notes < PRODUCER_NOTES; i = json->tokens[i].after) {
        f64 beat = region->start + fmax(0, project_number(json, i, "at", 0));
        if (beat >= region->end) { continue; }
        u8 key = (u8)fmax(0, fmin(127, project_number(json, i, "key", 60)));
        score->note[score->notes++] = (producer_note){.beat = beat,
            .length = fmax(.0625, project_number(json, i, "length", .25)),
            .velocity = (f32)fmax(0, fmin(1, velocity * project_number(json, i, "velocity", .8))),
            .region = (u16)(score->regions - 1), .roll = region->roll, .key = key};
        if (key < low) { low = key; }
        if (key > high) { high = key; }
    }
    if (low <= high) {
        region->low = (u8)fmax(0, low - 2);
        region->high = (u8)fmin(127, high + 2);
    }
}

bool project_import_music(producer_project* project) {
    const data_json* json = &project->json;
    producer_score* score = &project->score;
    size_t music = data_json_field(json, 0, "music");
    size_t blocks = data_json_field(json, music, "blocks");
    size_t channels = data_json_field(json, music, "channels");
    size_t patterns = data_json_field(json, music, "patterns");
    score->bpm = fmax(20, fmin(400, project_number(json, music, "bpm", 120)));
    score->master = (f32)fmax(0, fmin(2, project_number(json, music, "master", .85)));
    score->rolls = 1;
    if (blocks == DATA_JSON_NONE || json->tokens[blocks].kind != DATA_JSON_ARRAY) { return true; }

    for (size_t i = blocks + 1; i < json->tokens[blocks].after && score->regions < PRODUCER_REGIONS;
         i = json->tokens[i].after) {
        char pattern_id[96] = {0}, channel_id[96] = {0}, instrument[96] = {0};
        project_string(json, i, "pattern", pattern_id, sizeof(pattern_id));
        project_string(json, i, "channel", channel_id, sizeof(channel_id));
        size_t roll = 0, pattern = music_find(json, patterns, pattern_id, NULL);
        size_t channel = music_find(json, channels, channel_id, &roll);
        if (pattern == DATA_JSON_NONE || roll >= PRODUCER_ROLLS) { continue; }

        project_string(json, channel, "instrument", instrument, sizeof(instrument));
        f64 at = fmax(0, fmin(14399.75, project_number(json, i, "at", 0)));
        size_t track = data_json_field(json, channel, "track");
        f64 volume = project_number(json, channel, "volume", 1) * project_number(json, track, "volume", 1);
        producer_region* region = &score->region[score->regions++];
        *region = (producer_region){.start = at, .end = fmin(14400, at + fmax(.25, project_number(json, pattern, "beats", 4))),
            .roll = (u8)roll, .low = 0, .high = 127, .count = 1,
            .volume = project_boolean(json, channel, "mute", false) ? 0 : (f32)fmax(0, fmin(2, volume)),
            .pan = (f32)fmax(-1, fmin(1, project_number(json, channel, "pan", 0))),
            .instruments = {strncmp(instrument, "kit-", 4) == 0 ? SCORE_DRUMS : SCORE_PIANO}};
        if (score->rolls <= roll) { score->rolls = roll + 1; }
        music_notes(score, json, pattern, project_number(json, track, "velocity", 1));
    }
    return true;
}
