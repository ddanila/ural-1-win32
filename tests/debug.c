#include "../src/debug.h"
HWND desk_window;
#define CHECK(c)                                                                                   \
    do {                                                                                           \
        if (!(c)) {                                                                                \
            printf("line %u: %s (%04o %s %u)\n", (unsigned)__LINE__, #c, m->pc, reason(),          \
                   dbg->count);                                                                    \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)
static struct ural1 *const m = &run.cpu;
static DWORD now;
static void key(int id) { action(id, now); }
static void complete(void)
{
    unsigned i;
    run.speed = FAST;
    for (i = 0; i < 5000 && !m->stop; i++)
        advance(now += 50);
    CHECK(m->stop);
}
static void cycle(void)
{
    FILE *f = fopen("build/state.u1s", "w+b");
    static struct ural1 old;
    old = *m;
    CHECK(f && snapshot_write(f));
    rewind(f);
    m->drum[3] ^= 1;
    CHECK(snapshot_load(f, 0) == 1 && run.detached);
    old.punched.zones = m->punched.zones;
    old.magnetic.zones = m->magnetic.zones;
    CHECK(!memcmp(&old, m, sizeof old));
    fseek(f, -1, SEEK_END);
    int last = fgetc(f);
    fseek(f, -1, SEEK_END);
    fputc(last ^ 1, f);
    rewind(f);
    CHECK(!snapshot_load(f, 0) && !memcmp(&old, m, sizeof old));
    fseek(f, -1, SEEK_END);
    fputc(last, f);
    fputc(0, f);
    rewind(f);
    CHECK(!snapshot_load(f, 0) && !memcmp(&old, m, sizeof old));
    fseek(f, 4, SEEK_SET);
    fputc(2, f);
    rewind(f);
    CHECK(!snapshot_load(f, 0) && !memcmp(&old, m, sizeof old));
    fclose(f);
    f = fopen("build/broken.u1s", "w+b");
    CHECK(f && fwrite("U1S", 1, 3, f) == 3);
    rewind(f);
    CHECK(!snapshot_load(f, 0) && !memcmp(&old, m, sizeof old));
    fclose(f);
}
static void addition(void)
{
    CHECK(tape_command(PROGRAM + 1));
    key(INITIAL);
    complete();
    CHECK(m->pc == 0021);
    CHECK(debug_break(0022, 0022, 0) && debug_break(0204, 0205, 1));
    key(RUN);
    complete();
    CHECK(m->pc == 0022 && m->s == 1 && strstr(reason(), "Execute"));
    cycle();
    key(RUN);
    complete();
    CHECK(m->drum[0205] == 3 && strstr(reason(), "Write"));
    cycle();
    CHECK(debug_match(0205, 1));
    key(RUN);
    complete();
    CHECK(m->stop == URAL1_HALT && m->pc == 0026);
    dbg->rules.count = 0;
    CHECK(tape_command(PROGRAM + 2));
    key(INITIAL);
    complete();
    CHECK(debug_break(0022, 0022, 0));
    key(RUN);
    complete();
    CHECK(m->pc == 0022);
    key(RUN);
    complete();
    CHECK(m->pc == 0022 && m->drum[0203] == 1);
    debug_remove(0);
    dbg->target = 0024 + 1;
    key(RUN);
    complete();
    CHECK(m->pc == 0024 && !dbg->target && strstr(reason(), "cursor"));
    key(RUN);
    complete();
    CHECK(m->s == 017);
}
static void transfers(void)
{
    unsigned i;
    CHECK(tape_command(PROGRAM));
    debug_break(2, 2, 1);
    key(INITIAL);
    complete();
    CHECK(m->device && m->progress && dbg->current.tacts);
    cycle();
    debug_remove(0);
    for (i = 0; i < 3000 && !m->phase; i++)
        key(TACT);
    CHECK(m->phase && m->decoder == 007);
    cycle();
    key(RUN);
    complete();
    CHECK(m->stop == URAL1_HALT && m->pc == 0016);
    CHECK(history(0)->tacts == 4);
    CHECK(tape_command(NEW_M) && tape_command(PROGRAM + 4));
    key(INITIAL);
    key(STOP_KEY);
    for (i = 0; i < 3000 && !(m->device == URAL1_RECORD && m->progress); i++)
        key(TACT);
    CHECK(i < 3000);
    cycle();
    key(RUN);
    complete();
    CHECK(run.changed && m->pc == 0033);
    cycle();
    CHECK(tape_command(PROGRAM + 5));
    key(INITIAL);
    complete();
    CHECK(m->pc == 0030);
}
static void jobs(void)
{
    int i, hit, translated, mapped;
    unsigned old = dbg->count;
    for (i = 0; i < 16; i++) {
        CHECK(begin_example(i, now));
        key(STOP_KEY);
        hit = translated = mapped = 0;
        debug_break(2, 2, 1);
        key(RUN);
        complete();
        CHECK(example.outcome == ACTIVE && strstr(reason(), "Write"));
        debug_remove(0);
        while (example.outcome == ACTIVE && example.tacts < 30000) {
            if (!m->device && !m->idle && !m->phase) {
                int line = map_line(example.translating ? WORKS : i, m->pc);
                if (line > 0) {
                    if (example.translating)
                        translated++;
                    else
                        mapped++;
                    if (i == 9) {
                        unsigned zone = dbg->zones[m->pc];
                        dbg->zones[m->pc] = 0;
                        CHECK(zone && map_line(i, m->pc) < 0);
                        dbg->zones[m->pc] = zone;
                    }
                    if (!hit) {
                        debug_break(m->pc, m->pc, 0);
                        key(RUN);
                        complete();
                        CHECK(strstr(reason(), "Execute"));
                        debug_remove(0);
                        hit++;
                    }
                }
            }
            key(TACT);
        }
        printf("%s %d mapped, %d translator\n", catalog[i].id, mapped, translated);
        CHECK(example.outcome == VERIFIED && mapped && (!example.translated || translated));
        end_example(now);
        CHECK(dbg->count == old);
    }
}
static void searches(void);
static void history_test(void)
{
    unsigned i;
    struct ural1_event ev = {0};
    FILE *f;
    char buf[64];
    fresh();
    debug_clear();
    m->repeat = 1;
    m->command = m->drum[0] = 0;
    debug_record(fopen("build/log.txt", "wb"));
    CHECK(dbg->record);
    for (i = 0; i < 4101; i++)
        key(STEP);
    debug_record(NULL);
    CHECK(!dbg->record_error && dbg->count == 4096 && history(0)->seq == 6);
    f = fopen("build/log.txt", "rb");
    CHECK(f);
    debug_record(f);
    key(STEP);
    CHECK(dbg->record_error && !dbg->record && dbg->count == 4096 && history(0)->seq == 7);
    m->repeat = 0;
    f = fopen("build/drum.mem", "wb");
    CHECK(f && dump_drum(f));
    fclose(f);
    searches();
    ev.output = URAL1_PRINT;
    for (i = 0; i < 300; i++) {
        ev.value = i;
        CHECK(print_event(&ev));
    }
    cycle();
    f = fopen("build/paper5.txt", "w+b");
    CHECK(f && save_text(f));
    rewind(f);
    while (fgets(buf, sizeof buf, f)) {
    }
    CHECK(strtoul(buf, NULL, 8) == 299);
    fclose(f);
}
static void searches(void)
{
    Search q = {0};
    Entry *e = history(4);
    e->pc = 0123;
    e->cmd = 0164204;
    e->writes = 2;
    e->first = 03777;
    e->last = 0;
    e->output = URAL1_FEED;
    q.mode = BY_PC;
    strcpy(q.value, "0123");
    CHECK(debug_find(&q, 1, 5, 1) == 4);
    strcpy(q.value, "4000");
    CHECK(valid_debug_search(&q));
    q.mode = BY_EVENT;
    strcpy(q.value, "feed");
    CHECK(debug_find(&q, 1, 3, 0) == 4);
    q.mode = BY_WRITE;
    strcpy(q.value, "0000");
    CHECK(debug_find(&q, 1, 3, 0) == 4);
    q.mode = BY_INSTRUCTION;
    strcpy(q.value, "store 4204");
    CHECK(debug_find(&q, 1, 3, 0) == 4);
    strcpy(q.value, "store 8");
    CHECK(valid_debug_search(&q));
    memset(m->drum, 0, sizeof m->drum);
    m->drum[2] = 0164204;
    m->drum[3] = 0123456;
    q.mode = BY_PAIR;
    strcpy(q.value, "164204123456");
    CHECK(debug_find(&q, 0, 2, 1) == 2);
    strcpy(q.value, "123456000000");
    CHECK(debug_find(&q, 0, 2, 0) == -1);
    q.mode = BY_WORD;
    strcpy(q.value, "164204");
    CHECK(debug_find(&q, 0, 2047, 0) == 2);
    strcpy(q.value, "123");
    CHECK(valid_debug_search(&q));
    q.mode = BY_CHANGED;
    dbg->dirty[4] = 1;
    CHECK(debug_find(&q, 0, 3, 0) == 4);
    document_reset("");
    run.last_ms++;
    CHECK(!document_dirty());
    m->drum[4]++;
    CHECK(document_dirty());
    m->drum[4]--;
    CHECK(!document_dirty());
    dbg->rules.count = 0;
    document_reset("");
    CHECK(debug_break(0, 0, 0) && document_dirty());
    CHECK(debug_break(0, 0, 0) && !document_dirty());
}
int main(void)
{
    unsigned op;
    char cmd[64];
    for (op = 0; op < 32; op++) {
        decode(cmd, 0407777 | (op << 12));
        CHECK(cmd[0] == '-' && strstr(cmd, operations[op]) && strstr(cmd, "7777") &&
              *descriptions[op]);
    }
    decode(cmd, 0164204);
    CHECK(!strcmp(cmd, "STORE 4204"));
    CHECK(!debug_break(2048, 2048, 0) && !debug_break(2, 1, 1));
    fresh();
    addition();
    transfers();
    jobs();
    history_test();
    debug_close();
    tools_close();
    puts("Debugger and session checks passed");
    return 0;
}
