/*
 ** producer_synth.h - 1 function.
 ** producer_synth_mix - Add all active piano rolls to one stereo audio block.
 ** See also: producer_synth.c, producer_audio_mix.c.
 */
#pragma once

#include "producer.h"

void producer_synth_mix(const producer_score* score, f64 position, f32* stereo, size_t frames);
