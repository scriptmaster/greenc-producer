/*
 ** render_actions_win32.c - 2 functions.
 ** Play an export inside Producer and reveal the selected file in Explorer.
 ** See also: producer_render_view.c.
 */
#include "producer_render.h"
#include "producer_transport.h"
#include "ui/ui_window_win32.h"
#include <shlobj.h>

bool producer_render_action(producer_app* app, const producer_render_row* row, bool folder) {
    char path[PRODUCER_PATH];
    if (!producer_path(app->folder, row->file, path) || GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES) {
        producer_status(app, "The rendered file is missing.");
        return false;
    }
    if (!folder) {
        size_t source = producer_render_add_source(app, row->file, row->wav, row->duration);
        if (source == DATA_JSON_NONE) {
            producer_status(app, "The library is full.");
            return false;
        }
        producer_change_tab(app, PRODUCER_SAMPLING);
        producer_select(app, source);
        producer_toggle(app, PREVIEW_SOURCE);
        return true;
    }

    wchar_t wide[PRODUCER_PATH];
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, wide, PRODUCER_PATH)) { return false; }

    HRESULT com = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    PIDLIST_ABSOLUTE item = NULL;
    HRESULT hr = SHParseDisplayName(wide, NULL, &item, 0, NULL);
    if (SUCCEEDED(hr)) { hr = SHOpenFolderAndSelectItems(item, 0, NULL, 0); }
    if (item) { CoTaskMemFree(item); }
    if (SUCCEEDED(com)) { CoUninitialize(); }
    if (FAILED(hr)) { producer_status(app, "Explorer could not reveal the exported file."); }
    return SUCCEEDED(hr);
}
