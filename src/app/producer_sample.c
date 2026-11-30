#include "producer_transport.h"
#include <math.h>

bool producer_has_sample(const producer_app* app) {
    return app->source < app->project.source_count &&
        (app->sample_marked || (app->clip < app->project.clip_count &&
         app->project.clips[app->clip].source == app->source));
}

producer_clip producer_sample_range(const producer_app* app) {
    if (app->source >= app->project.source_count) { return (producer_clip){0}; }
    if (app->clip < app->project.clip_count && app->project.clips[app->clip].source == app->source) {
        return app->project.clips[app->clip];
    }

    const producer_source* source = &app->project.sources[app->source];
    return (producer_clip){.source = app->source,
        .start = app->sample_marked ? source->start : 0,
        .end = app->sample_marked ? source->end : source->duration,
        .video = source->video, .audio = source->audio,
        .loop = app->sample_marked && source->loop, .repeats = source->repeats, .gain = 1};
}

void producer_sample_apply(producer_app* app, const producer_clip* range) {
    if (app->clip < app->project.clip_count && app->project.clips[app->clip].source == app->source) {
        app->project.clips[app->clip] = *range;
        producer_sequence_end(app);
    } else {
        producer_source* source = &app->project.sources[app->source];
        if (app->sample_marked) {
            source->start = range->start;
            source->end = range->end;
        }
        source->audio = range->audio;
        source->video = range->video;
        source->loop = range->loop;
        source->repeats = range->repeats;
    }
    producer_sample_reset(app);
}

void producer_sample_reset(producer_app* app) {
    app->trim_preview = DRAG_NONE;
    app->cut_head = producer_sample_range(app).start;
    app->cut_elapsed = 0;
    app->focus = PREVIEW_CUT;
    app->playing = false;
    app->waiting_audio = false;
    producer_seek(app);
}

void producer_clear_clip(producer_app* app) {
    app->draft_sample_name[0] = '\0';
    app->clip = DATA_JSON_NONE;
    app->sample_marked = false;
    app->last_click = 0;
    producer_sample_reset(app);
    if (app->tab == PRODUCER_TIMELINE) { app->focus = PREVIEW_TIMELINE; }
    if (app->tab == PRODUCER_AUDIO) { app->focus = PREVIEW_AUDIO; }
}

void producer_select_clip(producer_app* app, size_t index) {
    app->draft_sample_name[0] = '\0';
    const producer_clip* clip = &app->project.clips[index];
    if (clip->source < app->project.source_count) {
        producer_change_tab(app, PRODUCER_SAMPLING);
        if (app->source != clip->source) { producer_select(app, clip->source); }
        if (app->sampling_layout == 1) { app->sampling_layout = 0; }
    }
    app->clip = index;
    app->last_click = 0;
    if (clip->source < app->project.source_count) { producer_sample_reset(app); }
}

f64 producer_media_time(f64 start, f64 end, f64 elapsed) {
    f64 span = end - start;
    return span > 0 ? start + fmod(fmax(0, elapsed), span) : start;
}
