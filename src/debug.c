#include "debug.h"

static Debug normal, temporary;
Debug *dbg = &normal;
static struct ural1 *const cpu = &run.cpu;

static Sample sample(void)
{
    Sample s;
    s.s = cpu->s;
    s.r = cpu->r;
    s.f = cpu->f;
    s.flags = cpu->phi + 2 * cpu->omega + 4 * cpu->phi_latch + 8 * cpu->indexing;
    return s;
}
void debug_sync(void)
{
    memcpy(dbg->shadow, cpu->drum, sizeof dbg->shadow);
    memset(dbg->dirty, 0, sizeof dbg->dirty);
    memset(dbg->zones, 0, sizeof dbg->zones);
}
void debug_reset(void)
{
    memset(&dbg->current, 0, sizeof dbg->current);
    dbg->target = dbg->skip = 0;
    *dbg->hit = 0;
    debug_sync();
}
void debug_clear(void) { dbg->count = dbg->total = 0; }
void debug_record(FILE *stream)
{
    if (dbg->record && fclose(dbg->record)) {
        dbg->record_error = 1;
        warning("Could not finish trace recording. Check free space.");
    }
    dbg->record = stream;
    if (stream)
        dbg->record_error = 0;
}
static void release_debug(void)
{
    debug_record(NULL);
    free(dbg->ring);
    memset(dbg, 0, sizeof *dbg);
}
void debug_example(int enter)
{
    if (dbg == &temporary)
        release_debug();
    dbg = enter ? &temporary : &normal;
}
void debug_close(void)
{
    debug_example(0);
    release_debug();
}
void debug_remove(unsigned i)
{
    if (i < dbg->rules.count) {
        --dbg->rules.count;
        memmove(dbg->rules.items + i, dbg->rules.items + i + 1,
                (dbg->rules.count - i) * sizeof(Break));
    }
}
int debug_break(unsigned first, unsigned last, int write)
{
    unsigned i;
    Break *b;
    if (first > last || last >= 2048 || (!write && first != last))
        return 0;
    for (i = 0; i < dbg->rules.count; i++) {
        b = dbg->rules.items + i;
        if (b->first == first && b->last == last && b->write == (unsigned)write) {
            if (!b->enabled)
                b->enabled = 1;
            else
                debug_remove(i);
            return 1;
        }
    }
    if (i == MAX_BREAKS) {
        warning("Breakpoint list full.");
        return 0;
    }
    b = dbg->rules.items + dbg->rules.count++;
    b->first = first;
    b->last = last;
    b->write = write;
    b->enabled = 1;
    return 1;
}
int debug_match(unsigned addr, int write)
{
    unsigned i;
    for (i = 0; i < dbg->rules.count; i++) {
        Break *b = dbg->rules.items + i;
        if (b->enabled && b->write == (unsigned)write && addr >= b->first && addr <= b->last)
            return 1;
    }
    return 0;
}
void decode(char *s, unsigned value)
{
    unsigned op = (value >> 12) & 037, operand = value & 07777;
    sprintf(s, "%s%s %04o", value & 0400000 ? "-" : "", operations[op], operand);
}
int map_line(int which, unsigned pc)
{
    const Mapping *p;
    int match = -1;
    if (which < 0 || which > WORKS || pc >= 2048)
        return -1;
    for (p = maps[which]; p && p->line; p++)
        if (p->addr == pc && p->word == cpu->drum[pc] && (!p->zone || dbg->zones[pc] == p->zone)) {
            if (match != -1)
                return -2;
            match = p->line;
        }
    return match;
}
Entry *history(unsigned n) { return dbg->ring + ((dbg->total - dbg->count + n) % HISTORY); }
static void sample_text(char *s, Sample a)
{
    char acc[16], reg[16];
    octal(acc, a.s, 13);
    octal(reg, a.r, 12);
    sprintf(s, "%s %s %04o %02X", acc, reg, a.f, a.flags);
}
void debug_format(char *line, const Entry *e)
{
    char a[64], b[64], cmd[32], *p;
    sample_text(a, e->before);
    sample_text(b, e->after);
    decode(cmd, e->cmd);
    p = line + sprintf(line, "%8u %04o %06o %-12s %5u %s -> %s  %lu ms +%lu ms", e->seq, e->pc,
                       e->cmd, cmd, e->tacts, a, b, (unsigned long)(e->start / 1000000),
                       (unsigned long)((e->end - e->start) / 1000000));
    if (e->writes)
        p += sprintf(p, " write %04o-%04o", e->first, e->last);
    if (e->device)
        p += sprintf(p, " %s %04o",
                     e->device == 1   ? "punched"
                     : e->device == 2 ? "play"
                                      : "record",
                     e->zone);
    if (e->output)
        p += sprintf(p, " %s", e->output == URAL1_FEED ? "feed" : "print");
    if (e->idle)
        p += sprintf(p, " %s", e->idle == URAL1_IDLE_SKIP ? "skip" : "retry");
    if (e->stop)
        p += sprintf(p, " stop=%u", e->stop);
    if (e->stage)
        strcpy(p, e->stage == 1 ? " translation" : " execution");
}
int dump_trace(FILE *f)
{
    unsigned i;
    char line[384];
    for (i = 0; i < dbg->count; i++) {
        debug_format(line, history(i));
        if (fprintf(f, "%s\r\n", line) < 0)
            return 0;
    }
    return !ferror(f);
}
int dump_drum(FILE *f)
{
    unsigned i;
    fprintf(f, "entry %04o\n", cpu->pc);
    for (i = 0; i < 2048; i++)
        fprintf(f, "%04o %06o\n", i, cpu->drum[i]);
    return !ferror(f);
}
/* Only a fresh instruction can trip an execute breakpoint. The PC may
   already have moved during a modifier, a skipped tact or a transfer. */
void debug_before(int stepping)
{
    Entry *e = &dbg->current;
    int at = (int)cpu->pc + 1;
    *dbg->hit = 0;
    if (!cpu->device && !cpu->phase && !cpu->idle) {
        int target = dbg->target == at;
        if (target)
            dbg->target = 0;
        if (!stepping && dbg->skip != at && (target || debug_match(cpu->pc, 0))) {
            sprintf(dbg->hit, "%s at %04o", target ? "Run to cursor" : "Execute breakpoint",
                    cpu->pc);
            dbg->skip = at;
            ural1_pause(cpu);
            return;
        }
    }
    dbg->skip = 0;
    if (!e->tacts) {
        int busy = cpu->device || cpu->phase || cpu->idle;
        e->before = sample();
        e->start = cpu->elapsed;
        e->pc = busy ? cpu->origin : cpu->pc;
        e->cmd = busy ? cpu->original : cpu->command;
        e->stage = example.translating ? 1 : example.translated ? 2 : 0;
    }
    if (cpu->device) {
        e->device = cpu->device;
        e->zone = cpu->zone;
    }
}
void debug_after(const struct ural1_event *ev)
{
    unsigned i;
    Entry *e = &dbg->current;
    e->tacts++;
    e->end = cpu->elapsed;
    e->after = sample();
    e->stop = cpu->stop;
    if (ev->idle)
        e->idle = ev->idle;
    if (ev->output || ev->listing)
        e->output = ev->output ? ev->output : URAL1_PRINT;
    for (i = 0; i < ev->writes; i++) {
        unsigned a = (ev->first + i) & 03777;
        if (!e->writes++)
            e->first = a;
        e->last = a;
        if (dbg->shadow[a] != cpu->drum[a])
            dbg->dirty[a] = 1;
        dbg->shadow[a] = cpu->drum[a];
        dbg->zones[a] = e->device == URAL1_PLAY ? (BYTE)e->zone : 0;
        if (!*dbg->hit && debug_match(a, 1))
            sprintf(dbg->hit, "Write breakpoint at %04o (instruction %04o)", a, e->pc);
    }
    if (ev->done) {
        if (!dbg->ring && !dbg->memory_error) {
            dbg->ring = calloc(HISTORY, sizeof *e);
            dbg->memory_error = !dbg->ring;
        }
        e->seq = ++dbg->total;
        if (dbg->ring) {
            dbg->ring[(e->seq - 1) % HISTORY] = *e;
            if (dbg->count < HISTORY)
                dbg->count++;
        }
        if (dbg->record) {
            char line[384];
            debug_format(line, e);
            if (fprintf(dbg->record, "%s\r\n", line) < 0 ||
                ((e->seq % 128 == 0 || cpu->stop) && fflush(dbg->record))) {
                debug_record(NULL);
                dbg->record_error = 1;
                warning("Trace recording failed. Check free space.");
            }
        }
        memset(e, 0, sizeof *e);
    }
}
