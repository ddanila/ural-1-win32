#include "../src/library.h"
HWND desk_window;
#define REQUIRE(c)                                                                                 \
    do {                                                                                           \
        if (!(c)) {                                                                                \
            printf("line %u: %s\n", (unsigned)__LINE__, #c);                                       \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)
static DWORD now;
static struct ural1 *const m = &run.cpu;
static void complete(void)
{
    unsigned i;
    for (i = 0; i < 5000 && !m->stop; i++) {
        now += 50;
        advance(now);
        project(now);
    }
    REQUIRE(m->stop);
}
static void before_end(int id, int translation)
{
    const Bundle *b = catalog[id].bundle;
    unsigned i, limit = translation ? b->translation : b->tacts;
    REQUIRE(begin_example(id, now));
    action(STOP_KEY, now);
    for (i = 1; i < limit; i++)
        action(TACT, now);
    REQUIRE(example.tacts == limit - 1 && example.outcome == ACTIVE);
}
static void failures(void)
{
    before_end(0, 0);
    m->drum[01777] ^= 1;
    action(TACT, now);
    REQUIRE(example.outcome == MISMATCH && strstr(example.detail, "1777"));
    before_end(0, 0);
    m->drum[m->command & 03777] ^= 1;
    action(TACT, now);
    REQUIRE(example.outcome == MISMATCH && strstr(example.detail, "Accumulator"));
    REQUIRE(begin_example(0, now));
    example.remaining = "000000000001\n";
    complete();
    REQUIRE(example.outcome == MISMATCH && strstr(example.detail, "line 1"));
    before_end(5, 1);
    m->magnetic.zones[0].halves[0] ^= 1;
    action(TACT, now);
    REQUIRE(example.outcome == MISMATCH && strstr(example.detail, "Recording"));
    REQUIRE(begin_example(0, now));
    example.tacts = 50000;
    complete();
    REQUIRE(example.outcome == FAILED);
    end_example(now);
}
static void saved_session(void)
{
    struct ural1_event e = {0};
    FILE *f;
    char buf[64];
    int i;
    static Session prior;
    REQUIRE(tape_command(PROGRAM + 1));
    REQUIRE(mount_text(1, "unsaved.umt", "zone 0011\n123456\n"));
    m->magnetic.writable = run.changed = 1;
    m->drum[01777] = 07777;
    run.speed = SLOW;
    action(2, now);
    action(WATCH, now);
    e.output = URAL1_PRINT;
    for (i = 0; i < 300; i++) {
        e.value = i;
        REQUIRE(print_event(&e));
    }
    prior = run;
    for (i = 0; i < 24; i++) {
        REQUIRE(begin_example(i % 16, now));
        REQUIRE(!tape_command(EJECT_M) && !available(POWER_OFF) && !available(RESET));
        action(STOP_KEY, now);
        REQUIRE(m->stop == URAL1_PAUSED);
        action(TACT, now);
        REQUIRE(example.tacts == 1);
        if (i % 3 == 0) {
            cancel_example();
            REQUIRE(example.outcome == INTERRUPTED);
        } else if (i % 3 == 1) {
            action(RUN, now);
            complete();
            REQUIRE(example.outcome == VERIFIED);
        } else {
            example.tacts = 50000;
            action(RUN, now);
            complete();
            REQUIRE(example.outcome == FAILED);
        }
        now += 2000;
        end_example(now);
        REQUIRE(!memcmp(&prior.cpu, m, sizeof *m) && run.changed && run.speed == SLOW &&
                run.panel.key[2]);
        REQUIRE(m->magnetic.zones[0].halves[0] == 0123456 && run.watch_start == now);
    }
    REQUIRE(save_file(NULL, "build/original.txt", save_text));
    f = fopen("build/original.txt", "rb");
    REQUIRE(f);
    for (i = 0; i < 300; i++) {
        REQUIRE(fgets(buf, sizeof buf, f));
        REQUIRE(strtoul(buf, NULL, 8) == (unsigned)i);
    }
    REQUIRE(!fgets(buf, sizeof buf, f));
    fclose(f);
    run.changed = 0;
}
int main(void)
{
    int i, executed = 0, passed = 0;
    fresh();
    for (i = 0; i < WORKS; i++)
        if (catalog[i].bundle) {
            REQUIRE(begin_example(i, now));
            complete();
            printf("%s %u %04o %s\n", catalog[i].id, example.tacts, m->pc, example.detail);
            REQUIRE(example.translated == !!catalog[i].bundle->translator);
            executed++;
            if (example.outcome == VERIFIED)
                passed++;
            end_example(now);
        }
    REQUIRE(passed == 16 && executed == 16);
    for (i = ADD_LESSON; i <= LOOP_LESSON; i++) {
        REQUIRE(begin_example(i, now));
        action(INITIAL, now);
        complete();
        printf("lesson %d %04o %s\n", i, m->pc, example.detail);
        REQUIRE(example.loaded);
        if (i == ADD_LESSON) {
            int k;
            for (k = 0; k < 5; k++)
                action(STEP, now);
            action(INSPECT + 11, now);
            action(INSPECT + 7, now);
            action(INSPECT + 2, now);
            REQUIRE(ural1_control(m) == 3);
        } else {
            int k;
            for (k = 0; k < 7; k++)
                action(STEP, now);
            REQUIRE(m->pc == 0022 && m->drum[0203] == 1 && m->drum[0205] == 1);
            action(RUN, now);
            complete();
        }
        printf("%04o %s\n", m->pc, example.detail);
        REQUIRE(example.outcome == VERIFIED);
        end_example(now);
    }
    failures();
    saved_session();
    puts("Negative checks and 24 session restores passed.");
    tools_close();
    return 0;
}
