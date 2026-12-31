#include "../src/session.h"
HWND desk_window;
#define REQUIRE(c)                                                                                 \
    do {                                                                                           \
        if (!(c)) {                                                                                \
            printf("line %u: %s\n", (unsigned)__LINE__, #c);                                       \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)
static struct ural1 *const m = &run.cpu;
static DWORD now = 0xfffffe00UL;
static void press(int id) { action(id, now); }
static void tick(void)
{
    now += 50;
    advance(now);
    project(now);
}
static void finish(void)
{
    unsigned i;
    for (i = 0; i < 6000 && !m->stop; i++)
        tick();
    REQUIRE(m->stop == URAL1_HALT);
}
static void example(int i)
{
    REQUIRE(tape_command(PROGRAM + i));
    press(INITIAL);
}
static void manual(void)
{
    unsigned i, j;
    char text[200];
    for (i = 0; i < CONTROLS; i++)
        control_hint(i, text);
    for (i = 0; i < LAMPS; i++) {
        lamp_hint(i, text);
        REQUIRE(*text);
    }
    for (i = 0; i < 18; i++)
        for (j = 0; j < 8; j++) {
            press(8 * i + j);
            REQUIRE(run.panel.key[8 * i + j] && !run.panel.key[8 * i + (j + 7) % 8]);
        }
    press(CLEAR_LEFT);
    press(CLEAR_RIGHT);
    for (i = 0; i <= SIGN_MINUS; i++)
        REQUIRE(!run.panel.key[i]);
    press(2);
    press(8 + 2);
    press(16 + 1);
    press(24 + 3);
    press(32 + 4);
    press(40 + 5);
    press(ENTER_LEFT);
    REQUIRE(m->command == 0221345);
    press(STEP);
    REQUIRE(m->pc == 01345);
    lamp_hint(PC, text);
    REQUIRE(strstr(text, "bit 1 = 1") && strstr(text, "1345 octal"));
    press(17 * 8 + 3);
    press(SIGN_MINUS);
    press(ENTER_RIGHT);
    REQUIRE(ural1_print(m).value == ((UINT64_C(1) << 35) | 3));
    press(SIGN_PLUS);
    press(ENTER_RIGHT);
    REQUIRE(m->s == 3);
    press(CLEAR_RIGHT);
    press(SKIP);
    REQUIRE(!m->command);
    press(TRANSFER + 6);
    REQUIRE(m->keys == 64);
    press(ADDRESS);
    press(ADDRESS_ENABLE);
    press(RESET);
    press(SKIP);
    press(RUN);
    tick();
    REQUIRE(m->stop == URAL1_ADDRESS && m->pc == 1);
    press(ADDRESS_ENABLE);
    press(REPEAT_KEY);
    press(HOLD);
    press(STEP);
    REQUIRE(m->pc == 1 && m->repeat && m->hold_command);
    press(STOP_PHI);
    REQUIRE(m->response == URAL1_STOP);
    press(BLOCK_PHI);
    REQUIRE(m->response == URAL1_BLOCK);
    press(BLOCK_PHI);
    REQUIRE(m->response == URAL1_STOP);
    m->phi = m->phi_latch = 1;
    press(CLEAR_PHI);
    REQUIRE(m->phi && !m->phi_latch);
    press(PRINT_I);
    press(PRINT_II);
    REQUIRE(m->print_mode == 2 && !run.panel.key[PRINT_I]);
    press(PRINT_II);
    REQUIRE(!m->print_mode);
    m->drum[0] = 7;
    press(ERASE_LEFT);
    press(ERASE_RIGHT);
    now += 900;
    advance(now);
    REQUIRE(m->drum[0] == 7);
    press(ERASE_LEFT);
    now += 200;
    advance(now);
    REQUIRE(m->drum[0] == 7);
    press(ERASE_LEFT);
    now += 1000;
    advance(now);
    REQUIRE(!m->drum[0]);
    press(POWER_OFF);
    REQUIRE(!available(RUN));
    control_hint(RUN, text);
    REQUIRE(strstr(text, "Restore power"));
    project(now);
    REQUIRE(run.panel.disabled[RUN] && !run.panel.disabled[POWER]);
    press(0);
    REQUIRE(!run.panel.key[0]);
    press(POWER);
    press(POWER + 2);
    press(POWER + 4);
    REQUIRE(run.power == 2);
    now += 149999;
    advance(now);
    REQUIRE(run.power == 2);
    press(POWER + 3);
    now += 20;
    advance(now);
    REQUIRE(run.power == 1);
    press(POWER + 2);
    now += 150000;
    advance(now);
    REQUIRE(run.power == 3);
    press(POWER + 4);
    project(now);
    REQUIRE(run.power == 4 && run.panel.volts == 220);
    press(POWER + 5);
    REQUIRE(run.power == 3);
    press(POWER + 4);
    REQUIRE(run.power == 4);
    press(WATCH);
    now += 2100;
    press(WATCH);
    project(now);
    REQUIRE(run.panel.watch == 2);
    press(WATCH_RESET);
}
static void decks(void)
{
    int speed;
    for (speed = 0; speed < 3; speed++) {
        run.speed = (enum Speed)speed;
        now = 0xffffff00UL;
        example(0);
        press(STOP_KEY);
        REQUIRE(m->stop == URAL1_PAUSED);
        REQUIRE(!mount_text(0, "busy", programs[1]));
        press(RUN);
        finish();
        REQUIRE(m->pc == 0016 && m->elapsed == UINT64_C(19820000000));
        REQUIRE(m->print_count == 1);
        example(1);
        finish();
        REQUIRE(m->pc == 0021);
        press(STEP);
        REQUIRE(m->s == 1);
        press(STEP);
        REQUIRE(m->s == 3);
        press(RUN);
        finish();
        REQUIRE(m->pc == 0026 && m->elapsed == 2520000000UL);
        press(INSPECT + 11);
        press(INSPECT + 7);
        press(INSPECT + 2);
        project(now);
        REQUIRE(ural1_control(m) == 3 && run.panel.lamp[CONTROL] && run.panel.lamp[CONTROL + 1]);
        example(2);
        finish();
        press(RUN);
        finish();
        REQUIRE(m->pc == 0032 && m->s == 017 && m->elapsed == 2800000000UL);
    }
    example(3);
    tick();
    REQUIRE(!m->stop);
    press(STOP_KEY);
    press(RESET);
    press(TAPE_STOP);
    press(INITIAL);
    REQUIRE(m->stop == URAL1_INTERLOCK);
    press(TAPE_STOP);
    press(RUN);
    press(STEP);
    REQUIRE(!m->stop);
    press(STOP_KEY);
    press(RESET);
}
static int fail_write(FILE *out)
{
    fputs("partial", out);
    return 0;
}
static void CALLBACK dismiss(HWND w, UINT msg, UINT id, DWORD ms)
{
    HWND dialog = FindWindow("#32770", "Ural-1");
    (void)w;
    (void)msg;
    (void)ms;
    if (dialog) {
        KillTimer(NULL, id);
        PostMessage(dialog, WM_CLOSE, 0, 0);
    }
}
static void tapes(void)
{
    char b[500];
    FILE *f;
    unsigned n;
    struct ural1_zone *old = m->punched.zones;
    REQUIRE(!mount_text(0, "bad", "822\n") && m->punched.zones == old);
    REQUIRE(!mount_text(1, "bad", "zone 0011\n000000\nzone 0011\n000000\n"));
    REQUIRE(!tape_enabled(SAVE_M) && !tape_enabled(PROTECT_M));
    REQUIRE(tape_command(NEW_M));
    REQUIRE(tape_enabled(PROTECT_M) && !tape_enabled(SAVE_M));
    example(4);
    finish();
    REQUIRE(run.changed && m->pc == 0033 && m->magnetic.count == 1 &&
            m->magnetic.zones[0].number == 011);
    REQUIRE(tape_enabled(SAVE_M));
    REQUIRE(save_file(NULL, "build/test.umt", save_zones));
    f = fopen("build/test.umt", "rb");
    REQUIRE(f != NULL);
    n = fread(b, 1, sizeof b - 1, f);
    b[n] = 0;
    fclose(f);
    REQUIRE(!strcmp(b, "zone 0011\r\n133000000000\r\n160000000000\r\n"));
    REQUIRE(SetTimer(NULL, 0, 50, dismiss));
    REQUIRE(!tape_command(EJECT_M) && run.changed && m->magnetic.count == 1);
    strcpy(run.name[1], "build/test.umt");
    REQUIRE(tape_command(SAVE_M) && !run.changed);
    REQUIRE(SetTimer(NULL, 0, 50, dismiss));
    REQUIRE(!save_file(NULL, "build/test.umt", fail_write));
    f = fopen("build/test.umt", "rb");
    REQUIRE(f != NULL);
    REQUIRE(fread(b, 1, sizeof b - 1, f) == n &&
            !memcmp(b, "zone 0011\r\n133000000000\r\n160000000000\r\n", n));
    fclose(f);
    REQUIRE(tape_command(EJECT_M));
    REQUIRE(mount_text(1, "saved", b) == 1 && !m->magnetic.writable);
    example(5);
    finish();
    REQUIRE(m->pc == 0030 && m->elapsed == 2140000000UL);
    example(4);
    tick();
    REQUIRE(m->stop == URAL1_PROTECTED && !run.changed);
    press(RESET);
    REQUIRE(tape_command(PROTECT_M));
    example(4);
    press(STOP_KEY);
    for (n = 0; n < 100 && !(m->device == URAL1_RECORD && m->progress); n++)
        press(TACT);
    REQUIRE(n < 100);
    press(RESET);
    REQUIRE(!run.changed && m->magnetic.zones[0].halves[0] == 0133000);
    REQUIRE(tape_command(EJECT_M));
    example(5);
    tick();
    REQUIRE(m->stop == URAL1_MEDIA_ERROR);
    press(RESET);
    REQUIRE(mount_text(1, "mixed", "zone 0011\n000001000002\n000003\n000004\n") == 1);
    REQUIRE(save_file(NULL, "build/mixed.umt", save_zones));
    f = fopen("build/mixed.umt", "rb");
    REQUIRE(f != NULL);
    n = fread(b, 1, sizeof b - 1, f);
    b[n] = 0;
    fclose(f);
    REQUIRE(mount_text(1, "mixed", b) == 1 && m->magnetic.zones[0].cells == 3 &&
            m->magnetic.zones[0].count == 4);
}
static void printer(void)
{
    struct ural1_event e = {0};
    int i, lines = 0, markers = 0;
    FILE *f;
    char buf[80];
    static const char *job[] = {"320000000000\r\n", "\r\n", "000000000003\r\n", "000000000017\r\n"};
    /* Check program print I/II separately from the numbered examples. */
    e.listing = 1;
    e.address = 0123;
    e.instruction = 0221345;
    REQUIRE(print_event(&e));
    e.result = 1;
    e.accumulator = 3;
    REQUIRE(print_event(&e));
    e.listing = e.result = 0;
    e.output = URAL1_PRINT;
    e.perforate = 1;
    e.decimal = 1;
    e.value = 1;
    for (i = 0; i < 800; i++)
        REQUIRE(print_event(&e));
    REQUIRE(save_file(NULL, "build/test.txt", save_text));
    f = fopen("build/test.txt", "rb");
    REQUIRE(f != NULL);
    while (fgets(buf, sizeof buf, f)) {
        if (lines < 12)
            REQUIRE(!strcmp(buf, job[lines % 4]));
        else if (lines < 16)
            REQUIRE(!strcmp(buf, job[lines % 2]));
        else if (lines < 18)
            REQUIRE(!strcmp(buf, "0123  221345\r\n"));
        else if (lines == 18)
            REQUIRE(!strcmp(buf, job[2]));
        lines++;
        if (!strcmp(buf, "[P] +0.000000002\r\n"))
            markers++;
    }
    fclose(f);
    REQUIRE(lines == 819 && markers == 800);
}
static void lamp_timing(void)
{
    fresh();
    run.speed = REAL_TIME;
    m->stop = URAL1_RUNNING;
    run.exposure.total = 4;
    run.exposure.s[0] = 1;
    run.exposure.s[1] = 2;
    run.flash = 3;
    run.flash_start = now;
    project(now);
    REQUIRE(run.panel.lamp[SUM] == 64 && run.panel.lamp[SUM + 1] == 128 && !run.exposure.total);
    project(now + 159);
    REQUIRE(run.panel.lamp[SUM] == 64 && run.panel.lamp[MODES + 3] == 255);
    run.speed = SLOW;
    run.exposure.total = 4;
    run.exposure.s[0] = 1;
    project(now + 160);
    REQUIRE(!run.panel.lamp[SUM] && !run.panel.lamp[MODES + 3]);
    run.speed = REAL_TIME;
    m->stop = URAL1_HALT;
    m->s = 2;
    run.exposure.total = 4;
    run.exposure.s[0] = 2;
    project(now + 200);
    REQUIRE(!run.panel.lamp[SUM] && run.panel.lamp[SUM + 1] == 255);
    fresh();
}
int main(void)
{
    fresh();
    lamp_timing();
    manual();
    decks();
    tapes();
    printer();
    tools_close();
    puts("Operator, clocks, tape drives and printer passed.");
    return 0;
}
