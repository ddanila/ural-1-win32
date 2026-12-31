#include "debug.h"

enum {
    DRUM = 1000,
    TRACE,
    RULES,
    DETAIL,
    FIND_GRID,
    GRID,
    ADDR,
    GO,
    FOLLOW,
    TOGGLE,
    UNTIL,
    WATCH_RANGE,
    SWITCH_RULE,
    REMOVE_RULE,
    CLEAR_RULES,
    COPY_ROW,
    SAVE_GRID,
    RECORD_LOG,
    CLEAR_LOG,
    SOURCE,
    CLEAR_MARKS,
    STOP_TARGET,
    END_ID
};
static HWND trace_info, win, regbox, header, footer, controls[END_ID - DRUM], keys[4];
#define W(id) controls[(id) - DRUM]
static int narrow;
static int tab = DRUM, expanded, follow = 1, tail = 1;
static DWORD refreshed;
static unsigned previous_total;
static unsigned selected_seq;
static int expired;
static Debug *trace_owner;
static char painted[128][128];
static unsigned painted_index[128];
static struct ural1 *const machine = &run.cpu;

static HWND make(const char *type, const char *label, int id, DWORD style)
{
    HWND c = CreateWindow(type, label, WS_CHILD | WS_VISIBLE | style, 0, 0, 1, 1, win, (HMENU)id,
                          GetModuleHandle(NULL), NULL);
    SendMessage(c, WM_SETFONT, (WPARAM)GetStockObject(id ? DEFAULT_GUI_FONT : ANSI_FIXED_FONT),
                FALSE);
    if (id >= DRUM)
        W(id) = c;
    return c;
}
static HWND button(int id, const char *s) { return make("BUTTON", s, id, WS_TABSTOP); }
static void place(HWND c, int x, int y, int w, int h)
{
    MoveWindow(c, x, y, max(1, w), max(1, h), TRUE);
}
static void grouped(char *s, uint64_t value, int digits)
{
    char raw[16];
    int i;
    octal(raw, value, digits);
    for (i = 0; i < digits; i++) {
        if (i && (digits - i) % 3 == 0)
            *s++ = ' ';
        *s++ = raw[i];
    }
    *s = 0;
}
static int fixed_width = 8, line_height = 16;
static void arrange(void)
{
    RECT r;
    int i, w, h, y, unit, x, compact, bottom;
    GetClientRect(win, &r);
    w = r.right;
    h = r.bottom;
    {
        HDC dc = GetDC(win);
        TEXTMETRIC tm;
        HGDIOBJ font = SelectObject(dc, GetStockObject(ANSI_FIXED_FONT));
        GetTextMetrics(dc, &tm);
        fixed_width = tm.tmAveCharWidth;
        line_height = tm.tmHeight + 3;
        SelectObject(dc, font);
        ReleaseDC(win, dc);
    }
    compact = narrow = w < max(625, 76 * fixed_width + 40);
    SendMessage(W(GRID), LB_SETHORIZONTALEXTENT,
                (tab == TRACE ? (compact ? 42 : 73)
                 : compact    ? 43
                              : 53) *
                        fixed_width +
                    5,
                0);
    bottom = compact ? (tab == TRACE ? 112 : 145) : 96;
    y = expanded && tab != TRACE ? (compact ? 190 : 151)
                                 : max(compact ? 98 : 80, (compact ? 5 : 4) * line_height + 8);
    place(regbox, 12, 7, w - 24, y - 9);
    for (i = DRUM; i <= FIND_GRID; i++)
        place(W(i), 8 + (i - DRUM) * min(108, (w - 16) / 5), y, min(108, (w - 16) / 5) - 4, 25);
    place(header, 11, y + 30, w - 22, line_height);
    {
        int compare = line_height * (compact ? 5 : 4) + 8;
        place(W(GRID), 8, y + 32 + line_height, w - 16,
              h - y - bottom - 37 - line_height - (tab == TRACE ? compare : 0));
        place(trace_info, 12, h - bottom - compare - 1, w - 24, compare);
    }
    ShowWindow(trace_info, tab == TRACE ? SW_SHOW : SW_HIDE);
    place(footer, 11, h - bottom, w - 22, compact ? 36 : 20);
    for (i = ADDR; i < END_ID; i++)
        ShowWindow(W(i), SW_HIDE);
    x = 8;
    y = h - (compact && tab != TRACE ? 106 : 73);
    for (i = ADDR; i < END_ID; i++) {
        int width = 78;
        if (i == SOURCE)
            continue;
        if (i == ADDR || i == GO || i == TOGGLE || i == WATCH_RANGE) {
            if (tab == TRACE)
                continue;
        } else if (i == FOLLOW || i == COPY_ROW || i == SAVE_GRID) {
            if (tab == RULES)
                continue;
        } else if (i == UNTIL || i == CLEAR_MARKS) {
            if (tab != DRUM)
                continue;
        } else if (i >= SWITCH_RULE && i <= CLEAR_RULES) {
            if (tab != RULES)
                continue;
        } else if (i == STOP_TARGET) {
            if (tab != RULES)
                continue;
        } else if (tab != TRACE)
            continue;
        if (i == ADDR)
            width = 90;
        if (i == GO)
            width = 39;
        if (i == TOGGLE)
            width = 73;
        if (i == WATCH_RANGE)
            width = 65;
        if (i == UNTIL)
            width = 63;
        if (i == FOLLOW)
            width = 74;
        if (i == COPY_ROW)
            width = 50;
        if (i == SAVE_GRID)
            width = 61;
        if (i == CLEAR_MARKS)
            width = 62;
        if (i == RECORD_LOG)
            width = compact ? 104 : 118;
        if (i == STOP_TARGET)
            width = 88;
        if (tab == TRACE && compact && i == CLEAR_LOG)
            width = 68;
        if (i == GO && tab == RULES)
            continue;
        if (x + width > w - 8) {
            y += 32;
            x = 8;
        }
        place(W(i), x, y, width, 26);
        ShowWindow(W(i), SW_SHOW);
        x += width + 3;
    }
    unit = (w - 16) / 5;
    for (i = 0; i < 4; i++)
        place(keys[i], 8 + i * unit, h - 37, unit - 4, 28);
    place(W(SOURCE), 8 + 4 * unit, h - 37, unit, 28);
    ShowWindow(W(SOURCE), SW_SHOW);
}
static int selection_index(void) { return SendMessage(W(GRID), LB_GETCURSEL, 0, 0); }
static unsigned rows(void)
{
    return tab == DRUM ? 2048 : tab == TRACE ? dbg->count : dbg->rules.count;
}
static void row_text(unsigned n, char *s)
{
    if (tab == DRUM) {
        char cmd[40], pair[20] = "";
        decode(cmd, machine->drum[n]);
        if (!(n & 1))
            sprintf(pair, "%06o%06o", machine->drum[n], machine->drum[n + 1]);
        sprintf(s, "%c%c%c%c  %04o    %06o    %-15s %s", machine->pc == n ? '>' : ' ',
                debug_match(n, 0) ? 'B' : ' ', debug_match(n, 1) ? 'W' : ' ',
                dbg->dirty[n] ? '*' : ' ', n, machine->drum[n], cmd, pair);
    } else if (tab == TRACE)
        debug_format(s, history(n));
    else {
        Break *b = dbg->rules.items + n;
        sprintf(s, "  [%c]    %-10s %04o", b->enabled ? 'X' : ' ', b->write ? "Write" : "Execute",
                b->first);
        if (b->last != b->first)
            sprintf(s + strlen(s), "-%04o", b->last);
    }
}
static void display_row(unsigned n, char *line)
{
    if (tab == TRACE) {
        Entry *e = history(n);
        char cmd[40];
        decode(cmd, e->cmd);
        {
            const char *event = e->stop     ? stop_label(e->stop)
                                : e->writes ? "Write"
                                : e->output ? "Output"
                                : e->device ? "Tape"
                                            : "";
            if (narrow)
                sprintf(line, "%04o %06o %-12s %.16s", e->pc, e->cmd, cmd, event);
            else
                sprintf(line, "%7u %04o %06o %-12s %5u %9lu %7lu %.15s", e->seq, e->pc, e->cmd, cmd,
                        e->tacts, (unsigned long)(e->start / 1000000),
                        (unsigned long)((e->end - e->start) / 1000000), event);
        }
    } else if (narrow && tab == DRUM) {
        char cmd[40], pair[20] = "";
        decode(cmd, machine->drum[n]);
        if (!(n & 1))
            sprintf(pair, "%06o%06o", machine->drum[n], machine->drum[n + 1]);
        sprintf(line, "%c%c%c%c %04o %06o %-12s %s", machine->pc == n ? '>' : ' ',
                debug_match(n, 0) ? 'B' : ' ', debug_match(n, 1) ? 'W' : ' ',
                dbg->dirty[n] ? '*' : ' ', n, machine->drum[n], cmd, pair);
    } else
        row_text(n, line);
}
static void draw_item(DRAWITEMSTRUCT *d)
{
    char line[384];
    unsigned n = d->itemID;
    int selected = d->itemState & ODS_SELECTED;
    COLORREF fg = GetSysColor(selected ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT);
    HGDIOBJ old;
    FillRect(d->hDC, &d->rcItem, GetSysColorBrush(selected ? COLOR_HIGHLIGHT : COLOR_WINDOW));
    if (n >= rows())
        return;
    display_row(n, line);
    strcpy(painted[n % 128], line);
    painted_index[n % 128] = n;
    if (!selected && tab == DRUM && GetSysColor(COLOR_WINDOW) == RGB(255, 255, 255)) {
        if (n == machine->pc)
            fg = RGB(0, 0, 180);
        else if (line[1] == 'B' || line[2] == 'W')
            fg = RGB(180, 0, 0);
        else if (dbg->dirty[n])
            fg = RGB(0, 115, 75);
    }
    old = SelectObject(d->hDC, GetStockObject(ANSI_FIXED_FONT));
    SetBkMode(d->hDC, TRANSPARENT);
    SetTextColor(d->hDC, fg);
    TextOut(d->hDC, d->rcItem.left + 3, d->rcItem.top + 1, line, strlen(line));
    if (tab == DRUM && (line[1] == 'B' || line[2] == 'W' || line[3] == '*')) {
        int i;
        TEXTMETRIC metrics;
        GetTextMetrics(d->hDC, &metrics);
        for (i = 1; i <= 3; i++) {
            RECT tick = d->rcItem;
            if (line[i] == ' ')
                continue;
            tick.top = tick.bottom - 2;
            tick.left += 3 + i * metrics.tmAveCharWidth;
            tick.right = tick.left + metrics.tmAveCharWidth - 1;
            FillRect(d->hDC, &tick,
                     GetSysColorBrush(selected ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT));
        }
    }
    if (d->itemState & ODS_FOCUS)
        DrawFocusRect(d->hDC, &d->rcItem);
    SelectObject(d->hDC, old);
}
static void set_label(HWND c, const char *s)
{
    char old[768];
    GetWindowText(c, old, sizeof old);
    if (strcmp(old, s))
        SetWindowText(c, s);
}
static void center_drum(int at)
{
    RECT r;
    GetClientRect(W(GRID), &r);
    SendMessage(W(GRID), LB_SETTOPINDEX, max(0, at - r.bottom / 36), 0);
}
/* Compare only visible presentation rows. The list box handles scrolling,
   focus and selection itself, including after a trace ring wrap. */
static void refresh_rows(unsigned count)
{
    HWND grid = W(GRID);
    RECT client, row;
    int first = SendMessage(grid, LB_GETTOPINDEX, 0, 0);
    unsigned n;
    char line[128];
    if (first < 0 || !IsWindowVisible(grid) || IsIconic(win))
        return;
    GetClientRect(grid, &client);
    for (n = first; n < count; n++) {
        unsigned slot = n % 128;
        if (SendMessage(grid, LB_GETITEMRECT, n, (LPARAM)&row) == LB_ERR ||
            row.top >= client.bottom)
            break;
        display_row(n, line);
        if (painted_index[slot] != n || strcmp(line, painted[slot]))
            InvalidateRect(grid, &row, FALSE);
    }
}
static void update_grid(void)
{
    unsigned n = rows(), i;
    int old = SendMessage(W(GRID), LB_GETCOUNT, 0, 0);
    if ((unsigned)old != n) {
        SendMessage(W(GRID), WM_SETREDRAW, FALSE, 0);
        if ((unsigned)old > n) {
            SendMessage(W(GRID), LB_RESETCONTENT, 0, 0);
            old = 0;
        }
        for (i = old; i < n; i++)
            if (SendMessage(W(GRID), LB_ADDSTRING, 0, 0) < 0)
                break;
        SendMessage(W(GRID), WM_SETREDRAW, TRUE, 0);
    }
    if (!n && tab == TRACE)
        selected_seq = expired = 0;
    if (n) {
        int at = selection_index();
        if (tab == DRUM && follow)
            at = machine->pc;
        if (tab == TRACE) {
            unsigned dropped = dbg->total - n;
            if (trace_owner != dbg || dbg->total < previous_total || tail) {
                trace_owner = dbg;
                selected_seq = tail ? dbg->total : 0;
                expired = 0;
            }
            if (selected_seq && selected_seq <= dropped)
                expired = 1;
            at = selected_seq > dropped ? (int)(selected_seq - dropped - 1) : 0;
            selected_seq = history(at)->seq;
            previous_total = dbg->total;
        }
        if (at < 0)
            at = 0;
        if (at != selection_index()) {
            SendMessage(W(GRID), LB_SETCURSEL, at, 0);
            if (tab == DRUM)
                center_drum(at);
        }
    }
    refresh_rows(n);
}
static Entry compared;
static int has_comparison;
/* Highlight complete changed digits. One tick per changed bit, high bit first. */
static void field(HDC dc, int y, int col, int digits, int bits, uint64_t before, uint64_t after,
                  int width, int step)
{
    uint64_t delta = before ^ after;
    int i, k;
    for (i = digits - 1; i >= 0; i--, delta >>= bits) {
        int gap = bits == 3 && digits > 4 ? (digits - 1) / 3 - (digits - 1 - i) / 3 : 0;
        int x = (col + i + gap) * width;
        RECT r;
        if (!(delta & ((1 << bits) - 1)))
            continue;
        SetRect(&r, x, y, x + width, y + step - 3);
        FillRect(dc, &r, GetSysColorBrush(COLOR_HIGHLIGHT));
        SetTextColor(dc, GetSysColor(COLOR_HIGHLIGHTTEXT));
        {
            char ch = "0123456789ABCDEF"[(after >> (bits * (digits - i - 1))) & ((1 << bits) - 1)];
            TextOut(dc, x, y, &ch, 1);
        }
        for (k = 0; k < bits; k++)
            if (delta & (1 << (bits - 1 - k))) {
                int left = x + k * width / bits;
                SetRect(&r, left, y + step - 2, max(left + 1, x + (k + 1) * width / bits - 1),
                        y + step + 1);
                FillRect(dc, &r, GetSysColorBrush(COLOR_BTNTEXT));
            }
    }
}
static void draw_comparison(DRAWITEMSTRUCT *item)
{
    HDC dc = item->hDC;
    HGDIOBJ font = SelectObject(dc, GetStockObject(ANSI_FIXED_FONT));
    TEXTMETRIC tm;
    Entry *e = &compared;
    int i, step, width;
    char text[320], *p = text;
    GetTextMetrics(dc, &tm);
    step = tm.tmHeight + 3;
    width = tm.tmAveCharWidth;
    FillRect(dc, &item->rcItem, GetSysColorBrush(COLOR_BTNFACE));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, GetSysColor(COLOR_BTNTEXT));
    if (!has_comparison) {
        strcpy(text, "No completed instructions. F7 steps or F5 runs.");
        TextOut(dc, 0, 0, text, strlen(text));
        SelectObject(dc, font);
        return;
    }
    for (i = 0; i < 2; i++) {
        Sample *sample = i ? &e->after : &e->before;
        char a[20], b[20];
        grouped(a, sample->s, 13);
        grouped(b, sample->r, 12);
        sprintf(text, "%-7sS %s R %s", i ? "After" : "Before", a, b);
        if (!narrow)
            sprintf(text + strlen(text), "  F %04o  Flags %02X", sample->f, sample->flags);
        TextOut(dc, 0, i * step, text, strlen(text));
    }
    if (narrow) {
        sprintf(text, "F %04o > %04o    Flags %02X > %02X", e->before.f, e->after.f,
                e->before.flags, e->after.flags);
        TextOut(dc, 0, 2 * step + 4, text, strlen(text));
    }
    sprintf(text, "#%u  %u tact%s  %lu ms  +%lu ms", e->seq, e->tacts, e->tacts == 1 ? "" : "s",
            (unsigned long)(e->start / 1000000), (unsigned long)((e->end - e->start) / 1000000));
    TextOut(dc, 0, (narrow ? 3 : 2) * step + 4, text, strlen(text));
    *p = 0;
    if (e->writes)
        p += sprintf(p, "Write %04o-%04o   ", e->first, e->last);
    if (e->device)
        p += sprintf(p, "%s zone %04o   ",
                     e->device == 1   ? "Punch"
                     : e->device == 2 ? "Play"
                                      : "Record",
                     e->zone);
    if (e->output)
        p += sprintf(p, "%s   ", e->output == URAL1_FEED ? "Feed" : "Print");
    if (e->idle)
        p += sprintf(p, "%s   ", e->idle == URAL1_IDLE_SKIP ? "Skip" : "Retry");
    if (e->stop)
        p += sprintf(p, "%s   ", stop_label(e->stop));
    if (e->stage)
        strcpy(p, e->stage == 1 ? "Translation" : "Execution");
    TextOut(dc, 0, (narrow ? 4 : 3) * step + 4, text, strlen(text));
    field(dc, step, 9, 13, 3, e->before.s, e->after.s, width, step);
    field(dc, step, 29, 12, 3, e->before.r, e->after.r, width, step);
    if (narrow) {
        field(dc, 2 * step + 4, 9, 4, 3, e->before.f, e->after.f, width, step);
        field(dc, 2 * step + 4, 28, 2, 4, e->before.flags, e->after.flags, width, step);
    } else {
        field(dc, step, 48, 4, 3, e->before.f, e->after.f, width, step);
        field(dc, step, 60, 2, 4, e->before.flags, e->after.flags, width, step);
    }
    SelectObject(dc, font);
}
static void trace_selection(void)
{
    int n = selection_index();
    Entry *e = n >= 0 && (unsigned)n < dbg->count ? history(n) : NULL;
    if (has_comparison == !!e && (!e || !memcmp(e, &compared, sizeof compared)))
        return;
    if (e)
        compared = *e;
    has_comparison = !!e;
    InvalidateRect(trace_info, NULL, FALSE);
}
static void update_view(void)
{
    int i;
    struct ural1 *m = machine;
    Entry *e = &dbg->current;
    char s[768], a[20], b[20], cmd[32], *p;
    grouped(a, m->s, 13);
    grouped(b, m->r, 12);
    decode(cmd, m->command);
    p = s +
        sprintf(
            s,
            "PC %04o    Command %06o  %-14s Drum %06o    %lu ms\r\nS  %s    R %s    F %04o    "
            "Index %u\r\nPhi %u   Omega %u   Latch %u   Decoder %02o   Phase %u   Idle %u\r\n%s",
            m->pc, m->command, cmd, m->drum[m->pc], (unsigned long)(m->elapsed / 1000000), a, b,
            m->f, m->indexing, m->phi, m->omega, m->phi_latch, m->decoder, m->phase, m->idle,
            reason());
    if (narrow)
        p = s + sprintf(s,
                        "PC %04o  %06o  %-12s  Drum %06o\r\nS  %s  R %s  F %04o\r\nPhi %u Omega "
                        "%u Latch %u Index %u Decoder %02o\r\nPhase %u Idle %u   %lu ms   %s",
                        m->pc, m->command, cmd, m->drum[m->pc], a, b, m->f, m->phi, m->omega,
                        m->phi_latch, m->indexing, m->decoder, m->phase, m->idle,
                        (unsigned long)(m->elapsed / 1000000), reason());
    if (e->tacts)
        p += sprintf(p, "   |   In progress %04o %06o, tact %u", e->pc, e->cmd, e->tacts);
    if (narrow && expanded && tab != TRACE)
        sprintf(p,
                "\r\nSigns %u/%u Extra %02o/%02o Control %04o\r\nDevice %u Zone %04o Start %04o "
                "Seek %u\r\nProgress %u/%u  P %lu ms M %lu ms",
                m->sign, m->r_sign, m->extra, m->r_extra, m->control_address, m->device, m->zone,
                m->start, m->seeking, m->progress, m->length,
                (unsigned long)(m->punched_position / 1000000),
                (unsigned long)(m->magnetic_position / 1000000));
    else if (expanded && tab != TRACE)
        sprintf(p,
                "\r\nSign %u   R sign %u   Extra S %02o / R %02o   Control %04o\r\nDevice %u   "
                "Zone %04o   Start %04o   Progress %u/%u   Seek %u\r\nTape positions (ms)   "
                "Punched %lu    Magnetic %lu",
                m->sign, m->r_sign, m->extra, m->r_extra, m->control_address, m->device, m->zone,
                m->start, m->progress, m->length, m->seeking,
                (unsigned long)(m->punched_position / 1000000),
                (unsigned long)(m->magnetic_position / 1000000));
    if (expanded && tab != TRACE) {
        int n = selection_index();
        unsigned code = tab == DRUM && n >= 0 && n < 2048 ? m->drum[n] : m->command;
        unsigned op = (code >> 12) & 037;
        sprintf(s + strlen(s), "\r\n%s  %s", operations[op], descriptions[op]);
    }
    set_label(regbox, s);
    set_label(header,
              tab == DRUM ? (narrow ? "Mark Addr Octal  Instruction  Full word"
                                    : "Flags Address   Octal     Instruction     Full word")
              : tab == TRACE
                  ? (narrow ? "PC   Word   Instruction  Event"
                            : "    No. PC   Word   Instruction  Tacts  Start ms     +ms Event")
                  : " Enabled   Type       Address (octal)");
    if (tab == DRUM)
        strcpy(s, "> PC   B Execute   W Write   * Changed (Ctrl+Up/Down)");
    else if (tab == TRACE)
        sprintf(s, "%u retained   %u overwritten   %s", dbg->count, dbg->total - dbg->count,
                dbg->record ? "Recording" : "Flags (hex) 1 Phi  2 Omega  4 Latch  8 Index");
    else
        strcpy(s, "Enter an octal address or write range, e.g. 0204-0205.");
    if (narrow && tab == TRACE)
        sprintf(s,
                "%u retained   %u overwritten   %s\r\nFlags  1 Phi   2 Omega   4 Latch   8 Index",
                dbg->count, dbg->total - dbg->count, dbg->record ? "Recording" : "");
    update_grid();
    if (tab == TRACE && expired && dbg->count)
        strcpy(s, "Selected entry expired. Showing oldest retained entry.");
    if (dbg->target)
        sprintf(s, "Run to %04o armed. Cancel in Breakpoints.", dbg->target - 1);
    if (dbg->memory_error)
        strcpy(s, "Out of memory allocating trace history.");
    if (dbg->record_error)
        strcpy(s, "Trace recording failed. Check free space.");
    set_label(footer, s);
    set_label(W(RECORD_LOG), dbg->record ? "Stop recording" : "Record to file");
    set_label(W(FOLLOW),
              tab == DRUM ? (follow ? "Following" : "Follow PC") : (tail ? "Following" : "Follow"));
    if (!!IsWindowEnabled(W(SOURCE)) != (example.active && example.id < WORKS))
        EnableWindow(W(SOURCE), example.active && example.id < WORKS);
    for (i = 0; i < 4; i++)
        if (!!IsWindowEnabled(keys[i]) != !!available(GetDlgCtrlID(keys[i])))
            EnableWindow(keys[i], available(GetDlgCtrlID(keys[i])));
    if (tab == TRACE)
        trace_selection();
}
static void select_tab(int id)
{
    int i;
    tab = id;
    memset(painted, 0, sizeof painted);
    EnableWindow(W(FIND_GRID), tab != RULES);
    EnableWindow(W(DETAIL), tab != TRACE);
    SendMessage(W(GRID), LB_RESETCONTENT, 0, 0);
    SendMessage(W(GRID), LB_SETHORIZONTALEXTENT, 0, 0);
    for (i = DRUM; i <= RULES; i++)
        SendMessage(W(i), BM_SETSTATE, i == tab, 0);
    arrange();
    update_view();
}
static int address(const char **at, unsigned *value)
{
    unsigned x = 0, n = 0;
    while (**at >= '0' && **at <= '7') {
        x = x * 8 + **at - '0';
        ++*at;
        n++;
    }
    if (!n || n > 4)
        return 0;
    *value = x & 03777;
    return 1;
}
int copy_value(HWND owner, const char *text)
{
    HGLOBAL h;
    char *p;
    h = GlobalAlloc(GMEM_MOVEABLE, strlen(text) + 1);
    if (!h)
        return 0;
    p = GlobalLock(h);
    if (p) {
        strcpy(p, text);
        GlobalUnlock(h);
        if (OpenClipboard(owner)) {
            EmptyClipboard();
            if (SetClipboardData(CF_TEXT, h))
                h = NULL;
            CloseClipboard();
        }
    }
    if (h)
        GlobalFree(h);
    return !h;
}
static void copy_row(int n)
{
    char text[384];
    if (n < 0 || (unsigned)n >= rows())
        return;
    row_text(n, text);
    copy_value(win, text);
}
static void find_grid(int prompt, int reverse, int changed);
static void perform(int id)
{
    int n = selection_index();
    char path[MAX_PATH] = "", buf[40];
    const char *at = buf;
    unsigned first, last;
    if (id >= DRUM && id <= RULES) {
        select_tab(id);
        return;
    }
    switch (id) {
    case IDCANCEL:
        ShowWindow(win, SW_HIDE);
        return;
    case FIND_GRID:
        find_grid(1, 0, 0);
        return;
    case GRID:
        if (tab == DRUM) {
            follow = 0;
            if (n >= 0) {
                sprintf(buf, "%04o", n);
                SetWindowText(W(ADDR), buf);
            }
        }
        if (tab == TRACE && n >= 0 && (unsigned)n < dbg->count) {
            tail = expired = 0;
            selected_seq = history(n)->seq;
        }
        break;
    case GO:
    case WATCH_RANGE:
    case TOGGLE:
    case UNTIL:
        GetWindowText(W(ADDR), buf, sizeof buf);
        if (!*at && n >= 0 && tab == DRUM)
            sprintf(buf, "%04o", n);
        if (!address(&at, &first))
            goto invalid;
        last = first;
        if (id == WATCH_RANGE && *at == '-') {
            at++;
            if (!address(&at, &last))
                goto invalid;
        }
        if (*at || first > last)
            goto invalid;
        if (id == GO || id == UNTIL) {
            follow = 0;
            SendMessage(W(GRID), LB_SETCURSEL, first, 0);
            center_drum(first);
            SetFocus(W(GRID));
            if (id == UNTIL && available(RUN)) {
                dbg->target = first + 1;
                SendMessage(desk_window, WM_COMMAND, RUN, 0);
            }
        } else if (!debug_break(first, last, id == WATCH_RANGE))
            goto invalid;
        break;
    case FOLLOW:
        if (tab == DRUM) {
            follow = !follow;
            if (follow) {
                center_drum(machine->pc);
                SetWindowText(W(ADDR), "");
            }
        } else
            tail = !tail;
        break;
    case DETAIL:
        expanded = !expanded;
        set_label(W(DETAIL), expanded ? "Less" : "Details");
        arrange();
        break;
    case SOURCE:
        debug_listing();
        break;
    case SWITCH_RULE:
        if (n >= 0)
            dbg->rules.items[n].enabled ^= 1;
        break;
    case REMOVE_RULE:
        if (n >= 0)
            debug_remove(n);
        break;
    case CLEAR_RULES:
        dbg->rules.count = 0;
        dbg->target = 0;
        break;
    case STOP_TARGET:
        dbg->target = 0;
        break;
    case COPY_ROW:
        copy_row(n);
        break;
    case CLEAR_LOG:
        selected_seq = expired = 0;
        debug_clear();
        break;
    case CLEAR_MARKS:
        memset(dbg->dirty, 0, sizeof dbg->dirty);
        break;
    case SAVE_GRID:
        if (choose_file(win, path, tab == DRUM ? 4 : 2, 1))
            save_file(win, path, tab == DRUM ? dump_drum : dump_trace);
        break;
    case RECORD_LOG:
        if (dbg->record)
            debug_record(NULL);
        else if (choose_file(win, path, 2, 1)) {
            FILE *f = fopen(path, "wb");
            if (f)
                debug_record(f);
            else
                MessageBox(win, "Cannot create trace.", "Ural-1", MB_ICONEXCLAMATION);
        }
        break;
    case RUN:
    case STOP_KEY:
    case STEP:
    case TACT:
        SendMessage(desk_window, WM_COMMAND, id, 0);
        break;
    default:
        return;
    }
    update_view();
    return;
invalid:
    MessageBox(win,
               "Use 0000-3777, or a full-word address. Write also accepts a range.\nThe limit is "
               "128 breakpoints.",
               "Breakpoint or address", MB_ICONEXCLAMATION);
}
static const int trace_modes[] = {BY_PC, BY_WORD, BY_INSTRUCTION, BY_WRITE, BY_EVENT};
static const char *validate_trace(const Search *q)
{
    Search mapped = *q;
    mapped.mode = trace_modes[q->mode];
    return valid_debug_search(&mapped);
}
static void choose_row(int n)
{
    SendMessage(W(GRID), LB_SETCURSEL, n, 0);
    if (tab == DRUM)
        center_drum(n);
    perform(GRID);
    SetFocus(W(GRID));
}
static void find_grid(int prompt, int reverse, int changed)
{
    static const char *const drum_labels[] = {
        "Word (6 octal digits)", "Mnemonic and optional operand", "Pair (12 octal digits)", NULL};
    static const char *const trace_labels[] = {"Program counter",
                                               "Word (6 octal digits)",
                                               "Mnemonic and optional operand",
                                               "Write address",
                                               "Event",
                                               NULL};
    static Search drum = {"Find in drum", "&Find",
                          "F3 next, Shift+F3 previous. Pairs start on even addresses.", drum_labels,
                          valid_debug_search};
    static Search trace = {"Find in trace", "&Find",
                           "Events include tape, print, feed and stop. F3 repeats.", trace_labels,
                           validate_trace};
    Search *q = tab == DRUM ? &drum : &trace, mapped;
    int at;
    if (tab == RULES)
        return;
    if (!changed && (prompt || !*q->value) && !request_search(win, q))
        return;
    mapped = *q;
    if (changed)
        mapped.mode = BY_CHANGED;
    else if (tab == TRACE)
        mapped.mode = trace_modes[q->mode];
    update_grid();
    at = debug_find(&mapped, tab == TRACE, selection_index(), reverse);
    if (at >= 0)
        choose_row(at);
    else
        MessageBox(win, changed ? "No changed words." : "No matching entry.", q->title,
                   MB_OK | MB_ICONINFORMATION);
}
enum { COPY_ADDRESS = 2000, COPY_WORD, COPY_PAIR, COPY_INSTR, LOCATE, LOCATE_WRITE };
static void grid_menu(LPARAM lp)
{
    POINT pt;
    RECT rect;
    HMENU menu;
    int n = selection_index(), id;
    unsigned address = 0, write = 0, word = 0;
    char line[384], value[64];
    if (lp != -1) {
        pt.x = (short)LOWORD(lp);
        pt.y = (short)HIWORD(lp);
        ScreenToClient(W(GRID), &pt);
        for (n = SendMessage(W(GRID), LB_GETTOPINDEX, 0, 0); (unsigned)n < rows(); n++) {
            if (SendMessage(W(GRID), LB_GETITEMRECT, n, (LPARAM)&rect) == LB_ERR || rect.top > pt.y)
                return;
            if (rect.bottom > pt.y)
                break;
        }
    } else {
        if (n < 0 || SendMessage(W(GRID), LB_GETITEMRECT, n, (LPARAM)&rect) == LB_ERR)
            return;
        pt.x = 16;
        pt.y = rect.bottom;
    }
    if ((unsigned)n >= rows())
        return;
    ClientToScreen(W(GRID), &pt);
    choose_row(n);
    menu = CreatePopupMenu();
    if (!menu)
        return;
    row_text(n, line);
    if (tab == DRUM) {
        word = machine->drum[n];
        if (!(n & 1))
            sprintf(value, "%06o%06o", word, machine->drum[n + 1]);
        AppendMenu(menu, 0, COPY_ADDRESS, "Copy &address");
        AppendMenu(menu, 0, COPY_WORD, "Copy &word");
        AppendMenu(menu, n & 1 ? MF_GRAYED : 0, COPY_PAIR, "Copy &pair");
        AppendMenu(menu, 0, COPY_INSTR, "Copy &instruction");
        AppendMenu(menu, MF_SEPARATOR, 0, NULL);
        AppendMenu(menu, 0, TOGGLE, "Toggle &execute breakpoint");
        AppendMenu(menu, 0, WATCH_RANGE, "Toggle write &breakpoint");
        AppendMenu(menu, available(RUN) ? 0 : MF_GRAYED, UNTIL, "&Run to here");
    } else if (tab == TRACE) {
        Entry *e = history(n);
        word = e->cmd;
        address = e->pc;
        write = e->first;
        AppendMenu(menu, 0, COPY_INSTR, "Copy &instruction");
        AppendMenu(menu, 0, COPY_ROW, "Copy &row");
        AppendMenu(menu, 0, LOCATE, "Locate in &drum");
        AppendMenu(menu, e->writes ? 0 : MF_GRAYED, LOCATE_WRITE, "Locate first &write");
    } else {
        Break *b = dbg->rules.items + n;
        address = b->first;
        AppendMenu(menu, 0, SWITCH_RULE, b->enabled ? "&Disable" : "&Enable");
        AppendMenu(menu, 0, REMOVE_RULE, "&Remove");
        AppendMenu(menu, 0, LOCATE, "&Locate in drum");
    }
    id = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, win, NULL);
    DestroyMenu(menu);
    switch (id) {
    case COPY_ADDRESS:
        sprintf(value, "%04o", n);
        break;
    case COPY_WORD:
        sprintf(value, "%06o", word);
        break;
    case COPY_PAIR:
        break;
    case COPY_INSTR:
        decode(value, word);
        break;
    case COPY_ROW:
        copy_value(win, line);
        return;
    case LOCATE:
    case LOCATE_WRITE:
        follow = 0;
        select_tab(DRUM);
        choose_row(id == LOCATE ? address : write);
        return;
    default:
        if (id)
            perform(id);
        return;
    }
    copy_value(win, value);
}
static LRESULT CALLBACK inspect_proc(HWND w, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CONTEXTMENU:
        if ((HWND)wp == W(GRID)) {
            grid_menu(lp);
            return 0;
        }
        break;
    case WM_GETMINMAXINFO:
        ((MINMAXINFO *)lp)->ptMinTrackSize.x = 424;
        ((MINMAXINFO *)lp)->ptMinTrackSize.y = 440;
        return 0;
    case WM_CTLCOLORSTATIC:
        if ((HWND)lp == header) {
            SetTextColor((HDC)wp, GetSysColor(COLOR_HIGHLIGHTTEXT));
            SetBkColor((HDC)wp, GetSysColor(COLOR_HIGHLIGHT));
            return (LRESULT)GetSysColorBrush(COLOR_HIGHLIGHT);
        }
        break;
    case WM_MEASUREITEM:
        ((MEASUREITEMSTRUCT *)lp)->itemHeight = max(18, line_height);
        return 1;
    case WM_DRAWITEM:
        if (((DRAWITEMSTRUCT *)lp)->hwndItem == trace_info)
            draw_comparison((DRAWITEMSTRUCT *)lp);
        else
            draw_item((DRAWITEMSTRUCT *)lp);
        return 1;
    case WM_CLOSE:
        ShowWindow(w, SW_HIDE);
        return 0;
    case WM_SIZE:
        if (keys[3] && wp != SIZE_MINIMIZED) {
            arrange();
            update_view();
            if (tab == TRACE && selection_index() >= 0)
                SendMessage(W(GRID), LB_SETCURSEL, selection_index(), 0);
            InvalidateRect(W(GRID), NULL, FALSE);
        }
        return 0;
    case WM_COMMAND:
        if (LOWORD(wp) == GRID && HIWORD(wp) != LBN_SELCHANGE)
            return 0;
        if (LOWORD(wp) != ADDR)
            perform(LOWORD(wp));
        return 0;
    }
    return DefWindowProc(w, msg, wp, lp);
}
void debugger(int open)
{
    DWORD now = GetTickCount();
    if (!open && (!win || !IsWindowVisible(win) || (!machine->stop && now - refreshed < 100)))
        return;
    refreshed = now;
    if (!win) {
        WNDCLASS wc;
        int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN),
            w = min(sw, 760), h = min(sh - 36, 540);
        memset(&wc, 0, sizeof wc);
        wc.lpszClassName = "UralInspector";
        wc.lpfnWndProc = inspect_proc;
        wc.hInstance = GetModuleHandle(NULL);
        wc.hIcon = LoadIcon(wc.hInstance, MAKEINTRESOURCE(4));
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        wc.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
        RegisterClass(&wc);
        win =
            CreateWindow(wc.lpszClassName, "Ural-1 Debugger", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                         (sw - w) / 2, (sh - h) / 3, w, h, desk_window, NULL, wc.hInstance, NULL);
        if (!win)
            return;
        view_attach(win, V_DEBUG);
        trace_info = make("STATIC", "", 0, SS_OWNERDRAW);
        regbox = make("STATIC", "", 0, SS_LEFT | SS_NOPREFIX);
        header = make("STATIC", "", 0, SS_LEFT);
        footer = make("STATIC", "", 0, SS_LEFT);
        button(DRUM, "&Drum");
        button(TRACE, "&Trace");
        button(RULES, "&Breakpoints");
        button(FIND_GRID, "&Find...");
        button(DETAIL, expanded ? "Less" : "Details");
        make("LISTBOX", "", GRID,
             WS_BORDER | WS_VSCROLL | WS_HSCROLL | WS_TABSTOP | LBS_NOTIFY | LBS_OWNERDRAWFIXED |
                 LBS_NOINTEGRALHEIGHT);
        make("EDIT", "", ADDR, WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL);
        SendMessage(W(ADDR), EM_LIMITTEXT, 12, 0);
        button(GO, "&Go");
        button(FOLLOW, "Follow PC");
        button(TOGGLE, "&Execute");
        button(UNTIL, "Run t&o");
        button(WATCH_RANGE, "&Write");
        button(SWITCH_RULE, "Toggle");
        button(REMOVE_RULE, "&Remove");
        button(CLEAR_RULES, "&Clear all");
        button(COPY_ROW, "&Copy");
        button(SAVE_GRID, "E&xport");
        button(RECORD_LOG, "Record to file");
        button(CLEAR_LOG, "Clear lo&g");
        button(SOURCE, "&Listing");
        button(CLEAR_MARKS, "Clear *");
        button(STOP_TARGET, "Cancel run");
        keys[0] = button(RUN, "Run F5");
        keys[1] = button(STOP_KEY, "Stop F6");
        keys[2] = button(STEP, "Step F7");
        keys[3] = button(TACT, "Tact F8");
        select_tab(tab);
    }
    update_view();
    if (open && open != PREPARE_VIEW) {
        if (!IsWindowVisible(win) || IsIconic(win))
            ShowWindow(win, view_show(V_DEBUG));
        SetForegroundWindow(win);
        SetFocus(W(tab == TRACE ? GRID : ADDR));
        SendMessage(W(ADDR), EM_SETSEL, 0, -1);
    }
}
int debugger_message(MSG *msg)
{
    if (!win || (msg->hwnd != win && GetParent(msg->hwnd) != win))
        return 0;
    if (msg->message == WM_KEYDOWN) {
        int ctrl = GetKeyState(VK_CONTROL) < 0, shift = GetKeyState(VK_SHIFT) < 0;
        int key = msg->wParam;
        if (tab != RULES && ((ctrl && key == 'F') || key == VK_F3)) {
            find_grid(key == 'F', shift, 0);
            return 1;
        }
        if (tab == DRUM && ctrl && (key == VK_UP || key == VK_DOWN)) {
            find_grid(0, key == VK_UP, 1);
            return 1;
        }
        if (msg->hwnd == W(GRID) && ((shift && key == VK_F10) || key == VK_APPS)) {
            grid_menu(-1);
            return 1;
        }
        if (msg->wParam == VK_RETURN && msg->hwnd == W(ADDR)) {
            perform(tab == RULES ? TOGGLE : GO);
            return 1;
        }
        if (msg->wParam == VK_F9 && tab == DRUM) {
            int n = selection_index();
            if (n >= 0)
                debug_break(n, n, 0);
            update_view();
            return 1;
        }
        if (msg->wParam == 'C' && GetKeyState(VK_CONTROL) < 0 && msg->hwnd == W(GRID)) {
            perform(COPY_ROW);
            return 1;
        }
    }
    return IsDialogMessage(win, msg);
}

void debug_preferences(int save)
{
    if (save > 0) {
        pref_write("DebuggerTab", tab - DRUM);
        pref_write("Details", expanded);
        pref_write("FollowPC", follow);
        pref_write("TraceTail", tail);
    } else {
        tab = DRUM + (save ? 0 : pref_read("DebuggerTab", 0, 0, 2));
        expanded = save ? 0 : pref_read("Details", 0, 0, 1);
        follow = save ? 1 : pref_read("FollowPC", 1, 0, 1);
        tail = save ? 1 : pref_read("TraceTail", 1, 0, 1);
        if (win) {
            select_tab(tab);
            set_label(W(DETAIL), expanded ? "Less" : "Details");
        }
    }
}
