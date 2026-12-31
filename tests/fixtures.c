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
    bounds = fopen("build/captions.txt", "w");
    if (!bounds)
        errors++;
    {
        static const int sizes[] = {450,  585,  620,  740,  780,  840,  900,  974,  1004, 1100,
                                    1200, 1260, 1400, 1500, 1600, 1800, 2250, 2700, 3600, 7200};
        for (i = 0; i < (int)LENGTH(sizes); i++) {
            draw_console(surface, sizes[i], 0, 0, &run.panel);
            check_centers(hits, CONTROLS);
            check_centers(lenses, LAMPS);
        }
    }
    if (bounds)
        fclose(bounds);
    bounds = NULL;
    {
        static const int items[] = {DIGIT,
                                    SIGN_MINUS,
                                    POWER,
                                    DRUM_LOCK,
                                    MAG_STOP,
                                    INITIAL,
                                    RUN,
                                    REPEAT_KEY,
                                    ADDRESS,
                                    BLOCK_PHI,
                                    PRINT_SUM,
                                    TRANSFER,
                                    INSPECT,
                                    DIAL1,
                                    WATCH,
                                    CONTROLS + SUM,
                                    CONTROLS + OP,
                                    CONTROLS + PC,
                                    CONTROLS + COMMAND,
                                    CONTROLS + PHI,
                                    CONTROLS + MODES};
        RECT strip = {0, 0, 580, 200};
        for (i = 0; i < (int)LENGTH(items); i++) {
            char name[64];
            FILE *file;
            instrument_detail(surface, strip, &run.panel, items[i], 0);
            GdiFlush();
            sprintf(name, "build/group-%02d.bgrx", i);
            file = fopen(name, "wb");
            if (!file || fwrite(pixels, FW * 4, 200, file) != 200)
                errors++;
            if (file)
                fclose(file);
        }
    }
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
    action(POWER, 0);
    action(POWER + 2, 0);
    project(0);
    snapshot("warm");
    action(RESTORE_POWER, 0);
    project(0);
    snapshot("ready");
    {
        static const BYTE steps[] = {0, 20, 80, 150, 255};
        ConsoleState saved = run.panel;
        run.panel.pressed = 7;
        snapshot("digit");
        run.panel.pressed = ADDRESS_ENABLE;
        snapshot("lever");
        run.panel.pressed = DIAL1;
        snapshot("selector");
        run.panel.pressed = INITIAL;
        run.panel.key[ERASE_LEFT] = run.panel.key[ERASE_RIGHT] = 1;
        run.panel.key[ADDRESS_ENABLE] = run.panel.key[MAG_LOCK] = 1;
        snapshot("controls");
        for (i = 0; i < 12; i++) {
            char name[16];
            run.panel.selector[0] = i;
            run.panel.selector[1] = 11 - i;
            run.panel.volts = i * 27;
            sprintf(name, "dial%d", i);
            snapshot(name);
        }
        for (i = 0; i < LAMPS; i++)
            run.panel.lamp[i] = steps[i % 5];
        snapshot("levels");
        run.panel = saved;
    }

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
