#include "session.h"
/* The EDIT control is a view onto a bounded page. Keep complete 256-line
   blocks on disk so a Win95 edit-control limit cannot truncate the roll. */
#define ROWS 256
#define COLS 32
enum { COPY_LINE = 800, SAVE_PAPER, TEAR, FOLLOW, FIRST_PAGE, PREVIOUS_PAGE, NEXT_PAGE, LAST_PAGE };
typedef char Row[COLS];
static Row tail[ROWS];
/* An event can produce a listing, a result and output. Keep all three
   even when moving the preceding page to disk fails. */
static Row pending[3];
static int waiting;
static FILE *archive;
static char archive_path[MAX_PATH];
static COLORREF paper_color;
static int painting;
static unsigned long count, page, shown;
static HWND window, edit, footer;
static int follow = 1, opened;
static HBRUSH sheet;
static void format_number(char *s, uint64_t value, int decimal)
{
    int i;
    if (!decimal) {
        octal(s, value, 12);
        return;
    }
    *s++ = (value >> 35) ? '-' : '+';
    *s++ = '0';
    *s++ = '.';
    value <<= 1;
    for (i = 8; i >= 0; i--) {
        s[i] = "0123456789ABCDEF"[value & 15];
        value >>= 4;
    }
    s[9] = 0;
}
static int reserve_line(void)
{
    char dir[MAX_PATH];
    DWORD len;
    if (count < ROWS || count % ROWS)
        return 1;
    if (!archive) {
        len = GetTempPath(sizeof dir, dir);
        if (!len || len >= sizeof dir || !GetTempFileName(dir, "URL", 0, archive_path))
            return 0;
        archive = fopen(archive_path, "w+b");
        if (!archive) {
            DeleteFile(archive_path);
            return 0;
        }
    }
    if (count > 0x7ffffffful / COLS)
        return 0;
    return !fseek(archive, (long)(count - ROWS) * COLS, SEEK_SET) &&
           fwrite(tail, sizeof tail, 1, archive) == 1 && !fflush(archive);
}
static void append(const char *s)
{
    if (waiting || !reserve_line()) {
        if (waiting < 3)
            strcpy(pending[waiting++], s);
        return;
    }
    strcpy(tail[count % ROWS], s);
    count++;
}
int print_event(const struct ural1_event *ev)
{
    char line[COLS];
    if (ev->listing) {
        sprintf(line, "%04o  %06o", ev->address, ev->instruction);
        append(line);
    }
    if (ev->result) {
        format_number(line, ev->accumulator, ev->decimal);
        append(line);
    }
    if (ev->output == URAL1_FEED) {
        append("");
        return !waiting;
    }
    if (ev->output == URAL1_PRINT) {
        strcpy(line, ev->perforate ? "[P] " : "");
        format_number(line + strlen(line), ev->value, ev->decimal);
        append(line);
    }
    return !waiting;
}
static unsigned long last_page(void) { return count ? (count - 1) / ROWS : 0; }
static int read_page(unsigned long index, Row *rows)
{
    if (index == last_page())
        memcpy(rows, tail, sizeof tail);
    else if (!archive || fseek(archive, (long)index * sizeof tail, SEEK_SET) ||
             fread(rows, sizeof tail, 1, archive) != 1)
        return -1;
    return min(count - index * ROWS, ROWS);
}
int save_text(FILE *out)
{
    unsigned long i;
    int j, n;
    Row rows[ROWS];
    for (i = 0; i <= last_page(); i++) {
        n = read_page(i, rows);
        if (n < 0)
            return 0;
        for (j = 0; j < n; j++)
            if (fprintf(out, "%s\r\n", rows[j]) < 0)
                return 0;
    }
    for (j = 0; j < waiting; j++)
        if (fprintf(out, "%s\r\n", pending[j]) < 0)
            return 0;
    return !ferror(out);
}
static void clear_roll(void)
{
    if (archive) {
        fclose(archive);
        DeleteFile(archive_path);
    }
    archive = NULL;
    waiting = 0;
    count = page = shown = 0;
    run.failed = 0;
    follow = 1;
}
static void caption(void)
{
    char title[150];
    HMENU menu = GetMenu(window);
    sprintf(title, "Printer - %lu lines", count);
    SetWindowText(window, title);
    sprintf(title, "Page %lu/%lu    |    %s %u    |    %s    |    %s", page + 1, last_page() + 1,
            run.cpu.count_groups ? "Groups" : "Counter", run.cpu.print_count,
            follow ? "Follow" : "Paused", waiting ? "Save pending lines" : "[P] Perforated");
    SetWindowText(footer, title);
    EnableMenuItem(menu, FIRST_PAGE, MF_BYCOMMAND | (page ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(menu, PREVIOUS_PAGE, MF_BYCOMMAND | (page ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(menu, NEXT_PAGE, MF_BYCOMMAND | (page < last_page() ? MF_ENABLED : MF_GRAYED));
}
static void refresh(void)
{
    Row rows[ROWS];
    char text[ROWS * (COLS + 2) + 1], *at = text;
    int n, i;
    if (follow)
        page = last_page();
    n = read_page(page, rows);
    if (n < 0) {
        ural1_pause(&run.cpu);
        run.failed = 1;
        message("Cannot read the printer spool.");
        return;
    }
    for (i = 0; i < n; i++)
        at += sprintf(at, "%s\r\n", rows[i]);
    *at = 0;
    painting = 1;
    SetWindowText(edit, text);
    if (follow) {
        SendMessage(edit, EM_SETSEL, at - text, at - text);
        SendMessage(edit, EM_SCROLLCARET, 0, 0);
    }
    caption();
    CheckMenuItem(GetMenu(window), FOLLOW, MF_BYCOMMAND | (follow ? MF_CHECKED : 0));
    painting = 0;
    shown = count;
}
static LRESULT CALLBACK paper_proc(HWND w, UINT msg, WPARAM wp, LPARAM lp)
{
    char name[MAX_PATH] = "paper.txt";
    switch (msg) {
    case WM_CLOSE:
        ShowWindow(w, SW_HIDE);
        return 0;
    case WM_CTLCOLORSTATIC:
        if ((HWND)lp != edit)
            break;
        SetBkColor((HDC)wp, paper_color);
        return (LRESULT)sheet;
    case WM_SIZE:
        if (edit && footer) {
            int h = max(1, (int)HIWORD(lp) - 32);
            MoveWindow(edit, 5, 4, max(1, (int)LOWORD(lp) - 10), h, TRUE);
            MoveWindow(footer, 10, h + 10, max(1, (int)LOWORD(lp) - 20), 18, TRUE);
        }
        return 0;
    case WM_COMMAND:
        if (lp) {
            if (LOWORD(wp) == 1 && HIWORD(wp) == EN_VSCROLL && !painting && GetFocus() == edit) {
                follow = 0;
                caption();
                CheckMenuItem(GetMenu(w), FOLLOW, MF_BYCOMMAND | MF_UNCHECKED);
            }
            return 0;
        }
        switch (LOWORD(wp)) {
        case TEAR:
            if (count && MessageBox(w, "Clear all paper, including earlier pages?", "Tear off",
                                    MB_YESNO | MB_ICONQUESTION) != IDYES)
                return 0;
            clear_roll();
            break;
        case SAVE_PAPER:
            if (choose_file(w, name, 2, 1))
                save_file(w, name, save_text);
            return 0;
        case COPY_LINE:
            if (LOWORD(SendMessage(edit, EM_GETSEL, 0, 0)) ==
                HIWORD(SendMessage(edit, EM_GETSEL, 0, 0)))
                SendMessage(edit, EM_SETSEL, 0, -1);
            SendMessage(edit, WM_COPY, 0, 0);
            return 0;
        case FOLLOW:
            follow = !follow;
            break;
        case FIRST_PAGE:
            page = 0;
            follow = 0;
            break;
        case PREVIOUS_PAGE:
            if (page)
                page--;
            follow = 0;
            break;
        case NEXT_PAGE:
            if (page < last_page())
                page++;
            follow = 0;
            break;
        case LAST_PAGE:
            follow = 1;
            break;
        }
        refresh();
        return 0;
    }
    return DefWindowProc(w, msg, wp, lp);
}
void print_view(int open)
{
    static unsigned previous;
    static int groups;
    int automatic = !open && !opened && count;
    if (!opened && count) {
        open = 1;
        opened = 1;
    }
    if (open && !window) {
        WNDCLASS wc;
        RECT r;
        HMENU bar = CreateMenu(), file = CreatePopupMenu(), view = CreatePopupMenu();
        memset(&wc, 0, sizeof wc);
        wc.lpszClassName = "PrinterView";
        wc.lpfnWndProc = paper_proc;
        wc.hInstance = GetModuleHandle(NULL);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        RegisterClass(&wc);
        {
            HDC screen = GetDC(NULL);
            paper_color =
                GetDeviceCaps(screen, BITSPIXEL) < 8 ? RGB(255, 255, 255) : RGB(255, 253, 237);
            ReleaseDC(NULL, screen);
        }
        sheet = CreateSolidBrush(paper_color);
        AppendMenu(file, MF_STRING, COPY_LINE, "&Copy selection or page");
        AppendMenu(file, MF_STRING, SAVE_PAPER, "&Save all as text...");
        AppendMenu(file, MF_STRING, TEAR, "&Tear off paper...");
        AppendMenu(view, MF_STRING, FOLLOW, "F&ollow");
        AppendMenu(view, MF_STRING, FIRST_PAGE, "&First page");
        AppendMenu(view, MF_STRING, PREVIOUS_PAGE, "&Previous page");
        AppendMenu(view, MF_STRING, NEXT_PAGE, "&Next page");
        AppendMenu(view, MF_STRING, LAST_PAGE, "&Last page");
        AppendMenu(bar, MF_POPUP, (UINT)file, "&Paper");
        AppendMenu(bar, MF_POPUP, (UINT)view, "&View");
        window = CreateWindow(wc.lpszClassName, "Printer", WS_OVERLAPPEDWINDOW,
                              max(0, GetSystemMetrics(SM_CXSCREEN) - 512), 55, 495, 240,
                              desk_window, bar, wc.hInstance, NULL);
        GetClientRect(window, &r);
        edit = CreateWindow("EDIT", "",
                            WS_VISIBLE | WS_CHILD | ES_READONLY | ES_MULTILINE | WS_VSCROLL |
                                ES_AUTOVSCROLL | ES_NOHIDESEL,
                            0, 0, r.right, r.bottom, window, (HMENU)1, wc.hInstance, NULL);
        footer = CreateWindow("STATIC", "", WS_CHILD | WS_VISIBLE | SS_LEFT | SS_NOPREFIX, 0, 0, 1,
                              1, window, NULL, wc.hInstance, NULL);
        SendMessage(footer, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), FALSE);
        SendMessage(window, WM_SIZE, 0, MAKELPARAM(r.right, r.bottom));
        SendMessage(edit, WM_SETFONT, (WPARAM)GetStockObject(ANSI_FIXED_FONT), TRUE);
        SendMessage(edit, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(10, 8));
    }
    if (!window)
        return;
    if (open || (follow && count != shown && IsWindowVisible(window)))
        refresh();
    else if (previous != run.cpu.print_count || groups != run.cpu.count_groups || count != shown) {
        caption();
        shown = count;
    }
    previous = run.cpu.print_count;
    groups = run.cpu.count_groups;
    if (open) {
        ShowWindow(window, automatic ? SW_SHOWNOACTIVATE : SW_SHOWNORMAL);
        if (!automatic) {
            SetForegroundWindow(window);
            SetFocus(edit);
        }
    }
}
void tools_close(void)
{
    clear_roll();
    if (sheet)
        DeleteObject(sheet);
    free(run.cpu.punched.zones);
    free(run.cpu.magnetic.zones);
}
