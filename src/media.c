#include "library.h"
#include <stddef.h>
#include <commdlg.h>
const char *program_names[PROGRAMS] = {
    "Division",           "Addition",           "Loop",
    "Film demonstration", "Magnetic recording", "Magnetic playback"};
static HWND drives, info[3], buttons[10];
static HWND boxes[2];
static int band_half = 20;
static int band_center[2] = {76, 210};
static void repaint_band(int mag)
{
    RECT r;
    GetClientRect(drives, &r);
    r.left = 22;
    r.right -= 22;
    r.top = band_center[mag] - band_half;
    r.bottom = band_center[mag] + band_half;
    InvalidateRect(drives, &r, FALSE);
}

static int protected_tape;
static struct ural1 *const m = &run.cpu;
static char previous[3][360];

static int error(HWND parent, const char *s)
{
    MessageBox(parent, s, "Ural-1", MB_ICONEXCLAMATION | MB_OK);
    return 0;
}
int choose_file(HWND owner, char *path, int kind, int save)
{
    OPENFILENAME of;
    static const char *filters[] = {
        "Punched tape (*.upt)\0*.upt\0All files\0*.*\0",
        "Magnetic tape (*.umt)\0*.umt\0All files\0*.*\0", "Text (*.txt)\0*.txt\0All files\0*.*\0",
        "Session (*.u1s)\0*.u1s\0All files\0*.*\0", "Drum (*.mem)\0*.mem\0All files\0*.*\0"};
    static const char *ext[] = {"upt", "umt", "txt", "u1s", "mem"};
    int ok;
    memset(&of, 0, sizeof of);
    of.lStructSize = offsetof(OPENFILENAME, lpTemplateName) + sizeof of.lpTemplateName;
    of.hwndOwner = owner;
    of.lpstrFilter = filters[kind];
    of.lpstrFile = path;
    of.nMaxFile = MAX_PATH;
    of.lpstrDefExt = ext[kind];
    of.Flags = OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST |
               (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
    ok = save ? GetSaveFileName(&of) : GetOpenFileName(&of);
    if (!ok && CommDlgExtendedError())
        error(owner, "Cannot open the file dialog. Check the path.");
    return ok;
}
/* Rename within one directory. Win95 lacks ReplaceFile. Keep a recoverable
   copy until the replacement is safely in place. */
int save_file(HWND owner, const char *path, int (*writer)(FILE *))
{
    char dir[MAX_PATH], tmp[MAX_PATH], backup[MAX_PATH], msg[400], *part;
    FILE *f;
    int ok = 0, exists;
    DWORD len = GetFullPathName(path, sizeof dir, dir, &part);
    if (!len || len >= sizeof dir || !part)
        return error(owner, "Invalid output path.");
    *part = 0;
    if (!GetTempFileName(dir, "URL", 0, tmp))
        return error(owner, "Cannot create a temporary file in this directory.");
    f = fopen(tmp, "wb");
    if (f) {
        ok = writer(f) && !ferror(f);
        if (fclose(f))
            ok = 0;
    }
    exists = GetFileAttributes(path) != INVALID_FILE_ATTRIBUTES;
    if (exists && (GetFileAttributes(path) & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_READONLY)))
        ok = 0;
    if (ok && exists) {
        if (!GetTempFileName(dir, "OLD", 0, backup) || !DeleteFile(backup) ||
            !MoveFile(path, backup))
            ok = 0;
    }
    if (ok) {
        if (MoveFile(tmp, path)) {
            if (exists && !DeleteFile(backup)) {
                sprintf(msg, "Saved. Previous copy remains in %s", backup);
                error(owner, msg);
            }
            return 1;
        }
        if (exists && !MoveFile(backup, path)) {
            sprintf(msg, "Replacement failed. Recover your original file from %s", backup);
            error(owner, msg);
        }
    }
    DeleteFile(tmp);
    return error(owner, "Save failed. Check free space and write permissions.");
}
int save_zones(FILE *out)
{
    unsigned i, j;
    for (i = 0; i < m->magnetic.count; i++) {
        struct ural1_zone *z = &m->magnetic.zones[i];
        fprintf(out, "zone %04o\r\n", z->number);
        /* One line occupies one cell. Preserve the count even for mixed
           half- and full-word zones. Short overwrites can leave unused
           trailing cells which the text format cannot represent. */
        unsigned pairs = z->count - min(z->cells, z->count);
        for (j = 0; j < z->count; j++)
            fprintf(out, "%06o%s", (unsigned)z->halves[j], j < 2 * pairs && !(j % 2) ? "" : "\r\n");
    }
    return !ferror(out) && m->magnetic.count;
}
static int save_magnetic(int as)
{
    char path[MAX_PATH];
    if (!m->magnetic.count)
        return error(desk_window, "No recorded magnetic zones to save.");
    lstrcpy(path, run.detached ? "Recording.umt" : run.name[1]);
    if ((as || run.detached || !*path) && !choose_file(desk_window, path, 1, 1))
        return 0;
    if (!save_file(desk_window, path, save_zones))
        return 0;
    lstrcpy(run.name[1], path);
    run.detached = 0;
    run.changed = 0;
    remember(1, path);
    message("Magnetic tape saved.");
    return 1;
}
int safe_to_close(void)
{
    int answer;
    if (!run.changed)
        return 1;
    answer = MessageBox(desk_window,
                        "Save changes to the magnetic tape?\nNo discards the changes. Cancel keeps "
                        "the tape mounted.",
                        "Ural-1", MB_YESNOCANCEL | MB_DEFBUTTON1 | MB_ICONQUESTION);
    return answer == IDNO || (answer == IDYES && save_magnetic(0));
}
static int install(int mag, const char *name, const char *text, int blank)
{
    struct ural1_media next = {0}, *drive = mag ? &m->magnetic : &m->punched;
    const char *s;
    if (!m->stop || m->device)
        return 0;
    if (text || blank) {
        unsigned capacity = mag ? 256 : 1;
        if (text && !mag) {
            for (s = text; *s; s++)
                if ((s == text || s[-1] == '\r' || s[-1] == '\n') &&
                    !strncmp(s, "82000200000", 11) && capacity < 128)
                    capacity++;
        }
        next.zones = calloc(capacity, sizeof *next.zones);
        if (!next.zones)
            return 0;
        next.capacity = capacity;
        next.writable = blank;
        if (text && (!ural1_parse_tape(&next, text, mag) || !next.count)) {
            free(next.zones);
            return 0;
        }
    }
    if (mag && run.changed) {
        if (!safe_to_close()) {
            free(next.zones);
            return -1;
        }
        /* The save prompt may just have replaced the file we parsed. */
        if (!run.changed && text && !lstrcmpi(name, run.name[1])) {
            free(next.zones);
            drive->writable = 0;
            m->magnetic_position = m->start_position;
            return 1;
        }
    }
    free(drive->zones);
    *drive = next;
    lstrcpyn(run.name[mag], name, MAX_PATH);
    if (mag) {
        run.detached = 0;
        run.changed = 0;
        m->magnetic_position = m->start_position;
    } else
        m->punched_position = m->start_position;
    return 1;
}
int mount_blank(void) { return install(1, "Translator output", NULL, 1); }
int mount_text(int magnetic, const char *name, const char *text)
{
    return install(magnetic, name, text, 0);
}
int open_tape(int mag, const char *file)
{
    char path[MAX_PATH] = "", *data = NULL;
    FILE *f;
    long n;
    int ok = 0;
    if (!tape_enabled(mag ? OPEN_M : OPEN_P))
        return 0;
    if (file)
        lstrcpyn(path, file, MAX_PATH);
    else if (!choose_file(desk_window, path, mag, 0))
        return 0;
    f = fopen(path, "rb");
    if (f) {
        if (!fseek(f, 0, SEEK_END) && (n = ftell(f)) > 0 && n <= 4194304L &&
            !fseek(f, 0, SEEK_SET) && (data = malloc(n + 1)) != NULL &&
            fread(data, 1, n, f) == (size_t)n && !memchr(data, 0, n)) {
            data[n] = 0;
            ok = 1;
        }
        fclose(f);
        if (ok)
            ok = mount_text(mag, path, data);
        free(data);
    }
    if (!ok)
        return error(
            desk_window,
            "Cannot load tape. Check the format, memory and 4 MiB limit. Current media unchanged.");
    if (ok > 0)
        remember(mag, path);
    return ok > 0;
}
int tape_command(int id)
{
    int ok;
    if (example.active) {
        message("Return to console before changing media.");
        return 0;
    }
    if (!m->stop || m->device) {
        message("Stop first. Finish or reset an active transfer before changing media.");
        return 0;
    }
    if (id >= PROGRAM && id < PROGRAM + PROGRAMS) {
        int i = id - PROGRAM;
        if (!mount_text(0, program_names[i], programs[i]))
            return error(desk_window, "Could not load built-in tape.");
        fresh();
        message(i == 4   ? "Create a blank magnetic tape before Initial start."
                : i == 5 ? "Mount the saved recording before Initial start."
                         : "Ready. Shift+F5 starts the tape.");
        return 1;
    }
    switch (id) {
    case OPEN_P:
    case OPEN_M:
        return open_tape(id == OPEN_M, NULL);
    case NEW_M:
        ok = install(1, "", NULL, 1);
        if (!ok)
            error(desk_window, "Not enough memory for blank tape.");
        return ok > 0;
    case SAVE_M:
    case SAVE_AS_M:
        return save_magnetic(id == SAVE_AS_M);
    case EJECT_M:
    case EJECT_P:
        return mount_text(id == EJECT_M, "", NULL) > 0;
    case PROTECT_M:
        if (!m->magnetic.zones)
            return 0;
        m->magnetic.writable = !m->magnetic.writable;
        break;
    case REWIND_P:
        m->punched_position = m->start_position;
        break;
    case REWIND_M:
        m->magnetic_position = m->start_position;
        break;
    default:
        return 0;
    }
    return 1;
}
/* The core commits the final reduced position (including coast) at completion.
   During travel the strip indicates movement only, never inferred tape data. */
static uint64_t travel(int mag)
{
    uint64_t pos = mag ? m->magnetic_position : m->punched_position;
    if (m->device && (m->device != URAL1_PUNCH) == mag &&
        m->elapsed > m->tape_started + m->lag[mag])
        pos += m->elapsed - m->tape_started - m->lag[mag];
    return pos;
}
static void roller(HDC dc, int x, int y, int phase, int radius)
{
    static const int spoke[] = {0, 4, 7, 8, 7, 4, 0, -4, -7, -8, -7, -4};
    int i;
    int inner = radius - 3;
    Ellipse(dc, x - radius, y - radius, x + radius + 1, y + radius + 1);
    Ellipse(dc, x - inner, y - inner, x + inner + 1, y + inner + 1);
    for (i = 0; i < 12; i += 4) {
        MoveToEx(dc, x, y, NULL);
        LineTo(dc, x + inner * spoke[(phase + i) % 12] / 8,
               y - inner * spoke[(phase + i + 3) % 12] / 8);
    }
    Ellipse(dc, x - 4, y - 4, x + 5, y + 5);
    {
        HGDIOBJ old = SelectObject(dc, GetStockObject(BLACK_BRUSH));
        Ellipse(dc, x - 2, y - 2, x + 3, y + 3);
        SelectObject(dc, old);
    }
}
static void transport(HDC dc, int mag)
{
    int y = band_center[mag], x, k;
    RECT client;
    int mid, radius = band_half - 6, hub = 28 + radius;
    int mounted = (mag ? m->magnetic.zones : m->punched.zones) != NULL;
    int active = m->device && (m->device != URAL1_PUNCH) == mag;
    int phase = mounted && animations ? (int)((travel(mag) / 6000000) % 12) : 0;
    int paused = active && m->stop;
    RECT r;
    HGDIOBJ old = SelectObject(dc, GetStockObject(WHITE_BRUSH));
    GetClientRect(drives, &client);
    mid = client.right / 2;
    SetRect(&r, 22, y - band_half, 2 * mid - 22, y + band_half);
    FillRect(dc, &r, GetStockObject(WHITE_BRUSH));
    FrameRect(dc, &r, GetStockObject(BLACK_BRUSH));
    if (mounted) {
        int top = y - radius, bottom = y + radius;
        RoundRect(dc, 26, top - 2, 2 * mid - 25, bottom + 3, 2 * radius + 5, 2 * radius + 5);
        RoundRect(dc, 31, top + 3, 2 * mid - 30, bottom - 2, 2 * radius - 5, 2 * radius - 5);
        for (x = hub + 5 + phase; x < 2 * mid - hub - 5; x += 12) {
            if (!mag) {
                Ellipse(dc, x, top - 1, x + 4, top + 3);
                Ellipse(dc, 2 * mid - 4 - x, bottom - 2, 2 * mid - x, bottom + 2);
            } else {
                MoveToEx(dc, x, top - 2, NULL);
                LineTo(dc, x - 4, top + 3);
                MoveToEx(dc, 2 * mid - 4 - x, bottom - 2, NULL);
                LineTo(dc, 2 * mid - x, bottom + 3);
            }
        }
        for (k = 0; k < 2; k++) {
            x = k ? 2 * mid - 97 : 104;
            MoveToEx(dc, x - 6, y - 4, NULL);
            LineTo(dc, x + 5, y);
            LineTo(dc, x - 6, y + 4);
            MoveToEx(dc, x - 12, y, NULL);
            LineTo(dc, x + 5, y);
        }
    }
    for (k = 0; k < 2; k++) {
        roller(dc, k ? 2 * mid - hub : hub, y, phase, radius - 3);
        x = k ? 2 * mid - 135 : 135;
        if (radius >= 24) {
            /* Bracket the guide against both runs of the larger loop. */
            RoundRect(dc, x - 10, y - radius + 4, x + 11, y + radius - 3, 6, 6);
            MoveToEx(dc, x - 5, y - radius + 8, NULL);
            LineTo(dc, x + 6, y - radius + 8);
        }
        MoveToEx(dc, x - 7, y + 6, NULL);
        LineTo(dc, x - 4, y + 1);
        LineTo(dc, x + 4, y + 1);
        LineTo(dc, x + 7, y + 6);
        Ellipse(dc, x - 5, y - 9, x + 6, y + 2);
        Ellipse(dc, x - 2, y - 6, x + 3, y - 1);
        RoundRect(dc, x - 8, y + 7, x + 9, y + 18, 5, 5);
        MoveToEx(dc, x - 5, y + 11, NULL);
        LineTo(dc, x + 6, y + 11);
        MoveToEx(dc, x - 4, y + 14, NULL);
        LineTo(dc, x + 5, y + 14);
    }
    /* The head follows the upper run as the two rollers grow. */
    y -= radius - 14;
    SelectObject(dc, GetStockObject(active ? BLACK_BRUSH : WHITE_BRUSH));
    RoundRect(dc, mid - 18, y - 18, mid + 18, y - 3, 6, 6);
    SelectObject(dc, GetStockObject(WHITE_BRUSH));
    for (k = 0; k < (mag ? 2 : 5); k++) {
        x = mag ? mid - 8 + 12 * k : mid - 13 + 6 * k;
        RoundRect(dc, x, y - 15, x + (mag ? 5 : 3), y - 6, 2, 2);
    }
    y = band_center[mag];
    if (!mounted) {
        HGDIOBJ font = SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
        SetRect(&r, mid - 46, y, mid + 46, y + 18);
        SetTextColor(dc, RGB(0, 0, 0));
        SetBkColor(dc, RGB(255, 255, 255));
        DrawText(dc, "EMPTY", -1, &r, DT_SINGLELINE | DT_CENTER | DT_VCENTER);
        SelectObject(dc, font);
    }
    if (active) {
        const char *mark = m->seeking ? ">>" : m->device == URAL1_RECORD ? "REC" : "READ";
        HGDIOBJ font = SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
        RECT tag;
        SetRect(&tag, mid - 62, y - 18, mid - 19, y);
        SetTextColor(dc, RGB(0, 0, 0));
        SetBkColor(dc, RGB(255, 255, 255));
        DrawText(dc, mark, -1, &tag, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
        SelectObject(dc, font);
        if (paused) {
            SetRect(&r, 112, y - 6, 116, y + 6);
            FillRect(dc, &r, GetStockObject(BLACK_BRUSH));
            SetRect(&r, 119, y - 6, 123, y + 6);
            FillRect(dc, &r, GetStockObject(BLACK_BRUSH));
        }
        if (!m->seeking && m->length) {
            SetRect(&r, 148, y + 1, 2 * mid - 148, y + 7);
            FrameRect(dc, &r, GetStockObject(BLACK_BRUSH));
            SetRect(&r, 149, y + 2, 149 + (2 * mid - 298) * min(m->progress, m->length) / m->length,
                    y + 6);
            FillRect(dc, &r, GetStockObject(BLACK_BRUSH));
        }
    }
    if (mag && mounted && !m->magnetic.writable) {
        RoundRect(dc, 2 * mid - 122, y - 8, 2 * mid - 113, y + 3, 7, 7);
        SetRect(&r, 2 * mid - 124, y - 2, 2 * mid - 111, y + 7);
        FillRect(dc, &r, GetStockObject(BLACK_BRUSH));
    }
    if (active && m->device == URAL1_RECORD) {
        SelectObject(dc, GetStockObject(BLACK_BRUSH));
        Ellipse(dc, 2 * mid - 124, y - 6, 2 * mid - 113, y + 5);
    }
    SelectObject(dc, old);
}
static LRESULT CALLBACK drive_proc(HWND w, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_GETMINMAXINFO) {
        MINMAXINFO *size = (MINMAXINFO *)lp;
        size->ptMinTrackSize.x = 424;
        size->ptMinTrackSize.y = 398;
        return 0;
    }
    if (msg == WM_SIZE && buttons[9] && wp != SIZE_MINIMIZED) {
        int i, width = LOWORD(lp), height = HIWORD(lp), step;
        int pad = max(0, (height - 368) / 2);
        band_half = min(36, 20 + pad / 2);
        for (i = 0; i < 2; i++) {
            int top = 7 + (134 + pad) * i;
            band_center[i] = top + 69 + pad / 2;
            MoveWindow(boxes[i], 10, top, width - 20, (i ? 166 : 128) + pad, TRUE);
            MoveWindow(info[i], 22, top + 21, width - 44, 22, TRUE);
        }
        for (i = 0; i < 10; i++) {
            int col = i < 3 ? i : i < 7 ? i - 3 : i - 7;
            int y = i < 3 ? 100 + pad : (i < 7 ? 234 : 268) + 2 * pad;
            step = (width - 38) / (i >= 3 && i < 7 ? 4 : 3);
            MoveWindow(buttons[i], 22 + col * step, y, step - 6, 28, TRUE);
        }
        MoveWindow(info[2], 22, 314 + 2 * pad, width - 44, height - 316 - 2 * pad, TRUE);
        InvalidateRect(w, NULL, TRUE);
        return 0;
    }
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(w, &ps);
        transport(dc, 0);
        transport(dc, 1);
        EndPaint(w, &ps);
        return 0;
    }
    if (msg == WM_CLOSE) {
        ShowWindow(w, SW_HIDE);
        return 0;
    }
    if (msg == WM_COMMAND) {
        if (LOWORD(wp) == IDCANCEL)
            ShowWindow(w, SW_HIDE);
        else if (LOWORD(wp) >= OPEN_P && LOWORD(wp) <= REWIND_M)
            SendMessage(desk_window, WM_COMMAND, wp, 0);
        return 0;
    }
    return DefWindowProc(w, msg, wp, lp);
}
int tape_enabled(int id)
{
    if (example.active)
        return 0;
    if (!m->stop || m->device)
        return 0;
    switch (id) {
    case SAVE_M:
    case SAVE_AS_M:
        return m->magnetic.count != 0;
    case PROTECT_M:
    case REWIND_M:
    case EJECT_M:
        return m->magnetic.zones != NULL;
    case EJECT_P:
    case REWIND_P:
        return m->punched.zones != NULL;
    }
    return 1;
}
static HWND part(const char *type, const char *label, DWORD flags, int x, int y, int width,
                 int height, int id)
{
    HWND w = CreateWindow(type, label, WS_CHILD | WS_VISIBLE | flags, x, y, width, height, drives,
                          (HMENU)id, GetModuleHandle(NULL), NULL);
    SendMessage(w, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), FALSE);
    return w;
}
static void drive_label(int mag)
{
    const struct ural1_media *drive = mag ? &m->magnetic : &m->punched;
    const char *path = run.name[mag];
    char line[360];
    if (!drive->zones)
        strcpy(line, "Empty");
    else {
        const char *state = mag ? (drive->writable ? "Writable" : "Protected") : "Read only";
        if (!*path)
            path = "Untitled";
        sprintf(line, "%u zone%s   |   %lu ms   |   %s%s   |   %s", drive->count,
                drive->count == 1 ? "" : "s", (unsigned long)(travel(mag) / 1000000), state,
                mag && run.changed ? " * Unsaved" : "", path);
    }
    if (strcmp(line, previous[mag])) {
        repaint_band(mag);
        SetWindowText(info[mag], line);
        strcpy(previous[mag], line);
    }
}
int drive_message(MSG *msg)
{
    return drives && IsWindowVisible(drives) && IsDialogMessage(drives, msg);
}
void drives_view(int open)
{
    static const char *names[] = {"&Open .upt...", "Re&wind", "&Eject",         "Open .&umt...",
                                  "&Blank",        "Rew&ind", "Write &protect", "&Save",
                                  "Save &as...",   "E&ject"};
    static const int ids[] = {OPEN_P,   REWIND_P,  EJECT_P, OPEN_M,    NEW_M,
                              REWIND_M, PROTECT_M, SAVE_M,  SAVE_AS_M, EJECT_M};
    int i;
    char text[180];
    if (!drives && open) {
        WNDCLASS wc;
        memset(&wc, 0, sizeof wc);
        wc.lpszClassName = "TapeView";
        wc.lpfnWndProc = drive_proc;
        wc.hInstance = GetModuleHandle(NULL);
        wc.hIcon = LoadIcon(wc.hInstance, MAKEINTRESOURCE(3));
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        RegisterClass(&wc);
        drives = CreateWindow(wc.lpszClassName, "Tape drives",
                              WS_CAPTION | WS_SYSMENU | WS_POPUP | WS_THICKFRAME, 20, 60, 534, 398,
                              desk_window, NULL, wc.hInstance, NULL);
        if (!drives)
            return;

        boxes[0] = part("BUTTON", "Punched tape  (.upt)", BS_GROUPBOX, 10, 7, 506, 128, 0);
        boxes[1] = part("BUTTON", "Magnetic tape  (.umt)", BS_GROUPBOX, 10, 141, 506, 166, 0);
        info[0] = part("STATIC", "", SS_NOPREFIX | SS_PATHELLIPSIS, 22, 28, 482, 18, 0);
        info[1] = part("STATIC", "", SS_NOPREFIX | SS_PATHELLIPSIS, 22, 162, 482, 18, 0);
        for (i = 0; i < 10; i++) {
            int y = i < 3 ? 100 : i < 7 ? 234 : 268, col = i < 3 ? i : i < 7 ? i - 3 : i - 7;
            buttons[i] =
                part("BUTTON", names[i], WS_TABSTOP | (i == 6 ? BS_CHECKBOX : BS_PUSHBUTTON),
                     22 + col * 122, y, 114, 28, ids[i]);
        }
        info[2] = part("STATIC", "", SS_LEFT | SS_NOPREFIX, 22, 316, 482, 40, 0);
        view_attach(drives, V_DRIVES);
        {
            RECT client;
            GetClientRect(drives, &client);
            SendMessage(drives, WM_SIZE, 0, MAKELPARAM(client.right, client.bottom));
        }
    }
    if (!drives || (!open && !IsWindowVisible(drives)))
        return;
    {
        static int was_active, animated;
        int active = m->device == URAL1_PUNCH ? 1 : m->device ? 2 : 0;
        for (i = 0; i < 2; i++) {
            if (open || animated != animations || was_active == i + 1 || active == i + 1) {
                repaint_band(i);
            }
        }
        was_active = active;
        animated = animations;
    }
    drive_label(0);
    drive_label(1);
    for (i = 0; i < 10; i++) {
        int enabled = tape_enabled(ids[i]);
        if (!!IsWindowEnabled(buttons[i]) != enabled)
            EnableWindow(buttons[i], enabled);
    }
    if (open || protected_tape != (m->magnetic.zones && !m->magnetic.writable)) {
        protected_tape = m->magnetic.zones && !m->magnetic.writable;
        SendMessage(buttons[6], BM_SETCHECK, protected_tape, 0);
    }
    if (m->device)
        sprintf(
            text,
            "%s%s   |   %s zone %04o   |   %u / %u halves\r\nFinish the transfer or reset before "
            "changing tapes.",
            m->stop ? "Paused   |   " : "",
            m->device == URAL1_PUNCH  ? "Punched input"
            : m->device == URAL1_PLAY ? "Playback"
                                      : "Recording",
            m->seeking                  ? "Seeking"
            : m->device == URAL1_RECORD ? "Writing"
                                        : "Reading",
            m->zone, m->progress, m->length);
    else
        strcpy(text, m->stop ? (run.changed ? "Unsaved recording. Ctrl+S saves the magnetic tape."
                                            : "Idle. Rewind returns a tape to its start.")
                             : "Running. Stop with F6 before changing tapes.");
    if (strcmp(previous[2], text)) {
        SetWindowText(info[2], text);
        strcpy(previous[2], text);
    }
    if (open && open != PREPARE_VIEW) {
        ShowWindow(drives, SW_SHOWNORMAL);
        SetForegroundWindow(drives);
        SetFocus(buttons[0]);
    }
}
