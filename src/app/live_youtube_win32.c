/*
 ** live_youtube_win32.c - 5 functions.
 ** live_is_youtube - Recognize a URL for a supported YouTube host.
 ** live_download - Start preparing a selected video as cached local media.
 ** live_web_submit - Resolve typed search terms or a pasted video link.
 ** live_web_pick - Assign a result to the armed pad.
 ** live_web_poll - Consume completed search and download results.
 ** See also: live_process_win32.h, live_web_results.c, live_input.c.
 */

#include "live_process_win32.h"
#include <stdio.h>
#include <string.h>

bool live_is_youtube(const char* query) {
    if (!_strnicmp(query, "https://", 8)) { query += 8; }
    else if (!_strnicmp(query, "http://", 7)) { query += 7; }

    static const char* const hosts[] = {"www.youtube.com", "youtube.com", "m.youtube.com", "music.youtube.com", "youtu.be"};
    for (size_t i = 0; i < sizeof(hosts) / sizeof(hosts[0]); ++i) {
        size_t size = strlen(hosts[i]);
        if (!_strnicmp(query, hosts[i], size) && query[size] == '/') { return true; }
    }

    return false;
}

static bool live_download(producer_live* live, const char* url) {
    if (live->download) {
        snprintf(live->status, sizeof(live->status), "A video is already downloading. You can keep searching.");
        return false;
    }

    wchar_t destination[PRODUCER_PATH], wide_url[512];
    char path[PRODUCER_PATH], address[512];
    snprintf(address, sizeof(address), "%s%s", strstr(url, "://") ? "" : "https://", url);
    if (!live->folder[0] || !producer_path(live->folder, "Live", path) ||
        !MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, destination, PRODUCER_PATH) ||
        !MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, address, -1, wide_url, 512)) { return false; }

    const wchar_t* arguments[] = {L"--ignore-config", L"--no-playlist", L"--no-progress", L"--no-warnings",
        L"--encoding", L"utf-8", L"--socket-timeout", L"15", L"--retries", L"2", L"--fragment-retries", L"2",
        L"-f", L"b[ext=mp4][vcodec^=avc1][height<=720]/bv[ext=mp4][vcodec^=avc1][height<=720]+ba[ext=m4a]",
        L"--merge-output-format", L"mp4", L"-P", destination, L"-o", L"%(id)s.%(ext)s",
        L"--print", L"after_move:%(.{filepath,title})j", L"--", wide_url};
    live->download = live_process_start(arguments, sizeof(arguments) / sizeof(arguments[0]), 600000);
    if (!live->download) {
        snprintf(live->status, sizeof(live->status), "The YouTube media service could not start.");
        return false;
    }
    live->web_pad = live->selected;
    live->downloading = true;
    snprintf(live->status, sizeof(live->status), "Downloading to pad %d…", live->web_pad);

    return true;
}

bool live_web_submit(producer_live* live, const char* query) {
    query += strspn(query, " \t");
    char trimmed[sizeof(live->query)];
    size_t length = strlen(query);
    while (length && (query[length - 1] == ' ' || query[length - 1] == '\t')) { --length; }
    if (!length || length >= sizeof(trimmed)) { return false; }

    memcpy(trimmed, query, length);
    trimmed[length] = 0;
    query = trimmed;
    if (live_is_youtube(query)) { return live_download(live, query); }
    if (strstr(query, "://")) {
        snprintf(live->status, sizeof(live->status), "Use a YouTube video link or search keywords.");
        return false;
    }

    wchar_t terms[400] = L"ytsearch7:";
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, query, -1, terms + 10, 390)) { return false; }

    const wchar_t* arguments[] = {L"--ignore-config", L"--flat-playlist", L"--skip-download", L"--no-warnings",
        L"--encoding", L"utf-8", L"--socket-timeout", L"12", L"--retries", L"1", L"--print", L"%(.{id,title})j", L"--", terms};
    live_web_close(live->search);
    live->search = live_process_start(arguments, sizeof(arguments) / sizeof(arguments[0]), 45000);
    live->result_count = live->row_offset = 0;
    live->results_open = true;
    snprintf(live->status, sizeof(live->status), live->search ? "Searching YouTube…" : "YouTube search could not start.");

    return live->search != NULL;
}

bool live_web_pick(producer_live* live, i32 index) {
    if (index < 0 || index >= live->result_count) { return false; }

    char url[72];
    snprintf(url, sizeof(url), "https://www.youtube.com/watch?v=%s", live->results[index].id);

    return live_download(live, url);
}

bool live_web_poll(producer_live* live) {
    bool dirty = false;
    if (live->search && live_process_poll(live->search)) {
        live_search_results(live, live->search->output, live->search->ok);
        live_web_close(live->search);
        live->search = NULL;
        dirty = true;
    }
    if (live->download && live_process_poll(live->download)) {
        live_download_result(live, live->download->output, live->download->ok);
        live_web_close(live->download);
        live->download = NULL;
        live->downloading = false;
        dirty = true;
    }

    return dirty;
}
