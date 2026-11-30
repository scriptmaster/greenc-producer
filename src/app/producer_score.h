/*
 ** producer_score.h - 8 functions.
 ** producer_score_bpm - Read the tempo with the default for an empty project.
 ** producer_score_end - Find the end of the shared piano arrangement in beats.
 ** producer_score_name - Describe one available region instrument.
 ** producer_score_region_at - Find the highest region containing a piano point.
 ** producer_score_duplicate - Copy a region and its notes to the requested roll and beat.
 ** project_read_score - Open the v3 arrangement or import the older music blocks.
 ** project_import_music - Translate legacy channel/pattern blocks to piano regions.
 ** project_write_score - Save the v3 piano arrangement in the project envelope.
 ** See also: producer_score.c, project_score.c, project_music.c.
 */
#pragma once

#include "producer.h"
#include "project_write.h"

f64 producer_score_bpm(const producer_score* score);
f64 producer_score_end(const producer_score* score);
const char* producer_score_name(u8 instrument);
size_t producer_score_region_at(const producer_score* score, size_t roll, f64 beat, u8 key);
bool producer_score_duplicate(producer_score* score, size_t region, size_t roll, f64 beat);
bool project_read_score(producer_project* project);
bool project_import_music(producer_project* project);
void project_write_score(project_writer* writer, const producer_project* project);
