#include "debug.h"
HWND desk_window;
static ConsoleState shown;
static int zoom, page[2], offset[2], extent[2], dirty = 1;
static int lens = -1;
static POINT parked;
static int locating;
static int hover = -1, focus_key = -1, pressed = -1, status = 1, suspended;
static DWORD frame;
static HDC cache;
static HBITMAP image, original;
enum { TOOLBAR = 1200, ANIMATE, GUARD, REMEMBER, FORGET, RECENT };
static HMENU recent_menu;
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
    return (toolbar ? toolbar_height : 0) + (status ? 44 : 0) + (example.active ? GUIDE_HEIGHT : 0);
}
static void release(void)
{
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
    library_layout(r.right, r.bottom - GUIDE_HEIGHT, GUIDE_HEIGHT);
    r.bottom = max(1, r.bottom - strip());
    arrange_tools(w, r.right, r.bottom);
    if (r.right != page[0] || r.bottom != page[1])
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
static void status_bar(HDC dc, RECT r)
{
    char line[280], info[360], num[15], dev[90] = "";
    struct ural1 *m = &run.cpu;
    int id = hover >= 0 ? hover : focus_key;
    unsigned ms = (unsigned)(m->elapsed / 1000000);
    static const char *names[] = {"", "Punched", "Playback", "Record"};
    static const char *speeds[] = {"Real", "Slow", "Fast"};
    HGDIOBJ old;
    if (example.active)
        r.bottom -= GUIDE_HEIGHT;
    r.top = r.bottom - 44;
    FillRect(dc, &r, GetSysColorBrush(COLOR_BTNFACE));
    old = SelectObject(dc, GetStockObject(ANSI_FIXED_FONT));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, GetSysColor(COLOR_BTNTEXT));
    octal(num, m->s, 13);
    sprintf(line, "%-12s | %-4s | PC %04o   Command %06o   S %s   |   %02u:%02u:%02u.%03u",
            reason(), speeds[run.speed], m->pc, m->command, num, ms / 3600000, ms / 60000 % 60,
            ms / 1000 % 60, ms % 1000);
    if (r.right < 900)
        sprintf(line, "%s%-12s  %-4s  PC %04o  C %06o  S %s  %02u:%02u:%02u.%03u",
                run.changed ? "*MT " : "", reason(), speeds[run.speed], m->pc, m->command, num,
                ms / 3600000, ms / 60000 % 60, ms / 1000 % 60, ms % 1000);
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
        sprintf(line, "%s%-12s   %-4s   PC %04o   S %s   %u.%03u s", run.changed ? "*MT " : "",
                reason(), speeds[run.speed], m->pc, num, ms / 1000, ms % 1000);
        if (!*run.alert && !*recovery() && !m->device && id < 0 && lens < 0 && !example.active &&
            run.power == 4 && (!run.note[0] || GetTickCount() - run.notice_ms >= 2600))
            sprintf(info, "Tape  %.36s    Shift+F5 Load    F5 Run    F6 Stop    F1 Help",
                    m->punched.zones ? run.name[0] : "empty");
    }
    if (run.changed && r.right >= 900)
        strcat(line, "   |   Magnetic tape unsaved");
    r.left = 9;
    r.right -= 8;
    r.top += 3;
    DrawText(dc, line, -1, &r, DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
    r.top += 20;
    DrawText(dc, info, -1, &r, DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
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
static void paint(HWND w)
{
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(w, &ps);
    RECT r, client;
    ConsoleState next = run.panel;
    int x, y;
    GetClientRect(w, &client);
    motion(&next, GetTickCount());
    if (key_down >= 0)
        next.pressed = key_down;
    r = client;
    r.bottom = max(1, r.bottom - strip());
    if (pressed >= 0 && pressed == hover && !next.disabled[pressed])
        next.pressed = pressed;
    if (!cache && r.right > 0 && r.right <= 4096 && r.bottom <= 4096) {
        cache = CreateCompatibleDC(dc);
        if (cache) {
            image = CreateCompatibleBitmap(dc, r.right, r.bottom);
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
    if (focus_key >= 0 && GetFocus() == w) {
        RECT f = hits[focus_key];
        InflateRect(&f, 2, 2);
        DrawFocusRect(dc, &f);
    }
    guide_cue(dc);
    if (toolbar) {
        r.top = r.bottom;
        r.bottom += toolbar_height;
        FillRect(dc, &r, GetSysColorBrush(COLOR_BTNFACE));
    }
    if (status)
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
    if (GetKeyState(VK_CONTROL) < 0)
        focus_key = group_focus(focus_key, reverse);
    else {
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
static void menus(HWND w)
{
    HMENU menu = GetMenu(w);
    int i;
    for (i = REAL_MODE; i <= FAST_MODE; i++)
        CheckMenuItem(menu, i, MF_BYCOMMAND | (i == REAL_MODE + (int)run.speed ? MF_CHECKED : 0));
#define CHECK(id, flag) CheckMenuItem(menu, id, MF_BYCOMMAND | ((flag) ? MF_CHECKED : 0))
    CHECK(STATUS, status);
    CHECK(TOOLBAR, toolbar);
    CHECK(ANIMATE, animations);
    CHECK(GUARD, guard);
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
    for (i = OPEN_STATE; i <= SAVE_STATE; i++)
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
    debugger(0);
    InvalidateRect(w, NULL, FALSE);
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
static void command(HWND w, int id)
{
    int size = extent[0] * 100 / WIDTH;
    const char *question = risk(id);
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
        if (recent_type[n] == 3)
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
    case REMEMBER:
        keep_history = !keep_history;
        if (keep_history)
            break;
        /* Forget paths when logging is disabled. */
    case FORGET:
        memset(recent, 0, sizeof recent);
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
    case OPEN_STATE:
    case SAVE_STATE:
        suspended++;
        snapshot_dialog(id == SAVE_STATE, NULL);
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
        zoom = toolbar = 0;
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
    case ABOUT:
        MessageBox(w,
                   "Ural-1 for Windows\nOperator console, 1957    No. 009\n\n"
                   "Drawn from Smolnikov (1961), figures II.7 and II.8.\n"
                   "Danila's Archive of Computing   |   dac-emulation\n"
                   "Built with Open Watcom 2. See NOTICE.md for credits.\nView > Reset layout "
                   "restores the default windows.\n\n"
                   "Press F1 for operating instructions.",
                   "About Ural-1", MB_OK | MB_ICONINFORMATION);
        break;
    case HELP:
        explain(w, example.active ? V_LIBRARY : V_DESK);
        break;
    default:
        if (id >= OPEN_P)
            tape_command(id);
        else
            action(id, GetTickCount());
    }
    display(w, GetTickCount());
}
static int shortcut(WPARAM key)
{
    if (GetKeyState(VK_CONTROL) < 0) {
        switch (key) {
        case 'D':
            return DEBUGGER;
        case 'O':
            return OPEN_P;
        case 'S':
            return SAVE_M;
        case 'R':
            return RESET;
        case 'P':
            return PAPER;
        }
    }
    switch (key) {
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
        item = hit_test(lp);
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
               : related == PAPER ? "&Printer"
                                  : "&Debugger");
    cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, w, NULL);
    DestroyMenu(menu);
    if (cmd == 1)
        explain(w, VIEW_COUNT + item);
    else if (cmd == 2)
        center_item(w, item, 1);
    else if (cmd == 3)
        message(copy_value(w, value) ? "Copied." : "Cannot open clipboard.");
    else if (cmd)
        command(w, cmd);
}
static LRESULT CALLBACK window_proc(HWND w, UINT msg, WPARAM wp, LPARAM lp)
{
    int id;
    DWORD now;
    switch (msg) {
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
        release();
        layout(w);
        return 0;
    case WM_ENTERMENULOOP:
    case WM_ENTERSIZEMOVE:
        suspended++;
        return 0;
    case WM_EXITMENULOOP:
    case WM_EXITSIZEMOVE:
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
        advance(now);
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
        context_menu(w, lp);
        return 0;
    case WM_KEYUP:
        if (wp != VK_SPACE)
            break;
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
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
            MessageBox(w, "Discard the unfinished recording?", "Ural-1",
                       MB_YESNO | MB_ICONQUESTION) != IDYES)
            return 0;
        if (safe_to_close()) {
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
    ITEM(REWIND_P, "Rewind punched tape");
    ITEM(EJECT_P, "Eject punched tape");
    SEP;
    ITEM(OPEN_M, "Open &magnetic tape...");
    ITEM(NEW_M, "&New blank magnetic tape");
    ITEM(PROTECT_M, "&Write protection");
    ITEM(REWIND_M, "Rewind magnetic tape");
    ITEM(EJECT_M, "Eject magnetic tape");
    ITEM(SAVE_M, "&Save magnetic tape\tCtrl+S");
    ITEM(SAVE_AS_M, "Save &as...");
    SEP;
    ITEM(OPEN_STATE, "Open sess&ion...");
    ITEM(SAVE_STATE, "Save session as (&U1S)...");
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
    ITEM(REAL_MODE, "R&eal time");
    ITEM(SLOW_MODE, "&Slow");
    ITEM(FAST_MODE, "&Fast");
    SEP;
    ITEM(SPLIT, "Split arithmetic steps");
    ITEM(PR_DEC, "Decimal printer");
    ITEM(PUNCH_OUTPUT, "Perforation");
    ITEM(GROUP_COUNT, "Count groups");
    SEP;
    ITEM(GUARD, "&Confirm destructive actions");
    ITEM(POWER_OFF, "Power off");
    ITEM(RESTORE_POWER, "Restore power");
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
    ITEM(PAPER, "&Printer\tCtrl+P");
    ITEM(DEBUGGER, "&Debugger...\tCtrl+D");
    ITEM(DRIVES, "&Tape drives");
    ITEM(TOOLBAR, "Tool&bar");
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
    views_init();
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
    ShowWindow(w, show == SW_SHOWMINIMIZED ? show : view_show(V_DESK));
    layout(w);
    if (zoom) {
        scroll(w, 0, SB_THUMBPOSITION, pref_read("Left", offset[0], 0, 7200));
        scroll(w, 1, SB_THUMBPOSITION, pref_read("Top", offset[1], 0, 4320));
    }
    UpdateWindow(w);
    while (GetMessage(&msg, NULL, 0, 0) > 0) {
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
