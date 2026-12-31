/* Presentation only. Never load a tape or alter a session from the INI. */
#include "session.h"
static const char *names[] = {"Console", "Printer", "Drives", "Library", "Listing", "Debugger"};
static HWND windows[VIEW_COUNT];
static RECT defaults[VIEW_COUNT];
static int maximized[VIEW_COUNT];
static char ini[MAX_PATH];
static int reset;
int workspace;
static WINDOWPLACEMENT manual[VIEW_COUNT];
static void save_floating(int id)
{
    HWND w = windows[id];
    if (manual[id].length)
        return;
    manual[id].length = sizeof(WINDOWPLACEMENT);
    if (!GetWindowPlacement(w, &manual[id]))
        manual[id].length = 0;
    else if (!IsWindowVisible(w))
        manual[id].showCmd = SW_HIDE;
}
static int managed(int i) { return i == V_DESK || i == V_PAPER || i == V_DRIVES || i == V_DEBUG; }
static const char section[] = "View";
int pref_read(const char *key, int fallback, int low, int high)
{
    char buf[32], *end;
    long v;
    if (!ini[0] || !GetPrivateProfileString(section, key, "", buf, sizeof buf, ini))
        return fallback;
    v = strtol(buf, &end, 10);
    return end == buf || *end || v < low || v > high ? fallback : (int)v;
}
/* Accumulate key=value strings and replace the section once on exit.
   Rewriting the file per setting is very slow on a real floppy drive. */
static char settings[1536 + RECENTS * (MAX_PATH + 24)];
static size_t used;
static void store(const char *key, const char *value)
{
    size_t len = strlen(key) + strlen(value) + 3;
    if (used + len >= sizeof settings)
        return;
    sprintf(settings + used, "%s=%s\r\n", key, value);
    used += len;
}
void pref_write(const char *key, int value)
{
    char buf[32];
    sprintf(buf, "%d", value);
    store(key, buf);
}
int animations = 1, keep_history;
char recent[RECENTS][MAX_PATH];
int recent_type[RECENTS];

void remember(int kind, const char *path)
{
    int i;
    char copy[MAX_PATH];
    if (!keep_history || !*path || strlen(path) >= MAX_PATH || strpbrk(path, "\r\n\t"))
        return;
    strcpy(copy, path);
    for (i = 0; i < RECENTS - 1; i++)
        if (!lstrcmpi(copy, recent[i]))
            break;
    for (; i > 0; i--) {
        strcpy(recent[i], recent[i - 1]);
        recent_type[i] = recent_type[i - 1];
    }
    strcpy(recent[0], copy);
    recent_type[0] = kind;
}
static void history_settings(int save)
{
    int i;
    if (save)
        pref_write("Remember", keep_history);
    else
        keep_history = pref_read("Remember", 0, 0, 1);
    if (!keep_history)
        return;
    for (i = RECENTS - 1; i >= 0; i--) {
        char key[16], buf[MAX_PATH + 4];
        sprintf(key, "Recent%d", i);
        if (save) {
            if (recent[i][0]) {
                sprintf(buf, "%d%s", recent_type[i], recent[i]);
                store(key, buf);
            }
        } else if (GetPrivateProfileString(section, key, "", buf, sizeof buf, ini) > 1 &&
                   strchr("013", buf[0]) &&
                   ((buf[2] == ':' && buf[3] == '\\') || (buf[1] == '\\' && buf[2] == '\\')))
            remember(buf[0] - '0', buf + 1);
    }
}
void views_init(void)
{
    char *p;
    DWORD n = GetModuleFileName(NULL, ini, sizeof ini);
    if (!n || n >= sizeof ini || !(p = strrchr(ini, '\\')) || p - ini >= (int)sizeof ini - 11) {
        ini[0] = 0;
        return;
    }
    strcpy(p + 1, "URAL1.INI");
    history_settings(0);
}
static void position(int id, int restore)
{
    static const int mw[] = {600, 424, 424, 600, 600, 424}, mh[] = {400, 164, 398, 300, 300, 440};
    RECT area, r = defaults[id];
    int x = r.left, y = r.top, w = r.right - x, h = r.bottom - y, m = id == V_DESK;
    char buf[100], extra;
    if (restore && !reset && ini[0] &&
        GetPrivateProfileString(section, names[id], "", buf, sizeof buf, ini)) {
        int a, b, c, d, e;
        if (sscanf(buf, "%6d,%6d,%6d,%6d,%1d%c", &a, &b, &c, &d, &e, &extra) == 5 && c >= mw[id] &&
            d >= mh[id] && e <= 1) {
            x = a;
            y = b;
            w = c;
            h = d;
            m = id != V_DRIVES && e;
        }
    }
    if (!SystemParametersInfo(SPI_GETWORKAREA, 0, &area, 0))
        SetRect(&area, 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
    w = min(w, area.right - area.left);
    h = min(h, area.bottom - area.top);
    x = max(area.left, min(x, area.right - w));
    y = max(area.top, min(y, area.bottom - h));
    maximized[id] = m;
    MoveWindow(windows[id], x, y, w, h, TRUE);
}
void view_attach(HWND w, int id)
{
    windows[id] = w;
    GetWindowRect(w, &defaults[id]);
    position(id, 1);
    if (workspace && managed(id))
        save_floating(id);
}
static void tile(int id, int x, int y, int width, int height)
{
    HWND w = windows[id];
    if (IsZoomed(w) || IsIconic(w))
        ShowWindow(w, SW_RESTORE);
    MoveWindow(w, x, y, width, height, TRUE);
    ShowWindow(w, SW_SHOWNOACTIVATE);
}
/* Save the floating layout just once, including windows opened between presets. */
int arrange_workspace(int mode)
{
    RECT a;
    int i, width, height, right, x;
    if (!SystemParametersInfo(SPI_GETWORKAREA, 0, &a, 0))
        SetRect(&a, 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
    width = a.right - a.left;
    height = a.bottom - a.top;
    if (mode && (width < 1024 || height < 640 ||
                 (mode == OPERATOR_DESK && (!windows[V_DRIVES] || !windows[V_PAPER])) ||
                 (mode == RESEARCH && !windows[V_DEBUG]))) {
        if (workspace)
            arrange_workspace(FLOATING);
        return 0;
    }
    for (i = 0; i < VIEW_COUNT; i++)
        if (managed(i) && windows[i]) {
            HWND w = windows[i];
            if (mode)
                save_floating(i);
            if (!mode && manual[i].length) {
                SetWindowPlacement(w, &manual[i]);
                if (manual[i].showCmd == SW_HIDE)
                    ShowWindow(w, SW_HIDE);
                manual[i].length = 0;
            }
        }
    workspace = mode;
    if (!mode)
        return 1;
    right = min(width - 600, mode == OPERATOR_DESK ? 534 : min(760, max(424, width * 42 / 100)));
    x = a.right - right;
    tile(V_DESK, a.left, a.top, width - right, height);
    if (mode == OPERATOR_DESK) {
        if (windows[V_DEBUG])
            ShowWindow(windows[V_DEBUG], SW_HIDE);
        tile(V_DRIVES, x, a.top, right, 398);
        tile(V_PAPER, x, a.top + 398, right, height - 398);
    } else {
        if (windows[V_DRIVES])
            ShowWindow(windows[V_DRIVES], SW_HIDE);
        if (windows[V_PAPER])
            ShowWindow(windows[V_PAPER], SW_HIDE);
        tile(V_DEBUG, x, a.top, right, height);
    }
    return 1;
}
int view_show(int id)
{
    return (!workspace || !managed(id)) && maximized[id] ? SW_SHOWMAXIMIZED : SW_SHOWNORMAL;
}
void views_save(void)
{
    int i;
    if (!ini[0])
        return;
    pref_write("Workspace", workspace);
    for (i = 0; i < VIEW_COUNT; i++) {
        WINDOWPLACEMENT wp;
        char buf[100];
        RECT r;
        wp.length = sizeof wp;
        if (windows[i] && GetWindowPlacement(windows[i], &wp)) {
            if (manual[i].length)
                wp = manual[i];
            r = wp.rcNormalPosition;
            sprintf(buf, "%ld,%ld,%ld,%ld,%d", r.left, r.top, r.right - r.left, r.bottom - r.top,
                    wp.showCmd == SW_SHOWMAXIMIZED || (wp.showCmd == SW_HIDE && maximized[i]) ||
                        !!(wp.flags & WPF_RESTORETOMAXIMIZED));
        } else if (reset || !GetPrivateProfileString(section, names[i], "", buf, sizeof buf, ini))
            continue;
        store(names[i], buf);
    }
    history_settings(1);
    /* Avoid the Win95 profile cache retaining an old section across disk changes. */
    {
        FILE *out = fopen(ini, "wb");
        if (out) {
            fputs("[View]\r\n", out);
            fwrite(settings, 1, used, out);
            fclose(out);
        }
    }
    used = 0;
}
void views_reset(void)
{
    int i;
    arrange_workspace(FLOATING);
    reset = 1;
    for (i = 0; i < VIEW_COUNT; i++)
        if (windows[i]) {
            int visible = IsWindowVisible(windows[i]);
            if (visible)
                ShowWindow(windows[i], SW_RESTORE);
            position(i, 0);
            if (visible)
                ShowWindow(windows[i], view_show(i));
        }
}
int source_view(HWND source)
{
    while (source) {
        int i;
        for (i = 0; i < VIEW_COUNT; i++)
            if (windows[i] == source)
                return i;
        source = GetParent(source);
    }
    return V_DESK;
}

static BOOL CALLBACK find_proc(HWND w, UINT msg, WPARAM wp, LPARAM lp)
{
    static Search *request;
    if (msg == WM_INITDIALOG) {
        int i;
        request = (Search *)lp;
        SetWindowText(w, request->title);
        SetDlgItemText(w, 81, request->label);
        SetDlgItemText(w, 82, request->value);
        SendDlgItemMessage(w, 82, EM_LIMITTEXT, sizeof request->value - 1, 0);
        SetDlgItemText(w, 85, request->hint);
        if (request->choices) {
            for (i = 0; request->choices[i]; i++)
                SendDlgItemMessage(w, 84, CB_ADDSTRING, 0, (LPARAM)request->choices[i]);
            SendDlgItemMessage(w, 84, CB_SETCURSEL, request->mode, 0);
        } else {
            ShowWindow(GetDlgItem(w, 83), SW_HIDE);
            ShowWindow(GetDlgItem(w, 84), SW_HIDE);
            if (request->jump)
                SetDlgItemText(w, IDOK, "Go");
        }
        ShowWindow(w, SW_SHOW);
        UpdateWindow(w);
        return TRUE;
    }
    if (msg == WM_COMMAND && LOWORD(wp) == IDCANCEL) {
        EndDialog(w, 0);
        return TRUE;
    }
    if (msg == WM_COMMAND && LOWORD(wp) == IDOK) {
        Search candidate = *request;
        const char *error;
        if (request->choices)
            candidate.mode = SendDlgItemMessage(w, 84, CB_GETCURSEL, 0, 0);
        if (candidate.mode == CB_ERR)
            return TRUE;
        GetDlgItemText(w, 82, candidate.value, sizeof candidate.value);
        error = !*candidate.value    ? "Enter a value."
                : candidate.validate ? candidate.validate(&candidate)
                                     : NULL;
        if (error) {
            SetDlgItemText(w, 85, error);
            SendDlgItemMessage(w, 82, EM_SETSEL, 0, -1);
            SetFocus(GetDlgItem(w, 82));
        } else {
            *request = candidate;
            EndDialog(w, 1);
        }
        return TRUE;
    }
    return FALSE;
}
int request_search(HWND owner, Search *request)
{
    return DialogBoxParam(GetModuleHandle(NULL), MAKEINTRESOURCE(80), owner, find_proc,
                          (LPARAM)request) == 1;
}
