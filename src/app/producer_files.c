/*
 ** producer_files.c - 2 functions.
 ** producer_open_file - Switch safely to the selected project file.
 ** producer_save_file - Write a readable editable .pjn with the existing embeds.
 ** See also: producer_files.h, producer_history.h, project_write.h.
 */

#include "producer_files.h"
#include "audio_editor.h"
#include "producer_history.h"
#include "producer_render.h"
#include "producer_transport.h"
#include "project_write.h"
#include "ui/ui_dialog.h"
#include "ui/ui_window_win32.h"
#include <stdio.h>

void producer_project_title(producer_app* app, const char* path) {
    if (!app->window) { return; }

    char full[PRODUCER_PATH], title[PRODUCER_PATH + 32];
    char* filename = NULL;
    DWORD length = GetFullPathNameA(path, sizeof(full), full, &filename);
    if (length && length < sizeof(full) && filename) {
        snprintf(title, sizeof(title), "GreenC Producer: %s (%.*s)", filename, (int)(filename - full), full);
        SetWindowTextA(app->window->handle, title);
    }
}

void producer_open_file(producer_app* app) {
    if (app->edited && !ui_confirm("Open project", "Discard the unsaved project edits?")) { return; }

    char path[PRODUCER_PATH] = {0};
    if (!ui_choose_file(app->window, false, "pjn", path)) { return; }
    if (!producer_project_open(&app->project, path)) {
        producer_status(app, "Could not read this Producer project.");
        return;
    }

    producer_history_clear(app);
    app->saved_revision = app->revision = 0;
    app->seen_canvases = 0;
    ++app->document_serial;
    app->edited = false;
    app->playing = false;
    app->source = app->clip = DATA_JSON_NONE;
    app->playhead = app->sequence_scroll = 0;
    app->sampling_layout = app->project.sampling_layout;
    audio_editor_reset(app);
    producer_change_tab(app, PRODUCER_SAMPLING);
    producer_render_library(app);
    producer_select(app, 0);
    producer_project_title(app, path);
    producer_status(app, "Project opened.");
}

void producer_save_file(producer_app* app) {
    char path[PRODUCER_PATH] = {0};
    if (!ui_choose_file(app->window, true, "pjn", path)) { return; }
    if (!producer_project_save(&app->project, path, app->sampling_layout)) {
        producer_status(app, "The project could not be saved.");
        return;
    }

    app->saved_revision = app->revision;
    app->edited = false;
    producer_project_title(app, path);
    producer_status(app, "Saved the Producer project.");
}
