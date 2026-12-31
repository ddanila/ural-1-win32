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

static void exercise(HWND window)
{
    FILE *log;
    int i;
    exercising = 1;
    fixtures(window);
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
