/*
 ** sequence_controls.h - 4 functions.
 ** sequence_controls - Resolve shared drawing and hit rectangles.
 ** sequence_clip_controls_press - Edit the selected clip or start a timeline control drag.
 ** sequence_clip_controls_drag - Drag a knob, clip position, or the timeline scrollbar.
 ** sequence_clip_controls_wheel - Apply a stepped change to the hovered timeline control.
 ** See also: producer_sequence_view.c, sequence_controls_input.c.
 */
#pragma once

#include "producer.h"

typedef struct {
    producer_rect cut, loop, fewer, repeats, more, position, fade_in, fade_out, gain, video, audio, scroll;
} producer_sequence_controls;

producer_sequence_controls sequence_controls(const producer_app* app);
bool sequence_clip_controls_press(producer_app* app, const ui_input* input);
void sequence_clip_controls_drag(producer_app* app, const ui_input* input);
bool sequence_clip_controls_wheel(producer_app* app, const ui_input* input);
