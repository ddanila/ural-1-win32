#include "debug.h"
/* The EDIT control is a view onto a bounded page. Keep complete 256-line
   blocks on disk so a Win95 edit-control limit cannot truncate the roll. */
#define ROWS 256
#define COLS 32
enum {
    COPY_LINE = 800,
    SAVE_PAPER,
    TEAR,
    FOLLOW,
    FIRST_PAGE,
    PREVIOUS_PAGE,
    NEXT_PAGE,
    LAST_PAGE,
    PAPER_FIND,
    FIND_NEXT,
    FIND_BACK,
    GOTO_PAGE
};
typedef char Row[COLS];
typedef struct {
    Row tail[ROWS], pending[3];
    int waiting, follow, opened;
    FILE *archive;
    char archive_path[MAX_PATH];
    unsigned long count, page, shown, seen, unread;
    unsigned revision, preserved;
    Row query;
} Spool;
static Spool operator_roll = {.follow = 1}, example_roll;
static Spool *roll = &operator_roll;
static int saved_visible;
static COLORREF paper_color;
static int painting, feed_offset;
static HWND window, edit, footer, prev_button, next_button, follow_button;
static DWORD feed_started;
/* Capture the upper bound at Find time so Fast output cannot extend a scan. */
static struct {
    Spool *source;
    unsigned long count, page, start;
    int reverse, wrapped, offset;
    Row key;
} scan;
static void find_tick(void);
static int paper_visible(void) { return window && IsWindowVisible(window) && !IsIconic(window); }
unsigned long paper_unread(void) { return paper_visible() ? 0 : roll->unread; }
static void feed_position(int offset)
{
    RECT r;
    if (offset == feed_offset || !edit)
        return;
    feed_offset = offset;
    GetClientRect(edit, &r);
    r.left += 16;
    r.right -= 12;
    r.top += offset;
    painting = 1;
    SendMessage(edit, EM_SETRECT, 0, (LPARAM)&r);
    painting = 0;
    InvalidateRect(window, NULL, FALSE);
}
void feed_tick(DWORD now)
{
    if (scan.source)
        find_tick();
    if (feed_offset) {
        DWORD age = now - feed_started;
        feed_position(animations && roll->follow && age < 144 && GetCapture() != edit
                          ? (int)(144 - age) / 12
                          : 0);
    }
}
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
    if (roll->count < ROWS || roll->count % ROWS)
        return 1;
    if (!roll->archive) {
        len = GetTempPath(sizeof dir, dir);
        if (!len || len >= sizeof dir || !GetTempFileName(dir, "URL", 0, roll->archive_path))
            return 0;
        roll->archive = fopen(roll->archive_path, "w+b");
        if (!roll->archive) {
            DeleteFile(roll->archive_path);
            return 0;
        }
    }
    if (roll->count > 0x7ffffffful / COLS)
        return 0;
    return !fseek(roll->archive, (long)(roll->count - ROWS) * COLS, SEEK_SET) &&
           fwrite(roll->tail, sizeof roll->tail, 1, roll->archive) == 1 && !fflush(roll->archive);
}
static void append(const char *s)
{
    check_output(s);
    roll->revision++;
    if (roll->waiting || !reserve_line()) {
        if (roll->waiting < 3)
            strcpy(roll->pending[roll->waiting++], s);
        return;
    }
    strcpy(roll->tail[roll->count % ROWS], s);
    roll->count++;
    if (!paper_visible())
        roll->unread++;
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
        return !roll->waiting;
    }
    if (ev->output == URAL1_PRINT) {
        strcpy(line, ev->perforate ? "[P] " : "");
        format_number(line + strlen(line), ev->value, ev->decimal);
        append(line);
    }
    return !roll->waiting;
}
static unsigned long last_page(void) { return roll->count ? (roll->count - 1) / ROWS : 0; }
static int read_page(unsigned long index, Row *rows)
{
    if (index == last_page())
        memcpy(rows, roll->tail, sizeof roll->tail);
    else if (!roll->archive || fseek(roll->archive, (long)index * sizeof roll->tail, SEEK_SET) ||
             fread(rows, sizeof roll->tail, 1, roll->archive) != 1)
        return -1;
    return min(roll->count - index * ROWS, ROWS);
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
    for (j = 0; j < roll->waiting; j++)
        if (fprintf(out, "%s\r\n", roll->pending[j]) < 0)
            return 0;
    return !ferror(out);
}
int warn_paper;
unsigned paper_revision(void) { return roll->revision; }
void paper_preserved(void) { roll->preserved = roll->revision; }
static int export_paper(HWND owner)
{
    char path[MAX_PATH] = "paper.txt";
    if (!choose_file(owner, path, 2, 1) || !save_file(owner, path, save_text))
        return 0;
    paper_preserved();
    return 1;
}
static int paper_at_risk(void)
{
    return warn_paper && roll->revision != roll->preserved && (roll->count || roll->waiting);
}
int paper_confirm(void)
{
    int answer;
    if (!paper_at_risk())
        return 1;
    answer = MessageBox(desk_window,
                        "Save all printer output as text before continuing?\nNo discards the "
                        "unsaved paper. Cancel keeps the current roll.",
                        "Printer output", MB_YESNOCANCEL | MB_DEFBUTTON3 | MB_ICONQUESTION);
    return answer == IDNO || (answer == IDYES && export_paper(desk_window));
}
static void clear_roll(void)
{
    if (roll->archive) {
        fclose(roll->archive);
        DeleteFile(roll->archive_path);
    }
    roll->archive = NULL;
    if (scan.source == roll)
        scan.source = NULL;
    roll->query[0] = 0;
    if (roll->count || roll->waiting)
        roll->revision++;
    roll->preserved = roll->revision;
    roll->unread = 0;
    roll->waiting = 0;
    roll->count = roll->page = roll->shown = roll->seen = 0;
    run.failed = 0;
    roll->follow = 1;
}
static void caption(void)
{
    char title[150], follow[40];
    HMENU menu = GetMenu(window);
    sprintf(title, "Printer - %lu %s", roll->count, roll->count == 1 ? "line" : "lines");
    SetWindowText(window, title);
    InvalidateRect(window, NULL, FALSE);
    if (!roll->follow && roll->count > roll->seen)
        sprintf(follow, "Paused (+%lu new)", roll->count - roll->seen);
    else
        strcpy(follow, roll->follow ? "Follow" : "Paused");
    CheckMenuItem(menu, FOLLOW, MF_BYCOMMAND | (roll->follow ? MF_CHECKED : 0));
    sprintf(title, "Page %lu of %lu   |   %s %u   |   %s   |   %s", roll->page + 1, last_page() + 1,
            run.cpu.count_groups ? "Groups" : "Counter", run.cpu.print_count, follow,
            roll->waiting ? "Save pending lines" : "[P] Perforated");
    SetWindowText(footer, scan.source == roll ? "Searching paper...   Esc cancels" : title);
    EnableWindow(prev_button, roll->page > 0);
    EnableWindow(next_button, roll->page < last_page());
    SendMessage(follow_button, BM_SETCHECK, roll->follow, 0);
    EnableMenuItem(menu, FIRST_PAGE, MF_BYCOMMAND | (roll->page ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(menu, PREVIOUS_PAGE, MF_BYCOMMAND | (roll->page ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(menu, NEXT_PAGE,
                   MF_BYCOMMAND | (roll->page < last_page() ? MF_ENABLED : MF_GRAYED));
}
/* The gutter tracks EDIT rows without putting any decoration into the text. */
static BYTE punched_rows[ROWS];
static int visible_rows;
static Spool *displayed;
static void stationery(HWND w, HDC dc)
{
    RECT r, area;
    TEXTMETRIC tm;
    int side, first, y, row, x;
    HGDIOBJ font = SelectObject(dc, GetStockObject(ANSI_FIXED_FONT));
    HGDIOBJ pen = SelectObject(dc, GetStockObject(BLACK_PEN));
    HGDIOBJ brush = SelectObject(dc, GetSysColorBrush(COLOR_BTNFACE));
    GetTextMetrics(dc, &tm);
    GetClientRect(w, &r);
    r.bottom -= 60;
    first = SendMessage(edit, EM_GETFIRSTVISIBLELINE, 0, 0);
    for (side = 0; side < 2; side++) {
        x = side ? r.right - 32 : 8;
        SetRect(&area, x, 8, x + 24, r.bottom);
        FillRect(dc, &area, sheet);
        x += side ? 23 : 0;
        MoveToEx(dc, x, 8, NULL);
        LineTo(dc, x, r.bottom);
        if (first == 0) {
            MoveToEx(dc, x, 8, NULL);
            LineTo(dc, x + (side ? -22 : 22), 8);
        }
        x -= side ? 23 : 0;
        for (row = first, y = 8 + feed_offset; y + tm.tmHeight <= r.bottom;
             row++, y += tm.tmHeight) {
            int k, mid = y + tm.tmHeight / 2;
            int edge = x + (side ? 17 : 7);
            if (row % 32 == 0 && row) {
                SetRect(&area, x, y + 2, x + 24, y + 3);
                FillRect(dc, &area, GetSysColorBrush(COLOR_3DHIGHLIGHT));
                SetRect(&area, x, y + 1, x + 24, y + 2);
                FillRect(dc, &area, GetSysColorBrush(COLOR_3DSHADOW));
            }
            {
                HGDIOBJ saved = SelectObject(dc, GetSysColorBrush(COLOR_3DSHADOW));
                HGDIOBJ pen0 = SelectObject(dc, GetStockObject(NULL_PEN));
                Ellipse(dc, edge - 4, mid - 4, edge + 5, mid + 5);
                SelectObject(dc, GetSysColorBrush(COLOR_BTNFACE));
                Ellipse(dc, edge - 3, mid - 2, edge + 4, mid + 4);
                SelectObject(dc, pen0);
                SelectObject(dc, saved);
            }
            for (k = 0; k < tm.tmHeight - 2; k += 4) {
                int seam = x + (side ? 10 : 14);
                MoveToEx(dc, seam, y + k, NULL);
                LineTo(dc, seam, y + k + 2);
            }
            if (row == ROWS) {
                MoveToEx(dc, x, y, NULL);
                LineTo(dc, x + 24, y);
            } else if (!(row % 32)) {
                for (k = 0; k < 24; k += 4) {
                    MoveToEx(dc, x + k, y, NULL);
                    LineTo(dc, x + k + 2, y);
                }
            }
            if (row >= visible_rows)
                continue;
            if (side && punched_rows[row]) {
                for (k = -4; k <= 4; k += 4) {
                    SetRect(&area, x + 2, mid + k - 1, x + 6, mid + k + 1);
                    FillRect(dc, &area, GetStockObject(BLACK_BRUSH));
                }
            }
            if (!side && roll->page * ROWS + row + 1 == roll->count) {
                POINT arrow[3];
                arrow[0].x = arrow[2].x = x + 16;
                arrow[1].x = x + 23;
                arrow[0].y = mid - 5;
                arrow[1].y = mid;
                arrow[2].y = mid + 5;
                SelectObject(dc, GetStockObject(BLACK_BRUSH));
                Polygon(dc, arrow, 3);
                SetRect(&area, x + 14, mid - 5, x + 16, mid + 6);
                FillRect(dc, &area, GetStockObject(BLACK_BRUSH));
                SelectObject(dc, GetSysColorBrush(COLOR_BTNFACE));
            }
        }
    }
    SelectObject(dc, brush);
    SelectObject(dc, pen);
    SelectObject(dc, font);
}
static void refresh(void)
{
    Row rows[ROWS];
    char text[ROWS * (COLS + 2) + 1], *at = text;
    int n, i;
    if (roll->follow)
        roll->page = last_page();
    n = read_page(roll->page, rows);
    if (n < 0) {
        ural1_pause(&run.cpu);
        run.failed = 1;
        warning("Cannot read the printer spool.");
        return;
    }
    displayed = roll;
    visible_rows = n;
    for (i = 0; i < n; i++) {
        punched_rows[i] = !strncmp(rows[i], "[P] ", 4);
        at += sprintf(at, "%s\r\n", rows[i]);
    }
    *at = 0;
    painting = 1;
    SetWindowText(edit, text);
    if (!roll->follow)
        SendMessage(edit, EM_SETSEL, 0, 0);
    if (roll->follow) {
        SendMessage(edit, EM_SETSEL, at - text, at - text);
        SendMessage(edit, EM_SCROLLCARET, 0, 0);
    }
    if (roll->page == last_page())
        roll->seen = roll->count;
    caption();
    painting = 0;
    roll->shown = roll->count;
}
int paper_jump(unsigned long page)
{
    if (!window || !page || page > last_page() + 1)
        return 0;
    scan.source = NULL;
    roll->follow = 0;
    roll->page = page - 1;
    feed_position(0);
    refresh();
    return 1;
}
void paper_find(const char *query, int reverse)
{
    DWORD sel;
    if (!window || !query || !*query || strlen(query) >= COLS)
        return;
    sel = SendMessage(edit, EM_GETSEL, 0, 0);
    if (query != roll->query)
        strcpy(roll->query, query);
    strcpy(scan.key, query);
    CharUpper(scan.key);
    scan.source = roll;
    scan.reverse = reverse;
    scan.start = scan.page = roll->page;
    scan.offset = reverse ? LOWORD(sel) : HIWORD(sel);
    scan.count = roll->count;
    scan.wrapped = 0;
    caption();
}
static void find_tick(void)
{
    Row rows[ROWS];
    unsigned long last = scan.count ? (scan.count - 1) / ROWS : 0;
    int len = strlen(scan.key), row, n, at = 0, match = -1;
    if (roll != scan.source || !paper_visible()) {
        scan.source = NULL;
        return;
    }
    n = read_page(scan.page, rows);
    if (n < 0) {
        scan.source = NULL;
        SetWindowText(footer, "Cannot read the printer archive.");
        return;
    }
    n = min((unsigned)n, scan.count - scan.page * ROWS);
    for (row = 0; row < n; row++) {
        char *line = rows[row], *p;
        CharUpper(line);
        for (p = line; (p = strstr(p, scan.key)) != NULL; p++) {
            int pos = at + (p - line);
            if (scan.page == scan.start) {
                int first = scan.reverse ? pos + len <= scan.offset : pos >= scan.offset;
                if (first == scan.wrapped)
                    continue;
            }
            match = pos;
            if (!scan.reverse)
                break;
        }
        if (match >= 0 && !scan.reverse)
            break;
        at += strlen(line) + 2;
    }
    if (match >= 0) {
        paper_jump(scan.page + 1);
        SendMessage(edit, EM_SETSEL, match, match + len);
        SendMessage(edit, EM_SCROLLCARET, 0, 0);
        InvalidateRect(window, NULL, FALSE);
        return;
    }
    if (scan.wrapped && scan.page == scan.start) {
        scan.source = NULL;
        SetWindowText(footer, "No match on this roll.   Ctrl+F searches again.");
        return;
    }
    if (scan.reverse) {
        if (!scan.page) {
            scan.wrapped = 1;
            scan.page = last;
        } else
            scan.page--;
    } else if (scan.page == last) {
        scan.page = 0;
        scan.wrapped = 1;
    } else
        scan.page++;
}
static BOOL CALLBACK prompt(HWND w, UINT msg, WPARAM wp, LPARAM lp)
{
    static int jump;
    char text[96];
    if (msg == WM_INITDIALOG) {
        jump = (int)lp;
        SendDlgItemMessage(w, 72, EM_LIMITTEXT, COLS - 1, 0);
        if (jump) {
            SetWindowText(w, "Go to page");
            SetDlgItemText(w, IDOK, "Go");
            sprintf(text, "&Page (1 to %lu)", last_page() + 1);
            SetDlgItemText(w, 71, text);
            sprintf(text, "%lu", roll->page + 1);
            SetDlgItemText(w, 72, text);
        } else
            SetDlgItemText(w, 72, roll->query);
        /* Win95 can defer the first show until idle while the desk is
           continuously repainting. Make the modal prompt visible now. */
        ShowWindow(w, SW_SHOW);
        UpdateWindow(w);
        return TRUE;
    }
    if (msg == WM_COMMAND && LOWORD(wp) == IDCANCEL) {
        EndDialog(w, 0);
        return TRUE;
    }
    if (msg == WM_COMMAND && LOWORD(wp) == IDOK) {
        GetDlgItemText(w, 72, text, sizeof text);
        if (jump) {
            if (!*text || strspn(text, "0123456789") != strlen(text) ||
                !paper_jump(strtoul(text, NULL, 10))) {
                SetDlgItemText(w, 71, "Enter a page number within this roll.");
                SendDlgItemMessage(w, 72, EM_SETSEL, 0, -1);
                SetFocus(GetDlgItem(w, 72));
                return TRUE;
            }
        } else {
            if (!*text)
                return TRUE;
            paper_find(text, 0);
        }
        EndDialog(w, 1);
        return TRUE;
    }
    return FALSE;
}
static LRESULT CALLBACK paper_proc(HWND w, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(w, &ps);
        if (edit)
            stationery(w, dc);
        EndPaint(w, &ps);
        return 0;
    }
    case WM_GETMINMAXINFO:
        ((MINMAXINFO *)lp)->ptMinTrackSize.x = 424;
        ((MINMAXINFO *)lp)->ptMinTrackSize.y = 164;
        return 0;
    case WM_CLOSE:
        scan.source = NULL;
        ShowWindow(w, SW_HIDE);
        return 0;
    case WM_CTLCOLORSTATIC:
        if ((HWND)lp != edit)
            break;
        SetTextColor((HDC)wp, RGB(0, 0, 0));
        SetBkColor((HDC)wp, paper_color);
        return (LRESULT)sheet;
    case WM_SIZE:
        if (edit && footer) {
            int h = max(1, (int)HIWORD(lp) - 68);
            MoveWindow(edit, 32, 8, max(1, (int)LOWORD(lp) - 64), h, TRUE);
            MoveWindow(footer, 10, h + 12, max(1, (int)LOWORD(lp) - 20), 18, TRUE);
            MoveWindow(prev_button, 8, h + 34, 99, 26, TRUE);
            MoveWindow(next_button, 113, h + 34, 99, 26, TRUE);
            MoveWindow(follow_button, 225, h + 34, 170, 26, TRUE);
        }
        return 0;
    case WM_COMMAND:
        if (lp && LOWORD(wp) == 1) {
            if (HIWORD(wp) == EN_VSCROLL)
                InvalidateRect(w, NULL, FALSE);
            if (HIWORD(wp) == EN_VSCROLL && !painting && GetFocus() == edit) {
                roll->follow = 0;
                caption();
            }
            return 0;
        }
        scan.source = NULL;
        switch (LOWORD(wp)) {
        case FIND_NEXT:
        case FIND_BACK:
            if (*roll->query) {
                paper_find(roll->query, LOWORD(wp) == FIND_BACK);
                return 0;
            }
            /* Ask for the initial query. */
        case PAPER_FIND:
        case GOTO_PAGE:
            DialogBoxParam(GetModuleHandle(NULL), MAKEINTRESOURCE(70), w, prompt,
                           LOWORD(wp) == GOTO_PAGE);
            SetFocus(edit);
            return 0;
        case TEAR:
            if (paper_at_risk()) {
                if (!paper_confirm())
                    return 0;
            } else if ((roll->count || roll->waiting) &&
                       MessageBox(w, "Clear every page? Save all as text first to keep a copy.",
                                  "Tear off", MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) != IDYES)
                return 0;
            clear_roll();
            break;
        case SAVE_PAPER:
            export_paper(w);
            return 0;
        case COPY_LINE:
            if (LOWORD(SendMessage(edit, EM_GETSEL, 0, 0)) ==
                HIWORD(SendMessage(edit, EM_GETSEL, 0, 0)))
                SendMessage(edit, EM_SETSEL, 0, -1);
            SendMessage(edit, WM_COPY, 0, 0);
            return 0;
        case FOLLOW:
            roll->follow = !roll->follow;
            break;
        case FIRST_PAGE:
            roll->page = 0;
            roll->follow = 0;
            break;
        case PREVIOUS_PAGE:
            if (roll->page)
                roll->page--;
            roll->follow = 0;
            break;
        case NEXT_PAGE:
            if (roll->page < last_page())
                roll->page++;
            roll->follow = 0;
            break;
        case LAST_PAGE:
            roll->follow = 1;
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
    int automatic = !open && !roll->opened && roll->count && !example.active;
    if (!roll->opened && roll->count) {
        if (!example.active && workspace != RESEARCH)
            open = 1;
        else if (workspace == RESEARCH && !*run.alert && !*dbg->hit)
            message("Printer output ready. Ctrl+P shows the paper.");
        roll->opened = 1;
    }
    if (open && !window) {
        WNDCLASS wc;
        RECT r;
        HMENU bar = CreateMenu(), file = CreatePopupMenu(), view = CreatePopupMenu();
        memset(&wc, 0, sizeof wc);
        wc.lpszClassName = "PrinterView";
        wc.lpfnWndProc = paper_proc;
        wc.hInstance = GetModuleHandle(NULL);
        wc.hIcon = LoadIcon(wc.hInstance, MAKEINTRESOURCE(2));
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        RegisterClass(&wc);
        {
            HDC screen = GetDC(NULL);
            paper_color =
                GetDeviceCaps(screen, BITSPIXEL) <= 8 ? RGB(255, 255, 255) : RGB(255, 253, 237);
            ReleaseDC(NULL, screen);
        }
        sheet = CreateSolidBrush(paper_color);
        AppendMenu(file, MF_STRING, COPY_LINE, "&Copy selection or page");
        AppendMenu(file, MF_STRING, SAVE_PAPER, "&Save all as text...");
        AppendMenu(file, MF_STRING, TEAR, "&Tear off paper...");
        AppendMenu(view, MF_STRING, PAPER_FIND, "&Find...\tCtrl+F");
        AppendMenu(view, MF_STRING, FIND_NEXT, "Find &next\tF3");
        AppendMenu(view, MF_STRING, FIND_BACK, "Find &previous\tShift+F3");
        AppendMenu(view, MF_STRING, GOTO_PAGE, "&Go to page...\tCtrl+G");
        AppendMenu(view, MF_SEPARATOR, 0, NULL);
        AppendMenu(view, MF_STRING, FOLLOW, "F&ollow");
        AppendMenu(view, MF_STRING, FIRST_PAGE, "F&irst page");
        AppendMenu(view, MF_STRING, PREVIOUS_PAGE, "P&revious page");
        AppendMenu(view, MF_STRING, NEXT_PAGE, "Ne&xt page");
        AppendMenu(view, MF_STRING, LAST_PAGE, "&Last page");
        AppendMenu(bar, MF_POPUP, (UINT)file, "&Paper");
        AppendMenu(bar, MF_POPUP, (UINT)view, "&View");
        window = CreateWindow(wc.lpszClassName, "Printer", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                              max(0, GetSystemMetrics(SM_CXSCREEN) - 512), 55, 495, 267,
                              desk_window, bar, wc.hInstance, NULL);
        if (!window)
            return;
        view_attach(window, V_PAPER);
        prev_button = CreateWindow("BUTTON", "< Previous", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 0, 0,
                                   1, 1, window, (HMENU)PREVIOUS_PAGE, wc.hInstance, NULL);
        next_button = CreateWindow("BUTTON", "Next >", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 0, 0, 1,
                                   1, window, (HMENU)NEXT_PAGE, wc.hInstance, NULL);
        follow_button = CreateWindow("BUTTON", "Follow output",
                                     WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_CHECKBOX, 0, 0, 1, 1,
                                     window, (HMENU)FOLLOW, wc.hInstance, NULL);
        SendMessage(prev_button, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), FALSE);
        SendMessage(next_button, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), FALSE);
        SendMessage(follow_button, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), FALSE);
        GetClientRect(window, &r);
        edit = CreateWindow("EDIT", "",
                            WS_VISIBLE | WS_CHILD | WS_TABSTOP | ES_READONLY | ES_MULTILINE |
                                WS_VSCROLL | ES_AUTOVSCROLL | ES_NOHIDESEL,
                            0, 0, r.right, r.bottom, window, (HMENU)1, wc.hInstance, NULL);
        footer = CreateWindow("STATIC", "", WS_CHILD | WS_VISIBLE | SS_LEFT | SS_NOPREFIX, 0, 0, 1,
                              1, window, NULL, wc.hInstance, NULL);
        SendMessage(footer, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), FALSE);
        SendMessage(window, WM_SIZE, 0, MAKELPARAM(r.right, r.bottom));
        SendMessage(edit, WM_SETFONT, (WPARAM)GetStockObject(ANSI_FIXED_FONT), TRUE);
        SendMessage(edit, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(16, 12));
    }
    if (!window)
        return;
    if (paper_visible())
        roll->unread = 0;
    /* Pause before a refresh can discard the selection, including across
       a 256-line boundary or during a mouse drag. */
    if (displayed == roll && roll->follow && IsWindowVisible(window) && !painting) {
        DWORD range = SendMessage(edit, EM_GETSEL, 0, 0);
        if (LOWORD(range) != HIWORD(range) ||
            (GetCapture() == edit && roll->count != roll->shown)) {
            roll->follow = 0;
            caption();
        }
    }
    if (scan.source == roll && !open)
        return;
    if (!roll->follow)
        feed_position(0);
    else if (!open && animations && roll->count > roll->shown && IsWindowVisible(window) &&
             !feed_offset) {
        feed_started = GetTickCount();
        feed_position(12);
    }
    if ((open && (roll->follow || displayed != roll || !visible_rows)) ||
        (roll->follow && roll->count != roll->shown && IsWindowVisible(window)))
        refresh();
    else if (previous != run.cpu.print_count || groups != run.cpu.count_groups ||
             roll->count != roll->shown) {
        caption();
        roll->shown = roll->count;
    }
    previous = run.cpu.print_count;
    groups = run.cpu.count_groups;
    if (open && open != PREPARE_VIEW) {
        roll->unread = 0;
        if (!IsWindowVisible(window) || IsIconic(window))
            ShowWindow(window, automatic && view_show(V_PAPER) != SW_SHOWMAXIMIZED
                                   ? SW_SHOWNOACTIVATE
                                   : view_show(V_PAPER));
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

/* Each session owns its archive handle and tail. The EDIT is only a view. */
void switch_paper(int restore)
{
    int failed = run.failed;
    scan.source = NULL;
    if (roll == &operator_roll)
        saved_visible = window && IsWindowVisible(window);
    else
        clear_roll();
    run.failed = failed;
    if (window)
        ShowWindow(window, SW_HIDE);
    roll = restore ? &operator_roll : &example_roll;
    feed_position(0);
    if (!restore) {
        roll->follow = 1;
        roll->opened = 0;
    }
    if (workspace == OPERATOR_DESK || (restore && saved_visible && workspace != RESEARCH)) {
        refresh();
        ShowWindow(window, SW_SHOWNOACTIVATE);
    }
}

/* Stream the paper one page at a time. Stage an independent archive until
   the complete session has passed validation and the operator accepts it. */
static Spool staged;
static int paper_rows(FILE *f, Row *rows, unsigned n, int load)
{
    unsigned i;
    for (i = 0; i < n; i++) {
        BYTE len = load ? 0 : (BYTE)strlen(rows[i]);
        if (!state_bytes(f, &len, 1, load) || len >= COLS || !state_bytes(f, rows[i], len, load))
            return 0;
        rows[i][len] = 0;
        if (strlen(rows[i]) != len)
            return 0;
    }
    return 1;
}
int paper_save(FILE *f)
{
    Row rows[ROWS];
    unsigned i;
    if (!state_bytes(f, &roll->count, 4, 0) || !state_bytes(f, &roll->waiting, 4, 0))
        return 0;
    for (i = 0; i <= last_page(); i++) {
        int n = read_page(i, rows);
        if (n < 0 || !paper_rows(f, rows, n, 0))
            return 0;
    }
    return paper_rows(f, roll->pending, roll->waiting, 0);
}
int paper_stage(FILE *f)
{
    unsigned count, n;
    Spool *old = roll;
    int ok = 0;
    roll = &staged;
    if (!state_bytes(f, &count, 4, 1) || count > 0x7ffffffful / COLS ||
        !state_bytes(f, &roll->waiting, 4, 1) || (unsigned)roll->waiting > 3)
        goto done;
    while (roll->count < count) {
        n = min(ROWS, count - roll->count);
        if (!reserve_line() || !paper_rows(f, roll->tail, n, 1))
            goto done;
        roll->count += n;
    }
    ok = paper_rows(f, roll->pending, roll->waiting, 1);
done:
    roll = old;
    return ok;
}
void paper_finish(int commit)
{
    Spool *old = roll;
    int failed = run.failed;
    if (!commit)
        roll = &staged;
    clear_roll();
    roll = old;
    run.failed = failed;
    if (commit) {
        *roll = staged;
        roll->follow = 1;
        roll->opened = 1;
        if (window)
            refresh();
    }
    memset(&staged, 0, sizeof staged);
}

void paper_preferences(int save)
{
    if (save > 0) {
        pref_write("FollowPaper", operator_roll.follow);
        pref_write("WarnPaper", warn_paper);
    } else {
        if (!save)
            warn_paper = pref_read("WarnPaper", 0, 0, 1);
        operator_roll.follow = save ? 1 : pref_read("FollowPaper", 1, 0, 1);
        if (window)
            refresh();
    }
}
int paper_message(MSG *msg)
{
    if (!window || (msg->hwnd != window && GetParent(msg->hwnd) != window))
        return 0;
    if (msg->message == WM_KEYDOWN) {
        int ctrl = GetKeyState(VK_CONTROL) < 0;
        int id = ctrl && msg->wParam == 'F'   ? PAPER_FIND
                 : ctrl && msg->wParam == 'G' ? GOTO_PAGE
                 : msg->wParam == VK_F3       ? (GetKeyState(VK_SHIFT) < 0 ? FIND_BACK : FIND_NEXT)
                                              : 0;
        if (id) {
            SendMessage(window, WM_COMMAND, id, 0);
            return 1;
        }
    }
    if (msg->message == WM_KEYDOWN && msg->wParam == VK_ESCAPE) {
        if (scan.source) {
            scan.source = NULL;
            caption();
            return 1;
        }
        ShowWindow(window, SW_HIDE);
        return 1;
    }
    return msg->message == WM_KEYDOWN && msg->wParam == VK_TAB && IsDialogMessage(window, msg);
}
