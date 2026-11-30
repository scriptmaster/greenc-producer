/*
 ** live_library_win32.c - 5 functions.
 ** live_library_path - Locate the profile next to the existing media library.
 ** live_library_read - Restore assigned media on app startup.
 ** live_library_save - Persist the pad map independently of the edited project.
 ** live_track_assign - Set a checked local media file on one performance pad.
 ** live_list_pad - Resolve a visible row with the queued tracks first.
 ** See also: live_private.h, live_transport.c, live_input.c.
 */

#include "live_private.h"
#include <windows.h>
#include <stdio.h>
#include <string.h>

static bool live_library_path(const producer_live* live, wchar_t path[PRODUCER_PATH]) {
    char file[PRODUCER_PATH];
    return live->folder[0] && producer_path(live->folder, "live-pads.ini", file) &&
        MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, file, -1, path, PRODUCER_PATH) > 0;
}

void live_library_read(producer_live* live) {
    wchar_t file[PRODUCER_PATH];
    if (!live_library_path(live, file)) { return; }

    for (i32 pad = 0; pad < LIVE_PADS; ++pad) {
        wchar_t key[2] = {(wchar_t)(L'0' + pad), 0}, path[PRODUCER_PATH], title[192];
        GetPrivateProfileStringW(key, L"path", L"", path, PRODUCER_PATH, file);
        GetPrivateProfileStringW(key, L"title", L"", title, 192, file);
        if (path[0] && WideCharToMultiByte(CP_UTF8, 0, path, -1, live->pads[pad].path, PRODUCER_PATH, NULL, NULL)) {
            WideCharToMultiByte(CP_UTF8, 0, title, -1, live->pads[pad].title, sizeof(live->pads[pad].title), NULL, NULL);
        }
    }
}

bool live_library_save(producer_live* live, i32 pad) {
    wchar_t file[PRODUCER_PATH], parent[PRODUCER_PATH];
    if (!live_library_path(live, file) || !MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, live->folder,
        -1, parent, PRODUCER_PATH)) { return false; }

    if (!CreateDirectoryW(parent, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) { return false; }

    HANDLE initial = CreateFileW(file, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (initial != INVALID_HANDLE_VALUE) {
        u16 bom = 0xfeff;
        DWORD written = 0;
        bool initialized = WriteFile(initial, &bom, sizeof(bom), &written, NULL) && written == sizeof(bom);
        CloseHandle(initial);
        if (!initialized) { return false; }
    } else if (GetLastError() != ERROR_FILE_EXISTS) { return false; }

    wchar_t key[2] = {(wchar_t)(L'0' + pad), 0}, path[PRODUCER_PATH], title[192];
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, live->pads[pad].path, -1, path, PRODUCER_PATH) ||
        !MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, live->pads[pad].title, -1, title, 192)) { return false; }

    return WritePrivateProfileStringW(key, L"path", path, file) && WritePrivateProfileStringW(key, L"title", title, file);
}

bool live_track_assign(producer_live* live, i32 pad, const char* path, const char* title) {
    if (pad < 0 || pad >= LIVE_PADS || strlen(path) >= PRODUCER_PATH) { return false; }

    for (i32 i = 0; i < 2; ++i) {
        if (live->decks[i].pad == pad && live->decks[i].playing) {
            snprintf(live->status, sizeof(live->status), "Pause pad %d before replacing its track.", pad);
            return false;
        }
    }
    wchar_t wide[PRODUCER_PATH];
    if (path[0] && (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, wide, PRODUCER_PATH) ||
        GetFileAttributesW(wide) == INVALID_FILE_ATTRIBUTES)) {
        snprintf(live->status, sizeof(live->status), "That media file is unavailable.");
        return false;
    }

    for (i32 i = 0; i < 2; ++i) {
        if (live->decks[i].pad != pad) { continue; }

        live->decks[i].pad = LIVE_NONE;
        if (live->active == i) { live->active = LIVE_NONE; }
    }
    if (live->pending == pad) { live->pending = LIVE_NONE; }
    live_queue_remove(live, pad);
    live->pads[pad] = (live_track){.speed = 1};
    strcpy(live->pads[pad].path, path);
    // Trim at a UTF-8 character boundary so the on-screen title remains drawable.
    size_t length = strlen(title);
    if (length >= sizeof(live->pads[pad].title)) {
        length = sizeof(live->pads[pad].title) - 1;
        while (length && ((u8)title[length] & 0xc0) == 0x80) { --length; }
    }
    memcpy(live->pads[pad].title, title, length);
    bool saved = live_library_save(live, pad);
    const char* message = !saved ? "Pad %d changed for this session only" : path[0] ? "Assigned to pad %d" : "Pad %d cleared";
    snprintf(live->status, sizeof(live->status), message, pad);

    return true;
}

i32 live_list_pad(const producer_live* live, i32 row) {
    if (row < 0) { return LIVE_NONE; }
    if (row < live->queue_count) { return live->queue[row]; }

    row -= live->queue_count;
    for (i32 pad = 0; pad < LIVE_PADS; ++pad) {
        if (!live->pads[pad].path[0]) { continue; }

        bool queued = false;
        for (i32 i = 0; i < live->queue_count; ++i) { queued |= live->queue[i] == pad; }
        if (!queued && row-- == 0) { return pad; }
    }

    return LIVE_NONE;
}
