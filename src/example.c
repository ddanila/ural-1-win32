#include "debug.h"

Example example;
static Session saved;
static DWORD entered;
static struct ural1 *const m = &run.cpu;

static void finish(enum Outcome outcome, const char *detail)
{
    example.outcome = outcome;
    lstrcpyn(example.detail, detail, sizeof example.detail);
    ural1_pause(m);
}
void cancel_example(void)
{
    if (example.active && example.outcome == ACTIVE)
        finish(INTERRUPTED, "Canceled. Restart or return to your original console.");
}
static void difference(const char *field, unsigned index)
{
    char text[120];
    sprintf(text, field, index);
    finish(MISMATCH, text);
}
void check_output(const char *line)
{
    const char *next;
    if (!example.active || example.outcome != ACTIVE)
        return;
    ++example.lines;
    next = strchr(example.remaining, '\n');
    if (!next || (size_t)(next - example.remaining) != strlen(line) ||
        memcmp(line, example.remaining, strlen(line)))
        difference("Printer line %u differs.", example.lines);
    else
        example.remaining = next + 1;
}

static int load_deck(const unsigned char *data)
{
    static const char digits[] = "0123456789ABCDEF";
    const unsigned char *p;
    unsigned n = 0, i, j;
    char *text, *at;
    int ok;
    for (p = data; p[0] || p[1]; p += 7)
        n += p[0] + 256 * p[1];
    at = text = malloc(12 * n + 1);
    if (!text)
        return 0;
    for (p = data; p[0] || p[1]; p += 7) {
        for (i = 0; i < (unsigned)(p[0] + 256 * p[1]); i++) {
            *at++ = '8';
            for (j = 2; j < 7; j++) {
                *at++ = digits[p[j] >> 4];
                *at++ = digits[p[j] & 15];
            }
            *at++ = '\n';
        }
    }
    *at = 0;
    ok = mount_text(0, catalog[example.id].id, text);
    free(text);
    return ok == 1;
}
static void discard_machine(void)
{
    free(m->punched.zones);
    free(m->magnetic.zones);
    memset(&run, 0, sizeof run);
}

int begin_example(int id, DWORD now)
{
    const Bundle *b;
    int ok;
    if (id < 0 || id > LOOP_LESSON || (id < WORKS && !catalog[id].bundle))
        return 0;
    if (!example.active) {
        if (!m->stop || m->device || run.erase) {
            message("Stop and complete any transfer or erase before starting an example.");
            return 0;
        }
        /* Move ownership. No pointers into the operator's tapes are used by the job. */
        saved = run;
        entered = now;
        memset(&run, 0, sizeof run);
    } else
        discard_machine();
    debug_example(1);
    switch_paper(0);
    memset(&example, 0, sizeof example);
    example.id = id;
    example.active = 1;
    fresh();
    if (id >= WORKS) {
        int index = id - ADD_LESSON + 1;
        example.remaining = index == 1 ? "000000000003\n" : "000000000017\n";
        ok = mount_text(0, program_names[index], programs[index]);
        run.speed = REAL_TIME;
    } else {
        b = catalog[id].bundle;
        example.translating = b->translator != NULL;
        example.remaining = example.translating ? "" : b->paper;
        run.speed = FAST;
        ok = load_deck(example.translating ? b->translator : b->deck) &&
             (example.translating ? mount_blank() : mount_text(1, catalog[id].id, b->tape));
        if (ok) {
            ural1_initial_start(m);
            example.started = 1;
        }
    }
    if (!ok)
        finish(FAILED, "Cannot prepare the example media.");
    rebase(now);
    project(now);
    return 1;
}
void end_example(DWORD now)
{
    DWORD delta = now - entered;
    if (!example.active)
        return;
    discard_machine();
    debug_example(0);
    run = saved;
    memset(&saved, 0, sizeof saved);
    memset(&example, 0, sizeof example);
    run.warm_start += delta;
    run.watch_start += delta;
    run.flash_start += delta;
    run.notice_ms += delta;
    run.erase_start += delta;
    run.last_ms = now;
    run.slow_ms += delta;
    switch_paper(1);
}

int example_allows(int id)
{
    if (!example.active)
        return 1;
    if (id >= INSPECT && id < DIAL1)
        return 1;
    if (example.outcome != ACTIVE)
        return 0;
    if (!example.started)
        return id == INITIAL;
    return id == RUN || id == STOP_KEY || id == STEP || id == TACT;
}

static void reload(const Bundle *b, DWORD now)
{
    struct ural1_media ref = {0};
    unsigned i, j;
    if (m->pc != 01403) {
        difference("Translator PC %04o differs.", m->pc);
        return;
    }
    ref.capacity = m->magnetic.count;
    ref.zones = calloc(ref.capacity, sizeof *ref.zones);
    if (!ref.zones) {
        finish(FAILED, "Out of memory checking recording.");
        return;
    }
    if (!ural1_parse_tape(&ref, b->tape, 1) || ref.count != m->magnetic.count)
        finish(MISMATCH, "Recorded zone count differs.");
    for (i = 0; i < ref.count && example.outcome == ACTIVE; i++) {
        struct ural1_zone *a = &m->magnetic.zones[i], *r = &ref.zones[i];
        if (a->number != r->number || a->count != r->count) {
            difference("Recording differs at zone %04o.", r->number);
            break;
        }
        /* Native UMT packs consecutive halves in pairs on reload. */
        a->cells = (a->count + 1) / 2;
        for (j = 0; j < a->count; j++)
            if (a->halves[j] != r->halves[j]) {
                difference("Recording data differs in zone %04o.", r->number);
                break;
            }
    }
    free(ref.zones);
    if (example.outcome != ACTIVE)
        return;
    /* Retain the actual recorded words. The reference never enters the drive. */
    m->magnetic.writable = 0;
    fresh();
    if (!load_deck(b->deck)) {
        finish(FAILED, "Could not reload the translated program.");
        return;
    }
    example.translated = 1;
    example.translating = 0;
    example.remaining = b->paper;
    example.tacts = 0;
    ural1_initial_start(m);
    rebase(now);
}
static void verify(const Bundle *b)
{
    unsigned i;
    const unsigned char *p = b->drum;
    char value[16];
    if (m->pc != b->pc) {
        difference("PC %04o differs.", m->pc);
        return;
    }
    if (m->phi != b->phi) {
        finish(MISMATCH, "Overflow indicator differs.");
        return;
    }
    octal(value, m->s, 13);
    if (strcmp(value, b->s)) {
        finish(MISMATCH, "Accumulator S differs.");
        return;
    }
    octal(value, m->r, 12);
    if (strcmp(value, b->r)) {
        finish(MISMATCH, "Arithmetic register R differs.");
        return;
    }
    for (i = 0; i < 2048; i++) {
        unsigned expected = 0;
        if (i == (unsigned)(p[0] + 256 * p[1])) {
            expected = p[2] + 256 * p[3] + 65536 * p[4];
            p += 5;
        }
        if (m->drum[i] != expected) {
            difference("Drum address %04o differs.", i);
            return;
        }
    }
    finish(VERIFIED, "Matched the native C reference.");
}
void example_tick(const struct ural1_event *ev, DWORD now)
{
    const Bundle *b;
    unsigned limit;
    (void)ev;
    if (example.outcome != ACTIVE)
        return;
    ++example.tacts;
    if (run.failed) {
        finish(FAILED, "Printer storage failure.");
        return;
    }
    b = example.id < WORKS ? catalog[example.id].bundle : NULL;
    limit = b ? (example.translating ? b->translation : b->tacts) : 2000;
    if (example.tacts > limit + 10) {
        finish(FAILED, "Tact limit exceeded.");
        return;
    }
    if (!m->stop)
        return;
    if (m->stop != URAL1_HALT) {
        finish(FAILED, reason());
        return;
    }
    if (!b) {
        int addition = example.id == ADD_LESSON;
        if (!example.loaded && m->pc == 0021) {
            example.loaded = 1;
            return;
        }
        if (!example.loaded || m->pc != (addition ? 0026 : 0032) ||
            m->s != (addition ? 3u : 017u) || *example.remaining)
            finish(MISMATCH, "Unexpected tutorial result.");
        else
            finish(VERIFIED, addition ? "1 + 2 = 3" : "1 + 2 + 3 + 4 + 5 = 15 (octal 17)");
    } else if (example.tacts != limit)
        difference("Tact count differs (%u).", example.tacts);
    else if (*example.remaining)
        difference("Missing printer line %u.", example.lines + 1);
    else if (example.translating) {
        if (m->phi)
            finish(FAILED, "Translator overflow.");
        else
            reload(b, now);
    } else
        verify(b);
}
