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
    memcpy(before, hits, sizeof hits);
    memcpy(signals, lenses, sizeof lenses);
    for (i = 0; i < CONTROLS + LAMPS; i += 13)
        illustration(thumb, i, 280, 120, &next, "РЕГИСТР");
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
static void exercise(HWND window)
{
    FILE *log;
    int i;
    exercising = 1;
    fixtures(window);
    operator_tools(window);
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
