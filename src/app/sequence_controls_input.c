/*
 ** sequence_controls_input.c - 5 functions.
 ** sequence_controls - Keep the header's hit targets aligned with the drawing.
 ** clip_dial - Apply a bounded gain or fade amount.
 ** sequence_clip_controls_press - Start a drag or change a selected clip.
 ** sequence_clip_controls_drag - Update the selected knob, position, or scrollbar.
 ** sequence_clip_controls_wheel - Apply a single edit for a wheel gesture.
 ** See also: sequence_controls.h, producer_sequence_view.c.
 */

#include "producer_history.h"
#include "producer_sequence_input.h"
#include "producer_transport.h"
#include "sequence_controls.h"
#include <math.h>

producer_sequence_controls sequence_controls(const producer_app* app) {
    producer_rect ruler = app->geometry.ruler;
    i32 y = ruler.y + ruler.h + 11;
    return (producer_sequence_controls){
        .cut = {183,y + 1,35,32}, .loop = {222,y + 1,30,32}, .fewer = {261,y + 4,23,25},
        .repeats = {286,y + 4,50,25}, .more = {338,y + 4,23,25}, .position = {371,y + 4,147,25},
        .fade_in = {534,y,35,35}, .fade_out = {575,y,35,35}, .gain = {616,y,39,35},
        .video = {659,y + 4,30,25}, .audio = {693,y + 4,29,25},
        .scroll = {ruler.x,ruler.y + ruler.h,ruler.w,7}
    };
}

static void clip_dial(producer_clip* clip, producer_drag kind, f64 value) {
    if (kind == DRAG_GAIN) {
        clip->gain = pow(10, round(fmax(-10, fmin(10, value)) * 4) / 80);
    } else {
        f64 seconds = round(fmax(0, fmin(5, value)) * 100) / 100;
        if (kind == DRAG_FADE_IN) { clip->fade_in = seconds; }
        if (kind == DRAG_FADE_OUT) { clip->fade_out = seconds; }
    }
}

bool sequence_clip_controls_press(producer_app* app, const ui_input* input) {
    producer_sequence_controls c = sequence_controls(app);
    if (producer_hit(c.scroll, input)) {
        app->drag = DRAG_SEQUENCE_SCROLL;
        sequence_clip_controls_drag(app, input);
        return true;
    }
    if (app->clip >= app->project.clip_count) { return false; }
    producer_clip* clip = &app->project.clips[app->clip];
    if (producer_hit(c.fade_in, input) || producer_hit(c.fade_out, input) || producer_hit(c.gain, input)) {
        app->drag = producer_hit(c.fade_in, input) ? DRAG_FADE_IN : producer_hit(c.fade_out, input) ? DRAG_FADE_OUT : DRAG_GAIN;
        app->drag_origin = input->y;
        app->drag_start = app->drag == DRAG_FADE_IN ? clip->fade_in :
            app->drag == DRAG_FADE_OUT ? clip->fade_out : 20 * log10(fmax(.01, clip->gain));
    } else if (producer_hit(c.position, input)) {
        if (!producer_history_begin(app)) { return true; }
        app->drag = DRAG_CLIP_POSITION;
        app->drag_changed = true;
        app->drag_end = fmax(app->project.end, app->geometry.ruler.w / app->geometry.scale);
        sequence_clip_controls_drag(app, input);
    } else if (producer_hit(c.cut, input) || producer_hit(c.loop, input) ||
               producer_hit(c.audio, input) || producer_hit(c.video, input) ||
               producer_hit(c.fewer, input) || producer_hit(c.more, input)) {
        if (!producer_history_begin(app)) { return true; }
        if (producer_hit(c.cut, input)) { clip->loop = false; }
        if (producer_hit(c.loop, input)) { clip->loop = true; }
        if (producer_hit(c.audio, input)) { clip->audio = !clip->audio; }
        if (producer_hit(c.video, input)) { clip->video = !clip->video; }
        if (producer_hit(c.fewer, input) && clip->repeats > 1) { --clip->repeats; }
        if (producer_hit(c.more, input) && clip->repeats < 101) {
            ++clip->repeats;
            clip->loop = true;
        }
        producer_sequence_end(app);
    } else {
        return false;
    }
    return true;
}

void sequence_clip_controls_drag(producer_app* app, const ui_input* input) {
    producer_sequence_controls c = sequence_controls(app);
    if (app->drag == DRAG_SEQUENCE_SCROLL) {
        f64 visible = app->geometry.ruler.w / app->geometry.scale;
        f64 total = fmax(visible, app->project.end + 1);
        f64 ratio = (input->x - c.scroll.x) / (f64)c.scroll.w;
        app->sequence_scroll = fmax(0, fmin(total - visible, ratio * total - visible / 2));
        return;
    }
    if (app->clip >= app->project.clip_count) { return; }

    producer_clip* clip = &app->project.clips[app->clip];
    if (app->drag == DRAG_CLIP_POSITION) {
        f64 ratio = (input->x - c.position.x) / (f64)(c.position.w - 1);
        clip->at = round(fmax(0, fmin(1, ratio)) * app->drag_end * 100) / 100;
        producer_sequence_end(app);
    } else {
        f64 span = app->drag == DRAG_GAIN ? 20 : 5;
        clip_dial(clip, app->drag, app->drag_start + (app->drag_origin - input->y) * span / 100);
    }
}

bool sequence_clip_controls_wheel(producer_app* app, const ui_input* input) {
    if (app->clip >= app->project.clip_count || !input->wheel_delta) { return false; }
    producer_sequence_controls c = sequence_controls(app);
    producer_clip* clip = &app->project.clips[app->clip];
    i32 step = input->wheel_delta > 0 ? 1 : -1;
    if (producer_hit(c.repeats, input)) {
        if (producer_history_begin(app)) {
            clip->repeats = (u32)fmax(1, fmin(101, (i32)clip->repeats + step));
            clip->loop = true;
            producer_sequence_end(app);
        }
    } else if (producer_hit(c.fade_in, input)) {
        if (producer_history_begin(app)) { clip_dial(clip, DRAG_FADE_IN, clip->fade_in + step * .05); }
    } else if (producer_hit(c.fade_out, input)) {
        if (producer_history_begin(app)) { clip_dial(clip, DRAG_FADE_OUT, clip->fade_out + step * .05); }
    } else if (producer_hit(c.gain, input)) {
        if (producer_history_begin(app)) { clip_dial(clip, DRAG_GAIN, 20 * log10(fmax(.01, clip->gain)) + step * .25); }
    } else {
        return false;
    }
    return true;
}
