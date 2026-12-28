#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <string>
#include <vector>

#include "audio_recorder.h"
#include "recording_player.h"
#include "recordings_window.h"
#include "recordings_window_logic.h"
#include "ui_text.h"
#include "config_format.h"

enum RecWinInlineAction {
    REC_INLINE_NONE = 0,
    REC_INLINE_DELETE,
    REC_INLINE_RENAME_EXISTS,
};

struct RecordingsWindowState {
    HWND hwnd = nullptr;
    std::vector<RecordingEntry> items;
    int hover = -1;
    int pressed = -1;
    int selected = -1;
    int hover_play = -1;
    int pressed_play = -1;
    int hover_copy = -1;
    int pressed_copy = -1;
    int copied = -1;
    int scroll = 0;
    bool scroll_dragging = false;
    bool close_hover = false;
    bool close_pressed = false;
    bool embedded = false;
    std::string status;
    bool renaming = false;
    int rename_row = -1;
    std::wstring rename_input;
    std::wstring rename_target;
    int inline_action = REC_INLINE_NONE;
    int inline_row = -1;
    int hover_confirm = -1;
    int pressed_confirm = -1;
};

static RecordingsWindowState g_recwin;
static bool g_rec_playing = false;
static std::wstring g_rec_playing_path;
static RecordingsHost g_host;

static int recwin_px(float v)
{
    return (int)std::lround(v * *g_host.scale);
}

// Embedded in the main window the layout stretches to its full client.
static const int kRecEmbedOffX = 0;
static const int kRecEmbedOffY = 0;

static int recwin_logical_x(int physical)
{
    int v = (int)std::lround(physical / *g_host.scale);
    return g_recwin.embedded ? v - kRecEmbedOffX : v;
}

static int recwin_logical_y(int physical)
{
    int v = (int)std::lround(physical / *g_host.scale);
    return g_recwin.embedded ? v - kRecEmbedOffY : v;
}

static void load_recordings_list()
{
    g_recwin.items.clear();
    g_recwin.hover = -1;
    g_recwin.pressed = -1;
    g_recwin.selected = -1;
    g_recwin.hover_play = -1;
    g_recwin.pressed_play = -1;
    g_recwin.hover_copy = -1;
    g_recwin.pressed_copy = -1;
    g_recwin.copied = -1;
    g_recwin.scroll = 0;
    g_recwin.renaming = false;
    g_recwin.rename_row = -1;
    g_recwin.rename_input.clear();
    g_recwin.rename_target.clear();
    g_recwin.inline_action = REC_INLINE_NONE;
    g_recwin.inline_row = -1;
    g_recwin.hover_confirm = -1;
    g_recwin.pressed_confirm = -1;
    g_recwin.status.clear();

    std::wstring folder = recorder_save_folder_wide();
    for (const wchar_t* pattern : { L"\\*.mp3", L"\\*.mp4" }) {
        WIN32_FIND_DATAW fd;
        HANDLE h = FindFirstFileW((folder + pattern).c_str(), &fd);
        if (h == INVALID_HANDLE_VALUE)
            continue;
        do {
            if (!recording_list_should_add((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0))
                continue;
            RecordingEntry e;
            e.path = folder + L"\\" + fd.cFileName;
            e.name = g_host.wide_to_utf8(fd.cFileName);
            e.mtime = recording_filetime(fd.ftLastWriteTime.dwHighDateTime,
                                         fd.ftLastWriteTime.dwLowDateTime);
            FILETIME local;
            FileTimeToLocalFileTime(&fd.ftLastWriteTime, &local);
            SYSTEMTIME st;
            FileTimeToSystemTime(&local, &st);
            ULONGLONG size = ((ULONGLONG)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
            char sizebuf[32];
            if (size >= 1024ULL * 1024ULL)
                snprintf(sizebuf, sizeof(sizebuf), "%.1f MB", (double)size / (1024.0 * 1024.0));
            else
                snprintf(sizebuf, sizeof(sizebuf), "%.0f KB", (double)size / 1024.0);
            char meta[128];
            snprintf(meta, sizeof(meta), "%04u-%02u-%02u %02u:%02u  -  %s",
                     st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, sizebuf);
            e.meta = meta;
            g_recwin.items.push_back(e);
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    sort_recordings(g_recwin.items);
}

bool copy_file_to_clipboard(HWND owner, const std::wstring& path)
{
#ifdef LIGHTAPO_TEST_RENDER
    if (g_test_flow_mode) {
        // Flow harness: never touch the real clipboard.
        (void)owner;
        (void)path;
        return true;
    }
#endif
    size_t bytes = sizeof(DROPFILES) + (path.size() + 2) * sizeof(wchar_t);
    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, bytes);
    if (!hMem)
        return false;
    DROPFILES* df = (DROPFILES*)GlobalLock(hMem);
    if (!df) {
        GlobalFree(hMem);
        return false;
    }
    df->pFiles = sizeof(DROPFILES);
    df->fWide = TRUE;
    wchar_t* dst = (wchar_t*)((BYTE*)df + sizeof(DROPFILES));
    memcpy(dst, path.c_str(), (path.size() + 1) * sizeof(wchar_t));
    GlobalUnlock(hMem);

    if (!OpenClipboard(owner)) {
        GlobalFree(hMem);
        return false;
    }
    EmptyClipboard();
    bool ok = SetClipboardData(CF_HDROP, hMem) != nullptr;
    if (!ok) {
        GlobalFree(hMem);
    } else {
        UINT cf_effect = RegisterClipboardFormatW(L"Preferred DropEffect");
        if (cf_effect) {
            HGLOBAL hEff = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, sizeof(DWORD));
            if (hEff) {
                DWORD* p = (DWORD*)GlobalLock(hEff);
                if (p) {
                    *p = 1; // DROPEFFECT_COPY
                    GlobalUnlock(hEff);
                }
                if (!SetClipboardData(cf_effect, hEff))
                    GlobalFree(hEff);
            }
        }
    }
    CloseClipboard();
    return ok;
}

static void stop_recording_playback()
{
#ifdef LIGHTAPO_TEST_RENDER
    if (g_test_flow_mode) {
        // Flow harness: fake playback only, no Media Foundation / waveOut.
        g_rec_playing = false;
        g_rec_playing_path.clear();
        return;
    }
#endif
    if (g_rec_playing) {
        recording_player_stop();
        g_rec_playing = false;
        g_rec_playing_path.clear();
    }
}

static bool start_recording_playback(const std::wstring& path)
{
#ifdef LIGHTAPO_TEST_RENDER
    if (g_test_flow_mode) {
        stop_recording_playback();
        g_rec_playing = true;
        g_rec_playing_path = path;
        return true;
    }
#endif
    stop_recording_playback();
    if (!recording_player_start(path))
        return false;
    g_rec_playing = true;
    g_rec_playing_path = path;
    return true;
}

static int recwin_visible_rows()
{
    return g_recwin.embedded ? kRecEmbVisibleRows : kRecWinVisibleRows;
}

static int recwin_row_w()
{
    return g_recwin.embedded ? kRecEmbRowW : kRecWinRowW;
}

static int recwin_scroll_x()
{
    return g_recwin.embedded ? kRecEmbScrollX : kRecWinScrollX;
}

// System file icon for the recordings, loaded once and reused for every row.
static HICON g_rec_file_icon = nullptr;

static HICON recording_file_icon()
{
    if (!g_rec_file_icon) {
        SHFILEINFOW fi{};
        // Prefer the icon actually associated with a real recording file.
        const wchar_t* path = g_recwin.items.empty() ? L"recording.mp3"
                                                     : g_recwin.items[0].path.c_str();
        const UINT flags = SHGFI_ICON | SHGFI_LARGEICON |
                           (g_recwin.items.empty() ? SHGFI_USEFILEATTRIBUTES : 0);
        if (SHGetFileInfoW(path, FILE_ATTRIBUTE_NORMAL, &fi, sizeof(fi), flags))
            g_rec_file_icon = fi.hIcon;
    }
    return g_rec_file_icon;
}

static void clamp_recwin_scroll()
{
    g_recwin.scroll = recwin_clamp_scroll(g_recwin.scroll, (int)g_recwin.items.size(),
                                          recwin_visible_rows());
}

static std::string recwin_to_utf8(const std::wstring& s)
{
    return g_host.wide_to_utf8 ? g_host.wide_to_utf8(s) : std::string();
}

static bool recwin_rename_file(const std::wstring& old_path, const std::wstring& new_path,
                               bool replace)
{
#ifdef LIGHTAPO_TEST_RENDER
    if (g_test_flow_mode) {
        (void)old_path;
        (void)new_path;
        (void)replace;
        return true;
    }
#endif
    DWORD flags = replace ? MOVEFILE_REPLACE_EXISTING : 0;
    return MoveFileExW(old_path.c_str(), new_path.c_str(), flags) != 0;
}

static bool recwin_delete_file(const std::wstring& path)
{
#ifdef LIGHTAPO_TEST_RENDER
    if (g_test_flow_mode) {
        (void)path;
        return true;
    }
#endif
    return DeleteFileW(path.c_str()) != 0;
}

static void recwin_clear_inline()
{
    g_recwin.inline_action = REC_INLINE_NONE;
    g_recwin.inline_row = -1;
    g_recwin.hover_confirm = -1;
    g_recwin.pressed_confirm = -1;
}

static void recwin_cancel_rename(bool set_status)
{
    g_recwin.renaming = false;
    g_recwin.rename_row = -1;
    g_recwin.rename_input.clear();
    g_recwin.rename_target.clear();
    if (set_status)
        g_recwin.status = "Rename canceled";
}

static void recwin_start_rename(int row)
{
    if (row < 0 || row >= (int)g_recwin.items.size())
        return;
    std::wstring filename = recwin_filename_from_path(g_recwin.items[(size_t)row].path);
    std::wstring ext = recwin_extract_extension(filename);
    g_recwin.renaming = true;
    g_recwin.rename_row = row;
    g_recwin.rename_input = ext.empty() ? filename
                                        : filename.substr(0, filename.size() - ext.size());
    g_recwin.rename_target.clear();
    recwin_clear_inline();
    g_recwin.selected = row;
    g_recwin.status = "Renaming: type a new name - Enter to save, Esc to cancel";
}

static bool recwin_toggle_playback(int row)
{
    if (row < 0 || row >= (int)g_recwin.items.size())
        return false;
    const RecordingEntry& e = g_recwin.items[(size_t)row];
    if (g_rec_playing && g_rec_playing_path == e.path) {
        stop_recording_playback();
        g_recwin.status = "Playback stopped: " + e.name;
        return true;
    }
    if (start_recording_playback(e.path)) {
        g_recwin.status = "Playing: " + e.name;
        return true;
    }
    g_recwin.status = "Could not play the recording";
    return false;
}

static bool recwin_apply_rename(int row, const std::wstring& new_filename, bool replace)
{
    if (row < 0 || row >= (int)g_recwin.items.size()) {
        recwin_cancel_rename(false);
        recwin_clear_inline();
        return false;
    }
    const std::wstring old_path = g_recwin.items[(size_t)row].path;
    const std::wstring old_filename = recwin_filename_from_path(old_path);
    const std::wstring folder = old_path.substr(0, old_path.size() - old_filename.size());
    const std::wstring new_path = folder + new_filename;
    if (g_rec_playing && g_rec_playing_path == old_path)
        stop_recording_playback();
    if (!recwin_rename_file(old_path, new_path, replace)) {
        recwin_cancel_rename(false);
        recwin_clear_inline();
        g_recwin.status = "Could not rename the recording";
        return false;
    }
    if (replace) {
        for (int i = 0; i < (int)g_recwin.items.size(); ++i) {
            if (i == row)
                continue;
            if (!recwin_filename_eq(recwin_filename_from_path(g_recwin.items[(size_t)i].path),
                                    new_filename))
                continue;
            if (g_rec_playing && g_rec_playing_path == g_recwin.items[(size_t)i].path)
                stop_recording_playback();
            g_recwin.items.erase(g_recwin.items.begin() + i);
            if (i < row)
                --row;
            if (g_recwin.copied == i)
                g_recwin.copied = -1;
            else if (g_recwin.copied > i)
                --g_recwin.copied;
            if (g_recwin.selected == i)
                g_recwin.selected = -1;
            else if (g_recwin.selected > i)
                --g_recwin.selected;
            break;
        }
    }
    g_recwin.items[(size_t)row].path = new_path;
    g_recwin.items[(size_t)row].name = recwin_to_utf8(new_filename);
    g_recwin.selected = row;
    recwin_cancel_rename(false);
    recwin_clear_inline();
    clamp_recwin_scroll();
    g_recwin.status = "Renamed: " + recwin_to_utf8(old_filename) + " -> " +
                      recwin_to_utf8(new_filename);
    return true;
}

static void recwin_commit_rename()
{
    if (!g_recwin.renaming)
        return;
    int row = g_recwin.rename_row;
    if (row < 0 || row >= (int)g_recwin.items.size()) {
        recwin_cancel_rename(false);
        return;
    }
    std::wstring trimmed = recwin_trim_name(g_recwin.rename_input);
    if (trimmed.empty()) {
        g_recwin.status = "Enter a name for the recording";
        return;
    }
    if (recwin_name_has_invalid_chars(trimmed)) {
        g_recwin.status = "A name cannot contain \\ / : * ? \" < > |";
        return;
    }
    const std::wstring old_filename =
        recwin_filename_from_path(g_recwin.items[(size_t)row].path);
    const std::wstring new_filename = recwin_build_rename_filename(trimmed, old_filename);
    if (new_filename == old_filename) {
        recwin_cancel_rename(false);
        g_recwin.status.clear();
        return;
    }
    if (recwin_filename_exists(g_recwin.items, row, new_filename)) {
        g_recwin.renaming = false;
        g_recwin.rename_input.clear();
        g_recwin.rename_target = new_filename;
        g_recwin.inline_action = REC_INLINE_RENAME_EXISTS;
        g_recwin.inline_row = row;
        g_recwin.hover_confirm = -1;
        g_recwin.pressed_confirm = -1;
        g_recwin.status = "A recording named " + recwin_to_utf8(new_filename) +
                          " already exists";
        return;
    }
    recwin_apply_rename(row, new_filename, false);
}

static void recwin_apply_delete()
{
    int row = g_recwin.inline_row;
    if (row < 0 || row >= (int)g_recwin.items.size()) {
        recwin_clear_inline();
        return;
    }
    const RecordingEntry e = g_recwin.items[(size_t)row];
    if (g_rec_playing && g_rec_playing_path == e.path)
        stop_recording_playback();
    if (!recwin_delete_file(e.path)) {
        recwin_clear_inline();
        g_recwin.status = "Could not delete the recording";
        return;
    }
    g_recwin.items.erase(g_recwin.items.begin() + row);
    if (g_recwin.copied == row)
        g_recwin.copied = -1;
    else if (g_recwin.copied > row)
        --g_recwin.copied;
    if (g_recwin.selected == row)
        g_recwin.selected = -1;
    else if (g_recwin.selected > row)
        --g_recwin.selected;
    recwin_clear_inline();
    clamp_recwin_scroll();
    g_recwin.status = "Deleted: " + e.name;
}

static void paint_recordings_window(HDC dc)
{
    const Theme& theme = *g_host.theme;
    const int win_w = g_recwin.embedded ? 960 : kRecWinW;
    const int win_h = g_recwin.embedded ? 824 : kRecWinH;
    const int vis_max = recwin_visible_rows();
    const int row_w = recwin_row_w();
    const int copy_l = g_recwin.embedded ? 760 : 368;
    const int play_l = g_recwin.embedded ? 824 : 432;
    RECT all = { 0, 0, recwin_px((float)win_w), recwin_px((float)win_h) };
    HBRUSH bg = CreateSolidBrush(theme.bg);
    FillRect(dc, &all, bg);
    DeleteObject(bg);

    g_host.fill_round(dc, 16, 6, (float)(win_w - 16), 70, 8, theme.card, &theme.card_border);
    g_host.draw_text(dc, "Recent recordings", 32, 8, 400, 34,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, *g_host.header_font, theme.text);
    g_host.draw_text(dc, "Play to listen, or copy to the clipboard.", 32, 42, 410, 16,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, *g_host.small_font, theme.text2);
    g_host.draw_plain_button(dc, g_recwin.embedded ? 848 : 464, 23,
                             g_recwin.embedded ? 928 : 528, 53, "Close",
                             g_recwin.close_hover, g_recwin.close_pressed, false);
    g_host.fill_round(dc, 16, 78, (float)(win_w - 16), g_recwin.embedded ? 790.0f : 526.0f, 8,
                      theme.card, &theme.card_border);

    int count = (int)g_recwin.items.size();
    if (count == 0) {
        g_host.draw_text(dc, "No recordings yet.", kRecWinRowX, kRecWinListY + 10,
                         row_w, 20, DT_LEFT | DT_VCENTER | DT_SINGLELINE,
                         *g_host.small_font, theme.text2);
    } else {
        int visible = count - g_recwin.scroll;
        if (visible > vis_max)
            visible = vis_max;
        for (int slot = 0; slot < visible; slot++) {
            int idx = g_recwin.scroll + slot;
            int y = kRecWinListY + slot * kRecWinRowPitch;
            bool active = (g_recwin.hover == idx || g_recwin.pressed == idx);
            if (active) {
                COLORREF fill = g_recwin.pressed == idx ? theme.control_pressed
                                : theme.control_hover;
                g_host.fill_round(dc, (float)kRecWinRowX, (float)y,
                                  (float)(kRecWinRowX + row_w), (float)(y + kRecWinRowH),
                                  6, fill, nullptr);
            }
            const RecordingEntry& e = g_recwin.items[idx];
            if (HICON file_icon = recording_file_icon())
                DrawIconEx(dc, recwin_px((float)(kRecWinRowX + 2)),
                           recwin_px((float)(y + 7)), file_icon, recwin_px(32.0f),
                           recwin_px(32.0f), 0, nullptr, DI_NORMAL);
            bool playing = g_rec_playing && g_rec_playing_path == e.path;
            if (g_recwin.copied == idx)
                g_host.fill_round(dc, (float)kRecWinRowX, (float)y, (float)(kRecWinRowX + 3),
                                  (float)(y + kRecWinRowH), 1.5f, theme.accent, nullptr);
            else if (playing)
                g_host.fill_round(dc, (float)kRecWinRowX, (float)y, (float)(kRecWinRowX + 3),
                                  (float)(y + kRecWinRowH), 1.5f, theme.green, nullptr);
            const bool renaming_row = g_recwin.renaming && g_recwin.rename_row == idx;
            const bool delete_confirm =
                g_recwin.inline_action == REC_INLINE_DELETE && g_recwin.inline_row == idx;
            const bool rename_confirm =
                g_recwin.inline_action == REC_INLINE_RENAME_EXISTS && g_recwin.inline_row == idx;
            if (delete_confirm || rename_confirm) {
                std::string title;
                std::string detail;
                if (delete_confirm) {
                    title = "Delete \"" + e.name + "\"?";
                    detail = "This cannot be undone.";
                } else {
                    title = "Replace \"" + recwin_to_utf8(g_recwin.rename_target) + "\"?";
                    detail = "A recording with that name already exists.";
                }
                g_host.draw_text(dc, title, kRecWinRowX + 42, y + 4, row_w - 198, 22,
                                 DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS,
                                 *g_host.font, theme.text);
                g_host.draw_text(dc, detail, kRecWinRowX + 42, y + 24, row_w - 198, 16,
                                 DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS,
                                 *g_host.small_font, theme.red);
                g_host.draw_plain_button(dc, copy_l, y + 8, copy_l + 56, y + 38, "Cancel",
                                         g_recwin.hover_confirm == 0,
                                         g_recwin.pressed_confirm == 0, false);
                g_host.draw_action_button(dc, play_l, y + 8, play_l + 76, y + 38,
                                          delete_confirm ? "Delete" : "Replace", theme.red,
                                          g_recwin.hover_confirm == 1,
                                          g_recwin.pressed_confirm == 1);
            } else {
                if (renaming_row) {
                    std::wstring ext = recwin_extract_extension(
                        recwin_filename_from_path(e.path));
                    std::string edit =
                        recwin_to_utf8(g_recwin.rename_input) + recwin_to_utf8(ext) + "|";
                    g_host.fill_round(dc, (float)(kRecWinRowX + 38), (float)(y + 4),
                                      (float)(copy_l - 8), (float)(y + 28), 4, theme.control,
                                      &theme.accent);
                    g_host.draw_text(dc, edit, kRecWinRowX + 42, y + 4, row_w - 198, 24,
                                     DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS,
                                     *g_host.font, theme.text);
                } else {
                    g_host.draw_text(dc, e.name, kRecWinRowX + 42, y + 4, row_w - 198, 22,
                                     DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS,
                                     *g_host.font, theme.text);
                }
                g_host.draw_text(dc, e.meta, kRecWinRowX + 42, y + 24, row_w - 198, 16,
                                 DT_LEFT | DT_VCENTER | DT_SINGLELINE, *g_host.small_font,
                                 theme.text2);
                g_host.draw_plain_button(dc, copy_l, y + 8, copy_l + 56, y + 38, "Copy",
                                         g_recwin.hover_copy == idx,
                                         g_recwin.pressed_copy == idx, false);
                if (playing) {
                    g_host.draw_plain_button(dc, play_l, y + 8, play_l + 76, y + 38, "Stop",
                                             g_recwin.hover_play == idx,
                                             g_recwin.pressed_play == idx, false);
                } else {
                    g_host.draw_action_button(dc, play_l, y + 8, play_l + 76, y + 38, "Play",
                                              theme.accent, g_recwin.hover_play == idx,
                                              g_recwin.pressed_play == idx);
                }
            }
            if (slot < visible - 1)
                g_host.fill_round(dc, (float)(kRecWinRowX + 12),
                                  (float)(y + kRecWinRowPitch - 1),
                                  (float)(kRecWinRowX + row_w - 12),
                                  (float)(y + kRecWinRowPitch), 0, theme.card_border, nullptr);
        }
        if (recwin_has_scrollbar(count, vis_max)) {
            float sx = (float)recwin_scroll_x();
            float sw = (float)kRecWinScrollW;
            g_host.fill_round(dc, sx, (float)kRecWinScrollTop, sx + sw,
                              (float)(kRecWinScrollTop + vis_max * kRecWinRowPitch), sw * 0.5f,
                              theme.track, nullptr);
            int thumb_h = recwin_scroll_thumb_h(count, vis_max);
            int thumb_y = recwin_scroll_thumb_y(count, g_recwin.scroll, vis_max);
            g_host.fill_round(dc, sx, (float)thumb_y, sx + sw, (float)(thumb_y + thumb_h),
                              sw * 0.5f, theme.text2, nullptr);
        }
    }

    bool has_status = !g_recwin.status.empty();
    char footer[160];
    if (has_status) {
        snprintf(footer, sizeof(footer), "%s", g_recwin.status.c_str());
    } else if (count > vis_max) {
        int first = g_recwin.scroll + 1;
        int last = g_recwin.scroll + vis_max;
        if (last > count)
            last = count;
        const char* more = last < count ? " - scroll for more" : "";
        snprintf(footer, sizeof(footer), "Showing %d-%d of %d recordings%s", first, last,
                 count, more);
    } else {
        snprintf(footer, sizeof(footer), "%d recording%s", count, count == 1 ? "" : "s");
    }
    g_host.draw_text(dc, footer, 28, g_recwin.embedded ? 796 : 538, win_w - 56, 18,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS,
                     has_status ? *g_host.small_bold_font : *g_host.small_font,
                     has_status ? theme.accent : theme.text2);
}

static LRESULT CALLBACK recordings_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT client;
        GetClientRect(hwnd, &client);
        HDC mem = CreateCompatibleDC(hdc);
        HBITMAP bmp = CreateCompatibleBitmap(hdc, client.right, client.bottom);
        HGDIOBJ old = SelectObject(mem, bmp);
        if (g_recwin.embedded) {
            HBRUSH bg = CreateSolidBrush(g_host.theme->bg);
            FillRect(mem, &client, bg);
            DeleteObject(bg);
            SetViewportOrgEx(mem, recwin_px((float)kRecEmbedOffX),
                             recwin_px((float)kRecEmbedOffY), nullptr);
        }
        IntersectClipRect(mem, ps.rcPaint.left, ps.rcPaint.top, ps.rcPaint.right,
                          ps.rcPaint.bottom);
        ui_text_set_clip(&ps.rcPaint);
        paint_recordings_window(mem);
        ui_text_set_clip(nullptr);
        if (g_recwin.embedded)
            SetViewportOrgEx(mem, 0, 0, nullptr);
        BitBlt(hdc, ps.rcPaint.left, ps.rcPaint.top, ps.rcPaint.right - ps.rcPaint.left,
               ps.rcPaint.bottom - ps.rcPaint.top, mem, ps.rcPaint.left, ps.rcPaint.top,
               SRCCOPY);
        SelectObject(mem, old);
        DeleteObject(bmp);
        DeleteDC(mem);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_MOUSEMOVE: {
        int x = recwin_logical_x((short)LOWORD(lp));
        int y = recwin_logical_y((short)HIWORD(lp));
        TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
        TrackMouseEvent(&tme);
        if (g_recwin.scroll_dragging) {
            g_recwin.scroll = recwin_scroll_from_y(y, (int)g_recwin.items.size(), recwin_visible_rows());
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        bool close = recwin_close_hit(x, y, g_recwin.embedded);
        if (g_recwin.inline_action != REC_INLINE_NONE) {
            int hc = recwin_confirm_hit(x, y, g_recwin.inline_row, g_recwin.scroll,
                                        recwin_visible_rows(), g_recwin.embedded);
            if (g_recwin.pressed_confirm >= 0 && hc != g_recwin.pressed_confirm)
                hc = -1;
            if (hc != g_recwin.hover_confirm || close != g_recwin.close_hover) {
                g_recwin.hover_confirm = hc;
                g_recwin.close_hover = close;
                g_recwin.hover = -1;
                g_recwin.hover_play = -1;
                g_recwin.hover_copy = -1;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        int count = (int)g_recwin.items.size();
        int row = recwin_row_at(x, y, count, g_recwin.scroll, recwin_visible_rows(), recwin_row_w());
        if (g_recwin.pressed >= 0 && row != g_recwin.pressed)
            row = -1;
        int hp = (row >= 0 && recwin_play_hit(x, y, row, g_recwin.scroll, recwin_visible_rows(), g_recwin.embedded)) ? row : -1;
        if (g_recwin.pressed_play >= 0 && hp != g_recwin.pressed_play)
            hp = -1;
        int hc = (row >= 0 && recwin_copy_hit(x, y, row, g_recwin.scroll, recwin_visible_rows(), g_recwin.embedded)) ? row : -1;
        if (g_recwin.pressed_copy >= 0 && hc != g_recwin.pressed_copy)
            hc = -1;
        if (row != g_recwin.hover || close != g_recwin.close_hover ||
            hp != g_recwin.hover_play || hc != g_recwin.hover_copy) {
            g_recwin.hover = row;
            g_recwin.close_hover = close;
            g_recwin.hover_play = hp;
            g_recwin.hover_copy = hc;
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        g_recwin.hover = -1;
        g_recwin.hover_play = -1;
        g_recwin.hover_copy = -1;
        g_recwin.hover_confirm = -1;
        g_recwin.close_hover = false;
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    case WM_LBUTTONDOWN: {
        int x = recwin_logical_x((short)LOWORD(lp));
        int y = recwin_logical_y((short)HIWORD(lp));
        int count = (int)g_recwin.items.size();
        if (recwin_close_hit(x, y, g_recwin.embedded)) {
            g_recwin.close_pressed = true;
            SetCapture(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (recwin_scrollbar_hit(x, y, count, recwin_scroll_x(), recwin_visible_rows())) {
            if (g_recwin.inline_action != REC_INLINE_NONE) {
                recwin_clear_inline();
                g_recwin.status.clear();
            }
            g_recwin.scroll_dragging = true;
            g_recwin.scroll = recwin_scroll_from_y(y, count, recwin_visible_rows());
            SetCapture(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (g_recwin.inline_action != REC_INLINE_NONE) {
            int hit = recwin_confirm_hit(x, y, g_recwin.inline_row, g_recwin.scroll,
                                         recwin_visible_rows(), g_recwin.embedded);
            if (hit >= 0) {
                g_recwin.pressed_confirm = hit;
                SetCapture(hwnd);
            } else {
                bool was_delete = g_recwin.inline_action == REC_INLINE_DELETE;
                recwin_clear_inline();
                g_recwin.status = was_delete ? "Delete canceled" : "Rename canceled";
            }
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        int row = recwin_row_at(x, y, count, g_recwin.scroll, recwin_visible_rows(), recwin_row_w());
        if (g_recwin.renaming) {
            if (row == g_recwin.rename_row) {
                int ry = recwin_slot_row_y(row, g_recwin.scroll, recwin_visible_rows());
                const int edit_r = g_recwin.embedded ? 752 : 360;
                if (x >= kRecWinRowX + 38 && x <= edit_r && y >= ry + 4 && y <= ry + 28)
                    return 0;
            }
            recwin_cancel_rename(true);
        }
        if (row >= 0) {
            g_recwin.selected = row;
            g_recwin.hover = row;
            if (recwin_play_hit(x, y, row, g_recwin.scroll, recwin_visible_rows(), g_recwin.embedded))
                g_recwin.pressed_play = row;
            else if (recwin_copy_hit(x, y, row, g_recwin.scroll, recwin_visible_rows(), g_recwin.embedded))
                g_recwin.pressed_copy = row;
            else
                g_recwin.pressed = row;
            SetCapture(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    }
    case WM_LBUTTONUP: {
        int x = recwin_logical_x((short)LOWORD(lp));
        int y = recwin_logical_y((short)HIWORD(lp));
        int count = (int)g_recwin.items.size();
        if (g_recwin.scroll_dragging) {
            g_recwin.scroll_dragging = false;
            g_recwin.scroll = recwin_scroll_from_y(y, count, recwin_visible_rows());
            if (GetCapture() == hwnd)
                ReleaseCapture();
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (g_recwin.pressed_confirm >= 0) {
            int which = g_recwin.pressed_confirm;
            int hit = recwin_confirm_hit(x, y, g_recwin.inline_row, g_recwin.scroll,
                                         recwin_visible_rows(), g_recwin.embedded);
            int action = g_recwin.inline_action;
            int row = g_recwin.inline_row;
            g_recwin.pressed_confirm = -1;
            if (GetCapture() == hwnd)
                ReleaseCapture();
            if (hit == which) {
                if (which == 0) {
                    recwin_clear_inline();
                    g_recwin.status = action == REC_INLINE_DELETE ? "Delete canceled"
                                                                  : "Rename canceled";
                } else if (action == REC_INLINE_DELETE) {
                    recwin_apply_delete();
                } else if (action == REC_INLINE_RENAME_EXISTS) {
                    recwin_apply_rename(row, g_recwin.rename_target, true);
                }
            }
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        bool close_click = g_recwin.close_pressed && recwin_close_hit(x, y, g_recwin.embedded);
        int play_row = g_recwin.pressed_play;
        bool play_click = play_row >= 0 && recwin_play_hit(x, y, play_row, g_recwin.scroll, recwin_visible_rows(), g_recwin.embedded);
        int copy_row = g_recwin.pressed_copy;
        bool copy_click = copy_row >= 0 && recwin_copy_hit(x, y, copy_row, g_recwin.scroll, recwin_visible_rows(), g_recwin.embedded);
        int pressed = g_recwin.pressed;
        bool row_click = pressed >= 0 && recwin_row_at(x, y, count, g_recwin.scroll, recwin_visible_rows(), recwin_row_w()) == pressed;
        g_recwin.close_pressed = false;
        g_recwin.pressed = -1;
        g_recwin.pressed_play = -1;
        g_recwin.pressed_copy = -1;
        if (GetCapture() == hwnd)
            ReleaseCapture();
        if (close_click) {
            DestroyWindow(hwnd);
            return 0;
        }
        if (play_click && play_row < count) {
            g_recwin.selected = play_row;
            recwin_toggle_playback(play_row);
        } else if ((copy_click || row_click) && pressed < count) {
            int copy_idx = copy_click ? copy_row : pressed;
            if (copy_idx >= 0 && copy_idx < count) {
                const RecordingEntry& e = g_recwin.items[(size_t)copy_idx];
                if (copy_file_to_clipboard(hwnd, e.path)) {
                    g_recwin.copied = copy_idx;
                    g_recwin.status = "Copied: " + e.name +
                                      "  -  press Ctrl+V to paste";
                } else {
                    g_recwin.status = "Could not copy the recording to the clipboard";
                }
            }
        }
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    case WM_LBUTTONDBLCLK: {
        int x = recwin_logical_x((short)LOWORD(lp));
        int y = recwin_logical_y((short)HIWORD(lp));
        int count = (int)g_recwin.items.size();
        if (g_recwin.inline_action != REC_INLINE_NONE || g_recwin.renaming ||
            recwin_close_hit(x, y, g_recwin.embedded) ||
            recwin_scrollbar_hit(x, y, count, recwin_scroll_x(), recwin_visible_rows()))
            return 0;
        int row = recwin_row_at(x, y, count, g_recwin.scroll, recwin_visible_rows(),
                                recwin_row_w());
        if (row < 0 || row >= count)
            return 0;
        if (recwin_copy_hit(x, y, row, g_recwin.scroll, recwin_visible_rows(),
                            g_recwin.embedded))
            return 0;
        g_recwin.selected = row;
        g_recwin.hover = row;
        recwin_toggle_playback(row);
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    case WM_CAPTURECHANGED:
        g_recwin.pressed = -1;
        g_recwin.pressed_play = -1;
        g_recwin.pressed_copy = -1;
        g_recwin.pressed_confirm = -1;
        g_recwin.scroll_dragging = false;
        g_recwin.close_pressed = false;
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    case WM_TIMER:
        if (wp == 1 && g_rec_playing) {
            if (!recording_player_is_playing()) {
                recording_player_stop();
                g_rec_playing = false;
                g_rec_playing_path.clear();
                g_recwin.status = "Playback finished";
                InvalidateRect(hwnd, nullptr, FALSE);
            }
        }
        return 0;
    case WM_MOUSEWHEEL: {
        if (g_recwin.inline_action != REC_INLINE_NONE) {
            recwin_clear_inline();
            g_recwin.status.clear();
        }
        int delta = GET_WHEEL_DELTA_WPARAM(wp);
        if (delta > 0)
            g_recwin.scroll--;
        else if (delta < 0)
            g_recwin.scroll++;
        clamp_recwin_scroll();
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    case WM_KEYDOWN: {
        if (wp == VK_ESCAPE) {
            if (g_recwin.inline_action != REC_INLINE_NONE) {
                bool was_delete = g_recwin.inline_action == REC_INLINE_DELETE;
                recwin_clear_inline();
                g_recwin.status = was_delete ? "Delete canceled" : "Rename canceled";
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            if (g_recwin.renaming) {
                recwin_cancel_rename(true);
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            DestroyWindow(hwnd);
            return 0;
        }
        int count = (int)g_recwin.items.size();
        int target_row = (g_recwin.hover >= 0 && g_recwin.hover < count)
                             ? g_recwin.hover
                             : g_recwin.selected;
        if (wp == VK_F2) {
            if (!g_recwin.renaming && g_recwin.inline_action == REC_INLINE_NONE &&
                target_row >= 0 && target_row < count) {
                recwin_start_rename(target_row);
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        if (wp == VK_DELETE) {
            if (!g_recwin.renaming && g_recwin.inline_action == REC_INLINE_NONE &&
                target_row >= 0 && target_row < count) {
                g_recwin.inline_action = REC_INLINE_DELETE;
                g_recwin.inline_row = target_row;
                g_recwin.selected = target_row;
                g_recwin.hover_confirm = -1;
                g_recwin.pressed_confirm = -1;
                g_recwin.status = "Delete \"" +
                                  g_recwin.items[(size_t)target_row].name + "\"?";
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        if (g_recwin.renaming && g_recwin.inline_action == REC_INLINE_NONE &&
            wp == VK_RETURN) {
            recwin_commit_rename();
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        return 0;
    }
    case WM_CHAR:
        if (g_recwin.renaming && g_recwin.inline_action == REC_INLINE_NONE) {
            wchar_t c = (wchar_t)wp;
            if (c == L'\r' || c == L'\n') {
                recwin_commit_rename();
            } else if (c == 8 || c == 127) {
                if (!g_recwin.rename_input.empty())
                    g_recwin.rename_input.pop_back();
            } else if (c == 27) {
                recwin_cancel_rename(true);
            } else if (c >= 32 && g_recwin.rename_input.size() < 120) {
                g_recwin.rename_input.push_back(c);
            }
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        return 0;
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        KillTimer(hwnd, 1);
        stop_recording_playback();
        if (g_rec_file_icon) {
            DestroyIcon(g_rec_file_icon);
            g_rec_file_icon = nullptr;
        }
        g_recwin.hwnd = nullptr;
        g_recwin.embedded = false;
        return 0;
    }
    return DefWindowProcA(hwnd, msg, wp, lp);
}

void open_recordings_window(HWND owner, const RecordingsHost& host)
{
#ifdef LIGHTAPO_TEST_RENDER
    if (g_test_flow_mode) {
        g_test_opened_window = "recordings";
        return;
    }
#endif
    g_host = host;
    if (g_recwin.hwnd && IsWindow(g_recwin.hwnd)) {
        load_recordings_list();
        if (g_recwin.embedded) {
            SetWindowPos(g_recwin.hwnd, HWND_TOP, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            SetFocus(g_recwin.hwnd);
        } else {
            ShowWindow(g_recwin.hwnd, SW_SHOW);
            SetForegroundWindow(g_recwin.hwnd);
        }
        InvalidateRect(g_recwin.hwnd, nullptr, FALSE);
        return;
    }
    load_recordings_list();
    HINSTANCE inst = (HINSTANCE)GetWindowLongPtrA(owner, GWLP_HINSTANCE);
    static bool registered = false;
    const std::string rec_class = lighteq_dev_class_a("LightAPORecordings");
    if (!registered) {
        WNDCLASSA wc;
        memset(&wc, 0, sizeof(wc));
        wc.style = CS_DBLCLKS;
        wc.lpfnWndProc = recordings_proc;
        wc.hInstance = inst;
        wc.hIcon = g_host.icon_big ? g_host.icon_big : LoadIconW(nullptr, (LPCWSTR)IDI_APPLICATION);
        wc.hCursor = LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW);
        wc.hbrBackground = nullptr;
        wc.lpszClassName = rec_class.c_str();
        if (!RegisterClassA(&wc))
            return;
        registered = true;
    }
    DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN;
    RECT rc = { 0, 0, recwin_px((float)kRecWinW), recwin_px((float)kRecWinH) };
    AdjustWindowRect(&rc, style, FALSE);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    int x, y;
    RECT wr;
    if (owner && IsWindowVisible(owner) && GetWindowRect(owner, &wr)) {
        x = wr.left + (wr.right - wr.left - w) / 2;
        y = wr.top + (wr.bottom - wr.top - h) / 2;
    } else {
        RECT work;
        SystemParametersInfoA(SPI_GETWORKAREA, 0, &work, 0);
        x = work.left + (work.right - work.left - w) / 2;
        y = work.top + (work.bottom - work.top - h) / 2;
    }
    const bool embedded = g_host.embedded_windows && owner && IsWindowVisible(owner);
    HWND dlg = nullptr;
    if (embedded) {
        RECT client;
        GetClientRect(owner, &client);
        dlg = CreateWindowExA(0, rec_class.c_str(), "LightAPO - Recent recordings",
                              WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN, 0, 0, client.right,
                              client.bottom, owner, nullptr, inst, nullptr);
    } else {
        dlg = CreateWindowExA(WS_EX_DLGMODALFRAME, rec_class.c_str(),
                              "LightAPO - Recent recordings", style, x, y, w, h,
                              owner, nullptr, inst, nullptr);
    }
    if (!dlg)
        return;
    g_recwin.hwnd = dlg;
    g_recwin.embedded = embedded;
    if (!embedded) {
        if (g_host.icon_big)
            SendMessageA(dlg, WM_SETICON, ICON_BIG, (LPARAM)g_host.icon_big);
        if (g_host.icon_small)
            SendMessageA(dlg, WM_SETICON, ICON_SMALL, (LPARAM)g_host.icon_small);
        if (g_host.style_title_bar)
            g_host.style_title_bar(dlg);
    }
    if (embedded)
        SetWindowPos(dlg, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    ShowWindow(dlg, SW_SHOW);
    if (embedded)
        SetFocus(dlg);
    else
        SetForegroundWindow(dlg);
    UpdateWindow(dlg);
    SetTimer(dlg, 1, 250, nullptr);
}

HWND recordings_window_hwnd()
{
    return g_recwin.embedded ? g_recwin.hwnd : nullptr;
}
