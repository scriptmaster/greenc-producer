/*
 ** live_keys_win32.c - 3 functions.
 ** live_native_pad - Decode physical keypad keys even when modifiers change Num Lock.
 ** live_window_keys - Handle Live shortcuts before the shared input translation.
 ** producer_live_bind_keys - Bind the app-owned keyboard adapter to its window.
 ** See also: producer_live.h, live_commands.c, producer_run.c.
 */

#include "producer_live.h"
#include "ui/ui_window_win32.h"
#include <commctrl.h>

static i32 live_native_pad(WPARAM key, LPARAM message) {
    if (key >= VK_NUMPAD0 && key <= VK_NUMPAD9) { return (i32)(key - VK_NUMPAD0); }
    if (key >= '0' && key <= '9') { return (i32)(key - '0'); }
    if (message & (1L << 24)) { return -1; }

    switch (key) {
        case VK_INSERT: return 0;
        case VK_END: return 1;
        case VK_DOWN: return 2;
        case VK_NEXT: return 3;
        case VK_LEFT: return 4;
        case VK_CLEAR: return 5;
        case VK_RIGHT: return 6;
        case VK_HOME: return 7;
        case VK_UP: return 8;
        case VK_PRIOR: return 9;
        default: return -1;
    }
}

static LRESULT CALLBACK live_window_keys(HWND window, UINT kind, WPARAM key, LPARAM message,
                                         UINT_PTR identifier, DWORD_PTR context) {
    (void)identifier;
    if (kind == WM_KEYDOWN) {
        producer_app* app = (producer_app*)context;
        i32 pad = live_native_pad(key, message);
        if (pad >= 0 && !(message & (1L << 30)) && producer_live_key(app, pad,
            (GetKeyState(VK_SHIFT) & 0x8000) != 0, (GetKeyState(VK_CONTROL) & 0x8000) != 0)) { return 0; }
    }

    return DefSubclassProc(window, kind, key, message);
}

bool producer_live_bind_keys(producer_app* app, bool bind) {
    if (!app->window) { return false; }

    HWND window = app->window->handle;
    return bind ? SetWindowSubclass(window, live_window_keys, 1, (DWORD_PTR)app) != FALSE :
        RemoveWindowSubclass(window, live_window_keys, 1) != FALSE;
}
