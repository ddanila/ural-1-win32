/* Included in the instrumented build, with access to the actual hit tests.
   Virtual time and the fixed clock are confined to this executable. */
#define FW 1004
#define FH 602
static HDC surface;
static unsigned char *pixels;
static unsigned char copy[FW * FH * 4];

static void check_centers(RECT *areas, int count)
{
    int i;
    for (i = 0; i < count; i++) {
        RECT r = areas[i];
        LPARAM point = MAKELPARAM((r.left + r.right) / 2, (r.top + r.bottom) / 2);
        if (IsRectEmpty(&r) || locate(point, areas, count) != i)
            errors++;
    }
}
static void snapshot(const char *state)
{
    char path[80];
    FILE *file;
    ConsoleState sample = run.panel;
    sample.hour = 10;
    sample.minute = 8;
    sample.second = 34;
    sample.watch = 12;
    draw_console(surface, FW, 0, 0, &sample);
    GdiFlush();
    sprintf(path, "build/fixture-%s.bgrx", state);
    file = fopen(path, "wb");
    if (!file || fwrite(pixels, sizeof copy, 1, file) != 1)
        errors++;
    if (file)
        fclose(file);
}
static void fixtures(HWND window)
{
    BITMAPINFO spec;
    HBITMAP bitmap;
    HGDIOBJ old;
    HDC screen = GetDC(window);
    int i;
    ConsoleState before, after;
    memset(&spec, 0, sizeof spec);
    spec.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    spec.bmiHeader.biWidth = FW;
    spec.bmiHeader.biHeight = -FH;
    spec.bmiHeader.biPlanes = 1;
    spec.bmiHeader.biBitCount = 32;
    surface = CreateCompatibleDC(screen);
    bitmap = (HBITMAP)acquire(
        CreateDIBSection(screen, &spec, DIB_RGB_COLORS, (void **)&pixels, NULL, 0));
    ReleaseDC(window, screen);
    if (!bitmap || !surface) {
        errors++;
        return;
    }
    old = SelectObject(surface, bitmap);
    page[1] = 5000;
    for (i = 25; i <= 400; i += 25) {
        draw_console(surface, WIDTH * i / 100, -100, -50, &run.panel);
        check_centers(hits, CONTROLS);
        check_centers(lenses, LAMPS);
    }
    draw_console(surface, FW, 0, 0, &run.panel);
    check_centers(hits, CONTROLS);
    check_centers(lenses, LAMPS);
    action(POWER_OFF, 0);
    project(0);
    snapshot("off");
    action(RESTORE_POWER, 0);
    project(0);
    snapshot("ready");
    before = run.panel;
    after = before;
    after.second = (before.second + 1) % 60;
    for (i = 0; i < LAMPS; i++)
        after.lamp[i] = (BYTE)(255 - i);
    draw_console(surface, FW, 0, 0, &before);
    instruments(surface, FW, 0, 0, &after, &before);
    GdiFlush();
    memcpy(copy, pixels, sizeof copy);
    draw_console(surface, FW, 0, 0, &after);
    GdiFlush();
    if (memcmp(copy, pixels, sizeof copy))
        errors++;
    action(2, 0);
    action(10, 0);
    action(17, 0);
    action(27, 0);
    action(36, 0);
    action(45, 0);
    action(ENTER_LEFT, 0);
    project(0);
    snapshot("entry");
    fresh();
    action(TAPE_STOP, 0);
    action(INITIAL, 0);
    project(0);
    snapshot("interlock");
    fresh();
    action(INITIAL, 0);
    for (i = 0; i < 1400 && !run.cpu.stop; i++) {
        struct ural1_event event = ural1_tact_lamps(&run.cpu, NULL, &run.exposure);
        if (i == 199) {
            project(0);
            snapshot("running");
        }
        if (event.output == URAL1_PRINT) {
            run.flash = 2;
            run.flash_start = 0;
            project(0);
            snapshot("print");
        }
    }
    project(200);
    snapshot("halt");
    if (run.cpu.stop != URAL1_HALT || run.cpu.pc != 0016)
        errors++;
    fresh();
    SelectObject(surface, old);
    DeleteObject(bitmap);
    DeleteDC(surface);
    release();
    layout(window);
    project(0);
    UpdateWindow(window);
    {
        RECT r = hits[7];
        LPARAM point = MAKELPARAM((r.left + r.right) / 2, (r.top + r.bottom) / 2);
        SendMessage(window, WM_LBUTTONDOWN, MK_LBUTTON, point);
        if (shown.pressed != 7 || run.panel.key[7])
            errors++;
        SendMessage(window, WM_LBUTTONUP, 0, MAKELPARAM(1, 1));
        if (run.panel.key[7])
            errors++;
        SendMessage(window, WM_LBUTTONDOWN, MK_LBUTTON, point);
        SendMessage(window, WM_LBUTTONUP, 0, point);
        if (!run.panel.key[7])
            errors++;
        command(window, POWER_OFF);
        SendMessage(window, WM_LBUTTONDOWN, MK_LBUTTON, point);
        if (pressed != -1)
            errors++;
        command(window, RESTORE_POWER);
        action(CLEAR_LEFT, 0);
    }
}
