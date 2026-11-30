/*
 ** producer_history.c - 5 functions.
 ** history_capture - Allocate a snapshot sized for the current project.
 ** history_push - Append to a bounded edit history.
 ** producer_history_begin - Begin one user-edit transaction.
 ** producer_history_step - Transfer the current state and restore an older one.
 ** producer_history_clear - Remove all retained snapshots.
 ** See also: producer_history.h, producer_input.c.
 */

#include "producer_history.h"
#include "producer_transport.h"
#include <stdlib.h>
#include <string.h>

struct producer_snapshot {
    size_t source, clip, sources, clips;
    f64 playhead, source_head, cut_head, cut_elapsed, scroll;
    u32 layout, canvas_mask;
    bool follow, sample_marked;
    producer_transport focus;
    u64 revision;
    producer_score score;
    producer_audio_editor audio_editor;
    u8 data[];
};

static producer_snapshot* history_capture(const producer_app* app) {
    size_t sources = app->project.source_count, clips = app->project.clip_count;
    size_t source_bytes = sources * sizeof(producer_source), clip_bytes = clips * sizeof(producer_clip);
    producer_snapshot* snapshot = malloc(sizeof(*snapshot) + source_bytes + clip_bytes);
    if (!snapshot) { return NULL; }

    *snapshot = (producer_snapshot){.source = app->source, .clip = app->clip, .sources = sources, .clips = clips,
        .playhead = app->playhead, .source_head = app->source_head, .cut_head = app->cut_head,
        .cut_elapsed = app->cut_elapsed, .scroll = app->sequence_scroll, .layout = app->sampling_layout, .canvas_mask = app->project.canvas_mask,
        .follow = app->follow, .sample_marked = app->sample_marked, .focus = app->focus,
        .revision = app->revision, .score = app->project.score,
        .audio_editor = app->audio_editor};
    memcpy(snapshot->data, app->project.sources, source_bytes);
    memcpy(snapshot->data + source_bytes, app->project.clips, clip_bytes);
    return snapshot;
}

static void history_push(producer_snapshot** entries, size_t* end, producer_snapshot* snapshot) {
    if (*end == PRODUCER_HISTORY) {
        free(entries[0]);
        --*end;
        memmove(entries, entries + 1, *end * sizeof(*entries));
    }

    entries[(*end)++] = snapshot;
}

bool producer_history_begin(producer_app* app) {
    producer_snapshot* previous = history_capture(app);
    if (!previous) {
        producer_status(app, "There is not enough memory to record this edit.");
        return false;
    }

    history_push(app->undo, &app->undo_count, previous);
    while (app->redo_count) { free(app->redo[--app->redo_count]); }
    app->revision = ++app->edit_serial;
    app->edited = true;
    return true;
}

void producer_history_step(producer_app* app, bool redo) {
    size_t* end = redo ? &app->redo_count : &app->undo_count;
    producer_snapshot** entries = redo ? app->redo : app->undo;
    if (!*end) { return; }

    producer_snapshot* current = history_capture(app);
    if (!current) {
        producer_status(app, "There is not enough memory to restore this edit.");
        return;
    }

    producer_snapshot* saved = entries[--*end];
    history_push(redo ? app->undo : app->redo, redo ? &app->undo_count : &app->redo_count, current);
    size_t source_bytes = saved->sources * sizeof(producer_source);
    memcpy(app->project.sources, saved->data, source_bytes);
    memcpy(app->project.clips, saved->data + source_bytes, saved->clips * sizeof(producer_clip));
    app->project.source_count = saved->sources;
    app->project.clip_count = saved->clips;
    app->source = saved->source;
    app->clip = saved->clip;
    app->playhead = saved->playhead;
    app->source_head = saved->source_head;
    app->cut_head = saved->cut_head;
    app->cut_elapsed = saved->cut_elapsed;
    app->sequence_scroll = saved->scroll;
    app->sampling_layout = saved->layout;
    app->project.canvas_mask = saved->canvas_mask;
    app->seen_canvases = 0;
    app->follow = saved->follow;
    app->sample_marked = saved->sample_marked;
    app->focus = app->tab == PRODUCER_SAMPLING ? saved->focus :
        app->tab == PRODUCER_AUDIO ? PREVIEW_AUDIO : PREVIEW_TIMELINE;
    app->project.score = saved->score;
    app->audio_editor = saved->audio_editor;
    app->audio_editor.gesture = AUDIO_GESTURE_NONE;
    app->audio_editor.copy = DATA_JSON_NONE;
    app->revision = saved->revision;
    app->edited = app->revision != app->saved_revision;
    app->playing = false;
    app->waiting_audio = false;
    app->drag = DRAG_NONE;
    app->trim_preview = DRAG_NONE;
    app->deselect_on_up = false;
    producer_seek(app);
    producer_sequence_end(app);
    free(saved);
    producer_status(app, redo ? "Redid the last edit." : "Undid the last edit.");
}

void producer_history_clear(producer_app* app) {
    while (app->undo_count) { free(app->undo[--app->undo_count]); }
    while (app->redo_count) { free(app->redo[--app->redo_count]); }
}
