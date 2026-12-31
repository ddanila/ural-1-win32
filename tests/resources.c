/* Exercise the same window and renderer on a private Wine desktop.
   Count application-owned GDI objects and check that deletion succeeds.
   No post-Win95 resource accounting APIs are needed. */
#include "../src/console.h"
#include <stdio.h>
static int owned, errors, cycles;
static HGDIOBJ acquire(HGDIOBJ object)
{
    if (object)
        owned++;
    else
        errors++;
    return object;
}
static void relinquish(BOOL success)
{
    if (success)
        owned--;
    else
        errors++;
}
#define CreatePen(a, b, c) ((HPEN)acquire(CreatePen(a, b, c)))
#define CreateSolidBrush(a) ((HBRUSH)acquire(CreateSolidBrush(a)))
#define CreateCompatibleDC(a) ((HDC)acquire(CreateCompatibleDC(a)))
#define CreateCompatibleBitmap(a, b, c) ((HBITMAP)acquire(CreateCompatibleBitmap(a, b, c)))
#define DeleteObject(a) relinquish(DeleteObject(a))
#define DeleteDC(a) relinquish(DeleteDC(a))
static FILE *bounds;
static void check_label(int x, int y, int w, int h, const char *label, int scale, int dx, int dy)
{
    if (bounds)
        fprintf(bounds, "%d %d %d %d %d %s\n", scale, x - dx, y - dy, w, h, label);
}
#define CHECK_LABEL(x, y, w, h, s) check_label(x, y, w, h, s, scale, dx, 0)
#include "../src/draw.c"

static void exercise(HWND window);
static int exercising;
#define UpdateWindow(w)                                                                            \
    do {                                                                                           \
        if (exercising)                                                                            \
            UpdateWindow(w);                                                                       \
        else                                                                                       \
            exercise(w);                                                                           \
    } while (0)
static unsigned detail_renders;
#define DETAIL_RENDERED() detail_renders++
#include "../src/main.c"
#include "../src/library.c"
#undef UpdateWindow
#include "fixtures.c"

static void operator_tools(HWND w)
{
    char buf[256];
    int i;
    RECT before[CONTROLS], signals[LAMPS];
    HDC screen = GetDC(w), thumb = CreateCompatibleDC(screen);
    HBITMAP bitmap = CreateCompatibleBitmap(screen, 280, 120);
    HGDIOBJ original = SelectObject(thumb, bitmap);
    ConsoleState next = run.panel;
    for (i = 0; i < CONTROLS + LAMPS; i++) {
        RECT group = detail_group(i);
        if (!PtInRect(&group, centers[i]))
            errors++;
    }
    memcpy(before, hits, sizeof hits);
    memcpy(signals, lenses, sizeof lenses);
    for (i = 0; i < CONTROLS + LAMPS; i += 13)
        illustration(thumb, i, 280, 120, &next, "РЕГИСТР");
    {
        RECT box = {0, 0, 280, 120};
        instrument_detail(thumb, box, &next, -1, 0);
        instrument_detail(thumb, box, &next, INITIAL, 0);
        instrument_detail(thumb, box, &next, CONTROLS + PC, 0);
        instrument_detail(thumb, box, &next, 32, 1);
    }
    if (memcmp(before, hits, sizeof hits) || memcmp(signals, lenses, sizeof lenses))
        errors++;
    SelectObject(thumb, original);
    DeleteObject(bitmap);
    DeleteDC(thumb);
    ReleaseDC(w, screen);
    focus_key = DIAL1;
    i = run.panel.selector[0];
    SendMessage(w, WM_KEYDOWN, VK_SPACE, 0);
    SendMessage(w, WM_KEYDOWN, VK_SPACE, 0x40000000);
    if (key_down != DIAL1 || run.panel.selector[0] != (i + 1) % 12)
        errors++;
    SendMessage(w, WM_KEYUP, VK_SPACE, 0);
    if (key_down != -1)
        errors++;
    focus_key = -1;
    run.cpu.s = 012345;
    lamp_value(SUM + 36, buf);
    if (strcmp(buf, "0000000012345"))
        errors++;
    guard = 1;
    if (risk(ERASE_LEFT) || !risk(POWER_OFF))
        errors++;
    run.panel.key[ERASE_LEFT] = 1;
    if (!risk(ERASE_RIGHT))
        errors++;
    run.cpu.device = URAL1_PUNCH;
    if (!risk(RESET) || !risk(INITIAL))
        errors++;
    guard = 0;
    run.cpu.device = 0;
    fresh();
    project(0);
    shown = run.panel;
    shown.lamp[0] = 255;
    shown.volts = 0;
    run.cpu.stop = 0;
    run.speed = REAL_TIME;
    last_paint = 100;
    needle_to = 0;
    next = run.panel;
    motion(&next, 150);
    if (next.lamp[0] != 127 || next.volts != 0)
        errors++;
    shown = next;
    next = run.panel;
    motion(&next, 200);
    if (next.lamp[0] || next.volts <= 0 || next.volts >= run.panel.volts)
        errors++;
    run.cpu.stop = URAL1_PAUSED;
    next = run.panel;
    motion(&next, 201);
    if (memcmp(&next, &run.panel, sizeof next))
        errors++;
    keep_history = 0;
    remember(1, "C:\\private.umt");
    if (recent[0][0])
        errors++;
    keep_history = 1;
    for (i = 0; i < 9; i++) {
        sprintf(buf, "C:\\sample%d.upt", i);
        remember(0, buf);
    }
    remember(0, "C:\\SAMPLE5.upt");
    if (strcmp(recent[0], "C:\\SAMPLE5.upt") || strcmp(recent[5], "C:\\sample3.upt"))
        errors++;
    command(w, REMEMBER);
    if (keep_history || recent[0][0])
        errors++;
    command(w, TOOLBAR);
    if (!IsWindowVisible(tools[0]))
        errors++;
    command(w, TOOLBAR);
    if (IsWindowVisible(tools[0]))
        errors++;
    fresh();
    project(0);
}
static void manual_entry(HWND w)
{
    const char *q;
    BYTE saved[SIGN_MINUS + 1];
    POINT center;
    int x, y, i;
    command(w, FIT);
    UpdateWindow(w);
    command(w, TYPE_COMMAND);
    if (!paste_value("221 345") || strcmp(draft.digits, "221345") || paste_value("-1") ||
        paste_value("1234567") || paste_value("123456 765432") || paste_value("1 2") ||
        paste_value("89") || paste_value("1\r\n2") || strcmp(draft.digits, "221345") ||
        run.cpu.command)
        errors++;
    clipboard_entry(w, 0);
    edit_bank(w, VK_ESCAPE, 0);
    command(w, TYPE_COMMAND);
    clipboard_entry(w, 1);
    if (strcmp(draft.digits, "221345") || run.cpu.command)
        errors++;
    edit_bank(w, VK_ESCAPE, 0);
    command(w, TYPE_COMMAND);
    for (q = "22891346"; *q; q++)
        edit_bank(w, *q, 0);
    if (strcmp(draft.digits, "221346") || run.cpu.command)
        errors++;
    edit_bank(w, VK_BACK, 0);
    edit_bank(w, VK_NUMPAD5, 0);
    edit_bank(w, '1', 0);
    if (strcmp(draft.digits, "221345") || zoom)
        errors++;
    edit_bank(w, VK_RETURN, 0);
    if (run.cpu.command != 0221345 || draft.width)
        errors++;
    command(w, STEP);
    if (run.cpu.pc != 01345 || !strstr(run.note, "JMP 1345") || !strstr(run.note, "PC 1345"))
        errors++;
    memcpy(saved, run.panel.key, sizeof saved);
    command(w, TYPE_COMMAND);
    edit_bank(w, '7', 0);
    edit_bank(w, VK_ESCAPE, 0);
    if (memcmp(saved, run.panel.key, sizeof saved))
        errors++;
    command(w, TYPE_NUMBER);
    if (!paste_value("-3") || draft.sign != SIGN_MINUS || strcmp(draft.digits, "000000000003") ||
        !paste_value("0 123 456 701 234") || paste_value("1123456701234") ||
        paste_value("12\n34") || paste_value("+") || strcmp(draft.digits, "123456701234"))
        errors++;
    edit_bank(w, VK_ESCAPE, 0);
    command(w, TYPE_NUMBER);
    edit_bank(w, VK_SUBTRACT, 0);
    if (strcmp(entry_sign(), "-"))
        errors++;
    edit_bank(w, VK_LEFT, 0);
    edit_bank(w, VK_TAB, 0);
    edit_bank(w, VK_NUMPAD5, 0);
    edit_bank(w, VK_LEFT, 0);
    edit_bank(w, VK_DELETE, 0);
    for (i = 1; i < 11; i++)
        edit_bank(w, VK_RIGHT, 0);
    edit_bank(w, VK_NUMPAD3, 0);
    edit_bank(w, VK_RETURN, 0);
    if (ural1_print(&run.cpu).value != ((UINT64_C(1) << 35) | 3))
        errors++;
    run.cpu.device = URAL1_PUNCH;
    command(w, TYPE_COMMAND);
    if (draft.width)
        errors++;
    run.cpu.device = 0;
    run.cpu.stop = 0;
    command(w, TYPE_NUMBER);
    if (draft.width)
        errors++;
    fresh();
    project(0);
    command(w, ACTUAL);
    UpdateWindow(w);
    center.x = page[0] / 2 + 23;
    center.y = page[1] / 2 + 15;
    x = offset[0] + center.x;
    y = offset[1] + center.y;
    wheel_zoom(w, 60, center);
    if (zoom != 100)
        errors++;
    wheel_zoom(w, 60, center);
    if (zoom != 125 || abs(4 * (offset[0] + center.x) - 5 * x) > 5 ||
        abs(4 * (offset[1] + center.y) - 5 * y) > 5)
        errors++;
    wheel_zoom(w, -120, center);
    if (zoom != 100)
        errors++;
    command(w, FIT);
    UpdateWindow(w);
}
static void paper_selection(HWND w)
{
    struct ural1_event ev = {0};
    HWND paper, box, follow;
    int i, first;
    DWORD range;
    ev.output = URAL1_PRINT;
    ev.perforate = 1;
    for (i = 0; i < 256; i++)
        if (!print_event(&ev))
            errors++;
    print_view(1);
    paper = FindWindow("PrinterView", NULL);
    box = GetDlgItem(paper, 1);
    follow = FindWindowEx(paper, NULL, "BUTTON", "Follow output");
    if (!box || !follow) {
        errors++;
        return;
    }
    SendMessage(box, EM_SETSEL, 24, 42);
    SendMessage(box, EM_SCROLLCARET, 0, 0);
    first = SendMessage(box, EM_GETFIRSTVISIBLELINE, 0, 0);
    print_event(&ev);
    print_view(0);
    range = SendMessage(box, EM_GETSEL, 0, 0);
    if (LOWORD(range) != 24 || HIWORD(range) != 42 || SendMessage(follow, BM_GETCHECK, 0, 0) ||
        first != SendMessage(box, EM_GETFIRSTVISIBLELINE, 0, 0))
        errors++;
    SendMessage(follow, BM_CLICK, 0, 0);
    if (!SendMessage(follow, BM_GETCHECK, 0, 0) || SendMessage(box, EM_GETLINECOUNT, 0, 0) != 2)
        errors++;
    ShowWindow(paper, SW_HIDE);
    for (i = 257; i < 819; i++) {
        ev.value = i == 512 ? 07654321 : 0;
        if (!print_event(&ev))
            errors++;
    }
    if (paper_unread() != 562)
        errors++;
    print_view(1);
    if (paper_unread() || paper_jump(0) || paper_jump(5) || !paper_jump(1))
        errors++;
    paper_find("7654321", 0);
    feed_tick(0);
    ev.value = 01234;
    print_event(&ev);
    print_view(0);
    for (i = 0; i < 6; i++)
        feed_tick(0);
    range = SendMessage(box, EM_GETSEL, 0, 0);
    if (LOWORD(range) != 9 || HIWORD(range) != 16 || SendMessage(follow, BM_GETCHECK, 0, 0))
        errors++;
    paper_find("[p]", 1);
    feed_tick(0);
    range = SendMessage(box, EM_GETSEL, 0, 0);
    if (LOWORD(range) != 0 || HIWORD(range) != 3)
        errors++;
    paper_find("absent", 0);
    for (i = 0; i < 6; i++)
        feed_tick(0);
    if (range != (DWORD)SendMessage(box, EM_GETSEL, 0, 0))
        errors++;
    paper_find("1234", 1);
    for (i = 0; i < 6; i++)
        feed_tick(0);
    range = SendMessage(box, EM_GETSEL, 0, 0);
    if (LOWORD(range) != 51 * 18 + 12 || HIWORD(range) != 51 * 18 + 16)
        errors++;
    paper_find("7654321", 0);
    for (i = 0; i < 6; i++)
        feed_tick(0);
    range = SendMessage(box, EM_GETSEL, 0, 0);
    if (LOWORD(range) != 9 || HIWORD(range) != 16)
        errors++;
    ShowWindow(paper, SW_HIDE);
    SetFocus(w);
}
static void workspace_test(HWND w)
{
    RECT initial, desk, tools, paper, area;
    HWND printer = FindWindow("PrinterView", NULL), drives, debug;
    unsigned pc = run.cpu.pc;
    GetWindowRect(w, &initial);
    SystemParametersInfo(SPI_GETWORKAREA, 0, &area, 0);
    command(w, WS_OPERATOR);
    if (area.right - area.left < 1024 || area.bottom - area.top < 640) {
        if (workspace)
            errors++;
        return;
    }
    UpdateWindow(w);
    if (!detail_height || detail_height < 140)
        errors++;
    {
        int size = extent[0];
        pinned = INITIAL;
        command(w, INSTRUMENT);
        if (detail_height || extent[0] != size)
            errors++;
        command(w, INSTRUMENT);
        UpdateWindow(w);
        if (detail_item != INITIAL || extent[0] != size)
            errors++;
        {
            unsigned renders = detail_renders;
            InvalidateRect(w, NULL, FALSE);
            UpdateWindow(w);
            if (detail_renders != renders)
                errors++;
            pinned = WATCH;
            InvalidateRect(w, NULL, FALSE);
            UpdateWindow(w);
            if (detail_renders != renders + 1)
                errors++;
        }
        command(w, ACTUAL);
        if (detail_height)
            errors++;
        command(w, FIT);
        pinned = -1;
    }
    drives = FindWindow("TapeView", NULL);
    GetWindowRect(w, &desk);
    GetWindowRect(drives, &tools);
    GetWindowRect(printer, &paper);
    if (workspace != OPERATOR_DESK || !IsWindowVisible(drives) || !IsWindowVisible(printer) ||
        desk.right != tools.left || tools.bottom != paper.top || paper.left != desk.right ||
        paper.bottom != desk.bottom)
        errors++;
    /* At compact widths the record lamp must end before the right roller. */
    {
        HDC screen;
        int right;
        enum ural1_device device = run.cpu.device;
        run.cpu.device = URAL1_RECORD;
        drives_view(0);
        UpdateWindow(drives);
        GetClientRect(drives, &area);
        right = area.right & ~1;
        screen = GetDC(drives);
        if (GetPixel(screen, right - 119, 210) != RGB(0, 0, 0) ||
            GetPixel(screen, right - 74, 210) != RGB(255, 255, 255))
            errors++;
        ReleaseDC(drives, screen);
        run.cpu.device = device;
        MoveWindow(drives, 10, 10, 612, 520, TRUE);
        UpdateWindow(drives);
        screen = GetDC(drives);
        /* Both rims of the expanded band must extend beyond the old 40 px strip. */
        if (GetPixel(screen, 22, 105 - 30) != RGB(0, 0, 0) ||
            GetPixel(screen, 22, 105 + 30) != RGB(0, 0, 0))
            errors++;
        ReleaseDC(drives, screen);
    }
    command(w, WS_RESEARCH);
    debug = FindWindow("UralInspector", NULL);
    GetWindowRect(debug, &tools);
    GetWindowRect(w, &desk);
    if (!IsWindowVisible(debug) || IsWindowVisible(printer) || IsWindowVisible(drives) ||
        desk.right != tools.left || desk.bottom != tools.bottom)
        errors++;
    {
        HWND grid = FindWindowEx(debug, NULL, "LISTBOX", NULL);
        RECT pending;
        if (!grid)
            errors++;
        else {
            UpdateWindow(grid);
            debugger(0);
            if (GetUpdateRect(grid, &pending, FALSE))
                errors++;
            run.cpu.drum[run.cpu.pc] ^= 1;
            debugger(0);
            if (!GetUpdateRect(grid, &pending, FALSE))
                errors++;
            run.cpu.drum[run.cpu.pc] ^= 1;
            InvalidateRect(grid, NULL, FALSE);
        }
    }
    ShowWindow(debug, SW_HIDE);
    command(w, WS_REARRANGE);
    if (!IsWindowVisible(debug))
        errors++;
    command(w, WS_CONSOLE);
    GetWindowRect(w, &desk);
    if (memcmp(&desk, &initial, sizeof desk) || workspace || run.cpu.pc != pc ||
        IsWindowVisible(debug) || IsWindowVisible(printer))
        errors++;
}
static void exercise(HWND window)
{
    FILE *log;
    int i;
    exercising = 1;
    fixtures(window);
    operator_tools(window);
    manual_entry(window);
    paper_selection(window);
    workspace_test(window);
    if (group_focus(-1, 0) != DIGIT || group_focus(-1, 1) != WATCH || group_focus(47, 0) != 48 ||
        group_focus(48, 1) != DIGIT || group_focus(WATCH_RESET, 0) != DIGIT)
        errors++;
    warning("Test fault");
    SendMessage(window, WM_MOUSEMOVE, 0, MAKELPARAM(2, 2));
    if (!run.alert[0])
        errors++;
    SendMessage(window, WM_KEYDOWN, VK_ESCAPE, 0);
    if (run.alert[0])
        errors++;

    for (view_id = 0; view_id < WORKS; view_id++) {
        char path[128];
        if (!catalog[view_id].bundle)
            continue;
        sprintf(path, "build/export-%s.txt", catalog[view_id].id);
        if (!save_file(window, path, export_listing))
            errors++;
    }
    for (i = 0; i < WORKS; i++) {
        if (!matches(&catalog[i], catalog[i].id) || matches(&catalog[i], "missing9999"))
            errors++;
        if (!strcmp(catalog[i].id, "square")) {
            char text[24000], needle[8];
            int pos;
            if (!matches(&catalog[i], "  SQU are "))
                errors++;
            open_listing(i);
            pos = listing_text(0, text);
            memcpy(needle, text + pos, 4);
            needle[4] = 0;
            linked = 1;
            source_jump(line_count);
            if (linked || shown_page != pages - 1)
                errors++;
            if (!source_find(needle, 0) || shown_page != 0 || !source_find(needle, 1))
                errors++;
            source_jump(1);
            if (shown_page != 0 || LOWORD(SendMessage(editor, EM_GETSEL, 0, 0)) != pos)
                errors++;
            ShowWindow(reader, SW_HIDE);
        }
    }
    ShowWindow(window, SW_RESTORE);
    for (i = 0; i < 32; i++) {
        if (!(i % 8)) {
            ShowWindow(window, SW_MINIMIZE);
            ShowWindow(window, SW_RESTORE);
        }
        SetWindowPos(window, NULL, 0, 0, 640 + i * 9, 440 + i * 7, SWP_NOZORDER);
        SendMessage(window, WM_KEYDOWN, (i & 1) ? '0' : '1', 0);
        SendMessage(window, WM_KEYDOWN, VK_F8, 0);
        UpdateWindow(window);
        if (owned != 2)
            errors++;
        cycles++;
    }
    DestroyWindow(window);
    log = fopen("build/resources.txt", "wb");
    if (log) {
        fprintf(log, "%d cycles, %d outstanding, %d errors\n", cycles, owned, errors);
        fclose(log);
    }
}
