#include "session.h"
#include <stddef.h>
#include <commdlg.h>
const char *program_names[PROGRAMS] = {
    "Division",           "Addition",           "Loop",
    "Film demonstration", "Magnetic recording", "Magnetic playback"};
static HWND drives, info;
static struct ural1 *const m = &run.cpu;
static char last_drive[800];

static int error(HWND parent, const char *s)
{
    MessageBox(parent, s, "Ural-1", MB_ICONEXCLAMATION | MB_OK);
    return 0;
}
int choose_file(HWND owner, char *path, int kind, int save)
{
    OPENFILENAME of;
    static const char *filters[] = {"Punched tape (*.upt)\0*.upt\0All files\0*.*\0",
                                    "Magnetic tape (*.umt)\0*.umt\0All files\0*.*\0",
                                    "Text (*.txt)\0*.txt\0All files\0*.*\0"};
    static const char *ext[] = {"upt", "umt", "txt"};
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
    lstrcpy(path, run.name[1]);
    if ((as || !*path) && !choose_file(desk_window, path, 1, 1))
        return 0;
    if (!save_file(desk_window, path, save_zones))
        return 0;
    lstrcpy(run.name[1], path);
    run.changed = 0;
    message("Magnetic tape saved.");
    return 1;
}
int safe_to_close(void)
{
    int answer;
    if (!run.changed)
        return 1;
    answer = MessageBox(desk_window, "Save changes to the magnetic tape?\nNo discards the changes.",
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
        run.changed = 0;
        m->magnetic_position = m->start_position;
    } else
        m->punched_position = m->start_position;
    return 1;
}
int mount_text(int magnetic, const char *name, const char *text)
{
    return install(magnetic, name, text, 0);
}
static int open_tape(int mag)
{
    char path[MAX_PATH] = "", *data = NULL;
    FILE *f;
    long n;
    int ok = 0;
    if (!choose_file(desk_window, path, mag, 0))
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
    return ok > 0;
}
int tape_command(int id)
{
    int ok;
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
        return open_tape(id == OPEN_M);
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
static LRESULT CALLBACK drive_proc(HWND w, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_CLOSE) {
        ShowWindow(w, SW_HIDE);
        return 0;
    }
    if (msg == WM_COMMAND) {
        SendMessage(desk_window, WM_COMMAND, wp, 0);
        return 0;
    }
    return DefWindowProc(w, msg, wp, lp);
}
void drives_view(int open)
{
    char text[800];
    if (!drives && open) {
        WNDCLASS wc;
        int i;
        static const char *names[] = {"Open .upt", "Rewind",  "Eject", "Open .umt", "Blank",
                                      "Rewind",    "Protect", "Save",  "Save As",   "Eject"};
        static const int ids[] = {OPEN_P,   REWIND_P,  EJECT_P, OPEN_M,    NEW_M,
                                  REWIND_M, PROTECT_M, SAVE_M,  SAVE_AS_M, EJECT_M};
        memset(&wc, 0, sizeof wc);
        wc.lpszClassName = "TapeView";
        wc.lpfnWndProc = drive_proc;
        wc.hInstance = GetModuleHandle(NULL);
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        RegisterClass(&wc);
        drives = CreateWindow(wc.lpszClassName, "Tape drives", WS_CAPTION | WS_SYSMENU | WS_POPUP,
                              20, 60, 540, 310, desk_window, NULL, wc.hInstance, NULL);
        if (!drives)
            return;
        info = CreateWindow("STATIC", "", WS_CHILD | WS_VISIBLE | SS_LEFT | SS_NOPREFIX, 10, 8, 512,
                            155, drives, NULL, wc.hInstance, NULL);
        for (i = 0; i < 10; i++) {
            int row = i < 3 ? 0 : i < 7 ? 1 : 2, col = i < 3 ? i : i < 7 ? i - 3 : i - 7;
            CreateWindow("BUTTON", names[i], WS_CHILD | WS_VISIBLE | WS_TABSTOP, 10 + col * 128,
                         166 + row * 34, 122, 29, drives, (HMENU)ids[i], wc.hInstance, NULL);
        }
    }
    if (!drives)
        return;
    sprintf(text,
            "Punched tape (%u zones)\r\n%s\r\n\r\nMagnetic tape (%u zones)  %s%s\r\n%s\r\n\r\n%s   "
            "Zone %04o   %u / %u",
            m->punched.count, m->punched.zones ? run.name[0] : "Empty", m->magnetic.count,
            m->magnetic.zones ? (m->magnetic.writable ? "Writable" : "Protected") : "Empty",
            run.changed ? "  * Unsaved" : "",
            m->magnetic.zones ? (*run.name[1] ? run.name[1] : "Blank tape") : "",
            m->device == URAL1_PUNCH    ? "Reading punched"
            : m->device == URAL1_PLAY   ? "Playing magnetic"
            : m->device == URAL1_RECORD ? "Recording"
                                        : "Idle",
            m->zone, m->progress, m->length);
    if (open || strcmp(last_drive, text)) {
        SetWindowText(info, text);
        strcpy(last_drive, text);
    }
    if (open) {
        ShowWindow(drives, SW_SHOWNORMAL);
        SetForegroundWindow(drives);
    }
}
