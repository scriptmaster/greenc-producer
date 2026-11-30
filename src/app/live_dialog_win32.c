/*
 ** live_dialog_win32.c - 2 functions.
 ** live_pick_local - Choose a Windows local video or audio file for the armed pad.
 ** live_paste_query - Read the Unicode clipboard as a single source line.
 ** See also: live_input.c, live_library_win32.c.
 */

#include "live_private.h"
#include "ui/ui_window_win32.h"
#include <commdlg.h>
#include <wchar.h>

void live_pick_local(producer_app* app) {
    wchar_t path[PRODUCER_PATH] = {0};
    OPENFILENAMEW dialog = {.lStructSize = sizeof(dialog), .hwndOwner = app->window ? app->window->handle : NULL,
        .lpstrFilter = L"Media\0*.mp4;*.mov;*.m4v;*.mkv;*.webm;*.wmv;*.avi;*.wav;*.mp3;*.m4a;*.flac\0All files\0*.*\0",
        .lpstrFile = path, .nMaxFile = PRODUCER_PATH, .lpstrTitle = L"Assign media to a Live pad",
        .Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY};
    if (!GetOpenFileNameW(&dialog)) { return; }

    char file[PRODUCER_PATH], title[512];
    if (WideCharToMultiByte(CP_UTF8, 0, path, -1, file, PRODUCER_PATH, NULL, NULL) &&
        WideCharToMultiByte(CP_UTF8, 0, path + dialog.nFileOffset, -1, title, sizeof(title), NULL, NULL)) {
        live_track_assign(app->live, app->live->selected, file, title);
    }
}

void live_paste_query(producer_app* app) {
    if (!OpenClipboard(app->window ? app->window->handle : NULL)) { return; }

    HANDLE clipboard = GetClipboardData(CF_UNICODETEXT);
    const wchar_t* text = clipboard ? GlobalLock(clipboard) : NULL;
    if (text) {
        while (*text == L' ') { ++text; }
        size_t size = wcscspn(text, L"\r\n");
        char query[sizeof(app->live->query)];
        if (size <= sizeof(query) - 1) {
            i32 copied = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text, (i32)size, query,
                (i32)sizeof(query) - 1, NULL, NULL);
            if (copied > 0) {
                query[copied] = 0;
                lstrcpyA(app->live->query, query);
                app->live->query_replace = false;
            }
        }
        GlobalUnlock(clipboard);
    }
    CloseClipboard();
}
