/*
 ** producer_score.c - 5 functions.
 ** producer_score_bpm - Resolve the shared editor tempo.
 ** producer_score_end - Calculate the horizontal extent of the score.
 ** producer_score_name - Return a built-in instrument label.
 ** producer_score_region_at - Resolve the uppermost region at a beat and pitch.
 ** producer_score_duplicate - Copy notes and instrument choices with the region.
 ** See also: producer_score.h, audio_editor_input.c.
 */

#include "producer_score.h"
#include <math.h>

f64 producer_score_bpm(const producer_score* score) {
    return score->bpm >= 20 && score->bpm <= 400 ? score->bpm : 120;
}

f64 producer_score_end(const producer_score* score) {
    f64 end = 0;
    for (size_t i = 0; i < score->regions; ++i) { end = fmax(end, score->region[i].end); }
    for (size_t i = 0; i < score->notes; ++i) {
        if (score->note[i].region == PRODUCER_NO_REGION) {
            end = fmax(end, score->note[i].beat + score->note[i].length);
        }
    }
    return end;
}

const char* producer_score_name(u8 instrument) {
    static const char* names[] = {"Piano", "Electric Keys", "Organ", "Bass", "Bell", "Drum Kit"};
    return names[instrument < SCORE_INSTRUMENTS ? instrument : SCORE_PIANO];
}

size_t producer_score_region_at(const producer_score* score, size_t roll, f64 beat, u8 key) {
    for (size_t i = score->regions; i > 0; --i) {
        const producer_region* region = &score->region[i - 1];
        if (region->roll == roll && beat >= region->start && beat < region->end &&
            key >= region->low && key <= region->high) { return i - 1; }
    }

    return DATA_JSON_NONE;
}

bool producer_score_duplicate(producer_score* score, size_t region, size_t roll, f64 beat) {
    if (region >= score->regions || score->regions >= PRODUCER_REGIONS ||
        roll >= score->rolls || !isfinite(beat) || beat < 0) { return false; }

    size_t original_notes = score->notes, count = 0;
    for (size_t i = 0; i < original_notes; ++i) { count += score->note[i].region == region; }
    if (count > PRODUCER_NOTES - original_notes) { return false; }

    producer_region copy = score->region[region];
    f64 shift = beat - copy.start;
    copy.start = beat;
    copy.end += shift;
    if (copy.end > 14400) { return false; }
    copy.roll = (u8)roll;
    size_t target = score->regions++;
    score->region[target] = copy;
    for (size_t i = 0; i < original_notes; ++i) {
        if (score->note[i].region == region) {
            producer_note note = score->note[i];
            note.beat += shift;
            if (note.beat < 0) { continue; }
            note.region = (u16)target;
            note.roll = (u8)roll;
            score->note[score->notes++] = note;
        }
    }
    return true;
}
