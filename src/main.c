#include "debug.h"
HWND desk_window;
static ConsoleState shown;
static int zoom, page[2], offset[2], extent[2], dirty = 1;
static int lens = -1;
static POINT parked;
static int locating, hints = 1, intro_seen;
static HWND tip;
static DWORD hover_since;
static void hide_hint(void)
{
    hover_since = GetTickCount();
    if (tip && IsWindowVisible(tip))
        ShowWindow(tip, SW_HIDE);
}
static int hover = -1, focus_key = -1, pressed = -1, status = 1, suspended;
static DWORD frame;
static HDC cache;
static HBITMAP image, original;
enum {
    WS_CONSOLE = 1180,
    WS_OPERATOR,
    WS_RESEARCH,
    WS_REARRANGE,
    HINTS,
    INTRO,
    RECOMMEND,
    INSTRUMENT,
    SOUND = 1196,
    TYPE_COMMAND,
    TYPE_NUMBER,
    MAGNIFY,
    TOOLBAR = 1200,
    ANIMATE,
    GUARD,
    REMEMBER,
    FORGET,
    RECENT
};
/* Only the display copy sees uncommitted input. Blank columns transfer as zero,
   exactly like released keys on the desk. */
static struct {
    int width, column, sign, full;
    char digits[13];
} draft;
static int bank_start(void) { return draft.width == 12 ? 48 : 0; }
static int can_type(int number)
{
    return !example.active && run.cpu.stop && !run.erase &&
           available(number ? ENTER_RIGHT : ENTER_LEFT);
}
static void preview_bank(ConsoleState *next)
{
    int i, base = bank_start();
    memset(next->key + base, 0, draft.width * 8 + (base ? 2 : 0));
    if (draft.sign)
        next->key[draft.sign] = 1;
    for (i = 0; i < draft.width; i++)
        if (draft.digits[i] != '_')
            next->key[base + i * 8 + draft.digits[i] - '0'] = 1;
}
static HMENU recent_menu;
static int magnify, wheel_delta;
static int status_height = 44;
static RECT output_box;
static const char *menu_help;
static char entry_note[128];
static int detail_mask = 6, pinned = -1, detail_height, detail_item = -1;
static RECT detail_box;
static int detail_target(void)
{
    if (pinned >= 0)
        return pinned;
    if (draft.width)
        return bank_start() + draft.column * 8 + 3;
    if (hover >= 0)
        return hover;
    if (lens >= 0)
        return CONTROLS + lens;
    if (focus_key >= 0)
        return focus_key;
    return recommended_control();
}
static UINT old_wheel;
static void loupe(HWND w, HDC dc, int left, int top, const ConsoleState *state)
{
    POINT pt;
    RECT box;
    int x, y, wide = min(240, page[0]), high = min(160, page[1]);
    int size = min(4 * WIDTH, extent[0] * 2);
    if (!GetCursorPos(&pt) || WindowFromPoint(pt) != w || !ScreenToClient(w, &pt) ||
        pt.x < max(0, left) || pt.y < max(0, top) || pt.x >= min(page[0], left + extent[0]) ||
        pt.y >= min(page[1], top + extent[1]))
        return;
    x = pt.x + wide + 18 <= page[0] ? pt.x + 18 : pt.x - wide - 18;
    y = max(0, min(page[1] - high, pt.y - high / 2));
    {
        HDC buffer = CreateCompatibleDC(dc);
        HBITMAP bitmap = buffer ? CreateCompatibleBitmap(dc, wide, high) : NULL;
        HGDIOBJ old = bitmap ? SelectObject(buffer, bitmap) : NULL;
        if (old) {
            SetRect(&box, 0, 0, wide, high);
            detail_view(buffer, &box, size, ((pt.x - left) * size + extent[0] / 2) / extent[0],
                        ((pt.y - top) * size + extent[0] / 2) / extent[0], state, -1);
            FrameRect(buffer, &box, GetStockObject(BLACK_BRUSH));
            InflateRect(&box, -1, -1);
            FrameRect(buffer, &box, GetStockObject(WHITE_BRUSH));
            BitBlt(dc, x, y, wide, high, buffer, 0, 0, SRCCOPY);
            SelectObject(buffer, old);
        }
        if (bitmap)
            DeleteObject(bitmap);
        if (buffer)
            DeleteDC(buffer);
    }
}

static int toolbar, guard, key_down = -1, toolbar_height;
static HWND tools[7];
static const int bar_commands[] = {RUN, STOP_KEY, STEP, PAPER, DRIVES, DEBUGGER, HELP};
static void arrange_tools(HWND w, int width, int y)
{
    static const char *names[] = {"Run F5", "Stop F6",  "Step F7", "Printer",
                                  "Drives", "Debugger", "Help"};
    int i, cell = min(100, width / 7);
    for (i = 0; i < 7; i++) {
        if (!tools[i] && toolbar) {
            tools[i] = CreateWindow("BUTTON", names[i], WS_CHILD, 0, 0, 1, 1, w,
                                    (HMENU)bar_commands[i], GetModuleHandle(NULL), NULL);
            SendMessage(tools[i], WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), FALSE);
        }
        if (!tools[i])
            continue;
        MoveWindow(tools[i], (width - cell * 7) / 2 + i * cell, y + 2, cell - 2, toolbar_height - 4,
                   TRUE);
        ShowWindow(tools[i], toolbar ? SW_SHOWNA : SW_HIDE);
    }
}
#define GUIDE_HEIGHT 112
static int strip(void)
{
    return (toolbar ? toolbar_height : 0) + ((status || draft.width) ? status_height : 0) +
           (example.active ? GUIDE_HEIGHT : 0);
}
static int detail_valid;
#ifndef DETAIL_RENDERED
#define DETAIL_RENDERED() ((void)0)
#endif
static void release(void)
{
    detail_valid = 0;
    if (cache) {
        SelectObject(cache, original);
        DeleteObject(image);
        DeleteDC(cache);
        cache = NULL;
    }
}
static void layout(HWND w)
{
    RECT r;
    int i, anchor[2];
    static int busy;
    if (busy || IsIconic(w))
        return;
    /* Preserve the focused control or viewport center across zoom and resize. */
    for (i = 0; i < 2; i++) {
        int point = page[i] / 2;
        if (focus_key >= 0 && !dirty) {
            RECT f = hits[focus_key];
            point = i ? (f.top + f.bottom) / 2 : (f.left + f.right) / 2;
        }
        anchor[i] =
            extent[i] ? (point + offset[i] - max(0, (page[i] - extent[i]) / 2)) * 10000 / extent[i]
                      : 5000;
    }
    hover = lens = -1;
    busy = 1;
    ShowScrollBar(w, SB_BOTH, zoom != 0);
    GetClientRect(w, &r);
    {
        HDC dc = GetDC(w);
        TEXTMETRIC tm;
        HGDIOBJ font = SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
        GetTextMetrics(dc, &tm);
        status_height = max(44, 2 * tm.tmHeight + 14);
        SelectObject(dc, font);
        ReleaseDC(w, dc);
    }
    library_layout(r.right, r.bottom - GUIDE_HEIGHT, GUIDE_HEIGHT);
    r.bottom = max(1, r.bottom - strip());
    arrange_tools(w, r.right, r.bottom);
    i = detail_height;
    detail_height = r.bottom - 12 - (r.right - 12) * HEIGHT / WIDTH;
    if (zoom || !(detail_mask & (1 << workspace)) || detail_height < 140)
        detail_height = 0;
    detail_height = min(244, detail_height);
    r.bottom -= detail_height;
    SetRect(&detail_box, 0, r.bottom, r.right, r.bottom + detail_height);
    if (i != detail_height || r.right != page[0] || r.bottom != page[1])
        release();
    page[0] = r.right;
    page[1] = r.bottom;
    extent[0] =
        zoom ? WIDTH * zoom / 100 : max(1, min(r.right - 12, (r.bottom - 12) * WIDTH / HEIGHT));
    extent[1] = (extent[0] * HEIGHT + WIDTH / 2) / WIDTH;
    for (i = 0; i < 2; i++) {
        SCROLLINFO info;
        offset[i] = max(0, min(anchor[i] * extent[i] / 10000 - page[i] / 2, extent[i] - page[i]));
        if (!zoom)
            continue;
        info.cbSize = sizeof info;
        info.fMask = SIF_PAGE | SIF_RANGE | SIF_POS | SIF_DISABLENOSCROLL;
        info.nMin = 0;
        info.nMax = extent[i] - 1;
        info.nPage = page[i];
        info.nPos = offset[i];
        SetScrollInfo(w, i ? SB_VERT : SB_HORZ, &info, TRUE);
    }
    busy = 0;
    dirty = 1;
    InvalidateRect(w, NULL, FALSE);
}
static void scroll(HWND w, int axis, int code, int thumb)
{
    int pos = offset[axis];
    switch (code) {
    case SB_LINEUP:
        pos -= 32;
        break;
    case SB_LINEDOWN:
        pos += 32;
        break;
    case SB_PAGEUP:
        pos -= page[axis];
        break;
    case SB_PAGEDOWN:
        pos += page[axis];
        break;
    case SB_THUMBTRACK:
    case SB_THUMBPOSITION:
        pos = thumb;
        break;
    case SB_TOP:
        pos = 0;
        break;
    case SB_BOTTOM:
        pos = extent[axis];
        break;
    default:
        return;
    }
    offset[axis] = max(0, min(pos, extent[axis] - page[axis]));
    hover = lens = -1;
    SetScrollPos(w, axis ? SB_VERT : SB_HORZ, offset[axis], TRUE);
    dirty = 1;
    InvalidateRect(w, NULL, FALSE);
}
static const char *recovery(void)
{
    if (run.failed)
        return "Save all paper, then tear off the roll to resume.";
    if (run.power != 4 || example.active)
        return "";
    if (*dbg->hit && run.cpu.stop == URAL1_PAUSED)
        return "Ctrl+D to inspect the stop. F5 resumes.";
    switch (run.cpu.stop) {
    case URAL1_ADDRESS:
        return "Check the stop address switches. Ctrl+D opens the drum.";
    case URAL1_OVERFLOW:
        return "Check the accumulator and overflow latch in Debugger > Details.";
    case URAL1_UNSUPPORTED:
        return "Ctrl+D to inspect the instruction and operand range.";
    case URAL1_INTERLOCK:
        return "Check tape stop switches and mounted media in View > Tape drives.";
    case URAL1_PROTECTED:
        return "Check the write inhibit switches and magnetic tape protection.";
    case URAL1_MEDIA_ERROR:
        return "Check the mounted tape and requested zone in View > Tape drives.";
    default:
        return "";
    }
}
static void pane(HDC dc, RECT r, const char *label)
{
    DrawEdge(dc, &r, EDGE_SUNKEN, BF_RECT | BF_ADJUST);
    r.left += 4;
    r.right -= 3;
    DrawText(dc, label, -1, &r, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
}
static void readings(HDC dc, RECT r, const char *num, unsigned ms)
{
    TEXTMETRIC tm;
    char field[6][144];
    int width[6], i, total = 0;
    RECT cell = r;
    GetTextMetrics(dc, &tm);
    sprintf(field[0], "%s%.120s", run.changed ? "*MT " : "", reason());
    strcpy(field[1], run.speed == SLOW ? "Slow" : run.speed == FAST ? "Fast" : "Real");
    sprintf(field[2], "PC %04o", run.cpu.pc);
    sprintf(field[3], "C %06o", run.cpu.command);
    sprintf(field[4], "S %s", num);
    sprintf(field[5], "%02u:%02u:%02u.%03u", ms / 3600000, ms / 60000 % 60, ms / 1000 % 60,
            ms % 1000);
    for (i = 0; i < 6; i++) {
        width[i] = tm.tmAveCharWidth * strlen(field[i]) + 16;
        total += width[i];
    }
    if (total + 40 > r.right - r.left) {
        total -= width[3];
        width[3] = 0;
    }
    if (total > r.right - r.left && width[0] < 90) {
        total -= width[1];
        width[1] = 0;
    }
    /* Give the stop reason extra room, then share spare space. */
    if (width[3] && r.right - r.left > total + 60) {
        int pad = (r.right - r.left - total - 60) / 6;
        for (i = 1; i < 6; i++)
            width[i] += pad;
        total += 5 * pad;
    }
    width[0] += r.right - r.left - total;
    if (width[0] < 70) {
        width[4] += width[0] - 70;
        width[0] = 70;
    }
    for (i = 0; i < 6; i++)
        if (width[i]) {
            cell.right = cell.left + width[i] - 2;
            pane(dc, cell, field[i]);
            cell.left += width[i];
        }
}
static const char *describe_menu(unsigned id)
{
    switch (id) {
    case WS_CONSOLE:
        return "Restore the floating tool windows.";
    case WS_OPERATOR:
        return "Watch tapes and paper beside the console.";
    case WS_RESEARCH:
        return "Inspect the drum and trace beside the console.";
    case WS_REARRANGE:
        return "Fit the selected workspace to the desktop again.";
    case INSTRUMENT:
        return "Show enlarged instruments in unused space below the console.";
    case RECOMMEND:
        return "Locate the next control in the current example.";
    case HINTS:
        return "Show English hints when the pointer rests on a control.";
    case PAPER:
        return "Read, search or export printer output.";
    case DRIVES:
        return "Inspect mounted media and transfer progress.";
    case DEBUGGER:
        return "Inspect registers, drum, trace and breakpoints.";
    case RESET_LAYOUT:
        return "Restore default zoom, windows and tool arrangement.";
    case FIT:
        return "Fit both plates in the console window.";
    case ACTUAL:
        return "Show the drawing at 1800 x 1080.";
    case LARGER:
        return "Enlarge the console drawing.";
    case SMALLER:
        return "Reduce the console drawing.";
    case TOOLBAR:
        return "Show or hide the row of shortcuts.";
    case SOUND:
        return "Enable synthesized mechanical sounds.";
    case ANIMATE:
        return "Animate lamps, needles, tape and paper.";
    case STATUS:
        return "Show or hide readings and operating hints.";
    case MAGNIFY:
        return "Magnify the area under the pointer.";
    case INITIAL:
        return "Start from the mounted punched tape.";
    case RUN:
        return "Resume execution.";
    case STOP_KEY:
        return "Pause execution without abandoning a transfer.";
    case STEP:
        return "Execute one operator step.";
    case TACT:
        return "Advance one machine tact, including during transfers.";
    case RESET:
        return "Reset the processor and abandon an incomplete transfer.";
    case TYPE_COMMAND:
        return "Draft a six-digit octal command. Enter transfers it.";
    case TYPE_NUMBER:
        return "Draft a signed twelve-digit octal number. Enter transfers it.";
    case OPEN_P:
        return "Mount a punched tape without clearing the drum.";
    case OPEN_M:
        return "Open a magnetic tape with write protection.";
    case SAVE_M:
    case SAVE_AS_M:
        return "Save the current magnetic recording.";
    case OPEN_STATE:
        return "Restore a saved machine session.";
    case WARN_PAPER:
        return "Offer to export unsaved paper before replacing it.";
    case SAVE_STATE_AS:
    case SAVE_STATE:
        return "Save the machine, media and paper together.";
    case FORGET:
        return "Remove all remembered paths.";
    case REMEMBER:
        return "Remember up to six paths beside the executable.";
    case EXIT_APP:
        return "Close Ural-1.";
    case LIBRARY:
        return "Browse the software catalog and historical jobs.";
    case BACK:
        return "Restore your console session after an example.";
    case LESSONS:
    case LESSON2:
        return "Start a guided lesson in a separate session.";
    case POWER_OFF:
        return "Cut power and reset the processor.";
    case RESTORE_POWER:
        return "Restore ready power without waiting for warm-up.";
    case REAL_MODE:
        return "Run at machine speed.";
    case SLOW_MODE:
        return "Separate instructions for inspection.";
    case FAST_MODE:
        return "Run instructions in batches.";
    case ABOUT:
        return "View the nameplate and credits.";
    case INTRO:
        return "Read a short introduction to operating the machine.";
    case HELP:
        return "Search controls, lamps and operating instructions.";
    case GUARD:
        return "Ask before destructive operations.";
    case SPLIT:
        return "Separate arithmetic phases for stepping.";
    case PR_DEC:
        return "Switch the printer number format.";
    case PUNCH_OUTPUT:
        return "Mark output lines as perforated.";
    case GROUP_COUNT:
        return "Change the printer counter to groups.";
    case NEW_M:
        return "Mount a blank writable magnetic tape.";
    case REWIND_M:
    case REWIND_P:
        return "Return this tape to its starting position.";
    case EJECT_M:
    case EJECT_P:
        return "Remove the mounted tape.";
    case PROTECT_M:
        return "Change magnetic tape write protection.";
    }
    if (id >= PROGRAM && id < PROGRAM + PROGRAMS)
        return "Mount this console program. Shift+F5 starts it.";
    if (id >= RECENT && id < RECENT + RECENTS)
        return "Open this recently used file.";
    return NULL;
}
static const char *entry_sign(void)
{
    return draft.sign == SIGN_MINUS ? "-" : draft.sign == SIGN_PLUS ? "+" : "";
}
static void status_bar(HDC dc, RECT r)
{
    char line[280], info[360], num[15], dev[90] = "";
    struct ural1 *m = &run.cpu;
    int id = hover >= 0 ? hover : focus_key;
    unsigned ms = (unsigned)(m->elapsed / 1000000);
    static const char *names[] = {"", "Punched", "Playback", "Record"};
    HGDIOBJ old;
    if (example.active)
        r.bottom -= GUIDE_HEIGHT;
    r.top = r.bottom - status_height;
    FillRect(dc, &r, GetSysColorBrush(COLOR_BTNFACE));
    old = SelectObject(dc, GetStockObject(ANSI_FIXED_FONT));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, GetSysColor(COLOR_BTNTEXT));
    octal(num, m->s, 13);
    if (m->device && r.right < 900)
        sprintf(dev, "%s %04o %u/%u  ", names[m->device], m->zone, m->progress, m->length);
    else if (m->device)
        sprintf(dev, "%s %s  zone %04o   %u/%u     ", names[m->device],
                m->seeking ? "seeking" : "transfer", m->zone, m->progress, m->length);
    strcpy(info, dev);
    if (*run.alert)
        sprintf(info, "Esc dismiss    %s", run.alert);
    else if (run.note[0] && GetTickCount() - run.notice_ms < 2600)
        strcat(info, run.note);
    else if (lens >= 0)
        lamp_hint(lens, info + strlen(info));
    else if (id >= 0)
        control_hint(id, info + strlen(info));
    else if (*recovery())
        strcat(info, recovery());
    else if (run.power == 2) {
        DWORD total = run.speed == REAL_TIME ? 150000UL : 5000UL;
        DWORD elapsed = GetTickCount() - run.warm_start;
        sprintf(info, "Heating, bias ready in %lu s",
                elapsed >= total ? 0UL : (total - elapsed + 999) / 1000);
    } else if (example.active && !m->device)
        strcpy(info, "Ctrl+P  Printer     Programs > Return to console restores your session.");
    else if (!m->device)
        sprintf(info,
                "Tape: %.180s   |   Shift+F5  Initial start     F5  Run     F6  Stop     F7  Step  "
                "   F1  Help",
                m->punched.zones ? run.name[0] : "empty");
    if (r.right < 720) {
        if (!*run.alert && !*recovery() && !m->device && id < 0 && lens < 0 && !example.active &&
            run.power == 4 && (!run.note[0] || GetTickCount() - run.notice_ms >= 2600))
            sprintf(info, "Tape  %.36s    Shift+F5 Load    F5 Run    F6 Stop    F1 Help",
                    m->punched.zones ? run.name[0] : "empty");
    }

    if (draft.width) {
        sprintf(line, "%s   %s%s    Column %d of %d", bank_start() ? "Number" : "Command",
                entry_sign(), draft.digits, draft.column + 1, draft.width);
        sprintf(info,
                "0-7  Digit    %sArrows  Move    Backspace / Del  Clear    Enter  Transfer    Esc  "
                "Cancel",
                bank_start() ? "+/-  Sign    " : "");
    }
    r.left += 2;
    r.right -= 2;
    r.top += 1;
    r.bottom = r.top + status_height / 2 - 1;
    if (draft.width) {
        pane(dc, r, line);
        if (*entry_note)
            strcpy(info, entry_note);
    } else
        readings(dc, r, num, ms);
    SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
    OffsetRect(&r, 0, status_height / 2);
    SetRectEmpty(&output_box);
    if (paper_unread() && !draft.width) {
        char note[48];
        sprintf(note, "Printer +%lu", paper_unread());
        output_box = r;
        output_box.left = r.right - 140;
        pane(dc, output_box, note);
        r.right = output_box.left - 2;
    }
    pane(dc, r, menu_help ? menu_help : info);
    SelectObject(dc, old);
}
/* Visual persistence belongs only to the painted copy. */
static DWORD last_paint, sweep;
static int needle_from, needle_to;
static void motion(ConsoleState *next, DWORD now)
{
    DWORD dt = now - last_paint;
    int i;
    if (!animations || run.speed == SLOW || run.cpu.stop || run.power < 4 || !last_paint) {
        needle_from = needle_to = next->volts;
        sweep = now;
    } else {
        if (needle_to != next->volts) {
            needle_from = shown.volts;
            needle_to = next->volts;
            sweep = now;
        }
        if (now - sweep < 160)
            next->volts = needle_from + (needle_to - needle_from) * (int)(now - sweep) / 160;
        if (dt < 100)
            for (i = 0; i < MODES; i++) {
                int fade = shown.lamp[i] - (int)((dt * 255 + 99) / 100);
                if (fade > next->lamp[i])
                    next->lamp[i] = (BYTE)fade;
            }
    }
    last_paint = now;
}
static void draw_detail(HDC target, const ConsoleState *state)
{
    RECT box = detail_box, title;
    static ConsoleState previous;
    static char last_title[320], last_command[16];
    static int last_item, last_column;
    ConsoleState key = *state;
    HGDIOBJ old;
    char value[256], text[320], cmd[16] = "";
    int column = draft.width && pinned < 0;
    detail_item = detail_target();
    if (detail_item < 0) {
        char acc[16];
        lamp_value(SUM, acc);
        lamp_value(COMMAND, cmd);
        sprintf(value, "Accumulator    %c  %.3s  %.3s  %.3s  %.3s", acc[0], acc + 1, acc + 4,
                acc + 7, acc + 10);
        memset(&key, 0, sizeof key);
        memcpy(key.lamp, state->lamp, 37);
        memcpy(key.lamp + COMMAND, state->lamp + COMMAND, 18);
    } else if (column)
        sprintf(value, "%s   %s%s     Column %d of %d", bank_start() ? "Number" : "Command",
                entry_sign(), draft.digits, draft.column + 1, draft.width);
    else if (detail_item < CONTROLS)
        control_hint(detail_item, value);
    else
        lamp_hint(detail_item - CONTROLS, value);
    sprintf(text, "%s%s", pinned >= 0 ? "[Pinned]    " : "", value);
    if (detail_item >= 0 && detail_item < WATCH) {
        key.hour = key.minute = key.second = key.watch = 0;
        memset(key.lamp, 0, sizeof key.lamp);
    }
    if (detail_valid && target == cache && last_item == detail_item && last_column == column &&
        !strcmp(last_title, text) && !strcmp(last_command, cmd) &&
        !memcmp(&previous, &key, sizeof key))
        return;
    previous = key;
    last_item = detail_item;
    last_column = column;
    strcpy(last_title, text);
    strcpy(last_command, cmd);
    detail_valid = target == cache;
    DETAIL_RENDERED();
    old = SelectObject(target, GetStockObject(DEFAULT_GUI_FONT));
    FillRect(target, &box, GetSysColorBrush(COLOR_BTNFACE));
    InflateRect(&box, -4, -4);
    DrawEdge(target, &box, EDGE_SUNKEN, BF_RECT | BF_ADJUST);
    title = box;
    title.bottom = box.top + max(22, GetSystemMetrics(SM_CYMENU) + 2);
    box.top = title.bottom;
    FillRect(target, &title, GetSysColorBrush(COLOR_BTNFACE));
    SetTextColor(target, GetSysColor(COLOR_BTNTEXT));
    SetBkMode(target, TRANSPARENT);
    DrawText(target, text, -1, &title,
             DT_CENTER | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
    instrument_detail(target, box, state, detail_item, column);
    if (detail_item < 0) {
        sprintf(value, "Command    %.3s  %.3s", cmd, cmd + 3);
        title.top = (box.top + box.bottom) / 2 - 10;
        title.bottom = title.top + 20;
        FillRect(target, &title, GetSysColorBrush(COLOR_BTNFACE));
        DrawText(target, value, -1, &title, DT_CENTER | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
    }
    SelectObject(target, old);
}
static void paint(HWND w)
{
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(w, &ps);
    RECT r, client;
    ConsoleState next = run.panel;
    int x, y;
    GetClientRect(w, &client);
    motion(&next, GetTickCount());
    if (draft.width)
        preview_bank(&next);
    if (key_down >= 0)
        next.pressed = key_down;
    r = client;
    r.bottom = max(1, r.bottom - strip() - detail_height);
    if (pressed >= 0 && pressed == hover && !next.disabled[pressed])
        next.pressed = pressed;
    if (!cache && r.right > 0 && r.right <= 4096 && r.bottom + detail_height <= 4096) {
        cache = CreateCompatibleDC(dc);
        if (cache) {
            image = CreateCompatibleBitmap(dc, r.right, r.bottom + detail_height);
            if (image)
                original = SelectObject(cache, image);
            if (!image || !original) {
                if (image)
                    DeleteObject(image);
                DeleteDC(cache);
                cache = NULL;
            }
        }
        dirty = 1;
    }
    x = max(0, (r.right - extent[0]) / 2) - offset[0];
    y = max(0, (r.bottom - extent[1]) / 2) - offset[1];
    if (dirty || !cache || shown.pressed != next.pressed ||
        memcmp(shown.disabled, next.disabled, CONTROLS) || memcmp(shown.key, next.key, CONTROLS) ||
        shown.volts != next.volts || memcmp(shown.selector, next.selector, sizeof next.selector)) {
        HDC target = cache ? cache : dc;
        /* Continue the drawing paper through the letterbox margins. */
        HBRUSH margin = CreateSolidBrush(
            GetDeviceCaps(target, BITSPIXEL) <= 8 ? RGB(255, 255, 255) : RGB(252, 249, 235));
        FillRect(target, &r, margin);
        DeleteObject(margin);
        draw_console(target, extent[0], x, y, &next);
        dirty = 0;
    } else if (memcmp(&shown, &next, sizeof next))
        instruments(cache, extent[0], x, y, &next, &shown);
    shown = next;
    if (cache)
        BitBlt(dc, 0, 0, r.right, r.bottom, cache, 0, 0, SRCCOPY);
    if (hover >= 0 || lens >= 0) {
        RECT outline = hover >= 0 ? hits[hover] : lenses[lens];
        InflateRect(&outline, 1, 1);
        FrameRect(
            dc, &outline,
            GetSysColorBrush(hover >= 0 && !available(hover) ? COLOR_GRAYTEXT : COLOR_HIGHLIGHT));
    }
    if (draft.width) {
        int key = bank_start() + draft.column * 8;
        RECT col;
        UnionRect(&col, hits + key, hits + key + 7);
        FrameRect(dc, &col, GetSysColorBrush(COLOR_HIGHLIGHT));
        InflateRect(&col, 1, 1);
        FrameRect(dc, &col, GetSysColorBrush(COLOR_HIGHLIGHT));
    } else if (focus_key >= 0 && GetFocus() == w) {
        RECT f = hits[focus_key];
        InflateRect(&f, 2, 2);
        DrawFocusRect(dc, &f);
        InflateRect(&f, 2, 2);
        DrawFocusRect(dc, &f);
    }
    guide_cue(dc);
    if (magnify)
        loupe(w, dc, x, y, &next);
    if (detail_height) {
        draw_detail(cache ? cache : dc, &next);
        if (cache)
            BitBlt(dc, 0, r.bottom, r.right, detail_height, cache, 0, r.bottom, SRCCOPY);
        r.bottom += detail_height;
    }
    if (toolbar) {
        r.top = r.bottom;
        r.bottom += toolbar_height;
        FillRect(dc, &r, GetSysColorBrush(COLOR_BTNFACE));
    }
    if (status || draft.width)
        status_bar(dc, client);
    EndPaint(w, &ps);
}
static int locate(LPARAM lp, const RECT *rects, int count)
{
    POINT pt;
    int i;
    pt.x = (short)LOWORD(lp);
    pt.y = (short)HIWORD(lp);
    if (pt.y >= page[1])
        return -1;
    for (i = 0; i < count; i++)
        if (PtInRect(rects + i, pt))
            return i;
    return -1;
}
static int hit_test(LPARAM lp) { return locate(lp, hits, CONTROLS); }
static int group_focus(int at, int reverse)
{
    static const int groups[] = {DIGIT,          48,        SIGN_PLUS, POWER,   DRUM_LOCK, INITIAL,
                                 ADDRESS_ENABLE, BLOCK_PHI, TRANSFER,  INSPECT, DIAL1,     WATCH};
    int i = 0, n = sizeof groups / sizeof *groups;
    if (at < 0)
        return groups[reverse ? n - 1 : 0];
    while (i + 1 < n && groups[i + 1] <= at)
        i++;
    return groups[(i + (reverse ? n - 1 : 1)) % n];
}
static void change_focus(HWND w, int reverse)
{
    RECT f;
    int i;
    if (GetKeyState(VK_CONTROL) < 0) {
        int next = group_focus(focus_key, reverse);
        /* Keep the same digit when jumping directly between banks. */
        if (focus_key >= 0 && focus_key < SIGN_PLUS && next < SIGN_PLUS)
            next += focus_key % 8;
        focus_key = next;
    } else {
        if (focus_key < 0)
            focus_key = reverse ? 0 : CONTROLS - 1;
        focus_key = (focus_key + (reverse ? -1 : 1) + CONTROLS) % CONTROLS;
    }
    f = hits[focus_key];
    for (i = 0; i < 2; i++) {
        int a = i ? f.top : f.left, b = i ? f.bottom : f.right;
        if (a < 0 || b > page[i])
            scroll(w, i, SB_THUMBPOSITION, offset[i] + (a + b - page[i]) / 2);
    }
    hover = lens = -1;
    InvalidateRect(w, NULL, FALSE);
}
static void hint_tick(HWND w, DWORD now)
{
    POINT pt;
    RECT area, box;
    HDC dc;
    HGDIOBJ font;
    char value[256], text[512];
    int width, height, id = hover >= 0 ? hover : lens >= 0 ? CONTROLS + lens : -1;
    if (!hints || id < 0 || locating || magnify || draft.width || GetCapture() || GetFocus() != w ||
        !GetCursorPos(&pt) || WindowFromPoint(pt) != w) {
        hide_hint();
        return;
    }
    if (now - hover_since < 700 || (tip && IsWindowVisible(tip) && now - hover_since < 950))
        return;
    hover_since = now - 700;
    if (!tip) {
        tip = CreateWindow("STATIC", "", WS_POPUP | WS_BORDER | SS_LEFT | SS_NOPREFIX, 0, 0, 1, 1,
                           w, NULL, GetModuleHandle(NULL), NULL);
        if (!tip)
            return;
        SendMessage(tip, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), FALSE);
    }
    if (id < CONTROLS)
        control_hint(id, value);
    else
        lamp_hint(id - CONTROLS, value);
    sprintf(text, "%s\r\n%s", value, control_purpose(id));
    if (IsWindowVisible(tip)) {
        char old[512];
        GetWindowText(tip, old, sizeof old);
        if (!strcmp(old, text))
            return;
    }
    if (!SystemParametersInfo(SPI_GETWORKAREA, 0, &area, 0))
        SetRect(&area, 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
    dc = GetDC(tip);
    font = SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
    SetRect(&box, 0, 0, 300, 0);
    DrawText(dc, text, -1, &box, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
    SelectObject(dc, font);
    ReleaseDC(tip, dc);
    width = 310;
    height = box.bottom + 6;
    MoveWindow(tip, max(area.left, min(pt.x + 12, area.right - width)),
               pt.y + 22 + height > area.bottom ? max(area.top, pt.y - height - 6) : pt.y + 22,
               width, height, TRUE);
    SetWindowText(tip, text);
    ShowWindow(tip, SW_SHOWNOACTIVATE);
}
static void menus(HWND w)
{
    HMENU menu = GetMenu(w);
    int i;
    for (i = REAL_MODE; i <= FAST_MODE; i++)
        CheckMenuItem(menu, i, MF_BYCOMMAND | (i == REAL_MODE + (int)run.speed ? MF_CHECKED : 0));
#define CHECK(id, flag) CheckMenuItem(menu, id, MF_BYCOMMAND | ((flag) ? MF_CHECKED : 0))
    EnableMenuItem(menu, TYPE_COMMAND, MF_BYCOMMAND | (can_type(0) ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(menu, TYPE_NUMBER, MF_BYCOMMAND | (can_type(1) ? MF_ENABLED : MF_GRAYED));
    CHECK(HINTS, hints);
    CHECK(INSTRUMENT, detail_mask & (1 << workspace));
    EnableMenuItem(menu, WS_REARRANGE, MF_BYCOMMAND | (workspace ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(menu, RECOMMEND,
                   MF_BYCOMMAND | (recommended_control() < 0 ? MF_GRAYED : MF_ENABLED));
    for (i = 0; i < 3; i++)
        CHECK(WS_CONSOLE + i, workspace == i);
    CHECK(STATUS, status);
    CHECK(SOUND, sound_enabled());
    CHECK(TOOLBAR, toolbar);
    CHECK(MAGNIFY, magnify);
    CHECK(ANIMATE, animations);
    CHECK(GUARD, guard);
    CHECK(WARN_PAPER, warn_paper);
    CHECK(REMEMBER, keep_history);
    while (GetMenuItemCount(recent_menu) > 2)
        DeleteMenu(recent_menu, 2, MF_BYPOSITION);
    EnableMenuItem(recent_menu, FORGET, MF_BYCOMMAND | (recent[0][0] ? MF_ENABLED : MF_GRAYED));
    for (i = 0; i < RECENTS && recent[i][0]; i++) {
        char label[144], *dest = label;
        const char *src = recent[i];
        int ok = recent_type[i] == 3 ? !example.active && run.cpu.stop : tape_enabled(OPEN_P);
        dest += sprintf(label, "&%d  %s  ", i + 1,
                        recent_type[i] == 3 ? "Session"
                        : recent_type[i]    ? "Magnetic"
                                            : "Punched");
        if (strlen(src) > 60) {
            src += strlen(src) - 57;
            strcpy(dest, "...");
            dest += 3;
        }
        while (*src) {
            if (*src == '&')
                *dest++ = '&';
            *dest++ = *src++;
        }
        *dest = 0;
        AppendMenu(recent_menu, MF_STRING | (ok ? MF_ENABLED : MF_GRAYED), RECENT + i, label);
    }
    for (i = OPEN_STATE; i <= SAVE_STATE_AS; i++)
        EnableMenuItem(menu, i,
                       MF_BYCOMMAND | (!example.active && run.cpu.stop ? MF_ENABLED : MF_GRAYED));
    CHECK(SPLIT, run.cpu.split);
    CHECK(PR_DEC, run.cpu.printer_decimal);
    CHECK(PUNCH_OUTPUT, run.cpu.perforate);
    CHECK(GROUP_COUNT, run.cpu.count_groups);
    CHECK(PROTECT_M, run.cpu.magnetic.zones && !run.cpu.magnetic.writable);
#undef CHECK
    for (i = PROGRAM; i < PROGRAM + PROGRAMS; i++)
        EnableMenuItem(menu, i, MF_BYCOMMAND | (example.active ? MF_GRAYED : MF_ENABLED));
    for (i = LIBRARY; i <= BACK; i++)
        EnableMenuItem(menu, i,
                       MF_BYCOMMAND | ((i == BACK) == example.active ? MF_ENABLED : MF_GRAYED));
    for (i = POWER_OFF; i <= GROUP_COUNT; i++)
        EnableMenuItem(menu, i, MF_BYCOMMAND | (example_allows(i) ? MF_ENABLED : MF_GRAYED));
    for (i = INITIAL; i <= STEP; i++)
        EnableMenuItem(menu, i, MF_BYCOMMAND | (example_allows(i) ? MF_ENABLED : MF_GRAYED));
    for (i = OPEN_P; i <= REWIND_M; i++) {
        int ok = tape_enabled(i);
        EnableMenuItem(menu, i, MF_BYCOMMAND | (ok ? MF_ENABLED : MF_GRAYED));
    }
}
static void display(HWND w, DWORD now)
{
    int i;
    project(now);
    if (toolbar)
        for (i = 0; i < 3; i++) {
            int ok = available(bar_commands[i]);
            if (!!IsWindowEnabled(tools[i]) != ok)
                EnableWindow(tools[i], ok);
        }
    drives_view(0);
    print_view(0);
    library_update();
    document_title();
    debugger(0);
    InvalidateRect(w, NULL, FALSE);
}
static void cancel_entry(HWND w)
{
    if (!draft.width)
        return;
    draft.width = 0;
    if (!status)
        layout(w);
    InvalidateRect(w, NULL, FALSE);
}
static void show_column(HWND w)
{
    int key = bank_start() + draft.column * 8, i;
    RECT col;
    if (dirty)
        UpdateWindow(w);
    UnionRect(&col, hits + key, hits + key + 7);
    for (i = 0; i < 2; i++) {
        int lo = i ? col.top : col.left, hi = i ? col.bottom : col.right;
        if (lo < 2 || hi > page[i] - 2)
            scroll(w, i, SB_THUMBPOSITION, offset[i] + (lo + hi - page[i]) / 2);
    }
    InvalidateRect(w, NULL, FALSE);
}
static void begin_entry(HWND w, int number)
{
    entry_note[0] = 0;
    if (!can_type(number)) {
        message("Stop the operator console and clear interlocks before typing.");
        return;
    }
    focus_key = hover = lens = key_down = -1;
    draft.width = number ? 12 : 6;
    memset(draft.digits, '_', draft.width);
    draft.digits[draft.width] = 0;
    draft.full = draft.column = draft.sign = 0;
    if (!status)
        layout(w);
    show_column(w);
}
static void commit_entry(HWND w)
{
    int i, base = bank_start();
    DWORD now = GetTickCount();
    if (can_type(base)) {
        action(base ? CLEAR_RIGHT : CLEAR_LEFT, now);
        for (i = 0; i < draft.width; i++)
            if (draft.digits[i] != '_')
                action(base + i * 8 + draft.digits[i] - '0', now);
        if (draft.sign)
            action(draft.sign, now);
        action(base ? ENTER_RIGHT : ENTER_LEFT, now);
        sound_event(SND_KEY);
        message(base ? "Number transferred." : "Command transferred.");
    } else
        message("Entry canceled. Transfer unavailable.");
    cancel_entry(w);
    display(w, now);
}
/* Only a single octal value, optionally grouped in triads. Validate the
   entire clipboard string before changing any part of the current draft. */
static int paste_value(const char *text)
{
    int n = 0, group = 0, spaced = 0, sign = 0;
    char digits[13];
    if (!draft.width)
        return 0;
    while (*text == ' ')
        text++;
    if (*text == '+' || *text == '-') {
        if (draft.width != 12)
            return 0;
        sign = *text++ == '-' ? SIGN_MINUS : SIGN_PLUS;
    }
    while (*text) {
        if (*text == ' ') {
            while (*text == ' ')
                text++;
            if (!*text)
                break;
            if (!group || group > 3 || (spaced && group != 3))
                return 0;
            spaced = 1;
            group = 0;
        }
        if (*text < '0' || *text > '7' || n >= 13)
            return 0;
        digits[n++] = *text++;
        group++;
    }
    if (!n || (spaced && group != 3))
        return 0;
    if (n == 13 && digits[0] == '0' && draft.width == 12) {
        memmove(digits, digits + 1, 12);
        n--;
    }
    if (n > draft.width)
        return 0;
    memset(draft.digits, '0', draft.width);
    memcpy(draft.digits + draft.width - n, digits, n);
    draft.sign = sign;
    draft.column = draft.width - 1;
    draft.full = 1;
    return 1;
}
static void clipboard_entry(HWND w, int paste)
{
    int ok = 0;
    if (!paste) {
        int i, n = 0;
        char value[16];
        if (draft.sign)
            value[n++] = draft.sign == SIGN_MINUS ? '-' : '+';
        for (i = 0; i < draft.width; i++)
            value[n++] = draft.digits[i] == '_' ? '0' : draft.digits[i];
        value[n] = 0;
        ok = copy_value(w, value);
        strcpy(entry_note, ok ? "Copied octal draft." : "Could not copy the draft.");
    } else {
        if (OpenClipboard(w)) {
            HGLOBAL data = GetClipboardData(CF_TEXT);
            if (data) {
                const char *s = GlobalLock(data);
                if (s) {
                    DWORD size = GlobalSize(data);
                    if (memchr(s, 0, min(size, 80UL)))
                        ok = paste_value(s);
                    GlobalUnlock(data);
                }
            }
            CloseClipboard();
        }
        strcpy(entry_note,
               ok ? "Pasted. Enter transfers, Esc cancels."
                  : "Paste one octal value that fits this bank. The draft is unchanged.");
    }
    show_column(w);
}
static int edit_bank(HWND w, WPARAM key, LPARAM flags)
{
    int digit;
    if (draft.width && GetKeyState(VK_CONTROL) < 0 && (key == 'C' || key == 'V')) {
        clipboard_entry(w, key == 'V');
        return 1;
    }
    entry_note[0] = 0;
    if (!draft.width || GetKeyState(VK_CONTROL) < 0)
        return 0;
    if (key >= VK_NUMPAD0 && key <= VK_NUMPAD9)
        key = key - VK_NUMPAD0 + '0';
    if (key >= '0' && key <= '7') {
        if (draft.full || (flags & 0x40000000))
            return 1;
        sound_event(SND_KEY);
        digit = (int)key - '0';
        draft.digits[draft.column] = (char)('0' + digit);
        if (draft.column + 1 < draft.width)
            draft.column++;
        else
            draft.full = 1;
    } else
        switch (key) {
        case VK_RETURN:
            commit_entry(w);
            return 1;
        case VK_ESCAPE:
            cancel_entry(w);
            return 1;
        case VK_TAB:
            draft.column =
                (draft.column + (GetKeyState(VK_SHIFT) < 0 ? draft.width - 1 : 1)) % draft.width;
            break;
        case VK_RIGHT:
            if (draft.column + 1 < draft.width)
                draft.column++;
            break;
        case VK_LEFT:
            if (draft.column)
                draft.column--;
            break;
        case VK_BACK:
            if (!draft.full && draft.column)
                draft.column--;
        case VK_DELETE:
            draft.digits[draft.column] = '_';
            break;
        case VK_ADD:
        case VK_OEM_PLUS:
            if (bank_start())
                draft.sign = SIGN_PLUS;
            break;
        case VK_SUBTRACT:
        case VK_OEM_MINUS:
            if (bank_start())
                draft.sign = SIGN_MINUS;
            break;
        case '8':
        case '9':
        case VK_SPACE:
            return 1;
        default:
            return 0;
        }
    if (key == VK_LEFT || key == VK_RIGHT || key == VK_TAB || key == VK_DELETE || key == VK_BACK)
        draft.full = 0;
    show_column(w);
    return 1;
}
static void center_item(HWND w, int item, int enlarge)
{
    RECT f;
    int i;
    if (item < 0)
        return;
    focus_key = item < CONTROLS ? item : -1;
    if (enlarge && extent[0] < WIDTH) {
        zoom = 100;
        layout(w);
    }
    UpdateWindow(w);
    f = item < CONTROLS ? hits[item] : lenses[item - CONTROLS];
    for (i = 0; i < 2; i++) {
        int mid = i ? (f.top + f.bottom) / 2 : (f.left + f.right) / 2;
        if (zoom)
            scroll(w, i, SB_THUMBPOSITION, offset[i] + mid - page[i] / 2);
    }
    hover = -1;
    lens = item >= CONTROLS ? item - CONTROLS : -1;
    SetForegroundWindow(w);
    SetFocus(w);
    locating = GetCursorPos(&parked);
    InvalidateRect(w, NULL, FALSE);
}
static void explain(HWND owner, int topic)
{
    int result;
    HWND previous = GetFocus();
    suspended++;
    result = reference(owner, topic);
    suspended--;
    run.last_ms = GetTickCount();
    if (result >= 0)
        center_item(desk_window, result, 1);
    else if (previous && IsWindowVisible(previous) && IsWindowEnabled(previous))
        SetFocus(previous);
}
static const char *risk(int id)
{
    if (!guard || example.active || !available(id))
        return NULL;
    if ((id == ERASE_LEFT || id == ERASE_RIGHT) && !run.panel.key[id] &&
        run.panel.key[id == ERASE_LEFT ? ERASE_RIGHT : ERASE_LEFT])
        return "Start the one-second drum erase countdown?";
    if (run.power == 4 && (id == POWER_OFF || (id >= POWER && id < DRUM_LOCK && (id & 1))))
        return "Cut power to the machine? Restoring it resets the processor.";
    if (run.cpu.device && (id == INITIAL || id == RESET || (id == RESTORE_POWER && run.power < 4) ||
                           (id == POWER + 4 && run.power == 3)))
        return "Interrupt the current tape transfer?";
    return NULL;
}
static BOOL CALLBACK welcome(HWND w, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_INITDIALOG) {
        SendMessage(w, WM_SETICON, ICON_SMALL,
                    (LPARAM)LoadIcon(GetModuleHandle(NULL), MAKEINTRESOURCE(1)));
        ShowWindow(w, SW_SHOW);
        UpdateWindow(w);
        return TRUE;
    }
    if (msg == WM_DRAWITEM && wp == 61) {
        DRAWITEMSTRUCT *d = (DRAWITEMSTRUCT *)lp;
        int scale = min(d->rcItem.right * WIDTH / 262, d->rcItem.bottom * WIDTH / 104);
        detail_view(d->hDC, &d->rcItem, scale, 910 * scale / WIDTH, 629 * scale / WIDTH, &shown,
                    -1);
        return TRUE;
    }
    if (msg == WM_COMMAND && (LOWORD(wp) == IDOK || LOWORD(wp) == IDCANCEL || LOWORD(wp) == 62)) {
        EndDialog(w, LOWORD(wp));
        return TRUE;
    }
    return FALSE;
}
static void choose_workspace(HWND w, int mode)
{
    if (mode == OPERATOR_DESK) {
        drives_view(PREPARE_VIEW);
        print_view(PREPARE_VIEW);
    }
    if (mode == RESEARCH)
        debugger(PREPARE_VIEW);
    if (!arrange_workspace(mode))
        message("Tiling unavailable. Allow 1024 x 640 usable pixels or open tools separately from "
                "View.");
    layout(w);
    SetForegroundWindow(w);
    SetFocus(w);
}
static void explain_step(unsigned before)
{
    char text[256], result[64], cmd[40], a[16];
    const char *description;
    Entry *e;
    if (*run.alert || *dbg->hit || *recovery() || run.cpu.device || !dbg->count ||
        before == dbg->total || (example.active && example.outcome != ACTIVE))
        return;
    e = history(dbg->count - 1);
    decode(cmd, e->cmd);
    description = strstr(descriptions[(e->cmd >> 12) & 037], "| ");
    if (e->writes)
        sprintf(result, "wrote %04o-%04o", e->first, e->last);
    else if (e->output)
        strcpy(result, e->output == URAL1_FEED ? "paper advanced" : "printed");
    else if (e->before.s != e->after.s) {
        octal(a, e->after.s, 13);
        sprintf(result, "S %s", a);
    } else
        sprintf(result, "PC %04o", run.cpu.pc);
    sprintf(text, "%04o  %s   %.65s   |   %s", e->pc, cmd, description ? description + 2 : "",
            result);
    message(text);
}
static void command(HWND w, int id)
{
    int size = extent[0] * 100 / WIDTH;
    const char *question = risk(id);
    unsigned before = dbg->total;
    hide_hint();
    if (id != MAGNIFY)
        cancel_entry(w);
    if (question) {
        int answer;
        suspended++;
        answer =
            MessageBox(w, question, "Ural-1", MB_OKCANCEL | MB_DEFBUTTON2 | MB_ICONEXCLAMATION);
        suspended--;
        run.last_ms = GetTickCount();
        if (answer != IDOK)
            return;
    }
    if (id >= RECENT && id < RECENT + RECENTS) {
        int n = id - RECENT;
        if (!keep_history || !recent[n][0])
            return;
        suspended++;
        if (GetFileAttributes(recent[n]) == INVALID_FILE_ATTRIBUTES &&
            (GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND)) {
            char question[MAX_PATH + 80];
            sprintf(question, "File not found:\n%s\nRemove this item from Recent files?",
                    recent[n]);
            if (MessageBox(w, question, "Recent files",
                           MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) == IDYES) {
                for (; n < RECENTS - 1; n++) {
                    strcpy(recent[n], recent[n + 1]);
                    recent_type[n] = recent_type[n + 1];
                }
                recent[n][0] = 0;
            }
        } else if (recent_type[n] == 3)
            snapshot_dialog(0, recent[n]);
        else
            open_tape(recent_type[n], recent[n]);
        suspended--;
        display(w, GetTickCount());
        return;
    }
    run.note[0] = 0;
    hover = lens = -1;
    switch (id) {
    case HINTS:
        hints = !hints;
        break;
    case INSTRUMENT:
        detail_mask ^= 1 << workspace;
        layout(w);
        if ((detail_mask & (1 << workspace)) && !detail_height)
            message("Detail needs fit mode and 140 spare vertical pixels.");
        break;
    case RECOMMEND:
        center_item(w, recommended_control(), 0);
        break;
    case WS_CONSOLE:
    case WS_OPERATOR:
    case WS_RESEARCH:
    case WS_REARRANGE:
        choose_workspace(w, id == WS_REARRANGE ? workspace : id - WS_CONSOLE);
        break;
    case REMEMBER:
        keep_history = !keep_history;
        if (keep_history)
            break;
        /* Forget paths when logging is disabled. */
    case FORGET:
        memset(recent, 0, sizeof recent);
        break;
    case SOUND:
        if (sound_enabled())
            sound_close();
        else if (!sound_open())
            message("No wave output device. Mechanical sounds are off.");
        else {
            sound_event(SND_KEY);
            message("Illustrative mechanical sounds on.");
        }
        break;
    case TYPE_COMMAND:
    case TYPE_NUMBER:
        begin_entry(w, id == TYPE_NUMBER);
        break;
    case MAGNIFY:
        magnify = !magnify;
        break;
    case TOOLBAR:
        toolbar = !toolbar;
        layout(w);
        break;
    case GUARD:
        guard = !guard;
        break;
    case ANIMATE:
        animations = !animations;
        break;
    case DEBUGGER:
        debugger(1);
        break;
    case WARN_PAPER:
        warn_paper = !warn_paper;
        break;
    case OPEN_STATE:
    case SAVE_STATE:
    case SAVE_STATE_AS:
        suspended++;
        snapshot_dialog(id - OPEN_STATE, NULL);
        suspended--;
        break;
    case LIBRARY:
    case LESSONS:
    case LESSON2:
    case BACK:
    case CANCEL_JOB:
    case RESTART:
        library_command(id);
        break;
    case RESET_LAYOUT:
        hints = 1;
        pinned = -1;
        detail_mask = 6;
        zoom = toolbar = magnify = 0;
        status = 1;
        focus_key = -1;
        views_reset();
        debug_preferences(-1);
        paper_preferences(-1);
        layout(w);
        break;
    case FIT:
        zoom = 0;
        layout(w);
        break;
    case ACTUAL:
        zoom = 100;
        layout(w);
        break;
    case LARGER:
        zoom = min(400, max(25, (size / 25 + 1) * 25));
        layout(w);
        break;
    case SMALLER:
        zoom = max(25, (size - 1) / 25 * 25);
        layout(w);
        break;
    case STATUS:
        status = !status;
        layout(w);
        break;
    case DRIVES:
        drives_view(1);
        break;
    case PAPER:
        print_view(1);
        break;
    case REAL_MODE:
    case SLOW_MODE:
    case FAST_MODE:
        run.speed = (enum Speed)(id - REAL_MODE);
        rebase(GetTickCount());
        break;
    case EXIT_APP:
        SendMessage(w, WM_CLOSE, 0, 0);
        return;
    case INTRO:
    case ABOUT:
        suspended++;
        if (DialogBox(GetModuleHandle(NULL), MAKEINTRESOURCE(id == ABOUT ? 60 : 63), w, welcome) ==
            62)
            explain(w, V_DESK);
        suspended--;
        run.last_ms = GetTickCount();
        break;
    case HELP:
        explain(w, example.active ? V_LIBRARY : V_DESK);
        break;
    default:
        if (id >= OPEN_P)
            tape_command(id);
        else {
            if (available(id)) {
                if ((id >= POWER && id < DRUM_LOCK) || id == INITIAL || id == RUN ||
                    id == STOP_KEY || id == RESET || id == POWER_OFF || id == RESTORE_POWER)
                    sound_event(SND_RELAY);
                else if (id < CONTROLS)
                    sound_event((id >= DRUM_LOCK && id < INITIAL) ||
                                        (id >= REPEAT_KEY && id <= DIAL2)
                                    ? SND_LEVER
                                    : SND_KEY);
            }
            action(id, GetTickCount());
            if (id == STEP)
                explain_step(before);
        }
    }
    display(w, GetTickCount());
}
static int shortcut(WPARAM key)
{
    if (GetKeyState(VK_CONTROL) < 0) {
        switch (key) {
        case 'K':
            return TYPE_COMMAND;
        case 'N':
            return TYPE_NUMBER;
        case 'D':
            return DEBUGGER;
        case 'O':
            return GetKeyState(VK_SHIFT) < 0 ? OPEN_STATE : OPEN_P;
        case 'S':
            return GetKeyState(VK_SHIFT) < 0 ? SAVE_STATE : SAVE_M;
        case 'R':
            return RESET;
        case 'P':
            return PAPER;
        }
    }
    switch (key) {
    case VK_F2:
        return MAGNIFY;
    case VK_F1:
        return HELP;
    case VK_F5:
        return GetKeyState(VK_SHIFT) < 0 ? INITIAL : RUN;
    case VK_F6:
        return STOP_KEY;
    case VK_F7:
        return STEP;
    case VK_F8:
        return TACT;
    case VK_ADD:
    case VK_OEM_PLUS:
        return LARGER;
    case VK_SUBTRACT:
    case VK_OEM_MINUS:
        return SMALLER;
    case '0':
        return FIT;
    case '1':
        return ACTUAL;
    }
    return -1;
}
static void context_menu(HWND w, LPARAM lp)
{
    POINT pt;
    int item, cmd, related;
    char value[256];
    HMENU menu;
    if (lp == -1) {
        RECT f;
        item = focus_key >= 0 ? focus_key : lens >= 0 ? CONTROLS + lens : -1;
        if (item < 0)
            return;
        f = item < CONTROLS ? hits[item] : lenses[item - CONTROLS];
        pt.x = (f.left + f.right) / 2;
        pt.y = (f.top + f.bottom) / 2;
        ClientToScreen(w, &pt);
    } else {
        POINT local;
        pt.x = (short)LOWORD(lp);
        pt.y = (short)HIWORD(lp);
        local = pt;
        ScreenToClient(w, &local);
        lp = MAKELPARAM(local.x, local.y);
        item =
            detail_height && PtInRect(&detail_box, local)
                ? (detail_item >= 0
                       ? detail_item
                       : CONTROLS +
                             (local.y < (detail_box.top + detail_box.bottom) / 2 ? SUM : COMMAND))
                : hit_test(lp);
        if (item < 0) {
            item = locate(lp, lenses, LAMPS);
            if (item < 0)
                return;
            item += CONTROLS;
        }
    }
    if (item < CONTROLS)
        control_hint(item, value);
    else
        lamp_value(item - CONTROLS, value);
    related = (item >= MAG_STOP && item <= TAPE_STOP) ||
                      (item >= CONTROLS + MODES && item < CONTROLS + MODES + 2)
                  ? DRIVES
              : (item >= PRINT_I && item <= PRINT_SUM) ||
                      (item >= CONTROLS + MODES + 2 && item <= CONTROLS + MODES + 5)
                  ? PAPER
                  : DEBUGGER;
    menu = CreatePopupMenu();
    AppendMenu(menu, MF_STRING, 1, "&Explain...");
    AppendMenu(menu, MF_STRING, 2, "&Zoom to this item");
    AppendMenu(menu, MF_STRING, 3,
               item >= CONTROLS && item < CONTROLS + PHI ? "&Copy octal register"
                                                         : "&Copy description");
    AppendMenu(menu, MF_STRING, related,
               related == DRIVES  ? "Tape &drives"
               : related == PAPER ? "P&rinter"
                                  : "&Debugger");
    AppendMenu(menu, MF_SEPARATOR, 0, NULL);
    AppendMenu(menu, MF_STRING, 4, "&Pin detail");
    if (pinned >= 0)
        AppendMenu(menu, MF_STRING, 5, "&Unpin detail");
    AppendMenu(menu, MF_STRING, 6, "&Locate on console");
    cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, w, NULL);
    DestroyMenu(menu);
    if (cmd == 1)
        explain(w, VIEW_COUNT + item);
    else if (cmd == 2)
        center_item(w, item, 1);
    else if (cmd == 3)
        message(copy_value(w, value) ? "Copied." : "Cannot open clipboard.");
    else if (cmd == 4 || cmd == 5) {
        pinned = cmd == 4 ? item : -1;
        detail_mask |= 1 << workspace;
        layout(w);
        if (!detail_height)
            message("Detail needs fit mode and 140 spare vertical pixels.");
    } else if (cmd == 6)
        center_item(w, item, 0);
    else if (cmd)
        command(w, cmd);
}
/* The original IntelliMouse driver passes the signed delta in wParam.
   Later drivers use the high word of WM_MOUSEWHEEL. */
static void wheel_zoom(HWND w, int delta, POINT pt)
{
    int i, anchor[2], size, steps;
    if (pt.x < 0 || pt.y < 0 || pt.x >= page[0] || pt.y >= page[1] || !extent[0])
        return;
    wheel_delta += delta;
    steps = wheel_delta / 120;
    wheel_delta %= 120;
    if (!steps)
        return;
    for (i = 0; i < 2; i++)
        anchor[i] =
            (offset[i] + (i ? pt.y : pt.x) - max(0, (page[i] - extent[i]) / 2)) * 10000 / extent[0];
    size = extent[0] * 100 / WIDTH;
    zoom = max(25, min(400, 25 * ((steps > 0 ? size / 25 : (size + 24) / 25) + steps)));
    layout(w);
    for (i = 0; i < 2; i++)
        scroll(w, i, SB_THUMBPOSITION, (anchor[i] * extent[0] + 5000) / 10000 - (i ? pt.y : pt.x));
}
static LRESULT CALLBACK window_proc(HWND w, UINT msg, WPARAM wp, LPARAM lp)
{
    int id;
    DWORD now;
    if (msg == WM_MOUSEMOVE || msg == WM_LBUTTONDOWN || msg == WM_KEYDOWN || msg == WM_KILLFOCUS ||
        msg == WM_ENTERMENULOOP || msg == WM_ENTERSIZEMOVE || msg == WM_CONTEXTMENU ||
        msg == WM_SIZE || msg == 0x020A)
        hide_hint();
    if (msg == 0x020A || (old_wheel && msg == old_wheel)) {
        POINT pt;
        pt.x = (short)LOWORD(lp);
        pt.y = (short)HIWORD(lp);
        if (msg == old_wheel)
            GetCursorPos(&pt);
        if (WindowFromPoint(pt) == w && ScreenToClient(w, &pt))
            wheel_zoom(w, msg == old_wheel ? (short)wp : (short)HIWORD(wp), pt);
        return 0;
    }
    switch (msg) {
    case WM_CTLCOLORSTATIC:
        if (tip && (HWND)lp == tip) {
            SetTextColor((HDC)wp, GetSysColor(COLOR_INFOTEXT));
            SetBkColor((HDC)wp, GetSysColor(COLOR_INFOBK));
            return (LRESULT)GetSysColorBrush(COLOR_INFOBK);
        }
        break;
    case WM_GETMINMAXINFO:
        ((MINMAXINFO *)lp)->ptMinTrackSize.x = 600;
        ((MINMAXINFO *)lp)->ptMinTrackSize.y = 400;
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        paint(w);
        return 0;
    case WM_SIZE:
        layout(w);
        return 0;
    case WM_SYSCOLORCHANGE:
    case WM_DISPLAYCHANGE:
        if (workspace && msg == WM_DISPLAYCHANGE)
            choose_workspace(w, workspace);
        release();
        layout(w);
        return 0;
    case WM_MENUSELECT:
        menu_help = HIWORD(wp) & (MF_POPUP | MF_SEPARATOR) ? NULL : describe_menu(LOWORD(wp));
        InvalidateRect(w, NULL, FALSE);
        return 0;
    case WM_ENTERMENULOOP:
    case WM_ENTERSIZEMOVE:
        suspended++;
        return 0;
    case WM_EXITMENULOOP:
    case WM_EXITSIZEMOVE:
        menu_help = NULL;
        InvalidateRect(w, NULL, FALSE);
        if (suspended)
            suspended--;
        run.last_ms = GetTickCount();
        return 0;
    case WM_INITMENU:
        menus(w);
        return 0;
    case WM_TIMER:
        if (suspended || !IsWindowEnabled(w))
            return 0;
        now = GetTickCount();
        if (hover >= 0 || lens >= 0) {
            POINT pt;
            if (GetCursorPos(&pt) && WindowFromPoint(pt) != w) {
                hover = lens = -1;
                InvalidateRect(w, NULL, FALSE);
            }
        }
        hint_tick(w, now);
        advance(now);
        sound_tick();
        feed_tick(now);
        if (now - frame >= (run.cpu.stop ? 125UL : 50UL)) {
            frame = now;
            display(w, now);
        }
        return 0;
    case WM_HSCROLL:
    case WM_VSCROLL:
        scroll(w, msg == WM_VSCROLL, LOWORD(wp), HIWORD(wp));
        return 0;
    case WM_MOUSEMOVE:
        if (magnify)
            InvalidateRect(w, NULL, FALSE);
        if (locating) {
            POINT now_at;
            if (GetCursorPos(&now_at) && parked.x == now_at.x && parked.y == now_at.y)
                return 0;
            locating = 0;
        }
        id = hit_test(lp);
        {
            int next_lens = id < 0 ? locate(lp, lenses, LAMPS) : -1;
            if (hover != id || lens != next_lens) {
                lens = next_lens;
                hover = id;
                run.note[0] = 0;
                InvalidateRect(w, NULL, FALSE);
            }
        }
        if (id >= 0)
            SetCursor(LoadCursor(NULL, available(id) ? IDC_CROSS : IDC_NO));
        return 0;
    case WM_LBUTTONDOWN:
        if (status && paper_unread() && (short)LOWORD(lp) >= output_box.left &&
            (short)LOWORD(lp) < output_box.right && (short)HIWORD(lp) >= output_box.top &&
            (short)HIWORD(lp) < output_box.bottom) {
            command(w, PAPER);
            return 0;
        }
        if (detail_height && (short)HIWORD(lp) >= detail_box.top &&
            (short)HIWORD(lp) < detail_box.bottom)
            return 0;
        cancel_entry(w);
        locating = 0;
        SetFocus(w);
        focus_key = -1;
        lens = -1;
        hover = pressed = hit_test(lp);
        if (pressed >= 0 && !available(pressed)) {
            action(pressed, GetTickCount());
            pressed = -1;
            InvalidateRect(w, NULL, FALSE);
            return 0;
        }
        if (pressed >= 0) {
            SetCapture(w);
            InvalidateRect(w, NULL, FALSE);
            UpdateWindow(w);
        }
        return 0;
    case WM_CONTEXTMENU:
        cancel_entry(w);
        context_menu(w, lp);
        return 0;
    case WM_KEYUP:
        if (wp != VK_SPACE)
            break;
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
        if (msg == WM_KILLFOCUS)
            cancel_entry(w);
        key_down = -1;
        InvalidateRect(w, NULL, FALSE);
        return 0;
    case WM_CANCELMODE:
        key_down = -1;
        pressed = -1;
        InvalidateRect(w, NULL, FALSE);
        break;
    case WM_CAPTURECHANGED:
        pressed = -1;
        InvalidateRect(w, NULL, FALSE);
        return 0;
    case WM_LBUTTONUP:
        id = pressed;
        pressed = -1;
        if (GetCapture() == w)
            ReleaseCapture();
        if (id >= 0 && hit_test(lp) == id)
            command(w, id);
        return 0;
    case WM_KEYDOWN:
        if (edit_bank(w, wp, lp))
            return 0;
        if ((lp & 0x40000000) &&
            (wp == VK_F2 || (GetKeyState(VK_CONTROL) < 0 && (wp == 'K' || wp == 'N'))))
            return 0;
        if (wp == VK_ESCAPE) {
            key_down = -1;
            run.alert[0] = run.note[0] = 0;
            focus_key = hover = lens = -1;
            if (GetCapture() == w)
                ReleaseCapture();
            InvalidateRect(w, NULL, FALSE);
            return 0;
        }
        if (wp == VK_TAB) {
            change_focus(w, GetKeyState(VK_SHIFT) < 0);
            return 0;
        }
        if (wp == VK_SPACE && focus_key >= 0) {
            hover = lens = -1;
            if (!(lp & 0x40000000)) {
                int key = focus_key;
                if (available(key)) {
                    key_down = key;
                    InvalidateRect(w, NULL, FALSE);
                    UpdateWindow(w);
                }
                command(w, key);
            }
            return 0;
        }
        if (wp >= VK_LEFT && wp <= VK_DOWN) {
            scroll(w, wp == VK_UP || wp == VK_DOWN,
                   wp == VK_LEFT || wp == VK_UP ? SB_LINEUP : SB_LINEDOWN, 0);
            return 0;
        }
        id = shortcut(wp);
        if (id >= 0) {
            command(w, id);
            return 0;
        }
        break;
    case WM_COMMAND:
        if (lp && GetParent((HWND)lp) == w)
            SetFocus(w);
        command(w, LOWORD(wp));
        return 0;
    case WM_CLOSE:
        if (example.active) {
            command(w, BACK);
            return 0;
        }
        if (guard && run.cpu.device && run.cpu.device != URAL1_RECORD &&
            MessageBox(w, "Interrupt this tape transfer and exit?", "Ural-1",
                       MB_OKCANCEL | MB_DEFBUTTON2 | MB_ICONEXCLAMATION) != IDOK) {
            run.last_ms = GetTickCount();
            return 0;
        }
        ural1_pause(&run.cpu);
        if (run.cpu.device == URAL1_RECORD &&
            MessageBox(
                w, "Discard the unfinished recording and exit? Choose No to return and finish it.",
                "Exit Ural-1", MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) != IDYES)
            return 0;
        if (document_leave() && safe_to_close()) {
            pref_write("DetailMask", detail_mask);
            pref_write("PinnedInstrument", pinned);
            pref_write("Hints", hints);
            pref_write("Introduction", intro_seen);
            pref_write("Sounds", sound_enabled());
            pref_write("Toolbar", toolbar);
            pref_write("Confirm", guard);
            pref_write("Animations", animations);
            pref_write("Zoom", zoom);
            pref_write("Status", status);
            pref_write("Left", offset[0]);
            pref_write("Top", offset[1]);
            debug_preferences(1);
            paper_preferences(1);
            views_save();
            DestroyWindow(w);
        }
        return 0;
    case WM_DESTROY:
        if (example.active)
            end_example(GetTickCount());
        KillTimer(w, 1);
        sound_close();
        release();
        debug_close();
        tools_close();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(w, msg, wp, lp);
}
static HMENU menu_bar(void)
{
    HMENU bar = CreateMenu(), sub;
    int i;
#define MENU(s)                                                                                    \
    sub = CreatePopupMenu();                                                                       \
    AppendMenu(bar, MF_POPUP, (UINT)sub, s)
#define ITEM(cmd, s) AppendMenu(sub, MF_STRING, cmd, s)
#define SEP AppendMenu(sub, MF_SEPARATOR, 0, NULL)
    MENU("&File");
    ITEM(OPEN_P, "&Open punched tape...\tCtrl+O");
    ITEM(REWIND_P, "Rewind &punched tape");
    ITEM(EJECT_P, "&Eject punched tape");
    SEP;
    ITEM(OPEN_M, "Open &magnetic tape...");
    ITEM(NEW_M, "&New blank magnetic tape");
    ITEM(PROTECT_M, "&Write protection");
    ITEM(REWIND_M, "Rewin&d magnetic tape");
    ITEM(EJECT_M, "E&ject magnetic tape");
    ITEM(SAVE_M, "&Save magnetic tape\tCtrl+S");
    ITEM(SAVE_AS_M, "Save &as...");
    SEP;
    ITEM(OPEN_STATE, "Open sess&ion...\tCtrl+Shift+O");
    ITEM(SAVE_STATE, "Save session (&U1S)\tCtrl+Shift+S");
    ITEM(SAVE_STATE_AS, "Save session as...");
    SEP;
    recent_menu = CreatePopupMenu();
    AppendMenu(recent_menu, MF_STRING, REMEMBER, "&Remember files");
    AppendMenu(recent_menu, MF_STRING, FORGET, "&Clear history");
    AppendMenu(sub, MF_POPUP, (UINT)recent_menu, "&Recent files");
    ITEM(EXIT_APP, "E&xit");
    MENU("&Machine");
    ITEM(INITIAL, "&Initial start\tShift+F5");
    ITEM(RUN, "&Run\tF5");
    ITEM(STOP_KEY, "S&top\tF6");
    ITEM(RESET, "Reset\tCtrl+R");
    ITEM(STEP, "Step\tF7");
    ITEM(TACT, "One tact\tF8");
    SEP;
    ITEM(TYPE_COMMAND, "Type command...\tCtrl+K");
    ITEM(TYPE_NUMBER, "Type number...\tCtrl+N");
    SEP;
    ITEM(REAL_MODE, "R&eal time");
    ITEM(SLOW_MODE, "&Slow");
    ITEM(FAST_MODE, "&Fast");
    SEP;
    ITEM(SPLIT, "Split arit&hmetic steps");
    ITEM(PR_DEC, "&Decimal printer");
    ITEM(PUNCH_OUTPUT, "&Perforation");
    ITEM(GROUP_COUNT, "Count &groups");
    SEP;
    ITEM(GUARD, "&Confirm destructive actions");
    ITEM(WARN_PAPER, "Warn before discarding printer outp&ut");
    ITEM(POWER_OFF, "Power &off");
    ITEM(RESTORE_POWER, "Restore po&wer");
    MENU("&Programs");
    ITEM(LIBRARY, "Software &library...");
    {
        HMENU tutorials = CreatePopupMenu();
        AppendMenu(tutorials, MF_STRING, LESSONS, "&1  Add 1 and 2");
        AppendMenu(tutorials, MF_STRING, LESSON2, "&2  A loop");
        AppendMenu(sub, MF_POPUP, (UINT)tutorials, "&Tutorials");
    }
    ITEM(BACK, "Return to &console");
    SEP;
    for (i = 0; i < PROGRAMS; i++) {
        char b[60];
        sprintf(b, "&%d  %s", i + 1, program_names[i]);
        ITEM(PROGRAM + i, b);
    }
    MENU("&View");
    {
        HMENU choices = CreatePopupMenu();
        AppendMenu(choices, MF_STRING, WS_CONSOLE, "&Console\tCtrl+1");
        AppendMenu(choices, MF_STRING, WS_OPERATOR, "&Operator\tCtrl+2");
        AppendMenu(choices, MF_STRING, WS_RESEARCH, "&Research\tCtrl+3");
        AppendMenu(choices, MF_STRING, WS_REARRANGE, "Re&arrange workspace");
        AppendMenu(sub, MF_POPUP, (UINT)choices, "&Workspace");
    }
    ITEM(PAPER, "&Printer\tCtrl+P");
    ITEM(DEBUGGER, "&Debugger...\tCtrl+D");
    ITEM(DRIVES, "&Tape drives");
    ITEM(INSTRUMENT, "Instrument detai&l");
    ITEM(HINTS, "Control &hints");
    ITEM(RECOMMEND, "Show recommended &control");
    ITEM(MAGNIFY, "&Magnifier\tF2");
    ITEM(TOOLBAR, "Tool&bar");
    ITEM(SOUND, "Mechanical so&unds");
    ITEM(ANIMATE, "A&nimations");
    ITEM(STATUS, "&Status bar");
    SEP;
    ITEM(FIT, "&Fit window\t0");
    ITEM(ACTUAL, "&Actual size\t1");
    ITEM(LARGER, "Zoom &in\t+");
    ITEM(SMALLER, "Zoom &out\t-");
    SEP;
    ITEM(RESET_LAYOUT, "&Reset layout");
    MENU("&Help");
    ITEM(HELP, "&Operating instructions\tF1");
    ITEM(INTRO, "&Getting started...");
    ITEM(ABOUT, "&About Ural-1...");
    return bar;
}
int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous, LPSTR args, int show)
{
    WNDCLASS wc;
    MSG msg;
    HWND w;
    (void)previous;
    (void)args;
    memset(&wc, 0, sizeof wc);
    wc.hInstance = instance;
    wc.lpfnWndProc = window_proc;
    wc.lpszClassName = "UralDesk";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon = LoadIcon(instance, MAKEINTRESOURCE(1));
    if (!RegisterClass(&wc))
        return 1;
    w = CreateWindow(wc.lpszClassName, "Ural-1", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                     CW_USEDEFAULT, CW_USEDEFAULT, 1024, 724, NULL, menu_bar(), instance, NULL);
    if (!w)
        return 1;
    desk_window = w;
    old_wheel = RegisterWindowMessage("MSWHEEL_ROLLMSG");
    views_init();
    detail_mask = pref_read("DetailMask", 6, 0, 7);
    pinned = pref_read("PinnedInstrument", -1, -1, CONTROLS + LAMPS - 1);
    hints = pref_read("Hints", 1, 0, 1);
    intro_seen = pref_read("Introduction", 0, 0, 1);
    toolbar = pref_read("Toolbar", 0, 0, 1);
    animations = pref_read("Animations", 1, 0, 1);
    guard = pref_read("Confirm", 0, 0, 1);
    toolbar_height = max(30, GetSystemMetrics(SM_CYMENU) + 12);
    view_attach(w, V_DESK);
    status = pref_read("Status", 1, 0, 1);
    zoom = pref_read("Zoom", 0, 0, 400);
    if (zoom % 25)
        zoom = 0;
    debug_preferences(0);
    fresh();
    if (!tape_command(PROGRAM) || !SetTimer(w, 1, 16, NULL))
        return 1;
    project(GetTickCount());
    paper_preferences(0);
    document_reset("");
    if (!intro_seen) {
        message("Ready. Shift+F5 runs Division. Help > Getting started for a tour. Esc dismisses.");
        intro_seen = 1;
    }
    if (pref_read("Sounds", 0, 0, 1) && !sound_open())
        message("Audio unavailable. Mechanical sounds are off.");
    ShowWindow(w, show == SW_SHOWMINIMIZED ? show : view_show(V_DESK));
    layout(w);
    if (zoom) {
        scroll(w, 0, SB_THUMBPOSITION, pref_read("Left", offset[0], 0, 7200));
        scroll(w, 1, SB_THUMBPOSITION, pref_read("Top", offset[1], 0, 4320));
    }
    {
        int initial = pref_read("Workspace", 0, 0, 2);
        if (initial)
            choose_workspace(w, initial);
    }
    UpdateWindow(w);
    while (GetMessage(&msg, NULL, 0, 0) > 0) {
        if (msg.message == WM_KEYDOWN && GetKeyState(VK_CONTROL) < 0 && msg.wParam >= '1' &&
            msg.wParam <= '3') {
            if (!(msg.lParam & 0x40000000))
                command(w, WS_CONSOLE + msg.wParam - '1');
            continue;
        }
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_F1) {
            int topic = source_view(msg.hwnd);
            HWND owner = msg.hwnd;
            while (GetWindowLong(owner, GWL_STYLE) & WS_CHILD)
                owner = GetParent(owner);
            if (topic == V_DESK && example.active)
                topic = V_LIBRARY;
            explain(owner, topic);
            continue;
        }
        if (msg.message == WM_KEYDOWN && msg.hwnd != w &&
            (msg.wParam >= VK_F5 && msg.wParam <= VK_F8)) {
            command(w, shortcut(msg.wParam));
            continue;
        }
        if (msg.message == WM_KEYDOWN && msg.hwnd != w && GetKeyState(VK_CONTROL) < 0 &&
            (msg.wParam == 'D' || msg.wParam == 'S' || msg.wParam == 'O' || msg.wParam == 'R' ||
             msg.wParam == 'P')) {
            command(w, shortcut(msg.wParam));
            continue;
        }
        if (paper_message(&msg) || debugger_message(&msg) || library_message(&msg) ||
            drive_message(&msg))
            continue;
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return 0;
}
